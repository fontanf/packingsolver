#include "onedimensional/multiplicity_enumeration.hpp"

#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#ifdef HIGHS_FOUND
#include "mathoptsolverscmake/mathopt_highs.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

using namespace packingsolver;
using namespace packingsolver::onedimensional;

bool packingsolver::onedimensional::multiplicity_enumeration_applies(
        const Instance& instance)
{
#ifndef HIGHS_FOUND
    // The integer linear programs are solved with HiGHS.
    return false;
#endif
    if (instance.objective() != Objective::VariableSizedBinPackingCuttingCost)
        return false;
    if (instance.number_of_bin_types() != 1)
        return false;
    const BinType& bin_type = instance.bin_type(0);
    if (!bin_type.fixed_items.empty()
            || !bin_type.eligibility_ids.empty()
            || bin_type.number_of_resources() > 0) {
        return false;
    }
    if (!(bin_type.cost > 0) || !(bin_type.pattern_cost > 0))
        return false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        if (item_type.nesting_length != 0
                || item_type.maximum_stackability != std::numeric_limits<ItemPos>::max()
                || item_type.maximum_weight_after != std::numeric_limits<Weight>::infinity()
                || item_type.eligibility_id != -1) {
            return false;
        }
    }
    return true;
}

namespace
{

/**
 * Maximum number of copies of an item type in a pattern of a given
 * multiplicity.
 */
ItemPos maximum_number_of_copies(
        const Instance& instance,
        ItemTypeId item_type_id,
        BinPos multiplicity)
{
    const ItemType& item_type = instance.item_type(item_type_id);
    const BinType& bin_type = instance.bin_type(0);
    ItemPos copies = (ItemPos)(bin_type.length / item_type.length);
    if (item_type.weight > 0
            && bin_type.maximum_weight != std::numeric_limits<Weight>::infinity()) {
        copies = (std::min)(
                copies,
                (ItemPos)std::floor(bin_type.maximum_weight / item_type.weight + 1e-9));
    }
    copies = (std::min)(copies, (ItemPos)(item_type.copies / multiplicity));
    return copies;
}

/**
 * Numbers of copies of an item type which can be produced by patterns of
 * given multiplicities.
 */
struct ItemTypeProduction
{
    /**
     * Number of combinations of numbers of copies of the item type in the
     * patterns which produce between its minimum and maximum numbers of
     * copies.
     */
    double number_of_combinations = 0;

    /**
     * Smallest number of copies between the minimum and maximum numbers of
     * copies which can be produced; -1 if there is none.
     */
    ItemPos copies_produced_min = -1;

    /**
     * Smallest total number of copies of the item type in the patterns to
     * produce between its minimum and maximum numbers of copies; -1 if it
     * isn't possible.
     */
    ItemPos number_of_copies_in_patterns_min = -1;
};

ItemTypeProduction item_type_production(
        const Instance& instance,
        ItemTypeId item_type_id,
        std::vector<BinPos>::const_iterator multiplicities_begin,
        std::vector<BinPos>::const_iterator multiplicities_end)
{
    const ItemType& item_type = instance.item_type(item_type_id);
    ItemPos copies_max = item_type.copies;
    ItemPos infinity = std::numeric_limits<ItemPos>::max();
    // For each number of copies produced, number of combinations and
    // smallest number of copies in the patterns.
    std::vector<double> counts(copies_max + 1, 0.0);
    std::vector<double> counts_next(copies_max + 1, 0.0);
    std::vector<ItemPos> copies_in_patterns(copies_max + 1, infinity);
    std::vector<ItemPos> copies_in_patterns_next(copies_max + 1, infinity);
    counts[0] = 1.0;
    copies_in_patterns[0] = 0;
    for (auto it = multiplicities_begin; it != multiplicities_end; ++it) {
        BinPos multiplicity = *it;
        ItemPos maximum_copies = maximum_number_of_copies(instance, item_type_id, multiplicity);
        std::fill(counts_next.begin(), counts_next.end(), 0.0);
        std::fill(copies_in_patterns_next.begin(), copies_in_patterns_next.end(), infinity);
        for (ItemPos produced = 0; produced <= copies_max; ++produced) {
            if (counts[produced] == 0)
                continue;
            for (ItemPos copies = 0;
                    copies <= maximum_copies
                    && produced + copies * multiplicity <= copies_max;
                    ++copies) {
                ItemPos produced_next = produced + copies * multiplicity;
                counts_next[produced_next] += counts[produced];
                copies_in_patterns_next[produced_next] = (std::min)(
                        copies_in_patterns_next[produced_next],
                        copies_in_patterns[produced] + copies);
            }
        }
        std::swap(counts, counts_next);
        std::swap(copies_in_patterns, copies_in_patterns_next);
    }
    ItemTypeProduction production;
    for (ItemPos produced = item_type.copies_min;
            produced <= copies_max;
            ++produced) {
        if (counts[produced] == 0)
            continue;
        production.number_of_combinations += counts[produced];
        if (production.copies_produced_min == -1)
            production.copies_produced_min = produced;
        if (production.number_of_copies_in_patterns_min == -1
                || production.number_of_copies_in_patterns_min > copies_in_patterns[produced]) {
            production.number_of_copies_in_patterns_min = copies_in_patterns[produced];
        }
    }
    return production;
}

/**
 * Largest length of a pattern of a given multiplicity: a pattern of
 * multiplicity x contains at most floor(copies / x) copies of an item type.
 */
class PatternLengthMax
{

public:

