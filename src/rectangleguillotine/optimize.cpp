#include "packingsolver/rectangleguillotine/optimize.hpp"

#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "rectangleguillotine/tree_search.hpp"
#include "rectangleguillotine/tree_search_maximal_spaces.hpp"
#include "rectangleguillotine/column_generation_strips.hpp"
#include "rectangleguillotine/sequential_strips_onedimensional.hpp"
#include "rectangleguillotine/tree_search_hypergraph_infinite_copies.hpp"
#include "rectangleguillotine/tree_search_hypergraph.hpp"
#include "rectangleguillotine/milp_three_spaces.hpp"
#include "rectangleguillotine/milp_two_staged.hpp"
#include "rectangleguillotine/benders_decomposition.hpp"
#include "rectangle/dual_feasible_functions.hpp"
#include "packingsolver/rectangle/instance_builder.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "onedimensional/scaled_relaxation.hpp"
#include "onedimensional/trivial_bound.hpp"
#include "algorithms/dichotomic_search.hpp"
#include "algorithms/sequential_value_correction.hpp"
#include "algorithms/equivalent_objective.hpp"
#include "algorithms/column_generation.hpp"
#include "algorithms/thread_pool.hpp"

#include <atomic>
#include <memory>


using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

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
        Area total_capacity = 0;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            const BinType& bin_type = instance.bin_type(bin_type_id);
            total_capacity += bin_type.area() * bin_type.copies;
        }
        std::vector<ItemTypeId> sorted_item_types(instance.number_of_item_types());
        std::iota(sorted_item_types.begin(), sorted_item_types.end(), 0);
        std::sort(
                sorted_item_types.begin(),
                sorted_item_types.end(),
                [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2) -> bool
                {
                    const ItemType& item_type_1 = instance.item_type(item_type_id_1);
                    const ItemType& item_type_2 = instance.item_type(item_type_id_2);
                    return item_type_1.profit * item_type_2.area()
                        > item_type_2.profit * item_type_1.area();
                });
        Profit bound = 0.0;
        Area remaining_capacity = total_capacity;
        for (ItemTypeId item_type_id: sorted_item_types) {
            if (remaining_capacity <= 0)
                break;
            const ItemType& item_type = instance.item_type(item_type_id);
            if (item_type.area() <= 0)
                continue;
            Area item_total_area = item_type.area() * item_type.copies;
            if (item_total_area <= remaining_capacity) {
                bound += item_type.profit * item_type.copies;
                remaining_capacity -= item_total_area;
            } else {
                bound += item_type.profit
                    * ((double)remaining_capacity / item_type.area());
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
        // bin/item types), so useful when there are too many (small) items
        // for the more expensive dual feasible functions bound to run.
        Area remaining_item_area = instance.item_area();
        BinPos bound = 0;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            if (remaining_item_area <= 0)
                break;
            const BinType& bin_type = instance.bin_type(bin_type_id);
            if (bin_type.area() <= 0)
                continue;
            BinPos bins_needed = (BinPos)((remaining_item_area + bin_type.area() - 1) / bin_type.area());
            BinPos bins_used = std::min(bins_needed, bin_type.copies);
            bound += bins_used;
            remaining_item_area -= bins_used * bin_type.area();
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
    // the bin.
    // Item-based bound: the open dimension cannot be smaller than the
    // smallest extent an item can have in that direction (accounting for
    // whether it may be rotated), for the item requiring the most space in
    // that direction.
    const auto& bin_type = instance.bin_type(0);
    Length fixed_dimension = (instance.objective() == Objective::OpenDimensionX)?
        bin_type.rect.h:
        bin_type.rect.w;
    Length bound = (fixed_dimension > 0)?
        (Length)((instance.item_area() + fixed_dimension - 1) / fixed_dimension):
        0;

    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        Length item_min_extent = (instance.objective() == Objective::OpenDimensionX)?
            item_type.rect.w:
            item_type.rect.h;
        if (!item_type.oriented) {
            item_min_extent = std::min(
                    item_min_extent,
                    (instance.objective() == Objective::OpenDimensionX)?
                        item_type.rect.h:
                        item_type.rect.w);
        }
        bound = std::max(bound, item_min_extent);
    }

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
    // Relax the instance to 1D, keeping only bin/item areas: any solution of
    // the original instance is also a solution of this relaxation (with the
    // same cost), so the bound the onedimensional solver finds for it
    // (which runs the same dichotomic search) is a valid lower bound here.
    onedimensional::InstanceBuilder onedim_instance_builder;
    onedim_instance_builder.set_objective(onedimensional_subproblem_objective(instance.objective()));
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        BinTypeId onedim_bin_type_id = onedim_instance_builder.add_bin_type(bin_type.area());
        onedim_instance_builder.set_bin_type_cost(onedim_bin_type_id, bin_type.cost);
        onedim_instance_builder.set_bin_type_copies(onedim_bin_type_id, bin_type.copies);
        onedim_instance_builder.set_bin_type_copies_min(onedim_bin_type_id, bin_type.copies_min);
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        if (item_type.area() <= 0)
            continue;
        ItemTypeId onedim_item_type_id = onedim_instance_builder.add_item_type(item_type.area());
        onedim_instance_builder.set_item_type_profit(onedim_item_type_id, item_type.profit);
        onedim_instance_builder.set_item_type_copies(onedim_item_type_id, item_type.copies);
    }
    onedimensional::Instance onedim_instance = onedim_instance_builder.build();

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
    // is the instance.
    if (onedim_output.is_proven_infeasible)
        algorithm_formatter.update_is_proven_infeasible(
                prefix_label("1D", onedim_output.is_proven_infeasible_label));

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

void optimize_dual_feasible_functions(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    rectangle::InstanceBuilder rectangle_instance_builder;
    rectangle_instance_builder.set_objective(instance.objective());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        BinType bin_type = instance.bin_type(bin_type_id);
        BinTypeId rectangle_bin_type_id = rectangle_instance_builder.add_bin_type(
                bin_type.rect.w,
                bin_type.rect.h);
        rectangle_instance_builder.set_bin_type_cost(
                rectangle_bin_type_id,
                bin_type.cost);
        rectangle_instance_builder.set_bin_type_copies(
                rectangle_bin_type_id,
                bin_type.copies);
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        ItemType item_type = instance.item_type(item_type_id);
        ItemTypeId rectangle_item_type_id = rectangle_instance_builder.add_item_type(
                item_type.rect.w,
                item_type.rect.h,
                item_type.oriented);
        rectangle_instance_builder.set_item_type_profit(
                rectangle_item_type_id,
                item_type.profit);
        rectangle_instance_builder.set_item_type_copies(
                rectangle_item_type_id,
                item_type.copies);
    }
    rectangle::Instance rectangle_instance = rectangle_instance_builder.build();

    rectangle::DualFeasibleFunctionsParameters dff_parameters;
    dff_parameters.verbosity_level = 0;
    dff_parameters.timer = parameters.timer;
    dff_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    dff_parameters.new_solution_callback
        = [&algorithm_formatter](
                const rectangle::Output& dff_output)
        {
            if (dff_output.is_proven_infeasible) {
                algorithm_formatter.update_is_proven_infeasible(
                        prefix_label("DFF", dff_output.is_proven_infeasible_label));
            } else {
                algorithm_formatter.update_bin_packing_bound(
                        dff_output.bin_packing_bound,
                        prefix_label("DFF", dff_output.bin_packing_bound_label));
            }
        };
    algorithm_formatter.add_algorithm_output(
            "DualFeasibleFunctions",
            rectangle::dual_feasible_functions(rectangle_instance, dff_parameters));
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
    ts_parameters.growth_factors = parameters.tree_search_growth_factors;
    ts_parameters.not_anytime_tree_search_queue_size = parameters.not_anytime_tree_search_queue_size;
    ts_parameters.json_search_tree_path = parameters.json_search_tree_path;
    ts_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ts_output)
    {
        algorithm_formatter.update_solution(ts_output.solution_pool.best(), "TS " + ts_output.solution_pool.best_label());
        algorithm_formatter.update_bounds(ts_output, "TS");
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearch",
            tree_search(instance, ts_parameters));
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
    ts_ms_parameters.not_anytime_tree_search_queue_size = parameters.not_anytime_tree_search_maximal_spaces_queue_size;
    ts_ms_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ts_output)
    {
        algorithm_formatter.update_solution(ts_output.solution_pool.best(), "TSMS " + ts_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchMaximalSpaces",
            tree_search_maximal_spaces(instance, ts_ms_parameters));
}

