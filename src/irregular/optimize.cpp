#include "packingsolver/irregular/optimize.hpp"

#include "packingsolver/irregular/algorithm_formatter.hpp"
#include "packingsolver/irregular/instance_builder.hpp"
#include "packingsolver/irregular/post_process.hpp"
#include "irregular/trivial.hpp"
#include "irregular/tree_search.hpp"
#include "irregular/tree_search_periodic_packing.hpp"
#include "irregular/tree_search_maximal_spaces.hpp"
#include "irregular/milp_raster.hpp"
#include "irregular/benders_decomposition.hpp"
#include "irregular/tree_search_relative_positions.hpp"
#include "irregular/global_nonlinear_programming.hpp"
#include "irregular/local_search.hpp"
#include "algorithms/dichotomic_search.hpp"
#include "algorithms/sequential_value_correction.hpp"
#include "algorithms/equivalent_objective.hpp"
#include "algorithms/column_generation.hpp"
#include "algorithms/thread_pool.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "onedimensional/scaled_relaxation.hpp"
#include "onedimensional/trivial_bound.hpp"

#include <atomic>
#include <memory>

using namespace packingsolver;
using namespace packingsolver::irregular;

std::istream& packingsolver::irregular::operator>>(
        std::istream& in,
        LocalSearchWeightingScheme& weighting_scheme)
{
    std::string token;
    in >> token;
    if (token == "multiplicative"
            || token == "Multiplicative") {
        weighting_scheme = LocalSearchWeightingScheme::Multiplicative;
    } else if (token == "additive"
            || token == "Additive") {
        weighting_scheme = LocalSearchWeightingScheme::Additive;
    } else  {
        in.setstate(std::ios_base::failbit);
    }
    return in;
}

std::ostream& packingsolver::irregular::operator<<(
        std::ostream& os,
        LocalSearchWeightingScheme weighting_scheme)
{
    switch (weighting_scheme) {
    case LocalSearchWeightingScheme::Multiplicative: {
        os << "Multiplicative";
        break;
    } case LocalSearchWeightingScheme::Additive: {
        os << "Additive";
        break;
    }
    }
    return os;
}

namespace
{

void optimize_trivial_bound(
        const Instance& instance,
        AlgorithmFormatter& algorithm_formatter)
{
    if (instance.objective() == Objective::Knapsack) {
        // 1D continuous relaxation (area-based Dantzig bound): sort items
        // by decreasing profit/area ratio and greedily fill the total
        // available bin area, taking the last item fractionally. Always a
        // valid, cheap (O(n log n), no search) upper bound, and much
        // tighter than the trivial "sum of all profits" whenever item
        // profits aren't roughly proportional to their area.
        // Items whose bounding box (over every allowed discrete rotation)
        // doesn't fit within any bin's bounding box can never be packed
        // (a necessary, if not sufficient, condition for actually fitting
        // the polygon), so they are excluded entirely rather than counted
        // as fractionally packable area. Items with a continuous rotation
        // range are conservatively always kept: proving they don't fit
        // would require an exact geometric optimization over the range,
        // and wrongly excluding a fitting item would make the bound
        // unsound.
        AreaDbl total_capacity = 0;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            const BinType& bin_type = instance.bin_type(bin_type_id);
            total_capacity += bin_type.area_orig * bin_type.copies;
        }
        std::vector<ItemTypeId> sorted_item_types;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            if (instance.fits_some_bin(item_type_id))
                sorted_item_types.push_back(item_type_id);
        }
        std::sort(
                sorted_item_types.begin(),
                sorted_item_types.end(),
                [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2) -> bool
                {
                    const ItemType& item_type_1 = instance.item_type(item_type_id_1);
                    const ItemType& item_type_2 = instance.item_type(item_type_id_2);
                    return item_type_1.profit * item_type_2.area_orig
                        > item_type_2.profit * item_type_1.area_orig;
                });
        Profit bound = 0.0;
        AreaDbl remaining_capacity = total_capacity;
        for (ItemTypeId item_type_id: sorted_item_types) {
            if (remaining_capacity <= 0)
                break;
            const ItemType& item_type = instance.item_type(item_type_id);
            if (item_type.area_orig <= 0)
                continue;
            AreaDbl item_total_area = item_type.area_orig * item_type.copies;
            if (item_total_area <= remaining_capacity) {
                bound += item_type.profit * item_type.copies;
                remaining_capacity -= item_total_area;
            } else {
                bound += item_type.profit
                    * (remaining_capacity / item_type.area_orig);
                remaining_capacity = 0;
            }
        }
        // This bound ignores resources entirely. A 'penalize' resource with
        // a negative penalty *increases* the reported profit when
        // triggered (see 'Resource'), so add back the worst case - every
        // such resource triggering at once - to keep the bound valid.
        bound += negative_penalty_sum(instance);
        algorithm_formatter.update_knapsack_bound(bound, "trivial");
        return;
    }

    if (instance.objective() == Objective::BinPacking) {
        // Area-based bound: fill bin types in the order they are provided
        // (as bins are used for this objective) until enough area is
        // available to fit all the items. Cheap (linear in the number of
        // bin/item types).
        AreaDbl remaining_item_area = instance.item_area();
        BinPos bound = 0;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            if (remaining_item_area <= 0)
                break;
            const BinType& bin_type = instance.bin_type(bin_type_id);
            if (bin_type.area_orig <= 0)
                continue;
            BinPos bins_needed = (BinPos)std::ceil(remaining_item_area / bin_type.area_orig);
            BinPos bins_used = std::min(bins_needed, bin_type.copies);
            bound += bins_used;
            remaining_item_area -= bins_used * bin_type.area_orig;
        }
        algorithm_formatter.update_bin_packing_bound(bound, "trivial");
        return;
    }

    if (instance.objective() != Objective::OpenDimensionX
            && instance.objective() != Objective::OpenDimensionY) {
        return;
    }

    // Area-based bound: the open dimension cannot be smaller than what is
    // required to fit the total area of the items in the fixed dimension of
    // the bin's bounding box.
    const auto& bin_type = instance.bin_type(0);
    LengthDbl fixed_dimension = (instance.objective() == Objective::OpenDimensionX)?
        bin_type.aabb_orig.y_max - bin_type.aabb_orig.y_min:
        bin_type.aabb_orig.x_max - bin_type.aabb_orig.x_min;
    if (fixed_dimension <= 0)
        return;
    LengthDbl bound = instance.item_area() / fixed_dimension;

    if (instance.objective() == Objective::OpenDimensionX) {
        algorithm_formatter.update_open_dimension_x_bound(bound, "trivial");
    } else {
        algorithm_formatter.update_open_dimension_y_bound(bound, "trivial");
    }
}

