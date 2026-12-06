#include "packingsolver/rectangle/post_process.hpp"

#include "packingsolver/rectangle/instance_builder.hpp"

#include "core/post_process.hpp"

using namespace packingsolver;
using namespace packingsolver::rectangle;

namespace
{

struct RectangleFamily
{
    using Instance = rectangle::Instance;
    using Solution = rectangle::Solution;
    using Output = rectangle::Output;
    using OptimizeParameters = rectangle::OptimizeParameters;
    using InstanceBuilder = rectangle::InstanceBuilder;
    using GroupIdenticalBinsOutput = rectangle::GroupIdenticalBinsOutput;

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
        return rectangle::optimize(instance, parameters);
    }
};

}

GroupIdenticalBinsOutput packingsolver::rectangle::group_identical_bins(
        const Solution& solution)
{
    return core::group_identical_bins<RectangleFamily>(solution);
}

Solution packingsolver::rectangle::reoptimize_bin_leftovers(
        const Solution& solution,
        BinPos bin_pos,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_bin_leftovers<RectangleFamily>(solution, bin_pos, parameters);
}

Solution packingsolver::rectangle::reoptimize_non_last_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_non_last_bins_leftovers<RectangleFamily>(solution, parameters);
}

Solution packingsolver::rectangle::reoptimize_all_bins_leftovers(
        const Solution& solution,
        const OptimizeParameters& parameters)
{
    return core::reoptimize_all_bins_leftovers<RectangleFamily>(solution, parameters);
}
