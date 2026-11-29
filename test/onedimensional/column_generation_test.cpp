#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/onedimensional/optimize.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::onedimensional;
namespace fs = boost::filesystem;

struct OneDimensionalColumnGenerationTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;

    /** If 'true', the solution must be proven optimal. */
    bool proven_optimal = false;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const OneDimensionalColumnGenerationTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class OneDimensionalColumnGenerationTest: public testing::TestWithParam<OneDimensionalColumnGenerationTestParams> { };

TEST_P(OneDimensionalColumnGenerationTest, OneDimensionalColumnGeneration)
{
    OneDimensionalColumnGenerationTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_column_generation = true;
    optimize_parameters.use_tree_search = false;
    optimize_parameters.use_sequential_value_correction = false;
    optimize_parameters.use_dichotomic_search = false;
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
    if (test_params.proven_optimal)
        EXPECT_TRUE(output.is_proven_optimal());
}

INSTANTIATE_TEST_SUITE_P(
        OneDimensional,
        OneDimensionalColumnGenerationTest,
        testing::ValuesIn(std::vector<OneDimensionalColumnGenerationTestParams>{
            {
                fs::path("data") / "onedimensional" / "users" / "2023-08-01_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2023-08-01_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2023-08-01_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2023-08-01_solution.csv",
            }, {
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t1_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t1_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t1_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t1_solution.csv",
            }, {
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t2_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t2_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t2_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-06_t2_solution.csv",
            }, {
                fs::path("data") / "onedimensional" / "users" / "2024-04-21_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-21_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-21_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2024-04-21_solution.csv",
            }, {
                // Variable-sized bin packing with leftovers: the pricing
                // subproblems take the refunds of the leftovers into
                // account, so that the bins other than the last one are
                // filled as much as possible.
                fs::path("data") / "onedimensional" / "users" / "2026-12-05_items.csv",
                fs::path("data") / "onedimensional" / "users" / "2026-12-05_bins.csv",
                fs::path("data") / "onedimensional" / "users" / "2026-12-05_parameters.csv",
                fs::path("data") / "onedimensional" / "users" / "2026-12-05_solution.csv",
            }, {
                // Bins of length 10, of cost 1 and pattern cost 10, 6 copies
                // of an item type of length 4 and 6 copies of an item type of
                // length 6. A single pattern is optimal: 6 copies of a bin
                // {4, 6}, cutting cost 6 + 10. A solution with two patterns,
                // for example 3 bins {4, 4} and 6 bins {6}, costs 9 + 20. The
                // column generation with pattern costs proves it optimal.
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_single_pattern" / "items.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_single_pattern" / "bins.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_single_pattern" / "parameters.csv",
                fs::path("data") / "onedimensional" / "tests" / "variable_sized_bin_packing_cutting_cost_single_pattern" / "solution.csv",
                true,
            }}));
