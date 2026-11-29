#pragma once

#include "packingsolver/onedimensional/solution.hpp"

namespace packingsolver
{
namespace onedimensional
{

struct GroupIdenticalBinsOutput: packingsolver::Output<Instance, Solution>
{
    GroupIdenticalBinsOutput(const Instance& instance):
        packingsolver::Output<Instance, Solution>(instance) { }
};

/**
 * Give the same order of items to the bins of a solution which have the same
 * bin type and the same items, whatever their order: the order of the first
 * of them.
 *
 * The bins are not grouped (see 'group_identical_bins'); their number of
 * copies is kept.
 *
 * The order of the items of a bin matters for the constraints of the bin
 * (nesting lengths, maximum weight after, ...), which only depend on its bin
 * type and on its items: since the order given to a bin is already the order
 * of a bin of the same bin type with the same items, these constraints are
 * still satisfied. If the solution returned by the feasibility callback is
 * infeasible while 'solution' is feasible, 'solution' is returned unchanged.
 */
Solution unify_items_order(const Solution& solution);

/**
 * Group identical bins of a solution together.
 *
 * Bins with the same bin type and the same items, whatever their order, are
 * merged into a single entry with the combined copy count (see
 * 'unify_items_order').
 */
GroupIdenticalBinsOutput group_identical_bins(const Solution& solution);

}
}
