#include "packingsolver/irregular/algorithm_formatter.hpp"

#include "core/algorithm_formatter.hpp"

#include <iomanip>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::irregular;

struct AlgorithmFormatter::Impl final : packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::irregular::Output, packingsolver::Parameters<Instance, Solution, packingsolver::irregular::Output>>
{
    using Base = packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::irregular::Output, packingsolver::Parameters<Instance, Solution, packingsolver::irregular::Output>>;

    Impl(
            const Instance& instance,
            const packingsolver::Parameters<Instance, Solution, packingsolver::irregular::Output>& parameters,
            packingsolver::irregular::Output& output):
        Base(instance, parameters, output)
    {
    }

    void print_header() override;
    void print(const std::string& s) override;
    void update_objective_bounds(const Output& output) override;
    void update_infeasible_bound(const Output& output) override;
    void update_is_proven_infeasible() override;
    void update_is_proven_infeasible(const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset);
};

void AlgorithmFormatter::Impl::update_is_proven_infeasible()
{
    std::vector<std::pair<ItemTypeId, ItemPos>> infeasible_subset;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemPos copies = instance_.item_type(item_type_id).copies;
        if (copies > 0)
            infeasible_subset.push_back({item_type_id, copies});
    }
    Base::update_is_proven_infeasible(infeasible_subset);
}

void AlgorithmFormatter::Impl::update_is_proven_infeasible(
        const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset)
{
    Base::update_is_proven_infeasible(infeasible_subset);
}

void AlgorithmFormatter::Impl::update_objective_bounds(const Output& output)
{
    Base::update_objective_bounds(output);
    switch (instance_.objective()) {
    case Objective::OpenDimensionX:
        update_open_dimension_x_bound(output.open_dimension_x_bound);
        break;
    case Objective::OpenDimensionY:
        update_open_dimension_y_bound(output.open_dimension_y_bound);
        break;
    default:
        break;
    }
}

void AlgorithmFormatter::Impl::update_infeasible_bound(const Output& output)
{
    if (output.infeasible_subset.empty()) {
        update_is_proven_infeasible();
    } else {
        update_is_proven_infeasible(output.infeasible_subset);
    }
}

void AlgorithmFormatter::Impl::print_header()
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

void AlgorithmFormatter::Impl::print(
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

AlgorithmFormatter::AlgorithmFormatter(
        const Instance& instance,
        const packingsolver::Parameters<Instance, Solution, packingsolver::irregular::Output>& parameters,
        packingsolver::irregular::Output& output):
    impl_(new Impl(instance, parameters, output))
{
}

AlgorithmFormatter::~AlgorithmFormatter() = default;

void AlgorithmFormatter::start()
{
    impl_->start();
}

void AlgorithmFormatter::print_header()
{
    impl_->print_header();
}

void AlgorithmFormatter::print(const std::string& s)
{
    impl_->print(s);
}

void AlgorithmFormatter::update_solution(const Solution& solution, const std::string& s)
{
    impl_->update_solution(solution, s);
}

void AlgorithmFormatter::update_is_proven_infeasible()
{
    impl_->update_is_proven_infeasible();
}

void AlgorithmFormatter::update_is_proven_infeasible(
        const std::vector<std::pair<ItemTypeId, ItemPos>>& infeasible_subset)
{
    impl_->update_is_proven_infeasible(infeasible_subset);
}

void AlgorithmFormatter::update_knapsack_bound(Profit profit)
{
    impl_->update_knapsack_bound(profit);
}

void AlgorithmFormatter::update_bin_packing_bound(BinPos number_of_bins)
{
    impl_->update_bin_packing_bound(number_of_bins);
}

void AlgorithmFormatter::update_cutting_cost_bound(Profit cutting_cost)
{
    impl_->update_cutting_cost_bound(cutting_cost);
}

void AlgorithmFormatter::update_variable_sized_bin_packing_bound(Profit cost)
{
    impl_->update_variable_sized_bin_packing_bound(cost);
}

void AlgorithmFormatter::update_bounds(const packingsolver::irregular::Output& output)
{
    impl_->update_bounds(output);
}

void AlgorithmFormatter::end()
{
    impl_->end();
}

std::atomic<bool>& AlgorithmFormatter::end_boolean()
{
    return impl_->end_boolean();
}

void AlgorithmFormatter::update_solution_leftovers(const Solution& solution, const std::string& s)
{
    impl_->update_solution_leftovers(solution, s);
}

void AlgorithmFormatter::update_open_dimension_x_bound(shape::LengthDbl x)
{
    impl_->update_open_dimension_x_bound(x);
}

void AlgorithmFormatter::update_open_dimension_y_bound(shape::LengthDbl y)
{
    impl_->update_open_dimension_y_bound(y);
}

