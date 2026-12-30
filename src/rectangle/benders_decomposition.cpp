#include "rectangle/benders_decomposition.hpp"

#include "packingsolver/rectangle/algorithm_formatter.hpp"
#include "packingsolver/rectangle/instance_builder.hpp"
#include "packingsolver/rectangle/optimize.hpp"
#include "rectangle/dual_feasible_functions.hpp"
#include "rectangle/bar_relaxation.hpp"
#include "rectangle/item_subset_incompatibility.hpp"
#include "packingsolver/rectangle/solution_builder.hpp"

#include "onedimensional/milp_assignment.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <limits>

using namespace packingsolver;
using namespace packingsolver::rectangle;

namespace
{

/**
 * 'true' iff two item types (possibly the same one twice) cannot both be
 * packed together in a single bin of the given type: a direct
 * generalization of the single-item "self-incompatible" check (substitute
 * 'item_type_2 := item_type_1' below and it reduces exactly to it, since
 * '2 * x > bin_x' follows from 'x > bin_x / 2' plus 'x > bin_x / 2').
 */
bool items_incompatible(
        const ItemType& item_type_1,
        const ItemType& item_type_2,
        const BinType& bin_type)
{
    return (!item_type_1.oriented
                && !item_type_2.oriented
                && item_type_1.rect.min() + item_type_2.rect.min() > bin_type.rect.max())
        || (item_type_1.oriented
                && item_type_2.oriented
                && item_type_1.rect.x + item_type_2.rect.x > bin_type.rect.x
                && item_type_1.rect.y + item_type_2.rect.y > bin_type.rect.y)
        // A non-oriented item can be rotated to put its shortest side
        // along the axis the two items are side by side along.
        || (!item_type_1.oriented
                && item_type_2.oriented
                && item_type_1.rect.min() + item_type_2.rect.x > bin_type.rect.x
                && item_type_1.rect.min() + item_type_2.rect.y > bin_type.rect.y)
        || (item_type_1.oriented
                && !item_type_2.oriented
                && item_type_1.rect.x + item_type_2.rect.min() > bin_type.rect.x
                && item_type_1.rect.y + item_type_2.rect.min() > bin_type.rect.y);
}

/**
 * 'true' iff item_type_2, in some orientation it is allowed to use, fits
 * within the footprint of item_type_1, in *every* orientation item_type_1
 * is allowed to use - i.e. wherever item_type_1 could validly be placed,
 * item_type_2 could be placed there too. Area alone is not sufficient for
 * this (a smaller-area item can still fail to fit a footprint a
 * larger-area item fits, e.g. a 4x2 item, area 8, cannot fit anywhere a
 * 1x10 item, area 10, fits, since neither of the 4x2 item's sides is
 * <= 1) - this checks actual width/height containment instead, across
 * every combination of the two item types' allowed rotations.
 */
bool item_type_fits_footprint_of(
        const ItemType& item_type_2,
        const ItemType& item_type_1)
{
    std::vector<std::pair<Length, Length>> footprints_1;
    footprints_1.push_back({item_type_1.rect.x, item_type_1.rect.y});
    if (!item_type_1.oriented)
        footprints_1.push_back({item_type_1.rect.y, item_type_1.rect.x});

    for (const std::pair<Length, Length>& footprint: footprints_1) {
        bool fits = (item_type_2.rect.x <= footprint.first
                    && item_type_2.rect.y <= footprint.second)
                || (!item_type_2.oriented
                    && item_type_2.rect.y <= footprint.first
                    && item_type_2.rect.x <= footprint.second);
        if (!fits)
            return false;
    }
    return true;
}

/**
 * Result of checking whether a selection of items fits together in a
 * single bin of a given type: 'Unknown' means the feasibility subproblem
 * neither found a complete packing nor exhausted the search space within
 * its budget (see 'BendersDecompositionParameters::subproblem_queue_size')
 * - i.e. it is genuinely inconclusive, not evidence of infeasibility.
 */
enum class SelectionFeasibility
{
    Feasible,
    ProvenInfeasible,
    Unknown,
};

/**
 * Parameters of the 'optimize' call solving a feasibility subproblem.
 */
OptimizeParameters subproblem_parameters(
        const BendersDecompositionParameters& parameters)
{
    OptimizeParameters sub_parameters;
    sub_parameters.post_process = false;
    sub_parameters.verbosity_level = 0;
    sub_parameters.timer = parameters.timer;
    sub_parameters.optimization_mode
        = (parameters.optimization_mode == OptimizationMode::Exact)?
        OptimizationMode::Exact:
        (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
        OptimizationMode::NotAnytimeSequential:
        OptimizationMode::NotAnytimeDeterministic;
    sub_parameters.not_anytime_tree_search_queue_size = parameters.subproblem_queue_size;
    sub_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
    if (parameters.subproblem_use_benders_decomposition_contiguity
            || parameters.subproblem_use_tree_search_packing_classes) {
        sub_parameters.use_tree_search = true;
        sub_parameters.use_benders_decomposition_contiguity
            = parameters.subproblem_use_benders_decomposition_contiguity;
        sub_parameters.use_tree_search_packing_classes
            = parameters.subproblem_use_tree_search_packing_classes;
    }
    return sub_parameters;
}

/**
 * Check whether 'selected_items' (copies of item types, possibly zero for
 * some) all fit together in a single bin of the given type; see
 * 'SelectionFeasibility'.
 */
SelectionFeasibility selection_feasibility(
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<std::pair<ItemTypeId, ItemPos>>& selected_items,
        const BendersDecompositionParameters& parameters)
{
    InstanceBuilder sub_instance_builder;
    sub_instance_builder.set_objective(Objective::Feasibility);
    sub_instance_builder.set_parameters(instance.parameters());
    sub_instance_builder.set_original_instance(instance);
    BinTypeId sub_bin_type_id = sub_instance_builder.add_bin_type_from_original_instance(bin_type_id);
    sub_instance_builder.set_bin_type_copies(sub_bin_type_id, 1);
    sub_instance_builder.set_bin_type_copies_min(sub_bin_type_id, 0);
    bool any_items = false;
    for (const std::pair<ItemTypeId, ItemPos>& p: selected_items) {
        if (p.second <= 0)
            continue;
        any_items = true;
        ItemTypeId sub_item_type_id = sub_instance_builder.add_item_type_from_original_instance(p.first);
        sub_instance_builder.set_item_type_copies(sub_item_type_id, p.second);
    }
    if (!any_items)
        return SelectionFeasibility::Feasible;
    Instance sub_instance = sub_instance_builder.build();

    OptimizeParameters sub_parameters = subproblem_parameters(parameters);
    auto sub_output = optimize(sub_instance, sub_parameters);
    if (sub_output.solution_pool.best().feasible())
        return SelectionFeasibility::Feasible;
    if (sub_output.is_proven_infeasible)
        return SelectionFeasibility::ProvenInfeasible;
    return SelectionFeasibility::Unknown;
}

/**
 * Aggregate a list of item units (flattened, one entry per copy) into
 * (item_type_id, count) pairs, skipping any unit marked 'removed'.
 */
std::vector<std::pair<ItemTypeId, ItemPos>> aggregate_units(
        const Instance& instance,
        const std::vector<ItemTypeId>& units,
        const std::vector<bool>& removed)
{
    std::vector<ItemPos> counts(instance.number_of_item_types(), 0);
    for (size_t unit_pos = 0; unit_pos < units.size(); ++unit_pos) {
        if (!removed[unit_pos])
            counts[units[unit_pos]]++;
    }
    std::vector<std::pair<ItemTypeId, ItemPos>> result;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (counts[item_type_id] > 0)
            result.push_back({item_type_id, counts[item_type_id]});
    }
    return result;
}

/**
 * A minimal infeasible subset found by 'enumerate_minimal_infeasible_subsets'
 * below, together with whether every geometric feasibility check along its
 * derivation (from the original selection down to this exact subset) was a
 * genuine proof of infeasibility ('SelectionFeasibility::ProvenInfeasible')
 * rather than merely inconclusive ('SelectionFeasibility::Unknown', treated
 * as infeasible too - see 'enumerate_minimal_infeasible_subsets_dfs' - so
 * that the search still gets to shrink the master's feasible region on the
 * strength of a good guess, not just on hard proof). 'proven' is what
 * decides whether the cut built from 'items' may be trusted for bound
 * purposes at the call site (see 'all_cuts_proven_infeasible').
 */
struct MinimalInfeasibleSubset
{
    std::vector<std::pair<ItemTypeId, ItemPos>> items;
    bool proven;
};

/**
 * DFS step of 'enumerate_minimal_infeasible_subsets' below.
 *
 * Try removing, one at a time, every unit from 'next_unit_pos' onwards -
 * only ever considering units at or past the position of the last unit
 * removed to reach this node (the standard way to enumerate every subset
 * along exactly one path, without generating the same one twice).
 * Recursing into any resulting selection that is not 'Feasible' (see
 * 'SelectionFeasibility') - both 'ProvenInfeasible' and 'Unknown' count,
 * since an inconclusive subproblem is still worth speculatively treating
 * as infeasible for the sake of finding a smaller (stronger) cut, it just
 * taints 'path_proven' from that point on. If no removal was found
 * infeasible (including if there is nothing left to try removing), the
 * current selection - as 'removed' stands on entry to this call - can be
 * reduced no further along any explored branch, so it is itself a minimal
 * infeasible subset, recorded as a new cut with 'path_proven' as it
 * stands on entry (accumulated from the original selection's own proof
 * status down through every reduction step taken to reach here).
 */
void enumerate_minimal_infeasible_subsets_dfs(
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<ItemTypeId>& units,
        std::vector<bool>& removed,
        size_t remaining_count,
        size_t next_unit_pos,
        bool path_proven,
        const BendersDecompositionParameters& parameters,
        Counter maximum_number_of_cuts,
        std::vector<MinimalInfeasibleSubset>& cuts)
{
    bool any_child_infeasible = false;
    for (size_t unit_pos = next_unit_pos;
            unit_pos < units.size() && (Counter)cuts.size() < maximum_number_of_cuts;
            ++unit_pos) {
        removed[unit_pos] = true;
        size_t child_remaining_count = remaining_count - 1;
        SelectionFeasibility child_feasibility;
        if (child_remaining_count <= 3) {
            // A selection of at most 3 items can never be infeasible here:
            // 'benders_decomposition''s own Pass 1b already ran
            // 'find_incompatible_triplets' on this exact bin's full
            // selection before ever reaching this search (see its own doc
            // comment), so every triplet drawn from it - including this
            // one - is already known compatible; pairs and singletons are
            // ruled out even earlier (the master's own pairwise-
            // incompatibility resource, and per-item-type eligibility,
            // respectively). Skipping the geometric subproblem call here
            // both saves it and correctly stops the search from
            // descending any further along this branch.
            child_feasibility = SelectionFeasibility::Feasible;
        } else {
            std::vector<std::pair<ItemTypeId, ItemPos>> child_selection =
                aggregate_units(instance, units, removed);
            child_feasibility = selection_feasibility(
                    instance, bin_type_id, child_selection, parameters);
        }
        if (child_feasibility != SelectionFeasibility::Feasible) {
            any_child_infeasible = true;
            enumerate_minimal_infeasible_subsets_dfs(
                    instance, bin_type_id, units, removed, child_remaining_count, unit_pos + 1,
                    path_proven && (child_feasibility == SelectionFeasibility::ProvenInfeasible),
                    parameters, maximum_number_of_cuts, cuts);
        }
        removed[unit_pos] = false;
    }

    if (!any_child_infeasible && (Counter)cuts.size() < maximum_number_of_cuts)
        cuts.push_back({aggregate_units(instance, units, removed), path_proven});
}

/**
 * Enumerate up to 'maximum_number_of_cuts' minimal infeasible subsets of a
 * selection (items that do not all fit in a single bin of the given type),
 * via the DFS in 'enumerate_minimal_infeasible_subsets_dfs'. Each one is a
 * strictly stronger no-good cut than the original selection itself would
 * be: forbidding a subset forbids every combination that contains it,
 * which is strictly more than forbidding only the original (larger)
 * selection. Unlike the domination-based lift above, this needs no
 * exchange argument at all - it reuses the exact same geometric
 * feasibility check that established the original selection's own
 * infeasibility (proven or not, see 'selection_proven_infeasible' and
 * 'MinimalInfeasibleSubset') in the first place, just on fewer items each
 * time.
 *
 * Items are flattened into individual units and sorted by increasing area
 * first: trying to remove small items before large ones tends to converge
 * on minimal subsets built from the largest ("most essential") items,
 * which are usually the actual reason the selection cannot fit, rather
 * than on subsets that still include removable small padding.
 */
std::vector<MinimalInfeasibleSubset> enumerate_minimal_infeasible_subsets(
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<std::pair<ItemTypeId, ItemPos>>& selected_items,
        bool selection_proven_infeasible,
        const BendersDecompositionParameters& parameters,
        Counter maximum_number_of_cuts)
{
    std::vector<ItemTypeId> units;
    for (const std::pair<ItemTypeId, ItemPos>& p: selected_items) {
        for (ItemPos copy = 0; copy < p.second; ++copy)
            units.push_back(p.first);
    }
    std::stable_sort(
            units.begin(),
            units.end(),
            [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2)
            {
                return instance.item_type(item_type_id_1).rect.area()
                    < instance.item_type(item_type_id_2).rect.area();
            });

    std::vector<bool> removed(units.size(), false);
    std::vector<MinimalInfeasibleSubset> cuts;
    enumerate_minimal_infeasible_subsets_dfs(
            instance, bin_type_id, units, removed, units.size(), 0, selection_proven_infeasible,
            parameters, maximum_number_of_cuts, cuts);
    return cuts;
}

/**
 * Per-bin-type resources capturing geometric information the onedimensional
 * master (which only knows about item/bin area) cannot see on its own.
 * Computed once, upfront: these do not depend on any particular Benders
 * iteration.
 *
 * Item types that fit a bin type by area but not by 2D dimension (e.g. a
 * 1x100 item in a 10x10 bin) are handled separately, as onedimensional
 * eligibility rather than a resource here - see 'build_master_instance':
 * eligibility excludes the (item type, bin type) pair from ever getting a
 * MILP variable at all, which is strictly cheaper than creating one and
 * then forcing it to zero with a resource row.
 */
struct StaticBinTypeResources
{
    /**
     * Cuts forbidding pairs of item types that cannot coexist in a single
     * bin instance of this type ('i == j' means at most one copy of that
     * type fits alone).
     */
    std::vector<ResourceCut> incompatible_pair_cuts;

