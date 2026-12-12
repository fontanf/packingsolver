#include "box/tree_search_maximal_spaces.hpp"

#include "box/sequential_feasibility.hpp"

#include "packingsolver/box/solution.hpp"
#include "packingsolver/box/algorithm_formatter.hpp"
#include "packingsolver/box/solution_builder.hpp"
#include "box/static_stability.hpp"
#include "packingsolver/algorithms/resource.hpp"
#include "algorithms/thread_pool.hpp"
#include "treesearchsolver/iterative_beam_search.hpp"

#include <thread>

using namespace packingsolver;
using namespace packingsolver::box;

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////// Internals ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

/**
 * For each axis, compute the distance from the space to the nearest bin wall
 * (min of distance to the low wall and distance to the high wall), and record
 * which wall is closer (dir = true means the high wall is closer, so the block
 * should be placed against the high end of the space).  The total anchor
 * distance is the sum of the three per-axis minima; the anchor corner is the
 * corner of the space nearest to a bin corner.
 */
AnchorInfo compute_anchor_info(const EmptySpace& space, const Box& bin_box)
{
    Length dist_x_start = space.bl_corner.x;
    Length dist_x_end = bin_box.x - space.xe();
    Length dist_y_start = space.bl_corner.y;
    Length dist_y_end = bin_box.y - space.ye();
    Length dist_z_start = space.bl_corner.z;
    Length dist_z_end = bin_box.z - space.ze();
    AnchorInfo info;
    info.dir_x = dist_x_end < dist_x_start;
    info.dir_y = dist_y_end < dist_y_start;
    info.dir_z = dist_z_end < dist_z_start;
    info.distance = std::min(dist_x_start, dist_x_end)
        + std::min(dist_y_start, dist_y_end)
        + std::min(dist_z_start, dist_z_end);
    //info.dir_x = false;
    //info.dir_y = false;
    //info.dir_z = false;
    //info.distance = dist_x_start + dist_y_start + dist_z_start;
    info.space_volume = space.box.volume();
    return info;
}

Point compute_block_position(
        const AnchorInfo& anchor,
        const EmptySpace& space,
        const Box& block_box)
{
    Point pos;
    pos.x = anchor.dir_x? space.xe() - block_box.x: space.xs();
    pos.y = anchor.dir_y? space.ye() - block_box.y: space.ys();
    pos.z = anchor.dir_z? space.ze() - block_box.z: space.zs();
    return pos;
}

/**
 * Total face-contact area shared between block A (at bl_corner_1 with box_1)
 * and block B (at bl_corner_2 with box_2).  Returns 0 if the blocks do not
 * touch on any face.
 */
Volume compute_contact_area(
        Point bl_corner_1,
        const Box& box_1,
        Point bl_corner_2,
        const Box& box_2)
{
    Length xl1 = bl_corner_1.x, xe1 = bl_corner_1.x + box_1.x;
    Length yl1 = bl_corner_1.y, ye1 = bl_corner_1.y + box_1.y;
    Length zl1 = bl_corner_1.z, ze1 = bl_corner_1.z + box_1.z;
    Length xl2 = bl_corner_2.x, xe2 = bl_corner_2.x + box_2.x;
    Length yl2 = bl_corner_2.y, ye2 = bl_corner_2.y + box_2.y;
    Length zl2 = bl_corner_2.z, ze2 = bl_corner_2.z + box_2.z;
    Volume contact = 0;
    if (xe1 == xl2 || xe2 == xl1) {
        Length ov_y = std::max((Length)0, std::min(ye1, ye2) - std::max(yl1, yl2));
        Length ov_z = std::max((Length)0, std::min(ze1, ze2) - std::max(zl1, zl2));
        contact += ov_y * ov_z;
    }
    if (ye1 == yl2 || ye2 == yl1) {
        Length ov_x = std::max((Length)0, std::min(xe1, xe2) - std::max(xl1, xl2));
        Length ov_z = std::max((Length)0, std::min(ze1, ze2) - std::max(zl1, zl2));
        contact += ov_x * ov_z;
    }
    if (ze1 == zl2 || ze2 == zl1) {
        Length ov_x = std::max((Length)0, std::min(xe1, xe2) - std::max(xl1, xl2));
        Length ov_y = std::max((Length)0, std::min(ye1, ye2) - std::max(yl1, yl2));
        contact += ov_x * ov_y;
    }
    return contact;
}

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////
///////////////////////////// BranchingSchemeMaximalSpaces ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

