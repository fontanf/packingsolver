#pragma once

#include "packingsolver/irregular/instance.hpp"

namespace packingsolver
{
namespace irregular
{

class InstanceBuilder
{

public:

    /** Constructor. */
    InstanceBuilder() { }

    /** Set the objective. */
    void set_objective(Objective objective) { instance_.objective_ = objective; }

    /** Set the knapsack cutoff (see 'Instance::knapsack_cutoff'). */
    void set_knapsack_cutoff(Profit knapsack_cutoff) { instance_.knapsack_cutoff_ = knapsack_cutoff; }

    /** Set the knapsack goal (see 'Instance::knapsack_goal'). */
    void set_knapsack_goal(Profit knapsack_goal) { instance_.knapsack_goal_ = knapsack_goal; }

    /*
     * Read from files
     */

    /** Read an instance in the JSON format from a file. */
    void read(std::string instance_path);

    /** Read an instance in the JSON format from a stream. */
    void read(std::istream& is);

    /*
     * Set parameters
     */

    /** Set parameters. */
    void set_parameters(const Parameters& parameters) { instance_.parameters_ = parameters; }

    /** Set the feasibility callback. */
    void set_feasibility_callback(const FeasibilityCallback& feasibility_callback) { instance_.feasibility_callback_ = feasibility_callback; }

    /**
     * Add a quality rule and return its id.
     *
     * 'quality_rule[k] = 1' (resp. '0') means that an item shape with this
     * quality rule can (resp. cannot) overlap defects of type 'k'.
     */
    QualityRule add_quality_rule(const std::vector<uint8_t>& quality_rule)
    {
        instance_.parameters_.quality_rules.push_back(quality_rule);
        return (QualityRule)instance_.parameters_.quality_rules.size() - 1;
    }

    /** Set item-item minimum spacing. */
    void set_item_item_minimum_spacing(LengthDbl item_item_minimum_spacing) { instance_.parameters_.item_item_minimum_spacing = item_item_minimum_spacing; }

    /** Set the aspect ratio for the open dimension xy objective. */
    void set_open_dimension_xy_aspect_ratio(LengthDbl open_dimension_xy_aspect_ratio) { instance_.parameters_.open_dimension_xy_aspect_ratio = open_dimension_xy_aspect_ratio; }

    /** Set the leftover mode. */
    void set_leftover_mode(LeftoverMode leftover_mode) { instance_.parameters_.leftover_mode = leftover_mode; }

    /** Set how the value of the leftover of a bin is computed. */
    void set_leftover_value_type(LeftoverValueType leftover_value_type) { instance_.parameters_.leftover_value_type = leftover_value_type; }

    /** Set whether the leftover values of all the bins are compared. */
    void set_leftover_all_bins(bool leftover_all_bins) { instance_.parameters_.leftover_all_bins = leftover_all_bins; }

    /*
     * Set bin types
     */

    /** Add a bin type. */
    BinTypeId add_bin_type(
            const Shape& shape);

    /** Set the cost of a bin type. */
    void set_bin_type_cost(
            BinTypeId bin_type_id,
            Profit cost);

    /** Add a defect. */
    DefectId add_defect(
            BinTypeId bin_type_id,
            DefectTypeId type,
            const ShapeWithHoles& shape);

    /** Set item-bin minimum spacing. */
    void set_item_bin_minimum_spacing(
            BinTypeId bin_type_id,
            LengthDbl item_bin_minimum_spacing);

    /** Set item-defect minimum spacing. */
    void set_item_defect_minimum_spacing(
            BinTypeId bin_type_id,
            DefectId defect_id,
            LengthDbl item_defect_minimum_spacing);

    /**
     * Add a resource to a bin type. Returns the resource's id (local to this
     * bin type). See 'Resource' for the meaning of 'penalize'/'penalty'.
     */
    ResourceId add_bin_type_resource(
            BinTypeId bin_type_id,
            double capacity,
            bool penalize = false,
            double penalty = 0.0);