    /** Cuts on the items crossing a middle line of the bin. */
    std::vector<ResourceCut> middle_line_cuts;
};

/**
 * Cuts on the items crossing a middle line of the bin.
 *
 * The oriented items higher than half the height of the bin all cross its
 * horizontal middle line: they are side by side, so their total width is at
 * most the width of the bin. An oriented item which can't be placed above
 * or below any item of a subset of them (the sum of their heights is
 * greater than the height of the bin) doesn't share any column with them
 * either: the total width of the subset plus its own width is at most the
 * width of the bin. Only one of its copies is counted, since several copies
 * may be stacked. The same holds with the items wider than half the width of
 * the bin and its vertical middle line.
 *
 * The items which can be rotated are not counted, which keeps the cuts
 * valid.
 */
std::vector<ResourceCut> compute_middle_line_cuts(
        const Instance& instance,
        BinTypeId bin_type_id)
{
    std::vector<ResourceCut> cuts;
    const BinType& bin_type = instance.bin_type(bin_type_id);
    for (bool horizontal_line: {true, false}) {
        // Length of the bin across the middle line, and along it.
        Length bin_length_across = (horizontal_line)? bin_type.rect.y: bin_type.rect.x;
        Length bin_length_along = (horizontal_line)? bin_type.rect.x: bin_type.rect.y;
        auto length_across = [horizontal_line](const ItemType& item_type)
        {
            return (horizontal_line)? item_type.rect.y: item_type.rect.x;
        };
        auto length_along = [horizontal_line](const ItemType& item_type)
        {
            return (horizontal_line)? item_type.rect.x: item_type.rect.y;
        };

        // Item types crossing the middle line.
        std::vector<ItemTypeId> crossing_item_type_ids;
        std::vector<ItemTypeId> other_item_type_ids;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            if (!item_type.oriented
                    || !instance.item_type_fits_bin_type(item_type_id, bin_type_id)) {
                continue;
            }
            if (2 * length_across(item_type) > bin_length_across) {
                crossing_item_type_ids.push_back(item_type_id);
            } else {
                other_item_type_ids.push_back(item_type_id);
            }
        }
        if (crossing_item_type_ids.empty())
            continue;

        // The item types crossing the middle line.
        ResourceCut cut;
        cut.capacity = bin_length_along;
        Length total_length = 0;
        for (ItemTypeId item_type_id: crossing_item_type_ids) {
            const ItemType& item_type = instance.item_type(item_type_id);
            cut.consumption.push_back({item_type_id, {(double)length_along(item_type)}});
            total_length += length_along(item_type) * item_type.copies;
        }
        if (total_length > bin_length_along)
            cuts.push_back(cut);

        // For each other item type, with the item types crossing the middle
        // line it can't be placed above or below.
        for (ItemTypeId item_type_id: other_item_type_ids) {
            const ItemType& item_type = instance.item_type(item_type_id);
            ResourceCut item_type_cut;
            item_type_cut.capacity = bin_length_along;
            Length item_type_total_length = length_along(item_type);
            for (ItemTypeId crossing_item_type_id: crossing_item_type_ids) {
                const ItemType& crossing_item_type = instance.item_type(crossing_item_type_id);
                if (length_across(crossing_item_type) + length_across(item_type) <= bin_length_across)
                    continue;
                item_type_cut.consumption.push_back({
                        crossing_item_type_id,
                        {(double)length_along(crossing_item_type)}});
                item_type_total_length += length_along(crossing_item_type) * crossing_item_type.copies;
            }
            if (item_type_cut.consumption.empty())
                continue;
            if (item_type_total_length <= bin_length_along)
                continue;
            item_type_cut.consumption.push_back({
                    item_type_id,
                    {(double)length_along(item_type), 0.0}});
            cuts.push_back(item_type_cut);
        }
    }
    return cuts;
}

