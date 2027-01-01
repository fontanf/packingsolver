#include "packingsolver/rectangleguillotine/instance_builder.hpp"

#include "algorithms/leftover.hpp"

#include "rectangleguillotine/block.hpp"
#include "rectangleguillotine/instance_cache.hpp"

#include "optimizationtools/utils/utils.hpp"
#include "optimizationtools/containers/indexed_set.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////// Parameters //////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void InstanceBuilder::set_predefined(std::string str)
{
    if (str == "roadef2018") {
        set_roadef2018();
        return;
    }

    if (str[0] == 'U') {
        this->set_number_of_stages_unlimited();

        switch (str[1]) {
        case 'R': {
            set_item_types_oriented(false);
            break;
        } case 'O': {
            set_item_types_oriented(true);
            break;
        } default: {
            // TODO
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "predefined branching scheme parameter 4th character");
        }
        }
        return;
    }

    if (str.length() != 4) {
        // TODO
        throw std::invalid_argument(FUNC_SIGNATURE);
    }

    Counter number_of_stages = (Counter)(str[0] - 48);
    if (number_of_stages <= 1) {
        // TODO
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "predefined branching scheme parameter 1st character");
    }
    set_number_of_stages(number_of_stages);

    switch (str[1]) {
    case 'R': {
        set_cut_type(rectangleguillotine::CutType::Roadef2018);
        break;
    } case 'N': {
        set_cut_type(rectangleguillotine::CutType::NonExact);
        break;
    } case 'E': {
        set_cut_type(rectangleguillotine::CutType::Exact);
        break;
    } case 'H': {
        set_cut_type(rectangleguillotine::CutType::Homogenous);
        break;
    } default: {
        // TODO
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "predefined branching scheme parameter 2nd character");
    }
    }

    switch (str[2]) {
    case 'V': {
        set_first_stage_orientation(rectangleguillotine::CutOrientation::Vertical);
        break;
    } case 'H': {
        set_first_stage_orientation(rectangleguillotine::CutOrientation::Horizontal);
        break;
    } case 'A': {
        set_first_stage_orientation(rectangleguillotine::CutOrientation::Any);
        break;
    } default: {
        // TODO
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "predefined branching scheme parameter 3rd character");
    }
    }
    switch (str[3]) {
    case 'R': {
        set_item_types_oriented(false);
        break;
    } case 'O': {
        set_item_types_oriented(true);
        break;
    } default: {
        // TODO
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "predefined branching scheme parameter 4th character");
    }
    }
}

void InstanceBuilder::set_number_of_stages(Counter number_of_stages)
{
    instance_.parameters_.number_of_stages = number_of_stages;
}

Counter InstanceBuilder::number_of_required_cutting_costs() const
{
    return 1 + instance_.parameters_.number_of_stages
        + ((instance_.parameters_.cut_type == CutType::NonExact
                    || instance_.parameters_.cut_type == CutType::Roadef2018)? 1: 0);
}

void InstanceBuilder::check_number_of_cutting_costs() const
{
    // The cutting costs are only used by the 'BinPackingCuttingCost'
    // objective. With the other objectives, they are ignored, for example in
    // the sub-instances of the column generation, which have fewer stages
    // than the instance they come from but keep its parameters.
    if (instance_.objective_ != Objective::BinPackingCuttingCost)
        return;
    // With an unlimited number of stages, the number of stages is only known
    // in 'build', and it is never exceeded.
    if (instance_.parameters_.number_of_stages == -1)
        return;
    if ((Counter)instance_.parameters_.cutting_costs.size()
            > number_of_required_cutting_costs()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "too many cutting costs; "
                "number of cutting costs: " + std::to_string(instance_.parameters_.cutting_costs.size()) + "; "
                "expected at most: " + std::to_string(number_of_required_cutting_costs()) + " "
                "(one for the bin, one per stage, and one more for "
                "non-exact cut types).");
    }
}

void InstanceBuilder::set_fixed_cutting_cost(
        Counter stage_id,
        CuttingCost fixed_cost)
{
    if (stage_id < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'stage_id'; "
                "stage_id: " + std::to_string(stage_id) + ".");
    }
    if (stage_id >= (Counter)instance_.parameters_.cutting_costs.size())
        instance_.parameters_.cutting_costs.resize(stage_id + 1);
    instance_.parameters_.cutting_costs[stage_id].fixed = fixed_cost;
}

void InstanceBuilder::set_variable_cutting_cost(
        Counter stage_id,
        CuttingCost variable_cost)
{
    if (stage_id < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'stage_id'; "
                "stage_id: " + std::to_string(stage_id) + ".");
    }
    if (stage_id >= (Counter)instance_.parameters_.cutting_costs.size())
        instance_.parameters_.cutting_costs.resize(stage_id + 1);
    instance_.parameters_.cutting_costs[stage_id].variable = variable_cost;
}

void InstanceBuilder::set_number_of_stages_unlimited()
{
    // Resolved in 'build', once all the bin types are known.
    instance_.parameters_.number_of_stages = -1;
}

void InstanceBuilder::set_roadef2018()
{
    instance_.parameters_.number_of_stages = 3;
    instance_.parameters_.cut_type = rectangleguillotine::CutType::Roadef2018;
    instance_.parameters_.first_stage_orientation = rectangleguillotine::CutOrientation::Vertical;
    instance_.parameters_.minimum_distance_1_cuts = 100;
    instance_.parameters_.maximum_distance_1_cuts = 3500;
    instance_.parameters_.minimum_distance_2_cuts = 100;
    instance_.parameters_.minimum_waste_length = 20;
    instance_.parameters_.cut_through_defects = false;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////// Bin types ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

BinTypeId InstanceBuilder::add_bin_type(
        Length width,
        Length height)
{
    if (width <= 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "bin 'width' must be > 0; "
                "width: " + std::to_string(width) + ".");
    }
    if (height <= 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "bin 'height' must be > 0; "
                "height: " + std::to_string(height) + ".");
    }

    BinType bin_type;
    bin_type.rect.w = width;
    bin_type.rect.h = height;
    bin_type.cost = width * height;
    bin_type.copies = 1;
    bin_type.copies_min = 0;
    instance_.bin_types_.push_back(bin_type);
    return instance_.bin_types_.size() - 1;
}

void InstanceBuilder::set_bin_type_cost(
        BinTypeId bin_type_id,
        Profit cost)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }
    if (cost <= 0 && cost != -1) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "bin 'cost' must be > 0 (or == -1); "
                "cost: " + std::to_string(cost) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    bin_type.cost = (cost == -1)? bin_type.rect.w * bin_type.rect.h: cost;
}

void InstanceBuilder::add_trims(
        BinTypeId bin_type_id,
        Length left_trim,
        TrimType left_trim_type,
        Length right_trim,
        TrimType right_trim_type,
        Length bottom_trim,
        TrimType bottom_trim_type,
        Length top_trim,
        TrimType top_trim_type)
{
    if (bin_type_id < 0 || bin_type_id >= instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    if (bin_type_id < 0 || bin_type_id >= instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    if (bottom_trim < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'bottom_trim >= 0'.");
    }
    if (bottom_trim >= bin_type.rect.h) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'bottom_trim < h'.");
    }

    if (top_trim < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'top_trim >= 0'.");
    }
    if (top_trim >= bin_type.rect.h - bottom_trim) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'top_trim < h - bottom_trim'.");
    }

    if (left_trim < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'left_trim >= 0'.");
    }
    if (left_trim >= bin_type.rect.w) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'left_trim < w'.");
    }

    if (right_trim < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'right_trim >= 0'.");
    }
    if (right_trim >= bin_type.rect.w - left_trim) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires 'right_trim < w - left_trim'.");
    }

    bin_type.left_trim = left_trim;
    bin_type.left_trim_type = left_trim_type;
    bin_type.right_trim = right_trim;
    bin_type.right_trim_type = right_trim_type;
    bin_type.bottom_trim = bottom_trim;
    bin_type.bottom_trim_type = bottom_trim_type;
    bin_type.top_trim = top_trim;
    bin_type.top_trim_type = top_trim_type;
}

void InstanceBuilder::add_defect(
        BinTypeId bin_type_id,
        Length x,
        Length y,
        Length w,
        Length h)
{
    if (bin_type_id < 0 || bin_type_id >= instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];

    Defect defect;
    defect.pos.x = x;
    defect.pos.y = y;
    defect.rect.w = w;
    defect.rect.h = h;
    bin_type.defects.push_back(defect);
}

ResourceId InstanceBuilder::add_bin_type_resource(
        BinTypeId bin_type_id,
        double capacity,
        bool penalize,
        double penalty)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    ResourceId resource_id = bin_type.resources.size();
    Resource resource;
    resource.capacity = capacity;
    resource.penalize = penalize;
    resource.penalty = penalty;
    bin_type.resources.push_back(resource);
    return resource_id;
}

void InstanceBuilder::set_bin_type_resource_tolerance(
        BinTypeId bin_type_id,
        ResourceId resource_id,
        double tolerance)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    if (resource_id < 0 || resource_id >= (ResourceId)bin_type.resources.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'resource_id'; "
                "resource_id: " + std::to_string(resource_id) + "; "
                "bin_type.resources.size(): " + std::to_string(bin_type.resources.size()) + ".");
    }

    if (tolerance < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'tolerance'; "
                "tolerance: " + std::to_string(tolerance) + ".");
    }

    bin_type.resources[resource_id].tolerance = tolerance;
}

