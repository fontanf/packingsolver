#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include <fstream>
#include <sstream>

using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineOptimizeTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path defects_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(std::ostream& os, const RectangleGuillotineOptimizeTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineOptimizeTest: public testing::TestWithParam<RectangleGuillotineOptimizeTestParams> { };

TEST_P(RectangleGuillotineOptimizeTest, RectangleGuillotineOptimize)
{
    RectangleGuillotineOptimizeTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    // An instance in the JSON format is given as the items path.
    if (test_params.items_path.extension() == ".json") {
        instance_builder.read(test_params.items_path.string());
    } else {
        instance_builder.read_item_types(test_params.items_path.string());
        instance_builder.read_bin_types(test_params.bins_path.string());
        instance_builder.read_defects(test_params.defects_path.string());
        instance_builder.read_parameters(test_params.parameters_path.string());
    }
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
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

    // The bound must not exceed the value of the reference solution, which
    // is feasible.
    switch (instance.objective()) {
    case packingsolver::Objective::BinPacking:
        EXPECT_LE(output.bin_packing_bound, solution.number_of_bins());
        break;
    case packingsolver::Objective::VariableSizedBinPacking:
        EXPECT_FALSE(packingsolver::strictly_lesser_cost(
                    solution.cost(),
                    output.variable_sized_bin_packing_bound));
        break;
    case packingsolver::Objective::Knapsack:
        EXPECT_FALSE(packingsolver::strictly_greater_profit(
                    solution.profit(),
                    output.knapsack_bound));
        break;
    default:
        break;
    }
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotine,
        RectangleGuillotineOptimizeTest,
        testing::ValuesIn(std::vector<RectangleGuillotineOptimizeTestParams>{
            {
                // The lower bound of 'VariableSizedBinPacking' (the
                // one-dimensional trivial bound, which every problem type
                // uses through its one-dimensional relaxation) used to
                // require the optional bins alone to cover the items,
                // ignoring that the mandatory bins of a bin type with a
                // positive 'copies_min' hold items too. No two items fit in
                // the same bin: the optimum uses three bins of type 1
                // (cost 3), but the bound was 4.
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "solution.csv",
            }, {
                // A bin type with two mandatory bins: the two items fit in
                // one of them, but the other must be in the solution too,
                // empty. Most algorithms used to stop once all the items
                // were packed, without the second mandatory bin.
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-24" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-24" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-24" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-24" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "users" / "2025-01-29" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2025-01-29" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "users" / "2025-01-29" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2025-01-29" / "solution.csv",
            }, {
                // The soft trims of the solution of the tree search were
                // those of the flipped instance when the first stage is
                // horizontal, and on the wrong depths with two stages.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "solution.csv",
            }, {
                // The tree search didn't charge the cuts separating the
                // waste of the soft trims in its solutions, and with two
                // stages, the 2-cuts didn't go through the soft left trim.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost_two_stages" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost_two_stages" / "solution.csv",
            }, {
                // The residual of the solution included the trims in its area,
                // which doesn't include them.
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_top_trim" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_top_trim" / "solution.csv",
            }, {
                // The tree search charged the cut of a 3-level sub-plate
                // without item, which the solution merges with the waste.
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_waste" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_waste" / "solution.csv",
            }, {
                // The waste cost of the tree search didn't include the cut
                // thickness of the last 1-cut.
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_cut_thickness" / "solution.csv",
            }, {
                // Only one of the two 3-cuts was charged when the 1-level
                // sub-plate is widened beyond the new 3-level sub-plate
                // (because of a defect).
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_3_cuts" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_3_cuts" / "solution.csv",
            }, {
                // The cut of the waste of a soft left trim wasn't counted in
                // the maximum number of 1-cuts.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_1_cuts" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_1_cuts" / "solution.csv",
            }, {
                // The cut of the waste of a soft bottom trim wasn't counted in
                // the maximum number of 2-cuts.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_2_cuts" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_2_cuts" / "solution.csv",
            }, {
                // The waste of a soft trim must satisfy the minimum waste
                // length: the items were placed right after a soft left trim
                // narrower than it.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_left" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_left" / "solution.csv",
            }, {
                // Same with a soft bottom trim.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_bottom" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_bottom" / "solution.csv",
            }, {
                // The waste of a soft trim not larger than the cut thickness
                // couldn't be cut.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_cut_thickness" / "solution.csv",
            }, {
                // Soft left trim narrower than the minimum waste length, and
                // last sub-plate up to the border of a soft right trim, with a
                // waste cost.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_waste_cost" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_waste_cost" / "solution.csv",
            }, {
                // When a 2-level sub-plate is heightened, the waste above its
                // previous items must satisfy the minimum waste length after
                // the cut thickness.
                fs::path("data") / "rectangleguillotine" / "tests" / "minimum_waste_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "minimum_waste_cut_thickness" / "solution.csv",
            }, {
                // An item on top of its 3-level sub-plate (above a defect)
                // moved into the soft top trim with the top of its 2-level
                // sub-plate.
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_item_above_defect" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_item_above_defect" / "solution.csv",
            }, {
                // An item on top of its 3-level sub-plate (above a defect)
                // didn't leave the cut thickness for the cut below it.
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_item_above_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_item_above_cut_thickness" / "solution.csv",
            }, {
                // The cut above an item went through a defect.
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_cut_above_item" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_cut_above_item" / "solution.csv",
            }, {
                // The column generation and sequential strips algorithms
                // didn't cut off the waste of the soft left and bottom trims.
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_with_leftovers_soft_left_trim" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_with_leftovers_soft_left_trim" / "solution.csv",
            }, {
                // With the open dimension objective, the strips of the column
                // generation could be wider than the bin.
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_x_column_generation_strips_width" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_x_column_generation_strips_width" / "solution.csv",
            }, {
                // With unlimited stages and a single bin, the automatic
                // selection ran 'tree_search_maximal_spaces', which doesn't
                // support these objectives.
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unlimited_stages_single_bin" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "variable_sized_bin_packing_unlimited_stages_single_bin" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_unlimited_stages_single_bin" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_unlimited_stages_single_bin" / "solution.csv",
            }, {
                // With unlimited stages, the sub-instances of the sequential
                // feasibility of 'tree_search_maximal_spaces' had no trims,
                // so rebuilding its solutions in the original bin, when
                // unreducing them, failed on the hard trims.
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_unlimited_stages_hard_top_trim" / "instance.json",
                fs::path(""),
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_unlimited_stages_hard_top_trim" / "solution.csv",
            }}));

TEST(RectangleGuillotine, SolutionItemInSoftTrim)
{
    // Bin 100x100 with a soft left trim of 10: an item may not be placed in
    // the trim, even though the trim isn't cut.
    InstanceBuilder instance_builder;
    instance_builder.add_item_type(40, 50);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100);
    instance_builder.add_trims(
            bin_type_id,
            10, TrimType::Soft,
            0, TrimType::Soft,
            0, TrimType::Soft,
            0, TrimType::Soft);
    Instance instance = instance_builder.build();

    // Item at x = 0, in the trim.
    SolutionBuilder solution_builder_1(instance);
    solution_builder_1.add_bin(0, 1, CutOrientation::Vertical);
    solution_builder_1.add_node(1, 40);
    solution_builder_1.add_node(2, 50);
    solution_builder_1.set_last_node_item(0);
    Solution solution_1 = solution_builder_1.build();
    EXPECT_FALSE(solution_1.trims_feasible());
    EXPECT_FALSE(solution_1.feasible());

    // Item at x = 10, after the trim.
    SolutionBuilder solution_builder_2(instance);
    solution_builder_2.add_bin(0, 1, CutOrientation::Vertical);
    solution_builder_2.add_node(1, 10);
    solution_builder_2.add_node(1, 50);
    solution_builder_2.add_node(2, 50);
    solution_builder_2.set_last_node_item(0);
    Solution solution_2 = solution_builder_2.build();
    EXPECT_TRUE(solution_2.trims_feasible());
    EXPECT_TRUE(solution_2.feasible());
}