void place_items_on_line(
        const std::vector<Length>& lengths_along,
        const std::vector<Length>& lengths_across,
        Length bin_length_across,
        std::vector<Length>& starts,
        std::vector<bool>& placed,
        ItemPos number_of_placed_items,
        Length& best_covered_length)
{
    ItemPos number_of_items = lengths_along.size();

    // Covered length and depth check of the items already placed, on the
    // elementary segments between their endpoints.
    std::vector<Length> points;
    for (ItemPos item_pos = 0; item_pos < number_of_items; ++item_pos) {
        if (!placed[item_pos])
            continue;
        points.push_back(starts[item_pos]);
        points.push_back(starts[item_pos] + lengths_along[item_pos]);
    }
    std::sort(points.begin(), points.end());
    Length covered_length = 0;
    for (std::size_t point_pos = 0; point_pos + 1 < points.size(); ++point_pos) {
        Length segment_start = points[point_pos];
        Length segment_end = points[point_pos + 1];
        if (segment_start == segment_end)
            continue;
        Length length_across = 0;
        bool covered = false;
        for (ItemPos item_pos = 0; item_pos < number_of_items; ++item_pos) {
            if (placed[item_pos]
                    && starts[item_pos] <= segment_start
                    && segment_end <= starts[item_pos] + lengths_along[item_pos]) {
                length_across += lengths_across[item_pos];
                covered = true;
            }
        }
        if (length_across > bin_length_across)
            return;
        if (covered)
            covered_length += segment_end - segment_start;
    }
    // The covered length only increases when items are added.
    if (covered_length >= best_covered_length)
        return;
    if (number_of_placed_items == number_of_items) {
        best_covered_length = covered_length;
        return;
    }
    if (number_of_placed_items == 0) {
        starts[0] = 0;
        placed[0] = true;
        place_items_on_line(
                lengths_along,
                lengths_across,
                bin_length_across,
                starts,
                placed,
                1,
                best_covered_length);
        placed[0] = false;
        return;
    }
    // The covered length is minimized at an arrangement where the equalities
    // between the endpoints of the items connect them all, through a
    // spanning tree; placing the items in an order of this tree, each item
    // is aligned on an endpoint of an item placed before it. Therefore, the
    // next item is any item not placed yet (among the identical ones, the
    // first one), aligned on an endpoint of a placed item.
    for (ItemPos item_pos = 0; item_pos < number_of_items; ++item_pos) {
        if (placed[item_pos])
            continue;
        bool identical_item_not_placed = false;
        for (ItemPos other_item_pos = 0; other_item_pos < item_pos; ++other_item_pos) {
            if (!placed[other_item_pos]
                    && lengths_along[other_item_pos] == lengths_along[item_pos]
                    && lengths_across[other_item_pos] == lengths_across[item_pos]) {
                identical_item_not_placed = true;
            }
        }
        if (identical_item_not_placed)
            continue;
        placed[item_pos] = true;
        for (ItemPos previous_item_pos = 0; previous_item_pos < number_of_items; ++previous_item_pos) {
            if (previous_item_pos == item_pos || !placed[previous_item_pos])
                continue;
            Length previous_start = starts[previous_item_pos];
            Length previous_end = starts[previous_item_pos] + lengths_along[previous_item_pos];
            Length candidate_starts[4] = {
                previous_start,
                previous_end - lengths_along[item_pos],
                previous_end,
                previous_start - lengths_along[item_pos]};
            for (Length candidate_start: candidate_starts) {
                starts[item_pos] = candidate_start;
                place_items_on_line(
                        lengths_along,
                        lengths_across,
                        bin_length_across,
                        starts,
                        placed,
                        number_of_placed_items + 1,
                        best_covered_length);
            }
        }
        placed[item_pos] = false;
    }
}

/**
 * Minimum length of a line covered by items, each one covering an interval
 * of length 'lengths_along[item_pos]', such that at each point of the line,
 * the sum of the 'lengths_across' of the items covering it is at most
 * 'bin_length_across'.
 *
 * It is a relaxation of the length covered by the items along an axis of a
 * bin: in a packing, each item covers an interval of the axis, and the items
 * covering a point of the axis are stacked across it.
 */
Length minimum_covered_length(
        const std::vector<Length>& lengths_along,
        const std::vector<Length>& lengths_across,
        Length bin_length_across)
{
    Length best_covered_length = std::numeric_limits<Length>::max();
    std::vector<Length> starts(lengths_along.size(), 0);
    std::vector<bool> placed(lengths_along.size(), false);
    place_items_on_line(
            lengths_along,
            lengths_across,
            bin_length_across,
            starts,
            placed,
            0,
            best_covered_length);
    return best_covered_length;
}

/**
 * Chain cuts violated by a selection of items.
 *
 * Generalization of the middle line cuts (see 'compute_middle_line_cuts') to
 * a set S of items not crossing the middle line instead of a single one: the
 * items of S can be stacked, so their intervals along the middle line
 * overlap, but they cover at least 'minimum_covered_length(S)'. Let K be the
 * items crossing the middle line which can't be placed above or below any
 * item of S: they don't share any column with the items of S, nor with each
 * other. Therefore, 'length(K) + minimum_covered_length(S) <= W', which is
 * written as
 * 'sum_{i in K} w_i z_i + sum_{j in S} w_j min(z_j, c_j) <= W + overlap(S)'
 * with 'overlap(S) = sum_{j in S} w_j - minimum_covered_length(S)' and
 * 'c_j' the number of copies of item type 'j' in S. If only a subset of S is
 * selected, the cut remains valid since removing an item from S decreases
 * its covered length by at most the length of this item.
 *
 * For each axis, the minimal sets S of at most 'maximum_number_of_items'
 * selected items whose cut is violated by the selection are returned. As for
 * the middle line cuts, the items which can be rotated are not counted.
 *
 * The enumeration stops when the timer needs to end: the cuts found so far
 * are returned.
 */
std::vector<ResourceCut> find_violated_chain_cuts(
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<std::pair<ItemTypeId, ItemPos>>& selected_items,
        ItemPos maximum_number_of_items,
        const optimizationtools::Timer& timer)
{
    std::vector<ResourceCut> cuts;
    const BinType& bin_type = instance.bin_type(bin_type_id);
    for (bool horizontal_line: {true, false}) {
        Length bin_length_across = (horizontal_line)? bin_type.rect.y: bin_type.rect.x;
        Length bin_length_along = (horizontal_line)? bin_type.rect.x: bin_type.rect.y;
        auto length_across = [horizontal_line](const ItemType& item_type)
        {
            return (horizontal_line)? item_type.rect.y: item_type.rect.x;
        };
        auto length_along = [horizontal_line](const ItemType& item_type)
        {
            return (horizontal_line)? item_type.rect.x: item_type.rect.y;
        };
        auto counted = [&instance, bin_type_id](ItemTypeId item_type_id)
        {
            return instance.item_type(item_type_id).oriented
                && instance.item_type_fits_bin_type(item_type_id, bin_type_id);
        };

        // Selected item types not crossing the middle line, and the selected
        // number of copies of each item type.
        std::vector<std::pair<ItemTypeId, ItemPos>> other_selected_items;
        std::vector<ItemPos> selected_copies(instance.number_of_item_types(), 0);
        bool crossing_item_selected = false;
        for (const std::pair<ItemTypeId, ItemPos>& selected_item: selected_items) {
            selected_copies[selected_item.first] = selected_item.second;
            if (!counted(selected_item.first))
                continue;
            const ItemType& item_type = instance.item_type(selected_item.first);
            if (2 * length_across(item_type) <= bin_length_across) {
                other_selected_items.push_back(selected_item);
            } else {
                crossing_item_selected = true;
            }
        }
        // Without selected items crossing the middle line, the selected
        // length of K is 0 for all the sets S: a cut is only violated if the
        // items of S alone don't fit along the bin, which rarely happens,
        // while computing their covered lengths takes long when many small
        // items are selected (e.g. in the pricing subproblems of the column
        // generation).
        if (!crossing_item_selected)
            continue;

        // Enumerate the sets S as numbers of copies of the item types of
        // 'other_selected_items', by increasing size, keeping the minimal
        // violated ones.
        std::vector<std::vector<ItemPos>> violated_sets;
        std::vector<ItemPos> set_copies(other_selected_items.size(), 0);
        for (ItemPos set_size = 2; set_size <= maximum_number_of_items; ++set_size) {
            std::function<void(std::size_t, ItemPos)> enumerate_sets
                = [&](std::size_t item_pos, ItemPos remaining_size)
            {
                if (timer.needs_to_end())
                    return;
                if (remaining_size == 0) {
                    // Skip the sets containing a violated set.
                    for (const std::vector<ItemPos>& violated_set: violated_sets) {
                        bool contains = true;
                        for (std::size_t pos = 0; pos < violated_set.size(); ++pos)
                            if (violated_set[pos] > set_copies[pos])
                                contains = false;
                        if (contains)
                            return;
                    }

                    std::vector<Length> lengths_along;
                    std::vector<Length> lengths_across;
                    Length set_length = 0;
                    for (std::size_t pos = 0; pos < other_selected_items.size(); ++pos) {
                        const ItemType& item_type = instance.item_type(other_selected_items[pos].first);
                        for (ItemPos copy = 0; copy < set_copies[pos]; ++copy) {
                            lengths_along.push_back(length_along(item_type));
                            lengths_across.push_back(length_across(item_type));
                            set_length += length_along(item_type);
                        }
                    }

                    // Item types crossing the middle line which can't be
                    // placed above or below any item of S.
                    Length shortest_length_across = *std::min_element(
                            lengths_across.begin(),
                            lengths_across.end());
                    std::vector<ItemTypeId> conflicting_item_type_ids;
                    Length selected_conflicting_length = 0;
                    for (ItemTypeId item_type_id = 0;
                            item_type_id < instance.number_of_item_types();
                            ++item_type_id) {
                        if (!counted(item_type_id))
                            continue;
                        const ItemType& item_type = instance.item_type(item_type_id);
                        if (2 * length_across(item_type) <= bin_length_across)
                            continue;
                        if (length_across(item_type) + shortest_length_across <= bin_length_across)
                            continue;
                        conflicting_item_type_ids.push_back(item_type_id);
                        selected_conflicting_length += length_along(item_type) * selected_copies[item_type_id];
                    }

                    // The covered length is at most the length of S.
                    if (selected_conflicting_length + set_length <= bin_length_along)
                        return;
                    Length covered_length = minimum_covered_length(
                            lengths_along,
                            lengths_across,
                            bin_length_across);
                    if (selected_conflicting_length + covered_length <= bin_length_along)
                        return;

                    violated_sets.push_back(set_copies);
                    ResourceCut cut;
                    cut.capacity = (double)(bin_length_along + set_length - covered_length);
                    for (ItemTypeId item_type_id: conflicting_item_type_ids) {
                        const ItemType& item_type = instance.item_type(item_type_id);
                        cut.consumption.push_back({item_type_id, {(double)length_along(item_type)}});
                    }
                    for (std::size_t pos = 0; pos < other_selected_items.size(); ++pos) {
                        if (set_copies[pos] == 0)
                            continue;
                        const ItemType& item_type = instance.item_type(other_selected_items[pos].first);
                        std::vector<double> schedule(set_copies[pos], (double)length_along(item_type));
                        schedule.push_back(0.0);
                        cut.consumption.push_back({other_selected_items[pos].first, schedule});
                    }
                    cuts.push_back(cut);
                    return;
                }
                if (item_pos == other_selected_items.size())
                    return;
                ItemPos maximum_copies = (std::min)(remaining_size, other_selected_items[item_pos].second);
                for (ItemPos copies = maximum_copies; copies >= 0; --copies) {
                    set_copies[item_pos] = copies;
                    enumerate_sets(item_pos + 1, remaining_size - copies);
                }
                set_copies[item_pos] = 0;
            };
            enumerate_sets(0, set_size);
        }
    }
    return cuts;
}

