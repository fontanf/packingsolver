#pragma once

#include "packingsolver/rectangleguillotine/instance.hpp"

namespace packingsolver
{
namespace rectangleguillotine
{

using SolutionNodeId = int64_t;

/**
 * Depth :
 * * -1: root
 * *  0: bin
 * *  1: 1-cut
 * *  2: 2-cut
 * *  3: 3-cut
 * *  4: 4-cut
 */

struct SolutionNode
{
    SolutionNodeId f;

    Depth d;

    Length l, r, b, t;

    std::vector<SolutionNodeId> children;

    ItemTypeId item_type_id;
};

bool operator==(const SolutionNode& solution_node_1, const SolutionNode& solution_node_2);
bool operator!=(const SolutionNode& solution_node_1, const SolutionNode& solution_node_2);

struct SolutionBin
{
    /** Bin type. */
    BinTypeId bin_type_id;

    /** Number of copies. */
    BinPos copies;

    /** First cut orientation. */
    CutOrientation first_cut_orientation;

    /** Nodes. */
    std::vector<SolutionNode> nodes;

    /** Allowed number of stages (from instance parameters). */
    Counter number_of_stages = 0;

    /** Actual number of stages used: maximum depth of any cut node. */
    Counter number_of_stages_real = 0;

    /**
     * True if this bin contains at least one non-exact cut: a cut node at
     * depth >= number_of_stages whose children are exactly one item and at
     * most one waste node.
     */
    bool cut_type_is_non_exact = false;

    /**
     * True if this bin contains at least one Roadef2018-style cut: a cut
     * node at depth >= number_of_stages with two or more item children.
     */
    bool cut_type_is_roadef2018 = false;

    /** Resource consumption, indexed by resource_id. */
    std::vector<double> resource_consumption;

    /**
     * Value of the leftovers of the bin: the plate after its last 1-cut and
     * the sub-plate after the last 2-cut of its last first-level sub-plate,
     * when they are not used (see 'Parameters::leftover_value_type').
     */
    double leftover_value = 0;
};

bool operator==(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);
bool operator!=(const SolutionBin& solution_bin_1, const SolutionBin& solution_bin_2);

/**
 * Solution class for a problem of type "rectangleguillotine".
 */
class Solution
{

public:

    /*
     * Constructors and destructor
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
     * Getters: feasibilty
     */

    bool number_of_stages_feasible() const { return number_of_stages_feasible_; }

    bool minimum_waste_length_feasible() const { return minimum_waste_length_feasible_; }

    bool minimum_distance_1_cuts_feasible() const { return minimum_distance_1_cuts_feasible_; }

    bool maximum_distance_1_cuts_feasible() const { return maximum_distance_1_cuts_feasible_; }

    bool minimum_distance_2_cuts_feasible() const { return minimum_distance_2_cuts_feasible_; }

    bool maximum_distance_2_cuts_feasible() const { return maximum_distance_2_cuts_feasible_; }

    bool maximum_number_1_cuts_feasible() const { return maximum_number_1_cuts_feasible_; }

    bool maximum_number_2_cuts_feasible() const { return maximum_number_2_cuts_feasible_; }

    bool stacks_feasible() const { return stacks_feasible_; }

    bool defects_feasible() const { return defects_feasible_; }

    bool trims_feasible() const { return trims_feasible_; }

    bool cut_through_defects_feasible() const { return cut_through_defects_feasible_; }

    bool item_copies_feasible() const { return item_copies_feasible_; }

    /** Return 'true' iff the solution satisfies the resource capacity constraints. */
    bool resource_feasible() const { return resource_feasible_; }

    bool callback_feasible() const { return callback_feasible_; }

    /** Cuts the feasibility callback returned, if any - see 'FeasibilityCallbackResult'. */
    const std::vector<Resource>& callback_resources() const { return callback_resources_; }

    bool feasible() const { return feasible_; }

    /*
     * Getters: staging analysis
     */

    /** Allowed number of stages (from instance parameters). */
    Counter number_of_stages() const { return this->number_of_stages_; }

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
    inline Profit cost() const { return cost_; }

    /**
     * Get the cutting cost of the solution, for the
     * 'BinPackingCuttingCost' objective (bins + 1/2/3/4-cuts).
     */
    inline CuttingCost cutting_cost() const { return cutting_cost_; }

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
    inline Profit profit() const { return profit_; }

    /** Get the number of copies of an item type in the solution. */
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

    /*
     * Getters: others
     */

    /** Get the height of the solution. */
    inline Length height() const { return height_; }

    /** Get the width of the solution. */
    inline Length width() const { return width_; }

    /** Get the area of the solution. */
    inline Area area() const { return area_; }

    /** Get the total area of the bins of the solution. */
    inline Area full_area() const { return full_area_; }

    /*
     * Getters: computed values
     */