void optimize_onedimensional_bound(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    onedimensional::InstanceBuilder onedim_instance_builder;
    onedim_instance_builder.set_objective(onedimensional_subproblem_objective(instance.objective()));
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        BinTypeId onedim_bin_type_id = onedim_instance_builder.add_bin_type(
                std::ceil(bin_type.area_scaled));
        onedim_instance_builder.set_bin_type_cost(onedim_bin_type_id, bin_type.cost);
        onedim_instance_builder.set_bin_type_copies(onedim_bin_type_id, bin_type.copies);
        onedim_instance_builder.set_bin_type_copies_min(onedim_bin_type_id, bin_type.copies_min);
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        Length length = std::floor(item_type.area_scaled);
        if (length == 0)
            continue;
        ItemTypeId onedim_item_type_id = onedim_instance_builder.add_item_type(length);
        onedim_instance_builder.set_item_type_profit(onedim_item_type_id, item_type.profit);
        onedim_instance_builder.set_item_type_copies(onedim_item_type_id, item_type.copies);
    }
    onedimensional::Instance onedim_instance = onedim_instance_builder.build();

    // Solve the instance.
    onedimensional::OptimizeParameters onedim_parameters;
    onedim_parameters.verbosity_level = 0;
    onedim_parameters.timer = parameters.timer;
    onedim_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    onedim_parameters.optimization_mode
        = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
        OptimizationMode::NotAnytimeSequential:
        OptimizationMode::NotAnytime;
    onedim_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    onedimensional::TrivialBoundParameters onedim_trivial_bound_parameters;
    onedim_trivial_bound_parameters.verbosity_level = 0;
    onedim_trivial_bound_parameters.timer = parameters.timer;
    onedim_trivial_bound_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    onedim_trivial_bound_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    onedim_trivial_bound_parameters.optimization_mode = onedim_parameters.optimization_mode;
    // With many item types, solving the onedimensional instance may take a
    // long time (e.g. column generation), so only its trivial bound is
    // computed. With large lengths, it is solved after scaling them (see
    // 'onedimensional/scaled_relaxation.hpp').
    onedimensional::Output onedim_output = (instance.number_of_item_types() < 100)?
        onedimensional::optimize_scaled_relaxation(onedim_instance, onedim_parameters):
        onedimensional::trivial_bound(onedim_instance, onedim_trivial_bound_parameters);
    algorithm_formatter.add_algorithm_output("OnedimensionalBound", onedim_output);

    // The one-dimensional instance is a relaxation: if it is infeasible, so
    // is the instance. With a single bin, the largest items whose areas
    // exceed the one of the bin are an infeasible subset.
    if (onedim_output.is_proven_infeasible) {
        algorithm_formatter.update_is_proven_infeasible(
                prefix_label("1D", onedim_output.is_proven_infeasible_label));
        if (instance.number_of_bins() == 1) {
            BinTypeId bin_type_id = 0;
            while (instance.bin_type(bin_type_id).copies == 0)
                bin_type_id++;
            Length bin_length = std::ceil(instance.bin_type(bin_type_id).area_scaled);
            std::vector<ItemTypeId> item_type_ids;
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {
                item_type_ids.push_back(item_type_id);
            }
            std::sort(
                    item_type_ids.begin(),
                    item_type_ids.end(),
                    [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2)
                    {
                        return instance.item_type(item_type_id_1).area_scaled
                            > instance.item_type(item_type_id_2).area_scaled;
                    });
            std::vector<std::pair<ItemTypeId, ItemPos>> infeasible_subset;
            Length length = 0;
            for (ItemTypeId item_type_id: item_type_ids) {
                const ItemType& item_type = instance.item_type(item_type_id);
                Length item_length = std::floor(item_type.area_scaled);
                if (item_length == 0 || item_type.copies == 0)
                    continue;
                // Number of copies needed to exceed the area of the bin.
                ItemPos copies = (std::min)(
                        item_type.copies,
                        (ItemPos)((bin_length - length) / item_length + 1));
                infeasible_subset.push_back({item_type_id, copies});
                length += copies * item_length;
                if (length > bin_length) {
                    std::sort(infeasible_subset.begin(), infeasible_subset.end());
                    algorithm_formatter.update_is_proven_infeasible(
                            infeasible_subset,
                            prefix_label("1D", onedim_output.is_proven_infeasible_label));
                    break;
                }
            }
        }
    }

    std::stringstream ss("1D");
    switch (instance.objective()) {
    case Objective::BinPacking: {
        algorithm_formatter.update_bin_packing_bound(
                onedim_output.bin_packing_bound,
                prefix_label("1D", onedim_output.bin_packing_bound_label));
        break;
    } case Objective::Knapsack: {
        // The 1D relaxation this bound comes from doesn't carry over
        // resources at all. A 'penalize' resource with a negative penalty
        // *increases* the reported profit when triggered (see 'Resource'),
        // so add back the worst case - every such resource triggering at
        // once - to keep the bound valid.
        algorithm_formatter.update_knapsack_bound(
                onedim_output.knapsack_bound + negative_penalty_sum(instance),
                prefix_label("1D", onedim_output.knapsack_bound_label));
        break;
    } case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        algorithm_formatter.update_variable_sized_bin_packing_bound(
                onedim_output.variable_sized_bin_packing_bound,
                prefix_label("1D", onedim_output.variable_sized_bin_packing_bound_label));
        break;
    } case Objective::BinPackingWithLeftovers: case Objective::Feasibility: {
        // No bound for these objectives; only the infeasibility above.
        break;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "objective \""
            << instance.objective() << "\" not supported.";
        throw std::logic_error(ss.str());
    }
    }
}

void optimize_trivial_single_item(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TrivialSingleItemParameters trivial_single_item_parameters;
    trivial_single_item_parameters.verbosity_level = 0;
    trivial_single_item_parameters.timer = parameters.timer;
    trivial_single_item_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    trivial_single_item_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& output) {
        algorithm_formatter.update_solution(
                output.solution_pool.best(),
                "Trivial");
    };
    algorithm_formatter.add_algorithm_output(
            "TrivialSingleItem",
            trivial_single_item(instance, trivial_single_item_parameters));
}

void optimize_tree_search(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchParameters ts_parameters;
    ts_parameters.verbosity_level = 0;
    ts_parameters.timer = parameters.timer;
    ts_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    ts_parameters.optimization_mode = parameters.optimization_mode;
    ts_parameters.guides = parameters.tree_search_guides;
    ts_parameters.not_anytime_tree_search_queue_size = parameters.not_anytime_tree_search_queue_size;
    ts_parameters.initial_maximum_approximation_ratio = parameters.initial_maximum_approximation_ratio;
    ts_parameters.not_anytime_maximum_approximation_ratio = parameters.not_anytime_maximum_approximation_ratio;
    ts_parameters.maximum_approximation_ratio_factor = parameters.maximum_approximation_ratio_factor;
    ts_parameters.minimum_maximum_approximation_ratio = parameters.minimum_maximum_approximation_ratio;
    ts_parameters.json_search_tree_path = parameters.json_search_tree_path;
    ts_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& ts_output)
    {
        algorithm_formatter.update_solution(ts_output.solution_pool.best(), "TS " + ts_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearch",
            tree_search(instance, ts_parameters));
}


/**
 * Post-processes for BinPackingWithLeftovers in a not-anytime mode.
 *
 * Last bin post-process: re-optimize just the last bin of 'solution_best'
 * with the tree search with guides {2, 3} (see 'reoptimize_bin_leftovers'),
 * in case they pack it into less leftover space: the used area of the last
 * bin doesn't have to span the whole width or the whole height of the bin,
 * whichever algorithm found the solution. It is only applied if the last
 * bin contains fewer items than
 * 'post_process_last_bin_maximum_number_of_items': the tree search may take
 * much longer than the algorithm which found the solution.
 *
 * It is applied to the best solution of each algorithm, not only to the
 * best solution overall: the re-optimized last bin of a solution which isn't
 * the best one may make it better than the best one.
 *
 * Other bins post-process: the leftover values of the other bins only come
 * after the ones of the last bin in the objective, so the algorithms hardly
 * try to keep the free space of the other bins in a single region.
 * Re-optimize each other bin of the best solution, with the algorithms
 * selected as for any instance (see 'reoptimize_non_last_bins_leftovers').
 * It is only applied if 'leftover_all_bins' is enabled, since it can only
 * improve the leftover values of the other bins.
 *
 * They are not applied for the other objectives. To improve the leftovers
 * of their solutions, call the re-optimization functions of
 * 'post_process.hpp' (e.g. 'reoptimize_all_bins_leftovers') directly.
 */
bool post_process_applies(
        const Instance& instance,
        const OptimizeParameters& parameters)
{
    return instance.objective() == Objective::BinPackingWithLeftovers
        && parameters.optimization_mode != OptimizationMode::Anytime
        && parameters.optimization_mode != OptimizationMode::Exact
        && parameters.post_process;
}

void optimize_last_bin_post_process(
        const Instance& instance,
        const OptimizeParameters& parameters,
        const Solution& solution_best,
        AlgorithmFormatter& algorithm_formatter)
{
    if (!post_process_applies(instance, parameters)
            || solution_best.number_of_bins() == 0) {
        return;
    }
    BinPos bin_pos = solution_best.number_of_different_bins() - 1;
    if (solution_best.bin(bin_pos).copies == 1
            && (ItemPos)solution_best.bin(bin_pos).items.size()
            < parameters.post_process_last_bin_maximum_number_of_items) {
        // Only the tree search is run: the guides {2, 3} are specific to it.
        OptimizeParameters last_bin_parameters;
        last_bin_parameters.seed = parameters.seed;
        last_bin_parameters.timer = parameters.timer;
        last_bin_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        last_bin_parameters.optimization_mode = parameters.optimization_mode;
        last_bin_parameters.not_anytime_maximum_approximation_ratio = parameters.not_anytime_maximum_approximation_ratio;
        last_bin_parameters.not_anytime_tree_search_queue_size = parameters.not_anytime_tree_search_queue_size;
        last_bin_parameters.tree_search_guides = {2, 3};
        last_bin_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
        last_bin_parameters.local_search_weighting_scheme = parameters.local_search_weighting_scheme;
        last_bin_parameters.use_tree_search = true;
        Solution solution = reoptimize_bin_leftovers(
                solution_best,
                bin_pos,
                last_bin_parameters);
        algorithm_formatter.update_solution(solution, "post-process");
    }
}

void optimize_other_bins_post_process(
        const Instance& instance,
        const OptimizeParameters& parameters,
        const Solution& solution_best,
        AlgorithmFormatter& algorithm_formatter)
{
    if (!post_process_applies(instance, parameters)
            || !instance.parameters().leftover_all_bins) {
        return;
    }
    OptimizeParameters post_process_parameters = parameters;
    // The solutions of the post-process are reported through the algorithm
    // formatter.
    post_process_parameters.new_solution_callback = [](const packingsolver::irregular::Output&) { };
    // Monitored by 'optimize', which stops it through the end boolean.
    post_process_parameters.memory_limit_megabytes = 0;
    post_process_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    Solution solution = reoptimize_non_last_bins_leftovers(
            solution_best,
            post_process_parameters);
    algorithm_formatter.update_solution(solution, "post-process");
}

