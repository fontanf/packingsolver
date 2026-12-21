#include "packingsolver/irregular/instance.hpp"

#include <cmath>
#include <sstream>

using namespace packingsolver;
using namespace packingsolver::irregular;

std::istream& packingsolver::irregular::operator>>(
        std::istream& in,
        LeftoverMode& leftover_mode)
{
    std::string token;
    in >> token;
    if (token == "bottom-left"
            || token == "BottomLeft"
            || token == "bl") {
        leftover_mode = LeftoverMode::BottomLeft;
    } else if (token == "bottom-right"
            || token == "BottomRight"
            || token == "br") {
        leftover_mode = LeftoverMode::BottomRight;
    } else if (token == "top-left"
            || token == "TopLeft"
            || token == "tl") {
        leftover_mode = LeftoverMode::TopLeft;
    } else if (token == "top-right"
            || token == "TopRight"
            || token == "tr") {
        leftover_mode = LeftoverMode::TopRight;
    } else if (token == "left"
            || token == "Left"
            || token == "l") {
        leftover_mode = LeftoverMode::Left;
    } else if (token == "right"
            || token == "Right"
            || token == "r") {
        leftover_mode = LeftoverMode::Right;
    } else if (token == "bottom"
            || token == "Bottom"
            || token == "b") {
        leftover_mode = LeftoverMode::Bottom;
    } else if (token == "top"
            || token == "Top"
            || token == "t") {
        leftover_mode = LeftoverMode::Top;
    } else if (token == "bottom-left-cut"
            || token == "BottomLeftCut"
            || token == "blc") {
        leftover_mode = LeftoverMode::BottomLeftCut;
    } else if (token == "bottom-right-cut"
            || token == "BottomRightCut"
            || token == "brc") {
        leftover_mode = LeftoverMode::BottomRightCut;
    } else if (token == "top-left-cut"
            || token == "TopLeftCut"
            || token == "tlc") {
        leftover_mode = LeftoverMode::TopLeftCut;
    } else if (token == "top-right-cut"
            || token == "TopRightCut"
            || token == "trc") {
        leftover_mode = LeftoverMode::TopRightCut;
    } else if (token == "bottom-left-staircase"
            || token == "BottomLeftStaircase"
            || token == "bls") {
        leftover_mode = LeftoverMode::BottomLeftStaircase;
    } else if (token == "bottom-right-staircase"
            || token == "BottomRightStaircase"
            || token == "brs") {
        leftover_mode = LeftoverMode::BottomRightStaircase;
    } else if (token == "top-left-staircase"
            || token == "TopLeftStaircase"
            || token == "tls") {
        leftover_mode = LeftoverMode::TopLeftStaircase;
    } else if (token == "top-right-staircase"
            || token == "TopRightStaircase"
            || token == "trs") {
        leftover_mode = LeftoverMode::TopRightStaircase;
    } else  {
        in.setstate(std::ios_base::failbit);
    }
    return in;
}

std::ostream& packingsolver::irregular::operator<<(
        std::ostream& os,
        LeftoverMode leftover_mode)
{
    switch (leftover_mode) {
    case LeftoverMode::BottomLeft: {
        os << "BottomLeft";
        break;
    } case LeftoverMode::BottomRight: {
        os << "BottomRight";
        break;
    } case LeftoverMode::TopLeft: {
        os << "TopLeft";
        break;
    } case LeftoverMode::TopRight: {
        os << "TopRight";
        break;
    } case LeftoverMode::Left: {
        os << "Left";
        break;
    } case LeftoverMode::Right: {
        os << "Right";
        break;
    } case LeftoverMode::Bottom: {
        os << "Bottom";
        break;
    } case LeftoverMode::Top: {
        os << "Top";
        break;
    } case LeftoverMode::BottomLeftCut: {
        os << "BottomLeftCut";
        break;
    } case LeftoverMode::BottomRightCut: {
        os << "BottomRightCut";
        break;
    } case LeftoverMode::TopLeftCut: {
        os << "TopLeftCut";
        break;
    } case LeftoverMode::TopRightCut: {
        os << "TopRightCut";
        break;
    } case LeftoverMode::BottomLeftStaircase: {
        os << "BottomLeftStaircase";
        break;
    } case LeftoverMode::BottomRightStaircase: {
        os << "BottomRightStaircase";
        break;
    } case LeftoverMode::TopLeftStaircase: {
        os << "TopLeftStaircase";
        break;
    } case LeftoverMode::TopRightStaircase: {
        os << "TopRightStaircase";
        break;
    }
    }
    return os;
}