BranchingSchemeMaximalSpaces::BranchingSchemeMaximalSpaces(
        const Instance& instance,
        const std::vector<std::vector<Block>>& blocks,
        const MaxReachableLengths& max_reachable_lengths,
        const Parameters& parameters):
    instance_(instance),
    blocks_(blocks),
    parameters_(parameters)
{
    item_copies_hash_keys_ = ItemCopiesHashKeys(instance_.number_of_item_types());
    max_reachable_x_ = max_reachable_lengths.x;
    max_reachable_y_ = max_reachable_lengths.y;
    max_reachable_z_ = max_reachable_lengths.z;
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const BinType& bin_type = instance_.bin_type(bin_type_id);
    bin_box_.x = max_reachable_lengths.x[bin_type.box.x];
    bin_box_.y = max_reachable_lengths.y[bin_type.box.y];
    bin_box_.z = max_reachable_lengths.z[bin_type.box.z];
    copy_dependent_resource_consumptions_
        = copy_dependent_resource_consumptions(instance_)[bin_type_id];
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        if (!bin_type.resource(resource_id).penalize)
            has_hard_resources_ = true;
    }
    invalid_blocks_ = InvalidBlocks(
            instance_.number_of_item_types(),
            blocks_[bin_type_id]);

    // Upper bounds of the fitnesses of the blocks. The resource penalties
    // only decrease the profit of a block if they are non-negative, the
    // relative contact area and the loss factor are at most 1, and the
    // fitness increases with the profit, with the relative contact area and
    // with the loss factor if the exponents are non-negative. Thus, the
    // fitness of a block is at most the fitness computed with the profit of
    // its items and with a relative contact area and a loss factor of 1. A
    // small margin covers the rounding errors of 'std::pow'.
    bool non_negative_penalties = true;
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type.resource(resource_id);
        if (resource.penalize && resource.penalty < 0)
            non_negative_penalties = false;
    }
    if (parameters_.profit_density_exponent >= 0
            && parameters_.alpha >= 0
            && parameters_.beta >= 0
            && parameters_.alpha_2 >= 0
            && parameters_.beta_2 >= 0
            && non_negative_penalties) {
        for (int configuration = 0; configuration < 2; ++configuration) {
            double gamma = (configuration == 0)?
                parameters_.gamma:
                parameters_.gamma_2;
            for (const Block& block: blocks_[bin_type_id]) {
                double value = block.item_profit;
                if (value <= 0) {
                    guide_upper_bounds_[configuration].push_back(0.0);
                    continue;
                }
                value = block.item_volume * std::pow(
                        value / block.item_volume,
                        parameters_.profit_density_exponent);
                guide_upper_bounds_[configuration].push_back(
                        (1 + 1e-9) * value * std::pow(
                            (double)block.number_of_items,
                            -gamma));
            }
        }
    }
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
    if (node.resource_consumption.empty())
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
    // The penalty is charged once per bin, the first time the consumption
    // exceeds the capacity, as in 'Solution'.
    if (node.resource_consumption.empty())
        return block.item_profit;
    return block.item_profit - resource_penalty(
            instance_,
            instance_.bin_type_id(0),
            node.resource_consumption,
            insertion_resource_consumption(node, block),
            block.resource_ids);
}

const std::shared_ptr<BranchingSchemeMaximalSpaces::Node> BranchingSchemeMaximalSpaces::root() const
{
    auto node = std::make_shared<Node>();
    node->id = node_id_++;
    node->item_number_of_copies.assign(instance_.number_of_item_types(), 0);
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    node->resource_consumption.assign(
            instance_.bin_type(bin_type_id).number_of_resources(),
            0.0);
    EmptySpace space;
    space.bl_corner = {0, 0, 0};
    space.box = bin_box_;
    node->empty_spaces.push_back(space);
    ItemPos number_of_blocks = (ItemPos)blocks_[bin_type_id].size();
    node->valid_block_ids.resize(number_of_blocks);
    std::iota(node->valid_block_ids.begin(), node->valid_block_ids.end(), (ItemPos)0);
    return node;
}

BranchingSchemeMaximalSpaces::BestSpaceResult BranchingSchemeMaximalSpaces::find_best_space(
        const Node& parent,
        BinTypeId bin_type_id) const
{
    const std::vector<Block>& bin_blocks = blocks_[bin_type_id];
    BestSpaceResult result;
    Length best_distance = std::numeric_limits<Length>::max();
    Volume best_volume = 0;
    int best_corner = std::numeric_limits<int>::min();
    for (ItemPos space_idx = 0;
            space_idx < (ItemPos)parent.empty_spaces.size();
            ++space_idx) {
        const EmptySpace& space = parent.empty_spaces[space_idx];
        AnchorInfo anchor = compute_anchor_info(space, bin_box_);
        Volume space_volume = space.box.volume();
        int corner = (anchor.dir_x? 4: 0) | (anchor.dir_y? 2: 0) | (anchor.dir_z? 1: 0);
        bool is_better = (anchor.distance < best_distance)
            || (anchor.distance == best_distance && space_volume > best_volume)
            || (anchor.distance == best_distance && space_volume == best_volume && corner > best_corner);
        if (is_better) {
            result.space_idx = space_idx;
            result.anchor = anchor;
            best_distance = anchor.distance;
            best_volume = space_volume;
            best_corner = corner;
        }
    }
    const EmptySpace& space = parent.empty_spaces[result.space_idx];
    return result;
}

double BranchingSchemeMaximalSpaces::compute_volume_loss_factor(
        const SpaceContactInfo& info,
        const Block& block) const
{
    Length rx = info.space_bx - block.box.x;
    Length ry = info.space_by - block.box.y;
    Length rz = info.space_bz - block.box.z;
    Volume usable_volume = (Volume)(block.box.x + max_reachable_x_[rx])
        * (block.box.y + max_reachable_y_[ry])
        * (block.box.z + max_reachable_z_[rz]);
    Volume space_volume = (Volume)info.space_bx * info.space_by * info.space_bz;
    return (double)usable_volume / space_volume;
}

