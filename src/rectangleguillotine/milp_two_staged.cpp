#include "rectangleguillotine/milp_two_staged.hpp"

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

bool packingsolver::rectangleguillotine::milp_two_staged_supported(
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
    const auto& parameters = instance.parameters();
    if (parameters.number_of_stages < 2)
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
 * Copy of an item type in a given orientation, with its dimensions in the
 * coordinates of the model: the length along the first cuts ('length') and
 * the length across them ('thickness').
 *
 * With horizontal first cuts, the length is the width and the thickness is
 * the height; with vertical first cuts, it is the opposite.
 */
struct OrientedItem
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Copy of the item type. */
    ItemPos copy;

    /** Length along the first cuts. */
    Length length;

    /** Length across the first cuts. */
    Length thickness;
};

class MilpTwoStaged
{

public:

    MilpTwoStaged(
            const Instance& instance,
            const MilpTwoStagedParameters& parameters,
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
        trims_ = instance.parameters().number_of_stages >= 3
            || instance.parameters().cut_type == CutType::NonExact;
        bin_length_ = (horizontal)? bin_type_.rect.w: bin_type_.rect.h;
        bin_thickness_ = (horizontal)? bin_type_.rect.h: bin_type_.rect.w;
        Area bin_area = bin_type_.rect.w * bin_type_.rect.h;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            // No more copies than fit in the area of the bin.
            ItemPos number_of_copies = bin_area / item_type.area();
            if (item_type.copies >= 0)
                number_of_copies = std::min(number_of_copies, item_type.copies);
            for (ItemPos copy = 0; copy < number_of_copies; ++copy) {
                for (bool rotate: {false, true}) {
                    if (rotate && (item_type.oriented || item_type.rect.w == item_type.rect.h))
                        continue;
                    OrientedItem oriented_item;
                    oriented_item.item_type_id = item_type_id;
                    oriented_item.copy = copy;
                    Length width = item_type.width(rotate);
                    Length height = item_type.height(rotate);
                    oriented_item.length = (horizontal)? width: height;
                    oriented_item.thickness = (horizontal)? height: width;
                    if (oriented_item.length > bin_length_
                            || oriented_item.thickness > bin_thickness_) {
                        continue;
                    }
                    oriented_items_.push_back(oriented_item);
                }
            }
        }
        // The first item of a strip is the thickest one.
        std::stable_sort(
                oriented_items_.begin(),
                oriented_items_.end(),
                [](
                    const OrientedItem& oriented_item_1,
                    const OrientedItem& oriented_item_2)
                {
                    return oriented_item_1.thickness > oriented_item_2.thickness;
                });
    }

    /** Build and solve the model. */
    void run();

    /**
     * Bound of the model, for the patterns with first cuts of its
     * orientation, once it has been solved.
     */
    Profit bound() const { return bound_; }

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

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    const MilpTwoStagedParameters& parameters_;

    /** Orientation of the first cuts ('Horizontal' or 'Vertical'). */
    CutOrientation first_cut_orientation_;

    /** Algorithm formatter. */
    AlgorithmFormatter& algorithm_formatter_;

    /** Bin type. */
    const BinType& bin_type_;

    /** Cut thickness. */
    Length cut_thickness_;

    /** Length of the bin along the first cuts. */
    Length bin_length_;

    /** Length of the bin across the first cuts. */
    Length bin_thickness_;

    /**
     * 'true' iff the items can be trimmed to the thickness of their strip:
     * with at least three stages, or with the 'NonExact' cut type, whose
     * extra cut trims them. Otherwise (two stages with the 'Exact' cut
     * type), the items of a strip have its thickness.
     */
    bool trims_;

    /**
     * Copies of the item types in each of their orientations which fit in
     * the bin, sorted by non-increasing thickness.
     */
    std::vector<OrientedItem> oriented_items_;

    /** Model. */
    mathoptsolverscmake::MathOptModel model_;

    /**
     * For each oriented item i, variables x_ik of the oriented items k in the
     * strip initialized by i, as pairs (k, variable id); the first one is
     * x_ii, which is 1 iff i initializes a strip.
     */
    std::vector<std::vector<std::pair<ItemPos, int>>> strip_variable_ids_;

    /** For each oriented item k, the variables x_ik. */
    std::vector<std::vector<int>> packed_variable_ids_;

    /** Bound of the model. */
    Profit bound_ = std::numeric_limits<Profit>::infinity();

};

