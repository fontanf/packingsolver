#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "rectangleguillotine/small_patterns.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineSmallPatternsTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    /** Certificate of an optimal solution. */
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineSmallPatternsTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineSmallPatternsTest:
    public testing::TestWithParam<RectangleGuillotineSmallPatternsTestParams> { };

TEST_P(
        RectangleGuillotineSmallPatternsTest,
        RectangleGuillotineSmallPatterns)
{
    RectangleGuillotineSmallPatternsTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    if (test_params.items_path.extension() == ".json") {
        instance_builder.read(test_params.items_path.string());
    } else {
        instance_builder.read_item_types(test_params.items_path.string());
        instance_builder.read_bin_types(test_params.bins_path.string());
        instance_builder.read_parameters(test_params.parameters_path.string());
    }
    Instance instance = instance_builder.build();
    ASSERT_TRUE(small_patterns_supported(instance));

    // Without a maximum number of items, all the patterns are enumerated:
    // the solution is optimal and its optimality is proven.
    SmallPatternsParameters small_patterns_parameters;
    SmallPatternsOutput output = small_patterns(instance, small_patterns_parameters);

    EXPECT_TRUE(output.solution_pool.best().feasible());

    SolutionBuilder solution_builder(instance);
    solution_builder.read(test_params.certificate_path.string());
    Solution solution = solution_builder.build();
    std::cout << std::endl
        << "Reference solution" << std::endl
        << "------------------" << std::endl;
    solution.format(std::cout);

    EXPECT_EQ(!(output.solution_pool.best() < solution), true);
    EXPECT_EQ(!(solution < output.solution_pool.best()), true);
    EXPECT_NEAR(output.knapsack_bound, solution.profit(), 1e-9);
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineSmallPatterns,
        RectangleGuillotineSmallPatternsTest,
        testing::ValuesIn(std::vector<RectangleGuillotineSmallPatternsTestParams>{
            // Single item that exactly fills the bin (no cuts needed).
            {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "solution.csv",
            }, {
                // Two items placed side by side (x-split).
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "solution.csv",
            }, {
                // Two items stacked vertically (y-split).
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "solution.csv",
            }, {
                // Two items with cut thickness consuming one unit between them.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "solution.csv",
            }, {
                // Item that fits only after a 90-degree rotation.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "solution.csv",
            }, {
                // Bounded item copies.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "solution.csv",
            }, {
                // A resource of capacity 1 consumed by item types 0 and 1:
                // they can't be packed together, item types 0 and 2 are.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource" / "instance.json",
                "",
                "",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource" / "solution.csv",
            }, {
                // A resource of capacity 2 consumed by the 5 copies of item
                // type 0: 2 copies are packed with 3 copies of item type 1.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource_copies" / "instance.json",
                "",
                "",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource_copies" / "solution.csv",
            }, {
                // The same resource as above, penalized: packing item types 0
                // and 1 together is worse than packing item types 0 and 2.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_penalized_resource" / "instance.json",
                "",
                "",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_penalized_resource" / "solution.csv",
            }, {
                // A resource of capacity 1 with the consumption schedule
                // [1, 0] for item types 0 and 1.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_resource_schedule" / "instance.json",
                "",
                "",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_resource_schedule" / "solution.csv",
            }}));
