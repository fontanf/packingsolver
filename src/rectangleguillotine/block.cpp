#include "rectangleguillotine/block.hpp"

#include "rectangleguillotine/instance_cache.hpp"
#include "rectangleguillotine/block_generation.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include <algorithm>
#include <functional>
#include <ostream>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;


std::ostream& packingsolver::rectangleguillotine::operator<<(
        std::ostream& os,
        const Block& block)
{
    os << "Block rect=(" << block.rect.w << "x" << block.rect.h << ")"
       << " items=" << block.number_of_items;
    return os;
}

std::vector<Block> packingsolver::rectangleguillotine::compute_simple_blocks(
        const Instance& instance,
        BinTypeId bin_type_id,
        ItemTypeId item_type_id)
{
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length bin_w = bin_type.rect.w;
    Length bin_h = bin_type.rect.h;
    Length cut_thickness = instance.parameters().cut_thickness;
    const ItemType& item_type = instance.item_type(item_type_id);

    std::vector<Block> blocks;
    if (item_type.copies < 1)
        return blocks;
    int number_of_rotations = item_type.oriented ? 1 : 2;
    for (int rot_idx = 0; rot_idx < number_of_rotations; ++rot_idx) {
        bool rotate = (rot_idx == 1);
        Length bw = item_type.width(rotate);
        Length bh = item_type.height(rotate);
        ItemPos copies_max_x = (std::min)(
                item_type.copies,
                (ItemPos)((bin_w + cut_thickness) / (bw + cut_thickness)));
        for (ItemPos cx = 1; cx <= copies_max_x; ++cx) {
            ItemPos copies_max_y = (std::min)(
                    item_type.copies / cx,
                    (ItemPos)((bin_h + cut_thickness) / (bh + cut_thickness)));
            for (ItemPos cy = 1; cy <= copies_max_y; ++cy) {
                Block block;
                block.is_simple = true;
                block.item_type_id = item_type_id;
                block.rotate = rotate;
                block.rect = {
                    cx * bw + (cx - 1) * cut_thickness,
                    cy * bh + (cy - 1) * cut_thickness};
                block.item_area = cx * cy * item_type.area();
                block.item_profit = (double)(cx * cy) * item_type.profit;
                block.item_copies = {{item_type_id, cx * cy}};
                block.number_of_items = cx * cy;
                block.resource_consumption = compute_resource_consumption(
                        instance, bin_type_id, block.item_copies);
                if (!resource_feasible(instance, bin_type_id, {}, block.resource_consumption))
                    continue;
                block.resource_ids = compute_resource_ids(
                        instance,
                        bin_type_id,
                        block.item_copies);
                blocks.push_back(std::move(block));
            }
        }
    }
    return blocks;
}

////////////////////////////////////////////////////////////////////////////////
//////////////////////////////// BlockCutTree //////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

BlockCutTree::BlockCutTree(
        const Instance& instance,
        BinTypeId bin_type_id,
        const std::vector<Block>& blocks,
        CutOrientation first_cut_orientation):
    instance_(instance),
    bin_type_id_(bin_type_id),
    blocks_(blocks),
    first_cut_orientation_(first_cut_orientation),
    cut_thickness_(instance.parameters().cut_thickness)
{
    const BinType& bin_type = instance_.bin_type(bin_type_id_);
    Node root;
    root.depth = 0;
    root.l = (bin_type.left_trim_type == TrimType::Hard)? bin_type.left_trim: 0;
    root.r = bin_type.rect.w - ((bin_type.right_trim_type == TrimType::Hard)? bin_type.right_trim: 0);
    root.b = (bin_type.bottom_trim_type == TrimType::Hard)? bin_type.bottom_trim: 0;
    root.t = bin_type.rect.h - ((bin_type.top_trim_type == TrimType::Hard)? bin_type.top_trim: 0);
    nodes_.push_back(root);
}

bool BlockCutTree::cut_is_vertical(Depth depth) const
{
    bool even_depth = (depth % 2 == 0);
    if (first_cut_orientation_ == CutOrientation::Vertical)
        return even_depth;
    else  // Horizontal
        return !even_depth;
}

ItemPos BlockCutTree::add_node(
        ItemPos parent_id,
        Length l,
        Length r,
        Length b,
        Length t)
{
    ItemPos node_id = (ItemPos)nodes_.size();
    Node node;
    node.depth = nodes_[parent_id].depth + 1;
    node.l = l;
    node.r = r;
    node.b = b;
    node.t = t;
    nodes_.push_back(node);
    nodes_[parent_id].children.push_back(node_id);
    return node_id;
}

