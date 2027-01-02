#include "onedimensional/multiplicity_enumeration.hpp"

#include "packingsolver/onedimensional/algorithm_formatter.hpp"
#include "packingsolver/onedimensional/solution_builder.hpp"

#ifdef HIGHS_FOUND
#include "mathoptsolverscmake/mathopt_highs.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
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
 * Lower bound L2 of Martello and Toth (1990) on the number of bins of
 * capacity 'capacity' needed to pack items of lengths 'lengths'.
 *
 * For a parameter a <= capacity / 2, the items longer than capacity - a, and
 * the items longer than capacity / 2, each need their own bin; the items of
 * lengths between a and capacity / 2 fill the space left in the bins of the
 * items longer than capacity / 2 first. The bound is the maximum over the
 * values of a among the lengths, and 0 (the continuous bound).
 */
BinPos bin_packing_lower_bound_l2(
        std::vector<Length> lengths,
        Length capacity)
{
    std::sort(lengths.begin(), lengths.end());
    double length_sum = 0;
    for (Length length: lengths)
        length_sum += length;
    BinPos bound = (BinPos)std::ceil(length_sum / capacity - 1e-9);
    std::vector<Length> parameters = {0};
    for (Length length: lengths)
        if (2 * length <= capacity)
            parameters.push_back(length);
    for (Length a: parameters) {
        BinPos number_of_large_items = 0;
        BinPos number_of_medium_items = 0;
        double medium_length = 0;
        double small_length = 0;
        for (Length length: lengths) {
            if (length > capacity - a) {
                number_of_large_items++;
            } else if (2 * length > capacity) {
                number_of_medium_items++;
                medium_length += length;
            } else if (length >= a) {
                small_length += length;
            }
        }
        double free_length = (double)number_of_medium_items * capacity - medium_length;
        BinPos bound_a = number_of_large_items + number_of_medium_items
            + (std::max)(
                    (BinPos)0,
                    (BinPos)std::ceil((small_length - free_length) / capacity - 1e-9));
        bound = (std::max)(bound, bound_a);
    }
    return bound;
}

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
 * Check of the prefixes of the vectors of multiplicities (see the comment at
 * the top of 'multiplicity_enumeration.hpp'): search contents of the patterns
 * of the prefix whose loss is at most the slack.
 *
 * The contents of the patterns are searched pattern by pattern, the item
 * types by decreasing length. The loss of a pattern of multiplicity x is
 * x times its waste plus the length of the copies produced beyond the
 * remaining minimum numbers of copies.
 */
class PrefixCheck
{

public:

    PrefixCheck(
            const Instance& instance,
            Counter maximum_number_of_nodes):
        instance_(instance),
        maximum_number_of_nodes_(maximum_number_of_nodes)
    {
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            item_type_ids_.push_back(item_type_id);
        }
        std::sort(
                item_type_ids_.begin(),
                item_type_ids_.end(),
                [&instance](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2)
                {
                    return instance.item_type(item_type_id_1).length
                        > instance.item_type(item_type_id_2).length;
                });
        copies_min_length_ = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = instance.item_type(item_type_id);
            copies_min_length_ += (Length)item_type.copies_min * item_type.length;
        }
    }

    /**
     * Return 'false' if the prefix of multiplicities of a pair with
     * 'number_of_bins' bins is proven infeasible.
     */
    bool operator()(
            BinPos number_of_bins,
            const std::vector<BinPos>& multiplicities,
            MultiplicityEnumerationOutput& output)
    {
        auto key = std::make_pair(number_of_bins, multiplicities);
        auto it = cache_.find(key);
        if (it != cache_.end())
            return it->second;

        output.number_of_prefix_checks++;
        const BinType& bin_type = instance_.bin_type(0);
        Length slack = (Length)number_of_bins * bin_type.length - copies_min_length_;
        multiplicities_ = multiplicities;
        produced_.assign(instance_.number_of_item_types(), 0);
        number_of_nodes_ = 0;
        interrupted_ = false;
        bool feasible = (slack >= 0) && search_pattern(0, slack);
        if (interrupted_)
            output.number_of_prefix_checks_interrupted++;
        if (!feasible)
            output.number_of_prefixes_infeasible++;
        cache_[key] = feasible;
        return feasible;
    }

