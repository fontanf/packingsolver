#pragma once

#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "rectangleguillotine/block.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

struct BlockGenerationOutput: Output
{
    BlockGenerationOutput(const Instance& instance):
        Output(instance) { }

    /** Blocks generated, for each bin type. */
    std::vector<std::vector<Block>> blocks;

    /**
     * Number of combinations considered (see 'BlockGenerationParameters::
     * maximum_number_of_combinations').
     */
    Counter number_of_combinations = 0;
};

struct BlockGenerationParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /**
     * Maximum number of blocks generated for each bin type. It also bounds
     * the size of the list of the blocks to process.
     */
    ItemPos maximum_number_of_blocks = 10000;

    /**
     * Maximum number of combinations considered for each bin type (if
     * negative: no maximum): the pairs of a block removed from the list and
     * of a block already generated which fits next to it in the bin. It
     * measures the work of the generation.
     */
    Counter maximum_number_of_combinations = -1;

    /**
     * For the 'Knapsack' objective, stop the generation as soon as a block
     * which fits in the bin reaches the knapsack goal (see
     * 'Instance::knapsack_goal').
     */
    bool stop_at_knapsack_goal = false;

    /**
     * For the 'Knapsack' objective with a single bin, report the best block
     * which fits in the bin as a solution each time it improves. Only the
     * blocks are needed by 'Instance::get_blocks', which doesn't.
     */
    bool report_solutions = true;
};

/**
 * Generate the guillotine blocks of each bin type of an instance: the blocks
 * of the tree search with maximal spaces (see 'Instance::get_blocks').
 *
 * The list of the blocks to process starts with the simple blocks (see
 * 'compute_simple_blocks'). The blocks are removed from it by decreasing
 * profit per unit of area, the blocks of a single item first; each one is
 * combined with the blocks already generated which fit next to it in the
 * bin, and the combinations are added to the list.
 *
 * Each block is a pattern. For the 'Knapsack' objective with a single bin,
 * the best block which fits in the bin is the solution (see
 * 'BlockGenerationParameters::report_solutions').
 *
 * If the timer needs to end, the generation stops and the blocks returned
 * are incomplete.
 */
const BlockGenerationOutput block_generation(
        const Instance& instance,
        const BlockGenerationParameters& parameters = {});

}
}
