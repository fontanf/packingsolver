#pragma once

#include "packingsolver/boxstacks/solution.hpp"

#include "optimizationtools/utils/parameters.hpp"

namespace packingsolver
{
namespace boxstacks
{

/** Defined in 'src/boxstacks/solution_builder.hpp'; only used here by pointer/reference. */
class SolutionBuilder;

/**
 * Structure passed as parameters of the reduction algorithm.
 *
 * Deliberately does not inherit from 'packingsolver::Parameters<Instance,
 * Solution, Output>' (unlike most other "*Parameters" structs in this
 * codebase): 'Reduction' is wired into 'optimize()' itself (see
 * 'optimize.hpp'/'optimize.cpp'), so inheriting from a type parameterized on
 * 'boxstacks::Output' would create a circular include between this header
 * and 'optimize.hpp'. 'optimizationtools::Parameters' already provides
 * everything actually needed here (a 'Timer', 'verbosity_level', ...)
 * without that dependency.
 */
struct ReductionParameters: optimizationtools::Parameters
{
    /** Boolean indicating if the reduction should be performed. */
    bool reduce = true;

    /**
     * Enable/disable handling the item types which fit in no bin type
     * (gates 'Reduction::remove_items_fitting_no_bin').
     */
    bool remove_items_fitting_no_bin = true;

    /**
     * Enable/disable replacing the hard resources involving a single item
     * type by a bound on its number of copies (gates
     * 'Reduction::reduce_single_item_type_resources'). Still subject to
     * 'Reduction::single_item_type_resources_reduction_applies' regardless
     * of this flag.
     */
    bool reduce_single_item_type_resources = true;

    /**
     * Enable/disable removing the redundant rotations of the item types
     * (gates 'Reduction::remove_redundant_rotations').
     */
    bool remove_redundant_rotations = true;

    /**
     * Enable/disable trimming negative-profit item types down to their own
     * 'copies_min' (gates 'Reduction::remove_negative_profit_items'). Still
     * subject to 'Reduction::remove_negative_profit_items_applies'
     * regardless of this flag - see there for its own precondition.
     */
    bool remove_negative_profit_items = true;

    /**
     * Enable/disable merging identical item types (gates
     * 'Reduction::merge_identical_items').
     */
    bool merge_identical_items = true;

    /**
     * Enable/disable lifting item dimensions (gates
     * 'Reduction::lift_item_dimensions'). Still subject to
     * 'Reduction::lift_item_dimensions_applies' and
     * 'Reduction::lift_item_dimensions_applies_axis' regardless of this
     * flag.
     */
    bool lift_item_dimensions = true;

    /**
     * Enable/disable trimming the copies of dominated item types (gates
     * 'Reduction::remove_dominated_items'). Still subject to
     * 'Reduction::remove_dominated_items_applies' regardless of this flag.
     */
    bool remove_dominated_items = true;

