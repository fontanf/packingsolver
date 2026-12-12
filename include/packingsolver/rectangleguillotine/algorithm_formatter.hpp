#pragma once

#include <atomic>

#include "packingsolver/rectangleguillotine/optimize.hpp"

#include <mutex>

namespace packingsolver
{
namespace rectangleguillotine
{

class AlgorithmFormatter
{

public:

    /** Constructor. */
    AlgorithmFormatter(
            const Instance& instance,
            const packingsolver::Parameters<Instance, Solution, Output>& parameters,
            Output& output):
        instance_(instance),
        parameters_(parameters),
        output_(output),
        os_(parameters.create_os())
    {
        if (output_.is_proven_optimal())
            end_ = true;
    }

    /** Print the header. */
    void start();

    /** Print the header. */
    void print_header();

    /** Print current state. */
    void print(
            const std::string& s);

    /** Update the solution. */
    void update_solution(
            const Solution& solution,
            const std::string& s);

    /** Mark the instance as proven infeasible. */
    void update_is_proven_infeasible(
            const std::string& s);

    /** Update the knapsack bound. */
    void update_knapsack_bound(
            Profit profit,
            const std::string& s);

    /** Update the bin packing bound. */
    void update_bin_packing_bound(
            BinPos number_of_bins,
            const std::string& s);

    /**
     * Update the bound on the cutting cost, for the
     * 'VariableSizedBinPackingCuttingCost' objective (not supported yet by
     * this problem type).
     */
    void update_cutting_cost_bound(
            Profit cutting_cost,
            const std::string& s);

    /** Update the bin packing bound. */
    void update_variable_sized_bin_packing_bound(
            Profit cost,
            const std::string& s);

    /** Update the open dimension X bound. */
    void update_open_dimension_x_bound(
            Length width,
            const std::string& s);

    /** Update the open dimension Y bound. */
    void update_open_dimension_y_bound(
            Length height,
            const std::string& s);

    /**
     * Update all applicable bounds from another output, prefixing the
     * labels of its bounds with 's' (see 'prefix_label').
     */
    void update_bounds(
            const Output& output,
            const std::string& s = "");

    /** Method to call at the end of the algorithm. */
    void end();

    /** Get end boolean. */
    std::atomic<bool>& end_boolean() { return end_; };

    const Output& output() const { return output_; }

    /**
     * Get the profit of the best solution, which may be updated by other
     * threads.
     */
    Profit best_solution_profit();

private:

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    const packingsolver::Parameters<Instance, Solution, Output>& parameters_;

    /** Output. */
    Output& output_;

    /** Output stream. */
    std::unique_ptr<optimizationtools::ComposeStream> os_;

    /** End boolean. */
    /**
     * Set to 'true' when the algorithms need to end. It may be read by other
     * threads than the one setting it (see 'optimizationtools::Timer::
     * add_end_boolean').
     */
    std::atomic<bool> end_{false};

    /** Mutex. */
    std::mutex mutex_;

};

}
}
