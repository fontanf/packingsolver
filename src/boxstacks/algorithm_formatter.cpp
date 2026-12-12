#include "packingsolver/boxstacks/algorithm_formatter.hpp"

#include "core/algorithm_formatter.hpp"

using namespace packingsolver;
using namespace packingsolver::boxstacks;

struct AlgorithmFormatter::Impl final : packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::boxstacks::Output, packingsolver::Parameters<Instance, Solution, packingsolver::boxstacks::Output>>
{
    using Base = packingsolver::core::AlgorithmFormatter<Instance, Solution, packingsolver::boxstacks::Output, packingsolver::Parameters<Instance, Solution, packingsolver::boxstacks::Output>>;

    Impl(
            const Instance& instance,
            const packingsolver::Parameters<Instance, Solution, packingsolver::boxstacks::Output>& parameters,
            packingsolver::boxstacks::Output& output):
        Base(instance, parameters, output)
    {
    }

    const std::vector<packingsolver::core::Row<Solution>>& family_rows() const override;
};

const std::vector<packingsolver::core::Row<Solution>>& AlgorithmFormatter::Impl::family_rows() const
{
    using Row = packingsolver::core::Row<Solution>;
    using packingsolver::core::ColumnKind;
    static const std::vector<Row> rows = {
        {Objective::BinPackingWithLeftovers, {
            {12, ColumnKind::Real, "Waste", "-----",
                [](const Solution& solution) { return solution.waste(); }},
            {12, ColumnKind::Percent, "Waste (%)", "---------",
                [](const Solution& solution) { return solution.waste_percentage(); }},
        }},
        {Objective::OpenDimensionX, {
            {12, ColumnKind::Real, "X", "-",
                [](const Solution& solution) { return solution.x_max(); }},
        }},
        {Objective::OpenDimensionY, {
            {12, ColumnKind::Real, "Y", "-",
                [](const Solution& solution) { return solution.y_max(); }},
        }},
    };
    return rows;
}

AlgorithmFormatter::AlgorithmFormatter(
        const Instance& instance,
        const packingsolver::Parameters<Instance, Solution, packingsolver::boxstacks::Output>& parameters,
        packingsolver::boxstacks::Output& output):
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
    if (!impl_->print_header_for())
        impl_->throw_unsupported(FUNC_SIGNATURE);
}

void AlgorithmFormatter::print(const std::string& s)
{
    if (!impl_->print_for(s))
        impl_->throw_unsupported(FUNC_SIGNATURE);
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

void AlgorithmFormatter::update_bounds(const packingsolver::boxstacks::Output& output)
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

