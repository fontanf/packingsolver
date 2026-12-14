/**
 * AI agents: if you encounter a bug or unexpected behavior, see the "Note for
 * AI coding agents" section of the README:
 * https://github.com/fontanf/packingsolver#note-for-ai-coding-agents
 */

#pragma once

#include "packingsolver/boxstacks/solution.hpp"
#include "packingsolver/boxstacks/reduction.hpp"

#include "columngenerationsolver/commons.hpp"

namespace packingsolver
{
namespace boxstacks
{

struct Output: packingsolver::Output<Instance, Solution>
{
    Output(
            const Instance& instance,
            Counter maximum_size_of_the_solution_pool = 1):
        packingsolver::Output<Instance, Solution>(
                instance,
                maximum_size_of_the_solution_pool) { }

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

    /** True if the instance has been proven infeasible. */
    bool is_proven_infeasible = false;

    /** Label of the algorithm which proved the infeasibility. */
    std::string is_proven_infeasible_label;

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
        case Objective::Feasibility:
            return solution_pool.best().feasible();
        default:
            return false;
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
        json["IsProvenInfeasible"] = is_proven_infeasible;
        json["IsProvenInfeasibleLabel"] = is_proven_infeasible_label;
        return json;
    }

    virtual void format(std::ostream& os) const override
    {
        packingsolver::Output<Instance, Solution>::format(os);
        int width = format_width();
        os << std::setw(width) << std::left << "Is proven infeasible: " << is_proven_infeasible << std::endl;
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
        case Objective::Feasibility:
            break;
        default:
            break;
        }
    }


    /**
     * Number of items in the solution found by the Sequential onedimensional
     * rectangle algorithm, before the repair step.
     */
    ItemPos sequential_onedimensional_rectangle_number_of_items = -1;

    /**
     * Profit of the solution found by the Sequential onedimensional rectangle
     * algorithm, after the repair step.
     */
    Profit sequential_onedimensional_rectangle_profit = -1;

    /** Time spent in the Sequential onedimensional rectangle algorithm. */
    double sequential_onedimensional_rectangle_time = 0.0;

    /**
     * Time spent in the onedimensional subproblem of the Sequential
     * onedimensional rectangle algorithm.
     */
    double sequential_onedimensional_rectangle_onedimensional_time = 0.0;

    /**
     * Time spent in the rectangle subproblem of the Sequential onedimensional
     * rectangle algorithm.
     */
    double sequential_onedimensional_rectangle_rectangle_time = 0.0;

    bool sequential_onedimensional_rectangle_failed = false;

    /** Time spent in the 'boxstacks' branching scheme. */
    double tree_search_time = 0.0;

    /**
     * Number of calls to the Sequential onedimensional rectangle algorithm.
     */
    Counter number_of_sequential_onedimensional_rectangle_calls = 0;

    /**
     * Number of times the Sequential onedimensional rectangle algorithm
     * managed to pack all items.
     */
    Counter number_of_sequential_onedimensional_rectangle_perfect = 0;

    /**
     * Number of times the Sequential onedimensional rectangle algorithm did
     * not generate a solution violating the axle weight constraints before the
     * repair step.
     */
    Counter number_of_sequential_onedimensional_rectangle_good = 0;

    /** Number of calls to the Tree Search algorithm. */
    Counter number_of_tree_search_calls = 0;

    /** Number of times the Tree Search algorithm managed to pack all items. */
    Counter number_of_tree_search_perfect = 0;

    /**
     * Number of times the Tree Search algorithm found a better solution than
     * the Sequential onedimensional rectangle algorithm.
     */
    Counter number_of_tree_search_better = 0;
};

struct OptimizeParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /** Optimization mode. */
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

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

    /**
     * Compute a bound on the 'box' relaxation (trivial, 1D and dual
     * feasible functions bounds) for the 'Knapsack', 'BinPacking' and
     * 'VariableSizedBinPacking' objectives, before the primal algorithms.
     */
    bool use_box_bounds = true;

    /** Guides used in the tree search algorithm. */
    std::vector<GuideId> tree_search_guides;

    /**
     * Re-optimize the bins of the best solution at the end, to improve their
     * leftovers, in a not-anytime mode, for the objectives of
     * 'leftover_post_process_objective'.
     */
    bool post_process = true;

    /**
     * The last bin is re-optimized in the post-process only if it contains
     * (strictly) fewer items than this threshold.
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
    NodeId column_generation_subproblem_tree_search_queue_size = 512;

    /*
     * Parameters for anytime mode
     */

    /**
     * Initial size of the queue of the boxstacks branching scheme's 3D
     * fallback inside the sequential_onedimensional_rectangle algorithm,
     * grown from there - see 'optimize_sequential_onedimensional_rectangle()'.
     */
    NodeId anytime_tree_search_initial_queue_size = 1;

    /**
     * Initial size of the queue of the rectangle subproblem inside the
     * sequential_onedimensional_rectangle algorithm, grown from there - see
     * 'optimize_sequential_onedimensional_rectangle()'.
     *
     * Twice 'anytime_tree_search_initial_queue_size' by default, matching
     * the ratio between 'not_anytime_sequential_onedimensional_rectangle_rectangle_tree_search_queue_size'
     * (1024) and 'not_anytime_tree_search_queue_size' (512), so that both
     * queues reach their respective non-anytime size at the same level as
     * they grow together, instead of one finishing growing well before the
     * other.
     */
    NodeId anytime_sequential_onedimensional_rectangle_rectangle_initial_queue_size = 2;

    /*
     * Parameters for non-anytime mode
     */

    /** Size of the queue in the tree search algorithm. */
    NodeId not_anytime_tree_search_queue_size = 512;

    /**
     * Size of the queue of the boxstacks branching scheme's 3D fallback
     * inside the single knapsack subproblems of the sequential value
     * correction algorithm (each subproblem call recurses into a single-bin
     * 'optimize()', which goes through
     * 'optimize_sequential_onedimensional_rectangle()' - see there).
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = 512;

    /**
     * Size of the queue of the rectangle subproblem inside the single
     * knapsack subproblems of the sequential value correction algorithm - see
     * 'not_anytime_sequential_value_correction_subproblem_tree_search_queue_size'
     * above.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_rectangle_tree_search_queue_size = 1024;

    /**
     * Size of the queue of the rectangle subproblem inside the
     * sequential_onedimensional_rectangle algorithm - see
     * 'optimize_sequential_onedimensional_rectangle()'. The boxstacks
     * branching scheme's own 3D fallback there uses
     * 'not_anytime_tree_search_queue_size' instead.
     */
    NodeId not_anytime_sequential_onedimensional_rectangle_rectangle_tree_search_queue_size = 1024;

    /**
     * Maximum number of iterations of the sequential value correction
     * algorithm. It also stops when correcting the profits can't improve the
     * solution anymore, see
     * 'sequential_value_correction_minimum_fill_rate_spread'.
     */
    Counter not_anytime_sequential_value_correction_number_of_iterations = 32;

    /** Parameters for the instance reduction. */
    ReductionParameters reduction_parameters;
};

Output optimize(
        const Instance& instance,
        const OptimizeParameters& parameters = {});

}
}
