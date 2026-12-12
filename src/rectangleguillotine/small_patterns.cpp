#include "rectangleguillotine/small_patterns.hpp"

#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"
#include "packingsolver/rectangleguillotine/solution_builder.hpp"

#include "optimizationtools/utils/utils.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <unordered_map>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

bool packingsolver::rectangleguillotine::small_patterns_supported(
        const Instance& instance)
{
    if (instance.objective() != Objective::Knapsack)
        return false;
    if (instance.number_of_bin_types() != 1
            || instance.number_of_bins() != 1) {
        return false;
    }
    const BinType& bin_type = instance.bin_type(0);
    if (!bin_type.defects.empty()
            || !bin_type.fixed_items.empty()
            || bin_type.left_trim != 0
            || bin_type.right_trim != 0
            || bin_type.bottom_trim != 0
            || bin_type.top_trim != 0) {
        return false;
    }
    // The supersets of a subset which exceeds the capacity of a resource
    // which is not penalized are pruned: the consumptions must not be
    // negative.
    for (const Resource& resource: bin_type.resources) {
        for (const auto& item_consumption: resource.item_consumptions)
            for (double consumption: item_consumption.second)
                if (consumption < 0)
                    return false;
    }
    if (instance.number_of_non_empty_stacks() != instance.number_of_item_types())
        return false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).copies_min > 0)
            return false;
    }
    const auto& parameters = instance.parameters();
    if (parameters.cut_type != CutType::Exact
            && parameters.cut_type != CutType::NonExact) {
        return false;
    }
    if (parameters.minimum_waste_length != 0
            || parameters.minimum_distance_1_cuts != 0
            || parameters.maximum_distance_1_cuts != -1
            || parameters.minimum_distance_2_cuts != 0
            || parameters.maximum_distance_2_cuts != -1
            || parameters.maximum_number_1_cuts != -1
            || parameters.maximum_number_2_cuts != -1) {
        return false;
    }
    return true;
}

namespace
{

/**
 * Subset of items, as the sorted positions of their item types in the order
 * of the enumeration (a position appears once per copy).
 */
using Subset = std::vector<ItemPos>;

struct SubsetHasher
{
    std::size_t operator()(const Subset& subset) const
    {
        std::size_t hash = 0;
        for (ItemPos order_pos: subset)
            optimizationtools::hash_combine(hash, std::hash<ItemPos>{}(order_pos));
        return hash;
    }
};

/**
 * Pareto-minimal dimensions of the patterns of a subset of items, with the
 * way to build such a pattern.
 */
struct PatternDimensions
{
    Length width;

    Length height;

    /** 'true' iff the subset has a single item. */
    bool is_leaf = false;

    /** For a single item, 'true' iff it is rotated. */
    bool rotate = false;

    /**
     * Otherwise, 'true' iff the patterns of the two parts are side by side,
     * separated by a vertical cut, 'false' iff they are one above the other.
     */
    bool vertical = false;

    /** Positions in the subset of the items of the first part. */
    std::uint32_t first_part_mask = 0;

    /** Positions of the dimensions of the patterns of the two parts. */
    ItemPos first_part_dimensions_pos = -1;
    ItemPos second_part_dimensions_pos = -1;
};

/**
 * Slicing tree of a pattern, where the consecutive cuts of the same
 * orientation are merged.
 */
struct PatternNode
{
    Length width;

    Length height;

    /** Item type of a leaf, -1 otherwise. */
    ItemTypeId item_type_id = -1;

    /** Orientation of the cuts between the children. */
    bool vertical = false;

    std::vector<PatternNode> children;
};

class SmallPatterns
{

public:

