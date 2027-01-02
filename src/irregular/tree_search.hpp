#pragma once

#include "packingsolver/irregular/optimize.hpp"

#include "irregular/rotations.hpp"
#include "irregular/trapezoid_slider.hpp"
#include "irregular/leftover.hpp"
#include "shape_simplification.hpp"

#include "shape/trapezoid.hpp"

#include "algorithms/item_copies_hash.hpp"

#include "optimizationtools/utils/utils.hpp"
#include "optimizationtools/utils/timer.hpp"

#include <sstream>
#include <cmath>

namespace packingsolver
{
namespace irregular
{

/**
 * Branching scheme class for problem of type "irregular".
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
    struct UncoveredTrapezoid
    {
        UncoveredTrapezoid(
                const GeneralizedTrapezoid& trapezoid):
            trapezoid(trapezoid) { }

        UncoveredTrapezoid(
                ItemTypeId item_type_id,
                ItemShapePos item_shape_pos,
                ItemShapeTrapezoidPos item_shape_trapezoid_pos,
                const GeneralizedTrapezoid& trapezoid):
            item_type_id(item_type_id),
            item_shape_pos(item_shape_pos),
            item_shape_trapezoid_pos(item_shape_trapezoid_pos),
            trapezoid(trapezoid) { }

        UncoveredTrapezoid(
                DefectId defect_id,
                const GeneralizedTrapezoid& trapezoid):
            defect_id(defect_id),
            trapezoid(trapezoid) { }

        /** Item type. */
        ItemTypeId item_type_id = -1;

        /** Item shape. */
        ItemShapePos item_shape_pos = -1;

        /** Item shape rectangle. */
        ItemShapeTrapezoidPos item_shape_trapezoid_pos = -1;

        /** Defect id. */
        DefectId defect_id = -1;

        /** Trapezoid. */
        GeneralizedTrapezoid trapezoid;

        bool operator==(const UncoveredTrapezoid& uncovered_trapezoid) const;
    };

    struct DirectionData
    {
        /** Bin types in each direction. */
        std::vector<TrapezoidBinType> bin_types;
    };

    struct Insertion: SlidePosition
    {
        /**
         * - Direction::Any: the item is inserted in the last bin
         * - Otherwise, direction of the new bin the item is inserted in
         */
        Direction new_bin_direction = Direction::Any;

        /**
         * Position of the new bin the item is inserted in, only meaningful
         * when 'new_bin_direction != Direction::Any'.
         *
         * Not necessarily equal to the parent node's 'number_of_bins': bins
         * that can't fit any item are skipped so that the next available
         * bin can be tried instead.
         */
        BinPos new_bin_pos = -1;

        /** Id of the inserted rectangle set. */
        TrapezoidSetId trapezoid_set_id = -1;

        /** Supporting part. */
        ShapePos supporting_part_pos = -1;

        /** x-coordinate of the supporting part. */
        LengthDbl supporting_part_x = 0.0;

        /** y-coordinate of the supporting part. */
        LengthDbl supporting_part_y = 0.0;

        /** Supported part. */
        ShapePos supported_part_pos = -1;

        LengthDbl ys = 0.0;

        LengthDbl ye = 0.0;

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

        /** Last inserted rectangle set. */
        TrapezoidSetId trapezoid_set_id = -1;

        /** x-coordinates of the bottom-left corner of the last inserted item. */
        LengthDbl x = 0.0;

        /** y-coordinates of the bottom-left corner of the last inserted item. */
        LengthDbl y = 0.0;

        LengthDbl ys = 0.0;

        LengthDbl ye = 0.0;

        /** Last bin direction. */
        Direction last_bin_direction = Direction::LeftToRightThenBottomToTop;

        /** Uncovered rectangles. */
        std::vector<UncoveredTrapezoid> uncovered_trapezoids;

        /** Extra rectangles. */
        std::vector<UncoveredTrapezoid> extra_trapezoids;

        /**
         * Skyline of all inserted item trapezoids used to compute the guide
         * area.
         */
        std::vector<UncoveredTrapezoid> all_trapezoids_skyline;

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

        /** Item area. */
        AreaDbl item_area = 0;

        /** Sum of the area of the convex hull of each packed item. */
        AreaDbl item_convex_hull_area = 0;

        /** Leftover value. */
        Profit leftover_value = 0;

        /** Staircase of the items of the last bin. */
        Staircase last_bin_staircase;

        /** Staircase leftover value of the last bin. */
        AreaDbl last_bin_staircase_leftover_value = 0;

        /** Sum of the leftover values of the bins but the last one. */
        double previous_bins_leftover_value = 0;