bool ItemShape::check() const
{
    if (!shape_orig.shape.check())
        return false;
    for (const Shape& hole: shape_orig.holes)
        if (!hole.check())
            return false;
    return true;
}

std::string ItemShape::to_string(
        Counter indentation) const
{
    std::string s = "\n";
    std::string indent = std::string(indentation, ' ');
    s += indent + "- shape: " + shape_orig.to_string(indentation + 2) + "\n";
    s += "- quality rule: " + std::to_string(quality_rule);
    return s;
}

////////////////////////////////////////////////////////////////////////////////
///////////////////////// Item type, Bin type, Defect //////////////////////////
////////////////////////////////////////////////////////////////////////////////

std::string Defect::to_string(
        Counter indentation) const
{
    std::string indent = std::string(indentation, ' ');
    std::string s = "defect:\n";
    s += "- type: " + std::to_string(type) + "\n";
    s += "- shape: " + shape_orig.to_string(indentation + 2);
    return s;
}

ShapeType ItemType::shape_type() const
{
    // Circle.
    if (shapes.size() == 1
            && shapes.front().shape_scaled.shape.is_circle()
            && shapes.front().shape_scaled.holes.empty())
        return ShapeType::Circle;
    // Square.
    if (shapes.size() == 1
            && shapes.front().shape_scaled.shape.is_square()
            && shapes.front().shape_scaled.holes.empty())
        return ShapeType::Square;
    // Rectangle.
    if (shapes.size() == 1
            && shapes.front().shape_scaled.shape.is_rectangle()
            && shapes.front().shape_scaled.holes.empty())
        return ShapeType::Rectangle;
    // Polygon.
    if (shapes.size() == 1
            && shapes.front().shape_scaled.shape.is_polygon()
            && shapes.front().shape_scaled.holes.empty())
        return ShapeType::Polygon;
    // MultiPolygon.
    bool is_multi_polygon = true;
    for (const ItemShape& item_shape: shapes)
        if (!item_shape.shape_scaled.shape.is_polygon()
                || !item_shape.shape_scaled.holes.empty())
            is_multi_polygon = false;
    if (is_multi_polygon)
        return ShapeType::MultiPolygon;
    // PolygonWithHoles.
    if (shapes.size() == 1) {
        bool is_polygon_with_holes = true;
        if (!shapes.front().shape_scaled.shape.is_polygon())
            is_polygon_with_holes = false;
        for (const Shape& hole: shapes.front().shape_scaled.holes)
            if (!hole.is_polygon())
                is_polygon_with_holes = false;
        if (is_polygon_with_holes)
            return ShapeType::PolygonWithHoles;
    }
    // MultiPolygonWithHoles.
    bool is_multi_polygon_with_holes = true;
    for (const ItemShape& item_shape: shapes) {
        if (!item_shape.shape_scaled.shape.is_polygon())
            is_multi_polygon_with_holes = false;
        for (const Shape& hole: item_shape.shape_scaled.holes)
            if (!hole.is_polygon())
                is_multi_polygon_with_holes = false;
    }
    if (is_multi_polygon_with_holes)
        return ShapeType::MultiPolygonWithHoles;
    // GeneralShape.
    return ShapeType::GeneralShape;
}

AxisAlignedBoundingBox ItemType::compute_min_max(
        Angle angle,
        bool mirror,
        int type) const
{
    for (const DiscreteRotationMinMax& rotation_min_max: discrete_rotations_min_max)
        if (rotation_min_max.angle == angle && rotation_min_max.mirror == mirror)
            return rotation_min_max.aabbs[type];
    AxisAlignedBoundingBox output;
    for (const ItemShape& item_shape: shapes) {
        AxisAlignedBoundingBox aabb =
            (type == 0)? item_shape.shape_orig.shape.compute_min_max(angle, mirror):
            (type == 1)? item_shape.shape_scaled.shape.compute_min_max(angle, mirror):
            item_shape.shape_inflated.shape.compute_min_max(angle, mirror);
        output = merge(output, aabb);
    }
    return output;
}

bool ItemType::has_full_continuous_rotations() const
{
    if (allowed_rotations.size() != 1)
        return false;
    return (allowed_rotations[0].start_angle == 0
            && allowed_rotations[0].end_angle == 360
            && !allowed_rotations[0].mirror);
}

bool ItemType::has_only_discrete_rotations() const
{
    for (const auto& rotation: allowed_rotations)
        if (rotation.start_angle != rotation.end_angle)
            return false;
    return true;
}

