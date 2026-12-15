#pragma once

#include "packingsolver/algorithms/common.hpp"

#include "optimizationtools/utils/timer.hpp"
#include "packingsolver/algorithms/resource.hpp"
#include "packingsolver/algorithms/truck.hpp"

#include <array>
#include <functional>
#include <memory>

namespace packingsolver
{
namespace rectangle
{

enum class Direction { X, Y, Any };

std::istream& operator>>(
        std::istream& in,
        Direction& o);

std::ostream& operator<<(
        std::ostream& os,
        Direction o);

/**
 * Leftover of a bin, for the BinPackingWithLeftovers objective.
 *
 * The leftover mode defines the shape of the leftover: the bin minus the
 * rectangle used by the items. The value of the leftover is computed from
 * its shape (see 'leftover_value').
 */
enum class LeftoverMode
{
    /**
     * The leftover is the L-shape between the top-right corner of the bin
     * and the rectangle [0, x_max] x [0, y_max] (default).
     */
    Area,
    /**
     * The leftover is the rectangle [x_max, bin_width] x [0, bin_height];
     * forces Direction::X.
     */
    X,
    /**
     * The leftover is the rectangle [0, bin_width] x [y_max, bin_height];
     * forces Direction::Y.
     */
    Y,
    /**
     * As 'Area', but the L-shape is cut into two rectangles, along the best
     * of the two cuts at x_max and at y_max.
     */
    AreaCut,
    /**
     * The leftover is the bin minus the union of the rectangles between the
     * bottom-left corner of the bin and the top-right corner of each item: a
     * staircase.
     */
    Staircase,
};

std::istream& operator>>(
        std::istream& in,
        LeftoverMode& leftover_mode);

std::ostream& operator<<(
        std::ostream& os,
        LeftoverMode leftover_mode);


enum class UnloadingConstraint
{
    None,
    OnlyXMovements,
    OnlyYMovements,
    IncreasingX,
    IncreasingY,
};

std::istream& operator>>(
        std::istream& in,
        UnloadingConstraint& unloading_constraint);

std::ostream& operator<<(
        std::ostream& os,
        UnloadingConstraint unloading_constraint);

/**
 * Get the value of the leftover of a bin of dimensions 'bin_x' x 'bin_y'
 * whose items are in [0, x_max] x [0, y_max], for a leftover value type and
 * a leftover mode.
 *
 * With 'LeftoverValueType::SquaredArea', the value of a leftover is the
 * square of its area (the sum of the squares of the areas of its pieces if it
 * is cut). With
 * 'LeftoverValueType::Depth', it is the integral, over its points, of their
 * distance to its edge (see 'algorithms/leftover.hpp'): its area times the
 * average distance of its points to its edge, so a compact leftover is worth
 * more than a thin one of the same area. An empty bin is worth
 * 'leftover_value(leftover_value_type, leftover_mode, bin_x, bin_y, 0, 0)'.
 *
 * For 'LeftoverMode::Staircase', the value depends on the staircase of the
 * items (see 'staircase_leftover_value'); this function returns the value of
 * the L-shape of 'Area', which is the same for an empty bin.
 */
double leftover_value(
        LeftoverValueType leftover_value_type,
        LeftoverMode leftover_mode,
        Length bin_x,
        Length bin_y,
        Length x_max,
        Length y_max);

/**
 * Get the value of the leftover of a bin of dimensions 'bin_x' x 'bin_y' for
 * 'LeftoverMode::Staircase': the bin minus the union of the rectangles
 * [0, x] x [0, y] of the extents given, for a leftover value type.
 */
double staircase_leftover_value(
        LeftoverValueType leftover_value_type,
        Length bin_x,
        Length bin_y,
        const std::vector<std::array<Length, 2>>& extents);

struct Point
{
    /** x-coordinate. */
    Length x;

    /** y-coordinate. */
    Length y;
};

std::ostream& operator<<(
        std::ostream& os,
        Point xy);

struct Rectangle
{
    /** Width. */
    Length x;

    /** Height. */
    Length y;

    /** Get the area of the rectangle. */
    Area area() const { return x * y; }

    /** Get the legnth of the largest side of the rectangle. */
    Length max() const { return std::max(x, y); }

    /** Get the legnth of the largest side of the rectangle. */
    Length min() const { return std::min(x, y); }
};

bool rect_intersection(Point c1, Rectangle r1, Point c2, Rectangle r2);
bool rect_intersection(
        Length x1, Length x2, Length y1, Length y2,
        Length x3, Length x4, Length y3, Length y4);

std::ostream& operator<<(
        std::ostream& os,
        Rectangle r);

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
 * Item type structure for a problem of type 'rectangle'.
 */
struct ItemType
{
    /** Dimensions of the item type. */
    Rectangle rect;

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

    /** Indicates if the item is oriented (i.e. cannot be rotated). */
    bool oriented;

    /** Weight of the item type. */
    Weight weight = 0;

