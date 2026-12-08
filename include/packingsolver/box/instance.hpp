#pragma once

#include "packingsolver/algorithms/common.hpp"

#include "optimizationtools/utils/timer.hpp"
#include "packingsolver/algorithms/resource.hpp"

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace packingsolver
{
namespace box
{


enum class Direction { X, Y, Z, Any };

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

/**
 * Leftover of a bin, for the 'BinPackingWithLeftovers' objective.
 *
 * The leftover is the bin minus the box used by the items, the used box being
 * the box from the origin of the bin to the items along the dimensions of the
 * mode, and the whole bin along the other dimensions. For example, with 'X',
 * the used box is 'x_max * bin.y * bin.z', and the leftover is a box; with
 * 'XYZ', it is 'x_max * y_max * z_max'. The modes ending with 'Cut' cut the
 * leftover into boxes along the faces of the used box, with the best order of
 * the cuts. With 'Staircase', the leftover is the bin minus the union of the
 * boxes between the origin of the bin and the opposite corner of each item.
 *
 * The value of the leftover is computed from its shape (see
 * 'leftover_value').
 */
enum class LeftoverMode
{
    X,
    Y,
    Z,
    XY,
    XZ,
    YZ,
    XYZ,
    XYCut,
    XZCut,
    YZCut,
    XYZCut,
    Staircase,
};

/** Return 'true' iff the used box of a leftover mode stops at the items along x. */
inline bool leftover_mode_along_x(LeftoverMode leftover_mode)
{
    return (leftover_mode == LeftoverMode::X
            || leftover_mode == LeftoverMode::XY
            || leftover_mode == LeftoverMode::XZ
            || leftover_mode == LeftoverMode::XYZ
            || leftover_mode == LeftoverMode::XYCut
            || leftover_mode == LeftoverMode::XZCut
            || leftover_mode == LeftoverMode::XYZCut
            || leftover_mode == LeftoverMode::Staircase);
}

/** Return 'true' iff the used box of a leftover mode stops at the items along y. */
inline bool leftover_mode_along_y(LeftoverMode leftover_mode)
{
    return (leftover_mode == LeftoverMode::Y
            || leftover_mode == LeftoverMode::XY
            || leftover_mode == LeftoverMode::YZ
            || leftover_mode == LeftoverMode::XYZ
            || leftover_mode == LeftoverMode::XYCut
            || leftover_mode == LeftoverMode::YZCut
            || leftover_mode == LeftoverMode::XYZCut
            || leftover_mode == LeftoverMode::Staircase);
}

/** Return 'true' iff the used box of a leftover mode stops at the items along z. */
inline bool leftover_mode_along_z(LeftoverMode leftover_mode)
{
    return (leftover_mode == LeftoverMode::Z
            || leftover_mode == LeftoverMode::XZ
            || leftover_mode == LeftoverMode::YZ
            || leftover_mode == LeftoverMode::XYZ
            || leftover_mode == LeftoverMode::XZCut
            || leftover_mode == LeftoverMode::YZCut
            || leftover_mode == LeftoverMode::XYZCut
            || leftover_mode == LeftoverMode::Staircase);
}

/** Return 'true' iff the leftover of a leftover mode is cut into boxes. */
inline bool leftover_mode_cut(LeftoverMode leftover_mode)
{
    return (leftover_mode == LeftoverMode::XYCut
            || leftover_mode == LeftoverMode::XZCut
            || leftover_mode == LeftoverMode::YZCut
            || leftover_mode == LeftoverMode::XYZCut);
}

std::istream& operator>>(
        std::istream& in,
        LeftoverMode& leftover_mode);

std::ostream& operator<<(
        std::ostream& os,
        LeftoverMode leftover_mode);

std::istream& operator>>(
        std::istream& in,
        Direction& o);

std::ostream& operator<<(
        std::ostream& os,
        Direction o);

std::ostream& operator<<(
        std::ostream& os,
        Rotation rotation);

std::string to_string(Rotation rotation);

Rotation rotation_from_string(const std::string& str);


struct Point
{
    /** x-coordinate. */
    Length x;

    /** y-coordinate. */
    Length y;

    /** z-coordinate. */
    Length z;
};

inline bool operator==(const Point& point_1, const Point& point_2) { return point_1.x == point_2.x && point_1.y == point_2.y && point_1.z == point_2.z; }
inline bool operator!=(const Point& point_1, const Point& point_2) { return !(point_1 == point_2); }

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

    Box rotate(Rotation rotation) const
    {
        switch (rotation) {
        case Rotation::XYZ: return {this->x, this->y, this->z};
        case Rotation::YXZ: return {this->y, this->x, this->z};
        case Rotation::ZYX: return {this->z, this->y, this->x};
        case Rotation::YZX: return {this->y, this->z, this->x};
        case Rotation::XZY: return {this->x, this->z, this->y};
        case Rotation::ZXY: return {this->z, this->x, this->y};
        default:
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "incorrect rotation value: '"
                    + std::to_string((int)rotation) + "'");
        }
    }

};

