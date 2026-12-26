#include "rectangleguillotine/tree_search_hypergraph_infinite_copies.hpp"

#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/post_process.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"
#include "rectangleguillotine/normal_positions.hpp"

#include <algorithm>
#include <limits>
#include <tuple>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Dynamic programming ////////////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

/*
 * The table of the dynamic program: the maximum profit of a guillotine
 * packing of items with infinite copies into each sub-rectangle of the trimmed
 * area of the bin whose dimensions are raster points.
 */
struct DynamicProgram
{
    NormalPositions x;
    NormalPositions y;

    /** values[ix + x.positions.size() * iy]. */
    std::vector<Profit> values;

    Profit& at(Counter ix, Counter iy)
    {
        return values[ix + x.positions.size() * iy];
    }

    /**
     * The value of a sub-rectangle: the value of the largest sub-rectangle
     * whose dimensions are raster points it contains. Only valid for the
     * sub-rectangles of the patterns, whose dimensions are a raster point
     * plus some waste (see 'compute_raster_points').
     */
    Profit value(Length width, Length height) const
    {
        return values[x.floor[width] + x.positions.size() * y.floor[height]];
    }
};

/*
 * The positions along x and along y of the dynamic program with the item
 * types of 'item_types_used': the raster points with an unlimited number of
 * stages, the normal positions otherwise.
 *
 * With a limited number of stages, a sub-plate can't always be extended until
 * the content of its neighbor: at the last stage, the items fill their
 * sub-plate exactly across the cuts (except with the 'NonExact' cut type), so
 * the dimensions of the sub-plates are the normal positions.
 */
std::pair<NormalPositions, NormalPositions> compute_positions(
        const Instance& instance,
        const std::vector<bool>& item_types_used)
{
    const BinType& bin_type = instance.bin_type(0);
    Length eff_width  = bin_type.rect.w - bin_type.left_trim - bin_type.right_trim;
    Length eff_height = bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim;
    Length cut_thickness = instance.parameters().cut_thickness;

    // The dimensions of the item types along each dimension of the bin.
    std::vector<Length> dimensions_x;
    std::vector<Length> dimensions_y;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (!item_types_used[item_type_id])
            continue;
        const ItemType& item_type = instance.item_type(item_type_id);
        dimensions_x.push_back(item_type.rect.w);
        dimensions_y.push_back(item_type.rect.h);
        if (!item_type.oriented) {
            dimensions_x.push_back(item_type.rect.h);
            dimensions_y.push_back(item_type.rect.w);
        }
    }

    NormalPositions normal_positions_x = compute_normal_positions(
            dimensions_x, eff_width, cut_thickness);
    NormalPositions normal_positions_y = compute_normal_positions(
            dimensions_y, eff_height, cut_thickness);
    if (!instance.number_of_stages_unlimited())
        return {normal_positions_x, normal_positions_y};
    return {
        compute_raster_points(normal_positions_x, eff_width, cut_thickness),
        compute_raster_points(normal_positions_y, eff_height, cut_thickness)};
}

/*
 * Recurrence (unbounded variant — item copy limits are ignored), for the
 * sub-rectangles whose dimensions w x h are raster points:
 *   dp[w][h] = max(
 *       dp[w'][h], dp[w][h'],   // w', h': the previous raster points
 *       max_{item j: wj <= w && hj <= h, or rotated} profit[j],
 *       max_{raster x, 2x+t <= w} dp[x][h] + dp[floor(w-x-t)][h],   // split along x
 *       max_{raster y, 2y+t <= h} dp[w][y] + dp[w][floor(h-y-t)]    // split along y
 *   )
 * where t is the cut thickness and floor(x) is the largest raster point not
 * larger than x. Only the item types of 'item_types_used' are considered.
 */
