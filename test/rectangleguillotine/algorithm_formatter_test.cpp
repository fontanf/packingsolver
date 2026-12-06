#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/instance_builder.hpp"

#include <gtest/gtest.h>

#include <boost/filesystem.hpp>

using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

TEST(RectangleGuillotine, AlgorithmFormatterOpenDimensionXBound)
{
    InstanceBuilder instance_builder;
    instance_builder.read((fs::path("data")
                / "rectangleguillotine"
                / "tests"
                / "open_dimension_x_column_generation_strips_width"
                / "instance.json").string());
    const Instance instance = instance_builder.build();
    ASSERT_EQ(instance.objective(), packingsolver::Objective::OpenDimensionX);

    packingsolver::Parameters<
        Instance,
        Solution,
        packingsolver::rectangleguillotine::Output> parameters;
    parameters.verbosity_level = 0;
    packingsolver::rectangleguillotine::Output current(instance);
    AlgorithmFormatter formatter(instance, parameters, current);

    packingsolver::rectangleguillotine::Output reported(instance);
    reported.open_dimension_x_bound = 12;
    formatter.update_bounds(reported);

    EXPECT_DOUBLE_EQ(current.open_dimension_x_bound, 12);
}
