/**
 * Knapsack with leftovers
 *
 * Solve knapsack problems with leftovers ('KnapsackWithLeftovers' objective)
 * with a single bin by solving a sequence of knapsack problems.
 *
 * The value of a solution is the profit of its items plus the refund of its
 * leftover, which decreases with the length used. So an optimal solution is
 * a solution of largest profit for its length used. These solutions are
 * enumerated by solving the knapsack problem with a bin of the length of the
 * bin type, then again with a bin of the length used by the previous
 * solution minus one, until the profit of the remaining solutions plus the
 * largest refund can't reach the best solution found.
 */

#pragma once

#include "packingsolver/onedimensional/optimize.hpp"

namespace packingsolver
{
namespace onedimensional
{

struct KnapsackWithLeftoversOutput: Output
{
    /** Constructor. */
    KnapsackWithLeftoversOutput(const Instance& instance):
        Output(instance) { }

    /** Number of knapsack problems solved. */
    Counter number_of_knapsack_solves = 0;
};

struct KnapsackWithLeftoversParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /** Parameters of the knapsack problems. */
    OptimizeParameters knapsack_parameters;
};

KnapsackWithLeftoversOutput knapsack_with_leftovers(
        const Instance& instance,
        const KnapsackWithLeftoversParameters& parameters);

}
}