void optimize_tree_search_hypergraph_infinite_copies(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchHypergraphInfiniteCopiesParameters tsh_ic_parameters;
    tsh_ic_parameters.verbosity_level = 0;
    tsh_ic_parameters.timer = parameters.timer;
    tsh_ic_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    if (parameters.optimization_mode != OptimizationMode::Anytime
            && parameters.optimization_mode != OptimizationMode::Exact) {
        tsh_ic_parameters.maximum_array_size
            = parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size;
    }
    tsh_ic_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(
                ps_output.solution_pool.best(),
                "TSHIC");
        algorithm_formatter.update_bounds(ps_output, "TSHIC");
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchHypergraphInfiniteCopies",
            tree_search_hypergraph_infinite_copies(instance, tsh_ic_parameters));
}

void optimize_benders_decomposition(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    BendersDecompositionParameters bd_parameters;
    bd_parameters.verbosity_level = 0;
    bd_parameters.timer = parameters.timer;
    bd_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    bd_parameters.optimization_mode = parameters.optimization_mode;
    bd_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    bd_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        const BendersDecompositionOutput& psbd_output
            = static_cast<const BendersDecompositionOutput&>(ps_output);
        std::stringstream ss;
        ss << "BD " << psbd_output.number_of_iterations;
        algorithm_formatter.update_solution(psbd_output.solution_pool.best(), ss.str());
        algorithm_formatter.update_bounds(psbd_output, "BD");
    };
    algorithm_formatter.add_algorithm_output(
            "BendersDecomposition",
            benders_decomposition(instance, bd_parameters));
}

void optimize_tree_search_hypergraph(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    TreeSearchHypergraphParameters tsh_parameters;
    tsh_parameters.verbosity_level = 0;
    tsh_parameters.timer = parameters.timer;
    tsh_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    tsh_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    tsh_parameters.start_at_knapsack_goal = parameters.tree_search_hypergraph_start_at_knapsack_goal;
    tsh_parameters.use_widening = parameters.tree_search_hypergraph_use_widening;
    // In 'Exact' mode, the other searches are needed for the proofs: the
    // widening searches run in parallel, without delaying them.
    tsh_parameters.parallel_widening = (parameters.optimization_mode == OptimizationMode::Exact);
    if (parameters.optimization_mode != OptimizationMode::Anytime
            && parameters.optimization_mode != OptimizationMode::Exact
            && parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item >= 0) {
        tsh_parameters.maximum_number_of_operations
            = parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item
            * tree_search_hypergraph_number_of_items(instance);
    }
    tsh_parameters.best_known_profit = [&algorithm_formatter]()
    {
        return algorithm_formatter.best_solution_profit();
    };
    tsh_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(
                ps_output.solution_pool.best(),
                "TSH " + ps_output.solution_pool.best_label());
        algorithm_formatter.update_bounds(ps_output, "TSH");
    };
    algorithm_formatter.add_algorithm_output(
            "TreeSearchHypergraph",
            tree_search_hypergraph(instance, tsh_parameters));
}

void optimize_milp_three_spaces(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    MilpThreeSpacesParameters milp_parameters;
    milp_parameters.verbosity_level = 0;
    milp_parameters.timer = parameters.timer;
    milp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    milp_parameters.optimization_mode = parameters.optimization_mode;
    milp_parameters.disable_heuristics = parameters.milp_three_spaces_disable_heuristics;
    if (!parameters.milp_logs_prefix.empty())
        milp_parameters.milp_logs_prefix = parameters.milp_logs_prefix + "_milp_three_spaces";
    milp_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(
                ps_output.solution_pool.best(),
                ps_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "MilpThreeSpaces",
            milp_three_spaces(instance, milp_parameters));
}

void optimize_milp_two_staged(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    MilpTwoStagedParameters milp_parameters;
    milp_parameters.verbosity_level = 0;
    milp_parameters.timer = parameters.timer;
    milp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    milp_parameters.optimization_mode = parameters.optimization_mode;
    milp_parameters.disable_heuristics = parameters.milp_two_staged_disable_heuristics;
    if (!parameters.milp_logs_prefix.empty())
        milp_parameters.milp_logs_prefix = parameters.milp_logs_prefix + "_milp_two_staged";
    milp_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(
                ps_output.solution_pool.best(),
                ps_output.solution_pool.best_label());
    };
    rectangleguillotine::Output milp_output = milp_two_staged(instance, milp_parameters);
    algorithm_formatter.add_algorithm_output("MilpTwoStaged", milp_output);
    algorithm_formatter.update_bounds(milp_output);
}

void optimize_column_generation_strips(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    ColumnGenerationStripsParameters cg_parameters;
    cg_parameters.verbosity_level = 0;
    cg_parameters.timer = parameters.timer;
    cg_parameters.linear_programming_solver_name
        = parameters.linear_programming_solver_name;
    cg_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    cg_parameters.optimization_mode = parameters.optimization_mode;
    cg_parameters.automatic_stop_factor
        = parameters.not_anytime_column_generation_strips_automatic_stop_factor;
    cg_parameters.automatic_stop_minimum_number_of_nodes
        = parameters.not_anytime_column_generation_strips_automatic_stop_minimum_number_of_nodes;
    cg_parameters.use_cutting_planes = (parameters.column_generation_strips_use_cutting_planes)?
        columngenerationsolver::Activation::Always:
        columngenerationsolver::Activation::Never;
    cg_parameters.new_solution_callback = [&instance, &algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        const ColumnGenerationStripsOutput& pscg_output
            = static_cast<const ColumnGenerationStripsOutput&>(ps_output);
        algorithm_formatter.update_solution(
                pscg_output.solution_pool.best(),
                "CGS " + pscg_output.solution_pool.best_label());
        if (instance.objective() == Objective::Knapsack) {
            algorithm_formatter.update_knapsack_bound(
                    ps_output.knapsack_bound,
                    prefix_label("CGS", ps_output.knapsack_bound_label));
        } else if (instance.objective() == Objective::OpenDimensionX) {
            algorithm_formatter.update_open_dimension_x_bound(
                    ps_output.open_dimension_x_bound,
                    prefix_label("CGS", ps_output.open_dimension_x_bound_label));
        } else if (instance.objective() == Objective::OpenDimensionY) {
            algorithm_formatter.update_open_dimension_y_bound(
                    ps_output.open_dimension_y_bound,
                    prefix_label("CGS", ps_output.open_dimension_y_bound_label));
        }
    };
    algorithm_formatter.add_algorithm_output(
            "ColumnGenerationStrips",
            column_generation_strips(instance, cg_parameters));
}

void optimize_sequential_strips_onedimensional(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    SequentialStripsOnedimensionalParameters sso_parameters;
    sso_parameters.verbosity_level = 0;
    sso_parameters.timer = parameters.timer;
    sso_parameters.linear_programming_solver_name
        = parameters.linear_programming_solver_name;
    sso_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    sso_parameters.optimization_mode = parameters.optimization_mode;
    sso_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(
                ps_output.solution_pool.best(),
                "SSO " + ps_output.solution_pool.best_label());
    };
    algorithm_formatter.add_algorithm_output(
            "SequentialStripsOnedimensional",
            sequential_strips_onedimensional(instance, sso_parameters));
}

/**
 * Return true iff the tree search maximal spaces supports the parameters of
 * 'instance'.
 */
bool tree_search_maximal_spaces_supported(
        const Instance& instance)
{
    return instance.number_of_stages_unlimited()
        && instance.number_of_defects() == 0
        && instance.number_of_non_empty_stacks() == instance.number_of_item_types()
        && instance.parameters().minimum_waste_length == 0
        && instance.parameters().minimum_distance_1_cuts == 0
        && instance.parameters().maximum_distance_1_cuts == -1
        && instance.parameters().minimum_distance_2_cuts == 0
        && instance.parameters().maximum_distance_2_cuts == -1
        && instance.parameters().maximum_number_1_cuts == -1
        && instance.parameters().maximum_number_2_cuts == -1;
}

/**
 * Return true iff the automatic algorithm selection may select the column
 * generation strips for 'instance'.
 */