    SmallPatterns(
            const Instance& instance,
            const SmallPatternsParameters& parameters,
            AlgorithmFormatter& algorithm_formatter):
        instance_(instance),
        parameters_(parameters),
        algorithm_formatter_(algorithm_formatter),
        bin_type_(instance.bin_type(0)),
        cut_thickness_(instance.parameters().cut_thickness),
        bin_area_(bin_type_.rect.area()),
        consumptions_(bin_type_.number_of_resources(), 0.0),
        negative_penalties_(negative_penalty_sum(instance))
    {
        // Item types of positive profit which fit in the bin, by decreasing
        // profit.
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            if (item_type.profit <= 0)
                continue;
            bool fits = (item_type.rect.w <= bin_type_.rect.w
                    && item_type.rect.h <= bin_type_.rect.h)
                || (!item_type.oriented
                        && item_type.rect.h <= bin_type_.rect.w
                        && item_type.rect.w <= bin_type_.rect.h);
            if (fits)
                order_.push_back(item_type_id);
        }
        std::stable_sort(
                order_.begin(),
                order_.end(),
                [&instance](
                    ItemTypeId item_type_id_1,
                    ItemTypeId item_type_id_2)
                {
                    return instance.item_type(item_type_id_1).profit
                        > instance.item_type(item_type_id_2).profit;
                });

        // The profits of the items, one per copy, in the order of the
        // enumeration, and their prefix sums, to bound the profit of the
        // items which may still be added.
        profit_prefix_sums_.push_back(0);
        for (ItemTypeId item_type_id: order_) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            ItemPos copies = (std::min)(
                    item_type.copies,
                    (ItemPos)(bin_area_ / item_type.area()));
            copies_.push_back(copies);
            first_copy_pos_.push_back(profit_prefix_sums_.size() - 1);
            for (ItemPos copy = 0; copy < copies; ++copy)
                profit_prefix_sums_.push_back(profit_prefix_sums_.back() + item_type.profit);
        }
    }

    /** Number of items which may be packed. */
    ItemPos number_of_items() const { return profit_prefix_sums_.size() - 1; }

    /**
     * Enumerate the patterns with at most 'maximum_number_of_items' items.
     *
     * Return 'false' iff it has been interrupted.
     */
    bool enumerate(ItemPos maximum_number_of_items)
    {
        maximum_number_of_items_ = maximum_number_of_items;
        maximum_number_of_items_reached_ = false;
        pruned_ = false;
        interrupted_ = false;
        search(0, 0, 0);
        return !interrupted_;
    }

    /**
     * Return 'true' iff the last enumeration enumerated all the patterns
     * which may be strictly better than the threshold, whatever their number
     * of items: no pattern has reached the maximum number of items, and no
     * subset has been pruned because of it.
     */
    bool complete() const
    {
        return !interrupted_
            && !maximum_number_of_items_reached_
            && !pruned_;
    }

    /**
     * Threshold of the enumeration: the patterns of profit lower or equal
     * are not useful.
     */
    Profit threshold()
    {
        Profit threshold = (std::max)(
                best_profit_,
                parameters_.best_known_profit());
        // The patterns below the knapsack cutoff are not useful (see
        // 'Instance::knapsack_cutoff').
        if (std::isfinite(instance_.knapsack_cutoff()))
            threshold = (std::max)(threshold, instance_.knapsack_cutoff());
        return threshold;
    }

    /**
     * Bound on the profit of the patterns once all of them have been
     * enumerated (see 'complete').
     */
    Profit bound()
    {
        return (std::max)(threshold(), unreported_profit_);
    }

