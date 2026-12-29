#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "rectangleguillotine/milp_two_staged.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

namespace
{

/**
 * Bin 10x10, item types 10x3, 6x4, 4x4, 5x3 and 5x2, of profit their area,
 * oriented. With horizontal first cuts, they all fit in three strips: 6x4 and
 * 4x4 (height 4), 10x3 (height 3), and 5x3 and 5x2 (height 3, the 5x2 item
 * trimmed).
 *
 * If 'transposed', the item types are transposed and can be rotated.
 */
InstanceBuilder three_strips_instance_builder(bool transposed = false)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.add_bin_type(10, 10);
    std::vector<std::pair<Length, Length>> dimensions = {
        {10, 3}, {6, 4}, {4, 4}, {5, 3}, {5, 2}};
    for (const auto& item_dimensions: dimensions) {
        Length width = (transposed)? item_dimensions.second: item_dimensions.first;
        Length height = (transposed)? item_dimensions.first: item_dimensions.second;
        ItemTypeId item_type_id = instance_builder.add_item_type(width, height, !transposed);
        instance_builder.set_item_type_profit(item_type_id, width * height);
    }
    return instance_builder;
}

}

struct RectangleGuillotineMilpTwoStagedTestParams
{
    /** Number of stages. */
    Counter number_of_stages;

    /** Cut type. */
    CutType cut_type;

    /** Orientation of the first stage. */
    CutOrientation first_stage_orientation;

    /** Expected profit. */
    Profit expected_profit;

    /** Expected bound; if negative, no bound is expected. */
    Profit expected_bound;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineMilpTwoStagedTestParams& test_params)
{
    os << test_params.number_of_stages
        << " " << test_params.cut_type
        << " " << test_params.first_stage_orientation;
    return os;
}

class RectangleGuillotineMilpTwoStagedTest:
    public testing::TestWithParam<RectangleGuillotineMilpTwoStagedTestParams> { };

TEST_P(
        RectangleGuillotineMilpTwoStagedTest,
        RectangleGuillotineMilpTwoStaged)
{
    RectangleGuillotineMilpTwoStagedTestParams test_params = GetParam();
    InstanceBuilder instance_builder = three_strips_instance_builder();
    instance_builder.set_number_of_stages(test_params.number_of_stages);
    instance_builder.set_cut_type(test_params.cut_type);
    instance_builder.set_first_stage_orientation(test_params.first_stage_orientation);
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_two_staged_supported(instance));

    // The model is solved to optimality with or without the heuristics.
    for (bool disable_heuristics: {false, true}) {
        SCOPED_TRACE(disable_heuristics);
        MilpTwoStagedParameters milp_parameters;
        milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
        milp_parameters.disable_heuristics = disable_heuristics;
        rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

        const Solution& solution = output.solution_pool.best();
        EXPECT_TRUE(solution.feasible());
        EXPECT_NEAR(solution.profit(), test_params.expected_profit, 1e-6);
        if (test_params.expected_bound >= 0) {
            EXPECT_NEAR(output.knapsack_bound, test_params.expected_bound, 1e-6);
        } else {
            EXPECT_EQ(output.knapsack_bound, rectangleguillotine::Output(instance).knapsack_bound);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineMilpTwoStaged,
        RectangleGuillotineMilpTwoStagedTest,
        testing::ValuesIn(std::vector<RectangleGuillotineMilpTwoStagedTestParams>{
            {2, CutType::NonExact, CutOrientation::Horizontal, 95, 95},
            {2, CutType::NonExact, CutOrientation::Any, 95, 95},
            // With the 'Exact' cut type, the items of a strip have its
            // height: the 5x2 item would need a strip of height 2, and the
            // three strips of height 4, 3 and 3 fill the bin. With vertical
            // first cuts, the best pattern has a profit of 41: with 'Any', the
            // bound is the one of the horizontal model.
            {2, CutType::Exact, CutOrientation::Horizontal, 85, 85},
            {2, CutType::Exact, CutOrientation::Any, 85, 85},
            // With three stages, the item 5x2 is trimmed by a cut of the third
            // stage. The two-staged patterns are a restriction: the bound is
            // not reported.
            {3, CutType::Exact, CutOrientation::Horizontal, 95, -1}}));

TEST(RectangleGuillotineMilpTwoStaged, Rotation)
{
    // The transposed item types, which can be rotated.
    InstanceBuilder instance_builder = three_strips_instance_builder(true);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_two_staged_supported(instance));

    MilpTwoStagedParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 95, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 95, 1e-6);
}