bool column_generation_strips_supported(
        const Instance& instance)
{
    return (instance.objective() == Objective::Knapsack
            || instance.objective() == Objective::OpenDimensionX
            || instance.objective() == Objective::OpenDimensionY)
        && (instance.parameters().number_of_stages <= 2
            || instance.parameters().number_of_stages == 3 && instance.parameters().cut_type == CutType::Homogenous)
        && instance.number_of_defects() == 0
        && instance.number_of_non_empty_stacks() == instance.number_of_item_types()
        && instance.parameters().minimum_waste_length == 0
        && instance.parameters().maximum_number_1_cuts == -1
        && instance.parameters().maximum_number_2_cuts == -1
        // 'column_generation_strips''s pricing solver
        // (ColumnGenerationPricingSolver::solve_pricing) falls
        // back to 'generate_lower_stage_patterns' whenever
        // rotation is allowed (!all_item_types_oriented())
        // for these exact (number_of_stages, cut_type)
        // combinations. That fallback issues a full recursive
        // 'column_generation_strips' call - its own
        // from-scratch limited discrepancy search - per
        // candidate first-level strip width, at every node
        // where the cheap pattern generators
        // (generate_1e/1n/1ro/2ho_patterns) found no improving
        // column, and dominates run time (see issue #522) -
        // don't default into it.
        && !(instance.parameters().number_of_stages == 3
                && instance.parameters().cut_type == CutType::Homogenous
                && !instance.all_item_types_oriented())
        && !(instance.parameters().number_of_stages == 2
                && instance.parameters().cut_type == CutType::Roadef2018
                && !instance.all_item_types_oriented());
}

/**
 * Return true iff the tree search hypergraph infinite copies supports
 * 'instance': a knapsack with a single bin, not too large, without defects,
 * stacks, minimum waste length, distances between cuts and maximum numbers of
 * cuts, and, with a limited number of stages, with the 'NonExact', 'Exact' or
 * 'Homogenous' cut type.
 */
bool tree_search_hypergraph_infinite_copies_supported(
        const Instance& instance,
        const OptimizeParameters& parameters)
{
    if (instance.objective() != Objective::Knapsack
            || instance.number_of_bins() != 1) {
        return false;
    }
    Area bin_area = 0;
    if (instance.number_of_bin_types() == 1) {
        const BinType& bin_type = instance.bin_type(0);
        bin_area = (Area)(bin_type.rect.w - bin_type.left_trim - bin_type.right_trim)
            * (bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim);
    }
    return bin_area <= parameters.tree_search_hypergraph_infinite_copies_maximum_bin_area
        && instance.number_of_defects() == 0
        && instance.number_of_non_empty_stacks() == instance.number_of_item_types()
        && instance.parameters().minimum_waste_length == 0
        && instance.parameters().minimum_distance_1_cuts == 0
        && instance.parameters().maximum_distance_1_cuts == -1
        && instance.parameters().minimum_distance_2_cuts == 0
        && instance.parameters().maximum_distance_2_cuts == -1
        && instance.parameters().maximum_number_1_cuts == -1
        && instance.parameters().maximum_number_2_cuts == -1
        && (instance.number_of_stages_unlimited()
            || instance.parameters().cut_type == CutType::NonExact
            || instance.parameters().cut_type == CutType::Exact
            || instance.parameters().cut_type == CutType::Homogenous);
}

/**
 * Return true iff the item types of 'instance' have "high" numbers of copies:
 * more, on average, than 'many_item_type_copies_factor' times the mean number
 * of items in a bin (see 'mean_number_of_items_in_bins').
 */
bool many_item_type_copies(
        const Instance& instance,
        const OptimizeParameters& parameters)
{
    return mean_item_type_copies(instance)
        > parameters.many_item_type_copies_factor
        * mean_number_of_items_in_bins(instance);
}

/**
 * Return true iff each item type of 'instance' has enough copies to fill its
 * largest bin alone: the item types are all "infinite" for the tree search
 * hypergraph infinite copies, whose dynamic programs then satisfy their
 * copies.
 */
bool all_item_types_fill_a_bin(const Instance& instance)
{
    double bin_space = largest_bin_space(instance);
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        if (item_type.copies * item_type.space() < bin_space)
            return false;
    }
    return true;
}

/**
 * Compute the blocks of the tree search maximal spaces of 'instance' if this
 * algorithm may solve its sub-instances, so that they are computed once for
 * all the subproblems of the algorithms which solve sub-instances, instead
 * of once per subproblem (see 'Instance::get_blocks').
 */
void request_blocks(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    if (!tree_search_maximal_spaces_supported(instance))
        return;
    optimizationtools::Timer blocks_timer = parameters.timer;
    blocks_timer.add_end_boolean(&algorithm_formatter.end_boolean());
    instance.get_blocks(blocks_timer);
}

void optimize_sequential_value_correction(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    request_blocks(instance, parameters, algorithm_formatter);
    bool anytime = (parameters.optimization_mode == OptimizationMode::Anytime
            || parameters.optimization_mode == OptimizationMode::Exact);
    // In anytime mode, the effort of each algorithm of the subproblems is
    // multiplied by a growth factor, which doubles each time correcting the
    // profits can't improve the solution anymore: the queue sizes of the tree
    // searches start at 1, and the efforts of the tree search hypergraph
    // algorithms at their not-anytime values.
    // The column generation strips and the tree search hypergraph algorithms
    // only run once the queue size of the tree search reaches
    // 'sequential_value_correction_column_generation_strips_minimum_queue_size'
    // and
    // 'sequential_value_correction_tree_search_hypergraph_minimum_queue_size'
    // (see 'set_anytime_efforts' below): before, a single run takes much
    // longer than the tree search, which finds solutions as good. The tree
    // search hypergraph also prunes less, without a good solution of the
    // other algorithms to start from. The tree search hypergraph infinite
    // copies only runs once the queue size reaches
    // 'sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size',
    // and the other algorithms then still run after it.
    Counter growth_factor = 1;
    NodeId queue_size = 1;
    NodeId queue_size_ms = 1;
    double column_generation_strips_automatic_stop_factor = 0;
    Counter column_generation_strips_automatic_stop_minimum_number_of_nodes = 0;
    Counter tree_search_hypergraph_number_of_operations_per_item
        = parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item;
    Counter tree_search_hypergraph_infinite_copies_maximum_array_size
        = parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size;
    auto set_anytime_efforts = [&parameters,
         &growth_factor,
         &queue_size,
         &queue_size_ms,
         &column_generation_strips_automatic_stop_factor,
         &tree_search_hypergraph_number_of_operations_per_item,
         &tree_search_hypergraph_infinite_copies_maximum_array_size]()
    {
        queue_size = growth_factor;
        queue_size_ms = growth_factor;
        // The automatic stop factor starts at 1, without minimum number of
        // nodes (the limited discrepancy search stops after its first dive),
        // and then grows as the queue size.
        column_generation_strips_automatic_stop_factor = 0;
        if (queue_size >= parameters.sequential_value_correction_column_generation_strips_minimum_queue_size) {
            column_generation_strips_automatic_stop_factor
                = (double)queue_size
                / parameters.sequential_value_correction_column_generation_strips_minimum_queue_size;
        }
        // A negative value means no maximum.
        if (parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item >= 0) {
            tree_search_hypergraph_number_of_operations_per_item = 0;
            if (queue_size >= parameters.sequential_value_correction_tree_search_hypergraph_minimum_queue_size) {
                tree_search_hypergraph_number_of_operations_per_item
                    = parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item
                    * growth_factor;
            }
        }
        // The maximum array size starts at its not-anytime value, and then
        // grows as the queue size.
        tree_search_hypergraph_infinite_copies_maximum_array_size = 0;
        if (queue_size >= parameters.sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size) {
            tree_search_hypergraph_infinite_copies_maximum_array_size
                = parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size;
            if (parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size >= 0) {
                tree_search_hypergraph_infinite_copies_maximum_array_size
                    *= queue_size
                    / parameters.sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size;
            }
        }
    };
    if (anytime) {
        set_anytime_efforts();
    } else {
        queue_size = parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size;
        queue_size_ms = parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size;
        column_generation_strips_automatic_stop_factor
            = parameters.not_anytime_column_generation_strips_automatic_stop_factor;
        column_generation_strips_automatic_stop_minimum_number_of_nodes
            = parameters.not_anytime_column_generation_strips_automatic_stop_minimum_number_of_nodes;
    }

    SequentialValueCorrectionFunction<Instance, rectangleguillotine::Output> kp_solve
        = [&algorithm_formatter, &parameters,
        &queue_size,
        &queue_size_ms,
        &column_generation_strips_automatic_stop_factor,
        &column_generation_strips_automatic_stop_minimum_number_of_nodes,
        &tree_search_hypergraph_number_of_operations_per_item,
        &tree_search_hypergraph_infinite_copies_maximum_array_size](const Instance& kp_instance)
        {
            OptimizeParameters kp_parameters;
            kp_parameters.verbosity_level = 0;
            kp_parameters.timer = parameters.timer;
            kp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            kp_parameters.optimization_mode
                = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                OptimizationMode::NotAnytimeSequential:
                OptimizationMode::NotAnytimeDeterministic;
            kp_parameters.not_anytime_tree_search_queue_size = queue_size;
            kp_parameters.not_anytime_tree_search_maximal_spaces_queue_size = queue_size_ms;
            kp_parameters.not_anytime_column_generation_strips_automatic_stop_factor
                = column_generation_strips_automatic_stop_factor;
            kp_parameters.not_anytime_column_generation_strips_automatic_stop_minimum_number_of_nodes
                = column_generation_strips_automatic_stop_minimum_number_of_nodes;
            kp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
            kp_parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item
                = tree_search_hypergraph_number_of_operations_per_item;
            kp_parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size
                = tree_search_hypergraph_infinite_copies_maximum_array_size;
            auto kp_output = optimize(kp_instance, kp_parameters);
            return kp_output;
        };
    SequentialValueCorrectionParameters<Instance, Solution, rectangleguillotine::Output> svc_parameters;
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
            &growth_factor,
            &set_anytime_efforts]()
            {
                growth_factor = std::max(
                        growth_factor + 1,
                        (Counter)(growth_factor * 2));
                set_anytime_efforts();
                return true;
            };
    } else {
        svc_parameters.maximum_number_of_iterations
            = parameters.not_anytime_sequential_value_correction_number_of_iterations;
        // Stopping only ends the search, it doesn't increase the effort.
        svc_parameters.maximum_number_of_iterations_without_improvement = -1;
    }
    svc_parameters.new_solution_callback = [&algorithm_formatter, &queue_size](
            const rectangleguillotine::Output& ps_output)
    {
        const SequentialValueCorrectionOutput<Instance, Solution, rectangleguillotine::Output>& pssvc_output
            = static_cast<const SequentialValueCorrectionOutput<Instance, Solution, rectangleguillotine::Output>&>(ps_output);
        std::stringstream ss;
        ss << "SVC q " << queue_size << " it " << pssvc_output.number_of_iterations;
        algorithm_formatter.update_solution(pssvc_output.solution_pool.best(), ss.str());
    };
    algorithm_formatter.add_algorithm_output(
            "SequentialValueCorrection",
            sequential_value_correction<Instance, InstanceBuilder, Solution, AlgorithmFormatter, rectangleguillotine::Output>(instance, kp_solve, svc_parameters));
}

