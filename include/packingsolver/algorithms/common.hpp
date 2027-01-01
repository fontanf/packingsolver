#pragma once

#define _USE_MATH_DEFINES

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include "optimizationtools/utils/common.hpp"
#include "optimizationtools/utils/output.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <iomanip>
#include <cmath>

namespace packingsolver
{

const double PSTOL = 1 + 1e-9;

using Seed = int64_t;
using Counter = int64_t;
using Megabytes = int64_t;

using ItemTypeId = int32_t;
using ItemPos = int32_t;
using GroupId = int32_t;
using StackabilityId = int64_t;
using StackId = int32_t;
using Length = int64_t;
using Area = int64_t;
using Volume = int64_t;
using Weight = double;
using Angle = double;
using AnglePos = int64_t;
using Profit = double;
using CuttingCost = int64_t;
using BinTypeId = int32_t;
using BinPos = int64_t;
using DefectId = int32_t;
using DefectTypeId = int64_t;
using QualityRule = int64_t;
using EligibilityId = int64_t;
using ResourceId = int64_t;
using PrecedenceId = int64_t;

using NodeId = int64_t;
using Depth = int16_t;
using GuideId = int16_t;

inline bool strictly_lesser(double v1, double v2)
{
    return v2 - v1 > 1e-6;
}

inline bool strictly_greater(double v1, double v2)
{
    return v1 - v2 > 1e-6;
}

inline bool equal(double v1, double v2)
{
    return std::abs(v1 - v2) <= 1e-6;
}

/**
 * Relative-gap comparisons for profit and cost.
 *
 * strictly_greater/strictly_lesser/equal above use an absolute 1e-6
 * tolerance, which is only meaningful for values whose magnitude is itself
 * close to 1. Profit and cost can be sums over thousands of items (e.g. a
 * knapsack solution's total profit in the tens of millions): summing the
 * same complete set of items in a different order between two otherwise
 * equally good solutions can shift the double-precision result by far more
 * than 1e-6 in absolute terms while being relatively identical, which an
 * absolute-tolerance (or worse, exact) comparison would wrongly treat as
 * one solution being strictly better than the other.
 *
 * The *_profit functions compare a maximized quantity via
 * (v1 - v2) / max(v1, v2); the *_cost functions compare a minimized
 * quantity via (v1 - v2) / min(v1, v2). Falls back to a plain (absolute)
 * comparison when the relevant denominator is 0 or not finite (relative gap
 * is undefined there, and would otherwise silently produce a NaN from an
 * inf/inf division -- since a NaN compares false against +/-1e-6 either
 * way, that NaN would make an unset bound, which defaults to
 * +infinity/-infinity, compare as "equal" to any finite value instead of
 * "not yet meaningfully comparable").
 */
inline bool strictly_greater_profit(double v1, double v2)
{
    if (v1 == v2)
        return false;
    double denominator = std::max(v1, v2);
    return (denominator != 0.0 && std::isfinite(denominator))?
        (v1 - v2) / denominator > 1e-6:
        v1 - v2 > 1e-6;
}

inline bool strictly_lesser_profit(double v1, double v2)
{
    return strictly_greater_profit(v2, v1);
}

inline bool equal_profit(double v1, double v2)
{
    return !strictly_greater_profit(v1, v2) && !strictly_greater_profit(v2, v1);
}

inline bool strictly_greater_cost(double v1, double v2)
{
    if (v1 == v2)
        return false;
    double denominator = std::min(v1, v2);
    return (denominator != 0.0 && std::isfinite(denominator))?
        (v1 - v2) / denominator > 1e-6:
        v1 - v2 > 1e-6;
}

inline bool strictly_lesser_cost(double v1, double v2)
{
    return strictly_greater_cost(v2, v1);
}

inline bool equal_cost(double v1, double v2)
{
    return !strictly_greater_cost(v1, v2) && !strictly_greater_cost(v2, v1);
}

/**
 * Relative-gap comparisons for the cutting cost, the cost of the bins plus the
 * cost of the patterns ('VariableSizedBinPackingCuttingCost' objective).
 *
 * The cost of the patterns may be much smaller than the cost of the bins: for
 * example, to minimize the number of bins, then the number of patterns, the
 * cost of a bin is larger than the largest number of patterns, and the cost
 * of a pattern is 1. Then, a relative gap on the cutting cost would hide the
 * differences of a few patterns between two solutions with thousands of bins.
 * Therefore, when the costs of the bins of the two solutions are equal, the
 * relative gap is computed on the costs of the patterns only, and when the
 * costs of the patterns are equal, on the costs of the bins only.
 */
inline bool strictly_lesser_cutting_cost(
        double bin_cost_1,
        double pattern_cost_1,
        double bin_cost_2,
        double pattern_cost_2)
{
    if (equal_cost(bin_cost_1, bin_cost_2))
        return strictly_lesser_cost(pattern_cost_1, pattern_cost_2);
    if (equal_cost(pattern_cost_1, pattern_cost_2))
        return strictly_lesser_cost(bin_cost_1, bin_cost_2);
    return strictly_lesser_cost(
            bin_cost_1 + pattern_cost_1,
            bin_cost_2 + pattern_cost_2);
}

/**
 * Return true if the bound 'cutting_cost_bound' proves the optimality of a
 * solution whose costs of the bins and of the patterns are 'bin_cost' and
 * 'pattern_cost' (see 'strictly_lesser_cutting_cost').
 *
 * The bound isn't split between the bins and the patterns: when it is at
 * least the cost of the bins of the solution, the relative gap is computed
 * between the part of the bound above the cost of the bins and the cost of
 * the patterns.
 */
inline bool cutting_cost_bound_reached(
        double cutting_cost_bound,
        double bin_cost,
        double pattern_cost)
{
    if (pattern_cost > 0
            && !strictly_lesser_cost(cutting_cost_bound, bin_cost)) {
        return !strictly_lesser_cost(
                cutting_cost_bound - bin_cost,
                pattern_cost);
    }
    return !strictly_lesser_cost(
            cutting_cost_bound,
            bin_cost + pattern_cost);
}

/**
 * Absolute-tolerance comparisons for weight.
 *
 * Unlike '*_profit' / '*_cost' above, a weight comparison is typically
 * against a fixed bin capacity (or 0, e.g. a remaining capacity going
 * negative), not two computed solution values against each other - so there
 * is no meaningful "larger/smaller of the two" to self-derive a relative
 * gap's denominator from the way '*_profit' / '*_cost' do (a near-zero
 * remaining capacity would make that denominator spuriously tiny or zero,
 * rejecting any tolerance right when it is needed most). Instead,
 * 'weight_tolerance' is passed in explicitly - see 'Parameters::weight_tolerance'
 * (in each problem type that has a bin weight concept): an absolute tolerance
 * precomputed once by 'InstanceBuilder::build()' as 1e-9 relative to the
 * highest non-infinite maximum weight among the instance's bin types (or a
 * plain 1e-9 if there is none), so the same tolerance applies consistently
 * across every bin/resource comparison in a solve, rather than varying with
 * whichever specific capacity happens to be checked or being recomputed (and
 * potentially drifting) for every sub-instance of a decomposition.
 */
inline bool strictly_greater_weight(double v1, double v2, double weight_tolerance)
{
    return v1 - v2 > weight_tolerance;
}

inline bool strictly_lesser_weight(double v1, double v2, double weight_tolerance)
{
    return strictly_greater_weight(v2, v1, weight_tolerance);
}

inline bool equal_weight(double v1, double v2, double weight_tolerance)
{
    return !strictly_greater_weight(v1, v2, weight_tolerance)
        && !strictly_greater_weight(v2, v1, weight_tolerance);
}

/**
 * Largest power of two lesser than or equal to 'value'.
 *
 * The helpers are used to compute scaling factors: there is no power of two
 * lesser than or equal to a value lower than or equal to 0, so they return
 * 1, a neutral factor, instead (the loops below would never end, or end
 * with 0).
 */
template<typename T>
double largest_power_of_two_lesser_or_equal(T value)
{
    if (!(value > 0))
        return 1;
    double res = 1;
    if (res > value) {
        while (res > value)
            res /= 2;
    } else {
        while (res * 2 <= value)
            res *= 2;
    }
    return res;
}

/**
 * Smallest power of two greater than or equal to 'value'; 1 if 'value' is
 * lower than or equal to 0 (see 'largest_power_of_two_lesser_or_equal').
 */
template<typename T>
double smallest_power_of_two_greater_or_equal(T value)
{
    if (!(value > 0))
        return 1;
    double res = 1;
    if (res < value) {
        while (res < value)
            res *= 2;
    } else {
        while (res / 2 >= value)
            res /= 2;
    }
    return res;
}


enum class OptimizationMode
{
    Anytime,
    NotAnytime,
    NotAnytimeDeterministic,
    NotAnytimeSequential,
    // AnytimeSequential doesn't exist.
    /**
     * Like 'Anytime', but aimed at proving optimality: subproblems whose
     * result a bound relies on are also solved in 'Exact' mode. Mainly for
     * research purposes.
     */
    Exact,
};

std::istream& operator>>(
        std::istream& in,
        OptimizationMode& optimization_mode);

std::ostream& operator<<(
        std::ostream& os,
        OptimizationMode optimization_mode);

/**
 * How the value of a leftover is computed, for the 'BinPackingWithLeftovers'
 * objective (the shape of the leftover is given by the leftover mode of the
 * problem type).
 */
enum class LeftoverValueType
{
    /**
     * The value of a leftover is the square of its area (or volume), or the
     * sum of the squares of the areas of its pieces if it is cut (default).
     *
     * For a single leftover, it ranks the leftovers as their areas. Over
     * several bins, a large leftover is worth more than several smaller
     * leftovers of the same total area.
     */
    SquaredArea,

