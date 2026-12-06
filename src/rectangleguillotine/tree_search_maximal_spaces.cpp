#include "rectangleguillotine/tree_search_maximal_spaces.hpp"

#include "rectangleguillotine/sequential_feasibility.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"
#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/algorithms/resource.hpp"
#include "algorithms/thread_pool.hpp"
#include "treesearchsolver/iterative_beam_search.hpp"

#include <algorithm>
#include <thread>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

////////////////////////////////////////////////////////////////////////////////
//////////////////////// BranchingSchemeMaximalSpaces //////////////////////////
////////////////////////////////////////////////////////////////////////////////

BranchingSchemeMaximalSpaces::BranchingSchemeMaximalSpaces(
        const Instance& instance,
        const std::vector<std::vector<Block>>& blocks,
        const Parameters& parameters):
    instance_(instance),
    blocks_(blocks),
    parameters_(parameters)
{
    item_copies_hash_keys_ = ItemCopiesHashKeys(instance_.number_of_item_types());
    cut_thickness_ = instance_.parameters().cut_thickness;
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const BinType& bin_type = instance_.bin_type(bin_type_id);
    x_start_ = instance_.x_start(bin_type);
    y_start_ = instance_.y_start(bin_type);
    bin_rect_ = {
        bin_type.rect.w - bin_type.right_trim - x_start_,
        bin_type.rect.h - bin_type.top_trim - y_start_};

    // Resources.
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        if (!bin_type.resource(resource_id).penalize)
            has_hard_resources_ = true;
    }
    copy_dependent_resource_consumptions_
        = copy_dependent_resource_consumptions(instance_)[bin_type_id];

    // Upper bounds of the guides of the blocks. The resource penalties only
    // decrease the profit of a block if they are non-negative, the loss
    // factor is at most 1, and the guide increases with the profit and with
    // the loss factor if the exponents are positive. Thus, the guide of a
    // block is at most the guide computed with the profit of its items and
    // a loss factor of 1. A small margin covers the rounding errors of
    // 'std::pow'.
    bool non_negative_penalties = true;
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type.resource(resource_id);
        if (resource.penalize && resource.penalty < 0)
            non_negative_penalties = false;
    }
    if (parameters_.use_loss_factor
            && parameters_.profit_density_exponent > 0
            && parameters_.loss_factor_exponent > 0
            && non_negative_penalties) {
        guide_upper_bounds_.resize(blocks_[bin_type_id].size());
        for (ItemPos block_id = 0;
                block_id < (ItemPos)blocks_[bin_type_id].size();
                ++block_id) {
            const Block& block = blocks_[bin_type_id][block_id];
            double value = block.item_profit;
            if (value <= 0) {
                guide_upper_bounds_[block_id] = 0.0;
                continue;
            }
            value = block.item_area * std::pow(
                    value / block.item_area,
                    parameters_.profit_density_exponent);
            guide_upper_bounds_[block_id] = (1 + 1e-9) * value * std::pow(
                    (double)block.number_of_items,
                    -parameters_.number_of_items_exponent);
        }
    }

    // Blocks of each item type.
    item_type_blocks_.resize(instance_.number_of_item_types());
    for (ItemPos block_id = 0;
            block_id < (ItemPos)blocks_[bin_type_id].size();
            ++block_id) {
        const Block& block = blocks_[bin_type_id][block_id];
        for (const std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies)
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
    invalid_blocks_.assign(blocks_[bin_type_id].size(), 0);

    // Reachable lengths. A row of items separated by cuts is as wide as the
    // sum of the widths of its items plus a cut thickness per item, minus
    // one cut thickness.
    for (int dimension = 0; dimension < 2; ++dimension) {
        Length bin_length = (dimension == 0)? bin_rect_.w: bin_rect_.h;
        Length maximum_length = bin_length + cut_thickness_;
        std::vector<uint8_t> reachable(maximum_length + 1, false);
        reachable[0] = true;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            int number_of_rotations = item_type.oriented? 1: 2;
            for (int rotation = 0; rotation < number_of_rotations; ++rotation) {
                bool rotate = (rotation == 1);
                Length item_length = cut_thickness_ + ((dimension == 0)?
                        item_type.width(rotate):
                        item_type.height(rotate));
                if (item_length > maximum_length)
                    continue;
                ItemPos number_of_copies = (std::min)(
                        item_type.copies,
                        (ItemPos)(maximum_length / item_length));
                for (ItemPos copy = 0; copy < number_of_copies; ++copy) {
                    bool changed = false;
                    for (Length length = maximum_length;
                            length >= item_length;
                            --length) {
                        if (!reachable[length] && reachable[length - item_length]) {
                            reachable[length] = true;
                            changed = true;
                        }
                    }
                    if (!changed)
                        break;
                }
            }
        }
        std::vector<Length>& max_reachable_lengths = (dimension == 0)?
            max_reachable_widths_:
            max_reachable_heights_;
        max_reachable_lengths.resize(bin_length + 1, 0);
        Length max_reachable_length = 0;
        for (Length length = 1; length <= bin_length; ++length) {
            if (reachable[length + cut_thickness_])
                max_reachable_length = length;
            max_reachable_lengths[length] = max_reachable_length;
        }
    }

    // Item types by decreasing efficiency, for the upper bound.
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        if (instance_.item_type(item_type_id).profit > 0)
            item_type_ids_by_efficiency_.push_back(item_type_id);
    }
    std::sort(
            item_type_ids_by_efficiency_.begin(),
            item_type_ids_by_efficiency_.end(),
            [this](
                ItemTypeId item_type_id_1,
                ItemTypeId item_type_id_2)
            {
                const ItemType& item_type_1 = instance_.item_type(item_type_id_1);
                const ItemType& item_type_2 = instance_.item_type(item_type_id_2);
                return item_type_1.profit / item_type_1.area()
                    > item_type_2.profit / item_type_2.area();
            });

    knapsack_cutoff_ = instance_.knapsack_cutoff();
}

const std::vector<double>& BranchingSchemeMaximalSpaces::insertion_resource_consumption(
        const Node& node,
        const Block& block) const
{
    return shifted_resource_consumption(
            instance_,
            instance_.bin_type_id(0),
            copy_dependent_resource_consumptions_,
            node.item_number_of_copies,
            block.item_copies,
            block.resource_consumption,
            insertion_resource_consumption_);
}

bool BranchingSchemeMaximalSpaces::block_resource_feasible(
        const Node& node,
        const Block& block) const
{
    if (!has_hard_resources_)
        return true;
    return resource_feasible(
            instance_,
            instance_.bin_type_id(0),
            node.resource_consumption,
            insertion_resource_consumption(node, block));
}

