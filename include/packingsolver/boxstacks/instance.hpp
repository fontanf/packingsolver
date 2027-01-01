#pragma once

#include "packingsolver/algorithms/common.hpp"
#include "packingsolver/algorithms/resource.hpp"
#include "packingsolver/algorithms/truck.hpp"
#include "packingsolver/rectangle/instance.hpp"

#include <array>
#include <functional>
#include <vector>

namespace packingsolver
{
namespace boxstacks
{

using Direction = rectangle::Direction;

/**
 * The 6 rotations of a 3D item.
 *
 * Each enumerator name encodes where the item's (x, y, z) dimensions end up
 * after the rotation — e.g. XYZ is the identity, YXZ swaps x and y.
 *
 * | Rotation | placed-x | placed-y | placed-z |
 * |----------|----------|----------|----------|
 * | XYZ      | x        | y        | z        |
 * | YXZ      | y        | x        | z        |
 * | ZYX      | z        | y        | x        |
 * | YZX      | y        | z        | x        |
 * | XZY      | x        | z        | y        |
 * | ZXY      | z        | x        | y        |
 */
enum class Rotation
{
    XYZ = 0,
    YXZ = 1,
    ZYX = 2,
    YZX = 3,
    XZY = 4,
    ZXY = 5,
};

/** Total number of 3D item rotations. */
constexpr int NUMBER_OF_ROTATIONS = 6;

std::ostream& operator<<(
        std::ostream& os,
        Rotation rotation);

std::string to_string(Rotation rotation);

Rotation rotation_from_string(const std::string& str);

/**
 * Leftover of a bin, for the 'BinPackingWithLeftovers' objective.
 *
 * The leftover is the bin minus the box used by the stacks, the used box
 * being the box from the origin of the bin to the stacks along the
 * dimensions of the mode, and the whole bin along the other dimensions (the
 * whole height of the bin in all the modes). For example, with 'X', the used
 * box is 'x_max * bin.y * bin.z', and the leftover is a box; with 'XY', it is
 * 'x_max * y_max * bin.z'. With 'XYCut', the leftover of 'XY' is cut into two
 * boxes, along the best of the two cuts at x_max and at y_max. With
 * 'Staircase', the leftover is the bin minus the union of the boxes between
 * the origin of the bin and the opposite corner of each stack, over the
 * whole height of the bin.
 *
 * The value of the leftover is computed from its shape (see
 * 'leftover_value').
 */
enum class LeftoverMode
{
    X,
    Y,
    XY,
    XYCut,
    Staircase,
};

std::istream& operator>>(
        std::istream& in,
        LeftoverMode& leftover_mode);

std::ostream& operator<<(
        std::ostream& os,
        LeftoverMode leftover_mode);

struct Point
{
    /** x-coordinate. */
    Length x;

    /** y-coordinate. */
    Length y;

    /** z-coordinate. */
    Length z;
};

std::ostream& operator<<(
        std::ostream& os,
        Point xyz);

struct Box
{
    /** x-length. */
    Length x;

    /** y-length. */
    Length y;

    /** z-length. */
    Length z;

    /** Get the volume of the box. */
    Volume volume() const { return x * y * z; }

    /** Get the length of the largest size of the box. */
    Length max() const { return std::max(std::max(x, y), z); }
};

std::ostream& operator<<(
        std::ostream& os,
        Box box);

/**
 * Get the box used in a bin of dimensions 'bin' whose stacks end at 'x_max'
 * and 'y_max', for a leftover mode (see 'LeftoverMode'): the leftover is the
 * volume of the bin minus the volume of this box.
 */
inline Box leftover_mode_used_box(
        LeftoverMode leftover_mode,
        const Box& bin,
        Length x_max,
        Length y_max)
{
    return {
        (leftover_mode == LeftoverMode::Y)? bin.x: x_max,
        (leftover_mode == LeftoverMode::X)? bin.y: y_max,
        bin.z};
}

/**
 * Get the value of the leftover of a bin of dimensions 'bin' whose stacks end
 * at 'x_max' and 'y_max', for a leftover value type and a leftover mode.
 *
 * With 'LeftoverValueType::SquaredArea', the value of a leftover is the
 * square of its volume (the sum of the squares of the volumes of its pieces
 * if it is cut).
 * With 'LeftoverValueType::Depth', it is the integral, over its points, of
 * their distance to its edge (see 'algorithms/leftover.hpp'): its volume
 * times the average distance of its points to its edge, so a compact
 * leftover is worth more than a thin one of the same volume. An empty bin is
 * worth 'leftover_value(leftover_value_type, leftover_mode, bin, 0, 0)'.
 *
 * For 'LeftoverMode::Staircase', the value depends on the staircase of the
 * stacks (see 'staircase_leftover_value'); this function returns the value
 * of the leftover of 'XY', which is the same for an empty bin.
 */
double leftover_value(
        LeftoverValueType leftover_value_type,
        LeftoverMode leftover_mode,
        const Box& bin,
        Length x_max,
        Length y_max);

/**
 * Get the value of the leftover of a bin of dimensions 'bin' for
 * 'LeftoverMode::Staircase': the bin minus the union of the boxes
 * [0, x] x [0, y] x [0, bin.z] of the extents (x, y) given, for a leftover
 * value type.
 */
double staircase_leftover_value(
        LeftoverValueType leftover_value_type,
        const Box& bin,
        const std::vector<std::array<Length, 2>>& extents);

////////////////////////////////////////////////////////////////////////////////
///////////////////////// Item type, Bin type, Defect //////////////////////////
////////////////////////////////////////////////////////////////////////////////

/**
 * Group structure.
 *
 * Item types from the same group are delivered together.
 *
 * The way groups are packed in the bins depends on the unloading constraint
 * type of the instance.
 */
struct Group
{
    /** Item types belonging to this group. */
    std::vector<ItemTypeId> item_types;