std::string ItemType::to_string(
        Counter indentation) const
{
    std::string indent = std::string(indentation, ' ');
    std::string s = "item type:\n";
    if (shapes.size() == 1) {
        s += indent +  "- shape: " + shapes.front().to_string(indentation + 2) + "\n";
    } else if (shapes.size() >= 2) {
        s += indent +  "- shape\n";
        for (const ItemShape& shape: shapes)
            s += indent + "  - " + shape.to_string(indentation + 4) + "\n";
    }
    s += indent + "- angles\n";
    for (AnglePos angle_pos = 0;
            angle_pos < (AnglePos)allowed_rotations.size();
            ++angle_pos) {
        s += indent + "  - "
            + std::to_string(allowed_rotations[angle_pos].start_angle)
            + " -> " + std::to_string(allowed_rotations[angle_pos].end_angle)
            + (allowed_rotations[angle_pos].mirror? " (mirror)": "")
            + "\n";
    }
    s += indent + "- profit " + std::to_string(profit) + "\n";
    s += indent + "- copies " + std::to_string(copies);
    return s;
}

void ItemType::write_svg(
        const std::string& file_path) const
{
    if (file_path.empty())
        return;
    std::ofstream file{file_path};
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + file_path + "\".");
    }

    AxisAlignedBoundingBox aabb = compute_min_max(0.0, false, 2);
    LengthDbl width = (aabb.x_max - aabb.x_min);
    LengthDbl height = (aabb.y_max - aabb.y_min);

    std::string s = "<svg viewBox=\""
        + std::to_string(aabb.x_min)
        + " " + std::to_string(-aabb.y_min - height)
        + " " + std::to_string(width)
        + " " + std::to_string(height)
        + "\" version=\"1.1\" xmlns=\"http://www.w3.org/2000/svg\">\n";
    file << s;

    // Loop through trapezoids of the trapezoid set.
    for (ItemShapePos item_shape_pos = 0;
            item_shape_pos < (ItemShapePos)shapes.size();
            ++item_shape_pos) {
        const auto& item_shape = shapes[item_shape_pos];
        file << "<g>" << std::endl;
        file << item_shape.shape_scaled.to_svg("blue");
        file << item_shape.shape_inflated.to_svg("red");
        //file << "<text x=\"" << std::to_string(x * factor)
        //    << "\" y=\"" << std::to_string(-y * factor)
        //    << "\" dominant-baseline=\"middle\" text-leftover=\"middle\">"
        //    << std::to_string(item_shape_pos)
        //    << "</text>" << std::endl;
        file << "</g>" << std::endl;
    }

    file << "</svg>" << std::endl;
}

std::string BinType::to_string(
        Counter indentation) const
{
    std::string indent = std::string(indentation, ' ');
    std::string s = "bin type:\n";
    s += indent + "- shape: " + shape_scaled.to_string(indentation + 2) + "\n";
    s += indent + "- copies: " + std::to_string(copies) + "\n";
    s += indent + "- defects:" + "\n";
    for (const Defect& defect: defects)
        s += indent + "  - " + defect.to_string(indentation + 4);
    return s;
}

void BinType::write_svg(
        const std::string& file_path) const
{
    if (file_path.empty())
        return;
    std::ofstream file{file_path};
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + file_path + "\".");
    }

    LengthDbl width = (aabb_orig.x_max - aabb_orig.x_min);
    LengthDbl height = (aabb_orig.y_max - aabb_orig.y_min);

    std::string s = "<svg viewBox=\""
        + std::to_string(aabb_orig.x_min)
        + " " + std::to_string(-aabb_orig.y_min - height)
        + " " + std::to_string(width)
        + " " + std::to_string(height)
        + "\" version=\"1.1\" xmlns=\"http://www.w3.org/2000/svg\">\n";
    file << s;

    // Loop through trapezoids of the trapezoid set.
    file << "<g>" << std::endl;
    file << shape_scaled.to_svg();
    //file << "<text x=\"" << std::to_string(x * factor)
    //    << "\" y=\"" << std::to_string(-y * factor)
    //    << "\" dominant-baseline=\"middle\" text-leftover=\"middle\">"
    //    << std::to_string(item_shape_pos)
    //    << "</text>" << std::endl;
    file << "</g>" << std::endl;

    for (const Defect& defect: defects) {
        file << "<g>" << std::endl;
        file << defect.shape_scaled.to_svg();
        file << "</g>" << std::endl;
    }

    file << "</svg>" << std::endl;
}

////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////// Instance ///////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

ShapeWithHoles Instance::item_shape_scaled(
        ItemTypeId item_type_id,
        ItemPos item_shape_pos,
        Angle angle,
        bool mirror) const
{
    ShapeWithHoles shape = item_types_[item_type_id].shapes[item_shape_pos].shape_scaled;
    if (mirror)
        shape = shape.axial_symmetry_y_axis();
    return shape.rotate(angle);
}