void InstanceBuilder::remove_bin_type_resource(
        BinTypeId bin_type_id,
        ResourceId resource_id)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    if (resource_id < 0 || resource_id >= (ResourceId)bin_type.resources.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'resource_id'; "
                "resource_id: " + std::to_string(resource_id) + "; "
                "bin_type.resources.size(): " + std::to_string(bin_type.resources.size()) + ".");
    }

    // The consumptions of the item types are stored in the resource, and
    // 'build' computes 'ItemType::resources' from them.
    bin_type.resources.erase(bin_type.resources.begin() + resource_id);
}

void InstanceBuilder::add_resource_consumption(
        BinTypeId bin_type_id,
        ResourceId resource_id,
        ItemTypeId item_type_id,
        const std::vector<double>& schedule)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    if (resource_id < 0 || resource_id >= (ResourceId)bin_type.resources.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'resource_id'; "
                "resource_id: " + std::to_string(resource_id) + "; "
                "bin_type.resources.size(): " + std::to_string(bin_type.resources.size()) + ".");
    }

    // May be called at most once per (item type, resource) pair (checked,
    // and thrown on otherwise, in 'build' below) - no search needed, just
    // append.
    bin_type.resources[resource_id].item_consumptions.push_back({item_type_id, schedule});
}

const Instance& InstanceBuilder::original_instance() const
{
    if (original_instance_ == nullptr) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": "
                "the original instance must be set with "
                "'set_original_instance'.");
    }
    return *original_instance_;
}

BinTypeId InstanceBuilder::add_bin_type_from_original_instance(
        BinTypeId original_bin_type_id)
{
    const Instance& original_instance = this->original_instance();
    const BinType& bin_type = original_instance.bin_type(original_bin_type_id);
    BinTypeId bin_type_id = add_bin_type(
            bin_type.rect.w,
            bin_type.rect.h);
    if ((BinTypeId)orig_to_sub_bin_type_ids_.size() <= original_bin_type_id)
        orig_to_sub_bin_type_ids_.resize(original_bin_type_id + 1, -1);
    orig_to_sub_bin_type_ids_[original_bin_type_id] = bin_type_id;
    set_bin_type_cost(bin_type_id, bin_type.cost);
    set_bin_type_copies(bin_type_id, bin_type.copies);
    set_bin_type_copies_min(bin_type_id, bin_type.copies_min);
    add_trims(
            bin_type_id,
            bin_type.left_trim,
            bin_type.left_trim_type,
            bin_type.right_trim,
            bin_type.right_trim_type,
            bin_type.bottom_trim,
            bin_type.bottom_trim_type,
            bin_type.top_trim,
            bin_type.top_trim_type);
    for (const Defect& defect: bin_type.defects) {
        add_defect(
                bin_type_id,
                defect.pos.x,
                defect.pos.y,
                defect.rect.w,
                defect.rect.h);
    }
    // Copy resources (their consumptions are copied in 'add_item_type',
    // which assumes the corresponding bin types have already been added).
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type.resource(resource_id);
        ResourceId new_resource_id = add_bin_type_resource(
                bin_type_id,
                resource.capacity,
                resource.penalize,
                resource.penalty);
        set_bin_type_resource_tolerance(
                bin_type_id,
                new_resource_id,
                resource.tolerance);
    }
    return bin_type_id;
}

void InstanceBuilder::crop_bin_type(
        BinTypeId bin_type_id,
        Length width,
        Length height)
{
    if (bin_type_id < 0 || bin_type_id >= instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }

    BinType& bin_type = instance_.bin_types_[bin_type_id];
    if (width <= 0 || width > bin_type.rect.w) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires '0 < width <= w'; "
                "width: " + std::to_string(width) + "; "
                "w: " + std::to_string(bin_type.rect.w) + ".");
    }
    if (height <= 0 || height > bin_type.rect.h) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "requires '0 < height <= h'; "
                "height: " + std::to_string(height) + "; "
                "h: " + std::to_string(bin_type.rect.h) + ".");
    }

    // Trims.
    Length right_trim = (std::max)(
            Length(0),
            bin_type.right_trim - (bin_type.rect.w - width));
    Length top_trim = (std::max)(
            Length(0),
            bin_type.top_trim - (bin_type.rect.h - height));
    bin_type.rect.w = width;
    bin_type.rect.h = height;
    add_trims(
            bin_type_id,
            bin_type.left_trim,
            bin_type.left_trim_type,
            right_trim,
            bin_type.right_trim_type,
            bin_type.bottom_trim,
            bin_type.bottom_trim_type,
            top_trim,
            bin_type.top_trim_type);

    // Defects.
    std::vector<Defect> defects;
    for (Defect defect: bin_type.defects) {
        if (defect.left() >= width || defect.bottom() >= height)
            continue;
        defect.rect.w = (std::min)(defect.right(), width) - defect.left();
        defect.rect.h = (std::min)(defect.top(), height) - defect.bottom();
        defects.push_back(defect);
    }
    bin_type.defects = defects;
}

void InstanceBuilder::set_bin_type_copies(
        BinTypeId bin_type_id,
        BinPos copies)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }
    if (copies != -1) {
        if (copies <= 0) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "bin 'copies' must be > 0 (or == -1); "
                    "copies: " + std::to_string(copies) + ".");
        }
    }

    instance_.bin_types_[bin_type_id].copies = copies;
}

void InstanceBuilder::set_bin_type_copies_min(
        BinTypeId bin_type_id,
        BinPos copies_min)
{
    if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'bin_type_id'; "
                "bin_type_id: " + std::to_string(bin_type_id) + "; "
                "instance_.bin_types_.size(): " + std::to_string(instance_.bin_types_.size()) + ".");
    }
    if (copies_min < 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "bin 'copies_min' must be >= 0; "
                "copies_min: " + std::to_string(copies_min) + ".");
    }

    instance_.bin_types_[bin_type_id].copies_min = copies_min;
}

Length InstanceBuilder::compute_item_types_max_length_sum() const
{
    Length length = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance_.item_type(item_type_id);
        length += item_type.copies * item_type.rect.max();
    }
    return length;
}

void InstanceBuilder::set_bin_types_infinite_x()
{
    Length length = compute_item_types_max_length_sum();
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        instance_.bin_types_[bin_type_id].rect.w = length;
    }
}

void InstanceBuilder::set_bin_types_infinite_y()
{
    Length length = compute_item_types_max_length_sum();
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        instance_.bin_types_[bin_type_id].rect.h = length;
    }
}

void InstanceBuilder::set_bin_types_infinite_copies()
{
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        instance_.bin_types_[bin_type_id].copies = -1;
    }
}

void InstanceBuilder::set_bin_types_unweighted()
{
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        instance_.bin_types_[bin_type_id].cost = instance_.bin_types_[bin_type_id].area();
    }
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////// Item types //////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

ItemTypeId InstanceBuilder::add_item_type(
        Length width,
        Length height,
        bool oriented)
{
    if (width <= 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "item 'width' must be > 0; "
                "width: " + std::to_string(width) + ".");
    }
    if (height <= 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "item 'height' must be > 0; "
                "height: " + std::to_string(height) + ".");
    }

    ItemType item_type;
    item_type.rect.w = width;
    item_type.rect.h = height;
    item_type.profit = width * height;
    item_type.copies = 1;
    item_type.copies_min = -1;
    item_type.stack_id = -1;
    item_type.oriented = oriented;
    instance_.item_types_.push_back(item_type);
    return instance_.item_types_.size() - 1;
}

ItemTypeId InstanceBuilder::add_item_type_from_original_instance(
        ItemTypeId original_item_type_id)
{
    const Instance& original_instance = this->original_instance();
    const ItemType& item_type = original_instance.item_type(original_item_type_id);
    ItemTypeId item_type_id = add_item_type(
            item_type.rect.w,
            item_type.rect.h,
            item_type.oriented);
    set_item_type_stack_id(item_type_id, item_type.stack_id);
    if ((ItemTypeId)orig_to_sub_item_type_ids_.size() <= original_item_type_id)
        orig_to_sub_item_type_ids_.resize(original_item_type_id + 1, -1);
    orig_to_sub_item_type_ids_[original_item_type_id] = item_type_id;
    set_item_type_profit(item_type_id, item_type.profit);
    set_item_type_copies(item_type_id, item_type.copies);
    // Copy the consumption of this item type for the resources of
    // already-added bin types. Assumes the relevant bin types have already
    // been added via 'add_bin_type_from_original_instance'.
    for (BinTypeId original_bin_type_id = 0;
            original_bin_type_id < (BinTypeId)orig_to_sub_bin_type_ids_.size();
            ++original_bin_type_id) {
        BinTypeId sub_bin_type_id = orig_to_sub_bin_type_ids_[original_bin_type_id];
        if (sub_bin_type_id == -1)
            continue;
        const BinType& original_bin_type = original_instance.bin_type(original_bin_type_id);
        for (const ItemResourceConsumption& consumption: item_type.resources[original_bin_type_id]) {
            const std::vector<double>& schedule
                = original_bin_type.resource(consumption.resource_id)
                    .item_consumptions[consumption.consumption_pos].second;
            add_resource_consumption(
                    sub_bin_type_id,
                    consumption.resource_id,
                    item_type_id,
                    schedule);
        }
    }
    return item_type_id;
}