Profit BranchingSchemeMaximalSpaces::insertion_profit(
        const Node& node,
        const Block& block) const
{
    if (node.resource_consumption.empty())
        return block.item_profit;
    return block.item_profit - resource_penalty(
            instance_,
            instance_.bin_type_id(0),
            node.resource_consumption,
            insertion_resource_consumption(node, block),
            block.resource_ids);
}

Profit BranchingSchemeMaximalSpaces::upper_bound(const Node& node) const
{
    // The resource penalties only decrease the profits of the insertions:
    // they are ignored.
    Area capacity = 0;
    for (const EmptySpace& space: node.empty_spaces)
        capacity += usable_area(space.width, space.height);
    Profit bound = node.profit;
    for (ItemTypeId item_type_id: item_type_ids_by_efficiency_) {
        if (capacity <= 0)
            break;
        const ItemType& item_type = instance_.item_type(item_type_id);
        ItemPos remaining_copies = item_type.copies
            - node.item_number_of_copies[item_type_id];
        if (remaining_copies <= 0)
            continue;
        bool fits = false;
        for (const EmptySpace& space: node.empty_spaces) {
            int number_of_rotations = item_type.oriented? 1: 2;
            for (int rotation = 0; rotation < number_of_rotations; ++rotation) {
                bool rotate = (rotation == 1);
                if (item_type.width(rotate) <= space.width
                        && item_type.height(rotate) <= space.height) {
                    fits = true;
                    break;
                }
            }
            if (fits)
                break;
        }
        if (!fits)
            continue;
        Area area = (std::min)(
                capacity,
                (Area)remaining_copies * item_type.area());
        bound += item_type.profit / item_type.area() * area;
        capacity -= area;
    }
    return bound;
}

Area BranchingSchemeMaximalSpaces::usable_area(
        Length width,
        Length height) const
{
    if (width <= 0 || height <= 0)
        return 0;
    width = (std::min)(width, bin_rect_.w);
    height = (std::min)(height, bin_rect_.h);
    return (Area)max_reachable_widths_[width] * max_reachable_heights_[height];
}

double BranchingSchemeMaximalSpaces::insertion_loss_factor(
        const EmptySpace& space,
        const Block& block,
        bool vertical_first) const
{
    Length right_width = space.width - block.rect.w - cut_thickness_;
    Length above_height = space.height - block.rect.h - cut_thickness_;
    Area area = block.item_area;
    if (vertical_first) {
        area += usable_area(right_width, space.height);
        area += usable_area(block.rect.w, above_height);
    } else {
        area += usable_area(space.width, above_height);
        area += usable_area(right_width, block.rect.h);
    }
    return (double)area / space.area();
}

double BranchingSchemeMaximalSpaces::insertion_guide(
        const Node& node,
        const EmptySpace& space,
        const Block& block,
        bool vertical_first) const
{
    double profit = insertion_profit(node, block);
    if (!parameters_.use_loss_factor) {
        // The insertions of a node are all in the same space: dividing by
        // the area of the space would order them by profit, so that the
        // large blocks come first, whatever the waste they leave.
        if (profit <= 0)
            return profit / block.rect.area();
        return (double)block.item_area / block.rect.area() * std::pow(
                profit / block.item_area,
                parameters_.profit_density_exponent);
    }

    // Fitness of Guesser et al. (2026), without the contact factor. The loss
    // factor counts the waste of the block and the waste that it leaves in
    // the two URSs of the insertion.
    double value = profit;
    if (value > 0) {
        value = block.item_area * std::pow(
                value / block.item_area,
                parameters_.profit_density_exponent);
    }
    return value
        * std::pow(
                insertion_loss_factor(space, block, vertical_first),
                parameters_.loss_factor_exponent)
        * std::pow(
                (double)block.number_of_items,
                -parameters_.number_of_items_exponent);
}

bool BranchingSchemeMaximalSpaces::cut_is_vertical(
        Depth depth,
        CutOrientation cut_orientation) const
{
    bool even_depth = (depth % 2 == 0);
    if (cut_orientation == CutOrientation::Vertical)
        return even_depth;
    else  // Horizontal
        return !even_depth;
}

bool BranchingSchemeMaximalSpaces::first_cut_can_be_flipped(Depth depth) const
{
    // The deepest nodes of the insertion, the block area and the URS next to
    // it, are 2 depths below the wrapper.
    return depth + 3 <= instance_.parameters().number_of_stages;
}

ItemPos BranchingSchemeMaximalSpaces::find_best_space(const Node& node) const
{
    ItemPos best_idx = -1;
    Area best_area = std::numeric_limits<Area>::max();
    Length best_dist = std::numeric_limits<Length>::max();
    for (ItemPos idx = 0; idx < (ItemPos)node.empty_spaces.size(); ++idx) {
        const EmptySpace& space = node.empty_spaces[idx];
        Area area = space.area();
        Length dist = space.bl_corner.x + space.bl_corner.y;
        bool is_better = (area < best_area)
            || (area == best_area && dist < best_dist);
        if (is_better) {
            best_idx = idx;
            best_area = area;
            best_dist = dist;
        }
    }
    return best_idx;
}

const std::shared_ptr<BranchingSchemeMaximalSpaces::Node>
BranchingSchemeMaximalSpaces::root() const
{
    auto node = std::make_shared<Node>();
    node->id = node_id_++;
    node->item_number_of_copies.assign(instance_.number_of_item_types(), 0);

    EmptySpace root_space;
    root_space.bl_corner = {x_start_, y_start_};
    root_space.width = bin_rect_.w;
    root_space.height = bin_rect_.h;
    root_space.depth = 0;
    root_space.cut_orientation = parameters_.first_cut_orientation;
    node->empty_spaces.push_back(root_space);

    BinTypeId bin_type_id = instance_.bin_type_id(0);
    node->resource_consumption.assign(instance_.bin_type(bin_type_id).number_of_resources(), 0.0);
    // The blocks which exceed the capacity of a resource which is not
    // penalized are not generated.
    node->valid_block_ids.resize(blocks_[bin_type_id].size());
    std::iota(node->valid_block_ids.begin(), node->valid_block_ids.end(), (ItemPos)0);

    return node;
}

