#include "packingsolver/algorithms/common.hpp"

#include <gtest/gtest.h>

#include <iomanip>

using namespace packingsolver;

struct PowerOfTwoTestParams
{
    double value;
    double expected_largest_power_of_two_lesser_or_equal;
    double expected_smallest_power_of_two_greater_or_equal;
};

void PrintTo(const PowerOfTwoTestParams& params, std::ostream* os)
{
    *os << "value " << params.value << "\n";
    *os << "expected_largest_power_of_two_lesser_or_equal " << params.expected_largest_power_of_two_lesser_or_equal << "\n";
    *os << "expected_smallest_power_of_two_greater_or_equal " << params.expected_smallest_power_of_two_greater_or_equal << "\n";
}

class PowerOfTwoTest: public testing::TestWithParam<PowerOfTwoTestParams> { };

TEST_P(PowerOfTwoTest, PowerOfTwo)
{
    PowerOfTwoTestParams test_params = GetParam();
    PrintTo(test_params, &std::cout);
    // Powers of two are exact in floating-point arithmetic.
    EXPECT_EQ(
            largest_power_of_two_lesser_or_equal(test_params.value),
            test_params.expected_largest_power_of_two_lesser_or_equal);
    EXPECT_EQ(
            smallest_power_of_two_greater_or_equal(test_params.value),
            test_params.expected_smallest_power_of_two_greater_or_equal);
    // The helpers are also called with integer lengths.
    if (test_params.value >= 1 && test_params.value == (Length)test_params.value) {
        Length length = (Length)test_params.value;
        EXPECT_EQ(
                largest_power_of_two_lesser_or_equal(length),
                test_params.expected_largest_power_of_two_lesser_or_equal);
        EXPECT_EQ(
                smallest_power_of_two_greater_or_equal(length),
                test_params.expected_smallest_power_of_two_greater_or_equal);
    }
}

INSTANTIATE_TEST_SUITE_P(
        Algorithms,
        PowerOfTwoTest,
        testing::ValuesIn(std::vector<PowerOfTwoTestParams>{
            // No power of two is lower than or equal to a value lower than
            // or equal to 0: 1, a neutral scaling factor.
            {0, 1, 1},
            {-3, 1, 1},
            {0.25, 0.25, 0.25},
            {0.3, 0.25, 0.5},
            {0.5, 0.5, 0.5},
            {0.75, 0.5, 1},
            {1, 1, 1},
            {3, 2, 4},
            {4, 4, 4},
            {5, 4, 8},
            {1000, 512, 1024},
            {1024, 1024, 1024},
        }),
        [](const testing::TestParamInfo<PowerOfTwoTest::ParamType>& info) {
            return std::to_string(info.index);
        });

struct CuttingCostComparisonTestParams
{
    double bin_cost_1;
    double pattern_cost_1;
    double bin_cost_2;
    double pattern_cost_2;
    bool expected_1_strictly_lesser;
    bool expected_2_strictly_lesser;
};

void PrintTo(const CuttingCostComparisonTestParams& params, std::ostream* os)
{
    *os << std::setprecision(17);
    *os << "bin_cost_1 " << params.bin_cost_1 << "\n";
    *os << "pattern_cost_1 " << params.pattern_cost_1 << "\n";
    *os << "bin_cost_2 " << params.bin_cost_2 << "\n";
    *os << "pattern_cost_2 " << params.pattern_cost_2 << "\n";
    *os << "expected_1_strictly_lesser " << params.expected_1_strictly_lesser << "\n";
    *os << "expected_2_strictly_lesser " << params.expected_2_strictly_lesser << "\n";
}

class CuttingCostComparisonTest: public testing::TestWithParam<CuttingCostComparisonTestParams> { };