void optimize_local_search(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter,
        LocalSearchEngine engine)
{
    LocalSearchParameters ls_parameters;
    ls_parameters.engine = engine;
    ls_parameters.verbosity_level = 0;
    ls_parameters.timer = parameters.timer;
    ls_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    if (parameters.optimization_mode == OptimizationMode::Anytime
            || parameters.optimization_mode == OptimizationMode::Exact) {
        ls_parameters.maximum_number_of_failed_separations = -1;
    } else {
        ls_parameters.maximum_number_of_failed_separations
            = parameters.not_anytime_local_search_maximum_number_of_failed_separations;
        if (parameters.not_anytime_local_search_maximum_number_of_moves_factor >= 0) {
            ls_parameters.maximum_number_of_moves
                = parameters.not_anytime_local_search_maximum_number_of_moves_factor
                * instance.number_of_items();
        }
    }
    if (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)
        ls_parameters.separator_parameters.number_of_workers = 1;
    ls_parameters.separator_parameters.weighting_scheme = parameters.local_search_weighting_scheme;
    // As in Sparrow, the separation of the initial layout gets the same number
    // of strikes as the other ones: when it fails, a disruption is often more
    // effective than more strikes.
    if (engine == LocalSearchEngine::DirectTrigonometry)
        ls_parameters.initial_separation_maximum_number_of_strikes = -1;
    if (instance.objective() == Objective::Knapsack) {
        // Each sub-problem of the knapsack local search consists in fitting
        // a slightly more profitable set of items: short separations, and
        // therefore more perturbations, work better.
        ls_parameters.separator_parameters.maximum_number_of_iterations_without_improvement = 2;
        ls_parameters.separator_parameters.maximum_number_of_strikes = 1;
        ls_parameters.separator_parameters.maximum_number_of_strikes_above_reference = 1;
        ls_parameters.initial_separation_maximum_number_of_strikes = 1;
        ls_parameters.black_box_optimization_separator_parameters.maximum_number_of_iterations_without_improvement = 2;
        ls_parameters.black_box_optimization_separator_parameters.maximum_number_of_strikes = 1;
    }
    ls_parameters.black_box_optimization_separator_parameters.weighting_scheme
        = parameters.local_search_weighting_scheme;
    ls_parameters.new_solution_callback = [&algorithm_formatter, engine](
            const irregular::Output& ps_output)
    {
        std::stringstream ss;
        ss << ((engine == LocalSearchEngine::LinearProgramming)? "LS-LP":
                (engine == LocalSearchEngine::NonlinearProgramming)? "LS-NLP":
                (engine == LocalSearchEngine::BlackBoxOptimization)? "LS-BBO":
                "LS-DT");
        if (!ps_output.solution_pool.best_label().empty())
            ss << " " << ps_output.solution_pool.best_label();
        algorithm_formatter.update_solution(ps_output.solution_pool.best(), ss.str());
    };
    std::mt19937_64 generator(parameters.seed);
    algorithm_formatter.add_algorithm_output(
            (engine == LocalSearchEngine::LinearProgramming)? "LocalSearchLinearProgramming":
            (engine == LocalSearchEngine::NonlinearProgramming)? "LocalSearchNonlinearProgramming":
            (engine == LocalSearchEngine::BlackBoxOptimization)? "LocalSearchBlackBoxOptimization":
            "LocalSearchDirectTrigonometry",
            local_search(instance, generator, nullptr, ls_parameters));
}

void optimize_local_search_linear_programming(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    optimize_local_search(
            instance,
            parameters,
            algorithm_formatter,
            LocalSearchEngine::LinearProgramming);
}

void optimize_local_search_nonlinear_programming(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    optimize_local_search(
            instance,
            parameters,
            algorithm_formatter,
            LocalSearchEngine::NonlinearProgramming);
}

void optimize_local_search_black_box_optimization(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    optimize_local_search(
            instance,
            parameters,
            algorithm_formatter,
            LocalSearchEngine::BlackBoxOptimization);
}

void optimize_local_search_direct_trigonometry(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    optimize_local_search(
            instance,
            parameters,
            algorithm_formatter,
            LocalSearchEngine::DirectTrigonometry);
}

/**
 * Compute the periodic packings of 'instance' (see
 * 'Instance::get_periodic_packings') before solving its sub-instances, so
 * that the sub-instances get them from 'instance' instead of each
 * computing them again.
 */
void request_periodic_packings(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    optimizationtools::Timer periodic_packings_timer = parameters.timer;
    periodic_packings_timer.add_end_boolean(&algorithm_formatter.end_boolean());
    instance.get_periodic_packings(periodic_packings_timer);
}

void optimize_sequential_value_correction(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    request_periodic_packings(instance, parameters, algorithm_formatter);
    bool anytime = (parameters.optimization_mode == OptimizationMode::Anytime
            || parameters.optimization_mode == OptimizationMode::Exact);
    // In anytime mode, the effort of each algorithm of the subproblems grows
    // from its own initial value, see
    // 'anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size',
    // each time correcting the profits can't improve the solution anymore.
    Counter growth_factor = 1;
    double maximum_approximation_ratio = parameters.initial_maximum_approximation_ratio;
    NodeId tree_search_queue_size
        = parameters.anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size;
    NodeId tree_search_periodic_packing_queue_size
        = parameters.anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size;
    NodeId tree_search_maximal_spaces_queue_size
        = parameters.anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size;
    Counter local_search_maximum_number_of_moves_factor
        = parameters.anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor;
    if (!anytime) {
        maximum_approximation_ratio = parameters.not_anytime_maximum_approximation_ratio;
        tree_search_queue_size = parameters
            .not_anytime_sequential_value_correction_subproblem_tree_search_queue_size;
        tree_search_periodic_packing_queue_size = parameters
            .not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size;
        tree_search_maximal_spaces_queue_size = parameters
            .not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size;
        local_search_maximum_number_of_moves_factor = parameters
            .not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor;
    }

    // Simplify the shapes once for all the subproblems with the same
    // maximum approximation ratio, with the approximation budget of the whole
    // instance, instead of once per subproblem, with the much smaller budget
    // of a single bin.
    optimizationtools::Timer simplification_timer = parameters.timer;
    simplification_timer.add_end_boolean(&algorithm_formatter.end_boolean());
    instance.get_simplified_instance(
            maximum_approximation_ratio,
            simplification_timer);

    SequentialValueCorrectionFunction<Instance, irregular::Output> kp_solve
        = [&algorithm_formatter, &parameters,
        &tree_search_queue_size,
        &tree_search_periodic_packing_queue_size,
        &tree_search_maximal_spaces_queue_size,
        &local_search_maximum_number_of_moves_factor,
        &maximum_approximation_ratio](const Instance& kp_instance)
        {
            OptimizeParameters kp_parameters;
            // The leftovers of the sub-instance don't matter.
            kp_parameters.post_process = false;
            kp_parameters.seed = parameters.seed;
            kp_parameters.verbosity_level = 0;
            kp_parameters.timer = parameters.timer;
            kp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            kp_parameters.optimization_mode
                = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                OptimizationMode::NotAnytimeSequential:
                OptimizationMode::NotAnytimeDeterministic;
            kp_parameters.not_anytime_maximum_approximation_ratio = maximum_approximation_ratio;
            kp_parameters.not_anytime_tree_search_queue_size = tree_search_queue_size;
            kp_parameters.not_anytime_tree_search_periodic_packing_queue_size
                = tree_search_periodic_packing_queue_size;
            kp_parameters.not_anytime_tree_search_maximal_spaces_queue_size
                = tree_search_maximal_spaces_queue_size;
            kp_parameters.not_anytime_local_search_maximum_number_of_moves_factor
                = local_search_maximum_number_of_moves_factor;
            kp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
            kp_parameters.local_search_weighting_scheme = parameters.local_search_weighting_scheme;
            auto kp_output = optimize(kp_instance, kp_parameters);
            return kp_output;
        };
    SequentialValueCorrectionParameters<Instance, Solution, irregular::Output> svc_parameters;
    svc_parameters.verbosity_level = 0;
    svc_parameters.timer = parameters.timer;
    svc_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    svc_parameters.restrict_bin_types
        = parameters.sequential_value_correction_restrict_bin_types;
    svc_parameters.scarce_item_types_profit_factor_exponent
        = parameters.sequential_value_correction_scarce_item_types_profit_factor_exponent;
    svc_parameters.initial_profit_relative_space_factor
        = parameters.sequential_value_correction_initial_profit_relative_space_factor;
    svc_parameters.minimum_fill_rate_spread
        = parameters.sequential_value_correction_minimum_fill_rate_spread;
    svc_parameters.maximum_number_of_iterations_without_improvement
        = parameters.sequential_value_correction_maximum_number_of_iterations_without_improvement;
    if (anytime) {
        svc_parameters.increase_subproblem_effort = [
            &instance, &parameters, &algorithm_formatter,
            &growth_factor,
            &tree_search_queue_size,
            &tree_search_periodic_packing_queue_size,
            &tree_search_maximal_spaces_queue_size,
            &local_search_maximum_number_of_moves_factor,
            &maximum_approximation_ratio]()
            {
                growth_factor = std::max(
                        growth_factor + 1,
                        (Counter)(growth_factor * 2));
                tree_search_queue_size
                    = parameters.anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size
                    * growth_factor;
                tree_search_periodic_packing_queue_size
                    = parameters.anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size
                    * growth_factor;
                tree_search_maximal_spaces_queue_size
                    = parameters.anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size
                    * growth_factor;
                local_search_maximum_number_of_moves_factor
                    = parameters.anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor
                    * growth_factor;
                maximum_approximation_ratio = (std::max)(
                        parameters.minimum_maximum_approximation_ratio,
                        maximum_approximation_ratio * parameters.maximum_approximation_ratio_factor);
                optimizationtools::Timer simplification_timer = parameters.timer;
                simplification_timer.add_end_boolean(&algorithm_formatter.end_boolean());
                instance.get_simplified_instance(
                        maximum_approximation_ratio,
                        simplification_timer);
                return true;
            };
    } else {
        svc_parameters.maximum_number_of_iterations
            = parameters.not_anytime_sequential_value_correction_number_of_iterations;
        // Stopping only ends the search, it doesn't increase the effort.
        svc_parameters.maximum_number_of_iterations_without_improvement = -1;
    }
    svc_parameters.new_solution_callback = [&algorithm_formatter, &tree_search_queue_size](
            const irregular::Output& ps_output)
        {
            const SequentialValueCorrectionOutput<Instance, Solution, irregular::Output>& pssvc_output
                = static_cast<const SequentialValueCorrectionOutput<Instance, Solution, irregular::Output>&>(ps_output);
            std::stringstream ss;
            ss << "SVC q " << tree_search_queue_size << " it " << pssvc_output.number_of_iterations;
            algorithm_formatter.update_solution(pssvc_output.solution_pool.best(), ss.str());
        };
    algorithm_formatter.add_algorithm_output(
            "SequentialValueCorrection",
            sequential_value_correction<Instance, InstanceBuilder, Solution, AlgorithmFormatter, irregular::Output>(instance, kp_solve, svc_parameters));
}

