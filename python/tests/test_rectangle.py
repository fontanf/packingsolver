import _thread
import gc
import io
import json
import math
import os
import random
import re
import threading

import pytest

import packingsolver.rectangle as psr


DATA_DIR = os.path.join(
        os.path.dirname(__file__), "..", "..", "data", "rectangle", "tests")


def quiet_parameters(**kwargs):
    parameters = psr.OptimizeParameters()
    parameters.verbosity_level = 0
    # In anytime mode, the algorithms keep improving until the time limit
    # unless the bound proves the solution optimal.
    parameters.optimization_mode = psr.OptimizationMode.NotAnytimeSequential
    for name, value in kwargs.items():
        setattr(parameters, name, value)
    return parameters


def bin_packing_instance(item_copies):
    """'item_copies' 5x5 squares in 10x10 bins."""
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    instance_builder.add_bin_type(10, 10, copies=10)
    instance_builder.add_item_type(5, 5, copies=item_copies)
    return instance_builder.build()


def large_knapsack_instance(number_of_item_types, seed=0):
    rng = random.Random(seed)
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.Knapsack)
    instance_builder.add_bin_type(1000, 1000)
    for _ in range(number_of_item_types):
        x = rng.randint(20, 200)
        y = rng.randint(20, 200)
        instance_builder.add_item_type(x, y, profit=rng.randint(1, 1000))
    return instance_builder.build()


def test_instance_builder():
    instance = bin_packing_instance(5)
    assert instance.objective() == psr.Objective.BinPacking
    assert instance.number_of_item_types() == 1
    assert instance.number_of_items() == 5
    assert instance.number_of_bin_types() == 1
    assert instance.item_type(0).x == 5
    assert instance.item_type(0).copies == 5
    assert not instance.item_type(0).oriented
    assert instance.bin_type(0).x == 10
    assert instance.bin_type(0).copies == 10
    assert "Number of item types" in instance.format()
    with pytest.raises(IndexError):
        instance.item_type(1)
    with pytest.raises(IndexError):
        instance.bin_type(-1)


def test_instance_builder_invalid_argument():
    instance_builder = psr.InstanceBuilder()
    with pytest.raises(ValueError):
        instance_builder.add_item_type(-1, 5)


def test_item_item_minimum_spacing():
    # 3 items of 3 x 10 in bins of 10 x 10 with an item-item minimum spacing
    # of 1: they need a length of 11, so they don't fit in a single bin.
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    with pytest.raises(ValueError):
        instance_builder.set_item_item_minimum_spacing(-1)
    instance_builder.set_item_item_minimum_spacing(1)
    instance_builder.add_bin_type(10, 10, copies=3)
    instance_builder.add_item_type(3, 10, copies=3)
    instance = instance_builder.build()
    assert instance.item_item_minimum_spacing() == 1
    output = psr.optimize(instance, quiet_parameters())
    assert output.solution.feasible()
    assert output.solution.number_of_bins() == 2


INSTANCE_BUILDER_HEADER = os.path.join(
        os.path.dirname(__file__), "..", "..",
        "include", "packingsolver", "rectangle", "instance_builder.hpp")

# C++ per-type setters/adders whose Python keyword is not the plain suffix of
# the method name.
RENAMED_KEYWORDS = {
    "set_item_type_group": "group_id",
    "set_item_type_eligibility": "eligibility_id",
    "add_bin_type_eligibility": "eligibility_ids",
}

# C++ per-type setters/adders deliberately not exposed as keywords.
NOT_BOUND = {
    "set_bin_type_rect": "the dimensions are the positional arguments of 'add_bin_type'",
    "set_bin_type_semi_trailer_truck_parameters": "'SemiTrailerTruckData' is not bound in Python",
    "add_bin_type_resource": "creates a resource with its own id; kept as a method",
    "set_bin_type_resource_tolerance": "needs a resource id; kept as a method",
}


