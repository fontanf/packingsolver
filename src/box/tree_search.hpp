#pragma once

#include "packingsolver/box/optimize.hpp"
#include "box/instance_flipper.hpp"

#include "algorithms/staircase.hpp"
#include "algorithms/item_copies_hash.hpp"

#include "optimizationtools/utils/utils.hpp"

#include <sstream>

namespace packingsolver
{
namespace box
{

/**
 * Branching scheme class for problem of type "box".
 */
class BranchingScheme
{

public:

    /*
     * Sub-structures
     */

    /**
     * Structure that stores a point of the skyline.
     */
    struct UncoveredItem
    {
        /** x-coordinate. */
        Length x;

        /** x-coordinate used for dominance (>= x; inflated when adjacent gaps are too small). */
        Length x_dominance;

        /** Start y-coordinate. */
        Length ys;

        /** End y-coordinate. */
        Length ye;

        /** Start z-coordinate. */
        Length zs;

        /** End z-coordinate. */
        Length ze;

        bool operator==(const UncoveredItem& uncovered_item) const;
    };

    struct Insertion
    {
        /** Id of the inserted item type. */
        ItemTypeId item_type_id;

        /** Rotation of the inserted item. */
        Rotation rotation;

        /**
         * - < 0: the item is inserted in the last bin
         * - 0: the item is inserted in a new bin with horizontal direction
         * - 1: the item is inserted in a new bin with vertical direction
         */
        int8_t new_bin;

        /** x-coordinate of the point of interest. */
        Length x;

        /** y-coordinate of the point of interest. */
        Length y;

        /** z-coordinate of the point of interest. */
        Length z;

        /**
         * Position of the new bin the item is inserted in, only meaningful
         * when 'new_bin > 0'.
         *
         * Not necessarily equal to the parent node's 'number_of_bins': bins
         * that can't fit any item are skipped so that the next available
         * bin can be tried instead.
         *
         * Placed last so that any existing positional aggregate
         * initialization of 'Insertion' keeps compiling unchanged, relying
         * on this field's default value.
         */
        BinPos new_bin_pos = -1;

        bool operator==(const Insertion& insertion) const;
        bool operator!=(const Insertion& insertion) const { return !(*this == insertion); }
    };

    /**
     * Node structure of the branching scheme.
     */
    struct Node
    {
        /** Id of the node. */
        NodeId id = -1;

        /**
         * Pointer to the parent of the node,
         * 'nullptr' if the node is the root.
         */
        std::shared_ptr<Node> parent = nullptr;

        /** Last inserted item type. */
        ItemTypeId item_type_id = -1;

        /** Rotation of the last inserted item. */
        Rotation rotation = Rotation::XYZ;

        /** x-coordinates of the bottom-left corner of the last inserted item. */
        Length x = -1;

        /** y-coordinates of the bottom-left corner of the last inserted item. */
        Length y = -1;

        /** z-coordinates of the bottom-left corner of the last inserted item. */
        Length z = -1;

        /** Last bin direction. */
        Direction last_bin_direction = Direction::X;

        /** Uncovered items. */
        std::vector<UncoveredItem> uncovered_items;

        /** Last bin weight. */
        Weight last_bin_weight = 0;

        /** For each item type, number of copies in the node. */
        std::vector<ItemPos> item_number_of_copies;

        /**
         * Hash of 'item_number_of_copies', maintained incrementally (see
         * 'ItemCopiesHashKeys').
         */
        std::size_t item_number_of_copies_hash = 0;

        /** Number of bins in the node. */
        BinPos number_of_bins = 0;

        /** Number of items in the node. */
        ItemPos number_of_items = 0;

        /** Item volume. */
        Volume item_volume = 0;

        /** Item weight. */
        Weight item_weight = 0.0;

        /** Current volume. */
        Volume current_volume = 0;

        /** Waste. */
        Volume waste = 0;