void InstanceBuilder::set_item_type_profit(
        ItemTypeId item_type_id,
        Profit profit)
{
    if (item_type_id < 0 || item_type_id >= (ItemTypeId)instance_.item_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'item_type_id'; "
                "item_type_id: " + std::to_string(item_type_id) + "; "
                "instance_.item_types_.size(): " + std::to_string(instance_.item_types_.size()) + ".");
    }

    instance_.item_types_[item_type_id].profit = profit;
}

void InstanceBuilder::set_item_type_stack_id(
        ItemTypeId item_type_id,
        StackId stack_id)
{
    if (item_type_id < 0 || item_type_id >= (ItemTypeId)instance_.item_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'item_type_id'; "
                "item_type_id: " + std::to_string(item_type_id) + "; "
                "instance_.item_types_.size(): " + std::to_string(instance_.item_types_.size()) + ".");
    }

    instance_.item_types_[item_type_id].stack_id = stack_id;
}

void InstanceBuilder::set_item_type_copies(
        ItemTypeId item_type_id,
        ItemPos copies)
{
    if (item_type_id < 0 || item_type_id >= (ItemTypeId)instance_.item_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'item_type_id'; "
                "item_type_id: " + std::to_string(item_type_id) + "; "
                "instance_.item_types_.size(): " + std::to_string(instance_.item_types_.size()) + ".");
    }
    if (copies != -1 && copies <= 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "item 'copies' must be > 0 (or == -1); "
                "copies: " + std::to_string(copies) + ".");
    }

    instance_.item_types_[item_type_id].copies = copies;
}

void InstanceBuilder::set_item_type_copies_min(
        ItemTypeId item_type_id,
        ItemPos copies_min)
{
    if (item_type_id < 0 || item_type_id >= (ItemTypeId)instance_.item_types_.size()) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "invalid 'item_type_id'; "
                "item_type_id: " + std::to_string(item_type_id) + "; "
                "instance_.item_types_.size(): " + std::to_string(instance_.item_types_.size()) + ".");
    }
    if (copies_min < -1) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "item 'copies_min' must be >= -1; "
                "copies_min: " + std::to_string(copies_min) + ".");
    }

    instance_.item_types_[item_type_id].copies_min = copies_min;
}

Area InstanceBuilder::compute_bin_types_area_max() const
{
    Area bin_types_area_max = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        bin_types_area_max = std::max(
                bin_types_area_max,
                instance_.bin_type(bin_type_id).area());
    }
    return bin_types_area_max;
}

void InstanceBuilder::set_item_types_infinite_copies()
{
    Area bin_types_area_max = compute_bin_types_area_max();
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemType& item_type = instance_.item_types_[item_type_id];
        ItemPos c = (bin_types_area_max - 1) / item_type.area() + 1;
        item_type.copies = c;
    }
}

void InstanceBuilder::multiply_item_types_copies(ItemPos factor)
{
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemType& item_type = instance_.item_types_[item_type_id];
        item_type.copies *= factor;
    }
}

void InstanceBuilder::set_item_types_unweighted()
{
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        instance_.item_types_[item_type_id].profit = instance_.item_types_[item_type_id].area();
    }
}

void InstanceBuilder::set_item_types_oriented(bool oriented)
{
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        instance_.item_types_[item_type_id].oriented = oriented;
    }
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Read from files ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void InstanceBuilder::read_parameters(
        const std::string& parameters_path)
{
    if (parameters_path.empty())
        return;

    std::ifstream f(parameters_path);
    if (parameters_path != "" && !f.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + parameters_path + "\".");
    }

    std::string tmp;
    std::vector<std::string> line;
    std::vector<std::string> labels;

    getline(f, tmp);
    labels = optimizationtools::split(tmp, ',');
    while (getline(f, tmp)) {
        line = optimizationtools::split(tmp, ',');

        std::string name;
        std::string value;

        for (Counter c = 0; c < (Counter)line.size(); ++c) {
            if (labels[c] == "NAME") {
                name = line[c];
            } else if (labels[c] == "VALUE") {
                value = line[c];
            }
        }

        if (name == "objective") {
            Objective objective = read_enum<Objective>(value, name);
            set_objective(objective);
        } else if (name == "knapsack_goal") {
            set_knapsack_goal(std::stod(value));
        } else if (name == "knapsack_cutoff") {
            set_knapsack_cutoff(std::stod(value));
        } else if (name == "number_of_stages") {
            if (value == "u"
                    || value == "U"
                    || value == "unlimited") {
                set_number_of_stages_unlimited();
            } else {
                set_number_of_stages(std::stol(value));
            }
        } else if (name == "cut_type") {
            CutType cut_type = read_enum<CutType>(value, name);
            set_cut_type(cut_type);
        } else if (name == "first_stage_orientation") {
            CutOrientation first_stage_orientation = read_enum<CutOrientation>(
                    value,
                    name);
            set_first_stage_orientation(first_stage_orientation);
        } else if (name == "min1cut"
                || name == "min1Cut"
                || name == "minimum_distance_1_cuts") {
            set_minimum_distance_1_cuts(std::stol(value));
        } else if (name == "max1cut"
                || name == "max1Cut"
                || name == "maximum_distance_1_cuts") {
            set_maximum_distance_1_cuts(std::stol(value));
        } else if (name == "min2cut"
                || name == "min2Cut"
                || name == "minimum_distance_2_cuts") {
            set_minimum_distance_2_cuts(std::stol(value));
        } else if (name == "max2cut"
                || name == "max2Cut"
                || name == "maximum_distance_2_cuts") {
            set_maximum_distance_2_cuts(std::stol(value));
        } else if (name == "min_waste"
                || name == "minwaste"
                || name == "minWaste"
                || name == "minimum_waste_length") {
            set_minimum_waste_length(std::stol(value));
        } else if (name == "maximum_number_1_cuts") {
            set_maximum_number_1_cuts(std::stol(value));
        } else if (name == "maximum_number_2_cuts") {
            set_maximum_number_2_cuts(std::stol(value));
        } else if (name == "cut_through_defects") {
            set_cut_through_defects(std::stol(value));
        } else if (name == "cut_thickness") {
            set_cut_thickness(std::stol(value));
        } else if (name == "leftover_value_type") {
            set_leftover_value_type(read_enum<LeftoverValueType>(value, name));
        } else if (name.rfind("cuts_fixed_cost_", 0) == 0) {
            Counter stage_id = std::stol(name.substr(16));
            set_fixed_cutting_cost(stage_id, std::stoll(value));
        } else if (name.rfind("cuts_variable_cost_", 0) == 0) {
            Counter stage_id = std::stol(name.substr(19));
            set_variable_cutting_cost(stage_id, std::stoll(value));
        } else if (name == "waste_cost") {
            set_waste_cost(std::stoll(value));
        }
    }
}

void InstanceBuilder::read_bin_types(
        const std::string& bins_path)
{
    std::ifstream f(bins_path);
    if (!f.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + bins_path + "\".");
    }

    std::string tmp;
    std::vector<std::string> line;
    std::vector<std::string> labels;

    getline(f, tmp);
    labels = optimizationtools::split(tmp, ',');
    while (getline(f, tmp)) {
        line = optimizationtools::split(tmp, ',');

        Length w = -1;
        Length h = -1;
        Profit cost = -1;
        BinPos copies = 1;
        BinPos copies_min = 0;
        Length bottom_trim = 0;
        Length top_trim = 0;
        Length left_trim = 0;
        Length right_trim = 0;
        TrimType bottom_trim_type = TrimType::Hard;
        TrimType top_trim_type = TrimType::Soft;
        TrimType left_trim_type = TrimType::Hard;
        TrimType right_trim_type = TrimType::Soft;

        for (Counter i = 0; i < (Counter)line.size(); ++i) {
            if (labels[i] == "WIDTH") {
                w = (Length)std::stol(line[i]);
            } else if (labels[i] == "HEIGHT") {
                h = (Length)std::stol(line[i]);
            } else if (labels[i] == "COST") {
                cost = (Profit)std::stod(line[i]);
            } else if (labels[i] == "COPIES") {
                copies = (BinPos)std::stol(line[i]);
            } else if (labels[i] == "COPIES_MIN") {
                copies_min = (BinPos)std::stol(line[i]);
            } else if (labels[i] == "BOTTOM_TRIM") {
                bottom_trim = (Length)std::stol(line[i]);
            } else if (labels[i] == "TOP_TRIM") {
                top_trim = (Length)std::stol(line[i]);
            } else if (labels[i] == "LEFT_TRIM") {
                left_trim = (Length)std::stol(line[i]);
            } else if (labels[i] == "RIGHT_TRIM") {
                right_trim = (Length)std::stol(line[i]);
            } else if (labels[i] == "BOTTOM_TRIM_TYPE") {
                bottom_trim_type = read_enum<TrimType>(
                        line[i],
                        "BOTTOM_TRIM_TYPE");
            } else if (labels[i] == "TOP_TRIM_TYPE") {
                top_trim_type = read_enum<TrimType>(line[i], "TOP_TRIM_TYPE");
            } else if (labels[i] == "LEFT_TRIM_TYPE") {
                left_trim_type = read_enum<TrimType>(line[i], "LEFT_TRIM_TYPE");
            } else if (labels[i] == "RIGHT_TRIM_TYPE") {
                right_trim_type = read_enum<TrimType>(
                        line[i],
                        "RIGHT_TRIM_TYPE");
            }
        }

        if (w == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"WIDTH\" column in \"" + bins_path + "\".");
        }
        if (h == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"HEIGHT\" column in \"" + bins_path + "\".");
        }

        BinTypeId bin_type_id = add_bin_type(
                w,
                h);
        set_bin_type_cost(bin_type_id, cost);
        set_bin_type_copies(bin_type_id, copies);
        set_bin_type_copies_min(bin_type_id, copies_min);
        add_trims(
                bin_type_id,
                left_trim,
                left_trim_type,
                right_trim,
                right_trim_type,
                bottom_trim,
                bottom_trim_type,
                top_trim,
                top_trim_type);
    }
}

