#include "packingsolver/box/algorithm_formatter.hpp"
#include "packingsolver/box/instance_builder.hpp"

#include <gtest/gtest.h>

#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::box;

using BoxOutput = packingsolver::box::Output;
namespace fs = boost::filesystem;

namespace
{

Instance read_open_dimension_instance(const std::string& name)
{
    InstanceBuilder instance_builder;
    const fs::path path = fs::path("data") / "box" / "tests" / name;
    instance_builder.read_item_types((path / "items.csv").string());
    instance_builder.read_bin_types((path / "bins.csv").string());
    instance_builder.read_parameters((path / "parameters.csv").string());
    return instance_builder.build();
}

/**
 * The shared formatter routes the reported bounds by objective. A hook lost
 * in the shared core does not fail to compile; it silently stops updating the
 * bound, and the algorithm never ends. This test pins the routing.
 */
void check_bound_routing(
        const std::string& name,
        Objective objective)
{
    const Instance instance = read_open_dimension_instance(name);
    ASSERT_EQ(instance.objective(), objective);

    packingsolver::Parameters<Instance, Solution, BoxOutput> parameters;
    parameters.verbosity_level = 0;

    BoxOutput current(instance);
    AlgorithmFormatter formatter(instance, parameters, current);

    BoxOutput reported(instance);
    switch (objective) {
    case Objective::OpenDimensionX:
        reported.open_dimension_x_bound = 12;
        break;
    case Objective::OpenDimensionY:
        reported.open_dimension_y_bound = 12;
        break;
    case Objective::OpenDimensionZ:
        reported.open_dimension_z_bound = 12;
        break;
    default:
        break;
    }
    formatter.update_bounds(reported);

    switch (objective) {
    case Objective::OpenDimensionX:
        EXPECT_DOUBLE_EQ(current.open_dimension_x_bound, 12);
        break;
    case Objective::OpenDimensionY:
        EXPECT_DOUBLE_EQ(current.open_dimension_y_bound, 12);
        break;
    case Objective::OpenDimensionZ:
        EXPECT_DOUBLE_EQ(current.open_dimension_z_bound, 12);
        break;
    default:
        break;
    }
}

}

TEST(Box, AlgorithmFormatterOpenDimensionXBound)
{
    check_bound_routing(
            "open_dimension_x_4_different_items_xz",
            Objective::OpenDimensionX);
}

TEST(Box, AlgorithmFormatterOpenDimensionYBound)
{
    check_bound_routing(
            "open_dimension_y_4_different_items_xy",
            Objective::OpenDimensionY);
}

TEST(Box, AlgorithmFormatterOpenDimensionZBound)
{
    check_bound_routing(
            "open_dimension_z_4_different_items_zy",
            Objective::OpenDimensionZ);
}
