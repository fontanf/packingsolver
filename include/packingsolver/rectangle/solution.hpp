#pragma once

#include "packingsolver/rectangle/instance.hpp"

namespace packingsolver
{
namespace rectangle
{

struct SolutionItem
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Position of the bottom-left corner of the item. */
    Point bl_corner;

    /** Whether the item is rotated or not. */
    bool rotate;
};

bool operator==(const SolutionItem& solution_item_1, const SolutionItem& solution_item_2);
bool operator!=(const SolutionItem& solution_item_1, const SolutionItem& solution_item_2);

struct SolutionBin
{
    /** Bin type. */
    BinTypeId bin_type_id;

    /** Number of copies. */
    BinPos copies;

    /** Items. */
    std::vector<SolutionItem> items;

    /** For each group, weight. */
    std::vector<Weight> weight;

    /**
     * For each group, sum of x times weight of all items.
     *
     * This attribute is used to compute the center of gravity of the
     * items.
     */
    std::vector<Weight> weight_weighted_sum;

    /** Resource consumption, indexed by resource_id. */
    std::vector<double> resource_consumption;

    /** Leftover value of the bin (see 'leftover_value'). */
    double leftover_value = 0;

    /**
     * Staircase leftover value of the bin: the area of the bin which is not
     * dominated by an item. An item dominates the points of the rectangle
     * between the bottom-left corner of the bin and its top-right corner
     * (see 'LeftoverMode' for the sides of the bin which are not
     * considered).
     */
    Area staircase_leftover_value = 0;
};

bool operator==(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);
bool operator!=(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);

/**
 * Solution class for a problem of type "rectangle".
 */
class Solution
{

public:

    /*
     * Constructors and destructor.
     */

    /** Standard constructor. */
    Solution(const Instance& instance):
        instance_(&instance),
        bin_copies_(instance.number_of_bin_types(), 0),
        item_copies_(instance.number_of_item_types(), 0)
    {
        for (ItemTypeId item_type_id = 0;
                item_type_id < instance.number_of_item_types();
                ++item_type_id) {
            if (instance.item_type(item_type_id).copies_min > 0)
                number_of_infeasible_item_copies_min_++;
        }
        if (is_variable_sized_bin_packing(instance.objective())) {
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < instance.number_of_bin_types();
                    ++bin_type_id) {
                if (instance.bin_type(bin_type_id).copies_min > 0)
                    number_of_infeasible_bin_copies_min_++;
            }
        }
        feasible_ = (number_of_infeasible_item_copies_min_ == 0)
            && (number_of_infeasible_bin_copies_min_ == 0);
    }

    /** Append a single bin of 'solution' (at 'bin_pos') to this solution. */
    void append_bin(
            const Solution& solution,
            BinPos bin_pos,
            BinPos copies,
            const std::vector<BinTypeId>& bin_type_ids = {},
            const std::vector<ItemTypeId>& item_type_ids = {});

    /** Append every bin of 'solution' to this solution. */
    void append_bins(
            const Solution& solution,
            const std::vector<BinTypeId>& bin_type_ids,
            const std::vector<ItemTypeId>& item_type_ids);

    /** Append 'copies' empty (no items) bins of bin type 'bin_type_id' to this solution. */
    void append_empty_bin(
            BinTypeId bin_type_id,
            BinPos copies);

    /*
     * Getters
     */

    /** Get the instance. */
    inline const Instance& instance() const { return *instance_; }

    /*
     * Getters: feasibility
     */

    /** Feasibility according to the user feasibility callback. */
    inline bool callback_feasible() const { return callback_feasible_; }

    /** Cuts the feasibility callback returned, if any - see 'FeasibilityCallbackResult'. */
    inline const std::vector<Resource>& callback_resources() const { return callback_resources_; }

    /** Overall feasibility. */
    inline bool feasible() const { return feasible_; }

    /*
     * Getters: bins
     */

    /** Get the number of bins in the solution. */
    inline BinPos number_of_bins() const { return number_of_bins_; }

    /** Get the number of different bins in the solution. */
    inline BinPos number_of_different_bins() const { return bins_.size(); }

    /** Get a bin. */
    inline const SolutionBin& bin(BinPos bin_pos) const { return bins_[bin_pos]; }

