/**
 * Separation model of the items of a bin, solved by nonlinear programming.
 *
 * The items are decomposed into convex parts, and may be shrunk and rotated:
 * in an item with scale 'lambda', each convex part is scaled by 'lambda'
 * around its center (the average of its vertices), as in the linear
 * separation model; the item is rotated by the angle 'theta' around its
 * reference point, relatively to its current angle.
 *
 * For each pair of convex parts close to each other, a separating line, of
 * normal (cos alpha, sin alpha) and offset c, is a variable of the model: the
 * vertices of the first part must be on one side of the line, and the
 * vertices of the second part on the other side (quasi-phi-functions, see
 * Stoyan, Pankratov and Romanova, 2016). Two convex parts don't overlap iff
 * such a line exists, so no separating edge needs to be selected. The lines
 * are initialized with the separating lines maximizing the gaps (see
 * 'compute_separating_line').
 *
 * A step solves the nonlinear program maximizing the weighted sum of the
 * scales, the items staying in a small box around their current positions
 * and in their rotation ranges. The centers of the parts stay in the bin, so
 * that the scales can always reach 0: the program is always feasible, except
 * when a center is inside an obstacle, or when two centers are closer than
 * the spacing. The linear separation model (see
 * 'linear_programming/separation_model.hpp') follows the same principle, with
 * the directions of the separating lines fixed during a step.
 *
 * The program is solved with Knitro.
 */

#pragma once

#include "irregular/linear_programming/separation_model.hpp"

namespace packingsolver
{
namespace irregular
{

/**
 * Item of a bin in the nonlinear separation model.
 *
 * Unlike in the linear separation model, the angle of the item is updated by
 * a step, within its rotation range.
 */
struct NonlinearSeparationModelItem: SeparationModelItem
{
    /**
     * Range of the rotation of the item allowed in a step, relatively to its
     * current angle, in degrees.
     */
    Angle minimum_rotation = 0.0;
    Angle maximum_rotation = 0.0;
};

class BinNonlinearSeparationModel
{

public:

    /** Parameters of a step. */
    struct StepParameters
    {
        /**
         * Maximum move of an item, in each direction, relatively to the
         * largest side of its bounding box.
         */
        double movement_ratio = 0.05;
    };

    /**
     * Constructor.
     *
     * 'items' gives the item types, the orientations, the fixed items and
     * their positions; the positions of the other items and the scales
     * aren't used.
     */
    BinNonlinearSeparationModel(
            const Instance& instance,
            const InstanceBasicShapeDecomposition& decomposition,
            BinTypeId bin_type_id,
            const std::vector<NonlinearSeparationModelItem>& items);

    /**
     * Return true iff the model supports the items: their shapes, the shapes
     * of the borders and of the defects are made of line segments.
     */
    bool supported() const { return supported_; }

    /**
     * Solve the nonlinear program of a step, and update the positions, the
     * angles and the scales of the items, each item staying in its rotation
     * range.
     *
     * Return false if the nonlinear program hasn't been solved.
     */
    bool step(
            std::vector<NonlinearSeparationModelItem>& items,
            const StepParameters& parameters,
            const optimizationtools::Timer& timer) const;

private:

    /** Convex part of an item or of an obstacle. */
    struct Part
    {
        /**
         * Position of the item in the bin, or -1 for the parts of the
         * obstacles (fixed items, borders and defects).
         */
        ItemPos item_pos = -1;

        /**
         * Vertices, anticlockwise: relatively to the reference point of the
         * item, at full scale and at the current angle, for the parts of the
         * items; in the frame of the bin for the parts of the obstacles.
         */
        std::vector<Point> vertices;

        /**
         * Center of the scaling of the part (average of its vertices), in the
         * same frame as the vertices; {0, 0} for the parts of the obstacles.
         */
        Point center = {0, 0};

        /**
         * Minimum spacing between this part and the parts of the items (for
         * an obstacle).
         */
        LengthDbl spacing = 0.0;

        /** Quality rule of the item shape of the part, '-1' for an obstacle. */
        QualityRule quality_rule = -1;

        /** Type of the defect of the part, '-1' if it is not a defect. */
        DefectTypeId defect_type = -1;
    };

    /**
     * Return true iff two parts may overlap: a part of an item shape and a
     * part of a defect that the quality rule of the item shape allows it to
     * overlap.
     */
    bool may_overlap(
            const Part& part_1,
            const Part& part_2) const
    {
        if (part_1.defect_type != -1)
            return instance_.can_contain(part_2.quality_rule, part_1.defect_type);
        if (part_2.defect_type != -1)
            return instance_.can_contain(part_1.quality_rule, part_2.defect_type);
        return false;
    }

    /** Vertices of a part in a state, in the frame of the bin. */
    std::vector<Point> world_vertices(
            const std::vector<NonlinearSeparationModelItem>& items,
            Counter part_pos) const;

    /** Instance. */
    const Instance& instance_;

    /** Bin type. */
    BinTypeId bin_type_id_;

    /** Parts of the items and of the obstacles. */
    std::vector<Part> parts_;

    /**
     * Vertices of the convex hulls of the items, relatively to their
     * reference points, at full scale and at their current angles.
     */
    std::vector<std::vector<Point>> items_hulls_;

    /**
     * Bounding boxes of the centers of the parts of the items, relatively to
     * their reference points, at their current angles.
     */
    std::vector<AxisAlignedBoundingBox> items_centers_aabbs_;

    /** Item-item minimum spacing. */
    LengthDbl item_spacing_ = 0.0;

    /** Item-bin minimum spacing. */
    LengthDbl bin_spacing_ = 0.0;

    /** Largest minimum spacing. */
    LengthDbl maximum_spacing_ = 0.0;

    /** True iff the model supports the items. */
    bool supported_ = true;

};

}
}
