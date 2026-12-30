#include "packingsolver/rectangle/solution.hpp"

#include "algorithms/leftover.hpp"
#include "algorithms/staircase.hpp"

#include "optimizationtools/utils/utils.hpp"

#include <fstream>

using namespace packingsolver;
using namespace packingsolver::rectangle;

std::ostream& packingsolver::rectangle::operator<<(
        std::ostream& os,
        const SolutionItem& item)
{
    os
        << " bl " << item.bl_corner
        << " item_type_id " << item.item_type_id
        << " rotate " << item.rotate;
    return os;
}

void Solution::update_indicators(
        BinPos bin_pos)
{
    SolutionBin& bin = bins_[bin_pos];
    const BinType& bin_type = instance().bin_type(bin.bin_type_id);

    bin.weight = std::vector<Weight>(this->instance().number_of_groups(), 0);
    bin.weight_weighted_sum = std::vector<Weight>(this->instance().number_of_groups(), 0);
    bin.resource_consumption.assign(bin_type.number_of_resources(), 0.0);
    this->bin_copies_[bin.bin_type_id] += bin.copies;
    this->number_of_bins_ += bin.copies;
    this->bin_cost_ += bin.copies * bin_type.cost;
    this->bin_weight_ += bin.copies * bin_type.maximum_weight;
    this->bin_area_ += bin.copies * bin_type.area();
    this->x_max_ = 0;
    this->y_max_ = 0;
    Length bin_x_max = 0;
    Length bin_y_max = 0;
    Staircase2D staircase;

    // Number of copies of each item type already placed in this bin, so
    // far, at the point each item below is processed - needed to look up
    // the correct entry of a per-copy resource consumption schedule.
    std::vector<ItemPos> item_type_copies_in_bin(instance().number_of_item_types(), 0);
    for (const SolutionItem& solution_item: bin.items) {
        const ItemType& item_type = instance().item_type(solution_item.item_type_id);

        Length xe = solution_item.bl_corner.x + item_type.x(solution_item.rotate);
        Length ye = solution_item.bl_corner.y + item_type.y(solution_item.rotate);

        this->item_area_ += bin.copies * item_type.area();
        this->item_weight_ += bin.copies * item_type.weight;
        this->item_profit_ += bin.copies * item_type.profit;
        this->number_of_items_ += bin.copies;
        this->item_copies_[solution_item.item_type_id] += bin.copies;

        // Update bin.resource_consumption.
        for (const ItemResourceConsumption& consumption: item_type.resources[bin.bin_type_id]) {
            ResourceId resource_id = consumption.resource_id;
            const Resource& resource = bin_type.resource(resource_id);
            const std::vector<double>& schedule = resource.item_consumptions[consumption.consumption_pos].second;
            double previous_consumption = bin.resource_consumption[resource_id];
            bin.resource_consumption[resource_id]
                += schedule_consumption(
                        schedule,
                        item_type_copies_in_bin[solution_item.item_type_id]);
            if (strictly_greater_resource(bin.resource_consumption[resource_id], resource.capacity, resource.tolerance)) {
                if (resource.penalize) {
                    // Charge the penalty only once per bin, the first time
                    // consumption crosses the capacity (it never decreases
                    // afterwards, so this check would otherwise keep firing
                    // for every subsequent item added to the same bin).
                    if (!strictly_greater_resource(previous_consumption, resource.capacity, resource.tolerance))
                        this->item_profit_ -= resource.penalty;
                } else {
                    this->resource_feasible_ = false;
                }
            }
        }
        ++item_type_copies_in_bin[solution_item.item_type_id];

        this->middle_axle_overweight_ = 0;
        this->rear_axle_overweight_ = 0;
        for (GroupId group_id = 0; group_id <= item_type.group_id; ++group_id) {
            bin.weight[group_id] += item_type.weight;
            bin.weight_weighted_sum[group_id]
                += ((double)solution_item.bl_corner.x + (double)(xe - solution_item.bl_corner.x) / 2) * item_type.weight;
            std::pair<double, double> axle_weights = bin_type.semi_trailer_truck_data.compute_axle_weights(
                    bin.weight_weighted_sum[group_id], bin.weight[group_id]);
            // Update axle overweight.
            if (strictly_greater_weight(
                        axle_weights.first,
                        bin_type.semi_trailer_truck_data.middle_axle_maximum_weight,
                        instance().weight_tolerance()))
                this->middle_axle_overweight_ += axle_weights.first - bin_type.semi_trailer_truck_data.middle_axle_maximum_weight;
            if (strictly_greater_weight(
                        axle_weights.second,
                        bin_type.semi_trailer_truck_data.rear_axle_maximum_weight,
                        instance().weight_tolerance()))
                this->rear_axle_overweight_ += axle_weights.second - bin_type.semi_trailer_truck_data.rear_axle_maximum_weight;
        }

        bin_x_max = std::max(bin_x_max, xe);
        bin_y_max = std::max(bin_y_max, ye);
        switch (instance().parameters().leftover_mode) {
        case LeftoverMode::Area: case LeftoverMode::AreaCut: case LeftoverMode::Staircase: {
            staircase.add(xe, ye);
            break;
        } case LeftoverMode::X: {
            staircase.add(xe, bin_type.rect.y);
            break;
        } case LeftoverMode::Y: {
            staircase.add(bin_type.rect.x, ye);
            break;
        }
        }
    }

    // Update the leftover values.
    Area used_area = 0;
    switch (instance().parameters().leftover_mode) {
    case LeftoverMode::Area: case LeftoverMode::AreaCut: {
        used_area = bin_x_max * bin_y_max;
        break;
    } case LeftoverMode::Staircase: {
        used_area = staircase.area();
        break;
    } case LeftoverMode::X: {
        used_area = bin_x_max * bin_type.rect.y;
        break;
    } case LeftoverMode::Y: {
        used_area = bin_type.rect.x * bin_y_max;
        break;
    }
    }
    bin.leftover_value = (instance().parameters().leftover_mode == LeftoverMode::Staircase)?
        rectangle::staircase_leftover_value(
            instance().parameters().leftover_value_type,
            bin_type.rect.x,
            bin_type.rect.y,
            staircase.extents()):
        rectangle::leftover_value(
            instance().parameters().leftover_value_type,
            instance().parameters().leftover_mode,
            bin_type.rect.x,
            bin_type.rect.y,
            bin_x_max,
            bin_y_max);
    bin.staircase_leftover_value = bin_type.area() - staircase.area();
    this->leftover_value_loss_ += bin.copies * (
            rectangle::leftover_value(
                instance().parameters().leftover_value_type,
                instance().parameters().leftover_mode,
                bin_type.rect.x,
                bin_type.rect.y,
                0,
                0)
            - bin.leftover_value);
    net_cost_ += bin.copies * (
            bin_type.cost
            - instance().leftover_refund(bin.bin_type_id, bin.leftover_value));
    this->staircase_dominated_area_ += bin.copies * staircase.area();
    if (bin_pos == (BinPos)this->bins_.size() - 1) {
        this->x_max_ = bin_x_max;
        this->y_max_ = bin_y_max;
        this->area_ = this->bin_area_ - (bin_type.area() - used_area);
        this->leftover_value_ = bin.leftover_value;
        this->staircase_leftover_value_ = bin.staircase_leftover_value;
    }

    // Update number_of_infeasible_bin_copies_min_: the mandatory bins of the
    // variable-sized bin packing objectives.
    this->number_of_infeasible_bin_copies_min_ = 0;
    if (is_variable_sized_bin_packing(instance().objective())) {
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance().number_of_bin_types();
                ++bin_type_id) {
            if (bin_copies_[bin_type_id] < instance().bin_type(bin_type_id).copies_min)
                this->number_of_infeasible_bin_copies_min_++;
        }
    }

    // Update number_of_infeasible_item_copies_min_ and item_copies_feasible_.
    this->number_of_infeasible_item_copies_min_ = 0;
    this->item_copies_feasible_ = true;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance().number_of_item_types();
            ++item_type_id) {
        if (item_copies_[item_type_id] < instance().item_type(item_type_id).copies_min)
            this->number_of_infeasible_item_copies_min_++;
        if (item_copies_[item_type_id] > instance().item_type(item_type_id).copies)
            this->item_copies_feasible_ = false;
    }

    // Feasibility callback.
    FeasibilityCallbackResult callback_result = instance().feasibility_callback()(*this);
    callback_feasible_ = callback_result.feasible;
    callback_resources_ = std::move(callback_result.resources);
    feasible_ = item_copies_feasible_
        && callback_feasible_
        && resource_feasible_
        && (number_of_infeasible_item_copies_min_ == 0)
        && (number_of_infeasible_bin_copies_min_ == 0);
}

