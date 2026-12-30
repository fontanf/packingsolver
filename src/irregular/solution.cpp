#include "packingsolver/irregular/solution.hpp"

#include "irregular/leftover.hpp"

#include "shape/boolean_operations.hpp"
#include "shape/intersection_tree.hpp"

#include "optimizationtools/utils/utils.hpp"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>

using namespace packingsolver;
using namespace packingsolver::irregular;

std::ostream& packingsolver::irregular::operator<<(
        std::ostream &os, const SolutionItem& item)
{
    os
        << " item_type_id " << item.item_type_id
        << " l " << item.bl_corner.x
        << " b " << item.bl_corner.y
        << " angle " << item.angle
        ;
    return os;
}

void Solution::update_indicators(
        BinPos bin_pos)
{
    SolutionBin& bin = bins_[bin_pos];
    const BinType& bin_type = instance().bin_type(bin.bin_type_id);

    bin_copies_[bin.bin_type_id] += bin.copies;
    number_of_bins_ += bin.copies;
    bin_cost_ += bin.copies * bin_type.cost;
    bin_area_ += bin.copies * bin_type.area_orig;
    bin.resource_consumption.assign(bin_type.number_of_resources(), 0.0);
    AxisAlignedBoundingBox bin_aabb = bin_type.shape_orig.compute_min_max();

    // Number of copies of each item type already placed in this bin, so
    // far, at the point each item below is processed - needed to look up
    // the correct entry of a per-copy resource consumption schedule.
    std::vector<ItemPos> item_type_copies_in_bin(instance().number_of_item_types(), 0);
    Staircase staircase;
    for (const SolutionItem& item: bin.items) {
        const ItemType& item_type = instance().item_type(item.item_type_id);

        bin.item_area += item_type.area_orig;

        item_area_ += bin.copies * item_type.area_orig;
        item_profit_ += bin.copies * item_type.profit;
        number_of_items_ += bin.copies;
        item_copies_[item.item_type_id] += bin.copies;

        AxisAlignedBoundingBox aabb = item_type.compute_min_max(item.angle, item.mirror);
        bin.x_min = std::min(bin.x_min, item.bl_corner.x + aabb.x_min);
        bin.y_min = std::min(bin.y_min, item.bl_corner.y + aabb.y_min);
        bin.x_max = std::max(bin.x_max, item.bl_corner.x + aabb.x_max);
        bin.y_max = std::max(bin.y_max, item.bl_corner.y + aabb.y_max);

        AxisAlignedBoundingBox item_aabb;
        item_aabb.x_min = item.bl_corner.x + aabb.x_min;
        item_aabb.y_min = item.bl_corner.y + aabb.y_min;
        item_aabb.x_max = item.bl_corner.x + aabb.x_max;
        item_aabb.y_max = item.bl_corner.y + aabb.y_max;
        staircase.add_item(
                instance().parameters().leftover_mode,
                bin_type.aabb_orig,
                item_aabb);

        // Update bin.resource_consumption.
        for (const ItemResourceConsumption& consumption: item_type.resources[bin.bin_type_id]) {
            ResourceId resource_id = consumption.resource_id;
            const Resource& resource = bin_type.resource(resource_id);
            const std::vector<double>& schedule = resource.item_consumptions[consumption.consumption_pos].second;
            double previous_consumption = bin.resource_consumption[resource_id];
            bin.resource_consumption[resource_id]
                += schedule_consumption(
                        schedule,
                        item_type_copies_in_bin[item.item_type_id]);
            if (strictly_greater_resource(bin.resource_consumption[resource_id], resource.capacity, resource.tolerance)) {
                if (resource.penalize) {
                    // Charge the penalty only once per bin, the first time
                    // consumption crosses the capacity (it never decreases
                    // afterwards, so this check would otherwise keep firing
                    // for every subsequent item added to the same bin).
                    if (!strictly_greater_resource(previous_consumption, resource.capacity, resource.tolerance))
                        this->item_profit_ -= resource.penalty;
                } else {
                    this->resource_feasible_ = false;
                }
            }
        }
        ++item_type_copies_in_bin[item.item_type_id];
    }

    if (bin.items.empty()) {
        bin.leftover_value = leftover_value(
                instance().parameters().leftover_value_type,
                bin_type.aabb_orig);
    } else {
        AxisAlignedBoundingBox items_aabb;
        items_aabb.x_min = bin.x_min;
        items_aabb.y_min = bin.y_min;
        items_aabb.x_max = bin.x_max;
        items_aabb.y_max = bin.y_max;
        bin.leftover_value = (leftover_mode_staircase(instance().parameters().leftover_mode))?
            staircase.value(
                    instance().parameters().leftover_value_type,
                    bin_type.aabb_orig):
            leftover_value(
                    instance().parameters().leftover_value_type,
                    instance().parameters().leftover_mode,
                    bin_type.aabb_orig,
                    items_aabb);
    }
    bin.staircase_leftover_value = staircase.leftover_value(bin_type.aabb_orig);
    leftover_value_loss_ += bin.copies
        * (leftover_value(instance().parameters().leftover_value_type, bin_type.aabb_orig)
                - bin.leftover_value);
    net_cost_ += bin.copies * (
            bin_type.cost
            - instance().leftover_refund(bin.bin_type_id, bin.leftover_value));
    staircase_dominated_area_ += bin.copies
        * ((bin_type.aabb_orig.x_max - bin_type.aabb_orig.x_min)
                * (bin_type.aabb_orig.y_max - bin_type.aabb_orig.y_min)
                - bin.staircase_leftover_value);

    // x_min_/y_min_/x_max_/y_max_ and the leftover value track the last bin only.
    if (bin_pos == (BinPos)bins_.size() - 1) {
        staircase_leftover_value_ = bin.staircase_leftover_value;
        if (bin.items.empty()) {
            x_min_ = bin_aabb.x_max;
            y_min_ = bin_aabb.y_max;
            x_max_ = bin_aabb.x_min;
            y_max_ = bin_aabb.y_min;
        } else {
            x_min_ = bin.x_min;
            y_min_ = bin.y_min;
            x_max_ = bin.x_max;
            y_max_ = bin.y_max;
            leftover_value_orig_ = bin.leftover_value;
            AxisAlignedBoundingBox items_aabb;
            items_aabb.x_min = bin.x_min;
            items_aabb.y_min = bin.y_min;
            items_aabb.x_max = bin.x_max;
            items_aabb.y_max = bin.y_max;
            leftover_area_ = (leftover_mode_staircase(instance().parameters().leftover_mode))?
                bin.staircase_leftover_value:
                irregular::leftover_area(
                    instance().parameters().leftover_mode,
                    bin_type.aabb_orig,
                    items_aabb);
            // A value of type 'LeftoverValueType::Depth' scales as a length
            // to the power 3, a squared area as a length to the power 4.
            double scale_value = instance().parameters().scale_value;
            leftover_value_scaled_ = leftover_value_orig_
                * scale_value * scale_value * scale_value;
            if (instance().parameters().leftover_value_type == LeftoverValueType::SquaredArea)
                leftover_value_scaled_ *= scale_value;
        }
    }

    // Update number_of_infeasible_bin_copies_min_: the mandatory bins of the
    // variable-sized bin packing objectives.
    this->number_of_infeasible_bin_copies_min_ = 0;
    if (is_variable_sized_bin_packing(instance().objective())) {
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance().number_of_bin_types();
                ++bin_type_id) {
            if (bin_copies_[bin_type_id] < instance().bin_type(bin_type_id).copies_min)
                this->number_of_infeasible_bin_copies_min_++;
        }
    }

    // Update number_of_infeasible_item_copies_min_ and item_copies_feasible_.
    this->number_of_infeasible_item_copies_min_ = 0;
    this->item_copies_feasible_ = true;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance().number_of_item_types();
            ++item_type_id) {
        if (item_copies_[item_type_id] < instance().item_type(item_type_id).copies_min)
            this->number_of_infeasible_item_copies_min_++;
        if (item_copies_[item_type_id] > instance().item_type(item_type_id).copies)
            this->item_copies_feasible_ = false;
    }

    // Feasibility callback.
    FeasibilityCallbackResult callback_result = instance().feasibility_callback()(*this);
    callback_feasible_ = callback_result.feasible;
    callback_resources_ = std::move(callback_result.resources);
    feasible_ = item_copies_feasible_
        && callback_feasible_
        && resource_feasible_
        && (number_of_infeasible_item_copies_min_ == 0)
        && (number_of_infeasible_bin_copies_min_ == 0);
}