    /**
     * The value of a leftover is the integral, over its points, of their
     * distance to its edge: its area (or volume) times the average depth of
     * its points, so a compact leftover is worth more than a thin one of the
     * same area (see 'src/algorithms/leftover.hpp').
     */
    Depth,
};

std::istream& operator>>(
        std::istream& in,
        LeftoverValueType& leftover_value_type);

std::ostream& operator<<(
        std::ostream& os,
        LeftoverValueType leftover_value_type);


enum class ProblemType
{
    RectangleGuillotine,
    Rectangle,
    OneDimensional,
    Box,
    BoxStacks,
    Irregular,
};

std::istream& operator>>(
        std::istream& in,
        ProblemType& problem_type);

std::ostream& operator<<(
        std::ostream& os,
        ProblemType problem_type);


/**
 * File format for an 'Instance::write'/'InstanceBuilder::read' pair.
 *
 * 'Csv' is a set of domain-specific CSV files (items, bins, [defects],
 * parameters); it cannot represent every instance feature (e.g. resources,
 * eligibility, item type precedences depending on the domain), so 'write'
 * throws if the instance has any feature the CSV format can't represent.
 *
 * 'Json' is a single JSON file that can represent every feature of the
 * instance.
 */
enum class InstanceFormat
{
    Csv,
    Json,
};


enum class Objective
{
    BinPacking,
    BinPackingWithLeftovers,
    OpenDimensionX,
    OpenDimensionY,
    OpenDimensionZ,
    OpenDimensionXY,
    Knapsack,
    VariableSizedBinPacking,
    SequentialOneDimensionalRectangleSubproblem,
    Feasibility,
    BinPackingCuttingCost,
    /**
     * Variable-sized bin packing in which the leftovers of the bins are
     * valued (see 'LeftoverValueType').
     *
     * The net cost of the solution is minimized: the cost of its bins minus a
     * refund for each of their leftovers (see 'Instance::leftover_refund' of
     * each problem type). The algorithms optimize it as
     * 'VariableSizedBinPacking'.
     */
    VariableSizedBinPackingWithLeftovers,
    /**
     * Variable-sized bin packing in which each distinct cutting pattern has a
     * cost (a setup cost).
     *
     * Each different bin of a solution (a bin with its number of copies) is a
     * pattern. The cutting cost of the solution is minimized: the cost of its
     * bins plus the cost of each of its patterns (see 'BinType::pattern_cost'
     * of each problem type). Identical bins stored separately are charged
     * separately: grouping them is the responsibility of the algorithms.
     * The order in which the bins are used doesn't matter. The cost of every
     * bin type must be set explicitly.
     *
     * Unless an algorithm handles the pattern costs, the algorithms optimize it
     * as 'VariableSizedBinPacking'.
     */
    VariableSizedBinPackingCuttingCost,
    /**
     * Knapsack in which the leftovers of the bins are valued (see
     * 'LeftoverValueType').
     *
     * The profit of the packed items plus a refund for the leftover of each
     * bin containing items (see 'Instance::leftover_refund' of each problem
     * type) is maximized. A bin without items gets no refund.
     *
     * It is the objective of the pricing subproblems of the column
     * generation for 'VariableSizedBinPackingWithLeftovers'.
     */
    KnapsackWithLeftovers,
};

/**
 * Return 'true' iff an objective is 'Knapsack' or 'KnapsackWithLeftovers':
 * the items don't all have to be packed.
 */
inline bool is_knapsack(Objective objective)
{
    return objective == Objective::Knapsack
        || objective == Objective::KnapsackWithLeftovers;
}

/**
 * Return 'true' iff an objective is optimized as variable-sized bin packing:
 * 'VariableSizedBinPacking', 'VariableSizedBinPackingWithLeftovers' or
 * 'VariableSizedBinPackingCuttingCost'.
 */
inline bool is_variable_sized_bin_packing(Objective objective)
{
    return objective == Objective::VariableSizedBinPacking
        || objective == Objective::VariableSizedBinPackingWithLeftovers
        || objective == Objective::VariableSizedBinPackingCuttingCost;
}

/**
 * Get the objective of a onedimensional sub-instance built from an instance
 * of another problem type: the leftovers and the patterns of the
 * onedimensional sub-instance are not those of the original instance, so
 * 'VariableSizedBinPackingWithLeftovers' and
 * 'VariableSizedBinPackingCuttingCost' become 'VariableSizedBinPacking'.
 */
inline Objective onedimensional_subproblem_objective(Objective objective)
{
    return (objective == Objective::VariableSizedBinPackingWithLeftovers
            || objective == Objective::VariableSizedBinPackingCuttingCost)?
        Objective::VariableSizedBinPacking:
        objective;
}

/**
 * Get a bound on the cutting cost of the solutions of an instance with the
 * 'VariableSizedBinPackingCuttingCost' objective from a bound on the cost of
 * their bins: if at least one copy must be packed ('copies_min' > 0), a
 * solution has at least one pattern, so the smallest pattern cost of the bin
 * types is added.
 *
 * The algorithms which compute a bound on the cost of the bins (the bound of
 * the 'VariableSizedBinPacking' objective) use it to update the bound on the
 * cutting cost instead.
 */
template <typename Instance>
Profit variable_sized_bin_packing_cutting_cost_bound(
        const Instance& instance,
        Profit bins_cost_bound)
{
    bool has_mandatory_copies = false;
    for (ItemTypeId item_type_id = 0;
            item_type_id < instance.number_of_item_types();
            ++item_type_id) {
        if (instance.item_type(item_type_id).copies_min > 0) {
            has_mandatory_copies = true;
            break;
        }
    }
    if (!has_mandatory_copies || instance.number_of_bin_types() == 0)
        return bins_cost_bound;
    Profit pattern_cost_bound = instance.bin_type(0).pattern_cost;
    for (BinTypeId bin_type_id = 1;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id) {
        pattern_cost_bound = (std::min)(
                pattern_cost_bound,
                instance.bin_type(bin_type_id).pattern_cost);
    }
    return bins_cost_bound + pattern_cost_bound;
}

std::istream& operator>>(
        std::istream& in,
        Objective& objective);

std::ostream& operator<<(
        std::ostream& os,
        Objective objective);

/**
 * Read the value of an enum (with its 'operator>>') from the string 'value'
 * of the field 'name' of an instance file.
 *
 * Throw if the value is not recognized.
 */
template <typename Enum>
Enum read_enum(
        const std::string& value,
        const std::string& name)
{
    std::stringstream ss(value);
    Enum e;
    ss >> e;
    if (ss.fail()) {
        throw std::invalid_argument(
                "unrecognized \"" + name + "\" value \"" + value + "\".");
    }
    return e;
}


struct AbstractBinType
{
    BinTypeId id;
    Profit cost;
    BinPos copies;
};


template <typename Instance, typename Solution>
class SolutionPool
{

public:

    struct Entry {
        Solution solution;
        std::string label;
    };

private:

    struct EntryComparator {
        bool operator()(const Entry& e1, const Entry& e2) const {
            if (e1.solution < e2.solution)
                return false;
            if (e2.solution < e1.solution)
                return true;
            for (ItemTypeId item_type_id = 0;
                    item_type_id < e1.solution.instance().number_of_item_types();
                    ++item_type_id)
                if (e1.solution.item_copies(item_type_id)
                        != e2.solution.item_copies(item_type_id))
                    return e1.solution.item_copies(item_type_id)
                        < e2.solution.item_copies(item_type_id);
            return false;
        }
    };

public:

    SolutionPool(const Instance& instance, Counter size_max):
        size_max_(size_max),
        best_{Solution(instance), ""},
        worst_{Solution(instance), ""}
    {
        solutions_.insert({Solution(instance), ""});
    }

    virtual ~SolutionPool() { }

    const std::set<Entry, EntryComparator>& solutions() const { return solutions_; };

    const Solution& best() const { return best_.solution; }
    const std::string& best_label() const { return best_.label; }
    const Solution& worst() const { return worst_.solution; }

    /**
     * Add a solution to the solution pool.
     *
     * Return -1 if the solution is not added
     *        +1 if the solution is the new best solution
     *         0 if the solution is added but is not the new best solution.
     */
    int add(
            const Solution& solution,
            const std::string& label = "")
    {
        // If the solution is worse than the worst solution of the pool, stop.
        if ((Counter)solutions_.size() >= size_max_)
            if (!(worst_.solution < solution))
                return -1;

        // Check again after mutex lock.
        if ((Counter)solutions_.size() >= size_max_) {
            if (!(worst_.solution < solution)) {
                return -1;
            }
        }

        // Add new solution to solution pool.
        auto res = solutions_.insert({solution, label});
        if (!res.second)
            return -1;

        bool new_best = res.first == solutions_.begin();

        // If the pool size is now above its maximum allowed size, remove worst
        // solutions from it.
        if ((Counter)solutions_.size() > size_max_)
            solutions_.erase(std::prev(solutions_.end()));

        // Update best_ and worst_.
        best_ = *solutions_.begin();
        worst_ = *std::prev(solutions_.end());

        return (new_best)? 1: 0;
    }