std::vector<StaticBinTypeResources> compute_static_bin_type_resources(
        const Instance& instance)
{
    std::vector<StaticBinTypeResources> resources(instance.number_of_bin_types());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        StaticBinTypeResources& bin_type_resources = resources[bin_type_id];
        for (ItemTypeId item_type_id_1 = 0;
                item_type_id_1 < instance.number_of_item_types();
                ++item_type_id_1) {
            const ItemType& item_type_1 = instance.item_type(item_type_id_1);
            if (!instance.item_type_fits_bin_type(item_type_id_1, bin_type_id))
                continue;
            for (ItemTypeId item_type_id_2 = item_type_id_1;
                    item_type_id_2 < instance.number_of_item_types();
                    ++item_type_id_2) {
                const ItemType& item_type_2 = instance.item_type(item_type_id_2);
                if (!instance.item_type_fits_bin_type(item_type_id_2, bin_type_id))
                    continue;
                if (!items_incompatible(item_type_1, item_type_2, bin_type))
                    continue;
                ResourceCut cut;
                if (item_type_id_2 == item_type_id_1) {
                    cut.capacity = 1.0;
                    cut.consumption.push_back({item_type_id_1, threshold_schedule(2)});
                } else {
                    cut.capacity = 1.0;
                    cut.consumption.push_back({item_type_id_1, threshold_schedule(1)});
                    cut.consumption.push_back({item_type_id_2, threshold_schedule(1)});
                }
                bin_type_resources.incompatible_pair_cuts.push_back(cut);
            }
        }
        bin_type_resources.middle_line_cuts = compute_middle_line_cuts(instance, bin_type_id);
    }
    return resources;
}

/**
 * Item type precedence pairs (dominated_item_type_id, dominating_item_type_id)
 * to declare on the onedimensional master via
 * 'InstanceBuilder::add_item_type_precedence' (see its doc comment, and
 * 'onedimensional::milp_assignment''s "Constraints: item type precedence",
 * for the exact semantics this expresses and why it is sound - and, unlike
 * the pairwise-incompatibility/no-good-cut resources above, correctly
 * multi-bin-safe). Computed once, upfront: these do not depend on any
 * particular Benders iteration.
 *
 * item_type_2 dominates item_type_1 when profit_2 >= profit_1 and
 * item_type_2 fits the footprint of item_type_1 (see
 * 'item_type_fits_footprint_of'; ties broken by lower id, to avoid a
 * mutual-domination deadlock), *and* item_type_2 is eligible for every bin
 * type item_type_1 is eligible for (a superset, not just "both fit
 * somewhere"): the underlying exchange argument (swap one dominated unit
 * for one dominating unit, which always fits in the same freed space, and
 * never decreases profit) needs to work wherever item_type_1 might
 * actually be placed, so item_type_2 must be placeable there too. The
 * exchange must also leave the consumption of every resource of the
 * instance unchanged (penalized ones included, e.g. the cuts of a column
 * generation passed as penalized resources, whose penalties would otherwise
 * make the exchange decrease the profit): both item types have the same
 * constant consumption in each resource (or none). Not
 * declared at all for non-Knapsack objectives: 'milp_assignment' makes any
 * declared pair an automatic no-op for those (their demand constraints
 * already force every item type's count, so there is never a "free" copy
 * of the dominating item type to swap in), so skipping them here just
 * avoids the wasted MILP size.
 */
std::vector<std::pair<ItemTypeId, ItemTypeId>> compute_item_type_precedences(
        const Instance& instance)
{
    std::vector<std::pair<ItemTypeId, ItemTypeId>> precedences;
    if (instance.objective() != Objective::Knapsack)
        return precedences;

    // Consumption schedule of each item type in each resource of the
    // instance (empty if it doesn't consume it).
    std::vector<std::vector<std::vector<double>>> resource_consumptions(instance.number_of_item_types());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {
                resource_consumptions[item_type_id].push_back({});
            }
            const Resource& resource = bin_type.resource(resource_id);
            for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource.item_consumptions)
                resource_consumptions[entry.first].back() = entry.second;
        }
    }
    auto same_constant_consumptions = [&resource_consumptions](
            ItemTypeId item_type_id_1,
            ItemTypeId item_type_id_2)
    {
        const std::vector<std::vector<double>>& consumptions_1 = resource_consumptions[item_type_id_1];
        const std::vector<std::vector<double>>& consumptions_2 = resource_consumptions[item_type_id_2];
        for (std::size_t resource_pos = 0; resource_pos < consumptions_1.size(); ++resource_pos) {
            const std::vector<double>& schedule_1 = consumptions_1[resource_pos];
            const std::vector<double>& schedule_2 = consumptions_2[resource_pos];
            if (schedule_1.empty() && schedule_2.empty())
                continue;
            if (schedule_1.size() != 1 || schedule_2.size() != 1 || schedule_1[0] != schedule_2[0])
                return false;
        }
        return true;
    };

    for (ItemTypeId item_type_id_1 = 0;
            item_type_id_1 < instance.number_of_item_types();
            ++item_type_id_1) {
        const ItemType& item_type_1 = instance.item_type(item_type_id_1);
        for (ItemTypeId item_type_id_2 = 0;
                item_type_id_2 < instance.number_of_item_types();
                ++item_type_id_2) {
            if (item_type_id_2 == item_type_id_1)
                continue;
            const ItemType& item_type_2 = instance.item_type(item_type_id_2);
            if (item_type_2.profit < item_type_1.profit)
                continue;
            if (!item_type_fits_footprint_of(item_type_2, item_type_1))
                continue;
            if (!same_constant_consumptions(item_type_id_1, item_type_id_2))
                continue;
            bool fully_tied = item_type_2.profit == item_type_1.profit
                    && item_type_fits_footprint_of(item_type_1, item_type_2);
            if (fully_tied && item_type_id_2 >= item_type_id_1)
                continue;
            bool item_1_fits_somewhere = false;
            bool superset = true;
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < instance.number_of_bin_types();
                    ++bin_type_id) {
                if (!instance.item_type_fits_bin_type(item_type_id_1, bin_type_id))
                    continue;
                item_1_fits_somewhere = true;
                if (!instance.item_type_fits_bin_type(item_type_id_2, bin_type_id)) {
                    superset = false;
                    break;
                }
            }
            if (!item_1_fits_somewhere || !superset)
                continue;
            precedences.push_back({item_type_id_1, item_type_id_2});
        }
    }
    return precedences;
}

/** Add a cut as a new resource on a bin type. */
void add_cut_as_resource(
        onedimensional::InstanceBuilder& master_instance_builder,
        BinTypeId master_bin_type_id,
        const ResourceCut& cut)
{
    ResourceId resource_id = master_instance_builder.add_bin_type_resource(
            master_bin_type_id, cut.capacity);
    for (const std::pair<ItemTypeId, std::vector<double>>& entry: cut.consumption) {
        master_instance_builder.add_resource_consumption(
                master_bin_type_id,
                resource_id,
                entry.first,
                entry.second);
    }
}