void optimize_dichotomic_search(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    double waste_percentage_upper_bound = std::numeric_limits<double>::infinity();
    for (Counter queue_size = 1;;) {

        if (parameters.optimization_mode != OptimizationMode::Anytime
                && parameters.optimization_mode != OptimizationMode::Exact)
            queue_size = parameters.not_anytime_dichotomic_search_subproblem_tree_search_queue_size;

        DichotomicSearchFunction<Instance, Solution> bpp_solve
            = [&algorithm_formatter, &parameters, &queue_size](const Instance& bpp_instance)
            {
                OptimizeParameters bpp_parameters;
                bpp_parameters.verbosity_level = 0;
                bpp_parameters.timer = parameters.timer;
                bpp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
                bpp_parameters.optimization_mode
                    = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                    OptimizationMode::NotAnytimeSequential:
                    OptimizationMode::NotAnytimeDeterministic;
                bpp_parameters.use_tree_search = true;
                bpp_parameters.not_anytime_tree_search_queue_size = queue_size;
                bpp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
                auto bpp_output = optimize(bpp_instance, bpp_parameters);
                return bpp_output.solution_pool;
            };
        DichotomicSearchParameters<Instance, Solution, rectangleguillotine::Output> ds_parameters;
        ds_parameters.verbosity_level = 0;
        ds_parameters.timer = parameters.timer;
        ds_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        ds_parameters.initial_waste_percentage_upper_bound = waste_percentage_upper_bound;
        ds_parameters.new_solution_callback = [
            &algorithm_formatter, &queue_size](
                    const rectangleguillotine::Output& ps_output)
            {
                const DichotomicSearchOutput<Instance, Solution, rectangleguillotine::Output>& psds_output
                    = static_cast<const DichotomicSearchOutput<Instance, Solution, rectangleguillotine::Output>&>(ps_output);
                std::stringstream ss;
                ss << "DS q " << queue_size
                    << " w " << psds_output.waste_percentage;
                algorithm_formatter.update_solution(psds_output.solution_pool.best(), ss.str());
            };
        auto ds_output = dichotomic_search<Instance, InstanceBuilder, Solution, AlgorithmFormatter, rectangleguillotine::Output>(instance, bpp_solve, ds_parameters);
        algorithm_formatter.add_algorithm_output("DichotomicSearch", ds_output);

        // Check end.
        if (algorithm_formatter.end_boolean())
            break;
        if (parameters.timer.needs_to_end())
            break;

        if (parameters.optimization_mode != OptimizationMode::Anytime
                && parameters.optimization_mode != OptimizationMode::Exact)
            break;

        queue_size = std::max(
                queue_size + 1,
                (NodeId)(queue_size * 2));
        waste_percentage_upper_bound = ds_output.waste_percentage_upper_bound;
    }
}

void optimize_single_bin_feasibility(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    // The feasibility instance with the first bin only: its solutions are
    // solutions with a single bin, and its infeasibility proves the bound 2.
    Instance sub_instance = build_sequential_feasibility_sub_instance<Instance, InstanceBuilder>(
            instance, 1);

    OptimizeParameters sub_parameters;
    sub_parameters.verbosity_level = 0;
    sub_parameters.timer = parameters.timer;
    sub_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    sub_parameters.optimization_mode = parameters.optimization_mode;
    sub_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    // The single bin solutions are often close to perfect fillings of the
    // bin: the widening searches of the tree search hypergraph find them
    // much faster than its search with all the items (see
    // 'TreeSearchHypergraphParameters::use_widening').
    sub_parameters.tree_search_hypergraph_use_widening = true;
    sub_parameters.new_solution_callback = [&instance, &algorithm_formatter](
            const rectangleguillotine::Output& sub_output)
    {
        if (!sub_output.solution_pool.best().feasible())
            return;
        Solution solution(instance);
        solution.append_bins(packingsolver::enforce_bin_type_order(sub_output.solution_pool.best()), {}, {});
        algorithm_formatter.update_solution(
                solution,
                prefix_label("SB", sub_output.solution_pool.best_label()));
    };
    auto sub_output = optimize(sub_instance, sub_parameters);
    algorithm_formatter.add_algorithm_output("SingleBinFeasibility", sub_output);
    if (sub_output.is_proven_infeasible) {
        algorithm_formatter.update_bin_packing_bound(
                2,
                prefix_label("SB", sub_output.is_proven_infeasible_label));
    }
}