void InstanceBuilder::read_defects(
        const std::string& defects_path)
{
    if (defects_path.empty())
        return;

    std::ifstream f(defects_path);
    if (defects_path != "" && !f.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + defects_path + "\".");
    }

    std::string tmp;
    std::vector<std::string> line;
    std::vector<std::string> labels;

    getline(f, tmp);
    labels = optimizationtools::split(tmp, ',');
    while (getline(f, tmp)) {
        line = optimizationtools::split(tmp, ',');

        BinTypeId bin_type_id = -1;
        Length x = -1;
        Length y = -1;
        Length w = -1;
        Length h = -1;

        for (Counter c = 0; c < (Counter)line.size(); ++c) {
            if (labels[c] == "BIN") {
                bin_type_id = (BinTypeId)std::stol(line[c]);
            } else if (labels[c] == "X") {
                x = (Length)std::stol(line[c]);
            } else if (labels[c] == "Y") {
                y = (Length)std::stol(line[c]);
            } else if (labels[c] == "WIDTH") {
                w = (Length)std::stol(line[c]);
            } else if (labels[c] == "HEIGHT") {
                h = (Length)std::stol(line[c]);
            }
        }

        if (bin_type_id == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"BIN\" column in \"" + defects_path + "\".");
        }
        if (x == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"X\" column in \"" + defects_path + "\".");
        }
        if (y == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"Y\" column in \"" + defects_path + "\".");
        }
        if (w == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"WIDTH\" column in \"" + defects_path + "\".");
        }
        if (h == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"HEIGHT\" column in \"" + defects_path + "\".");
        }

        add_defect(bin_type_id, x, y, w, h);
    }
}

void InstanceBuilder::read_item_types(
        const std::string& items_path)
{
    std::ifstream f(items_path);
    if (!f.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + items_path + "\".");
    }

    std::string tmp;
    std::vector<std::string> line;
    std::vector<std::string> labels;

    getline(f, tmp);
    labels = optimizationtools::split(tmp, ',');
    while (getline(f, tmp)) {
        line = optimizationtools::split(tmp, ',');

        Length w = -1;
        Length h = -1;
        Profit profit = -1;
        ItemPos copies = 1;
        ItemPos copies_min = -1;
        bool oriented = false;
        StackId stack_id = -1;

        for (Counter i = 0; i < (Counter)line.size(); ++i) {
            if (labels[i] == "WIDTH") {
                w = (Length)std::stol(line[i]);
            } else if (labels[i] == "HEIGHT") {
                h = (Length)std::stol(line[i]);
            } else if (labels[i] == "PROFIT") {
                profit = (Profit)std::stod(line[i]);
            } else if (labels[i] == "COPIES") {
                copies = (ItemPos)std::stol(line[i]);
            } else if (labels[i] == "COPIES_MIN") {
                copies_min = (ItemPos)std::stol(line[i]);
            } else if (labels[i] == "ORIENTED") {
                oriented = (bool)std::stol(line[i]);
            } else if (labels[i] == "STACK_ID") {
                stack_id = (StackId)std::stol(line[i]);
            }
        }

        if (w == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"WIDTH\" column in \"" + items_path + "\".");
        }
        if (h == -1) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "missing \"HEIGHT\" column in \"" + items_path + "\".");
        }

        if (profit == -1)
            profit = w * h;

        ItemTypeId item_type_id = add_item_type(
                w,
                h,
                oriented);
        set_item_type_stack_id(item_type_id, stack_id);
        set_item_type_profit(item_type_id, profit);
        set_item_type_copies(item_type_id, copies);
        set_item_type_copies_min(item_type_id, copies_min);
    }
}

void InstanceBuilder::read(
        const std::string& instance_path)
{
    std::ifstream file(instance_path);
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + instance_path + "\".");
    }
    read(file);
}

void InstanceBuilder::read(
        std::istream& is)
{
    nlohmann::json j;
    is >> j;

    if (!j.contains("objective")) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "missing \"objective\" field.");
    }
    {
        std::string objective_string = j["objective"];
        std::stringstream objective_ss(objective_string);
        Objective objective;
        objective_ss >> objective;
        if (objective_ss.fail()) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "unrecognized \"objective\" value \""
                    + objective_string + "\".");
        }
        set_objective(objective);
    }
    if (j.contains("knapsack_goal"))
        set_knapsack_goal(j["knapsack_goal"]);
    if (j.contains("knapsack_cutoff"))
        set_knapsack_cutoff(j["knapsack_cutoff"]);
    if (j.contains("number_of_stages")) {
        if (j["number_of_stages"].is_string()) {
            set_number_of_stages_unlimited();
        } else {
            set_number_of_stages(j["number_of_stages"]);
        }
    }
    if (j.contains("cut_type")) {
        std::string cut_type_string = j["cut_type"];
        CutType cut_type = read_enum<CutType>(cut_type_string, "cut_type");
        set_cut_type(cut_type);
    }
    if (j.contains("first_stage_orientation")) {
        std::string first_stage_orientation_string = j["first_stage_orientation"];
        CutOrientation first_stage_orientation = read_enum<CutOrientation>(
                first_stage_orientation_string,
                "first_stage_orientation");
        set_first_stage_orientation(first_stage_orientation);
    }
    if (j.contains("minimum_distance_1_cuts"))
        set_minimum_distance_1_cuts(j["minimum_distance_1_cuts"]);
    if (j.contains("maximum_distance_1_cuts"))
        set_maximum_distance_1_cuts(j["maximum_distance_1_cuts"]);
    if (j.contains("minimum_distance_2_cuts"))
        set_minimum_distance_2_cuts(j["minimum_distance_2_cuts"]);
    if (j.contains("maximum_distance_2_cuts"))
        set_maximum_distance_2_cuts(j["maximum_distance_2_cuts"]);
    if (j.contains("minimum_waste_length"))
        set_minimum_waste_length(j["minimum_waste_length"]);
    if (j.contains("maximum_number_1_cuts"))
        set_maximum_number_1_cuts(j["maximum_number_1_cuts"]);
    if (j.contains("maximum_number_2_cuts"))
        set_maximum_number_2_cuts(j["maximum_number_2_cuts"]);
    if (j.contains("cut_through_defects"))
        set_cut_through_defects(j["cut_through_defects"]);
    if (j.contains("cut_thickness"))
        set_cut_thickness(j["cut_thickness"]);
    if (j.contains("leftover_value_type")) {
        set_leftover_value_type(read_enum<LeftoverValueType>(
                    j["leftover_value_type"].get<std::string>(),
                    "leftover_value_type"));
    }
    if (j.contains("cutting_costs")) {
        Counter stage_id = 0;
        for (const auto& json_cutting_cost: j["cutting_costs"]) {
            set_fixed_cutting_cost(stage_id, json_cutting_cost["fixed"]);
            set_variable_cutting_cost(stage_id, json_cutting_cost["variable"]);
            ++stage_id;
        }
    }
    if (j.contains("waste_cost"))
        set_waste_cost(j["waste_cost"]);

    // Read bin types.
    for (const auto& json_bin_type: j["bin_types"]) {
        Length width = json_bin_type["width"];
        Length height = json_bin_type["height"];
        BinTypeId bin_type_id = add_bin_type(width, height);
        if (json_bin_type.contains("cost"))
            set_bin_type_cost(bin_type_id, json_bin_type["cost"]);
        if (json_bin_type.contains("copies"))
            set_bin_type_copies(bin_type_id, json_bin_type["copies"]);
        if (json_bin_type.contains("copies_min"))
            set_bin_type_copies_min(bin_type_id, json_bin_type["copies_min"]);

        {
            Length bottom_trim = json_bin_type.value("bottom_trim", 0);
            Length top_trim = json_bin_type.value("top_trim", 0);
            Length left_trim = json_bin_type.value("left_trim", 0);
            Length right_trim = json_bin_type.value("right_trim", 0);
            TrimType bottom_trim_type = TrimType::Hard;
            TrimType top_trim_type = TrimType::Soft;
            TrimType left_trim_type = TrimType::Hard;
            TrimType right_trim_type = TrimType::Soft;
            if (json_bin_type.contains("bottom_trim_type")) {
                std::string s = json_bin_type["bottom_trim_type"];
                bottom_trim_type = read_enum<TrimType>(s, "bottom_trim_type");
            }
            if (json_bin_type.contains("top_trim_type")) {
                std::string s = json_bin_type["top_trim_type"];
                top_trim_type = read_enum<TrimType>(s, "top_trim_type");
            }
            if (json_bin_type.contains("left_trim_type")) {
                std::string s = json_bin_type["left_trim_type"];
                left_trim_type = read_enum<TrimType>(s, "left_trim_type");
            }
            if (json_bin_type.contains("right_trim_type")) {
                std::string s = json_bin_type["right_trim_type"];
                right_trim_type = read_enum<TrimType>(s, "right_trim_type");
            }
            add_trims(
                    bin_type_id,
                    left_trim,
                    left_trim_type,
                    right_trim,
                    right_trim_type,
                    bottom_trim,
                    bottom_trim_type,
                    top_trim,
                    top_trim_type);
        }

        // Read defects.
        if (json_bin_type.contains("defects")) {
            for (const auto& json_defect: json_bin_type["defects"]) {
                add_defect(
                        bin_type_id,
                        json_defect["x"],
                        json_defect["y"],
                        json_defect["width"],
                        json_defect["height"]);
            }
        }

        // Read resources.
        if (json_bin_type.contains("resources")) {
            for (const auto& json_resource: json_bin_type["resources"]) {
                double capacity = json_resource["capacity"];
                bool penalize = json_resource.value("penalize", false);
                double penalty = json_resource.value("penalty", 0.0);
                ResourceId resource_id = add_bin_type_resource(bin_type_id, capacity, penalize, penalty);
                if (json_resource.contains("tolerance"))
                    set_bin_type_resource_tolerance(bin_type_id, resource_id, json_resource["tolerance"]);
                if (json_resource.contains("consumptions")) {
                    for (const auto& json_consumption: json_resource["consumptions"]) {
                        ItemTypeId item_type_id = json_consumption["item_type_id"];
                        if (json_consumption.contains("consumption_schedule")) {
                            // Per-copy consumption schedule (a copy past
                            // the end of the schedule repeats its last
                            // entry); see 'Resource::item_consumptions'.
                            std::vector<double> schedule = json_consumption["consumption_schedule"];
                            add_resource_consumption(
                                    bin_type_id,
                                    resource_id,
                                    item_type_id,
                                    schedule);
                        } else {
                            // Uniform consumption, regardless of how many
                            // copies are already packed.
                            double consumption = json_consumption["consumption"];
                            add_resource_consumption(
                                    bin_type_id,
                                    resource_id,
                                    item_type_id,
                                    {consumption});
                        }
                    }
                }
            }
        }
    }

    // Read item types.
    for (const auto& json_item_type: j["item_types"]) {
        Length width = json_item_type["width"];
        Length height = json_item_type["height"];
        bool oriented = json_item_type.value("oriented", false);
        StackId stack_id = json_item_type.value("stack_id", (StackId)-1);
        ItemTypeId item_type_id = add_item_type(width, height, oriented);
        set_item_type_stack_id(item_type_id, stack_id);
        if (json_item_type.contains("profit"))
            set_item_type_profit(item_type_id, json_item_type["profit"]);
        if (json_item_type.contains("copies"))
            set_item_type_copies(item_type_id, json_item_type["copies"]);
        if (json_item_type.contains("copies_min"))
            set_item_type_copies_min(item_type_id, json_item_type["copies_min"]);
    }
}

