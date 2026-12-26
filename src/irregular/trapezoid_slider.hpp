#pragma once

#include "irregular/trapezoid_set.hpp"

#include <limits>
#include <vector>

namespace packingsolver
{
namespace irregular
{

/**
 * Position of a trapezoid set whose supported part rests on a supporting
 * part.
 */
struct SlidePosition
{
    /** Current element of the supporting part. */
    ElementPos supporting_part_element_pos = 0;

    /** Current element of the supported part. */
    ElementPos supported_part_element_pos = 0;

    /** x-coordinate of the trapezoid set. */
    LengthDbl x = 0.0;

    /** y-coordinate of the trapezoid set. */
    LengthDbl y = 0.0;
};

/**
 * Slide a trapezoid, whose supported part rests on a supporting part, along
 * the supporting part, to the right, following the slopes of both parts,
 * until it doesn't intersect 'trapezoid_to_avoid' anymore.
 *
 * 'current_trapezoid' is the trapezoid at 'position'; it is moved with it.
 *
 * Returns 'true' iff the position has been updated. If the end of both parts
 * has been reached, both element positions of 'position' are equal to the
 * number of elements of their part.
 */
bool slide_trapezoid(
        SlidePosition& position,
        const Shape& supporting_shape,
        const Shape& supported_shape,
        const GeneralizedTrapezoid& trapezoid_to_avoid,
        GeneralizedTrapezoid& current_trapezoid);

/** Trapezoid of an obstacle. */
inline const GeneralizedTrapezoid& obstacle_trapezoid(
        const GeneralizedTrapezoid& trapezoid)
{
    return trapezoid;
}

/** Trapezoid of an obstacle storing it in a 'trapezoid' attribute. */
template <typename Obstacle>
inline const GeneralizedTrapezoid& obstacle_trapezoid(
        const Obstacle& obstacle)
{
    return obstacle.trapezoid;
}

/** Defect of an obstacle: none. */
inline DefectId obstacle_defect_id(
        const GeneralizedTrapezoid&)
{
    return -1;
}

/**
 * Defect of an obstacle storing it in a 'defect_id' attribute, '-1' if the
 * obstacle is not a defect.
 */
template <typename Obstacle>
inline DefectId obstacle_defect_id(
        const Obstacle& obstacle)
{
    return obstacle.defect_id;
}

/**
 * Class to slide a trapezoid set, whose supported part rests on a supporting
 * part, along the supporting part, to the right, until it doesn't overlap a
 * set of obstacles.
 *
 * Each move is the smallest one getting a trapezoid of the set out of an
 * obstacle, so the final position is the first position along the supporting
 * part, at or after the initial one, without overlap, whatever the order in
 * which the obstacles are considered.
 *
 * Thus, each pass over the obstacles only considers the ones which
 * intersect the bounding box of the trapezoid set at its position at the
 * start of the pass: the obstacles it reaches during the pass are considered
 * by the next one, which a move triggers.
 *
 * The slide fails if the end of the supporting or of the supported part is
 * reached, or if the trapezoid set goes beyond 'x_max'.
 */
class TrapezoidSetSlider
{

public:

    /**
     * Constructor.
     *
     * 'supporting_shape' must be given at its actual position.
     */
    TrapezoidSetSlider(
            const TrapezoidSet& trapezoid_set,
            const Shape& supporting_shape,
            const Shape& supported_shape,
            LengthDbl x_max):
        trapezoid_set_(trapezoid_set),
        supporting_shape_(supporting_shape),
        supported_shape_(supported_shape),
        x_max_(x_max) { }

    /**
     * Initial position: the first point of the supported part on the first
     * point of the supporting part.
     */
    SlidePosition initial_position() const
    {
        SlidePosition position;
        position.x = supporting_shape_.elements.front().start.x - supported_shape_.elements.front().start.x;
        position.y = supporting_shape_.elements.front().start.y - supported_shape_.elements.front().start.y;
        return position;
    }

    /** Return 'true' iff the end of both parts has been reached. */
    inline bool end_of_support(const SlidePosition& position) const
    {
        return position.supporting_part_element_pos == supporting_shape_.elements.size()
            && position.supported_part_element_pos == supported_shape_.elements.size();
    }

    /** Return 'true' iff the trapezoid set goes beyond 'x_max'. */
    inline bool out_of_bounds(const SlidePosition& position) const
    {
        return strictly_greater(position.x + trapezoid_set_.x_max, x_max_);
    }

    /**
     * Slide the trapezoid set until it doesn't overlap the obstacles.
     *
     * Return 'false' if the slide failed.
     */
    template <typename Obstacle>
    bool slide(
            SlidePosition& position,
            const std::vector<Obstacle>& obstacles) const
    {
        for (;;) {
            bool moved = false;
            if (!pass(position, obstacles, moved))
                return false;
            if (!moved)
                return true;
        }
    }

    /**
     * Slide the trapezoid set until it overlaps neither the obstacles of
     * the first group nor the ones of the second group.
     *
     * Return 'false' if the slide failed.
     */
    template <typename Obstacle1, typename Obstacle2>
    bool slide(
            SlidePosition& position,
            const std::vector<Obstacle1>& obstacles_1,
            const std::vector<Obstacle2>& obstacles_2) const
    {
        for (;;) {
            bool moved = false;
            if (!pass(position, obstacles_1, moved))
                return false;
            if (!pass(position, obstacles_2, moved))
                return false;
            if (!moved)
                return true;
        }
    }