DynamicProgram compute_dp(
        const Instance& instance,
        const std::vector<bool>& item_types_used,
        const optimizationtools::Timer& timer,
        bool& interrupted)
{
    Length cut_thickness = instance.parameters().cut_thickness;

    DynamicProgram dp;
    std::tie(dp.x, dp.y) = compute_positions(instance, item_types_used);
    Counter nx = dp.x.positions.size();
    Counter ny = dp.y.positions.size();
    dp.values.assign(nx * ny, 0.0);

    // The breakpoints of the rows and of the columns of the table: the
    // indices 'ic' such that 'dp(ic, iy) > dp(ic - 1, iy)' (resp.
    // 'dp(ix, ic) > dp(ix, ic - 1)'). A cut only needs to be tried at a
    // breakpoint of its smaller part: if the value of the smaller part is
    // also the value of a smaller sub-rectangle, cutting at the dimension of
    // this sub-rectangle gives the same smaller part and a larger other part
    // (Russo et al., 2014).
    std::vector<std::vector<Counter>> breakpoints_x(ny);
    std::vector<std::vector<Counter>> breakpoints_y(nx);

    // The splits along y read the table by columns: a column-major copy of
    // the table, for contiguous memory accesses.
    // 'values_transposed[iy + ny * ix]' = 'dp.at(ix, iy)'.
    std::vector<Profit> values_transposed(nx * ny, 0.0);

    interrupted = false;
    for (Counter iy = 1; iy < ny; ++iy) {
        if (timer.needs_to_end()) {
            interrupted = true;
            return dp;
        }
        Length height = dp.y.positions[iy];
        for (Counter ix = 1; ix < nx; ++ix) {
            Length width = dp.x.positions[ix];
            Profit& dp_current = dp.at(ix, iy);

            // A sub-rectangle contains the smaller sub-rectangles of normal
            // dimensions, the rest being waste.
            dp_current = std::max(dp.at(ix - 1, iy), dp.at(ix, iy - 1));

            // Try placing each item type (with or without rotation). The
            // dimensions of the sub-rectangle are raster points, which may
            // not be the dimensions of the item: the rest is waste.
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {
                if (!item_types_used[item_type_id])
                    continue;
                const ItemType& item_type = instance.item_type(item_type_id);
                if (item_type.rect.w <= width && item_type.rect.h <= height)
                    dp_current = std::max(dp_current, item_type.profit);
                if (!item_type.oriented
                        && item_type.rect.h <= width
                        && item_type.rect.w <= height)
                    dp_current = std::max(dp_current, item_type.profit);
            }

            // Try the splits along x at the breakpoints of the row. The
            // smaller part first: the other part is the larger one, rounded
            // down.
            for (Counter ic: breakpoints_x[iy]) {
                Length cut = dp.x.positions[ic];
                if (2 * cut + cut_thickness > width)
                    break;
                dp_current = std::max(dp_current,
                        dp.at(ic, iy) + dp.at(dp.x.floor[width - cut - cut_thickness], iy));
            }

            // Try the splits along y at the breakpoints of the column.
            const Profit* column = &values_transposed[ny * ix];
            for (Counter ic: breakpoints_y[ix]) {
                Length cut = dp.y.positions[ic];
                if (2 * cut + cut_thickness > height)
                    break;
                dp_current = std::max(dp_current,
                        column[ic] + column[dp.y.floor[height - cut - cut_thickness]]);
            }
            values_transposed[iy + ny * ix] = dp_current;

            if (dp_current > dp.at(ix - 1, iy))
                breakpoints_x[iy].push_back(ix);
            if (dp_current > column[iy - 1])
                breakpoints_y[ix].push_back(iy);
        }
    }

    return dp;
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Solution reconstruction ////////////////////////
////////////////////////////////////////////////////////////////////////////////

/*
 * Trace back through the DP table to build the solution tree.
 *
 * 'width' and 'height' are the real dimensions of the current sub-rectangle,
 * whose value is the value of the largest sub-rectangle whose dimensions are
 * raster points it contains. Its cuts are searched at all the raster points
 * (not only the first half, as in the dynamic program): when the
 * sub-rectangle is larger, the part with the items may be the larger one.
 *
 * x_offset / y_offset are the absolute coordinates of the bottom-left corner
 * of the current sub-rectangle (already accounting for hard trims).
 * 'pass_through': the node is a pass-through node (no cut found in the other
 * direction at the previous depth).
 *
 * 'item_copies_left': the copies of each item type not packed yet. The
 * dynamic program ignores the copies: once an item type has no copies left,
 * its next items are replaced by waste, and 'repaired' is set to 'true'.
 */
void reconstruct_rec(
        SolutionBuilder& builder,
        const Instance& instance,
        const std::vector<bool>& item_types_used,
        const DynamicProgram& dp,
        std::vector<ItemPos>& item_copies_left,
        bool& repaired,
        Length cut_thickness,
        CutOrientation first_cut_orientation,
        Length width,
        Length height,
        Depth depth,
        Length x_offset,
        Length y_offset,
        bool pass_through = false)
{
    Profit dp_current = dp.value(width, height);
    if (dp_current == 0.0)
        return;

    // Determine expected cut direction at this depth.
    bool cut_is_vertical = (first_cut_orientation == CutOrientation::Vertical)
        == (depth % 2 == 1);

    // Try item placement, in the bottom left corner of the sub-rectangle, the
    // rest being waste.
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (!item_types_used[item_type_id])
            continue;
        const ItemType& item_type = instance.item_type(item_type_id);
        if (item_type.profit != dp_current)
            continue;
        Length item_width = -1;
        Length item_height = -1;
        if (item_type.rect.w <= width && item_type.rect.h <= height) {
            item_width = item_type.rect.w;
            item_height = item_type.rect.h;
        } else if (!item_type.oriented
                && item_type.rect.h <= width
                && item_type.rect.w <= height) {
            item_width = item_type.rect.h;
            item_height = item_type.rect.w;
        } else {
            continue;
        }
        if (item_copies_left[item_type_id] == 0) {
            repaired = true;
            return;
        }
        item_copies_left[item_type_id]--;
        if (item_width == width && item_height == height) {
            builder.set_last_node_item(item_type_id);
            return;
        }
        // A node with the dimension of the item along the cut direction of
        // this depth, then a node with its other dimension.
        if (cut_is_vertical) {
            builder.add_node(depth, x_offset + item_width);
            if (item_height < height)
                builder.add_node(depth + 1, y_offset + item_height);
        } else {
            builder.add_node(depth, y_offset + item_height);
            if (item_width < width)
                builder.add_node(depth + 1, x_offset + item_width);
        }
        builder.set_last_node_item(item_type_id);
        return;
    }

    if (cut_is_vertical) {
        for (Length cut: dp.x.positions) {
            if (cut == 0)
                continue;
            if (cut >= width)
                break;
            if (cut + cut_thickness >= width) {
                // The rest of the sub-rectangle is too small for a cut: it
                // is waste.
                if (dp.value(cut, height) == dp_current) {
                    builder.add_node(depth, x_offset + cut);
                    reconstruct_rec(builder, instance, item_types_used, dp,
                            item_copies_left, repaired,
                            cut_thickness, first_cut_orientation,
                            cut, height, depth + 1, x_offset, y_offset);
                    return;
                }
                break;
            }
            Profit left  = dp.value(cut, height);
            Profit right = dp.value(width - cut - cut_thickness, height);
            if (left + right == dp_current) {
                builder.add_node(depth, x_offset + cut);
                reconstruct_rec(builder, instance, item_types_used, dp,
                        item_copies_left, repaired,
                        cut_thickness, first_cut_orientation,
                        cut, height, depth + 1, x_offset, y_offset);
                builder.add_node(depth, x_offset + width);
                reconstruct_rec(builder, instance, item_types_used, dp,
                        item_copies_left, repaired,
                        cut_thickness, first_cut_orientation,
                        width - cut - cut_thickness, height,
                        depth + 1, x_offset + cut + cut_thickness, y_offset);
                return;
            }
        }
        if (pass_through)
            return;
        // No x-split at this depth — insert pass-through node and try y-split.
        builder.add_node(depth, x_offset + width);
        reconstruct_rec(builder, instance, item_types_used, dp,
                item_copies_left, repaired,
                cut_thickness, first_cut_orientation,
                width, height, depth + 1, x_offset, y_offset, true);
    } else {
        for (Length cut: dp.y.positions) {
            if (cut == 0)
                continue;
            if (cut >= height)
                break;
            if (cut + cut_thickness >= height) {
                // The rest of the sub-rectangle is too small for a cut: it
                // is waste.
                if (dp.value(width, cut) == dp_current) {
                    builder.add_node(depth, y_offset + cut);
                    reconstruct_rec(builder, instance, item_types_used, dp,
                            item_copies_left, repaired,
                            cut_thickness, first_cut_orientation,
                            width, cut, depth + 1, x_offset, y_offset);
                    return;
                }
                break;
            }
            Profit bottom = dp.value(width, cut);
            Profit top    = dp.value(width, height - cut - cut_thickness);
            if (bottom + top == dp_current) {
                builder.add_node(depth, y_offset + cut);
                reconstruct_rec(builder, instance, item_types_used, dp,
                        item_copies_left, repaired,
                        cut_thickness, first_cut_orientation,
                        width, cut, depth + 1, x_offset, y_offset);
                builder.add_node(depth, y_offset + height);
                reconstruct_rec(builder, instance, item_types_used, dp,
                        item_copies_left, repaired,
                        cut_thickness, first_cut_orientation,
                        width, height - cut - cut_thickness,
                        depth + 1, x_offset, y_offset + cut + cut_thickness);
                return;
            }
        }
        if (pass_through)
            return;
        // No y-split at this depth — insert pass-through node and try x-split.
        builder.add_node(depth, y_offset + height);
        reconstruct_rec(builder, instance, item_types_used, dp,
                item_copies_left, repaired,
                cut_thickness, first_cut_orientation,
                width, height, depth + 1, x_offset, y_offset, true);
    }
}