void Solution::append_bin(
        const Solution& solution,
        BinPos bin_pos,
        BinPos copies,
        const std::vector<BinTypeId>& bin_type_ids,
        const std::vector<ItemTypeId>& item_type_ids)
{
    const SolutionBin& bin_old = solution.bin(bin_pos);
    BinTypeId bin_type_id = (bin_type_ids.empty())?
        bin_old.bin_type_id:
        bin_type_ids[bin_old.bin_type_id];
    SolutionBin bin;
    bin.bin_type_id = bin_type_id;
    bin.copies = copies;
    for (SolutionItem solution_item: bin_old.items) {
        solution_item.item_type_id = (item_type_ids.empty())?
            solution_item.item_type_id:
            item_type_ids[solution_item.item_type_id];
        bin.items.push_back(solution_item);
    }
    bins_.push_back(bin);
    update_indicators(bins_.size() - 1);
}

void Solution::append_bins(
        const Solution& solution,
        const std::vector<BinTypeId>& bin_type_ids,
        const std::vector<ItemTypeId>& item_type_ids)
{
    for (BinPos i_pos = 0; i_pos < (BinPos)solution.bins_.size(); ++i_pos) {
        const SolutionBin& bin = solution.bins_[i_pos];
        append_bin(solution, i_pos, bin.copies, bin_type_ids, item_type_ids);
    }
}

