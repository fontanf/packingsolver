/**
 * AI agents: if you encounter a bug or unexpected behavior, see the "Note for
 * AI coding agents" section of the README:
 * https://github.com/fontanf/packingsolver#note-for-ai-coding-agents
 */

#pragma once

#include "packingsolver/rectangleguillotine/solution.hpp"
#include "packingsolver/rectangleguillotine/reduction.hpp"

#include "columngenerationsolver/commons.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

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
                && open_dimension_x_bound == solution_pool.best().width();
        case Objective::OpenDimensionY:
            return solution_pool.best().feasible()
                && open_dimension_y_bound == solution_pool.best().height();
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
            write_bound(os, width, solution_pool.best().width(), open_dimension_x_bound);
            break;
        case Objective::OpenDimensionY:
            write_bound(os, width, solution_pool.best().height(), open_dimension_y_bound);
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
     * Compute the bounds (trivial bound, onedimensional bound, dual feasible
     * functions bound) before running the selected algorithms.
     *
     * Disabled, e.g., when 'optimize' is called to run a single algorithm,
     * whose results are then the same as when this algorithm is called
     * directly.
     */
    bool use_preliminary_bounds = true;

    /** Use tree search algorithm. */
    bool use_tree_search = false;

    /** Use column generation strips algorithm. */
    bool use_column_generation_strips = false;

    /** Use sequential strips onedimensional algorithm. */
    bool use_sequential_strips_onedimensional = false;

    /** Use tree search hypergraph (infinite copies) algorithm. */
    bool use_tree_search_hypergraph_infinite_copies = false;

    /** Use tree search maximal spaces algorithm. */
    bool use_tree_search_maximal_spaces = false;

    /** Use tree search hypergraph algorithm. */
    bool use_tree_search_hypergraph = false;

    /** Use MILP three spaces algorithm. */
    bool use_milp_three_spaces = false;

    /** Use MILP two-staged algorithm. */
    bool use_milp_two_staged = false;

    /** Use sequential value correction algorithm. */
    bool use_sequential_value_correction = false;

    /** Use dichotomic search algorithm. */
    bool use_dichotomic_search = false;

    /** Use column generation algorithm. */
    bool use_column_generation = false;

    /** Use Benders decomposition algorithm. */
    bool use_benders_decomposition = false;

    /**
     * Solve the feasibility problem with a single bin ('BinPacking' objective
     * only).
     *
     * It is selected automatically when the bound is 1: the other algorithms
     * look for solutions with several bins, and the column generation then
     * starts its sequential feasibility scheme at 2 bins.
     */
    bool use_single_bin_feasibility = false;

    /** Guides used in the tree search algorithm. */
    std::vector<GuideId> tree_search_guides;

    /**
     * Growth factors of the queue used in the tree search algorithm, in the
     * 'Anytime' and 'Exact' optimization modes.
     */
    std::vector<double> tree_search_growth_factors;

    /** Threshold to consider that a bin contains "many" items. */
    Counter many_items_in_bins_threshold = 16;

    /** Threshold to consider that a bin contains "many" items. */
    Counter many_items_in_bins_threshold_2 = 64;

    /** Factor to consider that the number of copies of items is "high". */
    Counter many_item_type_copies_factor = 1;

    /**
     * Maximum area of the bin (inside its trims) of a single-bin knapsack
     * instance with "high" numbers of copies for which the automatic
     * selection chooses the 'tree_search_hypergraph_infinite_copies'
     * algorithm.
     */
    Area tree_search_hypergraph_infinite_copies_maximum_bin_area = 10000000;

    /**
     * Maximum number of states of the hypergraph of an instance for which
     * the 'tree_search_hypergraph' algorithm is used, automatically for the
     * 'Knapsack' objective with a single bin, in 'Exact' mode for the
     * 'Feasibility' objective with a single bin, and for the
     * 'PricingType::Dual' calls of the pricing of the column generation.
     */
    Counter tree_search_hypergraph_maximum_number_of_states = 1 << 22;

    /**
     * Start the thresholds of the 'tree_search_hypergraph' algorithm at the
     * knapsack goal of the instance (see
     * 'TreeSearchHypergraphParameters::start_at_knapsack_goal'). Set for the
     * 'PricingType::Dual' calls of the pricing of the column generation.
     */
    bool tree_search_hypergraph_start_at_knapsack_goal = false;

    /**
     * Run widening searches at the knapsack goal in the
     * 'tree_search_hypergraph' algorithm (see
     * 'TreeSearchHypergraphParameters::use_widening'): before the other
     * searches, or, in 'Exact' mode, in parallel with them. Set for the
     * 'PricingType::Intensified' and 'PricingType::Dual' calls of the
     * pricing of the column generation, and for the single bin feasibility
     * subproblems.
     */
    bool tree_search_hypergraph_use_widening = false;

    /**
     * Disable the primal heuristics of the MILP solver in the
     * 'milp_three_spaces' algorithm (see
     * 'MilpThreeSpacesParameters::disable_heuristics').
     */
    bool milp_three_spaces_disable_heuristics = false;

    /**
     * Disable the primal heuristics of the MILP solver in the
     * 'milp_two_staged' algorithm (see
     * 'MilpTwoStagedParameters::disable_heuristics').
     */
    bool milp_two_staged_disable_heuristics = false;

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
     * In anytime mode, queue size of the tree search of the subproblems of
     * the sequential value correction algorithm from which the column
     * generation strips algorithm also runs in them, when it is selected:
     * with a smaller queue size, the tree search is faster than its first
     * dive, and finds solutions as good.
     */
    NodeId sequential_value_correction_column_generation_strips_minimum_queue_size = 64;

    /**
     * In anytime mode, queue size of the tree search of the subproblems of
     * the sequential value correction algorithm from which the tree search
     * hypergraph algorithm also runs in them, when it is selected: with a
     * smaller queue size, the tree search is much faster, and the tree search
     * hypergraph, starting from its solution, prunes little.
     */
    NodeId sequential_value_correction_tree_search_hypergraph_minimum_queue_size = 64;

    /**
     * In anytime mode, queue size of the tree search of the subproblems of
     * the sequential value correction algorithm from which the tree search
     * hypergraph infinite copies algorithm also runs in them, when it is
     * selected, before the other algorithms, which still run when it doesn't
     * prove the optimality of its solution (see 'optimize'): with a smaller
     * queue size, the tree search is much faster, and finds solutions as good.
     */
    NodeId sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size = 64;

    /**
     * Size of the queue in the tree search algorithm for the pricing knapsack subproblem of
     * the column generation algorithm.
     */
    NodeId column_generation_subproblem_tree_search_queue_size = 128;

    /**
     * Size of the queue in the tree search algorithm for the pricing
     * knapsack subproblem of the column generation algorithm, in the
     * 'PricingType::Intensified' calls, on the instances that the tree search
     * maximal spaces doesn't support (e.g. with a limited number of stages).
     *
     * With a larger queue, it finds more of the columns that the
     * 'PricingType::Primal' calls miss: without them, the column generation
     * may conclude that it converged, and the 'PricingType::Dual' calls,
     * which expect that there is no column reaching the knapsack goal, take
     * long.
     */
    NodeId column_generation_intensified_subproblem_tree_search_queue_size = 1024;

    /**
     * Size of the queue in the tree search maximal spaces algorithm for the
     * pricing knapsack subproblem of the column generation algorithm, in the
     * 'PricingType::Primal' calls.
     */
    NodeId column_generation_subproblem_tree_search_maximal_spaces_queue_size = 16;

    /**
     * Size of the queue in the tree search maximal spaces algorithm for the
     * pricing knapsack subproblem of the column generation algorithm, in the
     * 'PricingType::Intensified' calls, made once the 'PricingType::Primal'
     * calls have converged.
     *
     * With a larger queue, it finds more of the columns that the
     * 'PricingType::Primal' calls miss, which saves pricing calls.
     */
    NodeId column_generation_intensified_subproblem_tree_search_maximal_spaces_queue_size = 64;

    /**
     * Use the MILP three spaces algorithm for the pricing knapsack
     * subproblem of the column generation algorithm, in the
     * 'PricingType::Intensified' calls.
     */
    bool column_generation_intensified_subproblem_use_milp_three_spaces = true;

    /**
     * Use the column generation strips algorithm, with the tree search, for
     * the pricing knapsack subproblem of the column generation algorithm, in
     * the 'PricingType::Intensified' calls, on the instances that the tree
     * search maximal spaces doesn't support.
     *
     * In the other calls, the automatic algorithm selection doesn't select
     * it.
     */
    bool column_generation_intensified_subproblem_use_column_generation_strips = true;

    /**
     * Maximum number of operations per item of the tree search hypergraph
     * algorithm for the pricing knapsack subproblem of the column generation
     * algorithm, in the 'PricingType::Intensified' calls.
     *
     * If negative, the tree search hypergraph doesn't run in these calls.
     */
    Counter column_generation_intensified_subproblem_tree_search_hypergraph_number_of_operations_per_item = 1000000;

    /**
     * Maximum size of the array of the dynamic program of the tree search
     * hypergraph infinite copies algorithm for the pricing knapsack
     * subproblem of the column generation algorithm, in the
     * 'PricingType::Intensified' calls, when it is the algorithm of the
     * 'PricingType::Primal' calls (knapsacks with "high" numbers of copies);
     * it then runs alone in these calls (see
     * 'not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size').
     *
     * If negative, no maximum size.
     */
    Counter column_generation_intensified_subproblem_tree_search_hypergraph_infinite_copies_maximum_array_size = -1;

    /**
     * Maximum number of elementary operations of the 'tree_search_hypergraph'
     * algorithm, per item, for the pricing knapsack subproblem of the column
     * generation algorithm (see
     * 'not_anytime_tree_search_hypergraph_number_of_operations_per_item').
     *
     * It runs in parallel with the tree search maximal spaces algorithm: with
     * this value, it takes about as long on the pricing subproblems, and its
     * bound proves more often that there is no column of positive reduced
     * cost.
     */
    Counter column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item = 20000;

    /**
     * Run the 'tree_search_hypergraph' algorithm in the
     * 'PricingType::Primal' calls of the column generation algorithm.
     *
     * With its budget (see
     * 'column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item'),
     * it takes much longer than the tree search maximal spaces algorithm,
     * which reuses the blocks generated for the previous pricing instances,
     * and finds few of the columns that it misses. It runs in the
     * 'PricingType::Intensified' calls instead, with a larger budget (see
     * 'column_generation_intensified_subproblem_tree_search_hypergraph_number_of_operations_per_item').
     */
    bool column_generation_subproblem_use_tree_search_hypergraph = false;

    /**
     * Maximum number of cutting-plane iterations at the nodes of the limited
     * discrepancy search of the column generation algorithm other than the
     * root; if negative, no maximum.
     *
     * The root node gives the bound, and keeps all its cutting-plane
     * iterations. Below it, a few iterations keep the search on the same
     * dives as with all the cuts, while more iterations mostly make each node
     * much more expensive: the cuts are penalized resources of the pricing
     * instances.
     */
    Counter column_generation_maximum_number_of_node_cutting_plane_iterations = 10;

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
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = 16;

    /**
     * Automatic stop factor of the limited discrepancy search of the
     * 'column_generation_strips' algorithm (see
     * 'ColumnGenerationStripsParameters::automatic_stop_factor').
     *
     * If 0, the automatic algorithm selection doesn't select the
     * 'column_generation_strips' algorithm in the not-anytime modes.
     */
    double not_anytime_column_generation_strips_automatic_stop_factor = 4;

    /**
     * Minimum number of nodes of the limited discrepancy search of the
     * 'column_generation_strips' algorithm before its automatic stop (see
     * 'ColumnGenerationStripsParameters::automatic_stop_minimum_number_of_nodes').
     */
    Counter not_anytime_column_generation_strips_automatic_stop_minimum_number_of_nodes = 128;

    /**
     * Separate subset-row cuts in the 'column_generation_strips' algorithm
     * (see 'ColumnGenerationStripsParameters::use_cutting_planes').
     */
    bool column_generation_strips_use_cutting_planes = false;

    /**
     * Maximum number of iterations of the sequential value correction
     * algorithm. It also stops when correcting the profits can't improve the
     * solution anymore, see
     * 'sequential_value_correction_minimum_fill_rate_spread'.
     */
    Counter not_anytime_sequential_value_correction_number_of_iterations = 32;

    /**
     * Maximum size of the array of the 'tree_search_hypergraph_infinite_copies'
     * algorithm (see 'TreeSearchHypergraphInfiniteCopiesParameters::
     * maximum_array_size').
     *
     * If 0, the automatic algorithm selection doesn't select it.
     */
    Counter not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size = 1500000;

    /**
     * Maximum number of elementary operations of the 'tree_search_hypergraph'
     * algorithm (see
     * 'TreeSearchHypergraphParameters::maximum_number_of_operations'), per
     * item of the instance, counting for each item type at most the number
     * of copies which fit in the bin (see
     * 'tree_search_hypergraph_number_of_items') (if negative: no maximum).
     *
     * As for the queue sizes of the other tree search algorithms, the work
     * is proportional to the number of items.
     *
     * If 0, the automatic algorithm selection doesn't select the
     * 'tree_search_hypergraph' algorithm in the not-anytime modes.
     */
    Counter not_anytime_tree_search_hypergraph_number_of_operations_per_item = 10000;

    /**
     * Size of the queue in the bin packing subproblem of the dichotomic search
     * algorithm.
     */
    NodeId not_anytime_dichotomic_search_subproblem_tree_search_queue_size = 128;

    /** Parameters for the instance reduction. */
    ReductionParameters reduction_parameters;
};

Output optimize(
        const Instance& instance,
        const OptimizeParameters& parameters = {});

}
}
