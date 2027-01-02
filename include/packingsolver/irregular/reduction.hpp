#pragma once

#include "packingsolver/irregular/solution.hpp"

#include "optimizationtools/utils/parameters.hpp"

namespace packingsolver
{
namespace irregular
{

/** Defined in 'src/irregular/solution_builder.hpp'; only used here by pointer/reference. */
class SolutionBuilder;

/**
 * Structure passed as parameters of the reduction algorithm.
 *
 * Deliberately does not inherit from 'packingsolver::Parameters<Instance,
 * Solution, Output>' (unlike most other "*Parameters" structs in this
 * codebase): 'Reduction' is wired into 'optimize()' itself (see
 * 'optimize.hpp'/'optimize.cpp'), so inheriting from a type parameterized
 * on 'irregular::Output' would create a circular include between this
 * header and 'optimize.hpp'. 'optimizationtools::Parameters' already
 * provides everything actually needed here (a 'Timer', 'verbosity_level',
 * ...) without that dependency.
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
     * Enable/disable trimming negative-profit item types down to their own
     * 'copies_min' (gates 'Reduction::remove_negative_profit_items'). Still
     * subject to 'Reduction::remove_negative_profit_items_applies'
     * regardless of this flag.
     */
    bool remove_negative_profit_items = true;

    /**
     * Enable/disable merging identical item types (gates
     * 'Reduction::merge_identical_items').
     */
    bool merge_identical_items = true;

    /**
     * Enable/disable removing dominated bin types (gates
     * 'Reduction::compute_dominated_bin_types'). Still subject to
     * 'Reduction::remove_dominated_bin_types_applies' regardless of this
     * flag.
     */
    bool remove_dominated_bin_types = true;
};

/**
 * Instance reduction (preprocessing) for problem type 'irregular'.
 *
 * A cut-down port of 'rectangle::Reduction' (see
 * 'include/packingsolver/rectangle/reduction.hpp' for the general
 * rationale behind the operations below) restricted to the ones that
 * don't depend on the geometry of the items - unlike rectangle, this
 * class does not implement companion absorption, subset-sum-based item
 * dimension lifting, dominated-item removal, or full-span item pinning:
 *
 * - Handling the item types which fit in no bin type (see
 *   'remove_items_fitting_no_bin'): they can never be packed, so the
 *   instance is infeasible if they have mandatory copies ('copies_min' > 0),
 *   and they are removed otherwise.
 *
 * - Trimming negative-profit item types (see
 *   'remove_negative_profit_items'): only for 'Knapsack' - for every other
 *   objective every item type is mandatory regardless of its own profit.
 *   Copies beyond an item type's own 'copies_min' are optional, and a
 *   negative-profit copy is never worth choosing to place on its own
 *   merits, so such copies are trimmed away outright. Skipped entirely
 *   whenever any 'penalize' resource anywhere has a negative 'penalty':
 *   that is a one-time profit *bonus* the first time a bin's consumption
 *   crosses the resource's capacity, so a negative-profit item could still
 *   be worth including if its own consumption helps trigger that crossing
 *   - an indirect benefit this purely per-item check cannot see. See
 *   'remove_negative_profit_items_applies()'.
 *
 * - Merging identical item types (see 'merge_identical_items'): a merged
 *   item type's copies stay fully visible and independently placed in the
 *   reduced instance, so this operation runs for *any* objective, as long
 *   as its own per-pair check (identical shapes/quality rules, identical
 *   allowed rotations, weight/eligibility/group equivalents this problem
 *   type does not have, and - per bin type - identical resource
 *   consumption schedule) finds two item types truly interchangeable -
 *   and, for 'Knapsack' specifically, profit too (see 'items_mergeable').
 *   Item types are compared for exact shape equality (see
 *   'shape::operator==(const ShapeWithHoles&, const ShapeWithHoles&)') -
 *   a conservative check: two item types with congruent but differently
 *   represented shapes are missed, only costing a missed reduction
 *   opportunity, never correctness.
 *
 * - Removing dominated bin types (see 'compute_dominated_bin_types'):
 *   rectangle's own 'remove_dominated_bin_types', for bin types whose
 *   shapes are both axis-aligned rectangles or both circles. The items
 *   must stay at 'item_bin_minimum_spacing' from the border of their bin,
 *   so they are inside the shape of the bin shrunk by it (a smaller
 *   rectangle or circle). Bin type A dominates bin type B when A's shrunk
 *   shape can hold B's (by translation), A is at most as costly, has no
 *   resource (and B no negative-penalty one), and neither has defects or
 *   fixed items. B is then left out of the reduced instance if it has no
 *   'copies_min' and A has enough copies to replace any use of B on top of
 *   its own (the number of items plus A's own 'copies_min'). Only for
 *   'Knapsack', 'Feasibility' and 'VariableSizedBinPacking' with more than
 *   one bin type: with the bin packing objectives ('BinPacking',
 *   'BinPackingWithLeftovers'), the bin types must be used in their
 *   declared order. 'unreduce_solution' maps the bin type ids of the
 *   reduced instance back to the original ones. See
 *   'remove_dominated_bin_types_applies()'.
 *
 * For every excluded case, this class no-ops entirely: 'instance()' returns
 * a copy of the original instance, and 'unreduce_solution' is the identity
 * function.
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
     * Unreduce an infeasible subset of the reduced instance ((item type,
     * number of copies) pairs): the copies of a merged item type are
     * interchangeable, so they are drawn from its original item types in
     * any order. The result is sorted by item type.
     */
    /**
     * 'true' iff the reduction alone already proves the original instance
     * infeasible: a hard resource of the single bin allows fewer copies of
     * an item type than its mandatory ones (see
     * 'reduce_single_item_type_resources'). When 'true', 'instance()' is not
     * meaningful to solve at all.
     */
    bool proven_infeasible() const { return proven_infeasible_; }