/**
 * Get the box used in a bin of dimensions 'bin' whose items end at 'x_max',
 * 'y_max', 'z_max', for a leftover mode (see 'LeftoverMode'): the leftover is
 * the volume of the bin minus the volume of this box.
 */
inline Box leftover_mode_used_box(
        LeftoverMode leftover_mode,
        const Box& bin,
        Length x_max,
        Length y_max,
        Length z_max)
{
    bool along_x = leftover_mode_along_x(leftover_mode);
    bool along_y = leftover_mode_along_y(leftover_mode);
    bool along_z = leftover_mode_along_z(leftover_mode);
    return {
        (along_x? x_max: bin.x),
        (along_y? y_max: bin.y),
        (along_z? z_max: bin.z)};
}

inline bool operator==(const Box& box_1, const Box& box_2) { return box_1.x == box_2.x && box_1.y == box_2.y && box_1.z == box_2.z; }
inline bool operator!=(const Box& box_1, const Box& box_2) { return !(box_1 == box_2); }

std::ostream& operator<<(
        std::ostream& os,
        Box box);

/**
 * Get the value of the leftover of a bin of dimensions 'bin' for
 * 'LeftoverMode::Staircase': the bin minus the union of the boxes
 * [0, x] x [0, y] x [0, z] of the extents given, for a leftover value type.
 */
double staircase_leftover_value(
        LeftoverValueType leftover_value_type,
        const Box& bin,
        const std::vector<std::array<Length, 3>>& extents);

/**
 * Get the value of the leftover of a bin of dimensions 'bin' whose items end
 * at 'x_max', 'y_max', 'z_max', for a leftover value type and a leftover
 * mode.
 *
 * With 'LeftoverValueType::SquaredArea', the value of a leftover is the
 * square of its volume (the sum of the squares of the volumes of its pieces
 * if it is cut).
 * With 'LeftoverValueType::Depth', it is the integral, over its points, of
 * their distance to its edge (see 'algorithms/leftover.hpp'): its volume
 * times the average distance of its points to its edge, so a compact
 * leftover is worth more than a thin one of the same volume. An empty bin is
 * worth 'leftover_value(leftover_value_type, leftover_mode, bin, 0, 0, 0)'.
 *
 * For 'LeftoverMode::Staircase', the value depends on the staircase of the
 * items (see 'staircase_leftover_value'); this function returns the value of
 * the leftover of 'XYZ', which is the same for an empty bin.
 */
double leftover_value(
        LeftoverValueType leftover_value_type,
        LeftoverMode leftover_mode,
        const Box& bin,
        Length x_max,
        Length y_max,
        Length z_max);

////////////////////////////////////////////////////////////////////////////////
///////////////////////// Item type, Bin type, Defect //////////////////////////
////////////////////////////////////////////////////////////////////////////////

/**
 * Item type structure for a problem of type 'box'.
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

    /** Allowed rotations of the item type. */
    std::vector<Rotation> rotations;

    /**
     * Weight of the item type.
     *
     * If it isn't set (negative), 'InstanceBuilder::build' sets it to the
     * volume of the item type.
     */
    Weight weight = -1;

    /**
     * Maximum weight of the items packed above the items of this type: the
     * total vertical force that the items resting on an item of this type
     * apply on its top face (see 'SolutionBin::maximum_weight_above_feasible').
     *
     * It is a feasibility criterion of the solutions: the algorithms don't
     * take it into account when building them.
     */
    Weight maximum_weight_above = std::numeric_limits<Weight>::infinity();

    /*
     * Computed attributes
     */

    /** Get the volume of the item type. */
    inline Volume volume() const { return box.volume(); }

    inline Area area() const { return box.x * box.y; }

    inline Volume space() const { return volume(); }

    inline bool can_rotate(Rotation rotation) const
    {
        for (Rotation r : rotations)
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
     * schedule with no search. Lets algorithms that need every resource a
     * given item type (in a given bin type) might affect skip the rest,
     * instead of scanning every resource of the bin type for every item.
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

    /** Bottom-left corner of the item. */
    Point bl_corner;

    /** Rotation of the item. */
    int rotation;
};

