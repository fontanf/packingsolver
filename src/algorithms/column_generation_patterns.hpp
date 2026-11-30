/**
 * Column generation algorithm with pattern costs
 *
 * Algorithm for the 'VariableSizedBinPackingCuttingCost' objective: the
 * variable-sized bin packing problem in which each pattern (a bin with its
 * items, cut a given number of times) has a cost, the pattern cost of its bin
 * type (a setup cost).
 *
 * Input:
 * - m bin types with lower bounds lₜ, upper bounds uₜ, costs cₜ and pattern
 *   costs sₜ
 * - n item types with qᵢ copies
 * Problem:
 * - pack all items in a subset of the bins.
 * Objective:
 * - minimize the sum of the cost of the bins used and of the cost of the
 *   patterns.
 *
 * Unlike the column generation of 'column_generation.hpp', in which a column
 * is a pattern used any number of times (so the number of patterns of a
 * solution can't be expressed linearly), a column is a pattern with a given
 * multiplicity (Vanderbeck, 2000, "Exact algorithm for minimising the number
 * of setups in the one-dimensional cutting stock problem"):
 *
 * Variables:
 * - zₜᵏ ∈ ℕ, the number of times the pattern k of bin type t is selected,
 *   each time with its multiplicity mₜᵏ (the number of bins cut with it). The
 *   pattern contains aᵢₜᵏ copies of item type i.
 *
 * Program:
 *
 * min ∑ₜ ∑ₖ (mₜᵏ cₜ + sₜ) zₜᵏ
 *
 * lₜ <= ∑ₖ mₜᵏ zₜᵏ <= uₜ               for all bin types t
 *                                                         Dual variables: πₜ
 *
 * qᵢ <= ∑ₜ ∑ₖ mₜᵏ aᵢₜᵏ zₜᵏ <= qᵢ        for all item types i
 *                                                         Dual variables: πᵢ
 *
 * The pattern cost is in the cost of each column: no big-M constraint links
 * the patterns to their use. Each column (pattern, multiplicity) is a
 * different bin of the solution (see 'Solution::number_of_different_bins').
 *
 * A column never contains more copies of an item type than the number of
 * copies of the item type: mₜᵏ aᵢₜᵏ <= qᵢ.
 *
 * The reduced cost of a column is:
 * rc(zₜᵏ) = sₜ + mₜᵏ (cₜ - πₜ - ∑ᵢ aᵢₜᵏ πᵢ)
 *
 * Therefore, for a given bin type t and a given multiplicity m, the pricing
 * problem is a knapsack problem with items with profit πᵢ and at most
 * ⌊qᵢ / m⌋ copies of item type i. The multiplicities with the same bounds on
 * the copies of the items have the same knapsack problem; for a given
 * pattern, the reduced cost is linear in the multiplicity, so only the
 * smallest or the largest multiplicity of such an interval is useful. The
 * knapsack problems are solved for increasing multiplicities: their optimal
 * values can only decrease, which bounds the reduced costs of the following
 * multiplicities.
 *
 * The algorithm is generic: it relies on the problem type of the instance to
 * solve the knapsack problems, through 'pricing_function'. It requires bin
 * types without fixed items (see 'column_generation_patterns_applies').
 */

#pragma once

#include "algorithms/column_generation.hpp"

#include <sstream>
#include <map>
#include <set>
#include <tuple>

namespace packingsolver
{

/**
 * Data of a column of 'column_generation_patterns': the pattern, a solution
 * with a single bin with a single copy, and its multiplicity.
 */
/**
 * Key of a pattern: its bin type and the number of copies of each item type
 * in it.
 */
using PatternKey = std::pair<BinTypeId, std::vector<ItemPos>>;

template <typename Solution>
struct PatternColumnExtra
{
    /** Pattern: a solution with a single bin with a single copy. */
    Solution pattern;

    /** Multiplicity of the pattern. */
    BinPos multiplicity;

    /** Key of the pattern. */
    PatternKey key;

    /**
     * 'true' iff the column is an extension column: additional copies of a
     * pattern whose setup is already paid by a fixed column, in the subtree
     * of a node of the limited discrepancy search (see
     * 'ColumnGenerationPatternsPricingSolver::limited_discrepancy_search_branches').
     * Its cost is the cost of a bin, and its value is an integer number of
     * copies.
     */
    bool extension = false;
};

/**
 * Branching decision of the limited discrepancy search (see
 * 'ColumnGenerationPatternsPricingSolver::limited_discrepancy_search_branches'):
 * at most 'maximum_number_of_copies' copies of the pattern 'key' in total.
 */
struct PatternMaximumNumberOfCopies
{
    PatternKey key;

    BinPos maximum_number_of_copies;
};

/** Tie-break of the branching of 'column_generation_patterns'. */
enum class PatternBranchingTieBreak
{
    /** Largest fractional part of the number of copies. */
    FractionalPart,

    /** Smallest part of the setup of the pattern paid by the relaxation. */
    SetupPaid,
};

/**
 * Cuts of 'column_generation_patterns' whose coefficient on a column only
 * depends on the multiplicity m of the column (so the pricing problems remain
 * knapsack problems; see 'multiplicity_cut_coefficient'):
 * - 'NumberOfPatterns': sum_{m <= threshold} z >= rhs (Alves, Macedo and
 *   Valério de Carvalho, 2009, (38)-(39)): the item types whose maximum
 *   number of copies ('copies') is at most 'threshold' only appear in columns
 *   of multiplicity at most 'threshold' (m a_i <= copies_i), and each of them
 *   with a positive minimum number of copies ('copies_min') appears in at
 *   least one column; so these columns contain at least one copy of each of
 *   them.
 * - 'NumberOfBins': sum_{m <= threshold} m z >= rhs (same reference, (37)):
 *   the bins of these columns contain the minimum number of copies of these
 *   item types.
 *
 * With 'copies_min < copies' (over-production allowed), the quantities which
 * must be packed come from 'copies_min', and the multiplicity thresholds from
 * 'copies'.
 * - 'BinsRounding': sum (ceil(alpha (m - offset) / k) - 1) z <= alpha - 1
 *   (Vanderbeck, 2000, (22) with offset 0; Alves and Valério de Carvalho,
 *   2008, combined row with offset 1): Chvátal-Gomory rounding of
 *   sum (m - offset) z <= k, where k is an upper bound on the number of bins
 *   (offset 0) or on the number of bins minus the number of patterns
 *   (offset 1) of a solution better than the best solution found.
 * - 'Frequency': sum_{m >= threshold} z <= rhs, with rhs = floor(k /
 *   threshold), where k is an upper bound on the number of bins of a solution
 *   better than the best solution found (Martin, Yanasse and Salles-Neto,
 *   2022, Theorem 1).
 *
 * The cuts of the last two families are only satisfied by the solutions
 * better than the best solution found when they are generated, which is
 * enough for a bound: a relaxation which can't be better than the best
 * solution proves it optimal.
 */
enum class MultiplicityCutType
{
    NumberOfPatterns,
    NumberOfBins,
    BinsRounding,
    Frequency,
};

struct MultiplicityCutExtra
{
    MultiplicityCutType type;

    /** Threshold on the multiplicity ('NumberOfPatterns', 'NumberOfBins', 'Frequency'). */
    BinPos threshold = 0;

    /** Rounding factor ('BinsRounding'). */
    BinPos alpha = 0;

    /** Right-hand side before rounding ('BinsRounding'). */
    BinPos k = 0;

