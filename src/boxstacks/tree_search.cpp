#include "boxstacks/tree_search.hpp"

#include "packingsolver/boxstacks/algorithm_formatter.hpp"
#include "packingsolver/boxstacks/solution_builder.hpp"
#include "algorithms/thread_pool.hpp"
#include "treesearchsolver/iterative_beam_search_2.hpp"

#include "multiplechoicesubsetsumsolver/instance_builder.hpp"
#include "multiplechoicesubsetsumsolver/algorithms/dynamic_programming_bellman.hpp"

#include <thread>

#include <algorithm>
#include <string>
#include <cmath>
#include <numeric>
#include <unordered_set>

using namespace packingsolver;
using namespace packingsolver::boxstacks;

struct StackHasher
{
    std::hash<ItemTypeId> hasher;

    size_t operator()(const std::vector<ItemTypeId>& stack) const
    {
        size_t hash = 0;
        for (ItemTypeId item_type_id: stack)
            optimizationtools::hash_combine(hash, hasher(item_type_id));
        return hash;
    }
};

using StackSet = std::unordered_set<std::vector<ItemTypeId>, StackHasher>;

std::vector<StackSet> generate_all_stacks(
        const Instance& instance)
{
    std::vector<StackSet> item_type_stacks(instance.number_of_item_types());
    Counter number_of_generated_stacks = 0;

    std::vector<std::unordered_map<StackabilityId, std::vector<ItemTypeId>>> stackability_id_item_types(instance.number_of_groups());
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        auto it = stackability_id_item_types[item_type.group_id].find(item_type.stackability_id);
        if (it == stackability_id_item_types[item_type.group_id].end()) {
            stackability_id_item_types[item_type.group_id].insert({
                    item_type.stackability_id,
                    {item_type_id}});
        } else {
            it->second.push_back(item_type_id);
        }
    }

    for (GroupId group_id = 0; group_id < instance.number_of_groups(); ++group_id) {
        for (auto it: stackability_id_item_types[group_id]) {
            const auto& item_types = it.second;

            const BinType& bin_type = instance.bin_type(0);
            Weight w = bin_type.maximum_stack_density * instance.item_type(item_types[0]).area();
            Weight stack_maximum_weight = (std::min)(bin_type.maximum_weight, w);

            std::vector<ItemTypeId> node_stack;
            for (ItemTypeId item_type_id_new: item_types) {
                node_stack.push_back(-1);
                node_stack.push_back(item_type_id_new);
            }

            std::vector<ItemPos> current_stack_item_number_of_copies(instance.number_of_item_types(), 0);
            std::vector<ItemTypeId> current_stack_item_type_ids;
            std::vector<Length> current_stack_height = {0};
            std::vector<Weight> current_stack_weight = {0};
            std::vector<Weight> current_stack_remaining_weight = {std::numeric_limits<Weight>::infinity()};
            std::vector<ItemPos> current_stack_maximum_number_of_items = {instance.number_of_items()};

            while (!node_stack.empty()) {

                ItemTypeId item_type_id = node_stack.back();
                node_stack.pop_back();

                if (item_type_id == -1) {
                    current_stack_item_number_of_copies[current_stack_item_type_ids.back()]--;
                    current_stack_item_type_ids.pop_back();
                    current_stack_height.pop_back();
                    current_stack_weight.pop_back();
                    current_stack_remaining_weight.pop_back();
                    current_stack_maximum_number_of_items.pop_back();
                } else {

                    // Update current stack.
                    const ItemType& item_type = instance.item_type(item_type_id);
                    Length zj = item_type.z(Rotation::XYZ) - item_type.nesting_height;
                    current_stack_item_number_of_copies[item_type_id]++;
                    current_stack_item_type_ids.push_back(item_type_id);
                    current_stack_height.push_back(current_stack_height.back() + zj);
                    current_stack_weight.push_back(current_stack_weight.back() + item_type.weight);
                    current_stack_maximum_number_of_items.push_back((std::min)(
                                current_stack_maximum_number_of_items.back(),
                                item_type.maximum_stackability));
                    current_stack_remaining_weight.push_back((std::min)(
                                current_stack_remaining_weight.back() - item_type.weight,
                                item_type.maximum_weight_above));

                    // Update set of feasible stacks.
                    for (ItemTypeId item_type_id_tmp: current_stack_item_type_ids) {
                        item_type_stacks[item_type_id_tmp].insert(current_stack_item_type_ids);
                    }

                    // Initialize node_stack with stacks of one item.
                    number_of_generated_stacks++;
                    if (number_of_generated_stacks > 1e3) {
                        return {};
                    }

                    //for (ItemTypeId item_type_id: current_stack_item_type_ids)
                    //    std::cout << " " << item_type_id;
                    //std::cout << std::endl;

                    // Generate children.
                    for (ItemTypeId item_type_id: item_types) {
                        // Check feasibility.
                        if (current_stack_item_number_of_copies[item_type_id]
                                == instance.item_type(item_type_id).copies) {
                            continue;
                        }

                        const ItemType& item_type = instance.item_type(item_type_id);
                        Length zj = item_type.z(Rotation::XYZ) - item_type.nesting_height;
                        Length zi = bin_type.box.z;

                        // Check bin z.
                        if (current_stack_height.back() + zj > zi) {
                            continue;
                        }

                        // Check maximum weight.
                        Weight weight = current_stack_weight.back() + item_type.weight;
                        if (strictly_greater_weight(
                                    weight,
                                    stack_maximum_weight,
                                    instance.weight_tolerance())) {
                            continue;
                        }

                        // Check maximum stackability.
                        ItemPos last_stack_maximum_number_of_items = (std::min)(
                                current_stack_maximum_number_of_items.back(),
                                item_type.maximum_stackability);
                        if ((ItemPos)current_stack_item_type_ids.size() + 1
                                > last_stack_maximum_number_of_items) {
                            continue;
                        }

                        // Check maximum weight above.
                        if (item_type.weight > current_stack_remaining_weight.back()) {
                            continue;
                        }

                        // Update node stack.
                        //std::cout << "add " << item_type_id << std::endl;
                        node_stack.push_back(-1);
                        node_stack.push_back(item_type_id);
                    }
                }

            }
        }
    }

    //for (ItemTypeId item_type_id = 0;
    //        item_type_id < instance.number_of_item_types();
    //        ++item_type_id) {
    //    std::cout << "item_type_id: " << item_type_id << " size " << item_type_stacks[item_type_id].size() << std::endl;
    //    for (const std::vector<ItemTypeId>& stack: item_type_stacks[item_type_id]) {
    //        for (ItemTypeId item_type_id: stack)
    //            std::cout << " " << item_type_id;
    //        std::cout << std::endl;
    //    }
    //}

    return item_type_stacks;
}

