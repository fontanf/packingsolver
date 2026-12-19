#include "rectangleguillotine/milp_three_spaces.hpp"

#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"
#include "algorithms/thread_pool.hpp"

#include "optimizationtools/utils/utils.hpp"

#include "mathoptsolverscmake/mathopt.hpp"
#ifdef HIGHS_FOUND
#include "mathoptsolverscmake/mathopt_highs.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <forward_list>
#include <limits>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

namespace
{

/** How a penalized resource counts the copies of one of its item types. */
enum class ResourceCount
{
    /**
     * The item type is counted once if it is packed: the consumption of its
     * first copy is 1, and the one of its other copies is 0.
     */
    ItemType,

    /** Each packed copy is counted: the consumption of each copy is 1. */
    Copies,

    /** Any other consumption. */
    Unsupported,
};

ResourceCount resource_count(
        const ItemType& item_type,
        const std::vector<double>& schedule)
{
    if (schedule_consumption(schedule, 0) != 1.0)
        return ResourceCount::Unsupported;
    if (item_type.copies == 1 || schedule_consumption(schedule, 1) == 0.0)
        return ResourceCount::ItemType;
    for (ItemPos copy = 1; copy < item_type.copies; ++copy)
        if (schedule_consumption(schedule, copy) != 1.0)
            return ResourceCount::Unsupported;
    return ResourceCount::Copies;
}

/**
 * Return 'true' iff a penalized resource only counts the item types packed
 * in the bin or their packed copies (see 'ResourceCount'), with a
 * non-negative integer capacity.
 */
bool counts_item_types_or_copies(
        const Instance& instance,
        const Resource& resource)
{
    if (resource.capacity < 0
            || std::abs(resource.capacity - std::round(resource.capacity)) > 1e-6) {
        return false;
    }
    for (const auto& item_consumption: resource.item_consumptions) {
        const ItemType& item_type = instance.item_type(item_consumption.first);
        if (resource_count(item_type, item_consumption.second) == ResourceCount::Unsupported)
            return false;
    }
    return true;
}

}

bool packingsolver::rectangleguillotine::milp_three_spaces_supported(
        const Instance& instance)
{
#ifndef HIGHS_FOUND
    return false;
#endif
    if (instance.objective() != Objective::Knapsack)
        return false;
    if (instance.number_of_bin_types() != 1
            || instance.number_of_bins() != 1) {
        return false;
    }
    const BinType& bin_type = instance.bin_type(0);
    if (!bin_type.defects.empty()
            || !bin_type.fixed_items.empty()
            || bin_type.left_trim != 0
            || bin_type.right_trim != 0
            || bin_type.bottom_trim != 0
            || bin_type.top_trim != 0) {
        return false;
    }
    // Only the penalized resources which count the item types packed or
    // their packed copies (e.g. the subset-row cuts of the column
    // generation) are supported, with a non-negative penalty.
    for (const Resource& resource: bin_type.resources) {
        if (resource.item_consumptions.empty())
            continue;
        if (!resource.penalize || resource.penalty < 0)
            return false;
        if (!counts_item_types_or_copies(instance, resource))
            return false;
    }
    if (instance.number_of_non_empty_stacks() != instance.number_of_item_types())
        return false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).copies_min > 0)
            return false;
    }
    // A space, the items stacked in it, and the trimming of the items. The
    // trimming is the extra cut of the 'NonExact' cut type; with the 'Exact'
    // cut type and three stages, the items are not trimmed (see
    // 'MilpThreeSpaces::trims_').
    const auto& parameters = instance.parameters();
    if (parameters.number_of_stages < 3)
        return false;
    if (parameters.cut_type != CutType::Exact
            && parameters.cut_type != CutType::NonExact) {
        return false;
    }
    if (parameters.minimum_waste_length != 0
            || parameters.minimum_distance_1_cuts != 0
            || parameters.maximum_distance_1_cuts != -1
            || parameters.minimum_distance_2_cuts != 0
            || parameters.maximum_distance_2_cuts != -1
            || parameters.maximum_number_1_cuts != -1
            || parameters.maximum_number_2_cuts != -1) {
        return false;
    }
    return true;
}

namespace
{

/**
 * Item type in a given orientation, with its dimensions in the coordinates
 * of the model: the length along the first cut ('length') and the length
 * across it ('thickness').
 *
 * With a horizontal first cut, the length is the width and the thickness is
 * the height; with a vertical first cut, it is the opposite.
 */
struct OrientedItemType
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Length along the first cut. */
    Length length;

    /** Length across the first cut. */
    Length thickness;
};

