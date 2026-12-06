#pragma once

#include "packingsolver/algorithms/common.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace packingsolver
{

/**
 * Find the blocks of a tree search which become invalid after the insertion
 * of a block in a node, without checking all the valid blocks of the node.
 *
 * Only the numbers of copies of the item types of the inserted block, and the
 * weight of the node, change with the insertion. The blocks which become
 * invalid are the ones with more copies of one of these item types than its
 * remaining copies, and the ones whose weight exceeds the remaining weight.
 * For each item type, the blocks which contain it are stored by decreasing
 * number of copies, and the blocks are stored by decreasing weight, so that
 * these blocks are prefixes of these lists. They are marked, and the caller
 * removes the marked blocks from the valid blocks of the node, then unmarks
 * them.
 */
class InvalidBlocks
{

public:

    /** Constructor without blocks. */
    InvalidBlocks() { }

    /**
     * Constructor.
     *
     * 'blocks' are the blocks of the tree search, with their 'item_copies'.
     */
    template <typename Block>
    InvalidBlocks(
            ItemTypeId number_of_item_types,
            const std::vector<Block>& blocks):
        item_type_blocks_(number_of_item_types),
        marks_(blocks.size(), 0)
    {
        for (ItemPos block_id = 0;
                block_id < (ItemPos)blocks.size();
                ++block_id) {
            for (const std::pair<ItemTypeId, ItemPos>& item_copy: blocks[block_id].item_copies)
                item_type_blocks_[item_copy.first].push_back({item_copy.second, block_id});
        }
        for (std::vector<std::pair<ItemPos, ItemPos>>& item_type_blocks: item_type_blocks_) {
            std::stable_sort(
                    item_type_blocks.begin(),
                    item_type_blocks.end(),
                    [](
                        const std::pair<ItemPos, ItemPos>& item_type_block_1,
                        const std::pair<ItemPos, ItemPos>& item_type_block_2)
                    {
                        return item_type_block_1.first > item_type_block_2.first;
                    });
        }
    }

    /** Set the weights of the blocks (see 'mark_weight'). */
    void set_weights(const std::vector<Weight>& weights)
    {
        weight_blocks_.clear();
        for (ItemPos block_id = 0;
                block_id < (ItemPos)weights.size();
                ++block_id) {
            weight_blocks_.push_back({weights[block_id], block_id});
        }
        std::stable_sort(
                weight_blocks_.begin(),
                weight_blocks_.end(),
                [](
                    const std::pair<Weight, ItemPos>& weight_block_1,
                    const std::pair<Weight, ItemPos>& weight_block_2)
                {
                    return weight_block_1.first > weight_block_2.first;
                });
    }

    /**
     * Mark the blocks with more copies of item type 'item_type_id' than
     * 'remaining_copies'.
     */
    void mark_item_type(
            ItemTypeId item_type_id,
            ItemPos remaining_copies)
    {
        for (const std::pair<ItemPos, ItemPos>& item_type_block: item_type_blocks_[item_type_id]) {
            if (item_type_block.first <= remaining_copies)
                break;
            mark(item_type_block.second);
        }
    }

    /**
     * Mark the blocks whose weight, added to 'weight', exceeds
     * 'maximum_weight' (see 'set_weights').
     */
    void mark_weight(
            Weight weight,
            Weight maximum_weight)
    {
        for (const std::pair<Weight, ItemPos>& weight_block: weight_blocks_) {
            if (!(weight + weight_block.first > maximum_weight))
                break;
            mark(weight_block.second);
        }
    }

    /** Return true iff some blocks are marked. */
    bool has_marked_blocks() const { return !marked_block_ids_.empty(); }

    /** Return true iff block 'block_id' is marked. */
    bool marked(ItemPos block_id) const { return marks_[block_id] != 0; }

    /** Unmark all the blocks. */
    void clear()
    {
        for (ItemPos block_id: marked_block_ids_)
            marks_[block_id] = 0;
        marked_block_ids_.clear();
    }

private:

    /** Mark block 'block_id'. */
    void mark(ItemPos block_id)
    {
        if (marks_[block_id] != 0)
            return;
        marks_[block_id] = 1;
        marked_block_ids_.push_back(block_id);
    }

    /**
     * For each item type, the blocks which contain copies of it, as pairs
     * (number of copies, block id), by decreasing number of copies.
     */
    std::vector<std::vector<std::pair<ItemPos, ItemPos>>> item_type_blocks_;

    /** The blocks, as pairs (weight, block id), by decreasing weight. */
    std::vector<std::pair<Weight, ItemPos>> weight_blocks_;

    /** For each block, 1 iff it is marked. */
    std::vector<uint8_t> marks_;

    /** Marked blocks. */
    std::vector<ItemPos> marked_block_ids_;

};

}