void Solution::append_empty_bin(
        BinTypeId bin_type_id,
        BinPos copies)
{
    SolutionBin bin;
    bin.bin_type_id = bin_type_id;
    bin.copies = copies;
    bins_.push_back(bin);
    update_indicators(bins_.size() - 1);
}

double Solution::least_load() const
{
    if (number_of_bins() == 0)
        return 0;
    double least_load = std::numeric_limits<double>::infinity();
    for (BinPos bin_pos = 0; bin_pos < (BinPos)bins_.size(); ++bin_pos) {
        double load = 0;
        for (const SolutionItem& item: bins_[bin_pos].items)
            load += instance().item_type(item.item_type_id).area();
        load /= instance().bin_type(bins_[bin_pos].bin_type_id).area();
        if (least_load > load)
            least_load = load;
    }
    return least_load;
}

double Solution::total_leftover_value() const
{
    double value = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance().number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = instance().bin_type(bin_type_id);
        value += bin_type.copies * rectangle::leftover_value(
                instance().parameters().leftover_value_type,
                instance().parameters().leftover_mode,
                bin_type.rect.x,
                bin_type.rect.y,
                0,
                0);
    }
    return value - leftover_value_loss_;
}

bool Solution::leftovers_better(const Solution& solution) const
{
    // The total leftover values of all the bins of the instance are compared
    // through the value lost in the used bins.
    LeftoverValueType leftover_value_type = instance().parameters().leftover_value_type;
    if (strictly_greater_leftover_value(leftover_value_type, solution.leftover_value_loss_, leftover_value_loss_))
        return true;
    if (strictly_greater_leftover_value(leftover_value_type, leftover_value_loss_, solution.leftover_value_loss_))
        return false;
    return staircase_dominated_area_ < solution.staircase_dominated_area_;
}