private:

    /** Return the dimensions of the patterns of a subset. */
    const std::vector<PatternDimensions>& dimensions(const Subset& subset)
    {
        auto dimensions_it = dimensions_.find(subset);
        if (dimensions_it != dimensions_.end())
            return dimensions_it->second;

        std::vector<PatternDimensions> candidates;
        if (subset.size() == 1) {
            const ItemType& item_type = instance_.item_type(order_[subset[0]]);
            for (int rotate = 0; rotate <= 1; ++rotate) {
                if (rotate == 1
                        && (item_type.oriented
                            || item_type.rect.w == item_type.rect.h)) {
                    continue;
                }
                PatternDimensions pattern_dimensions;
                pattern_dimensions.width = item_type.width(rotate == 1);
                pattern_dimensions.height = item_type.height(rotate == 1);
                pattern_dimensions.is_leaf = true;
                pattern_dimensions.rotate = (rotate == 1);
                candidates.push_back(pattern_dimensions);
            }
        } else {
            ItemPos subset_size = subset.size();
            Subset first_part;
            Subset second_part;
            // The bipartitions whose first part contains the first item.
            for (std::uint32_t mask = 1;
                    mask < ((std::uint32_t)1 << subset_size) - 1;
                    mask += 2) {
                // With several copies of an item type, the copies in the
                // first part are its first ones, so that each bipartition is
                // considered once.
                bool duplicate = false;
                for (ItemPos pos = 1; pos < subset_size; ++pos) {
                    if (subset[pos] == subset[pos - 1]
                            && ((mask >> pos) & 1)
                            && !((mask >> (pos - 1)) & 1)) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate)
                    continue;
                first_part.clear();
                second_part.clear();
                for (ItemPos pos = 0; pos < subset_size; ++pos) {
                    if ((mask >> pos) & 1) {
                        first_part.push_back(subset[pos]);
                    } else {
                        second_part.push_back(subset[pos]);
                    }
                }
                // The references to the elements of an 'unordered_map'
                // remain valid when elements are inserted.
                const std::vector<PatternDimensions>& first_part_dimensions = dimensions(first_part);
                if (first_part_dimensions.empty())
                    continue;
                const std::vector<PatternDimensions>& second_part_dimensions = dimensions(second_part);
                for (ItemPos first_pos = 0;
                        first_pos < (ItemPos)first_part_dimensions.size();
                        ++first_pos) {
                    const PatternDimensions& dimensions_1 = first_part_dimensions[first_pos];
                    for (ItemPos second_pos = 0;
                            second_pos < (ItemPos)second_part_dimensions.size();
                            ++second_pos) {
                        const PatternDimensions& dimensions_2 = second_part_dimensions[second_pos];
                        for (int vertical = 0; vertical <= 1; ++vertical) {
                            PatternDimensions pattern_dimensions;
                            if (vertical == 1) {
                                pattern_dimensions.width = dimensions_1.width + cut_thickness_ + dimensions_2.width;
                                pattern_dimensions.height = (std::max)(dimensions_1.height, dimensions_2.height);
                            } else {
                                pattern_dimensions.width = (std::max)(dimensions_1.width, dimensions_2.width);
                                pattern_dimensions.height = dimensions_1.height + cut_thickness_ + dimensions_2.height;
                            }
                            pattern_dimensions.vertical = (vertical == 1);
                            pattern_dimensions.first_part_mask = mask;
                            pattern_dimensions.first_part_dimensions_pos = first_pos;
                            pattern_dimensions.second_part_dimensions_pos = second_pos;
                            candidates.push_back(pattern_dimensions);
                        }
                    }
                }
            }
        }

        // Keep the Pareto-minimal dimensions which fit in the bin.
        std::sort(
                candidates.begin(),
                candidates.end(),
                [](
                    const PatternDimensions& dimensions_1,
                    const PatternDimensions& dimensions_2)
                {
                    if (dimensions_1.width != dimensions_2.width)
                        return dimensions_1.width < dimensions_2.width;
                    return dimensions_1.height < dimensions_2.height;
                });
        std::vector<PatternDimensions> pareto_dimensions;
        for (const PatternDimensions& pattern_dimensions: candidates) {
            if (pattern_dimensions.width > bin_type_.rect.w
                    || pattern_dimensions.height > bin_type_.rect.h) {
                continue;
            }
            if (!pareto_dimensions.empty()
                    && pattern_dimensions.height >= pareto_dimensions.back().height) {
                continue;
            }
            pareto_dimensions.push_back(pattern_dimensions);
        }
        return dimensions_.emplace(subset, pareto_dimensions).first->second;
    }

    /**
     * Add the items of the item types from position 'order_pos_start' in the
     * order of the enumeration to the current subset.
     */
    void search(
            ItemPos order_pos_start,
            Profit profit,
            Area area)
    {
        ItemPos number_of_remaining_items = maximum_number_of_items_ - (ItemPos)subset_.size();
        for (ItemPos order_pos = order_pos_start;
                order_pos < (ItemPos)order_.size();
                ++order_pos) {
            if (interrupted_)
                return;
            number_of_nodes_++;
            if (number_of_nodes_ % 256 == 0
                    && (parameters_.timer.needs_to_end()
                        || algorithm_formatter_.end_boolean())) {
                interrupted_ = true;
                return;
            }

            // Number of copies of the item type already in the subset.
            ItemPos copy = 0;
            for (auto subset_it = subset_.rbegin();
                    subset_it != subset_.rend() && *subset_it == order_pos;
                    ++subset_it) {
                copy++;
            }
            if (copy >= copies_[order_pos])
                continue;

            // Bound: the profits of the next items, which are the largest
            // ones, and the negative penalties. The bounds of the next item
            // types are lower.
            ItemPos first_copy_pos = first_copy_pos_[order_pos] + copy;
            ItemPos last_copy_pos = (std::min)(
                    first_copy_pos + number_of_remaining_items,
                    number_of_items());
            Profit bound = profit - penalty_
                + profit_prefix_sums_[last_copy_pos]
                - profit_prefix_sums_[first_copy_pos]
                + negative_penalties_;
            Profit current_threshold = threshold();
            if (bound <= current_threshold) {
                // The subsets are only pruned because of the maximum number
                // of items if the bound with all the next items is greater.
                Profit bound_all_items = profit - penalty_
                    + profit_prefix_sums_[number_of_items()]
                    - profit_prefix_sums_[first_copy_pos]
                    + negative_penalties_;
                if (bound_all_items > current_threshold)
                    pruned_ = true;
                break;
            }

            ItemTypeId item_type_id = order_[order_pos];
            const ItemType& item_type = instance_.item_type(item_type_id);
            if (area + item_type.area() > bin_area_)
                continue;

            // Update the consumptions of the resources.
            Profit previous_penalty = penalty_;
            bool resources_feasible = true;
            std::vector<std::pair<ResourceId, double>> previous_consumptions;
            if (!item_type.resources.empty()) {
                for (const ItemResourceConsumption& item_resource_consumption: item_type.resources[0]) {
                    const Resource& resource = bin_type_.resource(item_resource_consumption.resource_id);
                    double consumption = schedule_consumption(
                            resource.item_consumptions[item_resource_consumption.consumption_pos].second,
                            copy);
                    double& resource_consumption = consumptions_[item_resource_consumption.resource_id];
                    previous_consumptions.push_back({item_resource_consumption.resource_id, resource_consumption});
                    bool exceeded = strictly_greater_resource(
                            resource_consumption,
                            resource.capacity,
                            resource.tolerance);
                    resource_consumption += consumption;
                    if (strictly_greater_resource(
                                resource_consumption,
                                resource.capacity,
                                resource.tolerance)) {
                        if (!resource.penalize) {
                            resources_feasible = false;
                        } else if (!exceeded) {
                            penalty_ += resource.penalty;
                        }
                    }
                }
            }

            if (resources_feasible) {
                subset_.push_back(order_pos);
                const std::vector<PatternDimensions>& subset_dimensions = dimensions(subset_);
                if (!subset_dimensions.empty()) {
                    Profit subset_profit = profit + item_type.profit - penalty_;
                    if (subset_profit > threshold())
                        update_best(subset_profit);
                    if ((ItemPos)subset_.size() < maximum_number_of_items_) {
                        search(order_pos, profit + item_type.profit, area + item_type.area());
                    } else if (maximum_number_of_items_ < number_of_items()) {
                        maximum_number_of_items_reached_ = true;
                    }
                }
                subset_.pop_back();
            }

            // Restore the consumptions of the resources.
            for (const auto& previous_consumption: previous_consumptions)
                consumptions_[previous_consumption.first] = previous_consumption.second;
            penalty_ = previous_penalty;
        }
    }

    /** Build the slicing tree of a pattern of a subset. */
    PatternNode pattern(
            const Subset& subset,
            ItemPos dimensions_pos)
    {
        const PatternDimensions& pattern_dimensions = dimensions(subset)[dimensions_pos];
        PatternNode node;
        node.width = pattern_dimensions.width;
        node.height = pattern_dimensions.height;
        if (pattern_dimensions.is_leaf) {
            node.item_type_id = order_[subset[0]];
            return node;
        }
        node.vertical = pattern_dimensions.vertical;
        Subset first_part;
        Subset second_part;
        for (ItemPos pos = 0; pos < (ItemPos)subset.size(); ++pos) {
            if ((pattern_dimensions.first_part_mask >> pos) & 1) {
                first_part.push_back(subset[pos]);
            } else {
                second_part.push_back(subset[pos]);
            }
        }
        PatternNode children[2] = {
            pattern(first_part, pattern_dimensions.first_part_dimensions_pos),
            pattern(second_part, pattern_dimensions.second_part_dimensions_pos)};
        for (PatternNode& child: children) {
            if (child.item_type_id == -1 && child.vertical == node.vertical) {
                for (PatternNode& grandchild: child.children)
                    node.children.push_back(std::move(grandchild));
            } else {
                node.children.push_back(std::move(child));
            }
        }
        return node;
    }

    /**
     * Add the nodes of a pattern to a solution.
     *
     * The node of depth 'depth' at coordinates 'left', 'bottom', 'right',
     * 'top' has already been added, and the pattern is placed in its bottom
     * left corner.
     *
     * Return the maximum depth of the nodes added.
     */
    Depth add_nodes(
            SolutionBuilder& solution_builder,
            CutOrientation first_cut_orientation,
            const PatternNode& node,
            Depth depth,
            Length left,
            Length bottom,
            Length right,
            Length top)
    {
        // The children of a node of depth 'depth' are separated by vertical
        // cuts iff 'depth + 1' is odd with a vertical first cut orientation,
        // or even with a horizontal one (see 'SolutionBuilder::read').
        bool children_vertical = ((first_cut_orientation == CutOrientation::Vertical)
                == ((depth + 1) % 2 == 1));
        if (node.item_type_id != -1
                && depth >= 1
                && right - left == node.width
                && top - bottom == node.height) {
            solution_builder.set_last_node_item(node.item_type_id);
            return depth;
        }
        if (node.item_type_id == -1 && node.vertical == children_vertical) {
            Depth maximum_depth = depth;
            Length position = (children_vertical)? left: bottom;
            for (const PatternNode& child: node.children) {
                Length end = position + ((children_vertical)? child.width: child.height);
                solution_builder.add_node(depth + 1, end);
                Depth child_depth = (children_vertical)?
                    add_nodes(solution_builder, first_cut_orientation, child, depth + 1, position, bottom, end, top):
                    add_nodes(solution_builder, first_cut_orientation, child, depth + 1, left, position, right, end);
                maximum_depth = (std::max)(maximum_depth, child_depth);
                position = end + cut_thickness_;
            }
            return maximum_depth;
        }
        // A single child containing the pattern, whose children are
        // separated by cuts of the other orientation, or which is closer to
        // the dimensions of the item.
        if (children_vertical) {
            solution_builder.add_node(depth + 1, left + node.width);
            return add_nodes(solution_builder, first_cut_orientation, node, depth + 1, left, bottom, left + node.width, top);
        } else {
            solution_builder.add_node(depth + 1, bottom + node.height);
            return add_nodes(solution_builder, first_cut_orientation, node, depth + 1, left, bottom, right, bottom + node.height);
        }
    }

    /** Report the pattern of the current subset as the new best solution. */
    void update_best(Profit subset_profit)
    {
        PatternNode root = pattern(subset_, 0);
        CutOrientation first_cut_orientation = instance_.parameters().first_stage_orientation;
        if (first_cut_orientation == CutOrientation::Any) {
            first_cut_orientation = (root.item_type_id == -1 && !root.vertical)?
                CutOrientation::Horizontal:
                CutOrientation::Vertical;
        }
        SolutionBuilder solution_builder(instance_);
        solution_builder.add_bin(0, 1, first_cut_orientation);
        Depth depth = add_nodes(
                solution_builder,
                first_cut_orientation,
                root,
                0,
                0,
                0,
                bin_type_.rect.w,
                bin_type_.rect.h);
        // The pattern needs too many stages.
        if (depth > instance_.parameters().number_of_stages) {
            unreported_profit_ = (std::max)(unreported_profit_, subset_profit);
            return;
        }
        Solution solution = solution_builder.build();
        best_profit_ = subset_profit;
        std::stringstream label;
        label << "k " << maximum_number_of_items_;
        algorithm_formatter_.update_solution(solution, label.str());
    }

    /*
     * Private attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    const SmallPatternsParameters& parameters_;

    /** Algorithm formatter. */
    AlgorithmFormatter& algorithm_formatter_;

    /** Bin type. */
    const BinType& bin_type_;

    /** Cut thickness. */
    Length cut_thickness_;

    /** Area of the bin. */
    Area bin_area_;

    /** Item types in the order of the enumeration. */
    std::vector<ItemTypeId> order_;

    /**
     * For each item type in the order of the enumeration, maximum number of
     * copies.
     */
    std::vector<ItemPos> copies_;

    /**
     * For each item type in the order of the enumeration, position of its
     * first copy in 'profit_prefix_sums_'.
     */
    std::vector<ItemPos> first_copy_pos_;

    /** Prefix sums of the profits of the copies of the items. */
    std::vector<Profit> profit_prefix_sums_;

    /** Dimensions of the patterns of the subsets. */
    std::unordered_map<Subset, std::vector<PatternDimensions>, SubsetHasher> dimensions_;

    /** Maximum number of items of the current enumeration. */
    ItemPos maximum_number_of_items_ = 0;

    /** Current subset. */
    Subset subset_;

    /** Consumptions of the resources of the current subset. */
    std::vector<double> consumptions_;

    /** Penalty of the current subset. */
    Profit penalty_ = 0;

    /** Sum of the negative penalties. */
    Profit negative_penalties_ = 0;

    /** Profit of the best pattern found. */
    Profit best_profit_ = 0;

    /**
     * Largest profit of the patterns which haven't been reported because
     * they need too many stages.
     */
    Profit unreported_profit_ = -std::numeric_limits<Profit>::infinity();

    /** Number of nodes of the enumeration. */
    Counter number_of_nodes_ = 0;

    /**
     * 'true' iff a subset of the current enumeration has reached the
     * maximum number of items.
     */
    bool maximum_number_of_items_reached_ = false;

    /** 'true' iff a subset of the current enumeration has been pruned. */
    bool pruned_ = false;

    /** 'true' iff the current enumeration has been interrupted. */
    bool interrupted_ = false;

};

}