    /**
     * Enable/disable removing dominated bin types (gates
     * 'Reduction::compute_dominated_bin_types'). Still subject to
     * 'Reduction::remove_dominated_bin_types_applies' regardless of this
     * flag.
     */
    bool remove_dominated_bin_types = true;
};

/**
 * Instance reduction (preprocessing): a small subset of
 * 'rectangle::Reduction''s operations (see its own class-level doc comment
 * for the full six-operation version), restricted here to the two whose
 * soundness argument does not depend on anything specific to 2D geometry,
 * plus a redundant-rotation removal and an item dimension lift:
 *
 * - Removing redundant rotations (see 'remove_redundant_rotations'): items
 *   are packed upright, so an item type allows at most rotations 'XYZ' and
 *   'YXZ'. 'YXZ' is redundant if 'x == y' (same footprint as 'XYZ'), and
 *   either rotation is redundant if its rotated footprint fits in no bin
 *   type while the other one does. The rotations kept are a subset of the
 *   original ones, so every solution of the reduced instance is a solution
 *   of the original instance, and every solution of the original instance
 *   can be written with the remaining rotations only. Item types with fixed
 *   copies keep all their rotations. Runs first, so that
 *   'merge_identical_items' also merges item types whose allowed rotations
 *   only differed by redundant ones.
 *
 * - Handling the item types which fit in no bin type (see
 *   'remove_items_fitting_no_bin'): they can never be packed, so the
 *   instance is infeasible if they have mandatory copies ('copies_min' > 0),
 *   and they are removed otherwise.
 *
 * - Trimming negative-profit item types (see
 *   'remove_negative_profit_items'): only for 'Knapsack' - every other
 *   objective needs every copy of every item type packed regardless, so a
 *   negative profit changes nothing about whether it must be packed. For
 *   'Knapsack', copies beyond an item type's own 'copies_min' are optional,
 *   and a negative-profit copy is never worth choosing to place on its own
 *   merits - it only ever lowers the objective, and freeing its
 *   footprint/weight for something else can only help or be neutral - so
 *   such copies are trimmed away outright, leaving only whatever
 *   'copies_min' still mandates. Unlike 'rectangle::Reduction''s own
 *   version of this operation, there is no 'penalize'-resource exception
 *   to skip here: 'boxstacks' bin/item types carry no resource-consumption
 *   mechanism at all (unlike 'rectangle'), so no indirect profit bonus can
 *   ever make a negative-profit copy worth keeping.
 *
 * - Lifting item dimensions (see 'lift_item_dimensions'): rectangle's own
 *   subset-sum lift, applied to the footprints of the stacks. Only applied
 *   to an item type with a single copy whose 'stackability_id' no other
 *   remaining item type shares: such an item is always alone in its
 *   stack, so its footprint is the footprint of its stack, and enlarging
 *   it changes no stacking possibility. Along 'x' or 'y', the bin is first
 *   shrunk to the largest total length of the items not exceeding it
 *   ("shrinking the bins", see 'shrunk_bin_length'); then, if no
 *   combination of the other items can fill the space left beside the
 *   item in the shrunk bin, the item is enlarged to close that gap. Sound
 *   because any solution can be compacted along the axis (every stack
 *   pushed towards the origin while its other coordinate stays fixed): the
 *   position of a stack is then the total length of a chain of stacks
 *   before it, so the items of any chain through the lifted item, other
 *   than itself, fill at most the gap's complement. Counting every other
 *   item on its own, rather than one footprint per stack, only makes the
 *   bound larger, which is safe. Requires the item type to have a single
 *   allowed rotation (growing its 'x' would otherwise also change its
 *   extent along 'y' when rotated). Along 'z', the item is enlarged to the
 *   height of the bin, since its stack contains nothing else. The
 *   compaction moves stacks, and the enlarged footprint changes the
 *   reduced instance's view of some constraints, so:
 *   - nothing is lifted with a single bin type that has defects or fixed
 *     items (see 'lift_item_dimensions_applies');
 *   - nothing is lifted along 'x' with a semi-trailer truck: the axle
 *     weights depend on the 'x' positions and on the 'x' centers of the
 *     stacks;
 *   - with an unloading constraint, nothing is lifted along the axis whose
 *     compaction could break it: 'x' for 'OnlyYMovements' and
 *     'IncreasingX', 'y' for 'OnlyXMovements' and 'IncreasingY'
 *     (compacting along 'x' keeps the 'y' coordinates and the order along
 *     'x' of the stacks whose 'y' ranges intersect, so it keeps the
 *     constraints that only depend on those);
 *   - the footprint is only lifted if the item alone satisfies the maximum
 *     stack density of the bin type with its true footprint, since the
 *     reduced instance checks it against the enlarged one;
 *   - an objective measuring how far the items extend along an axis
 *     ('OpenDimensionX'/'OpenDimensionY', or 'BinPackingWithLeftovers'
 *     with a 'LeftoverMode' involving the axis) never lifts along it.
 *   'unreduce_solution' places the true items in stacks of their true
 *   footprint, at the positions the solve chose for their enlarged
 *   stand-ins. Runs before 'merge_identical_items'; a lifted item type is
 *   never merged, since its 'stackability_id' is unique. See
 *   'lift_item_dimensions_applies()' and
 *   'lift_item_dimensions_applies_axis()'.
 *
 * - Merging identical item types (see 'merge_identical_items'): a merged
 *   item type's copies stay fully visible and independently placed in the
 *   reduced instance (nothing is hidden from the downstream solve), so this
 *   runs for *any* objective, as long as its own per-pair check (dimensions,
 *   plus every property that could make two items behave differently:
 *   allowed rotations, weight, group, stackability id, nesting height,
 *   maximum stackability, maximum weight above, and mandatory-vs-optional
 *   copies) finds them truly interchangeable - and, for 'Knapsack'
 *   specifically, profit too (every other objective ignores profit as a
 *   merge criterion, since 'unreduce_solution' always restores each copy's
 *   true original profit regardless of merging - but 'Knapsack' optimizes
 *   profit directly over a solve that may legitimately leave copies
 *   unplaced, so merging two different-profit item types would report one
 *   uniform profit for every copy and let the solve choose a suboptimal
 *   subset on wrong information).
 *
 * - Trimming dominated item types (see 'remove_dominated_items'): only for
 *   'Knapsack', rectangle's own 'remove_dominated_items', adapted to
 *   stacks. Item type A dominates item type B when a copy of A can take the
 *   place of a copy of B in its stack: A is at least as profitable, for
 *   every allowed rotation of B it has an allowed rotation with the same
 *   footprint, it has the same stackability id and group, it is at most as
 *   high (alone and nested) and as heavy, and at least as permissive
 *   ('maximum_weight_above', 'maximum_stackability'). A copy of B can then
 *   always be replaced by an unused copy of A, so B's copies are trimmed
 *   down to 'dominated_item_copies_bound' (see
 *   'algorithms/dominated_items.hpp'), B being removed when it is 0. Per
 *   bin type, a bin holds at most its volume divided by A's (with its
 *   nesting height removed) items of A and B, or a single one if A and A,
 *   A and B, and B and B are incompatible: they can't share a stack
 *   (different stackability ids), no pair of allowed rotations puts their
 *   footprints side by side, or their weights overflow the bin. Not with a
 *   semi-trailer truck: a lighter item can move the center of gravity and
 *   increase an axle weight. Only for fully optional ('copies_min' 0) item
 *   types without fixed copies. Runs before 'lift_item_dimensions'. See
 *   'remove_dominated_items_applies()'.
 *
 * - Removing dominated bin types (see 'compute_dominated_bin_types'):
 *   rectangle's own 'remove_dominated_bin_types'. Bin type A dominates bin
 *   type B when A is at least as large along every axis, at most as
 *   costly, has at least B's maximum weight and maximum stack density, and
 *   neither has defects, fixed items, or is a semi-trailer truck. B is
 *   then left out of the reduced instance if it has no 'copies_min' and A
 *   has enough copies to replace any use of B on top of its own (the
 *   number of items plus A's own 'copies_min'). Only for 'Knapsack',
 *   'Feasibility' and 'VariableSizedBinPacking' with more than one bin
 *   type: with the bin packing objectives ('BinPacking',
 *   'BinPackingWithLeftovers'), the bin types must be used in their
 *   declared order. 'unreduce_solution' maps the bin type ids of the
 *   reduced instance back to the original ones. See
 *   'remove_dominated_bin_types_applies()'.
 *
 * - Replacing the hard resources involving a single item type by a bound on
 *   its number of copies, in an instance with a single bin (see
 *   'reduce_single_item_type_resources'). It proves the instance infeasible
 *   if the bound is lesser than the mandatory copies of the item type (see
 *   'proven_infeasible()').
 *
 * Unlike 'rectangle::Reduction', no operation here hides items in a
 * dedicated bin outside the reduced instance, so this class has no
 * 'number_of_dedicated_bins()' equivalent.
 */
class Reduction
{

public:

    /** Constructor. */
    Reduction(
            const Instance& instance,
            const ReductionParameters& parameters = {});

    /** Get the reduced instance. */
    const Instance& instance() const { return instance_; }

    /** Unreduce a solution of the reduced instance. */
    Solution unreduce_solution(
            const Solution& solution) const;

    /**
     * 'true' iff the reduction alone already proves the original instance
     * infeasible: a hard resource of the single bin allows fewer copies of
     * an item type than its mandatory ones (see
     * 'reduce_single_item_type_resources'). When 'true', 'instance()' is not
     * meaningful to solve at all.
     */
    bool proven_infeasible() const { return proven_infeasible_; }

    /**
     * 'true' iff 'reduce_single_item_type_resources' changes 'instance': it
     * has a single bin with a hard resource involving a single item type
     * which is equivalent to a bound on its number of copies (see
     * 'resource_maximum_number_of_copies'). Does not check
     * 'parameters.reduce'.
     */
    static bool single_item_type_resources_reduction_applies(const Instance& instance);

private:

    /**
     * 'true' iff trimming negative-profit item types (see
     * 'remove_negative_profit_items') is meaningful for 'instance' - only
     * 'Knapsack', and only when no 'penalize' resource anywhere has a
     * negative 'penalty'. Does not check 'parameters.reduce' - the
     * constructor only calls this after already checking it.
     */
    static bool remove_negative_profit_items_applies(const Instance& instance);

