#pragma once

#include "packingsolver/rectangleguillotine/solution.hpp"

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

std::ostream& operator<<(std::ostream& os, const Block& block);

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
 * Cut tree of a bin, built from blocks and converted into a solution.
 *
 * Its node 0, the root, covers the bin without its hard trims, like the
 * depth-0 node of 'SolutionBuilder::add_bin'. The depth of a node is the one
 * of its parent plus 1.
 */
class BlockCutTree
{

public:

    /** Node of the cut tree. */
    struct Node
    {
        /** Depth of the node. */
        Depth depth = 0;

        /** Coordinates of the sides of the node. */
        Length l = 0;
        Length r = 0;
        Length b = 0;
        Length t = 0;

        /** Item type of the node if it is an item, -1 otherwise. */
        ItemTypeId item_type_id = -1;

        /** Children of the node, in increasing order of position. */
        std::vector<ItemPos> children;
    };

    /**
     * Constructor.
     *
     * 'blocks' are the blocks of bin type 'bin_type_id' (see
     * 'block_generation'); the cuts of depth 1 have orientation
     * 'first_cut_orientation', which is 'CutOrientation::Vertical' or
     * 'CutOrientation::Horizontal'.
     */
    BlockCutTree(
            const Instance& instance,
            BinTypeId bin_type_id,
            const std::vector<Block>& blocks,
            CutOrientation first_cut_orientation);

    /** Get a node. */
    const Node& node(ItemPos node_id) const { return nodes_[node_id]; }

    /**
     * Add a child of coordinates 'l', 'r', 'b', 't' to node 'parent_id',
     * after its other children, and return its id.
     */
    ItemPos add_node(
            ItemPos parent_id,
            Length l,
            Length r,
            Length b,
            Length t);

    /**
     * Place 'block' at the bottom-left corner ('x', 'y') of the region of
     * size 'width' x 'height' of node 'node_id', which has no children yet:
     * the region is cut to the size of the block, the rest is waste, and the
     * block is expanded into its items. The children of 'block' are blocks
     * of the cut tree, but not necessarily 'block' itself.
     */
    void add_block(
            ItemPos node_id,
            const Block& block,
            Length x,
            Length y,
            Length width,
            Length height);

    /** Convert the cut tree into a solution with a single bin. */
    Solution to_solution() const;

private:

    /*
     * Private methods
     */

    /** Return true iff the cuts of the children of a node of depth 'depth' are vertical. */
    bool cut_is_vertical(Depth depth) const;

    /**
     * Place the simple block 'block' at the bottom-left corner ('x', 'y') of
     * node 'node_id', of the size of the block.
     */
    void add_simple_block(
            ItemPos node_id,
            const Block& block,
            Length x,
            Length y);

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Bin type of the cut tree. */
    BinTypeId bin_type_id_;

    /** Blocks of the bin type. */
    const std::vector<Block>& blocks_;

    /** Orientation of the cuts of depth 1. */
    CutOrientation first_cut_orientation_;

    /** Cut thickness. */
    Length cut_thickness_;

    /** Nodes. */
    std::vector<Node> nodes_;

};

} // namespace rectangleguillotine
} // namespace packingsolver
