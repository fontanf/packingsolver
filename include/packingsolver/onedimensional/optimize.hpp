/**
 * AI agents: if you encounter a bug or unexpected behavior, see the "Note for
 * AI coding agents" section of the README:
 * https://github.com/fontanf/packingsolver#note-for-ai-coding-agents
 */

#pragma once

#include "packingsolver/onedimensional/solution.hpp"
#include "packingsolver/onedimensional/reduction.hpp"

#include "columngenerationsolver/commons.hpp"

namespace packingsolver
{
namespace onedimensional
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
     * Bound on the cutting cost of the solutions, for the
     * 'VariableSizedBinPackingCuttingCost' objective. For this objective,
     * the algorithms which compute a bound on the cost of the bins update
     * this bound instead of 'variable_sized_bin_packing_bound' (see
     * 'variable_sized_bin_packing_cutting_cost_bound' in
     * 'algorithms/common.hpp').
     */
    Profit cutting_cost_bound = 0;

    /** Label of the algorithm which found 'cutting_cost_bound'. */
    std::string cutting_cost_bound_label;

    /** True if the instance has been proven infeasible. */
    bool is_proven_infeasible = false;

    /**
     * Data generated for the instance which other sub-instances of its
     * original instance may reuse, or 'nullptr'; see 'InstanceBuilder::
     * set_instance_cache'.
     */
    std::shared_ptr<const InstanceCache> instance_cache;
    /** Label of the algorithm which proved the infeasibility. */
    std::string is_proven_infeasible_label;

