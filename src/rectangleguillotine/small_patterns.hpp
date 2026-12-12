#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * Small patterns algorithm.
 *
 * Enumerate the guillotine patterns with few items of a single bin
 * 'Knapsack' instance.
 *
 * The patterns of the subsets of items are enumerated by decreasing profit
 * of the items, and the subsets which can't reach a profit strictly greater
 * than the best known one are pruned.
 *
 * A guillotine pattern is a slicing tree: the dimensions of the patterns of
 * a subset of items are obtained by placing the patterns of the two parts of
 * a bipartition of the subset side by side or one above the other. For each
 * subset, only the Pareto-minimal dimensions which fit in the bin are kept.
 * A subset which has none doesn't fit in the bin, nor do its supersets.
 *
 * These patterns are often missed by the tree searches, whose blocks are
 * built from the combinations of items of largest efficiency, for example
 * in the pricing subproblems of the column generation, where a few items of
 * large profit with a lot of waste around them may be the best pattern.
 */

struct SmallPatternsOutput: Output
{
    SmallPatternsOutput(const Instance& instance):
        Output(instance) { }

    /** Largest maximum number of items of the enumerations completed. */
    ItemPos maximum_number_of_items = 0;
};

struct SmallPatternsParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /**
     * Maximum number of items of the patterns.
     *
     * If negative, the enumeration is repeated with a maximum number of
     * items which grows by one each time, until the end of the time limit or
     * until all the patterns have been enumerated.
     */
    ItemPos maximum_number_of_items = -1;

    /**
     * Profit of the best solution known by the other algorithms: the
     * subsets which can't reach a strictly greater profit are pruned.
     */
    std::function<Profit()> best_known_profit = []() { return 0.0; };
};

/**
 * Return 'true' iff the 'small_patterns' algorithm supports the instance.
 */
bool small_patterns_supported(const Instance& instance);

const SmallPatternsOutput small_patterns(
        const Instance& instance,
        const SmallPatternsParameters& parameters = {});

}
}