TEST(RectangleGuillotine, VariableSizedBinPackingWithLeftovers)
{
    // A 100 x 100 bin with 2 copies, a 60 x 60 bin and two 50 x 50 items.
    // The leftovers of a bin are the plate after its last 1-cut and the
    // sub-plate after the last 2-cut of its last first-level sub-plate. The
    // leftover price is the cost of the large bin divided by its value
    // 10000^2: the leftovers of both bin types are refunded at this price.
    for (bool costs: {false, true}) {
        InstanceBuilder instance_builder;
        instance_builder.set_objective(packingsolver::Objective::VariableSizedBinPackingWithLeftovers);
        packingsolver::BinTypeId large_bin_type_id = instance_builder.add_bin_type(100, 100);
        instance_builder.set_bin_type_copies(large_bin_type_id, 2);
        packingsolver::BinTypeId small_bin_type_id = instance_builder.add_bin_type(60, 60);
        if (costs) {
            instance_builder.set_bin_type_cost(large_bin_type_id, 1);
            instance_builder.set_bin_type_cost(small_bin_type_id, 10);
        }
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(50, 50);
        instance_builder.set_item_type_copies(item_type_id, 2);
        const Instance instance = instance_builder.build();
        EXPECT_DOUBLE_EQ(instance.leftover_price(), (costs? 1.0: 10000.0) / (10000.0 * 10000.0));

        // One item in the small bin and one item in a large bin.
        SolutionBuilder small_solution_builder(instance);
        small_solution_builder.add_bin(small_bin_type_id, 1, CutOrientation::Vertical);
        small_solution_builder.add_node(1, 50);
        small_solution_builder.add_node(2, 50);
        small_solution_builder.set_last_node_item(item_type_id);
        small_solution_builder.add_bin(large_bin_type_id, 1, CutOrientation::Vertical);
        small_solution_builder.add_node(1, 50);
        small_solution_builder.add_node(2, 50);
        small_solution_builder.set_last_node_item(item_type_id);
        const Solution small_solution = small_solution_builder.build();
        // Both items in the same large bin.
        SolutionBuilder large_solution_builder(instance);
        large_solution_builder.add_bin(large_bin_type_id, 1, CutOrientation::Vertical);
        large_solution_builder.add_node(1, 50);
        large_solution_builder.add_node(2, 50);
        large_solution_builder.set_last_node_item(item_type_id);
        large_solution_builder.add_node(2, 100);
        large_solution_builder.set_last_node_item(item_type_id);
        const Solution large_solution = large_solution_builder.build();
        // Each item in its own large bin: the leftovers of the first bin,
        // which isn't the last one, count as well.
        SolutionBuilder two_solution_builder(instance);
        for (int bin_pos = 0; bin_pos < 2; ++bin_pos) {
            two_solution_builder.add_bin(large_bin_type_id, 1, CutOrientation::Vertical);
            two_solution_builder.add_node(1, 50);
            two_solution_builder.add_node(2, 50);
            two_solution_builder.set_last_node_item(item_type_id);
        }
        const Solution two_solution = two_solution_builder.build();
        ASSERT_TRUE(small_solution.feasible());
        ASSERT_TRUE(large_solution.feasible());
        ASSERT_TRUE(two_solution.feasible());

        // The stock left.
        double large_bin = 10000.0 * 10000.0;
        double used_large_bin = 5000.0 * 5000.0 + 2500.0 * 2500.0;
        double full_large_bin = 5000.0 * 5000.0;
        double small_bin = 3600.0 * 3600.0;
        double used_small_bin = 600.0 * 600.0 + 500.0 * 500.0;
        EXPECT_EQ(small_solution.total_leftover_value(), large_bin + used_large_bin + used_small_bin);
        EXPECT_EQ(large_solution.total_leftover_value(), large_bin + full_large_bin + small_bin);
        EXPECT_EQ(two_solution.total_leftover_value(), 2 * used_large_bin + small_bin);
        if (costs) {
            // The large bins are much cheaper. The leftovers of the small bin
            // are refunded at the price of the large bin.
            double price = 1.0 / large_bin;
            EXPECT_NEAR(small_solution.net_cost(),
                    10 - price * used_small_bin
                    + 1 - price * used_large_bin, 1e-9);
            EXPECT_NEAR(large_solution.net_cost(), 1 - price * full_large_bin, 1e-9);
            EXPECT_NEAR(two_solution.net_cost(), 2 * (1 - price * used_large_bin), 1e-9);
            EXPECT_TRUE(small_solution < large_solution);
            EXPECT_TRUE(two_solution < large_solution);
            EXPECT_TRUE(small_solution < two_solution);
        } else {
            // The cost of a bin is its area.
            EXPECT_NEAR(small_solution.net_cost(),
                    3600 - used_small_bin / 10000 + 10000 - used_large_bin / 10000, 1e-9);
            EXPECT_NEAR(large_solution.net_cost(), 10000 - full_large_bin / 10000, 1e-9);
            EXPECT_NEAR(two_solution.net_cost(), 2 * (10000 - used_large_bin / 10000), 1e-9);
            EXPECT_TRUE(small_solution < large_solution);
            EXPECT_TRUE(two_solution < small_solution);
            EXPECT_FALSE(large_solution < small_solution);
            EXPECT_FALSE(small_solution < two_solution);

            OptimizeParameters parameters;
            parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
            const Output output = optimize(instance, parameters);
            ASSERT_TRUE(output.solution_pool.best().feasible());
            EXPECT_EQ(output.solution_pool.best().number_of_items(), 2);
            EXPECT_EQ(output.solution_pool.best().total_leftover_value(), large_bin + full_large_bin + small_bin);
            EXPECT_NEAR(output.solution_pool.best().net_cost(), 10000 - full_large_bin / 10000, 1e-9);
        }
    }
}

