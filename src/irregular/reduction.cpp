#include "packingsolver/irregular/reduction.hpp"

#include "packingsolver/irregular/instance_builder.hpp"

#include "packingsolver/irregular/solution_builder.hpp"

#include <algorithm>

using namespace packingsolver;
using namespace packingsolver::irregular;

namespace
{

/**
 * 'true' iff 'shapes_1' and 'shapes_2' describe the exact same sequence of
 * (shape, quality rule) sub-shapes. Relies on 'shape::operator==' for the
 * geometric comparison - an exact, order-sensitive structural equality, so
 * this is a conservative (sound but not complete) notion of "same
 * footprint": two item types with congruent but differently represented
 * shapes are missed, only costing a missed merge opportunity, never
 * correctness.
 */
bool item_shapes_equal(
        const std::vector<ItemShape>& shapes_1,
        const std::vector<ItemShape>& shapes_2)
{
    if (shapes_1.size() != shapes_2.size())
        return false;
    for (ItemShapePos shape_pos = 0;
            shape_pos < (ItemShapePos)shapes_1.size();
            ++shape_pos) {
        if (shapes_1[shape_pos].quality_rule != shapes_2[shape_pos].quality_rule)
            return false;
        if (!(shapes_1[shape_pos].shape_orig == shapes_2[shape_pos].shape_orig))
            return false;
    }
    return true;
}

/**
 * 'true' iff 'rotations_1' and 'rotations_2' allow the exact same set of
 * (angle range, mirror) entries, in the same order - any consistent order
 * works since two mergeable item types are only ever swapped for one
 * another wholesale, never partially.
 */
bool allowed_rotations_equal(
        const std::vector<AllowedRotation>& rotations_1,
        const std::vector<AllowedRotation>& rotations_2)
{
    if (rotations_1.size() != rotations_2.size())
        return false;
    for (size_t rotation_pos = 0; rotation_pos < rotations_1.size(); ++rotation_pos) {
        const AllowedRotation& rotation_1 = rotations_1[rotation_pos];
        const AllowedRotation& rotation_2 = rotations_2[rotation_pos];
        if (rotation_1.start_angle != rotation_2.start_angle
                || rotation_1.end_angle != rotation_2.end_angle
                || rotation_1.mirror != rotation_2.mirror)
            return false;
    }
    return true;
}

/**
 * Same helper (same name/semantics) as 'rectangle::Reduction''s own
 * anonymous-namespace 'find_item_type_schedule' - reimplemented locally
 * here since it is not shared/exported.
 */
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

}

bool Reduction::remove_negative_profit_items_applies(const Instance& instance)
{
    if (instance.objective() != Objective::Knapsack)
        return false;

    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            if (resource.penalize && resource.penalty < 0)
                return false;
        }
    }
    return true;
}

bool Reduction::remove_dominated_bin_types_applies(const Instance& instance)
{
    // Only 'Knapsack', 'Feasibility' and 'VariableSizedBinPacking': with
    // the bin packing objectives ('BinPacking', 'BinPackingWithLeftovers',
    // 'BinPackingCuttingCost'), the bin types must be used in the order
    // they are declared, so removing one would make the later ones
    // available earlier than the original instance allows.
    if (instance.objective() != Objective::Knapsack
            && instance.objective() != Objective::Feasibility
            && !is_variable_sized_bin_packing(instance.objective())) {
        return false;
    }
    return instance.number_of_bin_types() > 1;
}

namespace
{

/** 'true' iff 'shape' is a rectangle with its sides along the axes. */
bool is_axis_aligned_rectangle(
        const Shape& shape,
        const AxisAlignedBoundingBox& aabb)
{
    if (!shape.is_rectangle())
        return false;
    for (const ShapeElement& element: shape.elements) {
        if (element.start.x != aabb.x_min && element.start.x != aabb.x_max)
            return false;
        if (element.start.y != aabb.y_min && element.start.y != aabb.y_max)
            return false;
    }
    return true;
}

}