TEST(RectangleGuillotineMilpTwoStaged, CutThickness)
{
    // Bin 10x10, cut thickness 1, item types 10x4 (2 copies) and 10x1, and
    // 4x5 and 5x5, of profit their area, oriented. The strips of height 4, 4
    // and 1 don't fit (4 + 1 + 4 + 1 + 1 = 11). The items 4x5 and 5x5 fit
    // side by side (4 + 1 + 5 = 10) in a strip of height 5, with a strip of
    // height 4 (5 + 1 + 4 = 10).
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::Knapsack);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
    instance_builder.set_cut_thickness(1);
    instance_builder.add_bin_type(10, 10);
    ItemTypeId item_type_id_1 = instance_builder.add_item_type(10, 4, true);
    instance_builder.set_item_type_profit(item_type_id_1, 40);
    instance_builder.set_item_type_copies(item_type_id_1, 2);
    ItemTypeId item_type_id_2 = instance_builder.add_item_type(10, 1, true);
    instance_builder.set_item_type_profit(item_type_id_2, 10);
    ItemTypeId item_type_id_3 = instance_builder.add_item_type(4, 5, true);
    instance_builder.set_item_type_profit(item_type_id_3, 20);
    ItemTypeId item_type_id_4 = instance_builder.add_item_type(5, 5, true);
    instance_builder.set_item_type_profit(item_type_id_4, 25);
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_two_staged_supported(instance));

    MilpTwoStagedParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

    // 4x5 and 5x5 (45) and a 10x4 item (40).
    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 85, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 85, 1e-6);
}

TEST(RectangleGuillotineMilpTwoStaged, PenalizedResource)
{
    // Packing the 6x4 and the 4x4 items together costs 50: the 4x4 item is
    // left out.
    InstanceBuilder instance_builder = three_strips_instance_builder();
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
    ResourceId resource_id = instance_builder.add_bin_type_resource(0, 1, true, 50);
    instance_builder.add_resource_consumption(0, resource_id, 1, {1.0, 0.0});
    instance_builder.add_resource_consumption(0, resource_id, 2, {1.0, 0.0});
    Instance instance = instance_builder.build();
    ASSERT_TRUE(milp_two_staged_supported(instance));

    MilpTwoStagedParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 79, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 79, 1e-6);
}

TEST(RectangleGuillotineMilpTwoStaged, RoadefNotSupported)
{
    InstanceBuilder instance_builder = three_strips_instance_builder();
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::Roadef2018);
    Instance instance = instance_builder.build();
    EXPECT_FALSE(milp_two_staged_supported(instance));
}

TEST(RectangleGuillotineMilpTwoStaged, Optimize)
{
    InstanceBuilder instance_builder = three_strips_instance_builder();
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
    Instance instance = instance_builder.build();

    OptimizeParameters parameters;
    parameters.optimization_mode = OptimizationMode::NotAnytimeDeterministic;
    parameters.use_milp_two_staged = true;
    rectangleguillotine::Output output = optimize(instance, parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 95, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 95, 1e-6);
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
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Horizontal);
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

TEST(RectangleGuillotineMilpTwoStaged, PenalizedResourceCountingCopies)
{
    // Each copy of A consumes 1: packing the 2 copies of A costs 50, so A and
    // B are packed (50).
    Instance instance = copies_resource_instance({1.0, 1.0, 0.0});
    ASSERT_TRUE(milp_two_staged_supported(instance));

    MilpTwoStagedParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 50, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 50, 1e-6);
}

TEST(RectangleGuillotineMilpTwoStaged, PenalizedResourceCountingItemTypes)
{
    // Only the first copy of A consumes 1: the 2 copies of A are packed (60).
    Instance instance = copies_resource_instance({1.0, 0.0});
    ASSERT_TRUE(milp_two_staged_supported(instance));

    MilpTwoStagedParameters milp_parameters;
    milp_parameters.optimization_mode = OptimizationMode::NotAnytimeSequential;
    rectangleguillotine::Output output = milp_two_staged(instance, milp_parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_TRUE(solution.feasible());
    EXPECT_NEAR(solution.profit(), 60, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 60, 1e-6);
}

TEST(RectangleGuillotineMilpTwoStaged, PenalizedResourceCappedCopiesNotSupported)
{
    // Only the first 2 of the 3 copies of A consume 1.
    Instance instance = copies_resource_instance({1.0, 1.0, 0.0}, 3);
    EXPECT_FALSE(milp_two_staged_supported(instance));
}