TEST(RectangleGuillotine, VariableSizedBinPackingWithLeftoversHardTrim)
{
    // Issue #1065: a 1000 x 1000 bin with a left trim of 1 and an item
    // 700 x 990. With a hard trim, the children of the root of the bin are
    // the nodes whose parent is the root, and the leftover value is the same
    // as with a soft trim.
    std::vector<double> net_costs;
    for (TrimType trim_type: {TrimType::Hard, TrimType::Soft}) {
        InstanceBuilder instance_builder;
        instance_builder.set_objective(packingsolver::Objective::VariableSizedBinPackingWithLeftovers);
        instance_builder.set_number_of_stages(3);
        packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(1000, 1000);
        instance_builder.set_bin_type_cost(bin_type_id, 100);
        instance_builder.add_trims(
                bin_type_id,
                1, trim_type,
                0, TrimType::Hard,
                0, TrimType::Hard,
                0, TrimType::Hard);
        instance_builder.add_item_type(700, 990, true);
        const Instance instance = instance_builder.build();

        OptimizeParameters parameters;
        parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
        const Output output = optimize(instance, parameters);
        const Solution& solution = output.solution_pool.best();
        ASSERT_TRUE(solution.feasible());
        ASSERT_EQ(solution.number_of_different_bins(), 1);

        const SolutionBin& bin = solution.bin(0);
        for (SolutionNodeId node_id = 0;
                node_id < (SolutionNodeId)bin.nodes.size();
                ++node_id) {
            std::vector<SolutionNodeId> children;
            for (SolutionNodeId child_id = 0;
                    child_id < (SolutionNodeId)bin.nodes.size();
                    ++child_id) {
                if (bin.nodes[child_id].f == node_id)
                    children.push_back(child_id);
            }
            EXPECT_EQ(bin.nodes[node_id].children, children);
        }
        EXPECT_GT(bin.leftover_value, 0);
        net_costs.push_back(solution.net_cost());
    }
    EXPECT_DOUBLE_EQ(net_costs[0], net_costs[1]);
}