    /**
     * 'true' iff lifting item dimensions (see 'lift_item_dimensions') is
     * meaningful for 'instance' - a single bin type, without defects or
     * fixed items. Does not check 'parameters.reduce' - the constructor
     * only calls this after already checking it.
     */
    static bool lift_item_dimensions_applies(const Instance& instance);

    /**
     * 'true' iff lifting item dimensions is sound along axis 'axis' ('0'
     * for 'x', '1' for 'y', '2' for 'z') for 'instance' - see the
     * class-level doc comment for the objective, semi-trailer truck and
     * unloading constraint exclusions.
     */
    static bool lift_item_dimensions_applies_axis(
            const Instance& instance,
            int axis);

    /**
     * 'true' iff trimming dominated item types (see
     * 'remove_dominated_items') is meaningful for 'instance': only
     * 'Knapsack', without semi-trailer trucks.
     */
    static bool remove_dominated_items_applies(const Instance& instance);

    /**
     * 'true' iff removing dominated bin types (see
     * 'compute_dominated_bin_types') is meaningful for 'instance' - see
     * the class-level doc comment.
     */
    static bool remove_dominated_bin_types_applies(const Instance& instance);

    /*
     * Private types
     */

    /**
     * Working representation of an item type during the reduction process.
     *
     * Item types are never physically removed from this vector while the
     * reduction is running (only marked 'removed'): this keeps every id
     * stable throughout, and this vector's own indices double as
     * original-instance item type ids. Only ever holds what the reduction
     * process can actually change ('copies', via a negative-profit trim,
     * 'rotations' and 'box') plus the bookkeeping needed to fold a
     * merged-away item type into its survivor ('merged_into'). Every other
     * item type field (profit, weight, ...) never changes during the
     * process, so it is read directly from 'original_instance_' wherever
     * needed.
     */
    struct ReductionItemType
    {
        bool removed = false;

        /**
         * Item type id (original instance's id space) this one was merged
         * into (see 'merge_identical_items'), or '-1' if it was not merged
         * away. Only ever set alongside 'removed = true', but distinct from
         * the negative-profit-trim reason 'removed' can also be 'true' for:
         * a merged-away item type's own 'copies' still contribute to its
         * survivor's - see 'reduction_to_instance'.
         */
        ItemTypeId merged_into = -1;

        /**
         * Allowed rotations. Starts at the original instance's own
         * rotations and only ever shrinks, via
         * 'remove_redundant_rotations'.
         */
        std::vector<Rotation> rotations;

        /**
         * Current (possibly trimmed) number of copies. Starts at the
         * original instance's own copies and only ever decreases, via
         * 'remove_negative_profit_items'.
         */
        ItemPos copies = 0;

        /**
         * Current (possibly enlarged) box. Starts at the original item
         * type's own box and only ever grows, via 'lift_item_dimensions'.
         */
        Box box;
    };

    /**
     * Replaces each hard resource of the single bin involving a single item
     * type by a bound on its number of copies: with a single bin, such a
     * resource only bounds the number of copies of its item type (see
     * 'resource_maximum_number_of_copies'). For 'Knapsack', the copies of
     * the item type are trimmed to the bound; for the other objectives,
     * whose copies are all packed, the instance is infeasible if the bound
     * is lesser than the number of mandatory copies. The resource is then
     * marked in 'removed_resource_ids_'. Run first, since the resources
     * prevent some of the other operations.
     */
    void reduce_single_item_type_resources(
            std::vector<ReductionItemType>& reduction_item_types);