/**
 * Bin type structure for a problem of type 'box'.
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

    /** Maximum weight. */
    Weight maximum_weight = std::numeric_limits<Weight>::infinity();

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
    /**
     * Absolute tolerance used by 'strictly_greater_weight' / 'strictly_lesser_weight'
     * / 'equal_weight' for bin weight comparisons.
     *
     * Computed once by 'InstanceBuilder::build()' from the highest
     * non-infinite maximum weight among the instance's bin types (or left
     * untouched if a non-zero value was already propagated from a parent
     * instance's parameters via 'InstanceBuilder::set_parameters()', e.g.
     * when building a sub-instance of a decomposition) - not meant to be set
     * directly.
     */
    Weight weight_tolerance = 0.0;

    /** Leftover mode (see 'LeftoverMode'). */
    LeftoverMode leftover_mode = LeftoverMode::XYZ;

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
     * If true, the items of each bin of a feasible solution must be in static
     * mechanical equilibrium (see 'Solution::stable').
     *
     * It is a feasibility criterion of the solutions: the algorithms don't
     * take it into account when building them.
     */
    bool static_stability = false;
};

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////// Instance ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

class Solution;

/** Block of the tree search maximal spaces; see 'box/block.hpp'. */
struct Block;

/** Cache of the blocks; see 'box/instance_cache.hpp'. */
struct BlocksCache;

/**
 * User-provided feasibility callback.
 *
 * Called on a fully-built Solution in addition to the built-in feasibility
 * checks; see 'FeasibilityCallbackResult' for what it may return.
 */
using FeasibilityCallback = std::function<FeasibilityCallbackResult(const Solution&)>;

/**
 * Data generated for sub-instances of an instance, which other sub-instances
 * may reuse; see 'InstanceBuilder::set_instance_cache'. No data is generated
 * for this problem type yet.
 */
struct InstanceCache;

/**
 * Instance class for a problem of type "box".
 */
class Instance
{

public:

    /*
     * Getters
     */

    /** Get the problem type. */
    static inline ProblemType type() { return ProblemType::Box; };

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

    /**
     * Get the blocks of the tree search maximal spaces, for each bin type
     * (see 'box/block.hpp').
     *
     * They are computed at the first call and stored, so that the next calls,
     * and the sub-instances built from this instance (see
     * 'InstanceBuilder::set_original_instance'), get them without computing
     * them again. This method may be called from several threads: a call
     * waits until the blocks are computed by another one.
     *
     * Return 'nullptr' if 'timer' needs to end before the blocks are
     * computed; the computation stops then, and they are not stored. In
     * particular, if 'timer' already needs to end, the blocks are only
     * returned if they have already been computed.
     */
    const std::vector<std::vector<Block>>* get_blocks(
            const optimizationtools::Timer& timer) const;

    /*
     * Getters: bin types
     */

    /** Get the number of bin types. */
    inline BinTypeId number_of_bin_types() const { return bin_types_.size(); }

    /** Get a bin type. */
    inline const BinType& bin_type(BinTypeId bin_type_id) const { return bin_types_[bin_type_id]; }

    /**
     * Get the factor which converts a leftover value into a space, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the minimum, over the
     * bin types, of the volume of the bin divided by its leftover
     * value when it is empty.
     */
    inline double leftover_value_factor() const { return leftover_value_factor_; }