double BranchingSchemeMaximalSpaces::compute_insertion_guide(
        const Node& parent,
        const Insertion& insertion,
        const SpaceContactInfo& info) const
{
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const Block& block = blocks_[bin_type_id][insertion.block_id];

    double fill_rate = (double)parent.item_volume / bin_box_.volume();
    // Generalization of the volume of the items of the block of the fitness
    // function of Guesser et al. (2026) to profits different from the
    // volumes: the volume of the items weighted by their profit density. When
    // the profits are proportional to the volumes, all the blocks have the
    // same density, and the order of the insertions is the one of the paper.
    double v = insertion_profit(parent, block);
    if (v > 0) {
        v = block.item_volume * std::pow(
                v / block.item_volume,
                parameters_.profit_density_exponent);
    }
    double l = compute_volume_loss_factor(info, block);
    double n = (double)block.number_of_items;
    if (fill_rate < parameters_.configuration_switch_threshold) {
        double c = compute_relative_contact_area(info, block, insertion.bl_corner, parameters_.delta);
        double guide = v
            * std::pow(c, parameters_.alpha)
            * std::pow(l, parameters_.beta)
            * std::pow(n, -parameters_.gamma);
        //if (verbose)
        //    std::cout << "v " << v
        //        << " c " << c
        //        << " l " << l
        //        << " n " << n
        //        << " f " << fill_rate
        //        << " = " << guide
        //        << std::endl;
        return guide;
    } else {
        double c = compute_relative_contact_area(info, block, insertion.bl_corner, parameters_.delta_2);
        double guide =  v
            * std::pow(c, parameters_.alpha_2)
            * std::pow(l, parameters_.beta_2)
            * std::pow(n, -parameters_.gamma_2);
        //if (verbose)
        //    std::cout << "v " << v
        //        << " c " << c
        //        << " l " << l
        //        << " n " << n
        //        << " f " << fill_rate
        //        << " = " << guide
        //        << std::endl;
        return guide;
    }
}

void BranchingSchemeMaximalSpaces::update_node_max_reachable(const Node& node) const
{
    Length max_x = (Length)max_reachable_x_.size() - 1;
    Length max_y = (Length)max_reachable_y_.size() - 1;
    Length max_z = (Length)max_reachable_z_.size() - 1;

    scratch_reachable_x_.assign(max_x + 1, 0);
    scratch_reachable_y_.assign(max_y + 1, 0);
    scratch_reachable_z_.assign(max_z + 1, 0);
    scratch_reachable_x_[0] = scratch_reachable_y_[0] = scratch_reachable_z_[0] = 1;

    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance_.item_type(item_type_id);
        ItemPos remaining_copies = item_type.copies - node.item_number_of_copies[item_type_id];
        for (ItemPos copy_idx = 0; copy_idx < remaining_copies; ++copy_idx) {
            scratch_temp_reachable_x_ = scratch_reachable_x_;
            scratch_temp_reachable_y_ = scratch_reachable_y_;
            scratch_temp_reachable_z_ = scratch_reachable_z_;
            for (Rotation rotation: item_type.rotations) {
                Box box = item_type.box.rotate(rotation);
                if (box.x <= max_x)
                    for (Length v = max_x; v >= box.x; --v)
                        if (scratch_reachable_x_[v - box.x]) scratch_temp_reachable_x_[v] = 1;
                if (box.y <= max_y)
                    for (Length v = max_y; v >= box.y; --v)
                        if (scratch_reachable_y_[v - box.y]) scratch_temp_reachable_y_[v] = 1;
                if (box.z <= max_z)
                    for (Length v = max_z; v >= box.z; --v)
                        if (scratch_reachable_z_[v - box.z]) scratch_temp_reachable_z_[v] = 1;
            }
            scratch_reachable_x_ = scratch_temp_reachable_x_;
            scratch_reachable_y_ = scratch_temp_reachable_y_;
            scratch_reachable_z_ = scratch_temp_reachable_z_;
        }
    }

    for (Length v = 1; v <= max_x; ++v)
        max_reachable_x_[v] = scratch_reachable_x_[v] ? v : max_reachable_x_[v - 1];
    for (Length v = 1; v <= max_y; ++v)
        max_reachable_y_[v] = scratch_reachable_y_[v] ? v : max_reachable_y_[v - 1];
    for (Length v = 1; v <= max_z; ++v)
        max_reachable_z_[v] = scratch_reachable_z_[v] ? v : max_reachable_z_[v - 1];
}

double BranchingSchemeMaximalSpaces::active_delta(const Node& node) const
{
    double fill_rate = (double)node.item_volume / bin_box_.volume();
    if (fill_rate < parameters_.configuration_switch_threshold) {
        return parameters_.delta;
    } else {
        return parameters_.delta_2;
    }
}

const std::vector<BranchingSchemeMaximalSpaces::Insertion>& BranchingSchemeMaximalSpaces::insertions(
        const std::shared_ptr<Node>& parent) const
{
    //std::cout << "insertions " << parent->id
    //    << " # blocks " << parent->number_of_blocks
    //    << " # items " << parent->number_of_items
    //    << " item_volume " << parent->item_volume
    //    << " profit " << parent->profit
    //    << " guide_volume " << parent->greedy_value
    //    << std::endl;
    update_node_max_reachable(*parent);
    insertions_.clear();

    double delta = active_delta(*parent);
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    Weight maximum_weight = instance_.bin_type(bin_type_id).maximum_weight;

    if (!parent->empty_spaces.empty()) {
        BestSpaceResult best = find_best_space(*parent, bin_type_id);

        if (best.space_idx != -1) {
            const EmptySpace& space = parent->empty_spaces[best.space_idx];
            SpaceContactInfo contact_info = compute_space_contact_info(
                    parent->placed_blocks, bin_type_id, space, delta);
            // Each insertion gives a solution: the parent with the block.
            // The best one is reported (see 'report_solution').
            Profit best_insertion_profit = -std::numeric_limits<Profit>::infinity();
            ItemPos best_insertion_pos = -1;
            for (ItemPos block_id: parent->valid_block_ids) {
                const Block& block = blocks_[bin_type_id][block_id];
                if (block.box.x > space.box.x
                        || block.box.y > space.box.y
                        || block.box.z > space.box.z)
                    continue;
                if (parent->weight + block.weight > maximum_weight)
                    continue;
                Profit profit = parent->profit + insertion_profit(*parent, block);
                if (profit > best_insertion_profit) {
                    best_insertion_profit = profit;
                    best_insertion_pos = (ItemPos)insertions_.size();
                }
                Insertion insertion;
                insertion.space_id = best.space_idx;
                insertion.block_id = block_id;
                insertion.bl_corner = compute_block_position(best.anchor, space, block.box);
                insertion.guide = compute_insertion_guide(*parent, insertion, contact_info);
                insertions_.push_back(insertion);
            }
            if (best_insertion_pos != -1 && best_insertion_profit > best_profit_) {
                Node node = *parent;
                node.cached_insertions.clear();
                node.next_child_pos = 0;
                apply_insertion(node, insertions_[best_insertion_pos]);
                report_solution(node, "insertion");
            }
        }
    }

    std::sort(insertions_.begin(), insertions_.end(),
            [](const Insertion& insertion_1, const Insertion& insertion_2) {
                return insertion_1.guide > insertion_2.guide;
            });
    return insertions_;
}

