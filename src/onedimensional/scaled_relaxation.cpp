#include "onedimensional/scaled_relaxation.hpp"

#include "packingsolver/onedimensional/instance_builder.hpp"

using namespace packingsolver;
using namespace packingsolver::onedimensional;

onedimensional::Output packingsolver::onedimensional::optimize_scaled_relaxation(
        const Instance& instance,
        const OptimizeParameters& parameters,
        Length maximum_size)
{
    // With the knapsack objective, the instance is not scaled, since the
    // rounding would weaken the knapsack bound.
    if (is_knapsack(instance.objective()))
        return optimize(instance, parameters);

    Length largest_bin_length = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        largest_bin_length = (std::max)(
                largest_bin_length,
                instance.bin_type(bin_type_id).length);
    }
    Length gcd = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        Length length = instance.item_type(item_type_id).length;
        while (length != 0) {
            Length remainder = gcd % length;
            gcd = length;
            length = remainder;
        }
    }
    if (gcd == 0)
        gcd = 1;
    if (largest_bin_length / gcd <= maximum_size)
        return optimize(instance, parameters);

    // Scaling factor, a multiple of the greatest common divisor of the item
    // lengths, such that the largest scaled bin length is at most
    // 'maximum_size'.
    Length factor = gcd * ((largest_bin_length / gcd + maximum_size - 1) / maximum_size);

    // In a bin of the instance, the sum of the lengths of the items is at
    // most the length of the bin, so the sum of their scaled lengths is at
    // most the scaled length of the bin.
    InstanceBuilder scaled_instance_builder;
    scaled_instance_builder.set_objective(instance.objective());
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        BinTypeId scaled_bin_type_id = scaled_instance_builder.add_bin_type(
                (bin_type.length + factor - 1) / factor);
        scaled_instance_builder.set_bin_type_cost(scaled_bin_type_id, bin_type.cost);
        scaled_instance_builder.set_bin_type_copies(scaled_bin_type_id, bin_type.copies);
        scaled_instance_builder.set_bin_type_copies_min(scaled_bin_type_id, bin_type.copies_min);
    }
    ItemTypeId number_of_scaled_item_types = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        Length scaled_length = item_type.length / factor;
        if (scaled_length == 0)
            continue;
        ItemTypeId scaled_item_type_id = scaled_instance_builder.add_item_type(scaled_length);
        number_of_scaled_item_types++;
        scaled_instance_builder.set_item_type_profit(scaled_item_type_id, item_type.profit);
        scaled_instance_builder.set_item_type_copies(scaled_item_type_id, item_type.copies);
        scaled_instance_builder.set_item_type_copies_min(scaled_item_type_id, item_type.copies_min);
    }
    onedimensional::Output output(instance);
    if (number_of_scaled_item_types == 0)
        return output;
    Instance scaled_instance = scaled_instance_builder.build();
    onedimensional::Output scaled_output = optimize(scaled_instance, parameters);

    output.time = scaled_output.time;
    output.is_proven_infeasible = scaled_output.is_proven_infeasible;
    output.is_proven_infeasible_label = scaled_output.is_proven_infeasible_label;
    output.bin_packing_bound = scaled_output.bin_packing_bound;
    output.bin_packing_bound_label = scaled_output.bin_packing_bound_label;
    output.variable_sized_bin_packing_bound = scaled_output.variable_sized_bin_packing_bound;
    output.variable_sized_bin_packing_bound_label = scaled_output.variable_sized_bin_packing_bound_label;
    output.cutting_cost_bound = scaled_output.cutting_cost_bound;
    output.cutting_cost_bound_label = scaled_output.cutting_cost_bound_label;
    return output;
}