    PatternLengthMax(const Instance& instance):
        instance_(instance),
        // The dynamic programming is skipped for long bins.
        enabled_(instance.bin_type(0).length <= 1000000) { }

    Length operator()(BinPos multiplicity)
    {
        const BinType& bin_type = instance_.bin_type(0);
        if (!enabled_)
            return bin_type.length;
        if (multiplicity >= (BinPos)lengths_.size())
            lengths_.resize(multiplicity + 1, -1);
        if (lengths_[multiplicity] != -1)
            return lengths_[multiplicity];

        // Bounded subset sum.
        std::vector<bool> reachable(bin_type.length + 1, false);
        std::vector<ItemPos> used(bin_type.length + 1, 0);
        reachable[0] = true;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance_.item_type(item_type_id);
            ItemPos maximum_copies = maximum_number_of_copies(
                    instance_,
                    item_type_id,
                    multiplicity);
            if (maximum_copies == 0)
                continue;
            std::fill(used.begin(), used.end(), 0);
            for (Length length = item_type.length;
                    length <= bin_type.length;
                    ++length) {
                if (!reachable[length]
                        && reachable[length - item_type.length]
                        && used[length - item_type.length] < maximum_copies) {
                    reachable[length] = true;
                    used[length] = used[length - item_type.length] + 1;
                }
            }
        }
        Length length_max = bin_type.length;
        while (!reachable[length_max])
            --length_max;
        lengths_[multiplicity] = length_max;
        return length_max;
    }

private:

    const Instance& instance_;

    bool enabled_;

    std::vector<Length> lengths_;

};

/**
 * Check the necessary conditions of a vector of multiplicities. Return
 * 'false' if it is proven infeasible; otherwise, compute its score: the
 * number of combinations of the item types (summed in logarithm).
 *
 * Conditions:
 * - each item type can be produced in a number of copies between its minimum
 *   and maximum numbers of copies;
 * - length: a pattern of multiplicity x contains at most floor(copies / x)
 *   copies of an item type, which bounds its length; the length of the
 *   patterns, counted with their multiplicities, is at least the length of
 *   the smallest numbers of copies which can be produced;
 * - small item types: an item type can't be in a pattern of multiplicity
 *   larger than its maximum number of copies; the item types which can only
 *   be in the patterns of the smallest multiplicities must fit in them.
 */
