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
