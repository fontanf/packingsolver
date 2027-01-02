#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::onedimensional;
namespace fs = boost::filesystem;

struct OneDimensionalMultiplicityEnumerationTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalMultiplicityEnumerationTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class OneDimensionalMultiplicityEnumerationTest: public testing::TestWithParam<OneDimensionalMultiplicityEnumerationTestParams> { };

TEST_P(OneDimensionalMultiplicityEnumerationTest, OneDimensionalMultiplicityEnumeration)
{
    OneDimensionalMultiplicityEnumerationTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_multiplicity_enumeration = true;
    optimize_parameters.use_tree_search = false;
    optimize_parameters.use_sequential_value_correction = false;
    optimize_parameters.use_dichotomic_search = false;
    optimize_parameters.use_column_generation = false;
    optimize_parameters.use_milp_assignment = false;
    Output output = optimize(instance, optimize_parameters);

    SolutionBuilder solution_builder(instance);
    solution_builder.read(test_params.certificate_path.string());
    Solution solution = solution_builder.build();
    std::cout << std::endl
        << "Reference solution" << std::endl
        << "------------------" << std::endl;
    solution.format(std::cout);

    EXPECT_EQ(!(output.solution_pool.best() < solution), true);
    EXPECT_EQ(!(solution < output.solution_pool.best()), true);
    EXPECT_TRUE(output.is_proven_optimal());
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalMultiplicityEnumerationTest,
        testing::ValuesIn(std::vector<OneDimensionalMultiplicityEnumerationTestParams>{
            {
                // Bins of length 10, of cost 1 and pattern cost 10, 4 copies
                // of an item type of length 6, 4 copies of an item type of
                // length 4 and 2 copies of an item type of length 5. The
                // optimal solution has 5 bins and 2 patterns: 4 bins {6, 4}
                // and 1 bin {5, 5}. A single pattern isn't possible.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "solution.csv",
            }, {
                // Instance 'fiber13b' of the 'Fiber' set, with a roll length
                // of 5180 and over-production allowed (Guimarães and Poldi,
                // 2026): 28 rolls and 4 patterns are optimal.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_fiber13b_5180_over_production" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_fiber13b_5180_over_production" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_fiber13b_5180_over_production" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_fiber13b_5180_over_production" / "solution.csv",
            }}));

struct OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    packingsolver::BinPos maximum_number_of_patterns;
    /** Expected cost of the solution, -1 if no solution is expected. */
    packingsolver::Profit cost;
    packingsolver::Profit cutting_cost_bound;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTestParams& test_params)
{
    os << test_params.items_path << " " << test_params.maximum_number_of_patterns;
    return os;
}

class OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTest: public testing::TestWithParam<OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTestParams> { };

TEST_P(OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTest, OneDimensionalMultiplicityEnumerationMaximumNumberOfPatterns)
{
    OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_multiplicity_enumeration = true;
    optimize_parameters.use_tree_search = false;
    optimize_parameters.use_sequential_value_correction = false;
    optimize_parameters.use_dichotomic_search = false;
    optimize_parameters.use_column_generation = false;
    optimize_parameters.use_milp_assignment = false;
    optimize_parameters.multiplicity_enumeration_maximum_number_of_patterns
        = test_params.maximum_number_of_patterns;
    Output output = optimize(instance, optimize_parameters);

    // Skipping pairs never proves the instance infeasible.
    EXPECT_FALSE(output.is_proven_infeasible);
    if (test_params.cost < 0) {
        EXPECT_FALSE(output.solution_pool.best().feasible());
    } else {
        EXPECT_TRUE(output.solution_pool.best().feasible());
        EXPECT_DOUBLE_EQ(output.solution_pool.best().cutting_cost(), test_params.cost);
    }
    EXPECT_DOUBLE_EQ(output.cutting_cost_bound, test_params.cutting_cost_bound);
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTest,
        testing::ValuesIn(std::vector<OneDimensionalMultiplicityEnumerationMaximumNumberOfPatternsTestParams>{
            {
                // The optimal solution has 5 bins and 2 patterns (cost 25),
                // and a single pattern isn't possible: with at most 1
                // pattern, the first pair (5 bins, 2 patterns) is skipped, so
                // no solution is found, but its cost is a valid bound.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_two_patterns" / "parameters.csv",
                1, -1, 25,
            }, {
                // Bins of length 10, of cost 10 and pattern cost 1, 3 to 4
                // copies of an item type of length 5 and 1 to 4 copies of an
                // item type of length 4. The optimal solution has 2 bins and
                // 2 patterns ({5, 5} and {5, 4}, cost 22); with a single
                // pattern, 3 bins {5, 4} are needed (cost 31).
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "parameters.csv",
                2, 22, 22,
            }, {
                // Same instance with at most 1 pattern: the pair (2 bins, 2
                // patterns) is skipped, which stops the bound at its cost, and
                // the solution with 3 bins and 1 pattern isn't proven optimal.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_maximum_number_of_patterns" / "parameters.csv",
                1, 31, 22,
            }}));