    /** Offset subtracted from the multiplicity ('BinsRounding'). */
    BinPos offset = 0;
};

/** Get the coefficient of a column of multiplicity 'multiplicity' in a cut. */
inline Value multiplicity_cut_coefficient(
        const MultiplicityCutExtra& extra,
        BinPos multiplicity)
{
    switch (extra.type) {
    case MultiplicityCutType::NumberOfPatterns:
        return (multiplicity <= extra.threshold)? 1: 0;
    case MultiplicityCutType::NumberOfBins:
        return (multiplicity <= extra.threshold)? multiplicity: 0;
    case MultiplicityCutType::BinsRounding: {
        // ceil(alpha (m - offset) / k) - 1, with integers.
        BinPos numerator = extra.alpha * (multiplicity - extra.offset);
        if (numerator <= 0)
            return 0;
        return (numerator + extra.k - 1) / extra.k - 1;
    } case MultiplicityCutType::Frequency:
        return (multiplicity >= extra.threshold)? 1: 0;
    }
    return 0;
}

/**
 * Get the coefficient of a column in a cut.
 *
 * An extension column (see 'PatternColumnExtra::extension') is a bin of a
 * pattern counted by another column: it counts in the number of bins
 * ('NumberOfBins'), and not in the number of patterns ('NumberOfPatterns'),
 * nor in the cuts derived from an upper bound on the number of bins, in which
 * its coefficient, ceil(alpha / k) - 1 for 'BinsRounding', is 0.
 */
template <typename Solution>
Value column_cut_coefficient(
        const MultiplicityCutExtra& cut_extra,
        const PatternColumnExtra<Solution>& column_extra)
{
    if (column_extra.extension)
        return (cut_extra.type == MultiplicityCutType::NumberOfBins)? 1: 0;
    return multiplicity_cut_coefficient(cut_extra, column_extra.multiplicity);
}

/**
 * Return 'true' iff 'column_generation_patterns' applies to an instance: its
 * objective is 'VariableSizedBinPackingCuttingCost' and its bin types have no
 * fixed items.
 */
template <typename Instance>
bool column_generation_patterns_applies(const Instance& instance)
{
    if (instance.objective() != Objective::VariableSizedBinPackingCuttingCost)
        return false;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        if (!instance.bin_type(bin_type_id).fixed_items.empty())
            return false;
    }
    return true;
}

/**
 * Get the factor by which the costs of an instance are divided in the
 * model of 'column_generation_patterns', so that they are close to 1.
 */
template <typename Instance>
double column_generation_patterns_multiplier(const Instance& instance)
{
    Profit largest_cost = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const auto& bin_type = instance.bin_type(bin_type_id);
        largest_cost = (std::max)(largest_cost, bin_type.cost);
        largest_cost = (std::max)(largest_cost, bin_type.pattern_cost);
    }
    return largest_power_of_two_lesser_or_equal(largest_cost);
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
class ColumnGenerationPatternsPricingSolver: public columngenerationsolver::PricingSolver
{

public:

    ColumnGenerationPatternsPricingSolver(
            const Instance& instance,
            const Output& output,
            const ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, Output>& pricing_function,
            bool pattern_branching = true,
            PatternBranchingTieBreak tie_break = PatternBranchingTieBreak::FractionalPart,
            bool bins_mode = false):
        instance_(instance),
        output_(output),
        pricing_function_(pricing_function),
        multiplier_(column_generation_patterns_multiplier(instance)),
        pattern_branching_(pattern_branching),
        tie_break_(tie_break),
        bins_mode_(bins_mode)
    {
        compute_lower_bounds();
    }

    virtual PricingOutput solve_pricing(
            bool solve_feasibility,
            const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
            const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions,
            const std::unordered_set<std::shared_ptr<const Column>>& tabu,
            const std::vector<Value>& duals,
            const std::vector<std::pair<std::shared_ptr<const Cut>, Value>>& cut_duals,
            PricingType pricing_type,
            Value overcost_goal) override;

    /**
     * Set a lower bound on the number of bins of a solution, if it is better
     * than the one computed from the space of the items (see
     * 'compute_lower_bounds'): it is used by the 'NumberOfBins' cut over all
     * the item types and by 'round_cutting_cost_bound'.
     */
    void set_number_of_bins_lower_bound(BinPos number_of_bins)
    {
        if (number_of_bins <= number_of_bins_lower_bound_)
            return;
        number_of_bins_lower_bound_ = number_of_bins;
        if (!threshold_lower_bounds_.empty()) {
            std::get<2>(threshold_lower_bounds_.back()) = (std::max)(
                    std::get<2>(threshold_lower_bounds_.back()),
                    number_of_bins);
        }
    }

    /**
     * Round a bound on the cutting cost up to the smallest cutting cost a
     * solution can have above it.
     *
     * With a single bin type, the cutting cost of a solution is
     * 'c n + s k', where 'c' is the cost of a bin, 's' the pattern cost, 'n'
     * the number of bins and 'k' the number of patterns, which are integers
     * at least the lower bounds of 'compute_lower_bounds'. With several bin
     * types, the bound is returned unchanged.
     */
    Profit round_cutting_cost_bound(Profit bound) const;

    /**
     * Columns which can't be used at a node of the limited discrepancy search:
     * - the extension columns of a pattern which isn't fixed;
     * - the columns of a pattern whose setup is already paid by a fixed
     *   column (its extension columns are used instead);
     * - the columns which exceed the maximum number of copies of their
     *   pattern (see 'PatternMaximumNumberOfCopies').
     */
    virtual std::vector<std::shared_ptr<const Column>> infeasible_columns(
            const std::vector<std::shared_ptr<const Column>>& columns,
            const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
            const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions) const override;

    /**
     * Branches of a node of the limited discrepancy search.
     *
     * A column of the relaxation is a pattern with a multiplicity; several
     * columns may correspond to the same pattern. The decision is the number
     * of copies of a pattern: for each pattern, 'x' is the number of copies
     * of the pattern in the relaxation, besides the ones of the fixed
     * columns. The pattern with the largest 'floor(x)' is chosen (ties
     * broken according to 'PatternBranchingTieBreak'), and:
     * - branch 0: 'floor(x)' more copies of the pattern are fixed: a column
     *   with multiplicity 'floor(x)' if its setup isn't paid yet, otherwise
     *   an extension column. Further copies can still be added through
     *   extension columns, at the cost of a bin only;
     * - branch 1: at most 'floor(x) - 1' more copies of the pattern.
     * If 'x < 1' for every pattern, the pattern with the largest 'x' is
     * chosen, with 1 instead of 'floor(x)'.
     */
    virtual std::vector<columngenerationsolver::LimitedDiscrepancySearchBranch> limited_discrepancy_search_branches(
            const columngenerationsolver::Solution& relaxation_solution,
            const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
            const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions) override;

    /** Separate the cuts (see 'MultiplicityCutType'). */
    virtual std::vector<std::shared_ptr<const Cut>> separate_cuts(
            const columngenerationsolver::Solution& solution) override;

    /** Coefficient of a column in a cut (see 'multiplicity_cut_coefficient'). */
    virtual Value coefficient(
            const Cut& cut,
            const Column& column) const override;

private:

    /**
     * Compute the lower bounds of the cuts which are satisfied by all the
     * solutions ('NumberOfPatterns' and 'NumberOfBins').
     */
    void compute_lower_bounds();

    /**
     * Upper bound on the number of bins of a solution better than the best
     * solution found so far, or -1 if there is no such solution yet.
     */
    BinPos maximum_number_of_bins() const;

    /**
     * Lower bound on the number of patterns of a solution: the number of bins
     * needed to pack a copy of each item type.
     */
    BinPos number_of_patterns_lower_bound_ = 0;

    /**
     * Lower bound on the number of bins of a solution: the number of bins
     * needed to pack the space of all the items.
     */
    BinPos number_of_bins_lower_bound_ = 0;

    /**
     * For each distinct demand 'threshold' of the item types, the lower bounds
     * of the 'NumberOfPatterns' and 'NumberOfBins' cuts.
     */
    std::vector<std::tuple<BinPos, BinPos, BinPos>> threshold_lower_bounds_;