TEST(RectangleGuillotine, SolutionRoadef2018ExtraCut)
{
    // With the 'Roadef2018' cut type, the extra cut of the last stage
    // separates at most two items (and a waste).
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::Roadef2018);
    packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(10, 10);
    instance_builder.set_item_type_copies(item_type_id, 3);
    instance_builder.add_bin_type(30, 20);
    Instance instance = instance_builder.build();

    // Two items in a second-level sub-plate.
    SolutionBuilder solution_builder_1(instance);
    solution_builder_1.add_bin(0, 1, CutOrientation::Vertical);
    solution_builder_1.add_node(1, 30);
    solution_builder_1.add_node(2, 10);
    solution_builder_1.add_node(3, 10);
    solution_builder_1.set_last_node_item(0);
    solution_builder_1.add_node(3, 20);
    solution_builder_1.set_last_node_item(0);
    Solution solution_1 = solution_builder_1.build();
    EXPECT_TRUE(solution_1.number_of_stages_feasible());
    EXPECT_TRUE(solution_1.feasible());

    // Three items in a second-level sub-plate.
    SolutionBuilder solution_builder_2(instance);
    solution_builder_2.add_bin(0, 1, CutOrientation::Vertical);
    solution_builder_2.add_node(1, 30);
    solution_builder_2.add_node(2, 10);
    solution_builder_2.add_node(3, 10);
    solution_builder_2.set_last_node_item(0);
    solution_builder_2.add_node(3, 20);
    solution_builder_2.set_last_node_item(0);
    solution_builder_2.add_node(3, 30);
    solution_builder_2.set_last_node_item(0);
    Solution solution_2 = solution_builder_2.build();
    EXPECT_FALSE(solution_2.number_of_stages_feasible());
    EXPECT_FALSE(solution_2.feasible());
}

