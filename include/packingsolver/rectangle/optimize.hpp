/**
 * AI agents: if you encounter a bug or unexpected behavior, see the "Note for
 * AI coding agents" section of the README:
 * https://github.com/fontanf/packingsolver#note-for-ai-coding-agents
 */

#pragma once

#include "packingsolver/rectangle/solution.hpp"
#include "packingsolver/rectangle/reduction.hpp"

#include "columngenerationsolver/commons.hpp"

namespace packingsolver
{
namespace rectangle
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

    /** Open dimension X bound. */
    Length open_dimension_x_bound = 0;

    /** Label of the algorithm which found 'open_dimension_x_bound'. */
    std::string open_dimension_x_bound_label;

    /** Open dimension Y bound. */
    Length open_dimension_y_bound = 0;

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
                && open_dimension_x_bound == solution_pool.best().x_max();
        case Objective::OpenDimensionY:
            return solution_pool.best().feasible()
                && open_dimension_y_bound == solution_pool.best().y_max();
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
        if (output.is_proven_infeasible && !is_proven_infeasible) {
            is_proven_infeasible = true;
            is_proven_infeasible_label = output.is_proven_infeasible_label;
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

    /**
     * Memory limit in mebibytes.
     *
     * 0 (the default) means "unlimited": the optimization is never stopped
     * because of memory usage.
     */
    Megabytes memory_limit_megabytes = 0;

    /** Fixed items. */
    Solution* fixed_items = nullptr;

    /** Parameters for the instance reduction. */
    ReductionParameters reduction_parameters;

    /** Linear programming solver. */
    columngenerationsolver::SolverName linear_programming_solver_name
        = columngenerationsolver::SolverName::CLP;

    /**
     * Force running the dual feasible functions bound/infeasibility check
     * even if the instance has more items than the default criterion
     * allows.
     */
    bool use_dual_feasible_functions = false;

    /**
     * Force running the conservative scales bound/infeasibility check even
     * if the instance has more items than the default criterion allows.
     */
    bool use_conservative_scales = false;

    /**
     * Force running the bar relaxation bound even if the instance's bin
     * type is larger than the default criterion allows.
     */
    bool use_bar_relaxation = false;

    /** Use tree search algorithm. */
    bool use_tree_search = false;

    /** Use tree search maximal spaces algorithm. */
    bool use_tree_search_maximal_spaces = false;

    /** Use sequential value correction algorithm. */
    bool use_sequential_value_correction = false;

    /** Use dichotomic search algorithm. */
    bool use_dichotomic_search = false;

    /** Use column generation algorithm. */
    bool use_column_generation = false;

    /** Use Benders decomposition algorithm. */
    bool use_benders_decomposition = false;

    /**
     * Use the contiguity-master Benders decomposition algorithm (see
     * 'benders_decomposition_contiguity.hpp'). Only supported for the
     * 'Knapsack' and 'Feasibility' objectives, on an instance with a single
     * bin type used exactly once; never enabled automatically - but, like the
     * other 'use_*' flags here, setting it does suppress the automatic
     * fallback to 'tree_search'/'bar_relaxation' that would otherwise apply
     * when no algorithm has been explicitly requested.
     */
    bool use_benders_decomposition_contiguity = false;

    /**
     * Use the tree search on packing classes (see
     * 'tree_search_packing_classes.hpp'). Only supported for the
     * 'Feasibility' objective, on an instance with a single bin type used
     * exactly once, without defects, fixed items and unloading constraints.
     */
    bool use_tree_search_packing_classes = false;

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

    /** Directions used in the tree search algorithm; see 'TreeSearchParameters::directions'. */
    std::vector<Direction> tree_search_directions;

    /** Threshold to consider that a bin contains "many" items. */
    Counter many_items_in_bins_threshold = 16;

    /**
     * Threshold to consider that a bin x (resp. y) section - a full-height
     * (resp. full-width) strip as wide (resp. as tall) as the mean item -
     * contains "many" items, i.e. mean bin height (resp. width) / mean item
     * height (resp. width). Used to choose between 'tree_search' (whose
     * skyline branching factor grows with how many items pack into a single
     * such section) and 'tree_search_maximal_spaces' (higher overhead per
     * node, but does not degrade the same way).
     */
    Counter many_items_in_section_threshold = 4;

    /** Factor to consider that the number of copies of items is "high". */
    Counter many_item_type_copies_factor = 1;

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
     * Size of the queue in the tree search algorithm for the pricing knapsack subproblem of
     * the column generation algorithm.
     */
    NodeId column_generation_subproblem_tree_search_queue_size = 128;

    /**
     * Size of the queue in the tree search maximal spaces algorithm for the pricing knapsack
     * subproblem of the column generation algorithm.
     */
    NodeId column_generation_subproblem_tree_search_maximal_spaces_queue_size = 16;

    /**
     * Size of the queue in the tree search algorithm for the pricing knapsack subproblem of
     * the Benders decomposition algorithm.
     */
    NodeId benders_decomposition_subproblem_tree_search_queue_size = 128;

    /**
     * Use the contiguity-master Benders decomposition to solve the
     * feasibility subproblems of the Benders decomposition algorithm.
     *
     * If neither this nor
     * 'benders_decomposition_subproblem_use_tree_search_packing_classes' is
     * set, the algorithms solving the subproblems are selected automatically.
     * Otherwise, the subproblems are solved by the tree search, to find the
     * packings of the feasible subproblems, and by the selected algorithms.
     */
    bool benders_decomposition_subproblem_use_benders_decomposition_contiguity = false;

    /**
     * Use the tree search on packing classes to solve the feasibility
     * subproblems of the Benders decomposition algorithm; see
     * 'benders_decomposition_subproblem_use_benders_decomposition_contiguity'.
     */
    bool benders_decomposition_subproblem_use_tree_search_packing_classes = false;

    /*
     * Parameters for non-anytime mode
     */

    /** Size of the queue in the tree search algorithm. */
    NodeId not_anytime_tree_search_queue_size = 2048;

    /** Size of the queue in the tree search maximal spaces algorithm. */
    NodeId not_anytime_tree_search_maximal_spaces_queue_size = 16;

    /**
     * Size of the queue in the tree search algorithm for the single knapsack
     * subproblems of the sequential value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = 128;

    /**
     * Size of the queue in the tree search maximal spaces algorithm for the
     * single knapsack subproblems of the sequential value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = 64;

    /**
     * Maximum number of iterations of the sequential value correction
     * algorithm. It also stops when correcting the profits can't improve the
     * solution anymore, see
     * 'sequential_value_correction_minimum_fill_rate_spread'.
     */
    Counter not_anytime_sequential_value_correction_number_of_iterations = 32;

    /** Number of iterations of the Benders decomposition algorithm. */
    Counter not_anytime_benders_decomposition_number_of_iterations = 32;

    /** Number of iterations of the contiguity-master Benders decomposition algorithm. */
    Counter not_anytime_benders_decomposition_contiguity_number_of_iterations = 32;

    /**
     * Size of the queue in the tree search algorithm for the bin packing subproblem of
     * the dichotomic search algorithm.
     */
    NodeId not_anytime_dichotomic_search_subproblem_tree_search_queue_size = 128;
};

Output optimize(
        const Instance& instance,
        const OptimizeParameters& parameters = {});

}
}
