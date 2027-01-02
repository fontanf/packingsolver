#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "rectangleguillotine/instance_flipper.hpp"

#include "optimizationtools/utils/utils.hpp"

#include "treesearchsolver/common.hpp"

#include <array>
#include <deque>

namespace packingsolver
{
namespace rectangleguillotine
{

/**
 * Branching scheme class for problem of type "rectangleguillotine" generating
 * 2-stage and 3-stage patterns.
 *
 * At each level of the tree, a new third-level sub-plate is filled:
 * - either in the current second-level sub-plate
 * - or in the current first level sub-plate, in a new second-level sub-plate
 * - or in a the current bin, in a new first-level sub-plate
 * - or in a new bin
 *
 * This third-level sub-plate can contain:
 * - A single item at the bottom with possibly some waste above
 * - A single item at the top with waste below (in case it would intersect a
 *   defect if placed at the bottom)
 * - Two items (with the same width)
 * - No item, when packing a defect
 */
class BranchingScheme
{

public:

    /*
     * Sub-structures
     */

    struct Insertion
    {
        /** Id of the item at the bottom of the third-level sub-plate, -1 if none. */
        ItemTypeId item_type_id_1;

        /** Id of the item at the top of the third-level sub-plate, -1 if none. */
        ItemTypeId item_type_id_2;

        /**
         * Depth of the parent in the tree representation of the solution:
         * * 2: same second-level sub-plate
         * * 1: same first-level sub-plate, new second-level sub-plate
         * * 0: same bin, new first-level sub-plate
         * * -1: new bin, first stage veritical
         * * -2: new bin, first stage horizontal
         */
        Depth df;

        /** Position of the current 1-cut. */
        Length x1;

        /** Position of the current 2-cut. */
        Length y2;

        /** Position of the current 3-cut. */
        Length x3;

        /**
         * Maximum position of the current 1-cut can be shifted.
         * It is used when otherwise, a 2-cut of the current 1-level sub-plate
         * would intersect a defect.
         */
        Length x1_max;

        /**
         * Maximum position at which of the current 2-cut can be shifted.
         * It is used when otherwise, a 3-cut of the current 2-level sub-plate
         * would intersect a defect.
         */
        Length y2_max;

        /**
         * z1:
         * - 0: to increase the width of the last 1-cut, it is necessary to add at
         * least the minimum waste.
         * - 1: the width of the last 1-cut can be increased by any value.
         */
        Counter z1;

        /**
         * z2:
         * - 0: to increase the height of the last 2-cut, it is necessary to add at
         * least the minimum waste.
         * - 1: the height of the last 2-cut can be increased by any value.
         * - 2: the height of the last 2-cut cannot be increased (case where it
         * contains of 4-cut with 2 items).
         */
        Counter z2;

        bool operator==(const Insertion& insertion) const;
        bool operator!=(const Insertion& insertion) const { return !(*this == insertion); }
    };

    struct Front
    {
        BinPos i;
        CutOrientation o;
        Length x1_prev, x3_curr, x1_curr;
        Length y2_prev, y2_curr;

        bool operator==(const Front& front) const;
        bool operator!=(const Front& front) const { return !(*this == front); }
    };

    struct JRX
    {
        ItemTypeId item_type_id;
        bool rotate;
        Length x;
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

        /**
         * Type of the last item added to the partial solution at the bottom of
         * the third level sub-plate.
         * -1 if no such item have been added or if the node is the root.
         */
        ItemTypeId item_type_id_1 = -1;

        /**
         * Type of the last item added to the partial solution at the top of
         * the third level sub-plate.
         * -1 if no such item have been added or if the node is the root.
         */
        ItemTypeId item_type_id_2 = -1;

        /** Depth of the last insertion, see Insertion. */
        Depth df = -1;

        /** Position of the current 1-cut. */
        Length x1_curr = 0;

        /** Position of the previous 1-cut. */
        Length x1_prev = 0;

        /** Position of the current 2-cut. */
        Length y2_curr = 0;

        /** Position of the previous 2-cut. */
        Length y2_prev = 0;

        /** Position of the current 3-cut. */
        Length x3_curr = 0;