    /**
     * Get the refund of a leftover of a bin, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the price of the bin
     * per unit of volume, times the space equivalent to the value of
     * the leftover.
     *
     * The refund of an empty bin is at most its cost; it is equal for the
     * bin types which define 'leftover_value_factor()'.
     */
    inline Profit leftover_refund(
            BinTypeId bin_type_id,
            double leftover_value) const
    {
        const BinType& bin_type = this->bin_type(bin_type_id);
        double space = (double)bin_type.volume();
        return bin_type.cost / space * leftover_value_factor_ * leftover_value;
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

    /** Get the number of defects. */
    inline DefectId number_of_defects() const { return number_of_defects_; }

    /** Get the total volume of the bins before bin i_pos. */
    inline Area previous_bin_volume(BinPos bin_pos) const { return previous_bins_volume_[bin_pos]; }

    /** Get the largest cost of the bins. */
    inline Profit largest_bin_cost() const { return largest_bin_cost_; }

    /** Get the absolute tolerance for bin weight comparisons. */
    inline Weight weight_tolerance() const { return parameters_.weight_tolerance; }

    /*
     * Getters: item types
     */

    /* Get the number of item types. */
    inline ItemTypeId number_of_item_types() const { return item_types_.size(); }

    /** Get an item type. */
    inline const ItemType& item_type(ItemTypeId item_type_id) const { return item_types_[item_type_id]; }

    /** Get the number of items. */
    inline ItemPos number_of_items() const { return number_of_items_; }

    /** Get the total volume of the items. */
    inline Volume item_volume() const { return item_volume_; }

    /** Get the mean volume of the items. */
    inline Volume mean_volume() const { return item_volume_ / number_of_items(); }

    /** Get the total weight of the items. */
    inline Weight item_weight() const { return item_weight_; }

    /** Get the total profit of the items. */
    inline Profit item_profit() const { return item_profit_; }

    /** Get the largest profit of the items. */
    inline Profit largest_item_profit() const { return largest_item_profit_; }

    /** Get the id of the item type with largest efficiency. */
    inline ItemTypeId largest_efficiency_item_type_id() const { return largest_efficiency_item_type_id_; }

    /** Get the smallest x-extent of the items (over all rotations). */
    inline Length smallest_item_x() const { return smallest_item_x_; }

    /** Get the smallest y-extent of the items (over all rotations). */
    inline Length smallest_item_y() const { return smallest_item_y_; }

    /** Get the smallest z-extent of the items (over all rotations). */
    inline Length smallest_item_z() const { return smallest_item_z_; }

    /** Get the largest number of copies of the items. */
    inline ItemPos largest_item_copies() const { return largest_item_copies_; }

    /** Return true iff all items have infinite copies. */
    inline bool unbounded_knapsack() const { return all_item_types_infinite_copies_; }

    /** Return true iff an item type has a maximum weight above. */
    inline bool has_maximum_weight_above() const { return has_maximum_weight_above_; }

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

    /**
     * Return 'true' iff some bin type has at least one resource - i.e. iff
     * it has an actual, non-trivial per-bin capacity constraint that
     * algorithms need to track.
     */
    bool resources_matter() const;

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

    /** Write the instance as CSV files; see 'InstanceFormat::Csv'. */
    void write_csv(const std::string& instance_path) const;

    /** Write the instance as a single JSON file; see 'InstanceFormat::Json'. */
    void write_json(const std::string& instance_path) const;

    /** Write the items to a file. */
    void write_item_types(const std::string& items_path) const;

    /** Write the bins to a file. */
    void write_bin_types(const std::string& bins_path) const;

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

    /** Factor which converts a leftover value into a space. */
    double leftover_value_factor_ = 0;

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

    /** Largest bin cost. */
    Profit largest_bin_cost_ = 0.0;

    /** Number of defects. */
    DefectId number_of_defects_ = 0;

    /** Number of items. */
    ItemPos number_of_items_ = 0;

    /** Total item volume. */
    Volume item_volume_ = 0;

    /** Total weight of the items. */
    Weight item_weight_ = 0.0;

    /** Total item profit. */
    Profit item_profit_ = 0;

    /** Largest item profit. */
    Profit largest_item_profit_ = 0.0;

    /** Id of the item with largest efficiency. */
    ItemTypeId largest_efficiency_item_type_id_ = -1;

    /** Largest item copies. */
    ItemPos largest_item_copies_ = 0;

    /** True iff all item types have an infinite number of copies. */
    bool all_item_types_infinite_copies_ = false;

    /** True iff an item type has a maximum weight above. */
    bool has_maximum_weight_above_ = false;

    /** Smallest x-extent of the items (over all rotations). */
    Length smallest_item_x_ = 0;

    /** Smallest y-extent of the items (over all rotations). */
    Length smallest_item_y_ = 0;

    /** Smallest z-extent of the items (over all rotations). */
    Length smallest_item_z_ = 0;

    /** Cache of the blocks; see 'get_blocks'. Shared by the copies of the instance. */
    std::shared_ptr<BlocksCache> blocks_cache_;

    friend class InstanceBuilder;

};

}
}
