#include "rectangleguillotine/tree_search.hpp"

#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "algorithms/thread_pool.hpp"
#include "treesearchsolver/iterative_beam_search_2.hpp"

#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include "shape/shape.hpp"

#include <algorithm>
#include <numeric>
#include <random>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

BranchingScheme::BranchingScheme(
        const Instance& instance,
        const Parameters& parameters):
    instance_(instance),
    instance_flipper_(instance),
    parameters_(parameters)
{
    copy_dependent_resource_consumptions_ = copy_dependent_resource_consumptions(instance_);

    // Compute pos_stack_hash_keys_, from a fixed seed so that the search is
    // reproducible.
    {
        std::mt19937_64 generator(0);
        pos_stack_hash_keys_.resize(instance.number_of_stacks());
        for (StackId stack_id = 0;
                stack_id < instance.number_of_stacks();
                ++stack_id) {
            std::vector<std::size_t>& keys = pos_stack_hash_keys_[stack_id];
            keys.resize(instance.stack_size(stack_id) + 1, 0);
            for (ItemPos pos = 1; pos <= instance.stack_size(stack_id); ++pos)
                keys[pos] = static_cast<std::size_t>(generator());
        }
    }

    // Compute bin_type_ids_ and previous_bins_area_.
    //
    // For the Knapsack objective, bins are considered by increasing space,
    // regardless of the order in which they appear in the instance.
    // Otherwise, bins are considered in the order in which they appear in
    // the instance.
    {
        std::vector<BinTypeId> bin_type_id_order(instance.number_of_bin_types());
        std::iota(bin_type_id_order.begin(), bin_type_id_order.end(), 0);
        if (instance.objective() == Objective::Knapsack) {
            std::stable_sort(
                    bin_type_id_order.begin(),
                    bin_type_id_order.end(),
                    [&instance](BinTypeId bin_type_id_1, BinTypeId bin_type_id_2)
                    {
                        return instance.bin_type(bin_type_id_1).space()
                            < instance.bin_type(bin_type_id_2).space();
                    });
        }
        Area previous_bin_area = 0;
        for (BinTypeId bin_type_id: bin_type_id_order) {
            const BinType& bin_type = instance.bin_type(bin_type_id);
            for (BinPos copy = 0; copy < bin_type.copies; ++copy) {
                bin_type_ids_.push_back(bin_type_id);
                previous_bins_area_.push_back(previous_bin_area);
                previous_bin_area += bin_type.area();
            }
        }
    }

    // Compute first_stage_orientation_.
    CutOrientation first_stage_orientation = (instance.parameters().first_stage_orientation != CutOrientation::Any)?
        instance.parameters().first_stage_orientation:
        parameters.first_stage_orientation;
    if (instance.parameters().number_of_stages >= 3) {
        first_stage_orientation_ = first_stage_orientation;
    } else if (instance.parameters().number_of_stages == 2) {
        if (first_stage_orientation == CutOrientation::Horizontal) {
            first_stage_orientation_ = CutOrientation::Vertical;
        } else if (first_stage_orientation == CutOrientation::Vertical) {
            first_stage_orientation_ = CutOrientation::Horizontal;
        }
    }

    // Compute minimum_distance_1_cuts_ and minimum_distance_2_cuts_.
    if (instance.parameters().number_of_stages == 2) {
        minimum_distance_1_cuts_ = 0;
        minimum_distance_2_cuts_ = instance.parameters().minimum_distance_1_cuts;
    } else {
        minimum_distance_1_cuts_ = instance.parameters().minimum_distance_1_cuts;
        minimum_distance_2_cuts_ = instance.parameters().minimum_distance_2_cuts;
    }

    // Compute maximum_distance_1_cuts_ and maximum_distance_2_cuts_.
    if (instance.parameters().number_of_stages == 2) {
        maximum_distance_1_cuts_ = -1;
        maximum_distance_2_cuts_ = instance.parameters().maximum_distance_1_cuts;
    } else {
        maximum_distance_1_cuts_ = instance.parameters().maximum_distance_1_cuts;
        maximum_distance_2_cuts_ = instance.parameters().maximum_distance_2_cuts;
    }

    // Compute maximum_number_2_cuts_.
    if (instance.parameters().number_of_stages == 2) {
        maximum_number_2_cuts_ = instance.parameters().maximum_number_1_cuts;
    } else {
        maximum_number_2_cuts_ = instance.parameters().maximum_number_2_cuts;
    }

    // Compute cutting_costs_.
    if (instance.objective() == Objective::BinPackingCuttingCost) {
        const auto& cutting_costs = instance.parameters().cutting_costs;
        auto cutting_cost = [&cutting_costs](Counter stage_id) {
            return (stage_id >= 0 && stage_id < (Counter)cutting_costs.size())?
                cutting_costs[stage_id]:
                CutCost();
        };
        cutting_costs_[0] = cutting_cost(0);
        if (instance.parameters().number_of_stages == 2) {
            cutting_costs_[1] = CutCost();
            cutting_costs_[2] = cutting_cost(1);
            cutting_costs_[3] = cutting_cost(2);
            cutting_costs_[4] = cutting_cost(3);
        } else {
            cutting_costs_[1] = cutting_cost(1);
            cutting_costs_[2] = cutting_cost(2);
            cutting_costs_[3] = cutting_cost(3);
            cutting_costs_[4] = cutting_cost(4);
        }
    }

    // Compute no_oriented_items_;
    no_oriented_items_ = true;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).oriented) {
            no_oriented_items_ = false;
            break;
        }
    }

    // Update stack_pred_
    stack_pred_ = std::vector<StackId>(instance.number_of_stacks(), -1);
    for (StackId s = 0; s < instance.number_of_stacks(); ++s) {
        for (StackId s0 = s - 1; s0 >= 0; --s0) {
            if (equals(s, s0)) {
                stack_pred_[s] = s0;
                break;
            }
        }
    }
}

bool BranchingScheme::equals(StackId s1, StackId s2)
{
    if (instance().stack_size(s1) != instance().stack_size(s2))
        return false;
    for (ItemPos pos = 0; pos < instance().stack_size(s1); ++pos) {
        ItemTypeId item_type_id_1 = instance().item(s1, pos);
        ItemTypeId item_type_id_2 = instance().item(s2, pos);
        const ItemType& item_type_1 = instance().item_type(item_type_id_1);
        const ItemType& item_type_2 = instance().item_type(item_type_id_2);
        if (item_type_1.oriented && item_type_2.oriented
                && item_type_1.rect.w == item_type_2.rect.w
                && item_type_1.rect.h == item_type_2.rect.h
                && item_type_1.profit == item_type_2.profit
                && item_type_1.copies == item_type_2.copies)
            continue;
        if (!item_type_1.oriented && !item_type_2.oriented
                && item_type_1.profit == item_type_2.profit
                && ((item_type_1.rect.w == item_type_2.rect.w && item_type_1.rect.h == item_type_2.rect.h)
                    || (item_type_1.rect.w == item_type_2.rect.h && item_type_1.rect.h == item_type_2.rect.w)))
            continue;
        return false;
    }
    return true;
}

const std::shared_ptr<BranchingScheme::Node> BranchingScheme::root() const
{
    BranchingScheme::Node node;
    node.id = node_id_;
    node_id_++;
    node.pos_stack = std::vector<ItemPos>(instance().number_of_stacks(), 0);
    return std::make_shared<Node>(node);
}

bool BranchingScheme::bound(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance().objective()) {
    case Objective::BinPacking: case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        if (!leaf(node_2))
            return false;
        BinPos bin_pos = -1;
        Area a = instance().item_area() + node_1->waste;
        while (a > 0) {
            bin_pos++;
            if (bin_pos >= instance().number_of_bins())
                return true;
            BinTypeId bin_type_id = bin_type_ids_[bin_pos];
            a -= instance().bin_type(bin_type_id).area();
        }
        return (bin_pos + 1 >= node_2->number_of_bins);
    } case Objective::BinPackingWithLeftovers: {
        if (!leaf(node_2))
            return false;
        return node_1->waste > node_2->waste;
    } case Objective::Knapsack: {
        return ubkp(*node_1) <= node_2->profit;
    } case Objective::Feasibility: {
        if (leaf(node_2))
            return true;
        return false;
    } case Objective::OpenDimensionX: {
        if (!leaf(node_2))
            return false;
        return (std::max)(
                width(*node_1),
                (node_1->waste + instance().item_area() - 1)
                / instance().bin_type(0).rect.h + 1)
            >= width(*node_2);
    } case Objective::OpenDimensionY: {
        if (!leaf(node_2))
            return false;
        return (std::max)(
                height(*node_1),
                (node_1->waste + instance().item_area() - 1)
                / instance().bin_type(0).rect.w + 1)
            >= height(*node_2);
    } case Objective::BinPackingCuttingCost: {
        if (!leaf(node_2))
            return false;
        return node_1->cutting_cost >= node_2->cutting_cost;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "branching scheme 'rectangleguillotine::BranchingScheme' "
            << "does not support objective '" << instance().objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

bool BranchingScheme::better(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance().objective()) {
    case Objective::BinPacking: case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return node_2->number_of_bins > node_1->number_of_bins;
    } case Objective::BinPackingWithLeftovers: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        if (node_2->waste != node_1->waste)
            return node_2->waste > node_1->waste;
        return second_leftover_value(*node_2) < second_leftover_value(*node_1);
    } case Objective::OpenDimensionX: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return width(*node_2) > width(*node_1);
    } case Objective::OpenDimensionY: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return height(*node_2) > height(*node_1);
    } case Objective::Knapsack: {
        return node_2->profit < node_1->profit;
    } case Objective::Feasibility: {
        return node_2->profit < node_1->profit;
    } case Objective::BinPackingCuttingCost: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return node_2->cutting_cost > node_1->cutting_cost;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "branching scheme 'rectangleguillotine::BranchingScheme' "
            << "does not support objective \"" << instance().objective() << "\".";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////// Children ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

/**
 * Coordinates of the right and top borders of a bin, from which no cut is
 * needed (the hard trims are cut, the soft trims aren't), and length of the
 * 1-cuts.
 */
struct BinBorders
{
    Length x_end;
    Length y_end;
    Length h_1_cut;
};

BinBorders bin_borders(const BinType& bin_type)
{
    BinBorders borders;
    borders.x_end = (bin_type.right_trim_type == TrimType::Soft)?
        bin_type.rect.w:
        bin_type.rect.w - bin_type.right_trim;
    borders.y_end = (bin_type.top_trim_type == TrimType::Soft)?
        bin_type.rect.h:
        bin_type.rect.h - bin_type.top_trim;
    borders.h_1_cut = borders.y_end
        - ((bin_type.bottom_trim_type == TrimType::Soft)? 0: bin_type.bottom_trim);
    return borders;
}

}

namespace
{

/**
 * Thickness of the cut below an item on top of its 3-level sub-plate (above a
 * defect) which must not intersect the defect.
 */
Length cut_below_item_above_defect(const Instance& instance)
{
    return (instance.parameters().cut_through_defects)? 0: instance.parameters().cut_thickness;
}

/**
 * Return the id of a defect intersecting an item on top of its 3-level
 * sub-plate (above a defect) at (l, b), or the cut below it.
 */
DefectId item_above_defect_intersects_defect(
        const Instance& instance,
        Length l,
        Length b,
        const rectangleguillotine::ItemType& item_type,
        bool rotate,
        const BinType& bin_type)
{
    return instance.rect_intersects_defect(
            l, l + item_type.width(rotate),
            b - cut_below_item_above_defect(instance), b + item_type.height(rotate),
            bin_type);
}

}

BranchingScheme::OpenCuts BranchingScheme::open_cuts(const Node& node) const
{
    const Instance& instance = this->instance(node.first_stage_orientation);
    const BinType& bin_type = instance.bin_type(bin_type_ids_[node.number_of_bins - 1]);
    BinBorders borders = bin_borders(bin_type);
    OpenCuts open_cuts;
    open_cuts.number = {
        0,
        node.bincurr_number_of_1_cuts,
        node.subplate1curr_number_of_2_cuts,
        node.subplate2curr_number_of_3_cuts};
    // With two stages, the waste of a soft left trim is separated in each
    // 2-level sub-plate, so the 2-cuts start from the left of the bin.
    open_cuts.length = {
        0,
        borders.h_1_cut,
        (instance.parameters().number_of_stages == 2 && bin_type.left_trim_type == TrimType::Soft)?
            node.x1_curr:
            node.x1_curr - node.x1_prev,
        node.y2_curr - node.y2_prev};
    open_cuts.last = {
        false,
        node.x1_curr != borders.x_end,
        node.y2_curr != borders.y_end,
        node.x3_curr != node.x1_curr};
    return open_cuts;
}

Length BranchingScheme::x1_prev(const Node& node, Depth df) const
{
    switch (df) {
    case 0: {
        return node.x1_curr + instance().parameters().cut_thickness;
    } case 1: {
        return node.x1_prev;
    } case 2: {
        return node.x1_prev;
    } default: {
        const Instance& instance = this->instance(df);
        BinPos bin_pos = node.number_of_bins + (-df - 1) / 2;
        BinTypeId bin_type_id = bin_type_ids_[bin_pos];
        return instance.x_start(instance.bin_type(bin_type_id));
    }
    }
}