void Solution::append_bin(
        const Solution& solution,
        BinPos bin_pos,
        BinPos copies,
        const std::vector<BinTypeId>& bin_type_ids,
        const std::vector<ItemTypeId>& item_type_ids)
{
    // Check bin_pos.
    if (bin_pos >= solution.number_of_different_bins()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_pos'; "
                "bin_pos: " + std::to_string(bin_pos) + "; "
                "solution.number_of_different_bins(): " + std::to_string(solution.number_of_different_bins()) + ".");
    }

    BinTypeId bin_type_id = (bin_type_ids.empty())?
        solution.bins_[bin_pos].bin_type_id:
        bin_type_ids[solution.bins_[bin_pos].bin_type_id];
    SolutionBin bin;
    bin.bin_type_id = bin_type_id;
    bin.copies = copies;
    for (SolutionItem item: solution.bins_[bin_pos].items) {
        item.item_type_id = (item_type_ids.empty())?
            item.item_type_id:
            item_type_ids[item.item_type_id];
        bin.items.push_back(item);
    }
    bins_.push_back(bin);
    update_indicators(bins_.size() - 1);
}

void Solution::append_bins(
        const Solution& solution,
        const std::vector<BinTypeId>& bin_type_ids,
        const std::vector<ItemTypeId>& item_type_ids)
{
    for (BinPos i_pos = 0; i_pos < (BinPos)solution.bins_.size(); ++i_pos) {
        const SolutionBin& bin = solution.bins_[i_pos];
        append_bin(solution, i_pos, bin.copies, bin_type_ids, item_type_ids);
    }
}

