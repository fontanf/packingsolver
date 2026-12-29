#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"
#include "rectangleguillotine/milp_three_spaces.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineMilpThreeSpacesTestParams
{
    /** Directory of the instance ('instance.json' and 'solution.csv'). */
    fs::path instance_directory;

    /**
     * Orientation of the first stage set in the instance; if it isn't 'Any',
     * the number of stages is set to 4.
     */
    CutOrientation first_stage_orientation;

    /**
     * Expected profit; if negative, the profit of the optimal solution of
     * the directory ('solution.csv'), which has three spaces.
     */
    Profit expected_profit;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineMilpThreeSpacesTestParams& test_params)
{
    os << test_params.instance_directory << " " << test_params.first_stage_orientation;
    return os;
}

class RectangleGuillotineMilpThreeSpacesTest:
    public testing::TestWithParam<RectangleGuillotineMilpThreeSpacesTestParams> { };

TEST_P(
        RectangleGuillotineMilpThreeSpacesTest,
        RectangleGuillotineMilpThreeSpaces)
{
    RectangleGuillotineMilpThreeSpacesTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read((test_params.instance_directory / "instance.json").string());
    instance_builder.set_first_stage_orientation(test_params.first_stage_orientation);
    // With an unlimited number of stages, the orientation of the first stage
    // is 'Any' once built. The patterns with three spaces have four stages.
    if (test_params.first_stage_orientation != CutOrientation::Any)
        instance_builder.set_number_of_stages(4);
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_three_spaces_supported(instance));

    Profit expected_profit = test_params.expected_profit;
    if (expected_profit < 0) {
        SolutionBuilder solution_builder(instance);
        solution_builder.read((test_params.instance_directory / "solution.csv").string());
        expected_profit = solution_builder.build().profit();
    }

    // The model is solved to optimality with or without the heuristics.
    for (bool disable_heuristics: {false, true}) {
        SCOPED_TRACE(disable_heuristics);
        MilpThreeSpacesParameters milp_parameters;
        milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
        milp_parameters.disable_heuristics = disable_heuristics;
        rectangleguillotine::Output output = milp_three_spaces(instance, milp_parameters);

        const Solution& solution = output.solution_pool.best();
        EXPECT_TRUE(solution.feasible());
        EXPECT_NEAR(solution.profit(), expected_profit, 1e-6);
        // The bound of the model is only valid for the patterns with three
        // spaces: it is not reported.
        EXPECT_EQ(output.knapsack_bound, rectangleguillotine::Output(instance).knapsack_bound);
    }
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineMilpThreeSpaces,
        RectangleGuillotineMilpThreeSpacesTest,
        testing::ValuesIn(std::vector<RectangleGuillotineMilpThreeSpacesTestParams>{
            // Bin 10x10, item types 10x2, 6x3 (2 copies), 4x5 and 6x2: they
            // all fit with a horizontal first cut, a stack of 10x2 and 6x3
            // above a subplate with 4x5 on the left and 6x2, 6x3 on the
            // right.
            {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_horizontal_first_cut",
                CutOrientation::Any,
                -1,
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_horizontal_first_cut",
                CutOrientation::Horizontal,
                -1,
            }, {
                // With a vertical first cut, the 10x2 item takes the whole
                // width of the subplate, which is then divided into two rows:
                // the 10x2 item, and the 4x5 and 6x3 items.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_horizontal_first_cut",
                CutOrientation::Vertical,
                58,
            }, {
                // The transposed instance.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_vertical_first_cut",
                CutOrientation::Any,
                -1,
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_vertical_first_cut",
                CutOrientation::Horizontal,
                58,
            }, {
                // Packing the 10x2 and the 4x5 items together costs 50: one
                // of them is left out.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_horizontal_first_cut_penalized_resource",
                CutOrientation::Any,
                -1,
            }, {
                // The items of the transposed instance can be rotated.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_vertical_first_cut_rotation",
                CutOrientation::Horizontal,
                -1,
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_vertical_first_cut_rotation",
                CutOrientation::Vertical,
                -1,
            }, {
                // Cut thickness 1, item types 10x2 and 10x3 (2 copies): they
                // fill the bin in a single stack (2 + 1 + 3 + 1 + 3), with no
                // cut on its sides.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_cut_thickness_full_stack",
                CutOrientation::Any,
                -1,
            }, {
                // Cut thickness 2, item types 10x4 and 9x4, stacked
                // (4 + 2 + 4): the 9x4 item is trimmed with a waste of 1,
                // smaller than the cut thickness.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_cut_thickness_trim_smaller_than_cut",
                CutOrientation::Any,
                -1,
            }}));