Length BranchingScheme::x3_prev(const Node& node, Depth df) const
{
    switch (df) {
    case 0: {
        return node.x1_curr + instance().parameters().cut_thickness;
    } case 1: {
        return node.x1_prev;
    } case 2: {
        return node.x3_curr + instance().parameters().cut_thickness;
    } default: {
        const Instance& instance = this->instance(df);
        BinPos bin_pos = node.number_of_bins + (-df - 1) / 2;
        BinTypeId bin_type_id = bin_type_ids_[bin_pos];
        return instance.x_start(instance.bin_type(bin_type_id));
    }
    }
}

Length BranchingScheme::y2_prev(const Node& node, Depth df) const
{
    switch (df) {
    case 0: {
        const Instance& instance = this->instance(node.first_stage_orientation);
        BinTypeId bin_type_id = bin_type_ids_[node.number_of_bins - 1];
        return instance.y_start(instance.bin_type(bin_type_id));
    } case 1: {
        return node.y2_curr + instance().parameters().cut_thickness;
    } case 2: {
        return node.y2_prev;
    } default: {
        const Instance& instance = this->instance(df);
        BinPos bin_pos = node.number_of_bins + (-df - 1) / 2;
        BinTypeId bin_type_id = bin_type_ids_[bin_pos];
        return instance.y_start(instance.bin_type(bin_type_id));
    }
    }
}

BinPos BranchingScheme::last_bin(const Node& node, Depth df) const
{
    if (df >= 0) {
        return node.number_of_bins - 1;
    } else {
        return node.number_of_bins + (-df - 1) / 2;
    }
}

CutOrientation BranchingScheme::last_bin_orientation(const Node& node, Depth df) const
{
    if (df >= 0) {
        return node.first_stage_orientation;
    } else {
        if (std::abs(df) % 2 == 0) {
            return CutOrientation::Horizontal;
        } else {
            return CutOrientation::Vertical;
        }
    }
}

BranchingScheme::Front BranchingScheme::front(
        const Node& node,
        const Insertion& insertion) const
{
    switch (insertion.df) {
    case 0: {
        return {last_bin(node, insertion.df), last_bin_orientation(node, insertion.df),
            node.x1_curr, insertion.x3, insertion.x1,
            0, insertion.y2};
    } case 1: {
        return {last_bin(node, insertion.df), last_bin_orientation(node, insertion.df),
            node.x1_prev, insertion.x3, insertion.x1,
            node.y2_curr, insertion.y2};
    } case 2: {
        return {last_bin(node, insertion.df), last_bin_orientation(node, insertion.df),
            node.x1_prev, insertion.x3, insertion.x1,
            node.y2_prev, insertion.y2};
    } default: {
        return {last_bin(node, insertion.df), last_bin_orientation(node, insertion.df),
            0, insertion.x3, insertion.x1,
            0, insertion.y2};
    }
    }
}

BranchingScheme::Node BranchingScheme::child_tmp(
        const std::shared_ptr<Node>& pparent,
        const Insertion& insertion) const
{
    const Node& parent = *pparent;
    assert(insertion.df <= -1 || insertion.x1 >= parent.x1_curr);
    Node node;

    node.id = node_id_;
    node_id_++;
    node.parent = pparent;
    node.item_type_id_1 = insertion.item_type_id_1;
    node.item_type_id_2 = insertion.item_type_id_2;
    node.df = insertion.df;
    node.x1_curr = insertion.x1;
    node.y2_curr = insertion.y2;
    node.x3_curr = insertion.x3;
    node.x1_max = insertion.x1_max;
    node.y2_max = insertion.y2_max;
    node.z1 = insertion.z1;
    node.z2 = insertion.z2;

    // Compute number_of_bins and first_stage_orientation.
    if (insertion.df < 0) {
        if (std::abs(insertion.df) % 2 == 0) {
            node.first_stage_orientation = CutOrientation::Horizontal;
        } else {
            node.first_stage_orientation = CutOrientation::Vertical;
        }
        node.number_of_bins = parent.number_of_bins
            + (-insertion.df - 1) / 2 + 1;
    } else {
        node.number_of_bins = parent.number_of_bins;
        node.first_stage_orientation = parent.first_stage_orientation;
    }
    const Instance& instance = this->instance(node.first_stage_orientation);

    BinPos i = node.number_of_bins - 1;
    CutOrientation o = node.first_stage_orientation;
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length h = bin_type.rect.h
        - bin_type.top_trim
        - bin_type.bottom_trim;
    Length w = bin_type.rect.w
        - bin_type.right_trim
        - bin_type.left_trim;
    BinBorders borders = bin_borders(bin_type);
    Length x_end = borders.x_end;
    Length y_end = borders.y_end;

    // Compute x1_prev and y2_prev.
    switch (insertion.df) {
    case 0: {
        node.x1_prev = parent.x1_curr + instance.parameters().cut_thickness;
        node.y2_prev = instance.y_start(bin_type);
        break;
    } case 1: {
        node.x1_prev = parent.x1_prev;
        node.y2_prev = parent.y2_curr + instance.parameters().cut_thickness;
        break;
    } case 2: {
        node.x1_prev = parent.x1_prev;
        node.y2_prev = parent.y2_prev;
        break;
    } default: {
        node.x1_prev = instance.x_start(bin_type);
        node.y2_prev = instance.y_start(bin_type);
    }
    }

    Length w_j = node.x3_curr - x3_prev(parent, node.df);
    bool rotate_j1 = (node.item_type_id_1 == -1)?
        false:
        (instance.item_type(node.item_type_id_1).rect.h == w_j);
    bool rotate_j2 = (node.item_type_id_2 == -1)?
        false:
        (instance.item_type(node.item_type_id_2).rect.h == w_j);
    Length h_j1 = (node.item_type_id_1 == -1)?
        -1:
        instance.item_type(node.item_type_id_1).height(rotate_j1);

    // Compute subplate2curr_items_above_defect.
    if (node.df == 2)
        node.subplate2curr_items_above_defect = parent.subplate2curr_items_above_defect;
    if (node.item_type_id_1 == -1 && node.item_type_id_2 != -1) {
        JRX jrx;
        jrx.item_type_id = insertion.item_type_id_2;
        jrx.rotate = rotate_j2;
        jrx.x = x3_prev(parent, node.df);
        node.subplate2curr_items_above_defect.push_back(jrx);
    }

    // Update pos_stack, items_area.
    node.pos_stack = parent.pos_stack;
    node.pos_stack_hash = parent.pos_stack_hash;
    node.number_of_items = parent.number_of_items;
    node.item_area = parent.item_area;
    node.profit = parent.profit;
    if (insertion.item_type_id_1 != -1) {
        const ItemType& item_type = instance.item_type(insertion.item_type_id_1);
        increment_pos_stack(node, item_type.stack_id);
        node.number_of_items++;
        node.item_area += item_type.area();
        node.profit += item_type.profit;
    }
    if (insertion.item_type_id_2 != -1) {
        const ItemType& item_type = instance.item_type(insertion.item_type_id_2);
        increment_pos_stack(node, item_type.stack_id);
        node.number_of_items++;
        node.item_area += item_type.area();
        node.profit += item_type.profit;
    }
    assert(node.item_area <= instance.bin_area());

    // Update last_bin_item_number_of_copies and last_bin_resource_consumption.
    // 'node.profit' is further adjusted below by any 'penalize' resource
    // whose consumption crosses its capacity for the first time as a result
    // of this insertion (see 'Resource::penalize'), mirroring 'Solution::
    // update_indicators' so the search optimizes the same objective the
    // final solution will report.
    // Skipped entirely when the bin type has no resources at all, so
    // instances that don't use resources don't pay for allocating/copying
    // these per-node vectors.
    if (bin_type.number_of_resources() > 0) {
        if (insertion.df < 0) {  // New bin.
            node.last_bin_item_number_of_copies.assign(instance.number_of_item_types(), 0);
            node.last_bin_resource_consumption.assign(bin_type.number_of_resources(), 0.0);
        } else {  // Same bin.
            node.last_bin_item_number_of_copies = parent.last_bin_item_number_of_copies;
            node.last_bin_resource_consumption = parent.last_bin_resource_consumption;
            node.anticipated_penalty = parent.anticipated_penalty;
        }
        for (ItemTypeId item_type_id: {insertion.item_type_id_1, insertion.item_type_id_2}) {
            if (item_type_id == -1)
                continue;
            const ItemType& item_type = instance.item_type(item_type_id);
            ItemPos item_copy = node.last_bin_item_number_of_copies[item_type_id];
            for (const ItemResourceConsumption& item_resource_consumption: item_type.resources[bin_type_id]) {
                ResourceId resource_id = item_resource_consumption.resource_id;
                const Resource& resource = bin_type.resource(resource_id);
                const std::vector<double>& schedule
                    = resource.item_consumptions[item_resource_consumption.consumption_pos].second;
                double previous_consumption = node.last_bin_resource_consumption[resource_id];
                node.last_bin_resource_consumption[resource_id]
                    += schedule_consumption(schedule, item_copy);
                if (resource.penalize
                        && strictly_greater_resource(node.last_bin_resource_consumption[resource_id], resource.capacity, resource.tolerance)
                        && !strictly_greater_resource(previous_consumption, resource.capacity, resource.tolerance)) {
                    node.profit -= resource.penalty;
                }
                node.anticipated_penalty += anticipated_resource_penalty(
                        resource,
                        node.last_bin_resource_consumption[resource_id],
                        parameters_.anticipated_penalty_share)
                    - anticipated_resource_penalty(
                            resource,
                            previous_consumption,
                            parameters_.anticipated_penalty_share);
            }
            node.last_bin_item_number_of_copies[item_type_id]++;
        }
    }

    // The waste of a soft trim is separated with a cut (see 'to_solution'):
    // with three stages, a 1-cut in each bin for a soft left trim; with two
    // stages, a 3-cut in each 2-level sub-plate for a soft left trim; a 2-cut
    // in each 1-level sub-plate for a soft bottom trim.

    // Compute bincurr_number_of_1_cuts.
    bool two_stages = (instance.parameters().number_of_stages == 2);
    if (node.df < 0) {
        node.bincurr_number_of_1_cuts = (!two_stages && bin_type.has_soft_left_trim());
        if (node.x1_curr != x_end)
            node.bincurr_number_of_1_cuts++;
    } else if (node.df == 0) {
        if (node.x1_curr == x_end) {
            node.bincurr_number_of_1_cuts = parent.bincurr_number_of_1_cuts;
        } else {
            node.bincurr_number_of_1_cuts = parent.bincurr_number_of_1_cuts + 1;
        }
    } else { // node.df > 0
        if (node.x1_curr == x_end) {
            if (parent.x1_curr == x_end) {
                node.bincurr_number_of_1_cuts = parent.bincurr_number_of_1_cuts;
            } else {
                node.bincurr_number_of_1_cuts = parent.bincurr_number_of_1_cuts - 1;
            }
        } else {
            node.bincurr_number_of_1_cuts = parent.bincurr_number_of_1_cuts;
        }
    }

    // Compute subplate1curr_number_of_2_cuts.
    if (node.df < 1) {
        node.subplate1curr_number_of_2_cuts = bin_type.has_soft_bottom_trim();
        if (node.y2_curr != y_end)
            node.subplate1curr_number_of_2_cuts++;
    } else if (node.df == 1) {
        if (node.y2_curr == y_end) {
            node.subplate1curr_number_of_2_cuts = parent.subplate1curr_number_of_2_cuts;
        } else {
            node.subplate1curr_number_of_2_cuts = parent.subplate1curr_number_of_2_cuts + 1;
        }
    } else if (node.df > 1) {
        if (node.y2_curr == y_end) {
            if (parent.y2_curr == y_end) {
                node.subplate1curr_number_of_2_cuts = parent.subplate1curr_number_of_2_cuts;
            } else {
                node.subplate1curr_number_of_2_cuts = parent.subplate1curr_number_of_2_cuts - 1;
            }
        } else {
            node.subplate1curr_number_of_2_cuts = parent.subplate1curr_number_of_2_cuts;
        }
    }

    // Compute subplate2curr_number_of_3_cuts: the 3-cut of the previous
    // 3-level sub-plate, which was at the end of the 1-level sub-plate, and
    // the 3-cut of the new one if it isn't at the end of the 1-level
    // sub-plate (both if the 1-level sub-plate is widened beyond the new
    // 3-level sub-plate).
    if (node.df == 2) {
        node.subplate2curr_number_of_3_cuts = parent.subplate2curr_number_of_3_cuts;
        if (parent.x3_curr == parent.x1_curr)
            node.subplate2curr_number_of_3_cuts++;
    } else {
        node.subplate2curr_number_of_3_cuts = (two_stages && bin_type.has_soft_left_trim());
    }
    if (node.x3_curr != node.x1_curr)
        node.subplate2curr_number_of_3_cuts++;

    // Update cutting_cost (for the 'BinPackingCuttingCost' objective). The
    // cuts of the closed sub-plates don't change anymore: their numbers and
    // lengths are kept for each depth. The cuts of the current sub-plates
    // are computed from the node.
    if (instance.objective() == Objective::BinPackingCuttingCost) {
        node.number_of_cuts = parent.number_of_cuts;
        node.length_of_cuts = parent.length_of_cuts;
        // Add 'number' cuts of depth 'depth' of total length 'length'.
        auto add_cuts = [&node](Depth depth, Counter number, Length length)
        {
            node.number_of_cuts[depth] += number;
            node.length_of_cuts[depth] += length;
        };

        // The sub-plates of the parent closed by the node: the cuts of a
        // closed sub-plate don't change anymore. The sub-plates created by
        // a parent without item and closed by the node are merged with the
        // waste in the solution (see 'to_solution'), with their cuts.
        bool parent_without_item = (parent.item_type_id_1 == -1 && parent.item_type_id_2 == -1);
        auto merged = [&parent, &node, parent_without_item](Depth depth)
        {
            return parent_without_item
                && depth >= parent.df + 1
                && depth >= node.df + 2;
        };
        if (parent.number_of_bins > 0) {
            OpenCuts parent_cuts = open_cuts(parent);
            // 2-level sub-plate: its 3-cuts.
            if (node.df <= 1 && !merged(2)) {
                Counter number = parent_cuts.number[3] - (merged(3)? parent_cuts.last[3]: 0);
                add_cuts(3, number, number * parent_cuts.length[3]);
            }
            // 1-level sub-plate: its 2-cuts.
            if (node.df <= 0 && !merged(1)) {
                Counter number = parent_cuts.number[2] - (merged(2)? parent_cuts.last[2]: 0);
                add_cuts(2, number, number * parent_cuts.length[2]);
            }
            // Bin: its 1-cuts.
            if (node.df < 0) {
                Counter number = parent_cuts.number[1] - (merged(1)? parent_cuts.last[1]: 0);
                add_cuts(1, number, number * parent_cuts.length[1]);
            }
        }

        // Potential 3-cuts: the 3-cuts at the end of the 1-level sub-plate
        // become cuts when it is widened.
        if (node.df >= 1) {
            node.number_of_potential_cuts[3] = parent.number_of_potential_cuts[3];
            node.length_of_potential_cuts[3] = parent.length_of_potential_cuts[3];
        }
        if (node.df == 1 && parent.x3_curr == parent.x1_curr && !merged(3)) {
            node.number_of_potential_cuts[3]++;
            node.length_of_potential_cuts[3] += parent.y2_curr - parent.y2_prev;
        }
        if (node.df >= 1 && node.x1_curr > parent.x1_curr) {
            add_cuts(3, node.number_of_potential_cuts[3], node.length_of_potential_cuts[3]);
            node.number_of_potential_cuts[3] = 0;
            node.length_of_potential_cuts[3] = 0;
        }

        // Potential 4-cuts: the 4-cuts at the top of the 2-level sub-plate
        // become cuts when it is heightened. The lengths of the 4-cuts don't
        // change.
        if (node.df == 2) {
            node.number_of_potential_cuts[4] = parent.number_of_potential_cuts[4];
            node.length_of_potential_cuts[4] = parent.length_of_potential_cuts[4];
        }
        if (node.df == 2 && node.y2_curr > parent.y2_curr) {
            add_cuts(4, node.number_of_potential_cuts[4], node.length_of_potential_cuts[4]);
            node.number_of_potential_cuts[4] = 0;
            node.length_of_potential_cuts[4] = 0;
        }
        if (node.item_type_id_1 != -1 && node.item_type_id_2 == -1
                && node.y2_curr == node.y2_prev + h_j1) {
            node.number_of_potential_cuts[4]++;
            node.length_of_potential_cuts[4] += w_j;
        } else if (node.item_type_id_1 != -1 || node.item_type_id_2 != -1) {
            add_cuts(4, 1, w_j);
        }

        // Cost of the bins, of the cuts of the closed sub-plates and of the
        // cuts of the current sub-plates (no 4-cut is in a current
        // sub-plate).
        OpenCuts node_cuts = open_cuts(node);
        node.cutting_cost
            = cutting_costs_[0].fixed * node.number_of_bins
            + cutting_costs_[0].variable * (previous_bins_area_[i] + bin_type.area())
            + cutting_costs_[1].fixed * (node.number_of_cuts[1] + node_cuts.number[1])
            + cutting_costs_[1].variable * (node.length_of_cuts[1] + node_cuts.number[1] * node_cuts.length[1])
            + cutting_costs_[2].fixed * (node.number_of_cuts[2] + node_cuts.number[2])
            + cutting_costs_[2].variable * (node.length_of_cuts[2] + node_cuts.number[2] * node_cuts.length[2])
            + cutting_costs_[3].fixed * (node.number_of_cuts[3] + node_cuts.number[3])
            + cutting_costs_[3].variable * (node.length_of_cuts[3] + node_cuts.number[3] * node_cuts.length[3])
            + cutting_costs_[4].fixed * node.number_of_cuts[4]
            + cutting_costs_[4].variable * node.length_of_cuts[4];
    }

    // Update current_area_ and waste_. The area doesn't include the trims,
    // even the soft ones, since no item can be placed there. When all the
    // items are packed, the last bin is used up to its residual, which starts
    // after the cut thickness of the last cut.
    Length x_max = bin_type.rect.w - bin_type.right_trim;
    Length y_max = bin_type.rect.h - bin_type.top_trim;
    node.current_area = previous_bins_area_[i];
    if (full(node)) {
        Length cut_thickness = instance.parameters().cut_thickness;
        node.current_area += (instance.parameters().number_of_stages >= 3)?
            ((std::min)(node.x1_curr + cut_thickness, x_max) - bin_type.left_trim) * h:
            ((std::min)(node.y2_curr + cut_thickness, y_max) - bin_type.bottom_trim) * w;
    } else {
        node.current_area += (node.x1_prev - bin_type.left_trim) * h
            + ((std::min)(node.x1_curr, x_max) - node.x1_prev) * (node.y2_prev - bin_type.bottom_trim)
            + ((std::min)(node.x3_curr, x_max) - node.x1_prev) * ((std::min)(node.y2_curr, y_max) - node.y2_prev);
    }
    node.waste = node.current_area - node.item_area;
    if (node.waste < 0) {
        throw std::logic_error(
                FUNC_SIGNATURE + "; "
                "node.waste: " + std::to_string(node.waste) + "; "
                "node.current_area: " + std::to_string(node.current_area) + "; "
                "node.item_area: " + std::to_string(node.item_area) + "; "
                "parent.number_of_bins: " + std::to_string(parent.number_of_bins) + "; "
                "node.number_of_bins: " + std::to_string(node.number_of_bins) + "; "
                "node.df: " + std::to_string(node.df) + "; "
                "node.number_of_items: " + std::to_string(node.number_of_items) + "; "
                "node.item_type_id_1: " + std::to_string(node.item_type_id_1) + "; "
                "node.item_type_id_2: " + std::to_string(node.item_type_id_2) + "; "
                "w: " + std::to_string(w) + "; "
                "h: " + std::to_string(h) + "; "
                "node.x1_curr: " + std::to_string(node.x1_curr) + "; "
                "node.y2_curr: " + std::to_string(node.y2_curr) + "; "
                "node.x3_curr: " + std::to_string(node.x3_curr) + ".");
    }
    node.cutting_cost += instance.parameters().waste_cost * node.waste;

    return node;
}