void Solution::append_empty_bin(
        BinTypeId bin_type_id,
        BinPos copies)
{
    SolutionBin bin;
    bin.bin_type_id = bin_type_id;
    bin.copies = copies;
    bins_.push_back(bin);
    update_indicators(bins_.size() - 1);
}

double Solution::density_x() const
{
    AreaDbl area = bin_area();
    if (number_of_different_bins() > 0) {
        BinTypeId bin_type_id = bins_.back().bin_type_id;
        const BinType& bin_type = instance().bin_type(bin_type_id);
        area -= bin_type.area_orig;
        area += x_max_ * (bin_type.aabb_orig.y_max - bin_type.aabb_orig.y_min);
    }
    return item_area() / area;
}

double Solution::density_y() const
{
    AreaDbl area = bin_area();
    if (number_of_different_bins() > 0) {
        BinTypeId bin_type_id = bins_.back().bin_type_id;
        const BinType& bin_type = instance().bin_type(bin_type_id);
        area -= bin_type.area_orig;
        area += y_max_ * (bin_type.aabb_orig.x_max - bin_type.aabb_orig.x_min);
    }
    return item_area() / area;
}

AreaDbl Solution::open_dimension_xy_area() const
{
    LengthDbl dx = this->x_max() - this->x_min();
    LengthDbl dy = this->y_max() - this->y_min();
    if (this->instance().parameters().open_dimension_xy_aspect_ratio <= 0) {
        return dx * dy;
    } else {
        return (std::max)(
                dx * dx * this->instance().parameters().open_dimension_xy_aspect_ratio,
                dy * dy / this->instance().parameters().open_dimension_xy_aspect_ratio);
    }
    return -1;
}

shape::ShapeWithHoles Solution::shape_scaled(
        BinPos bin_pos,
        ItemPos item_pos,
        ItemShapePos item_shape_pos,
        double scale_value) const
{
    const SolutionItem& solution_item = bins_[bin_pos].items[item_pos];
    shape::ShapeWithHoles swh = instance().item_shape_scaled(solution_item.item_type_id, item_shape_pos, solution_item.angle, solution_item.mirror);
    swh = scale_value * swh;
    swh.shift(
            this->instance().parameters().scale_value * solution_item.bl_corner.x,
            this->instance().parameters().scale_value * solution_item.bl_corner.y);
    return swh;
}