    /**
     * Replace the best solution of the pool by a solution which is equivalent
     * to it: with the same value for the objective, and the same item copies.
     *
     * It is used by the post-processes which improve a solution on a
     * criterion which is not part of the objective, e.g. its leftovers.
     *
     * Return 'false', without changing the pool, if the solution is not
     * equivalent to the best solution.
     */
    bool replace_best(
            const Solution& solution,
            const std::string& label = "")
    {
        Entry entry = {solution, label};
        EntryComparator comparator;
        if (comparator(entry, best_) || comparator(best_, entry))
            return false;
        solutions_.erase(solutions_.begin());
        solutions_.insert(entry);
        best_ = *solutions_.begin();
        worst_ = *std::prev(solutions_.end());
        return true;
    }

private:

    Counter size_max_;
    std::set<Entry, EntryComparator> solutions_;
    Entry best_;
    Entry worst_;

};

/**
 * Print a "Primal bound" / "Dual bound" / "Gap" block for a pair of bound
 * values on the same scale (which one is the primal and which is the dual
 * doesn't matter here: only their difference relative to the primal value is
 * used).
 */
template <typename T>
void write_bound(
        std::ostream& os,
        int width,
        T primal_bound,
        T dual_bound)
{
    os << std::setw(width) << std::left << "Primal bound: " << primal_bound << std::endl;
    os << std::setw(width) << std::left << "Dual bound: " << dual_bound << std::endl;
    double gap = (primal_bound != 0)?
        100.0 * std::abs((double)primal_bound - (double)dual_bound) / std::abs((double)primal_bound):
        ((dual_bound != 0)? 100.0: 0.0);
    os << std::setw(width) << std::left << "Gap: " << gap << "%" << std::endl;
}

/**
 * Prefix the label of a bound found by a sub-algorithm with 'prefix', which
 * identifies the sub-algorithm, e.g. "TS" + "q 32" gives "TS q 32".
 */
inline std::string prefix_label(
        const std::string& prefix,
        const std::string& label)
{
    if (prefix.empty())
        return label;
    if (label.empty())
        return prefix;
    return prefix + " " + label;
}

/**
 * Label of a solution or a bound of an instance reduced by a reduction: the
 * one found on the reduced instance, or "reduction" if none was found, e.g.
 * when the reduction solves the whole instance.
 */
inline std::string reduction_label(const std::string& label)
{
    return (label.empty())? "reduction": label;
}

/**
 * Atomic value which can be copied, so that the structures which contain it can
 * be copied too.
 */
template <typename T>
struct CopyableAtomic: std::atomic<T>
{
    CopyableAtomic(T value = T()): std::atomic<T>(value) { }