TEST(RectangleGuillotine, AddTrimsAcceptsValidRightTrim)
{
    // Bin 50x100 (width < height, so a bug comparing right_trim against the
    // bin's height instead of its width would go unnoticed here too if it
    // wrongly *rejected* something valid - this trim leaves 20 of usable
    // width (50 - 10 - 20 = 20 > 0), well within either dimension.
    InstanceBuilder instance_builder;
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(50, 100);
    EXPECT_NO_THROW(instance_builder.add_trims(
            bin_type_id,
            10, TrimType::Hard,
            20, TrimType::Hard,
            0, TrimType::Hard,
            0, TrimType::Hard));
}

TEST(RectangleGuillotine, AddTrimsRejectsRightTrimExceedingWidthNotHeight)
{
    // Bin 50x100. left_trim=0, right_trim=60: the right trim alone already
    // exceeds the bin's *width* (50), which must be rejected - but a bug
    // comparing against the bin's *height* (100) instead would wrongly
    // accept it (60 <= 100), since width and height differ here.
    InstanceBuilder instance_builder;
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(50, 100);
    EXPECT_THROW(
            instance_builder.add_trims(
                    bin_type_id,
                    0, TrimType::Hard,
                    60, TrimType::Hard,
                    0, TrimType::Hard,
                    0, TrimType::Hard),
            std::invalid_argument);
}

TEST(RectangleGuillotine, AddTrimsRejectsTrimsConsumingWholeWidth)
{
    // Bin 50x100. left_trim=0, right_trim=50: consumes the entire width,
    // leaving zero usable space - must be rejected, matching how the other
    // three trims each reject consuming their entire dimension.
    InstanceBuilder instance_builder;
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(50, 100);
    EXPECT_THROW(
            instance_builder.add_trims(
                    bin_type_id,
                    0, TrimType::Hard,
                    50, TrimType::Hard,
                    0, TrimType::Hard,
                    0, TrimType::Hard),
            std::invalid_argument);
}

namespace
{

Instance read_json(const std::string& json)
{
    std::stringstream ss(json);
    InstanceBuilder instance_builder;
    instance_builder.read(ss);
    return instance_builder.build();
}

const std::string BIN_AND_ITEM_TYPES = R"(
        "bin_types": [{"width": 100, "height": 50}],
        "item_types": [{"width": 10, "height": 10}]
)";

}

TEST(RectangleGuillotine, ReadUnknownEnumValues)
{
    // Unrecognized values are rejected, instead of being ignored or leaving
    // the value uninitialized.
    for (const std::string& parameter: {
            R"("cut_type": "inexact")",
            R"("first_stage_orientation": "diagonal")"}) {
        EXPECT_THROW(
                read_json("{\"objective\": \"bin-packing\", " + parameter + ", " + BIN_AND_ITEM_TYPES + "}"),
                std::invalid_argument);
    }
    EXPECT_THROW(
            read_json(R"({
                "objective": "bin-packing",
                "bin_types": [{"width": 100, "height": 50, "left_trim": 5, "left_trim_type": "medium"}],
                "item_types": [{"width": 10, "height": 10}]})"),
            std::invalid_argument);
    Instance instance = read_json(R"({
            "objective": "bin-packing",
            "cut_type": "exact",
            "first_stage_orientation": "any",
            "bin_types": [{"width": 100, "height": 50, "left_trim": 5, "left_trim_type": "soft"}],
            "item_types": [{"width": 10, "height": 10}]})");
    EXPECT_EQ(instance.parameters().cut_type, CutType::Exact);
    EXPECT_EQ(instance.parameters().first_stage_orientation, CutOrientation::Any);
    EXPECT_EQ(instance.bin_type(0).left_trim_type, TrimType::Soft);
}