ShapeWithHoles Instance::item_shape_orig(
        ItemTypeId item_type_id,
        ItemPos item_shape_pos,
        Angle angle,
        bool mirror) const
{
    ShapeWithHoles shape = item_types_[item_type_id].shapes[item_shape_pos].shape_orig;
    if (mirror)
        shape = shape.axial_symmetry_y_axis();
    return shape.rotate(angle);
}

bool Instance::can_contain(
        QualityRule quality_rule,
        DefectTypeId type) const
{
    if (quality_rule < 0 || quality_rule >= (QualityRule)parameters_.quality_rules.size())
        return false;
    if (type < 0 || type >= (DefectTypeId)parameters_.quality_rules[quality_rule].size())
        return false;
    return parameters_.quality_rules[quality_rule][type];
}

bool Instance::fits_some_bin(
        ItemTypeId item_type_id) const
{
    for (BinTypeId bin_type_id = 0;
            bin_type_id < number_of_bin_types();
            ++bin_type_id) {
        if (item_type_fits_bin_type(item_type_id, bin_type_id))
            return true;
    }
    return false;
}

bool Instance::item_type_fits_bin_type(
        ItemTypeId item_type_id,
        BinTypeId bin_type_id) const
{
    const ItemType& item_type = this->item_type(item_type_id);
    if (!item_type.has_only_discrete_rotations())
        return true;
    const BinType& bin_type = this->bin_type(bin_type_id);
    LengthDbl bin_width = bin_type.aabb_orig.x_max - bin_type.aabb_orig.x_min;
    LengthDbl bin_height = bin_type.aabb_orig.y_max - bin_type.aabb_orig.y_min;
    for (const AllowedRotation& allowed_rotation: item_type.allowed_rotations) {
        AxisAlignedBoundingBox item_aabb = item_type.compute_min_max(
                allowed_rotation.start_angle,
                allowed_rotation.mirror);
        LengthDbl item_width = item_aabb.x_max - item_aabb.x_min;
        LengthDbl item_height = item_aabb.y_max - item_aabb.y_min;
        if (item_width <= bin_width && item_height <= bin_height)
            return true;
    }
    return false;
}

bool Instance::resources_matter() const
{
    return number_of_bin_types() == 1
        && bin_type(0).number_of_resources() > 0;
}

