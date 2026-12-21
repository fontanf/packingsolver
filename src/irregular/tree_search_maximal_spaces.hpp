#pragma once

#include "packingsolver/irregular/optimize.hpp"

#include "irregular/trapezoid_slider.hpp"
#include "irregular/empty_spaces.hpp"
#include "irregular/shape_simplification.hpp"

#include "algorithms/item_copies_hash.hpp"
#include "algorithms/invalid_blocks.hpp"

#include "optimizationtools/utils/utils.hpp"
#include "optimizationtools/utils/timer.hpp"

#include <array>
#include <functional>
#include <memory>
#include <sstream>

namespace packingsolver
{
namespace irregular
{

/**
 * Branching scheme for the irregular knapsack using a maximal empty-space
 * representation, with the actual geometry of the items.
 *
 * It lies between 'BranchingScheme' (tree search) and
 * 'BranchingSchemePeriodicPacking':
 * - like the latter, a node stores the maximal empty spaces of the bin, an
 *   insertion packs a block of items (a single item or a periodic block) in
 *   the empty space closest to a corner of the bin;
 * - like the former, the items are described by their trapezoids, and a
 *   block is inserted by resting one of its supported parts on a supporting
 *   part of the bin or of a block already packed and by sliding it towards
 *   the side of the corner until it doesn't overlap the items already
 *   packed.
 *
 * The corners are the ones of the direction frame: corner 0 is its
 * bottom-left corner; in corner 1 (resp. 2), the x-axis (resp. y-axis) is
 * mirrored; in corner 3, both are. An insertion at a corner is computed in
 * the frame of the corner, in which it is the bottom-left corner: the blocks
 * are built in each of these frames, and the trapezoids of the node, stored
 * in the frame of corner 0, are mirrored into it.
 *
 * When minimizing the extent of the items (see 'minimize_extent'), the
 * selected empty space is the one closest to the left side of the bin, then
 * to one of its left corners, so that the packed items progress along the
 * x-axis of the direction frame.
 *
 * The children of a node are its insertions in the selected empty space, in
 * decreasing order of their scores (see 'Parameters::beta'): with a queue of
 * size 1, the search is the greedy which makes the best insertion at each
 * step. The nodes are not evaluated by completing them greedily, which would
 * make the cost of the search grow with the square of the size of its queue,
 * but with the score of an insertion extended to the whole node (see
 * 'Node::guide').
 *
 * The empty spaces are only used to select where to insert a block: they
 * are computed from rectangles covering the items, while the overlaps are
 * checked on the trapezoids. A block may thus stick out of the empty space
 * it is inserted in, for example to fit in a concavity of an item already
 * packed.
 *
 * Everything is computed in the frame of the direction of the branching
 * scheme, in which the bottom-left corner is the anchor corner.
 */
class BranchingSchemeMaximalSpaces
{

public:

    /** Corner of the bin (see the description of the class). */
    using Corner = int;

    /*
     * Sub-structures
     */

    /** Item of a block. */
    struct BlockItem
    {
        /** Trapezoid set of the item. */
        TrapezoidSetId trapezoid_set_id = -1;

        /** x-coordinate of the item, relative to the block. */
        LengthDbl x = 0.0;

        /** y-coordinate of the item, relative to the block. */
        LengthDbl y = 0.0;
    };

    /**
     * Geometry of a placed block, relative to the block.
     *
     * It is large for the blocks of many items with many trapezoids, so it
     * is only built for the blocks which are inserted (see
     * 'BranchingSchemeMaximalSpaces::block_geometry').
     */
    struct BlockGeometry
    {
        /** Inflated trapezoids of the items of the block. */
        std::vector<std::vector<GeneralizedTrapezoid>> shapes_inflated;

        /**
         * Rectangles covering the inflated shapes of the items of the block;
         * only computed for corner 0.
         */
        std::vector<AxisAlignedBoundingBox> rectangles;

        /**
         * Supporting parts of the block which are not covered by another
         * item of the block.
         */
        std::vector<Support> supporting_parts;

        /**
         * Bounding box of the supporting parts, which are computed on the
         * inflated shapes of the items.
         */
        AxisAlignedBoundingBox supporting_parts_aabb;
    };