bool may_dominate(
        const Instance& instance,
        const std::vector<StackSet>& item_type_stacks,
        ItemTypeId item_type_id_1,
        ItemTypeId item_type_id_2)
{
    //std::cout << "may_dominate " << item_type_id_1 << " " << item_type_id_2 << std::endl;
    const ItemType& item_type_1 = instance.item_type(item_type_id_1);
    const ItemType& item_type_2 = instance.item_type(item_type_id_2);
    for (const std::vector<ItemTypeId>& stack_2: item_type_stacks[item_type_id_2]) {

        ItemPos c = 1;
        for (ItemTypeId item_type_id_tmp: stack_2)
            if (item_type_id_tmp == item_type_id_1)
                ++c;

        for (; c <= item_type_1.copies; ++c) {
            auto stack_1 = stack_2;
            ItemPos cc = 0;
            for (ItemPos pos = 0; pos < (ItemPos)stack_2.size(); ++pos) {
                if (stack_2[pos] == item_type_id_2) {
                    stack_1[pos] = item_type_id_1;
                    cc++;
                    if (cc == c)
                        break;
                }
            }
            if (cc != c)
                break;
            //for (ItemTypeId item_type_id: stack_1)
            //    std::cout << " " << item_type_id;
            //std::cout << std::endl;
            if (item_type_stacks[item_type_id_1].find(stack_1)
                    == item_type_stacks[item_type_id_1].end()) {
                //std::cout << "false" << std::endl;
                return false;
            }
        }
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////// BranchingScheme ////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

BranchingScheme::BranchingScheme(
        const Instance& instance_orig,
        const Parameters& parameters):
    instance_(instance_orig),
    instance_flipper_(instance_orig),
    parameters_(parameters),
    predecessors_(instance_orig.number_of_item_types())
{
    item_copies_hash_keys_ = ItemCopiesHashKeys(instance_.number_of_item_types());
    copy_dependent_resource_consumptions_ = copy_dependent_resource_consumptions(instance_);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance_.bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            if (bin_type.resource(resource_id).penalize)
                penalized_resources_ = true;
        }
    }
    Direction o = parameters_.direction;
    const Instance& instance = this->instance(o);

    // Compute bin_type_ids_ and previous_bins_volume_.
    //
    // For the Knapsack objective, bins are considered by increasing space,
    // regardless of the order in which they appear in the instance.
    // Otherwise, bins are considered in the order in which they appear in
    // the instance.
    {
        std::vector<BinTypeId> bin_type_id_order(instance.number_of_bin_types());
        std::iota(bin_type_id_order.begin(), bin_type_id_order.end(), 0);
        if (instance.objective() == Objective::Knapsack) {
            std::stable_sort(
                    bin_type_id_order.begin(),
                    bin_type_id_order.end(),
                    [&instance](BinTypeId bin_type_id_1, BinTypeId bin_type_id_2)
                    {
                        return instance.bin_type(bin_type_id_1).space()
                            < instance.bin_type(bin_type_id_2).space();
                    });
        }
        Volume previous_bin_volume = 0;
        for (BinTypeId bin_type_id: bin_type_id_order) {
            const BinType& bin_type_tmp = instance.bin_type(bin_type_id);
            for (BinPos copy = 0; copy < bin_type_tmp.copies; ++copy) {
                bin_type_ids_.push_back(bin_type_id);
                previous_bins_volume_.push_back(previous_bin_volume);
                previous_bin_volume += bin_type_tmp.volume();
            }
        }
    }

    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        minimum_item_volume_ += item_type.copies
            * item_type.box.x
            * item_type.box.y
            * (std::max)((Length)0, item_type.box.z - item_type.nesting_height);
    }

    // Compute dominated items.
    std::vector<StackSet> item_type_stacks = generate_all_stacks(instance);
    if (!item_type_stacks.empty()) {
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            for (ItemTypeId item_type_id_2 = 0;
                    item_type_id_2 < instance.number_of_item_types();
                    ++item_type_id_2) {
                if (item_type_id_2 == item_type_id)
                    continue;
                const ItemType& item_type_2 = instance.item_type(item_type_id_2);

                // Check if item_type dominates item_type_2.
                if (item_type_2.group_id != item_type.group_id)
                    continue;
                if (item_type_2.stackability_id != item_type.stackability_id)
                    continue;
                if (!((item_type_2.box.x == item_type.box.x
                                && item_type_2.box.y == item_type.box.y)
                            || (item_type_2.box.x == item_type.box.y
                                && item_type_2.box.y == item_type.box.x))) {
                    continue;
                }
                if (!may_dominate(instance, item_type_stacks, item_type_id, item_type_id_2)) {
                    continue;
                }
                if (!may_dominate(instance, item_type_stacks, item_type_id_2, item_type_id)) {
                    continue;
                }
                // Only an item type consuming the resources in the same way
                // can be packed instead of another one.
                if (!same_resource_consumptions(instance, item_type_id, item_type_id_2))
                    continue;
                if (item_type.weight > item_type_2.weight)
                    continue;
                if (item_type.weight == item_type_2.weight
                        && item_type_id > item_type_id_2) {
                    continue;
                }
                //std::cout << item_type_id << " dominates " << item_type_id_2 << std::endl;

                predecessors_[item_type_id_2].push_back(item_type_id);
            }
        }
    }

    // Lift length.
    // Build Multiple-Choice Subset Sum instance.
    const BinType& bin_type = instance.bin_type(0);
    multiplechoicesubsetsumsolver::InstanceBuilder mcss_instance_builder;
    mcss_instance_builder.set_capacity(bin_type.box.x);
    ItemPos mcss_pos = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        for (ItemPos copies = 0; copies < item_type.copies; ++copies) {
            for (Rotation rotation: item_type.rotations) {
                Length xj = item_type.x(rotation);
                mcss_instance_builder.add_item(mcss_pos, xj);
            }
            mcss_pos++;
        }
    }
    multiplechoicesubsetsumsolver::Instance mcss_instance = mcss_instance_builder.build();
    //mcss_instance.print(std::cout, 2);
    multiplechoicesubsetsumsolver::Parameters mcss_parameters;
    mcss_parameters.verbosity_level = 0;
    auto mscc_output = multiplechoicesubsetsumsolver::dynamic_programming_bellman_array(
            mcss_instance,
            mcss_parameters);
    //auto mscc_output = multiple_choice_subset_sumsolver::dynamic_programming_bellman_word_ram(mcss_instance);
    Length xi = mscc_output.bound;

    // Compute is_item_type_selected_.
    std::vector<ItemTypeId> item_types(instance.number_of_item_types());
    std::iota(item_types.begin(), item_types.end(), 0);
    sort(
            item_types.begin(),
            item_types.end(),
            [&instance](
                ItemTypeId item_type_id_1,
                ItemTypeId item_type_id_2) -> bool
            {
                return instance.item_type(item_type_id_1).group_id
                    > instance.item_type(item_type_id_2).group_id;
            });

    std::vector<Weight> group_average_weights(instance.number_of_groups(), 0);
    std::vector<std::vector<Weight>> sorted_group_weights(instance.number_of_groups());
    std::vector<ItemPos> group_number_of_selected_items(instance.number_of_groups(), 0);
    Weight weight = 0.0;
    bool stop = false;
    for (GroupId group_id = instance.number_of_groups() - 1; group_id >= 0; --group_id) {
        for (ItemTypeId j: instance.group(group_id).item_types) {
            const ItemType& item_type = instance.item_type(j);
            group_average_weights[group_id] += item_type.copies * item_type.weight;
        }
        group_average_weights[group_id] /= instance.group(group_id).number_of_items;
        for (ItemPos pos = 0; pos < instance.group(group_id).number_of_items; ++pos) {
            if (weight + group_average_weights[group_id] > instance.bin_weight()) {
                stop = true;
                break;
            }
            if (parameters.maximum_number_of_selected_items != -1
                    && number_of_selected_items_ + 1
                    > parameters.maximum_number_of_selected_items) {
                stop = true;
                break;
            }
            weight += group_average_weights[group_id];
            group_number_of_selected_items[group_id]++;
            number_of_selected_items_++;
        }
        for (ItemTypeId item_type_id: instance.group(group_id).item_types) {
            const ItemType& item_type = instance.item_type(item_type_id);
            for (ItemPos c = 0; c < item_type.copies; ++c)
                sorted_group_weights[group_id].push_back(item_type.weight);
        }
        sort(
                sorted_group_weights[group_id].begin(),
                sorted_group_weights[group_id].end());
        while ((ItemPos)sorted_group_weights[group_id].size() > group_number_of_selected_items[group_id])
            sorted_group_weights[group_id].pop_back();

        //std::cout
        //    << "group " << group_id
        //    << " average_weight " << group_average_weights[group_id]
        //    << " number_of_selected_items " << group_number_of_selected_items[group_id]
        //    << " weight " << weight
        //    << std::endl;
        if (stop)
            break;
    }

    // Compute item_distribution_parameter_.
    double parameter_lower_bound = 0.9;
    double parameter_upper_bound = 10.0;
    for (;;) {
        item_distribution_parameter_ = (parameter_lower_bound + parameter_upper_bound) / 2;
        //std::cout << "item_distribution_parameter_ " << item_distribution_parameter_ << std::endl;
        bool ok = true;
        double weight = 0.0;
        double weight_weighted_sum = 0.0;
        ItemPos pos = 0;
        for (GroupId group_id = instance.number_of_groups() - 1; group_id >= 0; --group_id) {
            //std::cout << "group " << group_id
            //    << " size " << group_number_of_selected_items[group_id]
            //    << std::endl;
            //std::cout
            //    << " group " << group_id
            //    << " average_weight " << average_weights[group_id]
            //    << " weight " << weight
            //    << std::endl;
            for (ItemPos p = 0; p < group_number_of_selected_items[group_id]; ++p) {
                double x1 = xi * std::pow(
                        (double)1.0 - std::pow(1.0 - (double)pos / number_of_selected_items_, item_distribution_parameter_),
                        (double)1.0 / item_distribution_parameter_);
                double x2 = xi * std::pow(
                        (double)1.0 - std::pow(1.0 - (double)(pos + 1) / number_of_selected_items_, item_distribution_parameter_),
                        (double)1.0 / item_distribution_parameter_);
                //std::cout << "    pos " << pos
                //    << " x1 " << x1
                //    << " x2 " << x2
                //    << " xi " << xi
                //    << " xc " << ((double)x1 + (double)(x2 - x1) / 2)
                //    << std::endl;
                Weight w = group_average_weights[group_id];
                //Weight w = sorted_group_weights[group_id][pos];
                weight += w;
                weight_weighted_sum
                    += ((double)x1 + (double)(x2 - x1) / 2) * w;
                pos++;
            }
            //std::cout << "  weight " << weight
            //    << " weight_weighted_sum " << weight_weighted_sum
            //    << std::endl;
            if (!instance.check_weight_constraints(group_id))
                continue;
            std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                    weight_weighted_sum, weight);
            //std::cout << "  middle_axle_weight " << axle_weights.first
            //    << " / " << bin_type.middle_axle_maximum_weight
            //    << " rear_axle_weight " << axle_weights.second
            //    << " / " << bin_type.rear_axle_maximum_weight
            //    << std::endl;
            if (strictly_greater_weight(
                        axle_weights.first,
                        bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                        instance.weight_tolerance())) {
                //std::cout << "group " << group_id
                //    << " middle_axle_weight " << axle_weights.first
                //    << std::endl;
                ok = false;
                break;
            }
            //if (axle_weights.second > bin_type.rear_axle_maximum_weight) {
            //    std::cout << "group " << group_id
            //        << " rear_axle_weight " << axle_weights.second
            //        << std::endl;
            //    ok = false;
            //    break;
            //}
        }
        if (ok) {
            parameter_upper_bound = item_distribution_parameter_;
        } else {
            parameter_lower_bound = item_distribution_parameter_;
        }
        if (parameter_upper_bound - parameter_lower_bound < 1e-4)
            break;
    }
    item_distribution_parameter_ = parameter_upper_bound;
    if (item_distribution_parameter_ < 1)
        item_distribution_parameter_ = (item_distribution_parameter_ + 1) / 2;
    //item_distribution_parameter_ = 1.1;
    //item_distribution_parameter_ = 1.0;
    //item_distribution_parameter_ = 0.9;
    //std::cout << item_distribution_parameter_ << std::endl;
    weight = 0.0;
    double weight_weighted_sum = 0.0;
    ItemPos pos = 0;
    expected_lengths_ = std::vector<double>(instance.number_of_items() + 1, 0);
    expected_axle_weights_ = std::vector<std::pair<double, double>>(instance.number_of_items() + 1, {0, 0});
    for (GroupId group_id = instance.number_of_groups() - 1; group_id >= 0; --group_id) {
        //std::cout
        //    << "group " << group_id
        //    << " average_weight " << average_weight << std::endl;
        for (ItemPos p = 0; p < group_number_of_selected_items[group_id]; ++p) {
            double x1 = xi * std::pow(
                    (double)1.0 - std::pow(1.0 - (double)pos / number_of_selected_items_, item_distribution_parameter_),
                    (double)1.0 / item_distribution_parameter_);
            double x2 = xi * std::pow(
                    (double)1.0 - std::pow(1.0 - (double)(pos + 1) / number_of_selected_items_, item_distribution_parameter_),
                    (double)1.0 / item_distribution_parameter_);
            //std::cout << "pos " << pos
            //    << " x1 " << x1
            //    << " x2 " << x2
            //    << " xi " << xi
            //    << std::endl;
            Weight w = group_average_weights[group_id];
            //Weight w = sorted_group_weights[group_id][pos];
            weight += w;
            weight_weighted_sum += ((double)x1 + (double)(x2 - x1) / 2) * w;
            expected_axle_weights_[pos + 1] = bin_type.semi_trailer_truck_data.compute_axle_weights(
                        weight_weighted_sum, weight);
            expected_lengths_[pos + 1] = x2;
            //std::cout << "pos " << pos
            //    << " expected_axle_weight " << expected_axle_weights_[pos].first
            //    << " expected_length " << expected_lengths_[pos]
            //    << std::endl;
            pos++;
        }
    }
    for (; pos < instance.number_of_items(); ++pos) {
        expected_lengths_[pos] = xi;
        expected_axle_weights_[pos] = {
            bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
            bin_type.semi_trailer_truck_data.rear_axle_maximum_weight};
    }
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////// children ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