    /**
     * Set the tolerance of a resource of a bin type (see
     * 'Resource::tolerance'). If it isn't set, 'build' computes it from the
     * capacity of the resource.
     */
    void set_bin_type_resource_tolerance(
            BinTypeId bin_type_id,
            ResourceId resource_id,
            double tolerance);

    /**
     * Remove a resource of a bin type, with the consumptions of the item
     * types.
     *
     * The ids of the following resources of the bin type are decreased by
     * one.
     */
    void remove_bin_type_resource(
            BinTypeId bin_type_id,
            ResourceId resource_id);

    /**
     * Set an item type's whole per-copy consumption schedule of a bin
     * type's resource at once - see 'Resource::item_consumptions' for the
     * exact semantics of a per-copy schedule. May be called at most once
     * per (item type, resource) pair - 'InstanceBuilder::build' throws
     * otherwise.
     */
    void add_resource_consumption(
            BinTypeId bin_type_id,
            ResourceId resource_id,
            ItemTypeId item_type_id,
            const std::vector<double>& schedule);

    /**
     * Set the original instance, from which bin types and item types are
     * added by 'add_bin_type_from_original_instance' and
     * 'add_item_type_from_original_instance'.
     *
     * It is used to build sub-instances of an instance, for example in the
     * column generation or in the sequential value correction algorithms.
     *
     * The original instance must remain valid until 'build' is called.
     */
    void set_original_instance(const Instance& original_instance) { original_instance_ = &original_instance; }

    /**
     * Set the data generated for other sub-instances of the original
     * instance, to copy into the instance (see 'InstanceCache'). No data is
     * generated for this problem type yet: it is ignored.
     */
    void set_instance_cache(std::shared_ptr<const InstanceCache>, bool = false) { }

    /**
     * Return 'instance_cache', the data generated for sub-instances of an
     * instance, with the data generated for another sub-instance added. No
     * data is generated for this problem type yet: it returns
     * 'instance_cache'.
     */
    static std::shared_ptr<const InstanceCache> merge_instance_caches(
            const Instance&,
            const std::shared_ptr<const InstanceCache>& instance_cache,
            const InstanceCache&,
            const std::vector<ItemTypeId>&,
            const std::vector<BinTypeId>&)
    {
        return instance_cache;
    }

    /** Add a bin type from a bin type of the original instance. */
    BinTypeId add_bin_type_from_original_instance(
            BinTypeId original_bin_type_id);

    /**
     * Crop a bin type to its part inside the rectangle of dimensions 'x' x
     * 'y' whose bottom-left corner is the bottom-left corner of the bounding
     * box of the bin. If 'x' or 'y' is larger than the bounding box, the bin
     * is not cropped in this direction.
     *
     * The defects are cut to the part kept. The fixed items are kept as
     * they are.
     *
     * This method is used to build the sub-instances of the sequential
     * feasibility algorithm, whose solutions are copied into the original
     * bins.
     */
    void crop_bin_type(
            BinTypeId bin_type_id,
            LengthDbl x,
            LengthDbl y);

    /**
     * Crop a bin type to its part inside 'cropping_aabb', in the original
     * (unscaled) coordinates of the bin.
     *
     * The bin keeps its coordinates: a solution of the cropped bin is a
     * solution of the original bin. The defects are cut to the part kept.
     * The fixed items are kept as they are.
     */
    void crop_bin_type(
            BinTypeId bin_type_id,
            const AxisAlignedBoundingBox& cropping_aabb);

    /** Set the number of copies of a bin type. */
    void set_bin_type_copies(
            BinTypeId bin_type_id,
            BinPos copies);

    /** Set the minimum number of copies of a bin type. */
    void set_bin_type_copies_min(
            BinTypeId bin_type_id,
            BinPos copies_min);

    /**
     * Foe each bin type, set an infinite number of copies.
     *
     * This method should be used after reading bin files of Bin Packing
     * Problems where the number of bin types is not given. By default, the
     * number of bins would be set to 1.
     */
    void set_bin_types_infinite_copies();

