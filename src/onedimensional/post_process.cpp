#include "packingsolver/onedimensional/post_process.hpp"

#include <algorithm>
#include <map>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

Solution packingsolver::onedimensional::unify_items_order(
        const Solution& solution)
{
    // For each bin type and sorted items, the position of the first bin which
    // has them.
    std::map<std::pair<BinTypeId, std::vector<ItemTypeId>>, BinPos> first_bin_pos;
    Solution unified_solution(solution.instance());
    bool changed = false;
    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& bin = solution.bin(bin_pos);
        std::vector<ItemTypeId> item_type_ids;
        item_type_ids.reserve(bin.items.size());
        for (const SolutionItem& item: bin.items)
            item_type_ids.push_back(item.item_type_id);
        std::sort(item_type_ids.begin(), item_type_ids.end());
        auto it = first_bin_pos.insert({{bin.bin_type_id, std::move(item_type_ids)}, bin_pos}).first;
        BinPos order_bin_pos = it->second;
        if (order_bin_pos != bin_pos && !(solution.bin(order_bin_pos) == bin))
            changed = true;
        unified_solution.append_bin(solution, order_bin_pos, bin.copies);
    }
    if (!changed)
        return solution;
    if (solution.feasible() && !unified_solution.feasible())
        return solution;
    return unified_solution;
}

GroupIdenticalBinsOutput packingsolver::onedimensional::group_identical_bins(
        const Solution& solution)
{
    GroupIdenticalBinsOutput output(solution.instance());
    Solution grouped_solution = packingsolver::group_identical_bins(
            unify_items_order(solution));
    output.solution_pool.add(grouped_solution);
    return output;
}
