#pragma once

#include "rectangleguillotine/block.hpp"

#include <atomic>
#include <mutex>
#include <unordered_map>

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * Cache of the blocks of the tree search maximal spaces of an instance; see
 * 'Instance::get_blocks'.
 */
struct BlocksCache
{
    /** Mutex held while computing the blocks. */
    std::mutex mutex;

    /**
     * True iff 'blocks' has been computed. 'blocks' is not modified once
     * computed, so it can then be read without the mutex.
     */
    std::atomic<bool> computed{false};

    /** Blocks of the tree search maximal spaces, for each bin type. */
    std::vector<std::vector<Block>> blocks;

    /**
     * True iff 'blocks' has been generated for the instance, and not copied
     * from its original instance.
     */
    bool generated = false;

    /**
     * If 'generated', for each bin type, true iff all its blocks have been
     * generated (see 'compute_blocks').
     */
    std::vector<bool> complete;

    /**
     * True iff the instance has been built with an instance cache (see
     * 'InstanceBuilder::set_instance_cache'), and its blocks are generated
     * rather than copied from it. Its blocks are then generated with its own
     * profits,
     * and returned in the output of 'optimize' (see 'Output::
     * instance_cache'). Its sub-instances (e.g. the reduced instance) don't
     * generate their own blocks: they copy the ones generated for it once
     * they need them.
     */
    bool generate_for_sub_instances = false;

    /**
     * If not 'nullptr', the original instance whose blocks are copied into
     * the instance once they are needed (see 'generate_for_sub_instances').
     * It must remain valid while the instance is used.
     */
    const Instance* deferred_original_instance = nullptr;

    /**
     * Mapping from the bin type ids of the instance to the ones of
     * 'deferred_original_instance'.
     */
    std::vector<BinTypeId> deferred_sub_to_orig_bin_type_ids;

    /**
     * Mapping from the item type ids of 'deferred_original_instance' to the
     * ones of the instance ('-1' for the item types whose blocks aren't
     * copied).
     */
    std::vector<ItemTypeId> deferred_orig_to_sub_item_type_ids;
};

/**
 * Data generated for some sub-instances of an instance, which other
 * sub-instances may reuse; see 'InstanceBuilder::set_instance_cache' and
 * 'Output::instance_cache'.
 *
 * The ids are the item type and bin type ids of the instance.
 */
struct InstanceCache
{
    /**
     * Blocks of the tree search maximal spaces, for each bin type. The
     * children of a block are before it.
     */
    std::vector<std::vector<Block>> blocks;

    /**
     * For each bin type, the copies of each item type of the sub-instances
     * for which all the blocks have been generated (see
     * 'compute_blocks'). 'blocks' then contains all the
     * blocks of the sub-instances with fewer copies.
     */
    std::vector<std::vector<std::vector<ItemPos>>> complete_item_copies;

    /** For each bin type, the id in 'blocks' of the block of each key. */
    std::vector<std::unordered_map<BlockKey, ItemPos, BlockKeyHasher, BlockKeyEqual>> block_ids;
};

/**
 * Copy blocks of an original instance into a sub-instance 'instance'.
 *
 * 'original_blocks' contains, for each bin type of the sub-instance, the
 * blocks of the original instance to copy, or 'nullptr'. The blocks of an
 * item type are only copied if it has an id in
 * 'orig_to_sub_item_type_ids'; the simple blocks of the other item types of
 * the sub-instance are added.
 *
 * If more than 'maximum_number_of_blocks' blocks of a bin type may be
 * copied (and it is not negative), only the best ones are, with the blocks
 * of a single item and their children.
 */
std::vector<std::vector<Block>> copy_blocks(
        const std::vector<const std::vector<Block>*>& original_blocks,
        const Instance& instance,
        const std::vector<ItemTypeId>& orig_to_sub_item_type_ids,
        ItemPos maximum_number_of_blocks = -1);

}
}