////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////// Build /////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void InstanceBuilder::build_stacks()
{
    // Either ALL item types have a named stack_id (>= 0), or NONE do.
    // Mixed assignments are not supported.
    bool any_named = false;
    bool any_unnamed = false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        if (instance_.item_type(item_type_id).stack_id >= 0) {
            any_named = true;
        } else {
            any_unnamed = true;
        }
    }
    if (any_named && any_unnamed) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "mixed named (stack_id >= 0) and unnamed (stack_id == -1) "
                "item types are not supported.");
    }

    if (any_named) {
        // Named stacks: determine number of stacks and per-stack sizes.
        StackId n_stacks = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            n_stacks = std::max(n_stacks, instance_.item_type(item_type_id).stack_id + 1);
        }
        std::vector<ItemPos> stack_sizes(n_stacks, 0);
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            stack_sizes[item_type.stack_id] += item_type.copies;
        }
        // Build prefix-sum offsets (size = n_stacks + 1).
        instance_.stack_offsets_.resize(n_stacks + 1);
        instance_.stack_offsets_[0] = 0;
        for (StackId stack_id = 0; stack_id < n_stacks; ++stack_id) {
            instance_.stack_offsets_[stack_id + 1] =
                instance_.stack_offsets_[stack_id] + stack_sizes[stack_id];
        }
        instance_.item_type_ids_.resize(instance_.stack_offsets_[n_stacks]);
        // Fill flat array and update stack_pos.
        std::vector<ItemPos> write_pos(n_stacks, 0);
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            StackId stack_id = item_type.stack_id;
            instance_.item_types_[item_type_id].stack_pos = write_pos[stack_id];
            ItemPos offset = instance_.stack_offsets_[stack_id] + write_pos[stack_id];
            for (ItemPos c = 0; c < item_type.copies; ++c)
                instance_.item_type_ids_[offset + c] = item_type_id;
            write_pos[stack_id] += item_type.copies;
        }
    } else {
        // Unnamed stacks: each item type gets its own stack.
        StackId n_stacks = instance_.number_of_item_types();
        instance_.stack_offsets_.resize(n_stacks + 1);
        ItemPos total_copies = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            instance_.stack_offsets_[item_type_id] = total_copies;
            instance_.item_types_[item_type_id].stack_id = item_type_id;
            instance_.item_types_[item_type_id].stack_pos = 0;
            total_copies += instance_.item_type(item_type_id).copies;
        }
        instance_.stack_offsets_[n_stacks] = total_copies;
        instance_.item_type_ids_.resize(total_copies);
        ItemPos offset = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            for (ItemPos c = 0; c < instance_.item_type(item_type_id).copies; ++c)
                instance_.item_type_ids_[offset + c] = item_type_id;
            offset += instance_.item_type(item_type_id).copies;
        }
    }

    // Compute number_of_non_empty_stacks_.
    std::vector<bool> stack_contains_an_item_type(instance_.number_of_stacks(), false);
    instance_.number_of_non_empty_stacks_ = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        StackId stack_id = instance_.item_type(item_type_id).stack_id;
        if (!stack_contains_an_item_type[stack_id]) {
            stack_contains_an_item_type[stack_id] = true;
            instance_.number_of_non_empty_stacks_++;
        }
    }
}

void InstanceBuilder::resolve_item_types_unlimited_copies()
{
    // Total area of the bins, computed for the first item type with
    // unlimited copies.
    Area bins_area = -1;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemType& item_type = instance_.item_types_[item_type_id];
        if (item_type.copies != -1)
            continue;
        if (instance_.objective() != Objective::Knapsack) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "item type " + std::to_string(item_type_id) + " has "
                    "unlimited copies ('copies' == -1), "
                    "which is only allowed with the 'Knapsack' objective.");
        }
        if (item_type.area() <= 0) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "item type " + std::to_string(item_type_id) + " has "
                    "unlimited copies ('copies' == -1) and an area of 0.");
        }
        if (bins_area == -1) {
            bins_area = 0;
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < instance_.number_of_bin_types();
                    ++bin_type_id) {
                const BinType& bin_type = instance_.bin_type(bin_type_id);
                if (bin_type.copies == -1) {
                    throw std::invalid_argument(
                            FUNC_SIGNATURE + ": "
                            "item type " + std::to_string(item_type_id) + " has "
                            "unlimited copies ('copies' == -1), "
                            "which is not allowed if bin type "
                            + std::to_string(bin_type_id) + " has unlimited copies too.");
                }
                bins_area += bin_type.copies * bin_type.area();
            }
        }
        // As many copies as the area of all the bins allows.
        item_type.copies = (bins_area - 1) / item_type.area() + 1;
    }
}

