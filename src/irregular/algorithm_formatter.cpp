#include "packingsolver/irregular/algorithm_formatter.hpp"

#include <iomanip>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::irregular;

void AlgorithmFormatter::start()
{
    if (parameters_.write_json_output)
        output_.json["Parameters"] = parameters_.to_json();

    if (parameters_.verbosity_level == 0)
        return;
    *os_
        << "=================================" << std::endl
        << "          PackingSolver          " << std::endl
        << "=================================" << std::endl
        << std::endl
        << "Problem type" << std::endl
        << "------------" << std::endl
        << Instance::type() << std::endl
        << std::endl
        << "Instance" << std::endl
        << "--------" << std::endl;
    output_.solution_pool.best().instance().format(*os_, parameters_.verbosity_level);
}

void AlgorithmFormatter::print_header()
{
    if (parameters_.verbosity_level == 0)
        return;
    *os_ << std::endl;
    switch (instance_.objective()) {
    case Objective::BinPacking: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(8) << "Bins"
                << std::setw(16) << "Full waste (%)"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(8) << "----"
                << std::setw(16) << "--------------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::BinPackingWithLeftovers: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(12) << "# bins"
                << std::setw(12) << "Leftover"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(12) << "------"
                << std::setw(12) << "--------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::OpenDimensionX: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(12) << "X"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(12) << "-"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::OpenDimensionY: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(12) << "Y"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(12) << "-"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::OpenDimensionXY: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(12) << "XY"
                << std::setw(12) << "X"
                << std::setw(12) << "Y"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(12) << "--"
                << std::setw(12) << "-"
                << std::setw(12) << "-"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::Knapsack: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(14) << "Profit"
                << std::setw(10) << "# items"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(14) << "------"
                << std::setw(10) << "-------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::Feasibility: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(14) << "Profit"
                << std::setw(10) << "# items"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(14) << "------"
                << std::setw(10) << "-------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(14) << "Cost"
                << std::setw(8) << "# bins"
                << std::setw(16) << "Full waste (%)"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(14) << "----"
                << std::setw(8) << "------"
                << std::setw(16) << "--------------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "problem type '" << Instance::type() << "' does not support objective \""
            << instance_.objective() << "\"";
        throw std::logic_error(ss.str());
    }
    }
}

void AlgorithmFormatter::print(
        const std::string& s)
{
    if (parameters_.verbosity_level == 0)
        return;
    std::streamsize precision = std::cout.precision();

    switch (instance_.objective()) {
    case Objective::BinPacking: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(8) << output_.solution_pool.best().number_of_bins()
                << std::setw(16) << std::fixed << std::setprecision(2) << 100 * output_.solution_pool.best().full_waste_percentage() << std::defaultfloat << std::setprecision(precision)
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::BinPackingWithLeftovers: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().number_of_bins()
                << std::setw(12) << output_.solution_pool.best().leftover_value_orig()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::OpenDimensionX: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().x_max()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::OpenDimensionY: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().y_max()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::OpenDimensionXY: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().open_dimension_xy_area()
                << std::setw(12) << output_.solution_pool.best().x_max()
                << std::setw(12) << output_.solution_pool.best().y_max()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::Knapsack: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(14) << output_.solution_pool.best().profit()
                << std::setw(10) << output_.solution_pool.best().number_of_items()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::Feasibility: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(14) << output_.solution_pool.best().profit()
                << std::setw(10) << output_.solution_pool.best().number_of_items()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(14) << output_.solution_pool.best().cost()
                << std::setw(8) << output_.solution_pool.best().number_of_bins()
                << std::setw(16) << std::fixed << std::setprecision(2) << 100 * output_.solution_pool.best().full_waste_percentage() << std::defaultfloat << std::setprecision(precision)
                << std::setw(32) << s
                << std::endl;
        break;
    } default: {
        std::stringstream ss;
        ss << FUNC_SIGNATURE << ": "
            << "problem type '" << Instance::type() << "' does not support objective \""
            << instance_.objective() << "\"";
        throw std::logic_error(ss.str());
    }
    }
}

