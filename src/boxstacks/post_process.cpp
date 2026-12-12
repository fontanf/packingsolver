#include "packingsolver/boxstacks/post_process.hpp"

#include "packingsolver/boxstacks/instance_builder.hpp"

#include "core/post_process.hpp"

using namespace packingsolver;
using namespace packingsolver::boxstacks;

namespace
{

struct BoxStacksFamily
{
    using Instance = boxstacks::Instance;
    using Solution = boxstacks::Solution;
    using Output = boxstacks::Output;
    using OptimizeParameters = boxstacks::OptimizeParameters;
    using InstanceBuilder = boxstacks::InstanceBuilder;
    using GroupIdenticalBinsOutput = boxstacks::GroupIdenticalBinsOutput;

    static bool bin_is_empty(const SolutionBin& bin)
    {
        return bin.stacks.empty();
    }

    static std::vector<ItemPos> bin_item_copies(
            const SolutionBin& bin,
            ItemTypeId number_of_item_types)
    {
        std::vector<ItemPos> bin_item_copies(number_of_item_types, 0);
        for (const SolutionStack& solution_stack: bin.stacks)
            for (const SolutionItem& solution_item: solution_stack.items)
                bin_item_copies[solution_item.item_type_id]++;
        return bin_item_copies;
    }

    static Output optimize(
            const Instance& instance,
            const OptimizeParameters& parameters)
    {
        return boxstacks::optimize(instance, parameters);
    }
};

}

GroupIdenticalBinsOutput packingsolver::boxstacks::group_identical_bins(
        const Solution& solution)
{
    return core::group_identical_bins<BoxStacksFamily>(solution);
}

Solution packingsolver::boxstacks::reoptimize_bin_leftovers(
        const Solution& solution,
        BinPos bin_pos,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_bin_leftovers<BoxStacksFamily>(solution, bin_pos, parameters);
}

Solution packingsolver::boxstacks::reoptimize_non_last_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_non_last_bins_leftovers<BoxStacksFamily>(solution, parameters);
}

Solution packingsolver::boxstacks::reoptimize_all_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_all_bins_leftovers<BoxStacksFamily>(solution, parameters);
}