bool check_multiplicities(
        const Instance& instance,
        const std::vector<BinPos>& multiplicities,
        PatternLengthMax& pattern_length_max,
        double& score)
{
    const BinType& bin_type = instance.bin_type(0);
    BinPos number_of_patterns = multiplicities.size();
    score = 0;
    double produced_length_min = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        ItemTypeProduction production = item_type_production(
                instance,
                item_type_id,
                multiplicities.begin(),
                multiplicities.end());
        if (production.copies_produced_min == -1)
            return false;
        score += std::log(production.number_of_combinations);
        produced_length_min += (double)production.copies_produced_min
            * instance.item_type(item_type_id).length;
    }

    double patterns_length_max = 0;
    for (BinPos multiplicity: multiplicities)
        patterns_length_max += (double)multiplicity * pattern_length_max(multiplicity);
    if (patterns_length_max < produced_length_min)
        return false;

    // Small item types.
    for (BinPos number_of_small_patterns = 1;
            number_of_small_patterns < number_of_patterns;
            ++number_of_small_patterns) {
        BinPos pos = number_of_patterns - number_of_small_patterns;
        if (multiplicities[pos - 1] == multiplicities[pos])
            continue;
        double length = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            if (item_type.copies_min == 0
                    || item_type.copies >= multiplicities[pos - 1]) {
                continue;
            }
            ItemTypeProduction production = item_type_production(
                    instance,
                    item_type_id,
                    multiplicities.begin() + pos,
                    multiplicities.end());
            if (production.number_of_copies_in_patterns_min == -1)
                return false;
            length += (double)production.number_of_copies_in_patterns_min
                * item_type.length;
        }
        if (length > (double)number_of_small_patterns * bin_type.length)
            return false;
    }

    return true;
}

/**
 * Integer linear program finding patterns for given multiplicities (see the
 * comment at the top of 'multiplicity_enumeration.hpp').
 */
struct PatternsMilp
{
    /** Model. */
    mathoptsolverscmake::MathOptModel model;

    /** Variable of the number of copies of an item type in a pattern. */
    std::vector<std::vector<int>> a;
};

PatternsMilp build_patterns_milp(
        const Instance& instance,
        const std::vector<BinPos>& multiplicities)
{
    const BinType& bin_type = instance.bin_type(0);
    BinPos number_of_patterns = multiplicities.size();
    PatternsMilp milp;
    milp.model.objective_direction = mathoptsolverscmake::ObjectiveDirection::Minimize;

    // Variables.
    milp.a.resize(instance.number_of_item_types(), std::vector<int>(number_of_patterns));
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        for (BinPos pattern_pos = 0;
                pattern_pos < number_of_patterns;
                ++pattern_pos) {
            milp.a[item_type_id][pattern_pos] = milp.model.variables_lower_bounds.size();
            milp.model.variables_lower_bounds.push_back(0.0);
            milp.model.variables_upper_bounds.push_back(maximum_number_of_copies(
                        instance,
                        item_type_id,
                        multiplicities[pattern_pos]));
            milp.model.variables_types.push_back(mathoptsolverscmake::VariableType::Integer);
            milp.model.objective_coefficients.push_back(0.0);
        }
    }

    // Constraints: numbers of copies of the item types.
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        milp.model.constraints_starts.push_back(milp.model.elements_variables.size());
        for (BinPos pattern_pos = 0;
                pattern_pos < number_of_patterns;
                ++pattern_pos) {
            milp.model.elements_variables.push_back(milp.a[item_type_id][pattern_pos]);
            milp.model.elements_coefficients.push_back(multiplicities[pattern_pos]);
        }
        milp.model.constraints_lower_bounds.push_back(item_type.copies_min);
        milp.model.constraints_upper_bounds.push_back(item_type.copies);
    }

    // Constraints: length of the patterns; a pattern contains at least one
    // item.
    for (BinPos pattern_pos = 0;
            pattern_pos < number_of_patterns;
            ++pattern_pos) {
        milp.model.constraints_starts.push_back(milp.model.elements_variables.size());
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            milp.model.elements_variables.push_back(milp.a[item_type_id][pattern_pos]);
            milp.model.elements_coefficients.push_back(instance.item_type(item_type_id).length);
        }
        milp.model.constraints_lower_bounds.push_back(1.0);
        milp.model.constraints_upper_bounds.push_back(bin_type.length);
    }

    // Constraints: weight of the patterns.
    if (bin_type.maximum_weight != std::numeric_limits<Weight>::infinity()) {
        for (BinPos pattern_pos = 0;
                pattern_pos < number_of_patterns;
                ++pattern_pos) {
            milp.model.constraints_starts.push_back(milp.model.elements_variables.size());
            for (ItemTypeId item_type_id = 0;
                    item_type_id < instance.number_of_item_types();
                    ++item_type_id) {
                milp.model.elements_variables.push_back(milp.a[item_type_id][pattern_pos]);
                milp.model.elements_coefficients.push_back(instance.item_type(item_type_id).weight);
            }
            milp.model.constraints_lower_bounds.push_back(-std::numeric_limits<double>::infinity());
            milp.model.constraints_upper_bounds.push_back(bin_type.maximum_weight);
        }
    }

    // Symmetry breaking: the patterns with the same multiplicity are
    // interchangeable; they are sorted by non-increasing length.
    for (BinPos pattern_pos = 0;
            pattern_pos + 1 < number_of_patterns;
            ++pattern_pos) {
        if (multiplicities[pattern_pos] != multiplicities[pattern_pos + 1])
            continue;
        milp.model.constraints_starts.push_back(milp.model.elements_variables.size());
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            Length length = instance.item_type(item_type_id).length;
            milp.model.elements_variables.push_back(milp.a[item_type_id][pattern_pos]);
            milp.model.elements_coefficients.push_back(length);
            milp.model.elements_variables.push_back(milp.a[item_type_id][pattern_pos + 1]);
            milp.model.elements_coefficients.push_back(-length);
        }
        milp.model.constraints_lower_bounds.push_back(0.0);
        milp.model.constraints_upper_bounds.push_back(std::numeric_limits<double>::infinity());
    }

    return milp;
}