void optimize_dichotomic_search(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    request_periodic_packings(instance, parameters, algorithm_formatter);
    double waste_percentage_upper_bound = std::numeric_limits<double>::infinity();
    double maximum_approximation_ratio = parameters.initial_maximum_approximation_ratio;
    // In 'Anytime' mode, the effort of each algorithm of the bin packing
    // subproblems is its own initial effort, the same as in the subproblems
    // of the sequential value correction algorithm, multiplied by a growth
    // factor doubled after each dichotomic search. Thus, the first
    // dichotomic search quickly finds solutions, and the effort increases
    // when the algorithm converges. The sequential value correction
    // algorithm only runs in the subproblems once the queue size of the tree
    // search reaches
    // 'dichotomic_search_sequential_value_correction_minimum_queue_size'.
    for (Counter growth_factor = 1;;) {

        DichotomicSearchFunction<Instance, Solution> bpp_solve
            = [&algorithm_formatter, &parameters, growth_factor, maximum_approximation_ratio](const Instance& bpp_instance)
            {
                OptimizeParameters bpp_parameters;
                // The leftovers of the sub-instance don't matter.
                bpp_parameters.post_process = false;
                bpp_parameters.seed = parameters.seed;
                bpp_parameters.verbosity_level = 0;
                bpp_parameters.timer = parameters.timer;
                bpp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
                bpp_parameters.optimization_mode
                    = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                    OptimizationMode::NotAnytimeSequential:
                    OptimizationMode::NotAnytimeDeterministic;
                bpp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
                bpp_parameters.local_search_weighting_scheme = parameters.local_search_weighting_scheme;
                if (parameters.optimization_mode != OptimizationMode::Anytime
                        && parameters.optimization_mode != OptimizationMode::Exact) {
                    bpp_parameters.not_anytime_maximum_approximation_ratio
                        = parameters.not_anytime_maximum_approximation_ratio;
                    bpp_parameters.not_anytime_tree_search_queue_size
                        = parameters.not_anytime_dichotomic_search_subproblem_tree_search_queue_size;
                    bpp_parameters.not_anytime_tree_search_periodic_packing_queue_size
                        = parameters.not_anytime_tree_search_periodic_packing_queue_size;
                    bpp_parameters.not_anytime_tree_search_maximal_spaces_queue_size
                        = parameters.not_anytime_tree_search_maximal_spaces_queue_size;
                    bpp_parameters.not_anytime_local_search_maximum_number_of_moves_factor
                        = parameters.not_anytime_local_search_maximum_number_of_moves_factor;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size
                        = parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size
                        = parameters.not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size
                        = parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor
                        = parameters.not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor;
                    bpp_parameters.not_anytime_sequential_value_correction_number_of_iterations
                        = parameters.not_anytime_sequential_value_correction_number_of_iterations;
                } else {
                    NodeId tree_search_queue_size = growth_factor
                        * parameters.anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size;
                    NodeId periodic_packing_queue_size = growth_factor
                        * parameters.anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size;
                    NodeId maximal_spaces_queue_size = growth_factor
                        * parameters.anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size;
                    Counter local_search_maximum_number_of_moves_factor = growth_factor
                        * parameters.anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor;
                    bpp_parameters.not_anytime_maximum_approximation_ratio = maximum_approximation_ratio;
                    bpp_parameters.not_anytime_tree_search_queue_size = tree_search_queue_size;
                    bpp_parameters.not_anytime_tree_search_periodic_packing_queue_size = periodic_packing_queue_size;
                    bpp_parameters.not_anytime_tree_search_maximal_spaces_queue_size = maximal_spaces_queue_size;
                    bpp_parameters.not_anytime_local_search_maximum_number_of_moves_factor = local_search_maximum_number_of_moves_factor;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = tree_search_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size = periodic_packing_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = maximal_spaces_queue_size;
                    bpp_parameters.not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor = local_search_maximum_number_of_moves_factor;
                    // The sequential value correction algorithm only runs
                    // once the queue size of the tree search reaches
                    // 'dichotomic_search_sequential_value_correction_minimum_queue_size'.
                    bpp_parameters.not_anytime_sequential_value_correction_number_of_iterations
                        = (tree_search_queue_size >= parameters.dichotomic_search_sequential_value_correction_minimum_queue_size)?
                        4 * growth_factor: 0;
                }
                auto bpp_output = optimize(bpp_instance, bpp_parameters);
                return bpp_output.solution_pool;
            };
        DichotomicSearchParameters<Instance, Solution, irregular::Output> ds_parameters;
        ds_parameters.verbosity_level = 0;
        ds_parameters.timer = parameters.timer;
        ds_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        ds_parameters.initial_waste_percentage_upper_bound = waste_percentage_upper_bound;
        ds_parameters.new_solution_callback = [
            &algorithm_formatter, &growth_factor](
                    const irregular::Output& ps_output)
            {
                const DichotomicSearchOutput<Instance, Solution, irregular::Output>& psds_output
                    = static_cast<const DichotomicSearchOutput<Instance, Solution, irregular::Output>&>(ps_output);
                std::stringstream ss;
                ss << "DS g " << growth_factor
                    << " w " << psds_output.waste_percentage;
                algorithm_formatter.update_solution(psds_output.solution_pool.best(), ss.str());
            };
        auto ds_output = dichotomic_search<Instance, InstanceBuilder, Solution, AlgorithmFormatter, irregular::Output>(instance, bpp_solve, ds_parameters);
        algorithm_formatter.add_algorithm_output("DichotomicSearch", ds_output);

        // Check end.
        if (algorithm_formatter.end_boolean())
            break;
        if (parameters.timer.needs_to_end())
            break;

        if (parameters.optimization_mode != OptimizationMode::Anytime
                && parameters.optimization_mode != OptimizationMode::Exact)
            break;

        // Update growth factor.
        growth_factor *= 2;
        // Update maximum approximation ratio.
        maximum_approximation_ratio = (std::max)(
                parameters.minimum_maximum_approximation_ratio,
                maximum_approximation_ratio * parameters.maximum_approximation_ratio_factor);

        waste_percentage_upper_bound = ds_output.waste_percentage_upper_bound;
    }
}

