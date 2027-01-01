#pragma once

#include "packingsolver/rectangleguillotine/instance.hpp"

namespace packingsolver
{
namespace rectangleguillotine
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

    /** Set the feasibility callback. */
    void set_feasibility_callback(const FeasibilityCallback& feasibility_callback) { instance_.feasibility_callback_ = feasibility_callback; }

    void set_number_of_stages(Counter number_of_stages);

    /**
     * Set the number of stages to an unlimited value.
     *
     * The bound used is max(bin_width + bin_height) over all bin types: each
     * guillotine cut reduces at least one dimension by at least 1 unit, so no
     * cut tree can ever be deeper than this. The number of stages is set to
     * -1, and resolved in 'build', so this method can be called before
     * adding the bin types. The cut type is then 'Exact' and the first stage
     * orientation 'Any', whatever has been set.
     */
    void set_number_of_stages_unlimited();


    void set_cut_type(CutType cut_type) { instance_.parameters_.cut_type = cut_type; }

    void set_first_stage_orientation(CutOrientation first_stage_orientation) { instance_.parameters_.first_stage_orientation = first_stage_orientation; }

    void set_minimum_distance_1_cuts(Length minimum_distance_1_cuts) { instance_.parameters_.minimum_distance_1_cuts = minimum_distance_1_cuts; }

    void set_maximum_distance_1_cuts(Length maximum_distance_1_cuts) { instance_.parameters_.maximum_distance_1_cuts = maximum_distance_1_cuts; }

    void set_minimum_distance_2_cuts(Length minimum_distance_2_cuts) { instance_.parameters_.minimum_distance_2_cuts = minimum_distance_2_cuts; }

    void set_maximum_distance_2_cuts(Length maximum_distance_2_cuts) { instance_.parameters_.maximum_distance_2_cuts = maximum_distance_2_cuts; }

    void set_minimum_waste_length(Length minimum_waste_length) { instance_.parameters_.minimum_waste_length = minimum_waste_length; }

    void set_maximum_number_1_cuts(Counter maximum_number_1_cuts) { instance_.parameters_.maximum_number_1_cuts = maximum_number_1_cuts; }

    void set_maximum_number_2_cuts(Counter maximum_number_2_cuts) { instance_.parameters_.maximum_number_2_cuts = maximum_number_2_cuts; }

    void set_cut_through_defects(bool cut_through_defects) { instance_.parameters_.cut_through_defects = cut_through_defects; }

    /** Set cut thickness. */
    void set_cut_thickness(Length cut_thickness) { instance_.parameters_.cut_thickness = cut_thickness; }

    /** Set the value of the leftovers. */
    void set_leftover_value_type(LeftoverValueType leftover_value_type) { instance_.parameters_.leftover_value_type = leftover_value_type; }

    /**
     * Set the fixed cost of stage 'stage_id' (0 for the bin, 1 to
     * number_of_stages + 1 for cuts), for the 'BinPackingCuttingCost'
     * objective. Grows 'cutting_costs' if needed.
     */
    void set_fixed_cutting_cost(
            Counter stage_id,
            CuttingCost fixed_cost);

    /**
     * Set the variable cost of stage 'stage_id' (0 for the bin, 1 to
     * number_of_stages + 1 for cuts), for the 'BinPackingCuttingCost'
     * objective. Grows 'cutting_costs' if needed.
     */
    void set_variable_cutting_cost(
            Counter stage_id,
            CuttingCost variable_cost);

    /**
     * Set the cost per unit of waste area, for the 'BinPackingCuttingCost'
     * objective.
     */
    void set_waste_cost(CuttingCost waste_cost) { instance_.parameters_.waste_cost = waste_cost; }

    void set_predefined(std::string str);

    void set_roadef2018();

    /*
     * Set bin types
     */

    /** Add a bin type. */
    BinTypeId add_bin_type(
            Length width,
            Length height);

    /** Set the cost of a bin type. */
    void set_bin_type_cost(
            BinTypeId bin_type_id,
            Profit cost);

    /** Add trims to bin type 'i'. */
    void add_trims(
            BinTypeId bin_type_id,
            Length left_trim,
            TrimType left_trim_type,
            Length right_trim,
            TrimType right_trim_type,
            Length bottom_trim,
            TrimType bottom_trim_type,
            Length top_trim,
            TrimType top_trim_type);