bool Reduction::bin_type_dominates(
        BinTypeId bin_type_id_a,
        BinTypeId bin_type_id_b) const
{
    if (bin_type_id_a == bin_type_id_b)
        return false;
    const BinType& bin_type_a = original_instance_->bin_type(bin_type_id_a);
    const BinType& bin_type_b = original_instance_->bin_type(bin_type_id_b);

    // The shrunk shape of A must hold the shrunk shape of B.
    LengthDbl spacing_a = bin_type_a.item_bin_minimum_spacing;
    LengthDbl spacing_b = bin_type_b.item_bin_minimum_spacing;
    const AxisAlignedBoundingBox& aabb_a = bin_type_a.aabb_orig;
    const AxisAlignedBoundingBox& aabb_b = bin_type_b.aabb_orig;
    if (is_axis_aligned_rectangle(bin_type_a.shape_orig, aabb_a)
            && is_axis_aligned_rectangle(bin_type_b.shape_orig, aabb_b)) {
        if (aabb_a.x_max - aabb_a.x_min - 2 * spacing_a
                < aabb_b.x_max - aabb_b.x_min - 2 * spacing_b) {
            return false;
        }
        if (aabb_a.y_max - aabb_a.y_min - 2 * spacing_a
                < aabb_b.y_max - aabb_b.y_min - 2 * spacing_b) {
            return false;
        }
    } else if (bin_type_a.shape_orig.is_circle()
            && bin_type_b.shape_orig.is_circle()) {
        if ((aabb_a.x_max - aabb_a.x_min) / 2 - spacing_a
                < (aabb_b.x_max - aabb_b.x_min) / 2 - spacing_b) {
            return false;
        }
    } else {
        return false;
    }

    if (bin_type_a.cost > bin_type_b.cost)
        return false;
    if (!bin_type_a.defects.empty() || !bin_type_b.defects.empty())
        return false;
    if (!bin_type_a.fixed_items.empty() || !bin_type_b.fixed_items.empty())
        return false;

    // Resources: a resource id carries no meaning across two bin types, so
    // any resource of A blocks dominance; B alone having resources is
    // fine, except a 'penalize' one with a negative 'penalty' (a profit
    // bonus A could never give) - see rectangle's own 'bin_type_dominates'.
    if (bin_type_a.number_of_resources() > 0)
        return false;
    for (ResourceId resource_id = 0;
            resource_id < bin_type_b.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type_b.resource(resource_id);
        if (resource.penalize && resource.penalty < 0)
            return false;
    }
    return true;
}

std::vector<bool> Reduction::compute_dominated_bin_types() const
{
    std::vector<bool> dominated(original_instance_->number_of_bin_types(), false);
    BinPos number_of_items = original_instance_->number_of_items();
    for (BinTypeId bin_type_id_b = 0;
            bin_type_id_b < original_instance_->number_of_bin_types();
            ++bin_type_id_b) {
        // A bin type that must be used can not be replaced.
        if (original_instance_->bin_type(bin_type_id_b).copies_min != 0)
            continue;
        for (BinTypeId bin_type_id_a = 0;
                bin_type_id_a < original_instance_->number_of_bin_types();
                ++bin_type_id_a) {
            if (bin_type_id_a == bin_type_id_b)
                continue;
            if (dominated[bin_type_id_a])
                continue;
            // A needs enough copies to replace every bin of B a solution
            // could use, on top of its own mandatory ones: a solution never
            // needs more non-empty bins than items.
            const BinType& bin_type_a = original_instance_->bin_type(bin_type_id_a);
            if (bin_type_a.copies < number_of_items + bin_type_a.copies_min)
                continue;
            if (!bin_type_dominates(bin_type_id_a, bin_type_id_b))
                continue;
            dominated[bin_type_id_b] = true;
            break;
        }
    }
    return dominated;
}

