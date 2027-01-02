#include "packingsolver/onedimensional/instance_builder.hpp"
#include "onedimensional/multiple_choice_knapsack.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::onedimensional;
namespace fs = boost::filesystem;

struct OneDimensionalMultipleChoiceKnapsackTestParams
{
    fs::path instance_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalMultipleChoiceKnapsackTestParams& test_params)
{
    os << test_params.instance_path;
    return os;
}

class OneDimensionalMultipleChoiceKnapsackTest: public testing::TestWithParam<OneDimensionalMultipleChoiceKnapsackTestParams> { };

TEST_P(OneDimensionalMultipleChoiceKnapsackTest, OneDimensionalMultipleChoiceKnapsack)
{
    OneDimensionalMultipleChoiceKnapsackTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read(test_params.instance_path.string());
    Instance instance = instance_builder.build();

    SolutionBuilder solution_builder(instance);
    solution_builder.read(test_params.certificate_path.string());
    Solution solution = solution_builder.build();
    std::cout << std::endl
        << "Reference solution" << std::endl
        << "------------------" << std::endl;
    solution.format(std::cout);

    // The algorithm applies to the instance.
    EXPECT_TRUE(multiple_choice_knapsack_applies(instance));

    // The algorithm alone finds an optimal solution and proves it optimal.
    MultipleChoiceKnapsackParameters mck_parameters;
    mck_parameters.verbosity_level = 0;
    MultipleChoiceKnapsackOutput mck_output = multiple_choice_knapsack(instance, mck_parameters);
    EXPECT_TRUE(mck_output.solution_pool.best().feasible());
    EXPECT_TRUE(equal_profit(mck_output.solution_pool.best().profit(), solution.profit()));
    EXPECT_TRUE(mck_output.is_proven_optimal());
    // The profits are integers: the bound is exactly the optimal value.
    EXPECT_EQ(mck_output.knapsack_bound, solution.profit());

    // The automatic selection of 'optimize' uses it.
    OptimizeParameters parameters;
    parameters.verbosity_level = 0;
    parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    auto output = optimize(instance, parameters);
    EXPECT_TRUE(equal_profit(output.solution_pool.best().profit(), solution.profit()));
    EXPECT_TRUE(output.is_proven_optimal());
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalMultipleChoiceKnapsackTest,
        testing::ValuesIn(std::vector<OneDimensionalMultipleChoiceKnapsackTestParams>{
            {
                // A penalty above a number of copies of an item type, and a
                // bonus (a negative penalty) above a number of copies of
                // another one.
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_penalties" / "instance.json",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_penalties" / "solution.csv",
            }, {
                // Several bonuses on the same item type, at increasing
                // numbers of copies, and a hard resource bounding the number
                // of copies of another item type.
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_staircase" / "instance.json",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_staircase" / "solution.csv",
            }, {
                // An item type with a negative profit, packed for the bonus
                // of its second copy.
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_negative_profit" / "instance.json",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_negative_profit" / "solution.csv",
            }, {
                // Large lengths with a common divisor, and a consumption
                // schedule depending on the copy.
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_large_lengths" / "instance.json",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_single_item_type_resources_large_lengths" / "solution.csv",
            }}));
