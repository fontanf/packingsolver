#include "packingsolver/rectangleguillotine/instance_builder.hpp"
#include "rectangleguillotine/tree_search_hypergraph_infinite_copies.hpp"
#include "rectangleguillotine/tree_search_hypergraph.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include <random>
#include <sstream>
#include <tuple>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;
namespace fs = boost::filesystem;

struct RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path parameters_path;
    fs::path certificate_path;
};

inline std::ostream& operator<<(
        std::ostream& os,
        const RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTestParams& test_params)
{
    os << test_params.items_path;
    return os;
}

class RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTest:
    public testing::TestWithParam<RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTestParams> { };

TEST_P(
        RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTest,
        RectangleGuillotineTreeSearchHypergraphInfiniteCopies)
{
    RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    instance_builder.read_item_types(test_params.items_path.string());
    instance_builder.read_bin_types(test_params.bins_path.string());
    instance_builder.read_parameters(test_params.parameters_path.string());
    Instance instance = instance_builder.build();

    TreeSearchHypergraphInfiniteCopiesParameters dp_parameters;
    TreeSearchHypergraphInfiniteCopiesOutput output
        = tree_search_hypergraph_infinite_copies(instance, dp_parameters);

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
        RectangleGuillotineTreeSearchHypergraphInfiniteCopies,
        RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTest,
        testing::ValuesIn(std::vector<RectangleGuillotineTreeSearchHypergraphInfiniteCopiesTestParams>{
            // Unlimited stages, infinite copies, oriented items.
            // Single item that exactly fills the bin (no cuts needed).
            {
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo" / "solution.csv",
            }, {
                // Two items placed side by side (x-split).
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_x" / "solution.csv",
            }, {
                // Two items stacked vertically (y-split).
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_y" / "solution.csv",
            }, {
                // Two items with cut thickness consuming one unit between them.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_cut_thickness" / "solution.csv",
            }, {
                // Unlimited stages, infinite copies, rotation allowed.
                // Item that fits only after a 90-degree rotation.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_ur" / "solution.csv",
            }, {
                // Unlimited stages, infinite copies, oriented items, hard trims.
                // 20x15 bin with left=2/bottom=2 hard trims and right=3/top=3 soft trims,
                // giving a 15x10 usable area.
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "items.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "bins.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "parameters.csv",
                fs::path("data") / "rectangleguillotine" / "tests" / "knapsack_uo_trims" / "solution.csv",
            }}));

////////////////////////////////////////////////////////////////////////////////
/////////////////////////// Limited number of stages ///////////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

/*
 * The optimal profit of a pattern with a limited number of stages and
 * infinite copies, by a dynamic program on all the integer lengths: for each
 * stage 'stage', 'values[stage][length][width]' is the best profit of a
 * sub-plate of this stage of length 'length' along its cuts and 'width'
 * across them.
 */
Profit staged_brute_force(
        const Instance& instance,
        bool first_cuts_vertical)
{
    const BinType& bin_type = instance.bin_type(0);
    Length bin_width = bin_type.rect.w;
    Length bin_height = bin_type.rect.h;
    Length maximum_length = std::max(bin_width, bin_height);
    Length cut_thickness = instance.parameters().cut_thickness;
    CutType cut_type = instance.parameters().cut_type;
    Counter number_of_stages = instance.parameters().number_of_stages;

    std::vector<std::vector<std::vector<Profit>>> values(
            number_of_stages + 2,
            std::vector<std::vector<Profit>>(
                maximum_length + 1,
                std::vector<Profit>(maximum_length + 1, 0.0)));
    for (Counter stage = number_of_stages; stage >= 1; --stage) {
        bool vertical = (first_cuts_vertical == (stage % 2 == 1));
        for (Length width = 1; width <= maximum_length; ++width) {
            for (Length length = 1; length <= maximum_length; ++length) {
                Profit value = values[stage][length - 1][width];
                if (stage < number_of_stages) {
                    value = std::max(value, values[stage + 1][width][length]);
                } else {
                    for (ItemTypeId item_type_id = 0;
                            item_type_id < instance.number_of_item_types();
                            ++item_type_id) {
                        const ItemType& item_type = instance.item_type(item_type_id);
                        for (int rotation = 0; rotation < 2; ++rotation) {
                            if (rotation == 1 && item_type.oriented)
                                continue;
                            Length item_width = (rotation == 0)? item_type.rect.w: item_type.rect.h;
                            Length item_height = (rotation == 0)? item_type.rect.h: item_type.rect.w;
                            Length item_length = (vertical)? item_width: item_height;
                            Length item_across = (vertical)? item_height: item_width;
                            if (cut_type == CutType::Homogenous) {
                                if (item_across != width || item_length > length)
                                    continue;
                                Counter number_of_copies
                                    = (length + cut_thickness) / (item_length + cut_thickness);
                                value = std::max(value, number_of_copies * item_type.profit);
                            } else if (item_length == length
                                    && (item_across == width
                                        || (cut_type == CutType::NonExact
                                            && item_across < width))) {
                                value = std::max(value, item_type.profit);
                            }
                        }
                    }
                }
                if (stage < number_of_stages || cut_type != CutType::Homogenous) {
                    for (Length cut = 1; cut + cut_thickness < length; ++cut) {
                        value = std::max(value,
                                values[stage][cut][width]
                                + values[stage][length - cut - cut_thickness][width]);
                    }
                }
                values[stage][length][width] = value;
            }
        }
    }
    return (first_cuts_vertical)?
        values[1][bin_width][bin_height]:
        values[1][bin_height][bin_width];
}