void BlockCutTree::add_simple_block(
        ItemPos node_id,
        const Block& block,
        Length x,
        Length y)
{
    const ItemType& item_type = instance_.item_type(block.item_type_id);
    Length item_width = item_type.width(block.rotate);
    Length item_height = item_type.height(block.rotate);
    ItemPos number_of_columns = (item_width > 0)?
        (block.rect.w + cut_thickness_) / (item_width + cut_thickness_): 1;
    ItemPos number_of_rows = (item_height > 0)?
        (block.rect.h + cut_thickness_) / (item_height + cut_thickness_): 1;

    if (number_of_columns == 1 && number_of_rows == 1) {
        // The root can't be an item: the item is then its only child.
        if (node_id == 0)
            node_id = add_node(node_id, x, x + item_width, y, y + item_height);
        nodes_[node_id].item_type_id = block.item_type_id;
        return;
    }

    bool required_vertical = cut_is_vertical(nodes_[node_id].depth);

    if (number_of_columns == 1) {
        // Only horizontal cuts; add a wrapper if the cuts must be vertical.
        if (required_vertical) {
            ItemPos wrapper_id = add_node(node_id, x, x + item_width, y, y + block.rect.h);
            add_simple_block(wrapper_id, block, x, y);
            return;
        }
        for (ItemPos row = 0; row < number_of_rows; ++row) {
            Length cell_bottom = y + row * (item_height + cut_thickness_);
            ItemPos cell_id = add_node(node_id, x, x + item_width, cell_bottom, cell_bottom + item_height);
            nodes_[cell_id].item_type_id = block.item_type_id;
        }
        return;
    }

    if (number_of_rows == 1) {
        // Only vertical cuts; add a wrapper if the cuts must be horizontal.
        if (!required_vertical) {
            ItemPos wrapper_id = add_node(node_id, x, x + block.rect.w, y, y + item_height);
            add_simple_block(wrapper_id, block, x, y);
            return;
        }
        for (ItemPos column = 0; column < number_of_columns; ++column) {
            Length cell_left = x + column * (item_width + cut_thickness_);
            ItemPos cell_id = add_node(node_id, cell_left, cell_left + item_width, y, y + item_height);
            nodes_[cell_id].item_type_id = block.item_type_id;
        }
        return;
    }

    // Several columns and rows: the outer cuts have the required orientation.
    if (required_vertical) {
        for (ItemPos column = 0; column < number_of_columns; ++column) {
            Length column_left = x + column * (item_width + cut_thickness_);
            ItemPos column_id = add_node(node_id, column_left, column_left + item_width, y, y + block.rect.h);
            for (ItemPos row = 0; row < number_of_rows; ++row) {
                Length cell_bottom = y + row * (item_height + cut_thickness_);
                ItemPos cell_id = add_node(column_id, column_left, column_left + item_width, cell_bottom, cell_bottom + item_height);
                nodes_[cell_id].item_type_id = block.item_type_id;
            }
        }
    } else {
        for (ItemPos row = 0; row < number_of_rows; ++row) {
            Length row_bottom = y + row * (item_height + cut_thickness_);
            ItemPos row_id = add_node(node_id, x, x + block.rect.w, row_bottom, row_bottom + item_height);
            for (ItemPos column = 0; column < number_of_columns; ++column) {
                Length cell_left = x + column * (item_width + cut_thickness_);
                ItemPos cell_id = add_node(row_id, cell_left, cell_left + item_width, row_bottom, row_bottom + item_height);
                nodes_[cell_id].item_type_id = block.item_type_id;
            }
        }
    }
}

void BlockCutTree::add_block(
        ItemPos node_id,
        const Block& block,
        Length x,
        Length y,
        Length width,
        Length height)
{
    bool required_vertical = cut_is_vertical(nodes_[node_id].depth);

    // Excess width: a vertical cut, the block on the left, waste on the right.
    // The cut is needed even when the gap does not exceed the cut thickness,
    // but then no waste node is created (the cut consumes the whole gap).
    if (width > block.rect.w) {
        if (!required_vertical) {
            ItemPos wrapper_id = add_node(node_id, x, x + width, y, y + height);
            add_block(wrapper_id, block, x, y, width, height);
            return;
        }
        ItemPos left_id = add_node(node_id, x, x + block.rect.w, y, y + height);
        if (width > block.rect.w + cut_thickness_)
            add_node(node_id, x + block.rect.w, x + width, y, y + height);
        add_block(left_id, block, x, y, block.rect.w, height);
        return;
    }

    // Excess height: a horizontal cut, the block below, waste above.
    // The cut is needed even when the gap does not exceed the cut thickness,
    // but then no waste node is created (the cut consumes the whole gap).
    if (height > block.rect.h) {
        if (required_vertical) {
            ItemPos wrapper_id = add_node(node_id, x, x + width, y, y + height);
            add_block(wrapper_id, block, x, y, width, height);
            return;
        }
        ItemPos bottom_id = add_node(node_id, x, x + width, y, y + block.rect.h);
        if (height > block.rect.h + cut_thickness_)
            add_node(node_id, x, x + width, y + block.rect.h, y + height);
        add_block(bottom_id, block, x, y, width, block.rect.h);
        return;
    }

    // No excess: the region is the rectangle of the block.
    if (block.is_simple) {
        add_simple_block(node_id, block, x, y);
        return;
    }

    // Combined block: split it into its two children.
    if (block.cut_is_vertical != required_vertical) {
        ItemPos wrapper_id = add_node(node_id, x, x + block.rect.w, y, y + block.rect.h);
        add_block(wrapper_id, block, x, y, block.rect.w, block.rect.h);
        return;
    }
    const Block& child_1 = blocks_[block.child_1_id];
    const Block& child_2 = blocks_[block.child_2_id];
    if (block.cut_is_vertical) {
        Length cut_x = x + child_1.rect.w;
        Length right_x = cut_x + cut_thickness_;
        ItemPos left_id = add_node(node_id, x, cut_x, y, y + block.rect.h);
        ItemPos right_id = add_node(node_id, right_x, x + block.rect.w, y, y + block.rect.h);
        add_block(left_id, child_1, x, y, child_1.rect.w, block.rect.h);
        add_block(right_id, child_2, right_x, y, child_2.rect.w, block.rect.h);
    } else {
        Length cut_y = y + child_1.rect.h;
        Length top_y = cut_y + cut_thickness_;
        ItemPos bottom_id = add_node(node_id, x, x + block.rect.w, y, cut_y);
        ItemPos top_id = add_node(node_id, x, x + block.rect.w, top_y, y + block.rect.h);
        add_block(bottom_id, child_1, x, y, block.rect.w, child_1.rect.h);
        add_block(top_id, child_2, x, top_y, block.rect.w, child_2.rect.h);
    }
}