void optimize_column_generation(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter,
        BinPos lower_bound)
{
    request_blocks(instance, parameters, algorithm_formatter);
    // Number of the next exported instance of a 'PricingType::Dual' call
    // (see 'Parameters::dual_pricing_instances_prefix').
    std::shared_ptr<std::atomic<Counter>> dual_pricing_instance_number
        = std::make_shared<std::atomic<Counter>>(0);
    // With "high" numbers of copies, the pricing subproblems are knapsacks
    // with "high" numbers of copies too, at least at the root node: their
    // remaining copies decrease as the columns are fixed, in the other nodes.
    bool instance_many_item_type_copies = many_item_type_copies(instance, parameters);
    bool instance_all_item_types_fill_a_bin = all_item_types_fill_a_bin(instance);
    ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, rectangleguillotine::Output> pricing_function
        = [&algorithm_formatter,
            &parameters,
            dual_pricing_instance_number,
            instance_many_item_type_copies,
            instance_all_item_types_fill_a_bin](
                const Instance& kp_instance,
                PricingType pricing_type)
        {
            if (pricing_type == PricingType::Dual
                    && !parameters.dual_pricing_instances_prefix.empty()) {
                kp_instance.write_json(
                        parameters.dual_pricing_instances_prefix
                        + "_" + std::to_string((*dual_pricing_instance_number)++)
                        + ".json");
            }
            OptimizeParameters kp_parameters;
            kp_parameters.verbosity_level = 0;
            kp_parameters.timer = parameters.timer;
            kp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            kp_parameters.optimization_mode
                = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
                OptimizationMode::NotAnytimeSequential:
                OptimizationMode::NotAnytimeDeterministic;
            kp_parameters.not_anytime_tree_search_queue_size
                = parameters.column_generation_subproblem_tree_search_queue_size;
            kp_parameters.not_anytime_tree_search_maximal_spaces_queue_size
                = parameters.column_generation_subproblem_tree_search_maximal_spaces_queue_size;
            kp_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
            kp_parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item
                = parameters.column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item;
            // Without operations, the automatic algorithm selection doesn't
            // select the 'tree_search_hypergraph' algorithm (see
            // 'column_generation_subproblem_use_tree_search_hypergraph').
            if (pricing_type == PricingType::Primal
                    && !parameters.column_generation_subproblem_use_tree_search_hypergraph) {
                kp_parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item = 0;
            }
            // The automatic algorithm selection doesn't select the
            // 'column_generation_strips' algorithm: it is much slower than
            // the tree search, which usually finds the same columns. It only
            // runs in the 'PricingType::Intensified' calls (see
            // 'column_generation_intensified_subproblem_use_column_generation_strips').
            kp_parameters.not_anytime_column_generation_strips_automatic_stop_factor = 0;
            kp_parameters.tree_search_hypergraph_maximum_number_of_states
                = parameters.tree_search_hypergraph_maximum_number_of_states;
            // 'PricingType::Dual' calls are rare and exist to prove a bound:
            // the 'tree_search_hypergraph' algorithm is exact, and its bound
            // is valid even when it is interrupted, so force it alone,
            // bypassing the regular (heuristic) automatic algorithm
            // selection, when it supports the instance.
            // In 'Exact' mode, also solved in 'Exact' mode so that the bound
            // is actually proven. In the other modes, its work is limited as
            // in the other pricing calls (see
            // 'column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item'):
            // the bound helps, but the time is better spent finding
            // solutions.
            // Its thresholds start at the knapsack goal: only a column
            // reaching it is useful, and a single search finds one or proves
            // that there is none. Its widening searches (see
            // 'TreeSearchHypergraphParameters::use_widening') find the
            // columns reaching the goal that the other pricing calls missed
            // much faster than this search when they are close to perfect
            // fillings of the bin; in 'Exact' mode, they run in parallel
            // with it.
            if (pricing_type == PricingType::Dual
                    && tree_search_hypergraph_supported(kp_instance)
                    && tree_search_hypergraph_number_of_states(kp_instance)
                    <= parameters.tree_search_hypergraph_maximum_number_of_states) {
                if (parameters.optimization_mode == OptimizationMode::Exact)
                    kp_parameters.optimization_mode = OptimizationMode::Exact;
                kp_parameters.use_tree_search_hypergraph = true;
                kp_parameters.tree_search_hypergraph_start_at_knapsack_goal = true;
                kp_parameters.tree_search_hypergraph_use_widening = true;
            }
            // The Benders decomposition also runs in the 'PricingType::Dual'
            // calls: with the cuts on the items crossing a middle line of the
            // bin, its master problem quickly proves that there is no column
            // on instances where the tree search hypergraph takes long, e.g.
            // when the items higher than half the bin can't share a column
            // with the other items.
            if (pricing_type == PricingType::Dual
                    && benders_decomposition_supported(kp_instance)) {
                if (parameters.optimization_mode == OptimizationMode::Exact)
                    kp_parameters.optimization_mode = OptimizationMode::Exact;
                kp_parameters.use_benders_decomposition = true;
            }
            // With "high" numbers of copies, the 'PricingType::Primal' calls
            // run the tree search hypergraph infinite copies (automatic
            // selection), whose dynamic programs only consider the item
            // types of largest profit per unit area (see
            // 'not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size').
            // The 'PricingType::Intensified' calls run it alone, with a larger
            // array (see
            // 'column_generation_intensified_subproblem_tree_search_hypergraph_infinite_copies_maximum_array_size'),
            // also in the nodes where the remaining copies of the pricing
            // subproblem are not "high" anymore, and the 'PricingType::Primal'
            // calls run the other algorithms: in these nodes, the remaining
            // items often fit in one or two bins, and the blocks of the tree
            // search maximal spaces, generated for each
            // 'PricingType::Intensified' call, take long to generate (almost
            // all the pairs of blocks fit next to each other) and to search
            // (most blocks use copies already used after a few insertions).
            // But this is only right when each item type of the instance has
            // enough copies to fill a bin alone (e.g. on the cutting stock
            // instances of Cui (2004)): its patterns are then the best
            // patterns, except in the deepest nodes. Otherwise (e.g. on the
            // instances of Imahori et al. (2005) with variable numbers of
            // copies), the 'PricingType::Intensified' calls only run it when
            // the automatic selection does, in the nodes where the remaining
            // copies are still "high": in the other nodes, it misses the
            // patterns with the item types which have few copies left, and
            // the other algorithms below find them.
            bool kp_many_item_type_copies
                = (instance_all_item_types_fill_a_bin)?
                instance_many_item_type_copies:
                many_item_type_copies(kp_instance, parameters);
            bool intensified_infinite_copies
                = pricing_type == PricingType::Intensified
                && kp_many_item_type_copies
                && tree_search_hypergraph_infinite_copies_supported(kp_instance, parameters);
            if (intensified_infinite_copies) {
                kp_parameters.use_tree_search_hypergraph_infinite_copies = true;
                kp_parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size
                    = parameters.column_generation_intensified_subproblem_tree_search_hypergraph_infinite_copies_maximum_array_size;
            }
            // 'PricingType::Intensified' calls happen once the
            // 'PricingType::Primal' calls have converged, with the same duals
            // as the last one: the blocks of the tree search maximal spaces
            // are generated for the instance, with its profits, instead of
            // being copied from the blocks generated for the previous pricing
            // instances (see 'InstanceBuilder::set_instance_cache'), and the
            // tree search maximal spaces runs alone, the other algorithms
            // having already run with these duals.
            if (pricing_type == PricingType::Intensified
                    && !intensified_infinite_copies
                    && tree_search_maximal_spaces_supported(kp_instance)) {
                kp_parameters.use_tree_search_maximal_spaces = true;
                kp_parameters.not_anytime_tree_search_maximal_spaces_queue_size
                    = parameters.column_generation_intensified_subproblem_tree_search_maximal_spaces_queue_size;
            }
            // On the instances that the tree search maximal spaces doesn't
            // support (e.g. with a limited number of stages), the tree search
            // runs instead in the 'PricingType::Intensified' calls, with a
            // larger queue than in the 'PricingType::Primal' calls (see
            // 'column_generation_intensified_subproblem_tree_search_queue_size'):
            // with it, it finds many of the columns that they miss. The
            // column generation strips also runs, when it supports the
            // instance.
            if (pricing_type == PricingType::Intensified
                    && !intensified_infinite_copies
                    && !tree_search_maximal_spaces_supported(kp_instance)) {
                kp_parameters.use_tree_search = true;
                kp_parameters.not_anytime_tree_search_queue_size
                    = parameters.column_generation_intensified_subproblem_tree_search_queue_size;
                if (parameters.column_generation_intensified_subproblem_use_column_generation_strips
                        && column_generation_strips_supported(kp_instance)) {
                    kp_parameters.use_column_generation_strips = true;
                    kp_parameters.not_anytime_column_generation_strips_automatic_stop_factor
                        = parameters.not_anytime_column_generation_strips_automatic_stop_factor;
                }
            }
            // The tree search hypergraph also runs in the
            // 'PricingType::Intensified' calls, with more operations than in
            // the 'PricingType::Primal' calls: with these, it finds many of
            // the columns that the tree search maximal spaces misses.
            // Next to the tree search hypergraph infinite copies, it only
            // runs if the latter doesn't prove the optimality of its solution
            // (e.g. on some instances of Cintra et al. (2008) with a limited
            // number of stages): then, it also gives a better bound, with the
            // subset-row cuts that the tree search hypergraph infinite copies
            // ignores. Except when each item type has enough copies to fill a
            // bin alone (e.g. on the cutting stock instances of Cui (2004)):
            // the tree search hypergraph infinite copies then runs alone (see
            // above).
            // Its widening searches at the knapsack goal run first (see
            // 'TreeSearchHypergraphParameters::use_widening'), with the same
            // maximum number of operations: they find the columns reaching
            // the goal which are close to perfect fillings of the bin (e.g.
            // with a limited number of stages), that the other algorithms
            // miss and that the searches from the bound take too long to
            // reach.
            if (pricing_type == PricingType::Intensified
                    && (!intensified_infinite_copies || !instance_all_item_types_fill_a_bin)
                    && parameters.column_generation_intensified_subproblem_tree_search_hypergraph_number_of_operations_per_item >= 0
                    && tree_search_hypergraph_supported(kp_instance)
                    && tree_search_hypergraph_number_of_states(kp_instance)
                    <= parameters.tree_search_hypergraph_maximum_number_of_states) {
                kp_parameters.use_tree_search_hypergraph = true;
                kp_parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item
                    = parameters.column_generation_intensified_subproblem_tree_search_hypergraph_number_of_operations_per_item;
                kp_parameters.tree_search_hypergraph_use_widening = true;
            }
            rectangleguillotine::Output kp_output = optimize(kp_instance, kp_parameters);

            // The MILP three spaces algorithm also runs in the
            // 'PricingType::Intensified' calls: it finds the columns made of
            // a few items of large profit with a lot of waste around them,
            // that the other algorithms miss. It only runs if they neither
            // found a column reaching the knapsack goal nor proved that there
            // is none: on most instances, they find the columns, and the MILP
            // three spaces would mostly spend its time proving the optimality
            // of a pattern below the knapsack goal. The knapsack cutoff is
            // close to the optimum: the heuristics of the MILP solver rarely
            // find solutions above it, and they take a significant part of
            // the time.
            if (pricing_type == PricingType::Intensified
                    && !intensified_infinite_copies
                    && parameters.column_generation_intensified_subproblem_use_milp_three_spaces
                    && milp_three_spaces_supported(kp_instance)
                    && !kp_output.is_proven_optimal()) {
                MilpThreeSpacesParameters milp_parameters;
                milp_parameters.verbosity_level = 0;
                milp_parameters.timer = parameters.timer;
                milp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
                milp_parameters.optimization_mode = kp_parameters.optimization_mode;
                milp_parameters.disable_heuristics = true;
                rectangleguillotine::Output milp_output = milp_three_spaces(kp_instance, milp_parameters);
                // The bound of the MILP three spaces is not a bound of the
                // instance: only its solutions are kept.
                for (const auto& entry: milp_output.solution_pool.solutions())
                    kp_output.solution_pool.add(entry.solution, entry.label);
            }
            return kp_output;
        };

    ColumnGenerationParameters<Instance, Solution, rectangleguillotine::Output> cg_parameters;
    cg_parameters.verbosity_level = 0;
    cg_parameters.column_generation_messages_path = parameters.column_generation_messages_path;
    cg_parameters.timer = parameters.timer;
    cg_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    cg_parameters.optimization_mode = parameters.optimization_mode;
    cg_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    cg_parameters.pricing_function_has_dual_bound = true;
    cg_parameters.pricing_function_has_intensified_pricing = true;
    cg_parameters.maximum_number_of_node_cutting_plane_iterations
        = parameters.column_generation_maximum_number_of_node_cutting_plane_iterations;
    // The sequential feasibility scheme solves a column generation for each
    // number of bins from the lower bound: too slow when the solutions use
    // many bins. With a single bin type, the bound of the master problem is
    // valid without it (with several bin types, it is always used).
    cg_parameters.use_sequential_feasibility = (instance.number_of_items() <= 100);
    // With many copies per item type, the internal diving and the rounding
    // heuristic fix the columns a few copies at a time, each step calling the
    // pricing solver: too slow when the solutions use many bins.
    if (instance_many_item_type_copies) {
        cg_parameters.internal_diving = columngenerationsolver::Activation::Never;
        cg_parameters.rounding_heuristic = columngenerationsolver::Activation::Never;
    }
    cg_parameters.new_solution_callback = [&algorithm_formatter](
            const rectangleguillotine::Output& ps_output)
    {
        algorithm_formatter.update_solution(ps_output.solution_pool.best(), "CG " + ps_output.solution_pool.best_label());
        algorithm_formatter.update_bounds(ps_output, "CG");
    };
    algorithm_formatter.add_algorithm_output(
            "ColumnGeneration",
            column_generation<Instance, InstanceBuilder, Solution, AlgorithmFormatter, rectangleguillotine::Output>(
                    instance, pricing_function, cg_parameters, lower_bound));
}