namespace
{

/**
 * Stacks of the items of a node, -1 if none; 'stack_id_2' is also -1 if the
 * two items of the node belong to the same stack.
 */
void node_stacks(
        const Instance& instance,
        const BranchingScheme::Node& node,
        StackId& stack_id_1,
        StackId& stack_id_2)
{
    stack_id_1 = (node.item_type_id_1 == -1)? -1:
        instance.item_type(node.item_type_id_1).stack_id;
    stack_id_2 = (node.item_type_id_2 == -1)? -1:
        instance.item_type(node.item_type_id_2).stack_id;
    if (stack_id_1 == -1) {
        stack_id_1 = stack_id_2;
        stack_id_2 = -1;
    } else if (stack_id_2 == stack_id_1) {
        stack_id_2 = -1;
    }
}

/**
 * Whether a new child containing items 'item_type_id_1' and 'item_type_id_2'
 * may be dominated by 'child'.
 */
bool may_be_dominated_by(
        ItemTypeId item_type_id_1,
        ItemTypeId item_type_id_2,
        const BranchingScheme::Node& child)
{
    return (child.item_type_id_1 != -1 || child.item_type_id_2 != -1)
        && (item_type_id_1 == -1 || item_type_id_1 == child.item_type_id_1 || item_type_id_1 == child.item_type_id_2)
        && (item_type_id_2 == -1 || item_type_id_2 == child.item_type_id_1 || item_type_id_2 == child.item_type_id_2);
}

/**
 * Whether a new child containing items 'item_type_id_1' and 'item_type_id_2'
 * may dominate 'child'.
 */
bool may_dominate(
        ItemTypeId item_type_id_1,
        ItemTypeId item_type_id_2,
        const BranchingScheme::Node& child)
{
    return (item_type_id_1 != -1 || item_type_id_2 != -1)
        && (child.item_type_id_1 == item_type_id_1 || child.item_type_id_1 == item_type_id_2)
        && (child.item_type_id_2 == item_type_id_2 || child.item_type_id_2 == item_type_id_1);
}

}

void BranchingScheme::add_child(
        Children& children,
        const std::shared_ptr<Node>& child) const
{
    ItemPos pos = children.nodes.size();
    children.nodes.push_back(child);
    StackId stack_id_1 = -1;
    StackId stack_id_2 = -1;
    node_stacks(instance(), *child, stack_id_1, stack_id_2);
    children.positions_by_stack[stack_id_1].push_back(pos);
    if (stack_id_2 != -1)
        children.positions_by_stack[stack_id_2].push_back(pos);
}

void BranchingScheme::remove_child(
        Children& children,
        ItemPos pos) const
{
    ItemPos last_pos = children.nodes.size() - 1;
    StackId stack_id_1 = -1;
    StackId stack_id_2 = -1;

    // Remove the position of the child.
    node_stacks(instance(), *children.nodes[pos], stack_id_1, stack_id_2);
    for (StackId stack_id: {stack_id_1, stack_id_2}) {
        if (stack_id == -1)
            continue;
        std::vector<ItemPos>& positions = children.positions_by_stack[stack_id];
        positions.erase(std::find(positions.begin(), positions.end(), pos));
    }

    if (pos != last_pos) {
        // Move the last child to position 'pos'. Its position was the last
        // one of its lists.
        node_stacks(instance(), *children.nodes[last_pos], stack_id_1, stack_id_2);
        for (StackId stack_id: {stack_id_1, stack_id_2}) {
            if (stack_id == -1)
                continue;
            std::vector<ItemPos>& positions = children.positions_by_stack[stack_id];
            assert(positions.back() == last_pos);
            positions.pop_back();
            positions.insert(
                    std::lower_bound(positions.begin(), positions.end(), pos),
                    pos);
        }
        children.nodes[pos] = children.nodes[last_pos];
    }
    children.nodes.pop_back();
}

bool BranchingScheme::check_dominance(
        Children& children,
        ItemTypeId item_type_id_1,
        ItemTypeId item_type_id_2,
        const Front& child_front) const
{
    // The children are compared in the order of their positions. When a child
    // is removed, the last child takes its position and is compared next.

    if ((item_type_id_1 == -1) != (item_type_id_2 == -1)) {
        // The new child contains a single item. Only the children containing
        // this item may dominate the new child or be dominated by it.
        ItemTypeId item_type_id = (item_type_id_1 != -1)?
            item_type_id_1:
            item_type_id_2;
        StackId stack_id = instance().item_type(item_type_id).stack_id;
        const std::vector<ItemPos>& positions = children.positions_by_stack[stack_id];
        for (ItemPos k = 0; k < (ItemPos)positions.size();) {
            ItemPos pos = positions[k];
            const Node& child = *children.nodes[pos];
            if (may_be_dominated_by(item_type_id_1, item_type_id_2, child)
                    && dominates(front(child), child_front)) {
                return true;
            }
            if (may_dominate(item_type_id_1, item_type_id_2, child)
                    && dominates(child_front, front(child))) {
                // If the last child contains the item, it takes the place of
                // the removed child in 'positions'.
                remove_child(children, pos);
                continue;
            }
            ++k;
        }
        return false;
    }

    for (ItemPos pos = 0; pos < (ItemPos)children.nodes.size();) {
        const Node& child = *children.nodes[pos];
        if (may_be_dominated_by(item_type_id_1, item_type_id_2, child)
                && dominates(front(child), child_front)) {
            return true;
        }
        if (may_dominate(item_type_id_1, item_type_id_2, child)
                && dominates(child_front, front(child))) {
            remove_child(children, pos);
            continue;
        }
        ++pos;
    }
    return false;
}