BranchingScheme::Node BranchingScheme::child_tmp(
        const std::shared_ptr<Node>& pparent,
        const Insertion& insertion) const
{
    const Node& parent = *pparent;
    Node node;

    node.parent = pparent;

    node.item_type_id = insertion.item_type_id;
    node.rotation = insertion.rotation;
    node.x = insertion.x;
    node.y = insertion.y;
    node.new_stack = (insertion.uncovered_item_pos == -1);

    // Update number_of_bins and last_bin_direction.
    if (insertion.new_bin > 0) {  // New bin.
        // 'new_bin_pos' defaults to '-1' for insertions that don't set it
        // explicitly (e.g. hand-constructed in tests); fall back to the
        // next sequential position in that case.
        node.number_of_bins = (insertion.new_bin_pos >= 0)?
            insertion.new_bin_pos + 1:
            parent.number_of_bins + 1;
        node.last_bin_direction = (insertion.new_bin == 1)?
            Direction::X:
            Direction::Y;
    } else {  // Same bin.
        node.number_of_bins = parent.number_of_bins;
        node.last_bin_direction = parent.last_bin_direction;
    }
    const Instance& instance = this->instance(node.last_bin_direction);

    BinPos i = node.number_of_bins - 1;
    Direction o = node.last_bin_direction;
    BinTypeId bin_type_id = bin_type_ids_[i];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    const ItemType& item_type = instance.item_type(insertion.item_type_id);

    Length xj = item_type.x(insertion.rotation);
    Length yj = item_type.y(insertion.rotation);
    Length zj = item_type.z(insertion.rotation);
    if (!node.new_stack)
        zj -= item_type.nesting_height;
    Length xs = insertion.x;
    Length xe = insertion.x + xj;
    Length ys = insertion.y;
    Length ye = insertion.y + yj;
    Length yi = bin_type.box.y;
    Length zi = bin_type.box.z;
    Volume item_volume = xj * yj * zj;
    if (insertion.z + zj > zi) {
        throw std::runtime_error(
                FUNC_SIGNATURE + "; "
                "insertion.z: " + std::to_string(insertion.z)
                + "; zj: " + std::to_string(zj)
                + "; zi: " + std::to_string(zi)
                + ".");
    }

    // Update uncovered_items.
    if (!node.new_stack) {
        node.uncovered_items = parent.uncovered_items;
        node.uncovered_items[insertion.uncovered_item_pos].item_type_ids.push_back(insertion.item_type_id);
        node.uncovered_items[insertion.uncovered_item_pos].ze += zj;
        node.uncovered_items[insertion.uncovered_item_pos].weight += item_type.weight;
        node.uncovered_items[insertion.uncovered_item_pos].maximum_number_of_items = std::min(
                parent.uncovered_items[insertion.uncovered_item_pos].maximum_number_of_items,
                item_type.maximum_stackability);
        node.uncovered_items[insertion.uncovered_item_pos].remaining_weight = std::min(
                parent.uncovered_items[insertion.uncovered_item_pos].remaining_weight - item_type.weight,
                item_type.maximum_weight_above);
    } else if (insertion.new_bin > 0) {  // New bin.
        if (ys > 0) {
            UncoveredItem uncovered_item;
            uncovered_item.xs = 0;
            uncovered_item.xe = 0;
            uncovered_item.ys = 0;
            uncovered_item.ye = ys;
            node.uncovered_items.push_back(uncovered_item);
        }
        {
            UncoveredItem uncovered_item;
            uncovered_item.item_type_ids.push_back(insertion.item_type_id);
            uncovered_item.weight = item_type.weight;
            uncovered_item.maximum_number_of_items = item_type.maximum_stackability;
            uncovered_item.remaining_weight = item_type.maximum_weight_above;
            uncovered_item.ze = zj;
            uncovered_item.xs = xs;
            uncovered_item.xe = xe;
            uncovered_item.ys = ys;
            uncovered_item.ye = ye;
            node.uncovered_items.push_back(uncovered_item);
        }
        if (ye < yi) {
            UncoveredItem uncovered_item;
            uncovered_item.xs = 0;
            uncovered_item.xe = 0;
            uncovered_item.ys = ye;
            uncovered_item.ye = yi;
            node.uncovered_items.push_back(uncovered_item);
        }
    } else {  // Same bin.
        for (const UncoveredItem& uncovered_item: parent.uncovered_items) {
            if (uncovered_item.ye <= ys) {
                UncoveredItem new_uncovered_item = uncovered_item;
                node.uncovered_items.push_back(new_uncovered_item);
            } else if (uncovered_item.ys <= ys) {
                if (uncovered_item.ys < ys) {
                    UncoveredItem new_uncovered_item = uncovered_item;
                    new_uncovered_item.ye = ys;
                    node.uncovered_items.push_back(new_uncovered_item);
                }

                UncoveredItem new_uncovered_item_2;
                new_uncovered_item_2.item_type_ids.push_back(insertion.item_type_id);
                new_uncovered_item_2.weight = item_type.weight;
                new_uncovered_item_2.maximum_number_of_items = item_type.maximum_stackability;
                new_uncovered_item_2.remaining_weight = item_type.maximum_weight_above;
                new_uncovered_item_2.ze = zj;
                new_uncovered_item_2.xs = xs;
                new_uncovered_item_2.xe = xe;
                new_uncovered_item_2.ys = ys;
                new_uncovered_item_2.ye = ye;
                node.uncovered_items.push_back(new_uncovered_item_2);

                if (uncovered_item.ye > ye) {
                    UncoveredItem new_uncovered_item = uncovered_item;
                    new_uncovered_item.ys = ye;
                    node.uncovered_items.push_back(new_uncovered_item);
                }
            } else if (uncovered_item.ys >= ye) {
                UncoveredItem new_uncovered_item = uncovered_item;
                node.uncovered_items.push_back(new_uncovered_item);
            } else {
                if (uncovered_item.ye > ye) {
                    UncoveredItem new_uncovered_item = uncovered_item;
                    new_uncovered_item.ys = ye;
                    node.uncovered_items.push_back(new_uncovered_item);
                }
            }
        }
    }

    // Compute item_number_of_copies, number_of_items, items_area,
    // squared_item_volume and profit.
    node.item_number_of_copies = parent.item_number_of_copies;
    node.item_number_of_copies[insertion.item_type_id]++;
    node.item_number_of_copies_hash = parent.item_number_of_copies_hash
        + item_copies_hash_keys_.increment(insertion.item_type_id);
    node.number_of_items = parent.number_of_items + 1;
    node.number_of_stacked_items = (node.new_stack)?
        parent.number_of_stacked_items + 1: parent.number_of_stacked_items;
    node.item_volume = parent.item_volume + item_volume;
    node.item_weight = parent.item_weight + item_type.weight;
    node.squared_item_volume = parent.squared_item_volume + item_volume * item_volume;
    node.profit = parent.profit + item_type.profit;

    // Update last_bin_item_number_of_copies and last_bin_resource_consumption.
    // 'node.profit' is further adjusted by any 'penalize' resource whose
    // consumption crosses its capacity for the first time as a result of
    // this insertion (see 'Resource::penalize'), mirroring
    // 'Solution::update_indicators'. Skipped entirely when the bin type has
    // no resources.
    if (bin_type.number_of_resources() > 0) {
        if (insertion.new_bin > 0) {  // New bin.
            node.last_bin_item_number_of_copies.assign(instance.number_of_item_types(), 0);
            node.last_bin_resource_consumption.assign(bin_type.number_of_resources(), 0.0);
        } else {  // Same bin.
            node.last_bin_item_number_of_copies = parent.last_bin_item_number_of_copies;
            node.last_bin_resource_consumption = parent.last_bin_resource_consumption;
        }
        ItemPos item_copy = node.last_bin_item_number_of_copies[insertion.item_type_id];
        for (const ItemResourceConsumption& item_resource_consumption: item_type.resources[bin_type_id]) {
            ResourceId resource_id = item_resource_consumption.resource_id;
            const Resource& resource = bin_type.resource(resource_id);
            const std::vector<double>& schedule
                = resource.item_consumptions[item_resource_consumption.consumption_pos].second;
            double previous_consumption = node.last_bin_resource_consumption[resource_id];
            node.last_bin_resource_consumption[resource_id]
                += schedule_consumption(schedule, item_copy);
            if (resource.penalize
                    && strictly_greater_resource(node.last_bin_resource_consumption[resource_id], resource.capacity, resource.tolerance)
                    && !strictly_greater_resource(previous_consumption, resource.capacity, resource.tolerance)) {
                node.profit -= resource.penalty;
            }
        }
        node.last_bin_item_number_of_copies[insertion.item_type_id]++;
    }

    node.guide_item_volume = parent.guide_item_volume
        + item_volume * (item_type.group_id + 1);
    node.guide_profit = parent.guide_profit + (item_type.group_id + 1);
    node.groups = parent.groups;

    if (insertion.new_bin != 0) {
        for (GroupId group_id = 0;
                group_id < instance.number_of_groups();
                ++group_id) {
            node.groups[group_id].last_bin_weight = 0;
            node.groups[group_id].last_bin_weight_weighted_sum = 0;
        }
    }
    for (GroupId group_id = 0; group_id <= item_type.group_id; ++group_id) {
        node.groups[group_id].last_bin_weight += item_type.weight;
        node.groups[group_id].last_bin_weight_weighted_sum
            += ((double)xs + (double)(xe - xs) / 2) * item_type.weight;
    }

    for (GroupId group_id = 0;
            group_id < instance.number_of_groups();
            ++group_id) {
        if (!instance.check_weight_constraints(group_id))
            continue;
        if (node.groups[group_id].last_bin_weight == 0)
            continue;
        std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                node.groups[group_id].last_bin_weight_weighted_sum, node.groups[group_id].last_bin_weight);
        if (strictly_greater_weight(
                    axle_weights.first,
                    bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                    instance.weight_tolerance()))
            node.middle_axle_overweight += axle_weights.first - bin_type.semi_trailer_truck_data.middle_axle_maximum_weight;
        if (strictly_greater_weight(
                    axle_weights.second,
                    bin_type.semi_trailer_truck_data.rear_axle_maximum_weight,
                    instance.weight_tolerance()))
            node.rear_axle_overweight += axle_weights.second - bin_type.semi_trailer_truck_data.rear_axle_maximum_weight;
        //if (parent.parent == nullptr)
        //    std::cout << "j " << node.j
        //        << " group_id " << group_id
        //        << " weight " << node.last_bin_weight[group_id]
        //        << " violation " << node.middle_axle_weight_violation << std::endl;
    }
    std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
            node.groups.front().last_bin_weight_weighted_sum, node.groups.front().last_bin_weight);
    node.last_bin_middle_axle_weight = axle_weights.first;
    node.last_bin_rear_axle_weight = axle_weights.second;

    // Compute current_volume, guide_volume and width using uncovered_items.
    node.xs_max = (insertion.new_bin == 0)?
        std::max(parent.xs_max, insertion.x):
        insertion.x;
    node.current_volume = previous_bins_volume_[i];
    node.guide_volume = previous_bins_volume_[i] + node.xs_max * yi * zi;
    for (const UncoveredItem& uncovered_item: node.uncovered_items) {
        node.current_volume += uncovered_item.xs
            * (uncovered_item.ye - uncovered_item.ys)
            * zi;
        node.current_volume += (uncovered_item.xe - uncovered_item.xs)
            * (uncovered_item.ye - uncovered_item.ys)
            * uncovered_item.ze;
        if (node.xe_max < uncovered_item.xe)
            node.xe_max = uncovered_item.xe;
        if (uncovered_item.xe > node.xs_max)
            node.guide_volume += (uncovered_item.xe - node.xs_max)
                * (uncovered_item.ye - uncovered_item.ys)
                * uncovered_item.ze;
    }
    node.waste = node.current_volume - node.item_volume;

    // Update the extent of the items of the last bin, and the leftover.
    if (insertion.new_bin > 0) {
        node.last_bin_xe_max = xe;
        node.last_bin_ye_max = ye;
    } else {
        node.last_bin_xe_max = std::max(parent.last_bin_xe_max, xe);
        node.last_bin_ye_max = std::max(parent.last_bin_ye_max, ye);
    }
    if (this->instance().objective() == Objective::BinPackingWithLeftovers) {
        // In the frame of the original instance.
        Length x_max = node.last_bin_xe_max;
        Length y_max = node.last_bin_ye_max;
        Length x_end = xe;
        Length y_end = ye;
        if (o == Direction::Y) {
            std::swap(x_max, y_max);
            std::swap(x_end, y_end);
        }
        const BinType& bin_type_orig = this->instance().bin_type(bin_type_id);
        LeftoverMode leftover_mode = this->instance().parameters().leftover_mode;
        node.leftover_value = leftover_value(
                this->instance().parameters().leftover_value_type,
                leftover_mode,
                bin_type_orig.box,
                x_max,
                y_max);

        // Update the staircase of the last bin.
        if (insertion.new_bin > 0) {  // New bin.
            if (parent.number_of_bins > 0) {
                node.previous_bins_leftover_value
                    = parent.previous_bins_leftover_value
                    + parent.leftover_value;
                node.previous_bins_staircase_leftover_value
                    = parent.previous_bins_staircase_leftover_value
                    + parent.last_bin_staircase_leftover_value;
            }
        } else {  // Same bin.
            node.last_bin_staircase = parent.last_bin_staircase;
            node.previous_bins_leftover_value = parent.previous_bins_leftover_value;
            node.previous_bins_staircase_leftover_value = parent.previous_bins_staircase_leftover_value;
        }
        Box stack_used_box = leftover_mode_used_box(
                leftover_mode,
                bin_type_orig.box,
                x_end,
                y_end);
        node.last_bin_staircase.add(stack_used_box.x, stack_used_box.y);
        node.last_bin_staircase_leftover_value
            = bin_type_orig.volume()
            - node.last_bin_staircase.area() * bin_type_orig.box.z;
        if (leftover_mode == LeftoverMode::Staircase) {
            node.leftover_value = staircase_leftover_value(
                    this->instance().parameters().leftover_value_type,
                    bin_type_orig.box,
                    node.last_bin_staircase.extents());
        }
    }

    if (instance.unloading_constraint() == rectangle::UnloadingConstraint::IncreasingX) {
        if (node.groups[item_type.group_id].x_min > insertion.x)
            node.groups[item_type.group_id].x_min = insertion.x;
        if (node.groups[item_type.group_id].x_max < insertion.x)
            node.groups[item_type.group_id].x_max = insertion.x;
    }
    node.groups[item_type.group_id].number_of_items++;

    node.id = node_id_++;

    //std::cout << "node.number_of_items " << node.number_of_items << std::endl;
    //std::cout << "node.xs_max " << node.xs_max
    //    << " expected_length " << expected_lengths_[node.number_of_items] << std::endl;
    //std::cout << "node.last_bin_middle_axle_weight " << node.last_bin_middle_axle_weight
    //    << " expected_axle_weight " << expected_axle_weights_[node.number_of_items].first << std::endl;

    return node;
}