    /**
     * Upper bound on the number of columns of a solution at least as good as
     * the best solution found so far: each column contains at least one item
     * and one bin, and costs at least the cost of a bin plus the cost of a
     * pattern.
     */
    double maximum_number_of_columns() const;

    /** Build a column from the solution of a knapsack problem. */
    std::shared_ptr<const Column> build_column(
            const Solution& kp_solution,
            BinTypeId bin_type_id,
            const std::vector<ItemTypeId>& kp2orig,
            BinPos multiplicity) const;

    /**
     * Build a column from a pattern (a solution with a single bin with a
     * single copy): a column of multiplicity 'multiplicity', or an extension
     * column (see 'PatternColumnExtra::extension').
     */
    std::shared_ptr<const Column> build_column_from_pattern(
            const Solution& pattern,
            BinPos multiplicity,
            bool extension) const;

    /** Compute the key of a pattern. */
    PatternKey pattern_key(const Solution& pattern) const;

    /**
     * Information on the patterns of the fixed columns and of the branching
     * decisions of a node.
     */
    struct NodePatterns
    {
        /** Number of copies of each pattern in the fixed columns. */
        std::map<PatternKey, BinPos> fixed_copies;

        /** Patterns whose setup is paid by a fixed column. */
        std::set<PatternKey> fixed_setups;

        /** Maximum number of copies of each pattern. */
        std::map<PatternKey, BinPos> maximum_copies;

        /** Fixed columns. */
        std::set<const Column*> fixed_columns;

        /** A pattern of each key whose setup is paid by a fixed column. */
        std::map<PatternKey, const Solution*> fixed_patterns;
    };

    /** Compute the 'NodePatterns' of a node. */
    NodePatterns node_patterns(
            const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
            const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions) const;

    /**
     * Return 'true' iff a column of the pattern 'key' adding 'copies' copies
     * respects the maximum number of copies of the pattern.
     */
    bool respects_maximum_copies(
            const NodePatterns& patterns,
            const PatternKey& key,
            BinPos copies) const;

    /**
     * Branch on the number of copies of the patterns (see
     * 'limited_discrepancy_search_branches').
     */
    bool pattern_branching_;

    /** Tie-break of the branching. */
    PatternBranchingTieBreak tie_break_;

    /**
     * Bins mode: the cost of a column is its number of bins, without pattern
     * cost and without cut, so the linear relaxation is the one of the
     * cutting stock problem minimizing the number of bins (see
     * 'column_generation_patterns').
     */
    bool bins_mode_ = false;

    /** Cost of a bin of a bin type in the model. */
    template <typename BinType>
    Value model_bin_cost(const BinType& bin_type) const
    {
        return (bins_mode_)? 1.0: bin_type.cost / multiplier_;
    }

    /** Pattern cost of a bin type in the model. */
    template <typename BinType>
    Value model_pattern_cost(const BinType& bin_type) const
    {
        return (bins_mode_)? 0.0: bin_type.pattern_cost / multiplier_;
    }

    /**
     * Extension column of each pattern (see 'extension_column').
     */
    std::map<PatternKey, std::shared_ptr<const Column>> extension_columns_;

    /**
     * Get the extension column of a pattern, built the first time.
     *
     * There is a single extension column per pattern: the column pool of
     * the column generation identifies the columns by their content, so a
     * second column with the same content would be discarded. Like the other
     * columns, it is fixed cumulatively (a fixed column can still take a
     * larger value in the relaxation), which is how further copies of a
     * fixed pattern are added.
     */
    std::shared_ptr<const Column> extension_column(const Solution& pattern);

    /** Instance. */
    const Instance& instance_;

    /** Output, for the best solution found so far. */
    const Output& output_;

    /** Function solving the knapsack problems. */
    ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, Output> pricing_function_;