def keyword_arguments(function):
    """Names of the keyword-only arguments of a nanobind function."""
    names = set()
    signatures = getattr(function, "__nb_signature__", None)
    if signatures is not None:
        signatures = [signature[0] for signature in signatures]
    else:
        signatures = [
            line for line in function.__doc__.splitlines()
            if "(" in line and "->" in line]
    for signature in signatures:
        if "*," not in signature:
            continue
        keywords = signature[signature.index("*,") + 2:signature.rindex(")")]
        names.update(re.findall(r"(\w+)\s*:", keywords))
    return names


def test_add_item_type_keywords():
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.Knapsack)
    instance_builder.add_bin_type(1000, 700, eligibility_ids=[2])
    item_type_id = instance_builder.add_item_type(
            250, 200,
            oriented=True,
            group_id=1,
            weight=3.5,
            eligibility_id=2,
            profit=30,
            copies=4,
            copies_min=1)
    assert item_type_id == 0
    instance = instance_builder.build()
    item_type = instance.item_type(0)
    assert item_type.x == 250
    assert item_type.y == 200
    assert item_type.oriented
    assert item_type.group_id == 1
    assert item_type.weight == 3.5
    assert item_type.eligibility_id == 2
    assert item_type.profit == 30
    assert item_type.copies == 4
    assert item_type.copies_min == 1


def test_add_item_type_defaults():
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    instance_builder.add_bin_type(1000, 700)
    instance_builder.add_item_type(250, 200)
    instance_builder.add_item_type(250, 200, copies=3)
    instance = instance_builder.build()
    item_type = instance.item_type(0)
    assert not item_type.oriented
    assert item_type.group_id == 0
    assert item_type.eligibility_id == -1
    assert item_type.profit == 250 * 200
    assert item_type.copies == 1
    # 'copies_min' is resolved in 'build()' from the objective and 'copies'.
    assert item_type.copies_min == 1
    assert instance.item_type(1).copies_min == 3


def test_add_bin_type_keywords():
    instance_builder = psr.InstanceBuilder()
    bin_type_id = instance_builder.add_bin_type(
            1000, 700,
            cost=10,
            maximum_weight=100.0,
            eligibility_ids=[0, 2],
            copies=5,
            copies_min=2)
    assert bin_type_id == 0
    instance_builder.add_item_type(250, 200)
    instance = instance_builder.build()
    bin_type = instance.bin_type(0)
    assert bin_type.x == 1000
    assert bin_type.y == 700
    assert bin_type.cost == 10
    assert bin_type.maximum_weight == 100.0
    assert list(bin_type.eligibility_ids) == [0, 2]
    assert bin_type.copies == 5
    assert bin_type.copies_min == 2


def test_add_bin_type_defaults():
    instance_builder = psr.InstanceBuilder()
    instance_builder.add_bin_type(1000, 700)
    instance_builder.add_item_type(250, 200)
    instance = instance_builder.build()
    bin_type = instance.bin_type(0)
    assert bin_type.cost == 1000 * 700
    assert list(bin_type.eligibility_ids) == []
    assert bin_type.copies == 1
    assert bin_type.copies_min == 0


def test_add_type_invalid_keyword():
    instance_builder = psr.InstanceBuilder()
    with pytest.raises(ValueError):
        instance_builder.add_item_type(5, 5, copies=0)
    # 'copies_min' > 'copies' is checked when the instance is built.
    bin_instance_builder = psr.InstanceBuilder()
    bin_instance_builder.add_bin_type(5, 5, copies=2, copies_min=3)
    bin_instance_builder.add_item_type(5, 5)
    with pytest.raises(ValueError, match="copies_min"):
        bin_instance_builder.build()
    with pytest.raises(TypeError):
        instance_builder.add_item_type(5, 5, unknown=1)
    # Only the dimensions are positional.
    with pytest.raises(TypeError):
        instance_builder.add_item_type(5, 5, True)


