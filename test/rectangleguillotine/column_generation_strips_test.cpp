#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"
#include "rectangleguillotine/column_generation_strips.hpp"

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

namespace
{

/**
 * Bin 1000x'bin_length', first stage orientation 'Any', and four oriented items of width
 * 500 and heights 40, 60, 30 and 70: the items fill a length of 100 with two
 * vertical strips (40 + 60 and 30 + 70), but not with horizontal strips.
 *
 * If 'transpose' is true, the widths and the heights are swapped, and the items
 * fill this length with two horizontal strips, but not with vertical strips.
 */
Instance two_strips_instance(
        packingsolver::Objective objective,
        bool transpose,
        packingsolver::Length bin_length = 100)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(objective);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Any);
    if (!transpose) {
        instance_builder.add_bin_type(1000, bin_length);
    } else {
        instance_builder.add_bin_type(bin_length, 1000);
    }
    for (packingsolver::Length length: {40, 60, 30, 70}) {
        if (!transpose) {
            instance_builder.add_item_type(500, length, true);
        } else {
            instance_builder.add_item_type(length, 500, true);
        }
    }
    return instance_builder.build();
}

}

TEST(RectangleGuillotineColumnGenerationStrips, OpenDimensionBoundCutThicknessFixedOrientation)
{
    // Two items of width 50 fill the bin along its fixed dimension. With a cut
    // thickness of 10, the best value is 50 + 10 + 50 = 110, without a cut
    // after the last strip.
    for (bool transpose: {false, true}) {
        SCOPED_TRACE(transpose);
        InstanceBuilder instance_builder;
        instance_builder.set_objective((!transpose)? packingsolver::Objective::OpenDimensionX: packingsolver::Objective::OpenDimensionY);
        instance_builder.set_number_of_stages(2);
        instance_builder.set_cut_type(CutType::NonExact);
        instance_builder.set_first_stage_orientation((!transpose)? CutOrientation::Vertical: CutOrientation::Horizontal);
        instance_builder.set_cut_thickness(10);
        packingsolver::ItemTypeId item_type_id = (!transpose)?
            instance_builder.add_item_type(50, 100, true):
            instance_builder.add_item_type(100, 50, true);
        instance_builder.set_item_type_copies(item_type_id, 2);
        if (!transpose) {
            instance_builder.add_bin_type(1000, 100);
        } else {
            instance_builder.add_bin_type(100, 1000);
        }
        Instance instance = instance_builder.build();

        ColumnGenerationStripsParameters parameters;
        parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
        Output output = column_generation_strips(instance, parameters);

        const Solution& solution = output.solution_pool.best();
        EXPECT_EQ((!transpose)? solution.width(): solution.height(), 110);
        EXPECT_EQ((!transpose)? output.open_dimension_x_bound: output.open_dimension_y_bound, 110);
    }
}

/** Optimization mode, and whether the instance is transposed. */
class RectangleGuillotineColumnGenerationStripsAnyOrientationTest:
    public testing::TestWithParam<std::tuple<packingsolver::OptimizationMode, bool>> { };

TEST_P(RectangleGuillotineColumnGenerationStripsAnyOrientationTest, KnapsackBound)
{
    Instance instance = two_strips_instance(
            packingsolver::Objective::Knapsack,
            std::get<1>(GetParam()));

    ColumnGenerationStripsParameters parameters;
    parameters.optimization_mode = std::get<0>(GetParam());
    Output output = column_generation_strips(instance, parameters);

    EXPECT_NEAR(output.solution_pool.best().profit(), 100000, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 100000, 1e-6);
}