    CopyableAtomic(const CopyableAtomic& other): std::atomic<T>(other.load()) { }

    CopyableAtomic& operator=(const CopyableAtomic& other)
    {
        this->store(other.load());
        return *this;
    }

    using std::atomic<T>::operator=;
};

/**
 * Output stucture for packing optimization algorithms.
 */
template <typename Instance, typename Solution>
struct Output: optimizationtools::Output
{
    Output(const Instance& instance):
        solution_pool(instance, 1) { }


    /** Solution pool. */
    SolutionPool<Instance, Solution> solution_pool;

    /** Elapsed time. */
    double time = 0.0;

    /**
     * Maximum memory used by the process during the optimization, in
     * mebibytes.
     *
     * It is only measured if a memory limit is set, once per second: it is 0
     * without a memory limit, or if the optimization ends before the first
     * measure. The optimization has been stopped because of the memory limit
     * iff a memory limit is set and this value is greater than or equal to it.
     *
     * It is atomic since it is updated by the thread which monitors the memory
     * usage.
     */
    CopyableAtomic<Megabytes> maximum_memory_megabytes = 0;


    virtual nlohmann::json to_json() const
    {
        nlohmann::json json = {
            {"Solution", solution_pool.best().to_json()},
            {"SolutionLabel", solution_pool.best_label()},
            {"Time", time}
        };
        if (maximum_memory_megabytes > 0)
            json["MaximumMemory"] = maximum_memory_megabytes.load();
        return json;
    }

