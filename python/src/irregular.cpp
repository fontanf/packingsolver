#include "common.hpp"

#include <nanobind/stl/pair.h>
#include <nanobind/stl/tuple.h>
#include <nanobind/stl/variant.h>

#include "packingsolver/irregular/instance_builder.hpp"
#include "packingsolver/irregular/optimize.hpp"
#include "packingsolver/irregular/solution_builder.hpp"

using namespace packingsolver;
using namespace packingsolver::python;
using namespace packingsolver::irregular;

namespace
{

/**
 * Shapes of an item type, as accepted by 'InstanceBuilder.add_item_type': a
 * list of item shapes, or a single item shape, shape with holes or shape.
 */
using ItemShapes = std::variant<
    std::vector<ItemShape>,
    ItemShape,
    shape::ShapeWithHoles,
    shape::Shape>;

std::vector<ItemShape> to_item_shapes(const ItemShapes& shapes)
{
    if (const auto* item_shapes = std::get_if<std::vector<ItemShape>>(&shapes))
        return *item_shapes;
    ItemShape item_shape;
    if (const auto* single_item_shape = std::get_if<ItemShape>(&shapes)) {
        item_shape = *single_item_shape;
    } else if (const auto* shape_with_holes = std::get_if<shape::ShapeWithHoles>(&shapes)) {
        item_shape.shape_orig = *shape_with_holes;
    } else {
        item_shape.shape_orig.shape = std::get<shape::Shape>(shapes);
    }
    return {item_shape};
}

}