Solution::OverlappingItems Solution::compute_overlapping_items(
        BinPos bin_pos,
        const std::vector<double>* items_scale_values) const
{
    const SolutionBin& solution_bin = bins_[bin_pos];
    const BinType& bin_type = instance().bin_type(solution_bin.bin_type_id);

    enum ShapeType { Item, Border, Defect };

    struct TreeShapeInfo
    {
        ShapeType shape_type;
        ItemPos item_id = -1;
        Counter border_id = -1;
        DefectId defect_id = -1;
        ItemShapePos item_shape_pos = -1;
    };

    std::vector<TreeShapeInfo> shape_info_map;
    std::vector<shape::ShapeWithHoles> all_shapes;

    // Add border shapes (already in world coordinates).
    for (Counter border_pos = 0;
            border_pos < (Counter)bin_type.borders.size();
            ++border_pos) {
        TreeShapeInfo info;
        info.shape_type = ShapeType::Border;
        info.border_id = border_pos;
        shape_info_map.push_back(info);
        all_shapes.push_back(bin_type.borders[border_pos].shape_scaled);
    }

    // Add defect shapes (already in world coordinates).
    for (DefectId defect_pos = 0;
            defect_pos < (DefectId)bin_type.defects.size();
            ++defect_pos) {
        TreeShapeInfo info;
        info.shape_type = ShapeType::Defect;
        info.defect_id = defect_pos;
        shape_info_map.push_back(info);
        all_shapes.push_back(bin_type.defects[defect_pos].shape_scaled);
    }

    // Add item shapes transformed to world coordinates.
    for (ItemPos item_pos = 0;
            item_pos < (ItemPos)solution_bin.items.size();
            ++item_pos) {
        const SolutionItem& solution_item = solution_bin.items[item_pos];
        const ItemType& item_type = instance().item_type(solution_item.item_type_id);
        double item_scale = (items_scale_values != nullptr)? (*items_scale_values)[item_pos]: 1.0;
        if (equal(item_scale, 0.0))
            continue;
        for (ItemShapePos item_shape_pos = 0;
                item_shape_pos < (ItemShapePos)item_type.shapes.size();
                ++item_shape_pos) {
            TreeShapeInfo info;
            info.shape_type = ShapeType::Item;
            info.item_id = item_pos;
            info.item_shape_pos = item_shape_pos;
            shape_info_map.push_back(info);
            all_shapes.push_back(this->shape_scaled(bin_pos, item_pos, item_shape_pos, item_scale));
        }
    }

    shape::IntersectionTree tree(all_shapes, {}, {});
    std::vector<std::pair<shape::ShapePos, shape::ShapePos>> pairs =
            tree.compute_intersecting_shapes(true);

    // Use sets to deduplicate pairs at item level.
    OverlappingItems output;
    for (Counter pair_pos = 0; pair_pos < (Counter)pairs.size(); ++pair_pos) {
        TreeShapeInfo info_1 = shape_info_map[pairs[pair_pos].first];
        TreeShapeInfo info_2 = shape_info_map[pairs[pair_pos].second];

        // Skip pairs with no item involved.
        if (info_1.shape_type != ShapeType::Item && info_2.shape_type != ShapeType::Item)
            continue;

        // Ensure info_1 is always the item.
        if (info_2.shape_type == ShapeType::Item)
            std::swap(info_1, info_2);

        if (info_2.shape_type == ShapeType::Border) {
            output.item_border_pairs.push_back(std::make_pair(info_1.item_id, info_2.border_id));
        } else if (info_2.shape_type == ShapeType::Defect) {
            // An item shape can overlap the defects allowed by its quality
            // rule.
            const SolutionItem& solution_item = solution_bin.items[info_1.item_id];
            const ItemShape& item_shape = instance().item_type(solution_item.item_type_id).shapes[info_1.item_shape_pos];
            if (instance().can_contain(item_shape.quality_rule, bin_type.defects[info_2.defect_id].type))
                continue;
            output.item_defect_pairs.push_back(std::make_pair(info_1.item_id, info_2.defect_id));
        } else {
            // Both are items.
            if (info_1.item_id == info_2.item_id)
                continue;
            if (info_1.item_id > info_2.item_id)
                std::swap(info_1, info_2);
            output.item_item_pairs.push_back(std::make_pair(info_1.item_id, info_2.item_id));
        }
    }

    // Remove duplicates arising from multiple sub-shapes of the same item pair.
    std::sort(output.item_border_pairs.begin(), output.item_border_pairs.end());
    output.item_border_pairs.erase(
            std::unique(output.item_border_pairs.begin(), output.item_border_pairs.end()),
            output.item_border_pairs.end());

    std::sort(output.item_defect_pairs.begin(), output.item_defect_pairs.end());
    output.item_defect_pairs.erase(
            std::unique(output.item_defect_pairs.begin(), output.item_defect_pairs.end()),
            output.item_defect_pairs.end());

    std::sort(output.item_item_pairs.begin(), output.item_item_pairs.end());
    output.item_item_pairs.erase(
            std::unique(output.item_item_pairs.begin(), output.item_item_pairs.end()),
            output.item_item_pairs.end());

    // Check for items outside the bin.
    for (ItemPos item_pos = 0;
            item_pos < (ItemPos)solution_bin.items.size();
            ++item_pos) {
        const ItemType& item_type = instance().item_type(solution_bin.items[item_pos].item_type_id);
        bool outside = false;
        for (ItemShapePos item_shape_pos = 0;
                !outside && item_shape_pos < (ItemShapePos)item_type.shapes.size();
                ++item_shape_pos) {
            AxisAlignedBoundingBox item_aabb = this->shape_scaled(bin_pos, item_pos, item_shape_pos).shape.compute_min_max();
            if (shape::strictly_lesser(item_aabb.x_min, bin_type.aabb_scaled.x_min)
                    || shape::strictly_greater(item_aabb.x_max, bin_type.aabb_scaled.x_max)
                    || shape::strictly_lesser(item_aabb.y_min, bin_type.aabb_scaled.y_min)
                    || shape::strictly_greater(item_aabb.y_max, bin_type.aabb_scaled.y_max)) {
                outside = true;
            }
        }
        if (outside) {
            output.items_outside_bin.push_back(item_pos);
        }
    }

    return output;
}

double Solution::total_leftover_value() const
{
    double value = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance().number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance().bin_type(bin_type_id);
        value += bin_type.copies * leftover_value(
                instance().parameters().leftover_value_type,
                bin_type.aabb_orig);
    }
    return value - leftover_value_loss_;
}

AreaDbl Solution::total_staircase_leftover_value() const
{
    AreaDbl area = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance().number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance().bin_type(bin_type_id);
        area += bin_type.copies
            * (bin_type.aabb_orig.x_max - bin_type.aabb_orig.x_min)
            * (bin_type.aabb_orig.y_max - bin_type.aabb_orig.y_min);
    }
    return area - staircase_dominated_area_;
}

bool Solution::leftovers_better(const Solution& solution) const
{
    // The total leftover values of all the bins of the instance are compared
    // through the value lost in the used bins, with the tolerances of
    // 'Objective::BinPackingWithLeftovers'.
    LeftoverValueType leftover_value_type = instance().parameters().leftover_value_type;
    if (shape::strictly_lesser(
                leftover_value_length_2d(leftover_value_type, leftover_value_loss_),
                leftover_value_length_2d(leftover_value_type, solution.leftover_value_loss_))) {
        return true;
    }
    if (shape::strictly_lesser(
                leftover_value_length_2d(leftover_value_type, solution.leftover_value_loss_),
                leftover_value_length_2d(leftover_value_type, leftover_value_loss_))) {
        return false;
    }
    return shape::strictly_lesser(
            std::sqrt(staircase_dominated_area_),
            std::sqrt(solution.staircase_dominated_area_));
}

