#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "rectangleguillotine/instance_cache.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

namespace
{

Instance build_original_instance()
{
    // A 10x10 bin and four oriented item types of two copies.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::BinPacking);
    instance_builder.set_number_of_stages_unlimited();
    instance_builder.add_bin_type(10, 10);
    std::vector<std::pair<Length, Length>> item_types_dimensions = {
        {6, 10}, {4, 10}, {5, 5}, {3, 7}};
    for (const std::pair<Length, Length>& dimensions: item_types_dimensions) {
        ItemTypeId item_type_id = instance_builder.add_item_type(
                dimensions.first,
                dimensions.second,
                true);
        instance_builder.set_item_type_copies(item_type_id, 2);
    }
    return instance_builder.build();
}

Instance build_sub_instance(
        const Instance& original_instance,
        const std::shared_ptr<const InstanceCache>& instance_cache)
{
    // A knapsack sub-instance with all the item types of the original
    // instance, whose profits are their areas, as in the pricing of the
    // column generation.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_parameters(original_instance.parameters());
    instance_builder.set_original_instance(original_instance);
    instance_builder.set_instance_cache(instance_cache);
    BinTypeId bin_type_id = instance_builder.add_bin_type_from_original_instance(0);
    instance_builder.set_bin_type_copies(bin_type_id, 1);
    for (ItemTypeId original_item_type_id = 0;
            original_item_type_id < original_instance.number_of_item_types();
            ++original_item_type_id) {
        const ItemType& original_item_type = original_instance.item_type(original_item_type_id);
        ItemTypeId item_type_id = instance_builder.add_item_type_from_original_instance(original_item_type_id);
        instance_builder.set_item_type_profit(item_type_id, original_item_type.area());
        instance_builder.set_item_type_copies(item_type_id, original_item_type.copies);
    }
    return instance_builder.build();
}

OptimizeParameters tree_search_maximal_spaces_parameters()
{
    OptimizeParameters parameters;
    parameters.verbosity_level = 0;
    parameters.optimization_mode = OptimizationMode::NotAnytimeDeterministic;
    parameters.use_tree_search_maximal_spaces = true;
    return parameters;
}

}

TEST(RectangleGuillotineInstanceCache, GeneratedBlocks)
{
    // Without blocks in the instance cache, the blocks of the sub-instance
    // are generated with its profits, and returned in the output.
    Instance instance = build_original_instance();
    Instance sub_instance = build_sub_instance(instance, nullptr);
    rectangleguillotine::Output output = optimize(sub_instance, tree_search_maximal_spaces_parameters());
    ASSERT_NE(output.instance_cache, nullptr);
    EXPECT_FALSE(output.instance_cache->blocks[0].empty());
    // The instance is small: all its blocks are generated.
    EXPECT_EQ(output.instance_cache->complete_item_copies[0].size(), 1);

    // Merging them twice into the cache of the instance doesn't add
    // duplicates.
    std::vector<ItemTypeId> sub_to_orig_item_type_ids = {0, 1, 2, 3};
    std::shared_ptr<const InstanceCache> instance_cache = InstanceBuilder::merge_instance_caches(
            instance,
            nullptr,
            *output.instance_cache,
            sub_to_orig_item_type_ids,
            {0});
    std::size_t number_of_blocks = instance_cache->blocks[0].size();
    EXPECT_EQ(number_of_blocks, output.instance_cache->blocks[0].size());
    instance_cache = InstanceBuilder::merge_instance_caches(
            instance,
            instance_cache,
            *output.instance_cache,
            sub_to_orig_item_type_ids,
            {0});
    EXPECT_EQ(instance_cache->blocks[0].size(), number_of_blocks);

    // A sub-instance with the same copies gets all its blocks from the
    // cache: no blocks are generated for it.
    Instance sub_instance_2 = build_sub_instance(instance, instance_cache);
    rectangleguillotine::Output output_2 = optimize(sub_instance_2, tree_search_maximal_spaces_parameters());
    EXPECT_EQ(output_2.instance_cache, nullptr);
    EXPECT_EQ(output_2.solution_pool.best().profit(), output.solution_pool.best().profit());
}

TEST(RectangleGuillotineInstanceCache, ComputeBlocksComplete)
{
    // A 10x10 bin and two oriented items of 6x10 and 4x10: all the blocks
    // are generated.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages_unlimited();
    instance_builder.add_bin_type(10, 10);
    ItemTypeId item_type_id_1 = instance_builder.add_item_type(6, 10, true);
    instance_builder.set_item_type_profit(item_type_id_1, 66);
    ItemTypeId item_type_id_2 = instance_builder.add_item_type(4, 10, true);
    instance_builder.set_item_type_profit(item_type_id_2, 40);
    Instance instance = instance_builder.build();
    std::vector<bool> complete;
    compute_blocks(instance, BlockParameters(), nullptr, &complete);
    EXPECT_TRUE(complete[0]);

    // With a single block, the generation stops before the block of the two
    // items.
    BlockParameters block_parameters;
    block_parameters.maximum_number_of_blocks = 1;
    compute_blocks(instance, block_parameters, nullptr, &complete);
    EXPECT_FALSE(complete[0]);
}
