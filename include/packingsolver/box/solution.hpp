#pragma once

#include "packingsolver/box/instance.hpp"

namespace packingsolver
{
namespace box
{

struct SolutionItem
{
    /** Item type. */
    ItemTypeId item_type_id;

    /** Bottom-left corner of the item. */
    Point bl_corner;

    /** Rotation of the item. */
    Rotation rotation = Rotation::XYZ;
};

inline bool operator==(const SolutionItem& solution_item_1, const SolutionItem& solution_item_2) { return solution_item_1.item_type_id == solution_item_2.item_type_id && solution_item_1.bl_corner == solution_item_2.bl_corner && solution_item_1.rotation == solution_item_2.rotation; }
inline bool operator!=(const SolutionItem& solution_item_1, const SolutionItem& solution_item_2) { return !(solution_item_1 == solution_item_2); }

struct SolutionBin
{
    /** Bin type. */
    BinTypeId bin_type_id;

    /** Number of copies. */
    BinPos copies;

    /** Items. */
    std::vector<SolutionItem> items;

    /** Item weight. */
    Weight weight = 0.0;

    /** Item profit. */
    Profit profit = 0.0;

    /** Resource consumption, indexed by resource_id. */
    std::vector<double> resource_consumption;

    /**
     * True iff the items of the bin are in static mechanical equilibrium
     * (see 'Solution::stable'). Only computed when
     * 'Parameters::static_stability' is set; true otherwise.
     */
    bool stable = true;

    /**
     * True iff the items of the bin satisfy the maximum weights above of
     * their item types (see 'Solution::maximum_weight_above_feasible'). Only
     * computed when an item type has a maximum weight above; true otherwise.
     */
    bool maximum_weight_above_feasible = true;

    /** Leftover value of the bin (see 'leftover_value'). */
    double leftover_value = 0;

    /**
     * Staircase leftover value of the bin: the volume of the bin which is not
     * dominated by an item. An item dominates the points of the box between
     * the origin of the bin and its opposite corner (see 'LeftoverMode' for
     * the dimensions of the bin which are not considered).
     */
    Volume staircase_leftover_value = 0;
};

bool operator==(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);
bool operator!=(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);

/**
 * Solution class for a problem of type "box".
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

    /** Destructor. */
    virtual ~Solution() { }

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

    /** Feasibility with respect to non-'penalize' resource capacities. */
    inline bool resource_feasible() const { return resource_feasible_; }

    /**
     * Static stability: the items of each bin are in static mechanical
     * equilibrium, as rigid bodies whose only external force is their
     * weight (see 'is_statically_stable'). Only computed when
     * 'Parameters::static_stability' is set; true otherwise.
     */
    inline bool stable() const { return stable_; }

    /**
     * Maximum weights above: in each bin, there exist contact forces which
     * balance the items and for which the total force on the top face of
     * each item is at most the maximum weight above of its item type (see
     * 'satisfies_maximum_weights_above'). Only computed when an item type has
     * a maximum weight above; true otherwise.
     */
    inline bool maximum_weight_above_feasible() const { return maximum_weight_above_feasible_; }

    /**
     * Feasibility without the static stability, the maximum weights above and
     * the feasibility callback, the constraints which the algorithms don't
     * model.
     *
     * An algorithm which has explored all its solutions proves the
     * infeasibility of the instance only if none of them is feasible
     * according to this, and the value of its best solution is a bound even
     * if this solution is not 'feasible'.
     */
    inline bool feasible_without_unmodeled_constraints() const
    {
        return item_copies_feasible_
            && resource_feasible_
            && (number_of_infeasible_item_copies_min_ == 0)
            && (number_of_infeasible_bin_copies_min_ == 0);
    }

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

    /** Get the total volume of the bins of the solution. */
    inline Volume bin_volume() const { return bin_volume_; }

    /** Get the total floor area of the bins of the solution. */
    inline Area bin_area() const { return bin_area_; }

    /** Get the total weight of the bins of the solution. */
    inline Weight bin_weight() const { return bin_weight_; }

    /*
     * Getters: stacks
     */

    /** Get the number of stacks in the solution. */
    inline ItemPos number_of_stacks() const { return number_of_stacks_; }

    /** Get the total area of the stacks of the solution. */
    inline Area stack_area() const { return stack_area_; }

    /*
     * Getters: items
     */

    /** Get the number of items in the solution. */
    inline ItemPos number_of_items() const { return number_of_items_; }

    /** Return 'true' iff the solution contains all items. */
    inline bool full() const { return number_of_items() == instance().number_of_items(); }

