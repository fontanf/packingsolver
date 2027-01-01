#include "packingsolver/boxstacks/instance_builder.hpp"
#include "packingsolver/boxstacks/optimize.hpp"
#include "packingsolver/boxstacks/solution.hpp"
#include "packingsolver/boxstacks/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::boxstacks;
namespace fs = boost::filesystem;

TEST(BoxStacks, BinCopies)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::VariableSizedBinPacking);
    packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(1, 1, 1);
    instance_builder.set_item_type_copies(item_type_id, 10);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(10, 10, 10);
    instance_builder.set_bin_type_copies(bin_type_id, 10);
    const Instance instance = instance_builder.build();
    SolutionBuilder solution_builder(instance);
    solution_builder.add_bin(0, 2);
    Solution solution = solution_builder.build();
    EXPECT_EQ(solution.number_of_bins(), 2);
    EXPECT_EQ(solution.bin_copies(0), 2);
}

TEST(BoxStacks, SolutionBuilderTwoBinsBuiltAtOnce)
{
    // 'SolutionBuilder::build' computes the indicators of a multi-bin
    // solution one bin at a time, and each pass recomputes the aggregate
    // feasibility over every bin, including the ones not sized yet; this
    // read past the end of their empty per-group weight vectors (an access
    // violation on Windows, caught by _GLIBCXX_ASSERTIONS elsewhere). Every
    // multi-bin solution rebuilt from another instance goes through here:
    // Reduction::unreduce_solution, InstanceFlipper::unflip_solution.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(4, 4, 4);
    instance_builder.set_item_type_copies(item_type_id, 2);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(5, 5, 5);
    instance_builder.set_bin_type_copies(bin_type_id, 2);
    const Instance instance = instance_builder.build();
    SolutionBuilder solution_builder(instance);
    for (packingsolver::BinPos bin_pos = 0; bin_pos < 2; ++bin_pos) {
        solution_builder.add_bin(bin_type_id, 1);
        solution_builder.add_stack(bin_pos, 0, 4, 0, 4);
        solution_builder.add_item(bin_pos, 0, item_type_id, packingsolver::boxstacks::Rotation::XYZ);
    }
    Solution solution = solution_builder.build();
    EXPECT_EQ(solution.number_of_bins(), 2);
    EXPECT_EQ(solution.number_of_items(), 2);
    EXPECT_TRUE(solution.feasible());
    EXPECT_TRUE(solution.full());
}

struct BoxStacksSolutionBuilderReadTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
    packingsolver::BinPos number_of_bins;
};

inline std::ostream& operator<<(std::ostream& os, const BoxStacksSolutionBuilderReadTestParams& test_params)
{
    os << test_params.certificate_path;
    return os;
}

class BoxStacksSolutionBuilderReadTest: public testing::TestWithParam<BoxStacksSolutionBuilderReadTestParams> { };

TEST_P(BoxStacksSolutionBuilderReadTest, BoxStacksSolutionBuilderRead)
{
    // Reading a certificate with several bins goes through
    // 'SolutionBuilder::build' with every bin already added, the same way
    // 'Reduction::unreduce_solution' and 'InstanceFlipper::unflip_solution'
    // rebuild a solution; see 'SolutionBuilderTwoBinsBuiltAtOnce'.
    BoxStacksSolutionBuilderReadTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    SolutionBuilder solution_builder(instance);
    solution_builder.read(test_params.certificate_path.string());
    Solution solution = solution_builder.build();
    EXPECT_EQ(solution.number_of_bins(), test_params.number_of_bins);
    EXPECT_TRUE(solution.full());
    EXPECT_TRUE(solution.feasible());
}

INSTANTIATE_TEST_SUITE_P(
        BoxStacks,
        BoxStacksSolutionBuilderReadTest,
        testing::ValuesIn(std::vector<BoxStacksSolutionBuilderReadTestParams>{
            {
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_postal_cartons_eur_pallets" / "items.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_postal_cartons_eur_pallets" / "bins.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_postal_cartons_eur_pallets" / "parameters.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_postal_cartons_eur_pallets" / "solution.csv",
                2,
            }, {
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_two_item_types_pallets_time_limit" / "items.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_two_item_types_pallets_time_limit" / "bins.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_two_item_types_pallets_time_limit" / "parameters.csv",
                fs::path("data") / "boxstacks" / "tests" / "bin_packing_two_item_types_pallets_time_limit" / "solution.csv",
                2,
            }}));

TEST(BoxStacks, CheckStackNestingHeight)
{
    // Three nested boxes of height 4 and nesting height 1: the stack is
    // 4 + 3 + 3 = 10 high.
    for (packingsolver::Length bin_z: {10, 9}) {
        InstanceBuilder instance_builder;
        instance_builder.set_objective(packingsolver::Objective::BinPacking);
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(5, 5, 4);
        instance_builder.set_item_type_nesting_height(item_type_id, 1);
        instance_builder.set_item_type_copies(item_type_id, 3);
        instance_builder.add_bin_type(5, 5, bin_z);
        const Instance instance = instance_builder.build();
        Solution solution(instance);
        std::vector<std::pair<packingsolver::ItemTypeId, Rotation>> stack(
                3, {item_type_id, Rotation::XYZ});
        EXPECT_EQ(solution.check_stack(0, stack), bin_z >= 10);
    }
}

TEST(BoxStacks, InstanceBuilderCropBinType)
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

TEST(BoxStacks, WriteJsonRoundTripGoals)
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

TEST(BoxStacks, WriteCsvRoundTripGoals)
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
TEST(BoxStacksJsonOutput, Algorithms)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100, 100);
    instance_builder.set_bin_type_copies(bin_type_id, 10);
    for (int length: {51, 47, 43, 38, 34, 29}) {
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(length, 90 - length, 50);
        instance_builder.set_item_type_stackability_id(item_type_id, item_type_id);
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

/** The memory limit stops the optimization, and the memory used is reported. */
TEST(BoxStacksMemoryLimit, Reached)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(1500, 1507, 1514);
    instance_builder.set_bin_type_copies(bin_type_id, 4);
    for (int i = 0; i < 60; ++i) {
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(
                150 + (i * 137) % 401,
                150 + (i * 211) % 401,
                150 + (i * 293) % 401);
        instance_builder.set_item_type_stackability_id(item_type_id, item_type_id);
        instance_builder.set_item_type_copies(item_type_id, 5);
    }
    const Instance instance = instance_builder.build();

    OptimizeParameters parameters;
    parameters.verbosity_level = 0;
    parameters.timer.set_time_limit(20);
    parameters.memory_limit_megabytes = 1;
    const Output output = optimize(instance, parameters);
    EXPECT_GE(output.maximum_memory_megabytes, parameters.memory_limit_megabytes);
    EXPECT_LT(output.time, 20);
    EXPECT_EQ(output.to_json()["MaximumMemory"], output.maximum_memory_megabytes.load());
}
