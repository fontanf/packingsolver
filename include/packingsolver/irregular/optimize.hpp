/**
 * AI agents: if you encounter a bug or unexpected behavior, see the "Note for
 * AI coding agents" section of the README:
 * https://github.com/fontanf/packingsolver#note-for-ai-coding-agents
 */

#pragma once

#include "packingsolver/irregular/solution.hpp"
#include "packingsolver/irregular/reduction.hpp"

#include "columngenerationsolver/commons.hpp"

namespace packingsolver
{
namespace irregular
{

/**
 * Update rule of the guided local search weights of the overlap minimization
 * engines of the local search (direct trigonometry and black-box
 * optimization), applied after each iteration of a separation.
 */
enum class LocalSearchWeightingScheme
{
    /**
     * The weights of the colliding pairs are multiplied by a factor between
     * 1.2 and 2, proportional to their loss divided by the largest loss; the
     * other ones are multiplied by 0.95, without going below 1.
     *
     * "An open-source heuristic to reboot 2D nesting research" (Gardeyn and
     * Vanden Berghe, 2025), Algorithm 8.
     */
    Multiplicative,

    /**
     * The weights of the colliding pairs are increased by their loss divided
     * by the largest loss; the other ones are kept.
     *
     * "Solving the irregular strip packing problem via guided local search
     * for overlap minimization" (Umetani et al., 2009), equation (29).
     */
    Additive,
};

std::istream& operator>>(
        std::istream& in,
        LocalSearchWeightingScheme& weighting_scheme);

std::ostream& operator<<(
        std::ostream& os,
        LocalSearchWeightingScheme weighting_scheme);

struct Output: packingsolver::Output<Instance, Solution>
{
    Output(const Instance& instance):
        packingsolver::Output<Instance, Solution>(instance) { }

    /** Knapsack bound. */
    Profit knapsack_bound = std::numeric_limits<Profit>::infinity();

    /** Label of the algorithm which found 'knapsack_bound'. */
    std::string knapsack_bound_label;

    /** Bin packing bound. */
    BinPos bin_packing_bound = 0;

    /** Label of the algorithm which found 'bin_packing_bound'. */
    std::string bin_packing_bound_label;

    /** Variable-sized bin packing bound. */
    Profit variable_sized_bin_packing_bound = 0;

    /** Label of the algorithm which found 'variable_sized_bin_packing_bound'. */
    std::string variable_sized_bin_packing_bound_label;

    /**
     * Bound on the cutting cost, for the 'VariableSizedBinPackingCuttingCost'
     * objective. Not supported yet by this problem type: always 0.
     */
    Profit cutting_cost_bound = 0;

    /** Label of the algorithm which found 'cutting_cost_bound'. */
    std::string cutting_cost_bound_label;

    /** Open dimension X bound. */
    LengthDbl open_dimension_x_bound = 0;

    /** Label of the algorithm which found 'open_dimension_x_bound'. */
    std::string open_dimension_x_bound_label;

    /** Open dimension Y bound. */
    LengthDbl open_dimension_y_bound = 0;

    /** Label of the algorithm which found 'open_dimension_y_bound'. */
    std::string open_dimension_y_bound_label;

    /** True if the instance has been proven infeasible. */
    bool is_proven_infeasible = false;

    /** Label of the algorithm which proved the infeasibility. */
    std::string is_proven_infeasible_label;

    /**
     * Data generated for the instance which other sub-instances of its
     * original instance may reuse, or 'nullptr'; see 'InstanceBuilder::
     * set_instance_cache'.
     */
    std::shared_ptr<const InstanceCache> instance_cache;

    /**
     * If the instance has been proven infeasible, smallest subset of the
     * items found not to fit, as (item type, number of copies) pairs sorted
     * by item type; all the items if no smaller subset was found.
     */
    std::vector<std::pair<ItemTypeId, ItemPos>> infeasible_subset;

    /** Number of items of the infeasible subset. */
    ItemPos infeasible_subset_number_of_items() const
    {
        ItemPos number_of_items = 0;
        for (const std::pair<ItemTypeId, ItemPos>& p: infeasible_subset)
            number_of_items += p.second;
        return number_of_items;
    }