    /** Items packed together, in the frame of the direction. */
    struct Block
    {
        /** Items of the block. */
        std::vector<BlockItem> items;

        /**
         * Bounding box of the (not inflated) shapes of the items of the
         * block, relative to the block.
         */
        AxisAlignedBoundingBox aabb;

        /**
         * Largest of the rectangles covering the inflated shapes of the
         * items of the block, relative to the block, used to discard the
         * empty spaces too small for the block. Only computed for corner 0.
         */
        AxisAlignedBoundingBox core_rectangle;

        /**
         * Number of copies of each item type used in this block, as a sorted
         * sparse list of (item_type_id, count) pairs.
         */
        std::vector<std::pair<ItemTypeId, ItemPos>> item_copies;

        /** Number of items. */
        ItemPos number_of_items = 0;

        /** Area of the items. */
        AreaDbl item_area = 0.0;

        /** Profit of the items. */
        Profit profit = 0;

        /**
         * Consumption of each resource of the bin type by the items of the
         * block alone in the bin (see 'compute_resource_consumption'). The
         * blocks which exceed the capacity of a resource which is not
         * penalized are not generated. Empty iff the bin type has no
         * resources.
         */
        std::vector<double> resource_consumption;

        /**
         * Ids of the resources of the bin type consumed by the item types of
         * the block, sorted (see 'compute_resource_ids').
         */
        std::vector<ResourceId> resource_ids;
    };

    struct Insertion
    {
        /** Inserted block. */
        ItemPos block_id = -1;

        /** Corner of the insertion. */
        Corner corner = 0;

        /** x-coordinate of the block, in the frame of the corner. */
        LengthDbl x = 0.0;

        /** y-coordinate of the block, in the frame of the corner. */
        LengthDbl y = 0.0;

        /** Score of the insertion, the larger the better. */
        double guide = 0.0;
    };

    /**
     * Insertions of a node in its selected empty space, computed lazily, by
     * decreasing upper bound of the score of the blocks (see
     * 'InsertionGenerator::Candidate::score_bound'): the insertion of rank k
     * is known once the bound of the remaining blocks is below its score.
     */
    struct InsertionGenerator
    {
        /** Block which may be inserted in the empty space. */
        struct Candidate
        {
            /** Block. */
            ItemPos block_id = -1;

            /**
             * Position of the block in the valid blocks of the node, used to
             * break the ties between insertions of equal scores.
             */
            ItemPos valid_block_pos = -1;

            /**
             * Upper bound of the score of the insertions of the block: its
             * score with the density replaced by the area of its items
             * divided by the area of its bounding box.
             */
            double score_bound = 0.0;
        };

        /** Insertion found, with the position of its block. */
        struct FoundInsertion
        {
            Insertion insertion;

            ItemPos valid_block_pos = -1;
        };

        /** 'true' iff an empty space is selected. */
        bool space_selected = false;

        /** Position of the selected empty space in the node. */
        ItemPos space_pos = -1;

        /** Corner at which the blocks are inserted in the empty space. */
        Corner corner = 0;

        /** Selected empty space, in the frame of the corner. */
        EmptySpace space;

        /** Supporting parts touching the bottom side of the empty space. */
        std::vector<Shape> supporting_shapes;

        /**
         * For each supporting part, the trapezoids a block resting on it may
         * overlap.
         */
        std::vector<std::vector<DefectTrapezoid>> supporting_shapes_obstacles;

        /** Left limit of the walls of the slides. */
        LengthDbl x_wall_min = 0.0;

        /** Candidate blocks, by decreasing score bound. */
        std::vector<Candidate> candidates;

        /** Position of the next candidate block to slide. */
        ItemPos next_candidate_pos = 0;

        /**
         * Insertions of the candidates slid so far, at most one per block,
         * by decreasing score, then by increasing position of their block in
         * the valid blocks.
         */
        std::vector<FoundInsertion> insertions;
    };

    /**
     * Node structure of the branching scheme.
     */
    struct Node
    {
        /** Block packed in a node. */
        struct PlacedBlock
        {
            /** Block. */
            ItemPos block_id = -1;