std::vector<std::shared_ptr<BranchingScheme::Node>> BranchingScheme::children(
        const std::shared_ptr<Node>& pparent) const
{
    const Node& parent = *pparent;

    //if (parent.item_type_id_1 != -1
    //        || parent.item_type_id_2 != -1) {
    //    std::cout << "node " << parent.id
    //        << " parent " << ((parent.parent == nullptr)? -1: parent.parent->id)
    //        << " number_of_items " << parent.number_of_items
    //        << " number_of_bins " << parent.number_of_bins
    //        << " df " << parent.df
    //        << " item_type_id_1 " << parent.item_type_id_1
    //        << " item_type_id_2 " << parent.item_type_id_2
    //        << " x1_curr " << parent.x1_curr
    //        << " y2_curr " << parent.y2_curr
    //        << " x3_curr " << parent.x3_curr
    //        << " current_area " << parent.current_area
    //        << " item_area " << parent.item_area
    //        << " guide_0 " << (double)parent.current_area / parent.item_area
    //        << std::endl;
    //}

    if (children_depth_ == (Counter)children_positions_by_stack_.size())
        children_positions_by_stack_.emplace_back(instance().number_of_stacks());
    Children cs {{}, children_positions_by_stack_[children_depth_]};
    children_depth_++;

    // Compute df_max
    Depth df_max = 2;
    if (parent.parent == nullptr)
        df_max = -1;

    for (Depth df = df_max;; --df) {
        BinPos i = last_bin(parent, df);
        CutOrientation o = last_bin_orientation(parent, df);
        if (first_stage_orientation_ != CutOrientation::Any
                && o != first_stage_orientation_) {
            continue;
        }
        if (i >= instance().number_of_bins())
            break;
        // Don't create a new bin right after a defect insertion.
        if (parent.parent != nullptr
                && parent.item_type_id_1 == -1
                && parent.item_type_id_2 == -1
                && df < 0) {
            break;
        }

        const Instance& instance = this->instance(first_stage_orientation_);

        // Simple dominance rule
        bool stop = false;
        for (const auto& child: cs.nodes) {
            if (df == 1
                    && child->x1_curr == parent.x1_curr
                    && child->y2_curr == parent.y2_curr) {
                stop = true;
                break;
            } else if (df == 0
                    && child->x1_curr == parent.x1_curr) {
                stop = true;
                break;
            } else if (df < 0) {
                stop = true;
                break;
            }
        }
        if (stop)
            break;

        //std::cout << "df " << df << std::endl;
        Length x = x3_prev(parent, df);
        Length y = y2_prev(parent, df);

        // Try inserting an item
        for (StackId s = 0; s < instance.number_of_stacks(); ++s) {
            if (parent.pos_stack[s] == instance.stack_size(s))
                continue;
            StackId sp = stack_pred_[s];
            if (sp != -1 && parent.pos_stack[sp] <= parent.pos_stack[s])
                continue;

            ItemTypeId item_type_id = instance.item(s, parent.pos_stack[s]);
            const ItemType& item_type = instance.item_type(item_type_id);

            if (!item_type.oriented) {
                bool b = item_type.rect.w > item_type.rect.h;
                insertion_1_item(
                        cs,
                        pparent,
                        item_type_id,
                        !b,  // rotate
                        df);
                insertion_1_item(
                        cs,
                        pparent,
                        item_type_id,
                        b,  // rotate
                        df);
            } else {
                insertion_1_item(
                        cs,
                        pparent,
                        item_type_id,
                        false,  // rotate
                        df);
            }

            // Try adding it with a second item
            if (instance.parameters().cut_type == CutType::Roadef2018) {
                Length wj = item_type.rect.w;
                Length wjr = item_type.rect.h;
                for (StackId s2 = s; s2 < instance.number_of_stacks(); ++s2) {
                    ItemTypeId item_type_id_2 = -1;
                    if (s2 == s) {
                        // Check is the whold stack has already been packed.
                        if (parent.pos_stack[s2] + 1 == instance.stack_size(s2))
                            continue;
                        StackId sp2 = stack_pred_[s2];
                        if (sp2 != -1
                                && parent.pos_stack[sp2]
                                <= parent.pos_stack[s2])
                            continue;
                        item_type_id_2 = instance.item(s2, parent.pos_stack[s2] + 1);
                    } else {
                        // Check is the whold stack has already been packed.
                        if (parent.pos_stack[s2] == instance.stack_size(s2))
                            continue;
                        StackId sp2 = stack_pred_[s2];
                        if ((sp2 == s
                                    && parent.pos_stack[sp2] + 1
                                    <= parent.pos_stack[s2])
                                || (sp2 != -1
                                    && sp2 != s
                                    && parent.pos_stack[sp2]
                                    <= parent.pos_stack[s2]))
                            continue;
                        item_type_id_2 = instance.item(s2, parent.pos_stack[s2]);
                    }

                    const ItemType& item_type_2 = instance.item_type(item_type_id_2);
                    Length wj2 = item_type_2.rect.w;
                    Length wj2r = item_type_2.rect.h;
                    if (wj == wj2)
                        insertion_2_items(
                                cs,
                                pparent,
                                item_type_id,
                                false,  // rotate_1
                                item_type_id_2,
                                false,  // rotate_2
                                df);
                    if (!item_type_2.oriented)
                        if (wj == wj2r)
                            insertion_2_items(
                                    cs,
                                    pparent,
                                    item_type_id,
                                    false,  // rotate_1
                                    item_type_id_2,
                                    true,  // rotate_2
                                    df);
                    if (!item_type.oriented) {
                        if (wjr == wj2)
                            insertion_2_items(
                                    cs,
                                    pparent,
                                    item_type_id,
                                    true,  // rotate_1
                                    item_type_id_2,
                                    false,  // rotate_2
                                    df);
                        if (!item_type_2.oriented)
                            if (wjr == wj2r)
                                insertion_2_items(
                                        cs,
                                        pparent,
                                        item_type_id,
                                        true,  // rotate_1
                                        item_type_id_2,
                                        true,  // rotate_2
                                        df);
                    }
                }
            }
        }

        // Try inserting a defect.
        bool insert_defect = true;
        if (parent.parent != nullptr
                && parent.item_type_id_1 == -1
                && parent.item_type_id_2 == -1) {
            if (df == 2)
                insert_defect = false;
            if (parent.df >= df)
                insert_defect = false;
        }
        if (insert_defect) {
            BinTypeId bin_type_id = bin_type_ids_[i];
            const BinType& bin_type = instance.bin_type(bin_type_id);
            for (DefectId defect_id = 0;
                    defect_id < (DefectId)bin_type.defects.size();
                    ++defect_id) {
                const Defect& defect = bin_type.defects[defect_id];
                if (defect.right() >= x
                        && defect.top() >= y) {
                    if (!instance.parameters().cut_through_defects) {
                        insertion_defect(cs, pparent, defect_id, 0, df);
                    } else {
                        insertion_defect(cs, pparent, defect_id, 1, df);
                        insertion_defect(cs, pparent, defect_id, 2, df);
                    }
                }
            }
        }
    }

    // Clear the positions for the next calls.
    children_depth_--;
    for (const auto& child: cs.nodes) {
        StackId stack_id_1 = -1;
        StackId stack_id_2 = -1;
        node_stacks(instance(), *child, stack_id_1, stack_id_2);
        cs.positions_by_stack[stack_id_1].clear();
        if (stack_id_2 != -1)
            cs.positions_by_stack[stack_id_2].clear();
    }

    if (parent.item_type_id_1 != -1 || parent.item_type_id_2 != -1) {
        bool has_df_2 = false;
        bool has_df_1 = false;
        bool has_df_0 = false;
        for (const auto& child: cs.nodes) {
            if (child->number_of_bins == parent.number_of_bins)
                has_df_0 = true;
            if (child->number_of_bins == parent.number_of_bins
                    && child->x1_curr == parent.x1_curr)
                has_df_1 = true;
            if (child->number_of_bins == parent.number_of_bins
                    && child->x1_curr == parent.x1_curr
                    && child->y2_curr == parent.y2_curr) {
                has_df_2 = true;
            }
        }

        for (auto it = cs.nodes.begin(); it != cs.nodes.end();) {
            bool b = true;
            bool dominated = false;
            const auto& child = *it;
            if (has_df_2 &&
                    (child->number_of_bins > parent.number_of_bins
                     || child->x1_prev >= parent.x1_curr
                     || child->y2_prev >= parent.y2_curr)) {
                dominated = true;
            } else if (has_df_1
                    && (child->number_of_bins > parent.number_of_bins
                     || child->x1_prev >= parent.x1_curr)) {
                dominated = true;
            } else if (has_df_0
                    && child->number_of_bins > parent.number_of_bins) {
                dominated = true;
            }
            if (dominated) {
                if (std::next(it) != cs.nodes.end()) {
                    *it = cs.nodes.back();
                    cs.nodes.pop_back();
                    b = false;
                } else {
                    cs.nodes.pop_back();
                    break;
                }
            }
            if (b)
                ++it;
        }
    }

    //if (parent.item_type_id_1 != -1
    //        || parent.item_type_id_2 != -1) {
    //    for (const Insertion& insertion: insertions(cs)) {
    //        std::cout << "* " << insertion << std::endl;
    //    }
    //}
    return std::move(cs.nodes);
}

Area BranchingScheme::waste(
        const Node& node,
        const Insertion& insertion) const
{
    BinPos i = last_bin(node, insertion.df);
    CutOrientation o = last_bin_orientation(node, insertion.df);
    const Instance& instance = this->instance(o);
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length h = bin_type.rect.h;
    Front f = front(node, insertion);
    ItemPos n = node.number_of_items;
    Area item_area = node.item_area;
    if (insertion.item_type_id_1 != -1) {
        n++;
        item_area += instance.item_type(insertion.item_type_id_1).area();
    }
    if (insertion.item_type_id_2 != -1) {
        n++;
        item_area += instance.item_type(insertion.item_type_id_2).area();
    }
    Area current_area = (n == instance.number_of_items())?
        previous_bins_area_[i]
        + (f.x1_curr * h):
        previous_bins_area_[i]
        + f.x1_prev * h
        + (f.x1_curr - f.x1_prev) * f.y2_prev
        + (f.x3_curr - f.x1_prev) * (f.y2_curr - f.y2_prev);
    return current_area - item_area;
}

Length BranchingScheme::x1_max(const Node& node, Depth df) const
{
    switch (df) {
    case 0: {
        BinPos i = node.number_of_bins - 1;
        CutOrientation o = node.first_stage_orientation;
        const Instance& instance = this->instance(o);
        BinTypeId bin_type_id = bin_type_ids_[i];
        const BinType& bin_type = instance.bin_type(bin_type_id);
        Length x = (bin_type.right_trim_type == TrimType::Hard)?
            bin_type.rect.w - bin_type.right_trim:
            bin_type.rect.w;
        if (maximum_distance_1_cuts_ != -1)
            if (x > x1_prev(node, df) + maximum_distance_1_cuts_)
                x = x1_prev(node, df) + maximum_distance_1_cuts_;
        return x;
    } case 1: {
        BinPos i = node.number_of_bins - 1;
        CutOrientation o = node.first_stage_orientation;
        const Instance& instance = this->instance(o);
        BinTypeId bin_type_id = bin_type_ids_[i];
        const BinType& bin_type = instance.bin_type(bin_type_id);
        Length x = node.x1_max;
        if (!instance.parameters().cut_through_defects)
            for (const Defect& defect: bin_type.defects)
                if (defect.bottom() < node.y2_curr + instance.parameters().cut_thickness
                        && defect.top() > node.y2_curr)
                    if (defect.left() > node.x1_prev)
                        if (x > defect.left() - instance.parameters().cut_thickness)
                            x = defect.left() - instance.parameters().cut_thickness;;
        return x;
    } case 2: {
        return node.x1_max;
    } default: {
        BinPos i = node.number_of_bins + (-df - 1) / 2;
        const Instance& instance = this->instance(df);
        BinTypeId bin_type_id = bin_type_ids_[i];
        const BinType& bin_type = instance.bin_type(bin_type_id);
        Length x = (bin_type.right_trim_type == TrimType::Hard)?
            bin_type.rect.w - bin_type.right_trim:
            bin_type.rect.w;
        if (maximum_distance_1_cuts_ != -1)
            if (x > x1_prev(node, df) + maximum_distance_1_cuts_)
                x = x1_prev(node, df) + maximum_distance_1_cuts_;
        return x;
    }
    }
}

Length BranchingScheme::y2_max(
        const Node& node,
        Depth df,
        Length x3) const
{
    CutOrientation o = last_bin_orientation(node, df);
    BinPos i = last_bin(node, df);
    const Instance& instance = this->instance(o);
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length y = (df == 2)?
        node.y2_max:
        (bin_type.top_trim_type == TrimType::Hard)?
        bin_type.rect.h - bin_type.top_trim:
        bin_type.rect.h;
    if (!instance.parameters().cut_through_defects)
        for (const Defect& defect: bin_type.defects)
            if (defect.left() < x3 + instance.parameters().cut_thickness
                    && defect.right() > x3)
                if (defect.bottom() >= y2_prev(node, df))
                    if (y > defect.bottom() - instance.parameters().cut_thickness)
                        y = defect.bottom() - instance.parameters().cut_thickness;
    if (maximum_distance_2_cuts_ != -1)
        if (y > y2_prev(node, df) + maximum_distance_2_cuts_)
            y = y2_prev(node, df) + maximum_distance_2_cuts_;
    return y;
}

BranchingScheme::Front BranchingScheme::front(
        const BranchingScheme::Node& node) const
{
    Front f;
    f.i = static_cast<BinPos>(node.number_of_bins - 1);
    f.o = node.first_stage_orientation;
    f.x1_prev = node.x1_prev;
    f.x3_curr = node.x3_curr;
    f.x1_curr = node.x1_curr;
    f.y2_prev = node.y2_prev;
    f.y2_curr = node.y2_curr;
    return f;
}