/** Spaces of the model. */
enum class Space
{
    /** Space on the other side of the first cut. */
    First,

    /** First space of the subplate, before the second cut. */
    SubplateFirst,

    /** Second space of the subplate, after the second cut. */
    SubplateSecond,
};

const std::vector<Space> spaces = {Space::First, Space::SubplateFirst, Space::SubplateSecond};

class MilpThreeSpaces
{

public:

    MilpThreeSpaces(
            const Instance& instance,
            const MilpThreeSpacesParameters& parameters,
            CutOrientation first_cut_orientation,
            AlgorithmFormatter& algorithm_formatter):
        instance_(instance),
        parameters_(parameters),
        first_cut_orientation_(first_cut_orientation),
        algorithm_formatter_(algorithm_formatter),
        bin_type_(instance.bin_type(0)),
        cut_thickness_(instance.parameters().cut_thickness)
    {
        bool horizontal = (first_cut_orientation == CutOrientation::Horizontal);
        trims_ = instance.parameters().number_of_stages >= 4
            || instance.parameters().cut_type == CutType::NonExact;
        bin_length_ = (horizontal)? bin_type_.rect.w: bin_type_.rect.h;
        bin_thickness_ = (horizontal)? bin_type_.rect.h: bin_type_.rect.w;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            for (bool rotate: {false, true}) {
                if (rotate && (item_type.oriented || item_type.rect.w == item_type.rect.h))
                    continue;
                OrientedItemType oriented_item_type;
                oriented_item_type.item_type_id = item_type_id;
                Length width = item_type.width(rotate);
                Length height = item_type.height(rotate);
                oriented_item_type.length = (horizontal)? width: height;
                oriented_item_type.thickness = (horizontal)? height: width;
                if (oriented_item_type.length > bin_length_
                        || oriented_item_type.thickness > bin_thickness_) {
                    continue;
                }
                oriented_item_types_.push_back(oriented_item_type);
            }
        }
    }

    /** Build and solve the model. */
    void run();

private:

    /** Add a variable to the model and return its id. */
    int add_variable(
            double lower_bound,
            double upper_bound,
            mathoptsolverscmake::VariableType variable_type,
            double objective_coefficient = 0.0)
    {
        model_.variables_lower_bounds.push_back(lower_bound);
        model_.variables_upper_bounds.push_back(upper_bound);
        model_.variables_types.push_back(variable_type);
        model_.objective_coefficients.push_back(objective_coefficient);
        return model_.variables_lower_bounds.size() - 1;
    }

    /** Add a constraint to the model. */
    void add_constraint(
            double lower_bound,
            double upper_bound,
            const std::vector<std::pair<int, double>>& elements)
    {
        model_.constraints_starts.push_back(model_.elements_variables.size());
        for (const auto& element: elements) {
            model_.elements_variables.push_back(element.first);
            model_.elements_coefficients.push_back(element.second);
        }
        model_.constraints_lower_bounds.push_back(lower_bound);
        model_.constraints_upper_bounds.push_back(upper_bound);
    }

    /** Build the model. */
    void build_model();

    /** Add the penalized resources to the model. */
    void add_resources();

    /** Retrieve the solution of a solution of the model. */
    Solution retrieve_solution(const std::vector<double>& milp_solution) const;

    /**
     * Add the items of the first space to a solution, side by side along the
     * first cut (see 'trims_').
     *
     * The node of depth 1 of the first space has already been added. 'start'
     * and 'end' are its positions across the first cut.
     */
    void add_row(
            SolutionBuilder& solution_builder,
            Length start,
            Length end,
            const std::vector<OrientedItemType>& row) const;

    /**
     * Add the items of a space to a solution, stacked along the first cut.
     *
     * The node containing the space, of depth 'depth - 1', has already been
     * added. 'start' is the position of the space across the first cut and
     * 'origin' and 'length' its position and its length along the first cut.
     */
    void add_stack(
            SolutionBuilder& solution_builder,
            Depth depth,
            Length start,
            Length origin,
            Length length,
            const std::vector<OrientedItemType>& stack) const;

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    const MilpThreeSpacesParameters& parameters_;

    /** Orientation of the first cut ('Horizontal' or 'Vertical'). */
    CutOrientation first_cut_orientation_;

    /** Algorithm formatter. */
    AlgorithmFormatter& algorithm_formatter_;

    /** Bin type. */
    const BinType& bin_type_;

    /** Cut thickness. */
    Length cut_thickness_;

    /** Length of the bin along the first cut. */
    Length bin_length_;

    /** Length of the bin across the first cut. */
    Length bin_thickness_;

    /**
     * 'true' iff the items can be trimmed to the length of their space: with
     * at least four stages, or with the 'NonExact' cut type, whose extra cut
     * trims them.
     *
     * Otherwise (three stages with the 'Exact' cut type):
     * - the items of a space of the subplate have the length of its node of
     *   the second stage: the cut of the second stage after it leaves the
     *   rest of the space as waste;
     * - in the first space, the items are placed side by side along the
     *   first cut, separated by the cuts of the second stage, and trimmed
     *   across it by the cuts of the third stage.
     */
    bool trims_;

    /** Item types in each of their orientations which fit in the bin. */
    std::vector<OrientedItemType> oriented_item_types_;

    /** Model. */
    mathoptsolverscmake::MathOptModel model_;

    /** Variable of the position of the first cut (the subplate thickness). */
    int subplate_thickness_variable_id_ = -1;

    /** Variable of the position of the second cut (the first space length). */
    int subplate_first_length_variable_id_ = -1;

    /**
     * Variable which is 1 iff the first space of the subplate is used, or -1
     * if the cut thickness is 0.
     */
    int subplate_first_used_variable_id_ = -1;

    /**
     * Without trims (see 'trims_'), variable of the length of the items of
     * the second space of the subplate, or -1. The length of the items of the
     * first space of the subplate is its length.
     */
    int subplate_second_length_variable_id_ = -1;

    /**
     * Without trims and with a cut thickness, variable which is 1 iff the
     * subplate is used, or -1.
     *
     * The first cut then only exists if the subplate is used: if only the
     * first space is used, its items, side by side, can't be the items of a
     * space of the subplate as with trims.
     */
    int subplate_used_variable_id_ = -1;

    /**
     * For each oriented item type and each space, variable of the number of
     * copies of the item type in the space.
     */
    std::vector<std::vector<int>> number_of_copies_variable_ids_;

    /**
     * For each oriented item type and each space, variable which is 1 iff
     * the item type is in the space.
     */
    std::vector<std::vector<int>> in_space_variable_ids_;

};