/*
 * The copies of each item type, before any item is packed.
 */
std::vector<ItemPos> item_copies(const Instance& instance)
{
    std::vector<ItemPos> copies(instance.number_of_item_types());
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        copies[item_type_id] = instance.item_type(item_type_id).copies;
    }
    return copies;
}

Solution reconstruct_solution(
        const Instance& instance,
        const std::vector<bool>& item_types_used,
        const DynamicProgram& dp,
        bool& repaired)
{
    const BinType& bin_type = instance.bin_type(0);
    Length eff_width  = bin_type.rect.w - bin_type.left_trim - bin_type.right_trim;
    Length eff_height = bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim;

    // Hard trims physically shift the usable area; soft trims do not.
    Length x_offset = (bin_type.left_trim_type  == TrimType::Hard)? bin_type.left_trim:  0;
    Length y_offset = (bin_type.bottom_trim_type == TrimType::Hard)? bin_type.bottom_trim: 0;

    CutOrientation first_cut_orientation
        = instance.parameters().first_stage_orientation;
    if (first_cut_orientation == CutOrientation::Any)
        first_cut_orientation = CutOrientation::Vertical;

    Length cut_thickness = instance.parameters().cut_thickness;

    SolutionBuilder builder(instance);
    builder.add_bin(0, 1, first_cut_orientation);

    std::vector<ItemPos> item_copies_left = item_copies(instance);
    if (dp.value(eff_width, eff_height) > 0.0) {
        builder.add_node(1, x_offset + eff_width);
        reconstruct_rec(builder, instance, item_types_used, dp,
                item_copies_left, repaired,
                cut_thickness, first_cut_orientation,
                eff_width, eff_height, 2, x_offset, y_offset);
    }

    return builder.build();
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////// Limited number of stages ///////////////////////////
////////////////////////////////////////////////////////////////////////////////

/*
 * An item type with a rotation.
 */
struct Placement
{
    ItemTypeId item_type_id;

    Length width;

    Length height;

    Profit profit;
};

/*
 * The item types of 'item_types_used' with their rotations.
 */
std::vector<Placement> compute_placements(
        const Instance& instance,
        const std::vector<bool>& item_types_used)
{
    std::vector<Placement> placements;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (!item_types_used[item_type_id])
            continue;
        const ItemType& item_type = instance.item_type(item_type_id);
        placements.push_back({item_type_id, item_type.rect.w, item_type.rect.h, item_type.profit});
        if (!item_type.oriented && item_type.rect.w != item_type.rect.h)
            placements.push_back({item_type_id, item_type.rect.h, item_type.rect.w, item_type.profit});
    }
    return placements;
}