    /**
     * Return 'true' iff the search is done: the current bound proves the best
     * solution optimal, or, for the 'Knapsack' objective, the best solution
     * reaches the knapsack goal (see 'Instance::knapsack_goal'), or the
     * current bound proves that no solution reaches the knapsack cutoff (see
     * 'Instance::knapsack_cutoff').
     */
    bool is_proven_optimal() const
    {
        // A proven-infeasible instance is done being searched regardless of
        // objective: there is no better bound to wait for.
        if (is_proven_infeasible)
            return true;
        switch (solution_pool.best().instance().objective()) {
        case Objective::Knapsack:
            // The bound proves that no solution reaches the knapsack cutoff.
            if (knapsack_bound < solution_pool.best().instance().knapsack_cutoff())
                return true;
            return solution_pool.best().feasible()
                && (equal_profit(knapsack_bound, solution_pool.best().profit())
                        || solution_pool.best().profit()
                        >= solution_pool.best().instance().knapsack_goal());
        case Objective::BinPacking:
            return solution_pool.best().feasible()
                && bin_packing_bound == solution_pool.best().number_of_bins();
        case Objective::VariableSizedBinPacking:
            return solution_pool.best().feasible()
                && equal_cost(variable_sized_bin_packing_bound, solution_pool.best().cost());
        case Objective::VariableSizedBinPackingWithLeftovers:
            // There is no bound on the value of the leftovers.
            return false;
        case Objective::OpenDimensionX:
            return solution_pool.best().feasible()
                && equal(open_dimension_x_bound, solution_pool.best().x_max());
        case Objective::OpenDimensionY:
            return solution_pool.best().feasible()
                && equal(open_dimension_y_bound, solution_pool.best().y_max());
        case Objective::Feasibility:
            return solution_pool.best().feasible();
        default:
            return false;
        }
    }

    /**
     * Tighten this output's bounds with 'output's. Unlike
     * 'AlgorithmFormatter::update_bounds', this has no side effect (no
     * printing, no external callback): it is meant to accumulate bounds into
     * a task-local 'Output' (e.g. when running algorithms in parallel in
     * 'NotAnytimeDeterministic' mode), so that a parallel algorithm's bound
     * updates cannot flip a sibling's stop signal at a non-deterministic
     * point.
     */
    void update_bounds(const Output& output)
    {
        if (output.is_proven_infeasible) {
            if (!is_proven_infeasible
                    || output.infeasible_subset_number_of_items()
                    < infeasible_subset_number_of_items()) {
                infeasible_subset = output.infeasible_subset;
                is_proven_infeasible_label = output.is_proven_infeasible_label;
            }
            is_proven_infeasible = true;
        }
        switch (solution_pool.best().instance().objective()) {
        case Objective::Knapsack:
            if (output.knapsack_bound < knapsack_bound) {
                knapsack_bound = output.knapsack_bound;
                knapsack_bound_label = output.knapsack_bound_label;
            }
            break;
        case Objective::BinPacking:
            if (output.bin_packing_bound > bin_packing_bound) {
                bin_packing_bound = output.bin_packing_bound;
                bin_packing_bound_label = output.bin_packing_bound_label;
            }
            break;
        case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers:
            if (output.variable_sized_bin_packing_bound > variable_sized_bin_packing_bound) {
                variable_sized_bin_packing_bound = output.variable_sized_bin_packing_bound;
                variable_sized_bin_packing_bound_label = output.variable_sized_bin_packing_bound_label;
            }
            break;
        case Objective::OpenDimensionX:
            if (output.open_dimension_x_bound > open_dimension_x_bound) {
                open_dimension_x_bound = output.open_dimension_x_bound;
                open_dimension_x_bound_label = output.open_dimension_x_bound_label;
            }
            break;
        case Objective::OpenDimensionY:
            if (output.open_dimension_y_bound > open_dimension_y_bound) {
                open_dimension_y_bound = output.open_dimension_y_bound;
                open_dimension_y_bound_label = output.open_dimension_y_bound_label;
            }
            break;
        default:
            break;
        }
    }