Instance InstanceBuilder::build()
{
    if (instance_.objective() == Objective::VariableSizedBinPackingCuttingCost) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "the objective 'VariableSizedBinPackingCuttingCost' is not "
                "available for the problem type 'rectangleguillotine'.");
    }

    // Check the cutting-cost count here, for the readers and the API alike,
    // so that an instance written with 'Instance::write' can be read back.
    // It only applies to the 'BinPackingCuttingCost' objective and to a
    // limited number of stages.
    check_number_of_cutting_costs();

    // Compute the tolerances of the resources which haven't been set (see
    // 'Resource::tolerance').
    for (BinType& bin_type: instance_.bin_types_)
        for (Resource& resource: bin_type.resources)
            if (resource.tolerance < 0)
                resource.tolerance = compute_resource_tolerance(resource.capacity);

    // Unlimited copies of the item types.
    resolve_item_types_unlimited_copies();

    // Unlimited number of stages: each guillotine cut reduces at least one
    // dimension by at least 1 unit, so no cut tree can be deeper than
    // max(bin_width + bin_height) over all bin types. The cuts are then
    // exact, in any orientation, whatever the cut type and the first stage
    // orientation which have been set.
    if (instance_.parameters_.number_of_stages == -1) {
        Counter max_stages = 0;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance_.number_of_bin_types();
                ++bin_type_id) {
            const BinType& bin_type = instance_.bin_type(bin_type_id);
            max_stages = std::max(max_stages, bin_type.rect.w + bin_type.rect.h);
        }
        instance_.parameters_.number_of_stages = max_stages;
        instance_.parameters_.cut_type = CutType::Exact;
        instance_.parameters_.first_stage_orientation = CutOrientation::Any;
    }

    // Cutting costs: one for the bin, one per stage, and one for the extra
    // cut of non-exact cut types; the ones which are not set are 0.
    if ((Counter)instance_.parameters_.cutting_costs.size()
            < number_of_required_cutting_costs()) {
        instance_.parameters_.cutting_costs.resize(number_of_required_cutting_costs());
    }

    // minimum_distance_2_cuts, maximum_distance_2_cuts and
    // maximum_number_2_cuts are not allowed for 2-staged instances.
    if (instance_.parameters().number_of_stages == 2) {
        if (instance_.parameters().minimum_distance_2_cuts != 0) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "minimum_distance_2_cuts is not allowed if number_of_stages == 2.");
        }
        if (instance_.parameters().maximum_distance_2_cuts != -1) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "maximum_distance_2_cuts is not allowed if number_of_stages == 2.");
        }
        if (instance_.parameters().maximum_number_2_cuts != -1) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "maximum_number_2_cuts is not allowed if number_of_stages == 2.");
        }
    }

    // maximum_number_1_cuts and maximum_number_2_cuts must not be 0.
    if (instance_.parameters().maximum_number_1_cuts == 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "maximum_number_1_cuts must not be 0.");
    }
    if (instance_.parameters().maximum_number_2_cuts == 0) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "maximum_number_2_cuts must not be 0.");
    }

    // Compute item_type_ids_ and stack_offsets_.
    build_stacks();

    // Compute item type attributes.
    Area bin_types_area_max = compute_bin_types_area_max();
    instance_.all_item_types_infinite_copies_ = true;
    instance_.all_item_types_oriented_ = true;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemType& item_type = instance_.item_types_[item_type_id];
        // Resolve copies_min.
        if (item_type.copies_min == -1) {
            item_type.copies_min = (instance_.objective() == Objective::Knapsack)?
                0: item_type.copies;
        }
        if (item_type.copies_min > item_type.copies) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "item type " + std::to_string(item_type_id) + " has "
                    "'copies_min' (" + std::to_string(item_type.copies_min) + ") "
                    "> 'copies' (" + std::to_string(item_type.copies) + ").");
        }
        // Every item must be packed, except with the 'Knapsack' objective.
        if (instance_.objective() != Objective::Knapsack
                && item_type.copies_min != item_type.copies) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "item type " + std::to_string(item_type_id) + " has "
                    "'copies_min' (" + std::to_string(item_type.copies_min) + ") "
                    "!= 'copies' (" + std::to_string(item_type.copies) + "), "
                    "which is only allowed with the 'Knapsack' objective.");
        }
        // Update number_of_items_.
        instance_.number_of_items_ += item_type.copies;
        // Update item_profit_.
        instance_.item_profit_ += item_type.copies * item_type.profit;
        // Update largest_item_profit_.
        instance_.largest_item_profit_ = std::max(instance_.largest_item_profit(), item_type.profit);
        // Update item_area_.
        instance_.item_area_ += item_type.copies * item_type.area();
        // Update largest_efficiency_item_type_.
        if (instance_.largest_efficiency_item_type_id_ == -1
                || instance_.item_type(instance_.largest_efficiency_item_type_id_).profit
                / instance_.item_type(instance_.largest_efficiency_item_type_id_).area()
                < instance_.item_type(item_type_id).profit
                / instance_.item_type(item_type_id).area()) {
            instance_.largest_efficiency_item_type_id_ = item_type_id;
        }
        // Update all_item_types_infinite_copies_.
        ItemPos c = (bin_types_area_max - 1) / item_type.area() + 1;
        if (item_type.copies < c)
            instance_.all_item_types_infinite_copies_ = false;
        // Update largest_item_copies_.
        if (instance_.largest_item_copies_ < item_type.copies)
            instance_.largest_item_copies_ = item_type.copies;
        // Update all_item_types_oriented_.
        if (!item_type.oriented)
            instance_.all_item_types_oriented_ = false;
    }

    // Compute bin type attributes.
    instance_.bins_area_sum_ = 0;
    Area previous_bins_area = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance_.bin_type(bin_type_id);
        // Checked here rather than in 'set_bin_type_copies' and
        // 'set_bin_type_copies_min', so that the result doesn't depend on the
        // order in which they are called.
        if (bin_type.copies != -1 && bin_type.copies_min > bin_type.copies) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "bin type " + std::to_string(bin_type_id) + " has "
                    "'copies_min' (" + std::to_string(bin_type.copies_min) + ") "
                    "> 'copies' (" + std::to_string(bin_type.copies) + ").");
        }
        // Update bin_type.copies.
        if (bin_type.copies == -1)
            instance_.bin_types_[bin_type_id].copies = instance_.number_of_items();
        // Update bins_area_sum_.
        instance_.bins_area_sum_ += bin_type.copies * bin_type.area();
        // Update previous_bins_area_ and bin_type_ids_.
        for (BinPos copy = 0; copy < bin_type.copies; ++copy) {
            instance_.bin_type_ids_.push_back(bin_type_id);
            instance_.previous_bins_area_.push_back(previous_bins_area);
            previous_bins_area += bin_type.area();
        }
        // Update largest_bin_cost_.
        if (instance_.largest_bin_cost_ < bin_type.cost)
            instance_.largest_bin_cost_ = bin_type.cost;
        // Update number_of_defects_.
        instance_.number_of_defects_ += bin_type.defects.size();
    }

    // Compute item_type.resources (see its own doc comment).
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        instance_.item_types_[item_type_id].resources.resize(instance_.number_of_bin_types());
    }
    optimizationtools::IndexedSet seen_item_type_ids(instance_.number_of_item_types());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance_.bin_types_[bin_type_id];
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            seen_item_type_ids.clear();
            for (std::size_t consumption_pos = 0;
                    consumption_pos < resource.item_consumptions.size();
                    ++consumption_pos) {
                const std::pair<ItemTypeId, std::vector<double>>& entry
                    = resource.item_consumptions[consumption_pos];
                if (!seen_item_type_ids.add(entry.first)) {
                    throw std::invalid_argument(
                            FUNC_SIGNATURE + ": "
                            "resource " + std::to_string(resource_id) + " of bin type " +
                            std::to_string(bin_type_id) + " has more than one consumption "
                            "entry for item type " + std::to_string(entry.first) + "; "
                            "'add_resource_consumption' may only be called once per "
                            "(item type, resource) pair.");
                }
                if (!entry.second.empty()) {
                    instance_.item_types_[entry.first].resources[bin_type_id]
                        .push_back({resource_id, consumption_pos});
                }
            }
        }
    }

    if (instance_.objective() == Objective::OpenDimensionX
            && instance_.number_of_bins() != 1) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "the instance has objective OpenDimensionX and contains " + std::to_string(instance_.number_of_bins()) + " bins; "
                "an instance with objective OpenDimensionX must contain exactly one bin.");
    }
    if (instance_.objective() == Objective::OpenDimensionY
            && instance_.number_of_bins() != 1) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "the instance has objective OpenDimensionY and contains " + std::to_string(instance_.number_of_bins()) + " bins; "
                "an instance with objective OpenDimensionY must contain exactly one bin.");
    }

    // Check and compute copies_fixed for each item type.
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance_.bin_types_[bin_type_id];
        if (!bin_type.fixed_items.empty()
                && bin_type.copies_min != bin_type.copies) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "bin type " + std::to_string(bin_type_id) + " has fixed items "
                    "but copies_min (" + std::to_string(bin_type.copies_min) + ") "
                    "!= copies (" + std::to_string(bin_type.copies) + "); "
                    "a bin type with fixed items must be mandatory (copies_min == copies).");
        }
        for (const FixedItem& fixed_item: bin_type.fixed_items)
            instance_.item_types_[fixed_item.item_type_id].copies_fixed += bin_type.copies;
    }

    instance_.blocks_cache_ = std::make_shared<BlocksCache>();
    if (original_instance_ != nullptr)
        copy_cache_from_original_instance();
    // The instance cache is not needed anymore: release it so that it can be
    // updated in place (see 'merge_instance_caches').
    instance_cache_.reset();

    // Compute the price of a unit of leftover value: the cost of the bin
    // type of largest value when it is empty divided by this value (the
    // cheapest one if several bin types have this value), so that an empty
    // bin of this type is refunded its cost. The sub-instances keep the
    // price of their original instance.
    instance_.leftover_price_ = 0;
    double largest_value = 0;
    for (const BinType& bin_type: instance_.bin_types_) {
        double value = packingsolver::leftover_value<2>(
                instance_.parameters_.leftover_value_type,
                {(double)(bin_type.rect.w - bin_type.left_trim - bin_type.right_trim),
                 (double)(bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim)},
                {0.0, 0.0},
                false);
        if (value <= 0)
            continue;
        double price = bin_type.cost / value;
        if (value > largest_value
                || (value == largest_value && price < instance_.leftover_price_)) {
            largest_value = value;
            instance_.leftover_price_ = price;
        }
    }
    if (original_instance_ != nullptr)
        instance_.leftover_price_ = original_instance_->leftover_price();

    return std::move(instance_);
}

