#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * MILP three spaces algorithm.
 *
 * Solve a single bin 'Knapsack' instance restricted to the patterns with
 * three spaces: a first cut divides the bin into a first space and a
 * subplate, and a second cut divides the subplate into two spaces. In each
 * space, the items are stacked along the first cut: on top of each other if
 * the first cut is horizontal, side by side if it is vertical.
 *
 * The MILP model has a variable for the position of each cut and, for each
 * item type and each space, the number of copies of the item type in the
 * space.
 *
 * The patterns found by the tree searches are built from the combinations of
 * items of largest efficiency. In the pricing subproblems of the column
 * generation, they often miss the patterns made of a few items of large
 * profit with a lot of waste around them, which this algorithm finds
 * exactly when they have this structure.
 *
 * The bound of the model is only valid for this structure: it is not
 * reported.
 *
 * If the orientation of the first stage of the instance is 'Any', a model
 * with a horizontal first cut and a model with a vertical first cut are
 * solved in parallel.
 */

struct MilpThreeSpacesParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    /**
     * Disable the primal heuristics of the MILP solver.
     *
     * In the pricing subproblems of the column generation, the knapsack
     * cutoff is close to the optimum: the solutions found by the heuristics
     * are rarely above it, and on the hard pricing subproblems, the
     * heuristics take a significant part of the time.
     */
    bool disable_heuristics = false;
};

/**
 * Return 'true' iff the 'milp_three_spaces' algorithm supports the instance.
 */
bool milp_three_spaces_supported(const Instance& instance);

const Output milp_three_spaces(
        const Instance& instance,
        const MilpThreeSpacesParameters& parameters = {});

}
}