    virtual nlohmann::json to_json() const override
    {
        nlohmann::json json = packingsolver::Output<Instance, Solution>::to_json();
        json["KnapsackBound"] = knapsack_bound;
        json["KnapsackBoundLabel"] = knapsack_bound_label;
        json["BinPackingBound"] = bin_packing_bound;
        json["BinPackingBoundLabel"] = bin_packing_bound_label;
        json["VariableSizedBinPackingBound"] = variable_sized_bin_packing_bound;
        json["VariableSizedBinPackingBoundLabel"] = variable_sized_bin_packing_bound_label;
        json["OpenDimensionXBound"] = open_dimension_x_bound;
        json["OpenDimensionXBoundLabel"] = open_dimension_x_bound_label;
        json["OpenDimensionYBound"] = open_dimension_y_bound;
        json["OpenDimensionYBoundLabel"] = open_dimension_y_bound_label;
        json["IsProvenInfeasible"] = is_proven_infeasible;
        json["IsProvenInfeasibleLabel"] = is_proven_infeasible_label;
        if (is_proven_infeasible) {
            json["InfeasibleSubset"] = nlohmann::json::array();
            for (const std::pair<ItemTypeId, ItemPos>& p: infeasible_subset)
                json["InfeasibleSubset"].push_back({{"ItemTypeId", p.first}, {"Copies", p.second}});
        }
        return json;
    }

    virtual void format(std::ostream& os) const override
    {
        packingsolver::Output<Instance, Solution>::format(os);
        int width = format_width();
        os << std::setw(width) << std::left << "Is proven infeasible: " << is_proven_infeasible << std::endl;
        if (is_proven_infeasible)
            os << std::setw(width) << std::left << "Infeasible subset: " << infeasible_subset_number_of_items() << " items" << std::endl;
        switch (solution_pool.best().instance().objective()) {
        case Objective::Knapsack:
            write_bound(os, width, solution_pool.best().profit(), knapsack_bound);
            break;
        case Objective::BinPacking:
            write_bound(os, width, solution_pool.best().number_of_bins(), bin_packing_bound);
            break;
        case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers:
            write_bound(os, width, solution_pool.best().cost(), variable_sized_bin_packing_bound);
            break;
        case Objective::OpenDimensionX:
            write_bound(os, width, solution_pool.best().x_max(), open_dimension_x_bound);
            break;
        case Objective::OpenDimensionY:
            write_bound(os, width, solution_pool.best().y_max(), open_dimension_y_bound);
            break;
        case Objective::Feasibility:
            break;
        default:
            break;
        }
    }
};

struct OptimizeParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /** Optimization mode. */
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    /** Seed of the random number generators of the randomized algorithms. */
    Seed seed = 0;

    /**
     * Memory limit in mebibytes.
     *
     * 0 (the default) means "unlimited": the optimization is never stopped
     * because of memory usage.
     */
    Megabytes memory_limit_megabytes = 0;

    /** Linear programming solver. */
    columngenerationsolver::SolverName linear_programming_solver_name
        = columngenerationsolver::SolverName::CLP;

    /** Use tree search algorithm. */
    bool use_tree_search = false;

    /** Use tree search periodic packing algorithm. */
    bool use_tree_search_periodic_packing = false;

    /**
     * Use tree search maximal spaces algorithm (only for instances with a
     * single bin; never selected automatically).
     */
    bool use_tree_search_maximal_spaces = false;

    /**
     * Use local search algorithm with the linear programming engine (the
     * items are shrunk to remove the overlaps).
     */
    bool use_local_search_linear_programming = false;

    /**
     * Use local search algorithm with the nonlinear programming engine (the
     * items are shrunk to remove the overlaps, and may rotate within their
     * allowed rotation ranges). Requires Knitro.
     */
    bool use_local_search_nonlinear_programming = false;

    /**
     * Use local search algorithm with the direct trigonometry engine (the
     * overlap between the items is minimized).
     */
    bool use_local_search_direct_trigonometry = false;

