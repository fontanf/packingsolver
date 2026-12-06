#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>

#include <iostream>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

TEST(OneDimensional, AlgorithmFormatterOutput)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::BinPacking);
    ItemTypeId item_type_id = instance_builder.add_item_type(4);
    instance_builder.set_item_type_copies(item_type_id, 1);
    BinTypeId bin_type_id = instance_builder.add_bin_type(10);
    instance_builder.set_bin_type_copies(bin_type_id, 1);
    const Instance instance = instance_builder.build();

    packingsolver::Parameters<Instance, Solution, packingsolver::onedimensional::Output> parameters;
    parameters.verbosity_level = 1;
    packingsolver::onedimensional::Output output(instance);

    SolutionBuilder solution_builder(instance);
    solution_builder.add_bin(0, 1);
    const Solution solution = solution_builder.build();

    std::ostringstream captured;
    std::streambuf* previous = std::cout.rdbuf(captured.rdbuf());
    {
        AlgorithmFormatter formatter(instance, parameters, output);
        formatter.start();
        formatter.print_header();
        formatter.update_solution(solution, "characterization");
        formatter.end();
    }
    std::cout.rdbuf(previous);

    const std::string text = captured.str();
    EXPECT_NE(text.find("PackingSolver"), std::string::npos);
    EXPECT_NE(text.find("Problem type"), std::string::npos);
    EXPECT_NE(text.find("Instance"), std::string::npos);
    EXPECT_NE(text.find("Time"), std::string::npos);
    EXPECT_NE(text.find("Bins"), std::string::npos);
    EXPECT_NE(text.find("Comment"), std::string::npos);
}

TEST(OneDimensional, AlgorithmFormatterCuttingCostBound)
{
    // The shared formatter routes the reported bounds by objective. The
    // cutting cost bound is specific to onedimensional and stays here.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::VariableSizedBinPackingCuttingCost);
    ItemTypeId item_type_id = instance_builder.add_item_type(4);
    instance_builder.set_item_type_copies(item_type_id, 1);
    BinTypeId bin_type_id = instance_builder.add_bin_type(10);
    instance_builder.set_bin_type_copies(bin_type_id, 1);
    instance_builder.set_bin_type_cost(bin_type_id, 1);
    instance_builder.set_bin_type_pattern_cost(bin_type_id, 1);
    const Instance instance = instance_builder.build();

    packingsolver::Parameters<Instance, Solution, packingsolver::onedimensional::Output> parameters;
    parameters.verbosity_level = 0;
    packingsolver::onedimensional::Output current(instance);
    AlgorithmFormatter formatter(instance, parameters, current);

    packingsolver::onedimensional::Output reported(instance);
    reported.cutting_cost_bound = 5;
    formatter.update_bounds(reported);

    EXPECT_DOUBLE_EQ(current.cutting_cost_bound, 5);
}