/** Build the onedimensional master instance for the current iteration. */
onedimensional::Instance build_master_instance(
        const Instance& instance,
        const std::vector<StaticBinTypeResources>& static_resources,
        const std::vector<std::pair<ItemTypeId, ItemTypeId>>& item_type_precedences,
        const std::vector<std::vector<ResourceCut>>& dff_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& triplet_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& chain_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& no_good_cuts_by_bin_type,
        BinPos bin_packing_goal,
        Profit knapsack_goal,
        Profit variable_sized_bin_packing_goal)
{
    onedimensional::InstanceBuilder master_instance_builder;
    master_instance_builder.set_objective(onedimensional_subproblem_objective(instance.objective()));
    master_instance_builder.set_bin_packing_goal(bin_packing_goal);
    master_instance_builder.set_knapsack_goal(knapsack_goal);
    master_instance_builder.set_variable_sized_bin_packing_goal(variable_sized_bin_packing_goal);

    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        BinTypeId master_bin_type_id = master_instance_builder.add_bin_type(bin_type.area());
        master_instance_builder.set_bin_type_cost(master_bin_type_id, bin_type.cost);
        master_instance_builder.set_bin_type_copies(master_bin_type_id, bin_type.copies);
        master_instance_builder.set_bin_type_copies_min(master_bin_type_id, bin_type.copies_min);
        // The original bin type's eligibility ids are not copied here: every
        // item type that needs any eligibility restriction (the original
        // one, a 2D-dimension-fit restriction, or both) gets its own fresh
        // eligibility id below instead, so the original id values are never
        // referenced in the master instance.

        const StaticBinTypeResources& bin_type_resources = static_resources[bin_type_id];
        for (const ResourceCut& cut: bin_type_resources.incompatible_pair_cuts) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }
        for (const ResourceCut& cut: bin_type_resources.middle_line_cuts) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }
        for (const ResourceCut& cut: dff_cuts_by_bin_type[bin_type_id]) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }
        for (const ResourceCut& cut: triplet_cuts_by_bin_type[bin_type_id]) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }
        for (const ResourceCut& cut: chain_cuts_by_bin_type[bin_type_id]) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }
        for (const ResourceCut& cut: no_good_cuts_by_bin_type[bin_type_id]) {
            add_cut_as_resource(master_instance_builder, master_bin_type_id, cut);
        }

        // Copy the original instance's own user-defined resources (as
        // opposed to the cuts above, which are also encoded as resources
        // but generated internally by this algorithm). Bin type and item
        // type ids are numerically identical between 'instance' and the
        // master (see the doc comment below), so no remapping is needed.
        // Resources are enforced directly by the master's own MILP this
        // way: the geometric slave subproblem never needs to know about
        // them at all, since the master never proposes a bin assignment
        // that violates one in the first place.
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            ResourceId master_resource_id = master_instance_builder.add_bin_type_resource(
                    master_bin_type_id,
                    resource.capacity,
                    resource.penalize,
                    resource.penalty);
            master_instance_builder.set_bin_type_resource_tolerance(
                    master_bin_type_id,
                    master_resource_id,
                    resource.tolerance);
            for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource.item_consumptions) {
                master_instance_builder.add_resource_consumption(
                        master_bin_type_id,
                        master_resource_id,
                        entry.first,
                        entry.second);
            }
        }
    }

    // Fresh eligibility ids, local to this master instance, one per item
    // type that needs any restriction; unrestricted below.
    EligibilityId next_eligibility_id = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        ItemTypeId master_item_type_id = master_instance_builder.add_item_type(item_type.area());
        master_instance_builder.set_item_type_copies(master_item_type_id, item_type.copies);
        master_instance_builder.set_item_type_copies_min(master_item_type_id, item_type.copies_min);
        if (instance.objective() == Objective::Knapsack) {
            master_instance_builder.set_item_type_profit(master_item_type_id, item_type.profit);
        }

        bool fits_all_bins = true;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            if (!instance.item_type_fits_bin_type(item_type_id, bin_type_id)) {
                fits_all_bins = false;
                break;
            }
        }
        if (fits_all_bins) {
            // No restriction at all: leave the default eligibility_id (-1).
            continue;
        }

        EligibilityId master_eligibility_id = next_eligibility_id++;
        master_instance_builder.set_item_type_eligibility(master_item_type_id, master_eligibility_id);
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance.number_of_bin_types();
                ++bin_type_id) {
            if (instance.item_type_fits_bin_type(item_type_id, bin_type_id))
                master_instance_builder.add_bin_type_eligibility(bin_type_id, master_eligibility_id);
        }
    }

    // Bin-type and item-type ids in the master are numerically identical to
    // the original instance's (every type is always added, never a
    // subset), so the precedence pairs can be declared directly, unchanged.
    for (const std::pair<ItemTypeId, ItemTypeId>& precedence: item_type_precedences) {
        master_instance_builder.add_item_type_precedence(
                precedence.first, precedence.second);
    }

    return master_instance_builder.build();
}

/**
 * Aggregate a onedimensional solution bin's flat (one entry per unit)
 * item list into (item_type_id, count) pairs.
 */
std::vector<std::pair<ItemTypeId, ItemPos>> aggregate_bin_items(
        const onedimensional::SolutionBin& bin,
        ItemTypeId number_of_item_types)
{
    std::vector<ItemPos> counts(number_of_item_types, 0);
    for (const onedimensional::SolutionItem& item: bin.items)
        counts[item.item_type_id]++;
    std::vector<std::pair<ItemTypeId, ItemPos>> result;
    for (ItemTypeId item_type_id = 0;
            item_type_id < number_of_item_types;
            ++item_type_id) {
        if (counts[item_type_id] > 0)
            result.push_back({item_type_id, counts[item_type_id]});
    }
    return result;
}

/**
 * Total resource consumption a bin's item type counts (dense, indexed by
 * item_type_id) contribute to a cut, replaying its per-item-type,
 * per-copy consumption schedule exactly as
 * 'onedimensional::BinType::item_resource_consumption' does (see there):
 * cumulative, not just the marginal contribution of the last copy.
 */
double resource_cut_consumption(
        const ResourceCut& resource_cut,
        const std::vector<ItemPos>& item_type_counts)
{
    double consumption = 0.0;
    for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource_cut.consumption) {
        ItemPos count = item_type_counts[entry.first];
        for (ItemPos copy = 0; copy < count; ++copy) {
            consumption += (copy < (ItemPos)entry.second.size())?
                entry.second[copy]:
                entry.second.back();
        }
    }
    return consumption;
}

/**
 * 'true' iff 'cut' (a resource on bin type 'bin_type_id') is violated by
 * some bin of that type in 'solution' - see 'resource_cut_consumption'.
 */
bool cut_violates_solution(
        const Instance& instance,
        const Solution& solution,
        BinTypeId bin_type_id,
        const ResourceCut& cut)
{
    for (BinPos solution_bin_pos = 0;
            solution_bin_pos < solution.number_of_different_bins();
            ++solution_bin_pos) {
        const SolutionBin& solution_bin = solution.bin(solution_bin_pos);
        if (solution_bin.bin_type_id != bin_type_id)
            continue;
        std::vector<ItemPos> item_type_counts(instance.number_of_item_types(), 0);
        for (const SolutionItem& item: solution_bin.items)
            item_type_counts[item.item_type_id]++;
        if (strictly_greater(resource_cut_consumption(cut, item_type_counts), cut.capacity))
            return true;
    }
    return false;
}

/**
 * Check that no accumulated cut (dual-feasible-function, triplet-
 * incompatibility, or no-good) excludes 'solution' - the algorithm's own
 * current best known feasible solution to 'instance' itself, not the
 * master's relaxation.
 *
 * Only meaningful once every no-good cut added so far is backed by a
 * genuine proof of infeasibility (dual-feasible-function and triplet-
 * incompatibility cuts always are; see
 * 'all_cuts_proven_infeasible' at the call site): in that
 * regime, every cut is sound (derived from - and only from - a
 * combination proven infeasible in true 2D geometry), so the best known
 * solution, itself a genuinely feasible packing, must satisfy every one
 * of them. A violation here is therefore not a fluke: it is a proof that
 * some cut (or its lifting) is unsound.
 */
void check_cuts_against_best_solution(
        const Instance& instance,
        const Solution& solution,
        const std::vector<std::vector<ResourceCut>>& dff_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& triplet_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& chain_cuts_by_bin_type,
        const std::vector<std::vector<ResourceCut>>& no_good_cuts_by_bin_type)
{
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        for (const ResourceCut& cut: dff_cuts_by_bin_type[bin_type_id]) {
            if (cut_violates_solution(instance, solution, bin_type_id, cut)) {
                throw std::logic_error(
                        FUNC_SIGNATURE + ": a dual-feasible-function cut excludes "
                        "the current best solution.");
            }
        }
        for (const ResourceCut& cut: triplet_cuts_by_bin_type[bin_type_id]) {
            if (cut_violates_solution(instance, solution, bin_type_id, cut)) {
                throw std::logic_error(
                        FUNC_SIGNATURE + ": a triplet-incompatibility cut excludes "
                        "the current best solution.");
            }
        }
        for (const ResourceCut& cut: chain_cuts_by_bin_type[bin_type_id]) {
            if (cut_violates_solution(instance, solution, bin_type_id, cut)) {
                throw std::logic_error(
                        FUNC_SIGNATURE + ": a chain cut excludes "
                        "the current best solution.");
            }
        }
        for (const ResourceCut& cut: no_good_cuts_by_bin_type[bin_type_id]) {
            if (cut_violates_solution(instance, solution, bin_type_id, cut)) {
                throw std::logic_error(
                        FUNC_SIGNATURE + ": a no-good cut excludes "
                        "the current best solution.");
            }
        }
    }
}

}