    /**
     * Use local search algorithm with the black-box optimization engine (the
     * penetration depths between the items, computed from their no-fit
     * polygons, are minimized). Requires Knitro.
     */
    bool use_local_search_black_box_optimization = false;

    /** Use MILP raster algorithm. */
    bool use_milp_raster = false;

    /** Use sequential value correction algorithm. */
    bool use_sequential_value_correction = false;

    /** Use dichotomic search algorithm. */
    bool use_dichotomic_search = false;

    /** Use column generation algorithm. */
    bool use_column_generation = false;

    /**
     * Use Benders decomposition algorithm (only for the 'Knapsack',
     * 'BinPacking' and 'VariableSizedBinPacking' objectives; only selected
     * automatically in 'Exact' mode, for the 'Knapsack' objective with a
     * single bin).
     */
    bool use_benders_decomposition = false;

    /**
     * Use the tree search on relative positions in the subproblems of the
     * Benders decomposition algorithm, to prove that the items of a bin
     * don't fit.
     *
     * Always used in 'Exact' mode.
     */
    bool benders_decomposition_use_tree_search_relative_positions = false;

    /**
     * Solve the open dimension X, open dimension Y and bin packing with
     * leftovers objectives with the tree search maximal spaces algorithm
     * through the sequential feasibility algorithm, instead of directly.
     */
    bool tree_search_maximal_spaces_use_sequential_feasibility = true;

    /**
     * Use the tree search on relative positions (only for the 'Feasibility'
     * objective with a single bin, and for the open dimension objectives;
     * only selected automatically in 'Exact' mode).
     */
    bool use_tree_search_relative_positions = false;

    /**
     * For the 'Feasibility' objective, solve the increasing subsets of the
     * largest items one after the other in the tree search on relative
     * positions. If 'false', only the set of all the items is solved.
     */
    bool tree_search_relative_positions_growing_subsets = true;

    /**
     * Use the global nonlinear programming algorithm (only for the
     * 'Feasibility' objective with a single convex bin; only selected
     * automatically in 'Exact' mode, if an item type has continuous
     * rotations). Requires SCIP.
     */
    bool use_global_nonlinear_programming = false;

    /** Initial maximum approximation ratio. */
    double initial_maximum_approximation_ratio = 0.10;

    /** Decrease factor for the maximum approximation ratio. */
    double maximum_approximation_ratio_factor = 0.75;

    /**
     * Minimum value of the maximum approximation ratio when it decreases.
     */
    double minimum_maximum_approximation_ratio = 0.005;

    /** Threshold to consider that a bin contains "many" items. */
    Counter many_items_in_bins_threshold = 16;

    /**
     * Threshold to consider that a bin x (resp. y) section - a full-height
     * (resp. full-width) strip as wide (resp. as tall) as the mean item -
     * contains "many" items, i.e. bin height (resp. width) / mean item
     * height (resp. width). With a single bin, when both sections contain
     * many items, the tree search maximal spaces algorithm is run instead of
     * the tree search for the 'Knapsack' and 'Feasibility' objectives.
     */
    Counter many_items_in_section_threshold = 4;

    /** Factor to consider that the number of copies of items is "high". */
    Counter many_item_type_copies_factor = 1;

    /**
     * Minimum number of copies (strictly) for an item type to be counted
     * towards whether tree_search_periodic_packing looks worth running.
     */
    Counter periodic_packing_copies_threshold = 16;

    /**
     * If the estimated maximum number of items fitting in a bin (by area
     * alone) is (strictly) below this threshold, also run the tree search
     * algorithm alongside tree_search_periodic_packing.
     */
    ItemPos periodic_packing_max_items_threshold = 64;

    /** Guides used in the tree search algorithm. */
    std::vector<GuideId> tree_search_guides;

    /**
     * Re-optimize the bins of the best solution at the end, to improve their
     * leftovers, in a not-anytime mode, for the 'BinPackingWithLeftovers'
     * objective.
     */
    bool post_process = true;