ItemPos Reduction::effective_copies_min(
        const std::vector<ReductionItemType>& reduction_item_types,
        ItemTypeId item_type_id) const
{
    const ItemType& original_item_type = original_instance_->item_type(item_type_id);
    if (original_instance_->objective() == Objective::Knapsack) {
        return std::min(
                original_item_type.copies_min,
                reduction_item_types[item_type_id].copies);
    }
    ItemPos consumed = original_item_type.copies - reduction_item_types[item_type_id].copies;
    return std::max((ItemPos)0, original_item_type.copies_min - consumed);
}

void Reduction::remove_items_fitting_no_bin(
        std::vector<ReductionItemType>& reduction_item_types)
{
    for (ItemTypeId item_type_id = 0;
            item_type_id < (ItemTypeId)reduction_item_types.size();
            ++item_type_id) {
        ReductionItemType& item = reduction_item_types[item_type_id];
        if (item.removed || item.copies == 0)
            continue;
        if (original_instance_->fits_some_bin(item_type_id))
            continue;
        if (effective_copies_min(reduction_item_types, item_type_id) > 0) {
            // Copies of the item type must be packed.
            proven_infeasible_ = true;
            infeasible_subset_.push_back({item_type_id, 1});
            continue;
        }
        if (original_instance_->item_type(item_type_id).copies_fixed > 0)
            continue;
        item.copies = 0;
        item.removed = true;
    }
}

bool Reduction::remove_negative_profit_items(
        std::vector<ReductionItemType>& reduction_item_types) const
{
    bool found = false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < (ItemTypeId)reduction_item_types.size();
            ++item_type_id) {
        ReductionItemType& item = reduction_item_types[item_type_id];
        if (item.removed)
            continue;
        if (original_instance_->item_type(item_type_id).profit >= 0)
            continue;
        ItemPos min_copies = effective_copies_min(reduction_item_types, item_type_id);
        if (item.copies <= min_copies) {
            // Already at (or, degenerately, past) its own minimum -
            // nothing optional left to trim.
            continue;
        }
        item.copies = min_copies;
        if (item.copies == 0)
            item.removed = true;
        found = true;
    }
    return found;
}

bool Reduction::items_mergeable(
        const std::vector<ReductionItemType>& reduction_item_types,
        ItemTypeId item_type_id_1,
        ItemTypeId item_type_id_2) const
{
    const ItemType& item_type_1 = original_instance_->item_type(item_type_id_1);
    const ItemType& item_type_2 = original_instance_->item_type(item_type_id_2);

    if (!item_shapes_equal(item_type_1.shapes, item_type_2.shapes))
        return false;
    if (!allowed_rotations_equal(item_type_1.allowed_rotations, item_type_2.allowed_rotations))
        return false;

    // Profit is only compared for 'Knapsack' - see
    // 'rectangle::Reduction::items_mergeable''s own doc comment for the
    // full argument (every other objective here restores each copy's true
    // original profit in 'unreduce_solution' regardless of merging, but
    // 'Knapsack' optimizes profit directly over a solve that may leave
    // copies unplaced, so a profit mismatch must block the merge outright).
    if (original_instance_->objective() == Objective::Knapsack
            && item_type_1.profit != item_type_2.profit)
        return false;

    static const std::vector<double> empty_schedule;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < original_instance_->number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = original_instance_->bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const std::vector<double>* schedule_1_ptr
                = find_item_type_schedule(item_type_1, bin_type_id, bin_type, resource_id);
            const std::vector<double>* schedule_2_ptr
                = find_item_type_schedule(item_type_2, bin_type_id, bin_type, resource_id);
            const std::vector<double>& schedule_1
                = (schedule_1_ptr != nullptr)? *schedule_1_ptr: empty_schedule;
            const std::vector<double>& schedule_2
                = (schedule_2_ptr != nullptr)? *schedule_2_ptr: empty_schedule;
            if (schedule_1 != schedule_2)
                return false;
            // The consumption of a copy depends on the number of copies of
            // its item type already in the bin: after the merge, the copies
            // of the second item type would be counted as further copies of
            // the first one, so the schedule must be the same for every copy.
            for (double consumption: schedule_1)
                if (consumption != schedule_1.front())
                    return false;
        }
    }

    // Each candidate's own current copies must be either entirely
    // mandatory or entirely optional, and both candidates must agree on
    // which - see 'rectangle::Reduction::items_mergeable''s own doc
    // comment for the concrete counterexample this rules out.
    ItemPos effective_copies_min_1 = effective_copies_min(reduction_item_types, item_type_id_1);
    ItemPos effective_copies_min_2 = effective_copies_min(reduction_item_types, item_type_id_2);
    bool item_1_fully_mandatory = (effective_copies_min_1 == reduction_item_types[item_type_id_1].copies);
    bool item_2_fully_mandatory = (effective_copies_min_2 == reduction_item_types[item_type_id_2].copies);
    bool item_1_fully_optional = (effective_copies_min_1 == 0);
    bool item_2_fully_optional = (effective_copies_min_2 == 0);
    if (!(item_1_fully_mandatory || item_1_fully_optional)
            || !(item_2_fully_mandatory || item_2_fully_optional))
        return false;
    if (item_1_fully_mandatory != item_2_fully_mandatory)
        return false;

    return true;
}

