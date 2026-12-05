#pragma once

#include <atomic>
#include <memory>

#include "packingsolver/onedimensional/optimize.hpp"

namespace packingsolver
{
namespace onedimensional
{

class AlgorithmFormatter
{

public:

    /** Constructor. */
    AlgorithmFormatter(
            const Instance& instance,
            const packingsolver::Parameters<Instance, Solution, Output>& parameters,
            Output& output);

    /** Destructor. */
    ~AlgorithmFormatter();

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
    void update_is_proven_infeasible();

    /** Update the knapsack bound. */
    void update_knapsack_bound(
            Profit profit);

    /** Update the bin packing bound. */
    void update_bin_packing_bound(
            BinPos number_of_bins);

    /**
     * Update the bound on the cutting cost, for the
     * 'VariableSizedBinPackingCuttingCost' objective (see
     * 'Output::cutting_cost_bound').
     */
    void update_cutting_cost_bound(
            Profit cutting_cost);

    /** Update the bin packing bound. */
    void update_variable_sized_bin_packing_bound(
            Profit cost);

    /** Update all applicable bounds from another output. */
    void update_bounds(
            const Output& output);

    /** Method to call at the end of the algorithm. */
    void end();

    /** Get end boolean. */
    std::atomic<bool>& end_boolean();

private:

    struct Impl;
    std::unique_ptr<Impl> impl_;

};

}
}