namespace
{

/**
 * Select the blocks of 'original_blocks' to copy into the bin type
 * 'bin_type_id' of 'instance' if there are more than
 * 'maximum_number_of_blocks' of them which may be copied: the ones with the
 * largest upper bound of the guide of the tree search maximal spaces with
 * the profits of 'instance' (the profit of its items weighted by their
 * profit per unit of area, divided by their number of items to the power
 * 0.3968), the blocks of a single item, and their children.
 *
 * Return, for each block, 1 if it is selected; an empty vector if all the
 * blocks are.
 */
std::vector<char> select_blocks(
        const std::vector<Block>& original_blocks,
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<ItemTypeId>& orig_to_sub_item_type_ids,
        ItemPos maximum_number_of_blocks)
{
    if (maximum_number_of_blocks < 0
            || (ItemPos)original_blocks.size() <= maximum_number_of_blocks) {
        return {};
    }
    const BinType& bin_type = instance.bin_type(bin_type_id);
    bool only_full_blocks = (instance.number_of_item_types() <= 3);

    // Blocks which may be copied, with their profit in the instance.
    std::vector<char> copied(original_blocks.size(), 0);
    std::vector<Profit> profits(original_blocks.size(), 0);
    std::vector<std::pair<double, ItemPos>> scored_block_ids;
    std::vector<char> selected(original_blocks.size(), 0);
    for (ItemPos block_id = 0;
            block_id < (ItemPos)original_blocks.size();
            ++block_id) {
        const Block& block = original_blocks[block_id];
        if (block.rect.w > bin_type.rect.w
                || block.rect.h > bin_type.rect.h) {
            continue;
        }
        if (only_full_blocks && block.fill_rate() != 1.0)
            continue;
        if (!block.is_simple
                && (!copied[block.child_1_id] || !copied[block.child_2_id])) {
            continue;
        }
        bool available = true;
        for (const std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies) {
            ItemTypeId item_type_id = orig_to_sub_item_type_ids[item_copy.first];
            if (item_type_id == -1
                    || item_copy.second > instance.item_type(item_type_id).copies) {
                available = false;
                break;
            }
        }
        if (!available)
            continue;
        copied[block_id] = 1;
        if (block.is_simple) {
            ItemTypeId item_type_id = orig_to_sub_item_type_ids[block.item_copies.front().first];
            profits[block_id] = block.number_of_items * instance.item_type(item_type_id).profit;
        } else {
            profits[block_id] = profits[block.child_1_id] + profits[block.child_2_id];
        }
        if (block.number_of_items == 1) {
            selected[block_id] = 1;
            continue;
        }
        double score = (profits[block_id] > 0)?
            profits[block_id] * profits[block_id] / block.item_area
            * std::pow((double)block.number_of_items, -0.3968):
            0.0;
        scored_block_ids.push_back({score, block_id});
    }

    // The best blocks.
    if ((ItemPos)scored_block_ids.size() > maximum_number_of_blocks) {
        std::nth_element(
                scored_block_ids.begin(),
                scored_block_ids.begin() + maximum_number_of_blocks,
                scored_block_ids.end(),
                [](
                    const std::pair<double, ItemPos>& scored_block_id_1,
                    const std::pair<double, ItemPos>& scored_block_id_2)
                {
                    return scored_block_id_1.first > scored_block_id_2.first;
                });
        scored_block_ids.resize(maximum_number_of_blocks);
    }
    for (const std::pair<double, ItemPos>& scored_block_id: scored_block_ids)
        selected[scored_block_id.second] = 1;

    // Their children, which are before them.
    for (ItemPos block_id = (ItemPos)original_blocks.size() - 1;
            block_id >= 0;
            --block_id) {
        const Block& block = original_blocks[block_id];
        if (selected[block_id] && !block.is_simple) {
            selected[block.child_1_id] = 1;
            selected[block.child_2_id] = 1;
        }
    }
    return selected;
}

}

std::vector<std::vector<Block>> packingsolver::rectangleguillotine::copy_blocks(
        const std::vector<const std::vector<Block>*>& original_blocks,
        const Instance& instance,
        const std::vector<ItemTypeId>& orig_to_sub_item_type_ids,
        ItemPos maximum_number_of_blocks)
{
    std::vector<bool> new_item_type(instance.number_of_item_types(), true);
    for (ItemTypeId item_type_id: orig_to_sub_item_type_ids)
        if (item_type_id != -1)
            new_item_type[item_type_id] = false;

    // With at most 3 item types, 'compute_blocks' only keeps the
    // blocks without waste.
    bool only_full_blocks = (instance.number_of_item_types() <= 3);
    std::vector<std::vector<Block>> blocks(instance.number_of_bin_types());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        if (original_blocks[bin_type_id] != nullptr) {
            const std::vector<Block>& bin_type_original_blocks = *original_blocks[bin_type_id];
            // Keep the blocks which fit in the bin, whose items are
            // available in the sub-instance and which don't exceed the
            // capacity of a resource which is not penalized. A combined
            // block is only kept if its two children are, so that the
            // children of a block are still before it.
            std::vector<char> selected = select_blocks(
                    bin_type_original_blocks,
                    instance,
                    bin_type_id,
                    orig_to_sub_item_type_ids,
                    maximum_number_of_blocks);
            std::vector<ItemPos> orig_to_sub_block_ids(bin_type_original_blocks.size(), -1);
            for (ItemPos original_block_id = 0;
                    original_block_id < (ItemPos)bin_type_original_blocks.size();
                    ++original_block_id) {
                if (!selected.empty() && !selected[original_block_id])
                    continue;
                const Block& original_block = bin_type_original_blocks[original_block_id];
                if (original_block.rect.w > bin_type.rect.w
                        || original_block.rect.h > bin_type.rect.h) {
                    continue;
                }
                if (only_full_blocks && original_block.fill_rate() != 1.0)
                    continue;
                if (!original_block.is_simple
                        && (orig_to_sub_block_ids[original_block.child_1_id] == -1
                            || orig_to_sub_block_ids[original_block.child_2_id] == -1)) {
                    continue;
                }
                Block block = original_block;
                bool available = true;
                for (std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies) {
                    item_copy.first = orig_to_sub_item_type_ids[item_copy.first];
                    if (item_copy.first == -1
                            || item_copy.second > instance.item_type(item_copy.first).copies) {
                        available = false;
                        break;
                    }
                }
                if (!available)
                    continue;
                std::sort(block.item_copies.begin(), block.item_copies.end());
                // The resources of the bin types may differ from the
                // original ones.
                block.resource_consumption = compute_resource_consumption(
                        instance, bin_type_id, block.item_copies);
                block.resource_ids = compute_resource_ids(
                        instance,
                        bin_type_id,
                        block.item_copies);
                if (!resource_feasible(instance, bin_type_id, {}, block.resource_consumption))
                    continue;
                if (block.is_simple) {
                    block.item_type_id = block.item_copies.front().first;
                    block.item_profit = block.number_of_items
                        * instance.item_type(block.item_type_id).profit;
                } else {
                    block.child_1_id = orig_to_sub_block_ids[original_block.child_1_id];
                    block.child_2_id = orig_to_sub_block_ids[original_block.child_2_id];
                    block.item_profit = blocks[bin_type_id][block.child_1_id].item_profit
                        + blocks[bin_type_id][block.child_2_id].item_profit;
                }
                orig_to_sub_block_ids[original_block_id] = (ItemPos)blocks[bin_type_id].size();
                blocks[bin_type_id].push_back(std::move(block));
            }
        }

        // Simple blocks of the new item types.
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            if (!new_item_type[item_type_id])
                continue;
            for (Block& block: compute_simple_blocks(instance, bin_type_id, item_type_id)) {
                if (only_full_blocks && block.fill_rate() != 1.0)
                    continue;
                blocks[bin_type_id].push_back(std::move(block));
            }
        }
    }
    return blocks;
}