        /** Volume used in the guides. */
        Volume guide_volume = 0;

        /** Maximum xe of all items in the last bin. */
        Length xe_max = 0;

        /** Maximum ye of all items in the last bin. */
        Length ye_max = 0;

        /**
         * Maximum xe, ye and ze of the items of the last bin, in the frame of
         * the direction of the last bin.
         */
        Length last_bin_xe_max = 0;
        Length last_bin_ye_max = 0;
        Length last_bin_ze_max = 0;

        /**
         * Value of the leftover of the last bin, for the
         * 'BinPackingWithLeftovers' objective (see 'LeftoverMode'). It can
         * only decrease when items are added to the last bin.
         */
        double leftover_value = 0;

        /**
         * Staircase of the items of the last bin, in the frame of the
         * original instance.
         */
        Staircase3D last_bin_staircase;

        /**
         * Staircase leftover value of the last bin. It can only decrease when
         * items are added to the last bin.
         */
        Volume last_bin_staircase_leftover_value = 0;

        /**
         * Sum of the leftover values of the bins but the last one.
         *
         * Two nodes with the same number of bins have the same bin types, so
         * comparing these sums is the same as comparing the leftover values
         * of all the bins of the instance.
         */
        double previous_bins_leftover_value = 0;

        /** Sum of the staircase leftover values of the bins but the last one. */
        Volume previous_bins_staircase_leftover_value = 0;

        /** Maximum xs of all items in the last bin. */
        Length xs_max = 0;

        /** Profit. */
        Profit profit = 0;

        /**
         * Penalty anticipated for the penalized resources of the last bin
         * which are consumed but not exceeded yet (see
         * 'anticipated_resource_penalty').
         */
        Profit anticipated_penalty = 0;

        /** Width or height. */
        Length length = 0;

        /**
         * For each item type, number of copies of that item type already in
         * the last (current) bin - needed to look up the correct entry of a
         * per-copy resource consumption schedule (see 'Resource::
         * item_consumption').
         */
        std::vector<ItemPos> last_bin_item_number_of_copies;

        /** Resource consumption of the last (current) bin, indexed by resource_id. */
        std::vector<double> last_bin_resource_consumption;
    };

    struct Parameters
    {
        /** Guide. */
        GuideId guide_id = 0;

        /**
         * Share of their penalty anticipated for the penalized resources by
         * the guides 4 and 5 (see 'anticipated_resource_penalty').
         */
        double anticipated_penalty_share = 0.5;

        /** Direction. */
        Direction direction = Direction::X;
    };

    /** Constructor. */
    BranchingScheme(
            const Instance& instance,
            const Parameters& parameters);

    /** Get instance. */
    inline const Instance& instance() const { return instance_; }

    /** Get parameters. */
    inline const Parameters& parameters() const { return parameters_; }

    /*
     * Branching scheme methods
     */

    const std::vector<Insertion>& insertions(
            const std::shared_ptr<Node>& parent) const;

    Node child_tmp(
            const std::shared_ptr<Node>& parent,
            const Insertion& insertion) const;

    std::shared_ptr<Node> child(
            const std::shared_ptr<Node>& parent,
            const Insertion& insertion) const
    {
        return std::make_shared<Node>(child_tmp(parent, insertion));
    }

    const std::shared_ptr<Node> root() const;

    std::vector<std::shared_ptr<Node>> children(
            const std::shared_ptr<Node>& parent) const;