    /**
     * Minimum number of copies of item type 'item_type_id' that must still
     * be packed, given its current (possibly already-trimmed) 'copies' -
     * mirrors 'rectangle::Reduction::effective_copies_min'. For 'Knapsack',
     * simply 'min(original copies_min, current copies)' (a negative-profit
     * trim never goes below the type's own true 'copies_min', so the
     * 'min' never actually tightens anything in practice - it only guards
     * the invariant). For every other objective, every copy is normally
     * mandatory, but this class never actually shrinks 'copies' for a
     * non-'Knapsack' instance (see 'remove_negative_profit_items_applies'),
     * so this always simply returns the original 'copies_min' there.
     */
    ItemPos effective_copies_min(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id) const;

    /**
     * Removes the redundant rotations of the item types (see the
     * class-level doc comment). Returns 'true' iff at least one rotation
     * was removed.
     */
    bool remove_redundant_rotations(
            std::vector<ReductionItemType>& reduction_item_types) const;

    /**
     * Handles the item types which fit in no bin type (see
     * 'Instance::fits_some_bin'): proves the instance infeasible if they
     * have mandatory copies (see 'effective_copies_min'), and removes them
     * otherwise.
     */
    void remove_items_fitting_no_bin(
            std::vector<ReductionItemType>& reduction_item_types);

    /**
     * Trims away optional (beyond 'copies_min'), negative-profit copies of
     * every item type - see the class-level doc comment. Returns 'true' iff
     * at least one item type was trimmed.
     */
    bool remove_negative_profit_items(
            std::vector<ReductionItemType>& reduction_item_types) const;

    /**
     * Upper bound on the largest total length along axis 'axis' ('0' for
     * 'x', '1' for 'y'), not exceeding 'capacity', of the current copies
     * of the not-yet-'removed' item types, each taken with any of its
     * allowed rotations - except, if 'excluded_item_type_id' is not '-1',
     * one copy of that item type.
     */
    Length max_achievable_dimension_sum(
            const std::vector<ReductionItemType>& reduction_item_types,
            Length capacity,
            int axis,
            ItemTypeId excluded_item_type_id) const;

    /**
     * Largest total length along axis 'axis' ('0' for 'x', '1' for 'y') of
     * the remaining items not exceeding the length of the (single) bin
     * type along it ("shrinking the bins", see the class-level doc
     * comment).
     */
    Length shrunk_bin_length(
            const std::vector<ReductionItemType>& reduction_item_types,
            int axis) const;

    /**
     * Enlarges the item types along every axis allowed by
     * 'lift_item_dimensions_applies_axis' - see the class-level doc
     * comment. Returns 'true' iff at least one item type was enlarged.
     */
    bool lift_item_dimensions(
            std::vector<ReductionItemType>& reduction_item_types) const;

    /**
     * 'true' iff item types 'item_type_id_1' and 'item_type_id_2' are truly
     * interchangeable and safe to merge - see the class-level doc comment's
     * "Merging identical item types" paragraph for the full criteria list
     * and the reasoning behind the mandatory/optional consistency
     * requirement.
     */
    bool items_mergeable(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2) const;

    /**
     * Merges every group of pairwise-'items_mergeable' item types in
     * 'reduction_item_types' (first one found in each group survives;
     * 'removed'/'merged_into' are set on the rest - 'reduction_to_instance'
     * reads them directly). Returns 'true' iff at least one merge happened.
     */
    bool merge_identical_items(
            std::vector<ReductionItemType>& reduction_item_types);

    /**
     * 'true' iff item type 'item_type_id_a' dominates item type
     * 'item_type_id_b' - see the class-level doc comment.
     */
    bool item_type_dominates(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id_a,
            ItemTypeId item_type_id_b) const;

    /**
     * 'true' iff a copy of item type 'item_type_id_1' and a copy of item
     * type 'item_type_id_2' (possibly the same one) can never be packed
     * together in a bin of type 'bin_type_id' - see the class-level doc
     * comment.
     */
    bool items_incompatible(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2,
            BinTypeId bin_type_id) const;