void MilpThreeSpaces::build_model()
{
    model_.objective_direction = mathoptsolverscmake::ObjectiveDirection::Maximize;
    const double infinity = std::numeric_limits<double>::infinity();

    // Positions of the cuts. By symmetry, the first space of the subplate is
    // not longer than the second one.
    subplate_thickness_variable_id_ = add_variable(
            0,
            bin_thickness_,
            mathoptsolverscmake::VariableType::Integer);
    subplate_first_length_variable_id_ = add_variable(
            0,
            (bin_length_ - cut_thickness_) / 2,
            mathoptsolverscmake::VariableType::Integer);

    // With a cut thickness, the second cut only exists if both spaces of the
    // subplate are used. By symmetry, if only one of them is used, it is the
    // second one, of the length of the bin. The first cut needs no such
    // variable: if only the first space is used, the same pattern is a
    // subplate of the thickness of the bin with only its second space used.
    if (cut_thickness_ > 0) {
        subplate_first_used_variable_id_ = add_variable(
                0,
                1,
                mathoptsolverscmake::VariableType::Binary);
    }

    // Without trims, the items of a space of the subplate have the same
    // length.
    if (!trims_) {
        if (cut_thickness_ > 0) {
            subplate_used_variable_id_ = add_variable(
                    0,
                    1,
                    mathoptsolverscmake::VariableType::Binary);
        }
        subplate_second_length_variable_id_ = add_variable(
                0,
                bin_length_,
                mathoptsolverscmake::VariableType::Integer);
        // first_length + cut_thickness * first_used + second_length <= bin_length.
        std::vector<std::pair<int, double>> elements = {
                {subplate_first_length_variable_id_, 1},
                {subplate_second_length_variable_id_, 1}};
        if (cut_thickness_ > 0)
            elements.push_back({subplate_first_used_variable_id_, cut_thickness_});
        add_constraint(-infinity, bin_length_, elements);
    }

    number_of_copies_variable_ids_ = std::vector<std::vector<int>>(
            oriented_item_types_.size(),
            std::vector<int>(spaces.size()));
    in_space_variable_ids_ = number_of_copies_variable_ids_;
    for (std::size_t oriented_item_type_pos = 0;
            oriented_item_type_pos < oriented_item_types_.size();
            ++oriented_item_type_pos) {
        const OrientedItemType& oriented_item_type = oriented_item_types_[oriented_item_type_pos];
        const ItemType& item_type = instance_.item_type(oriented_item_type.item_type_id);
        for (Space space: spaces) {
            number_of_copies_variable_ids_[oriented_item_type_pos][(int)space] = add_variable(
                    0,
                    item_type.copies,
                    mathoptsolverscmake::VariableType::Integer,
                    item_type.profit);
            in_space_variable_ids_[oriented_item_type_pos][(int)space] = add_variable(
                    0,
                    1,
                    mathoptsolverscmake::VariableType::Binary);
            // number_of_copies <= copies * in_space.
            add_constraint(-infinity, 0, {
                    {number_of_copies_variable_ids_[oriented_item_type_pos][(int)space], 1},
                    {in_space_variable_ids_[oriented_item_type_pos][(int)space], -item_type.copies}});
        }
        // Lengths of the spaces of the subplate:
        // length * in_space <= first_length
        // length * in_space + first_length + cut_thickness * first_used <= bin_length.
        add_constraint(-infinity, 0, {
                {in_space_variable_ids_[oriented_item_type_pos][(int)Space::SubplateFirst], oriented_item_type.length},
                {subplate_first_length_variable_id_, -1}});
        if (cut_thickness_ > 0) {
            // in_space <= first_used.
            add_constraint(-infinity, 0, {
                    {in_space_variable_ids_[oriented_item_type_pos][(int)Space::SubplateFirst], 1},
                    {subplate_first_used_variable_id_, -1}});
        }
        if (trims_) {
            std::vector<std::pair<int, double>> elements = {
                    {in_space_variable_ids_[oriented_item_type_pos][(int)Space::SubplateSecond], oriented_item_type.length},
                    {subplate_first_length_variable_id_, 1}};
            if (cut_thickness_ > 0)
                elements.push_back({subplate_first_used_variable_id_, cut_thickness_});
            add_constraint(-infinity, bin_length_, elements);
        } else {
            // The items of a space of the subplate have its length:
            // length * in_space <= space_length
            // space_length + bin_length * in_space <= length + bin_length.
            // The second space of the subplate is not longer than the
            // remaining length (see above), and the first space of the
            // subplate has the length of its items.
            for (Space space: {Space::SubplateFirst, Space::SubplateSecond}) {
                int space_length_variable_id = (space == Space::SubplateFirst)?
                    subplate_first_length_variable_id_:
                    subplate_second_length_variable_id_;
                int in_space_variable_id = in_space_variable_ids_[oriented_item_type_pos][(int)space];
                if (space == Space::SubplateSecond) {
                    add_constraint(-infinity, 0, {
                            {in_space_variable_id, oriented_item_type.length},
                            {space_length_variable_id, -1}});
                }
                add_constraint(-infinity, oriented_item_type.length + bin_length_, {
                        {space_length_variable_id, 1},
                        {in_space_variable_id, bin_length_}});
                if (cut_thickness_ > 0) {
                    // in_space <= subplate_used.
                    add_constraint(-infinity, 0, {
                            {in_space_variable_id, 1},
                            {subplate_used_variable_id_, -1}});
                }
            }
            // The items of the first space are not thicker than it:
            // thickness * in_space + subplate_thickness + cut_thickness * subplate_used <= bin_thickness.
            std::vector<std::pair<int, double>> elements = {
                    {in_space_variable_ids_[oriented_item_type_pos][(int)Space::First], oriented_item_type.thickness},
                    {subplate_thickness_variable_id_, 1}};
            if (cut_thickness_ > 0)
                elements.push_back({subplate_used_variable_id_, cut_thickness_});
            add_constraint(-infinity, bin_thickness_, elements);
        }
        // An item in the subplate is not thicker than the subplate.
        for (Space space: {Space::SubplateFirst, Space::SubplateSecond}) {
            add_constraint(-infinity, 0, {
                    {in_space_variable_ids_[oriented_item_type_pos][(int)space], oriented_item_type.thickness},
                    {subplate_thickness_variable_id_, -1}});
        }
    }

    // Copies.
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        std::vector<std::pair<int, double>> elements;
        for (std::size_t oriented_item_type_pos = 0;
                oriented_item_type_pos < oriented_item_types_.size();
                ++oriented_item_type_pos) {
            if (oriented_item_types_[oriented_item_type_pos].item_type_id != item_type_id)
                continue;
            for (Space space: spaces)
                elements.push_back({number_of_copies_variable_ids_[oriented_item_type_pos][(int)space], 1});
        }
        if (!elements.empty())
            add_constraint(-infinity, instance_.item_type(item_type_id).copies, elements);
    }

    // Thicknesses of the stacks. Each item of a stack is followed by a cut,
    // except the last one:
    // sum (thickness + cut_thickness) * number_of_copies <= space_thickness + cut_thickness.
    // The thickness of the first space is
    // 'bin_thickness - subplate_thickness - cut_thickness'.
    // Without trims, the items of the first space are side by side instead:
    // sum (length + cut_thickness) * number_of_copies <= bin_length + cut_thickness.
    for (Space space: spaces) {
        std::vector<std::pair<int, double>> elements;
        bool row = (!trims_ && space == Space::First);
        for (std::size_t oriented_item_type_pos = 0;
                oriented_item_type_pos < oriented_item_types_.size();
                ++oriented_item_type_pos) {
            const OrientedItemType& oriented_item_type = oriented_item_types_[oriented_item_type_pos];
            elements.push_back({
                    number_of_copies_variable_ids_[oriented_item_type_pos][(int)space],
                    ((row)? oriented_item_type.length: oriented_item_type.thickness) + cut_thickness_});
        }
        if (row) {
            add_constraint(-infinity, bin_length_ + cut_thickness_, elements);
        } else if (space == Space::First) {
            elements.push_back({subplate_thickness_variable_id_, 1});
            add_constraint(-infinity, bin_thickness_, elements);
        } else {
            elements.push_back({subplate_thickness_variable_id_, -1});
            add_constraint(-infinity, cut_thickness_, elements);
        }
    }

    add_resources();
}

