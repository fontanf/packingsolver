#include "onedimensional/knapsack_with_leftovers.hpp"

#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::onedimensional;
namespace fs = boost::filesystem;

struct OneDimensionalKnapsackWithLeftoversTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalKnapsackWithLeftoversTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class OneDimensionalKnapsackWithLeftoversTest: public testing::TestWithParam<OneDimensionalKnapsackWithLeftoversTestParams> { };

TEST_P(OneDimensionalKnapsackWithLeftoversTest, OneDimensionalKnapsackWithLeftovers)
{
    OneDimensionalKnapsackWithLeftoversTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    KnapsackWithLeftoversParameters parameters;
    parameters.verbosity_level = 0;
    KnapsackWithLeftoversOutput output = knapsack_with_leftovers(instance, parameters);

    SolutionBuilder solution_builder(instance);
    solution_builder.read(test_params.certificate_path.string());
    Solution solution = solution_builder.build();
    std::cout << std::endl
        << "Reference solution" << std::endl
        << "------------------" << std::endl;
    solution.format(std::cout);

    EXPECT_EQ(!(output.solution_pool.best() < solution), true);
    EXPECT_EQ(!(solution < output.solution_pool.best()), true);
    // The bound proves the solution optimal.
    EXPECT_TRUE(output.is_proven_optimal());
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalKnapsackWithLeftoversTest,
        testing::ValuesIn(std::vector<OneDimensionalKnapsackWithLeftoversTestParams>{
            {
                // Both items fill the bin, but a single item leaves a
                // leftover whose refund is larger than the profit of the
                // other item: the knapsack solution of the whole bin is not
                // optimal.
                fs::path("data") / "onedimensional" / "tests" / "knapsack_with_leftovers" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_with_leftovers" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_with_leftovers" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "knapsack_with_leftovers" / "solution.csv",
            }}));