    /** See 'column_generation_patterns_multiplier'. */
    double multiplier_;

};

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
void ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::compute_lower_bounds()
{
    double largest_bin_space = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        largest_bin_space = (std::max)(
                largest_bin_space,
                (double)instance_.bin_type(bin_type_id).space());
    }
    if (largest_bin_space <= 0)
        return;

    // Item types with a positive minimum number of copies, by increasing
    // maximum number of copies.
    std::vector<ItemTypeId> item_type_ids;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        if (instance_.item_type(item_type_id).copies_min > 0)
            item_type_ids.push_back(item_type_id);
    }
    std::sort(
            item_type_ids.begin(),
            item_type_ids.end(),
            [this](ItemTypeId item_type_id_1, ItemTypeId item_type_id_2)
            {
                return instance_.item_type(item_type_id_1).copies
                    < instance_.item_type(item_type_id_2).copies;
            });

    // Lower bounds for each distinct maximum number of copies, from the space
    // of the item types whose maximum number of copies is at most this
    // number: a copy of each of them, and their minimum number of copies.
    double space = 0;
    double total_space = 0;
    for (ItemPos pos = 0; pos < (ItemPos)item_type_ids.size(); ++pos) {
        const auto& item_type = instance_.item_type(item_type_ids[pos]);
        space += (double)item_type.space();
        total_space += (double)item_type.copies_min * (double)item_type.space();
        if (pos + 1 < (ItemPos)item_type_ids.size()
                && instance_.item_type(item_type_ids[pos + 1]).copies == item_type.copies) {
            continue;
        }
        BinPos patterns = (BinPos)std::ceil(space / largest_bin_space - 1e-9);
        BinPos bins = (BinPos)std::ceil(total_space / largest_bin_space - 1e-9);
        threshold_lower_bounds_.push_back({item_type.copies, patterns, bins});
    }
    if (!threshold_lower_bounds_.empty())
        number_of_patterns_lower_bound_ = std::get<1>(threshold_lower_bounds_.back());
    if (!threshold_lower_bounds_.empty())
        number_of_bins_lower_bound_ = std::get<2>(threshold_lower_bounds_.back());
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
Profit ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::round_cutting_cost_bound(
        Profit bound) const
{
    if (instance_.number_of_bin_types() != 1 || !std::isfinite(bound))
        return bound;
    const auto& bin_type = instance_.bin_type(0);
    Profit bin_cost = bin_type.cost;
    Profit pattern_cost = bin_type.pattern_cost;
    if (!(bin_cost > 0))
        return bound;
    // Tolerance on the bound, relative to its magnitude.
    Profit tolerance = 1e-9 * (std::max)((Profit)1.0, std::abs(bound));
    Profit rounded_bound = std::numeric_limits<Profit>::infinity();
    for (BinPos number_of_bins = number_of_bins_lower_bound_;;
            ++number_of_bins) {
        Profit bins_cost = number_of_bins * bin_cost;
        BinPos number_of_patterns = number_of_patterns_lower_bound_;
        if (pattern_cost > 0) {
            number_of_patterns = (std::max)(
                    number_of_patterns,
                    (BinPos)std::ceil((bound - tolerance - bins_cost) / pattern_cost));
        }
        rounded_bound = (std::min)(
                rounded_bound,
                bins_cost + number_of_patterns * pattern_cost);
        // With more bins, the cost is at least the cost of the bins.
        if (bins_cost + number_of_patterns_lower_bound_ * pattern_cost >= rounded_bound)
            break;
    }
    return (std::max)(bound, rounded_bound);
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
BinPos ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::maximum_number_of_bins() const
{
    if (!output_.solution_pool.best().feasible())
        return -1;
    Profit smallest_bin_cost = std::numeric_limits<Profit>::infinity();
    Profit smallest_pattern_cost = std::numeric_limits<Profit>::infinity();
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const auto& bin_type = instance_.bin_type(bin_type_id);
        smallest_bin_cost = (std::min)(smallest_bin_cost, bin_type.cost);
        smallest_pattern_cost = (std::min)(smallest_pattern_cost, bin_type.pattern_cost);
    }
    if (!(smallest_bin_cost > 0))
        return -1;
    // A solution better than the best one: the cost of its bins is at most
    // the cost of the best solution minus the cost of its patterns.
    double maximum_bins_cost = output_.solution_pool.best().cutting_cost()
        - smallest_pattern_cost * number_of_patterns_lower_bound_;
    BinPos maximum_number_of_bins = (BinPos)std::floor(
            maximum_bins_cost / smallest_bin_cost + 1e-9);
    // Each bin contains at least one item.
    maximum_number_of_bins = (std::min)(
            maximum_number_of_bins,
            (BinPos)instance_.number_of_items());
    return maximum_number_of_bins;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
Value ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::coefficient(
        const Cut& cut,
        const Column& column) const
{
    const MultiplicityCutExtra& cut_extra
        = *std::static_pointer_cast<const MultiplicityCutExtra>(cut.extra);
    const PatternColumnExtra<Solution>& column_extra
        = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(column.extra);
    return column_cut_coefficient(cut_extra, column_extra);
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::vector<columngenerationsolver::LimitedDiscrepancySearchBranch> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::limited_discrepancy_search_branches(
        const columngenerationsolver::Solution& relaxation_solution,
        const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
        const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions)
{
    if (!pattern_branching_)
        return {};

    NodePatterns patterns = node_patterns(fixed_columns, branching_decisions);

    // For each pattern, the number of copies in the relaxation besides the
    // fixed columns, and the part of its setup paid by the relaxation.
    struct PatternValue
    {
        const Solution* pattern = nullptr;
        Value copies = 0;
        Value setup_paid = 0;
    };
    std::map<PatternKey, PatternValue> values;
    for (const auto& p: relaxation_solution.columns()) {
        if (patterns.fixed_columns.count(p.first.get()))
            continue;
        if (p.second <= 1e-9)
            continue;
        const PatternColumnExtra<Solution>& extra
            = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(p.first->extra);
        PatternValue& value = values[extra.key];
        value.pattern = &extra.pattern;
        value.copies += p.second * extra.multiplicity;
        if (!extra.extension)
            value.setup_paid += p.second;
    }
    if (values.empty())
        return {};

    // Pattern with the largest 'floor(copies)'.
    const PatternKey* key_best = nullptr;
    const PatternValue* value_best = nullptr;
    BinPos copies_best = -1;
    for (const auto& p: values) {
        const PatternValue& value = p.second;
        BinPos copies = (BinPos)std::floor(value.copies + 1e-6);
        bool better = false;
        if (key_best == nullptr || copies > copies_best) {
            better = true;
        } else if (copies == copies_best) {
            if (copies == 0) {
                // No pattern with a copy: the largest number of copies.
                better = (value.copies > value_best->copies);
            } else if (tie_break_ == PatternBranchingTieBreak::FractionalPart) {
                better = (value.copies - copies > value_best->copies - copies_best);
            } else {
                better = (value.setup_paid < value_best->setup_paid);
            }
        }
        if (better) {
            key_best = &p.first;
            value_best = &value;
            copies_best = copies;
        }
    }
    // No pattern with a copy: round up.
    BinPos copies = (std::max)(copies_best, (BinPos)1);

    auto it_fixed = patterns.fixed_copies.find(*key_best);
    BinPos fixed_copies = (it_fixed == patterns.fixed_copies.end())? 0: it_fixed->second;

    std::vector<columngenerationsolver::LimitedDiscrepancySearchBranch> branches(2);

    // Branch 0: 'copies' more copies of the pattern: a column with
    // multiplicity 'copies' if its setup isn't paid yet, otherwise its
    // extension column, fixed cumulatively.
    if (patterns.fixed_setups.count(*key_best)) {
        std::shared_ptr<const Column> column = extension_column(*value_best->pattern);
        Value fixed_value = 0;
        for (const auto& p: fixed_columns)
            if (p.first.get() == column.get())
                fixed_value = p.second;
        branches[0].fixed_columns.push_back({column, fixed_value + copies});
    } else {
        branches[0].fixed_columns.push_back({
                build_column_from_pattern(*value_best->pattern, copies, false),
                1});
    }
    branches[0].discrepancy_2 = (std::max)((Value)0, copies - value_best->copies);

    // Branch 1: at most 'copies - 1' more copies of the pattern.
    auto decision = std::make_shared<columngenerationsolver::BranchingDecision>();
    decision->name = "pattern_maximum_number_of_copies";
    decision->extra = std::shared_ptr<void>(new PatternMaximumNumberOfCopies{
            *key_best,
            fixed_copies + copies - 1});
    branches[1].branching_decisions.push_back(decision);
    branches[1].discrepancy_2 = value_best->copies - (copies - 1);

    return branches;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::vector<std::shared_ptr<const Cut>> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::separate_cuts(
        const columngenerationsolver::Solution& solution)
{
    // No cut in bins mode.
    if (bins_mode_)
        return {};

    // Value of the relaxation solution for each multiplicity of the columns
    // which aren't extension columns, and total value of the extension
    // columns (see 'column_cut_coefficient').
    std::map<BinPos, Value> values;
    Value extension_value = 0;
    for (const auto& p: solution.columns()) {
        if (p.second <= 1e-9)
            continue;
        const PatternColumnExtra<Solution>& extra
            = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(p.first->extra);
        if (extra.extension) {
            extension_value += p.second;
        } else {
            values[extra.multiplicity] += p.second;
        }
    }
    auto lhs = [&values, extension_value](const MultiplicityCutExtra& extra)
    {
        Value value = 0;
        for (const auto& p: values)
            value += multiplicity_cut_coefficient(extra, p.first) * p.second;
        if (extra.type == MultiplicityCutType::NumberOfBins)
            value += extension_value;
        return value;
    };

    const Value tolerance = 1e-4;
    std::vector<std::shared_ptr<const Cut>> cuts;
    auto add_cut = [&cuts](
            const std::string& name,
            const MultiplicityCutExtra& extra,
            Value lower_bound,
            Value upper_bound)
    {
        Cut cut;
        cut.name = name;
        cut.lower_bound = lower_bound;
        cut.upper_bound = upper_bound;
        cut.extra = std::shared_ptr<void>(new MultiplicityCutExtra(extra));
        cuts.push_back(std::shared_ptr<const Cut>(new Cut(cut)));
    };

    // Cuts satisfied by all the solutions: the most violated of each family.
    {
        Value violation_best_patterns = tolerance;
        Value violation_best_bins = tolerance;
        MultiplicityCutExtra cut_best_patterns;
        MultiplicityCutExtra cut_best_bins;
        BinPos rhs_best_patterns = 0;
        BinPos rhs_best_bins = 0;
        for (const auto& threshold_lower_bounds: threshold_lower_bounds_) {
            MultiplicityCutExtra extra_patterns;
            extra_patterns.type = MultiplicityCutType::NumberOfPatterns;
            extra_patterns.threshold = std::get<0>(threshold_lower_bounds);
            Value violation = std::get<1>(threshold_lower_bounds) - lhs(extra_patterns);
            if (violation > violation_best_patterns) {
                violation_best_patterns = violation;
                cut_best_patterns = extra_patterns;
                rhs_best_patterns = std::get<1>(threshold_lower_bounds);
            }
            MultiplicityCutExtra extra_bins;
            extra_bins.type = MultiplicityCutType::NumberOfBins;
            extra_bins.threshold = std::get<0>(threshold_lower_bounds);
            violation = std::get<2>(threshold_lower_bounds) - lhs(extra_bins);
            if (violation > violation_best_bins) {
                violation_best_bins = violation;
                cut_best_bins = extra_bins;
                rhs_best_bins = std::get<2>(threshold_lower_bounds);
            }
        }
        if (violation_best_patterns > tolerance) {
            add_cut("number_of_patterns", cut_best_patterns,
                    rhs_best_patterns, std::numeric_limits<Value>::infinity());
        }
        if (violation_best_bins > tolerance) {
            add_cut("number_of_bins", cut_best_bins,
                    rhs_best_bins, std::numeric_limits<Value>::infinity());
        }
    }

    // Cuts satisfied by the solutions better than the best solution found.
    BinPos k = maximum_number_of_bins();
    if (k >= 2) {
        // Rounding of the number of bins (offset 0) and of the number of bins
        // minus the number of patterns (offset 1).
        for (BinPos offset = 0; offset <= 1; ++offset) {
            BinPos k_offset = (offset == 0)? k: k - number_of_patterns_lower_bound_;
            if (k_offset < 2)
                continue;
            Value violation_best = tolerance;
            MultiplicityCutExtra cut_best;
            for (BinPos alpha = 2; alpha <= k_offset; ++alpha) {
                MultiplicityCutExtra extra;
                extra.type = MultiplicityCutType::BinsRounding;
                extra.alpha = alpha;
                extra.k = k_offset;
                extra.offset = offset;
                Value violation = lhs(extra) - (alpha - 1);
                if (violation > violation_best) {
                    violation_best = violation;
                    cut_best = extra;
                }
            }
            if (violation_best > tolerance) {
                add_cut("bins_rounding", cut_best,
                        -std::numeric_limits<Value>::infinity(), cut_best.alpha - 1);
            }
        }

        // Frequency.
        Value violation_best = tolerance;
        MultiplicityCutExtra cut_best;
        BinPos rhs_best = 0;
        for (const auto& p: values) {
            BinPos threshold = p.first;
            if (threshold < 2)
                continue;
            MultiplicityCutExtra extra;
            extra.type = MultiplicityCutType::Frequency;
            extra.threshold = threshold;
            BinPos rhs = k / threshold;
            Value violation = lhs(extra) - rhs;
            if (violation > violation_best) {
                violation_best = violation;
                cut_best = extra;
                rhs_best = rhs;
            }
        }
        if (violation_best > tolerance) {
            add_cut("frequency", cut_best,
                    -std::numeric_limits<Value>::infinity(), rhs_best);
        }
    }

    return cuts;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
double ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::maximum_number_of_columns() const
{
    double maximum_number_of_columns = (std::min)(
            (double)instance_.number_of_items(),
            (double)instance_.number_of_bins());
    if (!bins_mode_ && output_.solution_pool.best().feasible()) {
        Profit smallest_column_cost = std::numeric_limits<Profit>::infinity();
        for (BinTypeId bin_type_id = 0;
                bin_type_id < instance_.number_of_bin_types();
                ++bin_type_id) {
            const auto& bin_type = instance_.bin_type(bin_type_id);
            smallest_column_cost = (std::min)(
                    smallest_column_cost,
                    bin_type.cost + bin_type.pattern_cost);
        }
        if (smallest_column_cost > 0) {
            maximum_number_of_columns = (std::min)(
                    maximum_number_of_columns,
                    std::floor(output_.solution_pool.best().cutting_cost() / smallest_column_cost + 1e-6));
        }
    }
    return maximum_number_of_columns;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::shared_ptr<const Column> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::build_column(
        const Solution& kp_solution,
        BinTypeId bin_type_id,
        const std::vector<ItemTypeId>& kp2orig,
        BinPos multiplicity) const
{
    Solution pattern(instance_);
    pattern.append_bin(kp_solution, 0, 1, {bin_type_id}, kp2orig);
    return build_column_from_pattern(pattern, multiplicity, false);
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
PatternKey ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::pattern_key(
        const Solution& pattern) const
{
    PatternKey key;
    key.first = pattern.bin(0).bin_type_id;
    key.second.resize(instance_.number_of_item_types());
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        key.second[item_type_id] = pattern.item_copies(item_type_id);
    }
    return key;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::shared_ptr<const Column> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::build_column_from_pattern(
        const Solution& pattern,
        BinPos multiplicity,
        bool extension) const
{
    BinTypeId bin_type_id = pattern.bin(0).bin_type_id;
    const auto& bin_type = instance_.bin_type(bin_type_id);

    std::shared_ptr<PatternColumnExtra<Solution>> extra(
            new PatternColumnExtra<Solution>{pattern, multiplicity, pattern_key(pattern), extension});

    Column column;
    if (extension) {
        // Additional copies of a pattern whose setup is already paid: the
        // cost of a bin, for each copy.
        column.objective_coefficient = model_bin_cost(bin_type);
    } else {
        column.objective_coefficient
            = multiplicity * model_bin_cost(bin_type) + model_pattern_cost(bin_type);
    }
    columngenerationsolver::LinearTerm element;
    element.row = bin_type_id;
    element.coefficient = multiplicity;
    column.elements.push_back(element);
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        ItemPos copies = pattern.item_copies(item_type_id);
        if (copies == 0)
            continue;
        columngenerationsolver::LinearTerm element;
        element.row = instance_.number_of_bin_types() + item_type_id;
        element.coefficient = multiplicity * copies;
        column.elements.push_back(element);
    }
    column.extra = extra;
    return std::shared_ptr<const Column>(new Column(column));
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::shared_ptr<const Column> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::extension_column(
        const Solution& pattern)
{
    PatternKey key = pattern_key(pattern);
    auto it = extension_columns_.find(key);
    if (it != extension_columns_.end())
        return it->second;
    std::shared_ptr<const Column> column = build_column_from_pattern(pattern, 1, true);
    extension_columns_[key] = column;
    return column;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
typename ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::NodePatterns
ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::node_patterns(
        const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
        const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions) const
{
    NodePatterns patterns;
    for (const auto& p: fixed_columns) {
        patterns.fixed_columns.insert(p.first.get());
        BinPos value = (BinPos)std::round(p.second);
        if (value <= 0)
            continue;
        const PatternColumnExtra<Solution>& extra
            = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(p.first->extra);
        patterns.fixed_copies[extra.key] += value * extra.multiplicity;
        if (!extra.extension) {
            patterns.fixed_setups.insert(extra.key);
            patterns.fixed_patterns[extra.key] = &extra.pattern;
        }
    }
    for (const auto& branching_decision: branching_decisions) {
        const PatternMaximumNumberOfCopies& decision
            = *std::static_pointer_cast<const PatternMaximumNumberOfCopies>(branching_decision->extra);
        auto it = patterns.maximum_copies.find(decision.key);
        if (it == patterns.maximum_copies.end()) {
            patterns.maximum_copies[decision.key] = decision.maximum_number_of_copies;
        } else {
            it->second = (std::min)(it->second, decision.maximum_number_of_copies);
        }
    }
    return patterns;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
bool ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::respects_maximum_copies(
        const NodePatterns& patterns,
        const PatternKey& key,
        BinPos copies) const
{
    auto it = patterns.maximum_copies.find(key);
    if (it == patterns.maximum_copies.end())
        return true;
    auto it_fixed = patterns.fixed_copies.find(key);
    BinPos fixed_copies = (it_fixed == patterns.fixed_copies.end())? 0: it_fixed->second;
    return fixed_copies + copies <= it->second;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
std::vector<std::shared_ptr<const Column>> ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::infeasible_columns(
        const std::vector<std::shared_ptr<const Column>>& columns,
        const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
        const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions) const
{
    NodePatterns patterns = node_patterns(fixed_columns, branching_decisions);
    std::vector<std::shared_ptr<const Column>> infeasible_columns;
    for (const auto& column: columns) {
        if (patterns.fixed_columns.count(column.get()))
            continue;
        const PatternColumnExtra<Solution>& extra
            = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(column->extra);
        bool setup_paid = (patterns.fixed_setups.count(extra.key) > 0);
        if (extra.extension) {
            if (!setup_paid || !respects_maximum_copies(patterns, extra.key, 1))
                infeasible_columns.push_back(column);
        } else {
            if (setup_paid || !respects_maximum_copies(patterns, extra.key, extra.multiplicity))
                infeasible_columns.push_back(column);
        }
    }
    return infeasible_columns;
}

template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
PricingOutput ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>::solve_pricing(
        bool solve_feasibility,
        const std::vector<std::pair<std::shared_ptr<const Column>, Value>>& fixed_columns,
        const std::vector<std::shared_ptr<const columngenerationsolver::BranchingDecision>>& branching_decisions,
        const std::unordered_set<std::shared_ptr<const Column>>&,
        const std::vector<Value>& duals,
        const std::vector<std::pair<std::shared_ptr<const Cut>, Value>>& cut_duals,
        PricingType pricing_type,
        Value)
{
    // Patterns of the fixed columns and of the branching decisions of the
    // node of the limited discrepancy search.
    NodePatterns patterns = node_patterns(fixed_columns, branching_decisions);

    // Number of bins of each bin type and number of copies of each item type
    // already used by the fixed columns.
    std::vector<double> fixed_bin_copies(instance_.number_of_bin_types(), 0);
    std::vector<double> fixed_item_copies(instance_.number_of_item_types(), 0);
    for (const auto& p: fixed_columns) {
        const Column& column = *(p.first);
        Value value = p.second;
        if (value < 0.5)
            continue;
        for (const columngenerationsolver::LinearTerm& element: column.elements) {
            if (element.row < instance_.number_of_bin_types()) {
                fixed_bin_copies[element.row] += value * element.coefficient;
            } else {
                fixed_item_copies[element.row - instance_.number_of_bin_types()]
                    += value * element.coefficient;
            }
        }
    }

    // Remaining copies of the item types which may have a positive profit.
    std::vector<ItemTypeId> item_type_ids;
    std::vector<ItemPos> remaining_copies;
    ItemPos largest_remaining_copies = 0;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance_.number_of_item_types();
            ++item_type_id) {
        Value dual = duals[instance_.number_of_bin_types() + item_type_id];
        if (dual <= 0)
            continue;
        ItemPos copies = instance_.item_type(item_type_id).copies
            - (ItemPos)std::round(fixed_item_copies[item_type_id]);
        if (copies <= 0)
            continue;
        item_type_ids.push_back(item_type_id);
        remaining_copies.push_back(copies);
        largest_remaining_copies = (std::max)(largest_remaining_copies, copies);
    }

    PricingOutput output;
    // Lower bound on the reduced cost of the columns.
    Value reduced_cost_bound = 0.0;

    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance_.number_of_bin_types();
            ++bin_type_id) {
        const auto& bin_type = instance_.bin_type(bin_type_id);
        BinPos remaining_bin_copies = bin_type.copies
            - (BinPos)std::round(fixed_bin_copies[bin_type_id]);
        BinPos maximum_multiplicity = (std::min)(
                remaining_bin_copies,
                (BinPos)largest_remaining_copies);
        if (maximum_multiplicity <= 0)
            continue;

        // Costs, zeroed in the feasibility phase.
        Value bin_cost = (solve_feasibility)? 0: model_bin_cost(bin_type);
        Value pattern_cost = (solve_feasibility)? 0: model_pattern_cost(bin_type);
        Value bin_dual = duals[bin_type_id];

        // Contribution of the cuts to the reduced cost of a column, for each
        // multiplicity: the reduced cost of a pattern of value 'v' with
        // multiplicity 'm' is 'pattern_cost + m * (bin_cost - bin_dual - v)
        // + cuts_reduced_costs[m]'.
        std::vector<Value> cuts_reduced_costs(maximum_multiplicity + 1, 0.0);
        for (const auto& cut_dual: cut_duals) {
            if (cut_dual.second == 0)
                continue;
            const MultiplicityCutExtra& cut_extra
                = *std::static_pointer_cast<const MultiplicityCutExtra>(cut_dual.first->extra);
            for (BinPos m = 1; m <= maximum_multiplicity; ++m)
                cuts_reduced_costs[m] -= cut_dual.second * multiplicity_cut_coefficient(cut_extra, m);
        }
        // Smallest reduced cost of a pattern of value 'value' over the
        // multiplicities of an interval, and the multiplicity reaching it.
        auto best_multiplicity = [&](
                Value value,
                BinPos multiplicity_min,
                BinPos multiplicity_max)
        {
            Value slope = bin_cost - bin_dual - value;
            std::pair<Value, BinPos> best = {std::numeric_limits<Value>::infinity(), -1};
            for (BinPos m = multiplicity_min; m <= multiplicity_max; ++m) {
                Value reduced_cost = pattern_cost + m * slope + cuts_reduced_costs[m];
                if (reduced_cost < best.first)
                    best = {reduced_cost, m};
            }
            return best;
        };

        // Upper bound on the value of the knapsack problems of the
        // following multiplicities.
        Profit knapsack_bound = std::numeric_limits<Profit>::infinity();

        BinPos multiplicity = 1;
        while (multiplicity <= maximum_multiplicity) {

            // Largest multiplicity with the same bounds on the copies of the
            // items.
            BinPos multiplicity_max = maximum_multiplicity;
            bool empty = true;
            for (ItemPos pos = 0; pos < (ItemPos)item_type_ids.size(); ++pos) {
                ItemPos copies = remaining_copies[pos] / multiplicity;
                if (copies == 0)
                    continue;
                empty = false;
                multiplicity_max = (std::min)(
                        multiplicity_max,
                        (BinPos)(remaining_copies[pos] / copies));
            }
            if (empty)
                break;

            // The value of the patterns of the following multiplicities is
            // at most 'knapsack_bound': skip the interval if no multiplicity
            // of it gives a negative reduced cost.
            if (std::isfinite(knapsack_bound)
                    && best_multiplicity(knapsack_bound, multiplicity, multiplicity_max).first >= 0) {
                multiplicity = multiplicity_max + 1;
                continue;
            }

            // Build knapsack instance.
            InstanceBuilder kp_instance_builder;
            kp_instance_builder.set_objective(Objective::Knapsack);
            kp_instance_builder.set_parameters(instance_.parameters());
            kp_instance_builder.set_original_instance(instance_);
            BinTypeId kp_bin_type_id = kp_instance_builder.add_bin_type_from_original_instance(bin_type_id);
            kp_instance_builder.set_bin_type_copies(kp_bin_type_id, 1);
            kp_instance_builder.set_bin_type_copies_min(kp_bin_type_id, 0);
            std::vector<ItemTypeId> kp2orig;
            for (ItemPos pos = 0; pos < (ItemPos)item_type_ids.size(); ++pos) {
                ItemPos copies = remaining_copies[pos] / multiplicity;
                if (copies == 0)
                    continue;
                ItemTypeId item_type_id = item_type_ids[pos];
                ItemTypeId kp_item_type_id = kp_instance_builder.add_item_type_from_original_instance(item_type_id);
                kp_instance_builder.set_item_type_profit(
                        kp_item_type_id,
                        duals[instance_.number_of_bin_types() + item_type_id]);
                kp_instance_builder.set_item_type_copies(kp_item_type_id, copies);
                kp2orig.push_back(item_type_id);
            }
            Instance kp_instance = kp_instance_builder.build();

            // Solve knapsack instance.
            auto kp_output = pricing_function_(kp_instance, pricing_type);

            // Update the bound on the reduced cost: the value of the patterns
            // of this interval is at most 'kp_output.knapsack_bound'.
            knapsack_bound = (std::min)(knapsack_bound, kp_output.knapsack_bound);
            reduced_cost_bound = (std::min)(
                    reduced_cost_bound,
                    best_multiplicity(knapsack_bound, multiplicity, multiplicity_max).first);

            // Retrieve columns.
            for (const auto& kp_entry: kp_output.solution_pool.solutions()) {
                const Solution& kp_solution = kp_entry.solution;
                if (kp_solution.number_of_items() == 0)
                    continue;
                std::pair<Value, BinPos> best = best_multiplicity(
                        kp_solution.profit(),
                        multiplicity,
                        multiplicity_max);
                if (best.first >= -1e-9 * (std::max)(1.0, std::abs(pattern_cost)))
                    continue;
                std::shared_ptr<const Column> column = build_column(
                        kp_solution,
                        bin_type_id,
                        kp2orig,
                        best.second);
                // The columns of a pattern whose setup is already paid by a
                // fixed column are replaced by its extension columns, and the
                // ones exceeding the maximum number of copies of their
                // pattern can't be used (see 'infeasible_columns').
                const PatternColumnExtra<Solution>& extra
                    = *std::static_pointer_cast<const PatternColumnExtra<Solution>>(column->extra);
                if (patterns.fixed_setups.count(extra.key)
                        || !respects_maximum_copies(patterns, extra.key, extra.multiplicity)) {
                    continue;
                }
                output.columns.push_back(column);
            }

            multiplicity = multiplicity_max + 1;
        }
    }

    // Extension columns: an additional copy of a pattern whose setup is paid
    // by a fixed column, at the cost of a bin.
    for (const auto& p: patterns.fixed_patterns) {
        const PatternKey& key = p.first;
        const Solution& pattern = *p.second;
        BinTypeId bin_type_id = key.first;
        const auto& bin_type = instance_.bin_type(bin_type_id);
        if (!respects_maximum_copies(patterns, key, 1))
            continue;
        // The remaining copies of the bin type and of the item types allow
        // an additional copy.
        if (bin_type.copies - (BinPos)std::round(fixed_bin_copies[bin_type_id]) < 1)
            continue;
        bool fits = true;
        Value value = 0;
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance_.number_of_item_types();
                ++item_type_id) {
            ItemPos copies = key.second[item_type_id];
            if (copies == 0)
                continue;
            ItemPos remaining = instance_.item_type(item_type_id).copies
                - (ItemPos)std::round(fixed_item_copies[item_type_id]);
            if (copies > remaining) {
                fits = false;
                break;
            }
            value += copies * duals[instance_.number_of_bin_types() + item_type_id];
        }
        if (!fits)
            continue;
        Value reduced_cost = ((solve_feasibility)? 0: model_bin_cost(bin_type))
            - duals[bin_type_id] - value;
        for (const auto& cut_dual: cut_duals) {
            const MultiplicityCutExtra& cut_extra
                = *std::static_pointer_cast<const MultiplicityCutExtra>(cut_dual.first->extra);
            if (cut_extra.type == MultiplicityCutType::NumberOfBins)
                reduced_cost -= cut_dual.second;
        }
        reduced_cost_bound = (std::min)(reduced_cost_bound, reduced_cost);
        if (reduced_cost >= -1e-9)
            continue;
        output.columns.push_back(extension_column(pattern));
    }

    output.overcost = maximum_number_of_columns() * reduced_cost_bound;
    return output;
}

/**
 * Rows of the model of 'column_generation_patterns': the number of bins of
 * each bin type, then the number of copies of each item type.
 */
template <typename Instance>
std::vector<columngenerationsolver::Row> column_generation_patterns_rows(
        const Instance& instance)
{
    std::vector<columngenerationsolver::Row> rows;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        const auto& bin_type = instance.bin_type(bin_type_id);
        columngenerationsolver::Row row;
        row.lower_bound = bin_type.copies_min;
        row.upper_bound = bin_type.copies;
        row.coefficient_lower_bound = 0;
        row.coefficient_upper_bound = bin_type.copies;
        rows.push_back(row);
    }
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        const auto& item_type = instance.item_type(item_type_id);
        columngenerationsolver::Row row;
        row.lower_bound = item_type.copies_min;
        row.upper_bound = item_type.copies;
        row.coefficient_lower_bound = 0;
        row.coefficient_upper_bound = item_type.copies;
        rows.push_back(row);
    }
    return rows;
}

/**
 * Lower bound on the number of bins of a solution of the
 * 'VariableSizedBinPackingCuttingCost' objective: the linear relaxation of
 * the cutting stock problem minimizing the number of bins, on the rows of
 * 'column_generation_patterns', solved by column generation (see
 * 'ColumnGenerationPatternsPricingSolver::bins_mode_'), rounded up. Its bound
 * is valid since the pricing problems are solved with their bound.
 *
 * Return 0 if the time limit is reached before the end of the column
 * generation.
 */
template <typename Instance, typename InstanceBuilder, typename Solution, typename Output>
BinPos column_generation_patterns_number_of_bins_lower_bound(
        const Instance& instance,
        const ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, Output>& pricing_function,
        const optimizationtools::Timer& timer,
        columngenerationsolver::SolverName linear_programming_solver_name)
{
    Output output(instance);
    columngenerationsolver::Model bins_model;
    bins_model.objective_sense = optimizationtools::ObjectiveDirection::Minimize;
    bins_model.rows = column_generation_patterns_rows(instance);
    bins_model.pricing_solver = std::unique_ptr<columngenerationsolver::PricingSolver>(
            new ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>(
                instance, output, pricing_function,
                false,
                PatternBranchingTieBreak::FractionalPart,
                true));
    columngenerationsolver::ColumnGenerationParameters bins_parameters;
    bins_parameters.verbosity_level = 0;
    bins_parameters.timer = timer;
    bins_parameters.solver_name = linear_programming_solver_name;
    columngenerationsolver::ColumnGenerationOutput bins_output
        = columngenerationsolver::column_generation(bins_model, bins_parameters);
    if (!std::isfinite(bins_output.bound) || timer.needs_to_end())
        return 0;
    return (BinPos)std::ceil(bins_output.bound - 1e-6);
}

template <typename Instance, typename Solution, typename Output = packingsolver::Output<Instance, Solution>>
struct ColumnGenerationPatternsParameters: packingsolver::Parameters<Instance, Solution, Output>
{
    /** Optimization mode. */
    OptimizationMode optimization_mode = OptimizationMode::Anytime;

    /** Linear programming solver. */
    columngenerationsolver::SolverName linear_programming_solver_name
        = columngenerationsolver::SolverName::CLP;

    /**
     * Factor of the maximum depth of the node limit of the first limited
     * discrepancy search, in 'Anytime' mode (see
     * 'columngenerationsolver::LimitedDiscrepancySearchParameters::
     * automatic_stop_factor'). Each following search doubles it.
     */
    double initial_automatic_stop_factor = 4;

    /** Cutting planes (see 'MultiplicityCutType'). */
    columngenerationsolver::Activation cutting_planes = columngenerationsolver::Activation::Always;

    /**
     * Branch on the number of copies of the patterns in the limited
     * discrepancy search (see 'ColumnGenerationPatternsPricingSolver::
     * limited_discrepancy_search_branches'); otherwise, use the default
     * branching of the limited discrepancy search, which fixes columns.
     */
    bool pattern_branching = true;

    /** Tie-break of the branching on the number of copies of the patterns. */
    PatternBranchingTieBreak pattern_branching_tie_break = PatternBranchingTieBreak::FractionalPart;
};

/**
 * Column generation for the 'VariableSizedBinPackingCuttingCost' objective
 * (see the comment at the top of this file).
 *
 * The integer solutions are found by the limited discrepancy search of
 * 'columngenerationsolver'; its bound is a bound on the cutting cost (see
 * 'Output::cutting_cost_bound' of the problem types).
 *
 * The limited discrepancy search may not close the gap: in the 'Anytime' mode,
 * it is run with a node limit depending on the maximum depth it reaches, so
 * that it reaches leaves (see 'initial_automatic_stop_factor'), and restarted
 * with a twice larger node limit each time it stops, until the time limit,
 * until the best solution is proven optimal, or until a search explores its
 * whole tree. Each search starts from the columns of the previous one, and
 * prunes the nodes which can't lead to a better solution than the best one
 * found so far (see 'columngenerationsolver::
 * LimitedDiscrepancySearchParameters::objective_cutoff'). In the
 * other modes except 'Exact', a single search is run with the default node
 * limit; in the 'Exact' mode, a single search is run without node limit.
 */
template <typename Instance, typename InstanceBuilder, typename Solution, typename AlgorithmFormatter, typename Output = packingsolver::Output<Instance, Solution>>
Output column_generation_patterns(
        const Instance& instance,
        const ColumnGenerationPricingFunction<Instance, InstanceBuilder, Solution, Output>& pricing_function,
        const ColumnGenerationPatternsParameters<Instance, Solution, Output>& parameters = {})
{
    Output output(instance);
    AlgorithmFormatter algorithm_formatter(instance, parameters, output);
    algorithm_formatter.start();
    algorithm_formatter.print_header();

    if (!column_generation_patterns_applies(instance)) {
        throw std::invalid_argument(
                FUNC_SIGNATURE + ": "
                "the column generation with pattern costs only applies to "
                "the objective 'VariableSizedBinPackingCuttingCost', without "
                "fixed items.");
    }

    double multiplier = column_generation_patterns_multiplier(instance);

    // Model.
    columngenerationsolver::Model model;
    model.objective_sense = optimizationtools::ObjectiveDirection::Minimize;
    model.rows = column_generation_patterns_rows(instance);
    auto pricing_solver = new ColumnGenerationPatternsPricingSolver<Instance, InstanceBuilder, Solution, Output>(
            instance, output, pricing_function,
            parameters.pattern_branching,
            parameters.pattern_branching_tie_break);
    model.pricing_solver = std::unique_ptr<columngenerationsolver::PricingSolver>(pricing_solver);

    // Lower bound on the number of bins (see
    // 'column_generation_patterns_number_of_bins_lower_bound'). It is used by
    // the 'NumberOfBins' cut over all the item types and by the rounding of
    // the bound on the cutting cost: otherwise, the relaxation may use a
    // fractional number of bins, below the number of bins of any solution,
    // and prefer fractional patterns to the completion of the fixed patterns.
    {
        optimizationtools::Timer bins_timer = parameters.timer;
        bins_timer.add_end_boolean(&algorithm_formatter.end_boolean());
        BinPos number_of_bins_lower_bound
            = column_generation_patterns_number_of_bins_lower_bound<Instance, InstanceBuilder, Solution, Output>(
                    instance,
                    pricing_function,
                    bins_timer,
                    parameters.linear_programming_solver_name);
        if (number_of_bins_lower_bound > 0)
            pricing_solver->set_number_of_bins_lower_bound(number_of_bins_lower_bound);
    }

    columngenerationsolver::LimitedDiscrepancySearchParameters cgslds_parameters;
    cgslds_parameters.verbosity_level = 0;
    cgslds_parameters.timer = parameters.timer;
    cgslds_parameters.timer.add_end_boolean(&algorithm_formatter.end_boolean());
    cgslds_parameters.internal_diving = columngenerationsolver::Activation::Never;
    cgslds_parameters.rounding_heuristic = columngenerationsolver::Activation::Never;
    cgslds_parameters.cutting_planes = parameters.cutting_planes;
    // Automatic stop, except in the 'Exact' mode (see the comment of
    // 'column_generation_patterns').
    if (parameters.optimization_mode != OptimizationMode::Exact)
        cgslds_parameters.automatic_stop_factor = 4;
    // Prune the nodes which can't lead to a better solution than the best one
    // found (see 'objective_cutoff' below for the previous searches).
    cgslds_parameters.bound = true;
    if (parameters.optimization_mode == OptimizationMode::Anytime)
        cgslds_parameters.automatic_stop_factor = parameters.initial_automatic_stop_factor;
    cgslds_parameters.column_generation_parameters.solver_name
        = parameters.linear_programming_solver_name;
    cgslds_parameters.new_solution_callback = [&instance, &algorithm_formatter](
            const columngenerationsolver::Output& cgs_output)
    {
        const columngenerationsolver::LimitedDiscrepancySearchOutput& cgslds_output
            = static_cast<const columngenerationsolver::LimitedDiscrepancySearchOutput&>(cgs_output);
        if (!cgslds_output.solution.feasible())
            return;
        Solution solution(instance);
        for (const auto& pair: cgslds_output.solution.columns()) {
            const Column& column = *(pair.first);
            BinPos value = std::round(pair.second);
            if (value < 1)
                continue;
            const PatternColumnExtra<Solution>& extra
                = *std::static_pointer_cast<PatternColumnExtra<Solution>>(column.extra);
            solution.append_bin(extra.pattern, 0, value * extra.multiplicity);
        }
        // The copies of a pattern may come from several columns (a column and
        // its extension columns): they are a single pattern.
        solution = packingsolver::group_identical_bins(solution);
        std::stringstream ss;
        ss << "n " << cgslds_output.number_of_nodes;
        algorithm_formatter.update_solution(solution, ss.str());
    };
    cgslds_parameters.new_bound_callback = [&algorithm_formatter, multiplier, pricing_solver](
            const columngenerationsolver::Output& cgs_output)
    {
        const columngenerationsolver::LimitedDiscrepancySearchOutput& cgslds_output
            = static_cast<const columngenerationsolver::LimitedDiscrepancySearchOutput&>(cgs_output);
        if (cgslds_output.bound == std::numeric_limits<double>::infinity()) {
            algorithm_formatter.update_is_proven_infeasible();
        } else {
            algorithm_formatter.update_cutting_cost_bound(
                    pricing_solver->round_cutting_cost_bound(
                        cgslds_output.bound * multiplier));
        }
    };
    for (;;) {
        // Cutoff: the best solution found by the previous searches.
        if (output.solution_pool.best().feasible())
            cgslds_parameters.objective_cutoff = output.solution_pool.best().cutting_cost() / multiplier;

        columngenerationsolver::LimitedDiscrepancySearchOutput cgslds_output
            = columngenerationsolver::limited_discrepancy_search(model, cgslds_parameters);

        // Check end.
        if (parameters.optimization_mode != OptimizationMode::Anytime)
            break;
        if (algorithm_formatter.end_boolean() || parameters.timer.needs_to_end())
            break;
        if (cgslds_output.optimal())
            break;
        // The search explored its whole tree: it didn't stop because of its
        // node limit.
        bool node_limit_reached
            = cgslds_output.number_of_nodes >= cgslds_parameters.automatic_stop_minimum_number_of_nodes
            && cgslds_output.number_of_nodes > cgslds_parameters.automatic_stop_factor * cgslds_output.maximum_depth;
        if (!node_limit_reached)
            break;

        // Restart with a twice larger node limit, from the columns of this
        // search, except the extension columns, which are only valid in the
        // subtree of a node where the setup of their pattern is paid by a
        // fixed column (see 'PatternColumnExtra::extension').
        auto is_extension = [](const std::shared_ptr<const Column>& column)
        {
            return std::static_pointer_cast<const PatternColumnExtra<Solution>>(column->extra)->extension;
        };
        cgslds_parameters.automatic_stop_factor *= 2;
        cgslds_parameters.column_pool.clear();
        for (const auto& column: cgslds_output.columns)
            if (!is_extension(column))
                cgslds_parameters.column_pool.push_back(column);
        cgslds_parameters.initial_columns.clear();
        for (const auto& p: cgslds_output.root_relaxation_solution.columns())
            if (!is_extension(p.first))
                cgslds_parameters.initial_columns.push_back(p.first);
    }

    algorithm_formatter.end();
    return output;
}

}
