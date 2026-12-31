/**
 * Scaled relaxation
 *
 * The other problem types compute bounds from a onedimensional relaxation of
 * their instances, in which the lengths are the areas or the volumes of the
 * bins and of the items. These lengths may be large, and the column
 * generation which solves the relaxation then becomes slow: towards its end,
 * the profits of the items in its pricing knapsack problems are almost
 * proportional to their lengths, and the number of states of the dynamic
 * programming algorithm which solves them grows with the capacity.
 *
 * So, when the largest bin length divided by the greatest common divisor of
 * the item lengths exceeds a maximum size, the lengths are divided by a
 * factor before solving the instance: the item lengths are rounded down and
 * the bin lengths rounded up, so that the scaled instance remains a
 * relaxation. The items whose scaled length is 0 are removed.
 *
 * With the knapsack objective, the instance is never scaled.
 */

#pragma once

#include "packingsolver/onedimensional/optimize.hpp"

namespace packingsolver
{
namespace onedimensional
{

/**
 * Solve an instance, after scaling its lengths if they are larger than
 * 'maximum_size', and return its bounds and whether it is proven infeasible.
 *
 * The instance must only have lengths, costs, copies and profits; the
 * solutions of the output are not solutions of the instance.
 */
Output optimize_scaled_relaxation(
        const Instance& instance,
        const OptimizeParameters& parameters,
        Length maximum_size = (1 << 14));

}
}
