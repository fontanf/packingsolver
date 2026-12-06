#include "box/reduction_helpers.hpp"

#include <algorithm>

namespace packingsolver
{
namespace box
{
namespace reduction_internal
{

bool equilibrium_constraints(const Instance& instance)
{
    return instance.parameters().static_stability
        || instance.has_maximum_weight_above();
}

const std::vector<double>* find_item_type_schedule(
        const ItemType& item_type,
        BinTypeId bin_type_id,
        const BinType& bin_type,
        ResourceId resource_id)
{
    for (const ItemResourceConsumption& entry: item_type.resources[bin_type_id]) {
        if (entry.resource_id == resource_id)
            return &bin_type.resource(resource_id).item_consumptions[entry.consumption_pos].second;
    }
    return nullptr;
}

std::array<bool, NUMBER_OF_ROTATIONS> rotation_set(const std::vector<Rotation>& rotations)
{
    std::array<bool, NUMBER_OF_ROTATIONS> set{};
    for (Rotation rotation: rotations)
        set[(int)rotation] = true;
    return set;
}

Length box_length(
        const Box& box,
        int axis)
{
    return (axis == 0)? box.x: (axis == 1)? box.y: box.z;
}

Length& box_length(
        Box& box,
        int axis)
{
    return (axis == 0)? box.x: (axis == 1)? box.y: box.z;
}

int rotated_dimension(
        Rotation rotation,
        int axis)
{
    Box box = {0, 1, 2};
    return (int)box_length(box.rotate(rotation), axis);
}

bool fits_inside(
        const Box& box_1,
        const Box& box_2)
{
    return box_1.x <= box_2.x
        && box_1.y <= box_2.y
        && box_1.z <= box_2.z;
}

bool fits_in_bin(
        const Box& box,
        const std::vector<Rotation>& rotations,
        const Box& bin_box)
{
    for (Rotation rotation: rotations)
        if (fits_inside(box.rotate(rotation), bin_box))
            return true;
    return false;
}

double maximum_consumption(const std::vector<double>* schedule)
{
    if (schedule == nullptr || schedule->empty())
        return 0.0;
    return *std::max_element(schedule->begin(), schedule->end());
}

double minimum_consumption(const std::vector<double>* schedule)
{
    if (schedule == nullptr || schedule->empty())
        return 0.0;
    return *std::min_element(schedule->begin(), schedule->end());
}

}  // namespace reduction_internal
}  // namespace box
}  // namespace packingsolver
