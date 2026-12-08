#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "rectangleguillotine/block_generation.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineBlockGenerationTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    /** Certificate of an optimal solution. */
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineBlockGenerationTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineBlockGenerationTest:
    public testing::TestWithParam<RectangleGuillotineBlockGenerationTestParams> { };

TEST_P(
        RectangleGuillotineBlockGenerationTest,
        RectangleGuillotineBlockGeneration)
{
    RectangleGuillotineBlockGenerationTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    if (test_params.items_path.extension() == ".json") {
        instance_builder.read(test_params.items_path.string());
    } else {
        instance_builder.read_item_types(test_params.items_path.string());
        instance_builder.read_bin_types(test_params.bins_path.string());
        instance_builder.read_parameters(test_params.parameters_path.string());
    }
    Instance instance = instance_builder.build();

    BlockGenerationParameters block_generation_parameters;
    BlockGenerationOutput output = block_generation(instance, block_generation_parameters);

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
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineBlockGeneration,
        RectangleGuillotineBlockGenerationTest,
        testing::ValuesIn(std::vector<RectangleGuillotineBlockGenerationTestParams>{
            // Unlimited stages, oriented items.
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
                // Rotation allowed.
                // Item that fits only after a 90-degree rotation.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "solution.csv",
            }, {
                // Oriented items, hard trims.
                // 20x15 bin with left=2/bottom=2 hard trims and right=3/top=3 soft trims,
                // giving a 15x10 usable area.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "solution.csv",
            }, {
                // Bounded item copies: the unbounded-copies relaxation would
                // select two copies of the high-profit item type, which is
                // infeasible here since it only has one copy available.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_bounded_copies" / "solution.csv",
            }, {
                // A resource of capacity 1 consumed by item types 0 and 1:
                // they can't be packed together, item types 0 and 2 are.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource" / "solution.csv",
            }, {
                // A resource of capacity 2 consumed by the 5 copies of item
                // type 0: 2 copies are packed with 3 copies of item type 1.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource_copies" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_hard_resource_copies" / "solution.csv",
            }, {
                // The same resource as above, penalized with a penalty of
                // 60: packing item types 0 and 1 together (190 - 60) is worse
                // than packing item types 0 and 2 (150).
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_penalized_resource" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_penalized_resource" / "solution.csv",
            }, {
                // A resource of capacity 1 with the consumption schedule
                // [1, 0] for item types 0 and 1: only their first copy
                // consumes it, so the two copies of item type 0 can be
                // packed together, with item type 2 but not item type 1.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_resource_schedule" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_resource_schedule" / "solution.csv",
            }}));

Instance build_knapsack_goal_instance(packingsolver::Profit knapsack_goal)
{
    // A 10x10 bin and two oriented items of 6x10 and 4x10 placed side by
    // side. The blocks of a single item are generated first, by decreasing
    // profit per unit of area: the one of the first item first.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_number_of_stages_unlimited();
    instance_builder.add_bin_type(10, 10);
    packingsolver::ItemTypeId item_type_id_1 = instance_builder.add_item_type(6, 10, true);
    instance_builder.set_item_type_profit(item_type_id_1, 66);
    packingsolver::ItemTypeId item_type_id_2 = instance_builder.add_item_type(4, 10, true);
    instance_builder.set_item_type_profit(item_type_id_2, 40);
    instance_builder.set_knapsack_goal(knapsack_goal);
    return instance_builder.build();
}

TEST(RectangleGuillotineBlockGeneration, KnapsackGoal)
{
    // The generation stops at the first block which reaches the goal, the
    // block of the first item alone, before generating the block of the two
    // items.
    Instance instance = build_knapsack_goal_instance(50);
    BlockGenerationParameters block_generation_parameters;
    block_generation_parameters.stop_at_knapsack_goal = true;
    BlockGenerationOutput output = block_generation(instance, block_generation_parameters);
    EXPECT_EQ(output.solution_pool.best().profit(), 66);
    EXPECT_EQ(output.blocks[0].size(), 1);

    // Without a goal, the block of the two items is generated.
    Instance instance_2 = build_knapsack_goal_instance(
            std::numeric_limits<packingsolver::Profit>::infinity());
    BlockGenerationOutput output_2 = block_generation(instance_2, block_generation_parameters);
    EXPECT_EQ(output_2.solution_pool.best().profit(), 106);
}