const std::vector<BranchingSchemeMaximalSpaces::Insertion>&
BranchingSchemeMaximalSpaces::insertions(
        const std::shared_ptr<Node>& parent) const
{
    if (!parent->cached_insertions.empty() || parent->next_child_pos > 0)
        return parent->cached_insertions;

    insertions_.clear();

    if (parent->empty_spaces.empty())
        return insertions_;

    ItemPos space_idx = find_best_space(*parent);
    const EmptySpace& space = parent->empty_spaces[space_idx];

    // Each block is inserted with both orientations of the first cut in the
    // URS. At the root, they are given by the cut orientation of the bin.
    // Otherwise, the cut orientation of the bin is fixed, and the first cut
    // has either the orientation of the depth of the URS, or the opposite
    // one.
    bool generate_both = (space.cut_orientation == CutOrientation::Any);
    bool generate_flipped = !generate_both
        && first_cut_can_be_flipped(space.depth);

    BinTypeId bin_type_id = instance_.bin_type_id(0);
    // Each insertion gives a solution: the parent with the block. The best
    // one is reported (see 'report_solution').
    Profit best_insertion_profit = -std::numeric_limits<Profit>::infinity();
    ItemPos best_insertion_pos = -1;
    for (ItemPos block_id: parent->valid_block_ids) {
        const Block& block = blocks_[bin_type_id][block_id];
        if (block.rect.w > space.width || block.rect.h > space.height)
            continue;
        Profit profit = parent->profit + insertion_profit(*parent, block);
        if (profit > best_insertion_profit) {
            best_insertion_profit = profit;
            best_insertion_pos = (ItemPos)insertions_.size();
        }
        {
            Insertion ins;
            ins.block_id = block_id;
            ins.space_id = space_idx;
            ins.cut_orientation = generate_both?
                CutOrientation::Vertical:
                space.cut_orientation;
            ins.guide = insertion_guide(
                    *parent,
                    space,
                    block,
                    cut_is_vertical(space.depth, ins.cut_orientation));
            insertions_.push_back(ins);
        }
        if (generate_both) {
            Insertion ins;
            ins.block_id = block_id;
            ins.space_id = space_idx;
            ins.cut_orientation = CutOrientation::Horizontal;
            ins.guide = insertion_guide(
                    *parent,
                    space,
                    block,
                    cut_is_vertical(space.depth, ins.cut_orientation));
            insertions_.push_back(ins);
        }
        if (generate_flipped) {
            Insertion ins;
            ins.block_id = block_id;
            ins.space_id = space_idx;
            ins.cut_orientation = space.cut_orientation;
            ins.flip_first_cut = true;
            ins.guide = insertion_guide(
                    *parent,
                    space,
                    block,
                    cut_is_vertical(space.depth + 1, ins.cut_orientation));
            insertions_.push_back(ins);
        }
    }

    if (best_insertion_pos != -1 && best_insertion_profit > best_profit_) {
        Node node = *parent;
        node.cached_insertions.clear();
        node.next_child_pos = 0;
        apply_insertion(node, insertions_[best_insertion_pos]);
        report_solution(node, "insertion");
    }

    std::sort(
            insertions_.begin(),
            insertions_.end(),
            [this, &space](const Insertion& ins_1, const Insertion& ins_2) {
                if (ins_1.guide != ins_2.guide)
                    return ins_1.guide > ins_2.guide;
                // Vertical first cut first.
                bool vertical_first_1 = (cut_is_vertical(space.depth, ins_1.cut_orientation) != ins_1.flip_first_cut);
                bool vertical_first_2 = (cut_is_vertical(space.depth, ins_2.cut_orientation) != ins_2.flip_first_cut);
                return vertical_first_1 && !vertical_first_2;
            });

    parent->cached_insertions = insertions_;
    return parent->cached_insertions;
}

BranchingSchemeMaximalSpaces::Insertion
BranchingSchemeMaximalSpaces::best_insertion(Node& node) const
{
    if (node.empty_spaces.empty())
        return {};

    ItemPos space_idx = find_best_space(node);
    const EmptySpace& space = node.empty_spaces[space_idx];

    // When the space is Any, the greedy always picks Vertical.
    CutOrientation co = (space.cut_orientation == CutOrientation::Any)?
        CutOrientation::Vertical:
        space.cut_orientation;

    BinTypeId bin_type_id = instance_.bin_type_id(0);
    Insertion best;
    best.block_id = -1;
    double best_guide = -1.0;

    for (ItemPos block_id: node.valid_block_ids) {
        const Block& block = blocks_[bin_type_id][block_id];
        if (block.rect.w > space.width || block.rect.h > space.height)
            continue;
        if (!guide_upper_bounds_.empty()
                && guide_upper_bounds_[block_id] <= best_guide) {
            continue;
        }
        double guide = insertion_guide(node, space, block, cut_is_vertical(space.depth, co));
        if (guide > best_guide) {
            best_guide = guide;
            best.block_id = block_id;
            best.space_id = space_idx;
            best.cut_orientation = co;
            best.guide = guide;
        }
    }
    return best;
}

