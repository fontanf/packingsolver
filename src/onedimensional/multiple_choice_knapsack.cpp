#include "onedimensional/multiple_choice_knapsack.hpp"

#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include "multiplechoiceknapsacksolver/instance_builder.hpp"
#include "multiplechoiceknapsacksolver/algorithms/dynamic_programming_bellman.hpp"

#include <cmath>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

namespace
{

/**
 * Return 'true' iff the multiple-choice knapsack algorithm applies to the
 * instance (see 'multiple_choice_knapsack_size').
 */
bool multiple_choice_knapsack_applies(const Instance& instance)
{
    if (instance.objective() != Objective::Knapsack
            || instance.number_of_bin_types() != 1
            || instance.number_of_bins() != 1
            || instance.item_item_minimum_spacing() != 0) {
        return false;
    }
    const BinType& bin_type = instance.bin_type(0);
    if (bin_type.maximum_weight != std::numeric_limits<Weight>::infinity()
            || !bin_type.eligibility_ids.empty()
            || bin_type.number_of_resources() == 0) {
        return false;
    }
    for (ResourceId resource_id = 0;
            resource_id < bin_type.number_of_resources();
            ++resource_id) {
        if (bin_type.resource(resource_id).item_consumptions.size() > 1)
            return false;
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        if (item_type.nesting_length != 0
                || item_type.maximum_stackability != std::numeric_limits<ItemPos>::max()
                || item_type.maximum_weight_after != std::numeric_limits<Weight>::infinity()
                || item_type.eligibility_id != -1) {
            return false;
        }
    }
    return true;
}

/**
 * Greatest common divisor of the lengths of the item types which fit in the
 * bin.
 */
Length item_lengths_gcd(const Instance& instance)
{
    const BinType& bin_type = instance.bin_type(0);
    Length gcd = 0;
    for (ItemTypeId item_type_id: bin_type.item_type_ids) {
        Length length = instance.item_type(item_type_id).length;
        if (length > bin_type.length)
            continue;
        while (length != 0) {
            Length remainder = gcd % length;
            gcd = length;
            length = remainder;
        }
    }
    return (gcd == 0)? 1: gcd;
}

/**
 * Maximum number of copies of an item type in the bin, ignoring the
 * resources.
 */
ItemPos maximum_number_of_copies(
        const Instance& instance,
        ItemTypeId item_type_id)
{
    const BinType& bin_type = instance.bin_type(0);
    const ItemType& item_type = instance.item_type(item_type_id);
    if (item_type.length == 0)
        return item_type.copies;
    return (std::min)(
            item_type.copies,
            (ItemPos)(bin_type.length / item_type.length));
}

}

Counter packingsolver::onedimensional::multiple_choice_knapsack_size(
        const Instance& instance)
{
    if (!multiple_choice_knapsack_applies(instance))
        return -1;
    const BinType& bin_type = instance.bin_type(0);
    Counter number_of_items = 0;
    for (ItemTypeId item_type_id: bin_type.item_type_ids)
        number_of_items += maximum_number_of_copies(instance, item_type_id);
    Counter capacity = bin_type.length / item_lengths_gcd(instance);
    return number_of_items * (capacity + 1);
}