bool Solution::operator<(const Solution& solution) const
{
    // Check feasibility.
    if (!solution.feasible_)
        return false;
    if (!feasible_)
        return true;

    switch (instance().objective()) {
    case Objective::BinPacking: {
        return solution.number_of_bins() < number_of_bins();
    } case Objective::BinPackingWithLeftovers: {
        if (solution.number_of_bins() != number_of_bins())
            return solution.number_of_bins() < number_of_bins();
        // The leftover values are compared through their fourth roots (for
        // 'LeftoverValueType::SquaredArea') or their cube roots (for
        // 'LeftoverValueType::Depth'), and the areas through their square
        // roots, so that the tolerance applies to lengths.
        LeftoverValueType leftover_value_type = instance().parameters().leftover_value_type;
        if (shape::strictly_greater(
                    leftover_value_length_2d(leftover_value_type, solution.leftover_value_scaled()),
                    leftover_value_length_2d(leftover_value_type, leftover_value_scaled()))) {
            return true;
        }
        if (shape::strictly_greater(
                    leftover_value_length_2d(leftover_value_type, leftover_value_scaled()),
                    leftover_value_length_2d(leftover_value_type, solution.leftover_value_scaled()))) {
            return false;
        }
        // Tie-breaks: the staircase leftover value of the last bin, then, if
        // 'leftover_all_bins', the leftover value and the staircase leftover
        // value of all the bins, used or not, compared through the value lost
        // and the area dominated in the used bins, the values and the areas
        // of the bins being the same for both solutions.
        if (shape::strictly_greater(
                    std::sqrt(solution.staircase_leftover_value()),
                    std::sqrt(staircase_leftover_value()))) {
            return true;
        }
        if (shape::strictly_greater(
                    std::sqrt(staircase_leftover_value()),
                    std::sqrt(solution.staircase_leftover_value()))) {
            return false;
        }
        if (!instance().parameters().leftover_all_bins)
            return false;
        if (shape::strictly_lesser(
                    leftover_value_length_2d(leftover_value_type, solution.leftover_value_loss_),
                    leftover_value_length_2d(leftover_value_type, leftover_value_loss_))) {
            return true;
        }
        if (shape::strictly_lesser(
                    leftover_value_length_2d(leftover_value_type, leftover_value_loss_),
                    leftover_value_length_2d(leftover_value_type, solution.leftover_value_loss_))) {
            return false;
        }
        return shape::strictly_lesser(
                std::sqrt(solution.staircase_dominated_area_),
                std::sqrt(staircase_dominated_area_));
    } case Objective::OpenDimensionX: {
        return solution.x_max() < x_max();
    } case Objective::OpenDimensionY: {
        return solution.y_max() < y_max();
    } case Objective::OpenDimensionXY: {
        return solution.open_dimension_xy_area() < open_dimension_xy_area();
    } case Objective::Knapsack: {
        return strictly_greater_profit(solution.profit(), profit());
    } case Objective::Feasibility: {
        return strictly_greater_profit(solution.profit(), profit());
    } case Objective::VariableSizedBinPacking: {
        return strictly_lesser_cost(solution.cost(), cost());
    } case Objective::VariableSizedBinPackingWithLeftovers: {
        // The net cost: the cost of the bins minus the refunds of their
        // leftovers (see 'Instance::leftover_refund'), and then the staircase
        // leftover values.
        if (strictly_lesser_cost(solution.net_cost(), net_cost()))
            return true;
        if (strictly_lesser_cost(net_cost(), solution.net_cost()))
            return false;
        return shape::strictly_lesser(
                std::sqrt(solution.staircase_dominated_area_),
                std::sqrt(staircase_dominated_area_));
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "solution irregular::Solution does not support objective \""
            << instance().objective() << "\"";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

void Solution::write(
        const std::string& certificate_path) const
{
    if (certificate_path.empty())
        return;
    std::ofstream file{certificate_path};
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + certificate_path + "\".");
    }
    write(file);
}

void Solution::write(
        std::ostream& os) const
{
    nlohmann::json json;
    for (BinPos bin_pos = 0; bin_pos < number_of_different_bins(); ++bin_pos) {
        const SolutionBin& bin = bins_[bin_pos];
        const BinType& bin_type = instance().bin_type(bin.bin_type_id);
        json["bins"][bin_pos]["copies"] = bin.copies;
        json["bins"][bin_pos]["id"] = bin.bin_type_id;
        // Bin shape.
        // For open-dimension objectives, only the used part of the bin in the
        // open dimension(s) is written, instead of the full input bin.
        Shape bin_shape = bin_type.shape_orig;
        if ((instance().objective() == Objective::OpenDimensionX
                || instance().objective() == Objective::OpenDimensionY
                || instance().objective() == Objective::OpenDimensionXY)
                && !bin.items.empty()) {
            AxisAlignedBoundingBox restricting_aabb = bin_type.aabb_orig;
            if (instance().objective() == Objective::OpenDimensionX
                    || instance().objective() == Objective::OpenDimensionXY) {
                restricting_aabb.x_max = bin.x_max;
            }
            if (instance().objective() == Objective::OpenDimensionY
                    || instance().objective() == Objective::OpenDimensionXY) {
                restricting_aabb.y_max = bin.y_max;
            }
            const Shape restricting_rect = shape::build_rectangle(restricting_aabb);
            const shape::MultiShapeWithHoles intersection = shape::compute_intersection(
                    {{bin_type.shape_orig}, {restricting_rect}});
            bin_shape = intersection.shapes_with_holes[0].shape;
        }
        for (Counter element_pos = 0;
                element_pos < (Counter)bin_shape.elements.size();
                ++element_pos) {
            const ShapeElement& element = bin_shape.elements[element_pos];
            json["bins"][bin_pos]["shape"][element_pos]["type"] = element2str(element.type);
            json["bins"][bin_pos]["shape"][element_pos]["xs"] = element.start.x;
            json["bins"][bin_pos]["shape"][element_pos]["ys"] = element.start.y;
            json["bins"][bin_pos]["shape"][element_pos]["xe"] = element.end.x;
            json["bins"][bin_pos]["shape"][element_pos]["ye"] = element.end.y;
            if (element.type == ShapeElementType::CircularArc) {
                json["bins"][bin_pos]["shape"][element_pos]["xc"] = element.center.x;
                json["bins"][bin_pos]["shape"][element_pos]["yc"] = element.center.y;
                json["bins"][bin_pos]["shape"][element_pos]["orientation"] = shape::orientation2str(element.orientation);
            }
        }
        // Bin defects.
        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const Defect& defect = bin_type.defects[defect_id];
            for (Counter element_pos = 0;
                    element_pos < (Counter)defect.shape_orig.shape.elements.size();
                    ++element_pos) {
                const ShapeElement& element = defect.shape_orig.shape.elements[element_pos];
                json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["type"] = element2str(element.type);
                json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["xs"] = element.start.x;
                json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["ys"] = element.start.y;
                json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["xe"] = element.end.x;
                json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["ye"] = element.end.y;
                if (element.type == ShapeElementType::CircularArc) {
                    json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["xc"] = element.center.x;
                    json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["yc"] = element.center.y;
                    json["bins"][bin_pos]["defects"][defect_id]["shape"][element_pos]["orientation"] = shape::orientation2str(element.orientation);
                }
                for (Counter hole_pos = 0;
                        hole_pos < (Counter)defect.shape_orig.holes.size();
                        ++hole_pos) {
                    const Shape& hole = defect.shape_orig.holes[hole_pos];
                    for (Counter element_pos = 0;
                            element_pos < (Counter)hole.elements.size();
                            ++element_pos) {
                        const ShapeElement& element = hole.elements[element_pos];
                        json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["type"] = element2str(element.type);
                        json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["xs"] = element.start.x;
                        json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["ys"] = element.start.y;
                        json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["xe"] = element.end.x;
                        json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["ye"] = element.end.y;
                        if (element.type == ShapeElementType::CircularArc) {
                            json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["xc"] = element.center.x;
                            json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["yc"] = element.center.y;
                            json["bins"][bin_pos]["defects"][defect_id]["holes"][hole_pos][element_pos]["orientation"] = shape::orientation2str(element.orientation);
                        }
                    }
                }
            }
        }
        // Items.
        for (ItemPos item_pos = 0;
                item_pos < (ItemPos)bin.items.size();
                ++item_pos) {
            const SolutionItem& item = bin.items[item_pos];
            const ItemType& item_type = instance().item_type(item.item_type_id);
            json["bins"][bin_pos]["items"][item_pos]["id"] = item.item_type_id;
            json["bins"][bin_pos]["items"][item_pos]["x"] = item.bl_corner.x;
            json["bins"][bin_pos]["items"][item_pos]["y"] = item.bl_corner.y;
            json["bins"][bin_pos]["items"][item_pos]["angle"] = item.angle;
            json["bins"][bin_pos]["items"][item_pos]["mirror"] = item.mirror;
            if (item.is_fixed())
                json["bins"][bin_pos]["items"][item_pos]["fixed_item_pos"] = item.fixed_item_pos;
            for (Counter item_shape_pos = 0;
                    item_shape_pos < (Counter)item_type.shapes.size();
                    ++item_shape_pos) {
                const ItemShape& item_shape = item_type.shapes[item_shape_pos];
                Shape shape = item_shape.shape_orig.shape;
                if (item.mirror)
                    shape = shape.axial_symmetry_y_axis();
                shape = shape.rotate(item.angle);
                for (Counter element_pos = 0;
                        element_pos < (Counter)shape.elements.size();
                        ++element_pos) {
                    ShapeElement element = shape.elements[element_pos];
                    json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["type"] = element2str(element.type);
                    json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["xs"] = element.start.x + item.bl_corner.x;
                    json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["ys"] = element.start.y + item.bl_corner.y;
                    json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["xe"] = element.end.x + item.bl_corner.x;
                    json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["ye"] = element.end.y + item.bl_corner.y;
                    if (element.type == ShapeElementType::CircularArc) {
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["xc"] = element.center.x + item.bl_corner.x;
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["yc"] = element.center.y + item.bl_corner.y;
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["shape"][element_pos]["orientation"] = shape::orientation2str(element.orientation);
                    }
                }
                for (Counter hole_pos = 0;
                        hole_pos < (Counter)item_shape.shape_orig.holes.size();
                        ++hole_pos) {
                    Shape hole = item_shape.shape_orig.holes[hole_pos];
                    if (item.mirror)
                        hole = hole.axial_symmetry_y_axis();
                    hole = hole.rotate(item.angle);
                    for (Counter element_pos = 0;
                            element_pos < (Counter)hole.elements.size();
                            ++element_pos) {
                        const ShapeElement& element = hole.elements[element_pos];
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["type"] = element2str(element.type);
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["xs"] = element.start.x + item.bl_corner.x;
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["ys"] = element.start.y + item.bl_corner.y;
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["xe"] = element.end.x + item.bl_corner.x;
                        json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["ye"] = element.end.y + item.bl_corner.y;
                        if (element.type == ShapeElementType::CircularArc) {
                            json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["xc"] = element.center.x + item.bl_corner.x;
                            json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["yc"] = element.center.y + item.bl_corner.y;
                            json["bins"][bin_pos]["items"][item_pos]["item_shapes"][item_shape_pos]["holes"][hole_pos][element_pos]["orientation"] = shape::orientation2str(element.orientation);
                        }
                    }
                }
            }
        }
    }

    os << std::setw(4) << json << std::endl;
}