TEST(RectangleGuillotine, ReadUnlimitedNumberOfStages)
{
    // The number of stages is read before the bin types: the bound is
    // computed when the instance is built.
    Instance instance = read_json(
            "{\"objective\": \"bin-packing\", \"number_of_stages\": \"unlimited\", "
            + BIN_AND_ITEM_TYPES + "}");
    EXPECT_EQ(instance.parameters().number_of_stages, 150);
    EXPECT_TRUE(instance.number_of_stages_unlimited());
    EXPECT_EQ(instance.parameters().cut_type, CutType::Exact);
    EXPECT_EQ(instance.parameters().first_stage_orientation, CutOrientation::Any);
    // The unlimited number of stages overrides the cut type and the first
    // stage orientation.
    instance = read_json(
            "{\"objective\": \"bin-packing\", \"number_of_stages\": \"unlimited\", "
            "\"cut_type\": \"non-exact\", \"first_stage_orientation\": \"vertical\", "
            + BIN_AND_ITEM_TYPES + "}");
    EXPECT_EQ(instance.parameters().cut_type, CutType::Exact);
    EXPECT_EQ(instance.parameters().first_stage_orientation, CutOrientation::Any);
    EXPECT_EQ(instance.parameters().number_of_stages, 150);
}

TEST(RectangleGuillotine, ReadCuttingCosts)
{
    // Without 'number_of_stages' and 'cut_type': the defaults, 3 stages and
    // non-exact cuts, so 5 cutting costs.
    Instance instance = read_json(
            "{\"objective\": \"bin-packing-cutting-cost\", "
            "\"cutting_costs\": [{\"fixed\": 10, \"variable\": 1}, {\"fixed\": 5, \"variable\": 2}], "
            + BIN_AND_ITEM_TYPES + "}");
    ASSERT_EQ(instance.parameters().cutting_costs.size(), 5);
    EXPECT_EQ(instance.parameters().cutting_costs[0].fixed, 10);
    EXPECT_EQ(instance.parameters().cutting_costs[1].variable, 2);
    EXPECT_EQ(instance.parameters().cutting_costs[4].fixed, 0);
    // 2 stages and exact cuts: at most 3 cutting costs.
    EXPECT_THROW(
            read_json(
                "{\"objective\": \"bin-packing-cutting-cost\", "
                "\"number_of_stages\": 2, \"cut_type\": \"exact\", "
                "\"cutting_costs\": [{\"fixed\": 1, \"variable\": 1}, {\"fixed\": 1, \"variable\": 1}, "
                "{\"fixed\": 1, \"variable\": 1}, {\"fixed\": 1, \"variable\": 1}], "
                + BIN_AND_ITEM_TYPES + "}"),
            std::invalid_argument);
    // Without cutting costs, all are 0.
    instance = read_json("{\"objective\": \"bin-packing\", " + BIN_AND_ITEM_TYPES + "}");
    ASSERT_EQ(instance.parameters().cutting_costs.size(), 5);
    EXPECT_EQ(instance.parameters().cutting_costs[0].fixed, 0);
}