    virtual int format_width() const
    {
        // Fits "Is proven infeasible: ", now printed for every objective
        // (not just 'Feasibility'), and "Primal bound: ", the longest of
        // the "Primal bound" / "Dual bound" / "Gap" lines printed for every
        // other objective.
        return 23;
    }

    virtual void format(std::ostream& os) const
    {
        int width = format_width();
        os
            << std::setw(width) << std::left << "Time (s): " << time << std::endl
            ;
        if (maximum_memory_megabytes > 0)
            os << std::setw(width) << std::left << "Maximum memory (MiB): " << maximum_memory_megabytes << std::endl;
    }
};

template <typename Instance, typename Solution, typename Output = packingsolver::Output<Instance, Solution>>
using NewSolutionCallback = std::function<void(const Output&)>;

template <typename Instance, typename Solution, typename Output = packingsolver::Output<Instance, Solution>>
struct Parameters: optimizationtools::Parameters
{
    /** Maximum size of the solution pool. */
    Counter maximum_size_of_the_solution_pool = 1;

    /**
     * New solution callback: called each time a better solution or a better
     * bound is found.
     *
     * The calls never overlap, but may come from different threads. The output
     * is only valid during the call.
     */
    NewSolutionCallback<Instance, Solution, Output> new_solution_callback = [](const Output&) { };