void MilpThreeSpaces::add_resources()
{
    const double infinity = std::numeric_limits<double>::infinity();
    // Variable which is 1 iff the item type is packed, or -1 if it has not
    // been created yet.
    std::vector<int> packed_variable_ids(instance_.number_of_item_types(), -1);
    for (const Resource& resource: bin_type_.resources) {
        if (!resource.penalize || resource.penalty <= 0)
            continue;
        // The item types counted once if packed, the item types whose
        // packed copies are counted (see 'ResourceCount'), and the maximum
        // consumption of the resource.
        std::vector<ItemTypeId> resource_item_type_ids;
        std::vector<ItemTypeId> resource_copies_item_type_ids;
        ItemPos maximum_consumption = 0;
        for (const auto& item_consumption: resource.item_consumptions) {
            const ItemType& item_type = instance_.item_type(item_consumption.first);
            if (resource_count(item_type, item_consumption.second) == ResourceCount::Copies) {
                resource_copies_item_type_ids.push_back(item_consumption.first);
                maximum_consumption += item_type.copies;
            } else {
                resource_item_type_ids.push_back(item_consumption.first);
                maximum_consumption++;
            }
        }
        ItemPos threshold = (ItemPos)std::round(resource.capacity) + 1;
        if (maximum_consumption < threshold)
            continue;
        for (ItemTypeId item_type_id: resource_item_type_ids) {
            if (packed_variable_ids[item_type_id] != -1)
                continue;
            packed_variable_ids[item_type_id] = add_variable(
                    0,
                    1,
                    mathoptsolverscmake::VariableType::Binary);
            for (std::size_t oriented_item_type_pos = 0;
                    oriented_item_type_pos < oriented_item_types_.size();
                    ++oriented_item_type_pos) {
                if (oriented_item_types_[oriented_item_type_pos].item_type_id != item_type_id)
                    continue;
                for (Space space: spaces) {
                    add_constraint(-infinity, 0, {
                            {in_space_variable_ids_[oriented_item_type_pos][(int)space], 1},
                            {packed_variable_ids[item_type_id], -1}});
                }
            }
        }
        // Variable which is 1 iff the capacity of the resource is exceeded.
        int exceeded_variable_id = add_variable(
                0,
                1,
                mathoptsolverscmake::VariableType::Binary,
                -resource.penalty);
        // With item types whose packed copies are counted, a single
        // constraint:
        // sum_{j counted once} packed_j
        // + sum_{j counted by copies} sum_{orientations o of j} sum_{spaces s} number_of_copies_os
        // - (maximum_consumption - threshold + 1) exceeded <= threshold - 1.
        if (!resource_copies_item_type_ids.empty()) {
            std::vector<std::pair<int, double>> elements;
            for (ItemTypeId item_type_id: resource_item_type_ids)
                elements.push_back({packed_variable_ids[item_type_id], 1});
            for (ItemTypeId item_type_id: resource_copies_item_type_ids) {
                for (std::size_t oriented_item_type_pos = 0;
                        oriented_item_type_pos < oriented_item_types_.size();
                        ++oriented_item_type_pos) {
                    if (oriented_item_types_[oriented_item_type_pos].item_type_id != item_type_id)
                        continue;
                    for (Space space: spaces) {
                        elements.push_back({
                                number_of_copies_variable_ids_[oriented_item_type_pos][(int)space],
                                1});
                    }
                }
            }
            elements.push_back({
                    exceeded_variable_id,
                    -(double)(maximum_consumption - threshold + 1)});
            add_constraint(-infinity, threshold - 1, elements);
            continue;
        }
        // Otherwise, as in the onedimensional assignment MILP: one
        // constraint per subset S of 'threshold' item types of the resource,
        // sum_{j in S} packed_j - exceeded <= threshold - 1.
        std::vector<ItemPos> combination_indices(threshold);
        for (ItemPos index = 0; index < threshold; ++index)
            combination_indices[index] = index;
        ItemPos number_of_resource_item_types = resource_item_type_ids.size();
        for (;;) {
            std::vector<std::pair<int, double>> elements;
            for (ItemPos index: combination_indices)
                elements.push_back({packed_variable_ids[resource_item_type_ids[index]], 1});
            elements.push_back({exceeded_variable_id, -1});
            add_constraint(-infinity, threshold - 1, elements);
            ItemPos position = threshold - 1;
            while (position >= 0
                    && combination_indices[position]
                    == number_of_resource_item_types - threshold + position) {
                --position;
            }
            if (position < 0)
                break;
            ++combination_indices[position];
            for (ItemPos next_position = position + 1; next_position < threshold; ++next_position)
                combination_indices[next_position] = combination_indices[next_position - 1] + 1;
        }
    }
}