        /** Sum of the staircase leftover values of the bins but the last one. */
        AreaDbl previous_bins_staircase_leftover_value = 0;

        /** Area used in the guides. */
        AreaDbl guide_area = 0;

        /** Minimum x of all items in the last bin. */
        LengthDbl x_min = +std::numeric_limits<LengthDbl>::infinity();

        /** Maximum x of all items in the last bin. */
        LengthDbl x_max = -std::numeric_limits<LengthDbl>::infinity();

        /** Minimum y of all items in the last bin. */
        LengthDbl y_min = +std::numeric_limits<LengthDbl>::infinity();

        /** Maximum y of all items in the last bin. */
        LengthDbl y_max = -std::numeric_limits<LengthDbl>::infinity();

        /** Maximum xs of all items in the last bin. */
        LengthDbl xs_max = -std::numeric_limits<LengthDbl>::infinity();

        /** Profit. */
        Profit profit = 0;

        /**
         * Penalty anticipated for the penalized resources of the last bin
         * which are consumed but not exceeded yet (see
         * 'anticipated_resource_penalty').
         */
        Profit anticipated_penalty = 0;

        /** Insertions. */
        mutable std::vector<Insertion> children_insertions;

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
        Direction direction = Direction::LeftToRightThenBottomToTop;

        double maximum_approximation_ratio = 0.05;

        /**
         * Timer to check against inside insertions() and children(), so a
         * single node whose candidate insertions are numerous on a complex
         * shape doesn't block past the time limit for however long it takes
         * to enumerate and build them: iterative_beam_search_2's own time
         * check only runs between nodes, not while children() (which calls
         * insertions()) builds one node's full set of children in one go.
         * Left default-constructed (no time limit, so never triggers) where
         * a caller has no timer to give, e.g. direct unit tests of the
         * branching scheme.
         */
        optimizationtools::Timer timer;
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

    void insertions(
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
        return node->number_of_items == instance().number_of_items();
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
            //if (branching_scheme.unbounded_knapsack_)
            //    return true;
            return node_1->item_number_of_copies == node_2->item_number_of_copies;
        }

        inline std::size_t operator()(
                const std::shared_ptr<Node>& node) const
        {
            //if (branching_scheme.unbounded_knapsack_)
            //    return 0;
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

        // Check leftover values.
        if (instance().objective() == Objective::BinPackingWithLeftovers) {
            if (shape::strictly_greater(
                        leftover_value_length_2d(instance().parameters().leftover_value_type, node_2->leftover_value),
                        leftover_value_length_2d(instance().parameters().leftover_value_type, node_1->leftover_value))) {
                return false;
            }
            if (shape::strictly_greater(
                        std::sqrt(node_2->last_bin_staircase_leftover_value),
                        std::sqrt(node_1->last_bin_staircase_leftover_value))) {
                return false;
            }
            if (instance().parameters().leftover_all_bins) {
                if (shape::strictly_greater(
                            leftover_value_length_2d(instance().parameters().leftover_value_type, node_2->previous_bins_leftover_value),
                            leftover_value_length_2d(instance().parameters().leftover_value_type, node_1->previous_bins_leftover_value))) {
                    return false;
                }
                if (shape::strictly_greater(
                            std::sqrt(node_2->previous_bins_staircase_leftover_value),
                            std::sqrt(node_1->previous_bins_staircase_leftover_value))) {
                    return false;
                }
            }
        }

        // Check uncovered rectangles.
        ItemPos pos_1 = node_1->uncovered_trapezoids.size() - 1;
        ItemPos pos_2 = node_2->uncovered_trapezoids.size() - 1;
        for (;;) {
            const GeneralizedTrapezoid& trapezoid_1 = node_1->uncovered_trapezoids[pos_1].trapezoid;
            const GeneralizedTrapezoid& trapezoid_2 = node_2->uncovered_trapezoids[pos_2].trapezoid;
            LengthDbl yb = std::max(trapezoid_1.y_bottom(), trapezoid_2.y_bottom());
            LengthDbl yt = std::min(trapezoid_1.y_top(), trapezoid_2.y_top());
            LengthDbl x1br = trapezoid_1.x_right(yb);
            LengthDbl x1tr = trapezoid_1.x_right(yt);
            LengthDbl x2br = trapezoid_2.x_right(yb);
            LengthDbl x2tr = trapezoid_2.x_right(yt);
            if (strictly_greater(x1br, x2br))
                return false;
            if (strictly_greater(x1tr, x2tr))
                return false;
            if (pos_1 == 0 && pos_2 == 0)
                break;
            if (equal(trapezoid_1.y_bottom(), trapezoid_2.y_bottom())) {
                if (pos_1 == 0 || pos_2 == 0)
                    break;
                pos_1--;
                pos_2--;
            } else if (strictly_lesser(trapezoid_1.y_bottom(), trapezoid_2.y_bottom())) {
                pos_2--;
            } else {
                pos_1--;
            }
        }

        // Check extra rectangles.
        if (node_1->extra_trapezoids.size() != node_2->extra_trapezoids.size())
            return false;
        for (ItemPos extra_trapezoid_pos = 0;
                extra_trapezoid_pos < (ItemPos)node_1->extra_trapezoids.size();
                ++extra_trapezoid_pos) {
            const GeneralizedTrapezoid& trapezoid_1 = node_1->extra_trapezoids[extra_trapezoid_pos].trapezoid;
            const GeneralizedTrapezoid& trapezoid_2 = node_2->extra_trapezoids[extra_trapezoid_pos].trapezoid;
            if (!equal(trapezoid_1.y_bottom(), trapezoid_2.y_bottom()))
                return false;
            if (!equal(trapezoid_1.y_top(), trapezoid_2.y_top()))
                return false;
            if (!equal(trapezoid_1.x_bottom_left(), trapezoid_2.x_bottom_left()))
                return false;
            if (!equal(trapezoid_1.x_bottom_right(), trapezoid_2.x_bottom_right()))
                return false;
            if (!equal(trapezoid_1.x_top_left(), trapezoid_2.x_top_left()))
                return false;
            if (!equal(trapezoid_1.x_top_right(), trapezoid_2.x_top_right()))
                return false;
        }

        return true;
    }