std::vector<std::shared_ptr<BranchingScheme::Node>> BranchingScheme::children(
        const std::shared_ptr<Node>& parent) const
{
    insertions(parent);
    std::vector<std::shared_ptr<Node>> cs(insertions_.size());
    for (Counter i = 0; i < (Counter)insertions_.size(); ++i)
        cs[i] = std::make_shared<Node>(child_tmp(parent, insertions_[i]));
    return cs;
}

const std::vector<BranchingScheme::Insertion>& BranchingScheme::insertions(
        const std::shared_ptr<Node>& parent) const
{
    //std::cout << "insertions " << *parent;

    insertions_.clear();

    std::vector<bool> ok(instance().number_of_item_types(), true);
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance().number_of_item_types();
            ++item_type_id) {
        for (ItemTypeId item_type_id_pred: predecessors_[item_type_id])
            if (parent->item_number_of_copies[item_type_id_pred]
                    != instance().item_type(item_type_id_pred).copies)
                ok[item_type_id] = false;
    }

    // Insert in the current bin.
    if (parent->number_of_bins > 0) {
        const Instance& instance = this->instance(parent->last_bin_direction);
        BinTypeId bin_type_id = bin_type_ids_[parent->number_of_bins - 1];
        const BinType& bin_type = instance.bin_type(bin_type_id);

        // Insert above a previous item.
        for (ItemPos uncovered_item_pos = 0;
                uncovered_item_pos < (ItemPos)parent->uncovered_items.size();
                ++uncovered_item_pos) {
            if (parent->uncovered_items[uncovered_item_pos].item_type_ids.empty())
                continue;
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {

                if (!ok[item_type_id])
                    continue;

                const ItemType& item_type = instance.item_type(item_type_id);
                if (parent->item_number_of_copies[item_type_id] == item_type.copies)
                    continue;
                for (Rotation rotation: item_type.rotations)
                    insertion_item_above(
                            parent,
                            item_type_id,
                            rotation,
                            uncovered_item_pos);
            }
        }

        // Items.
        for (ItemPos uncovered_item_pos = 0;
                uncovered_item_pos < (ItemPos)parent->uncovered_items.size();
                ++uncovered_item_pos) {
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {

                if (!ok[item_type_id])
                    continue;

                const ItemType& item_type = instance.item_type(item_type_id);
                if (parent->item_number_of_copies[item_type_id] == item_type.copies)
                    continue;
                for (Rotation rotation: item_type.rotations) {
                    insertion_item(
                            parent,
                            item_type_id,
                            rotation,
                            0,  // new_bin
                            -1,  // new_bin_pos
                            uncovered_item_pos,
                            -1);  // defect_id
                    insertion_item_left(
                            parent,
                            item_type_id,
                            rotation,
                            uncovered_item_pos);
                }
            }
        }

        // Defects.
        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const rectangle::Defect& defect = bin_type.defects[defect_id];
            // Check if left of defect is after the uncovered items.
            Length xs = defect.x_start();
            Length ys = defect.y_start();
            Length ye = defect.y_end();
            bool ok2 = true;
            for (const UncoveredItem& uncovered_item: parent->uncovered_items) {
                if (uncovered_item.ye < ys)
                    continue;
                if (uncovered_item.ys > ye)
                    continue;
                if (uncovered_item.xe > xs) {
                    ok2 = false;
                    break;
                }
            }
            if (!ok2)
                continue;

            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {

                if (!ok[item_type_id])
                    continue;

                const ItemType& item_type = instance.item_type(item_type_id);
                if (parent->item_number_of_copies[item_type_id] == item_type.copies)
                    continue;
                for (Rotation rotation: item_type.rotations)
                    insertion_item(
                            parent,
                            item_type_id,
                            rotation,
                            0,  // new_bin
                            -1,  // new_bin_pos
                            -1,  // uncovered_item_pos
                            defect_id);
            }
        }
    }

    // Insert in a new bin.
    // Bins that can't fit any item are skipped: if a bin position doesn't
    // yield any insertion, the next bin position is tried instead.
    for (BinPos new_bin_pos = parent->number_of_bins;
            insertions_.empty() && new_bin_pos < instance().number_of_bins();
            ++new_bin_pos) {
        //std::cout << "new bin" << std::endl;

        int new_bin = 0;
        if (parameters_.direction == Direction::X) {
            new_bin = 1;
        } else if (parameters_.direction == Direction::Y) {
            new_bin = 2;
        } else {
            BinTypeId bin_type_id = bin_type_ids_[new_bin_pos];
            const BinType& bin_type = instance().bin_type(bin_type_id);
            if (bin_type.box.x >= bin_type.box.y) {
                new_bin = 1;
            } else {
                new_bin = 2;
            }
        }
        const Instance& instance = this->instance(new_bin);
        BinTypeId bin_type_id = bin_type_ids_[new_bin_pos];
        const BinType& bin_type = instance.bin_type(bin_type_id);

        // Items.
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            //std::cout << "item_type_id " << item_type_id << std::endl;

            if (!ok[item_type_id])
                continue;

            const ItemType& item_type = instance.item_type(item_type_id);
            if (parent->item_number_of_copies[item_type_id] == item_type.copies)
                continue;
            for (Rotation rotation: item_type.rotations)
                insertion_item(
                        parent,
                        item_type_id,
                        rotation,
                        new_bin,
                        new_bin_pos,
                        0,  // uncovered_item_pos
                        -1);  // defect_id
        }

        // Defects.
        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const rectangle::Defect& defect = bin_type.defects[defect_id];

            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {

                if (!ok[item_type_id])
                    continue;

                const ItemType& item_type = instance.item_type(item_type_id);
                if (parent->item_number_of_copies[item_type_id] == item_type.copies)
                    continue;
                for (Rotation rotation: item_type.rotations)
                    insertion_item(
                            parent,
                            item_type_id,
                            rotation,
                            new_bin,
                            new_bin_pos,
                            -1,  // uncovered_item_pos
                            defect_id);
            }
        }
    }

    return insertions_;
}

