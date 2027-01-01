#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineTreeSearchTestParams
{
    fs::path bins_path;
    fs::path defects_path;
    fs::path items_path;
    fs::path parameters_path;
    fs::path certificate_path;

    /** Size of the queue of the tree search; if negative, the default one. */
    packingsolver::Counter not_anytime_tree_search_queue_size = -1;
};

inline std::ostream& operator<<(std::ostream& os, const RectangleGuillotineTreeSearchTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineTreeSearchTest: public testing::TestWithParam<RectangleGuillotineTreeSearchTestParams> { };

TEST_P(RectangleGuillotineTreeSearchTest, RectangleGuillotineTreeSearch)
{
    RectangleGuillotineTreeSearchTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    // An instance in the JSON format is given as the items path.
    if (test_params.items_path.extension() == ".json") {
        instance_builder.read(test_params.items_path.string());
    } else {
        instance_builder.read_bin_types(test_params.bins_path.string());
        instance_builder.read_defects(test_params.defects_path.string());
        instance_builder.read_item_types(test_params.items_path.string());
        instance_builder.read_parameters(test_params.parameters_path.string());
    }
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_tree_search = true;
    if (test_params.not_anytime_tree_search_queue_size >= 0) {
        optimize_parameters.not_anytime_tree_search_queue_size
            = test_params.not_anytime_tree_search_queue_size;
    }
    auto output = optimize(instance, optimize_parameters);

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
        RectangleGuillotine,
        RectangleGuillotineTreeSearchTest,
        testing::ValuesIn(std::vector<RectangleGuillotineTreeSearchTestParams>{
            {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_defects_1" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_defects_1" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_defects_1" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_defects_1" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_defects_1" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_2" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_2" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_2" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_2" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_2" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_3" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_3" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_3" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_3" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_3" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_4" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_4" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_4" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_4" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_4" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_5" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_5" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_5" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_5" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_defects_5" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_6" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_6" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_6" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_6" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_6" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_7" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_7" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_7" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_7" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_defects_7" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-26" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-26" / "defects.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-26" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-26" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2024-11-26" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_soft_trims" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_soft_trims" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_soft_trims" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_soft_trims" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "users" / "2025-03-04" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "users" / "2025-03-04" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2025-03-04" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "users" / "2025-03-04" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims_cut_thickness" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_soft_trims_cut_thickness" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2evr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2hvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2nvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_2rvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3evr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvo_max2cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3hvr_max2cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_min1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3nvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvo_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_3rvr_max1cut" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_2nho" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_2nho" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_2nho" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_cutting_cost_2nho" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_horizontal" / "solution.csv",
            }, {
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_two_stages" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost_two_stages" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trims_cutting_cost_two_stages" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_top_trim" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_top_trim" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_waste" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_waste" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "waste_cost_cut_thickness" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_3_cuts" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "cutting_cost_defect_3_cuts" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_1_cuts" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_1_cuts" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_2_cuts" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_maximum_number_2_cuts" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_left" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_left" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_bottom" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_bottom" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_cut_thickness" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_waste_cost" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_minimum_waste_waste_cost" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "minimum_waste_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "minimum_waste_cut_thickness" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_item_above_defect" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "soft_trim_item_above_defect" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_item_above_cut_thickness" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_item_above_cut_thickness" / "solution.csv",
            }, {
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_cut_above_item" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "defect_cut_above_item" / "solution.csv",
            }, {
                fs::path("data") / "rectangle" / "roadef2018" / "A1_bins.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A1_defects.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A1_items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "A1_solution.csv",
            }, {
                fs::path("data") / "rectangle" / "roadef2018" / "A17_bins.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A17_defects.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A17_items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "A17_solution.csv",
            }, {
                fs::path("data") / "rectangle" / "roadef2018" / "A20_bins.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A20_defects.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "A20_items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "A20_solution.csv",
                10000,
            }, {
                fs::path("data") / "rectangle" / "roadef2018" / "B5_bins.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "B5_defects.csv",
                fs::path("data") / "rectangle" / "roadef2018" / "B5_items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "roadef2018" / "B5_solution.csv",
            }, {
                // The first bin is entirely covered by a defect: it stays
                // empty, and the item goes in the second bin.
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_defect_covering_bin" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_defect_covering_bin" / "solution.csv",
            }, {
                // A resource of capacity 1, each item consuming 1: a single
                // item per bin, although several fit in a bin.
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_resource_one_item_per_bin" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "bin_packing_resource_one_item_per_bin" / "solution.csv",
            }, {
                // Items of profit 10, and a penalize resource of capacity 1
                // and penalty 100, each item consuming 1: packing a second
                // item gives a profit of 20 - 100, so only one item is
                // packed.
                fs::path(""),
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_penalize_resource" / "instance.json",
                fs::path(""),
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_penalize_resource" / "solution.csv",
            }}));



class RectangleGuillotineTreeSearchRoadef2018FixedStackTest: public testing::TestWithParam<std::string> { };

TEST_P(RectangleGuillotineTreeSearchRoadef2018FixedStackTest, RectangleGuillotineTreeSearchRoadef2018FixedStack)
{
    std::string name = GetParam();
    InstanceBuilder instance_0_builder;
    auto dir = fs::path("data") / "rectangle" / "roadef2018";
    instance_0_builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
    instance_0_builder.read_bin_types((dir / (name + "_bins.csv")).string());
    instance_0_builder.read_defects((dir / (name + "_defects.csv")).string());
    instance_0_builder.read_item_types((dir / (name + "_items.csv")).string());
    instance_0_builder.set_roadef2018();
    Instance instance_0 = instance_0_builder.build();

    std::cout << "Read solution..." << std::endl;
    SolutionBuilder solution_builder(instance_0);
    auto solution_dir = fs::path("data") / "rectangle_solutions" / "roadef2018";
    solution_builder.read((solution_dir / (name + "_solution.csv")).string());
    Solution solution = solution_builder.build();
    std::vector<ItemPos> item_type_id_to_pos(instance_0.number_of_item_types(), -1);
    ItemPos pos = 0;
    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& solution_bin = solution.bin(bin_pos);
        for (BinPos copy = 0; copy < solution_bin.copies; ++copy) {
            for (const SolutionNode& solution_node: solution_bin.nodes) {
                if (solution_node.f == -1
                        || solution_node.item_type_id < 0) {
                    continue;
                }
                if (item_type_id_to_pos[solution_node.item_type_id] == -1) {
                    item_type_id_to_pos[solution_node.item_type_id] = pos;
                    pos++;
                }
            }
        }
    }
    std::vector<ItemTypeId> sorted_item_type_ids(instance_0.number_of_item_types(), -1);
    std::iota(sorted_item_type_ids.begin(), sorted_item_type_ids.end(), 0);
    sort(
            sorted_item_type_ids.begin(),
            sorted_item_type_ids.end(),
            [&item_type_id_to_pos](
                ItemTypeId item_type_id_1,
                ItemTypeId item_type_id_2) -> bool
            {
                return item_type_id_to_pos[item_type_id_1]
                    < item_type_id_to_pos[item_type_id_2];
            });

    std::cout << "Build new instance..." << std::endl;
    InstanceBuilder instance_builder;
    instance_builder.set_objective(Objective::BinPackingWithLeftovers);
    instance_builder.set_parameters(instance_0.parameters());
    instance_builder.set_original_instance(instance_0);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_0.number_of_bin_types();
            ++bin_type_id) {
        instance_builder.add_bin_type_from_original_instance(bin_type_id);
    }
    for (ItemTypeId item_type_id: sorted_item_type_ids) {
        const ItemType& item_type = instance_0.item_type(item_type_id);
        ItemTypeId new_item_type_id = instance_builder.add_item_type(
                item_type.rect.w,
                item_type.rect.h,
                item_type.oriented);
        instance_builder.set_item_type_stack_id(new_item_type_id, 0);
        instance_builder.set_item_type_profit(new_item_type_id, item_type.profit);
        instance_builder.set_item_type_copies(new_item_type_id, item_type.copies);
    }
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_tree_search = true;
    optimize_parameters.not_anytime_tree_search_queue_size = 1e7;
    //optimize_parameters.not_anytime_tree_search_queue_size = 1;
    auto output = optimize(instance, optimize_parameters);

    std::cout << std::endl
        << "Reference solution" << std::endl
        << "------------------" << std::endl;
    solution.format(std::cout);

    EXPECT_EQ(!(output.solution_pool.best() < solution), true);
    EXPECT_EQ(!(solution < output.solution_pool.best()), true);
}