            /**
             * x-coordinate of the block, in the frame of corner 0: its items
             * are the ones of the block in this frame, shifted.
             */
            LengthDbl x = 0.0;

            /** y-coordinate of the block, in the frame of corner 0. */
            LengthDbl y = 0.0;
        };

        /** Id of the node. */
        NodeId id = -1;

        /** Packed blocks. */
        std::vector<PlacedBlock> placed_blocks;

        /**
         * Trapezoids that a new block must not overlap: the obstacles of the
         * bin and the inflated trapezoids of the packed items, in the frame
         * of corner 0.
         *
         * They are stored by group, the obstacles of the bin, then the
         * trapezoids of each packed block: the groups are never modified,
         * so a child shares those of its parent instead of copying them.
         *
         * The id of the defect of a trapezoid is '-1' if it isn't the
         * trapezoid of a defect: the quality rules of the items may allow
         * them to overlap the defects.
         */
        std::vector<std::shared_ptr<const std::vector<DefectTrapezoid>>> trapezoids;

        /** Maximal empty spaces, in the frame of corner 0. */
        std::vector<EmptySpace> empty_spaces;

        /** For each item type, number of copies in the node. */
        std::vector<ItemPos> item_number_of_copies;

        /**
         * Hash of 'item_number_of_copies', maintained incrementally (see
         * 'ItemCopiesHashKeys').
         */
        std::size_t item_number_of_copies_hash = 0;

        /**
         * Consumption of each resource of the bin type by the fixed items and
         * the packed blocks: the sum of their consumptions. Empty iff the bin
         * type has no resources.
         */
        std::vector<double> resource_consumption;

        /**
         * Blocks which don't use more copies than available and don't exceed
         * the capacity of a resource which is not penalized.
         */
        std::vector<ItemPos> valid_block_ids;

        /** Area of the packed items. */
        AreaDbl item_area = 0.0;

        /** Number of packed items. */
        ItemPos number_of_items = 0;

        /** Number of packed blocks. */
        ItemPos number_of_blocks = 0;

        /** Profit of the packed items. */
        Profit profit = 0;

        /**
         * Sum of the values of the insertions of the node (see
         * 'insertion_value').
         */
        double value = 0.0;

        /**
         * For each corner, the rectangle from the corner of the bin covering
         * the blocks inserted at this corner, in the frame of corner 0; empty
         * if no block has been inserted at this corner.
         */
        std::array<AxisAlignedBoundingBox, 4> corner_rectangles;

        /**
         * Area covered by the blocks: the area of the union of the
         * rectangles of 'corner_rectangles'.
         */
        AreaDbl covered_area = 0.0;

        /** Area of the items of the inserted blocks. */
        AreaDbl blocks_item_area = 0.0;

        /**
         * Guide of the node, to maximize: the score of an insertion (see
         * 'Parameters::beta') extended to the whole node:
         *
         * guide = value * density^beta
         *
         * where the density is the area of the items of the inserted blocks
         * divided by the area they cover ('covered_area'). The number of
         * items, which in the score of an insertion favors the blocks with
         * few items, is not used.
         */
        double guide = 0.0;

        /** Bounding box of the packed items, in the direction frame. */
        AxisAlignedBoundingBox items_aabb;

        /**
         * Insertions of the node, created when its first child is, and reset
         * once they are all generated.
         */
        std::shared_ptr<InsertionGenerator> insertion_generator;

        /** Rank of the insertion of the next child. */
        NodeId next_child_pos = 0;
    };

    struct Parameters
    {
        /** Direction. */
        Direction direction = Direction::LeftToRightThenBottomToTop;

        /** Maximum approximation ratio of the shape simplification. */
        double maximum_approximation_ratio = 0.05;

        /**
         * Maximum waste of the rectangles covering an item, used to compute
         * the empty spaces, as a ratio of the area of the item.
         */
        double rectangle_approximation_ratio = 0.1;

        /**
         * Maximum number of rectangles covering an item: the maximum waste
         * is increased until it is reached.
         */
        ElementPos maximum_number_of_rectangles = 8;

        /** Use the periodic blocks, and not only the single items. */
        bool use_periodic_blocks = true;

