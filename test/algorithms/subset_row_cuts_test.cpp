#include "algorithms/subset_row_cuts.hpp"

#include <gtest/gtest.h>

using namespace packingsolver;

namespace
{

using CgsColumn = columngenerationsolver::Column;
using CgsModel = columngenerationsolver::Model;
using CgsSolution = columngenerationsolver::Solution;
using CgsSolutionBuilder = columngenerationsolver::SolutionBuilder;

}

TEST(SubsetRowCutsTest, SeparationIgnoresRowsAfterTheItemTypeRows)
{
    // Three item types with 1 copy each, item type rows first and a last
    // row, like the width row of the column generation strips, with
    // coefficients larger than 0.5. Three columns at 0.5 containing two
    // item types of the triplet each violate its cut by 0.5.
    CgsModel model;
    model.rows.resize(4);
    std::vector<std::vector<ItemTypeId>> column_item_type_ids = {{0, 1}, {1, 2}, {0, 2}};
    CgsSolutionBuilder solution_builder;
    solution_builder.set_model(model);
    for (const std::vector<ItemTypeId>& item_type_ids: column_item_type_ids) {
        auto column = std::make_shared<CgsColumn>();
        for (ItemTypeId item_type_id: item_type_ids)
            column->elements.push_back({item_type_id, 1.0});
        column->elements.push_back({3, 2.0});
        solution_builder.add_column(column, 0.5);
    }
    CgsSolution solution = solution_builder.build();

    std::vector<std::shared_ptr<const columngenerationsolver::Cut>> cuts
        = separate_subset_row_cuts(solution, 0, {1, 1, 1});

    ASSERT_EQ(cuts.size(), 1);
    const SubsetRowCutExtra& extra
        = *std::static_pointer_cast<SubsetRowCutExtra>(cuts[0]->extra);
    EXPECT_EQ(extra.item_type_ids, std::vector<ItemTypeId>({0, 1, 2}));
    EXPECT_EQ(cuts[0]->upper_bound, 1);
}