private:

    /**
     * Search the contents of the patterns from 'pattern_pos' on, with a
     * remaining slack 'slack'.
     */
    bool search_pattern(
            BinPos pattern_pos,
            Length slack)
    {
        if (pattern_pos == (BinPos)multiplicities_.size())
            return true;
        BinPos multiplicity = multiplicities_[pattern_pos];

        // Maximum numbers of copies of the item types in the pattern, and
        // largest length of the item types from a position on.
        std::vector<ItemPos> copies_max(instance_.number_of_item_types());
        std::vector<Length> lengths_max(instance_.number_of_item_types() + 1, 0);
        for (ItemPos pos = instance_.number_of_item_types() - 1;
                pos >= 0;
                --pos) {
            ItemTypeId item_type_id = item_type_ids_[pos];
            const ItemType& item_type = instance_.item_type(item_type_id);
            copies_max[pos] = (std::min)(
                    maximum_number_of_copies(instance_, item_type_id, multiplicity),
                    (ItemPos)((item_type.copies - produced_[item_type_id]) / multiplicity));
            lengths_max[pos] = lengths_max[pos + 1]
                + (Length)copies_max[pos] * item_type.length;
        }
        std::swap(copies_max, copies_max_);
        std::swap(lengths_max, lengths_max_);
        bool result = search_content(
                pattern_pos,
                0,
                instance_.bin_type(0).length,
                0,
                slack);
        std::swap(copies_max, copies_max_);
        std::swap(lengths_max, lengths_max_);
        return result;
    }

    /**
     * Search the numbers of copies of the item types from position 'pos' on
     * in the pattern at position 'pattern_pos'. 'remaining_length' is the
     * remaining length of the pattern, 'over_production_length' the length of
     * the copies of the pattern produced beyond the minimum numbers of copies.
     */
    bool search_content(
            BinPos pattern_pos,
            ItemPos pos,
            Length remaining_length,
            Length over_production_length,
            Length slack)
    {
        number_of_nodes_++;
        if (number_of_nodes_ > maximum_number_of_nodes_) {
            // The prefix is kept.
            interrupted_ = true;
            return true;
        }
        BinPos multiplicity = multiplicities_[pattern_pos];
        Length waste_min = (std::max)((Length)0, remaining_length - lengths_max_[pos]);
        if ((Length)multiplicity * waste_min + over_production_length > slack)
            return false;
        if (pos == instance_.number_of_item_types()) {
            // A pattern contains at least one item.
            if (remaining_length == instance_.bin_type(0).length)
                return false;
            Length loss = (Length)multiplicity * remaining_length
                + over_production_length;
            return search_pattern(pattern_pos + 1, slack - loss);
        }

        ItemTypeId item_type_id = item_type_ids_[pos];
        const ItemType& item_type = instance_.item_type(item_type_id);
        ItemPos copies_max = (std::min)(
                copies_max_[pos],
                (ItemPos)(remaining_length / item_type.length));
        ItemPos copies_min_remaining = (std::max)(
                (ItemPos)0,
                item_type.copies_min - produced_[item_type_id]);
        for (ItemPos copies = copies_max; copies >= 0; --copies) {
            ItemPos produced = (ItemPos)(copies * multiplicity);
            Length over_production = (Length)(std::max)(
                    (ItemPos)0,
                    produced - copies_min_remaining) * item_type.length;
            produced_[item_type_id] += produced;
            bool result = search_content(
                    pattern_pos,
                    pos + 1,
                    remaining_length - (Length)copies * item_type.length,
                    over_production_length + over_production,
                    slack);
            produced_[item_type_id] -= produced;
            if (result)
                return true;
        }
        return false;
    }

    /** Instance. */
    const Instance& instance_;

    /** Maximum number of nodes of a search. */
    Counter maximum_number_of_nodes_;

    /** Item types sorted by decreasing length. */
    std::vector<ItemTypeId> item_type_ids_;

    /** Length of the minimum numbers of copies of the item types. */
    Length copies_min_length_ = 0;

    /** Results of the prefixes already checked. */
    std::map<std::pair<BinPos, std::vector<BinPos>>, bool> cache_;

    /*
     * Search state.
     */

    /** Multiplicities of the prefix. */
    std::vector<BinPos> multiplicities_;

    /** Numbers of copies produced by the patterns of the prefix. */
    std::vector<ItemPos> produced_;

    /** Maximum numbers of copies in the current pattern. */
    std::vector<ItemPos> copies_max_;

    /** Largest length of the item types from a position on. */
    std::vector<Length> lengths_max_;

    /** Number of nodes of the current search. */
    Counter number_of_nodes_ = 0;

    /** 'true' iff the current search has been interrupted. */
    bool interrupted_ = false;

};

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
        // Most of the integer linear programs are infeasible: the primal
        // heuristics and the presolve only slow down the proofs of
        // infeasibility, which are found at the root node.
        highs.setOptionValue("presolve", "off");
        highs.setOptionValue("mip_heuristic_effort", 0.0);
        highs.setOptionValue("mip_heuristic_run_feasibility_jump", false);
        highs.setOptionValue("mip_heuristic_run_rins", false);
        highs.setOptionValue("mip_heuristic_run_rens", false);
        highs.setOptionValue("mip_heuristic_run_root_reduced_cost", false);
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
 * been interrupted by the callback. The vectors starting with a prefix for
 * which 'prefix_callback' returns 'false' are skipped.
 */