bool Reduction::merge_identical_items(
        std::vector<ReductionItemType>& reduction_item_types)
{
    bool found = false;
    for (ItemTypeId item_type_id_1 = 0;
            item_type_id_1 < (ItemTypeId)reduction_item_types.size();
            ++item_type_id_1) {
        if (reduction_item_types[item_type_id_1].removed)
            continue;
        for (ItemTypeId item_type_id_2 = item_type_id_1 + 1;
                item_type_id_2 < (ItemTypeId)reduction_item_types.size();
                ++item_type_id_2) {
            if (reduction_item_types[item_type_id_2].removed)
                continue;
            if (!items_mergeable(reduction_item_types, item_type_id_1, item_type_id_2))
                continue;
            reduction_item_types[item_type_id_2].removed = true;
            reduction_item_types[item_type_id_2].merged_into = item_type_id_1;
            found = true;
        }
    }
    return found;
}

Instance Reduction::reduction_to_instance(
        const std::vector<ReductionItemType>& reduction_item_types,
        const std::vector<bool>& bin_type_removed)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(original_instance_->objective());
    instance_builder.set_knapsack_cutoff(original_instance_->knapsack_cutoff());
    instance_builder.set_knapsack_goal(original_instance_->knapsack_goal());
    instance_builder.set_parameters(original_instance_->parameters());
    instance_builder.set_original_instance(*original_instance_);
    instance_builder.set_feasibility_callback(original_instance_->feasibility_callback());

    // Bin types are copied in order, without the dominated ones (see
    // 'compute_dominated_bin_types'). 'add_item_type_from_original_instance' below only copies the resource consumptions of the bin types
    // added here.
    reduced_to_original_bin_type_id_.clear();
    for (BinTypeId bin_type_id = 0;
            bin_type_id < original_instance_->number_of_bin_types();
            ++bin_type_id) {
        if (bin_type_id < (BinTypeId)bin_type_removed.size()
                && bin_type_removed[bin_type_id]) {
            continue;
        }
        instance_builder.add_bin_type_from_original_instance(bin_type_id);
        reduced_to_original_bin_type_id_.push_back(bin_type_id);
    }

    reduced_item_origin_runs_.clear();
    for (ItemTypeId item_type_id = 0;
            item_type_id < (ItemTypeId)reduction_item_types.size();
            ++item_type_id) {
        const ReductionItemType& item = reduction_item_types[item_type_id];
        if (item.removed)
            continue;

        // Origin runs for this survivor: its own copies, then, in
        // discovery order, one more run per item type merged into it (see
        // 'merge_identical_items') - any consistent order works, since
        // merged item types are interchangeable by construction (see
        // 'items_mergeable').
        std::vector<OriginRun> origin_runs;
        ItemPos total_copies = item.copies;
        ItemPos total_copies_min = effective_copies_min(reduction_item_types, item_type_id);
        if (item.copies > 0)
            origin_runs.push_back({item_type_id, item.copies});
        for (ItemTypeId other_item_type_id = 0;
                other_item_type_id < (ItemTypeId)reduction_item_types.size();
                ++other_item_type_id) {
            if (reduction_item_types[other_item_type_id].merged_into != item_type_id)
                continue;
            ItemPos merged_copies = reduction_item_types[other_item_type_id].copies;
            total_copies += merged_copies;
            total_copies_min += effective_copies_min(reduction_item_types, other_item_type_id);
            if (merged_copies > 0)
                origin_runs.push_back({other_item_type_id, merged_copies});
        }

        // 'add_item_type_from_original_instance' already copies every
        // field that never changes here (shapes, allowed rotations,
        // profit, resource consumption schedules, cached periodic
        // packings, ...) - only 'copies'/'copies_min' need overriding for
        // a merged survivor.
        ItemTypeId new_item_type_id = instance_builder.add_item_type_from_original_instance(item_type_id);
        instance_builder.set_item_type_copies(new_item_type_id, total_copies);
        instance_builder.set_item_type_copies_min(new_item_type_id, total_copies_min);

        reduced_item_origin_runs_.push_back(std::move(origin_runs));
    }

    // Resources replaced by bounds on the numbers of copies (see
    // 'reduce_single_item_type_resources'). There is a single bin, so the
    // bin type 0 is the only bin type. They are removed once all the
    // consumptions have been copied, from the last one, since removing a
    // resource shifts the ids of the following ones.
    for (auto it = removed_resource_ids_.rbegin();
            it != removed_resource_ids_.rend();
            ++it) {
        instance_builder.remove_bin_type_resource(0, *it);
    }

    return instance_builder.build();
}