    /** Get the waste of the solution. */
    inline Area waste() const { return area_ - item_area_; }

    /** Get the fraction of waste of the solution. */
    inline double waste_percentage() const { return (area() == 0)? 0: (double)waste() / area(); }

    /** Get the waste of the solution including the residual. */
    inline Area full_waste() const { return full_area() - item_area(); }

    /** Get the fraction of waste of the solution including the residual. */
    inline double full_waste_percentage() const { return (full_area() == 0)? 0: (double)full_waste() / full_area(); }

    /** Get the second leftover value. */
    inline Area second_leftover_value() const { return second_leftover_value_; }

    /**
     * Get the sum of the leftover values of all the bins of the instance:
     * the leftover values of the bins of the solution (see
     * 'SolutionBin::leftover_value'), and the values of the bins which are
     * not used.
     */
    double total_leftover_value() const;

    /**
     * Get the net cost of the solution, for the
     * 'VariableSizedBinPackingWithLeftovers' objective: the cost of its bins
     * minus the refunds of their leftovers (see 'Instance::leftover_refund').
     */
    inline Profit net_cost() const { return net_cost_; }

    /*
     * Others
     */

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
     * Private attributes
     */

    /** Instance. */
    const Instance* instance_;

    /*
     * Private attributes: feasiblity
     */

    /** Feasibility for the number of stages. */
    bool number_of_stages_feasible_ = true;

    /** Feasibility for the minimum waste length. */
    bool minimum_waste_length_feasible_ = true;

    /** Feasibility for the minimum distance between two consecutive 1-cuts. */
    bool minimum_distance_1_cuts_feasible_ = true;

    /** Feasibility for the maximum distance between two consecutive 1-cuts. */
    bool maximum_distance_1_cuts_feasible_ = true;

    /** Feasibility for the minimum distance between two consecutive 2-cuts. */
    bool minimum_distance_2_cuts_feasible_ = true;

    /** Feasibility for the maximum distance between two consecutive 2-cuts. */
    bool maximum_distance_2_cuts_feasible_ = true;

    /** Feasibility for the maximum number of 1-cuts in a bin. */
    bool maximum_number_1_cuts_feasible_ = true;

    /** Feasibility for the maximum number of 2-cuts in a first-level sub-plate. */
    bool maximum_number_2_cuts_feasible_ = true;

    /** Feasibility for the stacks. */
    bool stacks_feasible_ = true;

    /** Feasibility for the defect intersections. */
    bool defects_feasible_ = true;

    /** Feasibility for the trims: no item in a trim. */
    bool trims_feasible_ = true;

    /** Feasibility for the cut through defects. */
    bool cut_through_defects_feasible_ = true;

    /** Feasibility for item copy limits. */
    bool item_copies_feasible_ = true;

    /** 'true' iff the solution satisfies the resource capacity constraints. */
    bool resource_feasible_ = true;

    /** Feasibility according to the user feasibility callback. */
    bool callback_feasible_ = true;

    /** Cuts the feasibility callback returned, if any - see 'FeasibilityCallbackResult'. */
    std::vector<Resource> callback_resources_;

    /** Overall feasibility. */
    bool feasible_ = true;

    /*
     * Private attributes: bins
     */

    /** Bins. */
    std::vector<SolutionBin> bins_;

    /** Number of bins in the solution. */
    BinPos number_of_bins_ = 0;

    /** Number of copies of each bin type in the solution. */
    std::vector<BinPos> bin_copies_;

    /** Cost of the solution. */
    Profit cost_ = 0;

    /** Cutting cost of the solution, for the 'BinPackingCuttingCost' objective. */
    CuttingCost cutting_cost_ = 0;

    /*
     * Private attributes: items
     */

    /** Number of items in the solution. */
    ItemPos number_of_items_ = 0;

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

    /** Total area of the items of the solution. */
    Area item_area_ = 0;

    /** Profit of the solution. */
    Profit profit_ = 0;

    /*
     * Private attributes: others
     */

    /** Number of stages. */
    Counter number_of_stages_ = 0;

    /** Total area of the solution. */
    Area area_ = 0;

    /** Total area of the bins of the solution. */
    Area full_area_ = 0;

    /** Width of the solution. */
    Length width_ = 0;

    /** Height of the solution. */
    Length height_ = 0;

    /** Value (area) of the second leftover. */
    Area second_leftover_value_ = 0;

    /**
     * Sum, over the bins of the solution, of the value of the bin minus its
     * leftover value.
     */
    double leftover_value_loss_ = 0;

    /** Net cost of the solution. */
    Profit net_cost_ = 0;

    friend class SolutionBuilder;

};

std::ostream& operator<<(
        std::ostream& os,
        const SolutionNode& node);

std::ostream& operator<<(
        std::ostream& os,
        const Solution& solution);

}
}