void optimize_column_generation(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    request_periodic_packings(instance, parameters, algorithm_formatter);
    // Number of the next exported instance of a 'PricingType::Dual' call
    // (see 'Parameters::dual_pricing_instances_prefix').
    std::shared_ptr<std::atomic<Counter>> dual_pricing_instance_number
        = std::make_shared<std::atomic<Counter>>(0);
    ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, irregular::Output> pricing_function
        = [&algorithm_formatter, &parameters, dual_pricing_instance_number](const Instance& kp_instance, PricingType pricing_type)
        {
            if (pricing_type == PricingType::Dual
                    && !parameters.dual_pricing_instances_prefix.empty()) {
                kp_instance.write(
                        parameters.dual_pricing_instances_prefix
                        + "_" + std::to_string((*dual_pricing_instance_number)++)
                        + ".json");
            }
            OptimizeParameters kp_parameters;
            // The leftovers of the sub-instance don't matter.
            kp_parameters.post_process = false;
            kp_parameters.seed = parameters.seed;
            kp_parameters.verbosity_level = 0;
            kp_parameters.timer = parameters.timer;
            kp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            kp_parameters.optimization_mode
                = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                OptimizationMode::NotAnytimeSequential:
                OptimizationMode::NotAnytimeDeterministic;
            kp_parameters.not_anytime_maximum_approximation_ratio
                = parameters.not_anytime_maximum_approximation_ratio;
            kp_parameters.not_anytime_tree_search_queue_size
                = parameters.column_generation_subproblem_tree_search_queue_size;
            kp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
            kp_parameters.local_search_weighting_scheme = parameters.local_search_weighting_scheme;
            // 'PricingType::Dual' calls are rare and exist to prove a bound:
            // force the Benders decomposition alone, with the tree search on
            // relative positions in its subproblems so that its cuts, and so
            // its bound, are proven. In 'Exact' mode, also solved in 'Exact'
            // mode so that the bound is actually proven.
            if (pricing_type == PricingType::Dual) {
                if (parameters.optimization_mode == OptimizationMode::Exact)
                    kp_parameters.optimization_mode = OptimizationMode::Exact;
                kp_parameters.use_benders_decomposition = true;
                kp_parameters.benders_decomposition_use_tree_search_relative_positions = true;
            }
            return optimize(kp_instance, kp_parameters);
        };

    ColumnGenerationParameters<Instance, Solution, irregular::Output> cg_parameters;
    cg_parameters.verbosity_level = 0;
    cg_parameters.column_generation_messages_path = parameters.column_generation_messages_path;
    cg_parameters.timer = parameters.timer;
    cg_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    cg_parameters.optimization_mode = parameters.optimization_mode;
    cg_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    cg_parameters.pricing_function_has_dual_bound = true;
    cg_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& ps_output)
    {
        algorithm_formatter.update_solution(ps_output.solution_pool.best(), "CG " + ps_output.solution_pool.best_label());
        algorithm_formatter.update_bounds(ps_output, "CG");
    };
    algorithm_formatter.add_algorithm_output(
            "ColumnGeneration",
            column_generation<Instance, InstanceBuilder, Solution, AlgorithmFormatter, irregular::Output>(instance, pricing_function, cg_parameters));
}

void optimize_tree_search_periodic_packing(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchPeriodicPackingParameters ts_pp_parameters;
    ts_pp_parameters.verbosity_level = 0;
    ts_pp_parameters.timer = parameters.timer;
    ts_pp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    ts_pp_parameters.optimization_mode = parameters.optimization_mode;
    ts_pp_parameters.not_anytime_tree_search_queue_size
        = parameters.not_anytime_tree_search_periodic_packing_queue_size;
    ts_pp_parameters.maximum_approximation_ratio
        = parameters.not_anytime_maximum_approximation_ratio;
    ts_pp_parameters.new_solution_callback = [&algorithm_formatter](
            const packingsolver::Output<Instance, Solution>& ts_output)
    {
        algorithm_formatter.update_solution(
                ts_output.solution_pool.best(),
                "TSPP " + ts_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchPeriodicPacking",
            tree_search_periodic_packing(instance, ts_pp_parameters));
}

void optimize_tree_search_maximal_spaces(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchMaximalSpacesParameters ts_ms_parameters;
    ts_ms_parameters.verbosity_level = 0;
    ts_ms_parameters.timer = parameters.timer;
    ts_ms_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    ts_ms_parameters.optimization_mode = parameters.optimization_mode;
    ts_ms_parameters.not_anytime_tree_search_queue_size
        = parameters.not_anytime_tree_search_maximal_spaces_queue_size;
    ts_ms_parameters.maximum_approximation_ratio
        = parameters.not_anytime_maximum_approximation_ratio;
    ts_ms_parameters.use_sequential_feasibility
        = parameters.tree_search_maximal_spaces_use_sequential_feasibility;
    ts_ms_parameters.new_solution_callback = [&algorithm_formatter](
            const packingsolver::Output<Instance, Solution>& ts_output)
    {
        algorithm_formatter.update_solution(
                ts_output.solution_pool.best(),
                "TSMS " + ts_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchMaximalSpaces",
            tree_search_maximal_spaces(instance, ts_ms_parameters));
}

void optimize_milp_raster(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    MilpRasterParameters milp_raster_parameters;
    milp_raster_parameters.verbosity_level = 0;
    milp_raster_parameters.timer = parameters.timer;
    milp_raster_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    milp_raster_parameters.optimization_mode = parameters.optimization_mode;
    if (!parameters.milp_logs_prefix.empty())
        milp_raster_parameters.milp_logs_prefix = parameters.milp_logs_prefix + "_milp_raster";
    milp_raster_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& output) {
        algorithm_formatter.update_solution(
                output.solution_pool.best(),
                "MILP raster");
        algorithm_formatter.update_bounds(output, "MILP raster");
    };
    algorithm_formatter.add_algorithm_output(
            "MilpRaster",
            milp_raster(instance, milp_raster_parameters));
}

void optimize_benders_decomposition(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    BendersDecompositionParameters bd_parameters;
    bd_parameters.verbosity_level = 0;
    bd_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    bd_parameters.timer = parameters.timer;
    bd_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    bd_parameters.optimization_mode = parameters.optimization_mode;
    bd_parameters.not_anytime_maximum_number_of_iterations
        = parameters.not_anytime_benders_decomposition_number_of_iterations;
    bd_parameters.subproblem_queue_size
        = parameters.benders_decomposition_subproblem_tree_search_queue_size;
    bd_parameters.bottom_up_maximum_number_of_subproblem_solves
        = parameters.benders_decomposition_bottom_up_maximum_number_of_subproblem_solves;
    bd_parameters.bottom_up_maximum_number_of_cuts
        = parameters.benders_decomposition_bottom_up_maximum_number_of_cuts;
    bd_parameters.use_lifting = parameters.benders_decomposition_use_lifting;
    // In 'Exact' mode, the tree search on relative positions is used so that
    // the cuts are proven.
    bd_parameters.subproblem_use_tree_search_relative_positions
        = parameters.benders_decomposition_use_tree_search_relative_positions
        || parameters.optimization_mode == OptimizationMode::Exact;
    bd_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& output)
    {
        const BendersDecompositionOutput& bd_output
            = static_cast<const BendersDecompositionOutput&>(output);
        std::stringstream ss;
        ss << "BD " << bd_output.number_of_iterations;
        algorithm_formatter.update_solution(bd_output.solution_pool.best(), ss.str());
        algorithm_formatter.update_bounds(bd_output, "BD");
    };
    algorithm_formatter.add_algorithm_output(
            "BendersDecomposition",
            benders_decomposition(instance, bd_parameters));
}

void optimize_tree_search_relative_positions(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchRelativePositionsParameters tsrp_parameters;
    tsrp_parameters.verbosity_level = 0;
    tsrp_parameters.timer = parameters.timer;
    tsrp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    if (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)
        tsrp_parameters.number_of_threads = 1;
    tsrp_parameters.growing_subsets = parameters.tree_search_relative_positions_growing_subsets;
    tsrp_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& output) {
        algorithm_formatter.update_solution(
                output.solution_pool.best(),
                "TSRP");
        algorithm_formatter.update_bounds(output, "TSRP");
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchRelativePositions",
            tree_search_relative_positions(instance, tsrp_parameters));
}

void optimize_global_nonlinear_programming(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    GlobalNonlinearProgrammingParameters gnlp_parameters;
    gnlp_parameters.verbosity_level = 0;
    gnlp_parameters.timer = parameters.timer;
    gnlp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    gnlp_parameters.new_solution_callback = [&algorithm_formatter](
            const irregular::Output& output) {
        algorithm_formatter.update_solution(
                output.solution_pool.best(),
                "GNLP");
        algorithm_formatter.update_bounds(output, "GNLP");
    };
    algorithm_formatter.add_algorithm_output(
            "GlobalNonlinearProgramming",
            global_nonlinear_programming(instance, gnlp_parameters));
}

/**
 * Area of the bin of a single-bin instance which is left for the items to
 * place: its area minus the areas of its fixed items and of its defects
 * (approximate if defects overlap each other or go out of the bin).
 */
AreaDbl bin_free_area(const Instance& instance)
{
    const BinType& bin_type = instance.bin_type(0);
    AreaDbl free_area = bin_type.space();
    for (const FixedItem& fixed_item: bin_type.fixed_items)
        free_area -= instance.item_type(fixed_item.item_type_id).space();
    for (const Defect& defect: bin_type.defects)
        free_area -= defect.shape_orig.compute_area();
    return (std::max)(free_area, 0.0);
}

/**
 * Estimate the maximum number of items that could fit in the (single) bin
 * of the instance, using only their areas: sort item types by increasing
 * item area and greedily count copies (smallest items first) until their
 * cumulative area reaches the bin's free area (see 'bin_free_area'). Only
 * the copies which are not fixed are counted.
 */