BranchingSchemeMaximalSpaces::Insertion BranchingSchemeMaximalSpaces::best_insertion(
        Node& parent) const
{
    Insertion best;
    double best_score = 0;

    double delta = active_delta(parent);
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    Weight maximum_weight = instance_.bin_type(bin_type_id).maximum_weight;

    if (!parent.empty_spaces.empty()) {
        BestSpaceResult best_space = find_best_space(parent, bin_type_id);

        if (best_space.space_idx != -1) {
            const EmptySpace& space = parent.empty_spaces[best_space.space_idx];
            SpaceContactInfo contact_info = compute_space_contact_info(
                    parent.placed_blocks, bin_type_id, space, delta);
            // Set of parameters of the fitness (see
            // 'compute_insertion_guide').
            int configuration = ((double)parent.item_volume / bin_box_.volume()
                    < parameters_.configuration_switch_threshold)? 0: 1;
            for (ItemPos block_id: parent.valid_block_ids) {
                const Block& block = blocks_[bin_type_id][block_id];
                if (block.box.x > space.box.x
                        || block.box.y > space.box.y
                        || block.box.z > space.box.z)
                    continue;
                if (parent.weight + block.weight > maximum_weight)
                    continue;
                if (!guide_upper_bounds_[configuration].empty()
                        && guide_upper_bounds_[configuration][block_id] <= best_score) {
                    continue;
                }
                Insertion insertion;
                insertion.space_id = best_space.space_idx;
                insertion.block_id = block_id;
                insertion.bl_corner = compute_block_position(best_space.anchor, space, block.box);
                double score = compute_insertion_guide(parent, insertion, contact_info);
                if (score > best_score) {
                    best_score = score;
                    best = insertion;
                }
            }
        }
    }

    return best;
}

BranchingSchemeMaximalSpaces::SpaceContactInfo BranchingSchemeMaximalSpaces::compute_space_contact_info(
        const std::vector<Node::PlacedBlock>& placed_blocks,
        BinTypeId bin_type_id,
        const EmptySpace& space,
        double delta) const
{
    SpaceContactInfo info;
    info.space_xs = space.bl_corner.x;
    info.space_ys = space.bl_corner.y;
    info.space_zs = space.bl_corner.z;
    info.space_bx = space.box.x;
    info.space_by = space.box.y;
    info.space_bz = space.box.z;
    info.tol_x = (Length)(delta * space.box.x);
    info.tol_y = (Length)(delta * space.box.y);
    info.tol_z = (Length)(delta * space.box.z);

    Length xl = space.bl_corner.x, xh = xl + space.box.x;
    Length yl = space.bl_corner.y, yh = yl + space.box.y;
    Length zl = space.bl_corner.z, zh = zl + space.box.z;
    info.xl_wall = (xl <= info.tol_x);
    info.yl_wall = (yl <= info.tol_y);
    info.zl_wall = (zl <= info.tol_z);
    info.xh_wall = (bin_box_.x - xh <= info.tol_x);
    info.yh_wall = (bin_box_.y - yh <= info.tol_y);
    info.zh_wall = (bin_box_.z - zh <= info.tol_z);

    for (const Node::PlacedBlock& pb: placed_blocks) {
        const Block& pb_block = blocks_[bin_type_id][pb.block_id];
        Length pb_xl = pb.bl_corner.x, pb_xh = pb_xl + pb_block.box.x;
        Length pb_yl = pb.bl_corner.y, pb_yh = pb_yl + pb_block.box.y;
        Length pb_zl = pb.bl_corner.z, pb_zh = pb_zl + pb_block.box.z;

        if (std::abs(pb_xh - xl) <= info.tol_x) {
            Length lo1 = std::max((Length)0, pb_yl - yl);
            Length hi1 = std::min(space.box.y, pb_yh - yl);
            Length lo2 = std::max((Length)0, pb_zl - zl);
            Length hi2 = std::min(space.box.z, pb_zh - zl);
            if (lo1 < hi1 && lo2 < hi2)
                info.xl_neighbors.push_back({lo1, hi1, lo2, hi2, pb_xh});
        }
        if (std::abs(pb_xl - xh) <= info.tol_x) {
            Length lo1 = std::max((Length)0, pb_yl - yl);
            Length hi1 = std::min(space.box.y, pb_yh - yl);
            Length lo2 = std::max((Length)0, pb_zl - zl);
            Length hi2 = std::min(space.box.z, pb_zh - zl);
            if (lo1 < hi1 && lo2 < hi2)
                info.xh_neighbors.push_back({lo1, hi1, lo2, hi2, pb_xl});
        }
        if (std::abs(pb_yh - yl) <= info.tol_y) {
            Length lo1 = std::max((Length)0, pb_xl - xl);
            Length hi1 = std::min(space.box.x, pb_xh - xl);
            Length lo2 = std::max((Length)0, pb_zl - zl);
            Length hi2 = std::min(space.box.z, pb_zh - zl);
            if (lo1 < hi1 && lo2 < hi2)
                info.yl_neighbors.push_back({lo1, hi1, lo2, hi2, pb_yh});
        }
        if (std::abs(pb_yl - yh) <= info.tol_y) {
            Length lo1 = std::max((Length)0, pb_xl - xl);
            Length hi1 = std::min(space.box.x, pb_xh - xl);
            Length lo2 = std::max((Length)0, pb_zl - zl);
            Length hi2 = std::min(space.box.z, pb_zh - zl);
            if (lo1 < hi1 && lo2 < hi2)
                info.yh_neighbors.push_back({lo1, hi1, lo2, hi2, pb_yl});
        }
        if (std::abs(pb_zh - zl) <= info.tol_z) {
            Length lo1 = std::max((Length)0, pb_xl - xl);
            Length hi1 = std::min(space.box.x, pb_xh - xl);
            Length lo2 = std::max((Length)0, pb_yl - yl);
            Length hi2 = std::min(space.box.y, pb_yh - yl);
            if (lo1 < hi1 && lo2 < hi2)
                info.zl_neighbors.push_back({lo1, hi1, lo2, hi2, pb_zh});
        }
        if (std::abs(pb_zl - zh) <= info.tol_z) {
            Length lo1 = std::max((Length)0, pb_xl - xl);
            Length hi1 = std::min(space.box.x, pb_xh - xl);
            Length lo2 = std::max((Length)0, pb_yl - yl);
            Length hi2 = std::min(space.box.y, pb_yh - yl);
            if (lo1 < hi1 && lo2 < hi2)
                info.zh_neighbors.push_back({lo1, hi1, lo2, hi2, pb_zl});
        }
    }
    return info;
}