std::vector<double> packingsolver::rectangle::threshold_schedule(ItemPos threshold)
{
    std::vector<double> schedule(threshold, 1.0);
    schedule.push_back(0.0);
    return schedule;
}

ResourceCut packingsolver::rectangle::lift_no_good_cut(
        const ResourceCut& original_cut,
        const Instance& instance,
        BinTypeId bin_type_id,
        const BendersDecompositionParameters& parameters)
{
    struct SEntry
    {
        ItemTypeId item_type_id;
        ItemPos copies;
        double profit;
    };

    std::vector<bool> in_cut(instance.number_of_item_types(), false);
    std::vector<SEntry> s_entries;
    // '|C|' in the paper's own notation: the *original* cover's size, fixed
    // for the whole procedure - every candidate's alpha is measured against
    // this same constant, never against a running total that includes
    // previously lifted coefficients (Algorithm 2 always computes
    // 'alpha_j* := |C| - 1 - z(2D-KP(S, j*))', with '|C| - 1' unchanged
    // throughout the 'for each j*' loop; only 'S' itself grows). Getting
    // this wrong by re-deriving it from a growing running total instead
    // compounds: a larger total inflates the next alpha, which inflates
    // the total further, without bound.
    const double cover_size = original_cut.capacity + 1.0;
    for (const std::pair<ItemTypeId, std::vector<double>>& entry: original_cut.consumption) {
        ItemPos threshold = (ItemPos)entry.second.size() - 1;
        s_entries.push_back({entry.first, threshold, 1.0});
        in_cut[entry.first] = true;
    }

    ResourceCut lifted_cut = original_cut;
    for (ItemTypeId candidate_id = 0;
            candidate_id < instance.number_of_item_types();
            ++candidate_id) {
        if (in_cut[candidate_id])
            continue;
        if (!instance.item_type_fits_bin_type(candidate_id, bin_type_id))
            continue;
        if (parameters.timer.needs_to_end())
            break;

        InstanceBuilder sub_instance_builder;
        sub_instance_builder.set_objective(Objective::Knapsack);
        sub_instance_builder.set_parameters(instance.parameters());
        sub_instance_builder.set_original_instance(instance);
        BinTypeId sub_bin_type_id = sub_instance_builder.add_bin_type_from_original_instance(bin_type_id);
        sub_instance_builder.set_bin_type_copies(sub_bin_type_id, 1);
        sub_instance_builder.set_bin_type_copies_min(sub_bin_type_id, 0);
        for (const SEntry& s_entry: s_entries) {
            ItemTypeId sub_item_type_id = sub_instance_builder.add_item_type_from_original_instance(s_entry.item_type_id);
            sub_instance_builder.set_item_type_profit(sub_item_type_id, s_entry.profit);
            sub_instance_builder.set_item_type_copies(sub_item_type_id, s_entry.copies);
        }
        // j* forced into exactly 1 copy via 'copies_min', at profit 0 (see
        // the function-level comment above for why a profit incentive
        // cannot substitute for this).
        ItemTypeId sub_candidate_id = sub_instance_builder.add_item_type_from_original_instance(candidate_id);
        sub_instance_builder.set_item_type_profit(sub_candidate_id, 0.0);
        sub_instance_builder.set_item_type_copies(sub_candidate_id, 1);
        sub_instance_builder.set_item_type_copies_min(sub_candidate_id, 1);
        Instance sub_instance = sub_instance_builder.build();

        BarRelaxationParameters bar_relaxation_parameters;
        bar_relaxation_parameters.verbosity_level = 0;
        bar_relaxation_parameters.timer = parameters.timer;
        bar_relaxation_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
        bar_relaxation_parameters.optimization_mode
            = (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
            OptimizationMode::NotAnytimeSequential:
            OptimizationMode::NotAnytime;
        BarRelaxationOutput bar_relaxation_output = bar_relaxation(sub_instance, bar_relaxation_parameters);

        // j* contributes 0 to the objective by construction, so the
        // reported bound is exactly 'S''s contribution alongside it -
        // no arithmetic needed to back a forced profit back out.
        double s_contribution = bar_relaxation_output.knapsack_bound;
        double alpha = cover_size - 1.0 - s_contribution;
        // '+ 1e-6' guards against floating-point noise from the LP solve
        // rounding an exact integer value down (e.g. 3 computed as
        // 2.9999999997): never enough to round a genuinely fractional
        // value up to the next integer, which would overstate alpha and
        // make the cut unsound.
        ItemPos alpha_rounded = (alpha > 0.0)?
            (ItemPos)std::floor(alpha + 1e-6) : 0;

        if (alpha_rounded > 0) {
            // The presence of j* in the bin is worth 'alpha_rounded': its
            // first copy consumes all of it, its other copies nothing.
            lifted_cut.consumption.push_back(
                    {candidate_id, {(double)alpha_rounded, 0.0}});
            s_entries.push_back({candidate_id, 1, (double)alpha_rounded});
        }
    }
    return lifted_cut;
}

BendersDecompositionOutput packingsolver::rectangle::benders_decomposition(
        const Instance& instance,
        const BendersDecompositionParameters& parameters)
{
    BendersDecompositionOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    std::vector<StaticBinTypeResources> static_resources = compute_static_bin_type_resources(instance);
    std::vector<std::pair<ItemTypeId, ItemTypeId>> item_type_precedences = compute_item_type_precedences(instance);

    // Cuts accumulated so far, bucketed per bin type.
    std::vector<std::vector<ResourceCut>> dff_cuts_by_bin_type(instance.number_of_bin_types());
    std::vector<std::vector<ResourceCut>> triplet_cuts_by_bin_type(instance.number_of_bin_types());
    std::vector<std::vector<ResourceCut>> chain_cuts_by_bin_type(instance.number_of_bin_types());
    std::vector<std::vector<ResourceCut>> no_good_cuts_by_bin_type(instance.number_of_bin_types());

    // 'true' iff every cut added so far is backed by a proof of
    // infeasibility (a dual-feasible-function or triplet-incompatibility
    // cut always is; a no-good cut only is if
    // its subproblem was proven infeasible, not merely incomplete). The
    // master's relaxation bound is only a valid bound as long as this
    // holds: a cut added without proof
    // may have removed a genuinely feasible (and possibly optimal) region.
    bool all_cuts_proven_infeasible = true;

    // Number of iterations that actually solved at least one feasibility
    // subproblem so far - see
    // 'BendersDecompositionParameters::not_anytime_maximum_number_of_subproblem_solves'.
    Counter number_of_subproblem_solves = 0;

    // Goals of the master problems: the cuts are only ever added, so the
    // bound of a master problem is a bound for the next ones, even if it
    // isn't proven optimal. The best bound of the master problems solved so
    // far is their goal: a solution reaching it is optimal.
    BinPos master_bin_packing_goal = 0;
    Profit master_knapsack_goal = std::numeric_limits<Profit>::infinity();
    Profit master_variable_sized_bin_packing_goal = 0;

    for (output.number_of_iterations = 0;
            ;
            ++output.number_of_iterations) {
        //std::cout << "iteration " << output.number_of_iterations << std::endl;

        // Check maximum number of iterations.
        if (parameters.optimization_mode != OptimizationMode::Anytime
                && parameters.optimization_mode != OptimizationMode::Exact
                && parameters.not_anytime_maximum_number_of_iterations >= 0
                && output.number_of_iterations >= parameters.not_anytime_maximum_number_of_iterations) {
            break;
        }

        // Build and solve the master problem.
        auto master_begin = std::chrono::steady_clock::now();
        onedimensional::Instance master_instance = build_master_instance(
                instance,
                static_resources,
                item_type_precedences,
                dff_cuts_by_bin_type,
                triplet_cuts_by_bin_type,
                chain_cuts_by_bin_type,
                no_good_cuts_by_bin_type,
                master_bin_packing_goal,
                master_knapsack_goal,
                master_variable_sized_bin_packing_goal);
        onedimensional::OptimizeParameters master_parameters;
        master_parameters.verbosity_level = 0;
        master_parameters.timer = parameters.timer;
        master_parameters.optimization_mode
            = (parameters.optimization_mode == OptimizationMode::Exact)?
            OptimizationMode::Exact:
            (parameters.optimization_mode == OptimizationMode::NotAnytimeSequential)?
            OptimizationMode::NotAnytimeSequential:
            OptimizationMode::NotAnytimeDeterministic;
        master_parameters.use_tree_search = parameters.master_problem_use_tree_search;
        master_parameters.use_milp_assignment = parameters.master_problem_use_milp_assignment;
        master_parameters.linear_programming_solver_name = parameters.linear_programming_solver_name;
        onedimensional::Output master_output = onedimensional::optimize(
                master_instance, master_parameters);
        auto master_end = std::chrono::steady_clock::now();
        output.master_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                master_end - master_begin).count();

        // Check end.
        if (parameters.timer.needs_to_end())
            break;

        if (all_cuts_proven_infeasible) {
            // 'master_output' is a 'onedimensional::Output', a different
            // type from this 'rectangle::AlgorithmFormatter''s own, so it
            // can't be forwarded via 'update_bounds' - checked manually
            // instead.
            if (master_output.is_proven_infeasible) {
                algorithm_formatter.update_is_proven_infeasible(
                        prefix_label("master", master_output.is_proven_infeasible_label));
            } else if (instance.objective() == Objective::Knapsack) {
                algorithm_formatter.update_knapsack_bound(
                        master_output.knapsack_bound,
                        prefix_label("master", master_output.knapsack_bound_label));
            } else if (instance.objective() == Objective::BinPacking) {
                algorithm_formatter.update_bin_packing_bound(
                        master_output.bin_packing_bound,
                        prefix_label("master", master_output.bin_packing_bound_label));
            } else if (is_variable_sized_bin_packing(instance.objective())) {
                algorithm_formatter.update_variable_sized_bin_packing_bound(
                        master_output.variable_sized_bin_packing_bound,
                        prefix_label("master", master_output.variable_sized_bin_packing_bound_label));
            }
        }
        // Check end.
        if (parameters.timer.needs_to_end())
            break;

        const onedimensional::Solution& master_solution = master_output.solution_pool.best();
        if (instance.objective() == Objective::BinPacking) {
            master_bin_packing_goal = (std::max)(
                    master_bin_packing_goal,
                    master_output.bin_packing_bound);
        } else if (instance.objective() == Objective::Knapsack) {
            master_knapsack_goal = (std::min)(
                    master_knapsack_goal,
                    master_output.knapsack_bound);
        } else if (is_variable_sized_bin_packing(instance.objective())) {
            master_variable_sized_bin_packing_goal = (std::max)(
                    master_variable_sized_bin_packing_goal,
                    master_output.variable_sized_bin_packing_bound);
        }

        // For 'Knapsack', the master's demand constraint is '<=', so the
        // empty selection is always feasible: the master can never itself
        // be infeasible. For 'BinPacking' and 'VariableSizedBinPacking',
        // the demand constraint is an equality (every item must be
        // packed), so a master with too little bin supply genuinely can be
        // infeasible - in which case 'milp_assignment' leaves its solution
        // pool at its default empty entry (0 bins), with no other signal.
        // Since the timer has already been checked above, an empty result
        // here is not a timeout: it means the (sub-)problem given to the
        // master has no feasible solution at all, which should not happen
        // for a well-formed instance.
        // For 'Feasibility', the bins are those of the instance: the master
        // is infeasible if the items don't fit in them (it is then proven
        // infeasible above if all the cuts are sound).
        if (master_solution.number_of_bins() == 0
                && instance.number_of_items() > 0
                && instance.objective() == Objective::Feasibility) {
            break;
        }
        if (master_solution.number_of_bins() == 0
                && instance.number_of_items() > 0
                && instance.objective() != Objective::Knapsack) {
            throw std::runtime_error(
                    FUNC_SIGNATURE + ": "
                    "the master problem should not be infeasible.");
        }

        // Stop if this iteration's master candidate cannot possibly beat
        // the current best solution - comparing 'master_solution' itself
        // directly, not 'master_output.bin_packing_bound' (and friends,
        // updated above): the master is solved via an 'Anytime' algorithm,
        // so that separately-tracked bound can lag well behind what the
        // master's own solve actually found, especially once
        // 'master_problem_use_milp_assignment' lets it solve the master to
        // its own proven optimum without that optimum having been
        // propagated into the tracked bound - relying on the bound alone
        // (as 'Output::is_proven_optimal' does) could miss this and keep
        // refining cuts and re-solving subproblems for a candidate already
        // known not to help. Not gated by 'all_cuts_proven_infeasible',
        // unlike the bound updates above: this isn't claiming a proof of
        // optimality, just declining to search further - exactly like the
        // timer/iteration-cap stops elsewhere in this loop, which return the
        // best solution found without asserting it is optimal. An unproven
        // cut already accepted the risk of excluding a genuinely better
        // region for the sake of converging faster; stopping here on that
        // same (possibly unsound) master model is no additional risk.
        if (output.solution_pool.best().feasible()) {
            if (instance.objective() == Objective::Knapsack) {
                if (master_solution.profit() <= output.solution_pool.best().profit())
                    break;
            } else if (instance.objective() == Objective::BinPacking) {
                if (master_solution.number_of_bins() >= output.solution_pool.best().number_of_bins())
                    break;
            } else if (is_variable_sized_bin_packing(instance.objective())) {
                if (master_solution.cost() >= output.solution_pool.best().cost())
                    break;
            }
        }

        // Pass 1: check every bin of the master's candidate for a violated
        // dual-feasible-function inequality before paying for the
        // (potentially expensive) feasibility subproblems. Unlike a
        // no-good cut on an exact selection, a dual-feasible-function cut
        // is a general inequality valid for any selection assigned to a
        // bin of that type, so it is added as a permanent resource. If any
        // bin has one, add the most-violated cut for every bin that has
        // one, and skip the subproblems entirely this iteration.
        bool dff_violation_found = false;
        auto dff_begin = std::chrono::steady_clock::now();
        for (BinPos master_bin_pos = 0;
                master_bin_pos < master_solution.number_of_different_bins();
                ++master_bin_pos) {
            const onedimensional::SolutionBin& master_bin = master_solution.bin(master_bin_pos);
            std::vector<std::pair<ItemTypeId, ItemPos>> selected_items = aggregate_bin_items(
                    master_bin, instance.number_of_item_types());
            DualFeasibleFunctionsCut dff_cut = find_most_violated_dual_feasible_function_cut(
                    instance, master_bin.bin_type_id, selected_items);
            if (dff_cut.found) {
                dff_violation_found = true;
                ResourceCut resource_cut;
                resource_cut.capacity = dff_cut.bound;
                for (ItemTypeId item_type_id = 0;
                        item_type_id < instance.number_of_item_types();
                        ++item_type_id) {
                    if (dff_cut.coefficients[item_type_id] != 0.0) {
                        resource_cut.consumption.push_back(
                                {item_type_id, {dff_cut.coefficients[item_type_id]}});
                    }
                }
                dff_cuts_by_bin_type[master_bin.bin_type_id].push_back(resource_cut);
            }
        }
        auto dff_end = std::chrono::steady_clock::now();
        output.dual_feasible_functions_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                dff_end - dff_begin).count();
        if (dff_violation_found) {
            //std::cout << "dff_violation_found" << std::endl;
            output.number_of_dual_feasible_function_terminations++;
            continue;
        }

        // Pass 1b: no bin had a dual-feasible-function violation either;
        // check every bin of the master's candidate for an incompatible
        // triplet (see 'item_subset_incompatibility.hpp') before paying for
        // the (potentially expensive) feasibility subproblems. Like a
        // dual-feasible-function cut, an incompatible triplet is valid
        // for any selection assigned to a bin of that type, so it is
        // added as a permanent resource. If any bin has one, add every
        // one found for every bin that has one, and skip the subproblems
        // entirely this iteration.
        bool triplet_violation_found = false;
        auto triplets_begin = std::chrono::steady_clock::now();
        for (BinPos master_bin_pos = 0;
                master_bin_pos < master_solution.number_of_different_bins();
                ++master_bin_pos) {
            const onedimensional::SolutionBin& master_bin = master_solution.bin(master_bin_pos);
            std::vector<std::pair<ItemTypeId, ItemPos>> selected_items = aggregate_bin_items(
                    master_bin, instance.number_of_item_types());
            std::vector<IncompatibleTriplet> incompatible_triplets = find_incompatible_triplets(
                    instance, master_bin.bin_type_id, selected_items);
            for (const IncompatibleTriplet& incompatible_triplet: incompatible_triplets) {
                triplet_violation_found = true;
                // 'item_type_ids' is sorted, so equal ids are already
                // adjacent - group them into a single threshold-schedule
                // entry per distinct item type (see 'ResourceCut''s own
                // doc comment for why a uniform per-unit consumption
                // cannot express this directly).
                ResourceCut resource_cut;
                resource_cut.capacity = 2.0;
                ItemTypeId group_item_type_id = incompatible_triplet.item_type_ids[0];
                ItemPos group_count = 0;
                for (ItemTypeId item_type_id: incompatible_triplet.item_type_ids) {
                    if (item_type_id != group_item_type_id) {
                        resource_cut.consumption.push_back(
                                {group_item_type_id, threshold_schedule(group_count)});
                        group_item_type_id = item_type_id;
                        group_count = 0;
                    }
                    group_count++;
                }
                resource_cut.consumption.push_back(
                        {group_item_type_id, threshold_schedule(group_count)});
                triplet_cuts_by_bin_type[master_bin.bin_type_id].push_back(resource_cut);
            }
        }
        auto triplets_end = std::chrono::steady_clock::now();
        output.triplets_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                triplets_end - triplets_begin).count();
        if (triplet_violation_found) {
            output.number_of_triplet_terminations++;
            continue;
        }

        // Pass 1c: no bin had an incompatible triplet either; check every
        // bin for a violated chain cut (see 'find_violated_chain_cuts').
        // Like the cuts above, it is valid for any selection assigned to a
        // bin of that type, so it is added as a permanent resource.
        bool chain_violation_found = false;
        auto chains_begin = std::chrono::steady_clock::now();
        for (BinPos master_bin_pos = 0;
                master_bin_pos < master_solution.number_of_different_bins();
                ++master_bin_pos) {
            const onedimensional::SolutionBin& master_bin = master_solution.bin(master_bin_pos);
            std::vector<std::pair<ItemTypeId, ItemPos>> selected_items = aggregate_bin_items(
                    master_bin, instance.number_of_item_types());
            std::vector<ResourceCut> chain_cuts = find_violated_chain_cuts(
                    instance,
                    master_bin.bin_type_id,
                    selected_items,
                    parameters.maximum_number_of_items_in_chain_cuts,
                    parameters.timer);
            for (ResourceCut& chain_cut: chain_cuts) {
                chain_violation_found = true;
                chain_cuts_by_bin_type[master_bin.bin_type_id].push_back(std::move(chain_cut));
            }
        }
        auto chains_end = std::chrono::steady_clock::now();
        output.chains_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                chains_end - chains_begin).count();
        if (chain_violation_found) {
            output.number_of_chain_terminations++;
            continue;
        }

        // Check maximum number of subproblem solves. Checked here, not at
        // the top of the loop alongside
        // 'not_anytime_maximum_number_of_iterations', since only past this
        // point is it known that this iteration will actually solve at
        // least one subproblem below (the 'continue' above skips it
        // otherwise).
        if (parameters.optimization_mode != OptimizationMode::Anytime
                && parameters.optimization_mode != OptimizationMode::Exact
                && parameters.not_anytime_maximum_number_of_subproblem_solves >= 0
                && number_of_subproblem_solves >= parameters.not_anytime_maximum_number_of_subproblem_solves) {
            break;
        }
        number_of_subproblem_solves++;

        // Pass 2: no bin had a dual-feasible-function violation; run the
        // actual geometric feasibility subproblem for every bin, adding one
        // no-good cut per infeasible bin found.
        Solution solution(instance);
        bool all_bins_feasible = true;
        bool need_to_end = false;
        for (BinPos master_bin_pos = 0;
                master_bin_pos < master_solution.number_of_different_bins();
                ++master_bin_pos) {
            const onedimensional::SolutionBin& master_bin = master_solution.bin(master_bin_pos);
            std::vector<std::pair<ItemTypeId, ItemPos>> selected_items = aggregate_bin_items(
                    master_bin, instance.number_of_item_types());
            // An empty bin of the master solution is a mandatory bin.
            if (selected_items.empty()) {
                solution.append_empty_bin(master_bin.bin_type_id, master_bin.copies);
                continue;
            }

            // A bin selecting exactly 3 items is already known
            // geometrically feasible at this point: Pass 1b (above) ran
            // 'find_incompatible_triplets' on this exact selection before
            // this iteration ever reached Pass 2, and did not flag it -
            // only a concrete placement (not just that yes/no answer) is
            // still missing, which 'find_triplet_placement' can supply
            // directly (see its own doc comment), without paying for the
            // general feasibility subproblem below at all. Falls back to
            // it on an (unexpected) empty return instead of trusting the
            // two independent checks agree unconditionally.
            ItemPos total_selected_items = 0;
            for (const std::pair<ItemTypeId, ItemPos>& p: selected_items)
                total_selected_items += p.second;
            if (total_selected_items == 3) {
                Solution triplet_solution = find_triplet_placement(instance, master_bin.bin_type_id, selected_items);
                if (triplet_solution.number_of_bins() > 0) {
                    solution.append_bin(triplet_solution, 0, master_bin.copies);
                    continue;
                }
            }

            // Build subproblem instance.
            InstanceBuilder sub_instance_builder;
            sub_instance_builder.set_objective(Objective::Feasibility);
            sub_instance_builder.set_parameters(instance.parameters());
            sub_instance_builder.set_original_instance(instance);
            BinTypeId sub_bin_type_id = sub_instance_builder.add_bin_type_from_original_instance(master_bin.bin_type_id);
            sub_instance_builder.set_bin_type_copies(sub_bin_type_id, 1);
            sub_instance_builder.set_bin_type_copies_min(sub_bin_type_id, 0);
            std::vector<ItemTypeId> sub_to_orig;
            for (const std::pair<ItemTypeId, ItemPos>& p: selected_items) {
                ItemTypeId sub_item_type_id = sub_instance_builder.add_item_type_from_original_instance(p.first);
                sub_instance_builder.set_item_type_copies(sub_item_type_id, p.second);
                sub_to_orig.push_back(p.first);
            }
            Instance sub_instance = sub_instance_builder.build();

            // Solve.
            OptimizeParameters sub_parameters = subproblem_parameters(parameters);
            auto subproblem_begin = std::chrono::steady_clock::now();
            auto sub_output = optimize(sub_instance, sub_parameters);
            auto subproblem_end = std::chrono::steady_clock::now();
            output.subproblem_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                    subproblem_end - subproblem_begin).count();
            const Solution& sub_solution = sub_output.solution_pool.best();

            if (sub_solution.number_of_bins() > 0) {
                // 'master_bin.copies' identical physical bins share this
                // exact item selection (that is what 'copies' > 1 on a
                // single master 'SolutionBin' entry means): since the
                // geometric check above only verifies one representative
                // instance (checking it 'master_bin.copies' times would be
                // redundant, they are all identical), every one of them
                // must be reported here, not just the one verified.
                solution.append_bin(
                        sub_solution,
                        0,  // bin_pos
                        master_bin.copies,
                        {master_bin.bin_type_id},
                        sub_to_orig);
            }

            // Check end.
            if (parameters.timer.needs_to_end()) {
                need_to_end = true;
                break;
            }

            if (!sub_solution.feasible()) {
                // Add a no-good cut for every minimal infeasible subset of
                // the selection found (see
                // 'enumerate_minimal_infeasible_subsets') - each one
                // strictly stronger than a single cut built from the whole
                // selection. Added regardless of whether the underlying
                // feasibility subproblem(s) actually *proved* infeasibility
                // or merely ran out of search budget without a definitive
                // answer either way (see 'sub_output.is_proven_infeasible',
                // 'SelectionFeasibility::Unknown'): an unproven cut may
                // still speculatively shrink the master's feasible region
                // and help it converge faster, at the cost of the region
                // possibly no longer being a strict superset of the true
                // one - which is exactly what 'MinimalInfeasibleSubset::proven'
                // (ANDed into 'all_cuts_proven_infeasible' below) exists to
                // track, so the master's *bound* is never trusted while
                // that risk is live (see the gate on 'all_cuts_proven_infeasible'
                // above, and 'check_cuts_against_best_solution').
                all_bins_feasible = false;
                auto minimal_infeasible_subsets_begin = std::chrono::steady_clock::now();
                std::vector<MinimalInfeasibleSubset> minimal_selections
                    = enumerate_minimal_infeasible_subsets(
                            instance,
                            master_bin.bin_type_id,
                            selected_items,
                            sub_output.is_proven_infeasible,
                            parameters,
                            parameters.maximum_number_of_no_good_cuts_per_bin);
                auto minimal_infeasible_subsets_end = std::chrono::steady_clock::now();
                output.minimal_infeasible_subsets_time
                    += std::chrono::duration_cast<std::chrono::duration<double>>(
                            minimal_infeasible_subsets_end - minimal_infeasible_subsets_begin).count();
                for (const MinimalInfeasibleSubset& minimal_selection: minimal_selections) {
                    ResourceCut resource_cut;
                    ItemPos cut_size = 0;
                    for (const std::pair<ItemTypeId, ItemPos>& p: minimal_selection.items) {
                        cut_size += p.second;
                        resource_cut.consumption.push_back({p.first, threshold_schedule(p.second)});
                    }
                    resource_cut.capacity = (double)cut_size - 1;

                    // Sequentially lifted into a single, stronger cut (see
                    // 'lift_no_good_cut').
                    auto lifting_begin = std::chrono::steady_clock::now();
                    ResourceCut lifted_cut = lift_no_good_cut(
                            resource_cut, instance, master_bin.bin_type_id, parameters);
                    auto lifting_end = std::chrono::steady_clock::now();
                    output.lifting_time += std::chrono::duration_cast<std::chrono::duration<double>>(
                            lifting_end - lifting_begin).count();
                    no_good_cuts_by_bin_type[master_bin.bin_type_id].push_back(std::move(lifted_cut));
                    all_cuts_proven_infeasible
                        = all_cuts_proven_infeasible && minimal_selection.proven;
                }
            }
        }

        // Update solution.
        if (solution.number_of_bins() > 0) {
            std::stringstream ss;
            ss << "BD it " << output.number_of_iterations;
            algorithm_formatter.update_solution(solution, ss.str());
        }

        // Every feasibility subproblem encountered so far (in this
        // iteration and every previous one) has been solved to proven
        // optimality: every cut accumulated so far is therefore sound (see
        // 'check_cuts_against_best_solution'), so none of them should ever
        // exclude the best solution found so far.
        if (all_cuts_proven_infeasible) {
            check_cuts_against_best_solution(
                    instance,
                    output.solution_pool.best(),
                    dff_cuts_by_bin_type,
                    triplet_cuts_by_bin_type,
                    chain_cuts_by_bin_type,
                    no_good_cuts_by_bin_type);
        }

        if (need_to_end)
            break;

        if (all_bins_feasible) {
            // Every bin of the master's candidate is geometrically
            // feasible: it is a complete, valid, optimal (given the cuts
            // added so far) solution. Stop.
            break;
        }
        output.number_of_subproblem_terminations++;
    }

    algorithm_formatter.end();
    return output;
}