    /** Number of items. */
    ItemPos number_of_items = 0;
};

/**
 * Item type structure for a problem of type 'boxstacks'.
 */
struct ItemType
{
    /** Dimensions of the item type. */
    Box box;

    /** Profit of the item type. */
    Profit profit;

    /** Number of copies of the item type. */
    ItemPos copies;

    /**
     * Minimum number of copies of the item type to pack.
     *
     * Set to '-1' before 'InstanceBuilder::build()' resolves it: '0' for
     * objective 'Knapsack' (packing an item type is optional), 'copies' for
     * every other objective (every copy of every item type must be packed).
     */
    ItemPos copies_min = -1;

    /** Group of the item type for the unloading constraint. */
    GroupId group_id;

    /**
     * Allowed rotations of the item type.
     *
     * Rotations
     * - 0: x -> x, y -> y, z -> z (no rotation)
     * - 1: x -> y, y -> x, z -> z
     * - 2: x -> z, y -> y, z -> x
     * - 3: x -> y, y -> z, z -> x
     * - 4: x -> x, y -> z, z -> y
     * - 5: x -> z, y -> x, z -> y
     *
     * Only rotations 0 and 1 are allowed, since items are packed upright in
     * stacks.
     */
    std::vector<Rotation> rotations;

    /** Weight of the item type. */
    Weight weight = 0;

    /**
     * Stackability id.
     *
     * An item can be packed over another item only if they have the same
     * 'stackability_id'. Item types with the same 'stackability_id' must have
     * the same x and y dimensions.
     */
    StackabilityId stackability_id = 0;

    /**
     * Nesting height.
     *
     * Height to remove when the item is packed above another item. It must
     * be non-negative.
     */
    Length nesting_height = 0;

    /**
     * Maximum stackability.
     *
     * Maximum number of items in a stack containing this item type.
     */
    ItemPos maximum_stackability = std::numeric_limits<ItemPos>::max();

    /** Maximum weight of the items packed above items of this type. */
    Weight maximum_weight_above = std::numeric_limits<Weight>::infinity();

    /*
     * Computed attributes
     */

    Length x(Rotation rotation) const
    {
        switch (rotation) {
        case Rotation::XYZ: return box.x;
        case Rotation::YXZ: return box.y;
        case Rotation::ZYX: return box.z;
        case Rotation::YZX: return box.y;
        case Rotation::XZY: return box.x;
        case Rotation::ZXY: return box.z;
        default:
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "incorrect rotation value: '"
                    + std::to_string((int)rotation) + "'");
        }
    }

    Length y(Rotation rotation) const
    {
        switch (rotation) {
        case Rotation::XYZ: return box.y;
        case Rotation::YXZ: return box.x;
        case Rotation::ZYX: return box.y;
        case Rotation::YZX: return box.z;
        case Rotation::XZY: return box.z;
        case Rotation::ZXY: return box.x;
        default:
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "incorrect rotation value: '"
                    + std::to_string((int)rotation) + "'");
        }
    }