Profit staged_brute_force(
        const Instance& instance)
{
    CutOrientation first_stage_orientation = instance.parameters().first_stage_orientation;
    Profit profit = 0.0;
    if (first_stage_orientation != CutOrientation::Horizontal)
        profit = std::max(profit, staged_brute_force(instance, true));
    if (first_stage_orientation != CutOrientation::Vertical)
        profit = std::max(profit, staged_brute_force(instance, false));
    return profit;
}

/*
 * Return true iff the items of each sub-plate of the last stage of 'solution'
 * are copies of the same item type.
 */
bool strips_are_homogenous(
        const Solution& solution)
{
    Counter number_of_stages = solution.instance().parameters().number_of_stages;
    for (BinPos bin_pos = 0; bin_pos < solution.number_of_different_bins(); ++bin_pos) {
        const SolutionBin& bin = solution.bin(bin_pos);
        for (const SolutionNode& node: bin.nodes) {
            if (node.d != number_of_stages - 1)
                continue;
            ItemTypeId strip_item_type_id = -1;
            for (SolutionNodeId child_id: node.children) {
                ItemTypeId item_type_id = bin.nodes[child_id].item_type_id;
                if (item_type_id < 0)
                    continue;
                if (strip_item_type_id != -1 && item_type_id != strip_item_type_id)
                    return false;
                strip_item_type_id = item_type_id;
            }
        }
    }
    return true;
}

}