double BranchingSchemeMaximalSpaces::compute_relative_contact_area(
        const SpaceContactInfo& info,
        const Block& block,
        Point bl_corner,
        double delta) const
{
    // Block position relative to the space origin.
    Length rel_x = bl_corner.x - info.space_xs;
    Length rel_y = bl_corner.y - info.space_ys;
    Length rel_z = bl_corner.z - info.space_zs;
    // Second-filter tolerances based on block dimensions.
    Length btol_x = (Length)(delta * block.box.x);
    Length btol_y = (Length)(delta * block.box.y);
    Length btol_z = (Length)(delta * block.box.z);
    // Absolute face positions of the block.
    Length block_xl = bl_corner.x;
    Length block_xh = bl_corner.x + block.box.x;
    Length block_yl = bl_corner.y;
    Length block_yh = bl_corner.y + block.box.y;
    Length block_zl = bl_corner.z;
    Length block_zh = bl_corner.z + block.box.z;

    // The contacts of a face are counted at most once: with the tolerance, a
    // wall and a neighbor, or two neighbors, may both be in contact with the
    // same part of the face. If the face is in contact with a wall, it is in
    // contact over its whole area; otherwise, the contact of the face is the
    // sum of the contacts with its neighbors, at most its area. Thus, the
    // relative contact area is at most 1.
    Volume contact = 0;

    // XL face (block's -x face touching space's -x side)
    if (info.xl_wall && std::abs(block_xl - info.space_xs) <= btol_x) {
        contact += block.box.y * block.box.z;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.xl_neighbors) {
            if (std::abs(block_xl - nb.orthogonal_pos) > btol_x)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_y + block.box.y, nb.hi1) - std::max(rel_y, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_z + block.box.z, nb.hi2) - std::max(rel_z, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.y * block.box.z);
    }
    // XH face (block's +x face touching space's +x side)
    if (info.xh_wall && std::abs(block_xh - (info.space_xs + info.space_bx)) <= btol_x) {
        contact += block.box.y * block.box.z;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.xh_neighbors) {
            if (std::abs(block_xh - nb.orthogonal_pos) > btol_x)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_y + block.box.y, nb.hi1) - std::max(rel_y, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_z + block.box.z, nb.hi2) - std::max(rel_z, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.y * block.box.z);
    }
    // YL face
    if (info.yl_wall && std::abs(block_yl - info.space_ys) <= btol_y) {
        contact += block.box.x * block.box.z;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.yl_neighbors) {
            if (std::abs(block_yl - nb.orthogonal_pos) > btol_y)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_x + block.box.x, nb.hi1) - std::max(rel_x, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_z + block.box.z, nb.hi2) - std::max(rel_z, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.x * block.box.z);
    }
    // YH face
    if (info.yh_wall && std::abs(block_yh - (info.space_ys + info.space_by)) <= btol_y) {
        contact += block.box.x * block.box.z;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.yh_neighbors) {
            if (std::abs(block_yh - nb.orthogonal_pos) > btol_y)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_x + block.box.x, nb.hi1) - std::max(rel_x, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_z + block.box.z, nb.hi2) - std::max(rel_z, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.x * block.box.z);
    }
    // ZL face
    if (info.zl_wall && std::abs(block_zl - info.space_zs) <= btol_z) {
        contact += block.box.x * block.box.y;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.zl_neighbors) {
            if (std::abs(block_zl - nb.orthogonal_pos) > btol_z)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_x + block.box.x, nb.hi1) - std::max(rel_x, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_y + block.box.y, nb.hi2) - std::max(rel_y, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.x * block.box.y);
    }
    // ZH face
    if (info.zh_wall && std::abs(block_zh - (info.space_zs + info.space_bz)) <= btol_z) {
        contact += block.box.x * block.box.y;
    } else {
        Volume face_contact = 0;
        for (const SpaceContactInfo::Neighbor& nb: info.zh_neighbors) {
            if (std::abs(block_zh - nb.orthogonal_pos) > btol_z)
                continue;
            Length ov1 = std::max((Length)0, std::min(rel_x + block.box.x, nb.hi1) - std::max(rel_x, nb.lo1));
            Length ov2 = std::max((Length)0, std::min(rel_y + block.box.y, nb.hi2) - std::max(rel_y, nb.lo2));
            face_contact += ov1 * ov2;
        }
        contact += (std::min)(face_contact, (Volume)block.box.x * block.box.y);
    }
    double block_surface_area = 2.0 * (
        (double)block.box.x * block.box.y
        + (double)block.box.x * block.box.z
        + (double)block.box.y * block.box.z);
    return (double)contact / block_surface_area;
}