    Length z(Rotation rotation) const
    {
        switch (rotation) {
        case Rotation::XYZ: return box.z;
        case Rotation::YXZ: return box.z;
        case Rotation::ZYX: return box.x;
        case Rotation::YZX: return box.x;
        case Rotation::XZY: return box.y;
        case Rotation::ZXY: return box.y;
        default:
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "incorrect rotation value: '"
                    + std::to_string((int)rotation) + "'");
        }
    }

    /** Get the volume of the item type. */
    inline Volume volume() const { return box.volume(); }

    inline Area area() const { return box.x * box.y; }

    inline Volume space() const { return volume(); }

    inline bool can_rotate(Rotation rotation) const
    {
        for (Rotation r: rotations)
            if (r == rotation) return true;
        return false;
    }

    /** Number of fixed copies of the item type (pre-placed in bin types). */
    ItemPos copies_fixed = 0;

    /**
     * For each bin type (indexed by bin_type_id - a resource's id is only
     * ever local to one bin type, see 'BinType::resources'), the bin
     * type's resources this item type has a non-zero consumption for,
     * together with the position of this item type's own entry in each
     * resource's own 'Resource::item_consumptions' (see
     * 'ItemResourceConsumption') - so a caller can jump straight to its
     * schedule with no search.
     */
    std::vector<std::vector<ItemResourceConsumption>> resources;
};

std::ostream& operator<<(
        std::ostream& os,
        const ItemType& item_type);

struct FixedItem
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Position of the bottom-left corner of the stack. */
    Point bl_corner;

    /** Initial z-coordinate of the item. */
    Length z_start;

    /** Rotation of the item. */
    Rotation rotation;
};

/**
 * Bin type structure for a problem of type 'boxstacks'.
 */
struct BinType
{
    /** Dimensions of the bin type. */
    Box box;

    /** Cost of the bin type. */
    Profit cost;

    /**
     * Cost of each pattern cut from this bin type, for the
     * 'VariableSizedBinPackingCuttingCost' objective. Not supported yet by
     * this problem type: always 0.
     */
    Profit pattern_cost = 0;

    /** Maximum number of copies of the bin type. */
    BinPos copies;

    /** Minimum number of copies to use of the bin type. */
    BinPos copies_min;

    /** Defects of the bin type. */
    std::vector<rectangle::Defect> defects;

    /** Maximum weight. */
    Weight maximum_weight = std::numeric_limits<Weight>::infinity();

    /**
     * Maximum stack density (in Weight / Length^2).
     *
     * The density is computed as the weight of the stack divided by its area.
     */
    double maximum_stack_density = std::numeric_limits<double>::max();

    /** Semi-trailer truck data. */
    SemiTrailerTruckData semi_trailer_truck_data;

    /** Fixed items pre-placed in every bin of this type. */
    std::vector<FixedItem> fixed_items;

    /** Resources of this bin type; a resource's id is its index in this vector. */
    std::vector<Resource> resources;

    /*
     * Computed attributes
     */

    /** Get the floor area of the bin type. */
    inline Area area() const { return box.x * box.y; }

    /** Get the volume of the bin type. */
    inline Volume volume() const { return box.volume(); }

    inline Volume space() const { return volume(); }

    /** Get the number of resources of this bin type. */
    inline ResourceId number_of_resources() const { return resources.size(); }

    /** Get a resource of this bin type. */
    inline const Resource& resource(ResourceId resource_id) const { return resources[resource_id]; }

};

std::ostream& operator<<(
        std::ostream& os,
        const BinType& bin_type);

struct Parameters
{
    /** Unloading constraint. */
    rectangle::UnloadingConstraint unloading_constraint = rectangle::UnloadingConstraint::None;

    /** Leftover mode (see 'LeftoverMode'). */
    LeftoverMode leftover_mode = LeftoverMode::XY;

    /**
     * How the value of the leftover of a bin is computed, for the
     * BinPackingWithLeftovers objective (see 'LeftoverValueType').
     */
    LeftoverValueType leftover_value_type = LeftoverValueType::SquaredArea;

    /**
     * For the BinPackingWithLeftovers objective, also compare the solutions
     * on the sum of the leftover values of the bins and on the sum of their
     * staircase leftover values, after the leftover value and the staircase
     * leftover value of the last bin.
     */
    bool leftover_all_bins = true;

    /**
     * 'true' iff weight constraints must be satisfied for all items belonging
     * to a larger or equal group.
     */
    std::vector<bool> check_weight_constraints;

    /**
     * Absolute tolerance used by 'strictly_greater_weight' / 'strictly_lesser_weight'
     * / 'equal_weight' for bin weight comparisons.
     *
     * Computed once by 'InstanceBuilder::build()' from the highest
     * non-infinite maximum weight among the instance's bin types, including
     * semi-trailer truck axle weight limits where set (or left untouched if
     * a non-zero value was already propagated from a parent instance's
     * parameters via 'InstanceBuilder::set_parameters()', e.g. when building
     * a sub-instance of a decomposition) - not meant to be set directly.
     */
    Weight weight_tolerance = 0.0;
};

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////// Instance ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