void MilpThreeSpaces::add_stack(
        SolutionBuilder& solution_builder,
        Depth depth,
        Length start,
        Length origin,
        Length length,
        const std::vector<OrientedItemType>& stack) const
{
    Length position = start;
    for (const OrientedItemType& oriented_item_type: stack) {
        Length end = position + oriented_item_type.thickness;
        solution_builder.add_node(depth, end);
        if (oriented_item_type.length != length)
            solution_builder.add_node(depth + 1, origin + oriented_item_type.length);
        solution_builder.set_last_node_item(oriented_item_type.item_type_id);
        position = end + cut_thickness_;
    }
}

void MilpThreeSpaces::add_row(
        SolutionBuilder& solution_builder,
        Length start,
        Length end,
        const std::vector<OrientedItemType>& row) const
{
    Length position = 0;
    for (const OrientedItemType& oriented_item_type: row) {
        Length item_end = position + oriented_item_type.length;
        solution_builder.add_node(2, item_end);
        if (start + oriented_item_type.thickness != end)
            solution_builder.add_node(3, start + oriented_item_type.thickness);
        solution_builder.set_last_node_item(oriented_item_type.item_type_id);
        position = item_end + cut_thickness_;
    }
}

Solution MilpThreeSpaces::retrieve_solution(
        const std::vector<double>& milp_solution) const
{
    std::vector<std::vector<OrientedItemType>> stacks(spaces.size());
    for (std::size_t oriented_item_type_pos = 0;
            oriented_item_type_pos < oriented_item_types_.size();
            ++oriented_item_type_pos) {
        for (Space space: spaces) {
            int variable_id = number_of_copies_variable_ids_[oriented_item_type_pos][(int)space];
            ItemPos number_of_copies = (ItemPos)std::round(milp_solution[variable_id]);
            for (ItemPos copy = 0; copy < number_of_copies; ++copy)
                stacks[(int)space].push_back(oriented_item_types_[oriented_item_type_pos]);
        }
    }
    Length subplate_thickness = (Length)std::round(milp_solution[subplate_thickness_variable_id_]);
    Length subplate_first_length = (Length)std::round(milp_solution[subplate_first_length_variable_id_]);

    // The nodes of depth 1 are separated by the first cuts, the nodes of
    // depth 2 by the second cuts, and so on (see 'SolutionBuilder::read').
    SolutionBuilder solution_builder(instance_);
    solution_builder.add_bin(0, 1, first_cut_orientation_);
    Length first_space_start = 0;
    if (!stacks[(int)Space::SubplateFirst].empty()
            || !stacks[(int)Space::SubplateSecond].empty()) {
        solution_builder.add_node(1, subplate_thickness);
        Length origin = 0;
        if (!stacks[(int)Space::SubplateFirst].empty()) {
            solution_builder.add_node(2, subplate_first_length);
            add_stack(
                    solution_builder,
                    3,
                    0,
                    0,
                    subplate_first_length,
                    stacks[(int)Space::SubplateFirst]);
            origin = subplate_first_length + cut_thickness_;
        }
        if (!stacks[(int)Space::SubplateSecond].empty()) {
            // If the first space is empty, the second space starts at 0 and
            // has the length of the bin. Without trims, it ends after its
            // items.
            Length subplate_second_length = (trims_)?
                bin_length_ - origin:
                (Length)std::round(milp_solution[subplate_second_length_variable_id_]);
            solution_builder.add_node(2, origin + subplate_second_length);
            add_stack(
                    solution_builder,
                    3,
                    0,
                    origin,
                    subplate_second_length,
                    stacks[(int)Space::SubplateSecond]);
        }
        first_space_start = subplate_thickness + cut_thickness_;
    }
    if (!stacks[(int)Space::First].empty()) {
        solution_builder.add_node(1, bin_thickness_);
        if (trims_) {
            solution_builder.add_node(2, bin_length_);
            add_stack(
                    solution_builder,
                    3,
                    first_space_start,
                    0,
                    bin_length_,
                    stacks[(int)Space::First]);
        } else {
            add_row(
                    solution_builder,
                    first_space_start,
                    bin_thickness_,
                    stacks[(int)Space::First]);
        }
    }
    return solution_builder.build();
}

