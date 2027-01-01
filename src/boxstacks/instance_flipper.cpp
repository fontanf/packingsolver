#include "boxstacks/instance_flipper.hpp"

#include "packingsolver/boxstacks/instance_builder.hpp"
#include "packingsolver/boxstacks/solution_builder.hpp"

using namespace packingsolver;
using namespace packingsolver::boxstacks;

Instance InstanceFlipper::flip(const Instance& instance)
{
    InstanceBuilder flipped_instance_builder;
    if (instance.objective() == Objective::OpenDimensionY) {
        flipped_instance_builder.set_objective(Objective::OpenDimensionX);
    } else {
        flipped_instance_builder.set_objective(instance.objective());
    }
    boxstacks::Parameters flipped_instance_parameters = instance.parameters();
    if (instance.parameters().unloading_constraint == rectangle::UnloadingConstraint::IncreasingX) {
        flipped_instance_parameters.unloading_constraint = rectangle::UnloadingConstraint::IncreasingY;
    } else if (instance.parameters().unloading_constraint == rectangle::UnloadingConstraint::IncreasingY) {
        flipped_instance_parameters.unloading_constraint = rectangle::UnloadingConstraint::IncreasingX;
    } else if (instance.parameters().unloading_constraint == rectangle::UnloadingConstraint::OnlyXMovements) {
        flipped_instance_parameters.unloading_constraint = rectangle::UnloadingConstraint::OnlyYMovements;
    } else if (instance.parameters().unloading_constraint == rectangle::UnloadingConstraint::OnlyYMovements) {
        flipped_instance_parameters.unloading_constraint = rectangle::UnloadingConstraint::OnlyXMovements;
    }
    flipped_instance_builder.set_parameters(flipped_instance_parameters);
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        BinTypeId flipped_bin_type_id = flipped_instance_builder.add_bin_type(
                bin_type.box.y,
                bin_type.box.x,
                bin_type.box.z);
        flipped_instance_builder.set_bin_type_cost(
                flipped_bin_type_id,
                bin_type.cost);
        flipped_instance_builder.set_bin_type_copies(
                flipped_bin_type_id,
                bin_type.copies);
        flipped_instance_builder.set_bin_type_copies_min(
                flipped_bin_type_id,
                bin_type.copies_min);
        flipped_instance_builder.set_bin_type_maximum_weight(
                flipped_bin_type_id,
                bin_type.maximum_weight);
        flipped_instance_builder.set_bin_type_maximum_stack_density(
                flipped_bin_type_id,
                bin_type.maximum_stack_density);
        flipped_instance_builder.set_bin_type_semi_trailer_truck_parameters(
                flipped_bin_type_id,
                bin_type.semi_trailer_truck_data);
        for (const auto& defect: bin_type.defects) {
            flipped_instance_builder.add_defect(
                    flipped_bin_type_id,
                    defect.pos.y,
                    defect.pos.x,
                    defect.rect.y,
                    defect.rect.x);
        }
        // Copy resources (their consumptions are copied below, once item
        // types have been added).
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            ResourceId flipped_resource_id = flipped_instance_builder.add_bin_type_resource(
                    flipped_bin_type_id,
                    resource.capacity,
                    resource.penalize,
                    resource.penalty);
            flipped_instance_builder.set_bin_type_resource_tolerance(
                    flipped_bin_type_id,
                    flipped_resource_id,
                    resource.tolerance);
        }
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        ItemTypeId flipped_item_type_id = flipped_instance_builder.add_item_type(
                item_type.box.y,
                item_type.box.x,
                item_type.box.z);
        flipped_instance_builder.set_item_type_profit(
                flipped_item_type_id,
                item_type.profit);
        flipped_instance_builder.set_item_type_copies(
                flipped_item_type_id,
                item_type.copies);
        flipped_instance_builder.set_item_type_copies_min(
                flipped_item_type_id,
                item_type.copies_min);
        for (Rotation rotation: item_type.rotations)
            flipped_instance_builder.add_item_type_rotation(flipped_item_type_id, rotation);
        flipped_instance_builder.set_item_type_group(
                flipped_item_type_id,
                item_type.group_id);
        flipped_instance_builder.set_item_type_weight(
                flipped_item_type_id,
                item_type.weight);
        flipped_instance_builder.set_item_type_stackability_id(
                flipped_item_type_id,
                item_type.stackability_id);
        flipped_instance_builder.set_item_type_nesting_height(
                flipped_item_type_id,
                item_type.nesting_height);
        flipped_instance_builder.set_item_type_maximum_stackability(
                flipped_item_type_id,
                item_type.maximum_stackability);
        flipped_instance_builder.set_item_type_maximum_weight_above(
                flipped_item_type_id,
                item_type.maximum_weight_above);
    }
    // Copy resource consumptions, now that both bin and item types have
    // been added (bin type ids and item type ids line up 1:1 with
    // 'instance's own, so no remapping is needed).
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance.bin_type(bin_type_id);
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource.item_consumptions) {
                flipped_instance_builder.add_resource_consumption(
                        bin_type_id,
                        resource_id,
                        entry.first,
                        entry.second);
            }
        }
    }
    return flipped_instance_builder.build();
}

Solution InstanceFlipper::unflip_solution(const Solution& flipped_solution) const
{
    SolutionBuilder solution_builder(instance_orig_);
    for (BinPos bin_pos = 0;
            bin_pos < flipped_solution.number_of_different_bins();
            ++bin_pos) {
        const SolutionBin& flipped_bin = flipped_solution.bin(bin_pos);
        solution_builder.add_bin(
                flipped_bin.bin_type_id,
                flipped_bin.copies);
        for (StackId stack_pos = 0;
                stack_pos < (StackId)flipped_bin.stacks.size();
                ++stack_pos) {
            const SolutionStack& flipped_stack = flipped_bin.stacks[stack_pos];
            solution_builder.add_stack(
                    bin_pos,
                    flipped_stack.y_start,
                    flipped_stack.y_end,
                    flipped_stack.x_start,
                    flipped_stack.x_end);
            for (const SolutionItem& flipped_item: flipped_stack.items) {
                solution_builder.add_item(
                        bin_pos,
                        stack_pos,
                        flipped_item.item_type_id,
                        flipped_item.rotation);
            }
        }
    }
    return solution_builder.build();
}