class Solution;

/**
 * User-provided feasibility callback.
 *
 * Called on a fully-built Solution in addition to the built-in feasibility
 * checks; see 'FeasibilityCallbackResult' for what it may return.
 */
using FeasibilityCallback = std::function<FeasibilityCallbackResult(const Solution&)>;

/**
 * Instance class for a problem of type "boxstacks".
 */
class Instance
{

public:

    /*
     * Getters
     */

    /** Get the problem type. */
    static inline ProblemType type() { return ProblemType::BoxStacks; };

    /** Get the objective of the problem. */
    inline Objective objective() const { return objective_; }

    /**
     * Get the knapsack goal: for the 'Knapsack' objective, a solution whose
     * profit reaches it is considered optimal, and the search stops (e.g. a
     * pricing problem of a column generation, which only needs a column of
     * negative reduced cost). Infinite by default.
     */
    inline Profit knapsack_goal() const { return knapsack_goal_; }

    /**
     * Get the knapsack cutoff: for the 'Knapsack' objective, the solutions
     * whose profit is below it are not useful, so the search stops as soon
     * as the bound proves that no solution reaches it (e.g. a dual pricing
     * problem of a column generation, which only needs a column good enough
     * to prevent the node from being cut, or a bound proving that the node
     * is cut). Minus infinity by default.
     */
    inline Profit knapsack_cutoff() const { return knapsack_cutoff_; }

    /*
     * Getters: parameters
     */

    /** Get parameters. */
    const Parameters& parameters() const { return parameters_; }

    /** Get the feasibility callback. */
    inline const FeasibilityCallback& feasibility_callback() const { return feasibility_callback_; }

    /** Get unloading constraint type. */
    inline rectangle::UnloadingConstraint unloading_constraint() const { return parameters_.unloading_constraint; }

    inline bool check_weight_constraints(GroupId group_id) const { if (group_id >= (GroupId)parameters_.check_weight_constraints.size()) return true; return parameters_.check_weight_constraints[group_id]; }

    /*
     * Getters: bin types
     */

    /** Get the number of bin types. */
    inline BinTypeId number_of_bin_types() const { return bin_types_.size(); }

    /** Get a bin type. */
    inline const BinType& bin_type(BinTypeId bin_type_id) const { return bin_types_[bin_type_id]; }

    /**
     * Get the price of a unit of leftover value, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the cost of the bin
     * type of largest leftover value when it is empty, divided by this value
     * (the cheapest one if several bin types have this value).
     *
     * A sub-instance built with 'InstanceBuilder::set_original_instance'
     * keeps the price of its original instance.
     */
    inline double leftover_price() const { return leftover_price_; }

    /**
     * Get the refund of a leftover, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: its value times the
     * leftover price.
     *
     * The refund only depends on the leftover, not on the bin it comes from:
     * two solutions which buy the same bins and leave the same leftovers in
     * stock have the same net cost. An empty bin of the largest bin type is
     * refunded its cost.
     */
    inline Profit leftover_refund(double leftover_value) const
    {
        return leftover_price_ * leftover_value;
    }

    /** Get the number of bins. */
    inline BinPos number_of_bins() const { return bin_type_ids_.size(); }

    /** Get the id of a bin at a given position. */
    inline BinTypeId bin_type_id(BinPos bin_pos) const { return bin_type_ids_[bin_pos]; }

    /** Get the total volume of the bins. */
    inline Volume bin_volume() const { return bin_volume_; }

    /** Get the total floor area of the bins. */
    inline Area bin_area() const { return bin_area_; }

    /** Get the total weight of the bins. */
    inline Weight bin_weight() const { return bin_weight_; }

    /** Get the absolute tolerance for bin weight comparisons. */
    inline Weight weight_tolerance() const { return parameters_.weight_tolerance; }

    /** Get the number of defects. */
    inline DefectId number_of_defects() const { return number_of_defects_; }

    /** Get the total volume of the bins before bin i_pos. */
    inline Area previous_bin_volume(BinPos bin_pos) const { return previous_bins_volume_[bin_pos]; }

    /*
     * Getters: item types
     */

    /* Get the number of item types. */
    inline ItemTypeId number_of_item_types() const { return item_types_.size(); }

    /** Get an item type. */
    inline const ItemType& item_type(ItemTypeId item_type_id) const { return item_types_[item_type_id]; }

    /** Get the number of items. */
    inline ItemPos number_of_items() const { return number_of_items_; }