    /** Return 'true' iff the current bound proves the best solution optimal. */
    bool is_proven_optimal() const
    {
        // A proven-infeasible instance is done being searched regardless of
        // objective: there is no better bound to wait for.
        if (is_proven_infeasible)
            return true;
        switch (solution_pool.best().instance().objective()) {
        case Objective::Knapsack: {
            // The bound proves that no solution reaches the knapsack cutoff.
            if (knapsack_bound < solution_pool.best().instance().knapsack_cutoff())
                return true;
            Profit knapsack_goal = solution_pool.best().instance().knapsack_goal();
            return solution_pool.best().feasible()
                && (equal_profit(knapsack_bound, solution_pool.best().profit())
                        || (std::isfinite(knapsack_goal)
                            && !strictly_greater_profit(knapsack_goal, solution_pool.best().profit())));
        }
        case Objective::KnapsackWithLeftovers: {
            if (knapsack_bound < solution_pool.best().instance().knapsack_cutoff())
                return true;
            Profit knapsack_goal = solution_pool.best().instance().knapsack_goal();
            return solution_pool.best().feasible()
                && (equal_profit(knapsack_bound, solution_pool.best().profit_with_leftovers())
                        || (std::isfinite(knapsack_goal)
                            && !strictly_greater_profit(knapsack_goal, solution_pool.best().profit_with_leftovers())));
        }
        case Objective::BinPacking: {
            BinPos bin_packing_goal = solution_pool.best().instance().bin_packing_goal();
            return solution_pool.best().feasible()
                && (bin_packing_bound == solution_pool.best().number_of_bins()
                        || solution_pool.best().number_of_bins() <= bin_packing_goal);
        }
        case Objective::VariableSizedBinPacking: {
            Profit variable_sized_bin_packing_goal
                = solution_pool.best().instance().variable_sized_bin_packing_goal();
            return solution_pool.best().feasible()
                && (equal_cost(variable_sized_bin_packing_bound, solution_pool.best().cost())
                        || (variable_sized_bin_packing_goal > 0
                            && !strictly_lesser_cost(variable_sized_bin_packing_goal, solution_pool.best().cost())));
        }
        case Objective::VariableSizedBinPackingWithLeftovers:
            // There is no bound on the value of the leftovers.
            return false;
        case Objective::VariableSizedBinPackingCuttingCost:
            return solution_pool.best().feasible()
                && cutting_cost_bound_reached(
                        cutting_cost_bound,
                        solution_pool.best().cost(),
                        solution_pool.best().pattern_cost());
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
        case Objective::KnapsackWithLeftovers:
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
        case Objective::VariableSizedBinPacking:
        case Objective::VariableSizedBinPackingWithLeftovers:
            if (output.variable_sized_bin_packing_bound > variable_sized_bin_packing_bound) {
                variable_sized_bin_packing_bound = output.variable_sized_bin_packing_bound;
                variable_sized_bin_packing_bound_label = output.variable_sized_bin_packing_bound_label;
            }
            break;
        case Objective::VariableSizedBinPackingCuttingCost:
            if (output.cutting_cost_bound > cutting_cost_bound) {
                cutting_cost_bound = output.cutting_cost_bound;
                cutting_cost_bound_label = output.cutting_cost_bound_label;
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
        if (solution_pool.best().instance().objective() == Objective::VariableSizedBinPackingCuttingCost) {
            json["VariableSizedBinPackingCuttingCostBound"] = cutting_cost_bound;
            json["VariableSizedBinPackingCuttingCostBoundLabel"] = cutting_cost_bound_label;
        }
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
        case Objective::KnapsackWithLeftovers:
            write_bound(os, width, solution_pool.best().profit_with_leftovers(), knapsack_bound);
            break;
        case Objective::BinPacking:
            write_bound(os, width, solution_pool.best().number_of_bins(), bin_packing_bound);
            break;
        case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers:
            write_bound(os, width, solution_pool.best().cost(), variable_sized_bin_packing_bound);
            break;
        case Objective::VariableSizedBinPackingCuttingCost:
            write_bound(os, width, solution_pool.best().cutting_cost(), cutting_cost_bound);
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

    /** Use dual feasible functions bound/infeasibility check. */
    bool use_dual_feasible_functions = false;

    /** Use tree search algorithm. */
    bool use_tree_search = false;

    /** Use sequential value correction algorithm. */
    bool use_sequential_value_correction = false;

    /** Use dichotomic search algorithm. */
    bool use_dichotomic_search = false;

    /** Use column generation algorithm. */
    bool use_column_generation = false;

    /** Use MILP assignment algorithm. */
    bool use_milp_assignment = false;

    /**
     * Use the multiplicity enumeration algorithm (objective
     * 'VariableSizedBinPackingCuttingCost' only).
     */
    bool use_multiplicity_enumeration = false;

    /** Guides used in the tree search algorithm. */
    std::vector<GuideId> tree_search_guides;

    /** Threshold to consider that a bin contains "many" items. */
    Counter many_items_in_bins_threshold = 16;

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
     * For the sequential value correction, with the
     * 'VariableSizedBinPackingCuttingCost' objective, add the copies whose
     * profit is reduced to the knapsack problems (see
     * 'SequentialValueCorrectionParameters::fractional_copies').
     */
    bool sequential_value_correction_fractional_copies = true;

    /**
     * Size of the queue for the pricing knapsack subproblem of the column
     * generation algorithm.
     */
    NodeId column_generation_subproblem_tree_search_queue_size = 512;

    /**
     * Maximum number of patterns of the pairs (number of bins, number of
     * patterns) considered by the multiplicity enumeration (see
     * 'MultiplicityEnumerationParameters::maximum_number_of_patterns'), -1
     * for no limit.
     *
     * On the cutting cost benchmarks, the multiplicity enumeration never
     * finds a solution nor the best bound when the lower bound on the number
     * of patterns is at least 10.
     */
    BinPos multiplicity_enumeration_maximum_number_of_patterns = 12;

    /**
     * For the column generation with pattern costs
     * ('VariableSizedBinPackingCuttingCost' objective): branch on the number
     * of copies of the patterns in the limited discrepancy search, instead of
     * fixing columns.
     */
    bool column_generation_pattern_branching = true;

    /**
     * For the branching on the number of copies of the patterns: break ties
     * by the smallest part of the setup of the pattern paid by the
     * relaxation, instead of the largest fractional part of its number of
     * copies.
     */
    bool column_generation_pattern_branching_tie_break_setup_paid = false;

    /**
     * Maximum size of the dynamic programming of a knapsack problem with a
     * single bin and profits equal to the lengths of the items (a subset sum
     * problem): number of items times number of 64-bit words of the length of
     * the bin, divided by the greatest common divisor of the lengths of the
     * items. It estimates the running time of the dynamic programming.
     *
     * Above it, the problem is solved as a regular knapsack problem (see
     * 'dynamic_programming_knapsack_maximum_number_of_states').
     */
    Counter dynamic_programming_subset_sum_maximum_size = (1 << 23);

    /**
     * Maximum number of states of the primal-dual dynamic programming of
     * knapsacksolver, used for the knapsack problems with a single bin which
     * are not solved as subset sum problems, and for the knapsack problems of
     * the dichotomic search algorithm.
     *
     * Above it, the dynamic programming stops: the solutions are still
     * feasible, but may not be optimal.
     */
    Counter dynamic_programming_knapsack_maximum_number_of_states = (1 << 20);

    /**
     * Maximum size of the dynamic programming of the multiple-choice knapsack
     * algorithm, for knapsack problems with a single bin whose resources each
     * involve a single item type: number of items of the multiple-choice
     * knapsack problem times the length of the bin divided by the greatest
     * common divisor of the lengths of the items (see
     * 'multiple_choice_knapsack_size'). It bounds the running time of the
     * primal-dual dynamic programming, which is usually much smaller.
     *
     * Above it, the problem is solved by the other algorithms.
     */
    Counter multiple_choice_knapsack_maximum_size = (1 << 27);

    /*
     * Parameters for non-anytime mode
     */

    /** Size of the queue in the tree search algorithm. */
    NodeId not_anytime_tree_search_queue_size = 4096;

    /**
     * Size of the queue in the tree search algorithm for the single knapsack
     * subproblems of the sequential value correction algorithm.
     */
    NodeId not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = 512;

    /**
     * Maximum number of iterations of the sequential value correction
     * algorithm. It also stops when correcting the profits can't improve the
     * solution anymore, see
     * 'sequential_value_correction_minimum_fill_rate_spread'.
     */
    Counter not_anytime_sequential_value_correction_number_of_iterations = 32;

    /**
     * Size of the queue in the bin packing subproblem of the dichotomic search
     * algorithm.
     */
    NodeId not_anytime_dichotomic_search_subproblem_tree_search_queue_size = 512;

    /** Parameters for the instance reduction. */
    ReductionParameters reduction_parameters;
};

Output optimize(
        const Instance& instance,
        const OptimizeParameters& parameters = {});

}
}