    /** Get the number of copies of a bin type in the solution. */
    inline BinPos bin_copies(BinTypeId bin_type_id) const { return bin_copies_[bin_type_id]; }

    /** Get the cost of the solution. */
    inline Profit cost() const { return bin_cost_; }

    /** Get the total area of the bins of the solution. */
    inline Area bin_area() const { return bin_area_; }

    /** Get the total weight of the bins of the solution. */
    inline Weight bin_weight() const { return bin_weight_; }

    /*
     * Getters: items
     */

    /** Get the number of items in the solution. */
    inline ItemPos number_of_items() const { return number_of_items_; }

    /** Return 'true' iff the solution contains all items. */
    inline bool full() const { return number_of_items() == instance().number_of_items(); }

    /** Get the total area of the items of the solution. */
    inline Area item_area() const { return item_area_; }

    /** Get the profit of the solution. */
    inline Profit profit() const { return item_profit_; }

    /** Get the number of copies of item 'j' in the solution. */
    inline ItemPos item_copies(ItemTypeId item_type_id) const { return item_copies_[item_type_id]; }

    /**
     * Get the number of item types for which fewer than 'copies_min' copies
     * have been packed.
     */
    inline ItemPos number_of_infeasible_item_copies_min() const { return number_of_infeasible_item_copies_min_; }

    /**
     * Get the number of bin types with fewer copies than their 'copies_min'
     * (variable-sized bin packing objectives only).
     */
    inline BinPos number_of_infeasible_bin_copies_min() const { return number_of_infeasible_bin_copies_min_; }

    /** Return 'true' iff no item type has been packed more than 'copies' times. */
    inline bool item_copies_feasible() const { return item_copies_feasible_; }

    /** Return 'true' iff the solution satisfies the resource capacity constraints. */
    inline bool resource_feasible() const { return resource_feasible_; }

    /** Get the total weight of the items of the solution. */
    inline Weight item_weight() const { return item_weight_; }

    /*
     * Getters: others
     */

    /** Get the maximum x of the solution. */
    inline Length x_max() const { return x_max_; }

    /** Get the maximum y of the solution. */
    inline Length y_max() const { return y_max_; }

    /**
     * Get the value of the leftover of the last bin (see 'LeftoverMode' and
     * 'leftover_value').
     */
    inline double leftover_value() const { return leftover_value_; }

    /** Get the staircase leftover value of the last bin of the solution. */
    inline Area staircase_leftover_value() const { return staircase_leftover_value_; }

    /**
     * Get the sum of the leftover values of all the bins of the instance:
     * the leftover values of the bins of the solution, and the values of the
     * bins which are not used.
     */
    double total_leftover_value() const;

    /**
     * Get the net cost of the solution, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the cost of its bins
     * minus the refunds of their leftovers (see 'Instance::leftover_refund').
     */
    inline Profit net_cost() const { return net_cost_; }

    /**
     * Return 'true' iff the leftovers of the solution are better than the
     * ones of another solution of the same instance: the total leftover value
     * of all the bins of the instance is greater (see
     * 'total_leftover_value'), or it is the same and the total staircase
     * leftover value is greater.
     *
     * It doesn't depend on the objective of the instance; it is used by the
     * leftover post-process.
     */
    bool leftovers_better(const Solution& solution) const;

    /**
     * Get the sum of the staircase leftover values of all the bins of the
     * instance: the staircase leftover values of the bins of the solution,
     * and the areas of the bins which are not used.
     */
    inline Area total_staircase_leftover_value() const { return instance().bin_area() - staircase_dominated_area_; }

    /**
     * Get the area used by the solution: the area of the bins minus the
     * leftover.
     */
    inline Area area() const { return area_; }

    /** Get the area load. */
    inline double area_load() const { return (double)item_area() / instance().bin_area(); }

    /** Get the weight load. */
    inline double weight_load() const { return (double)item_weight() / instance().bin_weight(); }

    /** Get the waste of the solution. */
    inline Area waste() const { return area_ - item_area_; }

    /** Get the fraction of waste of the solution. */
    inline double waste_percentage() const { return(area() == 0.0)? 0: (double)waste() / area(); }

    /** Get the waste of the solution including the residual. */
    inline Area full_waste() const { return bin_area() - item_area(); }

    /** Get the fraction of waste of the solution including the residual. */
    inline double full_waste_percentage() const { return (bin_area() == 0)? 0: (double)full_waste() / bin_area(); }