void BranchingSchemeMaximalSpaces::apply_insertion(
        Node& node,
        const Insertion& insertion) const
{
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const EmptySpace space = node.empty_spaces[insertion.space_id];
    const Block& block = blocks_[bin_type_id][insertion.block_id];
    Length w_b = block.rect.w;
    Length h_b = block.rect.h;
    Coord bl = space.bl_corner;
    Depth d = space.depth;
    CutOrientation co = insertion.cut_orientation;
    // A flipped first cut is made in a node covering the URS, one depth
    // deeper.
    if (insertion.flip_first_cut)
        d++;

    // Record placement.
    Node::PlacedBlock pb;
    pb.block_id = insertion.block_id;
    pb.bl_corner = bl;
    pb.cut_orientation = co;
    pb.flip_first_cut = insertion.flip_first_cut;
    node.placed_blocks.push_back(pb);

    // Update the profit before the resource consumptions: the penalties
    // depend on the previous consumptions. Both depend on the copies already
    // in the node: update them before the item counts.
    node.profit += insertion_profit(node, block);
    const std::vector<double>& block_resource_consumption
        = insertion_resource_consumption(node, block);
    for (ResourceId resource_id = 0;
            resource_id < (ResourceId)node.resource_consumption.size();
            ++resource_id) {
        node.resource_consumption[resource_id] += block_resource_consumption[resource_id];
    }

    // Update item counts.
    for (const std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies) {
        node.item_number_of_copies[item_copy.first] += item_copy.second;
        node.item_number_of_copies_hash += item_copies_hash_keys_.increment(
                item_copy.first,
                item_copy.second);
    }
    node.item_area += block.item_area;
    node.number_of_items += block.number_of_items;
    node.number_of_blocks++;
    node.id = node_id_++;

    // Remove selected space.
    node.empty_spaces.erase(node.empty_spaces.begin() + insertion.space_id);

    // Generate the two new URSs based on the forced cut direction.
    bool vertical_first = cut_is_vertical(d, co);

    if (vertical_first) {
        // Right URS: full height, to the right of the block.
        if (space.xe() > bl.x + w_b + cut_thickness_) {
            EmptySpace right_space;
            right_space.bl_corner = {bl.x + w_b + cut_thickness_, bl.y};
            right_space.width = space.xe() - bl.x - w_b - cut_thickness_;
            right_space.height = space.height;
            right_space.depth = d + 1;
            right_space.cut_orientation = co;
            node.empty_spaces.push_back(right_space);
        }
        // Above URS: same width as block, above the block.
        if (space.ye() > bl.y + h_b + cut_thickness_) {
            EmptySpace above_space;
            above_space.bl_corner = {bl.x, bl.y + h_b + cut_thickness_};
            above_space.width = w_b;
            above_space.height = space.ye() - bl.y - h_b - cut_thickness_;
            above_space.depth = d + 2;
            above_space.cut_orientation = co;
            node.empty_spaces.push_back(above_space);
        }
    } else {
        // Above URS: full width, above the block.
        if (space.ye() > bl.y + h_b + cut_thickness_) {
            EmptySpace above_space;
            above_space.bl_corner = {bl.x, bl.y + h_b + cut_thickness_};
            above_space.width = space.width;
            above_space.height = space.ye() - bl.y - h_b - cut_thickness_;
            above_space.depth = d + 1;
            above_space.cut_orientation = co;
            node.empty_spaces.push_back(above_space);
        }
        // Right URS: same height as block, to the right of the block.
        if (space.xe() > bl.x + w_b + cut_thickness_) {
            EmptySpace right_space;
            right_space.bl_corner = {bl.x + w_b + cut_thickness_, bl.y};
            right_space.width = space.xe() - bl.x - w_b - cut_thickness_;
            right_space.height = h_b;
            right_space.depth = d + 2;
            right_space.cut_orientation = co;
            node.empty_spaces.push_back(right_space);
        }
    }

    // Update valid block ids based on new item copy counts.
    if (has_hard_resources_) {
        std::vector<ItemPos> new_valid;
        new_valid.reserve(node.valid_block_ids.size());
        for (ItemPos block_id: node.valid_block_ids) {
            const Block& candidate = blocks_[bin_type_id][block_id];
            bool valid = true;
            for (const std::pair<ItemTypeId, ItemPos>& item_copy: candidate.item_copies) {
                if (node.item_number_of_copies[item_copy.first] + item_copy.second
                        > instance_.item_type(item_copy.first).copies) {
                    valid = false;
                    break;
                }
            }
            // The consumptions only increase: a block which exceeds the
            // capacity of a resource which is not penalized can't be placed
            // anymore.
            if (valid && !block_resource_feasible(node, candidate))
                valid = false;
            if (valid)
                new_valid.push_back(block_id);
        }
        node.valid_block_ids = std::move(new_valid);
    } else {
        // Only the numbers of copies of the item types of the inserted block
        // have changed: the blocks which become invalid are the ones with
        // more copies of one of them than its remaining copies, a prefix of
        // its blocks (see 'item_type_blocks_'). They are marked, then
        // removed from the valid blocks, in the same order.
        bool has_invalid_blocks = false;
        for (const std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies) {
            ItemPos remaining_copies = instance_.item_type(item_copy.first).copies
                - node.item_number_of_copies[item_copy.first];
            for (const std::pair<ItemPos, ItemPos>& item_type_block: item_type_blocks_[item_copy.first]) {
                if (item_type_block.first <= remaining_copies)
                    break;
                invalid_blocks_[item_type_block.second] = 1;
                has_invalid_blocks = true;
            }
        }
        if (has_invalid_blocks) {
            node.valid_block_ids.erase(
                    std::remove_if(
                        node.valid_block_ids.begin(),
                        node.valid_block_ids.end(),
                        [this](ItemPos block_id)
                        {
                            return invalid_blocks_[block_id] == 1;
                        }),
                    node.valid_block_ids.end());
            for (const std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies) {
                ItemPos remaining_copies = instance_.item_type(item_copy.first).copies
                    - node.item_number_of_copies[item_copy.first];
                for (const std::pair<ItemPos, ItemPos>& item_type_block: item_type_blocks_[item_copy.first]) {
                    if (item_type_block.first <= remaining_copies)
                        break;
                    invalid_blocks_[item_type_block.second] = 0;
                }
            }
        }
    }

    // Remove empty spaces in which no valid block fits.
    ItemPos space_idx = 0;
    while (space_idx < (ItemPos)node.empty_spaces.size()) {
        bool has_fitting_block = false;
        for (ItemPos block_id: node.valid_block_ids) {
            const Block& candidate = blocks_[bin_type_id][block_id];
            if (candidate.rect.w <= node.empty_spaces[space_idx].width
                    && candidate.rect.h <= node.empty_spaces[space_idx].height) {
                has_fitting_block = true;
                break;
            }
        }
        if (!has_fitting_block) {
            node.empty_spaces[space_idx] = node.empty_spaces.back();
            node.empty_spaces.pop_back();
        } else {
            ++space_idx;
        }
    }
}

Profit BranchingSchemeMaximalSpaces::compute_guide_greedy(const Node& node) const
{
    Node greedy_node = node;
    while (true) {
        Insertion ins = best_insertion(greedy_node);
        if (ins.block_id == -1)
            break;
        apply_insertion(greedy_node, ins);
    }
    report_solution(greedy_node, "greedy");
    return greedy_node.profit;
}

void BranchingSchemeMaximalSpaces::report_solution(
        const Node& node,
        const std::string& label) const
{
    if (node.profit <= best_profit_)
        return;
    best_profit_ = node.profit;
    if (instance_.objective() == Objective::Knapsack)
        knapsack_cutoff_ = (std::max)(knapsack_cutoff_, node.profit);
    if (new_solution_callback_)
        new_solution_callback_(node_to_solution(node), label);
}

std::shared_ptr<BranchingSchemeMaximalSpaces::Node>
BranchingSchemeMaximalSpaces::next_child(
        const std::shared_ptr<Node>& parent) const
{
    if (parent->next_child_pos == 0)
        parent->cached_insertions = insertions(parent);
    NodeId pos = parent->next_child_pos;
    parent->next_child_pos++;
    if (pos >= (NodeId)parent->cached_insertions.size())
        return nullptr;
    const Insertion& insertion = parent->cached_insertions[pos];

    std::vector<Insertion> saved_insertions;
    std::swap(parent->cached_insertions, saved_insertions);
    auto node = std::make_shared<Node>(*parent);
    std::swap(parent->cached_insertions, saved_insertions);

    node->cached_insertions.clear();
    node->next_child_pos = 0;
    apply_insertion(*node, insertion);
    node->greedy_value = compute_guide_greedy(*node);

    return node;
}