Solution retrieve_solution(
        const Instance& instance,
        const std::vector<BinPos>& multiplicities,
        const PatternsMilp& milp,
        const std::vector<double>& milp_solution)
{
    SolutionBuilder solution_builder(instance);
    for (BinPos pattern_pos = 0;
            pattern_pos < (BinPos)multiplicities.size();
            ++pattern_pos) {
        BinPos bin_pos = solution_builder.add_bin(0, multiplicities[pattern_pos]);
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            ItemPos copies = (ItemPos)std::round(
                    milp_solution[milp.a[item_type_id][pattern_pos]]);
            for (ItemPos copy = 0; copy < copies; ++copy)
                solution_builder.add_item(bin_pos, item_type_id);
        }
    }
    return solution_builder.build();
}

enum class MilpStatus
{
    Feasible,
    Infeasible,
    Interrupted,
};

/**
 * Solve the integer linear program of given multiplicities. If it is
 * feasible, the solution is stored in 'solution'.
 */
MilpStatus solve_patterns_milp(
        const Instance& instance,
        const MultiplicityEnumerationParameters& parameters,
        const std::vector<BinPos>& multiplicities,
        Solution& solution)
{
    PatternsMilp milp = build_patterns_milp(instance, multiplicities);
    if (parameters.solver == mathoptsolverscmake::SolverName::Highs) {
#ifdef HIGHS_FOUND
        Highs highs;
        mathoptsolverscmake::reduce_printout(highs);
        mathoptsolverscmake::set_time_limit(highs, parameters.timer.remaining_time());
        highs.setOptionValue("threads", 1);
        mathoptsolverscmake::load(highs, milp.model);
        highs.setCallback([&parameters](
                    const int callback_type,
                    const std::string&,
                    const HighsCallbackOutput*,
                    HighsCallbackInput* highs_input,
                    void*)
                {
                    if (callback_type != HighsCallbackType::kCallbackMipInterrupt)
                        return;
                    if (parameters.timer.needs_to_end())
                        highs_input->user_interrupt = 1;
                },
                nullptr);
        highs.startCallback(HighsCallbackType::kCallbackMipInterrupt);
        mathoptsolverscmake::solve(highs);
        HighsModelStatus model_status = highs.getModelStatus();
        if (model_status == HighsModelStatus::kInfeasible)
            return MilpStatus::Infeasible;
        if (model_status != HighsModelStatus::kOptimal)
            return MilpStatus::Interrupted;
        solution = retrieve_solution(
                instance,
                multiplicities,
                milp,
                mathoptsolverscmake::get_solution(highs));
        return MilpStatus::Feasible;
#else
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "packingsolver has been built without HiGHS.");
#endif
    } else {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "unsupported MILP solver.");
    }
}

