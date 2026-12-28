#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

struct TreeSearchHypergraphOutput: Output
{
    TreeSearchHypergraphOutput(const Instance& instance):
        Output(instance) { }

    /** Number of searches (one for each threshold). */
    Counter number_of_searches = 0;

    /** Number of forward labels kept by the last search. */
    Counter number_of_forward_labels = 0;

    /** Number of backward labels kept by the last search. */
    Counter number_of_backward_labels = 0;

    /** Number of elementary operations (see 'maximum_number_of_operations'). */
    Counter number_of_operations = 0;
};

struct TreeSearchHypergraphParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /**
     * Maximum number of states of the hypergraph. If the hypergraph of the
     * instance has more states, the algorithm stops immediately (if
     * negative: no maximum).
     */
    Counter maximum_number_of_states = -1;

    /**
     * Maximum number of elementary operations, a measure of the work of the
     * algorithm used in the non-anytime modes (if negative: no maximum): the
     * pairs of labels considered by the merges of the labels, and the leaves
     * and hyperarcs considered by the dynamic programming algorithms
     * computing the bounds, including the ones of the column generation
     * computing the multipliers of the Lagrangian relaxation. When it is
     * reached, the algorithm stops, as when the time limit is reached: it
     * returns the best solution found and the bound of the last complete
     * search.
     */
    Counter maximum_number_of_operations = -1;

    /**
     * Use the Lagrangian relaxation of the numbers of copies of the item
     * types for the bounds, with the multipliers of the linear relaxation of
     * the flow formulation (computed by column generation). Otherwise, the
     * bounds ignore the numbers of copies.
     */
    bool use_lagrangian_relaxation = true;

    /**
     * Subtract the penalties of the subset-row cuts of the column generation
     * from the profits of the labels (see 'ParityPenalty'), instead of only
     * from the profits of the patterns found.
     *
     * The result of the search is the same, but fewer labels are kept.
     */
    bool use_label_penalties = true;

    /**
     * Start the thresholds at the knapsack goal of the instance (see
     * 'Instance::knapsack_goal') when it is below the bound, instead of at
     * the bound.
     *
     * A single search then finds the best pattern reaching the goal, or
     * proves that there is none, which is what the calls which need a bound
     * want (e.g. the dual pricing calls of the column generation). But a
     * search at a lower threshold is more expensive: when a pattern well
     * above the goal exists, the first searches, from the bound, find it
     * faster, which is better with a limited number of operations.
     */
    bool start_at_knapsack_goal = false;

    /**
     * With the 'Knapsack' objective, when the knapsack goal of the instance
     * (see 'Instance::knapsack_goal') is below the bound, run widening
     * searches at the goal before the other searches. With an objective
     * other than 'Knapsack', the goal is the total profit: the widening
     * searches look for a pattern with all the items.
     *
     * A widening search only keeps the forward labels whose reduced profit
     * is at most a maximum loss below the best reduced profit of their state
     * ('dp'): it is much cheaper than a search at the goal, but it may miss
     * the patterns reaching the goal. The maximum loss starts small, and
     * grows by a constant factor after each widening search which doesn't
     * find a pattern reaching the goal, until a pattern is found or until
     * the maximum loss doesn't remove any label anymore.
     *
     * When the patterns reaching the goal are close to perfect fillings of
     * the bin (e.g. when the profits per unit area of the items are almost
     * equal, or with an objective other than 'Knapsack', where the profits
     * are the areas), the search at the goal keeps almost all the labels,
     * while a widening search with a small maximum loss finds one quickly.
     *
     * A widening search proves nothing: if no pattern is found, the other
     * searches run, from the thresholds they would start from otherwise.
     */
    bool use_widening = false;

    /**
     * Run the widening searches (see 'use_widening') in parallel with the
     * other searches instead of before them. The first one to find a pattern
     * reaching the knapsack goal, or to prove that there is none, stops the
     * other.
     *
     * Useful without maximum number of operations, when the other searches
     * are needed for the proof: the widening searches find the patterns
     * reaching the goal quickly, without waiting for the other searches, and
     * the other searches don't wait for the widening searches.
     */
    bool parallel_widening = false;

    /** Linear programming solver. */
    columngenerationsolver::SolverName linear_programming_solver_name
        = columngenerationsolver::SolverName::CLP;

    /**
     * Function returning the profit of the best solution known, for example
     * found by other algorithms running in parallel. The thresholds are never
     * below it.
     */
    std::function<Profit()> best_known_profit = []() { return 0.0; };
};

/**
 * Return 'true' iff the tree search hypergraph algorithm supports the
 * instance: it then finds an optimal solution, and proves it.
 *
 * On another instance, the features it doesn't support are ignored; the
 * solutions which don't satisfy them are not returned. The bounds are only
 * returned with a single bin.
 *
 * It supports the 'Knapsack' and 'Feasibility' objectives with a single bin,
 * any number of stages (or an unlimited number of stages), the 'NonExact',
 * 'Exact' and 'Roadef2018' cut types (any cut type with an unlimited number
 * of stages), any first stage orientation, the cut thickness, the item
 * rotations, the hard trims, the soft right and top trims and the resources.
 */
bool tree_search_hypergraph_supported(const Instance& instance);

/**
 * Get the number of states of the hypergraph of an instance supported by the
 * tree search hypergraph algorithm.
 */
Counter tree_search_hypergraph_number_of_states(const Instance& instance);

/**
 * Get the number of items of an instance supported by the tree search
 * hypergraph algorithm, counting for each item type at most the number of
 * copies which fit in the bin.
 *
 * The work of the algorithm is proportional to this number rather than to the
 * number of items of the instance: with many copies per item type (e.g. the
 * pricing subproblems of cutting stock problems), only a few of them fit in
 * the bin.
 */
Counter tree_search_hypergraph_number_of_items(const Instance& instance);

/**
 * Tree search hypergraph algorithm for the guillotine 2-dimensional knapsack
 * problem with a single bin.
 *
 * Bidirectional labeling algorithm in a decision hypergraph, with the
 * b-value as resource (Léonard and Clautiaux, 2026).
 *
 * The states of the hypergraph are the sub-plates of the patterns (with their
 * stage), and its hyperarcs are the guillotine cuts. A label of a state is
 * the vector of the numbers of copies of each item type of a pattern of the
 * state. The forward labels of a state are built from the forward labels of
 * the sources of its hyperarcs, the backward labels from the backward labels
 * of the targets and the forward labels of the other sources. A complete
 * pattern is a forward label of the bin, or the merge of the forward labels
 * of the sources of a hyperarc with a backward label of its target.
 *
 * For a threshold, the search returns all the patterns of profit at least
 * this threshold. The threshold is decreased until the best pattern found
 * reaches it.
 */
const TreeSearchHypergraphOutput tree_search_hypergraph(
        const Instance& instance,
        const TreeSearchHypergraphParameters& parameters = {});

}
}