bool BranchingSchemeMaximalSpaces::better(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance_.objective()) {
    case Objective::Knapsack: {
        return node_1->profit > node_2->profit;
    } case Objective::Feasibility: {
        return node_1->profit > node_2->profit;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "Branching scheme 'rectangleguillotine::BranchingSchemeMaximalSpaces' "
            << "does not support objective '" << instance_.objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

bool BranchingSchemeMaximalSpaces::bound(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance_.objective()) {
    case Objective::Knapsack: {
        if (leaf(node_2))
            return true;
        Profit node_upper_bound = upper_bound(*node_1);
        if (node_upper_bound < knapsack_cutoff_)
            return true;
        return node_upper_bound <= node_2->profit;
    } case Objective::Feasibility: {
        if (leaf(node_2))
            return true;
        return false;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "Branching scheme 'rectangleguillotine::BranchingSchemeMaximalSpaces' "
            << "does not support objective '" << instance_.objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// to_solution ////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

Solution BranchingSchemeMaximalSpaces::to_solution(
        const std::shared_ptr<Node>& node_orig) const
{
    // Run greedy to completion.
    Node greedy_node = *node_orig;
    while (true) {
        Insertion ins = best_insertion(greedy_node);
        if (ins.block_id == -1)
            break;
        apply_insertion(greedy_node, ins);
    }
    return node_to_solution(greedy_node);
}

Solution BranchingSchemeMaximalSpaces::node_to_solution(
        const Node& packed_node) const
{
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const BinType& bin_type = instance_.bin_type(bin_type_id);

    // All placed blocks share the same cut_orientation (inherited from first placement).
    CutOrientation fco = packed_node.placed_blocks.empty()?
        CutOrientation::Vertical:
        packed_node.placed_blocks[0].cut_orientation;

    // Local cut-tree node used to build the tree in memory before feeding it
    // to SolutionBuilder via DFS.
    struct CutNode {
        Depth depth = 0;
        Length l = 0, r = 0, b = 0, t = 0;
        // -1 = waste/empty, >= 0 = item leaf
        ItemTypeId item_type_id = -1;
        std::vector<ItemPos> children;
    };
    std::vector<CutNode> cut_nodes;

    // Root covers the bin without its hard trims, like the depth-0 node of
    // SolutionBuilder::add_bin.
    {
        CutNode root;
        root.depth = 0;
        root.l = (bin_type.left_trim_type == TrimType::Hard)? bin_type.left_trim: 0;
        root.r = bin_type.rect.w - ((bin_type.right_trim_type == TrimType::Hard)? bin_type.right_trim: 0);
        root.b = (bin_type.bottom_trim_type == TrimType::Hard)? bin_type.bottom_trim: 0;
        root.t = bin_type.rect.h - ((bin_type.top_trim_type == TrimType::Hard)? bin_type.top_trim: 0);
        cut_nodes.push_back(root);
    }

    // place_simple_block: emit cut nodes for a cx×cy grid of one item type.
    // (bx0, by0): absolute bin coordinates of the block's BL corner.
    std::function<void(ItemPos, const Block&, Depth, Length, Length)> place_simple_block;
    place_simple_block = [&](
            ItemPos parent_idx,
            const Block& block,
            Depth d_parent,
            Length bx0, Length by0)
    {
        const ItemType& item_type = instance_.item_type(block.item_type_id);
        Length bw = item_type.width(block.rotate);
        Length bh = item_type.height(block.rotate);
        ItemPos cx = (bw > 0) ? (block.rect.w + cut_thickness_) / (bw + cut_thickness_) : 1;
        ItemPos cy = (bh > 0) ? (block.rect.h + cut_thickness_) / (bh + cut_thickness_) : 1;

        if (cx == 1 && cy == 1) {
            cut_nodes[parent_idx].item_type_id = block.item_type_id;
            return;
        }

        bool required_vertical = cut_is_vertical(d_parent, fco);

        if (cx == 1) {
            // Only horizontal cuts; inject wrapper if parity requires vertical.
            if (required_vertical) {
                ItemPos wrap_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+bw; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(wrap_idx);
                place_simple_block(wrap_idx, block, d_parent+1, bx0, by0);
                return;
            }
            for (ItemPos ccy = 0; ccy < cy; ++ccy) {
                Length cell_b = by0 + ccy * (bh + cut_thickness_);
                ItemPos child_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+bw; cn.b=cell_b; cn.t=cell_b+bh; cn.item_type_id=block.item_type_id; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(child_idx);
            }
            return;
        }

        if (cy == 1) {
            // Only vertical cuts; inject wrapper if parity requires horizontal.
            if (!required_vertical) {
                ItemPos wrap_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=by0; cn.t=by0+bh; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(wrap_idx);
                place_simple_block(wrap_idx, block, d_parent+1, bx0, by0);
                return;
            }
            for (ItemPos ccx = 0; ccx < cx; ++ccx) {
                Length cell_l = bx0 + ccx * (bw + cut_thickness_);
                ItemPos child_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=cell_l; cn.r=cell_l+bw; cn.b=by0; cn.t=by0+bh; cn.item_type_id=block.item_type_id; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(child_idx);
            }
            return;
        }

        // Both cx > 1 and cy > 1: outer cut matches required_vertical.
        if (required_vertical) {
            for (ItemPos ccx = 0; ccx < cx; ++ccx) {
                Length col_l = bx0 + ccx * (bw + cut_thickness_);
                ItemPos col_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=col_l; cn.r=col_l+bw; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(col_idx);
                for (ItemPos ccy = 0; ccy < cy; ++ccy) {
                    Length cell_b = by0 + ccy * (bh + cut_thickness_);
                    ItemPos cell_idx = (ItemPos)cut_nodes.size();
                    { CutNode cn; cn.depth=d_parent+2; cn.l=col_l; cn.r=col_l+bw; cn.b=cell_b; cn.t=cell_b+bh; cn.item_type_id=block.item_type_id; cut_nodes.push_back(cn); }
                    cut_nodes[col_idx].children.push_back(cell_idx);
                }
            }
        } else {
            for (ItemPos ccy = 0; ccy < cy; ++ccy) {
                Length row_b = by0 + ccy * (bh + cut_thickness_);
                ItemPos row_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=row_b; cn.t=row_b+bh; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(row_idx);
                for (ItemPos ccx = 0; ccx < cx; ++ccx) {
                    Length cell_l = bx0 + ccx * (bw + cut_thickness_);
                    ItemPos cell_idx = (ItemPos)cut_nodes.size();
                    { CutNode cn; cn.depth=d_parent+2; cn.l=cell_l; cn.r=cell_l+bw; cn.b=row_b; cn.t=row_b+bh; cn.item_type_id=block.item_type_id; cut_nodes.push_back(cn); }
                    cut_nodes[row_idx].children.push_back(cell_idx);
                }
            }
        }
    };

    // place_block: recursively expand a block into cut_nodes.
    // avail_w/avail_h is the region assigned to this block at parent_idx;
    // block.rect.w/h is the block's actual footprint (avail >= rect).
    std::function<void(ItemPos, ItemPos, Depth, Length, Length, Length, Length)> place_block;
    place_block = [&](
            ItemPos parent_idx,
            ItemPos block_id,
            Depth d_parent,
            Length bx0, Length by0,
            Length avail_w, Length avail_h)
    {
        const Block& block = blocks_[bin_type_id][block_id];

        // Excess width: emit a vertical cut, block on the left, waste on the right.
        // The cut is needed even when the gap does not exceed cut_thickness,
        // but then no waste node is created (the cut consumes the whole gap).
        if (avail_w > block.rect.w) {
            bool required_vertical = cut_is_vertical(d_parent, fco);
            if (!required_vertical) {
                ItemPos wrap_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+avail_w; cn.b=by0; cn.t=by0+avail_h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(wrap_idx);
                place_block(wrap_idx, block_id, d_parent+1, bx0, by0, avail_w, avail_h);
                return;
            }
            ItemPos left_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=by0; cn.t=by0+avail_h; cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(left_idx);
            if (avail_w > block.rect.w + cut_thickness_) {
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0+block.rect.w; cn.r=bx0+avail_w; cn.b=by0; cn.t=by0+avail_h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back((ItemPos)cut_nodes.size() - 1);
            }
            place_block(left_idx, block_id, d_parent+1, bx0, by0, block.rect.w, avail_h);
            return;
        }

        // Excess height: emit a horizontal cut, block below, waste above.
        // The cut is needed even when the gap does not exceed cut_thickness,
        // but then no waste node is created (the cut consumes the whole gap).
        if (avail_h > block.rect.h) {
            bool required_vertical = cut_is_vertical(d_parent, fco);
            if (required_vertical) {
                ItemPos wrap_idx = (ItemPos)cut_nodes.size();
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+avail_w; cn.b=by0; cn.t=by0+avail_h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back(wrap_idx);
                place_block(wrap_idx, block_id, d_parent+1, bx0, by0, avail_w, avail_h);
                return;
            }
            ItemPos bottom_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+avail_w; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(bottom_idx);
            if (avail_h > block.rect.h + cut_thickness_) {
                { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+avail_w; cn.b=by0+block.rect.h; cn.t=by0+avail_h; cut_nodes.push_back(cn); }
                cut_nodes[parent_idx].children.push_back((ItemPos)cut_nodes.size() - 1);
            }
            place_block(bottom_idx, block_id, d_parent+1, bx0, by0, avail_w, block.rect.h);
            return;
        }

        // No excess: avail == rect.
        if (block.is_simple) {
            place_simple_block(parent_idx, block, d_parent, bx0, by0);
            return;
        }

        // Combined block: split into child_1 and child_2.
        const Block& child_1 = blocks_[bin_type_id][block.child_1_id];
        const Block& child_2 = blocks_[bin_type_id][block.child_2_id];
        bool required_vertical = cut_is_vertical(d_parent, fco);

        if (block.cut_is_vertical != required_vertical) {
            ItemPos wrap_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(wrap_idx);
            place_block(wrap_idx, block_id, d_parent+1, bx0, by0, block.rect.w, block.rect.h);
            return;
        }

        if (block.cut_is_vertical) {
            Length cut_x = bx0 + child_1.rect.w;
            Length right_x = cut_x + cut_thickness_;
            ItemPos left_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=cut_x; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(left_idx);
            ItemPos right_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=right_x; cn.r=bx0+block.rect.w; cn.b=by0; cn.t=by0+block.rect.h; cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(right_idx);
            place_block(left_idx,  block.child_1_id, d_parent+1, bx0,     by0, child_1.rect.w, block.rect.h);
            place_block(right_idx, block.child_2_id, d_parent+1, right_x, by0, child_2.rect.w, block.rect.h);
        } else {
            Length cut_y = by0 + child_1.rect.h;
            Length top_y = cut_y + cut_thickness_;
            ItemPos bottom_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=by0;   cn.t=cut_y;              cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(bottom_idx);
            ItemPos top_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d_parent+1; cn.l=bx0; cn.r=bx0+block.rect.w; cn.b=top_y; cn.t=by0+block.rect.h;  cut_nodes.push_back(cn); }
            cut_nodes[parent_idx].children.push_back(top_idx);
            place_block(bottom_idx, block.child_1_id, d_parent+1, bx0, by0,   block.rect.w, child_1.rect.h);
            place_block(top_idx,    block.child_2_id, d_parent+1, bx0, top_y, block.rect.w, child_2.rect.h);
        }
    };

    // Track each URS with the index of its CutNode.
    struct UrsEntry {
        EmptySpace space;
        ItemPos node_idx;
    };

    std::vector<UrsEntry> urs_list;
    {
        EmptySpace root_space;
        root_space.bl_corner = {x_start_, y_start_};
        root_space.width  = bin_rect_.w;
        root_space.height = bin_rect_.h;
        root_space.depth  = 0;
        root_space.cut_orientation = parameters_.first_cut_orientation;
        urs_list.push_back({root_space, 0});
    }

    // Replay each placed block in placement order and build the cut tree in
    // cut_nodes.
    for (const Node::PlacedBlock& pb: packed_node.placed_blocks) {
        // Select the URS of the block: the one whose bottom-left corner is
        // the one of the block, since the URSs don't overlap. Selecting it
        // again as the search does would require replaying the removal of
        // the URSs in which no valid block fits, which depends on the
        // resources.
        ItemPos best_idx = -1;
        for (ItemPos idx = 0; idx < (ItemPos)urs_list.size(); ++idx) {
            const EmptySpace& space = urs_list[idx].space;
            if (space.bl_corner.x == pb.bl_corner.x
                    && space.bl_corner.y == pb.bl_corner.y) {
                best_idx = idx;
                break;
            }
        }
        if (best_idx == -1) {
            throw std::logic_error(
                    FUNC_SIGNATURE + ": "
                    "no empty space at the position of a placed block; "
                    "x: " + std::to_string(pb.bl_corner.x) + "; "
                    "y: " + std::to_string(pb.bl_corner.y) + ".");
        }

        const EmptySpace& urs = urs_list[best_idx].space;
        ItemPos urs_node_idx  = urs_list[best_idx].node_idx;

        const Block& block = blocks_[bin_type_id][pb.block_id];
        Length w_b = block.rect.w;
        Length h_b = block.rect.h;
        Depth d    = urs.depth;
        CutOrientation co = pb.cut_orientation;

        // Flipped first cut: wrap the URS in a node covering it, one depth
        // deeper.
        if (pb.flip_first_cut) {
            ItemPos wrap_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d+1; cn.l=urs.xs(); cn.r=urs.xe(); cn.b=urs.ys(); cn.t=urs.ye(); cut_nodes.push_back(cn); }
            cut_nodes[urs_node_idx].children.push_back(wrap_idx);
            urs_node_idx = wrap_idx;
            d++;
        }
        bool vertical_first = cut_is_vertical(d, co);

        std::vector<UrsEntry> new_urs;
        ItemPos block_area_idx = -1;

        if (vertical_first) {
            // depth d+1: vertical strip covering block column
            ItemPos strip_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d+1; cn.l=urs.xs(); cn.r=urs.xs()+w_b; cn.b=urs.ys(); cn.t=urs.ye(); cut_nodes.push_back(cn); }
            cut_nodes[urs_node_idx].children.push_back(strip_idx);

            // depth d+1: right URS
            if (urs.xe() > urs.xs() + w_b + cut_thickness_) {
                ItemPos right_idx = (ItemPos)cut_nodes.size();
                Length rl = urs.xs() + w_b + cut_thickness_;
                { CutNode cn; cn.depth=d+1; cn.l=rl; cn.r=urs.xe(); cn.b=urs.ys(); cn.t=urs.ye(); cut_nodes.push_back(cn); }
                cut_nodes[urs_node_idx].children.push_back(right_idx);
                EmptySpace rs; rs.bl_corner={rl, urs.ys()}; rs.width=urs.xe()-rl; rs.height=urs.height; rs.depth=d+1; rs.cut_orientation=co;
                new_urs.push_back({rs, right_idx});
            }

            // depth d+2: block area
            block_area_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d+2; cn.l=urs.xs(); cn.r=urs.xs()+w_b; cn.b=urs.ys(); cn.t=urs.ys()+h_b; cut_nodes.push_back(cn); }
            cut_nodes[strip_idx].children.push_back(block_area_idx);

            // depth d+2: above URS
            if (urs.ye() > urs.ys() + h_b + cut_thickness_) {
                ItemPos above_idx = (ItemPos)cut_nodes.size();
                Length ab = urs.ys() + h_b + cut_thickness_;
                { CutNode cn; cn.depth=d+2; cn.l=urs.xs(); cn.r=urs.xs()+w_b; cn.b=ab; cn.t=urs.ye(); cut_nodes.push_back(cn); }
                cut_nodes[strip_idx].children.push_back(above_idx);
                EmptySpace as; as.bl_corner={urs.xs(), ab}; as.width=w_b; as.height=urs.ye()-ab; as.depth=d+2; as.cut_orientation=co;
                new_urs.push_back({as, above_idx});
            }
        } else {
            // depth d+1: horizontal slab covering block row
            ItemPos slab_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d+1; cn.l=urs.xs(); cn.r=urs.xe(); cn.b=urs.ys(); cn.t=urs.ys()+h_b; cut_nodes.push_back(cn); }
            cut_nodes[urs_node_idx].children.push_back(slab_idx);

            // depth d+1: above URS
            if (urs.ye() > urs.ys() + h_b + cut_thickness_) {
                ItemPos above_idx = (ItemPos)cut_nodes.size();
                Length ab = urs.ys() + h_b + cut_thickness_;
                { CutNode cn; cn.depth=d+1; cn.l=urs.xs(); cn.r=urs.xe(); cn.b=ab; cn.t=urs.ye(); cut_nodes.push_back(cn); }
                cut_nodes[urs_node_idx].children.push_back(above_idx);
                EmptySpace as; as.bl_corner={urs.xs(), ab}; as.width=urs.width; as.height=urs.ye()-ab; as.depth=d+1; as.cut_orientation=co;
                new_urs.push_back({as, above_idx});
            }

            // depth d+2: block area
            block_area_idx = (ItemPos)cut_nodes.size();
            { CutNode cn; cn.depth=d+2; cn.l=urs.xs(); cn.r=urs.xs()+w_b; cn.b=urs.ys(); cn.t=urs.ys()+h_b; cut_nodes.push_back(cn); }
            cut_nodes[slab_idx].children.push_back(block_area_idx);

            // depth d+2: right URS
            if (urs.xe() > urs.xs() + w_b + cut_thickness_) {
                ItemPos right_idx = (ItemPos)cut_nodes.size();
                Length rl = urs.xs() + w_b + cut_thickness_;
                { CutNode cn; cn.depth=d+2; cn.l=rl; cn.r=urs.xe(); cn.b=urs.ys(); cn.t=urs.ys()+h_b; cut_nodes.push_back(cn); }
                cut_nodes[slab_idx].children.push_back(right_idx);
                EmptySpace rs; rs.bl_corner={rl, urs.ys()}; rs.width=urs.xe()-rl; rs.height=h_b; rs.depth=d+2; rs.cut_orientation=co;
                new_urs.push_back({rs, right_idx});
            }
        }

        // Expand the block's cut tree into cut_nodes.
        place_block(block_area_idx, pb.block_id, d + 2, pb.bl_corner.x, pb.bl_corner.y, block.rect.w, block.rect.h);

        urs_list.erase(urs_list.begin() + best_idx);
        for (UrsEntry& new_entry: new_urs)
            urs_list.push_back(new_entry);
    }

    // DFS traversal of cut_nodes feeding SolutionBuilder.
    // Mirrors the traversal in SolutionBuilder::read(): for each non-root
    // node call add_node(depth, cut_position) then optionally set_last_node_item.
    SolutionBuilder solution_builder(instance_);
    solution_builder.add_bin(bin_type_id, 1, fco);

    // 'l' and 'b' are the coordinates of the bottom-left corner of the node
    // as built by SolutionBuilder. They differ from those of the cut node
    // inside soft left and bottom trims: the first child of such a node is
    // then preceded by a waste node, separated from it by a cut.
    std::function<void(ItemPos, Length, Length)> dfs = [&](
            ItemPos node_idx,
            Length l,
            Length b)
    {
        const CutNode& node = cut_nodes[node_idx];
        if (node.item_type_id >= 0) {
            solution_builder.set_last_node_item(node.item_type_id);
            return;
        }
        Depth child_depth = node.depth + 1;
        bool child_is_vertical = (
            (fco == CutOrientation::Vertical  && child_depth % 2 == 1)
            || (fco == CutOrientation::Horizontal && child_depth % 2 == 0));
        Length position = child_is_vertical? l: b;
        for (ItemPos child_idx: node.children) {
            const CutNode& child = cut_nodes[child_idx];
            Length child_start = child_is_vertical? child.l: child.b;
            if (child_start > position) {
                if (child_start - cut_thickness_ <= position) {
                    throw std::logic_error(
                            FUNC_SIGNATURE + ": "
                            "gap too small for a waste node; "
                            "position: " + std::to_string(position) + "; "
                            "child_start: " + std::to_string(child_start) + ".");
                }
                solution_builder.add_node(child_depth, child_start - cut_thickness_);
            }
            Length cut_pos = child_is_vertical? child.r: child.t;
            solution_builder.add_node(child_depth, cut_pos);
            if (child_is_vertical) {
                dfs(child_idx, child_start, b);
            } else {
                dfs(child_idx, l, child_start);
            }
            position = cut_pos + cut_thickness_;
        }
    };
    dfs(0, cut_nodes[0].l, cut_nodes[0].b);

    Solution solution = solution_builder.build();

    // Check feasibility.
    if (!solution.item_copies_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy item copies.");
    }

    return solution;
}