std::ostream& Instance::format(
        std::ostream& os,
        int verbosity_level) const
{
    if (verbosity_level >= 1) {
        os
            << "Objective:                    " << objective() << std::endl
            << "Number of item types:         " << number_of_item_types() << std::endl
            << "Number of items:              " << number_of_items() << std::endl
            << "Number of fixed items:        " << this->number_of_fixed_items() << std::endl
            << "Number of bin types:          " << number_of_bin_types() << std::endl
            << "Number of bins:               " << number_of_bins() << std::endl
            << "Number of defects:            " << number_of_defects() << std::endl
            << "Number of rectangular items:  " << number_of_rectangular_items_ << std::endl
            << "Number of circular items:     " << number_of_circular_items_ << std::endl
            << "Item-item minimum spacing:    " << parameters().item_item_minimum_spacing << std::endl
            << "Open dim. XY aspect ratio:    " << parameters().open_dimension_xy_aspect_ratio << std::endl
            ;
        if (objective() == Objective::BinPackingWithLeftovers) {
            os
                << "Leftover mode:                " << parameters().leftover_mode << std::endl
                << "Leftover value type:          " << parameters().leftover_value_type << std::endl
                << "Leftover all bins:            " << parameters().leftover_all_bins << std::endl
                ;
        }
        os
            << "Total item area:              " << item_area() << std::endl
            << "Smallest item area:           " << smallest_item_area() << std::endl
            << "Largest item area:            " << largest_item_area() << std::endl
            << "Total item profit:            " << item_profit() << std::endl
            << "Largest item profit:          " << largest_item_profit() << std::endl
            << "Largest item copies:          " << largest_item_copies() << std::endl
            << "Total bin area:               " << bin_area() << std::endl
            << "Largest bin cost:             " << largest_bin_cost() << std::endl
            ;
    }

    if (verbosity_level >= 2) {
        os
            << std::endl
            << std::setw(12) << "Bin type"
            << std::setw(12) << "Area"
            << std::setw(12) << "Cost"
            << std::setw(12) << "Copies"
            << std::setw(12) << "Copies min"
            << std::setw(12) << "Spacing"
            << std::endl
            << std::setw(12) << "--------"
            << std::setw(12) << "----"
            << std::setw(12) << "----"
            << std::setw(12) << "------"
            << std::setw(12) << "----------"
            << std::setw(12) << "-------"
            << std::endl;
        for (BinTypeId bin_type_id = 0;
                bin_type_id < this->number_of_bin_types();
                ++bin_type_id) {
            const BinType& bin_type = this->bin_type(bin_type_id);
            os
                << std::setw(12) << bin_type_id
                << std::setw(12) << bin_type.area_orig
                << std::setw(12) << bin_type.cost
                << std::setw(12) << bin_type.copies
                << std::setw(12) << bin_type.copies_min
                << std::setw(12) << bin_type.item_bin_minimum_spacing
                << std::endl;
        }

        if (this->number_of_defects() > 0) {
            os
                << std::endl
                << std::setw(12) << "Bin type"
                << std::setw(12) << "Defect"
                << std::setw(12) << "Type"
                << std::setw(12) << "Spacing"
                << std::endl
                << std::setw(12) << "--------"
                << std::setw(12) << "------"
                << std::setw(12) << "----"
                << std::setw(12) << "-------"
                << std::endl;
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < number_of_bin_types();
                    ++bin_type_id) {
                const BinType& bin_type = this->bin_type(bin_type_id);
                for (DefectId defect_id = 0;
                        defect_id < (DefectId)bin_type.defects.size();
                        ++defect_id) {
                    const Defect& defect = bin_type.defects[defect_id];
                    os
                        << std::setw(12) << bin_type_id
                        << std::setw(12) << defect_id
                        << std::setw(12) << defect.type
                        << std::setw(12) << defect.item_defect_minimum_spacing
                        << std::endl;
                }
            }
        }

        os
            << std::endl
            << std::setw(12) << "Item type"
            << std::setw(12) << "Shape type"
            << std::setw(12) << "Area"
            << std::setw(12) << "Profit"
            << std::setw(12) << "Copies"
            << std::setw(12) << "# shapes"
            << std::endl
            << std::setw(12) << "---------"
            << std::setw(12) << "----------"
            << std::setw(12) << "----"
            << std::setw(12) << "------"
            << std::setw(12) << "------"
            << std::setw(12) << "--------"
            << std::endl;
        for (ItemTypeId item_type_id = 0;
                item_type_id < this->number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = this->item_type(item_type_id);
            os
                << std::setw(12) << item_type_id
                << std::setw(12) << shape2str(item_type.shape_type())
                << std::setw(12) << item_type.area_orig
                << std::setw(12) << item_type.profit
                << std::setw(12) << item_type.copies
                << std::setw(12) << item_type.shapes.size()
                << std::endl;
        }

        if (this->last_bin_with_fixed_items() >= 0) {
            os
                << std::endl
                << std::setw(12) << "Bin type"
                << std::setw(12) << "Item type"
                << std::setw(12) << "Angle"
                << std::setw(12) << "Mirror"
                << std::setw(12) << "X"
                << std::setw(12) << "Y"
                << std::endl
                << std::setw(12) << "--------"
                << std::setw(12) << "---------"
                << std::setw(12) << "-----"
                << std::setw(12) << "------"
                << std::setw(12) << "-"
                << std::setw(12) << "-"
                << std::endl;
            for (BinTypeId bin_type_id = 0;
                    bin_type_id < this->number_of_bin_types();
                    ++bin_type_id) {
                const BinType& bin_type = this->bin_type(bin_type_id);
                for (const FixedItem& fixed_item: bin_type.fixed_items) {
                    os
                        << std::setw(12) << bin_type_id
                        << std::setw(12) << fixed_item.item_type_id
                        << std::setw(12) << fixed_item.angle
                        << std::setw(12) << fixed_item.mirror
                        << std::setw(12) << fixed_item.bl_corner.x
                        << std::setw(12) << fixed_item.bl_corner.y
                        << std::endl;
                }
            }
        }
    }

    if (verbosity_level >= 3) {
        // Item shapes
        os
            << std::endl
            << std::setw(12) << "Item type"
            << std::setw(12) << "Start angle"
            << std::setw(12) << "End angle"
            << std::setw(12) << "Mirror"
            << std::endl
            << std::setw(12) << "---------"
            << std::setw(12) << "-----------"
            << std::setw(12) << "---------"
            << std::setw(12) << "------"
            << std::endl;
        for (ItemTypeId item_type_id = 0;
                item_type_id < number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = this->item_type(item_type_id);
            for (const AllowedRotation& rotation: item_type.allowed_rotations) {
                os
                    << std::setw(12) << item_type_id
                    << std::setw(12) << rotation.start_angle
                    << std::setw(12) << rotation.end_angle
                    << std::setw(12) << rotation.mirror
                    << std::endl;
            }
        }
    }

    if (verbosity_level >= 3) {
        // Item shapes
        os
            << std::endl
            << std::setw(12) << "Item type"
            << std::setw(12) << "Shape"
            << std::setw(12) << "Q. rule"
            << std::setw(12) << "# holes"
            << std::endl
            << std::setw(12) << "---------"
            << std::setw(12) << "-----"
            << std::setw(12) << "-------"
            << std::setw(12) << "-------"
            << std::endl;
        for (ItemTypeId item_type_id = 0;
                item_type_id < number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = this->item_type(item_type_id);
            for (Counter shape_pos = 0;
                    shape_pos < (Counter)item_type.shapes.size();
                    ++shape_pos) {
                const ItemShape& item_shape = item_type.shapes[shape_pos];
                os
                    << std::setw(12) << item_type_id
                    << std::setw(12) << shape_pos
                    << std::setw(12) << item_shape.quality_rule
                    << std::setw(12) << item_shape.shape_orig.holes.size()
                    << std::endl;
            }
        }
    }

    if (verbosity_level >= 4) {
        // Elements.
        os
            << std::endl
            << std::setw(7) << "Object"
            << std::setw(5) << "Sha."
            << std::setw(5) << "Hole"
            << std::setw(7) << "Elt."
            << std::setw(12) << "XS"
            << std::setw(12) << "YS"
            << std::setw(12) << "XE"
            << std::setw(12) << "YE"
            << std::setw(12) << "XC"
            << std::setw(12) << "YC"
            << std::setw(2) << "O"
            << std::endl
            << std::setw(7) << "------"
            << std::setw(5) << "----"
            << std::setw(5) << "----"
            << std::setw(7) << "----"
            << std::setw(12) << "--"
            << std::setw(12) << "--"
            << std::setw(12) << "--"
            << std::setw(12) << "--"
            << std::setw(12) << "--"
            << std::setw(12) << "--"
            << std::setw(2) << "-"
            << std::endl;
        // Bins.
        for (BinTypeId bin_type_id = 0;
                bin_type_id < number_of_bin_types();
                ++bin_type_id) {
            const BinType& bin_type = this->bin_type(bin_type_id);
            for (Counter element_pos = 0;
                    element_pos < (Counter)bin_type.shape_orig.elements.size();
                    ++element_pos) {
                const ShapeElement& element = bin_type.shape_orig.elements[element_pos];
                os
                    << std::setw(2) << "B"
                    << std::setw(5) << bin_type_id
                    << std::setw(5) << -1
                    << std::setw(5) << -1
                    << std::setw(5) << element_pos
                    << std::setw(2) << element2char(element.type)
                    << std::setw(12) << element.start.x
                    << std::setw(12) << element.start.y
                    << std::setw(12) << element.end.x
                    << std::setw(12) << element.end.y
                    << std::setw(12) << element.center.x
                    << std::setw(12) << element.center.y
                    << std::setw(2) << shape::orientation2char(element.orientation)
                    << std::endl;
            }
            // Defects.
            for (DefectId k = 0; k < (DefectId)bin_type.defects.size(); ++k) {
                const Defect& defect = bin_type.defects[k];
                for (Counter element_pos = 0;
                        element_pos < (Counter)defect.shape_orig.shape.elements.size();
                        ++element_pos) {
                    const ShapeElement& element = defect.shape_orig.shape.elements[element_pos];
                    os
                        << std::setw(2) << "B"
                        << std::setw(5) << bin_type_id
                        << std::setw(5) << k
                        << std::setw(5) << -1
                        << std::setw(5) << element_pos
                        << std::setw(2) << element2char(element.type)
                        << std::setw(12) << element.start.x
                        << std::setw(12) << element.start.y
                        << std::setw(12) << element.end.x
                        << std::setw(12) << element.end.y
                        << std::setw(12) << element.center.x
                        << std::setw(12) << element.center.y
                        << std::setw(2) << shape::orientation2char(element.orientation)
                        << std::endl;
                }
                for (Counter hole_pos = 0;
                        hole_pos < (Counter)defect.shape_orig.holes.size();
                        ++hole_pos) {
                    const Shape& hole = defect.shape_orig.holes[hole_pos];
                    for (Counter element_pos = 0;
                            element_pos < (Counter)hole.elements.size();
                            ++element_pos) {
                        const ShapeElement& element = hole.elements[element_pos];
                        os
                            << std::setw(2) << "I"
                            << std::setw(5) << bin_type_id
                            << std::setw(5) << k
                            << std::setw(5) << hole_pos
                            << std::setw(5) << element_pos
                            << std::setw(2) << element2char(element.type)
                            << std::setw(12) << element.start.x
                            << std::setw(12) << element.start.y
                            << std::setw(12) << element.end.x
                            << std::setw(12) << element.end.y
                            << std::setw(12) << element.center.x
                            << std::setw(12) << element.center.y
                            << std::setw(2) << shape::orientation2char(element.orientation)
                            << std::endl;
                    }
                }
            }
        }
        // Items.
        for (ItemTypeId item_type_id = 0;
                item_type_id < number_of_item_types();
                ++item_type_id) {
            const ItemType& item_type = this->item_type(item_type_id);
            for (Counter shape_pos = 0;
                    shape_pos < (Counter)item_type.shapes.size();
                    ++shape_pos) {
                const ItemShape& item_shape = item_type.shapes[shape_pos];
                for (Counter element_pos = 0;
                        element_pos < (Counter)item_shape.shape_orig.shape.elements.size();
                        ++element_pos) {
                    const ShapeElement& element = item_shape.shape_orig.shape.elements[element_pos];
                    os
                        << std::setw(2) << "I"
                        << std::setw(5) << item_type_id
                        << std::setw(5) << shape_pos
                        << std::setw(5) << -1
                        << std::setw(5) << element_pos
                        << std::setw(2) << element2char(element.type)
                        << std::setw(12) << element.start.x
                        << std::setw(12) << element.start.y
                        << std::setw(12) << element.end.x
                        << std::setw(12) << element.end.y
                        << std::setw(12) << element.center.x
                        << std::setw(12) << element.center.y
                        << std::setw(2) << shape::orientation2char(element.orientation)
                        << std::endl;
                }
                for (Counter hole_pos = 0;
                        hole_pos < (Counter)item_shape.shape_orig.holes.size();
                        ++hole_pos) {
                    const Shape& hole = item_shape.shape_orig.holes[hole_pos];
                    for (Counter element_pos = 0;
                            element_pos < (Counter)hole.elements.size();
                            ++element_pos) {
                        const ShapeElement& element = hole.elements[element_pos];
                        os
                            << std::setw(2) << "I"
                            << std::setw(5) << item_type_id
                            << std::setw(5) << shape_pos
                            << std::setw(5) << hole_pos
                            << std::setw(5) << element_pos
                            << std::setw(2) << element2char(element.type)
                            << std::setw(12) << element.start.x
                            << std::setw(12) << element.start.y
                            << std::setw(12) << element.end.x
                            << std::setw(12) << element.end.y
                            << std::setw(12) << element.center.x
                            << std::setw(12) << element.center.y
                            << std::setw(2) << shape::orientation2char(element.orientation)
                            << std::endl;
                    }
                }
            }
        }
    }

    return os;
}