TEST(RectangleGuillotine, InstanceBuilderCropBinType)
{
    // Bin 100x100 with trims of 10 and three defects, cropped to 60x70.
    InstanceBuilder instance_builder;
    instance_builder.add_item_type(10, 10);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100);
    instance_builder.add_trims(
            bin_type_id,
            10, TrimType::Hard,
            10, TrimType::Soft,
            10, TrimType::Hard,
            40, TrimType::Hard);
    // Inside the part kept.
    instance_builder.add_defect(bin_type_id, 20, 20, 10, 10);
    // Across the right side of the part kept.
    instance_builder.add_defect(bin_type_id, 50, 30, 20, 50);
    // Outside the part kept.
    instance_builder.add_defect(bin_type_id, 80, 20, 10, 10);
    instance_builder.crop_bin_type(bin_type_id, 60, 70);
    Instance instance = instance_builder.build();

    const BinType& bin_type = instance.bin_type(bin_type_id);
    EXPECT_EQ(bin_type.rect.w, 60);
    EXPECT_EQ(bin_type.rect.h, 70);
    EXPECT_EQ(bin_type.left_trim, 10);
    EXPECT_EQ(bin_type.right_trim, 0);
    EXPECT_EQ(bin_type.bottom_trim, 10);
    // The top trim was from 60 to 100.
    EXPECT_EQ(bin_type.top_trim, 10);
    EXPECT_EQ(bin_type.top_trim_type, TrimType::Hard);
    ASSERT_EQ(bin_type.defects.size(), 2);
    EXPECT_EQ(bin_type.defects[0].pos.x, 20);
    EXPECT_EQ(bin_type.defects[0].rect.w, 10);
    EXPECT_EQ(bin_type.defects[1].pos.x, 50);
    EXPECT_EQ(bin_type.defects[1].pos.y, 30);
    EXPECT_EQ(bin_type.defects[1].rect.w, 10);
    EXPECT_EQ(bin_type.defects[1].rect.h, 40);
}

TEST(RectangleGuillotine, WriteJsonRoundTripGoals)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_knapsack_goal(1.0445144262560912);
    instance_builder.set_knapsack_cutoff(0.98765432101234567);
    instance_builder.add_bin_type(100, 100);
    instance_builder.add_item_type(10, 10);
    const Instance instance = instance_builder.build();

    fs::path path = fs::temp_directory_path() / fs::unique_path();
    std::string json_path = path.string() + ".json";
    instance.write(json_path, packingsolver::InstanceFormat::Json);

    InstanceBuilder read_instance_builder;
    read_instance_builder.read(json_path);
    const Instance read_instance = read_instance_builder.build();

    fs::remove(json_path);

    EXPECT_EQ(read_instance.objective(), packingsolver::Objective::Knapsack);
    EXPECT_EQ(read_instance.knapsack_goal(), 1.0445144262560912);
    EXPECT_EQ(read_instance.knapsack_cutoff(), 0.98765432101234567);
}

TEST(RectangleGuillotine, WriteJsonUnlimitedStages)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_number_of_stages_unlimited();
    instance_builder.add_bin_type(100, 100);
    instance_builder.add_item_type(10, 10);
    const Instance instance = instance_builder.build();

    fs::path path = fs::temp_directory_path() / fs::unique_path();
    std::string json_path = path.string() + ".json";
    instance.write(json_path, packingsolver::InstanceFormat::Json);

    // The upper bound on the number of stages computed by the builder isn't
    // written.
    std::ifstream file(json_path);
    std::stringstream content;
    content << file.rdbuf();
    file.close();
    EXPECT_NE(content.str().find("\"number_of_stages\": \"unlimited\""), std::string::npos);

    InstanceBuilder read_instance_builder;
    read_instance_builder.read(json_path);
    const Instance read_instance = read_instance_builder.build();

    fs::remove(json_path);

    EXPECT_TRUE(read_instance.number_of_stages_unlimited());
    EXPECT_EQ(read_instance.parameters().number_of_stages, instance.parameters().number_of_stages);
}

