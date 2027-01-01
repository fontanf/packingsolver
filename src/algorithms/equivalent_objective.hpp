/**
 * Equivalent objectives
 *
 * Some instances of the 'BinPacking' and 'VariableSizedBinPacking' objectives
 * are solved as instances of a simpler objective, with all the algorithms of
 * this objective:
 * - with a single bin, all the items must be packed in it, and all the
 *   solutions have the same value: the instance is solved as a 'Feasibility'
 *   instance;
 * - for the 'VariableSizedBinPacking' objective with a single bin type, all
 *   the bins have the same cost, and the cost of a solution is proportional to
 *   its number of bins: the instance is solved as a 'BinPacking' instance. The
 *   'BinPacking' objective has no mandatory bins: the 'copies_min' of the bin
 *   type is reached by adding empty bins to the solutions (see
 *   'add_mandatory_bins').
 *
 * This isn't the case for the objectives with leftovers: the positions of the
 * items change the leftovers.
 */

#pragma once

#include "packingsolver/algorithms/common.hpp"
#include "algorithms/mandatory_bins.hpp"

#include <algorithm>
#include <functional>

namespace packingsolver
{

/**
 * Return the objective as which an instance is solved, or the objective of
 * the instance if it isn't solved as an instance of another objective.
 */
template <typename Instance>
Objective equivalent_objective(const Instance& instance)
{
    if ((instance.objective() == Objective::BinPacking
                || instance.objective() == Objective::VariableSizedBinPacking)
            && instance.number_of_bins() == 1) {
        return Objective::Feasibility;
    }
    if (instance.objective() == Objective::VariableSizedBinPacking
            && instance.number_of_bin_types() == 1) {
        return Objective::BinPacking;
    }
    return instance.objective();
}

/**
 * Mark the instance of 'algorithm_formatter' as proven infeasible, with the
 * infeasible subset of 'output' if it has one (the item types of the
 * instances are the same).
 */
template <typename AlgorithmFormatter, typename Output>
auto update_is_proven_infeasible_from_output(
        AlgorithmFormatter& algorithm_formatter,
        const Output& output,
        int) -> decltype(output.infeasible_subset, void())
{
    algorithm_formatter.update_is_proven_infeasible(
            output.infeasible_subset,
            output.is_proven_infeasible_label);
}

template <typename AlgorithmFormatter, typename Output>
void update_is_proven_infeasible_from_output(
        AlgorithmFormatter& algorithm_formatter,
        const Output& output,
        long)
{
    algorithm_formatter.update_is_proven_infeasible(
            output.is_proven_infeasible_label);
}

/**
 * Solve an instance as an instance of its equivalent objective (see
 * 'equivalent_objective') with 'optimize', and report its solutions, its bound
 * and its infeasibility to 'algorithm_formatter'.
 *
 * Return 'false' if the instance isn't solved as an instance of another
 * objective.
 */
template <
    typename Instance,
    typename InstanceBuilder,
    typename Solution,
    typename OptimizeParameters,
    typename Output,
    typename AlgorithmFormatter>
bool optimize_equivalent_objective(
        const Instance& instance,
        const OptimizeParameters& parameters,
        AlgorithmFormatter& algorithm_formatter,
        const std::function<Output(const Instance&, const OptimizeParameters&)>& optimize)
{
    Objective objective = equivalent_objective(instance);
    if (objective == instance.objective())
        return false;

    // A single bin, or a single bin type.
    BinTypeId bin_type_id = instance.bin_type_id(0);
    const auto& bin_type = instance.bin_type(bin_type_id);

    InstanceBuilder equivalent_instance_builder;
    equivalent_instance_builder.set_objective(objective);
    equivalent_instance_builder.set_parameters(instance.parameters());
    equivalent_instance_builder.set_original_instance(instance);
    BinTypeId equivalent_bin_type_id = equivalent_instance_builder.add_bin_type_from_original_instance(bin_type_id);
    if (objective == Objective::Feasibility)
        equivalent_instance_builder.set_bin_type_copies(equivalent_bin_type_id, 1);
    equivalent_instance_builder.set_bin_type_copies_min(equivalent_bin_type_id, 0);
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        equivalent_instance_builder.add_item_type_from_original_instance(item_type_id);
    }
    const Instance equivalent_instance = equivalent_instance_builder.build();

    auto report_equivalent_output = [&instance, objective, bin_type_id, &bin_type, &algorithm_formatter](
            const Output& equivalent_output)
        {
            // Only the solutions with all the items are solutions of the
            // original instance.
            const Solution& equivalent_solution = equivalent_output.solution_pool.best();
            if (equivalent_solution.number_of_bins() > 0
                    && equivalent_solution.full()) {
                Solution solution(instance);
                for (BinPos bin_pos = 0;
                        bin_pos < equivalent_solution.number_of_different_bins();
                        ++bin_pos) {
                    solution.append_bin(
                            equivalent_solution,
                            bin_pos,
                            equivalent_solution.bin(bin_pos).copies,
                            {bin_type_id});
                }
                algorithm_formatter.update_solution(
                        add_mandatory_bins(solution),
                        equivalent_output.solution_pool.best_label());
            }
            // The bins used are at least the bins of the bin packing bound,
            // and the mandatory bins.
            if (objective == Objective::BinPacking
                    && equivalent_output.bin_packing_bound > 0) {
                algorithm_formatter.update_variable_sized_bin_packing_bound(
                        bin_type.cost * (std::max)(
                            equivalent_output.bin_packing_bound,
                            bin_type.copies_min),
                        equivalent_output.bin_packing_bound_label);
            }
            if (equivalent_output.is_proven_infeasible) {
                update_is_proven_infeasible_from_output(
                        algorithm_formatter,
                        equivalent_output,
                        0);
            }
        };

    OptimizeParameters equivalent_parameters = parameters;
    equivalent_parameters.verbosity_level = 0;
    // Monitored by the calling 'optimize', which stops it through the end
    // boolean.
    equivalent_parameters.memory_limit_megabytes = 0;
    equivalent_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    equivalent_parameters.new_solution_callback = report_equivalent_output;
    const Output equivalent_output = optimize(equivalent_instance, equivalent_parameters);
    // Some sub-solves never call 'new_solution_callback'.
    report_equivalent_output(equivalent_output);
    return true;
}

}