    /** Add a defect. */
    void add_defect(
            BinTypeId bin_type_id,
            Length x,
            Length y,
            Length w,
            Length h);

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
     * instance (see 'InstanceCache'), in the ids of the original instance,
     * to copy into the instance instead of the cache of the original
     * instance. 'instance_cache' may be 'nullptr' if no data has been
     * generated yet.
     *
     * The blocks of the tree search maximal spaces are copied from it (or,
     * if it has none, from the original instance). If 'generate' is true,
     * or if there are no blocks to copy, they are generated for the
     * instance with its profits instead, when they are needed, and returned
     * in the output of 'optimize' (see 'Output::instance_cache'), unless the
     * blocks to copy are all the blocks of the instance.
     *
     * It is used by the pricing of the column generation, whose
     * sub-instances only differ by their profits and their copies.
     */
    void set_instance_cache(
            std::shared_ptr<const InstanceCache> instance_cache,
            bool generate = false)
    {
        use_instance_cache_ = true;
        instance_cache_ = instance_cache;
        generate_instance_cache_ = generate;
    }

    /**
     * Return 'instance_cache', the data generated for sub-instances of
     * 'instance', with the data generated for another sub-instance added.
     *
     * 'sub_to_orig_item_type_ids' and 'sub_to_orig_bin_type_ids' map the ids
     * of the sub-instance to the ones of 'instance'. If 'instance_cache' is
     * 'nullptr', the data of the cache of 'instance' are added first.
     */
    static std::shared_ptr<const InstanceCache> merge_instance_caches(
            const Instance& instance,
            const std::shared_ptr<const InstanceCache>& instance_cache,
            const InstanceCache& sub_instance_cache,
            const std::vector<ItemTypeId>& sub_to_orig_item_type_ids,
            const std::vector<BinTypeId>& sub_to_orig_bin_type_ids);

    /** Add a bin type from a bin type of the original instance. */
    BinTypeId add_bin_type_from_original_instance(
            BinTypeId original_bin_type_id);

    /**
     * Crop a bin type to its bottom-left part of dimensions 'width' x
     * 'height'.
     *
     * The right and top trims and the defects are cut to the part kept.
     *
     * This method is used to build the sub-instances of the sequential
     * feasibility algorithm, whose solutions are copied into the original
     * bins.
     */
    void crop_bin_type(
            BinTypeId bin_type_id,
            Length width,
            Length height);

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
            Length width,
            Length height,
            bool oriented = false);

    /** Add an item type from an item type of the original instance. */
    ItemTypeId add_item_type_from_original_instance(
            ItemTypeId original_item_type_id);

    /** Set the profit of an item type. */
    void set_item_type_profit(
            ItemTypeId item_type_id,
            Profit profit);

    /**
     * Set the stack of an item type.
     *
     * Either all the item types have a stack, or none of them.
     */
    void set_item_type_stack_id(
            ItemTypeId item_type_id,
            StackId stack_id);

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

    /** For each item type, set its 'oriented' attribute. */
    void set_item_types_oriented(bool oriented = true);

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
    Length compute_item_types_max_length_sum() const;

    /** Compute bin types area max. */
    Area compute_bin_types_area_max() const;

    /** Build stack_offsets_ and item_type_ids_ in the instance. */
    void build_stacks();

    /**
     * Copy the cache of the original instance into the instance, for the
     * item types and bin types which come from the original instance.
     */
    void copy_cache_from_original_instance();

    /**
     * Number of cutting costs of the instance: one for the bin, one per
     * stage, and one for the extra cut of the non-exact cut types.
     */
    Counter number_of_required_cutting_costs() const;

    /**
     * Throw if more cutting costs have been set than the instance has, once
     * the parameters of a file have been read.
     */
    void check_number_of_cutting_costs() const;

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

    /** True iff 'set_instance_cache' has been called. */
    bool use_instance_cache_ = false;

    /** Instance cache; see 'set_instance_cache'. */
    std::shared_ptr<const InstanceCache> instance_cache_;

    /** See 'set_instance_cache'. */
    bool generate_instance_cache_ = false;

};

}
}