/*
 * The cut direction of a stage: vertical iff the first-stage cuts are
 * vertical ('orientation' 0) and the stage is odd, or they are horizontal
 * ('orientation' 1) and the stage is even.
 */
bool stage_is_vertical(
        int orientation,
        Counter stage)
{
    return (orientation == 0) == (stage % 2 == 1);
}

/*
 * The tables of the dynamic program with a limited number of stages.
 *
 * A sub-plate of stage 's' is produced by a cut of stage 's - 1' (the bin is
 * the sub-plate of stage 1), and is cut by the parallel cuts of stage 's'
 * into pieces spanning its whole width (cuts along y) or height (cuts along
 * x). With 'L' its length along the cuts and 'C' the other one, its maximum
 * profit is an unbounded knapsack of its pieces along its length:
 *   K_s(L, C) = max(
 *       K_s(L', C),                       // L': the previous normal position
 *       P_s(L, C),                        // a single piece
 *       max_{x, 2x+t <= L} K_s(x, C) + K_s(floor(L-x-t), C))
 * where a piece is a sub-plate of the next stage before the last stage:
 *   P_s(L, C) = K_{s+1}(C, L)
 * and an item at the last stage: an item of length 'L' and of width 'C'
 * ('Exact'), or at most 'C' ('NonExact', the extra cut separating it from the
 * waste). With the 'Homogenous' cut type, the pieces of a sub-plate of the
 * last stage are the copies of a single item type of width 'C'.
 *
 * 'values[orientation][stage - 1][ix + x.positions.size() * iy]', with the
 * first-stage cuts vertical ('orientation' 0) or horizontal (1); empty for an
 * orientation which isn't allowed.
 */
struct StagedDynamicProgram
{
    NormalPositions x;

    NormalPositions y;

    std::vector<Placement> placements;

    std::vector<std::vector<std::vector<Profit>>> values;

    Profit value(
            int orientation,
            Counter stage,
            Length width,
            Length height) const
    {
        return values[orientation][stage - 1][
            x.floor[width] + x.positions.size() * y.floor[height]];
    }
};

/*
 * For each normal position of 'positions', the placements whose dimension
 * along x (if 'along_x') or along y is this position.
 */
std::vector<std::vector<Counter>> placements_by_length(
        const std::vector<Placement>& placements,
        const NormalPositions& positions,
        bool along_x)
{
    std::vector<std::vector<Counter>> placements_by_length(positions.positions.size());
    for (Counter placement_pos = 0;
            placement_pos < (Counter)placements.size();
            ++placement_pos) {
        Length length = (along_x)?
            placements[placement_pos].width:
            placements[placement_pos].height;
        if (length >= (Length)positions.floor.size())
            continue;
        Counter index = positions.floor[length];
        if (positions.positions[index] == length)
            placements_by_length[index].push_back(placement_pos);
    }
    return placements_by_length;
}

/*
 * Size of the arrays of the dynamic program with the item types
 * 'item_types_used' (see 'TreeSearchHypergraphInfiniteCopiesParameters::
 * maximum_array_size'): a single table with unlimited stages (see
 * 'compute_dp'), a table per orientation of the first-stage cuts and per
 * stage otherwise (see 'compute_staged_dp').
 */
Counter compute_array_size(
        const Instance& instance,
        const std::vector<bool>& item_types_used)
{
    auto positions = compute_positions(instance, item_types_used);
    Counter table_size = (Counter)positions.first.positions.size()
        * (Counter)positions.second.positions.size();
    if (instance.number_of_stages_unlimited())
        return table_size;
    Counter number_of_orientations
        = (instance.parameters().first_stage_orientation == CutOrientation::Any)? 2: 1;
    return table_size * number_of_orientations * instance.parameters().number_of_stages;
}

