// Rendered-output characterization for the six formatters.
//
// The formatter print columns are per-family data. This test pins the rendered
// text for every distinct column variant, so that moving the layout into the
// shared core cannot silently change a column, a width or a format.
//
// Set FORMATTER_DUMP=1 to print every case instead of comparing it. The dump
// was used to capture the pre-refactoring output and to diff it after the move.

#include "packingsolver/box/algorithm_formatter.hpp"
#include "packingsolver/box/instance_builder.hpp"
#include "packingsolver/boxstacks/algorithm_formatter.hpp"
#include "packingsolver/boxstacks/instance_builder.hpp"
#include "packingsolver/irregular/algorithm_formatter.hpp"
#include "packingsolver/irregular/instance_builder.hpp"
#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"
#include "packingsolver/rectangle/algorithm_formatter.hpp"
#include "packingsolver/rectangle/instance_builder.hpp"
#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/instance_builder.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <streambuf>
#include <utility>
#include <vector>

namespace
{

template <typename Formatter, typename Instance, typename Parameters, typename Output>
std::string capture(
        const Instance& instance,
        double time,
        const std::string& comment)
{
    Parameters parameters;
    parameters.verbosity_level = 1;
    Output output(instance);
    output.time = time;

    std::ostringstream captured;
    std::streambuf* previous = std::cout.rdbuf(captured.rdbuf());
    {
        Formatter formatter(instance, parameters, output);
        formatter.print_header();
        formatter.print(comment);
    }
    std::cout.rdbuf(previous);
    return captured.str();
}

std::string capture_box(const packingsolver::box::Instance& instance)
{
    using Instance = packingsolver::box::Instance;
    using Solution = packingsolver::box::Solution;
    using Output = packingsolver::box::Output;
    return capture<packingsolver::box::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

std::string capture_boxstacks(const packingsolver::boxstacks::Instance& instance)
{
    using Instance = packingsolver::boxstacks::Instance;
    using Solution = packingsolver::boxstacks::Solution;
    using Output = packingsolver::boxstacks::Output;
    return capture<packingsolver::boxstacks::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

std::string capture_rectangle(const packingsolver::rectangle::Instance& instance)
{
    using Instance = packingsolver::rectangle::Instance;
    using Solution = packingsolver::rectangle::Solution;
    using Output = packingsolver::rectangle::Output;
    return capture<packingsolver::rectangle::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

std::string capture_rectangleguillotine(
        const packingsolver::rectangleguillotine::Instance& instance)
{
    using Instance = packingsolver::rectangleguillotine::Instance;
    using Solution = packingsolver::rectangleguillotine::Solution;
    using Output = packingsolver::rectangleguillotine::Output;
    return capture<packingsolver::rectangleguillotine::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

std::string capture_irregular(const packingsolver::irregular::Instance& instance)
{
    using Instance = packingsolver::irregular::Instance;
    using Solution = packingsolver::irregular::Solution;
    using Output = packingsolver::irregular::Output;
    return capture<packingsolver::irregular::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

std::string capture_onedimensional(
        const packingsolver::onedimensional::Instance& instance)
{
    using Instance = packingsolver::onedimensional::Instance;
    using Solution = packingsolver::onedimensional::Solution;
    using Output = packingsolver::onedimensional::Output;
    return capture<packingsolver::onedimensional::AlgorithmFormatter, Instance,
           packingsolver::Parameters<Instance, Solution, Output>, Output>(
            instance, 1.5, "comment");
}

template <typename Builder>
auto read_csv_instance(const std::string& dir)
{
    Builder builder;
    builder.read_item_types(dir + "/items.csv");
    builder.read_bin_types(dir + "/bins.csv");
    builder.read_parameters(dir + "/parameters.csv");
    return builder.build();
}

using Renderer = std::function<std::string()>;

std::vector<std::pair<std::string, Renderer>> cases()
{
    return {
        // Common rows, rendered from two families.
        {"box/BinPacking", [] {
            const auto instance = read_csv_instance<packingsolver::box::InstanceBuilder>(
                    "data/box/tests/bin_packing_full_bin_items");
            return capture_box(instance);
        }},
        {"onedimensional/Knapsack", [] {
            const auto instance = read_csv_instance<packingsolver::onedimensional::InstanceBuilder>(
                    "data/onedimensional/tests/knapsack_item_length_over_half_capacity");
            return capture_onedimensional(instance);
        }},
        {"onedimensional/VariableSizedBinPacking", [] {
            packingsolver::onedimensional::InstanceBuilder builder;
            builder.read("data/onedimensional/tests/bin_packing_merge_identical_items_requires_matching_eligibility/instance.json");
            return capture_onedimensional(builder.build());
        }},
        {"irregular/Feasibility", [] {
            packingsolver::irregular::InstanceBuilder builder;
            builder.read("data/irregular/tests/circle.json");
            return capture_irregular(builder.build());
        }},

        // BinPackingWithLeftovers, four column variants.
        {"box/BinPackingWithLeftovers", [] {
            packingsolver::box::InstanceBuilder builder;
            builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
            const auto bin_type_id = builder.add_bin_type(10, 10, 10);
            builder.set_bin_type_copies(bin_type_id, 2);
            const auto item_type_id = builder.add_item_type(5, 5, 5);
            builder.set_item_type_copies(item_type_id, 3);
            return capture_box(builder.build());
        }},
        {"boxstacks/BinPackingWithLeftovers", [] {
            const auto instance = read_csv_instance<packingsolver::boxstacks::InstanceBuilder>(
                    "data/boxstacks/tests/bin_packing_with_leftovers_leftover_along_y");
            return capture_boxstacks(instance);
        }},
        {"rectangle/BinPackingWithLeftovers", [] {
            const auto instance = read_csv_instance<packingsolver::rectangle::InstanceBuilder>(
                    "data/rectangle/tests/bin_packing_with_leftovers");
            return capture_rectangle(instance);
        }},
        {"rectangleguillotine/BinPackingWithLeftovers", [] {
            packingsolver::rectangleguillotine::InstanceBuilder builder;
            builder.read("data/rectangleguillotine/tests/bin_packing_with_leftovers_soft_left_trim/instance.json");
            return capture_rectangleguillotine(builder.build());
        }},
        {"irregular/BinPackingWithLeftovers", [] {
            packingsolver::irregular::InstanceBuilder builder;
            builder.read("data/irregular/opencutlist/adirondack_chair.json");
            return capture_irregular(builder.build());
        }},
        {"onedimensional/BinPackingWithLeftovers", [] {
            packingsolver::onedimensional::InstanceBuilder builder;
            builder.set_objective(packingsolver::Objective::BinPackingWithLeftovers);
            const auto item_type_id = builder.add_item_type(4);
            builder.set_item_type_copies(item_type_id, 2);
            const auto bin_type_id = builder.add_bin_type(10);
            builder.set_bin_type_copies(bin_type_id, 2);
            return capture_onedimensional(builder.build());
        }},

        // Open dimensions: x_max/y_max and the rectangleguillotine width/height variant.
        {"box/OpenDimensionX", [] {
            const auto instance = read_csv_instance<packingsolver::box::InstanceBuilder>(
                    "data/box/tests/open_dimension_x_4_different_items_xy");
            return capture_box(instance);
        }},
        {"box/OpenDimensionY", [] {
            const auto instance = read_csv_instance<packingsolver::box::InstanceBuilder>(
                    "data/box/tests/open_dimension_y_4_different_items_xy");
            return capture_box(instance);
        }},
        {"box/OpenDimensionZ", [] {
            const auto instance = read_csv_instance<packingsolver::box::InstanceBuilder>(
                    "data/box/tests/open_dimension_z_4_different_items_zy");
            return capture_box(instance);
        }},
        {"rectangle/OpenDimensionX", [] {
            const auto instance = read_csv_instance<packingsolver::rectangle::InstanceBuilder>(
                    "data/rectangle/tests/open_dimension_x_lift_not_applied_on_x");
            return capture_rectangle(instance);
        }},
        {"rectangleguillotine/OpenDimensionX", [] {
            packingsolver::rectangleguillotine::InstanceBuilder builder;
            builder.read("data/rectangleguillotine/tests/open_dimension_x_column_generation_strips_width/instance.json");
            return capture_rectangleguillotine(builder.build());
        }},
        {"irregular/OpenDimensionXY", [] {
            packingsolver::irregular::InstanceBuilder builder;
            builder.read("data/irregular/tests/open_dimension_xy_1.json");
            return capture_irregular(builder.build());
        }},

        // Family-only objectives.
        {"rectangleguillotine/BinPackingCuttingCost", [] {
            packingsolver::rectangleguillotine::InstanceBuilder builder;
            builder.read("data/rectangleguillotine/tests/bin_packing_cutting_cost_unlimited_stages_single_bin/instance.json");
            return capture_rectangleguillotine(builder.build());
        }},
        {"onedimensional/KnapsackWithLeftovers", [] {
            const auto instance = read_csv_instance<packingsolver::onedimensional::InstanceBuilder>(
                    "data/onedimensional/tests/knapsack_with_leftovers");
            return capture_onedimensional(instance);
        }},
        {"onedimensional/VariableSizedBinPackingCuttingCost", [] {
            packingsolver::onedimensional::InstanceBuilder builder;
            builder.set_objective(packingsolver::Objective::VariableSizedBinPackingCuttingCost);
            const auto item_type_id = builder.add_item_type(4);
            builder.set_item_type_copies(item_type_id, 1);
            const auto bin_type_id = builder.add_bin_type(10);
            builder.set_bin_type_copies(bin_type_id, 1);
            builder.set_bin_type_cost(bin_type_id, 1);
            builder.set_bin_type_pattern_cost(bin_type_id, 1);
            return capture_onedimensional(builder.build());
        }},
    };
}

/**
 * The expected rendered text, captured on the pre-refactoring formatter.
 * Generated from FORMATTER_DUMP=1; every distinct column variant is present.
 */
std::map<std::string, std::string> goldens()
{
    return {
        {"box/BinPacking", R"TXT(
        Time    Bins  Full waste (%)                         Comment
        ----    ----  --------------                         -------
       1.500       0            0.00                         comment
)TXT"},
        {"onedimensional/Knapsack", R"TXT(
        Time        Profit   # items                         Comment
        ----        ------   -------                         -------
       1.500             0         0                         comment
)TXT"},
        {"onedimensional/VariableSizedBinPacking", R"TXT(
        Time          Cost  # bins  Full waste (%)                         Comment
        ----          ----  ------  --------------                         -------
       1.500             0       0            0.00                         comment
)TXT"},
        {"irregular/Feasibility", R"TXT(
        Time        Profit   # items                         Comment
        ----        ------   -------                         -------
       1.500             0         0                         comment
)TXT"},
        {"box/BinPackingWithLeftovers", R"TXT(
        Time       Waste   Waste (%)                         Comment
        ----       -----   ---------                         -------
       1.500           0        0.00                         comment
)TXT"},
        {"boxstacks/BinPackingWithLeftovers", R"TXT(
        Time       Waste   Waste (%)                         Comment
        ----       -----   ---------                         -------
       1.500           0        0.00                         comment
)TXT"},
        {"rectangle/BinPackingWithLeftovers", R"TXT(
        Time      # bins    Leftover                         Comment
        ----      ------    --------                         -------
       1.500           0           0                         comment
)TXT"},
        {"rectangleguillotine/BinPackingWithLeftovers", R"TXT(
        Time      # bins       Waste   Waste (%)                         Comment
        ----      ------       -----   ---------                         -------
       1.500           0           0        0.00                         comment
)TXT"},
        {"irregular/BinPackingWithLeftovers", R"TXT(
        Time      # bins    Leftover                         Comment
        ----      ------    --------                         -------
       1.500           0           0                         comment
)TXT"},
        {"onedimensional/BinPackingWithLeftovers", R"TXT(
        Time       Waste   Waste (%)                         Comment
        ----       -----   ---------                         -------
       1.500           0        0.00                         comment
)TXT"},
        {"box/OpenDimensionX", R"TXT(
        Time           X                         Comment
        ----           -                         -------
       1.500           0                         comment
)TXT"},
        {"box/OpenDimensionY", R"TXT(
        Time           Y                         Comment
        ----           -                         -------
       1.500           0                         comment
)TXT"},
        {"box/OpenDimensionZ", R"TXT(
        Time           Z                         Comment
        ----           -                         -------
       1.500           0                         comment
)TXT"},
        {"rectangle/OpenDimensionX", R"TXT(
        Time           X                         Comment
        ----           -                         -------
       1.500           0                         comment
)TXT"},
        {"rectangleguillotine/OpenDimensionX", R"TXT(
        Time           X                         Comment
        ----           -                         -------
       1.500           0                         comment
)TXT"},
        {"irregular/OpenDimensionXY", R"TXT(
        Time          XY           X           Y                         Comment
        ----          --           -           -                         -------
       1.500         inf        -inf        -inf                         comment
)TXT"},
        {"rectangleguillotine/BinPackingCuttingCost", R"TXT(
        Time    Bins  Cutting cost                         Comment
        ----    ----  ------------                         -------
       1.500       0             0                         comment
)TXT"},
        {"onedimensional/KnapsackWithLeftovers", R"TXT(
        Time        Profit   # items                         Comment
        ----        ------   -------                         -------
       1.500             0         0                         comment
)TXT"},
        {"onedimensional/VariableSizedBinPackingCuttingCost", R"TXT(
        Time  Cutting cost  # bins  # diff. bins                         Comment
        ----  ------------  ------  ------------                         -------
       1.500             0       0             0                         comment
)TXT"},
    };
}

}

TEST(FormatterOutput, RendersTheFamilyColumns)
{
    const bool dump = std::getenv("FORMATTER_DUMP") != nullptr;
    const auto expected_all = goldens();
    for (const auto& item: cases()) {
        const std::string text = item.second();
        if (dump) {
            std::cout << "@@@ " << item.first << "\n" << text << "@@@ END\n";
            continue;
        }
        const auto expected = expected_all.find(item.first);
        if (expected == expected_all.end())
            continue;
        EXPECT_EQ(text, expected->second) << item.first;
    }
}

TEST(FormatterOutput, UnsupportedObjectiveNamesThePublicFormatter)
{
    // onedimensional does not print the open-dimension objectives. The error
    // must name the public class, not the private implementation.
    packingsolver::onedimensional::InstanceBuilder builder;
    builder.set_objective(packingsolver::Objective::OpenDimensionX);
    const auto item_type_id = builder.add_item_type(4);
    builder.set_item_type_copies(item_type_id, 1);
    const auto bin_type_id = builder.add_bin_type(10);
    builder.set_bin_type_copies(bin_type_id, 1);
    const auto instance = builder.build();

    using Instance = packingsolver::onedimensional::Instance;
    using Solution = packingsolver::onedimensional::Solution;
    using Output = packingsolver::onedimensional::Output;
    packingsolver::Parameters<Instance, Solution, Output> parameters;
    parameters.verbosity_level = 1;
    Output output(instance);
    packingsolver::onedimensional::AlgorithmFormatter formatter(instance, parameters, output);

    try {
        formatter.print_header();
        FAIL() << "expected std::logic_error";
    } catch (const std::logic_error& error) {
        const std::string message = error.what();
        // FUNC_SIGNATURE is __PRETTY_FUNCTION__ on GCC and Clang, and
        // __FUNCSIG__ on MSVC, which writes the parameter list as "(void)".
        // Do not pin the empty parentheses: check the name, and check that the
        // private class is absent, which is the defect this test exists for.
        EXPECT_NE(message.find("print_header"), std::string::npos) << message;
        EXPECT_EQ(message.find("::Impl"), std::string::npos) << message;
        if (message.find("::print_header") != std::string::npos)
            EXPECT_NE(message.find("AlgorithmFormatter::print_header"), std::string::npos) << message;
    }
}

TEST(FormatterOutput, SilentAtVerbosityZero)
{
    // The old formatter returned before the objective switch at verbosity 0.
    packingsolver::onedimensional::InstanceBuilder builder;
    builder.set_objective(packingsolver::Objective::OpenDimensionX);
    const auto item_type_id = builder.add_item_type(4);
    builder.set_item_type_copies(item_type_id, 1);
    const auto bin_type_id = builder.add_bin_type(10);
    builder.set_bin_type_copies(bin_type_id, 1);
    const auto instance = builder.build();

    using Instance = packingsolver::onedimensional::Instance;
    using Solution = packingsolver::onedimensional::Solution;
    using Output = packingsolver::onedimensional::Output;
    packingsolver::Parameters<Instance, Solution, Output> parameters;
    parameters.verbosity_level = 0;
    Output output(instance);
    packingsolver::onedimensional::AlgorithmFormatter formatter(instance, parameters, output);

    EXPECT_NO_THROW(formatter.print_header());
    EXPECT_NO_THROW(formatter.print("comment"));
}