void MilpThreeSpaces::run()
{
    if (oriented_item_types_.empty())
        return;
    build_model();

    std::string label = (first_cut_orientation_ == CutOrientation::Horizontal)?
        "MILP3S H":
        "MILP3S V";
#ifdef HIGHS_FOUND
    Highs highs;
    // Several models are solved in parallel, by the algorithms of the
    // automatic selection.
    highs.setOptionValue("threads", 1);
    mathoptsolverscmake::reduce_printout(highs);
    // Log of the model (see 'Parameters::milp_logs_prefix').
    if (!parameters_.milp_logs_prefix.empty()) {
        highs.setOptionValue("output_flag", true);
        highs.setOptionValue("log_to_console", false);
        highs.setOptionValue("log_file", parameters_.milp_logs_prefix
                + ((first_cut_orientation_ == CutOrientation::Horizontal)? "_horizontal": "_vertical")
                + ".log");
    }
    mathoptsolverscmake::set_time_limit(highs, parameters_.timer.remaining_time());
    // The optimal solution of the model is wanted: the profits of the
    // pricing subproblems of the column generation are close to each other.
    highs.setOptionValue("mip_rel_gap", 1e-7);
    highs.setOptionValue("mip_abs_gap", 1e-9);
    // See 'MilpThreeSpacesParameters::disable_heuristics'.
    if (parameters_.disable_heuristics) {
        highs.setOptionValue("mip_heuristic_effort", 0.0);
        highs.setOptionValue("mip_heuristic_run_feasibility_jump", false);
        highs.setOptionValue("mip_heuristic_run_rins", false);
        highs.setOptionValue("mip_heuristic_run_rens", false);
        highs.setOptionValue("mip_heuristic_run_root_reduced_cost", false);
    }
    mathoptsolverscmake::load(highs, model_);
    highs.setCallback([this, &label](
                const int callback_type,
                const std::string&,
                const HighsCallbackOutput* highs_output,
                HighsCallbackInput* highs_input,
                void*)
            {
                if (callback_type == HighsCallbackType::kCallbackMipImprovingSolution
                        && !highs_output->mip_solution.empty()) {
                    Solution solution = retrieve_solution(highs_output->mip_solution);
                    algorithm_formatter_.update_solution(solution, label);
                }
                if (callback_type == HighsCallbackType::kCallbackMipInterrupt) {
                    if (parameters_.timer.needs_to_end())
                        highs_input->user_interrupt = 1;
                    // The algorithm formatter ends, e.g. when a solution
                    // reaches the knapsack goal (see
                    // 'Instance::knapsack_goal'). Its end boolean may not be
                    // in the timer (e.g. in the 'NotAnytimeDeterministic'
                    // mode, the model reports to a local algorithm formatter).
                    if (algorithm_formatter_.end_boolean())
                        highs_input->user_interrupt = 1;
                    // The model is restricted to the patterns with three
                    // spaces, so its dual bound is not a bound of the
                    // instance, but it proves that the model has no solution
                    // reaching the knapsack cutoff (see
                    // 'Instance::knapsack_cutoff').
                    if (highs_output->mip_dual_bound < instance_.knapsack_cutoff())
                        highs_input->user_interrupt = 1;
                }
            },
            nullptr);
    highs.startCallback(HighsCallbackType::kCallbackMipImprovingSolution);
    highs.startCallback(HighsCallbackType::kCallbackMipInterrupt);
    mathoptsolverscmake::solve(highs);
    if (highs.getModelStatus() == HighsModelStatus::kOptimal
            || highs.getModelStatus() == HighsModelStatus::kInterrupt
            || highs.getModelStatus() == HighsModelStatus::kTimeLimit) {
        std::vector<double> milp_solution = mathoptsolverscmake::get_solution(highs);
        if (!milp_solution.empty())
            algorithm_formatter_.update_solution(retrieve_solution(milp_solution), label);
    }
#endif
}

