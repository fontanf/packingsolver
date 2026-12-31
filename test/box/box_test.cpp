#include "packingsolver/box/instance_builder.hpp"
#include "packingsolver/box/optimize.hpp"
#include "packingsolver/box/post_process.hpp"
#include "packingsolver/box/solution_builder.hpp"
#include "algorithms/leftover.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::box;
namespace fs = boost::filesystem;

struct BoxOptimizeTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(std::ostream& os, const BoxOptimizeTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class BoxOptimizeTest: public testing::TestWithParam<BoxOptimizeTestParams> { };

TEST_P(BoxOptimizeTest, BoxOptimize)
{
    BoxOptimizeTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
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
        Box,
        BoxOptimizeTest,
        testing::ValuesIn(std::vector<BoxOptimizeTestParams>{
            {
                // The lower bound of 'VariableSizedBinPacking' (the
                // one-dimensional trivial bound, which every problem type
                // uses through its one-dimensional relaxation) used to
                // require the optional bins alone to cover the items,
                // ignoring that the mandatory bins of a bin type with a
                // positive 'copies_min' hold items too. No two items fit in
                // the same bin: the optimum uses three bins of type 1
                // (cost 3), but the bound was 4.
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "items.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "bins.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "parameters.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_mandatory_bins" / "solution.csv",
            }, {
                // A bin type with two mandatory bins: the two items fit in
                // one of them, but the other must be in the solution too,
                // empty. Most algorithms used to stop once all the items
                // were packed, without the second mandatory bin.
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "items.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "bins.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "parameters.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_unused_mandatory_bins" / "solution.csv",
            }, {
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_two_bin_types" / "items.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_two_bin_types" / "bins.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_two_bin_types" / "parameters.csv",
                fs::path("data") / "box" / "tests" / "variable_sized_bin_packing_two_bin_types" / "solution.csv",
            }}));

TEST(Box, UnlimitedItemCopies)
{
    // Item copies -1: as many copies as the total volume of the bins allows,
    // ceil(3 * 1000 / 64) = 47.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(10, 10, 10);
    instance_builder.set_bin_type_copies(bin_type_id, 3);
    packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(4, 4, 4);
    instance_builder.set_item_type_copies(item_type_id, -1);
    const Instance instance = instance_builder.build();
    EXPECT_EQ(instance.item_type(item_type_id).copies, 47);
}

TEST(Box, LeftoverModes)
{
    // A 100 x 50 x 40 bin whose items end at x 60, y 20, z 10: the box used
    // in each leftover mode is the box from the origin to the items along
    // the dimensions of the mode, and the whole bin along the others. The
    // leftover is the bin minus this box, cut into boxes for the 'Cut'
    // modes. Its value is its squared volume, or its depth-weighted value.
    struct Case { LeftoverMode leftover_mode; std::array<double, 3> used; bool cut; };
    for (Case c: std::vector<Case>{
            {LeftoverMode::X, {60, 50, 40}, false},
            {LeftoverMode::Y, {100, 20, 40}, false},
            {LeftoverMode::Z, {100, 50, 10}, false},
            {LeftoverMode::XY, {60, 20, 40}, false},
            {LeftoverMode::XZ, {60, 50, 10}, false},
            {LeftoverMode::YZ, {100, 20, 10}, false},
            {LeftoverMode::XYZ, {60, 20, 10}, false},
            {LeftoverMode::XYCut, {60, 20, 40}, true},
            {LeftoverMode::XZCut, {60, 50, 10}, true},
            {LeftoverMode::YZCut, {100, 20, 10}, true},
            {LeftoverMode::XYZCut, {60, 20, 10}, true},
            // The two items form a single step.
            {LeftoverMode::Staircase, {60, 20, 10}, false}}) {
        for (packingsolver::LeftoverValueType leftover_value_type: {
                packingsolver::LeftoverValueType::SquaredArea,
                packingsolver::LeftoverValueType::Depth}) {
            InstanceBuilder instance_builder;
            instance_builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
            instance_builder.set_leftover_mode(c.leftover_mode);
            instance_builder.set_leftover_value_type(leftover_value_type);
            instance_builder.add_bin_type(100, 50, 40);
            packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(30, 20, 10);
            instance_builder.set_item_type_copies(item_type_id, 2);
            const Instance instance = instance_builder.build();
            SolutionBuilder solution_builder(instance);
            solution_builder.add_bin(0, 1);
            solution_builder.add_item(0, item_type_id, {0, 0, 0}, Rotation::XYZ);
            solution_builder.add_item(0, item_type_id, {30, 0, 0}, Rotation::XYZ);
            const Solution solution = solution_builder.build();
            EXPECT_TRUE(solution.feasible());
            packingsolver::Volume used = (packingsolver::Volume)(c.used[0] * c.used[1] * c.used[2]);
            double expected_leftover_value = 0;
            if (leftover_value_type == packingsolver::LeftoverValueType::SquaredArea) {
                if (c.cut) {
                    // The best cut into boxes for the squared volumes.
                    expected_leftover_value = packingsolver::cut_leftover_value<3>(
                            {100, 50, 40},
                            c.used,
                            [](const std::array<double, 3>& box)
                            {
                                double volume = box[0] * box[1] * box[2];
                                return volume * volume;
                            });
                } else {
                    double volume = 100 * 50 * 40 - used;
                    expected_leftover_value = volume * volume;
                }
            } else {
                expected_leftover_value = (c.cut)?
                    packingsolver::cut_leftover_value<3>({100, 50, 40}, c.used):
                    packingsolver::leftover_value<3>({100, 50, 40}, c.used);
            }
            EXPECT_NEAR(solution.leftover_value(), expected_leftover_value, 1e-6 * expected_leftover_value)
                << c.leftover_mode << " " << leftover_value_type;
            EXPECT_EQ(solution.waste(), used - 2 * 30 * 20 * 10) << c.leftover_mode;
        }
    }
}

TEST(Box, LeftoverModeStaircase)
{
    // A 10 x 10 x 10 bin with a 5 x 5 x 10 item at the origin and a 5 x 5 x 5
    // item next to it along x: the staircase is the union of the boxes
    // 5 x 5 x 10 and 10 x 5 x 5, of volume 375, so the leftover is 625; with
    // 'XYZ', the used box is the bounding box 10 x 5 x 10 of the items.
    for (packingsolver::LeftoverValueType leftover_value_type: {
            packingsolver::LeftoverValueType::SquaredArea,
            packingsolver::LeftoverValueType::Depth}) {
        InstanceBuilder instance_builder;
        instance_builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
        instance_builder.set_leftover_mode(LeftoverMode::Staircase);
        instance_builder.set_leftover_value_type(leftover_value_type);
        instance_builder.add_bin_type(10, 10, 10);
        packingsolver::ItemTypeId item_type_id_1 = instance_builder.add_item_type(5, 5, 10);
        packingsolver::ItemTypeId item_type_id_2 = instance_builder.add_item_type(5, 5, 5);
        const Instance instance = instance_builder.build();
        SolutionBuilder solution_builder(instance);
        solution_builder.add_bin(0, 1);
        solution_builder.add_item(0, item_type_id_1, {0, 0, 0}, Rotation::XYZ);
        solution_builder.add_item(0, item_type_id_2, {5, 0, 0}, Rotation::XYZ);
        const Solution solution = solution_builder.build();
        EXPECT_TRUE(solution.feasible());
        double expected_leftover_value = (leftover_value_type == packingsolver::LeftoverValueType::SquaredArea)?
            625.0 * 625.0:
            packingsolver::staircase_leftover_value<3>(
                    leftover_value_type, {10, 10, 10}, {{5, 5, 10}, {10, 5, 5}});
        EXPECT_NEAR(solution.leftover_value(), expected_leftover_value, 1e-9 * expected_leftover_value)
            << leftover_value_type;
        EXPECT_GT(
                solution.leftover_value(),
                packingsolver::box::leftover_value(leftover_value_type, LeftoverMode::XYZ, {10, 10, 10}, 10, 5, 10));
        // The waste is measured in the staircase.
        EXPECT_EQ(solution.waste(), 0);
    }
}

TEST(Box, ReoptimizeNonLastBinsLeftovers)
{
    // Two 10 x 10 x 10 bins and three 5 x 5 x 5 items. In the first bin of
    // the solution, the two items are in opposite corners: the leftover value
    // of the bin is 0. Re-optimized, they are next to each other, with the
    // tree search and with the tree search with maximal spaces, used by the
    // post-process of 'optimize'.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(10, 10, 10);
    instance_builder.set_bin_type_copies(bin_type_id, 2);
    packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(5, 5, 5);
    instance_builder.set_item_type_copies(item_type_id, 3);
    const Instance instance = instance_builder.build();

    SolutionBuilder solution_builder(instance);
    solution_builder.add_bin(bin_type_id, 1);
    solution_builder.add_item(0, item_type_id, {0, 0, 0}, Rotation::XYZ);
    solution_builder.add_item(0, item_type_id, {5, 5, 5}, Rotation::XYZ);
    solution_builder.add_bin(bin_type_id, 1);
    solution_builder.add_item(1, item_type_id, {0, 0, 0}, Rotation::XYZ);
    const Solution solution = solution_builder.build();
    ASSERT_TRUE(solution.feasible());
    EXPECT_EQ(solution.bin(0).leftover_value, 0);
    EXPECT_EQ(solution.bin(0).staircase_leftover_value, 0);

    for (bool use_tree_search_maximal_spaces: {false, true}) {
        OptimizeParameters parameters;
        parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
        parameters.use_tree_search = !use_tree_search_maximal_spaces;
        parameters.use_tree_search_maximal_spaces = use_tree_search_maximal_spaces;
        const Solution new_solution = reoptimize_non_last_bins_leftovers(solution, parameters);
        ASSERT_TRUE(new_solution.feasible());
        EXPECT_EQ(new_solution.number_of_bins(), 2);
        EXPECT_EQ(new_solution.bin(0).leftover_value, (1000.0 - 250) * (1000.0 - 250))
            << "use_tree_search_maximal_spaces " << use_tree_search_maximal_spaces;
        EXPECT_EQ(new_solution.bin(0).staircase_leftover_value, 1000 - 250)
            << "use_tree_search_maximal_spaces " << use_tree_search_maximal_spaces;
        EXPECT_EQ(new_solution.leftover_value(), solution.leftover_value());
        EXPECT_TRUE(solution < new_solution);
    }
}

TEST(Box, LeftoverModeJson)
{
    // The leftover mode is read from the JSON format, and written to it.
    std::stringstream ss(R"({"objective": "bin-packing-with-leftovers", "leftover_mode": "XZ",
        "bin_types": [{"x": 10, "y": 10, "z": 10}], "item_types": [{"x": 5, "y": 5, "z": 5}]})");
    InstanceBuilder instance_builder;
    instance_builder.read(ss);
    const Instance instance = instance_builder.build();
    EXPECT_EQ(instance.parameters().leftover_mode, LeftoverMode::XZ);
    // The default.
    InstanceBuilder default_builder;
    default_builder.add_bin_type(10, 10, 10);
    default_builder.add_item_type(5, 5, 5);
    EXPECT_EQ(default_builder.build().parameters().leftover_mode, LeftoverMode::XYZ);
}