    /**
     * Slide the trapezoid set until it is to the right of the vertical line
     * of abscissa 'x_wall'.
     *
     * 'y_min' and 'y_max' are the bounds of the bin; 'x_far' is an abscissa
     * far enough to the left of the bin.
     *
     * Return 'false' if the slide failed.
     */
    bool slide_right_of(
            SlidePosition& position,
            LengthDbl x_wall,
            LengthDbl x_far,
            LengthDbl y_min,
            LengthDbl y_max) const;

private:

    /** Trapezoid set. */
    const TrapezoidSet& trapezoid_set_;

    /** Supporting shape. */
    const Shape& supporting_shape_;

    /** Supported shape. */
    const Shape& supported_shape_;

    /** Maximum x-coordinate of the trapezoid set. */
    LengthDbl x_max_;

    /**
     * 'true' iff the bounding box of the trapezoids of the trapezoid set has
     * been computed.
     */
    mutable bool trapezoids_aabb_computed_ = false;

    /**
     * Bounding box of the trapezoids of the trapezoid set, at position
     * (0, 0).
     */
    mutable AxisAlignedBoundingBox trapezoids_aabb_;

    /** Obstacles considered by the current pass. */
    mutable std::vector<ElementPos> pass_obstacles_;

    /** Compute the bounding box of the trapezoids of the trapezoid set. */
    void compute_trapezoids_aabb() const
    {
        trapezoids_aabb_.x_min = std::numeric_limits<LengthDbl>::infinity();
        trapezoids_aabb_.x_max = -std::numeric_limits<LengthDbl>::infinity();
        trapezoids_aabb_.y_min = std::numeric_limits<LengthDbl>::infinity();
        trapezoids_aabb_.y_max = -std::numeric_limits<LengthDbl>::infinity();
        for (const std::vector<GeneralizedTrapezoid>& shape_trapezoids: trapezoid_set_.shapes) {
            for (const GeneralizedTrapezoid& trapezoid: shape_trapezoids) {
                trapezoids_aabb_.x_min = (std::min)(trapezoids_aabb_.x_min, trapezoid.x_min());
                trapezoids_aabb_.x_max = (std::max)(trapezoids_aabb_.x_max, trapezoid.x_max());
                trapezoids_aabb_.y_min = (std::min)(trapezoids_aabb_.y_min, trapezoid.y_bottom());
                trapezoids_aabb_.y_max = (std::max)(trapezoids_aabb_.y_max, trapezoid.y_top());
            }
        }
        trapezoids_aabb_computed_ = true;
    }

    /**
     * Move each trapezoid of the trapezoid set out of each obstacle, once.
     *
     * 'moved' is set to 'true' if the trapezoid set moved.
     *
     * Return 'false' if the slide failed.
     */
    template <typename Obstacle>
    bool pass(
            SlidePosition& position,
            const std::vector<Obstacle>& obstacles,
            bool& moved) const
    {
        // Obstacles which intersect the bounding box of the trapezoid set.
        // Two trapezoids intersect only if their interiors do (see
        // 'GeneralizedTrapezoid::intersect'), so the obstacles which only
        // touch it are skipped.
        if (!trapezoids_aabb_computed_)
            compute_trapezoids_aabb();
        LengthDbl x_min = trapezoids_aabb_.x_min + position.x;
        LengthDbl x_max = trapezoids_aabb_.x_max + position.x;
        LengthDbl y_min = trapezoids_aabb_.y_min + position.y;
        LengthDbl y_max = trapezoids_aabb_.y_max + position.y;
        pass_obstacles_.clear();
        for (ElementPos obstacle_pos = 0;
                obstacle_pos < (ElementPos)obstacles.size();
                ++obstacle_pos) {
            const GeneralizedTrapezoid& trapezoid = obstacle_trapezoid(obstacles[obstacle_pos]);
            if (trapezoid.x_max() <= x_min
                    || trapezoid.x_min() >= x_max
                    || trapezoid.y_top() <= y_min
                    || trapezoid.y_bottom() >= y_max) {
                continue;
            }
            pass_obstacles_.push_back(obstacle_pos);
        }
        if (pass_obstacles_.empty())
            return true;

        for (ItemShapePos item_shape_pos = 0;
                item_shape_pos < (ItemShapePos)trapezoid_set_.shapes.size();
                ++item_shape_pos) {
            for (const GeneralizedTrapezoid& item_shape_trapezoid: trapezoid_set_.shapes[item_shape_pos]) {
                GeneralizedTrapezoid current_trapezoid = item_shape_trapezoid;
                current_trapezoid.shift_right(position.x);
                current_trapezoid.shift_top(position.y);
                for (ElementPos obstacle_pos: pass_obstacles_) {
                    const Obstacle& obstacle = obstacles[obstacle_pos];
                    // The defects that the quality rule of the item shape
                    // allows it to overlap are not obstacles.
                    if (trapezoid_set_.can_overlap(
                                item_shape_pos,
                                obstacle_defect_id(obstacle))) {
                        continue;
                    }
                    // Same test as the one of 'slide_trapezoid', without
                    // calling it.
                    const GeneralizedTrapezoid& trapezoid = obstacle_trapezoid(obstacle);
                    if (trapezoid.x_max() <= current_trapezoid.x_min()
                            || trapezoid.x_min() >= current_trapezoid.x_max()
                            || trapezoid.y_top() <= current_trapezoid.y_bottom()
                            || trapezoid.y_bottom() >= current_trapezoid.y_top()) {
                        continue;
                    }
                    bool updated = slide_trapezoid(
                            position,
                            supporting_shape_,
                            supported_shape_,
                            obstacle_trapezoid(obstacle),
                            current_trapezoid);
                    if (end_of_support(position))
                        return false;
                    if (updated) {
                        moved = true;
                        if (out_of_bounds(position))
                            return false;
                    }
                }
            }
        }
        return true;
    }

};

}
}