void milp_three_spaces_horizontal(
        const Instance& instance,
        const MilpThreeSpacesParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    MilpThreeSpaces milp_three_spaces(
            instance,
            parameters,
            CutOrientation::Horizontal,
            algorithm_formatter);
    milp_three_spaces.run();
}

void milp_three_spaces_vertical(
        const Instance& instance,
        const MilpThreeSpacesParameters& parameters,
        AlgorithmFormatter& algorithm_formatter)
{
    MilpThreeSpaces milp_three_spaces(
            instance,
            parameters,
            CutOrientation::Vertical,
            algorithm_formatter);
    milp_three_spaces.run();
}

}

const rectangleguillotine::Output packingsolver::rectangleguillotine::milp_three_spaces(
        const Instance& instance,
        const MilpThreeSpacesParameters& parameters)
{
    rectangleguillotine::Output output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (!milp_three_spaces_supported(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "instance not supported.");
    }

    if (instance.parameters().first_stage_orientation == CutOrientation::Vertical) {
        milp_three_spaces_vertical(
                instance,
                parameters,
                algorithm_formatter);
    } else if (instance.parameters().first_stage_orientation == CutOrientation::Horizontal) {
        milp_three_spaces_horizontal(
                instance,
                parameters,
                algorithm_formatter);
    } else {
        // 'milp_three_spaces_vertical' and 'milp_three_spaces_horizontal'
        // run in parallel, as in 'column_generation_strips': in
        // 'NotAnytimeDeterministic' mode, each reports to its own algorithm
        // formatter, writing into its own output, and its solutions are
        // replayed into 'algorithm_formatter' in a fixed order (vertical
        // then horizontal) once both have terminated.
        bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
        packingsolver::Parameters<Instance, Solution, rectangleguillotine::Output> local_parameters;
        local_parameters.verbosity_level = 0;
        local_parameters.timer = parameters.timer;
        rectangleguillotine::Output local_output_vertical(instance);
        rectangleguillotine::Output local_output_horizontal(instance);
        AlgorithmFormatter local_algorithm_formatter_vertical(
                instance,
                local_parameters,
                local_output_vertical);
        AlgorithmFormatter local_algorithm_formatter_horizontal(
                instance,
                local_parameters,
                local_output_horizontal);
        AlgorithmFormatter* algorithm_formatter_vertical = (deterministic)?
            &local_algorithm_formatter_vertical:
            &algorithm_formatter;
        AlgorithmFormatter* algorithm_formatter_horizontal = (deterministic)?
            &local_algorithm_formatter_horizontal:
            &algorithm_formatter;

        std::vector<std::function<void()>> tasks;
        std::forward_list<std::exception_ptr> exception_ptr_list;
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr_1 = exception_ptr_list.front();
        tasks.push_back([&exception_ptr_1, &instance, &parameters, algorithm_formatter_vertical]() {
            wrapper<decltype(&milp_three_spaces_vertical), milp_three_spaces_vertical>(
                    exception_ptr_1,
                    instance,
                    parameters,
                    *algorithm_formatter_vertical);
        });
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr_2 = exception_ptr_list.front();
        tasks.push_back([&exception_ptr_2, &instance, &parameters, algorithm_formatter_horizontal]() {
            wrapper<decltype(&milp_three_spaces_horizontal), milp_three_spaces_horizontal>(
                    exception_ptr_2,
                    instance,
                    parameters,
                    *algorithm_formatter_horizontal);
        });
        run(tasks, parameters.optimization_mode != OptimizationMode::NotAnytimeSequential);
        for (const std::exception_ptr& exception_ptr: exception_ptr_list)
            if (exception_ptr)
                std::rethrow_exception(exception_ptr);

        if (deterministic) {
            algorithm_formatter.update_solution(
                    local_output_vertical.solution_pool.best(),
                    local_output_vertical.solution_pool.best_label());
            algorithm_formatter.update_solution(
                    local_output_horizontal.solution_pool.best(),
                    local_output_horizontal.solution_pool.best_label());
        }
    }

    algorithm_formatter.end();
    return output;
}