        /** Maximum position at which the current 1-cut can be shifted. */
        Length x1_max = -1;

        /** Maximum position at which the current 2-cut can be shifted. */
        Length y2_max = -1;

        /** 'z1' value of the last insertion, see Insertion. */
        Counter z1 = 0;

        /** 'z2' value of the last insertion, see Insertion. */
        Counter z2 = 0;

        /**
         * pos_stack[s] == k iff the solution contains items 0 to k - 1 in the
         * sequence of stack s.
         */
        std::vector<ItemPos> pos_stack = {};

        /**
         * Hash of 'pos_stack', maintained incrementally (see
         * 'BranchingScheme::pos_stack_hash_keys_').
         */
        std::size_t pos_stack_hash = 0;

        /** Number of bins used in the partial solution. */
        BinPos number_of_bins = 0;

        /**
         * Orientation of the first stage of the last bin of the partial
         * solution.
         * */
        CutOrientation first_stage_orientation = CutOrientation::Vertical;

        /** Number of items in the partial solution. */
        ItemPos number_of_items = 0;

        /** Total area of the items of the partial solution. */
        Area item_area = 0;

        /** Area of the partial solution. */
        Area current_area = 0;

        /** Waste of the partial solution. */
        Area waste = 0;

        /** Profit of the partial solution. */
        Profit profit = 0;

        /**
         * Penalty anticipated for the penalized resources of the last bin
         * which are consumed but not exceeded yet (see
         * 'anticipated_resource_penalty').
         */
        Profit anticipated_penalty = 0;

        /** Number of 1-cuts in the current bin. */
        Counter bincurr_number_of_1_cuts = 0;

        /** Number of 2-cuts in the current 1-level sub-plate. */
        Counter subplate1curr_number_of_2_cuts = 0;

        /**
         * Cutting cost of the partial solution, for the
         * 'BinPackingCuttingCost' objective: the bins, the cuts and the
         * waste.
         */
        CuttingCost cutting_cost = 0;

        /**
         * Number and total length of the cuts of each depth (1 to 4) of the
         * closed sub-plates, which don't change anymore. The cuts of the
         * current sub-plates are computed from the node.
         */
        std::array<Counter, 5> number_of_cuts = {};
        std::array<Length, 5> length_of_cuts = {};

        /**
         * Number and total length of the potential cuts of each depth (3 and
         * 4) of the current sub-plates: the 3-cuts at the end of the current
         * 1-level sub-plate, which become cuts if it is widened, and the
         * 4-cuts at the top of the current 2-level sub-plate, which become
         * cuts if it is heightened.
         */
        std::array<Counter, 5> number_of_potential_cuts = {};
        std::array<Length, 5> length_of_potential_cuts = {};

        /**
         * Number of 3-cuts in the current 2-level sub-plate (with the one of
         * its last 3-level sub-plate if it isn't at the end of the 1-level
         * sub-plate).
         */
        Counter subplate2curr_number_of_3_cuts = 0;

        /**
         * Contains the list of items (id, rotate, left cut position) inserted
         * above a defect in the current 2-level sub-plate.
         */
        std::vector<JRX> subplate2curr_items_above_defect = {};

        /**
         * For each item type, number of copies of that item type already in
         * the last (current) bin - needed to look up the correct entry of a
         * per-copy resource consumption schedule (see 'Resource::
         * item_consumption').
         */
        std::vector<ItemPos> last_bin_item_number_of_copies = {};

        /** Resource consumption of the last (current) bin, indexed by resource_id. */
        std::vector<double> last_bin_resource_consumption = {};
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

        /** First stage orientation. */
        CutOrientation first_stage_orientation = CutOrientation::Any;
    };

    /** Constructor. */
    BranchingScheme(
            const Instance& instance,
            const Parameters& parameters);

    BranchingScheme(
            const Instance& instance):
        BranchingScheme(instance, Parameters()) {  }

    /** Get instance. */
    inline const Instance& instance() const { return instance_; }

    /** Get parameters. */
    inline const Parameters& parameters() const { return parameters_; }

    /*
     * Branching scheme methods
     */