        /**
         * Insert the blocks at several corners of the bin, and not only at
         * corner 0: at the 4 corners for the knapsack and feasibility
         * objectives, at the 2 left ones when minimizing the extent along
         * the x-axis of the direction frame (open dimension objectives, and
         * bin packing with leftovers objective with a side leftover mode).
         */
        bool use_multiple_corners = true;

        /**
         * Exponent of the density of an insertion in its score:
         *
         * score = value * density^beta * number_of_items^(-gamma)
         *
         * where the value is the one of 'insertion_value' and the density is
         * the area of the items of the block divided by the area of the
         * rectangle from the corner of the empty space to the top-right
         * corner of the block.
         */
        double beta = 2.0;

        /** Exponent of the number of items of an insertion in its score. */
        double gamma = 0.4;

        /**
         * Exponent of the profit density of a block in the value of its
         * insertions: the area of its items is weighted by its profit per
         * unit of area to this power. It has no effect when the profits are
         * proportional to the areas; 1 weights the area by the density
         * once, which amounts to the profit of the block.
         */
        double profit_density_exponent = 2.0;

        /**
         * Timer, checked while generating the insertions of a node, which
         * may be long.
         */
        optimizationtools::Timer timer;
    };

    /** Constructor. */
    BranchingSchemeMaximalSpaces(
            const Instance& instance,
            const Parameters& parameters);

    /** Get instance. */
    inline const Instance& instance() const { return instance_; }

    /** Get parameters. */
    inline const Parameters& parameters() const { return parameters_; }

    /** Get the blocks, in the frame of corner 0. */
    inline const std::vector<Block>& blocks() const { return corners_[0].blocks; }

    /** Get the corners at which the blocks may be inserted. */
    inline const std::vector<Corner>& corner_ids() const { return corner_ids_; }

    /**
     * Return 'true' iff the objective is to pack all the items while
     * minimizing their extent (see 'extent'): open dimension X or Y, or bin
     * packing with leftovers in a single bin.
     */
    inline bool minimize_extent() const { return minimize_extent_; }

    /**
     * Extent of the items of a node, to minimize:
     * - their x_max for the open dimension X objective;
     * - their y_max for the open dimension Y objective;
     * - minus the leftover value of the bin for the bin packing with
     *   leftovers objective.
     *
     * It doesn't decrease when items are added.
     */
    double extent(const Node& node) const;

    /*
     * Branching scheme methods
     */

    const std::shared_ptr<Node> root() const;

    std::shared_ptr<Node> next_child(const std::shared_ptr<Node>& parent) const;

    inline bool infertile(const std::shared_ptr<Node>& node) const
    {
        return node->next_child_pos > 0
            && node->insertion_generator == nullptr;
    }

    inline bool leaf(const std::shared_ptr<Node>& node) const
    {
        return node->number_of_items == instance().number_of_items();
    }

