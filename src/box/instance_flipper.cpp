#include "box/instance_flipper.hpp"

#include "packingsolver/box/instance_builder.hpp"
#include "packingsolver/box/solution_builder.hpp"

using namespace packingsolver;
using namespace packingsolver::box;

Point packingsolver::box::convert_point_back(
        const Point& point,
        Direction direction)
{
    if (direction == Direction::X) {
        return Point{point.x, point.y, point.z};
    } else if (direction == Direction::Y) {
        return Point{point.y, point.x, point.z};
    } else if (direction == Direction::Z) {
        return Point{point.z, point.y, point.x};
    }
    throw std::runtime_error(FUNC_SIGNATURE);
    return Point();
}

static const int map_y[] = {1, 0, 3, 2, 5, 4};
static const int map_z[] = {2, 5, 0, 4, 3, 1};

Rotation packingsolver::box::get_flipped_rotation(
        Rotation r,
        Direction direction)
{
    if (direction == Direction::X) {
        return r;
    } else if (direction == Direction::Y) {
        return static_cast<Rotation>(map_y[(int)r]);
    } else if (direction == Direction::Z) {
        return static_cast<Rotation>(map_z[(int)r]);
    }
    throw std::runtime_error(FUNC_SIGNATURE);
    return r;
}

std::vector<Rotation> InstanceFlipper::flip_rotations(
        const std::vector<Rotation>& rotations) const
{
    std::vector<Rotation> flipped;
    for (Rotation r: rotations)
        flipped.push_back(get_flipped_rotation(r, direction_));
    return flipped;
}

Instance InstanceFlipper::flip(
        const Instance& instance)
{
    InstanceBuilder flipped_instance_builder;
    if (instance.objective() == Objective::OpenDimensionY
            || instance.objective() == Objective::OpenDimensionZ) {
        flipped_instance_builder.set_objective(Objective::OpenDimensionX);
    } else {
        flipped_instance_builder.set_objective(instance.objective());
    }
    box::Parameters flipped_instance_parameters = instance.parameters();
    // The axes are swapped, so the weights may not act along z in the flipped
    // instance: the static stability and the maximum weights above (which
    // aren't copied to the flipped item types) are checked on the unflipped
    // solutions.
    flipped_instance_parameters.static_stability = false;
    flipped_instance_builder.set_parameters(flipped_instance_parameters);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        Length flipped_x = bin_type.box.x;
        Length flipped_y = bin_type.box.y;
        Length flipped_z = bin_type.box.z;
        if (direction_ == Direction::Y) {
            flipped_x = bin_type.box.y;
            flipped_y = bin_type.box.x;
        } else if (direction_ == Direction::Z) {
            flipped_x = bin_type.box.z;
            flipped_z = bin_type.box.x;
        }
        BinTypeId flipped_bin_type_id = flipped_instance_builder.add_bin_type(
                flipped_x,
                flipped_y,
                flipped_z);
        flipped_instance_builder.set_bin_type_cost(
                flipped_bin_type_id,
                bin_type.cost);
        flipped_instance_builder.set_bin_type_copies(
                flipped_bin_type_id,
                bin_type.copies);
        flipped_instance_builder.set_bin_type_copies_min(
                flipped_bin_type_id,
                bin_type.copies_min);
        flipped_instance_builder.set_bin_type_maximum_weight(
                flipped_bin_type_id,
                bin_type.maximum_weight);
        // Copy resources (their consumptions are copied below, once item
        // types have been added).
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            ResourceId flipped_resource_id = flipped_instance_builder.add_bin_type_resource(
                    flipped_bin_type_id,
                    resource.capacity,
                    resource.penalize,
                    resource.penalty);
            flipped_instance_builder.set_bin_type_resource_tolerance(
                    flipped_bin_type_id,
                    flipped_resource_id,
                    resource.tolerance);
        }
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        ItemTypeId flipped_item_type_id = flipped_instance_builder.add_item_type(
                item_type.box.x,
                item_type.box.y,
                item_type.box.z);
        flipped_instance_builder.set_item_type_profit(
                flipped_item_type_id,
                item_type.profit);
        flipped_instance_builder.set_item_type_copies(
                flipped_item_type_id,
                item_type.copies);
        flipped_instance_builder.set_item_type_copies_min(
                flipped_item_type_id,
                item_type.copies_min);
        for (Rotation r: flip_rotations(item_type.rotations))
            flipped_instance_builder.add_item_type_rotation(flipped_item_type_id, r);
        flipped_instance_builder.set_item_type_weight(
                flipped_item_type_id,
                item_type.weight);
    }
    // Copy resource consumptions, now that both bin and item types have
    // been added (bin type ids and item type ids line up 1:1 with
    // 'instance's own, so no remapping is needed).
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource.item_consumptions) {
                flipped_instance_builder.add_resource_consumption(
                        bin_type_id,
                        resource_id,
                        entry.first,
                        entry.second);
            }
        }
    }
    return flipped_instance_builder.build();
}

Solution InstanceFlipper::unflip_solution(const Solution& flipped_solution) const
{
    SolutionBuilder solution_builder(instance_orig_);
    for (BinPos bin_pos = 0;
            bin_pos < flipped_solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& flipped_bin = flipped_solution.bin(bin_pos);
        solution_builder.add_bin(
                flipped_bin.bin_type_id,
                flipped_bin.copies);
        for (const SolutionItem& flipped_item: flipped_bin.items) {
            Point bl_corner = convert_point_back(flipped_item.bl_corner, direction_);
            Rotation original_rotation = get_flipped_rotation(flipped_item.rotation, direction_);
            solution_builder.add_item(
                    bin_pos,
                    flipped_item.item_type_id,
                    bl_corner,
                    original_rotation);
        }
    }
    return solution_builder.build();
}