    /** Get the total volume of the items of the solution. */
    inline Volume item_volume() const { return item_volume_; }

    /** Get the total weight of the items of the solution. */
    inline Weight item_weight() const { return item_weight_; }

    /** Get the profit of the solution. */
    inline Profit profit() const { return item_profit_; }

    /** Get the number of copies of item an item type in the solution. */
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

    /*
     * Getters: others
     */

    /** Get the maximum x of the solution. */
    inline Length x_max() const { return x_max_; }

    /** Get the maximum y of the solution. */
    inline Length y_max() const { return y_max_; }

    /** Get the maximum z of the solution. */
    inline Length z_max() const { return z_max_; }

    /**
     * Get the value of the leftover of the last bin (see 'LeftoverMode' and
     * 'leftover_value').
     */
    inline double leftover_value() const { return leftover_value_; }

    /** Get the staircase leftover value of the last bin of the solution. */
    inline Volume staircase_leftover_value() const { return staircase_leftover_value_; }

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
     * and the volumes of the bins which are not used.
     */
    inline Volume total_staircase_leftover_value() const { return instance().bin_volume() - staircase_dominated_volume_; }

    /** Get the volume of the solution. */
    inline Volume volume() const { return volume_; }

    /*
     * Getters: computed values
     */

    /** Get the volume load of the solution. */
    inline double volume_load() const { return (double)item_volume() / instance().bin_volume(); }

    /** Get the area load of the solution. */
    inline double area_load() const { return (double)stack_area() / instance().bin_area(); }

    /** Get the weight load of the solution. */
    inline double weight_load() const { return (double)item_weight() / instance().bin_weight(); }

    /** Get the item fraction of the solution. */
    inline double item_fraction() const { return (double)number_of_items() / instance().number_of_items(); }

    /** Get the volume fraction of the solution. */
    inline double volume_fraction() const { return (double)item_volume() / instance().item_volume(); }

    /** Get the weight fraction of the solution. */
    inline double weight_fraction() const { return (double)item_weight() / instance().item_weight(); }

    /** Get the waste of the solution. */
    inline Area waste() const { return volume_ - item_volume_; }

    /** Get the fraction of waste of the solution. */
    inline double waste_percentage() const { return (volume() == 0)? 0: (double)waste() / volume(); }

    /** Get the waste of the solution including the residual. */
    inline Area full_waste() const { return bin_volume() - item_volume(); }

    /** Get the fraction of waste of the solution including the residual. */
    inline double full_waste_percentage() const { return (bin_volume() == 0)? 0.0: (double)full_waste() / bin_volume(); }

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
     * Private methods.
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

    /** Feasibility with respect to non-'penalize' resource capacities. */
    bool resource_feasible_ = true;

    /** Static stability. */
    bool stable_ = true;

    /** Maximum weights above. */
    bool maximum_weight_above_feasible_ = true;

    /** Bins. */
    std::vector<SolutionBin> bins_;

    /** Number of bins. */
    BinPos number_of_bins_ = 0;

    /** Number of stacks. */
    BinPos number_of_stacks_ = 0;

    /** Number of items. */
    BinPos number_of_items_ = 0;

    /** Total volume of the solution. */
    Volume volume_ = 0;

    /** Value of the leftover of the last bin. */
    double leftover_value_ = 0.0;

    /** Staircase leftover value of the last bin. */
    Volume staircase_leftover_value_ = 0;

    /**
     * Sum, over the bins of the solution, of the value of the bin minus its
     * leftover value.
     */
    double leftover_value_loss_ = 0;

    /** Net cost of the solution. */
    Profit net_cost_ = 0;

    /**
     * Sum, over the bins of the solution, of the volume dominated by the
     * staircase of their items.
     */
    Volume staircase_dominated_volume_ = 0;

    /** Total volume of the bins of the solution. */
    Volume bin_volume_ = 0;

    /** Total floor area of the bins of the solution. */
    Area bin_area_ = 0;

    /** Total area of the stacks of the solution. */
    Area stack_area_ = 0;

    /** Total weight of the bins of the solution. */
    Weight bin_weight_ = 0;

    /** Cost of the solution. */
    Profit bin_cost_ = 0;

    /** Total volume of the items of the solution. */
    Volume item_volume_ = 0;

    /** Total weight of the items of the solution. */
    Weight item_weight_ = 0;

    /** Profit of the solution. */
    Profit item_profit_ = 0;

    /** Maximum x of the solution. */
    Length x_max_ = 0;

    /** Maximum y of the solution. */
    Length y_max_ = 0;

    /** Maximum z of the solution. */
    Length z_max_ = 0;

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