bool BranchingScheme::resources_feasible(
        const std::shared_ptr<Node>& parent,
        const Instance& instance,
        BinTypeId bin_type_id,
        ItemTypeId item_type_id,
        bool new_bin) const
{
    const BinType& bin_type = instance.bin_type(bin_type_id);
    if (bin_type.number_of_resources() == 0)
        return true;
    const ItemType& item_type = instance.item_type(item_type_id);
    ItemPos item_copy = (new_bin)?
        0:
        parent->last_bin_item_number_of_copies[item_type_id];
    for (const ItemResourceConsumption& item_resource_consumption: item_type.resources[bin_type_id]) {
        ResourceId resource_id = item_resource_consumption.resource_id;
        const Resource& resource = bin_type.resource(resource_id);
        if (resource.penalize)
            continue;
        const std::vector<double>& schedule
            = resource.item_consumptions[item_resource_consumption.consumption_pos].second;
        double consumption = schedule_consumption(schedule, item_copy);
        if (!new_bin)
            consumption += parent->last_bin_resource_consumption[resource_id];
        if (strictly_greater_resource(consumption, resource.capacity, resource.tolerance))
            return false;
    }
    return true;
}

void BranchingScheme::insertion_item_above(
        const std::shared_ptr<Node>& parent,
        ItemTypeId item_type_id,
        Rotation rotation,
        ItemPos uncovered_item_pos) const
{
    Direction o = parent->last_bin_direction;
    const Instance& instance = this->instance(o);
    const ItemType& item_type = instance.item_type(item_type_id);
    BinTypeId bin_type_id = bin_type_ids_[parent->number_of_bins - 1];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length xj = item_type.x(rotation);
    Length yj = item_type.y(rotation);
    Length zj = item_type.z(rotation) - item_type.nesting_height;
    Length zi = bin_type.box.z;
    const UncoveredItem& uncovered_item = parent->uncovered_items[uncovered_item_pos];

    const ItemType& item_type_below = instance.item_type(uncovered_item.item_type_ids.back());

    // Check if the item type can be packed above the previous item.
    if (xj != uncovered_item.xe - uncovered_item.xs
            || yj != uncovered_item.ye - uncovered_item.ys) {
        return;
    }
    if (item_type.stackability_id != item_type_below.stackability_id) {
        return;
    }
    // Check bin z.
    if (uncovered_item.ze + zj > zi) {
        return;
    }
    // Check maximum weight.
    double last_bin_weight = parent->groups.front().last_bin_weight + item_type.weight;
    if (strictly_greater_weight(
                last_bin_weight,
                bin_type.maximum_weight,
                instance.weight_tolerance())) {
        return;
    }
    // Check the hard resources.
    if (!resources_feasible(parent, instance, bin_type_id, item_type_id, false))
        return;
    // Check maximum stack density.
    double stack_density = (double)(uncovered_item.weight + item_type.weight) / xj / yj;
    if (stack_density > bin_type.maximum_stack_density * PSTOL) {
        return;
    }
    // Check maximum stackability.
    ItemPos last_stack_maximum_number_of_items = std::min(
            uncovered_item.maximum_number_of_items,
            item_type.maximum_stackability);
    if ((ItemPos)uncovered_item.item_type_ids.size() + 1 > last_stack_maximum_number_of_items) {
        return;
    }
    // Check maximum weight above.
    if (item_type.weight > uncovered_item.remaining_weight) {
        return;
    }
    // Check unloading constraints.
    if (item_type.group_id != item_type_below.group_id) {
        return;
    }
    // Check weight constraints.
    Length xs = parent->x;
    Length xe = xs + xj;
    for (GroupId group_id = 0; group_id <= item_type.group_id; ++group_id) {
        if (!instance.check_weight_constraints(group_id))
            continue;
        if (parent->groups[group_id].number_of_items + 1 == instance.group(group_id).number_of_items) {
            double last_bin_weight
                = parent->groups[group_id].last_bin_weight
                + item_type.weight;
            double last_bin_weight_weighted_sum
                = parent->groups[group_id].last_bin_weight_weighted_sum
                + ((double)xs + (double)(xe - xs) / 2) * item_type.weight;
            std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                    last_bin_weight_weighted_sum, last_bin_weight);
            if (strictly_greater_weight(
                        axle_weights.first,
                        bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                        instance.weight_tolerance())) {
                return;
            }
            if (strictly_greater_weight(
                        axle_weights.second,
                        bin_type.semi_trailer_truck_data.rear_axle_maximum_weight,
                        instance.weight_tolerance())) {
                return;
            }
        }
    }

    Insertion insertion;
    insertion.item_type_id = item_type_id;
    insertion.rotation = rotation;
    insertion.x = uncovered_item.xs;
    insertion.y = uncovered_item.ys;
    insertion.z = uncovered_item.ze;
    insertion.uncovered_item_pos = uncovered_item_pos;
    insertion.new_bin = 0;
    insertions_.push_back(insertion);
}