namespace
{

/**
 * If 'resource' is a hard resource involving a single item type and
 * equivalent to a bound on its number of copies, return this bound;
 * otherwise, return -1.
 */
ItemPos single_item_type_resource_maximum_number_of_copies(
        const Instance& instance,
        const Resource& resource)
{
    if (resource.item_consumptions.size() != 1)
        return -1;
    const ItemType& item_type = instance.item_type(resource.item_consumptions[0].first);
    return resource_maximum_number_of_copies(
            resource,
            resource.item_consumptions[0].second,
            item_type.copies);
}

}

bool Reduction::single_item_type_resources_reduction_applies(const Instance& instance)
{
    if (instance.number_of_bins() != 1)
        return false;
    const BinType& bin_type = instance.bin_type(0);
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type.resource(resource_id);
        if (single_item_type_resource_maximum_number_of_copies(instance, resource) != -1)
            return true;
    }
    return false;
}

void Reduction::reduce_single_item_type_resources(
        std::vector<ReductionItemType>& reduction_item_types)
{
    const BinType& bin_type = original_instance_->bin_type(0);
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        const Resource& resource = bin_type.resource(resource_id);
        ItemPos maximum_number_of_copies = single_item_type_resource_maximum_number_of_copies(
                *original_instance_,
                resource);
        if (maximum_number_of_copies == -1)
            continue;
        ItemTypeId item_type_id = resource.item_consumptions[0].first;
        ReductionItemType& item = reduction_item_types[item_type_id];
        if (effective_copies_min(reduction_item_types, item_type_id) > maximum_number_of_copies) {
            // The mandatory copies of the item type don't fit.
            proven_infeasible_ = true;
            infeasible_subset_.push_back({item_type_id, maximum_number_of_copies + 1});
            continue;
        }
        if (item.copies > maximum_number_of_copies) {
            // Only the copies of a 'Knapsack' instance can be trimmed: for
            // the other objectives, the trimmed copies would be counted as
            // packed (see 'effective_copies_min'), so the resource is kept.
            if (original_instance_->objective() != Objective::Knapsack)
                continue;
            item.copies = maximum_number_of_copies;
            if (item.copies == 0)
                item.removed = true;
        }
        removed_resource_ids_.push_back(resource_id);
    }
}