bool Solution::operator<(const Solution& solution) const
{
    // Check feasibility.
    if (!solution.feasible_)
        return false;
    if (!feasible_)
        return true;

    switch (instance().objective()) {
    case Objective::BinPacking: {
        return solution.number_of_bins() < number_of_bins();
    } case Objective::BinPackingWithLeftovers: {
        if (solution.number_of_bins() != number_of_bins())
            return solution.number_of_bins() < number_of_bins();
        LeftoverValueType leftover_value_type = instance().parameters().leftover_value_type;
        if (strictly_greater_leftover_value(leftover_value_type, solution.leftover_value(), leftover_value()))
            return true;
        if (strictly_greater_leftover_value(leftover_value_type, leftover_value(), solution.leftover_value()))
            return false;
        // Tie-breaks: the staircase leftover value of the last bin, then, if
        // 'leftover_all_bins', the leftover value and the staircase leftover
        // value of all the bins.
        if (solution.staircase_leftover_value() != staircase_leftover_value())
            return solution.staircase_leftover_value() > staircase_leftover_value();
        if (!instance().parameters().leftover_all_bins)
            return false;
        // The leftover values of all the bins, used or not, are compared
        // through the value lost in the used bins, the values of the bins
        // being the same for both solutions.
        if (strictly_greater_leftover_value(leftover_value_type, leftover_value_loss_, solution.leftover_value_loss_))
            return true;
        if (strictly_greater_leftover_value(leftover_value_type, solution.leftover_value_loss_, leftover_value_loss_))
            return false;
        return solution.staircase_dominated_area_ < staircase_dominated_area_;
    } case Objective::OpenDimensionX: {
        return solution.x_max() < x_max();
    } case Objective::OpenDimensionY: {
        return solution.y_max() < y_max();
    } case Objective::Knapsack: {
        return strictly_greater_profit(solution.profit(), profit());
    } case Objective::Feasibility: {
        return strictly_greater_profit(solution.profit(), profit());
    } case Objective::VariableSizedBinPacking: {
        return strictly_lesser_cost(solution.cost(), cost());
    } case Objective::VariableSizedBinPackingWithLeftovers: {
        // The net cost: the cost of the bins minus the refunds of their
        // leftovers (see 'Instance::leftover_refund'), and then the staircase
        // leftover values.
        if (strictly_lesser_cost(solution.net_cost(), net_cost()))
            return true;
        if (strictly_lesser_cost(net_cost(), solution.net_cost()))
            return false;
        return solution.staircase_dominated_area_ < staircase_dominated_area_;
    } case Objective::SequentialOneDimensionalRectangleSubproblem: {
        if (!equal_profit(solution.profit(), profit()))
            return strictly_greater_profit(solution.profit(), profit());
        if (solution.middle_axle_overweight() + solution.rear_axle_overweight()
                != middle_axle_overweight() + rear_axle_overweight())
            return solution.middle_axle_overweight() + solution.rear_axle_overweight()
                < middle_axle_overweight() + rear_axle_overweight();
        return solution.x_max() < x_max();
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "does not support objective \"" << instance().objective() << "\".";
        throw std::logic_error(ss.str());
    }
    }
}

void Solution::write(
        const std::string& certificate_path) const
{
    if (certificate_path.empty())
        return;
    std::ofstream file(certificate_path);
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + certificate_path + "\".");
    }
    write(file);
}

void Solution::write(
        std::ostream& os) const
{
    os << "TYPE,ID,COPIES,BIN,X,Y,LX,LY,GROUP_ID" << std::endl;
    for (BinPos bin_pos = 0; bin_pos < number_of_different_bins(); ++bin_pos) {
        const SolutionBin& bin = bins_[bin_pos];
        BinTypeId bin_type_id = bin.bin_type_id;
        const BinType& bin_type = instance().bin_type(bin_type_id);
        os
            << "BIN,"
            << bin_type_id << ","
            << bin.copies << ","
            << bin_pos << ","
            << "0,"
            << "0,"
            << instance().bin_type(bin_type_id).rect.x << ","
            << instance().bin_type(bin_type_id).rect.y << ","
            << std::endl;


        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const Defect& defect = bin_type.defects[defect_id];
            os
                << "DEFECT,"
                << defect_id << ","
                << bin.copies << ","
                << bin_pos << ","
                << defect.pos.x << ","
                << defect.pos.y << ","
                << defect.rect.x << ","
                << defect.rect.y << ","
                << std::endl;
        }

        for (const SolutionItem& item: bin.items) {
            const ItemType& item_type = instance().item_type(item.item_type_id);
            os
                << "ITEM,"
                << item.item_type_id << ","
                << bin.copies << ","
                << bin_pos << ","
                << item.bl_corner.x << ","
                << item.bl_corner.y << ","
                << ((!item.rotate)? item_type.rect.x: item_type.rect.y) << ","
                << ((!item.rotate)? item_type.rect.y: item_type.rect.x) << ","
                << item_type.group_id << std::endl;
        }
    }
}