void BranchingScheme::insertion_1_item(
        Children& children,
        const std::shared_ptr<Node>& pparent,
        ItemTypeId item_type_id,
        bool rotate,
        Depth df) const
{
    assert(df <= 3);

    // Check defect intersection
    const Node& parent = *pparent;
    CutOrientation o = last_bin_orientation(parent, df);
    BinPos i = last_bin(parent, df);
    const Instance& instance = this->instance(o);
    const rectangleguillotine::ItemType& item_type = instance.item_type(item_type_id);
    Length x = x3_prev(parent, df) + item_type.width(rotate);
    Length y = y2_prev(parent, df) + item_type.height(rotate);
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length w = bin_type.rect.w - bin_type.right_trim;
    Length h = bin_type.rect.h - bin_type.top_trim;
    if (x > w) {
        return;
    }
    if (y > h) {
        return;
    }

    // Homogenous
    if (df == 2 && instance.parameters().cut_type == CutType::Homogenous
            && parent.item_type_id_1 != item_type_id) {
        return;
    }

    Insertion insertion {
        item_type_id, -1, df,
        x, y, x,
        x1_max(parent, df), y2_max(parent, df, x), 0, 0};

    // Check defect intersection, of the item and of the cut above it.
    DefectId defect_id = instance.item_intersects_defect(
            x3_prev(parent, df),
            y2_prev(parent, df),
            item_type,
            rotate,
            bin_type);
    if (defect_id < 0 && !instance.parameters().cut_through_defects) {
        defect_id = instance.rect_intersects_defect(
                x3_prev(parent, df),
                x,
                y,
                y + instance.parameters().cut_thickness,
                bin_type);
    }
    if (defect_id >= 0) {
        if (instance.parameters().cut_type == CutType::Roadef2018
                || instance.parameters().cut_type == CutType::NonExact) {
            // Place the item on top of its third-level sub-plate
            insertion.item_type_id_1 = -1;
            insertion.item_type_id_2 = item_type_id;
            Length min_waste = instance.parameters().minimum_waste_length;
            if (df <= 0)  // y1_prev is the bottom trim.
                if (bin_type.bottom_trim_type == TrimType::Soft)
                    min_waste = std::max(Length(0), min_waste - bin_type.bottom_trim);
            insertion.y2 += instance.parameters().cut_thickness + min_waste;
            insertion.z2 = 1;
        } else {
            return;
        }
    }

    // Update insertion.z2 with respect to cut_type()
    if (instance.parameters().cut_type == CutType::Exact
            || instance.parameters().cut_type == CutType::Homogenous)
        insertion.z2 = 2;

    update(children, pparent, insertion);
}

void BranchingScheme::insertion_2_items(
        Children& children,
        const std::shared_ptr<Node>& pparent,
        ItemTypeId item_type_id_1,
        bool rotate1,
        ItemTypeId item_type_id_2,
        bool rotate2,
        Depth df) const
{
    assert(df <= 3);

    // Check defect intersection
    const Node& parent = *pparent;
    CutOrientation o = last_bin_orientation(parent, df);
    BinPos i = last_bin(parent, df);
    const Instance& instance = this->instance(o);
    const ItemType& item_type_1 = instance.item_type(item_type_id_1);
    const ItemType& item_type_2 = instance.item_type(item_type_id_2);
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length w = bin_type.rect.w - bin_type.right_trim;
    Length h = bin_type.rect.h - bin_type.top_trim;
    Length h_j1 = item_type_1.height(rotate1);
    Length x = x3_prev(parent, df) + item_type_1.width(rotate1);
    Length y = y2_prev(parent, df)
        + h_j1
        + instance.parameters().cut_thickness
        + item_type_2.height(rotate2);
    if (x > w || y > h) {
        return;
    }
    if (instance.item_intersects_defect(
                x3_prev(parent, df),
                y2_prev(parent, df),
                item_type_1,
                rotate1,
                bin_type) >= 0
            || instance.item_intersects_defect(
                x3_prev(parent, df),
                y2_prev(parent, df) + h_j1,
                item_type_2,
                rotate2,
                bin_type) >= 0) {
        return;
    }

    Insertion insertion {
        item_type_id_1, item_type_id_2, df,
        x, y, x,
        x1_max(parent, df), y2_max(parent, df, x), 0, 2};

    update(children, pparent, insertion);
}

void BranchingScheme::insertion_defect(
        Children& children,
        const std::shared_ptr<Node>& pparent,
        DefectId defect_id,
        int mode,
        Depth df) const
{
    assert(df <= 3);

    // Check defect intersection
    const Node& parent = *pparent;
    CutOrientation o = last_bin_orientation(parent, df);
    BinPos i = last_bin(parent, df);
    const Instance& instance = this->instance(o);
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    const Defect& defect = bin_type.defects[defect_id];
    Length w = bin_type.rect.w - bin_type.right_trim;
    Length h = bin_type.rect.h - bin_type.top_trim;
    Length min_waste = instance.parameters().minimum_waste_length;
    Length x_min = x3_prev(parent, df) + min_waste;
    Length y_min = y2_prev(parent, df) + min_waste;
    if (df <= -1)  // x1_prev is the left trim.
        if (bin_type.left_trim_type == TrimType::Soft)
            x_min = min_waste;
    if (df <= 0)  // y2_prev is the bottom trim.
        if (bin_type.bottom_trim_type == TrimType::Soft)
            y_min = min_waste;
    Length x = (mode != 1)?
        std::max(defect.right(), x_min):
        std::max(defect.left() + 1, x_min);
    Length y = (mode != 2)?
        std::max(defect.top(), y_min):
        std::max(defect.bottom() + 1, y_min);

    Insertion insertion {
        -1, -1, df,
        x, y, x,
        x1_max(parent, df), y2_max(parent, df, x), 1, 1};

    update(children, pparent, insertion);
}