    /*
     * Outputs
     */

    std::string display(const std::shared_ptr<Node>& node) const
    {
        std::stringstream ss;
        ss << node->profit;
        return ss.str();
    }

    Solution to_solution(
            const std::shared_ptr<Node>& node) const;

    std::string to_svg(
            const std::shared_ptr<Node>& node) const;

    void write_svg(
            const std::shared_ptr<Node>& node,
            const std::string& file_path) const;

    nlohmann::json json_export_init() const;

    nlohmann::json json_export(
            const std::shared_ptr<Node>& node) const;

private:

    /** Instance. */
    const Instance& instance_;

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

    /** Total area of the bins preceding each position, in the same order as 'bin_type_ids_'. */
    std::vector<AreaDbl> previous_bins_area_;

    SimplifiedInstance simplified_instance_;

    std::vector<AreaDbl> item_types_convex_hull_area_;

    std::vector<std::vector<std::vector<ItemTypeRotation>>> item_types_allowed_rotations_;

    DirectionData directions_data_[8];

    /*
     * JSON search tree attributes
     */

    mutable bool json_is_setup_ = false;

    mutable Counter json_counter_ = 0;

    mutable std::vector<std::vector<std::unordered_map<Angle, Counter>>> json_items_init_ids_;

    mutable std::vector<Counter> json_bins_init_ids_;

    mutable Counter node_id_ = 0;

    mutable std::vector<GeneralizedTrapezoid> uncovered_trapezoids_cur_;

    /*
     * Private methods
     */

    /** Get the percentage of item inserted into a node. */
    inline double item_percentage(const Node& node) const { return (double)node.number_of_items / instance().number_of_items(); }

    /** Get the mean item area of a node; */
    inline double mean_item_area(const Node& node) const { return (double)node.item_area / node.number_of_items; }

    /** Get the profit of a node used by the guides 4 and 5. */
    inline Profit knapsack_guide_profit(const Node& node) const { return node.profit - node.anticipated_penalty; }

    /** Get the mean remaining item area of a node. */
    inline double mean_remaining_item_area(const Node& node) const { return (double)remaining_item_area(node) / (instance().number_of_items() - node.number_of_items); }

    /** Get the remaining item area of a node. */
    inline double remaining_item_area(const Node& node) const { return instance().item_area() - node.item_area; }

    /** Get the area load of a node. */
    inline double area_load(const Node& node) const { return (double)node.item_area / instance().bin_area(); }

    std::vector<UncoveredTrapezoid> add_trapezoid_to_skyline(
            const std::vector<UncoveredTrapezoid>& uncovered_trapezoids,
            ItemTypeId item_type_id,
            ItemShapePos item_shape_pos,
            ItemShapeTrapezoidPos item_shape_trapezoid_pos,
            const GeneralizedTrapezoid& trapezoid) const;