void BranchingScheme::insertion_item(
        const std::shared_ptr<Node>& parent,
        ItemTypeId item_type_id,
        Rotation rotation,
        int8_t new_bin,
        BinPos new_bin_pos,
        ItemPos uncovered_item_pos,
        DefectId defect_id) const
{
    Direction o = (new_bin == 0)?
        parent->last_bin_direction:
        ((new_bin == 1)? Direction::X: Direction::Y);
    const Instance& instance = this->instance(o);
    const ItemType& item_type = instance.item_type(item_type_id);
    BinTypeId bin_type_id = (new_bin == 0)?
        bin_type_ids_[parent->number_of_bins - 1]:
        bin_type_ids_[new_bin_pos];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length xj = item_type.x(rotation);
    Length yj = item_type.y(rotation);
    Length zj = item_type.z(rotation);
    Length xi = bin_type.box.x;
    Length yi = bin_type.box.y;
    Length zi = bin_type.box.z;
    Length ys;
    if (uncovered_item_pos > 0) {
        ys = parent->uncovered_items[uncovered_item_pos].ys;
    } else if (defect_id != -1) {
        ys = bin_type.defects[defect_id].y_end();
    } else {  // new bin.
        ys = 0;
    }
    Length ye = ys + yj;
    // Check bin y.
    if (ye > yi) {
        //std::cout << "y" << std::endl;
        return;
    }
    // Check maximum weight.
    double last_bin_weight = (new_bin == 0)?  // tmt
        parent->groups.front().last_bin_weight + item_type.weight:
        item_type.weight;
    if (strictly_greater_weight(
                last_bin_weight,
                bin_type.maximum_weight,
                instance.weight_tolerance())) {
        //std::cout << "maximum_weight" << std::endl;
        return;
    }
    // Check the hard resources.
    if (!resources_feasible(parent, instance, bin_type_id, item_type_id, (new_bin != 0)))
        return;
    // Check maximum stack density.
    double stack_density = (double)(item_type.weight) / xj / yj;
    if (stack_density > bin_type.maximum_stack_density * PSTOL) {
        //std::cout << "maximum_stack_density" << std::endl;
        return;
    }
    // Compute xl.
    Length xs = 0;
    if (new_bin == 0) {
        for (const UncoveredItem& uncovered_item: parent->uncovered_items) {
            if (uncovered_item.ye <= ys || uncovered_item.ys >= ye)
                continue;
            if (xs < uncovered_item.xe)
                xs = uncovered_item.xe;
        }
    }

    // Check unloading constraints.
    switch (instance.unloading_constraint()) {
    case rectangle::UnloadingConstraint::None: {
        break;
    } case rectangle::UnloadingConstraint::OnlyXMovements: {
        // Check if an item from the uncovered item with higher group is not
        // blocked by the new item.
        for (const UncoveredItem& uncovered_item: parent->uncovered_items) {
            if (uncovered_item.ye <= ys || uncovered_item.ys >= ye)
                continue;
            const ItemType& item_type_pred = instance.item_type(uncovered_item.item_type_ids.back());
            if (item_type.group_id > item_type_pred.group_id)
                return;
        }
        break;
    } case rectangle::UnloadingConstraint::IncreasingX: {
        for (GroupId group = item_type.group_id + 1;
                group < instance.number_of_groups();
                ++group) {
            if (xs < parent->groups[group].x_max)
                return;
        }
        for (GroupId group = 0; group < item_type.group_id; ++group)
            if (xs > parent->groups[group].x_min)
                return;
        break;
    } default: {
        throw std::logic_error(FUNC_SIGNATURE);
    }
    }

    // Defects
    // While the item intersects a defect, move it to the right.
    for (;;) {
        bool stop = true;
        for (const rectangle::Defect& defect: bin_type.defects) {
            if (defect.x_start() >= xs + xj)
                continue;
            if (xs >= defect.x_end())
                continue;
            if (defect.y_start() >= ye)
                continue;
            if (ys >= defect.y_end())
                continue;
            xs = defect.x_end();
            stop = false;
        }
        if (stop)
            break;
    }

    Length xe = xs + xj;
    // Check bin x.
    if (xe > xi)
        return;

    // Check bin z.
    if (zj > zi)
        return;

    if (uncovered_item_pos > 0) {
        if (xe <= parent->uncovered_items[uncovered_item_pos - 1].xs)
            return;
    } else if (defect_id != -1) {
        if (xe <= bin_type.defects[defect_id].x_start())
            return;
        if (xs >= bin_type.defects[defect_id].x_end())
            return;
    }

    // Check weight constraints.
    for (GroupId group_id = 0; group_id <= item_type.group_id; ++group_id) {
        if (!instance.check_weight_constraints(group_id))
            continue;
        if (parent->groups[group_id].number_of_items + 1
                == instance.group(group_id).number_of_items) {
            double last_bin_weight = (new_bin == 0)?  // tmt
                parent->groups[group_id].last_bin_weight + item_type.weight:
                item_type.weight;
            double last_bin_weight_weighted_sum = (new_bin == 0)?
                parent->groups[group_id].last_bin_weight_weighted_sum
                + ((double)xs + (double)(xe - xs) / 2) * item_type.weight:
                ((double)xs + (double)(xe - xs) / 2) * item_type.weight;
            std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                    last_bin_weight_weighted_sum, last_bin_weight);
            if (strictly_greater_weight(
                        axle_weights.second,
                        bin_type.semi_trailer_truck_data.rear_axle_maximum_weight,
                        instance.weight_tolerance()))
                return;
            if (strictly_greater_weight(
                        axle_weights.first,
                        bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                        instance.weight_tolerance()))
                return;
        }
    }

    Insertion insertion;
    insertion.item_type_id = item_type_id;
    insertion.rotation = rotation;
    insertion.x = xs;
    insertion.y = ys;
    insertion.z = 0;
    insertion.uncovered_item_pos = -1;
    insertion.new_bin = new_bin;
    insertion.new_bin_pos = new_bin_pos;
    insertions_.push_back(insertion);
}

void BranchingScheme::insertion_item_left(
        const std::shared_ptr<Node>& parent,
        ItemTypeId item_type_id,
        Rotation rotation,
        ItemPos uncovered_item_pos) const
{
    //std::cout << "insertion_item_left " << uncovered_item_pos << std::endl;
    Direction o = parent->last_bin_direction;
    const Instance& instance = this->instance(o);
    const ItemType& item_type = instance.item_type(item_type_id);
    BinTypeId bin_type_id = bin_type_ids_[parent->number_of_bins - 1];
    const BinType& bin_type = instance.bin_type(bin_type_id);
    Length xj = item_type.x(rotation);
    Length yj = item_type.y(rotation);
    Length zj = item_type.z(rotation);
    Length xi = bin_type.box.x;
    Length yi = bin_type.box.y;
    Length zi = bin_type.box.z;
    Length ys = parent->uncovered_items[uncovered_item_pos].ye;
    Length xs = parent->uncovered_items[uncovered_item_pos].xe;
    Length xe = xs + xj;
    Length ye = ys + yj;

    // Check bin y.
    if (ye > yi) {
        //std::cout << "y" << std::endl;
        return;
    }
    // Check bin x.
    if (xe > xi) {
        //std::cout << "length" << std::endl;
        return;
    }
    // Check bin z.
    if (zj > zi) {
        //std::cout << "height" << std::endl;
        return;
    }
    // Check maximum weight.
    double last_bin_weight = parent->groups.front().last_bin_weight + item_type.weight;
    if (strictly_greater_weight(
                last_bin_weight,
                bin_type.maximum_weight,
                instance.weight_tolerance())) {
        //std::cout << "maximum_weight" << std::endl;
        return;
    }

    // Check the hard resources.
    if (!resources_feasible(parent, instance, bin_type_id, item_type_id, false))
        return;
    // Check maximum stack density.
    double stack_density = (double)(item_type.weight) / xj / yj;
    if (stack_density > bin_type.maximum_stack_density * PSTOL) {
        //std::cout << "maximum_stack_density" << std::endl;
        return;
    }

    // Check intersection with other packed items.
    for (const UncoveredItem& uncovered_item: parent->uncovered_items) {
        if (uncovered_item.ye <= ys || uncovered_item.ys >= ye)
            continue;
        if (xs < uncovered_item.xe)
            return;
    }

    // Check unloading constraints.
    switch (instance.unloading_constraint()) {
    case rectangle::UnloadingConstraint::None: {
        break;
    } case rectangle::UnloadingConstraint::OnlyXMovements: {
        // Check if an item from the uncovered item with higher group is not
        // blocked by the new item.
        for (const UncoveredItem& uncovered_item: parent->uncovered_items) {
            if (uncovered_item.ye <= ys || uncovered_item.ys >= ye)
                continue;
            const ItemType& item_type_pred = instance.item_type(uncovered_item.item_type_ids.back());
            if (item_type.group_id > item_type_pred.group_id)
                return;
        }
        break;
    } case rectangle::UnloadingConstraint::IncreasingX: {
        for (GroupId group = item_type.group_id + 1;
                group < instance.number_of_groups();
                ++group) {
            if (xs < parent->groups[group].x_max)
                return;
        }
        for (GroupId group = 0; group < item_type.group_id; ++group)
            if (xs > parent->groups[group].x_min)
                return;
        break;
    } default: {
        throw std::logic_error(FUNC_SIGNATURE);
    }
    }

    // Check intersection with defects.
    for (const rectangle::Defect& defect: bin_type.defects) {
        if (defect.x_start() >= xs + xj)
            continue;
        if (xs >= defect.x_end())
            continue;
        if (defect.y_start() >= ye)
            continue;
        if (ys >= defect.y_end())
            continue;
        //std::cout << "defect " << defect << std::endl;
        return;
    }

    if (uncovered_item_pos > 0) {
        if (xe <= parent->uncovered_items[uncovered_item_pos - 1].xs) {
            //std::cout << "toto" << std::endl;
            return;
        }
    }

    // Check weight constraints.
    for (GroupId group_id = 0; group_id <= item_type.group_id; ++group_id) {
        if (!instance.check_weight_constraints(group_id))
            continue;
        if (parent->groups[group_id].number_of_items + 1
                == instance.group(group_id).number_of_items) {
            double last_bin_weight = parent->groups[group_id].last_bin_weight + item_type.weight;
            double last_bin_weight_weighted_sum
                = parent->groups[group_id].last_bin_weight_weighted_sum
                + ((double)xs + (double)(xe - xs) / 2) * item_type.weight;
            std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                    last_bin_weight_weighted_sum, last_bin_weight);
            if (strictly_greater_weight(
                        axle_weights.second,
                        bin_type.semi_trailer_truck_data.rear_axle_maximum_weight,
                        instance.weight_tolerance())) {
                //std::cout << "rear_axle_weight" << std::endl;
                return;
            }
            if (strictly_greater_weight(
                        axle_weights.first,
                        bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                        instance.weight_tolerance())) {
                //std::cout << "middle_axle_weight" << std::endl;
                return;
            }
        }
    }

    Insertion insertion;
    insertion.item_type_id = item_type_id;
    insertion.rotation = rotation;
    insertion.x = xs;
    insertion.y = ys;
    insertion.z = 0;
    insertion.uncovered_item_pos = -1;
    insertion.new_bin = 0;
    insertions_.push_back(insertion);
    //std::cout << "success" << std::endl;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

const std::shared_ptr<BranchingScheme::Node> BranchingScheme::root() const
{
    BranchingScheme::Node node;
    node.item_number_of_copies = std::vector<ItemPos>(instance().number_of_item_types(), 0);
    node.groups = std::vector<NodeGroup>(instance().number_of_groups());
    for (GroupId group_id = 0; group_id < instance().number_of_groups(); ++group_id) {
        node.groups[group_id].x_min = std::numeric_limits<Length>::max();
    }
    node.id = node_id_++;
    return std::make_shared<Node>(node);
}