bool enumerate_multiplicities(
        BinPos number_of_bins,
        BinPos number_of_patterns,
        std::vector<BinPos>& multiplicities,
        const std::function<bool(const std::vector<BinPos>&)>& prefix_callback,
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
        bool result = true;
        if (prefix_callback(multiplicities)) {
            result = enumerate_multiplicities(
                    number_of_bins - multiplicity,
                    number_of_patterns,
                    multiplicities,
                    prefix_callback,
                    callback);
        }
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
    std::vector<Length> pattern_lengths;
    ItemPos number_of_items_max = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = instance.item_type(item_type_id);
        length_min += (double)item_type.copies_min * item_type.length;
        weight_min += (double)item_type.copies_min * item_type.weight;
        if (item_type.copies_min > 0)
            pattern_lengths.push_back(item_type.length);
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
    // Each item type with a positive minimum number of copies is in at least
    // one pattern: the number of bins needed to pack one copy of each of them
    // is a lower bound on the number of patterns.
    BinPos number_of_patterns_lower_bound = (std::max)(
            (BinPos)1,
            bin_packing_lower_bound_l2(pattern_lengths, bin_type.length));
    // Each bin contains at least one item.
    BinPos number_of_bins_upper_bound = (std::min)(
            bin_type.copies,
            (BinPos)number_of_items_max);

    // Pairs (number of bins, number of patterns) by increasing cost. The pairs
    // with more than 'maximum_number_of_patterns' patterns are skipped: once
    // the first of them is reached, the smaller pairs aren't all proven
    // infeasible anymore, so the bound isn't updated anymore, and the
    // solutions found afterwards aren't proven optimal.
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
    PrefixCheck prefix_check(
            instance,
            parameters.prefix_check_maximum_number_of_nodes);
    std::vector<std::pair<double, std::vector<BinPos>>> candidates;
    bool pairs_skipped = false;
    while (!queue.empty()) {
        if (parameters.timer.needs_to_end())
            break;
        Profit cost = std::get<0>(queue.top());
        BinPos number_of_bins = std::get<1>(queue.top());
        BinPos number_of_patterns = std::get<2>(queue.top());
        queue.pop();

        // All the pairs of smaller cost are infeasible.
        if (!pairs_skipped) {
            std::stringstream ss;
            ss << "bins " << number_of_bins
                << " patterns " << number_of_patterns;
            algorithm_formatter.update_cutting_cost_bound(cost, ss.str());
            if (output.is_proven_optimal())
                break;
        }

        if (parameters.maximum_number_of_patterns >= 0
                && number_of_patterns > parameters.maximum_number_of_patterns) {
            // The pair is skipped, and the pairs with more bins or more
            // patterns aren't generated from it. The pairs with at most
            // 'maximum_number_of_patterns' patterns are still generated from
            // the pairs with fewer bins.
            pairs_skipped = true;
            output.maximum_number_of_patterns_reached = true;
            continue;
        }
        add_pair(number_of_bins + 1, number_of_patterns);
        add_pair(number_of_bins, number_of_patterns + 1);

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
                [&parameters, &output, &prefix_check, number_of_bins](
                    const std::vector<BinPos>& multiplicities)
                {
                    if ((BinPos)multiplicities.size() > parameters.prefix_check_maximum_length)
                        return true;
                    return prefix_check(number_of_bins, multiplicities, output);
                },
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
            && !pairs_skipped
            && !parameters.timer.needs_to_end()
            && !output.solution_pool.best().feasible()) {
        algorithm_formatter.update_is_proven_infeasible("");
    }

    algorithm_formatter.end();
    return output;
}
