#pragma once

#include "packingsolver/rectangleguillotine/instance.hpp"

#include "optimizationtools/utils/utils.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * A rectangleguillotine block: a rectangular envelope filled by items
 * packed via guillotine cuts.
 *
 * Leaf blocks (is_simple = true) are uniform cx×cy grids of a single item
 * type.  Combined blocks (is_simple = false) are formed by placing two
 * sub-blocks side by side along either axis; child_1_id and child_2_id are
 * indices into the per-bin block list and always refer to earlier entries
 * (the list is built bottom-up).  The cut tree is reconstructed on demand
 * in to_solution from this hierarchical structure.
 */
struct Block
{
    /** Envelope dimensions (.w = width, .h = height). */
    Rectangle rect = {0, 0};

    Area item_area = 0;
    Profit item_profit = 0;
    Weight weight = 0;
    ItemPos number_of_items = 0;

    std::vector<std::pair<ItemTypeId, ItemPos>> item_copies;

    /**
     * Consumption of each resource of the bin type of the block, indexed by
     * resource id, when the block is alone in the bin: the consumption of
     * the copies of an item type in the block starts at the first entry of
     * its schedule (see 'Resource::item_consumptions'). The blocks whose
     * consumption exceeds the capacity of a resource which is not penalized
     * are not generated. Empty iff the bin type has no resources.
     */
    std::vector<double> resource_consumption;

    /**
     * Ids of the resources of the bin type of the block consumed by its item
     * types, sorted (see 'compute_resource_ids').
     */
    std::vector<ResourceId> resource_ids;

    /**
     * Leaf block (is_simple = true): a cx×cy grid of one item type.
     * rect.w = cx * item_type.width(rotate) + (cx-1) * cut_thickness
     * rect.h = cy * item_type.height(rotate) + (cy-1) * cut_thickness
     */
    bool is_simple = false;
    ItemTypeId item_type_id = -1;
    bool rotate = false;

    /**
     * Combined block (is_simple = false): two sub-blocks placed side by side.
     * child_1_id and child_2_id are indices into the flat block list for the
     * bin; they are always smaller than this block's own index (children are
     * appended before the parent).
     * cut_is_vertical: true = vertical cut (children placed left/right, X-direction).
     *                  false = horizontal cut (children placed bottom/top, Y-direction).
     */
    bool cut_is_vertical = false;
    ItemPos child_1_id = -1;
    ItemPos child_2_id = -1;

    double fill_rate() const
    {
        return (rect.w > 0 && rect.h > 0)?
            (double)item_area / ((Area)rect.w * rect.h):
            0.0;
    }

    double efficiency() const
    {
        return (rect.w > 0 && rect.h > 0)?
            (double)item_profit / ((Area)rect.w * rect.h):
            0.0;
    }
};

/**
 * Parameters for 'compute_blocks'.
 */
struct BlockParameters
{
    /** Maximum number of blocks to generate. */
    ItemPos maximum_number_of_blocks = 10000;
};

std::ostream& operator<<(std::ostream& os, const Block& block);

/**
 * Key of a block: two blocks with the same key are equivalent for the tree
 * search maximal spaces.
 */
struct BlockKey
{
    Length width;
    Length height;
    std::vector<std::pair<ItemTypeId, ItemPos>> item_copies;
};

struct BlockKeyHasher
{
    std::size_t operator()(const BlockKey& key) const
    {
        std::size_t hash = 0;
        optimizationtools::hash_combine(hash, std::hash<Length>{}(key.width));
        optimizationtools::hash_combine(hash, std::hash<Length>{}(key.height));
        for (const auto& item_copy: key.item_copies) {
            optimizationtools::hash_combine(hash, std::hash<ItemTypeId>{}(item_copy.first));
            optimizationtools::hash_combine(hash, std::hash<ItemPos>{}(item_copy.second));
        }
        return hash;
    }
};

struct BlockKeyEqual
{
    bool operator()(
            const BlockKey& block_key_1,
            const BlockKey& block_key_2) const
    {
        return block_key_1.width == block_key_2.width
            && block_key_1.height == block_key_2.height
            && block_key_1.item_copies == block_key_2.item_copies;
    }
};

inline BlockKey make_key(const Block& block)
{
    return {block.rect.w, block.rect.h, block.item_copies};
}

/**
 * Generate the simple blocks of an item type for a bin type: the grids of
 * copies of the item type, in each of its orientations, which fit in the
 * bin and don't exceed the capacity of a resource which is not penalized.
 */
std::vector<Block> compute_simple_blocks(
        const Instance& instance,
        BinTypeId bin_type_id,
        ItemTypeId item_type_id);

/**
 * Generate guillotine blocks for each bin type of the instance.
 *
 * Returns one vector of blocks per bin type (indexed by BinTypeId).
 *
 * If 'timer' is not 'nullptr' and needs to end, the generation stops and the
 * blocks returned are incomplete.
 *
 * If 'complete' is not 'nullptr', it is set, for each bin type, to true iff
 * all its blocks have been generated: no block has been dropped because of
 * the limits, and the generation hasn't been stopped. The blocks don't
 * depend on the profits of the item types then, and the blocks of a
 * sub-instance with fewer copies are the ones whose items it contains.
 */
std::vector<std::vector<Block>> compute_blocks(
        const Instance& instance,
        const BlockParameters& parameters = {},
        const optimizationtools::Timer* timer = nullptr,
        std::vector<bool>* complete = nullptr);

} // namespace rectangleguillotine
} // namespace packingsolver