    inline bool operator()(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    inline bool leaf(
            const std::shared_ptr<Node>& node) const
    {
        return node->number_of_items == instance_.number_of_items();
    }

    bool bound(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    bool better(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    bool equals(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const
    {
        (void)node_1;
        (void)node_2;
        return false;
    }

    /*
     * Dominances
     */

    inline bool comparable(const std::shared_ptr<Node>&) const { return true; }

    struct NodeHasher
    {
        const BranchingScheme& branching_scheme;

        NodeHasher(const BranchingScheme& branching_scheme): branching_scheme(branching_scheme) { }

        inline bool operator()(
                const std::shared_ptr<Node>& node_1,
                const std::shared_ptr<Node>& node_2) const
        {
            return node_1->item_number_of_copies == node_2->item_number_of_copies;
        }

        inline std::size_t operator()(
                const std::shared_ptr<Node>& node) const
        {
            if (branching_scheme.instance().unbounded_knapsack())
                return 0;
            return node->item_number_of_copies_hash;
        }
    };

    inline NodeHasher node_hasher() const { return NodeHasher(*this); }

    inline bool dominates(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const
    {
        if (node_1->number_of_bins < node_2->number_of_bins)
            return true;
        if (node_1->number_of_bins > node_2->number_of_bins)
            return false;

        // Check leftover values.
        if (instance().objective() == Objective::BinPackingWithLeftovers) {
            if (node_2->leftover_value > node_1->leftover_value)
                return false;
            if (node_2->last_bin_staircase_leftover_value
                    > node_1->last_bin_staircase_leftover_value) {
                return false;
            }
            if (instance().parameters().leftover_all_bins) {
                if (node_2->previous_bins_leftover_value
                        > node_1->previous_bins_leftover_value) {
                    return false;
                }
                if (node_2->previous_bins_staircase_leftover_value
                        > node_1->previous_bins_staircase_leftover_value) {
                    return false;
                }
            }
        }

        // Same number of bins, so both nodes' last bin is of the same type
        // and their 'last_bin_resource_consumption' vectors line up 1:1.
        // 'node_1' can only dominate 'node_2' if it never consumes more of
        // any resource in that bin (a 'penalize' resource already crossed on
        // 'node_1' is not worse than one not yet crossed on 'node_2', so
        // this treats hard and 'penalize' resources alike).
        for (ResourceId resource_id = 0;
                resource_id < (ResourceId)node_1->last_bin_resource_consumption.size();
                ++resource_id) {
            if (node_1->last_bin_resource_consumption[resource_id]
                    > node_2->last_bin_resource_consumption[resource_id]) {
                return false;
            }
        }
        // The future insertions consume the same quantities in both nodes
        // only if the item types whose consumption depends on their number
        // of copies in the bin have the same number of copies in it.
        if (node_1->number_of_bins > 0
                && !same_copy_dependent_last_bin_copies(
                    copy_dependent_resource_consumptions_,
                    bin_type_ids_[node_1->number_of_bins - 1],
                    node_1->last_bin_item_number_of_copies,
                    node_2->last_bin_item_number_of_copies)) {
            return false;
        }

        for (const UncoveredItem& uncovered_item_1: node_1->uncovered_items) {
            for (const UncoveredItem& uncovered_item_2: node_2->uncovered_items) {
                if (uncovered_item_1.ys >= uncovered_item_2.ye)
                    continue;
                if (uncovered_item_1.ye <= uncovered_item_2.ys)
                    continue;
                if (uncovered_item_1.zs >= uncovered_item_2.ze)
                    continue;
                if (uncovered_item_1.ze <= uncovered_item_2.zs)
                    continue;
                if (uncovered_item_1.x_dominance > uncovered_item_2.x_dominance)
                    return false;
            }
        }
        return true;
    }

    /*
     * Outputs
     */

    std::string display(const std::shared_ptr<Node>& node) const
    {
        std::stringstream ss;
        ss << node->waste;
        return ss.str();
    }

    Solution to_solution(
            const std::shared_ptr<Node>& node) const;

    nlohmann::json json_export_init() const;

    nlohmann::json json_export(
            const std::shared_ptr<Node>& node) const;

private:

    /** Instance. */
    const Instance& instance_;

    /** Instance flipper in Y direction. */
    InstanceFlipper instance_flipper_y_;

    /** Instance flipper in Z direction. */
    InstanceFlipper instance_flipper_z_;

    /** Parameters. */
    Parameters parameters_;

    /** Keys of the hashes of the numbers of copies of the item types. */
    ItemCopiesHashKeys item_copies_hash_keys_;

    /**
     * Bin type of the bin at each position, in the order in which bins are
     * considered by the branching scheme.
     *
     * For the Knapsack objective, bins are considered by increasing space,
     * regardless of the order in which they appear in the instance.
     * Otherwise, this matches 'instance_.bin_type_id(bin_pos)'.
     */
    std::vector<BinTypeId> bin_type_ids_;

    /**
     * For each bin type and item type, 'true' iff the resource consumption
     * of the item type depends on its number of copies in the bin (see
     * 'copy_dependent_resource_consumptions').
     */
    std::vector<std::vector<bool>> copy_dependent_resource_consumptions_;

    /** Total volume of the bins preceding each position, in the same order as 'bin_type_ids_'. */
    std::vector<Volume> previous_bins_volume_;

    std::vector<std::vector<ItemTypeId>> predecessors_;

    ItemPos number_of_selected_items_ = 0;

    std::vector<ItemPos> number_of_selected_copies_;

    double item_distribution_parameter_ = 1.0;

    std::vector<std::pair<double, double>> expected_axle_weights_;

    std::vector<double> expected_lengths_;

    mutable std::vector<std::vector<Counter>> json_items_init_ids_;

    mutable std::vector<Counter> json_bins_init_ids_;

    mutable Counter node_id_ = 0;

    mutable std::vector<Insertion> insertions_;

    /*
     * Private methods
     */

    const Instance& instance(Direction direction) const
    {
        switch (direction) {
        case Direction::X: {
            return instance_;
        } case Direction::Y: {
            return instance_flipper_y_.flipped_instance();
        } case Direction::Z: {
            return instance_flipper_z_.flipped_instance();
        } case Direction::Any: {
            throw std::invalid_argument(FUNC_SIGNATURE);
            return instance_;
        }
        }
        throw std::invalid_argument(FUNC_SIGNATURE);
        return instance_;
    }

    Direction direction(int new_bin) const
    {
        int v = new_bin % 3;
        if (v == 1) {
            return Direction::X;
        } else if (v == 2) {
            return Direction::Y;
        } else if (v == 0) {
            return Direction::Z;
        }
        throw std::logic_error(FUNC_SIGNATURE);
        return Direction::X;
    }

    const Instance& instance(int new_bin) const
    {
        int v = new_bin % 3;
        if (v == 1) {
            return instance_;
        } else if (v == 2) {
            return instance_flipper_y_.flipped_instance();
        } else if (v == 0) {
            return instance_flipper_z_.flipped_instance();
        }
        throw std::logic_error(FUNC_SIGNATURE);
        return instance_;
    }

    /** Get the percentage of item inserted into a node. */
    inline double item_percentage(const Node& node) const { return (double)node.number_of_items / instance_.number_of_items(); }

    /** Get the mean volume of a node. */
    inline double mean_volume(const Node& node) const { return (double)node.current_volume / node.number_of_items; }

    /** Get the mean item volume of a node; */
    inline double mean_item_volume(const Node& node) const { return (double)node.item_volume / node.number_of_items; }

    /** Get the mean remaining item volume of a node. */
    inline double mean_remaining_item_volume(const Node& node) const { return (double)remaining_item_volume(node) / (instance_.number_of_items() - node.number_of_items); }

    /** Get the remaining item volume of a node. */
    inline double remaining_item_volume(const Node& node) const { return instance_.item_volume() - node.item_volume; }

    /** Get the waste percentage of a node. */
    inline double waste_percentage(const Node& node) const { return (double)node.waste / node.current_volume; }

    /** Get the volume load of a node. */
    inline double volume_load(const Node& node) const { return (double)node.item_volume / instance().bin_volume(); }

    /** Get the weight load of a node. */
    inline double weight_load(const Node& node) const { return (double)node.item_weight / instance().bin_weight(); }

    /** Get the waste ratio of a node. */
    inline double waste_ratio(const Node& node) const { return (double)node.waste / node.item_volume; }

    /** Get the knapsack upper bound of a node. */
    inline Profit ubkp(const Node& node) const;

    /** Get the profit of a node used by the guides 4 and 5. */
    inline Profit knapsack_guide_profit(const Node& node) const { return node.profit - node.anticipated_penalty; }

    /*
     * Insertions
     */

    void update_uncovered_item(
            std::vector<UncoveredItem>& uncovered_items,
            const UncoveredItem& uncovered_item,
            Length ys,
            Length ye,
            Length zs,
            Length ze) const;

    /** Insertion of one item in a new stack. */
    void insertion_item(
            const std::shared_ptr<Node>& parent,
            ItemTypeId item_type_id,
            Rotation rotation,
            int8_t new_bin,
            BinPos new_bin_pos,
            ItemPos y_uncovered_item_pos,
            ItemPos z_uncovered_item_pos) const;

    /**
     * Check if an item type dominates another item type depending on the
     * selected predecessor strategy.
     */
    bool dominates(
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2);

};

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::UncoveredItem& uncovered_item);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Insertion& insertion);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Node& node);

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Inlined methods ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

Profit BranchingScheme::ubkp(const Node& node) const
{
    Area remaining_item_volume = instance_.item_volume() - node.item_volume;
    Area remaining_packabla_volume = instance_.bin_volume() - node.current_volume;
    if (remaining_packabla_volume >= remaining_item_volume) {
        return instance_.item_profit();
    } else {
        ItemTypeId item_type_id = instance_.largest_efficiency_item_type_id();
        return node.profit + remaining_packabla_volume
            * instance_.item_type(item_type_id).profit
            / instance_.item_type(item_type_id).volume();
    }
}

inline bool BranchingScheme::operator()(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch(parameters_.guide_id) {
    case 0: {
        double guide_1 = (double)node_1->guide_volume / node_1->item_volume;
        double guide_2 = (double)node_2->guide_volume / node_2->item_volume;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 1: {
        double guide_1 = (double)node_1->guide_volume
            / node_1->item_volume
            / mean_item_volume(*node_1);
        double guide_2 = (double)node_2->guide_volume
            / node_2->item_volume
            / mean_item_volume(*node_2);
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 4: case 5: {
        // A node whose guide profit isn't positive comes after the others.
        Profit profit_1 = knapsack_guide_profit(*node_1);
        Profit profit_2 = knapsack_guide_profit(*node_2);
        if (profit_1 <= 0 || profit_2 <= 0) {
            if (profit_1 != profit_2)
                return profit_1 > profit_2;
            break;
        }
        double guide_1 = (double)node_1->guide_volume / profit_1;
        double guide_2 = (double)node_2->guide_volume / profit_2;
        if (parameters_.guide_id == 5) {
            guide_1 = guide_1 / node_1->item_volume * node_1->number_of_items;
            guide_2 = guide_2 / node_2->item_volume * node_2->number_of_items;
        }
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    }
    }
    return node_1->id < node_2->id;
}

}
}

namespace packingsolver
{
namespace box
{

struct TreeSearchOutput: Output
{
    TreeSearchOutput(const Instance& instance):
        Output(instance) { }
};

struct TreeSearchParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    std::vector<GuideId> guides;

    /**
     * Directions to run the branching scheme with. Empty (the default)
     * means "decide automatically" - see 'tree_search''s own body for the
     * automatic logic.
     */
    std::vector<Direction> directions;

    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    NodeId not_anytime_tree_search_queue_size = 1;
};

const TreeSearchOutput tree_search(
        const Instance& instance,
        const TreeSearchParameters& parameters = {});

}
}
