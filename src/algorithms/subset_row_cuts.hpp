#pragma once

/**
 * Subset-row cuts for the column generation algorithms whose columns are
 * patterns of items: the column generation over bins (see
 * 'column_generation.hpp') and the column generation over strips of
 * rectangleguillotine (see 'column_generation_strips.cpp').
 */

#include "packingsolver/algorithms/common.hpp"

#include "columngenerationsolver/commons.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace packingsolver
{

/**
 * Data specific to a subset-row cut of generalized cardinality (Jepsen,
 * Petersen, Spoorendonk & Pisinger 2008 introduce the cardinality-three case,
 * used for the SR cuts of wang2025_bin_packing; the same multiplier-1/2
 * Chvatal-Gomory rounding argument generalizes to any larger subset, as in
 * the "extended" subset-row cuts used in VRP branch-cut-and-price): given a
 * subset of item types, summing their rows sum_p a_jp xi_p <= q_j (a_jp the
 * number of copies of item type j in pattern p, q_j its number of copies)
 * with multiplier 1/2 each and rounding down gives
 * sum_p floor(sum_{j in subset} a_jp / 2) xi_p
 *     <= floor(sum_{j in subset} q_j / 2).
 * With only item types with 1 copy, a_jp is 0 or 1, and this is
 * sum_{p: pattern p contains >= 2 of the subset} floor(|subset ∩ p| / 2) xi_p
 *     <= floor(|item_type_ids.size()| / 2).
 * The cardinality-three case is the special case where the right-hand side
 * is 1 and the left-hand side coefficient is 0/1 valued ("at most one
 * pattern contains >= 2 of the triplet").
 * When sum_{j in subset} q_j is even, the cut is the sum of the rows divided
 * by 2, so it is never violated: only subsets with an odd total number of
 * copies are useful.
 *
 * Stored in 'Cut::extra' (tagged by 'Cut::name == subset_row_cut_name'):
 * 'columngenerationsolver::Cut' is a concrete, uniform type - cut families
 * are told apart by 'extra', not by subclassing (see 'Cut' in
 * columngenerationsolver). 'item_type_ids' is always kept sorted (by
 * 'build_subset_row_cut' below), so two cuts over the same subset compare
 * equal by simple vector comparison.
 */
struct SubsetRowCutExtra
{
    std::vector<ItemTypeId> item_type_ids;
};

/** Tag used to recognize a subset-row cut among 'Cut::extra' payloads. */
const std::string subset_row_cut_name = "subset_row";

/** Absolute value under which the dual of a cut is considered zero. */
const double cut_dual_tolerance = 1e-9;

/**
 * Build a subset-row cut over the given item type subset - see
 * 'SubsetRowCutExtra' above for the general formula; cardinality 3 with
 * item types with 1 copy is the original Jepsen et al. triple.
 * 'number_of_copies' is the sum of the numbers of copies of the item types
 * of the subset.
 *
 * Coefficient computation is not attached to the cut itself (see 'Cut' in
 * columngenerationsolver): 'subset_row_cut_coefficient' below reads
 * 'SubsetRowCutExtra' back out of 'Cut::extra' and counts item copies via
 * the packed solution stashed in the column's 'extra' field.
 */
inline std::shared_ptr<columngenerationsolver::Cut> build_subset_row_cut(
        std::vector<ItemTypeId> item_type_ids,
        ItemPos number_of_copies)
{
    std::sort(item_type_ids.begin(), item_type_ids.end());

    auto extra = std::make_shared<SubsetRowCutExtra>();
    extra->item_type_ids = item_type_ids;

    auto cut = std::make_shared<columngenerationsolver::Cut>();
    cut->name = subset_row_cut_name;
    cut->upper_bound = (columngenerationsolver::Value)(number_of_copies / 2);
    cut->extra = extra;
    return cut;
}

/**
 * Separate subset-row cuts (see 'SubsetRowCutExtra' above) from a relaxation
 * solution.
 *
 * Item type 'j' corresponds to row 'first_item_type_row + j' of the master
 * problem, whose upper bound is 'item_type_number_of_copies[j]'. The other
 * rows are ignored.
 *
 * Item types with copies > 1 are supported: the cuts count the copies of
 * the item types of the subset (see 'SubsetRowCutExtra'), and only the
 * subsets with an odd total number of copies can be violated.
 *
 * Three passes:
 * - Cardinality 1 and 2, only for subsets containing item types with
 *   copies > 1: every item type with an odd number of copies, and every
 *   pair of item types co-occurring in some positive-valued column of
 *   'solution'.
 * - Cardinality 3: candidate triples are restricted to those built from a
 *   pair of item types directly co-occurring in some positive-valued column
 *   of 'solution', extended by a third item type that co-occurs with either
 *   one of the pair in some (possibly different) column: a triple with no
 *   such pairwise evidence anywhere contributes nothing to any cut's
 *   violation yet, so this is a sound (if not exhaustive) pruning of the
 *   full O(n^3) triple search space.
 * - Cardinality 5, then 7: every co-occurring pair (seeded from pairs
 *   rather than triples - see this pass's own comment below for why ranking
 *   by triple weight would miss some violated larger subsets) is greedily
 *   grown, one item type at a time, up through cardinality 5 and then 7,
 *   checking for a violation at each cardinality along the way - picking at
 *   each growth step whichever candidate maximizes the resulting subset's
 *   violation.
 */
inline std::vector<std::shared_ptr<const columngenerationsolver::Cut>> separate_subset_row_cuts(
        const columngenerationsolver::Solution& solution,
        columngenerationsolver::RowIdx first_item_type_row,
        const std::vector<ItemPos>& item_type_number_of_copies)
{
    using Value = columngenerationsolver::Value;
    using Column = columngenerationsolver::Column;
    using Cut = columngenerationsolver::Cut;
    using CutIdx = columngenerationsolver::CutIdx;
    ItemTypeId number_of_item_types = item_type_number_of_copies.size();

    // A cut per separation round is plenty to make progress without
    // overwhelming the master LP; a co-packing candidate triple that is
    // still violated next round will simply be found again.
    const CutIdx maximum_number_of_cuts = 10000;
    // Safety cap on the total number of candidate triples considered, in
    // case some column happens to cover an unusually large number of item
    // types.
    const ItemPos maximum_number_of_candidate_triples = 10000;

    // Extract, for each non-negligible column, the sorted list of item
    // type ids it covers (rows past the bin type rows with coefficient >
    // 0.5 - see 'get_model' for the row layout), with their numbers of
    // copies in the column.
    //
    // With copies > 1, a single column's master variable is not bounded by
    // 1 (a pattern can legitimately be selected many times), so the left-
    // hand side coefficient of a column counts the copies of the subset's
    // item types it contains, not just the item types present, and the
    // right-hand side is half the total number of copies of the subset's
    // item types, rounded down (see 'SubsetRowCutExtra'). For item types
    // with 1 copy, both are the same as counting the item types present.
    //
    // An item type with 1 copy is also never included when, as decided by
    // a first pass over 'solution.columns()' before any 'ColumnItems' entry
    // is built, it is present in fewer than 2 non-negligible columns, and
    // none of them contains an item type with copies > 1:
    //
    // - Split a candidate triple's violation into: 'A', the mass of columns
    //   containing both of the other two item types (independent of this
    //   one), and 'B', the mass of columns containing this item type and
    //   exactly one of the other two. An item type present in only one
    //   column can contribute at most that column's value to 'B', so it can
    //   never beat a third item type reachable via a richer pair as the
    //   "extra" beyond 'A' - and using it as a seed pair member instead is
    //   only ever needed when its one column has exactly two items (the
    //   only way to reach that specific pair), a low-value case not worth
    //   special-casing.
    //
    // - This also excludes an item type whose every non-negligible
    //   appearance has value ~= 1 (an "integral" column: with the item's own
    //   copies == 1, this saturates that item's entire row capacity, leaving
    //   no room for any other column to also cover it, so it is present in
    //   that column only). With only item types with 1 copy, this applies
    //   to every cardinality k this function generates cuts for (3, 5 and
    //   7): a set of such integral columns is necessarily pairwise
    //   item-disjoint (two sharing an item would both need that item's full
    //   capacity at once), so their contributions floor(count_1/2),
    //   floor(count_2/2), ... sum to at most floor(k/2) (by floor(a/2)+
    //   floor(b/2) <= floor((a+b)/2), summed count_i <= k) - exactly the
    //   cut's own right-hand side. Reaching a violation (> floor(k/2))
    //   therefore always requires at least one genuinely fractional
    //   contribution, so an item type with no fractional appearance can
    //   never be part of a violated cut. With item types with copies > 1,
    //   an integral column containing one of them can still contribute to a
    //   violated cut, so the item types with 1 copy of such a column are
    //   kept.
    struct ColumnItems
    {
        Value value;
        std::vector<ItemTypeId> item_type_ids;
        std::vector<ItemPos> item_type_copies;
    };
    auto has_item_type_with_several_copies = [first_item_type_row, number_of_item_types, &item_type_number_of_copies](const Column& column) -> bool
    {
        for (const columngenerationsolver::LinearTerm& element: column.elements) {
            if (element.row < first_item_type_row
                    || element.row >= first_item_type_row + number_of_item_types) {
                continue;
            }
            if (element.coefficient <= 0.5)
                continue;
            ItemTypeId item_type_id = element.row - first_item_type_row;
            if (item_type_number_of_copies[item_type_id] != 1)
                return true;
        }
        return false;
    };
    std::vector<ItemPos> item_type_number_of_columns(number_of_item_types, 0);
    std::vector<bool> item_type_with_several_copies_in_column(number_of_item_types, false);
    for (const auto& p: solution.columns()) {
        if (p.second < 1e-6)
            continue;
        bool column_has_item_type_with_several_copies = has_item_type_with_several_copies(*p.first);
        for (const columngenerationsolver::LinearTerm& element: p.first->elements) {
            if (element.row < first_item_type_row
                    || element.row >= first_item_type_row + number_of_item_types) {
                continue;
            }
            if (element.coefficient <= 0.5)
                continue;
            ItemTypeId item_type_id = element.row - first_item_type_row;
            if (column_has_item_type_with_several_copies)
                item_type_with_several_copies_in_column[item_type_id] = true;
            // Integral columns are not counted: an item type with 1 copy
            // in an integral column appears in no other column (see
            // above), and the count is not used for the item types with
            // copies > 1.
            if (p.second < 1.0 - 1e-6)
                item_type_number_of_columns[item_type_id]++;
        }
    }
    std::vector<ColumnItems> column_items;
    for (const auto& p: solution.columns()) {
        if (p.second < 1e-6)
            continue;
        // An integral column with only item types with 1 copy contributes
        // to no violated cut (see above).
        if (p.second >= 1.0 - 1e-6 && !has_item_type_with_several_copies(*p.first))
            continue;
        ColumnItems entry;
        entry.value = p.second;
        std::vector<std::pair<ItemTypeId, ItemPos>> item_type_copies;
        for (const columngenerationsolver::LinearTerm& element: p.first->elements) {
            if (element.row < first_item_type_row
                    || element.row >= first_item_type_row + number_of_item_types) {
                continue;
            }
            if (element.coefficient <= 0.5)
                continue;
            ItemTypeId item_type_id = element.row - first_item_type_row;
            if (item_type_number_of_copies[item_type_id] == 1
                    && item_type_number_of_columns[item_type_id] < 2
                    && !item_type_with_several_copies_in_column[item_type_id]) {
                continue;
            }
            item_type_copies.push_back({item_type_id, (ItemPos)std::round(element.coefficient)});
        }
        if (item_type_copies.empty())
            continue;
        std::sort(item_type_copies.begin(), item_type_copies.end());
        for (const auto& item_type_copy: item_type_copies) {
            entry.item_type_ids.push_back(item_type_copy.first);
            entry.item_type_copies.push_back(item_type_copy.second);
        }
        column_items.push_back(std::move(entry));
    }

    // Build, in a single pass:
    // - a co-occurrence graph (item_type_id -> set of item type ids that
    //   appear together with it in at least one non-negligible column),
    //   used below to generate candidate triples;
    // - for each pair of item types that co-occurs in some column,
    //   'pair_weight' (the total value of columns containing both) and
    //   'pair_columns' (the sorted list of indices - into 'column_items' -
    //   of those columns), used further down to compute each candidate
    //   triple's violation without rescanning every column;
    // - for each item type, 'item_columns' (the sorted list of indices -
    //   into 'column_items' - of every column that contains it), used
    //   below to compute the violations of the larger (cardinality 5 or 7)
    //   candidates incrementally, from just the columns of the item types
    //   added to them, and of the candidates containing item types with
    //   copies > 1; and 'item_column_copies' (the number of copies of the
    //   item type in each of these columns).
    std::vector<std::vector<ItemTypeId>> neighbors(number_of_item_types);
    std::vector<std::vector<ItemPos>> item_columns(number_of_item_types);
    std::vector<std::vector<ItemPos>> item_column_copies(number_of_item_types);
    using ItemTypeIdPair = std::pair<ItemTypeId, ItemTypeId>;
    struct ItemTypeIdPairHasher
    {
        std::size_t operator()(const ItemTypeIdPair& pair) const
        {
            std::size_t hash = 0;
            optimizationtools::hash_combine(hash, std::hash<ItemTypeId>{}(pair.first));
            optimizationtools::hash_combine(hash, std::hash<ItemTypeId>{}(pair.second));
            return hash;
        }
    };
    std::unordered_map<ItemTypeIdPair, Value, ItemTypeIdPairHasher> pair_weight;
    std::unordered_map<ItemTypeIdPair, std::vector<ItemPos>, ItemTypeIdPairHasher> pair_columns;
    for (ItemPos column_pos = 0; column_pos < (ItemPos)column_items.size(); ++column_pos) {
        const ColumnItems& entry = column_items[column_pos];
        // 'column_pos' increases monotonically across this loop and
        // 'entry.item_type_ids' is sorted, so each 'item_columns' list ends
        // up sorted by construction - no separate sort needed afterwards
        // (unlike 'neighbors' below, which collects across different
        // columns in a different order).
        for (ItemPos pos = 0; pos < (ItemPos)entry.item_type_ids.size(); ++pos) {
            ItemTypeId item_type_id = entry.item_type_ids[pos];
            item_columns[item_type_id].push_back(column_pos);
            item_column_copies[item_type_id].push_back(entry.item_type_copies[pos]);
        }
        for (ItemPos pos_1 = 0; pos_1 < (ItemPos)entry.item_type_ids.size(); ++pos_1) {
            for (ItemPos pos_2 = pos_1 + 1; pos_2 < (ItemPos)entry.item_type_ids.size(); ++pos_2) {
                ItemTypeId item_type_id_1 = entry.item_type_ids[pos_1];
                ItemTypeId item_type_id_2 = entry.item_type_ids[pos_2];
                neighbors[item_type_id_1].push_back(item_type_id_2);
                neighbors[item_type_id_2].push_back(item_type_id_1);
                // 'item_type_ids' is sorted, so item_type_id_1 < item_type_id_2.
                ItemTypeIdPair pair(item_type_id_1, item_type_id_2);
                pair_weight[pair] += entry.value;
                pair_columns[pair].push_back(column_pos);
            }
        }
    }
    for (std::vector<ItemTypeId>& item_neighbors: neighbors) {
        std::sort(item_neighbors.begin(), item_neighbors.end());
        item_neighbors.erase(
                std::unique(item_neighbors.begin(), item_neighbors.end()),
                item_neighbors.end());
    }

    // Generate candidate triples: for every pair (item_type_id_1,
    // item_type_id_2) directly co-occurring in some column, extend it with
    // every third item type that co-occurs with either one in *some*
    // (possibly different) column. A triple's violation only needs a
    // column to cover 2 of its 3 item types, not all 3, so this also
    // catches triples whose pairwise evidence is split across different
    // columns (e.g. item_type_id_1/item_type_id_2 co-packed in one column,
    // item_type_id_1/item_type_id_3 in another) - which enumerating only
    // full triples already present within a single column would miss.
    std::set<std::array<ItemTypeId, 3>> candidate_triples;
    bool candidates_capped = false;
    auto add_candidate = [&](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2, ItemTypeId item_type_id_3)
    {
        if (item_type_id_3 == item_type_id_1 || item_type_id_3 == item_type_id_2)
            return;
        std::array<ItemTypeId, 3> triple = {item_type_id_1, item_type_id_2, item_type_id_3};
        std::sort(triple.begin(), triple.end());
        candidate_triples.insert(triple);
        if ((ItemPos)candidate_triples.size() >= maximum_number_of_candidate_triples)
            candidates_capped = true;
    };
    for (const ColumnItems& entry: column_items) {
        if (candidates_capped)
            break;
        for (ItemPos pos_1 = 0;
                pos_1 < (ItemPos)entry.item_type_ids.size() && !candidates_capped;
                ++pos_1) {
            for (ItemPos pos_2 = pos_1 + 1;
                    pos_2 < (ItemPos)entry.item_type_ids.size() && !candidates_capped;
                    ++pos_2) {
                ItemTypeId item_type_id_1 = entry.item_type_ids[pos_1];
                ItemTypeId item_type_id_2 = entry.item_type_ids[pos_2];
                for (ItemTypeId item_type_id_3: neighbors[item_type_id_1]) {
                    add_candidate(item_type_id_1, item_type_id_2, item_type_id_3);
                    if (candidates_capped)
                        break;
                }
                for (ItemTypeId item_type_id_3: neighbors[item_type_id_2]) {
                    if (candidates_capped)
                        break;
                    add_candidate(item_type_id_1, item_type_id_2, item_type_id_3);
                }
            }
        }
    }

    // Compute the violation of each candidate triple {a, b, c} (a < b < c)
    // as pair_weight(a,b) + pair_weight(a,c) + pair_weight(b,c) - 2 *
    // triple_weight(a,b,c), where triple_weight is the total value of
    // columns containing all 3 (obtained via a 3-way merge of the -
    // already sorted - 'pair_columns' index lists, rather than rescanning
    // every column). This is exactly the inclusion-exclusion count of
    // "columns containing >= 2 of the 3": a column with exactly 2 present
    // is counted once (by the one relevant pair_weight term), a column
    // with all 3 present is counted 3 times by the pair terms and then
    // corrected back down to 1 by the subtraction. The triple's cut (sum
    // <= 1) is violated iff that exceeds 1. This only holds for item types
    // with 1 copy: the violation of a triple containing an item type with
    // copies > 1 is computed from the columns of its item types instead
    // (see 'subset_violation' below).
    //
    // No need to skip triples already covered by an active cut: 'solution'
    // is the master LP's current (feasible) relaxation, which already
    // enforces every active cut's row to within its feasibility tolerance,
    // and this violation is exactly that row's value minus its upper bound
    // (same 'coefficient' definition, same columns) - so an already-active
    // triple's violation comes out <= 0 here on its own. Re-adding it would
    // only ever produce a redundant row, and 'columngenerationsolver'
    // already relies on 'PricingSolver::equal' (not on 'separate_cuts'
    // never repeating itself) to recognize a cut it previously removed for
    // being inactive.
    auto pair_weight_of = [&pair_weight](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2) -> Value
    {
        auto it = pair_weight.find({item_type_id_1, item_type_id_2});
        return (it == pair_weight.end())? 0.0: it->second;
    };
    static const std::vector<ItemPos> empty_columns;
    auto pair_columns_of = [&pair_columns](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2) -> const std::vector<ItemPos>&
    {
        auto it = pair_columns.find({item_type_id_1, item_type_id_2});
        return (it == pair_columns.end())? empty_columns: it->second;
    };

    // Total number of copies of the item types of a subset, i.e. twice the
    // right-hand side of its cut, plus 1 if it is odd.
    auto number_of_copies_of = [&item_type_number_of_copies](const std::vector<ItemTypeId>& item_type_ids) -> ItemPos
    {
        ItemPos number_of_copies = 0;
        for (ItemTypeId item_type_id: item_type_ids)
            number_of_copies += item_type_number_of_copies[item_type_id];
        return number_of_copies;
    };

    // Violation of the cut of any subset, computed by merging the columns
    // of its item types: 'column_counts' is the number of copies of the
    // item types of the subset in each column of 'touched_columns', and the
    // left-hand side of the cut is the sum over the columns of
    // floor(count / 2) * value. Both are also used by the cardinality-5/7
    // passes below.
    std::vector<ItemPos> column_counts(column_items.size(), 0);
    std::vector<ItemPos> touched_columns;
    auto subset_violation = [&](const std::vector<ItemTypeId>& item_type_ids) -> Value
    {
        touched_columns.clear();
        for (ItemTypeId item_type_id: item_type_ids) {
            for (ItemPos pos = 0; pos < (ItemPos)item_columns[item_type_id].size(); ++pos) {
                ItemPos column_pos = item_columns[item_type_id][pos];
                if (column_counts[column_pos] == 0)
                    touched_columns.push_back(column_pos);
                column_counts[column_pos] += item_column_copies[item_type_id][pos];
            }
        }
        // Sum in increasing order of column, so that equal subsets get
        // bitwise equal violations.
        std::sort(touched_columns.begin(), touched_columns.end());
        Value lhs = 0.0;
        for (ItemPos column_pos: touched_columns) {
            lhs += (Value)(column_counts[column_pos] / 2) * column_items[column_pos].value;
            column_counts[column_pos] = 0;
        }
        return lhs - (Value)(number_of_copies_of(item_type_ids) / 2);
    };

    struct ViolatedSubset
    {
        std::vector<ItemTypeId> item_type_ids;
        Value violation;
    };
    std::vector<ViolatedSubset> violated_subsets;

    // Cardinality 1 and 2, only useful with item types with copies > 1 (with
    // only item types with 1 copy, the total number of copies is 1 or 2,
    // and the cut is never violated - see 'SubsetRowCutExtra'): every item
    // type with an odd number of copies > 1, and every co-occurring pair
    // with an odd total number of copies.
    for (ItemTypeId item_type_id = 0;
            item_type_id < number_of_item_types;
            ++item_type_id) {
        ItemPos copies = item_type_number_of_copies[item_type_id];
        if (copies == 1 || copies % 2 == 0 || item_columns[item_type_id].empty())
            continue;
        std::vector<ItemTypeId> item_type_ids = {item_type_id};
        Value violation = subset_violation(item_type_ids);
        if (violation > 1e-6)
            violated_subsets.push_back({item_type_ids, violation});
    }
    // Sorted, so that the order of the cuts doesn't depend on the one of
    // 'pair_weight'.
    std::vector<ItemTypeIdPair> pairs;
    for (const auto& p: pair_weight)
        pairs.push_back(p.first);
    std::sort(pairs.begin(), pairs.end());
    for (const ItemTypeIdPair& pair: pairs) {
        std::vector<ItemTypeId> item_type_ids = {pair.first, pair.second};
        if (number_of_copies_of(item_type_ids) % 2 == 0)
            continue;
        Value violation = subset_violation(item_type_ids);
        if (violation > 1e-6)
            violated_subsets.push_back({item_type_ids, violation});
    }

    for (const std::array<ItemTypeId, 3>& triple: candidate_triples) {
        ItemTypeId item_type_id_a = triple[0];
        ItemTypeId item_type_id_b = triple[1];
        ItemTypeId item_type_id_c = triple[2];

        if (item_type_number_of_copies[item_type_id_a] != 1
                || item_type_number_of_copies[item_type_id_b] != 1
                || item_type_number_of_copies[item_type_id_c] != 1) {
            std::vector<ItemTypeId> item_type_ids = {item_type_id_a, item_type_id_b, item_type_id_c};
            if (number_of_copies_of(item_type_ids) % 2 == 0)
                continue;
            Value violation = subset_violation(item_type_ids);
            if (violation > 1e-6)
                violated_subsets.push_back({item_type_ids, violation});
            continue;
        }

        // 3-way merge intersection of the pair column-index lists to
        // compute triple_weight (the columns containing all 3).
        const std::vector<ItemPos>& columns_ab = pair_columns_of(item_type_id_a, item_type_id_b);
        const std::vector<ItemPos>& columns_ac = pair_columns_of(item_type_id_a, item_type_id_c);
        const std::vector<ItemPos>& columns_bc = pair_columns_of(item_type_id_b, item_type_id_c);
        Value triple_weight = 0.0;
        ItemPos pos_ab = 0;
        ItemPos pos_ac = 0;
        ItemPos pos_bc = 0;
        while (pos_ab < (ItemPos)columns_ab.size()
                && pos_ac < (ItemPos)columns_ac.size()
                && pos_bc < (ItemPos)columns_bc.size()) {
            ItemPos column_ab = columns_ab[pos_ab];
            ItemPos column_ac = columns_ac[pos_ac];
            ItemPos column_bc = columns_bc[pos_bc];
            if (column_ab == column_ac && column_ac == column_bc) {
                triple_weight += column_items[column_ab].value;
                ++pos_ab;
                ++pos_ac;
                ++pos_bc;
            } else {
                ItemPos column_max = (std::max)({column_ab, column_ac, column_bc});
                if (column_ab < column_max)
                    ++pos_ab;
                if (column_ac < column_max)
                    ++pos_ac;
                if (column_bc < column_max)
                    ++pos_bc;
            }
        }

        Value violation
            = pair_weight_of(item_type_id_a, item_type_id_b)
            + pair_weight_of(item_type_id_a, item_type_id_c)
            + pair_weight_of(item_type_id_b, item_type_id_c)
            - 2.0 * triple_weight
            - 1.0;
        if (violation > 1e-6) {
            violated_subsets.push_back({
                    {item_type_id_a, item_type_id_b, item_type_id_c},
                    violation});
        }
    }

    // Cardinality-5/7 passes (see 'generalized_subset_row_cardinalities'
    // and the class-level doc comment on this function): grow every
    // co-occurring pair, one item type at a time, into a subset of the
    // target cardinality, always adding whichever co-occurrence neighbor
    // of the current subset maximizes its resulting violation. Evaluated
    // incrementally (see 'column_counts' below) rather than with the
    // pairwise inclusion-exclusion trick above: that trick is specific to
    // counting "exactly 2 vs exactly 3" of a *triple*, it does not
    // generalize to distinguishing the coefficient 0/1/2/3 bands of a
    // larger subset.
    //
    // Seeded from pairs, not from the strongest candidate triples: ranking
    // triples by their own combined pairwise weight is biased toward
    // "triangles" (all 3 pairs co-occurring), but a violated larger subset
    // need not contain any triangle at all - e.g. a cycle of item types
    // where only consecutive pairs co-occur has every one of its own
    // triples scoring worse than an unrelated triangle elsewhere, even
    // though the full subset is the one that is actually violated. Seeding
    // from every co-occurring pair instead (there are typically far fewer
    // distinct pairs than triples, so this stays cheap) avoids that bias:
    // every edge of such a cycle is its own seed.
    const std::array<ItemPos, 2> generalized_subset_row_cardinalities = {5, 7};
    const ItemPos maximum_number_of_extension_seeds = 200;
    // The violation of an extension of a subset of the beam is computed by
    // merging the columns of the subset, with their numbers of copies of the
    // item types of the subset ('touched_columns' and 'column_counts'), with
    // the columns of the added item type ('item_columns' and
    // 'item_column_copies'): the left-hand side of the cut
    // is the sum over the columns of floor(count / 2) * value. This doesn't
    // build the extended subset, and only the extensions kept in the beam
    // are built.
    struct Extension
    {
        ItemPos beam_pos;
        ItemTypeId item_type_id;
        Value violation;
    };
    std::vector<bool> is_candidate(number_of_item_types, false);
    std::vector<ItemTypeId> candidate_item_type_ids;
    struct PairScore
    {
        ItemTypeId item_type_id_1;
        ItemTypeId item_type_id_2;
        Value weight;
    };
    std::vector<PairScore> pair_scores;
    pair_scores.reserve(pair_weight.size());
    for (const auto& p: pair_weight)
        pair_scores.push_back({p.first.first, p.first.second, p.second});
    std::sort(
            pair_scores.begin(),
            pair_scores.end(),
            [](const PairScore& pair_score_1, const PairScore& pair_score_2)
            {
                return pair_score_1.weight > pair_score_2.weight;
            });
    if ((ItemPos)pair_scores.size() > maximum_number_of_extension_seeds)
        pair_scores.resize(maximum_number_of_extension_seeds);
    // Beam width for the growth itself: pure greedy (width 1) reliably gets
    // trapped on a tie among several "clique-like" candidates (e.g. three
    // item types that all pairwise co-occur with the seed, none of them
    // pairwise with each other) that score equally well one step ahead but
    // lead nowhere, while the extension actually needed to reach a violated
    // quintuple scores no better at that same first step - a real example
    // from the fractional point this cardinality-5 extension targets. A
    // small beam recovers this: even if the needed extension is one of
    // several tied candidates, it survives into the next step instead of
    // being discarded for not going first in the tie.
    const ItemPos extension_beam_width = 10;
    for (const PairScore& seed: pair_scores) {
        std::vector<std::vector<ItemTypeId>> beam = {{seed.item_type_id_1, seed.item_type_id_2}};
        std::vector<Value> beam_violations;
        // Grow the same beam through every target cardinality in increasing
        // order (5, then 7), checking for violations at each checkpoint
        // along the way: the first 3 growth steps (2 -> 5) are shared work
        // for both, no need to restart from the pair for cardinality 7.
        for (ItemPos target_cardinality: generalized_subset_row_cardinalities) {
            while ((ItemPos)beam.front().size() < target_cardinality) {
                std::vector<Extension> extensions;
                for (ItemPos beam_pos = 0; beam_pos < (ItemPos)beam.size(); ++beam_pos) {
                    const std::vector<ItemTypeId>& partial = beam[beam_pos];

                    // Co-occurrence neighbors of the subset, in increasing
                    // order of item type id.
                    candidate_item_type_ids.clear();
                    for (ItemTypeId item_type_id: partial)
                        is_candidate[item_type_id] = true;
                    for (ItemTypeId item_type_id: partial) {
                        for (ItemTypeId neighbor: neighbors[item_type_id]) {
                            if (is_candidate[neighbor])
                                continue;
                            is_candidate[neighbor] = true;
                            candidate_item_type_ids.push_back(neighbor);
                        }
                    }
                    for (ItemTypeId item_type_id: partial)
                        is_candidate[item_type_id] = false;
                    for (ItemTypeId item_type_id: candidate_item_type_ids)
                        is_candidate[item_type_id] = false;
                    std::sort(candidate_item_type_ids.begin(), candidate_item_type_ids.end());

                    // An extension is already given by a previous subset of
                    // the beam iff this previous subset only differs from
                    // this one by the added item type, and if the item type
                    // of this subset that it doesn't contain is one of its
                    // own co-occurrence neighbors.
                    std::vector<ItemTypeId> duplicate_item_type_ids;
                    for (ItemPos previous_beam_pos = 0;
                            previous_beam_pos < beam_pos;
                            ++previous_beam_pos) {
                        const std::vector<ItemTypeId>& previous_partial = beam[previous_beam_pos];
                        std::vector<ItemTypeId> only_in_previous;
                        std::vector<ItemTypeId> only_in_partial;
                        std::set_difference(
                                previous_partial.begin(), previous_partial.end(),
                                partial.begin(), partial.end(),
                                std::back_inserter(only_in_previous));
                        std::set_difference(
                                partial.begin(), partial.end(),
                                previous_partial.begin(), previous_partial.end(),
                                std::back_inserter(only_in_partial));
                        if (only_in_previous.size() != 1 || only_in_partial.size() != 1)
                            continue;
                        bool is_previous_neighbor = false;
                        for (ItemTypeId item_type_id: previous_partial) {
                            if (std::binary_search(
                                        neighbors[item_type_id].begin(),
                                        neighbors[item_type_id].end(),
                                        only_in_partial.front())) {
                                is_previous_neighbor = true;
                                break;
                            }
                        }
                        if (is_previous_neighbor)
                            duplicate_item_type_ids.push_back(only_in_previous.front());
                    }

                    touched_columns.clear();
                    for (ItemTypeId item_type_id: partial) {
                        for (ItemPos pos = 0; pos < (ItemPos)item_columns[item_type_id].size(); ++pos) {
                            ItemPos column_pos = item_columns[item_type_id][pos];
                            if (column_counts[column_pos] == 0)
                                touched_columns.push_back(column_pos);
                            column_counts[column_pos] += item_column_copies[item_type_id][pos];
                        }
                    }
                    std::sort(touched_columns.begin(), touched_columns.end());
                    ItemPos partial_number_of_copies = number_of_copies_of(partial);
                    for (ItemTypeId candidate: candidate_item_type_ids) {
                        if (std::find(
                                    duplicate_item_type_ids.begin(),
                                    duplicate_item_type_ids.end(),
                                    candidate)
                                != duplicate_item_type_ids.end()) {
                            continue;
                        }
                        // Sum in increasing order of column, so that equal
                        // subsets get bitwise equal violations.
                        const std::vector<ItemPos>& candidate_columns = item_columns[candidate];
                        const std::vector<ItemPos>& candidate_column_copies = item_column_copies[candidate];
                        Value maximum_lhs = (Value)((partial_number_of_copies
                                    + item_type_number_of_copies[candidate]) / 2);
                        Value lhs = 0.0;
                        ItemPos touched_pos = 0;
                        ItemPos candidate_pos = 0;
                        while (touched_pos < (ItemPos)touched_columns.size()
                                || candidate_pos < (ItemPos)candidate_columns.size()) {
                            ItemPos column_pos = -1;
                            ItemPos count = 0;
                            if (candidate_pos == (ItemPos)candidate_columns.size()
                                    || (touched_pos < (ItemPos)touched_columns.size()
                                        && touched_columns[touched_pos] < candidate_columns[candidate_pos])) {
                                column_pos = touched_columns[touched_pos];
                                count = column_counts[column_pos];
                                ++touched_pos;
                            } else if (touched_pos == (ItemPos)touched_columns.size()
                                    || candidate_columns[candidate_pos] < touched_columns[touched_pos]) {
                                column_pos = candidate_columns[candidate_pos];
                                count = candidate_column_copies[candidate_pos];
                                ++candidate_pos;
                            } else {
                                column_pos = touched_columns[touched_pos];
                                count = column_counts[column_pos] + candidate_column_copies[candidate_pos];
                                ++touched_pos;
                                ++candidate_pos;
                            }
                            if (count >= 2)
                                lhs += (Value)(count / 2) * column_items[column_pos].value;
                        }
                        extensions.push_back({beam_pos, candidate, lhs - maximum_lhs});
                    }
                    for (ItemPos column_pos: touched_columns)
                        column_counts[column_pos] = 0;
                }
                // No co-occurrence neighbor left to grow into from any
                // subset in the beam: stop here, this seed will be
                // discarded below (and skipped for any larger target
                // cardinality still to come) for not reaching this one.
                if (extensions.empty())
                    break;
                std::sort(
                        extensions.begin(),
                        extensions.end(),
                        [](const Extension& extension_1, const Extension& extension_2)
                        {
                            return extension_1.violation > extension_2.violation;
                        });
                if ((ItemPos)extensions.size() > extension_beam_width)
                    extensions.resize(extension_beam_width);
                std::vector<std::vector<ItemTypeId>> next_beam;
                beam_violations.clear();
                for (const Extension& extension: extensions) {
                    std::vector<ItemTypeId> item_type_ids = beam[extension.beam_pos];
                    item_type_ids.push_back(extension.item_type_id);
                    std::sort(item_type_ids.begin(), item_type_ids.end());
                    next_beam.push_back(std::move(item_type_ids));
                    beam_violations.push_back(extension.violation);
                }
                beam = std::move(next_beam);
            }
            if ((ItemPos)beam.front().size() != target_cardinality)
                break;
            for (ItemPos beam_pos = 0; beam_pos < (ItemPos)beam.size(); ++beam_pos) {
                if (beam_violations[beam_pos] > 1e-6)
                    violated_subsets.push_back({beam[beam_pos], beam_violations[beam_pos]});
            }
        }
    }

    std::sort(
            violated_subsets.begin(),
            violated_subsets.end(),
            [](const ViolatedSubset& violated_subset_1, const ViolatedSubset& violated_subset_2)
            {
                return violated_subset_1.violation > violated_subset_2.violation;
            });

    std::vector<std::shared_ptr<const Cut>> new_cuts;
    for (const ViolatedSubset& violated_subset: violated_subsets) {
        if ((CutIdx)new_cuts.size() >= maximum_number_of_cuts)
            break;
        new_cuts.push_back(build_subset_row_cut(
                    violated_subset.item_type_ids,
                    number_of_copies_of(violated_subset.item_type_ids)));
    }
    return new_cuts;
}

/**
 * Coefficient of a subset-row cut on a column whose 'extra' field is the
 * packed solution of type 'Solution' (see 'build_subset_row_cut' above).
 */
template <typename Solution>
columngenerationsolver::Value subset_row_cut_coefficient(
        const columngenerationsolver::Cut& cut,
        const columngenerationsolver::Column& column)
{
    // Called very often: cast the raw pointers to avoid the reference count
    // updates of 'std::static_pointer_cast'.
    const SubsetRowCutExtra& extra = *static_cast<const SubsetRowCutExtra*>(cut.extra.get());
    const Solution& extra_solution = *static_cast<const Solution*>(column.extra.get());
    ItemPos number_of_copies = 0;
    for (ItemTypeId item_type_id: extra.item_type_ids)
        number_of_copies += extra_solution.item_copies(item_type_id);
    ItemPos coefficient = number_of_copies / 2;
    return (columngenerationsolver::Value)coefficient;
}

}
