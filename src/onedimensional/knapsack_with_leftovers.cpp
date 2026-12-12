#include "onedimensional/knapsack_with_leftovers.hpp"

#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"

using namespace packingsolver;
using namespace packingsolver::onedimensional;

KnapsackWithLeftoversOutput packingsolver::onedimensional::knapsack_with_leftovers(
        const Instance& instance,
        const KnapsackWithLeftoversParameters& parameters)
{
    if (instance.number_of_bins() != 1
            || instance.objective() != Objective::KnapsackWithLeftovers) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + "; "
                "the instance must have a single bin and the KnapsackWithLeftovers objective.");
    }

    KnapsackWithLeftoversOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (instance.number_of_item_types() == 0) {
        algorithm_formatter.end();
        return output;
    }

    const BinType& bin_type = instance.bin_type(0);
    auto leftover_refund = [&instance](Length end)
    {
        return instance.leftover_refund(0, instance.leftover_value(0, end));
    };
    // A solution packing at least one item uses at least the length of the
    // smallest item, so its refund is at most 'largest_refund'.
    Length smallest_item_length = bin_type.length;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        smallest_item_length = (std::min)(
                smallest_item_length,
                instance.item_type(item_type_id).length);
    }
    Profit largest_refund = leftover_refund(smallest_item_length);

    // Bound on the value of the solutions.
    Profit value_bound = -std::numeric_limits<Profit>::infinity();
    Profit best_value = -std::numeric_limits<Profit>::infinity();
    Length length = bin_type.length;
    for (;;) {
        // Build the knapsack instance with a bin of length 'length'.
        InstanceBuilder kp_instance_builder;
        kp_instance_builder.set_objective(Objective::Knapsack);
        kp_instance_builder.set_parameters(instance.parameters());
        kp_instance_builder.set_original_instance(instance);
        BinTypeId kp_bin_type_id = kp_instance_builder.add_bin_type_from_original_instance(0);
        kp_instance_builder.crop_bin_type(kp_bin_type_id, length);
        kp_instance_builder.set_bin_type_copies(kp_bin_type_id, 1);
        kp_instance_builder.set_bin_type_copies_min(kp_bin_type_id, 0);
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            kp_instance_builder.add_item_type_from_original_instance(item_type_id);
        }
        Instance kp_instance = kp_instance_builder.build();

        // Solve the knapsack instance.
        OptimizeParameters kp_parameters = parameters.knapsack_parameters;
        kp_parameters.verbosity_level = 0;
        kp_parameters.timer = parameters.timer;
        kp_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
        auto kp_output = optimize(kp_instance, kp_parameters);
        output.number_of_knapsack_solves++;
        // Bound on the profit of the solutions using at most 'length'.
        Profit profit_bound = kp_output.knapsack_bound;
        const Solution& kp_solution = kp_output.solution_pool.best();
        if (parameters.timer.needs_to_end()
                || algorithm_formatter.end_boolean()
                || kp_solution.number_of_items() == 0) {
            value_bound = (std::max)(value_bound, profit_bound + largest_refund);
            break;
        }

        // Update the best solution.
        Solution solution(instance);
        solution.append_bin(kp_solution, 0, 1, {0});
        std::stringstream ss;
        ss << "length " << length;
        algorithm_formatter.update_solution(solution, ss.str());
        best_value = (std::max)(best_value, solution.profit_with_leftovers());

        // The solutions using between 'end' and 'length' have a profit of at
        // most 'profit_bound' and a refund of at most the one of the
        // solution.
        Length end = kp_solution.bin(0).end;
        value_bound = (std::max)(value_bound, profit_bound + leftover_refund(end));

        // The solutions using less than 'end' have a profit of at most
        // 'profit_bound' and a refund of at most 'largest_refund'.
        if (end <= smallest_item_length)
            break;
        if (!strictly_greater_profit(
                    profit_bound + largest_refund,
                    (std::max)(best_value, instance.knapsack_cutoff()))
                || !strictly_lesser_profit(best_value, instance.knapsack_goal())) {
            value_bound = (std::max)(value_bound, profit_bound + largest_refund);
            break;
        }
        length = end - 1;
    }

    if (std::isfinite(value_bound))
        algorithm_formatter.update_knapsack_bound(value_bound, "");
    algorithm_formatter.end();
    return output;
}