const SmallPatternsOutput packingsolver::rectangleguillotine::small_patterns(
        const Instance& instance,
        const SmallPatternsParameters& parameters)
{
    SmallPatternsOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (!small_patterns_supported(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "instance not supported.");
    }

    SmallPatterns small_patterns(instance, parameters, algorithm_formatter);
    ItemPos maximum_number_of_items_first = (parameters.maximum_number_of_items >= 0)?
        parameters.maximum_number_of_items:
        1;
    // The bipartitions of a subset are represented by the bits of an
    // 'std::uint32_t'.
    ItemPos maximum_number_of_items_last = (std::min)(
            (ItemPos)31,
            (parameters.maximum_number_of_items >= 0)?
            parameters.maximum_number_of_items:
            small_patterns.number_of_items());
    for (ItemPos maximum_number_of_items = maximum_number_of_items_first;
            maximum_number_of_items <= maximum_number_of_items_last;
            ++maximum_number_of_items) {
        if (!small_patterns.enumerate(maximum_number_of_items))
            break;
        output.maximum_number_of_items = maximum_number_of_items;
        if (small_patterns.complete()) {
            // All the patterns which may be strictly better than the
            // threshold have been enumerated: a pattern is a slicing tree,
            // whatever the number of stages.
            algorithm_formatter.update_knapsack_bound(small_patterns.bound());
            break;
        }
    }

    algorithm_formatter.end();
    return output;
}