void bind_irregular(nb::module_& m)
{
    using Handle = OutputHandle<Instance, irregular::Output>;

    /*
     * Shapes (from the 'shape' library)
     *
     * No other problem type uses 'shape::' types, so they are bound here.
     */

    nb::enum_<shape::ShapeElementType>(m, "ShapeElementType")
        .value("LineSegment", shape::ShapeElementType::LineSegment)
        .value("CircularArc", shape::ShapeElementType::CircularArc);

    nb::enum_<shape::ShapeElementOrientation>(m, "ShapeElementOrientation")
        .value("Anticlockwise", shape::ShapeElementOrientation::Anticlockwise)
        .value("Clockwise", shape::ShapeElementOrientation::Clockwise)
        .value("Full", shape::ShapeElementOrientation::Full);

    nb::enum_<shape::ShapeType>(m, "ShapeType")
        .value("Circle", shape::ShapeType::Circle)
        .value("Square", shape::ShapeType::Square)
        .value("Rectangle", shape::ShapeType::Rectangle)
        .value("Polygon", shape::ShapeType::Polygon)
        .value("MultiPolygon", shape::ShapeType::MultiPolygon)
        .value("PolygonWithHoles", shape::ShapeType::PolygonWithHoles)
        .value("MultiPolygonWithHoles", shape::ShapeType::MultiPolygonWithHoles)
        .value("GeneralShape", shape::ShapeType::GeneralShape);

    nb::class_<shape::Point>(m, "Point")
        .def("__init__",
                [](shape::Point* point, double x, double y) { new (point) shape::Point{x, y}; },
                nb::arg("x") = 0.0, nb::arg("y") = 0.0)
        .def_rw("x", &shape::Point::x)
        .def_rw("y", &shape::Point::y)
        .def("__eq__", [](const shape::Point& point_1, const shape::Point& point_2) { return point_1 == point_2; })
        .def("__repr__", [](const shape::Point& point) { return "Point" + point.to_string(); });

    nb::class_<shape::AxisAlignedBoundingBox>(m, "AxisAlignedBoundingBox")
        .def(nb::init<>())
        .def_rw("x_min", &shape::AxisAlignedBoundingBox::x_min)
        .def_rw("x_max", &shape::AxisAlignedBoundingBox::x_max)
        .def_rw("y_min", &shape::AxisAlignedBoundingBox::y_min)
        .def_rw("y_max", &shape::AxisAlignedBoundingBox::y_max);

    nb::class_<shape::ShapeElement>(m, "ShapeElement")
        .def("__init__",
                [](shape::ShapeElement* element,
                    shape::ShapeElementType type,
                    const shape::Point& start,
                    const shape::Point& end,
                    const shape::Point& center,
                    shape::ShapeElementOrientation orientation)
                {
                    new (element) shape::ShapeElement();
                    element->type = type;
                    element->start = start;
                    element->end = end;
                    element->center = center;
                    element->orientation = orientation;
                },
                nb::arg("type") = shape::ShapeElementType::LineSegment,
                nb::arg("start") = shape::Point{0, 0},
                nb::arg("end") = shape::Point{0, 0},
                nb::arg("center") = shape::Point{0, 0},
                nb::arg("orientation") = shape::ShapeElementOrientation::Anticlockwise)
        .def_rw("type", &shape::ShapeElement::type)
        .def_rw("start", &shape::ShapeElement::start)
        .def_rw("end", &shape::ShapeElement::end)
        .def_rw("center", &shape::ShapeElement::center)
        .def_rw("orientation", &shape::ShapeElement::orientation)
        .def("radius", &shape::ShapeElement::radius)
        .def("length", nb::overload_cast<>(&shape::ShapeElement::length, nb::const_))
        .def("min_max", &shape::ShapeElement::min_max)
        .def("reverse", &shape::ShapeElement::reverse)
        .def("to_json", [](const shape::ShapeElement& element) { return json_to_python(element.to_json()); })
        .def("__eq__", [](const shape::ShapeElement& element_1, const shape::ShapeElement& element_2) { return element_1 == element_2; })
        .def("__repr__", &shape::ShapeElement::to_string);

    nb::class_<shape::Shape>(m, "Shape")
        .def("__init__",
                [](shape::Shape* self, const std::vector<shape::ShapeElement>& elements, bool is_path) {
                    new (self) shape::Shape();
                    self->elements = elements;
                    self->is_path = is_path;
                },
                nb::arg("elements") = std::vector<shape::ShapeElement>(),
                nb::arg("is_path") = false)
        .def_rw("elements", &shape::Shape::elements)
        .def_rw("is_path", &shape::Shape::is_path)
        .def("is_circle", &shape::Shape::is_circle)
        .def("is_square", &shape::Shape::is_square)
        .def("is_rectangle", &shape::Shape::is_rectangle)
        .def("is_polygon", &shape::Shape::is_polygon)
        .def("is_polyline", &shape::Shape::is_polyline)
        .def("is_convex", &shape::Shape::is_convex)
        .def("compute_area", &shape::Shape::compute_area)
        .def("compute_length", &shape::Shape::compute_length)
        .def("compute_min_max",
                nb::overload_cast<shape::Angle, bool>(&shape::Shape::compute_min_max, nb::const_),
                nb::arg("angle") = 0.0, nb::arg("mirror") = false)
        .def("contains", &shape::Shape::contains,
                nb::arg("point"), nb::arg("strict") = false)
        .def("check", &shape::Shape::check)
        .def("shift",
                nb::overload_cast<shape::LengthDbl, shape::LengthDbl>(&shape::Shape::shift),
                nb::arg("x"), nb::arg("y"),
                nb::rv_policy::reference_internal)
        .def("rotate", &shape::Shape::rotate, nb::arg("angle"))
        .def("axial_symmetry_identity_line", &shape::Shape::axial_symmetry_identity_line)
        .def("axial_symmetry_y_axis", &shape::Shape::axial_symmetry_y_axis)
        .def("axial_symmetry_x_axis", &shape::Shape::axial_symmetry_x_axis)
        .def("reverse", &shape::Shape::reverse)
        .def_static("read_json", &shape::Shape::read_json, nb::arg("file_path"))
        .def("write_json", &shape::Shape::write_json, nb::arg("file_path"))
        .def("write_svg", &shape::Shape::write_svg, nb::arg("file_path"))
        .def("to_json", [](const shape::Shape& self) { return json_to_python(self.to_json()); })
        .def("__eq__", [](const shape::Shape& shape_1, const shape::Shape& shape_2) { return shape_1 == shape_2; })
        .def("__repr__", [](const shape::Shape& self) { return self.to_string(0); });

    nb::class_<shape::ShapeWithHoles>(m, "ShapeWithHoles")
        .def("__init__",
                [](shape::ShapeWithHoles* self, const shape::Shape& outer, const std::vector<shape::Shape>& holes) {
                    new (self) shape::ShapeWithHoles();
                    self->shape = outer;
                    self->holes = holes;
                },
                nb::arg("shape") = shape::Shape(),
                nb::arg("holes") = std::vector<shape::Shape>())
        .def_rw("shape", &shape::ShapeWithHoles::shape)
        .def_rw("holes", &shape::ShapeWithHoles::holes)
        .def("check", &shape::ShapeWithHoles::check)
        .def("is_polygon", &shape::ShapeWithHoles::is_polygon)
        .def("compute_area", &shape::ShapeWithHoles::compute_area)
        .def("compute_min_max", &shape::ShapeWithHoles::compute_min_max,
                nb::arg("angle") = 0.0, nb::arg("mirror") = false)
        .def("contains", &shape::ShapeWithHoles::contains,
                nb::arg("point"), nb::arg("strict") = false)
        .def("shift",
                nb::overload_cast<shape::LengthDbl, shape::LengthDbl>(&shape::ShapeWithHoles::shift),
                nb::arg("x"), nb::arg("y"),
                nb::rv_policy::reference_internal)
        .def("rotate", &shape::ShapeWithHoles::rotate, nb::arg("angle"))
        .def("axial_symmetry_identity_line", &shape::ShapeWithHoles::axial_symmetry_identity_line)
        .def("axial_symmetry_y_axis", &shape::ShapeWithHoles::axial_symmetry_y_axis)
        .def("axial_symmetry_x_axis", &shape::ShapeWithHoles::axial_symmetry_x_axis)
        .def_static("read_json", &shape::ShapeWithHoles::read_json, nb::arg("file_path"))
        .def("write_json", &shape::ShapeWithHoles::write_json, nb::arg("file_path"))
        .def("write_svg", &shape::ShapeWithHoles::write_svg, nb::arg("file_path"))
        .def("to_json", [](const shape::ShapeWithHoles& self) { return json_to_python(self.to_json()); })
        .def("__eq__", [](const shape::ShapeWithHoles& shape_1, const shape::ShapeWithHoles& shape_2) { return shape_1 == shape_2; })
        .def("__repr__", [](const shape::ShapeWithHoles& self) { return self.to_string(0); });

    nb::class_<shape::BuildShapeElement>(m, "BuildShapeElement")
        .def("__init__",
                [](shape::BuildShapeElement* element, double x, double y, int type) {
                    new (element) shape::BuildShapeElement{x, y, type};
                },
                nb::arg("x") = 0.0, nb::arg("y") = 0.0, nb::arg("type") = 0)
        .def_rw("x", &shape::BuildShapeElement::x)
        .def_rw("y", &shape::BuildShapeElement::y)
        .def_rw("type", &shape::BuildShapeElement::type);

    m.def("build_line_segment", &shape::build_line_segment,
            nb::arg("start"), nb::arg("end"));
    m.def("build_circular_arc", &shape::build_circular_arc,
            nb::arg("start"), nb::arg("end"), nb::arg("center"), nb::arg("orientation"));
    m.def("build_triangle", &shape::build_triangle,
            nb::arg("p1"), nb::arg("p2"), nb::arg("p3"));
    m.def("build_square", &shape::build_square, nb::arg("size_length"));
    m.def("build_rectangle",
            nb::overload_cast<shape::LengthDbl, shape::LengthDbl, shape::LengthDbl, shape::LengthDbl>(&shape::build_rectangle),
            nb::arg("x_min"), nb::arg("x_max"), nb::arg("y_min"), nb::arg("y_max"));
    m.def("build_rectangle",
            nb::overload_cast<shape::LengthDbl, shape::LengthDbl>(&shape::build_rectangle),
            nb::arg("x"), nb::arg("y"));
    m.def("build_rectangle",
            nb::overload_cast<const shape::Point&, const shape::Point&>(&shape::build_rectangle),
            nb::arg("bottom_left"), nb::arg("top_right"));
    m.def("build_circle", &shape::build_circle, nb::arg("radius"));
    // 'shape::build_shape' reads 'points.front()' unconditionally.
    auto build_shape = [](const std::vector<shape::BuildShapeElement>& points, bool is_path) {
        if (points.empty())
            throw nb::value_error("build_shape: 'points' must not be empty.");
        return shape::build_shape(points, is_path);
    };
    m.def("build_shape", build_shape,
            nb::arg("points"), nb::arg("is_path") = false);
    m.def("build_shape",
            nb::overload_cast<const std::vector<shape::ShapeElement>&>(&shape::build_shape),
            nb::arg("elements"));
    // Python convenience: 'points' given as '(x, y)' / '(x, y, type)' tuples.
    m.def("build_shape",
            [build_shape](const std::vector<std::vector<double>>& points, bool is_path) {
                std::vector<shape::BuildShapeElement> elements;
                for (const std::vector<double>& point: points) {
                    if (point.size() != 2 && point.size() != 3)
                        throw nb::value_error("build_shape: each point must be (x, y) or (x, y, type).");
                    shape::BuildShapeElement element;
                    element.x = point[0];
                    element.y = point[1];
                    if (point.size() == 3)
                        element.type = (int)point[2];
                    elements.push_back(element);
                }
                return build_shape(elements, is_path);
            },
            nb::arg("points"), nb::arg("is_path") = false,
            "Build a shape from '(x, y)' points and '(x, y, 1)' / '(x, y, -1)' "
            "anticlockwise / clockwise circular arc centers.");
    m.def("build_path",
            [build_shape](const std::vector<shape::BuildShapeElement>& points) {
                return build_shape(points, true);
            },
            nb::arg("points"));
    m.def("build_path",
            nb::overload_cast<const std::vector<shape::ShapeElement>&>(&shape::build_path),
            nb::arg("elements"));

    /*
     * Enums
     */

    nb::enum_<LocalSearchWeightingScheme>(m, "LocalSearchWeightingScheme")
        .value("Multiplicative", LocalSearchWeightingScheme::Multiplicative)
        .value("Additive", LocalSearchWeightingScheme::Additive);

    nb::enum_<LeftoverMode>(m, "LeftoverMode")
        .value("BottomLeft", LeftoverMode::BottomLeft)
        .value("BottomRight", LeftoverMode::BottomRight)
        .value("TopLeft", LeftoverMode::TopLeft)
        .value("TopRight", LeftoverMode::TopRight)
        .value("Left", LeftoverMode::Left)
        .value("Right", LeftoverMode::Right)
        .value("Bottom", LeftoverMode::Bottom)
        .value("Top", LeftoverMode::Top)
        .value("BottomLeftCut", LeftoverMode::BottomLeftCut)
        .value("BottomRightCut", LeftoverMode::BottomRightCut)
        .value("TopLeftCut", LeftoverMode::TopLeftCut)
        .value("TopRightCut", LeftoverMode::TopRightCut)
        .value("BottomLeftStaircase", LeftoverMode::BottomLeftStaircase)
        .value("BottomRightStaircase", LeftoverMode::BottomRightStaircase)
        .value("TopLeftStaircase", LeftoverMode::TopLeftStaircase)
        .value("TopRightStaircase", LeftoverMode::TopRightStaircase);

    /*
     * Instance
     */

    nb::class_<irregular::Parameters>(m, "Parameters")
        .def_ro("quality_rules", &irregular::Parameters::quality_rules)
        .def_ro("item_item_minimum_spacing", &irregular::Parameters::item_item_minimum_spacing)
        .def_ro("leftover_mode", &irregular::Parameters::leftover_mode)
        .def_ro("leftover_value_type", &irregular::Parameters::leftover_value_type)
        .def_ro("leftover_all_bins", &irregular::Parameters::leftover_all_bins)
        .def_ro("scale_value", &irregular::Parameters::scale_value)
        .def_ro("open_dimension_xy_aspect_ratio", &irregular::Parameters::open_dimension_xy_aspect_ratio);

    nb::class_<Defect>(m, "Defect")
        .def_ro("shape_orig", &Defect::shape_orig)
        .def_ro("type", &Defect::type)
        .def_ro("item_defect_minimum_spacing", &Defect::item_defect_minimum_spacing);

    nb::class_<FixedItem>(m, "FixedItem")
        .def_ro("item_type_id", &FixedItem::item_type_id)
        .def_ro("bl_corner", &FixedItem::bl_corner)
        .def_ro("angle", &FixedItem::angle)
        .def_ro("mirror", &FixedItem::mirror);

    nb::class_<BinType>(m, "BinType")
        .def_ro("cost", &BinType::cost)
        .def_ro("copies", &BinType::copies)
        .def_ro("copies_min", &BinType::copies_min)
        .def_ro("shape_orig", &BinType::shape_orig)
        .def_ro("defects", &BinType::defects)
        .def_ro("fixed_items", &BinType::fixed_items)
        .def_ro("item_bin_minimum_spacing", &BinType::item_bin_minimum_spacing)
        .def_ro("area_orig", &BinType::area_orig)
        .def_ro("aabb_orig", &BinType::aabb_orig)
        .def("space", &BinType::space)
        .def("number_of_resources", &BinType::number_of_resources);

    nb::class_<ItemShape>(m, "ItemShape")
        .def("__init__",
                [](ItemShape* item_shape, const shape::ShapeWithHoles& shape_orig, QualityRule quality_rule) {
                    new (item_shape) ItemShape();
                    item_shape->shape_orig = shape_orig;
                    item_shape->quality_rule = quality_rule;
                },
                nb::arg("shape_orig") = shape::ShapeWithHoles(),
                nb::arg("quality_rule") = -1)
        .def_rw("shape_orig", &ItemShape::shape_orig)
        .def_rw("quality_rule", &ItemShape::quality_rule)
        .def("check", &ItemShape::check);

    nb::class_<AllowedRotation>(m, "AllowedRotation")
        .def_ro("start_angle", &AllowedRotation::start_angle)
        .def_ro("end_angle", &AllowedRotation::end_angle)
        .def_ro("mirror", &AllowedRotation::mirror);

    nb::class_<ItemType>(m, "ItemType")
        .def_ro("profit", &ItemType::profit)
        .def_ro("copies", &ItemType::copies)
        .def_ro("copies_min", &ItemType::copies_min)
        .def_ro("shapes", &ItemType::shapes)
        .def_ro("allowed_rotations", &ItemType::allowed_rotations)
        .def_ro("copies_fixed", &ItemType::copies_fixed)
        .def_ro("area_orig", &ItemType::area_orig)
        .def("space", &ItemType::space)
        .def("shape_type", &ItemType::shape_type)
        .def("compute_min_max", &ItemType::compute_min_max,
                nb::arg("angle") = 0.0, nb::arg("mirror") = false, nb::arg("type") = 0)
        .def("has_full_continuous_rotations", &ItemType::has_full_continuous_rotations)
        .def("has_only_discrete_rotations", &ItemType::has_only_discrete_rotations)
        .def("is_rotation_allowed", &ItemType::is_rotation_allowed,
                nb::arg("angle"), nb::arg("mirror"));

    nb::class_<Instance>(m, "Instance")
        .def("objective", &Instance::objective)
        .def("parameters", &Instance::parameters, nb::rv_policy::reference_internal)
        .def("number_of_bin_types", &Instance::number_of_bin_types)
        .def("bin_type",
                [](const Instance& instance, BinTypeId bin_type_id) -> const BinType& {
                    check_index(bin_type_id, instance.number_of_bin_types(), "bin_type_id");
                    return instance.bin_type(bin_type_id);
                },
                nb::arg("bin_type_id"),
                nb::rv_policy::reference_internal)
        .def("number_of_bins", &Instance::number_of_bins)
        .def("bin_type_id",
                [](const Instance& instance, BinPos bin_pos) {
                    check_index(bin_pos, instance.number_of_bins(), "bin_pos");
                    return instance.bin_type_id(bin_pos);
                },
                nb::arg("bin_pos"))
        .def("previous_bin_area",
                [](const Instance& instance, BinPos bin_pos) {
                    check_index(bin_pos, instance.number_of_bins(), "bin_pos");
                    return instance.previous_bin_area(bin_pos);
                },
                nb::arg("bin_pos"))
        .def("bin_area", &Instance::bin_area)
        .def("largest_bin_cost", &Instance::largest_bin_cost)
        .def("number_of_defects", &Instance::number_of_defects)
        .def("last_bin_with_fixed_items", &Instance::last_bin_with_fixed_items)
        .def("number_of_item_types", &Instance::number_of_item_types)
        .def("item_type",
                [](const Instance& instance, ItemTypeId item_type_id) -> const ItemType& {
                    check_index(item_type_id, instance.number_of_item_types(), "item_type_id");
                    return instance.item_type(item_type_id);
                },
                nb::arg("item_type_id"),
                nb::rv_policy::reference_internal)
        .def("item_shape_orig",
                [](const Instance& instance,
                    ItemTypeId item_type_id,
                    ItemPos item_shape_pos,
                    shape::Angle angle,
                    bool mirror)
                {
                    check_index(item_type_id, instance.number_of_item_types(), "item_type_id");
                    check_index(item_shape_pos, instance.item_type(item_type_id).shapes.size(), "item_shape_pos");
                    return instance.item_shape_orig(item_type_id, item_shape_pos, angle, mirror);
                },
                nb::arg("item_type_id"), nb::arg("item_shape_pos"), nb::arg("angle"), nb::arg("mirror"))
        .def("item_shape_scaled",
                [](const Instance& instance,
                    ItemTypeId item_type_id,
                    ItemPos item_shape_pos,
                    shape::Angle angle,
                    bool mirror)
                {
                    check_index(item_type_id, instance.number_of_item_types(), "item_type_id");
                    check_index(item_shape_pos, instance.item_type(item_type_id).shapes.size(), "item_shape_pos");
                    return instance.item_shape_scaled(item_type_id, item_shape_pos, angle, mirror);
                },
                nb::arg("item_type_id"), nb::arg("item_shape_pos"), nb::arg("angle"), nb::arg("mirror"))
        .def("number_of_items", &Instance::number_of_items)
        .def("number_of_fixed_items", &Instance::number_of_fixed_items)
        .def("number_of_rectangular_items", &Instance::number_of_rectangular_items)
        .def("number_of_circular_items", &Instance::number_of_circular_items)
        .def("item_area", &Instance::item_area)
        .def("mean_area", &Instance::mean_area)
        .def("smallest_item_area", &Instance::smallest_item_area)
        .def("largest_item_area", &Instance::largest_item_area)
        .def("item_profit", &Instance::item_profit)
        .def("largest_item_profit", &Instance::largest_item_profit)
        .def("largest_efficiency_item_type_id", &Instance::largest_efficiency_item_type_id)
        .def("largest_item_copies", &Instance::largest_item_copies)
        .def("unbounded_knapsack", &Instance::unbounded_knapsack)
        .def("fits_some_bin",
                [](const Instance& instance, ItemTypeId item_type_id) {
                    check_index(item_type_id, instance.number_of_item_types(), "item_type_id");
                    return instance.fits_some_bin(item_type_id);
                },
                nb::arg("item_type_id"))
        .def("resources_matter", &Instance::resources_matter)
        .def("write", &Instance::write, nb::arg("instance_path"))
        .def("format",
                [](const Instance& instance, int verbosity_level) {
                    std::stringstream ss;
                    instance.format(ss, verbosity_level);
                    return ss.str();
                },
                nb::arg("verbosity_level") = 1);

    nb::class_<InstanceBuilder>(m, "InstanceBuilder")
        .def(nb::init<>())
        .def("set_objective", &InstanceBuilder::set_objective, nb::arg("objective"))
        .def("read", &instance_builder_read_path<InstanceBuilder>, nb::arg("instance_path"),
                "Read an instance from a JSON file.")
        .def("read", &instance_builder_read_stream<InstanceBuilder>, nb::arg("stream"),
                "Read an instance in the JSON format from a text stream (e.g. 'io.StringIO').")
        .def("set_item_item_minimum_spacing", &InstanceBuilder::set_item_item_minimum_spacing,
                nb::arg("item_item_minimum_spacing"))
        .def("add_quality_rule",
                [](InstanceBuilder& instance_builder, const nb::iterable& quality_rule) {
                    std::vector<uint8_t> values;
                    for (nb::handle value: quality_rule)
                        values.push_back(PyObject_IsTrue(value.ptr())? 1: 0);
                    return instance_builder.add_quality_rule(values);
                },
                nb::arg("quality_rule"),
                "Add a quality rule and return its id.\n"
                "\n"
                "'quality_rule[k]' is true if an item shape with this quality rule\n"
                "can overlap the defects of type 'k'.")
        .def("set_open_dimension_xy_aspect_ratio", &InstanceBuilder::set_open_dimension_xy_aspect_ratio,
                nb::arg("open_dimension_xy_aspect_ratio"))
        .def("set_leftover_mode", &InstanceBuilder::set_leftover_mode, nb::arg("leftover_mode"))
        .def("set_leftover_value_type", &InstanceBuilder::set_leftover_value_type, nb::arg("leftover_value_type"))
        .def("set_leftover_all_bins", &InstanceBuilder::set_leftover_all_bins, nb::arg("leftover_all_bins"))
        // Bin types.
        .def("add_bin_type",
                [](InstanceBuilder& instance_builder,
                    const shape::Shape& shape,
                    std::optional<Profit> cost,
                    std::optional<LengthDbl> item_bin_minimum_spacing,
                    std::optional<BinPos> copies,
                    std::optional<BinPos> copies_min)
                {
                    BinTypeId bin_type_id = instance_builder.add_bin_type(shape);
                    if (cost.has_value())
                        instance_builder.set_bin_type_cost(bin_type_id, *cost);
                    if (item_bin_minimum_spacing.has_value())
                        instance_builder.set_item_bin_minimum_spacing(bin_type_id, *item_bin_minimum_spacing);
                    if (copies.has_value())
                        instance_builder.set_bin_type_copies(bin_type_id, *copies);
                    if (copies_min.has_value())
                        instance_builder.set_bin_type_copies_min(bin_type_id, *copies_min);
                    return bin_type_id;
                },
                nb::arg("shape"),
                nb::kw_only(),
                nb::arg("cost") = nb::none(),
                nb::arg("item_bin_minimum_spacing") = nb::none(),
                nb::arg("copies") = nb::none(),
                nb::arg("copies_min") = nb::none(),
                "Add a bin type and return its id.\n"
                "\n"
                "Keyword arguments (when omitted, the C++ default is kept):\n"
                "- cost: the cost of the bin type (default: its area; -1 also means its area).\n"
                "- item_bin_minimum_spacing: the item-bin minimum spacing.\n"
                "- copies: the number of copies of the bin type (-1 for infinite).\n"
                "- copies_min: the minimum number of copies of the bin type.")
        .def("add_defect", &InstanceBuilder::add_defect,
                nb::arg("bin_type_id"), nb::arg("type"), nb::arg("shape"))
        .def("set_item_defect_minimum_spacing", &InstanceBuilder::set_item_defect_minimum_spacing,
                nb::arg("bin_type_id"), nb::arg("defect_id"), nb::arg("item_defect_minimum_spacing"))
        .def("add_bin_type_resource", &InstanceBuilder::add_bin_type_resource,
                nb::arg("bin_type_id"), nb::arg("capacity"), nb::arg("penalize") = false, nb::arg("penalty") = 0.0)
        .def("set_bin_type_resource_tolerance", &InstanceBuilder::set_bin_type_resource_tolerance,
                nb::arg("bin_type_id"), nb::arg("resource_id"), nb::arg("tolerance"))
        .def("remove_bin_type_resource", &InstanceBuilder::remove_bin_type_resource,
                nb::arg("bin_type_id"), nb::arg("resource_id"),
                "Remove a resource of a bin type. The ids of its following resources are decreased by one.")
        .def("add_resource_consumption", &InstanceBuilder::add_resource_consumption,
                nb::arg("bin_type_id"), nb::arg("resource_id"), nb::arg("item_type_id"), nb::arg("schedule"))
        .def("set_bin_types_infinite_copies", &InstanceBuilder::set_bin_types_infinite_copies)
        .def("set_bin_types_unweighted", &InstanceBuilder::set_bin_types_unweighted)
        // Item types.
        .def("add_item_type",
                [](InstanceBuilder& instance_builder,
                    const ItemShapes& shapes,
                    std::optional<std::vector<std::tuple<Angle, Angle, bool>>> allowed_rotations,
                    std::optional<Profit> profit,
                    std::optional<ItemPos> copies,
                    std::optional<ItemPos> copies_min)
                {
                    ItemTypeId item_type_id = instance_builder.add_item_type(to_item_shapes(shapes));
                    if (allowed_rotations.has_value()) {
                        for (const auto& allowed_rotation: *allowed_rotations) {
                            instance_builder.add_item_type_allowed_rotation(
                                    item_type_id,
                                    std::get<0>(allowed_rotation),
                                    std::get<1>(allowed_rotation),
                                    std::get<2>(allowed_rotation));
                        }
                    }
                    if (profit.has_value())
                        instance_builder.set_item_type_profit(item_type_id, *profit);
                    if (copies.has_value())
                        instance_builder.set_item_type_copies(item_type_id, *copies);
                    if (copies_min.has_value())
                        instance_builder.set_item_type_copies_min(item_type_id, *copies_min);
                    return item_type_id;
                },
                nb::arg("shapes"),
                nb::kw_only(),
                nb::arg("allowed_rotations") = nb::none(),
                nb::arg("profit") = nb::none(),
                nb::arg("copies") = nb::none(),
                nb::arg("copies_min") = nb::none(),
                "Add an item type and return its id.\n"
                "\n"
                "'shapes' is the shape of the item type: a 'Shape', a 'ShapeWithHoles'\n"
                "or an 'ItemShape', or a list of 'ItemShape' for an item type made of\n"
                "several shapes.\n"
                "\n"
                "Keyword arguments (when omitted, the C++ default is kept):\n"
                "- allowed_rotations: list of '(start_angle, end_angle, mirror)' tuples, each\n"
                "  an allowed continuous rotation range [start_angle, end_angle] with the\n"
                "  given mirror flag. When given, it replaces the default '[(0, 0, False)]'.\n"
                "- profit: the profit of the item type (default: its area).\n"
                "- copies: the number of copies of the item type (-1 for infinite).\n"
                "- copies_min: the minimum number of copies to pack of the item type\n"
                "  (default: resolved in 'build()' from the objective).")
        .def("set_item_types_unweighted", &InstanceBuilder::set_item_types_unweighted)
        .def("set_item_types_continuous_rotations", &InstanceBuilder::set_item_types_continuous_rotations)
        .def("build",
                [](InstanceBuilder& instance_builder) {
                    std::shared_ptr<Instance> instance = std::make_shared<Instance>(instance_builder.build());
                    // 'build' moves the instance out of the builder.
                    instance_builder = InstanceBuilder();
                    return instance;
                },
                "Build the instance; the builder is reset afterwards.");

    /*
     * Solution
     */

    nb::class_<SolutionItem>(m, "SolutionItem")
        .def_ro("item_type_id", &SolutionItem::item_type_id)
        .def_ro("bl_corner", &SolutionItem::bl_corner)
        .def_ro("angle", &SolutionItem::angle)
        .def_ro("mirror", &SolutionItem::mirror)
        .def_ro("fixed_item_pos", &SolutionItem::fixed_item_pos)
        .def_prop_ro("is_fixed", &SolutionItem::is_fixed);

    nb::class_<SolutionBin>(m, "SolutionBin")
        .def_ro("bin_type_id", &SolutionBin::bin_type_id)
        .def_ro("copies", &SolutionBin::copies)
        .def_ro("items", &SolutionBin::items)
        .def_ro("item_area", &SolutionBin::item_area)
        .def_ro("x_min", &SolutionBin::x_min)
        .def_ro("x_max", &SolutionBin::x_max)
        .def_ro("y_min", &SolutionBin::y_min)
        .def_ro("y_max", &SolutionBin::y_max)
        .def_ro("resource_consumption", &SolutionBin::resource_consumption);

    nb::class_<Solution>(m, "Solution")
        .def_static("read", &solution_read_path<SolutionBuilder, Instance>,
                nb::arg("instance"), nb::arg("certificate_path"),
                nb::keep_alive<0, 1>(),
                "Read a solution of 'instance' from a certificate file (the format 'Solution.write' writes).")
        .def_static("read", &solution_read_stream<SolutionBuilder, Instance>,
                nb::arg("instance"), nb::arg("stream"),
                nb::keep_alive<0, 1>(),
                "Read a solution of 'instance' from a certificate text stream (e.g. 'io.StringIO').")
        .def("feasible", &Solution::feasible)
        .def("resource_feasible", &Solution::resource_feasible)
        .def("full", &Solution::full)
        .def("number_of_bins", &Solution::number_of_bins)
        .def("number_of_different_bins", &Solution::number_of_different_bins)
        .def("bin",
                [](const Solution& solution, BinPos bin_pos) -> const SolutionBin& {
                    check_index(bin_pos, solution.number_of_different_bins(), "bin_pos");
                    return solution.bin(bin_pos);
                },
                nb::arg("bin_pos"),
                nb::rv_policy::reference_internal)
        .def("bin_copies",
                [](const Solution& solution, BinTypeId bin_type_id) {
                    check_index(bin_type_id, solution.instance().number_of_bin_types(), "bin_type_id");
                    return solution.bin_copies(bin_type_id);
                },
                nb::arg("bin_type_id"))
        .def("cost", &Solution::cost)
        .def("net_cost", &Solution::net_cost)
        .def("bin_area", &Solution::bin_area)
        .def("number_of_items", &Solution::number_of_items)
        .def("item_area", &Solution::item_area)
        .def("profit", &Solution::profit)
        .def("item_copies",
                [](const Solution& solution, ItemTypeId item_type_id) {
                    check_index(item_type_id, solution.instance().number_of_item_types(), "item_type_id");
                    return solution.item_copies(item_type_id);
                },
                nb::arg("item_type_id"))
        .def("number_of_infeasible_item_copies_min", &Solution::number_of_infeasible_item_copies_min)
        .def("item_copies_feasible", &Solution::item_copies_feasible)
        .def("x_min", &Solution::x_min)
        .def("y_min", &Solution::y_min)
        .def("x_max", &Solution::x_max)
        .def("y_max", &Solution::y_max)
        .def("open_dimension_xy_area", &Solution::open_dimension_xy_area)
        .def("leftover_value_orig", &Solution::leftover_value_orig)
        .def("full_waste", &Solution::full_waste)
        .def("full_waste_percentage", &Solution::full_waste_percentage)
        .def("density_x", &Solution::density_x)
        .def("density_y", &Solution::density_y)
        .def("shape_scaled",
                [](const Solution& solution,
                    BinPos bin_pos,
                    ItemPos item_pos,
                    shape::ItemShapePos item_shape_pos,
                    double scale_value)
                {
                    check_index(bin_pos, solution.number_of_different_bins(), "bin_pos");
                    const SolutionBin& solution_bin = solution.bin(bin_pos);
                    check_index(item_pos, solution_bin.items.size(), "item_pos");
                    const ItemType& item_type = solution.instance().item_type(
                            solution_bin.items[item_pos].item_type_id);
                    check_index(item_shape_pos, item_type.shapes.size(), "item_shape_pos");
                    return solution.shape_scaled(bin_pos, item_pos, item_shape_pos, scale_value);
                },
                nb::arg("bin_pos"), nb::arg("item_pos"), nb::arg("item_shape_pos"), nb::arg("scale_value") = 1.0)
        .def("write", &solution_write_path<Solution>, nb::arg("certificate_path"),
                "Write the solution certificate to a file.")
        .def("write", &solution_write_stream<Solution>, nb::arg("stream"),
                "Write the solution certificate to a text stream (e.g. 'io.StringIO').")
        .def("write_svg",
                [](const Solution& solution, const std::string& file_path, BinPos bin_pos, bool scaled) {
                    check_index(bin_pos, solution.number_of_different_bins(), "bin_pos");
                    solution.write_svg(file_path, bin_pos, scaled);
                },
                nb::arg("file_path"), nb::arg("bin_pos"), nb::arg("scaled") = false)
        .def("to_json", [](const Solution& solution) { return json_to_python(solution.to_json()); });

    /*
     * Optimize
     */

    nb::class_<ReductionParameters>(m, "ReductionParameters")
        .def(nb::init<>())
        .def_rw("reduce", &ReductionParameters::reduce)
        .def_rw("reduce_single_item_type_resources", &ReductionParameters::reduce_single_item_type_resources)
        .def_rw("remove_items_fitting_no_bin", &ReductionParameters::remove_items_fitting_no_bin)
        .def_rw("remove_negative_profit_items", &ReductionParameters::remove_negative_profit_items)
        .def_rw("merge_identical_items", &ReductionParameters::merge_identical_items)
        .def_rw("remove_dominated_bin_types", &ReductionParameters::remove_dominated_bin_types);

    nb::class_<OptimizeParameters> parameters = bind_parameters_base<irregular::Output, OptimizeParameters>(m);
    parameters
        .def_rw("optimization_mode", &OptimizeParameters::optimization_mode)
        .def_rw("seed", &OptimizeParameters::seed)
        .def_rw("memory_limit_megabytes", &OptimizeParameters::memory_limit_megabytes)
        .def_rw("linear_programming_solver_name", &OptimizeParameters::linear_programming_solver_name)
        .def_rw("use_tree_search", &OptimizeParameters::use_tree_search)
        .def_rw("use_tree_search_periodic_packing", &OptimizeParameters::use_tree_search_periodic_packing)
        .def_rw("use_tree_search_maximal_spaces", &OptimizeParameters::use_tree_search_maximal_spaces)
        .def_rw("use_local_search_linear_programming", &OptimizeParameters::use_local_search_linear_programming)
        .def_rw("use_local_search_nonlinear_programming", &OptimizeParameters::use_local_search_nonlinear_programming)
        .def_rw("use_local_search_direct_trigonometry", &OptimizeParameters::use_local_search_direct_trigonometry)
        .def_rw("use_local_search_black_box_optimization", &OptimizeParameters::use_local_search_black_box_optimization)
        .def_rw("use_milp_raster", &OptimizeParameters::use_milp_raster)
        .def_rw("use_tree_search_relative_positions", &OptimizeParameters::use_tree_search_relative_positions)
        .def_rw("use_global_nonlinear_programming", &OptimizeParameters::use_global_nonlinear_programming)
        .def_rw("use_benders_decomposition", &OptimizeParameters::use_benders_decomposition)
        .def_rw("benders_decomposition_use_tree_search_relative_positions", &OptimizeParameters::benders_decomposition_use_tree_search_relative_positions)
        .def_rw("tree_search_maximal_spaces_use_sequential_feasibility", &OptimizeParameters::tree_search_maximal_spaces_use_sequential_feasibility)
        .def_rw("benders_decomposition_bottom_up_maximum_number_of_subproblem_solves", &OptimizeParameters::benders_decomposition_bottom_up_maximum_number_of_subproblem_solves)
        .def_rw("benders_decomposition_bottom_up_maximum_number_of_cuts", &OptimizeParameters::benders_decomposition_bottom_up_maximum_number_of_cuts)
        .def_rw("benders_decomposition_use_lifting", &OptimizeParameters::benders_decomposition_use_lifting)
        .def_rw("tree_search_relative_positions_growing_subsets", &OptimizeParameters::tree_search_relative_positions_growing_subsets)
        .def_rw("use_sequential_value_correction", &OptimizeParameters::use_sequential_value_correction)
        .def_rw("use_dichotomic_search", &OptimizeParameters::use_dichotomic_search)
        .def_rw("use_column_generation", &OptimizeParameters::use_column_generation)
        .def_rw("initial_maximum_approximation_ratio", &OptimizeParameters::initial_maximum_approximation_ratio)
        .def_rw("maximum_approximation_ratio_factor", &OptimizeParameters::maximum_approximation_ratio_factor)
        .def_rw("minimum_maximum_approximation_ratio", &OptimizeParameters::minimum_maximum_approximation_ratio)
        .def_rw("many_items_in_bins_threshold", &OptimizeParameters::many_items_in_bins_threshold)
        .def_rw("many_items_in_section_threshold", &OptimizeParameters::many_items_in_section_threshold)
        .def_rw("many_item_type_copies_factor", &OptimizeParameters::many_item_type_copies_factor)
        .def_rw("periodic_packing_copies_threshold", &OptimizeParameters::periodic_packing_copies_threshold)
        .def_rw("periodic_packing_max_items_threshold", &OptimizeParameters::periodic_packing_max_items_threshold)
        .def_rw("tree_search_guides", &OptimizeParameters::tree_search_guides)
        .def_rw("post_process", &OptimizeParameters::post_process)
        .def_rw("post_process_last_bin_maximum_number_of_items", &OptimizeParameters::post_process_last_bin_maximum_number_of_items)
        .def_rw("sequential_value_correction_restrict_bin_types", &OptimizeParameters::sequential_value_correction_restrict_bin_types)
        .def_rw("sequential_value_correction_scarce_item_types_profit_factor_exponent", &OptimizeParameters::sequential_value_correction_scarce_item_types_profit_factor_exponent)
        .def_rw("sequential_value_correction_initial_profit_relative_space_factor", &OptimizeParameters::sequential_value_correction_initial_profit_relative_space_factor)
        .def_rw("sequential_value_correction_minimum_fill_rate_spread", &OptimizeParameters::sequential_value_correction_minimum_fill_rate_spread)
        .def_rw("sequential_value_correction_maximum_number_of_iterations_without_improvement", &OptimizeParameters::sequential_value_correction_maximum_number_of_iterations_without_improvement)
        .def_rw("column_generation_subproblem_tree_search_queue_size", &OptimizeParameters::column_generation_subproblem_tree_search_queue_size)
        .def_rw("benders_decomposition_subproblem_tree_search_queue_size", &OptimizeParameters::benders_decomposition_subproblem_tree_search_queue_size)
        .def_rw("not_anytime_maximum_approximation_ratio", &OptimizeParameters::not_anytime_maximum_approximation_ratio)
        .def_rw("not_anytime_tree_search_queue_size", &OptimizeParameters::not_anytime_tree_search_queue_size)
        .def_rw("not_anytime_tree_search_periodic_packing_queue_size", &OptimizeParameters::not_anytime_tree_search_periodic_packing_queue_size)
        .def_rw("not_anytime_tree_search_maximal_spaces_queue_size", &OptimizeParameters::not_anytime_tree_search_maximal_spaces_queue_size)
        .def_rw("not_anytime_sequential_value_correction_subproblem_tree_search_queue_size", &OptimizeParameters::not_anytime_sequential_value_correction_subproblem_tree_search_queue_size)
        .def_rw("not_anytime_sequential_value_correction_number_of_iterations", &OptimizeParameters::not_anytime_sequential_value_correction_number_of_iterations)
        .def_rw("not_anytime_benders_decomposition_number_of_iterations", &OptimizeParameters::not_anytime_benders_decomposition_number_of_iterations)
        .def_rw("not_anytime_local_search_maximum_number_of_failed_separations", &OptimizeParameters::not_anytime_local_search_maximum_number_of_failed_separations)
        .def_rw("local_search_weighting_scheme", &OptimizeParameters::local_search_weighting_scheme)
        .def_rw("not_anytime_local_search_maximum_number_of_moves_factor", &OptimizeParameters::not_anytime_local_search_maximum_number_of_moves_factor)
        .def_rw("anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size", &OptimizeParameters::anytime_sequential_value_correction_subproblem_tree_search_initial_queue_size)
        .def_rw("anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size", &OptimizeParameters::anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_initial_queue_size)
        .def_rw("anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size", &OptimizeParameters::anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_initial_queue_size)
        .def_rw("anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor", &OptimizeParameters::anytime_sequential_value_correction_subproblem_local_search_initial_maximum_number_of_moves_factor)
        .def_rw("not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size", &OptimizeParameters::not_anytime_sequential_value_correction_subproblem_tree_search_periodic_packing_queue_size)
        .def_rw("not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size", &OptimizeParameters::not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size)
        .def_rw("not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor", &OptimizeParameters::not_anytime_sequential_value_correction_subproblem_local_search_maximum_number_of_moves_factor)
        .def_rw("not_anytime_dichotomic_search_subproblem_tree_search_queue_size", &OptimizeParameters::not_anytime_dichotomic_search_subproblem_tree_search_queue_size)
        .def_rw("dichotomic_search_sequential_value_correction_minimum_queue_size", &OptimizeParameters::dichotomic_search_sequential_value_correction_minimum_queue_size)
        .def_rw("reduction_parameters", &OptimizeParameters::reduction_parameters);

    nb::class_<Handle> output = bind_output<Instance, Solution, irregular::Output>(m);
    def_output_field(output, "knapsack_bound", &irregular::Output::knapsack_bound);
    def_output_field(output, "bin_packing_bound", &irregular::Output::bin_packing_bound);
    def_output_field(output, "variable_sized_bin_packing_bound", &irregular::Output::variable_sized_bin_packing_bound);
    def_output_field(output, "open_dimension_x_bound", &irregular::Output::open_dimension_x_bound);
    def_output_field(output, "open_dimension_y_bound", &irregular::Output::open_dimension_y_bound);
    def_output_field(output, "is_proven_infeasible", &irregular::Output::is_proven_infeasible);
    def_output_field(output, "infeasible_subset", &irregular::Output::infeasible_subset);

    m.def("optimize",
            [](std::shared_ptr<Instance> instance, const OptimizeParameters& parameters) {
                return run_optimize<Instance, irregular::Output>(
                        instance,
                        parameters,
                        [](const Instance& instance, const OptimizeParameters& parameters) {
                            return irregular::optimize(instance, parameters);
                        });
            },
            nb::arg("instance"),
            nb::arg("parameters") = default_optimize_parameters<OptimizeParameters>());
}