TEST_P(RectangleGuillotineColumnGenerationStripsAnyOrientationTest, KnapsackInfeasibleOrientation)
{
    // The items are mandatory. If they are not transposed, they fill the bin
    // with two horizontal strips (50 + 50 and 100), but the instance is
    // infeasible with vertical strips.
    bool transpose = std::get<1>(GetParam());
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Any);
    instance_builder.add_bin_type(100, 100);
    packingsolver::ItemTypeId item_type_id_1 = (!transpose)?
        instance_builder.add_item_type(50, 60, true):
        instance_builder.add_item_type(60, 50, true);
    instance_builder.set_item_type_copies(item_type_id_1, 2);
    instance_builder.set_item_type_copies_min(item_type_id_1, 2);
    packingsolver::ItemTypeId item_type_id_2 = (!transpose)?
        instance_builder.add_item_type(100, 40, true):
        instance_builder.add_item_type(40, 100, true);
    instance_builder.set_item_type_copies_min(item_type_id_2, 1);
    Instance instance = instance_builder.build();

    ColumnGenerationStripsParameters parameters;
    parameters.optimization_mode = std::get<0>(GetParam());
    Output output = column_generation_strips(instance, parameters);

    EXPECT_FALSE(output.is_proven_infeasible);
    EXPECT_NEAR(output.solution_pool.best().profit(), 10000, 1e-6);
    EXPECT_NEAR(output.knapsack_bound, 10000, 1e-6);
}

TEST_P(RectangleGuillotineColumnGenerationStripsAnyOrientationTest, OpenDimensionBound)
{
    // With the strips stacked along the open dimension, the best value is 110.
    // The other strips span the whole bin along the open dimension: their value
    // is the length of the bin.
    bool transpose = std::get<1>(GetParam());
    for (packingsolver::Length bin_length: {100, 200}) {
        SCOPED_TRACE(bin_length);
        Instance instance = two_strips_instance(
                (!transpose)? packingsolver::Objective::OpenDimensionY: packingsolver::Objective::OpenDimensionX,
                transpose,
                bin_length);

        ColumnGenerationStripsParameters parameters;
        parameters.optimization_mode = std::get<0>(GetParam());
        Output output = column_generation_strips(instance, parameters);

        packingsolver::Length bound = (!transpose)? output.open_dimension_y_bound: output.open_dimension_x_bound;
        EXPECT_LE(bound, (std::min)(bin_length, (packingsolver::Length)110));
        EXPECT_GE(bound, 100);
    }
}

TEST_P(RectangleGuillotineColumnGenerationStripsAnyOrientationTest, OpenDimensionBoundCutThickness)
{
    // The three items fit in a single strip of length 33, one less than the
    // length of the bin: 15 + 1 + 35 + 1 + 19 = 71.
    bool transpose = std::get<1>(GetParam());
    InstanceBuilder instance_builder;
    instance_builder.set_objective((!transpose)? packingsolver::Objective::OpenDimensionY: packingsolver::Objective::OpenDimensionX);
    instance_builder.set_number_of_stages(2);
    instance_builder.set_cut_type(CutType::NonExact);
    instance_builder.set_first_stage_orientation(CutOrientation::Any);
    instance_builder.set_cut_thickness(1);
    if (!transpose) {
        instance_builder.add_bin_type(71, 34);
        instance_builder.add_item_type(15, 21, true);
        instance_builder.add_item_type(35, 33, true);
        instance_builder.add_item_type(19, 31, true);
    } else {
        instance_builder.add_bin_type(34, 71);
        instance_builder.add_item_type(21, 15, true);
        instance_builder.add_item_type(33, 35, true);
        instance_builder.add_item_type(31, 19, true);
    }
    Instance instance = instance_builder.build();

    ColumnGenerationStripsParameters parameters;
    parameters.optimization_mode = std::get<0>(GetParam());
    Output output = column_generation_strips(instance, parameters);

    const Solution& solution = output.solution_pool.best();
    EXPECT_EQ((!transpose)? solution.height(): solution.width(), 33);
    EXPECT_LE((!transpose)? output.open_dimension_y_bound: output.open_dimension_x_bound, 33);
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotineColumnGenerationStrips,
        RectangleGuillotineColumnGenerationStripsAnyOrientationTest,
        testing::Combine(
            testing::Values(
                packingsolver::OptimizationMode::Anytime,
                packingsolver::OptimizationMode::NotAnytime,
                packingsolver::OptimizationMode::NotAnytimeDeterministic,
                packingsolver::OptimizationMode::NotAnytimeSequential),
            testing::Bool()));
