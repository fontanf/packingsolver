#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::onedimensional;
namespace fs = boost::filesystem;

struct OneDimensionalSequentialValueCorrectionTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
    bool fractional_copies = true;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalSequentialValueCorrectionTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class OneDimensionalSequentialValueCorrectionTest: public testing::TestWithParam<OneDimensionalSequentialValueCorrectionTestParams> { };

TEST_P(OneDimensionalSequentialValueCorrectionTest, OneDimensionalSequentialValueCorrection)
{
    OneDimensionalSequentialValueCorrectionTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_sequential_value_correction = true;
    optimize_parameters.use_tree_search = false;
    optimize_parameters.use_dichotomic_search = false;
    optimize_parameters.use_column_generation = false;
    optimize_parameters.use_milp_assignment = false;
    optimize_parameters.sequential_value_correction_fractional_copies = test_params.fractional_copies;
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
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalSequentialValueCorrectionTest,
        testing::ValuesIn(std::vector<OneDimensionalSequentialValueCorrectionTestParams>{
            {
                fs::path("data") / "onedimensional" / "users" / "2024-04-07_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-07_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-07_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-07_solution.csv",
            }, {
                fs::path("data") / "onedimensional" / "users" / "2024-04-09_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-09_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-09_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-09_solution.csv",
            }, {
                // Bins of length 10, of cost 10 and pattern cost 3, and 2
                // copies of two item types of length 5. The sequential value
                // correction prefers the pattern {0, 1} which can be used
                // twice: a single pattern.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_repeated_pattern" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_repeated_pattern" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_repeated_pattern" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_repeated_pattern" / "solution.csv",
            }, {
                // Bins of length 9, of cost 10 and pattern cost 20, 6 copies
                // of an item type of length 3 and 3 copies of an item type of
                // length 2. The only pattern which can be used 3 times is
                // {0, 0, 1}: it is found with multiplicity 3, but neither
                // with multiplicity 2 (pattern {0, 0, 0}, used twice), nor
                // with multiplicity 4.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_multiplicity_3" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_multiplicity_3" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_multiplicity_3" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_multiplicity_3" / "solution.csv",
            }, {
                // Bins of length 10, with 2 copies which must both be used
                // (copies_min = 2), and 2 copies of an item type of length 9.
                // The knapsack subproblems have a single copy of the bin
                // type: building them must not fail because of the
                // copies_min of the original bin type (issue #1052).
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_bin_copies_min" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_bin_copies_min" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_bin_copies_min" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_bin_copies_min" / "solution.csv",
            }, {
                // Bins of length 10, of cost 10 and pattern cost 20, and an
                // item type of length 5 with 3 to 4 copies (over-production).
                // With the multiplicity 2, the knapsack problem contains a
                // copy of the item type and a copy whose profit is halved
                // (3 mod 2 = 1 remaining copy): the pattern {0, 0} is used
                // twice, over-producing a copy (cost 40).
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "solution.csv",
            }, {
                // Same, without the fractional copies: the knapsack problem
                // of the multiplicity 2 only contains a copy of the item
                // type, and the pattern {0} is used 3 times (cost 50).
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_over_production_fractional_copy" / "solution_without_fractional_copies.csv",
                false,
            }}));