void BranchingSchemeMaximalSpaces::apply_insertion(
        Node& node,
        const Insertion& insertion) const
{
    node.id = node_id_++;

    BinTypeId bin_type_id = instance_.bin_type_id(0);
    const Block& block = blocks_[bin_type_id][insertion.block_id];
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
    for (const auto& item_copy: block.item_copies) {
        node.item_number_of_copies[item_copy.first] += item_copy.second;
        node.item_number_of_copies_hash += item_copies_hash_keys_.increment(
                item_copy.first,
                item_copy.second);
    }
    node.item_volume += block.item_volume;
    node.block_volume += block.box.volume();
    node.weight += block.weight;
    node.number_of_items += (ItemPos)block.items.size();
    node.number_of_blocks++;

    Node::PlacedBlock current_pb;
    current_pb.block_id = insertion.block_id;
    current_pb.bl_corner = insertion.bl_corner;
    node.placed_blocks.push_back(std::move(current_pb));

    // Filter valid_block_ids: remove blocks that no longer have sufficient
    // item copies available after this placement, or which would exceed the
    // capacity of a resource which is not penalized. The consumptions only
    // increase, so such a block can't be placed anymore.
    // Without resources which are not penalized, only the numbers of copies
    // of the item types of the inserted block can make blocks invalid: these
    // blocks are found without checking all the valid blocks (see
    // 'InvalidBlocks').
    {
        const std::vector<Block>& bin_blocks = blocks_[bin_type_id];
        if (!has_hard_resources_) {
            for (const auto& item_copy: block.item_copies) {
                invalid_blocks_.mark_item_type(
                        item_copy.first,
                        instance_.item_type(item_copy.first).copies
                        - node.item_number_of_copies[item_copy.first]);
            }
        }
        ItemPos block_idx = 0;
        while ((has_hard_resources_ || invalid_blocks_.has_marked_blocks())
                && block_idx < (ItemPos)node.valid_block_ids.size()) {
            const Block& candidate = bin_blocks[node.valid_block_ids[block_idx]];
            bool feasible = true;
            if (!has_hard_resources_) {
                feasible = !invalid_blocks_.marked(node.valid_block_ids[block_idx]);
            } else {
                for (const auto& item_copy: candidate.item_copies) {
                    if (node.item_number_of_copies[item_copy.first] + item_copy.second
                            > instance_.item_type(item_copy.first).copies) {
                        feasible = false;
                        break;
                    }
                }
                if (feasible && !block_resource_feasible(node, candidate))
                    feasible = false;
            }
            if (!feasible) {
                node.valid_block_ids[block_idx] = node.valid_block_ids.back();
                node.valid_block_ids.pop_back();
            } else {
                ++block_idx;
            }
        }
        invalid_blocks_.clear();
    }

    cut_spaces(node.empty_spaces, insertion.bl_corner, block.box);
    // Remove spaces that have no fitting block in the updated valid_block_ids.
    {
        const std::vector<Block>& bin_blocks = blocks_[bin_type_id];
        ItemPos space_idx = 0;
        while (space_idx < (ItemPos)node.empty_spaces.size()) {
            bool has_fitting_block = false;
            for (ItemPos block_id: node.valid_block_ids) {
                const Block& candidate = bin_blocks[block_id];
                if (candidate.box.x <= node.empty_spaces[space_idx].box.x
                        && candidate.box.y <= node.empty_spaces[space_idx].box.y
                        && candidate.box.z <= node.empty_spaces[space_idx].box.z) {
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
}

bool BranchingSchemeMaximalSpaces::better(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance().objective()) {
    case Objective::Knapsack: {
        return node_2->greedy_value < node_1->greedy_value;
    } case Objective::Feasibility: {
        return node_2->greedy_value < node_1->greedy_value;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "Branching scheme 'box::BranchingScheme' "
            << "does not support objective '" << instance().objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

bool BranchingSchemeMaximalSpaces::bound(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance().objective()) {
    case Objective::Knapsack: {
        if (leaf(node_2))
            return true;
        return false;
    } case Objective::Feasibility: {
        if (leaf(node_2))
            return true;
        return false;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "Branching scheme 'box::BranchingSchemeMaximalSpaces' "
            << "does not support objective '" << instance().objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

Solution BranchingSchemeMaximalSpaces::to_solution(const std::shared_ptr<Node>& node_orig) const
{
    Node greedy_node = *node_orig;
    while (true) {
        Insertion insertion = best_insertion(greedy_node);
        if (insertion.block_id == -1)
            break;
        apply_insertion(greedy_node, insertion);
    }
    return node_to_solution(greedy_node);
}

Solution BranchingSchemeMaximalSpaces::node_to_solution(const Node& node) const
{
    SolutionBuilder solution_builder(instance_);
    BinTypeId bin_type_id = instance_.bin_type_id(0);
    BinPos bin_pos = solution_builder.add_bin(bin_type_id, 1);
    for (const Node::PlacedBlock& pb: node.placed_blocks) {
        const Block& block = blocks_[bin_type_id][pb.block_id];
        for (const SolutionItem& solution_item: block.items) {
            Point item_bl_corner;
            item_bl_corner.x = pb.bl_corner.x + solution_item.bl_corner.x;
            item_bl_corner.y = pb.bl_corner.y + solution_item.bl_corner.y;
            item_bl_corner.z = pb.bl_corner.z + solution_item.bl_corner.z;
            solution_builder.add_item(
                bin_pos,
                solution_item.item_type_id,
                item_bl_corner,
                solution_item.rotation);
        }
    }

    return solution_builder.build();
}

Profit BranchingSchemeMaximalSpaces::compute_guide_greedy(const Node& node) const
{
    Node greedy_node = node;
    while (true) {
        Insertion insertion = best_insertion(greedy_node);
        if (insertion.block_id == -1)
            break;
        apply_insertion(greedy_node, insertion);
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
    if (new_solution_callback_)
        new_solution_callback_(node_to_solution(node), label);
}

std::shared_ptr<BranchingSchemeMaximalSpaces::Node> BranchingSchemeMaximalSpaces::next_child(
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
    //std::cout << "greedy_value " << node->greedy_value << std::endl;

    return node;
}

////////////////////////////////////////////////////////////////////////////////
//////////////////////////////// Static helpers /////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

bool BranchingSchemeMaximalSpaces::overlaps(
        const EmptySpace& space,
        Point bl_corner,
        const Box& block_box)
{
    return bl_corner.x < space.xe() && bl_corner.x + block_box.x > space.xs()
        && bl_corner.y < space.ye() && bl_corner.y + block_box.y > space.ys()
        && bl_corner.z < space.ze() && bl_corner.z + block_box.z > space.zs();
}

void BranchingSchemeMaximalSpaces::add_empty_space(
        std::vector<EmptySpace>& spaces,
        const EmptySpace& new_space)
{
    if (new_space.box.x == 0 || new_space.box.y == 0 || new_space.box.z == 0)
        return;
    for (const EmptySpace& existing: spaces)
        if (existing.contains(new_space))
            return;
    spaces.push_back(new_space);
}

void BranchingSchemeMaximalSpaces::cut_spaces(
        std::vector<EmptySpace>& spaces,
        Point bl_corner,
        const Box& block_box)
{
    for (ItemPos i = 0; i < (ItemPos)spaces.size(); ) {
        if (!overlaps(spaces[i], bl_corner, block_box)) {
            ++i;
            continue;
        }
        // Copy the overlapping space, then remove it with O(1) swap.
        EmptySpace space = spaces[i];
        spaces[i] = spaces.back();
        spaces.pop_back();

        // Generate up to 6 maximal sub-spaces (one per face of the block).
        // Each sub-space spans the full extent of the parent space in the two
        // dimensions perpendicular to the cut direction.

        // Back (x-)
        if (bl_corner.x > space.xs()) {
            EmptySpace sub;
            sub.bl_corner.x = space.bl_corner.x;
            sub.bl_corner.y = space.bl_corner.y;
            sub.bl_corner.z = space.bl_corner.z;
            sub.box.x = bl_corner.x - space.bl_corner.x;
            sub.box.y = space.box.y;
            sub.box.z = space.box.z;
            add_empty_space(spaces, sub);
        }
        // Front (x+)
        if (bl_corner.x + block_box.x < space.xe()) {
            EmptySpace sub;
            sub.bl_corner.x = bl_corner.x + block_box.x;
            sub.bl_corner.y = space.bl_corner.y;
            sub.bl_corner.z = space.bl_corner.z;
            sub.box.x = space.xe() - (bl_corner.x + block_box.x);
            sub.box.y = space.box.y;
            sub.box.z = space.box.z;
            add_empty_space(spaces, sub);
        }
        // Right (y-)
        if (bl_corner.y > space.ys()) {
            EmptySpace sub;
            sub.bl_corner.x = space.bl_corner.x;
            sub.bl_corner.y = space.bl_corner.y;
            sub.bl_corner.z = space.bl_corner.z;
            sub.box.x = space.box.x;
            sub.box.y = bl_corner.y - space.bl_corner.y;
            sub.box.z = space.box.z;
            add_empty_space(spaces, sub);
        }
        // Left (y+)
        if (bl_corner.y + block_box.y < space.ye()) {
            EmptySpace sub;
            sub.bl_corner.x = space.bl_corner.x;
            sub.bl_corner.y = bl_corner.y + block_box.y;
            sub.bl_corner.z = space.bl_corner.z;
            sub.box.x = space.box.x;
            sub.box.y = space.ye() - (bl_corner.y + block_box.y);
            sub.box.z = space.box.z;
            add_empty_space(spaces, sub);
        }
        // Bottom (z-)
        if (bl_corner.z > space.zs()) {
            EmptySpace sub;
            sub.bl_corner.x = space.bl_corner.x;
            sub.bl_corner.y = space.bl_corner.y;
            sub.bl_corner.z = space.bl_corner.z;
            sub.box.x = space.box.x;
            sub.box.y = space.box.y;
            sub.box.z = bl_corner.z - space.bl_corner.z;
            add_empty_space(spaces, sub);
        }
        // Top (z+)
        if (bl_corner.z + block_box.z < space.ze()) {
            EmptySpace sub;
            sub.bl_corner.x = space.bl_corner.x;
            sub.bl_corner.y = space.bl_corner.y;
            sub.bl_corner.z = bl_corner.z + block_box.z;
            sub.box.x = space.box.x;
            sub.box.y = space.box.y;
            sub.box.z = space.ze() - (bl_corner.z + block_box.z);
            add_empty_space(spaces, sub);
        }
        // Do not increment i: the element swapped into position i must be checked.
    }
}

////////////////////////////////////////////////////////////////////////////////
///////////////////////// tree_search_maximal_spaces ///////////////////////////
////////////////////////////////////////////////////////////////////////////////

const packingsolver::box::TreeSearchMaximalSpacesOutput packingsolver::box::tree_search_maximal_spaces(
        const Instance& instance,
        const TreeSearchMaximalSpacesParameters& parameters)
{
    if (instance.objective() == Objective::BinPacking
            || instance.objective() == Objective::BinPackingWithLeftovers
            || instance.objective() == Objective::OpenDimensionX
            || instance.objective() == Objective::OpenDimensionY
            || instance.objective() == Objective::OpenDimensionZ) {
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

    MaxReachableLengths max_reachable_lengths = compute_max_reachable_lengths(instance);
    optimizationtools::Timer blocks_timer = parameters.timer;
    blocks_timer.add_end_boolean(&algorithm_formatter.end_boolean());
    const std::vector<std::vector<Block>>* blocks = instance.get_blocks(blocks_timer);
    if (blocks == nullptr) {
        algorithm_formatter.end();
        return output;
    }
    const std::vector<std::vector<Block>>& all_blocks = *blocks;

    std::vector<BranchingSchemeMaximalSpaces> branching_schemes;
    std::vector<treesearchsolver::IterativeBeamSearchParameters<BranchingSchemeMaximalSpaces>> ibs_parameters_list;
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
    {
        BranchingSchemeMaximalSpaces::Parameters branching_scheme_parameters;
        branching_schemes.push_back(BranchingSchemeMaximalSpaces(instance, all_blocks, max_reachable_lengths, branching_scheme_parameters));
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

    std::vector<std::thread> threads;
    std::forward_list<std::exception_ptr> exception_ptr_list;
    for (Counter scheme_idx = 0; scheme_idx < (Counter)branching_schemes.size(); ++scheme_idx) {
        AlgorithmFormatter* scheme_algorithm_formatter = (deterministic)?
            local_algorithm_formatters[(size_t)scheme_idx].get():
            &algorithm_formatter;
        // The solutions seen by the branching scheme which are not nodes of
        // the search (see 'BranchingSchemeMaximalSpaces::
        // set_new_solution_callback'), made stable as the solutions of the
        // search below.
        branching_schemes[scheme_idx].set_new_solution_callback(
                [scheme_algorithm_formatter](
                    const Solution& solution,
                    const std::string& label)
                {
                    Solution stable_solution = remove_unbalanced_items(
                            drop_items(solution));
                    scheme_algorithm_formatter->update_solution(stable_solution, label);
                });
        ibs_parameters_list[scheme_idx].new_solution_callback
            = [&instance, scheme_algorithm_formatter, &branching_schemes, scheme_idx](
                    const treesearchsolver::Output<BranchingSchemeMaximalSpaces>& tss_output)
            {
                const treesearchsolver::IterativeBeamSearchOutput<BranchingSchemeMaximalSpaces>& tssibs_output
                    = static_cast<const treesearchsolver::IterativeBeamSearchOutput<BranchingSchemeMaximalSpaces>&>(tss_output);
                Solution solution = branching_schemes[scheme_idx].to_solution(
                        tssibs_output.solution_pool.best());
                // The search doesn't model the static stability and the
                // maximum weights above: let the items of the bins which
                // don't satisfy them fall, then remove the items which still
                // can't be balanced. The bounds below are computed from the
                // solution of the search.
                Solution stable_solution = remove_unbalanced_items(
                        drop_items(solution));
                std::stringstream ss;
                ss << "n " << tssibs_output.maximum_size_of_the_queue;
                scheme_algorithm_formatter->update_solution(stable_solution, ss.str());

                if (tssibs_output.optimal) {
                    // 'Solution::operator<' always ranks a feasible solution
                    // above an infeasible one, regardless of objective, so
                    // 'solution_pool.best()' can only be infeasible here if
                    // no feasible solution was found anywhere in this
                    // now-exhaustive search: a genuine infeasibility proof,
                    // independent of objective. The search doesn't model
                    // the static stability and the feasibility callback, so
                    // it only proves the infeasibility without them, and
                    // the value of its best solution is a bound even if
                    // they make it infeasible.
                    Output bounds(instance);
                    if (!solution.feasible_without_unmodeled_constraints()) {
                        // For every non-Knapsack objective (Feasibility
                        // included), 'copies_min' defaults to 'copies', so
                        // this already subsumes "not everything got packed"
                        // - no separate 'full()' check needed.
                        bounds.is_proven_infeasible = true;
                    } else if (solution.instance().objective() == packingsolver::Objective::Knapsack) {
                        bounds.knapsack_bound
                            = solution.profit();
                    }
                    scheme_algorithm_formatter->update_bounds(bounds, ss.str());
                }
            };
        exception_ptr_list.push_front(std::exception_ptr());
        if (parameters.optimization_mode != OptimizationMode::NotAnytimeSequential) {
            threads.push_back(std::thread(
                        wrapper<decltype(&treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>), treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>>,
                        std::ref(exception_ptr_list.front()),
                        std::ref(branching_schemes[scheme_idx]),
                        ibs_parameters_list[scheme_idx]));
        } else {
            try {
                treesearchsolver::iterative_beam_search<BranchingSchemeMaximalSpaces>(
                        branching_schemes[scheme_idx],
                        ibs_parameters_list[scheme_idx]);
            } catch (...) {
                exception_ptr_list.front() = std::current_exception();
            }
        }
    }
    for (Counter thread_idx = 0; thread_idx < (Counter)threads.size(); ++thread_idx)
        threads[thread_idx].join();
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