void BranchingScheme::update(
        Children& children,
        const std::shared_ptr<Node>& pparent,
        Insertion& insertion) const
{
    const Node& parent = *pparent;
    CutOrientation o = last_bin_orientation(parent, insertion.df);
    BinPos i = last_bin(parent, insertion.df);
    const Instance& instance = this->instance(o);
    Length min_waste = instance.parameters().minimum_waste_length;
    Length cut_thickness = instance.parameters().cut_thickness;
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length w_orig = bin_type.rect.w;
    Length h_orig = bin_type.rect.h;
    Length w = w_orig - bin_type.right_trim;
    Length h = h_orig - bin_type.top_trim;
    Length w_physical = (bin_type.right_trim_type == TrimType::Soft)? w_orig: w;
    Length h_physical = (bin_type.top_trim_type == TrimType::Soft)? h_orig: h;

    //std::cout << "update  " << insertion << std::endl;

    // If there is no min_waste constraint, we set insertion.z1 and
    // insertion.z2 to 1 instead of 0 directly. This simplifies the handling of
    // the constraint when the cut thickness is non-null.
    if (min_waste <= 1) {
        if (insertion.z1 == 0)
            insertion.z1 = 1;
        if (insertion.z2 == 0)
            insertion.z2 = 1;
    }

    // Update insertion.x1 and insertion.z1 with respect to min1cut()
    //std::cout << "- update min1cut  " << insertion << std::endl;
    if ((insertion.item_type_id_1 != -1 || insertion.item_type_id_2 != -1)
            && insertion.x1 - x1_prev(parent, insertion.df) < minimum_distance_1_cuts_) {
        if (insertion.z1 == 0) {
            insertion.x1 = std::max(
                    insertion.x1 + cut_thickness + min_waste,
                    x1_prev(parent, insertion.df) + minimum_distance_1_cuts_);
            insertion.z1 = 1;
        } else { // insertion.z1 = 1
            insertion.x1 = x1_prev(parent, insertion.df) + minimum_distance_1_cuts_;
        }
    }

    // Update insertion.y2 and insertion.z2 with respect to min2cut()
    //std::cout << "- update min2cut  " << insertion << std::endl;
    if ((insertion.item_type_id_1 != -1 || insertion.item_type_id_2 != -1)
            && insertion.y2 - y2_prev(parent, insertion.df) < minimum_distance_2_cuts_) {
        if (insertion.z2 == 0) {
            insertion.y2 = std::max(
                    insertion.y2 + cut_thickness + min_waste,
                    y2_prev(parent, insertion.df) + minimum_distance_2_cuts_);
            insertion.z2 = 1;
        } else if (insertion.z2 == 1) {
            insertion.y2 = y2_prev(parent, insertion.df) + minimum_distance_2_cuts_;
        } else { // insertion.z2 == 2
            return;
        }
    }

    // Update insertion.x1 and insertion.z1 with respect to one1cut()
    //std::cout << "- update maximum_number_1_cuts  " << insertion << std::endl;
    // The number of 1-cuts of the bin before the new 1-level sub-plate: in a
    // new bin, the cut of the waste of a soft left trim with three stages.
    Counter number_of_1_cuts = (insertion.df == 0)?
        parent.bincurr_number_of_1_cuts:
        (instance.parameters().number_of_stages >= 3 && bin_type.has_soft_left_trim());
    if (instance.parameters().maximum_number_1_cuts != -1
            && insertion.df <= 0
            && number_of_1_cuts == instance.parameters().maximum_number_1_cuts
            && insertion.x1 != w) {
        if (insertion.z1 == 0) {
            if (insertion.x1 + cut_thickness + min_waste > w_physical)
                return;
            insertion.x1 = w_physical;
        } else { // insertion.z1 == 1
            insertion.x1 = w_physical;
        }
    }

    // Update insertion.y2 and insertion.z2 with respect to one2cut()
    //std::cout << "- update maximum_number_2_cuts  " << insertion << std::endl;
    // The number of 2-cuts of the 1-level sub-plate before the new 2-level
    // sub-plate: in a new 1-level sub-plate, the cut of the waste of a soft
    // bottom trim.
    Counter number_of_2_cuts = (insertion.df == 1)?
        parent.subplate1curr_number_of_2_cuts:
        bin_type.has_soft_bottom_trim();
    if (maximum_number_2_cuts_ != -1
            && insertion.df <= 1
            && number_of_2_cuts == maximum_number_2_cuts_
            && insertion.y2 != h) {
        if (insertion.z2 == 0) {
            if (insertion.y2 + cut_thickness + min_waste > h_physical)
                return;
            insertion.y2 = h_physical;
        } else if (insertion.z2 == 1) {
            insertion.y2 = h_physical;
        } else { // insertion.z2 == 2
            return;
        }
    }

    // Update insertion.x1 if 2-staged
    //std::cout << "- update 2-staged  " << insertion << std::endl;
    if (instance.parameters().number_of_stages == 2 && insertion.x1 != w_physical) {
        if (insertion.z1 == 0) {
            if (insertion.x1 + cut_thickness + min_waste > w_physical)
                return;
            insertion.x1 = w_physical;
        } else { // insertion.z1 == 1
            insertion.x1 = w_physical;
        }
    }

    // Update insertion.x1 and insertion.z1 with respect to x1_curr() and z1().
    //std::cout << "- update x1_curr  " << insertion << std::endl;
    if (insertion.df >= 1) {
        if (insertion.z1 == 0) {
            if (insertion.x1 + min_waste + cut_thickness <= parent.x1_curr) {
                insertion.x1 = parent.x1_curr;
                insertion.z1 = parent.z1;
            } else if (insertion.x1 < parent.x1_curr) { // x - min_waste < insertion.x1 < x
                if (parent.z1 == 0) {
                    insertion.x1 = parent.x1_curr + cut_thickness + min_waste;
                    insertion.z1 = 1;
                } else {
                    insertion.x1 = insertion.x1 + cut_thickness + min_waste;
                    insertion.z1 = 1;
                }
            } else if (insertion.x1 == parent.x1_curr) {
            } else { // x1_curr() < insertion.x1
                if (parent.z1 == 0 && insertion.x1 < parent.x1_curr + cut_thickness + min_waste) {
                    insertion.x1 = insertion.x1 + cut_thickness + min_waste;
                    insertion.z1 = 1;
                }
            }
        } else { // insertion.z1 == 1
            if (insertion.x1 <= parent.x1_curr) {
                insertion.x1 = parent.x1_curr;
                insertion.z1 = parent.z1;
            } else { // x1_curr() < insertion.x1
                if (parent.z1 == 0 && parent.x1_curr + cut_thickness + min_waste > insertion.x1)
                    insertion.x1 = parent.x1_curr + cut_thickness + min_waste;
            }
        }
    }

    // Update insertion.y2 and insertion.z2 with respect to y2_curr() and z1().
    //std::cout << "- update y2_curr  " << insertion << std::endl;
    if (insertion.df == 2) {
        if (insertion.z2 == 0) {
            if (insertion.y2 + cut_thickness + min_waste <= parent.y2_curr) {
                insertion.y2 = parent.y2_curr;
                insertion.z2 = parent.z2;
            } else if (insertion.y2 < parent.y2_curr) { // y_curr() - cut_thickness - min_waste < insertion.y4 < y_curr()
                if (parent.z2 == 2) {
                    return;
                } else if (parent.z2 == 0) {
                    insertion.y2 = parent.y2_curr + cut_thickness + min_waste;
                    insertion.z2 = 1;
                } else { // z2() == 1
                    insertion.y2 = insertion.y2 + cut_thickness + min_waste;
                    insertion.z2 = 1;
                }
            } else if (insertion.y2 == parent.y2_curr) {
                if (parent.z2 == 2)
                    insertion.z2 = 2;
            } else if (parent.y2_curr < insertion.y2
                    && insertion.y2 < parent.y2_curr + cut_thickness + min_waste) {
                if (parent.z2 == 2) {
                    return;
                } else if (parent.z2 == 0) {
                    insertion.y2 = insertion.y2 + cut_thickness + min_waste;
                    insertion.z2 = 1;
                } else { // z2() == 1
                }
            } else { // y2_curr() + cut_thickness + min_waste <= insertion.y2
                if (parent.z2 == 2) {
                    return;
                }
            }
        } else if (insertion.z2 == 1) {
            if (insertion.y2 <= parent.y2_curr) {
                insertion.y2 = parent.y2_curr;
                insertion.z2 = parent.z2;
            } else if (parent.y2_curr < insertion.y2
                    && insertion.y2 < parent.y2_curr + cut_thickness + min_waste) {
                if (parent.z2 == 2) {
                    return;
                } else if (parent.z2 == 0) {
                    insertion.y2 = parent.y2_curr + cut_thickness + min_waste;
                } else { // z2() == 1
                }
            } else {
                if (parent.z2 == 2) {
                    return;
                }
            }
        } else { // insertion.z2 == 2
            if (insertion.y2 < parent.y2_curr) {
                return;
            } else if (insertion.y2 == parent.y2_curr) {
            } else if (parent.y2_curr < insertion.y2
                    && insertion.y2 < parent.y2_curr + cut_thickness + min_waste) {
                if (parent.z2 == 2) {
                    return;
                } else if (parent.z2 == 0) {
                    return;
                } else { // z2() == 1
                }
            } else { // y2_curr() + cut_thickness + min_waste <= insertion.y2
                if (parent.z2 == 2) {
                    return;
                }
            }
        }
    }

    // Update insertion.x1 and insertion.z1 with respect to defect intersections.
    //std::cout << "- update x1 defects  " << insertion << std::endl;
    if (!instance.parameters().cut_through_defects) {
        for (;;) {
            DefectId defect_id = instance.rect_intersects_defect(
                    insertion.x1,
                    insertion.x1 + instance.parameters().cut_thickness,
                    0,
                    h_orig,
                    bin_type);
            if (defect_id == -1)
                break;
            const Defect& defect = bin_type.defects[defect_id];
            insertion.x1 = (insertion.z1 == 0)?
                std::max(defect.right(), insertion.x1 + cut_thickness + min_waste):
                defect.right();
            insertion.z1 = 1;
        }
    }

    // Check right soft-trim.
    //std::cout << "- update right soft-trim  " << insertion << std::endl;
    if (insertion.x1 > w) {
        if (insertion.x1 == w_physical) {
        } else if (insertion.x1 < w_physical) {
            if (insertion.z1 == 1) {
                insertion.x1 = w_physical;
            } else {  // insertion.z1 == 0
                if (insertion.x1 + min_waste <= w_physical) {
                    insertion.x1 = w_physical;
                } else {
                    return;
                }
            }
        } else {
            return;
        }
    }

    // Increase width if too close from border
    //std::cout << "- update x border  " << insertion << std::endl;
    if (insertion.x1 < w_physical
            && min_waste > 0
            && insertion.x1 + cut_thickness + min_waste > w_physical) {
        if (insertion.z1 == 1) {
            insertion.x1 = w_physical;
            insertion.z1 = 0;
        } else { // insertion.z1 == 0
            return;
        }
    }


    // Check max width
    //std::cout << "- update max width  " << insertion << std::endl;
    if (insertion.x1 > insertion.x1_max) {
        return;
    }

    // Update insertion.y2 and insertion.z2 with respect to defect intersections.
    //std::cout << "- update y2 defects  " << insertion << std::endl;
    bool y2_fixed = (insertion.z2 == 2 || (insertion.df == 2 && parent.z2 == 2));

    for (;;) {
        bool found = false;

        // Increase y2 if it intersects a defect.
        if (!instance.parameters().cut_through_defects) {
            DefectId defect_id = instance.rect_intersects_defect(
                    x1_prev(parent, insertion.df),
                    insertion.x1,
                    insertion.y2,
                    insertion.y2 + cut_thickness,
                    bin_type);
            if (defect_id != -1) {
                const Defect& defect = bin_type.defects[defect_id];
                if (y2_fixed) {
                    return;
                }
                insertion.y2 = (insertion.z2 == 0)?
                    std::max(
                            defect.top(),
                            insertion.y2 + cut_thickness + min_waste):
                    defect.top();
                insertion.z2 = 1;
                found = true;
            }
        }

        // Increase y2 if an item on top of its third-level sub-plate
        // intersects a defect.
        if (insertion.df == 2) {
            for (auto jrx: parent.subplate2curr_items_above_defect) {
                const ItemType& item_type = instance.item_type(jrx.item_type_id);
                Length h_j2 = item_type.height(jrx.rotate);
                Length l = jrx.x;
                DefectId defect_id = item_above_defect_intersects_defect(
                        instance,
                        l,
                        insertion.y2 - h_j2,
                        item_type,
                        jrx.rotate,
                        bin_type);
                if (defect_id >= 0) {
                    const Defect& defect = bin_type.defects[defect_id];
                    if (y2_fixed) {
                        return;
                    }
                    insertion.y2 = (insertion.z2 == 0)?
                        std::max(
                                defect.top() + cut_below_item_above_defect(instance) + h_j2,
                                insertion.y2 + cut_thickness + min_waste):
                        defect.top() + cut_below_item_above_defect(instance) + h_j2;
                    insertion.z2 = 1;
                    found = true;
                }
            }
        }
        if (insertion.item_type_id_1 == -1 && insertion.item_type_id_2 != -1) {
            const ItemType& item_type = instance.item_type(insertion.item_type_id_2);
            Length w_j = insertion.x3 - x3_prev(parent, insertion.df);
            bool rotate_j2 = (item_type.rect.h == w_j);
            Length h_j2 = item_type.height(rotate_j2);
            Length l = x3_prev(parent, insertion.df);
            DefectId defect_id = item_above_defect_intersects_defect(
                    instance,
                    l,
                    insertion.y2 - h_j2,
                    item_type,
                    rotate_j2,
                    bin_type);
            if (defect_id >= 0) {
                const Defect& defect = bin_type.defects[defect_id];
                if (y2_fixed) {
                    return;
                }
                insertion.y2 = (insertion.z2 == 0)?
                    std::max(
                            defect.top() + cut_below_item_above_defect(instance) + h_j2,
                            insertion.y2 + cut_thickness + min_waste):
                    defect.top() + cut_below_item_above_defect(instance) + h_j2;
                insertion.z2 = 1;
                found = true;
            }
        }
        if (!found)
            break;
    }

    // The items on top of their 3-level sub-plate (above a defect) of the
    // current 2-level sub-plate move with its top, so it can't go beyond a
    // soft top trim.
    bool items_on_top = (insertion.item_type_id_1 == -1 && insertion.item_type_id_2 != -1)
        || (insertion.df == 2 && !parent.subplate2curr_items_above_defect.empty());

    // Check top soft-trim.
    //std::cout << "- update top soft-trim  " << insertion << std::endl;
    if (insertion.y2 > h && items_on_top)
        return;
    if (insertion.y2 > h) {
        if (insertion.y2 == h_physical) {
        } else if (insertion.y2 < h_physical) {
            if (insertion.z2 == 1) {
                insertion.y2 = h_physical;
            } else if (insertion.z2 == 0) {
                if (insertion.y2 + min_waste <= h_physical) {
                    insertion.y2 = h_physical;
                } else {
                    return;
                }
            } else {  // insertion.z2 == 2
                return;
            }
        } else {
            return;
        }
    }

    // Increase height if too close from border
    //std::cout << "- update y border  " << insertion << std::endl;
    if (insertion.y2 < h_physical
            && min_waste > 0
            && insertion.y2 + cut_thickness + min_waste > h_physical) {
        if (insertion.z2 == 1) {
            if (h_physical > h && items_on_top)
                return;
            insertion.y2 = h_physical;
            insertion.z2 = 0;

            if (insertion.df == 2) {
                for (auto jrx: parent.subplate2curr_items_above_defect) {
                    const ItemType& item_type = instance.item_type(jrx.item_type_id);
                    Length l = jrx.x;
                    Length h_j2 = item_type.height(jrx.rotate);
                    DefectId defect_id = item_above_defect_intersects_defect(
                            instance,
                            l,
                            insertion.y2 - h_j2,
                            item_type,
                            jrx.rotate,
                            bin_type);
                    if (defect_id >= 0) {
                        return;
                    }
                }
            }

            if (insertion.item_type_id_1 == -1 && insertion.item_type_id_2 != -1) {
                const ItemType& item_type = instance.item_type(insertion.item_type_id_2);
                Length w_j = insertion.x3 - x3_prev(parent, insertion.df);
                bool rotate_j2 = (item_type.rect.h == w_j);
                Length h_j2 = item_type.height(rotate_j2);
                Length l = x3_prev(parent, insertion.df);
                DefectId defect_id = item_above_defect_intersects_defect(
                        instance,
                        l,
                        insertion.y2 - h_j2,
                        item_type,
                        rotate_j2,
                        bin_type);
                if (defect_id >= 0) {
                    return;
                }
            }

        } else { // insertion.z2 == 0 or insertion.z2 == 2
            return;
        }
    }

    // Check max height
    //std::cout << "- update y max  " << insertion << std::endl;
    if (insertion.y2 > insertion.y2_max) {
        return;
    }

    // Check if 3-cut is cutting through a defect when cutting through a defect
    // is not allowed and cut thickness is non-null.
    if (!instance.parameters().cut_through_defects && cut_thickness > 0) {
        DefectId defect_id = instance.rect_intersects_defect(
                insertion.x3,
                insertion.x3 + cut_thickness,
                y2_prev(parent, insertion.df),
                insertion.y2,
                bin_type);
        if (defect_id != -1)
            return;
    }

    //if (insertion.item_type_id_1 == -1 && insertion.item_type_id_2 == -1) {
    //    auto c_tmp = child(pparent, insertion);
    //    auto cs_tmp = this->children(c_tmp);
    //    for (const auto& cc: cs_tmp)
    //        children.push_back(cc);
    //} else {
    //    children.push_back(child(pparent, insertion));
    //}

    // Check dominance
    if (check_dominance(
                children,
                insertion.item_type_id_1,
                insertion.item_type_id_2,
                front(parent, insertion))) {
        return;
    }

    if (insertion.item_type_id_1 == -1 && insertion.item_type_id_2 == -1) {
        auto c_tmp = child(pparent, insertion);
        auto cs_tmp = this->children(c_tmp);
        for (const auto& cc: cs_tmp) {
            if (cc->item_type_id_1 == -1 && cc->item_type_id_2 == -1)
                throw std::logic_error(FUNC_SIGNATURE);

            // Check dominance
            if (!check_dominance(
                        children,
                        cc->item_type_id_1,
                        cc->item_type_id_2,
                        front(*cc))) {
                add_child(children, cc);
            }
        }
        return;
    }

    // Check resource capacity. 'penalize' resources never block an
    // insertion (see 'Resource::penalize'); only their non-'penalize'
    // counterparts do. Skipped entirely when the bin type has no resources
    // (see 'child_tmp'), so instances that don't use resources don't pay
    // for allocating/copying these vectors.
    if (bin_type.number_of_resources() > 0) {
        std::vector<double> resource_consumption = (insertion.df < 0)?
            std::vector<double>(bin_type.number_of_resources(), 0.0):
            parent.last_bin_resource_consumption;
        std::vector<ItemPos> item_number_of_copies = (insertion.df < 0)?
            std::vector<ItemPos>(instance.number_of_item_types(), 0):
            parent.last_bin_item_number_of_copies;
        for (ItemTypeId item_type_id: {insertion.item_type_id_1, insertion.item_type_id_2}) {
            if (item_type_id == -1)
                continue;
            const ItemType& item_type = instance.item_type(item_type_id);
            ItemPos item_copy = item_number_of_copies[item_type_id];
            for (const ItemResourceConsumption& item_resource_consumption: item_type.resources[bin_type_id]) {
                ResourceId resource_id = item_resource_consumption.resource_id;
                const Resource& resource = bin_type.resource(resource_id);
                if (resource.penalize)
                    continue;
                const std::vector<double>& schedule
                    = resource.item_consumptions[item_resource_consumption.consumption_pos].second;
                resource_consumption[resource_id] += schedule_consumption(schedule, item_copy);
                if (strictly_greater_resource(resource_consumption[resource_id], resource.capacity, resource.tolerance))
                    return;
            }
            item_number_of_copies[item_type_id]++;
        }
    }

    add_child(children, child(pparent, insertion));
}

std::vector<BranchingScheme::Insertion> BranchingScheme::insertions(
        const std::vector<std::shared_ptr<Node>>& children) const
{
    std::vector<Insertion> is;
    for (const auto& child: children) {
        Insertion insertion;
        insertion.df = child->df;
        insertion.item_type_id_1 = child->item_type_id_1;
        insertion.item_type_id_2 = child->item_type_id_2;
        insertion.x1 = child->x1_curr;
        insertion.y2 = child->y2_curr;
        insertion.x3 = child->x3_curr;
        insertion.x1_max = child->x1_max;
        insertion.y2_max = child->y2_max;
        insertion.z1 = child->z1;
        insertion.z2 = child->z2;
        is.push_back(insertion);
    }
    return is;
}

