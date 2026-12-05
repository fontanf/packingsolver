#include "packingsolver/rectangleguillotine/algorithm_formatter.hpp"

#include "core/algorithm_formatter.hpp"

#include <iomanip>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;

struct AlgorithmFormatter::Impl final : packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::rectangleguillotine::Output, packingsolver::Parameters<Instance, Solution, packingsolver::rectangleguillotine::Output>>
{
    using Base = packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::rectangleguillotine::Output, packingsolver::Parameters<Instance, Solution, packingsolver::rectangleguillotine::Output>>;

    Impl(
            const Instance& instance,
            const packingsolver::Parameters<Instance, Solution, packingsolver::rectangleguillotine::Output>& parameters,
            packingsolver::rectangleguillotine::Output& output):
        Base(instance, parameters, output)
    {
    }

    void print_header() override;
    void print(const std::string& s) override;
    void update_objective_bounds(const Output& output) override;
};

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
                << std::setw(12) << "Waste"
                << std::setw(12) << "Waste (%)"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(12) << "------"
                << std::setw(12) << "-----"
                << std::setw(12) << "---------"
                << std::setw(32) << "-------"
                << std::endl;
        break;
    } case Objective::BinPackingCuttingCost: {
        *os_
                << std::setw(12) << "Time"
                << std::setw(8) << "Bins"
                << std::setw(14) << "Cutting cost"
                << std::setw(32) << "Comment"
                << std::endl
                << std::setw(12) << "----"
                << std::setw(8) << "----"
                << std::setw(14) << "------------"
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
                << std::setw(12) << output_.solution_pool.best().waste()
                << std::setw(12) << std::fixed << std::setprecision(2) << 100 * output_.solution_pool.best().waste_percentage() << std::defaultfloat << std::setprecision(precision)
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::BinPackingCuttingCost: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(8) << output_.solution_pool.best().number_of_bins()
                << std::setw(14) << output_.solution_pool.best().cutting_cost()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::OpenDimensionX: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().width()
                << std::setw(32) << s
                << std::endl;
        break;
    } case Objective::OpenDimensionY: {
        *os_
                << std::setw(12) << std::fixed << std::setprecision(3) << output_.time << std::defaultfloat << std::setprecision(precision)
                << std::setw(12) << output_.solution_pool.best().height()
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
        const packingsolver::Parameters<Instance, Solution, packingsolver::rectangleguillotine::Output>& parameters,
        packingsolver::rectangleguillotine::Output& output):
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

void AlgorithmFormatter::update_bounds(const packingsolver::rectangleguillotine::Output& output)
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

void AlgorithmFormatter::update_open_dimension_x_bound(Length x)
{
    impl_->update_open_dimension_x_bound(x);
}

void AlgorithmFormatter::update_open_dimension_y_bound(Length y)
{
    impl_->update_open_dimension_y_bound(y);
}

const packingsolver::rectangleguillotine::Output& AlgorithmFormatter::output() const
{
    return impl_->output();
}

Profit AlgorithmFormatter::best_solution_profit()
{
    return impl_->best_solution_profit();
}