TEST(RectangleGuillotineTreeSearchHypergraphInfiniteCopiesStaged, RandomInstances)
{
    std::mt19937_64 generator(0);
    for (Counter instance_id = 0; instance_id < 10; ++instance_id) {
        std::uniform_int_distribution<Length> bin_distribution(15, 30);
        Length bin_width = bin_distribution(generator);
        Length bin_height = bin_distribution(generator);
        std::uniform_int_distribution<ItemTypeId> number_of_item_types_distribution(2, 5);
        ItemTypeId number_of_item_types = number_of_item_types_distribution(generator);
        std::vector<std::tuple<Length, Length, Profit>> item_types;
        for (ItemTypeId item_type_id = 0; item_type_id < number_of_item_types; ++item_type_id) {
            std::uniform_int_distribution<Length> width_distribution(3, bin_width / 2 + 2);
            std::uniform_int_distribution<Length> height_distribution(3, bin_height / 2 + 2);
            Length width = width_distribution(generator);
            Length height = height_distribution(generator);
            std::uniform_int_distribution<Counter> factor_distribution(5, 15);
            item_types.push_back(std::make_tuple(width, height, (Profit)(width * height * factor_distribution(generator))));
        }

        for (Counter number_of_stages: {2, 3}) {
            for (CutType cut_type: {CutType::NonExact, CutType::Exact, CutType::Homogenous}) {
                for (CutOrientation first_stage_orientation: {
                        CutOrientation::Vertical,
                        CutOrientation::Horizontal,
                        CutOrientation::Any}) {
                    for (bool oriented: {true, false}) {
                        for (Length cut_thickness: {0, 1}) {
                            InstanceBuilder instance_builder;
                            instance_builder.set_objective(Objective::Knapsack);
                            instance_builder.set_number_of_stages(number_of_stages);
                            instance_builder.set_cut_type(cut_type);
                            instance_builder.set_first_stage_orientation(first_stage_orientation);
                            instance_builder.set_cut_thickness(cut_thickness);
                            instance_builder.add_bin_type(bin_width, bin_height);
                            for (const auto& item_type: item_types) {
                                ItemTypeId item_type_id = instance_builder.add_item_type(
                                        std::get<0>(item_type),
                                        std::get<1>(item_type),
                                        oriented);
                                instance_builder.set_item_type_profit(item_type_id, std::get<2>(item_type));
                                instance_builder.set_item_type_copies(item_type_id, 1000);
                            }
                            Instance instance = instance_builder.build();
                            std::stringstream ss;
                            ss << "instance " << instance_id
                                << " stages " << number_of_stages
                                << " cut type " << cut_type
                                << " first stage orientation " << first_stage_orientation
                                << " oriented " << oriented
                                << " cut thickness " << cut_thickness;
                            SCOPED_TRACE(ss.str());

                            TreeSearchHypergraphInfiniteCopiesParameters dp_parameters;
                            dp_parameters.verbosity_level = 0;
                            TreeSearchHypergraphInfiniteCopiesOutput output
                                = tree_search_hypergraph_infinite_copies(instance, dp_parameters);
                            Profit reference = staged_brute_force(instance);

                            // All the item types have enough copies: the
                            // solution of the bound is feasible, and optimal.
                            EXPECT_EQ(output.knapsack_bound, reference);
                            const Solution& solution = output.solution_pool.best();
                            EXPECT_TRUE(solution.feasible());
                            EXPECT_EQ(solution.profit(), reference);
                            if (cut_type == CutType::Homogenous)
                                EXPECT_TRUE(strips_are_homogenous(solution));

                            // The tree search hypergraph is exact, and
                            // supports the 'NonExact' and 'Exact' cut types
                            // with a limited number of stages.
                            if (cut_type != CutType::Homogenous) {
                                TreeSearchHypergraphParameters tree_search_hypergraph_parameters;
                                tree_search_hypergraph_parameters.verbosity_level = 0;
                                TreeSearchHypergraphOutput tree_search_hypergraph_output
                                    = tree_search_hypergraph(instance, tree_search_hypergraph_parameters);
                                EXPECT_EQ(
                                        tree_search_hypergraph_output.solution_pool.best().profit(),
                                        reference);
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST(RectangleGuillotineTreeSearchHypergraphInfiniteCopies, RepairedSolution)
{
    // The dynamic program with all the item types packs 4 copies of the
    // first item type, which only has 2: its solution, without the 2 extra
    // copies, is better than the solution of the dynamic program with only
    // the "infinite" item types (the second one), of profit 10.
    for (Counter number_of_stages: {-1, 2, 3}) {
        for (CutType cut_type: {CutType::NonExact, CutType::Exact, CutType::Homogenous}) {
            if (number_of_stages == -1 && cut_type != CutType::NonExact)
                continue;
            InstanceBuilder instance_builder;
            instance_builder.set_objective(Objective::Knapsack);
            if (number_of_stages == -1) {
                instance_builder.set_number_of_stages_unlimited();
            } else {
                instance_builder.set_number_of_stages(number_of_stages);
            }
            instance_builder.set_cut_type(cut_type);
            instance_builder.add_bin_type(10, 10);
            ItemTypeId item_type_id_1 = instance_builder.add_item_type(5, 5, true);
            instance_builder.set_item_type_profit(item_type_id_1, 100);
            instance_builder.set_item_type_copies(item_type_id_1, 2);
            ItemTypeId item_type_id_2 = instance_builder.add_item_type(10, 1, true);
            instance_builder.set_item_type_profit(item_type_id_2, 1);
            instance_builder.set_item_type_copies(item_type_id_2, 1000);
            Instance instance = instance_builder.build();
            std::stringstream ss;
            ss << "stages " << number_of_stages << " cut type " << cut_type;
            SCOPED_TRACE(ss.str());

            TreeSearchHypergraphInfiniteCopiesParameters dp_parameters;
            dp_parameters.verbosity_level = 0;
            TreeSearchHypergraphInfiniteCopiesOutput output
                = tree_search_hypergraph_infinite_copies(instance, dp_parameters);

            EXPECT_EQ(output.knapsack_bound, 400);
            const Solution& solution = output.solution_pool.best();
            EXPECT_TRUE(solution.feasible());
            EXPECT_GE(solution.profit(), 200);
        }
    }
}