StagedDynamicProgram compute_staged_dp(
        const Instance& instance,
        const std::vector<bool>& item_types_used,
        const optimizationtools::Timer& timer,
        bool& interrupted)
{
    Length cut_thickness = instance.parameters().cut_thickness;
    CutType cut_type = instance.parameters().cut_type;
    Counter number_of_stages = instance.parameters().number_of_stages;
    CutOrientation first_stage_orientation = instance.parameters().first_stage_orientation;

    StagedDynamicProgram dp;
    std::tie(dp.x, dp.y) = compute_positions(instance, item_types_used);
    dp.placements = compute_placements(instance, item_types_used);
    Counter nx = dp.x.positions.size();
    Counter ny = dp.y.positions.size();
    dp.values.resize(2);

    interrupted = false;
    for (int orientation = 0; orientation < 2; ++orientation) {
        if ((orientation == 0 && first_stage_orientation == CutOrientation::Horizontal)
                || (orientation == 1 && first_stage_orientation == CutOrientation::Vertical)) {
            continue;
        }
        dp.values[orientation].assign(number_of_stages, std::vector<Profit>(nx * ny, 0.0));
        for (Counter stage = number_of_stages; stage >= 1; --stage) {
            bool vertical = stage_is_vertical(orientation, stage);
            std::vector<Profit>& table = dp.values[orientation][stage - 1];
            const std::vector<Profit>* next_table = (stage < number_of_stages)?
                &dp.values[orientation][stage]:
                nullptr;
            // Along the cuts of the stage: x for vertical cuts.
            const NormalPositions& along = (vertical)? dp.x: dp.y;
            const NormalPositions& across = (vertical)? dp.y: dp.x;
            auto index = [vertical, nx](Counter ia, Counter ic)
            {
                return (vertical)? ia + nx * ic: ic + nx * ia;
            };
            // The leaves of the last stage: the placements of each length,
            // and, for the 'Homogenous' cut type, of each width.
            std::vector<std::vector<Counter>> leaves_by_length;
            std::vector<std::vector<Counter>> leaves_by_width;
            if (next_table == nullptr) {
                leaves_by_length = placements_by_length(dp.placements, along, vertical);
                leaves_by_width = placements_by_length(dp.placements, across, !vertical);
            }

            for (Counter ic = 1; ic < (Counter)across.positions.size(); ++ic) {
                if (timer.needs_to_end()) {
                    interrupted = true;
                    return dp;
                }
                Length width = across.positions[ic];
                // See the breakpoints of 'compute_dp'.
                std::vector<Counter> breakpoints;
                for (Counter ia = 1; ia < (Counter)along.positions.size(); ++ia) {
                    Length length = along.positions[ia];
                    Profit value = table[index(ia - 1, ic)];
                    if (next_table != nullptr) {
                        value = std::max(value, (*next_table)[index(ia, ic)]);
                    } else if (cut_type == CutType::Homogenous) {
                        for (Counter placement_pos: leaves_by_width[ic]) {
                            const Placement& placement = dp.placements[placement_pos];
                            Length placement_length = (vertical)? placement.width: placement.height;
                            Counter number_of_copies
                                = (length + cut_thickness) / (placement_length + cut_thickness);
                            value = std::max(value, number_of_copies * placement.profit);
                        }
                    } else {
                        for (Counter placement_pos: leaves_by_length[ia]) {
                            const Placement& placement = dp.placements[placement_pos];
                            Length placement_width = (vertical)? placement.height: placement.width;
                            if (placement_width == width
                                    || (cut_type == CutType::NonExact
                                        && placement_width < width)) {
                                value = std::max(value, placement.profit);
                            }
                        }
                    }
                    // With the 'Homogenous' cut type, a sub-plate of the last
                    // stage only contains copies of a single item type.
                    if (next_table != nullptr || cut_type != CutType::Homogenous) {
                        for (Counter ib: breakpoints) {
                            Length cut = along.positions[ib];
                            if (2 * cut + cut_thickness > length)
                                break;
                            value = std::max(value,
                                    table[index(ib, ic)]
                                    + table[index(along.floor[length - cut - cut_thickness], ic)]);
                        }
                    }
                    table[index(ia, ic)] = value;
                    if (value > table[index(ia - 1, ic)])
                        breakpoints.push_back(ia);
                }
            }
        }
    }

    return dp;
}

/*
 * The pieces of a sub-plate of stage 'stage' whose dimensions are the normal
 * positions 'ia' along the cuts and 'ic' across them: for each piece, its
 * index along the cuts and its placement, or -1 for a sub-plate of the next
 * stage. The waste isn't a piece: it is at the end of the sub-plate.
 */
