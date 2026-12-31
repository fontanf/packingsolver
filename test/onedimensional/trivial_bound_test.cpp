#include "onedimensional/trivial_bound.hpp"

#include "packingsolver/onedimensional/instance_builder.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

namespace
{

struct TrivialBoundTestParams
{
    Objective objective;
    std::vector<std::pair<Length, BinPos>> bin_types;
    std::vector<std::pair<Length, ItemPos>> item_types;
    bool expected_is_proven_infeasible;
};

class OneDimensionalTrivialBoundTest: public testing::TestWithParam<TrivialBoundTestParams> { };

}

TEST_P(OneDimensionalTrivialBoundTest, OneDimensionalTrivialBound)
{
    TrivialBoundTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.set_objective(test_params.objective);
    for (const auto& bin_type: test_params.bin_types) {
        BinTypeId bin_type_id = instance_builder.add_bin_type(bin_type.first);
        instance_builder.set_bin_type_copies(bin_type_id, bin_type.second);
    }
    for (const auto& item_type: test_params.item_types) {
        ItemTypeId item_type_id = instance_builder.add_item_type(item_type.first);
        instance_builder.set_item_type_copies(item_type_id, item_type.second);
    }
    Instance instance = instance_builder.build();

    TrivialBoundParameters parameters;
    parameters.verbosity_level = 0;
    parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    onedimensional::Output output = trivial_bound(instance, parameters);
    EXPECT_EQ(output.is_proven_infeasible, test_params.expected_is_proven_infeasible);
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalTrivialBoundTest,
        testing::ValuesIn(std::vector<TrivialBoundTestParams>{
            // The total length of the items exceeds the one of the bins.
            {Objective::Feasibility, {{100, 1}}, {{25, 3}, {25, 2}}, true},
            {Objective::BinPacking, {{100, 2}}, {{50, 5}}, true},
            {Objective::VariableSizedBinPacking, {{100, 1}, {50, 1}}, {{40, 4}}, true},
            // The items fill the bins exactly.
            {Objective::Feasibility, {{100, 1}}, {{25, 2}, {25, 2}}, false},
            {Objective::BinPacking, {{100, 2}}, {{50, 4}}, false},
            // An item doesn't fit in any bin.
            {Objective::Feasibility, {{100, 3}}, {{101, 1}}, true},
            // The items are optional.
            {Objective::Knapsack, {{100, 1}}, {{50, 5}}, false},
        }));