    /** Get the number of groups. */
    inline StackId number_of_groups() const { return groups_.size(); }

    /** Get the total volume of the items. */
    inline Volume item_volume() const { return item_volume_; }

    /** Get the mean volume of the items. */
    inline Volume mean_volume() const { return item_volume_ / number_of_items(); }

    /** Get the total weight of the items. */
    inline Weight item_weight() const { return item_weight_; }

    /** Get the total profit of the items. */
    inline Profit item_profit() const { return item_profit_; }

    /** Get the id of the item type with largest efficiency. */
    inline ItemTypeId largest_efficiency_item_type_id() const { return largest_efficiency_item_type_id_; }

    /** Return true iff all items have infinite copies. */
    inline bool unbounded_knapsack() const { return all_item_types_infinite_copies_; }

    /** Get a group. */
    inline const Group& group(GroupId group_id) const { return groups_[group_id]; }

    /**
     * Return 'true' iff item type 'item_type_id' fits (in some allowed
     * rotation) in bin type 'bin_type_id'.
     */
    bool item_type_fits_bin_type(
            ItemTypeId item_type_id,
            BinTypeId bin_type_id) const;

    /**
     * Return 'true' iff item type 'item_type_id' fits (in some allowed
     * rotation) in at least one bin type.
     */
    bool fits_some_bin(ItemTypeId item_type_id) const;

    /*
     * Export
     */

    /** Print the instance into a stream. */
    std::ostream& format(
            std::ostream& os,
            int verbosity_level = 1) const;

    /**
     * Write the instance to a file, in the given format (default 'Csv',
     * matching the previous behavior). See 'InstanceFormat'.
     */
    void write(
            const std::string& instance_path,
            InstanceFormat format = InstanceFormat::Csv) const;

    /**
     * Write the instance as CSV files ('<instance_path>_items.csv',
     * '_bins.csv', '_defects.csv' if there are defects, and
     * '_parameters.csv'); see 'InstanceFormat::Csv'.
     */
    void write_csv(const std::string& instance_path) const;

    /** Write the instance as a single JSON file; see 'InstanceFormat::Json'. */
    void write_json(const std::string& instance_path) const;

    /** Write the items to a file. */
    void write_item_types(const std::string& items_path) const;

    /** Write the bins to a file. */
    void write_bin_types(const std::string& bins_path) const;

    /** Write the defects to a file. */
    void write_defects(const std::string& defects_path) const;

    /** Write the parameters to a file. */
    void write_parameters(const std::string& parameters_path) const;

private:

    /*
     * Private methods
     */

    /** Create an instance manually. */
    Instance() { }

    /*
     * Private attributes
     */

    /** Objective. */
    Objective objective_ = Objective::BinPacking;

    /** Knapsack goal (see 'knapsack_goal'). */
    Profit knapsack_goal_ = std::numeric_limits<Profit>::infinity();

    /** Knapsack cutoff (see 'knapsack_cutoff'). */
    Profit knapsack_cutoff_ = -std::numeric_limits<Profit>::infinity();

    /** Parameters. */
    Parameters parameters_;

    /** User-provided feasibility callback. */
    FeasibilityCallback feasibility_callback_ = [](const Solution&) { return FeasibilityCallbackResult(); };

    /** Bin types. */
    std::vector<BinType> bin_types_;

    /** Leftover price (see 'leftover_price'). */
    double leftover_price_ = 0;

    /** Item types. */
    std::vector<ItemType> item_types_;

    /*
     * Private attributes computed by the 'build' method
     */

    /** For each bin position, the corresponding bin type. */
    std::vector<BinTypeId> bin_type_ids_;

    /** For each bin position, the volume of the previous bins. */
    std::vector<Area> previous_bins_volume_;

    /** Total bin volume. */
    Volume bin_volume_ = 0;

    /** Total bin floor area. */
    Area bin_area_ = 0;

    /** Total weight of the bins. */
    Weight bin_weight_ = 0.0;

    /** Number of defects. */
    DefectId number_of_defects_ = 0;

    /** Number of items. */
    ItemPos number_of_items_ = 0;

    /** Groups. */
    std::vector<Group> groups_;

    /** Total item volume. */
    Volume item_volume_ = 0;

    /** Total weight of the items. */
    Weight item_weight_ = 0.0;

    /** Total item profit. */
    Profit item_profit_ = 0;

    /** Id of the item with largest efficiency. */
    ItemTypeId largest_efficiency_item_type_id_ = -1;

    /** True iff all item types have an infinite number of copies. */
    bool all_item_types_infinite_copies_ = false;

    friend class InstanceBuilder;

};


}
}