void MilpTwoStaged::build_model()
{
    model_.objective_direction = mathoptsolverscmake::ObjectiveDirection::Maximize;
    const double infinity = std::numeric_limits<double>::infinity();
    ItemPos number_of_oriented_items = oriented_items_.size();

    strip_variable_ids_ = std::vector<std::vector<std::pair<ItemPos, int>>>(number_of_oriented_items);
    packed_variable_ids_ = std::vector<std::vector<int>>(number_of_oriented_items);
    for (ItemPos initializer_pos = 0;
            initializer_pos < number_of_oriented_items;
            ++initializer_pos) {
        const OrientedItem& initializer = oriented_items_[initializer_pos];
        for (ItemPos oriented_item_pos = initializer_pos;
                oriented_item_pos < number_of_oriented_items;
                ++oriented_item_pos) {
            const OrientedItem& oriented_item = oriented_items_[oriented_item_pos];
            if (oriented_item_pos != initializer_pos) {
                // An other copy of an item type, which fits next to the
                // initializer.
                if (oriented_item.item_type_id == initializer.item_type_id
                        && oriented_item.copy == initializer.copy) {
                    continue;
                }
                if (initializer.length + cut_thickness_ + oriented_item.length > bin_length_)
                    continue;
                if (!trims_ && oriented_item.thickness != initializer.thickness)
                    continue;
            }
            int variable_id = add_variable(
                    0,
                    1,
                    mathoptsolverscmake::VariableType::Binary,
                    instance_.item_type(oriented_item.item_type_id).profit);
            strip_variable_ids_[initializer_pos].push_back({oriented_item_pos, variable_id});
            packed_variable_ids_[oriented_item_pos].push_back(variable_id);
        }
    }

    // Each copy is packed at most once:
    // sum_{orientations k of the copy} sum_i x_ik <= 1.
    // By symmetry, a copy of an item type is packed only if the previous copy
    // is packed:
    // sum_{orientations k of the copy} sum_i x_ik
    // <= sum_{orientations k of the previous copy} sum_i x_ik.
    std::vector<std::vector<std::vector<std::pair<int, double>>>> copy_elements(
            instance_.number_of_item_types());
    for (ItemPos oriented_item_pos = 0;
            oriented_item_pos < number_of_oriented_items;
            ++oriented_item_pos) {
        const OrientedItem& oriented_item = oriented_items_[oriented_item_pos];
        auto& elements_of_item_type = copy_elements[oriented_item.item_type_id];
        if ((ItemPos)elements_of_item_type.size() <= oriented_item.copy)
            elements_of_item_type.resize(oriented_item.copy + 1);
        for (int variable_id: packed_variable_ids_[oriented_item_pos])
            elements_of_item_type[oriented_item.copy].push_back({variable_id, 1});
    }
    for (const auto& elements_of_item_type: copy_elements) {
        for (ItemPos copy = 0; copy < (ItemPos)elements_of_item_type.size(); ++copy) {
            if (elements_of_item_type[copy].empty())
                continue;
            add_constraint(-infinity, 1, elements_of_item_type[copy]);
            if (copy == 0)
                continue;
            std::vector<std::pair<int, double>> elements = elements_of_item_type[copy];
            for (const auto& element: elements_of_item_type[copy - 1])
                elements.push_back({element.first, -1});
            add_constraint(-infinity, 0, elements);
        }
    }

    // Length of each strip. Each item of a strip is followed by a cut,
    // except the last one:
    // sum_{k > i} (length_k + cut_thickness) x_ik <= (bin_length - length_i) x_ii.
    for (ItemPos initializer_pos = 0;
            initializer_pos < number_of_oriented_items;
            ++initializer_pos) {
        const auto& strip_variable_ids = strip_variable_ids_[initializer_pos];
        if (strip_variable_ids.size() <= 1)
            continue;
        std::vector<std::pair<int, double>> elements;
        elements.push_back({
                strip_variable_ids[0].second,
                -(double)(bin_length_ - oriented_items_[initializer_pos].length)});
        for (std::size_t pos = 1; pos < strip_variable_ids.size(); ++pos) {
            elements.push_back({
                    strip_variable_ids[pos].second,
                    oriented_items_[strip_variable_ids[pos].first].length + cut_thickness_});
        }
        add_constraint(-infinity, 0, elements);
    }

    // Thickness of the strips. Each strip is followed by a cut, except the
    // last one:
    // sum_i (thickness_i + cut_thickness) x_ii <= bin_thickness + cut_thickness.
    std::vector<std::pair<int, double>> elements;
    for (ItemPos initializer_pos = 0;
            initializer_pos < number_of_oriented_items;
            ++initializer_pos) {
        elements.push_back({
                strip_variable_ids_[initializer_pos][0].second,
                oriented_items_[initializer_pos].thickness + cut_thickness_});
    }
    add_constraint(-infinity, bin_thickness_ + cut_thickness_, elements);

    add_resources();
}