def test_removed_setters():
    for name in [
            "set_item_type_group",
            "set_item_type_weight",
            "set_item_type_eligibility",
            "set_item_type_profit",
            "set_item_type_copies",
            "set_item_type_copies_min",
            "set_bin_type_cost",
            "set_bin_type_maximum_weight",
            "add_bin_type_eligibility",
            "set_bin_type_copies",
            "set_bin_type_copies_min"]:
        assert not hasattr(psr.InstanceBuilder, name), name
    # Kept methods.
    for name in [
            "add_defect",
            "add_bin_type_resource",
            "set_bin_type_resource_tolerance",
            "remove_bin_type_resource",
            "add_resource_consumption",
            "set_group_weight_constraints",
            "set_item_types_infinite_copies",
            "set_bin_types_infinite_copies"]:
        assert hasattr(psr.InstanceBuilder, name), name


def test_instance_builder_keywords_in_sync_with_cpp():
    """Every C++ per-type setter/adder is a keyword or listed in NOT_BOUND."""
    with open(INSTANCE_BUILDER_HEADER) as header_file:
        header = header_file.read()
    methods = set(re.findall(
            r"\b((?:set|add)_(?:item|bin)_type_\w+)\s*\(\s*"
            r"(?:const\s+)?\w+\s*&?\s*(?:item|bin)_type_id\b",
            header))
    assert "set_item_type_copies" in methods
    assert "add_bin_type_eligibility" in methods
    keywords = {
        "item": keyword_arguments(psr.InstanceBuilder.add_item_type),
        "bin": keyword_arguments(psr.InstanceBuilder.add_bin_type),
    }
    assert "copies" in keywords["item"]
    assert "copies" in keywords["bin"]
    for method in sorted(methods):
        if method in NOT_BOUND:
            continue
        kind = "item" if "_item_type_" in method else "bin"
        prefix = method.split("_")[0] + "_" + kind + "_type_"
        keyword = RENAMED_KEYWORDS.get(method, method[len(prefix):])
        assert keyword in keywords[kind], (
                "C++ method '" + method + "' is neither the keyword '"
                + keyword + "' of 'add_" + kind + "_type' nor in NOT_BOUND.")
    for method in list(NOT_BOUND) + list(RENAMED_KEYWORDS):
        assert method in methods, (
                "'" + method + "' is not a C++ per-type method anymore.")


def test_build_resets_builder():
    instance_builder = psr.InstanceBuilder()
    instance_builder.add_bin_type(10, 10)
    instance_builder.add_item_type(5, 5)
    instance = instance_builder.build()
    assert instance.number_of_item_types() == 1
    assert instance_builder.build().number_of_item_types() == 0


def test_bin_packing():
    output = psr.optimize(bin_packing_instance(5), quiet_parameters())
    solution = output.solution
    assert solution.feasible()
    assert solution.full()
    assert solution.number_of_items() == 5
    assert solution.number_of_bins() == 2
    assert output.bin_packing_bound == 2
    assert output.is_proven_optimal()

    items = [
        item
        for bin_pos in range(solution.number_of_different_bins())
        for item in solution.bin(bin_pos).items]
    assert len(items) == 5
    for item in items:
        assert item.item_type_id == 0
        assert 0 <= item.x <= 5 and 0 <= item.y <= 5
    with pytest.raises(IndexError):
        solution.bin(solution.number_of_different_bins())


def test_resources():
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    bin_type_id = instance_builder.add_bin_type(100, 100, copies=3)
    resource_id = instance_builder.add_bin_type_resource(bin_type_id, 10.0)
    item_type_id = instance_builder.add_item_type(10, 10, copies=3)
    instance_builder.add_resource_consumption(
            bin_type_id, resource_id, item_type_id, [5.0])
    instance = instance_builder.build()
    assert instance.bin_type(0).number_of_resources() == 1
    solution = psr.optimize(instance, quiet_parameters()).solution
    assert solution.feasible()
    assert solution.resource_feasible()
    assert solution.full()
    assert solution.number_of_bins() == 2
    for bin_pos in range(solution.number_of_different_bins()):
        assert len(solution.bin(bin_pos).resource_consumption) == 1
        assert solution.bin(bin_pos).resource_consumption[0] <= 10.0


