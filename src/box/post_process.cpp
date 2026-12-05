#include "packingsolver/box/post_process.hpp"

#include "packingsolver/box/instance_builder.hpp"

#include "core/post_process.hpp"

using namespace packingsolver;
using namespace packingsolver::box;

namespace
{

struct BoxFamily
{
    using Instance = box::Instance;
    using Solution = box::Solution;
    using Output = box::Output;
    using OptimizeParameters = box::OptimizeParameters;
    using InstanceBuilder = box::InstanceBuilder;
    using GroupIdenticalBinsOutput = box::GroupIdenticalBinsOutput;

    static bool bin_is_empty(const SolutionBin& bin)
    {
        return bin.items.empty();
    }

    static std::vector<ItemPos> bin_item_copies(
            const SolutionBin& bin,
            ItemTypeId number_of_item_types)
    {
        std::vector<ItemPos> bin_item_copies(number_of_item_types, 0);
        for (const SolutionItem& solution_item: bin.items)
            bin_item_copies[solution_item.item_type_id]++;
        return bin_item_copies;
    }

    static Output optimize(
            const Instance& instance,
            const OptimizeParameters& parameters)
    {
        return box::optimize(instance, parameters);
    }
};

}

GroupIdenticalBinsOutput packingsolver::box::group_identical_bins(
        const Solution& solution)
{
    return core::group_identical_bins<BoxFamily>(solution);
}

Solution packingsolver::box::reoptimize_bin_leftovers(
        const Solution& solution,
        BinPos bin_pos,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_bin_leftovers<BoxFamily>(solution, bin_pos, parameters);
}

Solution packingsolver::box::reoptimize_non_last_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_non_last_bins_leftovers<BoxFamily>(solution, parameters);
}

Solution packingsolver::box::reoptimize_all_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_all_bins_leftovers<BoxFamily>(solution, parameters);
}