INSTANTIATE_TEST_SUITE_P(
        RectangleGuillotine,
        RectangleGuillotineTreeSearchRoadef2018FixedStackTest,
        testing::ValuesIn(std::vector<std::string>{
            "A1",
            "A2",
            "A3",
            "A4",
            "A5",
            "A6",
            "A7",
            "A8",
            "A9",
            "A10",
            "A11",
            "A12",
            "A13",
            "A14",
            "A15",
            "A16",
            "A17",
            "A18",
            "A19",
            "A20",
            "B1",
            "B2",
            "B3",
            "B4",
            "B5",
            "B6",
            "B7",
            "B8",
            "B9",
            "B10",
            "B11",
            "B12",
            "B13",
            "B14",
            "B15",
            "X1",
            "X2",
            "X3",
            "X4",
            "X5",
            "X6",
            "X7",
            "X8",
            "X9",
            "X10",
            "X11",
            "X12",
            "X13",
            "X14",
            "X15",
            }));

TEST(RectangleGuillotineTreeSearch, GuidesFavoringLargeItemsMore)
{
    // The items fill 94% of 2 bins. With this size of the queue, the guides 0
    // and 1 need a third bin; the guides 11 and 12, which favor the large
    // items more, don't.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    instance_builder.set_number_of_stages(3);
    instance_builder.set_cut_type(CutType::Exact);
    instance_builder.set_first_stage_orientation(CutOrientation::Vertical);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 60);
    instance_builder.set_bin_type_copies(bin_type_id, 13);
    auto add_item_type = [&instance_builder](
            Length width,
            Length height,
            packingsolver::ItemPos copies)
    {
        packingsolver::ItemTypeId item_type_id = instance_builder.add_item_type(width, height);
        instance_builder.set_item_type_copies(item_type_id, copies);
    };
    add_item_type(40, 15, 1);
    add_item_type(15, 10, 2);
    add_item_type(55, 25, 1);
    add_item_type(75, 35, 1);
    add_item_type(70, 25, 2);
    add_item_type(30, 15, 2);
    add_item_type(20, 15, 2);
    add_item_type(45, 15, 2);
    const Instance instance = instance_builder.build();

    auto number_of_bins = [&instance](const std::vector<packingsolver::GuideId>& guides)
    {
        OptimizeParameters optimize_parameters;
        optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
        optimize_parameters.use_tree_search = true;
        optimize_parameters.not_anytime_tree_search_queue_size = 8;
        optimize_parameters.tree_search_guides = guides;
        const auto output = optimize(instance, optimize_parameters);
        EXPECT_TRUE(output.solution_pool.best().full());
        return output.solution_pool.best().number_of_bins();
    };
    EXPECT_EQ(number_of_bins({0, 1}), 3);
    EXPECT_EQ(number_of_bins({11}), 2);
    EXPECT_EQ(number_of_bins({12}), 2);
}