nlohmann::json Solution::to_json() const
{
    return nlohmann::json {
        {"NumberOfItems", number_of_items()},
        {"ItemArea", item_area()},
        {"ItemWeight", item_weight()},
        {"ItemProfit", profit()},
        {"NumberOfBins", number_of_bins()},
        {"BinArea", bin_area()},
        {"BinWeight", bin_weight()},
        {"BinCost", cost()},
        {"Waste", waste()},
        {"WastePercentage", waste_percentage()},
        {"FullWaste", full_waste()},
        {"FullWastePercentage", full_waste_percentage()},
        {"AreaLoad", area_load()},
        {"WeightLoad", weight_load()},
        {"XMax", x_max()},
        {"YMax", y_max()},
        {"LeftoverValue", leftover_value()},
        {"StaircaseLeftoverValue", staircase_leftover_value()},
        {"TotalLeftoverValue", total_leftover_value()},
        {"NetCost", net_cost()},
        {"TotalStaircaseLeftoverValue", total_staircase_leftover_value()},
    };
}

void Solution::format(
        std::ostream& os,
        int verbosity_level) const
{
    if (verbosity_level >= 1) {
        os
            << "Number of items:                 " << optimizationtools::Ratio<ItemPos>(number_of_items(), instance().number_of_items()) << std::endl
            << "Item area:                       " << optimizationtools::Ratio<Area>(item_area(), instance().item_area()) << std::endl
            << "Item weight:                     " << optimizationtools::Ratio<Weight>(item_weight(), instance().item_weight()) << std::endl
            << "Item profit:                     " << optimizationtools::Ratio<Profit>(profit(), instance().item_profit()) << std::endl
            << "Number of bins:                  " << optimizationtools::Ratio<BinPos>(number_of_bins(), instance().number_of_bins()) << std::endl
            << "Bin area:                        " << optimizationtools::Ratio<Area>(bin_area(), instance().bin_area()) << std::endl
            << "Bin weight:                      " << optimizationtools::Ratio<Weight>(bin_weight(), instance().bin_weight()) << std::endl
            << "Bin cost:                        " << cost() << std::endl
            << "Waste:                           " << waste() << std::endl
            << "Waste (%):                       " << 100 * waste_percentage() << std::endl
            << "Full waste:                      " << full_waste() << std::endl
            << "Full waste (%):                  " << 100 * full_waste_percentage() << std::endl
            << "Area load:                       " << area_load() << std::endl
            << "Weight load:                     " << weight_load() << std::endl
            << "X max:                           " << x_max() << std::endl
            << "Y max:                           " << y_max() << std::endl
            << "Leftover value:                  " << leftover_value() << std::endl
            << "Staircase leftover value:        " << staircase_leftover_value() << std::endl
            << "Total leftover value:            " << total_leftover_value() << std::endl
            << "Net cost:                        " << net_cost() << std::endl
            << "Total staircase leftover value:  " << total_staircase_leftover_value() << std::endl
            ;
    }

    if (verbosity_level >= 2) {
        os
            << std::right << std::endl
            << std::setw(12) << "Bin"
            << std::setw(12) << "Type"
            << std::setw(12) << "Copies"
            << std::setw(12) << "Weight"
            << std::setw(12) << "# items"
            << std::endl
            << std::setw(12) << "---"
            << std::setw(12) << "----"
            << std::setw(12) << "------"
            << std::setw(12) << "------"
            << std::setw(12) << "-------"
            << std::endl;
        for (BinPos bin_pos = 0;
                bin_pos < number_of_different_bins();
                ++bin_pos) {
            os
                << std::setw(12) << bin_pos
                << std::setw(12) << bin(bin_pos).bin_type_id
                << std::setw(12) << bin(bin_pos).copies
                << std::setw(12) << bin(bin_pos).weight[0]
                << std::setw(12) << bin(bin_pos).items.size()
                << std::endl;
        }
    }

    if (verbosity_level >= 3) {
        os
            << std::right << std::endl
            << std::setw(12) << "Bin"
            << std::setw(12) << "Item"
            << std::setw(12) << "Rotate"
            << std::setw(12) << "X"
            << std::setw(12) << "Y"
            << std::setw(12) << "Width"
            << std::setw(12) << "Height"
            << std::setw(12) << "Weight"
            << std::endl
            << std::setw(12) << "---"
            << std::setw(12) << "----"
            << std::setw(12) << "------"
            << std::setw(12) << "-"
            << std::setw(12) << "-"
            << std::setw(12) << "-----"
            << std::setw(12) << "-------"
            << std::setw(12) << "-------"
            << std::endl;
        for (BinPos bin_pos = 0;
                bin_pos < number_of_different_bins();
                ++bin_pos) {
            const SolutionBin& solution_bin = bin(bin_pos);
            for (const SolutionItem& solution_item: solution_bin.items) {
                const ItemType& item_type = instance().item_type(solution_item.item_type_id);
                os
                    << std::setw(12) << bin_pos
                    << std::setw(12) << solution_item.item_type_id
                    << std::setw(12) << solution_item.rotate
                    << std::setw(12) << solution_item.bl_corner.x
                    << std::setw(12) << solution_item.bl_corner.y
                    << std::setw(12) << item_type.rect.x
                    << std::setw(12) << item_type.rect.y
                    << std::setw(12) << item_type.weight
                    << std::endl;
            }
        }
    }

    if (verbosity_level >= 3) {
        os
            << std::right << std::endl
            << std::setw(12) << "Item type"
            << std::setw(12) << "X"
            << std::setw(12) << "Y"
            << std::setw(12) << "Weight"
            << std::setw(12) << "Copies"
            << std::endl
            << std::setw(12) << "---------"
            << std::setw(12) << "-"
            << std::setw(12) << "-"
            << std::setw(12) << "------"
            << std::setw(12) << "------"
            << std::endl;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance().number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance().item_type(item_type_id);
            os
                << std::setw(12) << item_type_id
                << std::setw(12) << item_type.rect.x
                << std::setw(12) << item_type.rect.y
                << std::setw(12) << item_type.weight
                << std::setw(12) << item_copies(item_type_id)
                << std::endl;
        }
    }
}

bool packingsolver::rectangle::operator==(
        const SolutionItem& solution_item_1,
        const SolutionItem& solution_item_2)
{
    return solution_item_1.item_type_id == solution_item_2.item_type_id
        && solution_item_1.bl_corner.x == solution_item_2.bl_corner.x
        && solution_item_1.bl_corner.y == solution_item_2.bl_corner.y
        && solution_item_1.rotate == solution_item_2.rotate;
}

bool packingsolver::rectangle::operator!=(
        const SolutionItem& solution_item_1,
        const SolutionItem& solution_item_2)
{
    return !(solution_item_1 == solution_item_2);
}

bool packingsolver::rectangle::operator==(
        const SolutionBin& solution_bin_1,
        const SolutionBin& solution_bin_2)
{
    return solution_bin_1.bin_type_id == solution_bin_2.bin_type_id
        && solution_bin_1.items == solution_bin_2.items;
}

bool packingsolver::rectangle::operator!=(
        const SolutionBin& solution_bin_1,
        const SolutionBin& solution_bin_2)
{
    return !(solution_bin_1 == solution_bin_2);
}