void staged_pieces(
        const Instance& instance,
        const StagedDynamicProgram& dp,
        int orientation,
        Counter stage,
        Counter ia,
        Counter ic,
        std::vector<std::pair<Counter, Counter>>& pieces)
{
    Length cut_thickness = instance.parameters().cut_thickness;
    CutType cut_type = instance.parameters().cut_type;
    Counter number_of_stages = instance.parameters().number_of_stages;
    bool vertical = stage_is_vertical(orientation, stage);
    const NormalPositions& along = (vertical)? dp.x: dp.y;
    const NormalPositions& across = (vertical)? dp.y: dp.x;
    Counter nx = dp.x.positions.size();
    auto index = [vertical, nx](Counter ia, Counter ic)
    {
        return (vertical)? ia + nx * ic: ic + nx * ia;
    };
    const std::vector<Profit>& table = dp.values[orientation][stage - 1];

    for (;;) {
        Profit value = table[index(ia, ic)];
        if (value == 0.0)
            return;
        if (table[index(ia - 1, ic)] == value) {
            ia--;
            continue;
        }
        Length length = along.positions[ia];
        Length width = across.positions[ic];
        if (stage < number_of_stages) {
            if (dp.values[orientation][stage][index(ia, ic)] == value) {
                pieces.push_back({ia, -1});
                return;
            }
        } else {
            for (Counter placement_pos = 0;
                    placement_pos < (Counter)dp.placements.size();
                    ++placement_pos) {
                const Placement& placement = dp.placements[placement_pos];
                Length placement_length = (vertical)? placement.width: placement.height;
                Length placement_width = (vertical)? placement.height: placement.width;
                if (cut_type == CutType::Homogenous) {
                    if (placement_width != width || placement_length > length)
                        continue;
                    Counter number_of_copies
                        = (length + cut_thickness) / (placement_length + cut_thickness);
                    if (number_of_copies * placement.profit != value)
                        continue;
                    Counter ip = along.floor[placement_length];
                    for (Counter copy = 0; copy < number_of_copies; ++copy)
                        pieces.push_back({ip, placement_pos});
                    return;
                }
                if (placement_length != length || placement.profit != value)
                    continue;
                if (placement_width == width
                        || (cut_type == CutType::NonExact
                            && placement_width < width)) {
                    pieces.push_back({ia, placement_pos});
                    return;
                }
            }
        }
        bool found = false;
        for (Counter ib = 1; ib < ia; ++ib) {
            Length cut = along.positions[ib];
            if (2 * cut + cut_thickness > length)
                break;
            Counter ir = along.floor[length - cut - cut_thickness];
            if (table[index(ib, ic)] + table[index(ir, ic)] == value) {
                staged_pieces(instance, dp, orientation, stage, ib, ic, pieces);
                ia = ir;
                found = true;
                break;
            }
        }
        if (!found) {
            throw std::logic_error(
                    FUNC_SIGNATURE + ": "
                    "no decomposition found.");
        }
    }
}

/*
 * Add to 'builder' the nodes of the sub-plate of stage 'stage', of dimensions
 * 'width' x 'height', whose bottom-left corner is at 'x_offset', 'y_offset'.
 *
 * 'item_copies_left' and 'repaired': see 'reconstruct_rec'.
 */
void reconstruct_staged_rec(
        SolutionBuilder& builder,
        const Instance& instance,
        const StagedDynamicProgram& dp,
        std::vector<ItemPos>& item_copies_left,
        bool& repaired,
        int orientation,
        Counter stage,
        Length width,
        Length height,
        Length x_offset,
        Length y_offset)
{
    Length cut_thickness = instance.parameters().cut_thickness;
    Counter number_of_stages = instance.parameters().number_of_stages;
    bool vertical = stage_is_vertical(orientation, stage);
    const NormalPositions& along = (vertical)? dp.x: dp.y;
    Length length = (vertical)? width: height;
    Length across_length = (vertical)? height: width;

    std::vector<std::pair<Counter, Counter>> pieces;
    staged_pieces(
            instance,
            dp,
            orientation,
            stage,
            along.floor[length],
            ((vertical)? dp.y: dp.x).floor[across_length],
            pieces);

    Length position = (vertical)? x_offset: y_offset;
    for (const auto& piece: pieces) {
        Length piece_length = along.positions[piece.first];
        builder.add_node(stage, position + piece_length);
        if (piece.second == -1) {
            if (vertical) {
                reconstruct_staged_rec(builder, instance, dp,
                        item_copies_left, repaired, orientation,
                        stage + 1, piece_length, height, position, y_offset);
            } else {
                reconstruct_staged_rec(builder, instance, dp,
                        item_copies_left, repaired, orientation,
                        stage + 1, width, piece_length, x_offset, position);
            }
        } else {
            const Placement& placement = dp.placements[piece.second];
            if (item_copies_left[placement.item_type_id] == 0) {
                // No copies left: the piece is waste.
                repaired = true;
            } else {
                item_copies_left[placement.item_type_id]--;
                Length placement_width = (vertical)? placement.height: placement.width;
                // The extra cut of the 'NonExact' cut type, separating the
                // item from the waste.
                if (placement_width < across_length) {
                    Length across_offset = (vertical)? y_offset: x_offset;
                    builder.add_node(number_of_stages + 1, across_offset + placement_width);
                }
                builder.set_last_node_item(placement.item_type_id);
            }
        }
        position += piece_length + cut_thickness;
    }
}