#include "rectangleguillotine/tree_search.hpp"

TEST(RectangleGuillotineBranchingScheme, DominanceCopyDependentResourceConsumption)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::BinPacking);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(100, 100);
    instance_builder.set_bin_type_copies(bin_type_id, 3);
    packingsolver::ItemTypeId item_type_id_a = instance_builder.add_item_type(1, 1);
    instance_builder.set_item_type_copies(item_type_id_a, 5);
    packingsolver::ItemTypeId item_type_id_b = instance_builder.add_item_type(1, 1);
    packingsolver::ResourceId resource_id = instance_builder.add_bin_type_resource(bin_type_id, 2);
    instance_builder.add_resource_consumption(bin_type_id, resource_id, item_type_id_a, {1.0, 1.0, 0.0});
    instance_builder.add_resource_consumption(bin_type_id, resource_id, item_type_id_b, {1.0});
    const Instance instance = instance_builder.build();
    BranchingScheme branching_scheme(instance, BranchingScheme::Parameters());
    // Child of 'parent' inserting 'item_type_id' alone, in a new bin or in
    // the current one; 'nullptr' if there is none.
    auto insert = [&branching_scheme](
            const std::shared_ptr<BranchingScheme::Node>& parent,
            packingsolver::ItemTypeId item_type_id,
            bool new_bin) -> std::shared_ptr<BranchingScheme::Node>
    {
        if (parent == nullptr)
            return nullptr;
        for (const auto& child: branching_scheme.children(parent)) {
            if (child->item_type_id_1 == item_type_id
                    && child->item_type_id_2 == -1
                    && (child->df < 0) == new_bin) {
                return child;
            }
        }
        return nullptr;
    };
    // A resource of capacity 2: the first two copies of item type A in a bin
    // consume 1 each, the next ones nothing; item type B consumes 1. Two
    // nodes with the same geometry, whose last bins both consume 2: one with
    // a copy of A and a copy of B, the other with two copies of A. Another
    // copy of A fits in the second one (its third copy consumes nothing),
    // not in the first one (its second copy consumes 1), so the first one
    // doesn't dominate the second one, although it doesn't consume more.
    auto root = branching_scheme.root();
    auto node = insert(insert(root, item_type_id_a, true), item_type_id_a, false);
    ASSERT_NE(node, nullptr);
    auto node_1 = std::make_shared<BranchingScheme::Node>(*node);
    node_1->last_bin_resource_consumption = {2};
    node_1->last_bin_item_number_of_copies = {1, 1};
    auto node_2 = std::make_shared<BranchingScheme::Node>(*node);
    node_2->last_bin_resource_consumption = {2};
    node_2->last_bin_item_number_of_copies = {2, 0};
    EXPECT_FALSE(branching_scheme.dominates(node_1, node_2));
    EXPECT_FALSE(branching_scheme.dominates(node_2, node_1));
    // With the same copies, the consumptions decide.
    node_1->last_bin_item_number_of_copies = {2, 0};
    node_1->last_bin_resource_consumption = {1};
    EXPECT_TRUE(branching_scheme.dominates(node_1, node_2));
}