TEST_P(CuttingCostComparisonTest, CuttingCostComparison)
{
    CuttingCostComparisonTestParams test_params = GetParam();
    PrintTo(test_params, &std::cout);
    EXPECT_EQ(
            strictly_lesser_cutting_cost(
                test_params.bin_cost_1,
                test_params.pattern_cost_1,
                test_params.bin_cost_2,
                test_params.pattern_cost_2),
            test_params.expected_1_strictly_lesser);
    EXPECT_EQ(
            strictly_lesser_cutting_cost(
                test_params.bin_cost_2,
                test_params.pattern_cost_2,
                test_params.bin_cost_1,
                test_params.pattern_cost_1),
            test_params.expected_2_strictly_lesser);
}

// The costs of the bins are the ones of the instance 'type18/TEST3' of the
// pattern minimization CUTGEN1 instances: 1970 bins of cost 1978, and patterns
// of cost 1.
INSTANTIATE_TEST_SUITE_P(
        Algorithms,
        CuttingCostComparisonTest,
        testing::ValuesIn(std::vector<CuttingCostComparisonTestParams>{
            // Same bins, 3 patterns fewer: the relative gap on the cutting
            // cost is lower than 1e-6, but not the one on the patterns.
            {3896660, 39, 3896660, 42, true, false},
            // Same bins and patterns.
            {3896660, 39, 3896660, 39, false, false},
            // Same bins, up to the floating-point errors.
            {3896660, 39, 3896660 + 1e-7, 39, false, false},
            {3896660, 39, 3896660 + 1e-7, 40, true, false},
            // Same patterns, one bin fewer.
            {3896660, 39, 3898638, 39, true, false},
            // One bin fewer and 10 patterns more.
            {3896660, 49, 3898638, 39, true, false},
            // No pattern cost.
            {3896660, 0, 3898638, 0, true, false},
            {3896660, 0, 3896660, 0, false, false},
        }),
        [](const testing::TestParamInfo<CuttingCostComparisonTest::ParamType>& info) {
            return std::to_string(info.index);
        });

struct CuttingCostBoundReachedTestParams
{
    double cutting_cost_bound;
    double bin_cost;
    double pattern_cost;
    bool expected_reached;
};

void PrintTo(const CuttingCostBoundReachedTestParams& params, std::ostream* os)
{
    *os << std::setprecision(17);
    *os << "cutting_cost_bound " << params.cutting_cost_bound << "\n";
    *os << "bin_cost " << params.bin_cost << "\n";
    *os << "pattern_cost " << params.pattern_cost << "\n";
    *os << "expected_reached " << params.expected_reached << "\n";
}

class CuttingCostBoundReachedTest: public testing::TestWithParam<CuttingCostBoundReachedTestParams> { };

TEST_P(CuttingCostBoundReachedTest, CuttingCostBoundReached)
{
    CuttingCostBoundReachedTestParams test_params = GetParam();
    PrintTo(test_params, &std::cout);
    EXPECT_EQ(
            cutting_cost_bound_reached(
                test_params.cutting_cost_bound,
                test_params.bin_cost,
                test_params.pattern_cost),
            test_params.expected_reached);
}

INSTANTIATE_TEST_SUITE_P(
        Algorithms,
        CuttingCostBoundReachedTest,
        testing::ValuesIn(std::vector<CuttingCostBoundReachedTestParams>{
            // The bound of 'type18/TEST3': 1970 bins and 20 patterns.
            {3896680, 3896660, 20, true},
            {3896680 - 1e-7, 3896660, 20, true},
            // One pattern more than the bound: the relative gap on the
            // cutting cost is lower than 1e-6, but not the one on the
            // patterns.
            {3896680, 3896660, 21, false},
            // The bound is lower than the cost of the bins.
            {3894682, 3896660, 20, false},
            // No pattern cost.
            {3896660, 3896660, 0, true},
            {3894682, 3896660, 0, false},
        }),
        [](const testing::TestParamInfo<CuttingCostBoundReachedTest::ParamType>& info) {
            return std::to_string(info.index);
        });