void Solution::write_svg(
        const std::string& file_path,
        BinPos bin_pos,
        bool scaled) const
{
    if (file_path.empty())
        return;
    std::ofstream file{file_path};
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + file_path + "\".");
    }

    const SolutionBin& bin = this->bin(bin_pos);
    const BinType& bin_type = instance().bin_type(bin.bin_type_id);
    const Shape& bin_shape = (scaled)? bin_type.shape_scaled: bin_type.shape_orig;
    AxisAlignedBoundingBox bin_aabb = bin_shape.compute_min_max();
    LengthDbl width = (bin_aabb.x_max - bin_aabb.x_min);
    LengthDbl height = (bin_aabb.y_max - bin_aabb.y_min);

    std::string s = "<svg viewBox=\""
        + std::to_string(bin_aabb.x_min)
        + " " + std::to_string(-bin_aabb.y_min - height)
        + " " + std::to_string(width)
        + " " + std::to_string(height)
        + "\" version=\"1.1\" xmlns=\"http://www.w3.org/2000/svg\">\n";
    file << s;

    // Write bin.
    file << "<g>" << std::endl;
    file << bin_shape.to_svg();
    for (const Defect& defect: bin_type.defects) {
        const ShapeWithHoles& defect_shape = (scaled)? defect.shape_scaled: defect.shape_orig;
        file << defect_shape.to_svg("red");
    }
    file << "</g>" << std::endl;

    // Write items.
    for (const SolutionItem& item: bin.items) {
        const ItemType& item_type = instance().item_type(item.item_type_id);

        Point bl_corner = item.bl_corner;
        if (scaled)
            bl_corner = this->instance().parameters().scale_value * bl_corner;

        file << "<g>" << std::endl;
        AxisAlignedBoundingBox item_aabb;
        for (ItemShapePos item_shape_pos = 0;
                item_shape_pos < (ItemShapePos)item_type.shapes.size();
                ++item_shape_pos) {
            ShapeWithHoles shape = scaled?
                instance().item_shape_scaled(item.item_type_id, item_shape_pos, item.angle, item.mirror):
                instance().item_shape_orig(item.item_type_id, item_shape_pos, item.angle, item.mirror);
            shape.shift(bl_corner.x, bl_corner.y);

            file << shape.to_svg("blue");

            item_aabb = merge(item_aabb, shape.compute_min_max(0.0));
        }

        // Write item type id.
        LengthDbl x = (item_aabb.x_min + item_aabb.x_max) / 2;
        LengthDbl y = (item_aabb.y_min + item_aabb.y_max) / 2;
        file << "<text x=\"" << std::to_string(x)
            << "\" y=\"" << std::to_string(-y)
            << "\" dominant-baseline=\"middle\" text-anchor=\"middle\">"
            << std::to_string(item.item_type_id)
            << "</text>"
            << std::endl;

        file << "</g>" << std::endl;
    }

    file << "</svg>" << std::endl;
}