ItemPos max_number_of_items_in_bin(const Instance& instance)
{
    std::vector<std::pair<AreaDbl, ItemPos>> items_by_area;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        ItemPos copies = item_type.copies - item_type.copies_fixed;
        if (copies > 0)
            items_by_area.push_back({item_type.space(), copies});
    }
    std::sort(items_by_area.begin(), items_by_area.end());

    AreaDbl bin_area = bin_free_area(instance);
    AreaDbl cumulative_area = 0.0;
    ItemPos number_of_items = 0;
    for (const auto& p: items_by_area) {
        AreaDbl area = p.first;
        ItemPos copies = p.second;
        if (!packingsolver::strictly_lesser(cumulative_area, bin_area))
            break;
        if (area <= 0.0) {
            number_of_items += copies;
            continue;
        }
        ItemPos whole_fit = (ItemPos)((bin_area - cumulative_area) / area);
        if (whole_fit >= copies) {
            number_of_items += copies;
            cumulative_area += copies * area;
        } else {
            number_of_items += whole_fit + 1;
            break;
        }
    }
    return number_of_items;
}

/**
 * Compute the mean number of items in an x (resp. y) section of the (single)
 * bin of the instance: a full-height (resp. full-width) strip as wide (resp.
 * as tall) as the mean item, that is, the height (resp. width) of the bin
 * divided by the mean height (resp. width) of the bounding boxes of the
 * items. Only the copies which are not fixed are counted.
 */
void compute_mean_numbers_of_items_in_sections(
        const Instance& instance,
        double& mean_number_of_items_in_x_section,
        double& mean_number_of_items_in_y_section)
{
    double total_item_width = 0.0;
    double total_item_height = 0.0;
    ItemPos number_of_items = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        ItemPos copies = item_type.copies - item_type.copies_fixed;
        if (copies <= 0)
            continue;
        AxisAlignedBoundingBox aabb = item_type.compute_min_max();
        total_item_width += copies * (aabb.x_max - aabb.x_min);
        total_item_height += copies * (aabb.y_max - aabb.y_min);
        number_of_items += copies;
    }
    mean_number_of_items_in_x_section = 0.0;
    mean_number_of_items_in_y_section = 0.0;
    if (number_of_items == 0)
        return;
    const AxisAlignedBoundingBox& bin_aabb = instance.bin_type(0).aabb_orig;
    mean_number_of_items_in_x_section = (bin_aabb.y_max - bin_aabb.y_min)
        / (total_item_height / number_of_items);
    mean_number_of_items_in_y_section = (bin_aabb.x_max - bin_aabb.x_min)
        / (total_item_width / number_of_items);
}

/**
 * Prove the instance infeasible if an item type doesn't fit in any bin type:
 * with every objective but 'Knapsack', every item must be packed. The
 * infeasible subset is a single copy of this item type.
 *
 * Only uses 'Instance::fits_some_bin', which is a cheap necessary condition.
 */
void optimize_item_types_fit(
        const Instance& instance,
        AlgorithmFormatter& algorithm_formatter)
{
    if (instance.objective() == Objective::Knapsack)
        return;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).copies == 0)
            continue;
        if (!instance.fits_some_bin(item_type_id)) {
            algorithm_formatter.update_is_proven_infeasible({{item_type_id, 1}}, "item fit");
            return;
        }
    }
}

}