void MilpTwoStaged::add_resources()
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
            // sum_{copies k of the item type} sum_i x_ik <= number_of_copies * packed.
            std::vector<std::pair<int, double>> elements;
            ItemPos number_of_copies = 0;
            for (ItemPos oriented_item_pos = 0;
                    oriented_item_pos < (ItemPos)oriented_items_.size();
                    ++oriented_item_pos) {
                const OrientedItem& oriented_item = oriented_items_[oriented_item_pos];
                if (oriented_item.item_type_id != item_type_id)
                    continue;
                number_of_copies = std::max(number_of_copies, oriented_item.copy + 1);
                for (int variable_id: packed_variable_ids_[oriented_item_pos])
                    elements.push_back({variable_id, 1});
            }
            elements.push_back({packed_variable_ids[item_type_id], -(double)number_of_copies});
            add_constraint(-infinity, 0, elements);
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
        // + sum_{j counted by copies} sum_{copies k of j} sum_i x_ik
        // - (maximum_consumption - threshold + 1) exceeded <= threshold - 1.
        if (!resource_copies_item_type_ids.empty()) {
            std::vector<std::pair<int, double>> elements;
            for (ItemTypeId item_type_id: resource_item_type_ids)
                elements.push_back({packed_variable_ids[item_type_id], 1});
            for (ItemTypeId item_type_id: resource_copies_item_type_ids) {
                for (ItemPos oriented_item_pos = 0;
                        oriented_item_pos < (ItemPos)oriented_items_.size();
                        ++oriented_item_pos) {
                    if (oriented_items_[oriented_item_pos].item_type_id != item_type_id)
                        continue;
                    for (int variable_id: packed_variable_ids_[oriented_item_pos])
                        elements.push_back({variable_id, 1});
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

Solution MilpTwoStaged::retrieve_solution(
        const std::vector<double>& milp_solution) const
{
    // The nodes of depth 1 are separated by the first cuts, the nodes of
    // depth 2 by the second cuts, and the nodes of depth 3 by the cuts
    // trimming the items (see 'SolutionBuilder::read').
    SolutionBuilder solution_builder(instance_);
    solution_builder.add_bin(0, 1, first_cut_orientation_);
    Length strip_start = 0;
    for (ItemPos initializer_pos = 0;
            initializer_pos < (ItemPos)oriented_items_.size();
            ++initializer_pos) {
        const auto& strip_variable_ids = strip_variable_ids_[initializer_pos];
        if (milp_solution[strip_variable_ids[0].second] < 0.5)
            continue;
        Length strip_end = strip_start + oriented_items_[initializer_pos].thickness;
        solution_builder.add_node(1, strip_end);
        Length position = 0;
        for (const auto& strip_variable_id: strip_variable_ids) {
            if (milp_solution[strip_variable_id.second] < 0.5)
                continue;
            const OrientedItem& oriented_item = oriented_items_[strip_variable_id.first];
            Length item_end = position + oriented_item.length;
            solution_builder.add_node(2, item_end);
            if (strip_start + oriented_item.thickness != strip_end)
                solution_builder.add_node(3, strip_start + oriented_item.thickness);
            solution_builder.set_last_node_item(oriented_item.item_type_id);
            position = item_end + cut_thickness_;
        }
        strip_start = strip_end + cut_thickness_;
    }
    return solution_builder.build();
}

void MilpTwoStaged::run()
{
    if (oriented_items_.empty()) {
        bound_ = 0;
        return;
    }
    build_model();

    std::string label = (first_cut_orientation_ == CutOrientation::Horizontal)?
        "MILP2S H":
        "MILP2S V";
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
    // See 'MilpTwoStagedParameters::disable_heuristics'.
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
                    // The dual bound proves that the model has no solution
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
        double mip_dual_bound = highs.getInfo().mip_dual_bound;
        if (std::isfinite(mip_dual_bound))
            bound_ = mip_dual_bound;
    }
#endif
}

void milp_two_staged_orientation(
        const Instance& instance,
        const MilpTwoStagedParameters& parameters,
        CutOrientation first_cut_orientation,
        AlgorithmFormatter& algorithm_formatter,
        Profit& bound)
{
    MilpTwoStaged milp_two_staged(
            instance,
            parameters,
            first_cut_orientation,
            algorithm_formatter);
    milp_two_staged.run();
    bound = milp_two_staged.bound();
}

}

const rectangleguillotine::Output packingsolver::rectangleguillotine::milp_two_staged(
        const Instance& instance,
        const MilpTwoStagedParameters& parameters)
{
    rectangleguillotine::Output output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (!milp_two_staged_supported(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "instance not supported.");
    }

    // Bounds of the models with horizontal and vertical first cuts. A model
    // which is not solved has the trivial bound.
    Profit bound_horizontal = -std::numeric_limits<Profit>::infinity();
    Profit bound_vertical = -std::numeric_limits<Profit>::infinity();
    if (instance.parameters().first_stage_orientation == CutOrientation::Vertical) {
        milp_two_staged_orientation(
                instance,
                parameters,
                CutOrientation::Vertical,
                algorithm_formatter,
                bound_vertical);
    } else if (instance.parameters().first_stage_orientation == CutOrientation::Horizontal) {
        milp_two_staged_orientation(
                instance,
                parameters,
                CutOrientation::Horizontal,
                algorithm_formatter,
                bound_horizontal);
    } else {
        // The two models run in parallel, as in 'milp_three_spaces': in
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
        tasks.push_back([&exception_ptr_1, &instance, &parameters, algorithm_formatter_vertical, &bound_vertical]() {
            try {
                milp_two_staged_orientation(
                        instance,
                        parameters,
                        CutOrientation::Vertical,
                        *algorithm_formatter_vertical,
                        bound_vertical);
            } catch (...) {
                exception_ptr_1 = std::current_exception();
            }
        });
        exception_ptr_list.push_front(std::exception_ptr());
        std::exception_ptr& exception_ptr_2 = exception_ptr_list.front();
        tasks.push_back([&exception_ptr_2, &instance, &parameters, algorithm_formatter_horizontal, &bound_horizontal]() {
            try {
                milp_two_staged_orientation(
                        instance,
                        parameters,
                        CutOrientation::Horizontal,
                        *algorithm_formatter_horizontal,
                        bound_horizontal);
            } catch (...) {
                exception_ptr_2 = std::current_exception();
            }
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

    // With two stages, every pattern is a two-staged pattern: the largest
    // bound of the models is a bound of the instance.
    if (instance.parameters().number_of_stages == 2) {
        Profit bound = std::max(bound_horizontal, bound_vertical);
        if (std::isfinite(bound))
            algorithm_formatter.update_knapsack_bound(bound, "MILP2S");
    }

    algorithm_formatter.end();
    return output;
}