Solution reconstruct_staged_solution(
        const Instance& instance,
        const StagedDynamicProgram& dp,
        int orientation,
        bool& repaired)
{
    const BinType& bin_type = instance.bin_type(0);
    Length eff_width  = bin_type.rect.w - bin_type.left_trim - bin_type.right_trim;
    Length eff_height = bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim;
    Length x_offset = (bin_type.left_trim_type  == TrimType::Hard)? bin_type.left_trim:  0;
    Length y_offset = (bin_type.bottom_trim_type == TrimType::Hard)? bin_type.bottom_trim: 0;

    SolutionBuilder builder(instance);
    builder.add_bin(
            0,
            1,
            (orientation == 0)? CutOrientation::Vertical: CutOrientation::Horizontal);
    std::vector<ItemPos> item_copies_left = item_copies(instance);
    if (dp.value(orientation, 1, eff_width, eff_height) > 0.0) {
        reconstruct_staged_rec(builder, instance, dp,
                item_copies_left, repaired, orientation,
                1, eff_width, eff_height, x_offset, y_offset);
    }
    return builder.build();
}

/*
 * Solve the dynamic program with the item types of 'item_types_used', with an
 * unlimited or a limited number of stages: set 'profit' to its profit and
 * 'solution' to its solution, without the items exceeding the copies of their
 * item type, and 'repaired' to 'true' if there are such items. Return 'false'
 * if the time limit is reached.
 */
bool solve_dynamic_program(
        const Instance& instance,
        const std::vector<bool>& item_types_used,
        const optimizationtools::Timer& timer,
        Profit& profit,
        Solution& solution,
        bool& repaired)
{
    repaired = false;
    const BinType& bin_type = instance.bin_type(0);
    Length eff_width = bin_type.rect.w - bin_type.left_trim - bin_type.right_trim;
    Length eff_height = bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim;
    bool interrupted = false;

    if (instance.number_of_stages_unlimited()) {
        DynamicProgram dp = compute_dp(instance, item_types_used, timer, interrupted);
        if (interrupted)
            return false;
        profit = dp.value(eff_width, eff_height);
        solution = minimize_number_of_stages(
                reconstruct_solution(instance, item_types_used, dp, repaired));
        return true;
    }

    StagedDynamicProgram dp = compute_staged_dp(instance, item_types_used, timer, interrupted);
    if (interrupted)
        return false;
    // The best orientation of the first-stage cuts.
    int best_orientation = -1;
    profit = 0.0;
    for (int orientation = 0; orientation < 2; ++orientation) {
        if (dp.values[orientation].empty())
            continue;
        Profit orientation_profit = dp.value(orientation, 1, eff_width, eff_height);
        if (best_orientation == -1 || orientation_profit > profit) {
            best_orientation = orientation;
            profit = orientation_profit;
        }
    }
    solution = reconstruct_staged_solution(instance, dp, best_orientation, repaired);
    return true;
}

}  // namespace

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// Main function ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

