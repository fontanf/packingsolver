#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineColumnGenerationStripsTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path defects_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(std::ostream& os, const RectangleGuillotineColumnGenerationStripsTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineColumnGenerationStripsTest: public testing::TestWithParam<RectangleGuillotineColumnGenerationStripsTestParams> { };

void test_column_generation_strips(
        const RectangleGuillotineColumnGenerationStripsTestParams& test_params,
        bool use_cutting_planes)
{
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_defects(test_params.defects_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_column_generation_strips = true;
    optimize_parameters.column_generation_strips_use_cutting_planes = use_cutting_planes;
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

std::vector<RectangleGuillotineColumnGenerationStripsTestParams> column_generation_strips_test_params()
{
    return std::vector<RectangleGuillotineColumnGenerationStripsTestParams>{
            {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_trims" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_trims" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_trims" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_trims" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr_cut_thickness" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_1rvr_cut_thickness" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_cut_thickness" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_cut_thickness" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_cut_thickness" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_cut_thickness" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_cut_thickness" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_cut_thickness" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho_2" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho_2" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho_2" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nho_2" / "solution.csv",
            }, {
                // From the instance of #911 which 'sequential_strips_onedimensional'
                // passes to 'column_generation_strips'. The pricing looped
                // forever: when the bound of a strip width exceeded the
                // threshold by less than the tolerance, the next width wasn't
                // smaller.
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_y_column_generation_strips_minimum_waste_length" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_y_column_generation_strips_minimum_waste_length" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_y_column_generation_strips_minimum_waste_length" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "open_dimension_y_column_generation_strips_minimum_waste_length" / "solution.csv",
            }};
}

TEST_P(RectangleGuillotineColumnGenerationStripsTest, RectangleGuillotineColumnGenerationStrips)
{
    test_column_generation_strips(GetParam(), false);
}

TEST_P(RectangleGuillotineColumnGenerationStripsTest, RectangleGuillotineColumnGenerationStripsCuttingPlanes)
{
    test_column_generation_strips(GetParam(), true);
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineColumnGenerationStrips,
        RectangleGuillotineColumnGenerationStripsTest,
        testing::ValuesIn(column_generation_strips_test_params()));