////////////////////////////////////////////////////////////////////////////////
///////////////////////// tree_search_maximal_spaces ///////////////////////////
////////////////////////////////////////////////////////////////////////////////

const packingsolver::rectangleguillotine::TreeSearchMaximalSpacesOutput packingsolver::rectangleguillotine::tree_search_maximal_spaces(
        const Instance& instance,
        const TreeSearchMaximalSpacesParameters& parameters)
{
    if (instance.number_of_bins() > 1) {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "algorithm 'rectangleguillotine::tree_search_maximal_spaces' "
            << "does not support instances with more than one bin.";
        throw std::logic_error(ss.str());
    }
    if (is_variable_sized_bin_packing(instance.objective())) {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "algorithm 'rectangleguillotine::tree_search_maximal_spaces' "
            << "does not support objective '" << instance.objective() << "'.";
        throw std::logic_error(ss.str());
    }

    if (instance.objective() == Objective::OpenDimensionX
            || instance.objective() == Objective::OpenDimensionY
            || instance.objective() == Objective::BinPackingWithLeftovers
            || instance.objective() == Objective::BinPacking) {
        TreeSearchMaximalSpacesOutput output(instance);
        AlgorithmFormatter algorithm_formatter(instance, parameters, output);
        algorithm_formatter.start();
        algorithm_formatter.print_header();

        SequentialFeasibilitySolver solver = [&parameters, &algorithm_formatter](
                const Instance& sub_instance)
        {
            TreeSearchMaximalSpacesParameters inner_parameters;
            inner_parameters.verbosity_level = 0;
            inner_parameters.timer = parameters.timer;
            inner_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            inner_parameters.optimization_mode = parameters.optimization_mode;
            inner_parameters.not_anytime_tree_search_queue_size
                = parameters.not_anytime_tree_search_queue_size;
            return tree_search_maximal_spaces(sub_instance, inner_parameters).solution_pool;
        };

        SequentialFeasibilityParameters sf_parameters;
        sf_parameters.verbosity_level = 0;
        sf_parameters.timer = parameters.timer;
        sf_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        sf_parameters.new_solution_callback = [&algorithm_formatter](
                const packingsolver::Output<Instance, Solution>& sf_output)
        {
            algorithm_formatter.update_solution(
                    sf_output.solution_pool.best(),
                    sf_output.solution_pool.best_label());
        };

        sequential_feasibility(instance, solver, sf_parameters);
        algorithm_formatter.end();
        return output;
    }

    TreeSearchMaximalSpacesOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    optimizationtools::Timer blocks_timer = parameters.timer;
    blocks_timer.add_end_boolean(&algorithm_formatter.end_boolean());
    const std::vector<std::vector<Block>>* blocks = instance.get_blocks(blocks_timer);
    if (blocks == nullptr) {
        algorithm_formatter.end();
        return output;
    }
    const std::vector<std::vector<Block>>& all_blocks = *blocks;

    BranchingSchemeMaximalSpaces::Parameters branching_scheme_parameters;
    branching_scheme_parameters.first_cut_orientation
        = instance.parameters().first_stage_orientation;
    BranchingSchemeMaximalSpaces branching_scheme(
            instance,
            all_blocks,
            branching_scheme_parameters);

    treesearchsolver::IterativeBeamSearchParameters<BranchingSchemeMaximalSpaces> ibs_parameters;
    ibs_parameters.verbosity_level = 0;
    ibs_parameters.timer = parameters.timer;
    ibs_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    ibs_parameters.global_history = true;
    if (parameters.optimization_mode != OptimizationMode::Anytime
            && parameters.optimization_mode != OptimizationMode::Exact) {
        ibs_parameters.minimum_size_of_the_queue = 1;
        ibs_parameters.growth_factor = parameters.not_anytime_tree_search_queue_size;
        ibs_parameters.maximum_size_of_the_queue = parameters.not_anytime_tree_search_queue_size;
    }

    // In 'NotAnytimeDeterministic' mode, the tree search reports to its own
    // algorithm formatter, writing into its own output, instead of the shared
    // 'algorithm_formatter', so that it can stop as soon as its own solution
    // is proven optimal while its solutions only reach the shared one at the
    // end. Its parameters are silenced (no messages, no JSON output, no new
    // solution callback).
    bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
    packingsolver::Parameters<Instance, Solution, Output> local_parameters;
    local_parameters.verbosity_level = 0;
    local_parameters.timer = parameters.timer;
    Output local_output(instance);
    AlgorithmFormatter local_algorithm_formatter(instance, local_parameters, local_output);
    if (deterministic)
        ibs_parameters.timer.add_end_boolean(&local_algorithm_formatter.end_boolean());
    AlgorithmFormatter* tree_search_algorithm_formatter = (deterministic)?
        &local_algorithm_formatter:
        &algorithm_formatter;

    // The solutions seen by the branching scheme which are not nodes of the
    // search (see 'BranchingSchemeMaximalSpaces::set_new_solution_callback').
    branching_scheme.set_new_solution_callback(
            [tree_search_algorithm_formatter](
                const Solution& solution,
                const std::string& label)
            {
                tree_search_algorithm_formatter->update_solution(solution, label);
            });

    ibs_parameters.new_solution_callback
        = [tree_search_algorithm_formatter, &branching_scheme](
                const treesearchsolver::Output<BranchingSchemeMaximalSpaces>& tss_output)
        {
            const treesearchsolver::IterativeBeamSearchOutput<BranchingSchemeMaximalSpaces>& tssibs_output
                = static_cast<const treesearchsolver::IterativeBeamSearchOutput<BranchingSchemeMaximalSpaces>&>(tss_output);
            Solution solution = branching_scheme.to_solution(
                    tssibs_output.solution_pool.best());
            std::stringstream ss;
            ss << "n " << tssibs_output.maximum_size_of_the_queue;
            tree_search_algorithm_formatter->update_solution(solution, ss.str());

            // No bound is reported, even when the search is exhaustive: the
            // branching scheme doesn't enumerate every packing (restricted
            // blocks, fixed splits of the maximal spaces).
        };

    std::exception_ptr exception_ptr;
    if (parameters.optimization_mode != OptimizationMode::NotAnytimeSequential) {
        std::thread thread(
                wrapper<decltype(&treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>),
                        treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>>,
                std::ref(exception_ptr),
                std::ref(branching_scheme),
                ibs_parameters);
        thread.join();
    } else {
        try {
            treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>(
                    branching_scheme,
                    ibs_parameters);
        } catch (...) {
            exception_ptr = std::current_exception();
        }
    }
    if (exception_ptr)
        std::rethrow_exception(exception_ptr);
    if (deterministic) {
        algorithm_formatter.update_solution(local_output.solution_pool.best(), local_output.solution_pool.best_label());
        algorithm_formatter.update_bounds(local_output);
    }

    algorithm_formatter.end();
    return output;
}
