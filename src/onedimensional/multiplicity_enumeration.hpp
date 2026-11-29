/**
 * Multiplicity enumeration
 *
 * Algorithm for the 'VariableSizedBinPackingCuttingCost' objective with a
 * single bin type: the cost of a solution with R bins and k different
 * patterns is c R + s k, where c is the cost of a bin and s the cost of a
 * pattern.
 *
 * The pairs (R, k) are considered by increasing cost, starting from lower
 * bounds on the number of bins and on the number of patterns. For a pair, the
 * vectors of multiplicities x_1 >= ... >= x_k >= 1 of the patterns with
 * x_1 + ... + x_k = R are enumerated. Once the multiplicities are fixed, the
 * problem of finding the k patterns is a small integer linear program, with a
 * variable a_ij for the number of copies of item type i in pattern j:
 * - copies_min_i <= sum_j x_j a_ij <= copies_i for each item type i;
 * - 1 <= sum_i l_i a_ij <= L for each pattern j (and the maximum weight).
 *
 * Before solving the integer linear program of a vector of multiplicities,
 * necessary conditions are checked:
 * - for each item type independently, some numbers of copies a_1, ..., a_k of
 *   the item type in the patterns produce a number of copies between its
 *   minimum and maximum numbers of copies;
 * - a pattern of multiplicity x contains at most floor(copies_i / x) copies
 *   of item type i, which bounds its length; the length of the patterns,
 *   counted with their multiplicities, must be at least the length of the
 *   smallest numbers of copies which can be produced;
 * - an item type can't be in a pattern of multiplicity larger than its
 *   maximum number of copies; the item types which can only be in the
 *   patterns of the smallest multiplicities must fit in them.
 * The vectors of multiplicities which satisfy them are then sorted by
 * decreasing number of combinations of the first condition (summed in
 * logarithm over the item types), so that the most flexible ones are tried
 * first.
 *
 * The first feasible pair is optimal. Each pair proven infeasible gives a
 * lower bound: the cost of the next pair.
 *
 * The number of vectors of multiplicities grows quickly with the number of
 * patterns: the algorithm targets the solutions with few patterns; the other
 * algorithms cover the other cases.
 */

#pragma once

#include "packingsolver/onedimensional/optimize.hpp"

#include "mathoptsolverscmake/mathopt.hpp"

namespace packingsolver
{
namespace onedimensional
{

struct MultiplicityEnumerationOutput: Output
{
    /** Constructor. */
    MultiplicityEnumerationOutput(const Instance& instance):
        Output(instance) { }


    /** Number of pairs (number of bins, number of patterns) considered. */
    Counter number_of_pairs = 0;

    /** Number of vectors of multiplicities enumerated. */
    Counter number_of_multiplicities = 0;

    /** Number of integer linear programs solved. */
    Counter number_of_milps = 0;
};

struct MultiplicityEnumerationParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /** MILP solver. */
    mathoptsolverscmake::SolverName solver
        = mathoptsolverscmake::SolverName::Highs;

    /**
     * Lower bound on the number of bins, for example from the linear
     * relaxation of the cutting stock problem (see
     * 'column_generation_number_of_bins_lower_bound' in
     * 'algorithms/column_generation.hpp'). The bound on the total length of
     * the items is used if it is larger.
     */
    BinPos number_of_bins_lower_bound = 0;
};

/**
 * Return 'true' iff the multiplicity enumeration applies to an instance: the
 * 'VariableSizedBinPackingCuttingCost' objective, a single bin type without
 * fixed items, positive bin and pattern costs, and no constraint other than
 * the lengths and the maximum weight.
 */
bool multiplicity_enumeration_applies(const Instance& instance);

MultiplicityEnumerationOutput multiplicity_enumeration(
        const Instance& instance,
        const MultiplicityEnumerationParameters& parameters = {});

}
}