    /**
     * Eligibility.
     *
     * - 'eligibility_id == -1' means that the item type can be packed in any
     *   bin type.
     * - 'eligibility_id >= 0' means that the item type can only be packed in
     *   bin type supporting eligibility id 'eligibility_id'.
     */
    EligibilityId eligibility_id = -1;

    /*
     * Computed attributes
     */

    /** Get the width of the item depending on its orientation. */
    inline Length x(bool rotate) const { return (rotate)? rect.y: rect.x; }

    /** Get the height of the item depending on its orientation. */
    inline Length y(bool rotate) const { return (rotate)? rect.x: rect.y; }

    /** Get the area of the item type. */
    inline Area area() const { return rect.area(); }

    inline Area space() const { return area(); }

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

/**
 * Defect structure for a problem of type 'rectangle'.
 */
struct Defect
{
    /** Bin type of the defect. */
    BinTypeId bin_type_id;

    /** Position of the defect. */
    Point pos;

    /** Dimensions of the defect. */
    Rectangle rect;

    /*
     * Computed attributes
     */

    /** Get the left coordinate of the defect. */
    inline Length x_start() const { return pos.x; }

    /** Get the right coordinate of the defect. */
    inline Length x_end() const { return pos.x + rect.x; }

    /** Get the bottom coordinate of the defect. */
    inline Length y_start() const { return pos.y; }

    /** Get the top coordinate of the defect. */
    inline Length y_end() const { return pos.y + rect.y; }
};

std::ostream& operator<<(
        std::ostream& os,
        const Defect& defect);

struct FixedItem
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Position of the bottom-left corner of the item. */
    Point bl_corner;

    /** Whether the item is rotated or not. */
    bool rotate;
};

/**
 * Bin type structure for a problem of type 'rectangle'.
 */
struct BinType
{
    /** Dimensions of the bin type. */
    Rectangle rect;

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

    /** Semi-trailer truck data. */
    SemiTrailerTruckData semi_trailer_truck_data;

    /** Eligibility ids. */
    std::vector<EligibilityId> eligibility_ids;

    /** Defects of the bin type. */
    std::vector<Defect> defects;

    /** Fixed items pre-placed in every bin of this type. */
    std::vector<FixedItem> fixed_items;

    /** Resources of this bin type; a resource's id is its index in this vector. */
    std::vector<Resource> resources;

    /*
     * Computed attributes
     */

    /** Item type ids. */
    std::vector<ItemTypeId> item_type_ids;

    /** Get the area of the bin type. */
    inline Area area() const { return rect.x * rect.y; }

    inline Area space() const { return area(); }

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
    UnloadingConstraint unloading_constraint = UnloadingConstraint::None;

    /**
     * Minimum spacing between two items of a bin, for example the thickness
     * of the cuts.
     *
     * Two items of a bin are separated by at least 'item_item_minimum_spacing'
     * along x or along y. There is no spacing between the items and the
     * borders of the bin, nor between the items and the defects.
     *
     * With unloading constraints, the spacing is kept around the path of
     * the items when they are unloaded: an item passing at less than
     * 'item_item_minimum_spacing' of another item is blocked by it.
     */
    Length item_item_minimum_spacing = 0;

    /** How the leftover value is defined for BinPackingWithLeftovers. */
    LeftoverMode leftover_mode = LeftoverMode::Area;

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

/** Block of the tree search maximal spaces; see 'rectangle/block.hpp'. */
struct Block;

/** Cache of the blocks; see 'rectangle/instance_cache.hpp'. */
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
 * Instance class for a problem of type "rectangle".
 */
class Instance
{

public:

    /*
     * Getters
     */

    /** Get the problem type. */
    static inline ProblemType type() { return ProblemType::Rectangle; };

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
     * (see 'rectangle/block.hpp').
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

    /** Get unloading constraint type. */
    inline UnloadingConstraint unloading_constraint() const { return parameters_.unloading_constraint; }

    /** Get the minimum spacing between two items of a bin. */
    inline Length item_item_minimum_spacing() const { return parameters_.item_item_minimum_spacing; }

    inline bool check_weight_constraints(GroupId group_id) const { if (group_id >= (GroupId)parameters_.check_weight_constraints.size()) return true; return parameters_.check_weight_constraints[group_id]; }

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
     * bin types, of the area of the bin divided by its leftover
     * value when it is empty.
     */
    inline double leftover_value_factor() const { return leftover_value_factor_; }

    /**
     * Get the refund of a leftover of a bin, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the price of the bin
     * per unit of area, times the space equivalent to the value of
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
        double space = (double)bin_type.area();
        return bin_type.cost / space * leftover_value_factor_ * leftover_value;
    }

    /** Get the number of bins. */
    inline BinPos number_of_bins() const { return bin_type_ids_.size(); }

    /** Get the id of a bin at a given position. */
    inline BinTypeId bin_type_id(BinPos bin_pos) const { return bin_type_ids_[bin_pos]; }

    /** Get the total area of the bins. */
    inline Area bin_area() const { return bin_area_; }