/**
 * Enumerate the vectors of multiplicities x_1 >= ... >= x_k >= 1 with
 * x_1 + ... + x_k = number_of_bins. Return 'false' if the enumeration has
 * been interrupted by the callback.
 */
bool enumerate_multiplicities(
        BinPos number_of_bins,
        BinPos number_of_patterns,
        std::vector<BinPos>& multiplicities,
        const std::function<bool(const std::vector<BinPos>&)>& callback)
{
    BinPos pos = multiplicities.size();
    if (pos == number_of_patterns - 1) {
        BinPos multiplicity = number_of_bins;
        if (multiplicity < 1
                || (!multiplicities.empty() && multiplicity > multiplicities.back())) {
            return true;
        }
        multiplicities.push_back(multiplicity);
        bool result = callback(multiplicities);
        multiplicities.pop_back();
        return result;
    }
    BinPos number_of_remaining_patterns = number_of_patterns - pos;
    BinPos multiplicity_max = number_of_bins - (number_of_remaining_patterns - 1);
    if (!multiplicities.empty())
        multiplicity_max = (std::min)(multiplicity_max, multiplicities.back());
    // The largest remaining multiplicity is at least the mean.
    BinPos multiplicity_min = (number_of_bins + number_of_remaining_patterns - 1)
        / number_of_remaining_patterns;
    for (BinPos multiplicity = multiplicity_max;
            multiplicity >= multiplicity_min;
            --multiplicity) {
        multiplicities.push_back(multiplicity);
        bool result = enumerate_multiplicities(
                number_of_bins - multiplicity,
                number_of_patterns,
                multiplicities,
                callback);
        multiplicities.pop_back();
        if (!result)
            return false;
    }
    return true;
}

}

