/**
 * Multiple-choice knapsack
 *
 * Solve knapsack problems with a single bin whose resources each involve a
 * single item type, by converting them into multiple-choice knapsack problems.
 *
 * With such resources, the profit of the copies of an item type in the bin
 * only depends on their number: the penalty of a penalized resource is charged
 * when the consumption of the copies crosses its capacity, and a hard resource
 * bounds the number of copies. Each item type is a group of the
 * multiple-choice knapsack problem, whose items are the numbers of copies of
 * the item type, with as weight their length, and as profit the profit of the
 * copies minus the penalties charged. At most one item of each group is
 * selected, and only the items with a positive profit are added.
 *
 * The multiple-choice knapsack problem is solved by the dynamic programming
 * of multiplechoiceknapsacksolver, over the length of the bin divided by the
 * greatest common divisor of the lengths of the item types.
 */

#pragma once

#include "packingsolver/onedimensional/optimize.hpp"

namespace packingsolver
{
namespace onedimensional
{

/**
 * Return 'true' iff the multiple-choice knapsack algorithm applies to an
 * instance.
 *
 * It applies to the instances with the 'Knapsack' objective and a single bin
 * with at least one resource, whose resources each involve at most one item
 * type, and without other constraints than the lengths.
 */
bool multiple_choice_knapsack_applies(const Instance& instance);

struct MultipleChoiceKnapsackOutput: Output
{
    /** Constructor. */
    MultipleChoiceKnapsackOutput(const Instance& instance):
        Output(instance) { }
};

struct MultipleChoiceKnapsackParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /**
     * Maximum number of states of the primal-dual dynamic programming; if it
     * is reached, the algorithm stops without solution. -1 for no limit.
     */
    Counter maximum_number_of_states = -1;
};

MultipleChoiceKnapsackOutput multiple_choice_knapsack(
        const Instance& instance,
        const MultipleChoiceKnapsackParameters& parameters);

}
}