void InstanceBuilder::copy_cache_from_original_instance()
{
    const Instance& original_instance = *original_instance_;
    BlocksCache& original_blocks_cache = *original_instance.blocks_cache_;

    // The blocks are only valid with the same cut thickness, if all the bin
    // types come from the original instance, and if the bins are not larger
    // than the original ones.
    if (instance_.parameters().cut_thickness
            != original_instance.parameters().cut_thickness) {
        return;
    }
    std::vector<BinTypeId> sub_to_orig_bin_type_ids(instance_.number_of_bin_types(), -1);
    for (BinTypeId original_bin_type_id = 0;
            original_bin_type_id < (BinTypeId)orig_to_sub_bin_type_ids_.size();
            ++original_bin_type_id) {
        BinTypeId bin_type_id = orig_to_sub_bin_type_ids_[original_bin_type_id];
        if (bin_type_id != -1)
            sub_to_orig_bin_type_ids[bin_type_id] = original_bin_type_id;
    }
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        BinTypeId original_bin_type_id = sub_to_orig_bin_type_ids[bin_type_id];
        if (original_bin_type_id == -1)
            return;
        const BinType& bin_type = instance_.bin_type(bin_type_id);
        const BinType& original_bin_type = original_instance.bin_type(original_bin_type_id);
        if (bin_type.rect.w > original_bin_type.rect.w
                || bin_type.rect.h > original_bin_type.rect.h) {
            return;
        }
    }

    // The blocks of an item type are kept if it comes from the original
    // instance with the same dimensions and orientation. The other item
    // types are new: only their simple blocks are added.
    std::vector<ItemTypeId> orig_to_sub_item_type_ids(
            original_instance.number_of_item_types(),
            -1);
    for (ItemTypeId original_item_type_id = 0;
            original_item_type_id < (ItemTypeId)orig_to_sub_item_type_ids_.size();
            ++original_item_type_id) {
        ItemTypeId item_type_id = orig_to_sub_item_type_ids_[original_item_type_id];
        if (item_type_id == -1)
            continue;
        const ItemType& item_type = instance_.item_type(item_type_id);
        const ItemType& original_item_type = original_instance.item_type(original_item_type_id);
        if (item_type.rect.w != original_item_type.rect.w
                || item_type.rect.h != original_item_type.rect.h
                || item_type.oriented != original_item_type.oriented) {
            continue;
        }
        orig_to_sub_item_type_ids[original_item_type_id] = item_type_id;
    }

    if (!use_instance_cache_) {
        // Only the blocks already computed are copied, without waiting for a
        // computation in progress in another thread.
        if (original_blocks_cache.computed.load(std::memory_order_acquire)) {
            std::vector<const std::vector<Block>*> original_blocks(instance_.number_of_bin_types());
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < instance_.number_of_bin_types();
                    ++bin_type_id) {
                original_blocks[bin_type_id]
                    = &original_blocks_cache.blocks[sub_to_orig_bin_type_ids[bin_type_id]];
            }
            instance_.blocks_cache_->blocks = copy_blocks(
                    original_blocks,
                    instance_,
                    orig_to_sub_item_type_ids);
            instance_.blocks_cache_->computed = true;
        } else if (original_blocks_cache.generate_for_sub_instances) {
            // The blocks will be generated for the original instance: copy
            // them once they are needed.
            instance_.blocks_cache_->deferred_original_instance = &original_instance;
            instance_.blocks_cache_->deferred_sub_to_orig_bin_type_ids = sub_to_orig_bin_type_ids;
            instance_.blocks_cache_->deferred_orig_to_sub_item_type_ids = orig_to_sub_item_type_ids;
        }
        return;
    }

    // Copy the blocks of the instance cache, or, for the bin types for which
    // it has none, the blocks of the original instance if they are already
    // computed.
    bool original_computed = original_blocks_cache.computed.load(std::memory_order_acquire);
    std::vector<ItemPos> original_item_copies(original_instance.number_of_item_types(), 0);
    for (ItemTypeId original_item_type_id = 0;
            original_item_type_id < original_instance.number_of_item_types();
            ++original_item_type_id) {
        ItemTypeId item_type_id = orig_to_sub_item_type_ids[original_item_type_id];
        if (item_type_id != -1)
            original_item_copies[original_item_type_id] = instance_.item_type(item_type_id).copies;
    }
    std::vector<const std::vector<Block>*> original_blocks(instance_.number_of_bin_types(), nullptr);
    std::vector<bool> complete(instance_.number_of_bin_types(), false);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        BinTypeId original_bin_type_id = sub_to_orig_bin_type_ids[bin_type_id];
        if (instance_cache_ != nullptr
                && !instance_cache_->blocks[original_bin_type_id].empty()) {
            original_blocks[bin_type_id] = &instance_cache_->blocks[original_bin_type_id];
            // The blocks are complete if they contain all the blocks of a
            // sub-instance with more copies.
            for (const std::vector<ItemPos>& complete_item_copies:
                    instance_cache_->complete_item_copies[original_bin_type_id]) {
                bool dominated = true;
                for (ItemTypeId original_item_type_id = 0;
                        original_item_type_id < original_instance.number_of_item_types();
                        ++original_item_type_id) {
                    if (original_item_copies[original_item_type_id]
                            > complete_item_copies[original_item_type_id]) {
                        dominated = false;
                        break;
                    }
                }
                if (dominated) {
                    complete[bin_type_id] = true;
                    break;
                }
            }
        } else if (original_computed) {
            original_blocks[bin_type_id] = &original_blocks_cache.blocks[original_bin_type_id];
            complete[bin_type_id] = original_blocks_cache.generated
                && original_blocks_cache.complete[original_bin_type_id];
        }
    }
    // The blocks are generated for the instance, with its profits, if
    // requested (see 'set_instance_cache') or if there are no blocks to copy
    // for a bin type, unless the blocks to copy are all the blocks of the
    // instance.
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        if (!complete[bin_type_id]
                && (generate_instance_cache_
                    || original_blocks[bin_type_id] == nullptr)) {
            instance_.blocks_cache_->generate_for_sub_instances = true;
            return;
        }
    }

    // Only the best blocks are copied (see 'select_blocks'): the time of the
    // tree search maximal spaces grows with the number of blocks.
    const ItemPos maximum_number_of_blocks = 10000;
    instance_.blocks_cache_->blocks = copy_blocks(
            original_blocks,
            instance_,
            orig_to_sub_item_type_ids,
            maximum_number_of_blocks);
    instance_.blocks_cache_->computed = true;
}

std::shared_ptr<const InstanceCache> InstanceBuilder::merge_instance_caches(
        const Instance& instance,
        const std::shared_ptr<const InstanceCache>& instance_cache,
        const InstanceCache& sub_instance_cache,
        const std::vector<ItemTypeId>& sub_to_orig_item_type_ids,
        const std::vector<BinTypeId>& sub_to_orig_bin_type_ids)
{
    // The cache is modified in place if it isn't shared: the caller owns the
    // only reference to it once the sub-instances built with it are built.
    std::shared_ptr<InstanceCache> merged_instance_cache;
    if (instance_cache != nullptr && instance_cache.use_count() == 1) {
        merged_instance_cache = std::const_pointer_cast<InstanceCache>(instance_cache);
    } else if (instance_cache != nullptr) {
        merged_instance_cache = std::make_shared<InstanceCache>(*instance_cache);
    } else {
        merged_instance_cache = std::make_shared<InstanceCache>();
        merged_instance_cache->blocks.resize(instance.number_of_bin_types());
        merged_instance_cache->complete_item_copies.resize(instance.number_of_bin_types());
        merged_instance_cache->block_ids.resize(instance.number_of_bin_types());
        // Start from the blocks of the instance if they are computed.
        const BlocksCache& blocks_cache = *instance.blocks_cache_;
        if (blocks_cache.computed.load(std::memory_order_acquire)) {
            merged_instance_cache->blocks = blocks_cache.blocks;
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < instance.number_of_bin_types();
                    ++bin_type_id) {
                const std::vector<Block>& blocks = merged_instance_cache->blocks[bin_type_id];
                for (ItemPos block_id = 0; block_id < (ItemPos)blocks.size(); ++block_id)
                    merged_instance_cache->block_ids[bin_type_id][make_key(blocks[block_id])] = block_id;
            }
            if (blocks_cache.generated) {
                std::vector<ItemPos> item_copies(instance.number_of_item_types());
                for (ItemTypeId item_type_id = 0;
                        item_type_id < instance.number_of_item_types();
                        ++item_type_id) {
                    item_copies[item_type_id] = instance.item_type(item_type_id).copies;
                }
                for (BinTypeId bin_type_id = 0;
                        bin_type_id < instance.number_of_bin_types();
                        ++bin_type_id) {
                    if (blocks_cache.complete[bin_type_id])
                        merged_instance_cache->complete_item_copies[bin_type_id].push_back(item_copies);
                }
            }
        }
    }

    for (BinTypeId sub_bin_type_id = 0;
            sub_bin_type_id < (BinTypeId)sub_instance_cache.blocks.size();
            ++sub_bin_type_id) {
        BinTypeId bin_type_id = sub_to_orig_bin_type_ids[sub_bin_type_id];
        std::vector<Block>& blocks = merged_instance_cache->blocks[bin_type_id];

        // Add the blocks which are not already in the cache.
        std::unordered_map<BlockKey, ItemPos, BlockKeyHasher, BlockKeyEqual>& block_ids
            = merged_instance_cache->block_ids[bin_type_id];
        const std::vector<Block>& sub_blocks = sub_instance_cache.blocks[sub_bin_type_id];
        std::vector<ItemPos> sub_to_orig_block_ids(sub_blocks.size(), -1);
        for (ItemPos sub_block_id = 0;
                sub_block_id < (ItemPos)sub_blocks.size();
                ++sub_block_id) {
            Block block = sub_blocks[sub_block_id];
            for (std::pair<ItemTypeId, ItemPos>& item_copy: block.item_copies)
                item_copy.first = sub_to_orig_item_type_ids[item_copy.first];
            std::sort(block.item_copies.begin(), block.item_copies.end());
            BlockKey key = make_key(block);
            auto it = block_ids.find(key);
            if (it != block_ids.end()) {
                sub_to_orig_block_ids[sub_block_id] = it->second;
                continue;
            }
            // The profits and the resources of the blocks are computed when
            // they are copied into a sub-instance.
            if (block.is_simple) {
                block.item_type_id = sub_to_orig_item_type_ids[block.item_type_id];
            } else {
                block.child_1_id = sub_to_orig_block_ids[block.child_1_id];
                block.child_2_id = sub_to_orig_block_ids[block.child_2_id];
            }
            ItemPos block_id = (ItemPos)blocks.size();
            sub_to_orig_block_ids[sub_block_id] = block_id;
            block_ids[key] = block_id;
            blocks.push_back(std::move(block));
        }

        for (const std::vector<ItemPos>& sub_item_copies:
                sub_instance_cache.complete_item_copies[sub_bin_type_id]) {
            std::vector<ItemPos> item_copies(instance.number_of_item_types(), 0);
            for (ItemTypeId sub_item_type_id = 0;
                    sub_item_type_id < (ItemTypeId)sub_item_copies.size();
                    ++sub_item_type_id) {
                item_copies[sub_to_orig_item_type_ids[sub_item_type_id]]
                    = sub_item_copies[sub_item_type_id];
            }
            merged_instance_cache->complete_item_copies[bin_type_id].push_back(item_copies);
        }
    }

    return merged_instance_cache;
}
