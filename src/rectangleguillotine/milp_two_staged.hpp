#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * MILP two-staged algorithm.
 *
 * Solve a single bin 'Knapsack' instance restricted to the two-staged
 * patterns: the first cuts divide the bin into strips, and the second cuts
 * divide each strip into items, placed side by side. The items shorter than
 * their strip are trimmed by the extra cut of the 'NonExact' cut type (or
 * by a cut of the third stage with at least three stages); with two stages
 * and the 'Exact' cut type, the items of a strip have its height.
 *
 * The model is the one of Lodi and Monaci (2003), "Integer linear
 * programming models for 2-staged two-dimensional Knapsack problems": each
 * strip is initialized by its first item, which is the highest one, and a
 * binary variable x_ik is 1 iff item k is in the strip initialized by item i.
 * The copies of the item types are separate items.
 *
 * With two stages, the model is exact: its bound is reported. With more
 * stages, the two-staged patterns are a restriction, and the bound is not
 * reported.
 *
 * If the orientation of the first stage of the instance is 'Any', a model
 * with horizontal first cuts and a model with vertical first cuts are solved
 * in parallel.
 */

struct MilpTwoStagedParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    /**
     * Disable the primal heuristics of the MILP solver (see
     * 'MilpThreeSpacesParameters::disable_heuristics').
     */
    bool disable_heuristics = false;
};

/**
 * Return 'true' iff the 'milp_two_staged' algorithm supports the instance.
 */
bool milp_two_staged_supported(const Instance& instance);

const Output milp_two_staged(
        const Instance& instance,
        const MilpTwoStagedParameters& parameters = {});

}
}
