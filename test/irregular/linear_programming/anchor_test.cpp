#include "packingsolver/irregular/instance_builder.hpp"
#include "irregular/linear_programming/anchor.hpp"
#include "packingsolver/irregular/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include <cmath>

using namespace packingsolver;
using namespace packingsolver::irregular;
namespace fs = boost::filesystem;

struct TestParams
{
    fs::path instance_path;
    fs::path initial_solution_path;
    double x_weight;
    double y_weight;
    fs::path expected_solution_path;
};

inline std::ostream& operator<<(std::ostream& os, const TestParams& test_params)
{
    os << test_params.instance_path;
    return os;
}

class LinearProgrammingTest: public testing::TestWithParam<TestParams> { };

TEST_P(LinearProgrammingTest, LinearProgramming)
{
    TestParams test_params = GetParam();
    std::cout << "Instance path: " << test_params.instance_path << std::endl;
    InstanceBuilder instance_builder;
    instance_builder.read(test_params.instance_path.string());
    Instance instance = instance_builder.build();

    std::cout << "Initial solution path: " << test_params.initial_solution_path << std::endl;
    SolutionBuilder initial_solution_builder(instance);
    initial_solution_builder.read(test_params.initial_solution_path.string());
    Solution initial_solution = initial_solution_builder.build();

    std::cout << "Expected solution path: " << test_params.expected_solution_path << std::endl;
    SolutionBuilder expected_solution_builder(instance);
    expected_solution_builder.read(test_params.expected_solution_path.string());
    Solution expected_solution = expected_solution_builder.build();

    LinearProgrammingAnchorParameters lp_parameters;
    LinearProgrammingAnchorOutput lp_output = linear_programming_anchor(
            initial_solution,
            test_params.x_weight,
            test_params.y_weight,
            lp_parameters);
    const Solution& solution = lp_output.solution;

    std::cout << std::endl
        << "Expected solution" << std::endl
        << "-----------------" << std::endl;
    expected_solution.format(std::cout);

    std::cout << std::endl
        << "LP solution" << std::endl
        << "-----------" << std::endl;
    solution.format(std::cout);

    EXPECT_EQ(solution.number_of_different_bins(), expected_solution.number_of_different_bins());
    for (BinPos bin_pos = 0;
            bin_pos < (BinPos)expected_solution.number_of_different_bins();
            ++bin_pos) {
        const auto& sol_bin = solution.bin(bin_pos);
        const auto& exp_bin = expected_solution.bin(bin_pos);
        EXPECT_EQ(sol_bin.items.size(), exp_bin.items.size());
        for (ItemPos item_pos = 0;
                item_pos < (ItemPos)exp_bin.items.size();
                ++item_pos) {
            const SolutionItem& sol_item = sol_bin.items[item_pos];
            const SolutionItem& exp_item = exp_bin.items[item_pos];
            EXPECT_EQ(sol_item.item_type_id, exp_item.item_type_id);
            EXPECT_NEAR(sol_item.bl_corner.x, exp_item.bl_corner.x, 1e-3);
            EXPECT_NEAR(sol_item.bl_corner.y, exp_item.bl_corner.y, 1e-3);
            EXPECT_EQ(sol_item.angle, exp_item.angle);
            EXPECT_EQ(sol_item.mirror, exp_item.mirror);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
        Irregular,
        LinearProgrammingTest,
        testing::ValuesIn(std::vector<TestParams>{
            {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_single_item.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_single_item_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_single_item_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_rotation_90.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_rotation_90_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_rotation_90_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_anchor_top_right.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_anchor_top_right_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_anchor_top_right_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_test.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_test_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_test_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins_expected.json"
            }, {
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins_top_right_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_bins_top_right_expected.json"
            }, {
                // 4 rectangles in a row with gaps; LP closes all gaps to bottom-left.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_rects_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_rects_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_rects_bl_expected.json"
            }, {
                // Single right-triangle item pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_bl_expected.json"
            }, {
                // Same triangle pushed to top-right corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_tr_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_triangle_tr_expected.json"
            }, {
                // Single L-shaped (non-convex) item pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_l_shape_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_l_shape_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_l_shape_bl_expected.json"
            }, {
                // Single isosceles trapezoid pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_trapezoid_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_trapezoid_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_trapezoid_bl_expected.json"
            }, {
                // 3 non-convex L-shapes already touching, slide as a group to bottom-left.
                // Bin height equals item height so only horizontal movement occurs.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_three_l_shapes_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_three_l_shapes_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_three_l_shapes_bl_expected.json"
            }, {
                // 4 squares in a 2x2 grid with gaps: tests 2D compaction in both x and y.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_squares_2d_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_squares_2d_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_four_squares_2d_bl_expected.json"
            }, {
                // Mixed item types: non-convex L-shape and rectangle, already touching,
                // slide as a group to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_mixed_types_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_mixed_types_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_mixed_types_bl_expected.json"
            }, {
                // T-shape (8 vertices, 2 concavities) pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_bl_expected.json"
            }, {
                // Same T-shape pushed to top-right corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_tr_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_t_shape_tr_expected.json"
            }, {
                // Cross/plus shape (12 vertices, 4 concavities) pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_bl_expected.json"
            }, {
                // Same cross/plus shape pushed to top-right corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_tr_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_cross_tr_expected.json"
            }, {
                // Two staircase shapes (8 vertices, 1 concavity each) pushed to bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_staircases_bl.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_staircases_bl_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_staircases_bl_expected.json"
            }, {
                // Two squares with an item-item spacing and an item-bin
                // spacing pushed to the bottom-left corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing_expected.json"
            }, {
                // Same squares pushed to the top-right corner.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing_top_right_initial.json",
                -1.0, -1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_items_spacing_top_right_expected.json"
            }, {
                // Two circles with an item-item spacing and an item-bin
                // spacing, in a bin with room for a single row.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_circles_spacing.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_circles_spacing_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_circles_spacing_expected.json"
            }, {
                // A square sliding under a circular defect with an
                // item-defect spacing: its top-left corner ends against the
                // inflated defect.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_square_circular_defect.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_square_circular_defect_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_square_circular_defect_expected.json"
            }, {
                // Two half disks (decomposed into circular segments) with an
                // item-item spacing and an item-bin spacing, in a bin with
                // room for a single row.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_half_disks_spacing.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_half_disks_spacing_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_two_half_disks_spacing_expected.json"
            }, {
                // The bottom half of the bin is a defect. The quality rule of
                // the bottom shape of the item allows it to overlap it, but
                // not the one of its top shape: the item goes down until its
                // top shape touches the defect.
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_quality_rule_item_shape_on_defect.json",
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_quality_rule_item_shape_on_defect_initial.json",
                1.0, 1.0,
                fs::path("data") / "irregular" / "tests" / "linear_programming_anchor/lp_quality_rule_item_shape_on_defect_expected.json"
            }}));

TEST(IrregularLinearProgrammingAnchor, DiagonalSpacing)
{
    // Two rectangles whose corners face each other diagonally: the gaps
    // along the axes (40) are smaller than the spacing (50), but the
    // distance between the rectangles (56.6) isn't.
    fs::path directory = fs::path("data") / "irregular" / "tests" / "linear_programming_anchor";
    InstanceBuilder instance_builder;
    instance_builder.read((directory / "lp_diagonal_spacing.json").string());
    Instance instance = instance_builder.build();
    SolutionBuilder initial_solution_builder(instance);
    initial_solution_builder.read((directory / "lp_diagonal_spacing_initial.json").string());
    Solution initial_solution = initial_solution_builder.build();

    LinearProgrammingAnchorOutput output = linear_programming_anchor(
            initial_solution,
            1.0,
            1.0);
    const Solution& solution = output.solution;
    solution.format(std::cout);

    ASSERT_EQ(solution.number_of_different_bins(), 1);
    const SolutionBin& solution_bin = solution.bin(0);
    ASSERT_EQ(solution_bin.items.size(), 2);
    const LengthDbl width = 400;
    const LengthDbl height = 300;
    const Point& bl_corner_1 = solution_bin.items[0].bl_corner;
    const Point& bl_corner_2 = solution_bin.items[1].bl_corner;
    std::cout << "Item 1: " << bl_corner_1.to_string() << std::endl;
    std::cout << "Item 2: " << bl_corner_2.to_string() << std::endl;
    LengthDbl gap_x = (std::max)(0.0, (std::abs)(bl_corner_2.x - bl_corner_1.x) - width);
    LengthDbl gap_y = (std::max)(0.0, (std::abs)(bl_corner_2.y - bl_corner_1.y) - height);
    EXPECT_GE(std::sqrt(gap_x * gap_x + gap_y * gap_y), 50 - 1e-3);
    // The items moved towards the corner.
    EXPECT_LT(bl_corner_1.x + bl_corner_1.y + bl_corner_2.x + bl_corner_2.y, 780 - 1);
}