    void check_skyline(
            const std::vector<UncoveredTrapezoid>& uncovered_trapezoids) const;

    void update_extra_trapezoids(Node& node) const;

    LengthDbl compute_direction(
            const ShapeElement& supporting_element,
            const ShapeElement& supported_element) const;

    /** Update insertion. */
    void update_insertion(
            const std::shared_ptr<Node>& parent,
            const Insertion& insertion) const;

    /** Insertion of one item. */
    void insertion_trapezoid_set(
            const std::shared_ptr<Node>& parent,
            TrapezoidSetId trapezoid_set_id,
            ShapePos supporting_part_pos,
            LengthDbl supporting_part_x,
            LengthDbl supporting_part_y,
            ShapePos supported_part_pos,
            Direction new_bin_direction,
            BinPos new_bin_pos = -1) const;

    void json_export_setup() const;

    /**
     * Whether a bulk-generation loop keyed on 'count' (either the number of
     * candidates found so far by insertions(), or the number of child Node
     * objects built so far by children()) should stop right now: checked
     * only every 100 units of 'count', not on every single one --
     * parameters_.timer.needs_to_end() itself isn't free -- since either
     * count can run into the thousands for a complex shape (see the
     * Parameters::timer doc comment) and generation must be able to stop
     * partway through, not just between nodes.
     */
    inline bool time_limit_reached(std::size_t count) const
    {
        return count > 0
            && count % 100 == 0
            && parameters_.timer.needs_to_end();
    }

};

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::UncoveredTrapezoid& uncovered_trapezoids);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Insertion& insertion);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Node& node);

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Inlined methods ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

inline bool BranchingScheme::operator()(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch(parameters_.guide_id) {
    case 0: {
        if (node_1->guide_area == 0)
            return node_2->guide_area != 0;
        if (node_2->guide_area == 0)
            return false;
        double guide_1 = (double)node_1->guide_area / node_1->item_convex_hull_area;
        double guide_2 = (double)node_2->guide_area / node_2->item_convex_hull_area;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 1: {
        if (node_1->guide_area == 0)
            return node_2->guide_area != 0;
        if (node_2->guide_area == 0)
            return false;
        if (node_1->number_of_items == 0)
            return node_2->number_of_items != 0;
        if (node_2->number_of_items == 0)
            return true;
        double guide_1 = (double)node_1->guide_area
            / node_1->item_convex_hull_area
            / node_1->item_convex_hull_area;
        double guide_2 = (double)node_2->guide_area
            / node_2->item_convex_hull_area
            / node_2->item_convex_hull_area;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 2: {
        if (node_1->number_of_items == 0)
            return node_2->number_of_items != 0;
        if (node_2->number_of_items == 0)
            return true;
        double guide_1 = (double)((node_1->x_max - node_1->x_min) * (node_1->y_max - node_1->y_min)) / node_1->item_convex_hull_area;
        double guide_2 = (double)((node_2->x_max - node_2->x_min) * (node_2->y_max - node_2->y_min)) / node_2->item_convex_hull_area;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 3: {
        if (node_1->number_of_items == 0)
            return node_2->number_of_items != 0;
        if (node_2->number_of_items == 0)
            return true;
        double guide_1 = (double)((node_1->x_max - node_1->x_min) * (node_1->y_max - node_1->y_min)) / node_1->item_convex_hull_area
            / node_1->item_convex_hull_area;
        double guide_2 = (double)((node_2->x_max - node_2->x_min) * (node_2->y_max - node_2->y_min)) / node_2->item_convex_hull_area
            / node_2->item_convex_hull_area;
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
        double guide_1 = (double)node_1->guide_area / profit_1;
        double guide_2 = (double)node_2->guide_area / profit_2;
        if (parameters_.guide_id == 5) {
            guide_1 = guide_1 / mean_item_area(*node_1);
            guide_2 = guide_2 / mean_item_area(*node_2);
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
namespace irregular
{

struct TreeSearchOutput: Output
{
    TreeSearchOutput(const Instance& instance):
        Output(instance) { }
};

struct TreeSearchParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    std::vector<GuideId> guides;

    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    NodeId not_anytime_tree_search_queue_size = 1;

    double initial_maximum_approximation_ratio = std::numeric_limits<double>::infinity();

    double not_anytime_maximum_approximation_ratio = std::numeric_limits<double>::infinity();

    double maximum_approximation_ratio_factor = 1.0;

    double minimum_maximum_approximation_ratio = 0.0;
};

const TreeSearchOutput tree_search(
        const Instance& instance,
        const TreeSearchParameters& parameters = {});

}
}