    bool better(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    bool bound(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    bool equals(
            const std::shared_ptr<Node>&,
            const std::shared_ptr<Node>&) const
    {
        return false;
    }

    inline bool operator()(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    /*
     * Dominances
     */

    inline bool comparable(const std::shared_ptr<Node>&) const { return true; }

    struct NodeHasher
    {

        inline bool operator()(
                const std::shared_ptr<Node>& node_1,
                const std::shared_ptr<Node>& node_2) const
        {
            return node_1->item_number_of_copies == node_2->item_number_of_copies;
        }

        inline std::size_t operator()(
                const std::shared_ptr<Node>& node) const
        {
            return node->item_number_of_copies_hash;
        }
    };

    inline NodeHasher node_hasher() const { return NodeHasher(); }

    /**
     * Among the nodes with the same items, only keep the one with the best
     * guide, or, when minimizing the extent, the one with the smallest
     * extent.
     */
    inline bool dominates(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const
    {
        if (minimize_extent_)
            return !shape::strictly_lesser(extent(*node_2), extent(*node_1));
        return node_1->guide >= node_2->guide;
    }

    /*
     * Outputs
     */

    std::string display(const std::shared_ptr<Node>& node) const
    {
        std::stringstream ss;
        if (minimize_extent_) {
            ss << node->number_of_items << " " << extent(*node);
        } else {
            ss << node->profit;
        }
        return ss.str();
    }

    /** Convert a node into a solution. */
    Solution to_solution(const std::shared_ptr<Node>& node) const;

    /**
     * Set the function called with each new best solution that the
     * branching scheme sees, and a label describing where it was found.
     *
     * Besides the nodes of the search, the branching scheme sees solutions
     * which are not nodes of the search: the nodes obtained by inserting
     * the blocks slid in the selected empty space of a node when generating
     * its insertions. For the
     * 'Knapsack' and 'Feasibility' objectives, they are all passed to this
     * function when they are better than the best solution seen so far.
     */
    void set_new_solution_callback(
            const std::function<void(const Solution&, const std::string&)>& new_solution_callback)
    {
        new_solution_callback_ = new_solution_callback;
    }

private:

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    Parameters parameters_;

    /** Keys of the hashes of the numbers of copies of the item types. */
    ItemCopiesHashKeys item_copies_hash_keys_;

    /** Simplified instance. */
    SimplifiedInstance simplified_instance_;

    /** Geometry of the bin and of the blocks in the frame of a corner. */
    struct CornerData
    {
        /** Direction of the frame of the corner. */
        Direction direction = Direction::LeftToRightThenBottomToTop;

        /** Trapezoid bin type of the (single) bin type. */
        TrapezoidBinType bin_type;

        /**
         * Trapezoid sets of the items: the ones of 'bin_type', then the ones
         * of the orientations used by the periodic blocks only. They are
         * the same in all the corners.
         */
        std::vector<TrapezoidSet> trapezoid_sets;

        /** Supporting parts of the trapezoid sets. */
        std::vector<Support> supporting_parts;

        /** Supported parts of the trapezoid sets. */
        std::vector<Support> supported_parts;

        /**
         * Rectangles covering the inflated shape of each trapezoid set; only
         * computed for corner 0.
         */
        std::vector<std::vector<AxisAlignedBoundingBox>> trapezoid_sets_rectangles;

        /**
         * Blocks: the same in all the corners, the ones of a corner being the
         * ones of corner 0 mirrored.
         */
        std::vector<Block> blocks;

        /**
         * Geometry of each block, built the first time the block is inserted
         * (see 'block_geometry').
         */
        mutable std::vector<std::shared_ptr<const BlockGeometry>> block_geometries;

        /** Usable part of the bin. */
        AxisAlignedBoundingBox bin_aabb;
    };

    /** Data of each corner, only built for the corners of 'corner_ids_'. */
    std::vector<CornerData> corners_;

    /** Corners at which the blocks may be inserted. */
    std::vector<Corner> corner_ids_;

    /**
     * For each item type, true iff its consumption of a resource of the bin
     * type depends on the number of its copies already in the bin.
     */
    std::vector<bool> copy_dependent_resource_consumptions_;

    /** True iff the bin type has a resource which is not penalized. */
    bool has_hard_resources_ = false;

    /** Blocks which become invalid after an insertion; see 'apply_insertion'. */
    mutable InvalidBlocks invalid_blocks_;

    /** Buffer of 'build_block_trapezoid_set'. */
    mutable TrapezoidSet block_trapezoid_set_;

    /** Buffer of 'insertion_resource_consumption'. */
    mutable std::vector<double> insertion_resource_consumption_;

    /**
     * Rectangles covering the obstacles of the bin, cut out of the empty
     * spaces of the root node.
     */
    std::vector<AxisAlignedBoundingBox> obstacles_rectangles_;

    /** See 'minimize_extent'. */
    bool minimize_extent_ = false;

    /** Bounding box of the fixed items, in the direction frame. */
    AxisAlignedBoundingBox fixed_items_aabb_;

    mutable NodeId node_id_ = 0;

    /**
     * Profit of the best solution seen by the branching scheme (see
     * 'report_solution'). The root, with no item, is a solution of profit 0.
     */
    mutable Profit best_profit_ = 0;

    /**
     * Last node whose children have been generated (see
     * 'release_expanded_node').
     */
    mutable std::weak_ptr<Node> last_expanded_node_;

    /** See 'set_new_solution_callback'. */
    std::function<void(const Solution&, const std::string&)> new_solution_callback_;

    /*
     * Private methods
     */

    /**
     * Get the trapezoid set of an item type in an orientation, building it
     * if needed.
     */
    TrapezoidSetId trapezoid_set_id(
            Corner corner,
            ItemTypeId item_type_id,
            Angle angle,
            bool mirror);

    /**
     * Compute the rectangles covering the inflated shape of a trapezoid set
     * of corner 0.
     */
    std::vector<AxisAlignedBoundingBox> compute_rectangles(
            const TrapezoidSet& trapezoid_set) const;

    /**
     * Build a block from its items, in the frame of a corner, without its
     * geometry (see 'block_geometry').
     */
    Block build_block(
            Corner corner,
            const std::vector<BlockItem>& items) const;

    /**
     * Return 'true' iff an item of a block other than 'item_pos' has a
     * trapezoid overlapping 'aabb' horizontally and above (or below) it.
     */
    bool covered(
            Corner corner,
            const std::vector<BlockItem>& items,
            ItemPos item_pos,
            const AxisAlignedBoundingBox& aabb,
            bool above) const;

    /**
     * Position of the lowest item of a block, then the leftmost one; its
     * supported parts are the ones of the block.
     */
    ItemPos lowest_item_pos(
            Corner corner,
            const std::vector<BlockItem>& items) const;

    /**
     * Compute the supported parts of a block, relative to the block: the
     * ones of its lowest item which are not covered by another item of the
     * block. Resting the block on the supported parts of its other items
     * would mostly lead to the same positions.
     */
    std::vector<Support> compute_supported_parts(
            Corner corner,
            const std::vector<BlockItem>& items) const;

    /**
     * Build the trapezoid set of the (not inflated) shapes of a block of a
     * corner, relative to the block, which the slider uses, into
     * 'block_trapezoid_set_'. It is not kept: the slides of the blocks may
     * reach a large part of the blocks, and keeping their trapezoids would
     * use too much memory. Its attributes 'item_type_id', 'angle' and
     * 'mirror', and its supporting and supported parts, are meaningless.
     */
    void build_block_trapezoid_set(
            Corner corner,
            const Block& block) const;

    /** Build the geometry of a block of a corner. */
    BlockGeometry build_block_geometry(
            Corner corner,
            const Block& block) const;

    /**
     * Get the geometry of a block in the frame of a corner, building it if
     * needed. Only called for the inserted blocks.
     */
    const BlockGeometry& block_geometry(
            Corner corner,
            ItemPos block_id) const;

    /** Build the blocks. */
    void compute_blocks();

    /**
     * Select the empty space in which to insert the next block, and the
     * corner at which to insert it.
     */
    ItemPos select_empty_space(
            const Node& node,
            Corner& corner) const;

    /** Return 'true' iff the block may be inserted in the empty space. */
    bool may_fit(
            const Block& block,
            const EmptySpace& space) const;

    /**
     * Compute the insertion of rank 'rank' (0 for the best one) of the node
     * in its selected empty space; the empty spaces in which no block can be
     * inserted are removed from the node.
     *
     * Return 'false' if the node has at most 'rank' insertions.
     */
    bool insertion(
            Node& node,
            InsertionGenerator& generator,
            NodeId rank,
            Insertion& insertion) const;

    /**
     * Select the empty space of the node and compute its candidate blocks
     * and its supporting parts.
     */
    void select_empty_space(
            const Node& node,
            InsertionGenerator& generator) const;

    /**
     * Compute the best insertion of a block in the selected empty space;
     * 'block_id' is -1 in the returned insertion if the block can't be
     * inserted there.
     */
    Insertion best_insertion(
            const Node& node,
            const InsertionGenerator& generator,
            ItemPos block_id) const;

    /**
     * Return true iff a block may be packed in a node: it doesn't use more
     * copies than available and doesn't exceed the capacity of a resource
     * which is not penalized.
     */
    bool block_valid(
            const Node& node,
            const Block& block) const;

    /**
     * Consumption of each resource of the bin type by the items of 'block'
     * if it is packed in 'node': 'Block::resource_consumption', shifted for
     * the item types whose consumption depends on the number of their copies
     * already in 'node' (see 'shifted_resource_consumption').
     *
     * The returned reference may be invalidated by the next call.
     */
    const std::vector<double>& insertion_resource_consumption(
            const Node& node,
            const Block& block) const;

    /**
     * Profit of packing a block in a node: the profit of its items minus the
     * penalties of the penalized resources whose capacity it exceeds first.
     */
    Profit insertion_profit(
            const Node& node,
            const Block& block) const;

    /**
     * Value of packing a block in a node in the score of its insertions.
     *
     * Generalization of the volume of the items of the block of the fitness
     * function of Guesser et al. (2026) to profits different from the areas:
     * the area of the items weighted by their profit density. When the
     * profits are proportional to the areas, all the blocks have the same
     * density, and the order of the insertions is the one of the paper.
     */
    double insertion_value(
            const Node& node,
            const Block& block) const;

    /** Apply an insertion to a node. */
    void apply_insertion(
            Node& node,
            const Insertion& insertion) const;

    /** Remove the empty spaces too small for all the valid blocks. */
    void remove_unusable_spaces(Node& node) const;

    /**
     * Release the data of a node only used to generate its children: its
     * insertion generator, its trapezoids, its empty spaces and its valid
     * blocks.
     *
     * The search generates the children of a node at once, then moves to
     * another node: the node is then released, while it may stay in the
     * history of the search, which only needs its items and its guide. A
     * released node is infertile.
     */
    void release_expanded_node(Node& node) const;

    /**
     * Update the guide of a node (see 'Node::guide') after inserting a
     * block at a corner, whose bounding box in the frame of corner 0 is
     * 'block_aabb'.
     */
    void update_guide(
            Node& node,
            Corner corner,
            const AxisAlignedBoundingBox& block_aabb) const;

    /** Convert 'node' into a solution. */
    Solution node_to_solution(const Node& node) const;

    /**
     * For the 'Knapsack' and 'Feasibility' objectives, if 'node' is better
     * than the best solution seen so far, make it the best one and pass it
     * to the new solution callback (see 'set_new_solution_callback').
     */
    void report_solution(
            const Node& node,
            const std::string& label) const;

};

inline bool BranchingSchemeMaximalSpaces::operator()(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    if (node_1->number_of_blocks == 0)
        return true;
    if (node_2->number_of_blocks == 0)
        return false;
    if (node_1->guide != node_2->guide)
        return node_1->guide > node_2->guide;
    if (node_1->profit != node_2->profit)
        return node_1->profit > node_2->profit;
    return node_1->id > node_2->id;
}

}
}

namespace packingsolver
{
namespace irregular
{

struct TreeSearchMaximalSpacesOutput: Output
{
    TreeSearchMaximalSpacesOutput(const Instance& instance):
        Output(instance) { }
};

struct TreeSearchMaximalSpacesParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    /** Maximum approximation ratio of the shape simplification. */
    double maximum_approximation_ratio = 0.05;

    NodeId not_anytime_tree_search_queue_size = 1;

    /**
     * Solve the open dimension X, open dimension Y and bin packing with
     * leftovers objectives through the sequential feasibility algorithm,
     * instead of directly. The bin packing and open dimension XY objectives
     * are always solved through it.
     */
    bool use_sequential_feasibility = true;

    /**
     * Insert the blocks at several corners of the bin (see
     * 'BranchingSchemeMaximalSpaces::Parameters::use_multiple_corners').
     */
    bool use_multiple_corners = true;
};

/**
 * Tree search with maximal empty spaces on the actual geometry of the items.
 *
 * It only handles instances with a single bin. The knapsack, feasibility,
 * open dimension X, open dimension Y and bin packing with leftovers
 * objectives are solved directly; the bin packing and open dimension XY ones
 * through the sequential feasibility algorithm, as well as the other ones if
 * 'use_sequential_feasibility' is set.
 */
const TreeSearchMaximalSpacesOutput tree_search_maximal_spaces(
        const Instance& instance,
        const TreeSearchMaximalSpacesParameters& parameters = {});

}
}
