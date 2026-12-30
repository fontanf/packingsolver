/**
 * Mandatory bins
 *
 * For the variable-sized bin packing objectives, the 'copies_min' bins of each
 * bin type are mandatory: a solution must contain them, even if they are
 * empty. The algorithms which may pack all the items without using all the
 * mandatory bins complete their solutions with the missing mandatory bins,
 * empty, before reporting them.
 */

#pragma once

#include "packingsolver/algorithms/common.hpp"

namespace packingsolver
{

/**
 * Return a copy of 'solution' with the missing mandatory bins of each bin
 * type added, empty ('solution' itself if it misses none).
 *
 * The empty bins are added before the bins of 'solution', so that its last
 * bin, whose leftovers matter for the objectives with leftovers, stays last.
 */
template <typename Solution>
Solution add_mandatory_bins(const Solution& solution)
{
    if (solution.number_of_infeasible_bin_copies_min() == 0)
        return solution;
    const auto& instance = solution.instance();
    Solution new_solution(instance);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        BinPos missing_copies = instance.bin_type(bin_type_id).copies_min
            - solution.bin_copies(bin_type_id);
        if (missing_copies > 0)
            new_solution.append_empty_bin(bin_type_id, missing_copies);
    }
    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        new_solution.append_bin(
                solution,
                bin_pos,
                solution.bin(bin_pos).copies);
    }
    return new_solution;
}

}