MultipleChoiceKnapsackOutput packingsolver::onedimensional::multiple_choice_knapsack(
        const Instance& instance,
        const MultipleChoiceKnapsackParameters& parameters)
{
    if (!multiple_choice_knapsack_applies(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + "; "
                "the instance must have the Knapsack objective and a single bin "
                "whose resources each involve at most one item type.");
    }

    MultipleChoiceKnapsackOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    const BinType& bin_type = instance.bin_type(0);
    Length gcd = item_lengths_gcd(instance);

    // Items of the multiple-choice knapsack problem: for each item type, the
    // numbers of copies with a positive profit, with their profit.
    struct Choice
    {
        ItemTypeId item_type_id;
        ItemPos copies;
        Profit profit;
    };
    std::vector<std::vector<Choice>> groups;
    std::vector<double> resource_consumptions(bin_type.number_of_resources(), 0.0);
    for (ItemTypeId item_type_id: bin_type.item_type_ids) {
        const ItemType& item_type = instance.item_type(item_type_id);
        std::vector<Choice> group;
        for (const ItemResourceConsumption& consumption: item_type.resources[0])
            resource_consumptions[consumption.resource_id] = 0.0;
        // The penalties are charged and the hard resources are checked as in
        // 'Solution::update_indicators', copy by copy.
        Profit penalties = 0.0;
        ItemPos copies_max = maximum_number_of_copies(instance, item_type_id);
        for (ItemPos copies = 1; copies <= copies_max; ++copies) {
            bool feasible = true;
            for (const ItemResourceConsumption& consumption: item_type.resources[0]) {
                const Resource& resource = bin_type.resource(consumption.resource_id);
                const std::vector<double>& schedule = resource.item_consumptions[consumption.consumption_pos].second;
                double& resource_consumption = resource_consumptions[consumption.resource_id];
                double previous_consumption = resource_consumption;
                resource_consumption += schedule_consumption(schedule, copies - 1);
                if (strictly_greater_resource(resource_consumption, resource.capacity, resource.tolerance)) {
                    if (resource.penalize) {
                        if (!strictly_greater_resource(previous_consumption, resource.capacity, resource.tolerance))
                            penalties += resource.penalty;
                    } else {
                        feasible = false;
                    }
                }
            }
            // The resources of a bin which is infeasible for some copies
            // remain infeasible with more copies (see
            // 'Solution::update_indicators').
            if (!feasible)
                break;
            Profit profit = copies * item_type.profit - penalties;
            if (profit > 0)
                group.push_back({item_type_id, copies, profit});
        }
        if (!group.empty())
            groups.push_back(group);
    }

    // Integer profits: the profits are multiplied by the largest power of 2
    // such that the sum over the groups of their largest profit, which bounds
    // the profit of any solution, is at most 2^53, so that the integer profits
    // and their sums are exact as doubles. The multiplication by a power of 2
    // is exact, so the profits are only changed by the rounding to integers.
    Profit total_profit = 0.0;
    for (const std::vector<Choice>& group: groups) {
        Profit group_profit = 0.0;
        for (const Choice& choice: group)
            group_profit = (std::max)(group_profit, choice.profit);
        total_profit += group_profit;
    }
    double multiplier = 1.0;
    if (total_profit > 0) {
        double maximum_total_profit = 9007199254740992.0;  // 2^53
        while (multiplier * total_profit <= maximum_total_profit / 2)
            multiplier *= 2;
        while (multiplier * total_profit > maximum_total_profit)
            multiplier /= 2;
    }

    multiplechoiceknapsacksolver::InstanceBuilder mck_instance_builder;
    mck_instance_builder.set_capacity(bin_type.length / gcd);
    std::vector<const Choice*> mck2ps;
    // Sum over the groups of the largest rounding error of their items: the
    // profit of a selection differs from the one of its integer profits by at
    // most this sum.
    double rounding_error = 0.0;
    for (multiplechoiceknapsacksolver::GroupId group_id = 0;
            group_id < (multiplechoiceknapsacksolver::GroupId)groups.size();
            ++group_id) {
        double group_rounding_error = 0.0;
        for (const Choice& choice: groups[group_id]) {
            const ItemType& item_type = instance.item_type(choice.item_type_id);
            double profit = choice.profit * multiplier;
            multiplechoiceknapsacksolver::Profit mck_profit = std::llround(profit);
            group_rounding_error = (std::max)(
                    group_rounding_error,
                    std::abs((double)mck_profit - profit));
            mck_instance_builder.add_item(
                    group_id,
                    mck_profit,
                    choice.copies * (item_type.length / gcd));
            mck2ps.push_back(&choice);
        }
        rounding_error += group_rounding_error;
    }
    multiplechoiceknapsacksolver::Instance mck_instance = mck_instance_builder.build();

    // Solve.
    multiplechoiceknapsacksolver::Parameters mck_parameters;
    mck_parameters.verbosity_level = 0;
    mck_parameters.timer = parameters.timer;
    mck_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    auto mck_output = multiplechoiceknapsacksolver::dynamic_programming_bellman_array_rec(
            mck_instance,
            mck_parameters);
    // When interrupted, the dynamic programming returns without solution.
    if (mck_output.bound != mck_output.value) {
        algorithm_formatter.end();
        return output;
    }

    // Build the solution.
    SolutionBuilder solution_builder(instance);
    solution_builder.add_bin(0, 1);
    for (multiplechoiceknapsacksolver::ItemId mck_item_id = 0;
            mck_item_id < mck_instance.number_of_items();
            ++mck_item_id) {
        if (!mck_output.solution.contains_item(mck_item_id))
            continue;
        const Choice& choice = *mck2ps[mck_item_id];
        for (ItemPos copy = 0; copy < choice.copies; ++copy)
            solution_builder.add_item(0, choice.item_type_id);
    }
    Solution solution = solution_builder.build();
    algorithm_formatter.update_solution(solution, "");

    // Bound: the optimal value of the problem with integer profits plus the
    // rounding errors. It is the optimal value if the profits are exact after
    // their multiplication, for example if they are integers.
    algorithm_formatter.update_knapsack_bound(
            (mck_output.value + rounding_error) / multiplier,
            "");

    algorithm_formatter.end();
    return output;
}