    /**
     * The last bin is re-optimized with the tree search in the post-process
     * only if it contains (strictly) fewer items than this threshold.
     */
    ItemPos post_process_last_bin_maximum_number_of_items = 32;

    /**
     * For VariableSizedBinPacking, in the sequential value correction
     * algorithm, restrict the bin types tried at each step to the ones in
     * which the remaining item type which fits in the smallest number of
     * available bins fits (see
     * 'SequentialValueCorrectionParameters::restrict_bin_types').
     */
    bool sequential_value_correction_restrict_bin_types = true;

    /**
     * For VariableSizedBinPacking, in the sequential value correction
     * algorithm, exponent of the factor applied to the initial profit of the
     * item types which compete for scarce bins (see
     * 'SequentialValueCorrectionParameters::
     * scarce_item_types_profit_factor_exponent'). 0 disables it.
     */
    double sequential_value_correction_scarce_item_types_profit_factor_exponent = 1.0;

    /**
     * Factor favoring the items which are large compared to the bins in the
     * initial profits of the sequential value correction algorithm (see
     * 'SequentialValueCorrectionParameters::
     * initial_profit_relative_space_factor').
     */
    double sequential_value_correction_initial_profit_relative_space_factor = 0.5;

    /**
     * In anytime mode, the sequential value correction algorithm corrects the
     * profits of the item types until correcting them can't improve the
     * solution anymore, then increases the effort of the subproblems.
     *
     * Correcting the profits can't improve the solution anymore once the fill
     * rates of the bins are uniform, that is, their spread is smaller than this
     * value (see 'SequentialValueCorrectionParameters::minimum_fill_rate_spread').
     */
    double sequential_value_correction_minimum_fill_rate_spread = 0.05;

    /**
     * In anytime mode, correcting the profits can't improve the solution
     * anymore after this number of consecutive iterations without improvement
     * (see 'SequentialValueCorrectionParameters::
     * maximum_number_of_iterations_without_improvement'). In the non-anytime
     * modes, only 'not_anytime_sequential_value_correction_number_of_iterations'
     * limits the number of iterations.
     */
    Counter sequential_value_correction_maximum_number_of_iterations_without_improvement = 100;

    /**
     * Size of the queue for the pricing knapsack subproblem of the column
     * generation algorithm.
     */
    NodeId column_generation_subproblem_tree_search_queue_size = 128;

    /**
     * Size of the queue for the feasibility subproblem of the Benders
     * decomposition algorithm.
     */
    NodeId benders_decomposition_subproblem_tree_search_queue_size = 128;

    /**
     * Maximum number of subproblem solves of the bottom-up enumeration of the
     * minimal infeasible subsets of an infeasible bin in the Benders
     * decomposition algorithm with the tree search on relative positions (0
     * disables it).
     */
    Counter benders_decomposition_bottom_up_maximum_number_of_subproblem_solves = 16;

    /**
     * Maximum number of cuts of the bottom-up enumeration of the minimal
     * infeasible subsets of an infeasible bin in the Benders decomposition
     * algorithm.
     */
    Counter benders_decomposition_bottom_up_maximum_number_of_cuts = 16;

    /**
     * Lift the no-good cuts of the Benders decomposition algorithm with the
     * tree search on relative positions.
     */
    bool benders_decomposition_use_lifting = false;

    /*
     * Parameters for anytime mode
     */

    /**
     * Initial size of the queue of the tree search in the single knapsack
     * subproblems of the sequential value correction algorithm.
     *
     * The effort of each algorithm of the subproblems is its own initial
     * effort multiplied by a growth factor, doubled each time correcting the
     * profits can't improve the solution anymore. The initial
     * efforts are chosen such that, in an iteration, the algorithms of a
     * subproblem take comparable times, so that an algorithm which doesn't
     * find the best solution of a subproblem doesn't slow down the
     * iteration.
     */
    NodeId anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size = 1;

    /**
     * Initial size of the queue of the tree search periodic packing in the
     * single knapsack subproblems of the sequential value correction algorithm
     * (see 'anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size').
     */
    NodeId anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size = 4;