packingsolver::irregular::Output packingsolver::irregular::optimize(
        const Instance& instance,
        const OptimizeParameters& parameters)
{
    Output output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    MemoryMonitor memory_monitor(
            parameters.memory_limit_megabytes,
            parameters.timer,
            output.maximum_memory_megabytes,
            algorithm_formatter.end_boolean());
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    optimize_item_types_fit(instance, algorithm_formatter);
    if (output.is_proven_infeasible) {
        algorithm_formatter.end();
        return output;
    }

    // Instance reduction (see 'Reduction'): applied once, upfront,
    // wrapping the whole dispatch logic below uniformly for every
    // algorithm - mirrors 'rectangle::optimize''s own wiring. Gated
    // directly on 'parameters.reduction_parameters.reduce', rather than
    // constructing a 'Reduction' unconditionally and letting its
    // constructor no-op, to skip paying for (and discarding) a full pass
    // building its working representation when disabled.
    // 'reduced_parameters.reduction_parameters.reduce' is set to 'false'
    // below to avoid re-running the reduction recursively on the
    // already-reduced instance.
    if (parameters.reduction_parameters.reduce) {
        ReductionParameters reduction_parameters = parameters.reduction_parameters;
        reduction_parameters.timer = parameters.timer;
        reduction_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        Reduction reduction(instance, reduction_parameters);

        if (reduction.proven_infeasible()) {
            // The reduction alone already proves the instance infeasible (a
            // hard resource of the single bin allows fewer copies of an item
            // type than its mandatory ones): 'reduction.instance()' is not
            // meaningful to solve at all, so skip straight to reporting the
            // answer.
            algorithm_formatter.update_is_proven_infeasible(
                    reduction.infeasible_subset(),
                    "reduction");
            algorithm_formatter.add_algorithm_output("Reduction", output);
            algorithm_formatter.end();
            return output;
        }

        auto report_reduced_output = [&reduction, &algorithm_formatter](
                const irregular::Output& reduced_output)
            {
                algorithm_formatter.update_solution(
                        reduction.unreduce_solution(reduced_output.solution_pool.best()),
                        reduction_label(reduced_output.solution_pool.best_label()));
                // The infeasible subset is unreduced first; then,
                // 'update_bounds' keeps it, since the one of the reduced
                // output has the same number of items.
                if (reduced_output.is_proven_infeasible) {
                    algorithm_formatter.update_is_proven_infeasible(
                            reduction.unreduce_infeasible_subset(
                                reduced_output.infeasible_subset),
                            reduced_output.is_proven_infeasible_label);
                }
                algorithm_formatter.update_bounds(reduced_output);
            };

        OptimizeParameters reduced_parameters = parameters;
        reduced_parameters.verbosity_level = 0;
        reduced_parameters.reduction_parameters.reduce = false;
        // Monitored by this call, which stops it through the end boolean.
        reduced_parameters.memory_limit_megabytes = 0;
        reduced_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        // Forward every solution/bound the recursive solve finds to the
        // original 'algorithm_formatter' as soon as it is found, rather
        // than only once at the very end - this is what lets an anytime
        // run on the reduced instance report live progress (in original-
        // instance coordinates) the same way a direct, unreduced run
        // would.
        reduced_parameters.new_solution_callback = report_reduced_output;
        Output reduced_output = optimize(reduction.instance(), reduced_parameters);
        // Also report the final result explicitly: some sub-solves never
        // call 'new_solution_callback' at all (e.g. nothing improved on
        // the initial empty solution) - this guarantees the answer is
        // still reported once regardless. Harmless to call again since
        // 'update_solution'/'update_bounds' are themselves no-ops for
        // anything that doesn't improve on what is already recorded.
        report_reduced_output(reduced_output);
        algorithm_formatter.add_algorithm_output("Reduction", reduced_output);

        algorithm_formatter.end();
        return output;
    }

    optimize_trivial_bound(instance, algorithm_formatter);

    if (instance.objective() == Objective::BinPacking
            || instance.objective() == Objective::BinPackingWithLeftovers
            || instance.objective() == Objective::Knapsack
            || is_variable_sized_bin_packing(instance.objective())
            || instance.objective() == Objective::Feasibility) {
        optimize_onedimensional_bound(
                instance,
                parameters,
                algorithm_formatter);
    }

    if (instance.number_of_items() == 1
            && instance.number_of_bins() == 1
            && (instance.objective() == Objective::Knapsack
                || instance.objective() == Objective::BinPacking
                || instance.objective() == Objective::Feasibility)) {
        optimize_trivial_single_item(
                instance,
                parameters,
                algorithm_formatter);
    }

    if (algorithm_formatter.end_boolean()) {
        algorithm_formatter.end();
        return output;
    }
    if (parameters.timer.needs_to_end()) {
        algorithm_formatter.end();
        return output;
    }

    // Instances solved as instances of an equivalent objective (see
    // 'equivalent_objective').
    if (optimize_equivalent_objective<Instance, InstanceBuilder, Solution, OptimizeParameters, Output>(
                instance,
                parameters,
                algorithm_formatter,
                [&algorithm_formatter](const Instance& equivalent_instance, const OptimizeParameters& equivalent_parameters)
                {
                    Output equivalent_output = packingsolver::irregular::optimize(equivalent_instance, equivalent_parameters);
                    algorithm_formatter.add_algorithm_output("EquivalentObjective", equivalent_output);
                    return equivalent_output;
                })) {
        algorithm_formatter.end();
        return output;
    }

    // Select algorithms to run.
    double mean_number_of_items_in_bins
        = packingsolver::mean_number_of_items_in_bins(instance);
    bool use_tree_search = parameters.use_tree_search;
    bool use_tree_search_periodic_packing = parameters.use_tree_search_periodic_packing;
    bool use_tree_search_maximal_spaces = parameters.use_tree_search_maximal_spaces;
    bool use_local_search_linear_programming = parameters.use_local_search_linear_programming;
    bool use_local_search_nonlinear_programming = parameters.use_local_search_nonlinear_programming;
    bool use_local_search_direct_trigonometry = parameters.use_local_search_direct_trigonometry;
    bool use_local_search_black_box_optimization = parameters.use_local_search_black_box_optimization;
    bool use_sequential_value_correction = parameters.use_sequential_value_correction;
    bool use_dichotomic_search = parameters.use_dichotomic_search;
    bool use_column_generation = parameters.use_column_generation;
    bool use_milp_raster = parameters.use_milp_raster;
    bool use_benders_decomposition = parameters.use_benders_decomposition;
    bool use_tree_search_relative_positions = parameters.use_tree_search_relative_positions;
    bool use_global_nonlinear_programming = parameters.use_global_nonlinear_programming;
    if (instance.objective() != Objective::Feasibility
            || instance.number_of_bins() != 1) {
        use_global_nonlinear_programming = false;
    }
    // Benders decomposition only supports these objectives.
    if (instance.objective() != Objective::Knapsack
            && instance.objective() != Objective::BinPacking
            && !is_variable_sized_bin_packing(instance.objective())
            && instance.objective() != Objective::Feasibility) {
        use_benders_decomposition = false;
    }
    // With a single bin, the subproblem of a 'Feasibility' instance is the
    // instance itself.
    if (instance.objective() == Objective::Feasibility
            && instance.number_of_bins() <= 1) {
        use_benders_decomposition = false;
    }
    if (instance.number_of_bins() <= 1) {
        // Disable algorithms which are not available for this objective.
        use_sequential_value_correction = false;
        use_dichotomic_search = false;
        use_column_generation = false;
        if (instance.objective() != Objective::Knapsack
                && instance.objective() != Objective::Feasibility) {
            use_milp_raster = false;
        }
        if (instance.objective() == Objective::Knapsack) {
            use_local_search_linear_programming = false;
            use_local_search_nonlinear_programming = false;
        }
        if (instance.objective() != Objective::Feasibility
                && instance.objective() != Objective::OpenDimensionX
                && instance.objective() != Objective::OpenDimensionY) {
            use_tree_search_relative_positions = false;
        }
        // As with more than one bin, the local search (through the
        // sequential feasibility) and the tree searches with periodic
        // packings and with maximal spaces don't support the variable-sized
        // bin packing objectives.
        if (is_variable_sized_bin_packing(instance.objective())) {
            use_local_search_linear_programming = false;
            use_local_search_nonlinear_programming = false;
            use_local_search_direct_trigonometry = false;
            use_local_search_black_box_optimization = false;
            use_tree_search_periodic_packing = false;
            use_tree_search_maximal_spaces = false;
        }
        // Automatic selection.
        if (!use_tree_search
                && !use_benders_decomposition
                && !use_tree_search_relative_positions
                && !use_global_nonlinear_programming
                && !use_tree_search_periodic_packing
                && !use_tree_search_maximal_spaces
                && !use_local_search_linear_programming
                && !use_local_search_nonlinear_programming
                && !use_local_search_direct_trigonometry
                && !use_local_search_black_box_optimization
                && !use_milp_raster) {
            // tree_search_periodic_packing is worth running when the
            // instance is dominated by item types with many copies: either
            // these alone already exceed the bin's free area (so a periodic
            // tiling of them is going to be needed regardless of the other
            // item types), or they make up the entire instance (no other
            // item type contributes any area). The fixed items and the
            // defects are not counted: they leave less area to fill.
            AreaDbl bin_area = bin_free_area(instance);
            AreaDbl high_copies_area = 0.0;
            AreaDbl total_item_area = 0.0;
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {
                const ItemType& item_type = instance.item_type(item_type_id);
                ItemPos copies = item_type.copies - item_type.copies_fixed;
                AreaDbl item_type_area = copies * item_type.space();
                total_item_area += item_type_area;
                if (copies > parameters.periodic_packing_copies_threshold)
                    high_copies_area += item_type_area;
            }
            bool periodic_packing_runnable
                = packingsolver::strictly_greater(high_copies_area, 0.8 * bin_area)
                || packingsolver::strictly_greater(high_copies_area, 0.8 * total_item_area);

            if (is_variable_sized_bin_packing(instance.objective()))
                periodic_packing_runnable = false;
            use_tree_search_periodic_packing = periodic_packing_runnable;
            use_tree_search
                = !periodic_packing_runnable
                || max_number_of_items_in_bin(instance)
                    < parameters.periodic_packing_max_items_threshold;
            // When many items fit in both an x section and a y section of
            // the bin, the number of insertions of a node of
            // 'tree_search' may be large, and its search may then stay
            // shallow: run 'tree_search_maximal_spaces' instead.
            if (use_tree_search
                    && (instance.objective() == Objective::Knapsack
                        || instance.objective() == Objective::Feasibility)) {
                double mean_number_of_items_in_x_section = 0;
                double mean_number_of_items_in_y_section = 0;
                compute_mean_numbers_of_items_in_sections(
                        instance,
                        mean_number_of_items_in_x_section,
                        mean_number_of_items_in_y_section);
                if (mean_number_of_items_in_x_section > parameters.many_items_in_section_threshold
                        && mean_number_of_items_in_y_section > parameters.many_items_in_section_threshold) {
                    use_tree_search = false;
                    use_tree_search_maximal_spaces = true;
                }
            }
            if (instance.objective() != Objective::Knapsack
                    && !is_variable_sized_bin_packing(instance.objective())) {
                use_local_search_direct_trigonometry = true;
            }
            // In 'Exact' mode, also run the algorithms which can prove
            // optimality.
            if (parameters.optimization_mode == OptimizationMode::Exact) {
                if (instance.objective() == Objective::Knapsack)
                    use_benders_decomposition = true;
                if ((instance.objective() == Objective::Feasibility
                            && instance.number_of_bins() == 1)
                        || instance.objective() == Objective::OpenDimensionX
                        || instance.objective() == Objective::OpenDimensionY) {
                    use_tree_search_relative_positions = true;
                }
                // The tree search on relative positions proves nothing with
                // continuous rotations.
                bool continuous_rotations = false;
                for (ItemTypeId item_type_id = 0;
                        item_type_id < instance.number_of_item_types();
                        ++item_type_id) {
                    if (!instance.item_type(item_type_id).has_only_discrete_rotations())
                        continuous_rotations = true;
                }
                if (continuous_rotations
                        && global_nonlinear_programming_supports(instance)) {
                    use_global_nonlinear_programming = true;
                }
            }
        }
    } else if (instance.objective() == Objective::Feasibility) {
        // Disable algorithms which are not available for this objective.
        use_local_search_linear_programming = false;
        use_local_search_nonlinear_programming = false;
        use_dichotomic_search = false;
        use_tree_search_periodic_packing = false;
        use_tree_search_relative_positions = false;
        // Automatic selection.
        if (!use_tree_search
                && !use_local_search_direct_trigonometry
                && !use_local_search_black_box_optimization
                && !use_milp_raster
                && !use_sequential_value_correction
                && !use_column_generation
                && !use_benders_decomposition) {
            if (mean_item_type_copies(instance)
                    > parameters.many_item_type_copies_factor
                    * mean_number_of_items_in_bins) {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    use_column_generation = true;
                }
            } else {
                use_tree_search = true;
                use_column_generation = true;
                use_local_search_direct_trigonometry = true;
            }
        }
    } else if (instance.objective() == Objective::Knapsack) {
        // Disable algorithms which are not available for this objective.
        use_local_search_linear_programming = false;
        use_local_search_nonlinear_programming = false;
        use_dichotomic_search = false;
        use_tree_search_periodic_packing = false;
        use_tree_search_relative_positions = false;
        // Automatic selection.
        if (!use_tree_search
                && !use_benders_decomposition
                && !use_milp_raster
                && !use_sequential_value_correction
                && !use_column_generation) {
            if (mean_item_type_copies(instance)
                    > parameters.many_item_type_copies_factor
                    * mean_number_of_items_in_bins) {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    use_column_generation = true;
                }
            } else {
                use_tree_search = true;
                use_column_generation = true;
            }
        }
    } else if (instance.objective() == Objective::BinPacking
            || instance.objective() == Objective::BinPackingWithLeftovers) {
        // Disable algorithms which are not available for this objective.
        // tree_search_periodic_packing only supports a single bin; here we
        // are in the multi-bin case (it will still be available for the
        // per-bin Knapsack subproblems of sequential_value_correction, via
        // its own recursive optimize() call on a single-bin instance).
        use_tree_search_periodic_packing = false;
        // 'column_generation' doesn't build item-type rows for
        // 'BinPackingWithLeftovers' at all (see 'get_model' in
        // 'algorithms/column_generation.hpp'); for 'BinPacking' with more
        // than one bin type, it instead falls back to its own sequential
        // feasibility scheme (see 'ColumnGenerationParameters::
        // use_sequential_feasibility'), so no restriction is needed there.
        if (instance.objective() == Objective::BinPackingWithLeftovers
                && instance.number_of_bin_types() > 1) {
            use_column_generation = false;
        }
        use_dichotomic_search = false;
        use_milp_raster = false;
        use_tree_search_relative_positions = false;
        // Automatic selection.
        if (!use_tree_search
                && !use_benders_decomposition
                && !use_tree_search_periodic_packing
                && !use_local_search_linear_programming
                && !use_local_search_nonlinear_programming
                && !use_local_search_direct_trigonometry
                && !use_local_search_black_box_optimization
                && !use_milp_raster
                && !use_sequential_value_correction
                && !use_column_generation) {
            if (mean_item_type_copies(instance)
                    > parameters.many_item_type_copies_factor
                    * mean_number_of_items_in_bins) {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    if (instance.objective() == Objective::BinPacking)
                        use_column_generation = true;
                }
            } else {
                use_tree_search = true;
                use_local_search_direct_trigonometry = true;
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    if (instance.objective() == Objective::BinPacking)
                        use_column_generation = true;
                }
            }
            // Without iterations, in the not-anytime modes, the sequential
            // value correction algorithm doesn't run (see
            // 'not_anytime_sequential_value_correction_number_of_iterations'):
            // the tree search and the local search run instead.
            if (use_sequential_value_correction
                    && parameters.optimization_mode != OptimizationMode::Anytime
                    && parameters.optimization_mode != OptimizationMode::Exact
                    && parameters.not_anytime_sequential_value_correction_number_of_iterations == 0) {
                use_sequential_value_correction = false;
                use_tree_search = true;
                use_local_search_direct_trigonometry = true;
            }
        }
    } else if (is_variable_sized_bin_packing(instance.objective())) {
        // Disable algorithms which are not available for this objective.
        use_milp_raster = false;
        use_local_search_linear_programming = false;
        use_local_search_nonlinear_programming = false;
        use_local_search_direct_trigonometry = false;
        use_local_search_black_box_optimization = false;
        use_tree_search_periodic_packing = false;
        use_tree_search_relative_positions = false;
        if (instance.number_of_bin_types() == 1) {
            if (use_dichotomic_search) {
                use_dichotomic_search = false;
                use_tree_search = true;
            }
        } else {
            // The tree search packs the bins in the order of the instance:
            // it ignores the costs and the mandatory bins of the bin types.
            use_tree_search = false;
        }
        // Automatic selection.
        if (!use_tree_search
                && !use_benders_decomposition
                && !use_local_search_linear_programming
                && !use_local_search_nonlinear_programming
                && !use_local_search_direct_trigonometry
                && !use_local_search_black_box_optimization
                && !use_sequential_value_correction
                && !use_dichotomic_search
                && !use_column_generation) {
            if (mean_item_type_copies(instance)
                    > parameters.many_item_type_copies_factor
                    * mean_number_of_items_in_bins) {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    use_column_generation = true;
                }
            } else {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                    if (instance.number_of_bin_types() > 1) {
                        use_dichotomic_search = true;
                    } else {
                        use_tree_search = true;
                    }
                } else {
                    use_sequential_value_correction = true;
                    use_column_generation = true;
                }
            }
        }
    }
    // tree_search_maximal_spaces only supports a single bin.
    if (instance.number_of_bins() > 1)
        use_tree_search_maximal_spaces = false;

    // Run selected algorithms.
    // In 'NotAnytimeDeterministic' mode, algorithms still run in parallel, but
    // each reports to its own algorithm formatter, writing into its own
    // output, instead of the shared 'algorithm_formatter', so that their
    // results can be replayed into it in a fixed, deterministic order once
    // every algorithm has terminated ('run(tasks, ...)' does not guarantee a
    // deterministic finish order). Each algorithm can still stop as soon as
    // its own solution is proven optimal against the bounds already known,
    // which only depends on its own progress.
    // These local formatters share 'local_parameters': silenced (no
    // messages, and no new solution callback, except the one
    // forwarding to the shared formatter, see below), and whose timer
    // also stops on the shared formatter's end boolean (e.g. set by the
    // memory monitor), since the algorithms only add the end boolean of the
    // formatter they report to. A 'unique_ptr' is used since an
    // 'AlgorithmFormatter' is neither copyable nor movable. Only the
    // "Algorithms" section of their JSON output is kept.
    bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
    OptimizeParameters local_parameters = parameters;
    local_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    local_parameters.verbosity_level = 0;
    local_parameters.messages_to_stdout = false;
    local_parameters.messages_path = "";
    local_parameters.messages_streams.clear();
    local_parameters.new_solution_callback = [](const Output&) { };
    // The last bin post-process (see 'optimize_last_bin_post_process') is
    // applied to the best solution of each algorithm, so in that case too,
    // each algorithm reports to its own algorithm formatter. Outside of
    // 'NotAnytimeDeterministic' mode, these local formatters forward every
    // solution and bound to the shared 'algorithm_formatter' as soon as they
    // get it, instead of only at the end.
    bool local = deterministic || post_process_applies(instance, parameters);
    if (local && !deterministic) {
        local_parameters.new_solution_callback = [&algorithm_formatter](const Output& local_output)
        {
            algorithm_formatter.update_solution(
                    local_output.solution_pool.best(),
                    local_output.solution_pool.best_label());
            algorithm_formatter.update_bounds(local_output);
        };
    }
    std::vector<std::unique_ptr<Output>> local_outputs;
    std::vector<std::unique_ptr<AlgorithmFormatter>> local_algorithm_formatters;
    // Return the parameters and the algorithm formatter a new algorithm task
    // should use.
    auto task_context = [&instance, &parameters, &algorithm_formatter, &output,
         local, &local_parameters, &local_outputs, &local_algorithm_formatters]()
        -> std::pair<const OptimizeParameters*, AlgorithmFormatter*>
    {
        if (!local)
            return {&parameters, &algorithm_formatter};
        local_outputs.push_back(std::make_unique<Output>(instance));
        local_outputs.back()->update_bounds(output);
        local_algorithm_formatters.push_back(std::make_unique<AlgorithmFormatter>(
                    instance,
                    local_parameters,
                    *local_outputs.back()));
        return {&local_parameters, local_algorithm_formatters.back().get()};
    };
    std::vector<std::function<void()>> tasks;
    std::forward_list<std::exception_ptr> exception_ptr_list;
    // Tree search.
    if (use_tree_search) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search), optimize_tree_search>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Tree search maximal spaces.
    if (use_tree_search_maximal_spaces) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search_maximal_spaces), optimize_tree_search_maximal_spaces>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Tree search periodic packing.
    if (use_tree_search_periodic_packing) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search_periodic_packing), optimize_tree_search_periodic_packing>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // MILP raster.
    if (use_milp_raster) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_milp_raster), optimize_milp_raster>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Local search (linear programming engine).
    if (use_local_search_linear_programming) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_local_search_linear_programming), optimize_local_search_linear_programming>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Local search (nonlinear programming engine).
    if (use_local_search_nonlinear_programming) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_local_search_nonlinear_programming), optimize_local_search_nonlinear_programming>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Local search (black-box optimization engine).
    if (use_local_search_black_box_optimization) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_local_search_black_box_optimization), optimize_local_search_black_box_optimization>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Local search (direct trigonometry engine).
    if (use_local_search_direct_trigonometry) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_local_search_direct_trigonometry), optimize_local_search_direct_trigonometry>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Sequential value correction.
    if (use_sequential_value_correction) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_sequential_value_correction), optimize_sequential_value_correction>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Dichotomic search.
    if (use_dichotomic_search) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_dichotomic_search), optimize_dichotomic_search>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Column generation.
    if (use_column_generation) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_column_generation), optimize_column_generation>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Benders decomposition.
    if (use_benders_decomposition) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_benders_decomposition), optimize_benders_decomposition>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Tree search on relative positions.
    if (use_tree_search_relative_positions) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search_relative_positions), optimize_tree_search_relative_positions>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Global nonlinear programming.
    if (use_global_nonlinear_programming) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_global_nonlinear_programming), optimize_global_nonlinear_programming>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    run(tasks, algorithm_formatter, parameters);
    for (std::exception_ptr exception_ptr: exception_ptr_list)
        if (exception_ptr)
            std::rethrow_exception(exception_ptr);

    // Replay the solutions and bounds found by each algorithm in a fixed,
    // deterministic order (registration order), instead of the
    // (non-deterministic) order in which the algorithms actually finished.
    if (deterministic) {
        for (const auto& local_output: local_outputs) {
            algorithm_formatter.update_solution(
                    local_output->solution_pool.best(),
                    local_output->solution_pool.best_label());
            algorithm_formatter.update_bounds(*local_output);
            algorithm_formatter.add_algorithm_outputs(*local_output);
        }
    }

    // Last bin post-process, on the best solution of each algorithm, and on
    // the best solution overall if it doesn't come from one of them (e.g.
    // found before running them). The best solution is copied since the
    // post-process may replace it.
    if (post_process_applies(instance, parameters)) {
        Solution solution_best = output.solution_pool.best();
        bool solution_best_found_by_an_algorithm = false;
        for (const auto& local_output: local_outputs) {
            const Solution& local_solution = local_output->solution_pool.best();
            if (!(local_solution < solution_best))
                solution_best_found_by_an_algorithm = true;
            optimize_last_bin_post_process(
                    instance,
                    parameters,
                    local_solution,
                    algorithm_formatter);
        }
        if (!solution_best_found_by_an_algorithm) {
            optimize_last_bin_post_process(
                    instance,
                    parameters,
                    solution_best,
                    algorithm_formatter);
        }
    }

    // Other bins post-process, on the best solution overall.
    optimize_other_bins_post_process(
            instance,
            parameters,
            output.solution_pool.best(),
            algorithm_formatter);

    algorithm_formatter.end();
    return output;
}
