#include "onedimensional/scaled_relaxation.hpp"

#include "packingsolver/onedimensional/instance_builder.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

namespace
{

struct ScaledRelaxationTestParams
{
    Objective objective;
    /** Length, copies and cost of each bin type. */
    std::vector<std::tuple<Length, BinPos, Profit>> bin_types;
    /** Length, copies and profit of each item type. */
    std::vector<std::tuple<Length, ItemPos, Profit>> item_types;
    bool expected_is_proven_infeasible;
    /** Expected bound for the objective. */
    double expected_bound;
};

class OneDimensionalScaledRelaxationTest: public testing::TestWithParam<ScaledRelaxationTestParams> { };

}

TEST_P(OneDimensionalScaledRelaxationTest, OneDimensionalScaledRelaxation)
{
    ScaledRelaxationTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.set_objective(test_params.objective);
    for (const auto& bin_type: test_params.bin_types) {
        BinTypeId bin_type_id = instance_builder.add_bin_type(std::get<0>(bin_type));
        instance_builder.set_bin_type_copies(bin_type_id, std::get<1>(bin_type));
        instance_builder.set_bin_type_cost(bin_type_id, std::get<2>(bin_type));
    }
    for (const auto& item_type: test_params.item_types) {
        ItemTypeId item_type_id = instance_builder.add_item_type(std::get<0>(item_type));
        instance_builder.set_item_type_copies(item_type_id, std::get<1>(item_type));
        instance_builder.set_item_type_profit(item_type_id, std::get<2>(item_type));
    }
    Instance instance = instance_builder.build();

    OptimizeParameters parameters;
    parameters.verbosity_level = 0;
    parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    onedimensional::Output output = optimize_scaled_relaxation(instance, parameters);
    EXPECT_EQ(output.is_proven_infeasible, test_params.expected_is_proven_infeasible);
    if (test_params.expected_is_proven_infeasible)
        return;
    switch (test_params.objective) {
    case Objective::Knapsack: {
        EXPECT_DOUBLE_EQ(output.knapsack_bound, test_params.expected_bound);
        break;
    } case Objective::BinPacking: {
        EXPECT_EQ(output.bin_packing_bound, test_params.expected_bound);
        break;
    } case Objective::VariableSizedBinPacking: {
        EXPECT_DOUBLE_EQ(output.variable_sized_bin_packing_bound, test_params.expected_bound);
        break;
    } default: {
        break;
    }
    }
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalScaledRelaxationTest,
        testing::ValuesIn(std::vector<ScaledRelaxationTestParams>{
            // Small lengths: the instance is not scaled.
            {Objective::BinPacking, {{100, 10, 1}}, {{40, 5, 40}}, false, 3},
            // Large lengths: the lengths are divided by 62. As before the
            // scaling, a bin of length 1000000 holds 3 items of length 300001
            // and a bin of length 500000 holds 1, so the optimal cost is
            // 10 + 2 * 4.
            {Objective::VariableSizedBinPacking, {{1000000, 2, 10}, {500000, 2, 4}}, {{300001, 5, 1}}, false, 18},
            {Objective::BinPacking, {{1000000, 10, 1}}, {{300001, 7, 1}}, false, 3},
            // With the knapsack objective, the instance is not scaled, so the
            // items of length 10 are kept.
            {Objective::Knapsack, {{1000000, 1, 1}}, {{10, 3, 5}, {600000, 2, 100}}, false, 115},
            // Scaled by 62, 3 items of length 333334 would fit in the bin.
            {Objective::Knapsack, {{1000000, 1, 1}}, {{333334, 3, 1}}, false, 2},
            // The scaled relaxation is still proven infeasible.
            {Objective::Feasibility, {{1000000, 1, 1}}, {{400000, 3, 1}}, true, 0},
        }));
