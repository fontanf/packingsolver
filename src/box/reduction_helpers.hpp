#pragma once

#include "packingsolver/box/instance.hpp"

#include <array>
#include <vector>

namespace packingsolver
{
namespace box
{
namespace reduction_internal
{

/**
 * Return true iff the instance has the static stability or maximum weights
 * above, the constraints which depend on how the items support each other.
 */
bool equilibrium_constraints(const Instance& instance);

/**
 * The consumption schedule 'item_type' has for 'resource_id' in bin type
 * 'bin_type_id' of 'bin_type' (see 'ItemType::resources'), or 'nullptr' if
 * it has none there.
 */
const std::vector<double>* find_item_type_schedule(
        const ItemType& item_type,
        BinTypeId bin_type_id,
        const BinType& bin_type,
        ResourceId resource_id);

/**
 * The set of rotations 'rotations' allows, as a fixed-size boolean array
 * indexed by 'Rotation'.
 */
std::array<bool, NUMBER_OF_ROTATIONS> rotation_set(const std::vector<Rotation>& rotations);

/** Length of 'box' along axis 'axis' ('0' for 'x', '1' for 'y', '2' for 'z'). */
Length box_length(
        const Box& box,
        int axis);

/** Mutable version of 'box_length'. */
Length& box_length(
        Box& box,
        int axis);

/**
 * The dimension of an item (in its own, unrotated frame) that rotation
 * 'rotation' puts along axis 'axis'.
 */
int rotated_dimension(
        Rotation rotation,
        int axis);

/** 'true' iff 'box_1' fits inside 'box_2'. */
bool fits_inside(
        const Box& box_1,
        const Box& box_2);

/** 'true' iff 'box' fits in 'bin_box' with one of the rotations 'rotations'. */
bool fits_in_bin(
        const Box& box,
        const std::vector<Rotation>& rotations,
        const Box& bin_box);

/** Largest value in 'schedule', or 0 if there is none. */
double maximum_consumption(const std::vector<double>* schedule);

/** Smallest value in 'schedule', or 0 if there is none. */
double minimum_consumption(const std::vector<double>* schedule);

}  // namespace reduction_internal
}  // namespace box
}  // namespace packingsolver