    std::vector<Insertion> insertions(
            const std::vector<std::shared_ptr<Node>>& children) const;

    Node child_tmp(
            const std::shared_ptr<Node>& parent,
            const Insertion& insertion) const;

    std::shared_ptr<Node> child(
            const std::shared_ptr<Node>& parent,
            const Insertion& insertion) const
    {
        return std::make_shared<Node>(child_tmp(parent, insertion));
        //auto node = std::shared_ptr<Node>(new Node(child_tmp(parent, insertion)));
        //to_solution(node);
        //return node;
    }

    const std::shared_ptr<Node> root() const;

    std::vector<std::shared_ptr<Node>> children(
            const std::shared_ptr<Node>& parent) const;

    inline bool operator()(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const;

    inline treesearchsolver::Depth depth(
            const std::shared_ptr<Node>& node) const
    {
        return node->number_of_items;
    }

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

    inline bool comparable(
            const std::shared_ptr<Node>& node) const
    {
        return (!last_insertion_defect(*node));
    }

    struct NodeHasher
    {
        inline bool operator()(
                const std::shared_ptr<Node>& node_1,
                const std::shared_ptr<Node>& node_2) const
        {
            return node_1->pos_stack == node_2->pos_stack;
        }

        inline std::size_t operator()(
                const std::shared_ptr<Node>& node) const
        {
            return node->pos_stack_hash;
        }
    };

    inline NodeHasher node_hasher() const { return NodeHasher(); }

    inline bool dominates(
            const std::shared_ptr<Node>& node_1,
            const std::shared_ptr<Node>& node_2) const
    {
        if (instance().objective() == Objective::BinPackingCuttingCost)
            if (node_1->cutting_cost > node_2->cutting_cost)
                return false;
        // If both nodes are on the same (current) bin, that bin's resource
        // consumption must also be dominated component-wise: a 'penalize'
        // resource already crossed on 'node_1' is not worse than one not
        // yet crossed on 'node_2', so this treats hard and 'penalize'
        // resources alike. When 'node_1' is on an earlier bin ('front(*
        // node_1).i < front(*node_2).i', handled by the geometric dominance
        // below), it has not even reached 'node_2's current bin yet, so
        // there is nothing comparable to check here.
        if (node_1->number_of_bins == node_2->number_of_bins) {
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
        }
        return dominates(front(*node_1), front(*node_2));
    }

    /*
     * Outputs
     */

    std::string display(const std::shared_ptr<Node>& node) const
    {
        std::stringstream ss;
        //ss << node->waste;
        ss << node->profit;
        return ss.str();
    }

    Solution to_solution(
            const std::shared_ptr<Node>& node,
            bool only_last_bin = false) const;

    nlohmann::json json_export_init() const;

    nlohmann::json json_export(
            const std::shared_ptr<Node>& node) const;

private:

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Instance flipper. */
    InstanceFlipper instance_flipper_;

    /** Parameters. */
    Parameters parameters_;

    /**
     * Zobrist keys of 'Node::pos_stack':
     * 'pos_stack_hash_keys_[s][k]' is the key of stack 's' at position 'k'.
     * A node's hash is the XOR of the keys of its stacks' positions; the
     * keys of position 0 are 0, so that the root's hash is 0. Inserting an
     * item of stack 's' updates the hash in constant time, instead of
     * rehashing the whole 'pos_stack' at each lookup in the beam search's
     * history.
     */
    std::vector<std::vector<std::size_t>> pos_stack_hash_keys_;

    /** Insert the next item of stack 'stack_id' in 'node': its position and its hash. */
    inline void increment_pos_stack(
            Node& node,
            StackId stack_id) const
    {
        ItemPos& pos = node.pos_stack[stack_id];
        node.pos_stack_hash ^= pos_stack_hash_keys_[stack_id][pos]
            ^ pos_stack_hash_keys_[stack_id][pos + 1];
        pos++;
    }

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
    std::vector<Area> previous_bins_area_;

    /** First stage orientation. */
    CutOrientation first_stage_orientation_ = CutOrientation::Any;

    /**
     * Effective minimum distance between two consecutive 1-cuts.
     *
     * For 2-staged instances, insertion.x1 does not correspond to a real
     * 1-cut (it is overwritten by the 2-staged collapse), so this is set to
     * 0 in that case; minimum_distance_1_cuts is enforced instead through
     * minimum_distance_2_cuts_, see below.
     */
    Length minimum_distance_1_cuts_ = 0;

    /**
     * Effective minimum distance between two consecutive 2-cuts.
     *
     * For 2-staged instances, depth-2 cuts are the only cuts left once the
     * (possibly flipped) first-stage decision is made, so they are the ones
     * effectively bounded by minimum_distance_1_cuts; minimum_distance_2_cuts
     * has no independent meaning there (there is no 3rd stage for it to
     * separate).
     */
    Length minimum_distance_2_cuts_ = 0;

    /**
     * Effective maximum distance between two consecutive 1-cuts.
     *
     * For 2-staged instances, insertion.x1 does not correspond to a real
     * 1-cut (see minimum_distance_1_cuts_ above), so this is set to -1
     * (unconstrained) in that case; maximum_distance_1_cuts is enforced
     * instead through maximum_distance_2_cuts_, see below.
     */
    Length maximum_distance_1_cuts_ = -1;

    /**
     * Effective maximum distance between two consecutive 2-cuts.
     *
     * For 2-staged instances, depth-2 cuts are the only cuts left once the
     * (possibly flipped) first-stage decision is made, so they are the ones
     * effectively bounded by maximum_distance_1_cuts; maximum_distance_2_cuts
     * has no independent meaning there (there is no 3rd stage for it to
     * separate).
     */
    Length maximum_distance_2_cuts_ = -1;

    /**
     * Effective maximum number of 2-cuts in a first-level sub-plate.
     *
     * For 2-staged instances, depth-2 cuts are the only cuts left once the
     * (possibly flipped) first-stage decision is made, so they are the ones
     * effectively bounded by maximum_number_1_cuts; maximum_number_2_cuts
     * has no independent meaning there (there is no 3rd stage for it to
     * separate) and is not allowed.
     */
    Counter maximum_number_2_cuts_ = -1;

    /**
     * Effective cutting costs, for the 'BinPackingCuttingCost' objective:
     * cutting_costs_[0] is the cost of the bin, cutting_costs_[1..4] are the
     * costs of the 1/2/3/4-cuts, matching the depths actually used by this
     * branching scheme (which never exceed depth 4). For 2-staged instances,
     * depth 1 (x1) does not correspond to a real cut (see
     * maximum_distance_1_cuts_ above), so cutting_costs_[1] is left at
     * {0, 0} and instance().parameters().cutting_costs[1..3] (stages 1 to 3)
     * are shifted into cutting_costs_[2..4] instead.
     */
    std::array<CutCost, 5> cutting_costs_;

    bool no_oriented_items_;

    /**
     * If stacks s1 < s2 < s3 contain identical items in the same order, then
     * stack_pred[s1] = -1, stack_pred[s2] = s1 and stack_pred[s3] = s2.
     */
    std::vector<StackId> stack_pred_;

    /*
     * JSON search tree attributes
     */

    mutable bool json_is_setup_ = false;

    mutable Counter json_counter_ = 0;

    mutable std::vector<std::vector<Counter>> json_items_init_ids_;

    mutable std::vector<Counter> json_bins_init_ids_;

    struct PairHash
    {
        template <class T1, class T2>
        std::size_t operator()(const std::pair<T1,T2> &p) const {
            auto h1 = std::hash<T1>{}(p.first);
            auto h2 = std::hash<T2>{}(p.second);
            size_t hash = 0;
            optimizationtools::hash_combine(hash, h1);
            optimizationtools::hash_combine(hash, h2);
            return hash;
        }
    };

    mutable std::unordered_map<std::pair<Length, Length>, Counter, PairHash> json_cuts_ids_;


    mutable NodeId node_id_ = 0;

    /*
     * Children generation
     */

    /**
     * For each stack, the positions, in increasing order, of the children
     * being generated which contain the item of this stack.
     *
     * 'children' is called recursively after a defect insertion (see
     * 'update'), so there is one such structure for each level of recursion.
     * They are kept between the calls to avoid reallocating them.
     */
    mutable std::deque<std::vector<std::vector<ItemPos>>> children_positions_by_stack_;

    /** Current level of recursion of 'children'. */
    mutable Counter children_depth_ = 0;

    /*
     * Private methods
     */

    const Instance& instance(CutOrientation cut_orientation) const { return (cut_orientation == CutOrientation::Vertical)? instance_: instance_flipper_.flipped_instance(); }

    const Instance& instance(Depth df) const { return (std::abs(df) % 2 == 0)? instance_flipper_.flipped_instance(): instance_; }

    /**
     * Cuts of the current sub-plates of a node, for each depth (1 to 3): the
     * number of cuts of this depth in the current sub-plate of the previous
     * depth, their length, and whether the current sub-plate of this depth
     * ends with a cut.
     */
    struct OpenCuts
    {
        std::array<Counter, 4> number;
        std::array<Length, 4> length;
        std::array<bool, 4> last;
    };

    OpenCuts open_cuts(const Node& node) const;

    /**
     * Return true iff s1 and s2 contains identical objects in the same order.
     */
    bool equals(StackId s1, StackId s2);

    Front front(const Node&) const;

    bool dominates(const Front& f1, const Front& f2) const;

    inline bool full(const Node& node) const { return node.number_of_items == instance_.number_of_items(); }

    /** Get the width of a node. */
    inline Length width(const Node& node) const { return (instance_.parameters().number_of_stages == 3)? node.x1_curr: node.y2_curr; }

    /** Get the height of a node. */
    inline Length height(const Node& node) const { return (instance_.parameters().number_of_stages == 3)? node.x1_curr: node.y2_curr; }

    inline Area second_leftover_value(const Node& node) const
    {
        const Instance& instance = this->instance(node.first_stage_orientation);
        BinPos i = node.number_of_bins - 1;
        CutOrientation o = node.first_stage_orientation;
        BinTypeId bin_type_id = bin_type_ids_[i];
        const BinType& bin_type = instance.bin_type(bin_type_id);
        return (instance_.parameters().number_of_stages >= 3)?
            (node.x1_curr - node.x1_prev)
            * (bin_type.rect.h - bin_type.top_trim - node.y2_curr):
            (node.y2_curr - node.y2_prev)
            * (bin_type.rect.w - bin_type.right_trim - node.x3_curr);
    }

    /** Get the knapsack upper bound of a node. */
    inline Profit ubkp(const Node& node) const;

    /** Get the profit of a node used by the guides 4 and 5. */
    inline Profit knapsack_guide_profit(const Node& node) const { return node.profit - node.anticipated_penalty; }

    inline bool last_insertion_defect(const Node& node) const { return node.number_of_bins > 0 && node.item_type_id_1 == -1 && node.item_type_id_2 == -1; }

    inline Front front(const Node& node, const Insertion& insertion) const;

    inline Area waste(const Node& node, const Insertion& insertion) const;

    /*
     * Attributes of the new node if an insertion is performed at depth 'df'.
     */

    /**
     * Orientation of the last bin if an insertion is performed at depth 'df'.
     */
    inline CutOrientation last_bin_orientation(
            const Node& node,
            Depth df) const;

    /**
     * Position of the last bin if an insertion is performed at depth 'df'.
     * */
    inline BinPos last_bin(
            const Node& node,
            Depth df) const;

    /**
     * Position of the previous 1-cut if an insertion is performed at depth
     * 'df'.
     * */
    inline Length x1_prev(
            const Node& node,
            Depth df) const;

    /**
     * Position of the previous 2-cut if an insertion is performed at depth
     * 'df'.
     */
    inline Length y2_prev(
            const Node& node,
            Depth df) const;

    /**
     * Position of the previous 2-cut if an insertion is performed at depth
     * 'df'.
     */
    inline Length x3_prev(
            const Node& node,
            Depth df) const;

    /**
     * Maximum possible osition of the current 1-cut if an insertion is
     * performed at depth 'df'.
     */
    inline Length x1_max(
            const Node& node,
            Depth df) const;

    /**
     * Maximum possible osition of the current 2-cut if an insertion is
     * performed at depth 'df'.
     */
    inline Length y2_max(
            const Node& node,
            Depth df,
            Length x3) const;

    /*
     * Insertions
     */

    /**
     * Children of a node, while they are generated.
     *
     * Only the children containing the same item can dominate each other.
     * So, to check the dominance of a new child containing a single item,
     * only the children containing this item are considered. They are found
     * through 'positions_by_stack', indexed by the stack of the item.
     */
    struct Children
    {
        /** Children. */
        std::vector<std::shared_ptr<Node>> nodes;

        /**
         * For each stack, the positions, in increasing order, of the nodes
         * containing the item of this stack.
         */
        std::vector<std::vector<ItemPos>>& positions_by_stack;
    };

    /** Add a child at the end of the children. */
    void add_child(
            Children& children,
            const std::shared_ptr<Node>& child) const;

    /**
     * Remove the child at position 'pos'; the last child takes its position.
     */
    void remove_child(
            Children& children,
            ItemPos pos) const;

    /**
     * Compare a new child, containing items 'item_type_id_1' and
     * 'item_type_id_2' (-1 if none) and of front 'child_front', to the
     * children.
     *
     * Remove the children it dominates, and return true if it is dominated.
     */
    bool check_dominance(
            Children& children,
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2,
            const Front& child_front) const;

    /** Insertion of one item. */
    void insertion_1_item(
            Children& children,
            const std::shared_ptr<Node>& pparent,
            ItemTypeId item_type_id,
            bool rotate,
            Depth df) const;

    /** Insertion of two items. */
    void insertion_2_items(
            Children& children,
            const std::shared_ptr<Node>& pparent,
            ItemTypeId item_type_id_1,
            bool rotate1,
            ItemTypeId item_type_id_2,
            bool rotate2,
            Depth df) const;

    /** Insertion of a defect. */
    void insertion_defect(
            Children& children,
            const std::shared_ptr<Node>& pparent,
            DefectId defect_id,
            int mode,
            Depth df) const;

    /** Update insertion (x1, z1, y2, z2) and add insertion to insertions. */
    void update(
            Children& children,
            const std::shared_ptr<Node>& pparent,
            Insertion& insertion) const;

    bool check(const std::vector<SolutionNode>& nodes) const;

    void json_export_setup() const;
};

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Insertion& insertion);

std::ostream& operator<<(
        std::ostream& os,
        const std::vector<BranchingScheme::Insertion>& insertions);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Front& front);

std::ostream& operator<<(
        std::ostream& os,
        const BranchingScheme::Node& node);

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Inlined methods ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

inline bool BranchingScheme::dominates(
        const Front& f1,
        const Front& f2) const
{
    if (f1.i < f2.i)
        return true;
    if (f1.i == f2.i && f1.o == f2.o) {
        const Instance& instance = this->instance(f1.o);
        if (f1.x1_curr <= f2.x1_prev)
            return true;
        if (f1.x1_prev <= f2.x1_prev
                && f1.x1_curr <= f2.x1_curr
                && f1.y2_curr <= f2.y2_prev)
            return true;
        BinTypeId bin_type_id = bin_type_ids_[f1.i];
        const BinType& bin_type = instance.bin_type(bin_type_id);
        Length h = bin_type.rect.h;
        if (f1.y2_curr != h
                && f1.x1_prev <= f2.x1_prev
                && f1.x3_curr <= f2.x3_curr
                && f1.x1_curr <= f2.x1_curr
                && f1.y2_prev <= f2.y2_prev
                && f1.y2_curr <= f2.y2_curr)
            return true;
        if (f2.y2_curr == h
                && f1.x1_prev >= f2.x1_prev
                && f1.x3_curr <= f2.x3_curr
                && f1.x1_curr <= f2.x1_curr
                && f1.y2_prev <= f2.y2_prev
                && f1.y2_curr <= f2.y2_curr)
            return true;
        if (f1.y2_curr != h
                && f2.y2_curr == h
                && f1.x3_curr <= f2.x3_curr
                && f1.x1_curr <= f2.x1_curr
                && f1.y2_prev <= f2.y2_prev
                && f1.y2_curr <= f2.y2_curr)
            return true;
    }
    return false;
}

inline Profit BranchingScheme::ubkp(const Node& node) const
{
    Area remaining_item_area = instance_.item_area() - node.item_area;
    Area remaining_packabla_area = instance_.bin_area() - node.current_area;
    if (remaining_packabla_area >= remaining_item_area) {
        return instance_.item_profit();
    } else {
        ItemTypeId j = instance_.largest_efficiency_item_type_id();
        double e = (double)instance_.item_type(j).profit / instance_.item_type(j).rect.area();
        Profit p = node.profit + remaining_packabla_area * e;
        //std::cout << "j " << j << " " << instance_.item(j) << std::endl;
        //std::cout << "instance_.item_area() " << instance_.item_area() << std::endl;
        //std::cout << "instance_.packable_area() " << instance_.packable_area() << std::endl;
        //std::cout << "node.item_area " << node.item_area << std::endl;
        //std::cout << "remaining_packabla_area " << remaining_packabla_area << std::endl;
        //std::cout << "e " << e << std::endl;
        //std::cout << "p " << p << std::endl;
        assert(p >= 0);
        return p;
    }
}

bool BranchingScheme::operator()(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (parameters_.guide_id) {
    case 0: {
        double guide_1 = (double)node_1->current_area / node_1->item_area;
        double guide_2 = (double)node_2->current_area / node_2->item_area;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 1: {
        double waste_rate_1 = (double)(node_1->current_area - node_1->item_area)
            / node_1->current_area;
        double waste_rate_2 = (double)(node_2->current_area - node_2->item_area)
            / node_2->current_area;
        if (waste_rate_1 < 0.02)
            waste_rate_1 = 0.01 + waste_rate_1 / 2;
        if (waste_rate_2 < 0.02)
            waste_rate_2 = 0.01 + waste_rate_2 / 2;
        double guide_1 = waste_rate_1 / node_1->item_area * node_1->number_of_items;
        double guide_2 = waste_rate_2 / node_2->item_area * node_2->number_of_items;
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
        double guide_1 = (double)node_1->current_area / profit_1;
        double guide_2 = (double)node_2->current_area / profit_2;
        if (parameters_.guide_id == 5) {
            guide_1 = guide_1 / node_1->item_area * node_1->number_of_items;
            guide_2 = guide_2 / node_2->item_area * node_2->number_of_items;
        }
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 6: {
        if (node_1->waste != node_2->waste)
            return node_1->waste < node_2->waste;
        break;
    } case 7: {
        if (ubkp(*node_1) != ubkp(*node_2))
            return ubkp(*node_1) < ubkp(*node_2);
        break;
    } case 8: {
        if (ubkp(*node_1) != ubkp(*node_2))
            return ubkp(*node_1) < ubkp(*node_2);
        if (node_1->waste != node_2->waste)
            return node_1->waste < node_2->waste;
        break;
    } case 9: {
        double guide_1 = (double)node_1->cutting_cost / node_1->item_area;
        double guide_2 = (double)node_2->cutting_cost / node_2->item_area;
        if (guide_1 != guide_2)
            return guide_1 < guide_2;
        break;
    } case 10: {
        double cost_rate_1 = (double)node_1->cutting_cost / node_1->item_area;
        double cost_rate_2 = (double)node_2->cutting_cost / node_2->item_area;
        double guide_1 = cost_rate_1 / node_1->item_area * node_1->number_of_items;
        double guide_2 = cost_rate_2 / node_2->item_area * node_2->number_of_items;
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
namespace rectangleguillotine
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
     * Growth factors of the queue, in the 'Anytime' and 'Exact' optimization
     * modes. If empty, they are chosen from the number of schemes.
     */
    std::vector<double> growth_factors;

    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    NodeId not_anytime_tree_search_queue_size = 1;
};

const TreeSearchOutput tree_search(
        const Instance& instance,
        const TreeSearchParameters& parameters = {});

}
}