bool BranchingScheme::better(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    if (node_1->middle_axle_overweight > 0
            || node_1->rear_axle_overweight > 0)
        return false;
    if (node_2->middle_axle_overweight > 0
            || node_2->rear_axle_overweight > 0)
        return true;
    switch (instance().objective()) {
    case Objective::BinPacking: case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return node_2->number_of_bins > node_1->number_of_bins;
    } case Objective::BinPackingWithLeftovers: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        if (node_2->number_of_bins != node_1->number_of_bins)
            return node_2->number_of_bins > node_1->number_of_bins;
        // Same comparison as 'Solution::operator<'.
        if (node_2->leftover_value != node_1->leftover_value)
            return node_2->leftover_value < node_1->leftover_value;
        if (node_2->last_bin_staircase_leftover_value
                != node_1->last_bin_staircase_leftover_value) {
            return node_2->last_bin_staircase_leftover_value
                < node_1->last_bin_staircase_leftover_value;
        }
        if (!instance().parameters().leftover_all_bins)
            return false;
        if (node_2->previous_bins_leftover_value + node_2->leftover_value
                != node_1->previous_bins_leftover_value + node_1->leftover_value) {
            return node_2->previous_bins_leftover_value + node_2->leftover_value
                < node_1->previous_bins_leftover_value + node_1->leftover_value;
        }
        return node_2->previous_bins_staircase_leftover_value
            + node_2->last_bin_staircase_leftover_value
            < node_1->previous_bins_staircase_leftover_value
            + node_1->last_bin_staircase_leftover_value;
    } case Objective::OpenDimensionX: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return node_2->xe_max > node_1->xe_max;
    } case Objective::OpenDimensionY: {
        if (!leaf(node_1))
            return false;
        if (!leaf(node_2))
            return true;
        return node_2->xe_max > node_1->xe_max;
    } case Objective::Knapsack: {
        return node_2->profit < node_1->profit;
    } case Objective::Feasibility: {
        return node_2->profit < node_1->profit;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "branching scheme 'boxstacks::BranchingScheme' "
            << "does not support objective '" << instance().objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

bool BranchingScheme::bound(
        const std::shared_ptr<Node>& node_1,
        const std::shared_ptr<Node>& node_2) const
{
    switch (instance().objective()) {
    case Objective::BinPacking: case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        if (!leaf(node_2))
            return false;
        BinPos bin_pos = -1;
        Area a = instance().item_volume() + node_1->waste;
        while (a > 0) {
            bin_pos++;
            if (bin_pos >= instance().number_of_bins())
                return true;
            BinTypeId bin_type_id = bin_type_ids_[bin_pos];
            const BinType& bin_type = instance().bin_type(bin_type_id);
            a -= bin_type.volume();
        }
        return (bin_pos + 1 >= node_2->number_of_bins);
    } case Objective::BinPackingWithLeftovers: {
        if (!leaf(node_2))
            return false;
        // The number of bins of a node can only increase, and the leftover
        // values and the staircase leftover values of its last bin can only
        // decrease.
        if (node_1->number_of_bins != node_2->number_of_bins)
            return node_1->number_of_bins > node_2->number_of_bins;
        if (node_1->leftover_value != node_2->leftover_value)
            return node_1->leftover_value < node_2->leftover_value;
        if (node_1->last_bin_staircase_leftover_value
                != node_2->last_bin_staircase_leftover_value) {
            return node_1->last_bin_staircase_leftover_value
                < node_2->last_bin_staircase_leftover_value;
        }
        if (!instance().parameters().leftover_all_bins)
            return true;
        if (node_1->previous_bins_leftover_value + node_1->leftover_value
                != node_2->previous_bins_leftover_value + node_2->leftover_value) {
            return node_1->previous_bins_leftover_value + node_1->leftover_value
                < node_2->previous_bins_leftover_value + node_2->leftover_value;
        }
        return node_1->previous_bins_staircase_leftover_value
            + node_1->last_bin_staircase_leftover_value
            <= node_2->previous_bins_staircase_leftover_value
            + node_2->last_bin_staircase_leftover_value;
    } case Objective::Knapsack: {
        // With 'penalize' resources, a node packing fewer items may have a
        // greater profit than a node packing all of them.
        if (leaf(node_2) && !penalized_resources_)
            return true;
        return false;
    } case Objective::Feasibility: {
        if (leaf(node_2))
            return true;
        return false;
    } case Objective::OpenDimensionX: case Objective::OpenDimensionY: {
        if (!leaf(node_2))
            return false;
        // The nodes are in the instance oriented along the open dimension:
        // the items and the waste need at least this length along it. A
        // nested item takes less than its own volume, so the items are
        // counted with 'minimum_item_volume_'.
        const BinType& bin_type = instance(parameters_.direction).bin_type(0);
        return std::max(
                node_1->xe_max,
                (node_1->waste + minimum_item_volume_ - 1)
                / (bin_type.box.y * bin_type.box.z) + 1)
            >= node_2->xe_max;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "branching scheme 'boxstacks::BranchingScheme' "
            << "does not support objective '" << instance().objective() << "'.";
        throw std::logic_error(ss.str());
        return false;
    }
    }
}

////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////// export ////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