def test_knapsack():
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.Knapsack)
    instance_builder.add_bin_type(10, 10)
    # Only one of the two 10x6 items fits; the one with the largest profit
    # must be selected, together with the 10x4 item.
    for x, y, profit in [(10, 6, 5), (10, 6, 7), (10, 4, 3)]:
        instance_builder.add_item_type(x, y, oriented=True, profit=profit)
    output = psr.optimize(instance_builder.build(), quiet_parameters())
    assert output.solution.profit() == 10
    assert output.solution.item_copies(1) == 1
    assert output.solution.item_copies(0) == 0
    assert output.knapsack_bound == 10
    assert output.is_proven_optimal()


def test_read_csv():
    path = os.path.join(DATA_DIR, "bin_packing_full_bin_item_exact_fit")
    instance_builder = psr.InstanceBuilder()
    instance_builder.read_item_types(os.path.join(path, "items.csv"))
    instance_builder.read_bin_types(os.path.join(path, "bins.csv"))
    instance_builder.read_parameters(os.path.join(path, "parameters.csv"))
    instance = instance_builder.build()
    assert instance.objective() == psr.Objective.BinPacking
    output = psr.optimize(instance, quiet_parameters())
    assert output.solution.number_of_bins() == 2


def test_read_missing_file():
    instance_builder = psr.InstanceBuilder()
    with pytest.raises(Exception):
        instance_builder.read_item_types("this/file/does/not/exist.csv")


def test_write(tmp_path):
    instance = bin_packing_instance(5)
    instance_path = str(tmp_path / "instance.json")
    instance.write(instance_path, psr.InstanceFormat.Json)
    instance_builder = psr.InstanceBuilder()
    instance_builder.read(instance_path)
    assert instance_builder.build().number_of_items() == 5

    output = psr.optimize(instance, quiet_parameters())
    certificate_path = str(tmp_path / "solution.csv")
    output.solution.write(certificate_path)
    assert os.path.getsize(certificate_path) > 0


def test_solution_read(tmp_path):
    """A certificate written by 'Solution.write' reads back as the same solution."""
    instance = bin_packing_instance(5)
    output = psr.optimize(instance, quiet_parameters())
    certificate_path = tmp_path / "solution.csv"
    output.solution.write(str(certificate_path))
    for source in (str(certificate_path), certificate_path, io.StringIO(certificate_path.read_text())):
        solution = psr.Solution.read(instance, source)
        assert solution.feasible()
        assert solution.number_of_bins() == output.solution.number_of_bins()
        assert solution.to_json() == output.solution.to_json()
        stream = io.StringIO()
        solution.write(stream)
        assert stream.getvalue() == certificate_path.read_text()


def test_solution_read_keeps_the_instance_alive(tmp_path):
    output = psr.optimize(bin_packing_instance(5), quiet_parameters())
    certificate_path = str(tmp_path / "solution.csv")
    output.solution.write(certificate_path)
    solution = psr.Solution.read(bin_packing_instance(5), certificate_path)
    gc.collect()
    assert solution.to_json() == output.solution.to_json()


def test_solution_read_invalid_source():
    with pytest.raises(TypeError):
        psr.Solution.read(bin_packing_instance(5), 0)


def test_to_json():
    output = psr.optimize(bin_packing_instance(5), quiet_parameters())
    json = output.to_json()
    assert isinstance(json, dict)
    assert json["SolutionLabel"] == output.solution_label
    assert json["SolutionLabel"] != ""
    assert json["BinPackingBoundLabel"] != ""
    assert json["BinPackingBound"] == 2
    assert json["Solution"] == output.solution.to_json()
    assert json["Solution"]["NumberOfBins"] == 2


