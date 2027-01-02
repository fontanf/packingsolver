/**
 * Multiplicity enumeration
 *
 * Algorithm for the 'VariableSizedBinPackingCuttingCost' objective with a
 * single bin type: the cost of a solution with R bins and k different
 * patterns is c R + s k, where c is the cost of a bin and s the cost of a
 * pattern.
 *
 * The pairs (R, k) are considered by increasing cost, starting from lower
 * bounds on the number of bins and on the number of patterns. Each item type
 * is in at least one pattern, so the lower bound on the number of patterns is
 * the bound L2 of Martello and Toth for packing one copy of each item type.
 * The pairs with more patterns than a given maximum are skipped (see
 * 'MultiplicityEnumerationParameters::maximum_number_of_patterns'). For a pair, the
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
 * The patterns of the largest multiplicities are the most constrained ones:
 * during the enumeration, once the multiplicities x_1 >= ... >= x_p of a
 * prefix are fixed, contents a_1, ..., a_p of these patterns are searched such
 * that the remaining minimum numbers of copies fit in the remaining bins:
 *   sum_i l_i max(0, copies_min_i - sum_j x_j a_ij) <= (R - x_1 - ... - x_p) L.
 * Equivalently, the loss of these patterns, x_j L minus the length of the
 * copies which cover minimum numbers of copies, is at most the slack
 * R L - sum_i copies_min_i l_i in total. A pattern of multiplicity x then has
 * a waste of at most the remaining slack divided by x, which leaves few
 * contents to the patterns of large multiplicities. If no contents exist, all
 * the vectors of multiplicities starting with the prefix are skipped. The
 * search is interrupted after a maximum number of nodes, in which case the
 * prefix is kept.
 *
 * The vectors of multiplicities which satisfy the conditions are then sorted
 * by decreasing number of combinations of the first condition (summed in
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

    /** Number of prefixes of vectors of multiplicities checked. */
    Counter number_of_prefix_checks = 0;

    /** Number of prefixes proven infeasible. */
    Counter number_of_prefixes_infeasible = 0;

    /** Number of prefix checks interrupted by the maximum number of nodes. */
    Counter number_of_prefix_checks_interrupted = 0;

    /**
     * 'true' iff pairs with more patterns than the maximum number of patterns
     * have been skipped.
     */
    bool maximum_number_of_patterns_reached = false;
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

    /**
     * Maximum number of multiplicities of the prefixes checked (see the
     * comment at the top of this file).
     */
    BinPos prefix_check_maximum_length = 3;

    /** Maximum number of nodes of the search of a prefix check. */
    Counter prefix_check_maximum_number_of_nodes = 1000000;

    /**
     * Maximum number of patterns of the pairs considered, -1 for no limit.
     *
     * The number of vectors of multiplicities grows quickly with the number
     * of patterns, so the pairs with many patterns can't be considered within
     * a reasonable time. The pairs with more patterns are skipped; once the
     * first of them is reached, the bound isn't updated anymore (the pairs of
     * smaller cost aren't all proven infeasible), and the solutions found
     * afterwards, with at most this number of patterns, aren't proven
     * optimal.
     */
    BinPos maximum_number_of_patterns = -1;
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