////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////// Export ////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

Solution BranchingScheme::to_solution(
        const std::shared_ptr<Node>& node,
        bool only_last_bin) const
{
    Length cut_thickness = instance_.parameters().cut_thickness;

    //std::cout << "to_solution " << *node << std::endl;
    std::vector<const BranchingScheme::Node*> descendents;
    for (const Node* current_node = node.get();
            ;
            current_node = current_node->parent.get()) {
        if (!only_last_bin) {
            if (current_node->parent == nullptr)
                break;
        } else {
            if (current_node->number_of_bins != node->number_of_bins)
                break;
        }
        descendents.push_back(current_node);
    }
    std::reverse(descendents.begin(), descendents.end());

    SolutionBuilder solution_builder(instance());
    Length subplate1_curr_x1 = -1;
    Length subplate2_curr_y2 = -1;
    BinPos number_of_bins = 0;
    for (SolutionNodeId node_pos = 0;
            node_pos < (SolutionNodeId)descendents.size();
            ++node_pos) {

        const Node* current_node = descendents[node_pos];
        //std::cout << *current_node << std::endl;
        bool has_item = (current_node->item_type_id_1 != -1 || current_node->item_type_id_2 != -1);
        Depth df_next = (node_pos < (SolutionNodeId)descendents.size() - 1)?
            descendents[node_pos + 1]->df: -1;

        // Create a new bin
        while (number_of_bins < current_node->number_of_bins) {
            CutOrientation cut_orientation = (
                    (instance().parameters().number_of_stages >= 3 && current_node->first_stage_orientation == CutOrientation::Vertical)
                    || (instance().parameters().number_of_stages == 2 && current_node->first_stage_orientation == CutOrientation::Horizontal))?
                    CutOrientation::Vertical: CutOrientation::Horizontal;
            if (!only_last_bin) {
                number_of_bins++;
            } else {
                number_of_bins = current_node->number_of_bins;
            }
            BinTypeId bin_type_id = bin_type_ids_[number_of_bins - 1];
            solution_builder.add_bin(
                    bin_type_id,
                    1,
                    cut_orientation);

            const BinType& bin_type = instance(current_node->first_stage_orientation).bin_type(bin_type_id);
            if (instance().parameters().number_of_stages >= 3) {
                if (bin_type.has_soft_left_trim()) {
                    solution_builder.add_node(1, instance(current_node->first_stage_orientation).x_start(bin_type) - cut_thickness);
                }
            } else {
                if (bin_type.has_soft_bottom_trim()) {
                    solution_builder.add_node(1, instance(current_node->first_stage_orientation).y_start(bin_type) - cut_thickness);
                }
            }
        }

        // Create a new first-level sub-plate.
        if ((df_next <= -1) && (!has_item))
            continue;
        if (current_node->df < 1) {
            if (instance().parameters().number_of_stages >= 3) {
                subplate1_curr_x1 = current_node->x1_curr;
                for (SolutionNodeId node_pos_2 = node_pos + 1;
                        node_pos_2 < (SolutionNodeId)descendents.size()
                        && descendents[node_pos_2]->df >= 1;
                        node_pos_2++) {
                    subplate1_curr_x1 = descendents[node_pos_2]->x1_curr;
                }
                solution_builder.add_node(1, subplate1_curr_x1);

                BinTypeId bin_type_id = bin_type_ids_[number_of_bins - 1];
                const BinType& bin_type = instance(current_node->first_stage_orientation).bin_type(bin_type_id);
                if (bin_type.has_soft_bottom_trim()) {
                    solution_builder.add_node(2, instance(current_node->first_stage_orientation).y_start(bin_type) - cut_thickness);
                }
            }
        }

        // Create a new second-level sub-plate.
        if ((df_next <= 0) && (!has_item))
            continue;
        if (current_node->df < 2) {
            Depth d = (instance().parameters().number_of_stages != 2)? 2: 1;
            subplate2_curr_y2 = current_node->y2_curr;
            for (SolutionNodeId node_pos_2 = node_pos + 1;
                    node_pos_2 < (SolutionNodeId)descendents.size()
                    && descendents[node_pos_2]->df >= 2;
                    node_pos_2++) {
                subplate2_curr_y2 = descendents[node_pos_2]->y2_curr;
            }
            solution_builder.add_node(d, subplate2_curr_y2);

            if (instance().parameters().number_of_stages == 2) {
                BinTypeId bin_type_id = bin_type_ids_[number_of_bins - 1];
                const BinType& bin_type = instance(current_node->first_stage_orientation).bin_type(bin_type_id);
                if (bin_type.has_soft_left_trim()) {
                    solution_builder.add_node(2, instance(current_node->first_stage_orientation).x_start(bin_type) - cut_thickness);
                }
            }
        }

        // Create a new third-level sub-plate.
        if ((df_next <= 1) && (!has_item))
            continue;
        Depth d = (instance().parameters().number_of_stages != 2)? 3: 2;
        solution_builder.add_node(d, current_node->x3_curr);

        // Create a new fourth-level sub-plate.
        if (!has_item)
            continue;
        d = (instance().parameters().number_of_stages != 2)? 4: 3;
        Length cut_position = -1;
        Length w_tmp = current_node->x3_curr - x3_prev(*current_node->parent, current_node->df);
        if (current_node->item_type_id_1 != -1) {
            cut_position = current_node->y2_prev + (
                    (w_tmp == instance().item_type(current_node->item_type_id_1).rect.w)?
                    instance().item_type(current_node->item_type_id_1).rect.h:
                    instance().item_type(current_node->item_type_id_1).rect.w);
        } else if (current_node->item_type_id_2 != -1) {
            cut_position = subplate2_curr_y2 - (
                    (w_tmp == instance().item_type(current_node->item_type_id_2).rect.w)?
                    instance().item_type(current_node->item_type_id_2).rect.h:
                    instance().item_type(current_node->item_type_id_2).rect.w)
                - instance().parameters().cut_thickness;
        }
        if (current_node->item_type_id_1 != -1
                && current_node->item_type_id_2 == -1
                && cut_position == subplate2_curr_y2) {
            solution_builder.set_last_node_item(current_node->item_type_id_1);
        } else {
            solution_builder.add_node(d, cut_position);
            if (current_node->item_type_id_1 != -1)
                solution_builder.set_last_node_item(current_node->item_type_id_1);
            if (current_node->item_type_id_2 != -1) {
                solution_builder.add_node(d, subplate2_curr_y2);
                solution_builder.set_last_node_item(current_node->item_type_id_2);
            }
        }
    }

    Solution solution = solution_builder.build();
    if (!only_last_bin) {
        if (solution.profit() != node->profit) {
            throw std::logic_error(
                    FUNC_SIGNATURE + ": wrong profit; "
                    "solution.profit(): " + std::to_string(solution.profit()) + "; "
                    "node->profit: " + std::to_string(node->profit) + ".");
        }
        if (solution.number_of_bins() != node->number_of_bins) {
            throw std::logic_error(
                    FUNC_SIGNATURE + ": wrong number of bins; "
                    "solution.number_of_bins(): " + std::to_string(solution.number_of_bins()) + "; "
                    "node->number_of_bins: " + std::to_string(node->number_of_bins) + ".");
        }
        if (instance().objective() == Objective::BinPackingCuttingCost
                && solution.cutting_cost() != node->cutting_cost) {
            throw std::logic_error(
                    FUNC_SIGNATURE + ": wrong cutting cost; "
                    "solution.cutting_cost(): " + std::to_string(solution.cutting_cost()) + "; "
                    "node->cutting_cost: " + std::to_string(node->cutting_cost) + ".");
        }
    }

    // Check feasibility.
    if (!solution.number_of_stages_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy number of stages.");
    }
    if (!solution.minimum_waste_length_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy minimum waste length.");
    }
    if (!solution.minimum_distance_1_cuts_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy minimum distance between 1-cuts.");
    }
    if (!solution.maximum_distance_1_cuts_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy maximum distance between 1-cuts.");
    }
    if (!solution.minimum_distance_2_cuts_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy minimum distance between 2-cuts.");
    }
    if (!solution.maximum_distance_2_cuts_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy maximum distance between 2-cuts.");
    }
    if (!solution.maximum_number_2_cuts_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy maximum number of 2-cuts.");
    }
    if (!solution.stacks_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy stacks.");
    }
    if (!solution.defects_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy defects.");
    }
    if (!solution.trims_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy trims.");
    }
    if (!solution.cut_through_defects_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy cut through defects.");
    }
    if (!solution.item_copies_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy item copies.");
    }

    return solution;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void BranchingScheme::json_export_setup() const
{
    // Bins.
    json_bins_init_ids_ = std::vector<Counter>(instance().number_of_bin_types(), -1);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance().number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance().bin_type(bin_type_id);
        json_bins_init_ids_[bin_type_id] = json_counter_;
        json_counter_++;
    }

    // Items.
    json_items_init_ids_ = std::vector<std::vector<Counter>>(instance().number_of_item_types());
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance().number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance().item_type(item_type_id);
        json_items_init_ids_[item_type_id] = std::vector<Counter>(2);
        json_items_init_ids_[item_type_id][0] = json_counter_;
        json_counter_++;
        json_items_init_ids_[item_type_id][1] = json_counter_;
        json_counter_++;
    }
}

nlohmann::json BranchingScheme::json_export_init() const
{
    nlohmann::json json_init;

    // Bins.
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance().number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance().bin_type(bin_type_id);

        Counter json_counter = json_bins_init_ids_[bin_type_id];
        json_init[json_counter][0] = {
            {"Shape", shape::build_rectangle(bin_type.rect.w, bin_type.rect.h).to_json()["elements"]},
            {"FillColor", ""},
        };
        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const Defect& defect = bin_type.defects[defect_id];
            shape::Point p1;
            p1.x = defect.pos.x;
            p1.y = defect.pos.y;
            shape::Point p2 = p1;
            p2.x += defect.rect.w;
            p2.y += defect.rect.h;
            json_init[json_counter][defect_id + 1] = {
                {"Shape", shape::build_rectangle(p1, p2).to_json()["elements"]},
                {"FillColor", "red"},
            };
        }
    }

    // Items.
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance().number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance().item_type(item_type_id);
        {
            Counter json_counter = json_items_init_ids_[item_type_id][0];
            json_init[json_counter][0] = {
                {"Shape", shape::build_rectangle(item_type.rect.w, item_type.rect.h).to_json()["elements"]},
                {"FillColor", "blue"},
            };
        }
        {
            Counter json_counter = json_items_init_ids_[item_type_id][1];
            json_init[json_counter][0] = {
                {"Shape", shape::build_rectangle(item_type.rect.h, item_type.rect.w).to_json()["elements"]},
                {"FillColor", "blue"},
            };
        }
    }

    for (const auto& it: json_cuts_ids_) {
        Counter json_counter = it.second;
        Length w = it.first.first;
        Length h = it.first.second;
        //std::cout << "write cut " << json_counter << " " << w << " " << h << std::endl;
        json_init[json_counter][0] = {
            {"Shape", shape::build_rectangle(w, h).to_json()["elements"]},
            {"FillColor", ""},
        };
    }

    return json_init;
}

nlohmann::json BranchingScheme::json_export(
        const std::shared_ptr<Node>& node) const
{
    if (!json_is_setup_) {
        json_export_setup();
        json_is_setup_ = true;
    }

    if (node->number_of_items == 0) {
        nlohmann::json json = {
            {"Id", node->id},
            {"ParentId", (node->parent == nullptr)? -1: node->parent->id},
        };
        return json;
    }

    Solution solution = to_solution(node, true);

    auto parent = node->parent;
    while (parent->parent != nullptr
            && parent->item_type_id_1 == -1
            && parent->item_type_id_2 == -1) {
        parent = parent->parent;
    }
    NodeId parent_id = (parent != nullptr)? parent->id: -1;
    nlohmann::json json = {
        {"Id", node->id},
        {"ParentId", parent_id},
        {"Data",
            {
                {"ItemTypeId1", node->item_type_id_1},
                {"ItemTypeId2", node->item_type_id_2},
                {"Depth", node->df},
                {"X1Curr", node->x1_curr},
                {"X1Prev", node->x1_prev},
                {"Y2Curr", node->y2_curr},
                {"Y2Prev", node->y2_prev},
                {"X3Curr", node->x3_curr},
                {"X1Max", node->x1_max},
                {"Y2Max", node->y2_max},
                {"Z1", node->z1},
                {"Z2", node->z2},
                {"NumberOfItems", node->number_of_items},
                {"NumberOfBins", node->number_of_bins},
                {"ItemArea", node->item_area},
                {"Waste", node->waste},
                {"Profit", node->profit},
            },
        },
    };

    nlohmann::json plot;
    Counter i = 0;
    // Plot bin.
    BinTypeId bin_type_id = bin_type_ids_[node->number_of_bins - 1];
    plot[i] = {
        {"Id",json_bins_init_ids_[bin_type_id]},
        {"X", 0},
        {"Y", 0},
    };
    i++;
    Counter last_item = -1;
    for (const SolutionNode& solution_node: solution.bin(0).nodes) {
        Length w = solution_node.r - solution_node.l;
        Length h = solution_node.t - solution_node.b;
        // Plot cuts.
        auto it = json_cuts_ids_.find({w, h});
        Counter id = -1;
        if (it != json_cuts_ids_.end()) {
            id = it->second;
        } else {
            id = json_counter_;
            json_counter_++;
            json_cuts_ids_[{w, h}] = id;
            //std::cout << "add cut " << w << " " << h << std::endl;
        }
        plot[i] = {
            {"Id", id},
            {"X", solution_node.l},
            {"Y", solution_node.b},
        };
        i++;
        // Plot item.
        if (solution_node.f != -1
                && solution_node.item_type_id >= 0) {
            const ItemType& item_type = instance().item_type(solution_node.item_type_id);
            bool rotate = (item_type.rect.w != w);
            last_item = i;
            plot[i] = {
                {"Id", json_items_init_ids_[solution_node.item_type_id][rotate]},
                {"X", solution_node.l},
                {"Y", solution_node.b},
            };
            i++;
        }
    }
    if (last_item != -1)
        plot[last_item]["FillColor"] = "green";
    json["Plot"] = plot;
    return json;
}

