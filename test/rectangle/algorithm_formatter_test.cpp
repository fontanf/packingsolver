#include "packingsolver/rectangle/algorithm_formatter.hpp"
#include "packingsolver/rectangle/instance_builder.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;
using namespace packingsolver::rectangle;

using RectangleOutput = packingsolver::rectangle::Output;

namespace
{

Instance build_instance(Objective objective)
{
    InstanceBuilder instance_builder;
    instance_builder.set_objective(objective);
    BinTypeId bin_type_id = instance_builder.add_bin_type(10, 10);
    instance_builder.set_bin_type_copies(bin_type_id, 1);
    ItemTypeId item_type_id = instance_builder.add_item_type(4, 4);
    instance_builder.set_item_type_copies(item_type_id, 1);
    return instance_builder.build();
}

}

TEST(Rectangle, AlgorithmFormatterOpenDimensionXBound)
{
    const Instance instance = build_instance(Objective::OpenDimensionX);

    packingsolver::Parameters<Instance, Solution, RectangleOutput> parameters;
    parameters.verbosity_level = 0;
    RectangleOutput current(instance);
    AlgorithmFormatter formatter(instance, parameters, current);

    RectangleOutput reported(instance);
    reported.open_dimension_x_bound = 12;
    formatter.update_bounds(reported);

    EXPECT_DOUBLE_EQ(current.open_dimension_x_bound, 12);
}

TEST(Rectangle, AlgorithmFormatterOpenDimensionYBound)
{
    const Instance instance = build_instance(Objective::OpenDimensionY);

    packingsolver::Parameters<Instance, Solution, RectangleOutput> parameters;
    parameters.verbosity_level = 0;
    RectangleOutput current(instance);
    AlgorithmFormatter formatter(instance, parameters, current);

    RectangleOutput reported(instance);
    reported.open_dimension_y_bound = 12;
    formatter.update_bounds(reported);

    EXPECT_DOUBLE_EQ(current.open_dimension_y_bound, 12);
}