Reduction::Reduction(
        const Instance& instance,
        const ReductionParameters& parameters):
    original_instance_(&instance),
    instance_(instance)
{
    // Working representation: a stable 1:1 copy of the original instance's
    // item types (see 'ReductionItemType'). Always built and compacted
    // back via 'reduction_to_instance' at the end (even when
    // 'parameters.reduce' is 'false', in which case it is an identity
    // rebuild): this keeps 'reduced_item_origin_runs_' always populated,
    // so 'unreduce_solution' never needs a separate no-op code path.
    std::vector<ReductionItemType> reduction_item_types(instance.number_of_item_types());
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        reduction_item_types[item_type_id].copies = instance.item_type(item_type_id).copies;
    }

    if (!parameters.reduce) {
        instance_ = reduction_to_instance(reduction_item_types, {});
        return;
    }

    if (parameters.remove_items_fitting_no_bin)
        remove_items_fitting_no_bin(reduction_item_types);

    if (parameters.reduce_single_item_type_resources
            && single_item_type_resources_reduction_applies(instance)) {
        reduce_single_item_type_resources(reduction_item_types);
    }

    // Negative-profit trimming runs first: it can only ever shrink a
    // candidate's own copies (never affect its shape/profit/eligibility),
    // which 'merge_identical_items''s own mandatory-vs-optional check
    // needs to see already applied. Each op is only ever needed once: an
    // item type's own profit sign never changes, and a merge never creates
    // a new negative-profit or newly-identical item type that wasn't
    // already there to find in one pass.
    if (remove_negative_profit_items_applies(instance) && parameters.remove_negative_profit_items)
        remove_negative_profit_items(reduction_item_types);

    if (parameters.merge_identical_items)
        merge_identical_items(reduction_item_types);

    std::vector<bool> bin_type_removed;
    if (parameters.remove_dominated_bin_types
            && remove_dominated_bin_types_applies(instance)) {
        bin_type_removed = compute_dominated_bin_types();
    }

    instance_ = reduction_to_instance(reduction_item_types, bin_type_removed);
}

ItemTypeId Reduction::consume_one_origin(
        std::vector<OriginRun>& runs)
{
    ItemTypeId original_item_type_id = runs.back().item_type_id;
    if (--runs.back().count == 0)
        runs.pop_back();
    return original_item_type_id;
}

std::vector<std::pair<ItemTypeId, ItemPos>> Reduction::unreduce_infeasible_subset(
        const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset) const
{
    std::vector<ItemPos> copies(original_instance_->number_of_item_types(), 0);
    for (const std::pair<ItemTypeId, ItemPos>& p: infeasible_subset) {
        std::vector<OriginRun> runs = reduced_item_origin_runs_[p.first];
        for (ItemPos copy = 0; copy < p.second; ++copy)
            copies[consume_one_origin(runs)]++;
    }
    std::vector<std::pair<ItemTypeId, ItemPos>> original_infeasible_subset;
    for (ItemTypeId item_type_id = 0;
            item_type_id < original_instance_->number_of_item_types();
            ++item_type_id) {
        if (copies[item_type_id] > 0)
            original_infeasible_subset.push_back({item_type_id, copies[item_type_id]});
    }
    return original_infeasible_subset;
}