MultiplicityEnumerationOutput packingsolver::onedimensional::multiplicity_enumeration(
        const Instance& instance,
        const MultiplicityEnumerationParameters& parameters)
{
    MultiplicityEnumerationOutput output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (!multiplicity_enumeration_applies(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "the multiplicity enumeration doesn't apply to this instance.");
    }

    const BinType& bin_type = instance.bin_type(0);
    Profit bin_cost = bin_type.cost;
    Profit pattern_cost = bin_type.pattern_cost;

    // Lower bounds on the number of bins and on the number of patterns.
    double length_min = 0;
    double weight_min = 0;
    double pattern_length_min = 0;
    ItemPos number_of_items_max = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        length_min += (double)item_type.copies_min * item_type.length;
        weight_min += (double)item_type.copies_min * item_type.weight;
        if (item_type.copies_min > 0)
            pattern_length_min += item_type.length;
        if (item_type.length <= bin_type.length)
            number_of_items_max += item_type.copies;
    }
    BinPos number_of_bins_lower_bound = (std::max)(
            parameters.number_of_bins_lower_bound,
            (BinPos)std::ceil(length_min / bin_type.length - 1e-9));
    if (bin_type.maximum_weight != std::numeric_limits<Weight>::infinity()
            && bin_type.maximum_weight > 0) {
        number_of_bins_lower_bound = (std::max)(
                number_of_bins_lower_bound,
                (BinPos)std::ceil(weight_min / bin_type.maximum_weight - 1e-9));
    }
    number_of_bins_lower_bound = (std::max)(number_of_bins_lower_bound, bin_type.copies_min);
    number_of_bins_lower_bound = (std::max)(number_of_bins_lower_bound, (BinPos)1);
    BinPos number_of_patterns_lower_bound = (std::max)(
            (BinPos)1,
            (BinPos)std::ceil(pattern_length_min / bin_type.length - 1e-9));
    // Each bin contains at least one item.
    BinPos number_of_bins_upper_bound = (std::min)(
            bin_type.copies,
            (BinPos)number_of_items_max);

    // Pairs (number of bins, number of patterns) by increasing cost.
    using Pair = std::tuple<Profit, BinPos, BinPos>;
    std::priority_queue<Pair, std::vector<Pair>, std::greater<Pair>> queue;
    std::set<std::pair<BinPos, BinPos>> added;
    auto add_pair = [&queue, &added, bin_cost, pattern_cost, number_of_bins_upper_bound](
            BinPos number_of_bins,
            BinPos number_of_patterns)
    {
        if (number_of_bins > number_of_bins_upper_bound)
            return;
        if (!added.insert({number_of_bins, number_of_patterns}).second)
            return;
        queue.push(Pair(
                    number_of_bins * bin_cost + number_of_patterns * pattern_cost,
                    number_of_bins,
                    number_of_patterns));
    };
    add_pair(number_of_bins_lower_bound, number_of_patterns_lower_bound);

    PatternLengthMax pattern_length_max(instance);
    std::vector<std::pair<double, std::vector<BinPos>>> candidates;
    while (!queue.empty()) {
        if (parameters.timer.needs_to_end())
            break;
        Profit cost = std::get<0>(queue.top());
        BinPos number_of_bins = std::get<1>(queue.top());
        BinPos number_of_patterns = std::get<2>(queue.top());
        queue.pop();
        add_pair(number_of_bins + 1, number_of_patterns);
        add_pair(number_of_bins, number_of_patterns + 1);

        // All the pairs of smaller cost are infeasible.
        {
            std::stringstream ss;
            ss << "bins " << number_of_bins
                << " patterns " << number_of_patterns;
            algorithm_formatter.update_cutting_cost_bound(cost, ss.str());
        }
        if (output.is_proven_optimal())
            break;

        if (number_of_patterns > number_of_bins)
            continue;
        output.number_of_pairs++;

        // Enumerate the vectors of multiplicities which satisfy the necessary
        // condition.
        candidates.clear();
        std::vector<BinPos> multiplicities;
        bool completed = enumerate_multiplicities(
                number_of_bins,
                number_of_patterns,
                multiplicities,
                [&instance, &parameters, &output, &candidates, &pattern_length_max](
                    const std::vector<BinPos>& multiplicities)
                {
                    output.number_of_multiplicities++;
                    if (output.number_of_multiplicities % 64 == 0
                            && parameters.timer.needs_to_end()) {
                        return false;
                    }
                    double score = 0;
                    if (!check_multiplicities(
                                instance,
                                multiplicities,
                                pattern_length_max,
                                score)) {
                        return true;
                    }
                    candidates.push_back({score, multiplicities});
                    return true;
                });
        if (!completed)
            break;
        std::stable_sort(
                candidates.begin(),
                candidates.end(),
                [](
                    const std::pair<double, std::vector<BinPos>>& candidate_1,
                    const std::pair<double, std::vector<BinPos>>& candidate_2)
                {
                    return candidate_1.first > candidate_2.first;
                });

        // Solve the integer linear programs.
        bool interrupted = false;
        bool found = false;
        for (const auto& candidate: candidates) {
            if (parameters.timer.needs_to_end()) {
                interrupted = true;
                break;
            }
            output.number_of_milps++;
            Solution solution(instance);
            MilpStatus status = solve_patterns_milp(
                    instance,
                    parameters,
                    candidate.second,
                    solution);
            if (status == MilpStatus::Interrupted) {
                interrupted = true;
                break;
            }
            if (status == MilpStatus::Feasible) {
                std::stringstream ss;
                ss << "bins " << number_of_bins
                    << " patterns " << number_of_patterns;
                algorithm_formatter.update_solution(solution, ss.str());
                found = true;
                break;
            }
        }
        if (interrupted || found)
            break;
    }

    // All the pairs are infeasible.
    if (queue.empty()
            && !parameters.timer.needs_to_end()
            && !output.solution_pool.best().feasible()) {
        algorithm_formatter.update_is_proven_infeasible("");
    }

    algorithm_formatter.end();
    return output;
}
