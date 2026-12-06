#pragma once

#include "packingsolver/algorithms/common.hpp"

#include <vector>

namespace packingsolver
{
namespace core
{

/**
 * Shared reoptimize post-process engine.
 *
 * The reoptimize loop of 'box', 'boxstacks', 'rectangle' and 'irregular' is
 * the same mechanism. Only two points differ, and the family policy provides
 * them:
 *
 *   struct Family {
 *       using Instance = ...;
 *       using Solution = ...;
 *       using Output = ...;
 *       using OptimizeParameters = ...;
 *       using InstanceBuilder = ...;
 *       using GroupIdenticalBinsOutput = ...;
 *
 *       // True if the bin has nothing to re-optimize.
 *       static bool bin_is_empty(const ...::SolutionBin& bin);
 *       // Number of copies of each item type in the bin.
 *       static std::vector<ItemPos> bin_item_copies(
 *               const ...::SolutionBin& bin,
 *               ItemTypeId number_of_item_types);
 *       static Output optimize(
 *               const Instance& instance,
 *               const OptimizeParameters& parameters);
 *   };
 */

/** Group the identical bins of a solution. */
template <typename Family>
typename Family::GroupIdenticalBinsOutput group_identical_bins(
        const typename Family::Solution& solution)
{
    typename Family::GroupIdenticalBinsOutput output(solution.instance());
    typename Family::Solution grouped_solution = packingsolver::group_identical_bins(solution);
    output.solution_pool.add(grouped_solution);
    return output;
}

/**
 * Re-optimize the bin at 'bin_pos' as a bin packing with leftovers
 * sub-instance, and keep the best solution found.
 */
template <typename Family>
typename Family::Solution reoptimize_bin_leftovers(
        const typename Family::Solution& solution,
        BinPos bin_pos,
        const typename Family::OptimizeParameters& parameters)
{
    using Instance = typename Family::Instance;
    using Solution = typename Family::Solution;
    using Output = typename Family::Output;
    using OptimizeParameters = typename Family::OptimizeParameters;
    using InstanceBuilder = typename Family::InstanceBuilder;

    const Instance& instance = solution.instance();

    InstanceBuilder bin_instance_builder;
    bin_instance_builder.set_objective(Objective::BinPackingWithLeftovers);
    bin_instance_builder.set_parameters(instance.parameters());
    bin_instance_builder.set_original_instance(instance);

    // Add bin types.
    const auto& bin = solution.bin(bin_pos);
    // An empty bin has nothing to re-optimize: its sub-instance would have no
    // items, and its solution no bin.
    if (Family::bin_is_empty(bin))
        return solution;
    BinTypeId bin_type_id = bin_instance_builder.add_bin_type_from_original_instance(bin.bin_type_id);
    bin_instance_builder.set_bin_type_copies(bin_type_id, 1);
    bin_instance_builder.set_bin_type_copies_min(bin_type_id, 0);

    // Add item types.
    std::vector<ItemPos> bin_item_copies = Family::bin_item_copies(
            bin,
            instance.number_of_item_types());

    std::vector<ItemTypeId> bin_to_orig;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (bin_item_copies[item_type_id] > 0) {
            ItemTypeId sub_item_type_id = bin_instance_builder.add_item_type_from_original_instance(item_type_id);
            bin_instance_builder.set_item_type_copies(sub_item_type_id, bin_item_copies[item_type_id]);
            bin_to_orig.push_back(item_type_id);
        }
    }

    // Build instance.
    Instance bin_instance = bin_instance_builder.build();

    // Retrieve a solution: the bins of 'solution', the bin at 'bin_pos' being
    // replaced by a solution of the sub-instance.
    auto retrieve_solution = [&instance, &solution, &bin, bin_pos, &bin_to_orig](
            const Solution& bin_solution)
    {
        Solution new_solution(instance);
        for (BinPos pos = 0;
                pos < solution.number_of_different_bins();
                ++pos) {
            if (pos == bin_pos) {
                new_solution.append_bin(
                        bin_solution,
                        0,
                        bin.copies,
                        {bin.bin_type_id},
                        bin_to_orig);
            } else {
                new_solution.append_bin(solution, pos, solution.bin(pos).copies);
            }
        }
        return new_solution;
    };

    // Solve instance.
    OptimizeParameters bin_parameters = parameters;
    bin_parameters.messages_to_stdout = false;
    bin_parameters.messages_path = "";
    bin_parameters.messages_streams.clear();
    bin_parameters.write_json_output = false;
    // The solutions found during the re-optimization, reported as solutions
    // of the instance.
    bin_parameters.new_solution_callback = [&parameters, &instance, &retrieve_solution](
            const Output& bin_output)
    {
        const Solution& bin_solution = bin_output.solution_pool.best();
        if (!bin_solution.feasible() || !bin_solution.full())
            return;
        Output output(instance);
        output.solution_pool.add(retrieve_solution(bin_solution));
        output.time = bin_output.time;
        parameters.new_solution_callback(output);
    };
    bin_parameters.verbosity_level = 0;
    // The sub-instance has a single bin: its post-process would re-optimize
    // this same bin again.
    bin_parameters.post_process = false;
    auto bin_output = Family::optimize(bin_instance, bin_parameters);
    const Solution& bin_solution = bin_output.solution_pool.best();
    if (!bin_solution.feasible() || !bin_solution.full())
        return solution;

    return retrieve_solution(bin_solution);
}

/**
 * Re-optimize each of the first 'number_of_bins' bins of a solution, and keep
 * a re-optimized bin if its leftovers are better.
 */
template <typename Family>
typename Family::Solution reoptimize_bins_leftovers(
        const typename Family::Solution& solution,
        BinPos number_of_bins,
        const typename Family::OptimizeParameters& parameters)
{
    using Output = typename Family::Output;
    using OptimizeParameters = typename Family::OptimizeParameters;

    // The solutions found while re-optimizing a bin are not reported: they
    // may be worse than the solution with the bins re-optimized before.
    OptimizeParameters bin_parameters = parameters;
    bin_parameters.new_solution_callback = [](const Output&) { };
    typename Family::Solution new_solution = solution;
    for (BinPos bin_pos = 0;
            bin_pos < number_of_bins;
            ++bin_pos) {
        if (parameters.timer.needs_to_end())
            break;
        typename Family::Solution bin_solution = reoptimize_bin_leftovers<Family>(
                new_solution,
                bin_pos,
                bin_parameters);
        // Only the bin at 'bin_pos' differs: the comparison is on its leftover
        // value, then on its staircase leftover value.
        if (!(bin_solution < new_solution)
                && bin_solution.leftovers_better(new_solution)) {
            new_solution = bin_solution;
        }
    }
    return new_solution;
}

/** Re-optimize every bin but the last one. */
template <typename Family>
typename Family::Solution reoptimize_non_last_bins_leftovers(
        const typename Family::Solution& solution,
        const typename Family::OptimizeParameters& parameters)
{
    return reoptimize_bins_leftovers<Family>(
            solution,
            solution.number_of_different_bins() - 1,
            parameters);
}

/** Re-optimize every bin. */
template <typename Family>
typename Family::Solution reoptimize_all_bins_leftovers(
        const typename Family::Solution& solution,
        const typename Family::OptimizeParameters& parameters)
{
    return reoptimize_bins_leftovers<Family>(
            solution,
            solution.number_of_different_bins(),
            parameters);
}

}  // namespace core
}  // namespace packingsolver