const TreeSearchHypergraphInfiniteCopiesOutput
packingsolver::rectangleguillotine::tree_search_hypergraph_infinite_copies(
        const Instance& instance,
        const TreeSearchHypergraphInfiniteCopiesParameters& parameters)
{
    TreeSearchHypergraphInfiniteCopiesOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    const BinType& bin_type = instance.bin_type(0);
    Area eff_area = (Area)(bin_type.rect.w - bin_type.left_trim - bin_type.right_trim)
        * (bin_type.rect.h - bin_type.bottom_trim - bin_type.top_trim);

    // The bound: all the item types, ignoring their copies. It is also valid
    // when the other constraints of the instance (defects, stacks, distances
    // between cuts...) aren't satisfied by the patterns of the dynamic
    // program: they only restrict the solutions further.

    // The item types whose copies can't run out in a bin (more copies than
    // the number of items of this type which fit in it): the solutions of
    // the dynamic programs with only these item types satisfy the copies.
    std::vector<bool> infinite_item_types(instance.number_of_item_types(), false);
    bool all_infinite = true;
    bool none_infinite = true;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        infinite_item_types[item_type_id] = (item_type.copies >= eff_area / item_type.area());
        if (infinite_item_types[item_type_id])
            none_infinite = false;
        else
            all_infinite = false;
    }

    // First, the dynamic programs with only the item types of largest profit
    // per unit area (see 'TreeSearchHypergraphInfiniteCopiesParameters::
    // maximum_array_size'). If some item types are "infinite", only among
    // them: the item types of largest profit per unit area may have few
    // copies, e.g. in the subproblems of the sequential value correction,
    // whose profits are corrected, and the solutions of these dynamic
    // programs, which ignore the copies, wouldn't satisfy them.
    bool restricted_to_infinite = !none_infinite && !all_infinite;
    std::vector<ItemTypeId> sorted_item_types;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).profit > 0
                && (!restricted_to_infinite || infinite_item_types[item_type_id])) {
            sorted_item_types.push_back(item_type_id);
        }
    }
    std::sort(
            sorted_item_types.begin(),
            sorted_item_types.end(),
            [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2)
            {
                const ItemType& item_type_1 = instance.item_type(item_type_id_1);
                const ItemType& item_type_2 = instance.item_type(item_type_id_2);
                return item_type_1.profit * item_type_2.area()
                    > item_type_2.profit * item_type_1.area();
            });
    // The largest number of these item types whose array fits in a maximum
    // size. 'array_sizes[k]': the size of the array with the 'k + 1' first
    // item types, computed as needed.
    std::vector<Counter> array_sizes;
    auto number_of_item_types_fitting = [&instance, &sorted_item_types, &array_sizes](
            Counter maximum_array_size)
    {
        ItemTypeId number_of_item_types = 0;
        while (number_of_item_types < (ItemTypeId)sorted_item_types.size()) {
            if (number_of_item_types == (ItemTypeId)array_sizes.size()) {
                std::vector<bool> item_types_used(instance.number_of_item_types(), false);
                for (ItemTypeId pos = 0; pos <= number_of_item_types; ++pos)
                    item_types_used[sorted_item_types[pos]] = true;
                array_sizes.push_back(compute_array_size(instance, item_types_used));
            }
            if (array_sizes[number_of_item_types] > maximum_array_size)
                break;
            number_of_item_types++;
        }
        return number_of_item_types;
    };
    // Iterative scheme: maximum sizes 2^14, 2^16, 2^18..., up to the maximum
    // size of the parameters, then all the item types if they fit. With a
    // knapsack goal, the first dynamic programs may already reach it.
    ItemTypeId number_of_sorted_item_types = sorted_item_types.size();
    std::vector<ItemTypeId> numbers_of_item_types;
    bool all = true;
    // With a maximum size, only two dynamic programs: a quarter of the
    // maximum size, then the maximum size.
    Counter first_maximum_array_size = (parameters.maximum_array_size >= 0)?
        parameters.maximum_array_size / 4:
        (1 << 14);
    for (Counter maximum_array_size = first_maximum_array_size;;
            maximum_array_size *= 4) {
        bool last = false;
        if (parameters.maximum_array_size >= 0
                && maximum_array_size >= parameters.maximum_array_size) {
            maximum_array_size = parameters.maximum_array_size;
            last = true;
        }
        ItemTypeId number_of_item_types = number_of_item_types_fitting(maximum_array_size);
        if (number_of_item_types == number_of_sorted_item_types) {
            // With only the "infinite" item types, it is not the dynamic
            // program with all the item types.
            if (restricted_to_infinite
                    && number_of_item_types > 0
                    && (numbers_of_item_types.empty()
                        || number_of_item_types > numbers_of_item_types.back())) {
                numbers_of_item_types.push_back(number_of_item_types);
            }
            break;
        }
        if (number_of_item_types > 0
                && (numbers_of_item_types.empty()
                    || number_of_item_types > numbers_of_item_types.back())) {
            numbers_of_item_types.push_back(number_of_item_types);
        }
        if (last) {
            all = false;
            break;
        }
    }
    // With only the "infinite" item types, the array with all the item types
    // may not fit even if the array with all the "infinite" ones fits.
    if (all
            && restricted_to_infinite
            && parameters.maximum_array_size >= 0) {
        std::vector<bool> all_item_types(instance.number_of_item_types(), true);
        all = (compute_array_size(instance, all_item_types)
                <= parameters.maximum_array_size);
    }
    for (ItemTypeId number_of_item_types: numbers_of_item_types) {
        std::vector<bool> item_types_used(instance.number_of_item_types(), false);
        for (ItemTypeId pos = 0; pos < number_of_item_types; ++pos)
            item_types_used[sorted_item_types[pos]] = true;
        Profit profit = 0.0;
        Solution solution(instance);
        bool repaired = false;
        if (!solve_dynamic_program(instance, item_types_used, parameters.timer, profit, solution, repaired)) {
            algorithm_formatter.end();
            return output;
        }
        if (solution.feasible())
            algorithm_formatter.update_solution(solution, (repaired)? "DP repaired": "DP");
        if (algorithm_formatter.end_boolean()) {
            algorithm_formatter.end();
            return output;
        }
    }
    if (!all) {
        algorithm_formatter.end();
        return output;
    }

    std::vector<bool> all_item_types(instance.number_of_item_types(), true);
    Profit profit = 0.0;
    Solution solution(instance);
    bool repaired = false;
    if (!solve_dynamic_program(instance, all_item_types, parameters.timer, profit, solution, repaired)) {
        algorithm_formatter.end();
        return output;
    }
    if (instance.objective() == Objective::Knapsack)
        algorithm_formatter.update_knapsack_bound(profit, "DP");

    // The solution of the bound. If it satisfies the copies of the item
    // types, i.e. it wasn't repaired (and the other constraints of the
    // instance: defects, stacks...), it is optimal.
    if (solution.feasible()) {
        algorithm_formatter.update_solution(solution, (repaired)? "DP repaired": "DP");
        if (!repaired) {
            algorithm_formatter.end();
            return output;
        }
    }

    // Otherwise, a feasible solution: only the "infinite" item types, so that
    // the copies of the solution are always satisfied.
    // If all the item types are "infinite", the solution of the bound
    // satisfies the copies: it is infeasible because of another constraint,
    // and so would be the solution of the same dynamic program.
    if (none_infinite || all_infinite) {
        algorithm_formatter.end();
        return output;
    }
    if (!solve_dynamic_program(instance, infinite_item_types, parameters.timer, profit, solution, repaired)) {
        algorithm_formatter.end();
        return output;
    }
    if (solution.feasible())
        algorithm_formatter.update_solution(solution, "DP");

    algorithm_formatter.end();
    return output;
}