TEST(RectangleGuillotine, WriteCsvUnlimitedStages)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_number_of_stages_unlimited();
    instance_builder.add_bin_type(100, 100);
    instance_builder.add_item_type(10, 10);
    const Instance instance = instance_builder.build();

    fs::path path = fs::temp_directory_path() / fs::unique_path();
    instance.write(path.string(), packingsolver::InstanceFormat::Csv);

    // The upper bound on the number of stages computed by the builder isn't
    // written.
    std::ifstream file(path.string() + "_parameters.csv");
    std::stringstream content;
    content << file.rdbuf();
    file.close();
    EXPECT_NE(content.str().find("number_of_stages,unlimited\n"), std::string::npos);

    InstanceBuilder read_instance_builder;
    read_instance_builder.read_item_types(path.string() + "_items.csv");
    read_instance_builder.read_bin_types(path.string() + "_bins.csv");
    read_instance_builder.read_parameters(path.string() + "_parameters.csv");
    const Instance read_instance = read_instance_builder.build();

    for (const std::string& suffix: {"_items.csv", "_bins.csv", "_defects.csv", "_parameters.csv"})
        fs::remove(path.string() + suffix);

    EXPECT_TRUE(read_instance.number_of_stages_unlimited());
    EXPECT_EQ(read_instance.parameters().number_of_stages, instance.parameters().number_of_stages);
}

TEST(RectangleGuillotine, WriteCsvRoundTripGoals)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_knapsack_goal(1.0445144262560912);
    instance_builder.set_knapsack_cutoff(0.98765432101234567);
    instance_builder.add_bin_type(100, 100);
    instance_builder.add_item_type(10, 10);
    const Instance instance = instance_builder.build();

    fs::path path = fs::temp_directory_path() / fs::unique_path();
    instance.write(path.string(), packingsolver::InstanceFormat::Csv);

    InstanceBuilder read_instance_builder;
    read_instance_builder.read_item_types(path.string() + "_items.csv");
    read_instance_builder.read_bin_types(path.string() + "_bins.csv");
    read_instance_builder.read_parameters(path.string() + "_parameters.csv");
    const Instance read_instance = read_instance_builder.build();

    for (const std::string& suffix: {"_items.csv", "_bins.csv", "_defects.csv", "_parameters.csv"})
        fs::remove(path.string() + suffix);

    EXPECT_EQ(read_instance.objective(), packingsolver::Objective::Knapsack);
    EXPECT_EQ(read_instance.knapsack_goal(), 1.0445144262560912);
    EXPECT_EQ(read_instance.knapsack_cutoff(), 0.98765432101234567);
}

/**
 * "Algorithms" section of the JSON output: with the reduction, it only
 * contains the entry of the reduction, which contains the ones of the
 * algorithms run on the reduced instance.
 */
TEST(RectangleGuillotineJsonOutput, Algorithms)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100);
    instance_builder.set_bin_type_copies(bin_type_id, 10);
    for (int length: {51, 47, 43, 38, 34, 29}) {
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(length, 90 - length);
        instance_builder.set_item_type_copies(item_type_id, 2);
    }
    const Instance instance = instance_builder.build();

    for (packingsolver::OptimizationMode optimization_mode: {
            packingsolver::OptimizationMode::NotAnytimeSequential,
            packingsolver::OptimizationMode::NotAnytimeDeterministic,
            packingsolver::OptimizationMode::NotAnytime}) {
        for (bool reduce: {false, true}) {
            OptimizeParameters parameters;
            parameters.verbosity_level = 0;
            parameters.optimization_mode = optimization_mode;
            parameters.reduction_parameters.reduce = reduce;
            parameters.write_json_output = true;
            const Output output = optimize(instance, parameters);

            ASSERT_TRUE(output.json.contains("Algorithms"));
            nlohmann::json algorithms = output.json["Algorithms"];
            EXPECT_EQ(algorithms.contains("Reduction"), reduce);
            if (reduce) {
                EXPECT_EQ(algorithms.size(), 1);
                ASSERT_TRUE(algorithms["Reduction"].contains("Algorithms"));
                algorithms = nlohmann::json(algorithms["Reduction"]["Algorithms"]);
            }
            EXPECT_GE(algorithms.size(), 2);
            for (const auto& entry: algorithms.items()) {
                EXPECT_TRUE(entry.value().contains("Time")) << entry.key();
                EXPECT_TRUE(entry.value().contains("Solution")) << entry.key();
                // No information on the subproblems.
                EXPECT_FALSE(entry.value().contains("Algorithms")) << entry.key();
            }
        }
    }

    // Not recorded by default.
    OptimizeParameters parameters;
    parameters.verbosity_level = 0;
    parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    EXPECT_TRUE(optimize(instance, parameters).json.is_null());
}