    /** JSON search tree path. */
    std::string json_search_tree_path;

    /**
     * Prefix of the MPS file(s) to export the model(s) of every MILP
     * solved during the search to, before solving each one (left empty,
     * the default, to not export anything).
     *
     * An algorithm that solves a MILP appends its own suffix to this
     * prefix - at least its own name, and, where it solves more than one
     * MILP itself (e.g. a sequential scheme trying successive candidate
     * bin counts), whatever distinguishes each one - then writes to
     * '<prefix><its own suffix>.mps'. An algorithm that calls into another
     * MILP-solving algorithm forwards this prefix, extended with its own
     * suffix, into that algorithm's own parameters, so the full chain ends
     * up encoded in the final file name.
     */
    std::string mps_prefix;

    /**
     * Prefix of the files to write the logs of the MILP solver to (left
     * empty, the default, to not write anything).
     *
     * As for 'mps_prefix', an algorithm that solves a MILP appends its own
     * suffix to this prefix, and the log of each MILP is written to
     * '<prefix><its own suffix>.log'. The MILPs solved in the pricing
     * subproblems of the column generation algorithm don't write their logs.
     */
    std::string milp_logs_prefix;

    /**
     * Prefix of the files to export the instances of the 'PricingType::Dual'
     * pricing calls of the column generation algorithm to, before solving
     * each one (left empty, the default, to not export anything).
     *
     * The instances are written to '<prefix>_<number>.json', numbered from 0
     * in the order of the calls, with the knapsack goal and cutoff of the
     * call.
     */
    std::string dual_pricing_instances_prefix;

    /**
     * Path of the file to write the messages of the column generation
     * algorithm to (left empty, the default, to not write anything).
     *
     * They are the messages of its limited discrepancy search, with the
     * iterations of the column generation at its root node. With the
     * sequential feasibility scheme, the messages of the successive calls
     * are written one after the other.
     */
    std::string column_generation_messages_path;
};

template <typename Instance>
double largest_bin_space(const Instance& instance)
{
    double space_max = 0;
    for (BinTypeId bin_type_id = 0;
            bin_type_id < instance.number_of_bin_types();
            ++bin_type_id)
        if (space_max < instance.bin_type(bin_type_id).space())
            space_max = instance.bin_type(bin_type_id).space();
    return space_max;
}

/**
 * Return a copy of the solution with identical bins grouped together.
 *
 * Bins with the same bin type and the same content (items / stacks / nodes at
 * the same positions) are merged into a single SolutionBin with the combined
 * copy count.  The domain-specific Solution must provide operator== on
 * SolutionBin.
 */
template <typename Solution>
Solution group_identical_bins(const Solution& solution)
{
    struct BinGroup
    {
        BinPos original_bin_pos;
        BinPos total_copies;
    };
    std::vector<BinGroup> groups;

    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const auto& bin = solution.bin(bin_pos);
        bool found = false;
        for (BinGroup& group: groups) {
            if (solution.bin(group.original_bin_pos) == bin) {
                group.total_copies += bin.copies;
                found = true;
                break;
            }
        }
        if (!found)
            groups.push_back({bin_pos, bin.copies});
    }