    /**
     * Initial size of the queue of the tree search maximal spaces in the
     * single knapsack subproblems of the sequential value correction algorithm
     * (see 'anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size').
     */
    NodeId anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size = 1;

    /**
     * Initial factor of the maximum number of moves of the local search with
     * the direct trigonometry engine (see
     * 'not_anytime_local_search_maximum_number_of_moves_factor') in the
     * single knapsack subproblems of the sequential value correction algorithm
     * (see 'anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size').
     */
    Counter anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor = 4;

    /*
     * Parameters for non-anytime mode
     */

    /** Maximum approximation ratio. */
    double not_anytime_maximum_approximation_ratio = 0.05;

    /** Size of the queue in the tree search algorithm. */
    NodeId not_anytime_tree_search_queue_size = 512;

    /** Size of the queue in the tree search periodic packing algorithm. */
    NodeId not_anytime_tree_search_periodic_packing_queue_size = 16;

    /** Size of the queue in the tree search maximal spaces algorithm. */
    NodeId not_anytime_tree_search_maximal_spaces_queue_size = 4;

    /**
     * Size of the queue in the single knapsack subproblems of the sequential
     * value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = 128;

    /**
     * Size of the queue of the tree search periodic packing in the single
     * knapsack subproblems of the sequential value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size = 64;

    /**
     * Size of the queue of the tree search maximal spaces in the single
     * knapsack subproblems of the sequential value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = 4;

    /**
     * Factor of the maximum number of moves of the local search with the
     * direct trigonometry engine (see
     * 'not_anytime_local_search_maximum_number_of_moves_factor') in the
     * single knapsack subproblems of the sequential value correction
     * algorithm.
     */
    Counter not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor = 64;

    /**
     * Maximum number of iterations of the sequential value correction
     * algorithm. It also stops when correcting the profits can't improve the
     * solution anymore, see
     * 'sequential_value_correction_minimum_fill_rate_spread'.
     *
     * With 0 iterations, the sequential value correction algorithm is not
     * selected by the automatic selection of the bin packing objectives: the
     * tree search and the local search run instead.
     */
    Counter not_anytime_sequential_value_correction_number_of_iterations = 32;

    /** Number of iterations of the Benders decomposition algorithm. */
    Counter not_anytime_benders_decomposition_number_of_iterations = 32;

    /**
     * Maximum number of failed separations of the local search, after which
     * a sub-problem is considered infeasible.
     *
     * In 'Anytime' mode, there is no limit: the local search only stops with
     * the timer.
     */
    Counter not_anytime_local_search_maximum_number_of_failed_separations = 10;

    /**
     * Weighting scheme of the local search with the direct trigonometry and
     * black-box optimization engines.
     */
    LocalSearchWeightingScheme local_search_weighting_scheme = LocalSearchWeightingScheme::Multiplicative;

    /**
     * Maximum number of item moves per worker of the local search with the
     * direct trigonometry engine (see
     * 'LocalSearchParameters::maximum_number_of_moves'), divided by the
     * number of items: like the effort of a tree search with a given queue
     * size, the effort of the local search grows with the number of items.
     *
     * In 'Anytime' mode, there is no limit. -1 means no limit.
     */
    Counter not_anytime_local_search_maximum_number_of_moves_factor = -1;

    /**
     * Size of the queue in the bin packing subproblem of the dichotomic search
     * algorithm.
     */
    NodeId not_anytime_dichotomic_search_subproblem_tree_search_queue_size = 128;

    /**
     * In anytime mode, queue size of the tree search of the bin packing
     * subproblems of the dichotomic search algorithm from which the
     * sequential value correction algorithm also runs in them, when it is
     * selected: with a smaller queue size, a run of the sequential value
     * correction algorithm takes much longer than the tree search and the
     * local search, which find solutions as good; and the sequential value
     * correction algorithm already runs on the whole instance.
     */
    NodeId dichotomic_search_sequential_value_correction_minimum_queue_size = 16;

    /** Parameters for the instance reduction. */
    ReductionParameters reduction_parameters;
};

Output optimize(
        const Instance& instance,
        const OptimizeParameters& parameters = {});

}
}