bool BranchingScheme::Insertion::operator==(const Insertion& insertion) const
{
    return ((item_type_id_1 == insertion.item_type_id_1)
            && (item_type_id_2 == insertion.item_type_id_2)
            && (df == insertion.df)
            && (x1 == insertion.x1)
            && (y2 == insertion.y2)
            && (x3 == insertion.x3)
            && (x1_max == insertion.x1_max)
            && (y2_max == insertion.y2_max)
            && (z1 == insertion.z1)
            && (z2 == insertion.z2)
            );
}

std::ostream& packingsolver::rectangleguillotine::operator<<(
        std::ostream& os,
        const BranchingScheme::Insertion& insertion)
{
    //os << "{" << insertion.item_type_id_1
    //    << ", " << insertion.item_type_id_2
    //    << ", " << insertion.df
    //    << ", " << insertion.x1
    //    << ", " << insertion.y2
    //    << ", " << insertion.x3
    //    << ", " << insertion.x1_max
    //    << ", " << insertion.y2_max
    //    << ", " << insertion.z1
    //    << ", " << insertion.z2
    //    << "}";
    os << "item_type_id_1 " << insertion.item_type_id_1
        << " item_type_id_2 " << insertion.item_type_id_2
        << " df " << insertion.df
        << " x1 " << insertion.x1
        << " y2 " << insertion.y2
        << " x3 " << insertion.x3
        << " x1_max " << insertion.x1_max
        << " y2_max " << insertion.y2_max
        << " z1 " << insertion.z1
        << " z2 " << insertion.z2
        ;
    return os;
}

std::ostream& packingsolver::rectangleguillotine::operator<<(
        std::ostream& os,
        const std::vector<BranchingScheme::Insertion>& insertions)
{
    std::copy(insertions.begin(), insertions.end(), std::ostream_iterator<BranchingScheme::Insertion>(os, "\n"));
    return os;
}

bool BranchingScheme::Front::operator==(const Front& front) const
{
    return ((i == front.i)
            && (o == front.o)
            && (x1_prev == front.x1_prev)
            && (x3_curr == front.x3_curr)
            && (x1_curr == front.x1_curr)
            && (y2_prev == front.y2_prev)
            && (y2_curr == front.y2_curr)
            );
}

std::ostream& packingsolver::rectangleguillotine::operator<<(
        std::ostream& os,
        const BranchingScheme::Front& front)
{
    os << "i " << front.i
        << " o " << front.o
        << " x1_prev " << front.x1_prev
        << " x3_curr " << front.x3_curr
        << " x1_curr " << front.x1_curr
        << " y2_prev " << front.y2_prev
        << " y2_curr " << front.y2_curr
        ;
    return os;
}

std::ostream& packingsolver::rectangleguillotine::operator<<(
        std::ostream& os,
        const BranchingScheme::Node& node)
{
    os << "id " << node.id
        << " parent " << ((node.parent != nullptr)? node.parent->id: -1)
        << " number_of_items " << node.number_of_items
        << " number_of_bins " << node.number_of_bins
        << " item_type_id_1 " << node.item_type_id_1
        << " item_type_id_2 " << node.item_type_id_2
        << std::endl;
    os << "item_area " << node.item_area
        << " current_area " << node.current_area
        << std::endl;
    os << "waste " << node.waste
        << " profit " << node.profit
        << std::endl;
    os << "x1_curr " << node.x1_curr
        << " x1_prev " << node.x1_prev
        << " y2_curr " << node.y2_curr
        << " y2_prev " << node.y2_prev
        << " x3_curr " << node.x3_curr
        << std::endl;

    os << "pos_stack" << std::flush;
    for (ItemPos j_pos: node.pos_stack)
        os << " " << j_pos;
    //os << std::endl;

    return os;
}

////////////////////////////////////////////////////////////////////////////////
///////////////////////////////// tree_search //////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

const packingsolver::rectangleguillotine::TreeSearchOutput packingsolver::rectangleguillotine::tree_search(
        const Instance& instance,
        const TreeSearchParameters& parameters)
{
    TreeSearchOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    std::vector<GuideId> guides = parameters.guides;
    if (guides.empty()) {
        if (instance.objective() == Objective::Knapsack) {
            guides = {4, 5};
        } else if (instance.objective() == Objective::BinPackingCuttingCost) {
            guides = {9, 10};
        } else {
            guides = {0, 1};
        }
    }

    std::vector<CutOrientation> first_stage_orientations = {instance.parameters().first_stage_orientation};
    if (instance.number_of_bin_types() == 1
            && instance.parameters().first_stage_orientation == CutOrientation::Any) {
        first_stage_orientations = {CutOrientation::Vertical, CutOrientation::Horizontal};
    }

    std::vector<double> growth_factors = {1.5};
    if (guides.size() * first_stage_orientations.size() * 2 <= 4)
        growth_factors = {1.33, 1.5};
    if (!parameters.growth_factors.empty())
        growth_factors = parameters.growth_factors;
    if (parameters.optimization_mode != OptimizationMode::Anytime
            && parameters.optimization_mode != OptimizationMode::Exact)
        growth_factors = {1.5};

    std::vector<BranchingScheme> branching_schemes;
    std::vector<treesearchsolver::IterativeBeamSearch2Parameters<BranchingScheme>> ibs_parameters_list;
    // In 'NotAnytimeDeterministic' mode, each scheme reports to its own
    // algorithm formatter, writing into its own output, instead of the shared
    // 'algorithm_formatter', so that the scheme can stop as soon as its own
    // solution is proven optimal while the order in which solutions reach
    // the shared one stays deterministic (they are replayed at the end).
    // These local formatters share silenced parameters (no messages, no JSON
    // output, no new solution callback). A 'unique_ptr' is used since an
    // 'AlgorithmFormatter' is neither copyable nor movable.
    bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
    packingsolver::Parameters<Instance, Solution, Output> local_parameters;
    local_parameters.verbosity_level = 0;
    local_parameters.timer = parameters.timer;
    std::vector<std::unique_ptr<Output>> local_outputs;
    std::vector<std::unique_ptr<AlgorithmFormatter>> local_algorithm_formatters;
    for (double growth_factor: growth_factors) {
        for (GuideId guide_id: guides) {
            for (CutOrientation first_stage_orientation: first_stage_orientations) {
                BranchingScheme::Parameters branching_scheme_parameters;
                branching_scheme_parameters.guide_id = guide_id;
                branching_scheme_parameters.first_stage_orientation = first_stage_orientation;
                branching_schemes.push_back(BranchingScheme(instance, branching_scheme_parameters));
                treesearchsolver::IterativeBeamSearch2Parameters<BranchingScheme> ibs_parameters;
                ibs_parameters.verbosity_level = 0;
                ibs_parameters.timer = parameters.timer;
                ibs_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
                ibs_parameters.growth_factor = growth_factor;
                if (parameters.optimization_mode != OptimizationMode::Anytime
                        && parameters.optimization_mode != OptimizationMode::Exact) {
                    ibs_parameters.minimum_size_of_the_queue = 1;
                    ibs_parameters.growth_factor = parameters.not_anytime_tree_search_queue_size;
                    ibs_parameters.maximum_size_of_the_queue = parameters.not_anytime_tree_search_queue_size + 1;
                }
                if (!parameters.json_search_tree_path.empty()) {
                    ibs_parameters.json_search_tree_path = parameters.json_search_tree_path
                        + "_guide_" + std::to_string(branching_scheme_parameters.guide_id)
                        + "_d_" + std::to_string((int)branching_scheme_parameters.first_stage_orientation);
                }
                if (deterministic) {
                    local_outputs.push_back(std::make_unique<Output>(instance));
                    local_algorithm_formatters.push_back(std::make_unique<AlgorithmFormatter>(
                                instance,
                                local_parameters,
                                *local_outputs.back()));
                    ibs_parameters.timer.add_end_boolean(
                            &local_algorithm_formatters.back()->end_boolean());
                }
                ibs_parameters_list.push_back(ibs_parameters);
            }
        }
    }

    std::vector<std::function<void()>> tasks;
    std::forward_list<std::exception_ptr> exception_ptr_list;
    for (Counter scheme_idx = 0; scheme_idx < (Counter)branching_schemes.size(); ++scheme_idx) {
        AlgorithmFormatter* scheme_algorithm_formatter = (deterministic)?
            local_algorithm_formatters[(size_t)scheme_idx].get():
            &algorithm_formatter;
        ibs_parameters_list[scheme_idx].new_solution_callback
            = [scheme_algorithm_formatter, &branching_schemes, scheme_idx](
                    const treesearchsolver::Output<BranchingScheme>& tss_output)
            {
                const treesearchsolver::IterativeBeamSearch2Output<BranchingScheme>& tssibs_output
                    = static_cast<const treesearchsolver::IterativeBeamSearch2Output<BranchingScheme>&>(tss_output);
                Solution solution = branching_schemes[scheme_idx].to_solution(
                        tssibs_output.solution_pool.best());
                std::stringstream ss;
                ss << "g " << branching_schemes[scheme_idx].parameters().guide_id
                    << " d " << branching_schemes[scheme_idx].parameters().first_stage_orientation
                    << " q " << tssibs_output.maximum_size_of_the_queue;
                scheme_algorithm_formatter->update_solution(solution, ss.str());

                if (tssibs_output.optimal) {
                    // The tree search is only guaranteed exhaustive (and
                    // 'tssibs_output.optimal' a genuine proof of
                    // optimality/infeasibility) when the first stage
                    // orientation is fixed (not 'Any') and there is no
                    // minimum/maximum distance between cuts, between
                    // 1-cuts or between 2-cuts, and no maximum number of
                    // 1-cuts or 2-cuts.
                    const auto& params = solution.instance().parameters();
                    bool exhaustive
                        = params.first_stage_orientation != CutOrientation::Any
                        && params.minimum_waste_length == 0
                        && params.minimum_distance_1_cuts == 0
                        && params.maximum_distance_1_cuts == -1
                        && params.maximum_number_1_cuts == -1
                        && params.minimum_distance_2_cuts == 0
                        && params.maximum_distance_2_cuts == -1
                        && params.maximum_number_2_cuts == -1;
                    if (exhaustive) {
                        Output bounds_output(solution.instance());
                        // 'Solution::operator<' always ranks a feasible
                        // solution above an infeasible one, regardless of
                        // objective (see its own 'if (!solution.feasible_)
                        // ...' check, ahead of any objective-specific
                        // comparison), so 'solution_pool.best()' can only be
                        // infeasible here if no feasible solution was found
                        // anywhere in this now-exhaustive search: a genuine
                        // infeasibility proof, independent of objective.
                        if (!solution.feasible()) {
                            // For every non-Knapsack objective (Feasibility
                            // included), 'copies_min' defaults to 'copies',
                            // so this already subsumes "not everything got
                            // packed" - no separate 'full()' check needed.
                            bounds_output.is_proven_infeasible = true;
                        } else if (solution.instance().objective() == packingsolver::Objective::BinPacking) {
                            bounds_output.bin_packing_bound
                                = solution.number_of_bins();
                        } else if (solution.instance().objective() == packingsolver::Objective::Knapsack) {
                            bounds_output.knapsack_bound
                                = solution.profit();
                        }
                        scheme_algorithm_formatter->update_bounds(bounds_output, ss.str());
                    }
                }
            };
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr = exception_ptr_list.front();
        BranchingScheme& branching_scheme = branching_schemes[scheme_idx];
        treesearchsolver::IterativeBeamSearch2Parameters<BranchingScheme> ibs_parameters = ibs_parameters_list[scheme_idx];
        tasks.push_back([&exception_ptr, &branching_scheme, ibs_parameters]() {
            wrapper<decltype(&treesearchsolver::iterative_beam_search_2<BranchingScheme>), treesearchsolver::iterative_beam_search_2<BranchingScheme>>(
                    exception_ptr,
                    branching_scheme,
                    ibs_parameters);
        });
    }
    run(tasks, parameters.optimization_mode != OptimizationMode::NotAnytimeSequential);
    for (const std::exception_ptr& exception_ptr: exception_ptr_list)
        if (exception_ptr)
            std::rethrow_exception(exception_ptr);
    if (deterministic) {
        for (const auto& local_output: local_outputs) {
            algorithm_formatter.update_solution(
                    local_output->solution_pool.best(),
                    local_output->solution_pool.best_label());
            algorithm_formatter.update_bounds(*local_output);
        }
    }

    algorithm_formatter.end();
    return output;
}