/**
 * Prove the instance infeasible if an item type doesn't fit in any bin type:
 * with every objective but 'Knapsack', every item must be packed.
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
            algorithm_formatter.update_is_proven_infeasible("item fit");
            return;
        }
    }
}

}

packingsolver::rectangleguillotine::Output packingsolver::rectangleguillotine::optimize(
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
        reduction_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
        reduction_parameters.optimization_mode = parameters.optimization_mode;
        Reduction reduction(instance, reduction_parameters);

        if (reduction.proven_infeasible()) {
            // The dedicated bins (see 'Reduction::reduce_full_bin_items'/
            // 'reduce_perfect_pairs') take every copy of the bin type while
            // items remain: 'reduction.instance()' is not meaningful.
            algorithm_formatter.update_is_proven_infeasible("reduction");
            algorithm_formatter.add_algorithm_output("Reduction", output);
            algorithm_formatter.end();
            return output;
        }

        // Forwards a solution/bound found for the reduced instance to the
        // original 'algorithm_formatter', in original-instance
        // coordinates. The bounds of 'reduced_output' are the original
        // instance's own bounds, except the dedicated bins (see
        // 'Reduction::number_of_dedicated_bins', 'BinPacking' only),
        // absent from the reduced instance: they are added back onto the
        // bin packing bound.
        auto report_reduced_output = [&reduction, &algorithm_formatter](
                const rectangleguillotine::Output& reduced_output)
            {
                // Skip incomplete solutions here: 'new_solution_callback' is
                // threaded, unchanged, into every algorithm this dispatches
                // to below (including 'use_column_generation''s own
                // internal pricing subproblems, which recursively call this
                // same 'optimize()' - with a copy of the *current*
                // 'OptimizeParameters', this callback included - on tiny,
                // unrelated sub-instances of their own), so this can fire
                // with a partial, not-all-items-placed 'best()' that has
                // nothing to do with a genuine top-level improvement. Every
                // objective except 'Knapsack' requires every item to be
                // placed for a solution to be meaningful at all (see
                // 'Solution::full()') - forwarding an incomplete one anyway
                // would let it wrongly outrank a real, complete solution:
                // 'Solution::feasible()' only checks geometric/structural
                // validity of whatever *is* placed, not completeness, so an
                // empty solution reads as "feasible" with the fewest
                // possible bins, and 'operator<''s 'BinPacking'-family
                // cases rank solely on bin count once feasibility ties.
                const Solution& reduced_solution = reduced_output.solution_pool.best();
                if (reduction.instance().objective() == Objective::Knapsack
                        || reduced_solution.full()) {
                    algorithm_formatter.update_solution(
                            reduction.unreduce_solution(reduced_solution),
                            reduction_label(reduced_output.solution_pool.best_label()));
                }
                rectangleguillotine::Output translated_output(reduced_output);
                translated_output.bin_packing_bound += reduction.number_of_dedicated_bins();
                translated_output.bin_packing_bound_label
                    = reduction_label(translated_output.bin_packing_bound_label);
                algorithm_formatter.update_bounds(translated_output);
            };

        OptimizeParameters reduced_parameters = parameters;
        reduced_parameters.verbosity_level = 0;
        reduced_parameters.reduction_parameters.reduce = false;
        // Monitored by this call, which stops it through the end boolean.
        reduced_parameters.memory_limit_megabytes = 0;
        reduced_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        // Forward every solution/bound the recursive solve finds to the
        // original 'algorithm_formatter' as soon as it is found, rather
        // than only once at the very end - lets an anytime run on the
        // reduced instance report live progress (in original-instance
        // coordinates) the same way a direct, unreduced run would.
        reduced_parameters.new_solution_callback = report_reduced_output;
        Output reduced_output = optimize(reduction.instance(), reduced_parameters);
        // Also report the final result explicitly: some sub-solves never
        // call 'new_solution_callback' at all (e.g. a reduced instance
        // left with zero items), so this guarantees the answer is still
        // reported once regardless. Harmless to call again even when the
        // callback already reported this exact result, since
        // 'update_solution'/'update_bounds' are themselves no-ops for
        // anything that doesn't improve on what is already recorded.
        report_reduced_output(reduced_output);
        algorithm_formatter.add_algorithm_output("Reduction", reduced_output);

        // The blocks generated for the instance, if any, are generated when
        // the reduced instance needs them (see 'BlocksCache::
        // generate_for_sub_instances').
        output.instance_cache = instance.generated_instance_cache();
        algorithm_formatter.end();
        return output;
    }

    if (parameters.use_preliminary_bounds) {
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

        if (instance.objective() == Objective::BinPacking
                || instance.objective() == Objective::Feasibility) {
            if (instance.number_of_bin_types() == 1
                    && (parameters.use_dual_feasible_functions
                        || instance.number_of_items() <= 100)) {
                optimize_dual_feasible_functions(
                        instance,
                        parameters,
                        algorithm_formatter);
            }
        }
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
                    Output equivalent_output = packingsolver::rectangleguillotine::optimize(equivalent_instance, equivalent_parameters);
                    algorithm_formatter.add_algorithm_output("EquivalentObjective", equivalent_output);
                    return equivalent_output;
                })) {
        algorithm_formatter.end();
        return output;
    }

    double mean_number_of_items_in_bins
        = packingsolver::mean_number_of_items_in_bins(instance);

    // Select algorithms to run.
    bool use_tree_search = parameters.use_tree_search;
    bool use_tree_search_maximal_spaces = parameters.use_tree_search_maximal_spaces;
    bool use_column_generation_strips = parameters.use_column_generation_strips;
    bool use_sequential_strips_onedimensional = parameters.use_sequential_strips_onedimensional;
    bool use_tree_search_hypergraph_infinite_copies = parameters.use_tree_search_hypergraph_infinite_copies;
    bool use_tree_search_hypergraph = parameters.use_tree_search_hypergraph;
    bool use_sequential_value_correction = parameters.use_sequential_value_correction;
    bool use_dichotomic_search = parameters.use_dichotomic_search;
    bool use_column_generation = parameters.use_column_generation;
    bool use_benders_decomposition = parameters.use_benders_decomposition;
    if (!benders_decomposition_supported(instance))
        use_benders_decomposition = false;
    bool use_single_bin_feasibility = parameters.use_single_bin_feasibility;
    bool use_milp_three_spaces = parameters.use_milp_three_spaces;
    if (!milp_three_spaces_supported(instance))
        use_milp_three_spaces = false;
    bool use_milp_two_staged = parameters.use_milp_two_staged;
    if (!milp_two_staged_supported(instance))
        use_milp_two_staged = false;
    if (instance.number_of_bins() <= 1) {
        // Disable algorithms which are not available for this objective.
        use_sequential_value_correction = false;
        use_dichotomic_search = false;
        use_column_generation = false;
        use_sequential_strips_onedimensional = false;
        // Automatic selection.
        if (!use_tree_search
                && !use_tree_search_maximal_spaces
                && !use_column_generation_strips
                && !use_tree_search_hypergraph_infinite_copies
                && !use_tree_search_hypergraph
                && !use_benders_decomposition
                && !use_milp_three_spaces
                && !use_milp_two_staged) {
            // Knapsack with "high" numbers of copies (e.g. the subproblems of
            // the sequential value correction and of the column generation
            // algorithms): the dynamic programming algorithm which ignores
            // the copies. It gives a bound, and a solution which is often
            // optimal. It runs first, and the algorithms selected below only
            // run if it doesn't prove the optimality of its solution (see
            // below): its
            // feasible solutions only use the item types which have enough
            // copies to fill the bin, and it ignores the resources (e.g. the
            // subset-row cuts of the column generation), so it misses the
            // patterns with the item types which have few copies left, e.g.
            // in the pricing subproblems of cutting stock problems whose item
            // types have from a few to many copies.
            if (many_item_type_copies(instance, parameters)
                    && parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size != 0
                    && tree_search_hypergraph_infinite_copies_supported(instance, parameters)) {
                use_tree_search_hypergraph_infinite_copies = true;
            }
            if ((instance.objective() == Objective::Knapsack
                        || instance.objective() == Objective::Feasibility
                        || instance.objective() == Objective::BinPacking
                        || instance.objective() == Objective::BinPackingWithLeftovers
                        || instance.objective() == Objective::OpenDimensionX
                        || instance.objective() == Objective::OpenDimensionY)
                    //&& mean_number_of_items_in_bins > parameters.many_items_in_bins_threshold_2
                    && tree_search_maximal_spaces_supported(instance)) {
                use_tree_search_maximal_spaces = true;
            } else if (column_generation_strips_supported(instance)
                    // See 'not_anytime_column_generation_strips_automatic_stop_factor'.
                    && (parameters.optimization_mode == OptimizationMode::Anytime
                        || parameters.optimization_mode == OptimizationMode::Exact
                        || parameters.not_anytime_column_generation_strips_automatic_stop_factor > 0)
                    ) {
                use_column_generation_strips = true;
                // In the not-anytime modes (e.g. the subproblems of the
                // sequential value correction and of the column generation
                // algorithms), the tree search also runs: it is much faster,
                // and often finds the same solution.
                if (parameters.optimization_mode != OptimizationMode::Anytime
                        && parameters.optimization_mode != OptimizationMode::Exact) {
                    use_tree_search = true;
                }
            } else {
                use_tree_search = true;
            }
            // For the 'Knapsack' objective, the 'tree_search_hypergraph'
            // algorithm finds and proves the optimal solutions quickly when
            // few patterns have a profit close to the bound; otherwise, it
            // improves the bound while the other algorithms find good
            // solutions. In 'Exact' mode, it proves the optimality (or the
            // infeasibility) of the solutions, while the other algorithms
            // find good solutions quickly, from which it starts.
            // For the 'Feasibility' objective (e.g. the subproblems of a
            // Benders decomposition), a single search finds a pattern with
            // all the items or proves that there is none.
            // Without operations, in the not-anytime modes, it doesn't run
            // (see 'not_anytime_tree_search_hypergraph_number_of_operations_per_item').
            // Next to the tree search hypergraph infinite copies, it only runs
            // if the latter doesn't prove the optimality of its solution (see
            // below): then, it gives a better bound, e.g. with the resources
            // that the tree search hypergraph infinite copies ignores (the
            // subset-row cuts of the column generation).
            bool tree_search_hypergraph_has_operations
                = parameters.optimization_mode == OptimizationMode::Anytime
                || parameters.optimization_mode == OptimizationMode::Exact
                || parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item != 0;
            if (tree_search_hypergraph_supported(instance)
                    && tree_search_hypergraph_number_of_states(instance)
                    <= parameters.tree_search_hypergraph_maximum_number_of_states
                    && tree_search_hypergraph_has_operations) {
                use_tree_search_hypergraph = true;
            }
        }
    } else if (instance.objective() == Objective::Feasibility) {
        // Disable algorithms which are not available for this objective.
        use_dichotomic_search = false;
        use_column_generation_strips = false;
        use_sequential_strips_onedimensional = false;
        // Automatic selection.
        if (!use_tree_search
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
                }
                use_column_generation = true;
            } else {
                use_tree_search = true;
                use_column_generation = true;
            }
        }
    } else if (instance.objective() == Objective::Knapsack) {
        // Disable algorithms which are not available for this objective.
        use_dichotomic_search = false;
        use_column_generation_strips = false;
        use_sequential_strips_onedimensional = false;
        // Automatic selection.
        if (!use_tree_search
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
                }
                use_column_generation = true;
            } else {
                use_tree_search = true;
                use_column_generation = true;
            }
        }
    } else if (instance.objective() == Objective::BinPacking
            || instance.objective() == Objective::BinPackingWithLeftovers) {
        // Disable algorithms which are not available for this objective.
        use_column_generation_strips = false;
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
        if (instance.number_of_bin_types() > 1) {
            use_sequential_strips_onedimensional = false;
        }
        use_dichotomic_search = false;
        // Automatic selection.
        if (!use_tree_search
                && !use_sequential_value_correction
                && !use_sequential_strips_onedimensional
                && !use_column_generation
                && !use_benders_decomposition
                && !use_single_bin_feasibility) {
            if (mean_item_type_copies(instance)
                    > parameters.many_item_type_copies_factor
                    * mean_number_of_items_in_bins) {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                }
                if (instance.objective() == Objective::BinPacking
                        && instance.number_of_non_empty_stacks() == instance.number_of_item_types()) {
                    use_column_generation = true;
                }
            } else {
                if (mean_number_of_items_in_bins
                        > parameters.many_items_in_bins_threshold) {
                    use_sequential_value_correction = true;
                } else {
                    use_sequential_value_correction = true;
                    if (instance.objective() == Objective::BinPacking
                            && instance.number_of_non_empty_stacks() == instance.number_of_item_types()) {
                        use_column_generation = true;
                    }
                }
                use_tree_search = true;
            }
            // In 'Exact' mode, also run the column generation, whose
            // bound is needed to prove the optimality.
            if (parameters.optimization_mode == OptimizationMode::Exact
                    && instance.objective() == Objective::BinPacking
                    && instance.number_of_non_empty_stacks() == instance.number_of_item_types()) {
                use_column_generation = true;
            }
            // The tree search finds good solutions quickly, but it slows
            // down the column generation, which finds better ones with
            // time. Only run it when the column generation doesn't run.
            // Except with 2 or 3 stages: the pricing of the column
            // generation doesn't run the tree search maximal spaces, which
            // doesn't support them, and its rounding heuristics often don't
            // find the solutions that the tree search finds quickly (e.g. on
            // the instance berkey1987/Class_02.2bp_60_2 in 3NHO).
            if (use_column_generation
                    && instance.parameters().number_of_stages != 2
                    && instance.parameters().number_of_stages != 3) {
                use_tree_search = false;
            }
            // With the bound 1, the other algorithms are not suited to find
            // a solution with a single bin: the sequential value correction
            // stops as soon as it finds a solution with 2 bins, and the
            // column generation would have to find a single column with all
            // the items. The feasibility problem with a single bin is solved
            // instead, with the algorithms selected for it, and the column
            // generation starts its sequential feasibility scheme at 2 bins.
            if (instance.objective() == Objective::BinPacking
                    && output.bin_packing_bound <= 1
                    && instance.number_of_bins() >= 2) {
                use_single_bin_feasibility = true;
            }
        }
    } else if (is_variable_sized_bin_packing(instance.objective())) {
        // Disable algorithms which are not available for this objective.
        use_column_generation_strips = false;
        use_sequential_strips_onedimensional = false;
        if (instance.number_of_bin_types() == 1) {
            if (use_dichotomic_search) {
                use_dichotomic_search = false;
                use_tree_search = true;
            }
        } else {
            use_tree_search = false;
        }
        // Automatic selection.
        if (!use_tree_search
                && !use_sequential_value_correction
                && !use_dichotomic_search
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
                }
                use_column_generation = true;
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
    } else if (instance.objective() == Objective::BinPackingCuttingCost) {
        // Only tree_search supports this objective.
        use_tree_search = true;
        use_tree_search_maximal_spaces = false;
        use_column_generation_strips = false;
        use_sequential_strips_onedimensional = false;
        use_tree_search_hypergraph_infinite_copies = false;
        use_tree_search_hypergraph = false;
        use_sequential_value_correction = false;
        use_dichotomic_search = false;
        use_column_generation = false;
        use_benders_decomposition = false;
    }
    if (instance.objective() != Objective::BinPacking)
        use_single_bin_feasibility = false;

    // When other algorithms are selected next to the tree search hypergraph
    // infinite copies, it runs first, alone, and they only run if it doesn't
    // prove the optimality of its solution: its dynamic programs ignore the
    // copies (their solutions are repaired) and the resources (e.g. the
    // subset-row cuts of the column generation), so it misses the patterns
    // with the item types which have few copies left.
    // Where its patterns are the best ones, it is selected alone instead
    // (e.g. in the pricing subproblems of the column generation, see
    // 'optimize_column_generation').
    if (use_tree_search_hypergraph_infinite_copies
            && (use_tree_search
                || use_tree_search_maximal_spaces
                || use_column_generation_strips
                || use_tree_search_hypergraph
                || use_benders_decomposition
                || use_milp_three_spaces
                || use_milp_two_staged)) {
        optimize_tree_search_hypergraph_infinite_copies(
                instance,
                parameters,
                algorithm_formatter);
        if (algorithm_formatter.end_boolean()) {
            output.instance_cache = instance.generated_instance_cache();
            algorithm_formatter.end();
            return output;
        }
        use_tree_search_hypergraph_infinite_copies = false;
    }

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
    // messages, no new solution callback), and whose timer also stops on the
    // shared formatter's end boolean (e.g. set by the memory monitor), since
    // the algorithms only add the end boolean of the formatter they report to.
    // Only the "Algorithms" section of their JSON output is kept. A 'unique_ptr' is used since an
    // 'AlgorithmFormatter' is neither copyable nor movable.
    bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
    OptimizeParameters local_parameters = parameters;
    local_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    local_parameters.verbosity_level = 0;
    local_parameters.messages_to_stdout = false;
    local_parameters.messages_path = "";
    local_parameters.messages_streams.clear();
    local_parameters.new_solution_callback = [](const Output&) { };
    std::vector<std::unique_ptr<Output>> local_outputs;
    std::vector<std::unique_ptr<AlgorithmFormatter>> local_algorithm_formatters;
    // Return the parameters and the algorithm formatter a new algorithm task
    // should use.
    auto task_context = [&instance, &parameters, &algorithm_formatter, &output,
         deterministic, &local_parameters, &local_outputs, &local_algorithm_formatters]()
        -> std::pair<const OptimizeParameters*, AlgorithmFormatter*>
    {
        if (!deterministic)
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
    // Tree search hypergraph (infinite copies).
    if (use_tree_search_hypergraph_infinite_copies) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search_hypergraph_infinite_copies), optimize_tree_search_hypergraph_infinite_copies>(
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
    // Tree search hypergraph.
    if (use_tree_search_hypergraph) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_tree_search_hypergraph), optimize_tree_search_hypergraph>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // MILP three spaces.
    if (use_milp_three_spaces) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_milp_three_spaces), optimize_milp_three_spaces>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // MILP two-staged.
    if (use_milp_two_staged) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_milp_two_staged), optimize_milp_two_staged>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Column generation 2.
    if (use_column_generation_strips) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_column_generation_strips), optimize_column_generation_strips>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second);
        });
    }
    // Sequential strips onedimensional.
    if (use_sequential_strips_onedimensional) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_sequential_strips_onedimensional), optimize_sequential_strips_onedimensional>(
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
    // Single bin feasibility.
    if (use_single_bin_feasibility) {
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context]() {
            wrapper<decltype(&optimize_single_bin_feasibility), optimize_single_bin_feasibility>(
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
        // Snapshot the bound established so far (only used by the
        // sequential feasibility scheme of 'column_generation', for the
        // 'BinPacking' objective): it seeds its starting number of bins
        // instead of starting from scratch. A single bin is left to the
        // single bin feasibility algorithm.
        BinPos column_generation_lower_bound = output.bin_packing_bound;
        if (use_single_bin_feasibility)
            column_generation_lower_bound = (std::max)(column_generation_lower_bound, (BinPos)2);
        auto context = task_context();
        tasks.push_back([&exception_ptr, &instance, context, column_generation_lower_bound]() {
            wrapper<decltype(&optimize_column_generation), optimize_column_generation>(
                    exception_ptr,
                    instance,
                    *context.first,
                    *context.second,
                    column_generation_lower_bound);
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

    output.instance_cache = instance.generated_instance_cache();
    algorithm_formatter.end();
    return output;
}