Solution Reduction::unreduce_solution(
        const Solution& solution) const
{
    SolutionBuilder solution_builder(*original_instance_);

    // A working copy of 'reduced_item_origin_runs_' that this call
    // consumes from (via 'consume_one_origin') as it scans 'solution' -
    // kept local rather than a member so nothing here needs resetting
    // between (or interferes with) separate 'unreduce_solution' calls.
    std::vector<std::vector<OriginRun>> remaining_runs = reduced_item_origin_runs_;

    // How many of the *current* pattern's item slots reference each
    // reduced item type - needed to tell whether a whole physical bin's
    // worth of a given type can still be drawn from its current run
    // without crossing into the next one (see below). Declared once,
    // outside the bin loop, and only ever touched at the (few) item type
    // ids each pattern actually uses - 'touched_types' both drives that
    // targeted reset and stands in for the distinct-types set itself, so
    // nothing here needs a 'std::map'.
    std::vector<ItemPos> slot_count(instance_.number_of_item_types(), 0);
    std::vector<ItemTypeId> touched_types;

    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& solution_bin = solution.bin(bin_pos);

        touched_types.clear();
        for (const SolutionItem& solution_item: solution_bin.items) {
            if (slot_count[solution_item.item_type_id] == 0)
                touched_types.push_back(solution_item.item_type_id);
            slot_count[solution_item.item_type_id]++;
        }

        BinPos remaining_bin_copies = solution_bin.copies;
        while (remaining_bin_copies > 0) {
            // 'true' iff every reduced item type this pattern places can
            // supply this whole bin's worth of copies from its *current*
            // run alone. Whenever this holds, an entire batch of
            // consecutive physical bins - not just this one - can share a
            // single 'add_bin' entry (see below); the common case (a type
            // that was never merged at all has only one run ever, so this
            // is always 'true' for it) is what keeps this whole loop down
            // to a handful of iterations, regardless of how many physical
            // copies there actually are.
            bool bin_fits_in_current_runs = true;
            for (ItemTypeId reduced_item_type_id: touched_types) {
                if (remaining_runs[reduced_item_type_id].back().count
                        < slot_count[reduced_item_type_id]) {
                    bin_fits_in_current_runs = false;
                    break;
                }
            }

            if (bin_fits_in_current_runs) {
                // Every slot's origin is fixed for as long as this batch
                // lasts (each type stays on its current run throughout) -
                // resolve it once, then compute the largest batch of
                // consecutive physical bins that can share it: the
                // tightest of every placed type's own
                // 'floor(remaining in its current run / copies needed per
                // bin)'.
                BinPos batch = remaining_bin_copies;
                for (ItemTypeId reduced_item_type_id: touched_types) {
                    batch = std::min(
                            batch,
                            (BinPos)(remaining_runs[reduced_item_type_id].back().count
                                / slot_count[reduced_item_type_id]));
                }
                BinPos new_bin_pos = solution_builder.add_bin(reduced_to_original_bin_type_id_[solution_bin.bin_type_id], batch);
                for (const SolutionItem& solution_item: solution_bin.items) {
                    if (solution_item.is_fixed()) {
                        solution_builder.add_fixed_item(new_bin_pos, solution_item.fixed_item_pos);
                        continue;
                    }
                    ItemTypeId original_item_type_id
                        = remaining_runs[solution_item.item_type_id].back().item_type_id;
                    solution_builder.add_item(
                            new_bin_pos,
                            original_item_type_id,
                            solution_item.bl_corner,
                            solution_item.angle,
                            solution_item.mirror);
                }
                for (ItemTypeId reduced_item_type_id: touched_types) {
                    OriginRun& run = remaining_runs[reduced_item_type_id].back();
                    run.count -= slot_count[reduced_item_type_id] * batch;
                    if (run.count == 0)
                        remaining_runs[reduced_item_type_id].pop_back();
                }
                remaining_bin_copies -= batch;
            } else {
                // At least one placed type would run out mid-bin - resolve
                // this one physical bin the slow way instead (still only
                // ever as many calls as this one bin has item slots, not
                // proportional to 'remaining_bin_copies').
                BinPos new_bin_pos = solution_builder.add_bin(reduced_to_original_bin_type_id_[solution_bin.bin_type_id], 1);
                for (const SolutionItem& solution_item: solution_bin.items) {
                    ItemTypeId original_item_type_id
                        = consume_one_origin(remaining_runs[solution_item.item_type_id]);
                    if (solution_item.is_fixed()) {
                        solution_builder.add_fixed_item(new_bin_pos, solution_item.fixed_item_pos);
                        continue;
                    }
                    solution_builder.add_item(
                            new_bin_pos,
                            original_item_type_id,
                            solution_item.bl_corner,
                            solution_item.angle,
                            solution_item.mirror);
                }
                remaining_bin_copies--;
            }
        }

        for (ItemTypeId reduced_item_type_id: touched_types)
            slot_count[reduced_item_type_id] = 0;
    }

    return solution_builder.build();
}