def test_json_output(tmp_path):
    """Full JSON output, as written by the CLI with '--output'."""
    parameters = quiet_parameters(write_json_output=True)
    output = psr.optimize(bin_packing_instance(5), parameters)
    assert output.json["Output"] == output.to_json()
    assert output.json["Parameters"]["TimeLimit"] == math.inf
    assert output.json["IntermediaryOutputs"]
    assert output.json["IntermediaryOutputs"][-1]["Solution"] == output.solution.to_json()
    path = tmp_path / "output.json"
    output.write_json_output(path)
    with open(path) as f:
        assert json.load(f)["Output"]["SolutionLabel"] == output.solution_label

    # Not recorded by default.
    output = psr.optimize(bin_packing_instance(5), quiet_parameters())
    assert output.json is None
    assert output.maximum_memory_megabytes == 0
    with pytest.raises(ValueError, match="write_json_output"):
        output.write_json_output(path)


def test_parameters():
    parameters = psr.OptimizeParameters()
    assert parameters.time_limit == math.inf
    parameters.time_limit = 1.5
    assert parameters.time_limit == 1.5
    # Unit tests don't run with a time limit: their result would depend on
    # the speed of the machine.
    parameters.time_limit = math.inf
    parameters.optimization_mode = psr.OptimizationMode.NotAnytimeSequential
    parameters.tree_search_guides = [0, 1]
    assert parameters.tree_search_guides == [0, 1]
    parameters.tree_search_directions = [psr.Direction.X]
    parameters.reduction_parameters.reduce = False
    assert not parameters.reduction_parameters.reduce
    parameters.verbosity_level = 0
    output = psr.optimize(bin_packing_instance(5), parameters)
    assert output.solution.number_of_bins() == 2


def test_lifetimes():
    """Outputs and solutions stay valid after their instance is dropped."""
    output = psr.optimize(bin_packing_instance(5), quiet_parameters())
    gc.collect()
    solution = output.solution
    del output
    gc.collect()
    assert solution.number_of_bins() == 2
    assert solution.bin(0).bin_type_id == 0


def test_new_solution_callback():
    outputs = []
    parameters = quiet_parameters()
    parameters.new_solution_callback = outputs.append
    assert parameters.new_solution_callback == outputs.append
    psr.optimize(bin_packing_instance(5), parameters)
    assert len(outputs) >= 1
    gc.collect()
    # The outputs passed to the callback are copies that can be kept.
    assert outputs[-1].solution.number_of_bins() == 2

    parameters.new_solution_callback = None
    assert parameters.new_solution_callback is None
    with pytest.raises(TypeError):
        parameters.new_solution_callback = 3


def test_new_solution_callback_exception():
    def callback(output):
        raise ValueError("stop")

    parameters = quiet_parameters()
    parameters.new_solution_callback = callback
    with pytest.raises(ValueError, match="stop"):
        psr.optimize(bin_packing_instance(5), parameters)


@pytest.mark.parametrize("algorithm", [
    "use_column_generation",
    "use_benders_decomposition",
    "use_bar_relaxation",
    "use_conservative_scales",
])
def test_linear_programming_algorithms(algorithm):
    """Algorithms solving LPs, including in nested subproblems."""
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    instance_builder.add_bin_type(100, 100, copies=50)
    for x, y, copies in [(30, 40, 20), (50, 20, 15), (70, 35, 8)]:
        instance_builder.add_item_type(x, y, oriented=True, copies=copies)
    parameters = quiet_parameters(
            optimization_mode=psr.OptimizationMode.NotAnytimeSequential)
    setattr(parameters, algorithm, True)
    output = psr.optimize(instance_builder.build(), parameters)
    assert output.bin_packing_bound >= 6
    if output.solution.feasible():
        assert output.solution.number_of_bins() >= output.bin_packing_bound


def test_keyboard_interrupt():
    instance = large_knapsack_instance(500)
    parameters = quiet_parameters(
            optimization_mode=psr.OptimizationMode.Anytime)
    timer = threading.Timer(0.5, _thread.interrupt_main)
    timer.start()
    try:
        with pytest.raises(KeyboardInterrupt):
            psr.optimize(instance, parameters)
    finally:
        timer.cancel()