    /** Get the total width of the bins (weighted by copies). */
    inline Length total_bin_width() const { return total_bin_width_; }

    /** Get the total height of the bins (weighted by copies). */
    inline Length total_bin_height() const { return total_bin_height_; }

    /** Get the total weight of the bins. */
    inline Weight bin_weight() const { return bin_weight_; }

    /** Get the total area of the bins before bin i_pos. */
    inline Area previous_bin_area(BinPos bin_pos) const { return previous_bins_area_[bin_pos]; }

    /** Get the largest cost of the bins. */
    inline Profit largest_bin_cost() const { return largest_bin_cost_; }

    /** Get the absolute tolerance for bin weight comparisons. */
    inline Weight weight_tolerance() const { return parameters_.weight_tolerance; }

    /** Get the number of defects. */
    inline DefectId number_of_defects() const { return number_of_defects_; }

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

    /** Get the size of group 'group_id'. */
    inline ItemPos group_size(GroupId group_id) const { return groups_[group_id].number_of_items; }

    /** Get a group. */
    inline const Group& group(GroupId group_id) const { return groups_[group_id]; }

    /** Get the total area of the items. */
    inline Area item_area() const { return item_area_; }

    /** Get the total width of the items. */
    inline Length total_item_width() const { return total_item_width_; }

    /** Get the total height of the items. */
    inline Length total_item_height() const { return total_item_height_; }

    /** Get the smallest width of the items. */
    inline Length smallest_item_width() const { return smallest_item_width_; }

    /** Get the smallest height of the items. */
    inline Length smallest_item_height() const { return smallest_item_height_; }

    /** Get the mean area of the items. */
    inline Area mean_area() const { return item_area_ / number_of_items(); }

    /** Get the total weight of the items. */
    inline Weight item_weight() const { return item_weight_; }

    /** Get the total profit of the items. */
    inline Profit item_profit() const { return item_profit_; }

    /** Get the largest profit of the items. */
    inline Profit largest_item_profit() const { return largest_item_profit_; }

    /** Get the id of the item type with largest efficiency. */
    inline ItemTypeId largest_efficiency_item_type_id() const { return largest_efficiency_item_type_id_; }

    /** Get the largest number of copies of the items. */
    inline ItemPos largest_item_copies() const { return largest_item_copies_; }

    /** Return true iff all items have infinite copies. */
    inline bool unbounded_knapsack() const { return all_item_types_infinite_copies_; }

    /**
     * Return 'true' iff item type 'item_type_id' fits (in either
     * orientation, if allowed, and is eligible for) bin type
     * 'bin_type_id'.
     */
    bool item_type_fits_bin_type(
            ItemTypeId item_type_id,
            BinTypeId bin_type_id) const;

    /**
     * Return 'true' iff item type 'item_type_id' fits (in either
     * orientation, if allowed) in at least one bin type.
     */
    bool fits_some_bin(ItemTypeId item_type_id) const;

    /** Return 'true' iff every item type is oriented (cannot be rotated). */
    bool all_item_types_oriented() const;

    /**
     * Return 'true' iff the instance has a single bin type with a finite
     * maximum weight (or a semi-trailer truck with a finite axle maximum
     * weight) and at least one item type with a nonzero weight - i.e. iff
     * its weight capacity is an actual, non-trivial per-bin aggregate
     * constraint (see 'Reduction::companion_absorption_applies' for why
     * this matters there: a per-bin aggregate is invisible to per-group
     * geometric-only reasoning).
     */
    bool weight_matters() const;

    /**
     * Return 'true' iff the instance has a single bin type with at least
     * one resource - i.e. iff it has an actual, non-trivial per-bin
     * aggregate constraint beyond geometry and weight (see
     * 'weight_matters' and 'Reduction::companion_absorption_applies').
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

    /** For each bin position, the area of the previous bins. */
    std::vector<Area> previous_bins_area_;

    /** Total bin area. */
    Volume bin_area_ = 0;

    /** Total bin width (weighted by copies). */
    Length total_bin_width_ = 0;

    /** Total bin height (weighted by copies). */
    Length total_bin_height_ = 0;

    /** Total weight of the bins. */
    Weight bin_weight_ = 0.0;

    /** Largest bin cost. */
    Profit largest_bin_cost_ = 0.0;

    /** Number of defects. */
    DefectId number_of_defects_ = 0;

    /** Number of items. */
    ItemPos number_of_items_ = 0;

    /** Groups. */
    std::vector<Group> groups_;

    /** Total item area. */
    Area item_area_ = 0;

    /** Total item width. */
    Length total_item_width_ = 0;

    /** Total item height. */
    Length total_item_height_ = 0;

    /** Smallest item height. */
    Length smallest_item_height_ = 0;

    /** Smallest item width. */
    Length smallest_item_width_ = 0;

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

    /** Cache of the blocks; see 'get_blocks'. Shared by the copies of the instance. */
    std::shared_ptr<BlocksCache> blocks_cache_;

    friend class InstanceBuilder;

};

}
}