Solution BranchingScheme::to_solution(
        const std::shared_ptr<Node>& node) const
{
    std::vector<std::shared_ptr<Node>> descendents;
    for (std::shared_ptr<Node> current_node = node;
            current_node->parent != nullptr;
            current_node = current_node->parent) {
        descendents.push_back(current_node);
    }
    std::reverse(descendents.begin(), descendents.end());

    SolutionBuilder solution_builder(instance());
    BinPos bin_pos = -1;
    BinPos number_of_bins = 0;
    std::map<std::tuple<BinPos, Length, Length>, StackId> coord2stack;
    for (auto current_node: descendents) {
        const Instance& instance = this->instance(current_node->last_bin_direction);
        // Bins that were skipped because no item fit in them are still
        // added to the solution, as empty bins.
        while (number_of_bins < current_node->number_of_bins) {
            bin_pos = solution_builder.add_bin(
                    bin_type_ids_[number_of_bins],
                    1);
            number_of_bins++;
        }
        const ItemType& item_type = instance.item_type(current_node->item_type_id);
        Length xj = item_type.x(current_node->rotation);
        Length yj = item_type.y(current_node->rotation);
        //std::cout
        //    << " item_type_id " << current_node->item_type_id
        //    << " x " << current_node->x
        //    << " y " << current_node->y
        //    << " z " << current_node->z
        //    << " xj " << xj
        //    << " yj " << yj
        //    << " rot " << current_node->rotation
        //    << " o " << current_node->last_bin_direction
        //    << std::endl;
        if (current_node->new_stack) {
            StackId stack_id = -1;
            if (current_node->last_bin_direction == Direction::X) {
                stack_id = solution_builder.add_stack(
                        bin_pos,
                        current_node->x,
                        current_node->x + xj,
                        current_node->y,
                        current_node->y + yj);
            } else {
                stack_id = solution_builder.add_stack(
                        bin_pos,
                        current_node->y,
                        current_node->y + yj,
                        current_node->x,
                        current_node->x + xj);
            }
            coord2stack[{bin_pos, current_node->x, current_node->y}] = stack_id;
        }
        StackId stack_id = coord2stack[{bin_pos, current_node->x, current_node->y}];
        solution_builder.add_item(
                bin_pos,
                stack_id,
                current_node->item_type_id,
                current_node->rotation);
    }
    Solution solution = solution_builder.build();
    //if (!solution.feasible()) {
    //    std::cout.precision(std::numeric_limits<double>::max_digits10);
    //    for (GroupId group_id = 0; group_id < instance().number_of_groups(); ++group_id) {
    //        const BinType& bin_type = instance().bin_type(solution.bin(0).bin_type_id);
    //        auto axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
    //                solution.bin(0).weight_weighted_sum[group_id],
    //                solution.bin(0).weight[group_id]);
    //        std::cout << " group_id " << group_id << std::endl;
    //        std::cout << "wws node " << node->groups[group_id].last_bin_weight_weighted_sum
    //            << " sol " << solution.bin(0).weight_weighted_sum[group_id]
    //            << std::endl;
    //        std::cout << "weight node " << node->groups[group_id].last_bin_weight
    //            << " sol " << solution.bin(0).weight[group_id]
    //            << " / " << bin_type.maximum_weight
    //            << std::endl;
    //        std::cout << "middle " << axle_weights.first
    //            << " / " << bin_type.semi_trailer_truck_data.middle_axle_maximum_weight
    //            << std::endl;
    //        std::cout << "rear " << axle_weights.second
    //            << " / " << bin_type.semi_trailer_truck_data.rear_axle_maximum_weight
    //            << std::endl;
    //    }
    //    //throw std::runtime_error("to_solution: infeasible solution");
    //}
    return solution;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

std::ostream& packingsolver::boxstacks::operator<<(
        std::ostream& os,
        const BranchingScheme::UncoveredItem& uncovered_item)
{
    os << "items";
    for (ItemTypeId item_type_id: uncovered_item.item_type_ids)
        os << " " << item_type_id;
    os << " xs " << uncovered_item.xs
        << " xe " << uncovered_item.xe
        << " ys " << uncovered_item.ys
        << " ye " << uncovered_item.ye
        ;
    return os;
}

bool BranchingScheme::UncoveredItem::operator==(
        const UncoveredItem& uncovered_item) const
{
    return ((item_type_ids == uncovered_item.item_type_ids)
            && (xs == uncovered_item.xs)
            && (xe == uncovered_item.xe)
            && (ys == uncovered_item.ys)
            && (ye == uncovered_item.ye)
            );
}

bool BranchingScheme::Insertion::operator==(
        const Insertion& insertion) const
{
    return ((item_type_id == insertion.item_type_id)
            && (rotation == insertion.rotation)
            && (new_bin == insertion.new_bin)
            && (x == insertion.x)
            && (y == insertion.y)
            && (z == insertion.z)
            );
}

std::ostream& packingsolver::boxstacks::operator<<(
        std::ostream& os,
        const BranchingScheme::Insertion& insertion)
{
    os << "item_type_id " << insertion.item_type_id
        << " rotation " << insertion.rotation
        << " new_bin " << (int)insertion.new_bin
        << " x " << insertion.x
        << " y " << insertion.y
        << " z " << insertion.z
        ;
    return os;
}

std::ostream& packingsolver::boxstacks::operator<<(
        std::ostream& os,
        const BranchingScheme::Node& node)
{
    os << "id " << node.id
        << " number_of_items " << node.number_of_items
        << " number_of_bins " << node.number_of_bins
        << std::endl;
    os << "item_volume " << node.item_volume
        << " current_volume " << node.current_volume
        << std::endl;
    os << "waste " << node.waste
        << " profit " << node.profit
        << std::endl;
    os << "item_type_id " << node.item_type_id << std::endl;

    // item_number_of_copies
    os << "item_number_of_copies" << std::flush;
    for (ItemPos j_pos: node.item_number_of_copies)
        os << " " << j_pos;
    os << std::endl;

    return os;
}

////////////////////////////////////////////////////////////////////////////////
///////////////////////////////// tree_search //////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

const packingsolver::boxstacks::TreeSearchOutput packingsolver::boxstacks::tree_search(
        const Instance& instance,
        const TreeSearchParameters& parameters)
{
    TreeSearchOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    std::vector<GuideId> guides = parameters.guides;
    if (guides.empty()) {
        if (instance.objective() == Objective::Knapsack) {
            guides = {4, 5};
        } else if (instance.objective() == Objective::BinPackingWithLeftovers) {
            guides = {0, 1};
        } else {
            guides = {0, 2};
        }
    }

    std::vector<Direction> directions;
    if (!parameters.directions.empty()) {
        directions = parameters.directions;
    } else if (instance.objective() == Objective::OpenDimensionX) {
        directions = {Direction::X};
    } else if (instance.objective() == Objective::OpenDimensionY) {
        directions = {Direction::Y};
    } else if (instance.objective() == Objective::BinPackingWithLeftovers
            && instance.parameters().leftover_mode == LeftoverMode::X) {
        // The leftover is measured along X: fill the bins along X.
        directions = {Direction::X};
    } else if (instance.objective() == Objective::BinPackingWithLeftovers
            && instance.parameters().leftover_mode == LeftoverMode::Y) {
        directions = {Direction::Y};
    } else if (instance.unloading_constraint() == rectangle::UnloadingConstraint::IncreasingX
            || instance.unloading_constraint() == rectangle::UnloadingConstraint::OnlyXMovements) {
        directions = {Direction::X};
    } else if (instance.unloading_constraint() == rectangle::UnloadingConstraint::IncreasingY
            || instance.unloading_constraint() == rectangle::UnloadingConstraint::OnlyYMovements) {
        directions = {Direction::Y};
    } else if (instance.number_of_bin_types() == 1
            && instance.bin_type(0).semi_trailer_truck_data.is) {
        // The axle weight constraints of a semi-trailer truck are only
        // defined along X.
        directions = {Direction::X};
    } else if (instance.number_of_bin_types() == 1) {
        directions = {Direction::X, Direction::Y};
    } else {
        directions = {Direction::Any};
    }

    std::vector<BranchingScheme> branching_schemes;
    std::vector<treesearchsolver::IterativeBeamSearch2Parameters<BranchingScheme>> ibs_parameters_list;
    // In 'NotAnytimeDeterministic' mode, each scheme reports to its own
    // algorithm formatter, writing into its own output, instead of the shared
    // 'algorithm_formatter', so that the scheme can stop as soon as its own
    // solution is proven optimal while the order in which solutions reach
    // the shared one stays deterministic (they are replayed at the end).
    // These local formatters share silenced parameters (no messages, no JSON
    // output, no new solution callback). A 'unique_ptr' is used since an
    // 'AlgorithmFormatter' is neither copyable nor movable.
    bool deterministic = (parameters.optimization_mode == OptimizationMode::NotAnytimeDeterministic);
    packingsolver::Parameters<Instance, Solution, Output> local_parameters;
    local_parameters.verbosity_level = 0;
    local_parameters.timer = parameters.timer;
    std::vector<std::unique_ptr<Output>> local_outputs;
    std::vector<std::unique_ptr<AlgorithmFormatter>> local_algorithm_formatters;
    for (GuideId guide_id: guides) {
        for (Direction direction: directions) {
            BranchingScheme::Parameters branching_scheme_parameters;
            branching_scheme_parameters.guide_id = guide_id;
            branching_scheme_parameters.direction = direction;
            branching_scheme_parameters.maximum_number_of_selected_items = parameters.maximum_number_of_selected_items;
            branching_schemes.push_back(BranchingScheme(instance, branching_scheme_parameters));
            treesearchsolver::IterativeBeamSearch2Parameters<BranchingScheme> ibs_parameters;
            ibs_parameters.verbosity_level = 0;
            ibs_parameters.timer = parameters.timer;
            ibs_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
            if (parameters.optimization_mode != OptimizationMode::Anytime
                    && parameters.optimization_mode != OptimizationMode::Exact) {
                ibs_parameters.minimum_size_of_the_queue = 1;
                ibs_parameters.growth_factor = parameters.not_anytime_tree_search_queue_size;
                ibs_parameters.maximum_size_of_the_queue = parameters.not_anytime_tree_search_queue_size;
            }
            if (deterministic) {
                local_outputs.push_back(std::make_unique<Output>(instance));
                local_algorithm_formatters.push_back(std::make_unique<AlgorithmFormatter>(
                            instance,
                            local_parameters,
                            *local_outputs.back()));
                ibs_parameters.timer.add_end_boolean(
                        &local_algorithm_formatters.back()->end_boolean());
            }
            ibs_parameters_list.push_back(ibs_parameters);
        }
    }

    std::vector<std::thread> threads;
    std::forward_list<std::exception_ptr> exception_ptr_list;
    for (Counter scheme_idx = 0; scheme_idx < (Counter)branching_schemes.size(); ++scheme_idx) {
        AlgorithmFormatter* scheme_algorithm_formatter = (deterministic)?
            local_algorithm_formatters[(size_t)scheme_idx].get():
            &algorithm_formatter;
        ibs_parameters_list[scheme_idx].new_solution_callback
            = [scheme_algorithm_formatter, &branching_schemes, scheme_idx](
                    const treesearchsolver::Output<BranchingScheme>& tss_output)
            {
                const treesearchsolver::IterativeBeamSearch2Output<BranchingScheme>& tssibs_output
                    = static_cast<const treesearchsolver::IterativeBeamSearch2Output<BranchingScheme>&>(tss_output);
                Solution solution = branching_schemes[scheme_idx].to_solution(
                        tssibs_output.solution_pool.best());
                std::stringstream ss;
                ss << branching_schemes[scheme_idx].parameters().guide_id
                    << " " << branching_schemes[scheme_idx].parameters().direction
                    << " " << tssibs_output.maximum_size_of_the_queue;
                scheme_algorithm_formatter->update_solution(solution, ss.str());

                if (tssibs_output.optimal) {
                    // 'Solution::operator<' always ranks a feasible solution
                    // above an infeasible one, regardless of objective, so
                    // 'solution_pool.best()' can only be infeasible here if
                    // no feasible solution was found anywhere in this
                    // now-exhaustive search: a genuine infeasibility proof,
                    // independent of objective.
                    if (!solution.feasible()) {
                        // For every non-Knapsack objective (Feasibility
                        // included), 'copies_min' defaults to 'copies', so
                        // this already subsumes "not everything got packed"
                        // - no separate 'full()' check needed.
                        scheme_algorithm_formatter->update_is_proven_infeasible(ss.str());
                    } else if (solution.instance().objective() == packingsolver::Objective::BinPacking) {
                        scheme_algorithm_formatter->update_bin_packing_bound(
                                solution.number_of_bins(),
                                ss.str());
                    } else if (solution.instance().objective() == packingsolver::Objective::Knapsack) {
                        scheme_algorithm_formatter->update_knapsack_bound(
                                solution.profit(),
                                ss.str());
                    }
                }
            };
        exception_ptr_list.push_front(std::exception_ptr());
        if (parameters.optimization_mode != OptimizationMode::NotAnytimeSequential) {
            threads.push_back(std::thread(
                        wrapper<decltype(&treesearchsolver::iterative_beam_search_2<BranchingScheme>), treesearchsolver::iterative_beam_search_2<BranchingScheme>>,
                        std::ref(exception_ptr_list.front()),
                        std::ref(branching_schemes[scheme_idx]),
                        ibs_parameters_list[scheme_idx]));
        } else {
            try {
                treesearchsolver::iterative_beam_search_2<BranchingScheme>(
                        branching_schemes[scheme_idx],
                        ibs_parameters_list[scheme_idx]);
            } catch (...) {
                exception_ptr_list.front() = std::current_exception();
            }
        }
    }
    for (Counter thread_idx = 0; thread_idx < (Counter)threads.size(); ++thread_idx)
        threads[thread_idx].join();
    for (const std::exception_ptr& exception_ptr: exception_ptr_list)
        if (exception_ptr)
            std::rethrow_exception(exception_ptr);
    if (deterministic) {
        for (const auto& local_output: local_outputs) {
            algorithm_formatter.update_solution(
                    local_output->solution_pool.best(),
                    local_output->solution_pool.best_label());
            algorithm_formatter.update_bounds(*local_output);
        }
    }

    algorithm_formatter.end();
    return output;
}