    /**
     * If 'proven_infeasible()', the items which don't fit: one more copy of
     * an item type than its resource allows ((item type, number of copies)
     * pairs of the original instance, sorted by item type).
     */
    const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset() const { return infeasible_subset_; }

    std::vector<std::pair<ItemTypeId, ItemPos>> unreduce_infeasible_subset(
            const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset) const;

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
     * 'true' iff removing dominated bin types (see
     * 'compute_dominated_bin_types') is meaningful for 'instance' - see
     * the class-level doc comment.
     */
    static bool remove_dominated_bin_types_applies(const Instance& instance);

    /**
     * Working representation of an item type during the reduction process.
     *
     * Item types are never physically removed from this vector while the
     * reduction is running (only marked 'removed'): this keeps every id
     * stable, and this vector's own indices double as original-instance
     * item type ids throughout. Only holds what the reduction process can
     * actually change ('copies') plus the bookkeeping needed to undo it
     * ('removed'/'merged_into') - every other item type field (profit,
     * shapes, ...) never changes here, so it is read directly from
     * 'original_instance_' wherever needed.
     */
    struct ReductionItemType
    {
        bool removed = false;

        /**
         * Item type id (original instance's id space) this one was merged
         * into (see 'merge_identical_items'), or '-1' if it was not merged
         * away.
         */
        ItemTypeId merged_into = -1;

        /**
         * Current (possibly reduced) number of copies. Starts at the
         * original instance's own copies and only ever decreases, via
         * 'remove_negative_profit_items'.
         */
        ItemPos copies = 0;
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
     * Effective minimum number of copies of item type 'item_type_id' still
     * required, given its current (possibly already-trimmed) 'copies' -
     * see 'remove_negative_profit_items''s own use for why this differs
     * from the original instance's own 'copies_min' for non-'Knapsack'
     * objectives (this operation never actually shrinks copies there, so
     * the distinction is only ever exercised for 'Knapsack' in practice,
     * but the same formula as 'rectangle::Reduction' is kept for
     * consistency and future-proofing against any operation added later
     * that also shrinks copies outside 'Knapsack').
     */
    ItemPos effective_copies_min(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id) const;

    /**
     * Handles the item types which fit in no bin type (see
     * 'Instance::fits_some_bin'): proves the instance infeasible if they
     * have mandatory copies (see 'effective_copies_min' and
     * 'infeasible_subset'), and removes them otherwise.
     */
    void remove_items_fitting_no_bin(
            std::vector<ReductionItemType>& reduction_item_types);

    /**
     * Trims every negative-profit item type's copies down to its own
     * 'effective_copies_min' (removing it entirely if that is 0). Returns
     * 'true' iff at least one item type was trimmed.
     */
    bool remove_negative_profit_items(
            std::vector<ReductionItemType>& reduction_item_types) const;

    /**
     * 'true' iff item types 'item_type_id_1' and 'item_type_id_2' are
     * truly interchangeable and safe to merge - see the class-level doc
     * comment's "Merging identical item types" paragraph.
     */
    bool items_mergeable(
            const std::vector<ReductionItemType>& reduction_item_types,
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2) const;

    /**
     * Merges every group of pairwise-'items_mergeable' item types (all but
     * the lowest-id survivor of each group get 'removed'/'merged_into'
     * set). Returns 'true' iff at least one item type was merged away.
     */
    bool merge_identical_items(
            std::vector<ReductionItemType>& reduction_item_types);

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
     * Builds the final reduced 'Instance' from the working representation,
     * leaving out the bin types marked in 'bin_type_removed', populating
     * 'reduced_item_origin_runs_' and 'reduced_to_original_bin_type_id_'
     * alongside it.
     */
    Instance reduction_to_instance(
            const std::vector<ReductionItemType>& reduction_item_types,
            const std::vector<bool>& bin_type_removed);

    /** Original instance. */
    const Instance* original_instance_;

    /** Reduced instance. */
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

    /** See 'infeasible_subset()'. */
    std::vector<std::pair<ItemTypeId, ItemPos>> infeasible_subset_;
};

}
}