    /**
     * Upper bound on the number of copies of item type 'item_type_id_b' an
     * optimal solution needs, item type 'item_type_id_a' dominating it,
     * computed with the current copies of both - see the class-level doc
     * comment.
     */
    ItemPos dominated_item_copies_bound(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id_a,
            ItemTypeId item_type_id_b) const;

    /**
     * Trims the copies of every fully optional item type dominated by
     * another, not-yet-'removed' one down to 'dominated_item_copies_bound',
     * removing it when that is '0'. Returns 'true' iff at least one item
     * type was trimmed.
     */
    bool remove_dominated_items(
            std::vector<ReductionItemType>& reduction_item_types) const;

    /**
     * 'true' iff bin type 'bin_type_id_a' dominates bin type
     * 'bin_type_id_b' - see the class-level doc comment.
     */
    bool bin_type_dominates(
            BinTypeId bin_type_id_a,
            BinTypeId bin_type_id_b) const;

    /**
     * For each bin type, 'true' iff it is dominated by another bin type
     * with enough copies to replace it - see the class-level doc comment.
     */
    std::vector<bool> compute_dominated_bin_types() const;

    /**
     * Builds the final reduced 'Instance' from 'reduction_item_types':
     * copies every bin type not marked in 'bin_type_removed' over
     * unchanged, then, for each original item type not entirely trimmed
     * away and not merged into another, adds one item type with the
     * combined copies/'copies_min' of itself and everything merged into it
     * - populating 'reduced_item_origin_runs_' and
     * 'reduced_to_original_bin_type_id_' alongside.
     */
    Instance reduction_to_instance(
            const std::vector<ReductionItemType>& reduction_item_types,
            const std::vector<bool>& bin_type_removed);

    /*
     * Private attributes
     */

    /** The original, unreduced instance. */
    const Instance* original_instance_;

    /** The reduced instance. */
    Instance instance_;

    /**
     * One contiguous run of a reduced item type's copies that all came
     * from the same original item type - the survivor's own copies form
     * one run, and each item type merged into it (see
     * 'merge_identical_items') contributes one more, in discovery order.
     * A reduced item type that was never merged at all has exactly one
     * run, spanning all of its own copies.
     */
    struct OriginRun
    {
        /** Item type id, original instance's id space. */
        ItemTypeId item_type_id;

        /** Number of consecutive copies drawn from 'item_type_id'. */
        ItemPos count;
    };

    /**
     * For each item type of the reduced instance, its own ordered list of
     * 'OriginRun's (see there). Indexed by the reduced instance's own item
     * type ids: populated once, in 'reduction_to_instance'.
     *
     * This is a run-length-encoded alternative to naming an original item
     * type id for every individual copy: since every merge only ever
     * concatenates whole *ranges* of original copies (never interleaves
     * them - see 'items_mergeable'), a handful of runs always suffice
     * regardless of how many copies a type actually has, which is what
     * lets 'unreduce_solution' resolve even a many-thousand-copy pattern
     * in time proportional to the number of *runs* actually crossed, not
     * to the number of copies itself.
     */
    std::vector<std::vector<OriginRun>> reduced_item_origin_runs_;

    /**
     * Original instance's bin type id of each of 'instance_''s own bin
     * types - identity unless 'compute_dominated_bin_types' left some out.
     */
    std::vector<BinTypeId> reduced_to_original_bin_type_id_;

    /**
     * Consumes one copy from the end of 'runs' (a working copy of one
     * reduced item type's own entry in 'reduced_item_origin_runs_'),
     * returning the original item type id it came from, and dropping that
     * last run once it is exhausted. Any consistent consumption order
     * works, since a reduced item type's copies are interchangeable by
     * construction - consuming from the end lets the caller use a plain
     * 'pop_back()' instead of erasing the front (which would have to
     * shift every remaining run down).
     */
    static ItemTypeId consume_one_origin(
            std::vector<OriginRun>& runs);


    /**
     * Resources of the bin type 0 removed by
     * 'reduce_single_item_type_resources', in increasing order.
     */
    std::vector<ResourceId> removed_resource_ids_;

    /** See 'proven_infeasible()'. */
    bool proven_infeasible_ = false;
};

}
}