TEST(RectangleGuillotineMilpThreeSpaces, Optimize)
{
    InstanceBuilder instance_builder;
    instance_builder.read((fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_unlimited_stages_vertical_first_cut" / "instance.json").string());
    Instance instance = instance_builder.build();

    OptimizeParameters parameters;
    parameters.optimization_mode = OptimizationMode::NotAnytimeDeterministic;
    parameters.use_milp_three_spaces = true;
    rectangleguillotine::Output output = optimize(instance, parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 88, 1e-6);
}

struct RectangleGuillotineMilpThreeSpacesStagesTestParams
{
    /** Number of stages. */
    Counter number_of_stages;

    /** Cut type. */
    CutType cut_type;

    /** Expected profit. */
    Profit expected_profit;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineMilpThreeSpacesStagesTestParams& test_params)
{
    os << test_params.number_of_stages << " " << test_params.cut_type;
    return os;
}

class RectangleGuillotineMilpThreeSpacesStagesTest:
    public testing::TestWithParam<RectangleGuillotineMilpThreeSpacesStagesTestParams> { };

TEST_P(
        RectangleGuillotineMilpThreeSpacesStagesTest,
        RectangleGuillotineMilpThreeSpacesStages)
{
    // Bin 10x10, item types 10x3, 9x3 and 8x3, of profit their width. With
    // trims, they are stacked in the top space (profit 27). Without trims
    // (three stages with the 'Exact' cut type), the items of a space of the
    // subplate have the same width, but with a vertical first cut, the
    // items of the first space are side by side along it, each trimmed in
    // width (profit 27).
    RectangleGuillotineMilpThreeSpacesStagesTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages(test_params.number_of_stages);
    instance_builder.set_cut_type(test_params.cut_type);
    instance_builder.set_first_stage_orientation(CutOrientation::Any);
    instance_builder.add_bin_type(10, 10);
    for (Length width: {10, 9, 8}) {
        ItemTypeId item_type_id = instance_builder.add_item_type(width, 3, true);
        instance_builder.set_item_type_profit(item_type_id, width);
    }
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_three_spaces_supported(instance));

    MilpThreeSpacesParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_three_spaces(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), test_params.expected_profit, 1e-6);
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineMilpThreeSpacesStages,
        RectangleGuillotineMilpThreeSpacesStagesTest,
        testing::ValuesIn(std::vector<RectangleGuillotineMilpThreeSpacesStagesTestParams>{
            {3, CutType::NonExact, 27},
            {3, CutType::Exact, 27},
            {4, CutType::Exact, 27}}));

TEST(RectangleGuillotineMilpThreeSpaces, ExactThreeStagesFirstSpaceAlone)
{
    // Bin 11x10, cut thickness 1, item type 3x10 (3 copies), three stages
    // with the 'Exact' cut type and a horizontal first cut. The 3 items fit
    // side by side in the first space (3 + 1 + 3 + 1 + 3 = 11), which then
    // takes the whole bin: there is no first cut. In the subplate, only 2 of
    // them fit, one in each space.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages(3);
    instance_builder.set_cut_type(CutType::Exact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
    instance_builder.set_cut_thickness(1);
    instance_builder.add_bin_type(11, 10);
    ItemTypeId item_type_id = instance_builder.add_item_type(3, 10, true);
    instance_builder.set_item_type_profit(item_type_id, 1);
    instance_builder.set_item_type_copies(item_type_id, 3);
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_three_spaces_supported(instance));

    MilpThreeSpacesParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_three_spaces(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 3, 1e-6);
}

TEST(RectangleGuillotineMilpThreeSpaces, TwoStagesNotSupported)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.add_bin_type(10, 10);
    instance_builder.add_item_type(10, 3, true);
    Instance instance = instance_builder.build();
    EXPECT_FALSE(milp_three_spaces_supported(instance));
}

namespace
{

/**
 * Bin 10x10, item types A (10x5, profit 30, 2 copies) and B (10x5, profit
 * 20), oriented, and a penalized resource of capacity 1 and penalty 50 with
 * consumption 'schedule' for item type A.
 */
Instance copies_resource_instance(
        const std::vector<double>& schedule,
        ItemPos copies = 2)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages(3);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.add_bin_type(10, 10);
    ItemTypeId item_type_id_a = instance_builder.add_item_type(10, 5, true);
    instance_builder.set_item_type_profit(item_type_id_a, 30);
    instance_builder.set_item_type_copies(item_type_id_a, copies);
    ItemTypeId item_type_id_b = instance_builder.add_item_type(10, 5, true);
    instance_builder.set_item_type_profit(item_type_id_b, 20);
    ResourceId resource_id = instance_builder.add_bin_type_resource(0, 1, true, 50);
    instance_builder.add_resource_consumption(0, resource_id, item_type_id_a, schedule);
    return instance_builder.build();
}

}

TEST(RectangleGuillotineMilpThreeSpaces, PenalizedResourceCountingCopies)
{
    // Each copy of A consumes 1: packing the 2 copies of A costs 50, so A and
    // B are packed (50).
    Instance instance = copies_resource_instance({1.0, 1.0, 0.0});
    ASSERT_TRUE(milp_three_spaces_supported(instance));

    MilpThreeSpacesParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_three_spaces(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 50, 1e-6);
}

TEST(RectangleGuillotineMilpThreeSpaces, PenalizedResourceCountingItemTypes)
{
    // Only the first copy of A consumes 1: the 2 copies of A are packed (60).
    Instance instance = copies_resource_instance({1.0, 0.0});
    ASSERT_TRUE(milp_three_spaces_supported(instance));

    MilpThreeSpacesParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_three_spaces(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 60, 1e-6);
}

TEST(RectangleGuillotineMilpThreeSpaces, PenalizedResourceCappedCopiesNotSupported)
{
    // Only the first 2 of the 3 copies of A consume 1.
    Instance instance = copies_resource_instance({1.0, 1.0, 0.0}, 3);
    EXPECT_FALSE(milp_three_spaces_supported(instance));
}