    Solution grouped_solution(solution.instance());
    for (const BinGroup& group: groups)
        grouped_solution.append_bin(solution, group.original_bin_pos, group.total_copies);
    return grouped_solution;
}

/**
 * Given a solution that may violate the "bin usage order" constraint (every
 * bin type used before the last one actually used must be used up entirely -
 * see e.g. 'onedimensional::Solution::bin_type_order_feasible'), return an
 * equivalent solution that satisfies it: every bin type used before the last
 * one actually used in 'solution' gets all of its 'copies' included (even
 * the empty ones).
 *
 * Bin instances of the same type are interchangeable (identical capacity),
 * so 'solution's own non-empty bins of a given type are simply carried
 * over, in order, into that many of the type's slots; any remaining slots
 * (for types before the last used one) are left empty. The domain-specific
 * Solution must provide 'append_bin' (see 'group_identical_bins') and
 * 'append_empty_bin(bin_type_id, copies)'.
 *
 * Useful when assembling a solution from a source that has no reason to
 * respect this order on its own - e.g. 'onedimensional::milp_assignment's
 * sequential feasibility scheme, whose recursive 'Feasibility' sub-MILP
 * calls create no 'y' variable and so silently drop any bin instance that
 * ends up empty, which could otherwise make a candidate look satisfiable by
 * skipping mandatory earlier bin types.
 */
template <typename Solution>
Solution enforce_bin_type_order(const Solution& solution)
{
    const auto& instance = solution.instance();

    BinTypeId last_used_bin_type_id = -1;
    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        last_used_bin_type_id = std::max(
                last_used_bin_type_id,
                solution.bin(bin_pos).bin_type_id);
    }
    if (last_used_bin_type_id == -1)
        return solution;

    // Flatten 'solution's non-empty bins into one entry per physical bin
    // instance (a bin with 'copies' > 1 stands for that many identical
    // physical bins), grouped by bin type.
    std::vector<std::vector<BinPos>> solution_bin_positions(instance.number_of_bin_types());
    for (BinPos bin_pos = 0;
            bin_pos < solution.number_of_different_bins();
            ++bin_pos) {
        const auto& bin = solution.bin(bin_pos);
        for (BinPos copy = 0; copy < bin.copies; ++copy)
            solution_bin_positions[bin.bin_type_id].push_back(bin_pos);
    }

    Solution new_solution(instance);
    for (BinTypeId bin_type_id = 0;
            bin_type_id <= last_used_bin_type_id;
            ++bin_type_id) {
        const std::vector<BinPos>& positions = solution_bin_positions[bin_type_id];
        // Every bin type strictly before the last used one must have all of
        // its copies present (even empty ones); the last used type itself
        // only needs however many 'solution' actually placed.
        BinPos target_copies = (bin_type_id < last_used_bin_type_id)?
            instance.bin_type(bin_type_id).copies:
            (BinPos)positions.size();
        for (BinPos copy = 0; copy < (BinPos)positions.size() && copy < target_copies; ++copy)
            new_solution.append_bin(solution, positions[copy], 1);
        if (target_copies > (BinPos)positions.size())
            new_solution.append_empty_bin(bin_type_id, target_copies - (BinPos)positions.size());
    }
    return new_solution;
}

}