void Instance::write(
        const std::string& instance_path) const
{
    std::ofstream file(instance_path);
    if (!file.good()) {
        throw std::runtime_error(
                FUNC_SIGNATURE + ": "
                "unable to open file \"" + instance_path + "\".");
    }

    nlohmann::json json;

    std::stringstream objective_ss;
    objective_ss << objective();
    json["objective"] = objective_ss.str();
    if (std::isfinite(knapsack_goal()))
        json["knapsack_goal"] = knapsack_goal();
    if (std::isfinite(knapsack_cutoff()))
        json["knapsack_cutoff"] = knapsack_cutoff();

    // Export bins.
    for (BinTypeId bin_type_id = 0;
            bin_type_id < number_of_bin_types();
            ++bin_type_id) {
        const BinType& bin_type = this->bin_type(bin_type_id);
        json["bin_types"][bin_type_id] = bin_type.shape_orig.to_json();
        json["bin_types"][bin_type_id]["cost"] = bin_type.cost;
        json["bin_types"][bin_type_id]["copies"] = bin_type.copies;
        json["bin_types"][bin_type_id]["copies_min"] = bin_type.copies_min;
        json["bin_types"][bin_type_id]["item_bin_minimum_spacing"] = bin_type.item_bin_minimum_spacing;
        // Bin defects.
        for (DefectId defect_id = 0;
                defect_id < (DefectId)bin_type.defects.size();
                ++defect_id) {
            const Defect& defect = bin_type.defects[defect_id];
            json["bin_types"][bin_type_id]["defects"][defect_id] = defect.shape_orig.to_json();
            json["bin_types"][bin_type_id]["defects"][defect_id]["defect_type"] = defect.type;
            json["bin_types"][bin_type_id]["defects"][defect_id]["item_defect_minimum_spacing"] = defect.item_defect_minimum_spacing;
        }
        // Bin fixed items.
        for (Counter fixed_item_pos = 0;
                fixed_item_pos < (Counter)bin_type.fixed_items.size();
                ++fixed_item_pos) {
            const FixedItem& fixed_item = bin_type.fixed_items[fixed_item_pos];
            nlohmann::json& json_fixed_item = json["bin_types"][bin_type_id]["fixed_items"][fixed_item_pos];
            json_fixed_item["item_type_id"] = fixed_item.item_type_id;
            json_fixed_item["bl_corner"]["x"] = fixed_item.bl_corner.x;
            json_fixed_item["bl_corner"]["y"] = fixed_item.bl_corner.y;
            json_fixed_item["angle"] = fixed_item.angle;
            json_fixed_item["mirror"] = fixed_item.mirror;
        }
        // Bin resources.
        for (ResourceId resource_id = 0;
                resource_id < bin_type.number_of_resources();
                ++resource_id) {
            const Resource& resource = bin_type.resource(resource_id);
            nlohmann::json json_resource;
            json_resource["capacity"] = resource.capacity;
            json_resource["tolerance"] = resource.tolerance;
            json_resource["penalize"] = resource.penalize;
            json_resource["penalty"] = resource.penalty;
            json_resource["consumptions"] = nlohmann::json::array();
            for (const std::pair<ItemTypeId, std::vector<double>>& entry: resource.item_consumptions) {
                const std::vector<double>& schedule = entry.second;
                if (schedule.empty())
                    continue;
                nlohmann::json json_consumption;
                json_consumption["item_type_id"] = entry.first;
                if (schedule.size() == 1) {
                    json_consumption["consumption"] = schedule[0];
                } else {
                    json_consumption["consumption_schedule"] = schedule;
                }
                json_resource["consumptions"].push_back(json_consumption);
            }
            json["bin_types"][bin_type_id]["resources"][resource_id] = json_resource;
        }
    }

    // Export items.
    for (ItemTypeId item_type_id = 0;
            item_type_id < number_of_item_types();
            ++item_type_id) {
        const ItemType& item_type = this->item_type(item_type_id);
        json["item_types"][item_type_id]["profit"] = item_type.profit;
        json["item_types"][item_type_id]["copies"] = item_type.copies;
        json["item_types"][item_type_id]["copies_min"] = item_type.copies_min;
        for (AnglePos angle_pos = 0;
                angle_pos < (AnglePos)item_type.allowed_rotations.size();
                ++angle_pos) {
            json["item_types"][item_type_id]["allowed_rotations"][angle_pos]["start"] = item_type.allowed_rotations[angle_pos].start_angle;
            json["item_types"][item_type_id]["allowed_rotations"][angle_pos]["end"] = item_type.allowed_rotations[angle_pos].end_angle;
            json["item_types"][item_type_id]["allowed_rotations"][angle_pos]["mirror"] = item_type.allowed_rotations[angle_pos].mirror;
        }

        for (Counter item_shape_pos = 0;
                item_shape_pos < (Counter)item_type.shapes.size();
                ++item_shape_pos) {
            const ItemShape& item_shape = item_type.shapes[item_shape_pos];
            json["item_types"][item_type_id]["shapes"][item_shape_pos] = item_shape.shape_orig.to_json();
            if (item_shape.quality_rule != -1)
                json["item_types"][item_type_id]["shapes"][item_shape_pos]["quality_rule"] = item_shape.quality_rule;
        }
    }

    // Export parameters.
    json["parameters"]["item_item_minimum_spacing"] = parameters().item_item_minimum_spacing;
    json["parameters"]["open_dimension_xy_aspect_ratio"] = parameters().open_dimension_xy_aspect_ratio;
    std::stringstream leftover_mode_ss;
    leftover_mode_ss << parameters().leftover_mode;
    json["parameters"]["leftover_mode"] = leftover_mode_ss.str();
    std::stringstream leftover_value_type_ss;
    leftover_value_type_ss << parameters().leftover_value_type;
    json["parameters"]["leftover_value_type"] = leftover_value_type_ss.str();
    json["parameters"]["leftover_all_bins"] = parameters().leftover_all_bins;
    for (const std::vector<uint8_t>& quality_rule: parameters().quality_rules) {
        nlohmann::json json_quality_rule = nlohmann::json::array();
        for (uint8_t value: quality_rule)
            json_quality_rule.push_back((bool)value);
        json["parameters"]["quality_rules"].push_back(json_quality_rule);
    }

    file << std::setw(4) << json << std::endl;
}