void AlgorithmFormatter::update_solution(
        const Solution& solution,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    output_.time = parameters_.timer.elapsed_time();
    int new_best = output_.solution_pool.add(solution, s);
    if (new_best == 1) {
        print(s);
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_solution_leftovers(
        const Solution& solution,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    output_.time = parameters_.timer.elapsed_time();
    const Solution& solution_best = output_.solution_pool.best();
    bool updated = false;
    if (solution_best < solution) {
        updated = (output_.solution_pool.add(solution, s) == 1);
    } else if (!(solution < solution_best)
            && solution.leftovers_better(solution_best)) {
        updated = output_.solution_pool.replace_best(solution, s);
    }
    if (updated) {
        print(s);
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_is_proven_infeasible(
        const std::string& s)
{
    std::vector<std::pair<ItemTypeId, ItemPos>> infeasible_subset;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemPos copies = instance_.item_type(item_type_id).copies;
        if (copies > 0)
            infeasible_subset.push_back({item_type_id, copies});
    }
    update_is_proven_infeasible(infeasible_subset, s);
}

void AlgorithmFormatter::update_is_proven_infeasible(
        const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset,
        const std::string& s)
{
    ItemPos number_of_items = 0;
    for (const std::pair<ItemTypeId, ItemPos>& p: infeasible_subset)
        number_of_items += p.second;
    std::lock_guard<std::mutex> lock(mutex_);
    if (!output_.is_proven_infeasible
            || number_of_items < output_.infeasible_subset_number_of_items()) {
        output_.is_proven_infeasible = true;
        output_.infeasible_subset = infeasible_subset;
        output_.is_proven_infeasible_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);
        end_ = true;
    }
}

void AlgorithmFormatter::update_knapsack_bound(
        Profit profit,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (profit < output_.knapsack_bound) {
        output_.knapsack_bound = profit;
        output_.knapsack_bound_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_bin_packing_bound(
        BinPos number_of_bins,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (number_of_bins > output_.bin_packing_bound) {
        output_.bin_packing_bound = number_of_bins;
        output_.bin_packing_bound_label = s;
        // A proven bound above the number of bins actually available means
        // no feasible solution exists. Set before the JSON push/callback/
        // 'is_proven_optimal' check below so they see the complete,
        // up-to-date state in a single update instead of a separate one.
        if (output_.bin_packing_bound > instance_.number_of_bins()) {
            if (!output_.is_proven_infeasible)
                output_.is_proven_infeasible_label = s;
            output_.is_proven_infeasible = true;
        }
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_cutting_cost_bound(
        Profit cutting_cost,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (cutting_cost > output_.cutting_cost_bound) {
        output_.cutting_cost_bound = cutting_cost;
        output_.cutting_cost_bound_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_variable_sized_bin_packing_bound(
        Profit cost,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (cost > output_.variable_sized_bin_packing_bound) {
        output_.variable_sized_bin_packing_bound = cost;
        output_.variable_sized_bin_packing_bound_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_open_dimension_x_bound(
        LengthDbl x,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (x > output_.open_dimension_x_bound) {
        output_.open_dimension_x_bound = x;
        output_.open_dimension_x_bound_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_open_dimension_y_bound(
        LengthDbl y,
        const std::string& s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (y > output_.open_dimension_y_bound) {
        output_.open_dimension_y_bound = y;
        output_.open_dimension_y_bound_label = s;
        if (parameters_.write_json_output)
            output_.json["IntermediaryOutputs"].push_back(output_.to_json());
        parameters_.new_solution_callback(output_);

        if (output_.is_proven_optimal())
            end_ = true;
    }
}

void AlgorithmFormatter::update_bounds(
        const Output& output,
        const std::string& s)
{
    if (output.is_proven_infeasible) {
        if (output.infeasible_subset.empty()) {
            update_is_proven_infeasible(prefix_label(s, output.is_proven_infeasible_label));
        } else {
            update_is_proven_infeasible(
                    output.infeasible_subset,
                    prefix_label(s, output.is_proven_infeasible_label));
        }
    }
    switch (instance_.objective()) {
    case Objective::Knapsack:
        update_knapsack_bound(output.knapsack_bound, prefix_label(s, output.knapsack_bound_label));
        break;
    case Objective::BinPacking:
        update_bin_packing_bound(
                output.bin_packing_bound,
                prefix_label(s, output.bin_packing_bound_label));
        break;
    case Objective::VariableSizedBinPacking: case Objective::VariableSizedBinPackingWithLeftovers:
        update_variable_sized_bin_packing_bound(
                output.variable_sized_bin_packing_bound,
                prefix_label(s, output.variable_sized_bin_packing_bound_label));
        break;
    case Objective::OpenDimensionX:
        update_open_dimension_x_bound(
                output.open_dimension_x_bound,
                prefix_label(s, output.open_dimension_x_bound_label));
        break;
    case Objective::OpenDimensionY:
        update_open_dimension_y_bound(
                output.open_dimension_y_bound,
                prefix_label(s, output.open_dimension_y_bound_label));
        break;
    default:
        break;
    }
}

void AlgorithmFormatter::add_algorithm_outputs(
        const Output& output)
{
    if (!parameters_.write_json_output)
        return;
    auto it = output.json.find("Algorithms");
    if (it == output.json.end())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    output_.json["Algorithms"].update(*it);
}

void AlgorithmFormatter::update_maximum_memory(
        Megabytes memory_megabytes)
{
    std::lock_guard<std::mutex> lock(mutex_);
    output_.maximum_memory_megabytes = (std::max)(
            output_.maximum_memory_megabytes,
            memory_megabytes);
}

void AlgorithmFormatter::end()
{
    output_.time = parameters_.timer.elapsed_time();
    if (parameters_.write_json_output)
        output_.json["Output"] = output_.to_json();

    if (parameters_.verbosity_level == 0)
        return;
    *os_
        << std::endl
        << "Final statistics" << std::endl
        << "----------------" << std::endl;
    output_.format(*os_);
    *os_
        << std::endl
        << "Solution" << std::endl
        << "--------" << std::endl;
    output_.solution_pool.best().format(*os_, parameters_.verbosity_level);
}