    /** Get the middle axle overweight. */
    inline ItemPos middle_axle_overweight() const { return middle_axle_overweight_; }

    /** Get the rear axle overweight. */
    inline ItemPos rear_axle_overweight() const { return rear_axle_overweight_; }

    /** Get the load of the least loaded bin (in terms of volume). */
    double least_load() const;

    /**
     * Get the "adjusted" number of bins.
     *
     * This corresponds to the number of bins - 1 + the load of the least
     * loaded bin.
     */
    inline double adjusted_number_of_bins() const { return (number_of_bins() == 0)? 0: number_of_bins() - 1 + least_load(); }

    bool operator<(const Solution& solution) const;

    /*
     * Export
     */

    /** Write the solution to a file. */
    void write(const std::string& certificate_path) const;

    /** Write the solution to a stream, in the same format as 'write(certificate_path)'. */
    void write(std::ostream& os) const;

    /** Export solution characteristics to a JSON structure. */
    nlohmann::json to_json() const;

    /** Write a formatted output of the instance to a stream. */
    void format(
            std::ostream& os,
            int verbosity_level = 1) const;

private:

    /*
     * Private methods
     */

    void update_indicators(
            BinPos bin_pos);

    /*
     * Private attributes.
     */

    /** Instance. */
    const Instance* instance_;

    /** Feasibility according to the user feasibility callback. */
    bool callback_feasible_ = true;

    /** Cuts the feasibility callback returned, if any - see 'FeasibilityCallbackResult'. */
    std::vector<Resource> callback_resources_;

    /** Overall feasibility. */
    bool feasible_ = true;

    /** Bins. */
    std::vector<SolutionBin> bins_;

    /** Number of bins. */
    BinPos number_of_bins_ = 0;

    /** Number of items. */
    ItemPos number_of_items_ = 0;

    /** Area used by the solution: the area of the bins minus the leftover. */
    Area area_ = 0;

    /** Value of the leftover of the last bin. */
    double leftover_value_ = 0.0;

    /** Staircase leftover value of the last bin. */
    Area staircase_leftover_value_ = 0;

    /**
     * Sum, over the bins of the solution, of the value of the bin minus its
     * leftover value.
     */
    double leftover_value_loss_ = 0;

    /** Net cost of the solution. */
    Profit net_cost_ = 0;

    /**
     * Sum, over the bins of the solution, of the area dominated by the
     * staircase of their items.
     */
    Area staircase_dominated_area_ = 0;

    /** Total area of the bins of the solution. */
    Area bin_area_ = 0;

    /** Total weight of the bins of the solution. */
    Weight bin_weight_ = 0;

    /** Total area of the items of the solution. */
    Area item_area_ = 0;

    /** Total weight of the items of the solution. */
    Weight item_weight_ = 0;

    /** Profit of the solution. */
    Profit item_profit_ = 0;

    /** Cost of the solution. */
    Profit bin_cost_ = 0;

    /** Maximum x of the solution. */
    Length x_max_ = 0;

    /** Maximum y of the solution. */
    Length y_max_ = 0;

    /** Number of copies of each bin type in the solution. */
    std::vector<BinPos> bin_copies_;

    /** Number of copies of each item type in the solution. */
    std::vector<ItemPos> item_copies_;

    /**
     * Number of item types for which fewer than 'copies_min' copies have
     * been packed.
     */
    ItemPos number_of_infeasible_item_copies_min_ = 0;

    /**
     * Number of bin types with fewer copies than their 'copies_min'
     * (variable-sized bin packing objectives only).
     */
    BinPos number_of_infeasible_bin_copies_min_ = 0;

    /** 'true' iff no item type has been packed more than 'copies' times. */
    bool item_copies_feasible_ = true;

    /** 'true' iff the solution satisfies the resource capacity constraints. */
    bool resource_feasible_ = true;

    /** Overweight for the middle axle weight constraints. */
    double middle_axle_overweight_ = 0;

    /** Overweight for the rear axle weight constraints. */
    double rear_axle_overweight_ = 0;

    friend class SolutionBuilder;

};

std::ostream& operator<<(
        std::ostream& os,
        const SolutionItem& item);

std::ostream& operator<<(
        std::ostream& os,
        const Solution& solution);

}
}
