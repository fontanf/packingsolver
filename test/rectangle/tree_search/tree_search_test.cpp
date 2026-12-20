#include "packingsolver/rectangle/instance_builder.hpp"
#include "packingsolver/rectangle/optimize.hpp"
#include "packingsolver/rectangle/solution_builder.hpp"

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

using namespace packingsolver::rectangle;
namespace fs = boost::filesystem;

struct RectangleTreeSearchTestParams
{
    fs::path items_path;
    fs::path bins_path;
    fs::path defects_path;
    fs::path parameters_path;
    fs::path certificate_path;

    /**
     * Path to a JSON instance file; if non-empty, used instead of
     * 'items_path'/'bins_path'/'defects_path'/'parameters_path' (needed for
     * features with no CSV representation, e.g. resources).
     */
    fs::path instance_path;
};

inline std::ostream& operator<<(std::ostream& os, const RectangleTreeSearchTestParams& test_params)
{
    os << (!test_params.instance_path.empty()? test_params.instance_path: test_params.items_path);
    return os;
}

/**
 * Check that any two items of a bin of a solution are separated by at least
 * the item-item minimum spacing of its instance, along x or along y.
 */
void expect_item_item_minimum_spacing(const Solution& solution)
{
    const Instance& instance = solution.instance();
    packingsolver::Length spacing = instance.item_item_minimum_spacing();
    for (packingsolver::BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& bin = solution.bin(bin_pos);
        for (const SolutionItem& item_1: bin.items) {
            const ItemType& item_type_1 = instance.item_type(item_1.item_type_id);
            for (const SolutionItem& item_2: bin.items) {
                if (&item_1 == &item_2)
                    continue;
                const ItemType& item_type_2 = instance.item_type(item_2.item_type_id);
                bool separated
                    = item_1.bl_corner.x + item_type_1.x(item_1.rotate) + spacing <= item_2.bl_corner.x
                    || item_2.bl_corner.x + item_type_2.x(item_2.rotate) + spacing <= item_1.bl_corner.x
                    || item_1.bl_corner.y + item_type_1.y(item_1.rotate) + spacing <= item_2.bl_corner.y
                    || item_2.bl_corner.y + item_type_2.y(item_2.rotate) + spacing <= item_1.bl_corner.y;
                EXPECT_TRUE(separated)
                    << "bin " << bin_pos
                    << " items at " << item_1.bl_corner << " and " << item_2.bl_corner;
            }
        }
    }
}

class RectangleTreeSearchTest: public testing::TestWithParam<RectangleTreeSearchTestParams> { };

TEST_P(RectangleTreeSearchTest, RectangleTreeSearch)
{
    RectangleTreeSearchTestParams test_params = GetParam();
    InstanceBuilder instance_builder;
    if (!test_params.instance_path.empty()) {
        instance_builder.read(test_params.instance_path.string());
    } else {
        instance_builder.read_item_types(test_params.items_path.string());
        instance_builder.read_bin_types(test_params.bins_path.string());
        instance_builder.read_defects(test_params.defects_path.string());
        instance_builder.read_parameters(test_params.parameters_path.string());
    }
    Instance instance = instance_builder.build();

    OptimizeParameters optimize_parameters;
    optimize_parameters.optimization_mode = packingsolver::OptimizationMode::NotAnytimeSequential;
    optimize_parameters.use_tree_search = true;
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
    expect_item_item_minimum_spacing(output.solution_pool.best());
}

