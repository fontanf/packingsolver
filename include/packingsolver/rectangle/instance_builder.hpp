#pragma once

#include "packingsolver/rectangle/instance.hpp"

namespace packingsolver
{
namespace rectangle
{

class InstanceBuilder
{

public:

    /** Constructor. */
    InstanceBuilder() { }

    /** Set the objective. */
    void set_objective(Objective objective) { instance_.objective_ = objective; }

    /** Set the knapsack goal (see 'Instance::knapsack_goal'). */
    void set_knapsack_goal(Profit knapsack_goal) { instance_.knapsack_goal_ = knapsack_goal; }

    /** Set the knapsack cutoff (see 'Instance::knapsack_cutoff'). */
    void set_knapsack_cutoff(Profit knapsack_cutoff) { instance_.knapsack_cutoff_ = knapsack_cutoff; }

    /*
     * Read from files
     */

    /** Read parameters from a file. */
    void read_parameters(const std::string& parameters_path);

    /** Read bin types from a file. */
    void read_bin_types(const std::string& bins_path);

    /** Read defects from a file. */
    void read_defects(const std::string& defects_path);

    /** Read item types from a file. */
    void read_item_types(const std::string& items_path);

    /**
     * Read a full instance from a JSON file.
     *
     * Unlike the CSV readers above, this format supports every instance
     * feature, including resources, and is meant for instances that need
     * them; simple instances can keep using the CSV readers.
     */
    void read(const std::string& instance_path);

    /** Read an instance in the JSON format from a stream. */
    void read(std::istream& is);

    /*
     * Set parameters
     */

    /** Set parameters. */
    void set_parameters(const Parameters& parameters) { instance_.parameters_ = parameters; }

    /**
     * Set the absolute tolerance for bin weight comparisons (see
     * 'Parameters::weight_tolerance').
     *
     * Use this when building a rectangle sub-instance from an instance of a
     * different problem type (so 'set_parameters()', which only copies a
     * same-type 'Parameters', can't be used to propagate it) - pass the
     * parent instance's own weight tolerance so both stay consistent.
     */
    void set_weight_tolerance(Weight weight_tolerance) { instance_.parameters_.weight_tolerance = weight_tolerance; }

    /** Set the feasibility callback. */
    void set_feasibility_callback(const FeasibilityCallback& feasibility_callback) { instance_.feasibility_callback_ = feasibility_callback; }

    /** Set whether or not to consider weight constraints for a group. */
    void set_group_weight_constraints(
            GroupId group_id,
            bool check_weight_constraints);

    void set_unloading_constraint(UnloadingConstraint unloading_constraint) { instance_.parameters_.unloading_constraint = unloading_constraint; }

    /**
     * Set the minimum spacing between two items of a bin (see
     * 'Parameters::item_item_minimum_spacing').
     */
    void set_item_item_minimum_spacing(Length item_item_minimum_spacing);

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
            Length x,
            Length y);

    /** Set the cost of a bin type. */
    void set_bin_type_cost(
            BinTypeId bin_type_id,
            Profit cost);

    /**
     * Set the dimensions of a bin type, overriding whatever 'add_bin_type'
     * gave it. Used by 'Reduction::reduction_to_instance' to build a
     * reduced instance's single bin type at its own true, shrunk size
     * (see 'Reduction::true_bin_rect_') - every other bin type property
     * (cost, weight, eligibility, ...) is set independently of dimensions,
     * so none of them need re-setting here.
     */
    void set_bin_type_rect(
            BinTypeId bin_type_id,
            Length x,
            Length y);

    /**
     * Crop a bin type to its bottom-left part of dimensions 'x' x 'y'.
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
            Length x,
            Length y);

    /** Set the maximum weight of a bin type. */
    void set_bin_type_maximum_weight(
            BinTypeId bin_type_id,
            Weight maximum_weight);

    /** Set the semi-trailer truck parameters of a bin type. */
    void set_bin_type_semi_trailer_truck_parameters(
            BinTypeId bin_type_id,
            const SemiTrailerTruckData& semi_trailer_truck_data);

    /** Add an eligibility id to a bin type. */
    void add_bin_type_eligibility(
            BinTypeId bin_type_id,
            EligibilityId eligibility_id);

    /** Add a defect. */
    DefectId add_defect(
            BinTypeId bin_type_id,
            Length pos_x,
            Length pos_y,
            Length rect_x,
            Length rect_y);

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

    /** Set the number of copies of a bin type. */
    void set_bin_type_copies(
            BinTypeId bin_type_id,
            BinPos copies);

    /** Set the minimum number of copies of a bin type. */
    void set_bin_type_copies_min(
            BinTypeId bin_type_id,
            BinPos copies_min);

    /**
     * For each bin type, set an infinite x.
     *
     * This method is used to transform a problem into a Strip Packing problem.
     */
    void set_bin_types_infinite_x();

    /**
     * For each bin type, set an infinite y.
     *
     * This method is used to transform a problem into a Strip Packing problem.
     */
    void set_bin_types_infinite_y();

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
            Length x,
            Length y,
            bool oriented = false);

    /** Set the group of an item type. */
    void set_item_type_group(
            ItemTypeId item_type_id,
            GroupId group_id);

    /** Set the weight of an item type. */
    void set_item_type_weight(
            ItemTypeId item_type_id,
            Weight weight);

    /** Set the eligibility id of an item type. */
    void set_item_type_eligibility(
            ItemTypeId item_type_id,
            EligibilityId eligibility_id);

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
     * For each item type, set an infinite number of copies.
     *
     * This method is used to transform a Knapsack Problem into an Unbounded
     * Knapsack Problem.
     */
    void set_item_types_infinite_copies();

    void multiply_item_types_copies(ItemPos factor);

    /**
     * For each item type, set its profit to its area.
     *
     * This method is used to transform a Knapsack Problem into an Unweighted
     * Knapsack Problem.
     */
    void set_item_types_unweighted();

    /** For each item type, set 'oriented' to 'true'. */
    void set_item_types_oriented();

    /*
     * Build
     */

    /** Build. */
    Instance build();

private:

    /**
     * Copy the cache of the original instance into the instance, for the
     * item types and bin types which come from the original instance.
     */
    void copy_cache_from_original_instance();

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

    /** Compute item type max length sum. */
    Length compute_item_types_max_length_sum() const;

    /** Compute bin attributes. */
    void compute_bin_attributes();

    /** Compute bin types area max. */
    Area compute_bin_types_area_max() const;

    /*
     * Private attributes
     */

    /** Instance. */
    Instance instance_;

    /** Original instance; see 'set_original_instance'. */
    const Instance* original_instance_ = nullptr;

    /** Mapping from original bin type IDs to sub-instance bin type IDs. */
    std::vector<BinTypeId> orig_to_sub_bin_type_ids_;

    /** Mapping from original item type IDs to sub-instance item type IDs. */
    std::vector<ItemTypeId> orig_to_sub_item_type_ids_;

};

}
}