TEST(Box, InstanceBuilderCropBinType)
{
    InstanceBuilder instance_builder;
    instance_builder.add_item_type(10, 10, 10);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 90, 80);
    instance_builder.crop_bin_type(bin_type_id, 60, 50, 40);
    Instance instance = instance_builder.build();

    const BinType& bin_type = instance.bin_type(bin_type_id);
    EXPECT_EQ(bin_type.box.x, 60);
    EXPECT_EQ(bin_type.box.y, 50);
    EXPECT_EQ(bin_type.box.z, 40);
}

TEST(Box, WriteJsonRoundTripGoals)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_knapsack_goal(1.0445144262560912);
    instance_builder.set_knapsack_cutoff(0.98765432101234567);
    instance_builder.add_bin_type(100, 100, 100);
    instance_builder.add_item_type(10, 10, 10);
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

TEST(Box, WriteCsvRoundTripGoals)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_knapsack_goal(1.0445144262560912);
    instance_builder.set_knapsack_cutoff(0.98765432101234567);
    instance_builder.add_bin_type(100, 100, 100);
    instance_builder.add_item_type(10, 10, 10);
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
TEST(BoxJsonOutput, Algorithms)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100, 100);
    instance_builder.set_bin_type_copies(bin_type_id, 10);
    for (int length: {51, 47, 43, 38, 34, 29}) {
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(length, 90 - length, 50);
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