    /**
     * For each bin type, set its cost to its area.
     *
     * This method is used to transform a Variable-sized Bin Packing Problem
     * into an Unweighted Variable-sized Bin Packing Problem.
     */
    void set_bin_types_unweighted();

    /*
     * Set item types
     */

    /** Add an item type. */
    ItemTypeId add_item_type(
            const std::vector<ItemShape>& shapes);

    /**
     * Add an allowed rotation to an item type.
     *
     * Appends an entry with a continuous range [start_angle, end_angle] and
     * the given mirror flag to the item type's allowed_rotations list.
     * The first call to this function replaces the default {{0, 0, false}}
     * entry created by add_item_type.
     */
    void add_item_type_allowed_rotation(
            ItemTypeId item_type_id,
            Angle start_angle,
            Angle end_angle,
            bool mirror);

    /** Add an item type from an item type of the original instance. */
    ItemTypeId add_item_type_from_original_instance(
            ItemTypeId original_item_type_id);

    /** Set the profit of an item type. */
    void set_item_type_profit(
            ItemTypeId item_type_id,
            Profit profit);

    /** Set the number of copies of an item type. */
    void set_item_type_copies(
            ItemTypeId item_type_id,
            ItemPos copies);

    /** Set the minimum number of copies to pack of an item type. */
    void set_item_type_copies_min(
            ItemTypeId item_type_id,
            ItemPos copies_min);

    /**
     * For each item type, set its profit to its area.
     *
     * This method is used to transform a Knapsack Problem into an Unweighted
     * Knapsack Problem.
     */
    void set_item_types_unweighted();

    /** Set continuous rotations for all item types. */
    void set_item_types_continuous_rotations();

    /** Add a fixed item (a placement that is already determined before the search). */
    void add_fixed_item(
            BinTypeId bin_type_id,
            ItemTypeId item_type_id,
            Point bl_corner,
            Angle angle,
            bool mirror)
    {
        if (bin_type_id < 0 || bin_type_id >= (BinTypeId)instance_.bin_types_.size()) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "invalid 'bin_type_id': " + std::to_string(bin_type_id) + ".");
        }
        // The item type may be added after the fixed item (e.g. when reading
        // a JSON file, bin types come first): its id is checked in 'build()'.
        if (item_type_id < 0) {
            throw std::invalid_argument(
                    FUNC_SIGNATURE + ": "
                    "invalid 'item_type_id': " + std::to_string(item_type_id) + ".");
        }
        instance_.bin_types_[bin_type_id].fixed_items.push_back({item_type_id, bl_corner, angle, mirror});
    }

    /*
     * Build
     */

    /** Build. */
    Instance build();

private:

    /**
     * Return the original instance.
     *
     * Throw if it has not been set with 'set_original_instance'.
     */
    const Instance& original_instance() const;

    /*
     * Private methods
     */

    /**
     * Resolve the item types with unlimited copies ('copies' == -1): as many
     * copies as the total area of the bins allows.
     */
    void resolve_item_types_unlimited_copies();

    /** Compute item types max length sum. */
    LengthDbl compute_item_types_max_length_sum() const;

    /**
     * Copy the cache of the original instance into the instance, with the
     * item type and bin type ids of the instance; see 'InstanceCache'.
     */
    void copy_cache_from_original_instance();

    /**
     * Copy the periodic packings of the cache of the original instance into
     * the cache of the instance, for the item types which come from the
     * original instance.
     */
    void copy_periodic_packings_from_original_instance();

    /** Compute bin types area max. */
    AreaDbl compute_bin_types_area_max() const;

    /*
     * Private attributes
     */

    /** Instance. */
    Instance instance_;

    /** Mapping from original bin type IDs to sub-instance bin type IDs. */
    std::vector<BinTypeId> orig_to_sub_bin_type_ids_;

    /** Mapping from original item type IDs to sub-instance item type IDs. */
    std::vector<ItemTypeId> orig_to_sub_item_type_ids_;

    /** Original instance; see 'set_original_instance'. */
    const Instance* original_instance_ = nullptr;

};

}
}