INSTANTIATE_TEST_SUITE_P(
        Rectangle,
        RectangleTreeSearchTest,
        testing::ValuesIn(std::vector<RectangleTreeSearchTestParams>{
            {
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers" / "solution.csv",
            }, {
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_area" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_area" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_area" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_area" / "solution.csv",
            }, {
                // The same instance with the leftover value type 'Depth': the
                // items are packed in two columns, leaving a single 6 x 10
                // rectangle, instead of a 3 x 3 block leaving an L-shape of
                // larger area.
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_depth" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_depth" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_depth" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_depth" / "solution.csv",
            }, {
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_x" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_x" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_x" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_x" / "solution.csv",
            }, {
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_y" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_y" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_y" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_y" / "solution.csv",
            }, {
                // BinPacking with two bin types where the smaller one
                // (tried first, since bin types must be used in increasing
                // size order) can never fit the item: the optimal solution
                // must leave that bin empty rather than skip it, since bin
                // usage order is fixed for this objective. Same instance as
                // 'sequential_value_correction_test.cpp', to check both
                // algorithms agree on it.
                fs::path("data") / "rectangle" / "tests" / "bin_packing_empty_bin" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_empty_bin" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_empty_bin" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_empty_bin" / "solution.csv",
            }, {
                // Resources have no CSV representation, so this fixture is
                // read from JSON instead (see 'instance_path' above). Same
                // fixture as 'benders_decomposition_test.cpp': a capacity-1
                // resource with each item consuming 1 caps every bin to a
                // single item, even though the bin is geometrically large
                // enough to fit several - forcing 3 bins for 3 items.
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_resource_capacity" / "solution.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_resource_capacity" / "instance.json",
            }, {
                // Knapsack objective, item profit 10, resource capacity 1
                // with penalty 100, uniform (single-entry, non-
                // 'threshold_schedule(N)') consumption schedule - unlike
                // 'benders_decomposition_contiguity_test.cpp''s own
                // 'knapsack_penalize_resource' fixture, whose MILP-encoded
                // 'penalize' resource requires the 'threshold_schedule(N)'
                // shape instead, this uniform shape is exactly what
                // 'tree_search'/'Solution::update_indicators' expect.
                // Packing a 2nd item in the single available bin crosses
                // the resource once (-100), so the solver should prefer
                // packing just 1 item (profit 10) over 2 (profit
                // 20 - 100 = -80).
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path("data") / "rectangle" / "tests" / "knapsack_penalize_resource_uniform" / "solution.csv",
                fs::path("data") / "rectangle" / "tests" / "knapsack_penalize_resource_uniform" / "instance.json",
            }, {
                // 3 items of 3 x 10 in bins of 10 x 10 with an item-item
                // minimum spacing of 1: side by side (or rotated and
                // stacked), the 3 items need a length of 11, so 2 bins are
                // needed.
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing" / "solution.csv",
            }, {
                // A bin of 10 x 10 with a defect of 1 x 10 at x = 3, items of
                // 3 x 10 and 6 x 10, and an item-item minimum spacing of 1:
                // the items fit on both sides of the defect, which they
                // touch, since the spacing doesn't apply between the items
                // and the defects, nor between the items and the borders of
                // the bin.
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing_defects" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing_defects" / "bins.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing_defects" / "defects.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing_defects" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_item_item_minimum_spacing_defects" / "solution.csv",
            }, {
                // 9 items of 3 x 2 in a bin of 12 x 10 with an item-item
                // minimum spacing of 1: at most 3 items fit in a column (or
                // in a row), so the items end at x = 11 at best, and the
                // leftover along x starts there.
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_item_item_minimum_spacing" / "items.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_item_item_minimum_spacing" / "bins.csv",
                fs::path(""),
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_item_item_minimum_spacing" / "parameters.csv",
                fs::path("data") / "rectangle" / "tests" / "bin_packing_with_leftovers_item_item_minimum_spacing" / "solution.csv",
            }, {
                // Eligibility has no CSV representation. A bin of 8 x 8, a
                // bin of 8 x 2 with eligibility id 7, two items of 8 x 2
                // with eligibility id 7 and profit 100, and an item of
                // 7 x 7 with profit 50: only one 8 x 2 item can be packed,
                // in the 8 x 2 bin, so the best profit is 150. The
                // eligibility must also hold in the instance flipped for
                // the bins packed along y (see 'InstanceFlipper').
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path(),
                fs::path("data") / "rectangle" / "tests" / "knapsack_eligibility" / "solution.csv",
                fs::path("data") / "rectangle" / "tests" / "knapsack_eligibility" / "instance.json",
            }}));

#include "rectangle/tree_search.hpp"

TEST(RectangleBranchingScheme, DominanceCopyDependentResourceConsumption)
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
    // Child of 'parent' with one more copy of 'item_type_id', in a new bin
    // or in the current one; 'nullptr' if there is none.
    auto insert = [&branching_scheme](
            const std::shared_ptr<BranchingScheme::Node>& parent,
            packingsolver::ItemTypeId item_type_id,
            bool new_bin) -> std::shared_ptr<BranchingScheme::Node>
    {
        if (parent == nullptr)
            return nullptr;
        for (const auto& child: branching_scheme.children(parent)) {
            if (child->number_of_bins == parent->number_of_bins + (new_bin? 1: 0)
                    && child->item_number_of_copies[item_type_id]
                    == parent->item_number_of_copies[item_type_id] + 1) {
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

TEST(RectangleBranchingScheme, PredecessorsDifferentResourceConsumptions)
{
    // Item types A and B have the same dimensions and the same profit, but
    // only A consumes the resource: packing B first may matter, so B must not
    // wait for the copies of A.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    packingsolver::BinTypeId bin_type_id = instance_builder.add_bin_type(10, 10);
    packingsolver::ResourceId resource_id = instance_builder.add_bin_type_resource(bin_type_id, 1);
    packingsolver::ItemTypeId item_type_id_a = instance_builder.add_item_type(1, 1);
    instance_builder.set_item_type_copies(item_type_id_a, 2);
    packingsolver::ItemTypeId item_type_id_b = instance_builder.add_item_type(1, 1);
    instance_builder.add_resource_consumption(bin_type_id, resource_id, item_type_id_a, {1.0});
    const Instance instance = instance_builder.build();
    BranchingScheme branching_scheme(instance, BranchingScheme::Parameters());

    bool b_first = false;
    for (const auto& child: branching_scheme.children(branching_scheme.root()))
        if (child->item_number_of_copies[item_type_id_b] == 1)
            b_first = true;
    EXPECT_TRUE(b_first);
}

#include "../../node_hash_test.hpp"

TEST(RectangleBranchingScheme, NodeHashFollowsItemNumberOfCopies)
{
    // Three item types with two copies each: the same items can be packed
    // in several orders, so different paths reach the same numbers of
    // copies.
    InstanceBuilder instance_builder;
    instance_builder.set_objective(packingsolver::Objective::Knapsack);
    instance_builder.add_bin_type(100, 100);
    for (const std::pair<packingsolver::Length, packingsolver::Length>& rectangle: std::vector<std::pair<packingsolver::Length, packingsolver::Length>>{{10, 20}, {20, 30}, {30, 10}})
        instance_builder.set_item_type_copies(instance_builder.add_item_type(rectangle.first, rectangle.second), 2);
    Instance instance = instance_builder.build();

    BranchingScheme branching_scheme(instance, BranchingScheme::Parameters());
    packingsolver::check_item_copies_hashes(
            branching_scheme.root(),
            branching_scheme.node_hasher(),
            [&branching_scheme](const std::shared_ptr<BranchingScheme::Node>& node)
            {
                return branching_scheme.children(node);
            },
            3);
}