nlohmann::json Solution::to_json() const
{
    return nlohmann::json {
        {"NumberOfItems", number_of_items()},
        {"ItemArea", item_area()},
        {"ItemProfit", profit()},
        {"NumberOfBins", number_of_bins()},
        {"BinArea", bin_area()},
        {"BinCost", cost()},
        {"FullWaste", full_waste()},
        {"FullWastePercentage", full_waste_percentage()},
        {"XMin", x_min()},
        {"YMin", y_min()},
        {"XMax", x_max()},
        {"YMax", y_max()},
        {"DensityX", density_x()},
        {"DensityY", density_y()},
        {"OpenDimensionXYArea", open_dimension_xy_area()},
        {"LeftoverValue", leftover_value_orig()},
        {"LeftoverArea", leftover_area()},
        {"StaircaseLeftoverValue", staircase_leftover_value()},
        {"TotalLeftoverValue", total_leftover_value()},
        {"NetCost", net_cost()},
        {"TotalStaircaseLeftoverValue", total_staircase_leftover_value()},
    };
}

void Solution::format(
        std::ostream& os,
        int verbosity_level) const
{
    if (verbosity_level >= 1) {
        os
            << "Number of items:                 " << optimizationtools::Ratio<ItemPos>(number_of_items(), instance().number_of_items()) << std::endl
            << "Item area:                       " << optimizationtools::Ratio<Profit>(item_area(), instance().item_area()) << std::endl
            << "Item profit:                     " << optimizationtools::Ratio<Profit>(profit(), instance().item_profit()) << std::endl
            << "Number of bins:                  " << optimizationtools::Ratio<BinPos>(number_of_bins(), instance().number_of_bins()) << std::endl
            << "Bin area:                        " << optimizationtools::Ratio<BinPos>(bin_area(), instance().bin_area()) << std::endl
            << "Bin cost:                        " << cost() << std::endl
            << "Full waste:                      " << full_waste() << std::endl
            << "Full waste (%):                  " << 100 * full_waste_percentage() << std::endl
            << "X min:                           " << x_min() << std::endl
            << "Y min:                           " << y_min() << std::endl
            << "X max:                           " << x_max() << std::endl
            << "Y max:                           " << y_max() << std::endl
            << "Density X:                       " << density_x() << std::endl
            << "Density Y:                       " << density_y() << std::endl
            << "ODXY area:                       " << open_dimension_xy_area() << std::endl
            << "Leftover value:                  " << leftover_value_orig() << std::endl
            << "Staircase leftover value:        " << staircase_leftover_value() << std::endl
            << "Total leftover value:            " << total_leftover_value() << std::endl
            << "Net cost:                        " << net_cost() << std::endl
            << "Total staircase leftover value:  " << total_staircase_leftover_value() << std::endl
            ;
    }

    if (verbosity_level >= 2) {
        os
            << std::right << std::endl
            << std::setw(12) << "Bin"
            << std::setw(12) << "Type"
            << std::setw(12) << "Copies"
            << std::setw(12) << "# items"
            << std::endl
            << std::setw(12) << "---"
            << std::setw(12) << "----"
            << std::setw(12) << "------"
            << std::setw(12) << "-------"
            << std::endl;
        for (BinPos bin_pos = 0;
                bin_pos < number_of_different_bins();
                ++bin_pos) {
            os
                << std::setw(12) << bin_pos
                << std::setw(12) << bin(bin_pos).bin_type_id
                << std::setw(12) << bin(bin_pos).copies
                << std::setw(12) << bin(bin_pos).items.size()
                << std::endl;
        }
    }

    if (verbosity_level >= 3) {
        os
            << std::right << std::endl
            << std::setw(12) << "Item type"
            << std::setw(12) << "Copies"
            << std::endl
            << std::setw(12) << "---------"
            << std::setw(12) << "------"
            << std::endl;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance().number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance().item_type(item_type_id);
            os
                << std::setw(12) << item_type_id
                << std::setw(12) << item_copies(item_type_id)
                << std::endl;
        }
    }
}

bool packingsolver::irregular::operator==(
        const SolutionItem& solution_item_1,
        const SolutionItem& solution_item_2)
{
    return solution_item_1.item_type_id == solution_item_2.item_type_id
        && solution_item_1.bl_corner == solution_item_2.bl_corner
        && solution_item_1.angle == solution_item_2.angle
        && solution_item_1.mirror == solution_item_2.mirror;
}

bool packingsolver::irregular::operator!=(
        const SolutionItem& solution_item_1,
        const SolutionItem& solution_item_2)
{
    return !(solution_item_1 == solution_item_2);
}

bool packingsolver::irregular::operator==(
        const SolutionBin& solution_bin_1,
        const SolutionBin& solution_bin_2)
{
    return solution_bin_1.bin_type_id == solution_bin_2.bin_type_id
        && solution_bin_1.items == solution_bin_2.items;
}

bool packingsolver::irregular::operator!=(
        const SolutionBin& solution_bin_1,
        const SolutionBin& solution_bin_2)
{
    return !(solution_bin_1 == solution_bin_2);
}