Solution BlockCutTree::to_solution() const
{
    // Depth-first traversal of the nodes feeding the solution builder.
    // Mirrors the traversal in SolutionBuilder::read(): for each non-root
    // node call add_node(depth, cut_position) then optionally
    // set_last_node_item.
    SolutionBuilder solution_builder(instance_);
    solution_builder.add_bin(bin_type_id_, 1, first_cut_orientation_);

    // 'l' and 'b' are the coordinates of the bottom-left corner of the node
    // as built by SolutionBuilder. They differ from those of the cut node
    // inside soft left and bottom trims: the first child of such a node is
    // then preceded by a waste node, separated from it by a cut.
    std::function<void(ItemPos, Length, Length)> dfs = [&](
            ItemPos node_id,
            Length l,
            Length b)
    {
        const Node& node = nodes_[node_id];
        if (node.item_type_id >= 0) {
            solution_builder.set_last_node_item(node.item_type_id);
            return;
        }
        Depth child_depth = node.depth + 1;
        bool child_is_vertical = cut_is_vertical(node.depth);
        Length position = child_is_vertical? l: b;
        for (ItemPos child_id: node.children) {
            const Node& child = nodes_[child_id];
            Length child_start = child_is_vertical? child.l: child.b;
            if (child_start > position) {
                if (child_start - cut_thickness_ <= position) {
                    throw std::logic_error(
                            FUNC_SIGNATURE + ": "
                            "gap too small for a waste node; "
                            "position: " + std::to_string(position) + "; "
                            "child_start: " + std::to_string(child_start) + ".");
                }
                solution_builder.add_node(child_depth, child_start - cut_thickness_);
            }
            Length cut_position = child_is_vertical? child.r: child.t;
            solution_builder.add_node(child_depth, cut_position);
            if (child_is_vertical) {
                dfs(child_id, child_start, b);
            } else {
                dfs(child_id, l, child_start);
            }
            position = cut_position + cut_thickness_;
        }
    };
    dfs(0, nodes_[0].l, nodes_[0].b);

    Solution solution = solution_builder.build();

    // Check feasibility.
    if (!solution.item_copies_feasible()) {
        throw std::logic_error(
                FUNC_SIGNATURE + ": solution doesn't satisfy item copies.");
    }

    return solution;
}

const std::vector<std::vector<Block>>* Instance::get_blocks(
        const optimizationtools::Timer& timer) const
{
    if (blocks_cache_->computed.load(std::memory_order_acquire))
        return &blocks_cache_->blocks;
    if (timer.needs_to_end())
        return nullptr;
    // Only one thread computes the blocks; the other ones wait for it.
    std::lock_guard<std::mutex> lock(blocks_cache_->mutex);
    if (blocks_cache_->computed.load(std::memory_order_acquire))
        return &blocks_cache_->blocks;
    BlockGenerationParameters block_generation_parameters;
    block_generation_parameters.verbosity_level = 0;
    block_generation_parameters.timer = timer;
    block_generation_parameters.report_solutions = false;
    BlockGenerationOutput block_generation_output = block_generation(
            *this,
            block_generation_parameters);
    if (timer.needs_to_end())
        return nullptr;
    blocks_cache_->blocks = std::move(block_generation_output.blocks);
    blocks_cache_->computed.store(true, std::memory_order_release);
    return &blocks_cache_->blocks;
}
