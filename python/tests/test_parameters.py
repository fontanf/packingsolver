"""'OptimizeParameters' behaviours shared by every problem type."""

import gc
import importlib
import os
import re
import weakref

import pytest


PROBLEM_TYPES = [
    "rectangleguillotine",
    "rectangle",
    "box",
    "boxstacks",
    "onedimensional",
    "irregular",
]


@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_new_solution_callback_reference_cycle_is_collected(problem_type):
    """A callback referencing its parameters (e.g. through a closure or the
    module globals) creates a reference cycle, which the garbage collector
    must be able to collect."""
    ps = importlib.import_module("packingsolver." + problem_type)

    class Holder:
        pass

    def make_cycle():
        holder = Holder()
        holder.parameters = ps.OptimizeParameters()
        holder.parameters.new_solution_callback = lambda output: holder
        return weakref.ref(holder)

    holder_ref = make_cycle()
    gc.collect()
    assert holder_ref() is None


# Fields of the C++ structs which are deliberately not available in Python.
NOT_BOUND = {
    # Non-owning pointer.
    "fixed_items",
    # Fields of 'ReductionParameters' overwritten by 'optimize' with the ones
    # of 'OptimizeParameters'.
    "ReductionParameters.linear_programming_solver_name",
    "ReductionParameters.optimization_mode",
}


def cpp_fields(problem_type, header, struct):
    """Names of the fields of a C++ parameters struct, read from its header."""
    path = os.path.join(
            os.path.dirname(__file__), "..", "..",
            "include", "packingsolver", problem_type, header)
    with open(path) as f:
        content = f.read()
    body = re.search(
            r"^struct " + struct + r"\b[^{;]*\{(.*?)^\};",
            content,
            re.DOTALL | re.MULTILINE).group(1)
    body = re.sub(r"/\*.*?\*/|//[^\n]*", "", body, flags=re.DOTALL)
    return re.findall(
            r"^    [\w:<>, *]+?[ *](\w+)\s*(?:=[^;]*|\{[^;]*\})?;",
            body,
            re.MULTILINE)


@pytest.mark.parametrize("header, struct", [
    ("optimize.hpp", "OptimizeParameters"),
    ("reduction.hpp", "ReductionParameters"),
    # Base of the 'OptimizeParameters' of all the problem types.
    (os.path.join("..", "algorithms", "common.hpp"), "Parameters"),
])
@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_all_cpp_parameters_are_bound(problem_type, header, struct):
    """All the parameters available in C++ are available in Python, and can be
    set."""
    ps = importlib.import_module("packingsolver." + problem_type)
    parameters = getattr(ps, "OptimizeParameters" if struct == "Parameters" else struct)()
    fields = [
        field
        for field in cpp_fields(problem_type, header, struct)
        if field not in NOT_BOUND and struct + "." + field not in NOT_BOUND]
    assert fields
    assert [field for field in fields if not hasattr(parameters, field)] == []
    for field in fields:
        value = getattr(parameters, field)
        if isinstance(value, bool):
            new_value = not value
        elif isinstance(value, (int, float)):
            new_value = value + 1
        elif isinstance(value, str):
            new_value = value + "a"
        else:
            continue
        setattr(parameters, field, new_value)
        assert getattr(parameters, field) == new_value


def test_log_files(tmp_path):
    """The files of the logs of the algorithms are written."""
    psr = importlib.import_module("packingsolver.rectangle")
    instance_builder = psr.InstanceBuilder()
    instance_builder.set_objective(psr.Objective.BinPacking)
    instance_builder.add_bin_type(100, 100, copies=50)
    for x in [51, 47, 43, 38, 34, 29]:
        instance_builder.add_item_type(x, 90 - x, copies=3)
    parameters = psr.OptimizeParameters()
    parameters.verbosity_level = 0
    parameters.optimization_mode = psr.OptimizationMode.NotAnytimeSequential
    parameters.reduction_parameters.reduce = False
    parameters.use_column_generation = True
    parameters.dual_pricing_instances_prefix = str(tmp_path / "dual")
    parameters.column_generation_messages_path = str(tmp_path / "messages.txt")
    psr.optimize(instance_builder.build(), parameters)
    assert (tmp_path / "dual_0.json").stat().st_size > 0
    assert (tmp_path / "messages.txt").stat().st_size > 0

    pso = importlib.import_module("packingsolver.onedimensional")
    instance_builder = pso.InstanceBuilder()
    instance_builder.set_objective(pso.Objective.BinPacking)
    instance_builder.add_bin_type(100, copies=50)
    for length in [51, 47, 43, 38, 34, 29, 23]:
        instance_builder.add_item_type(length, copies=3)
    parameters = pso.OptimizeParameters()
    parameters.verbosity_level = 0
    parameters.optimization_mode = pso.OptimizationMode.NotAnytimeSequential
    parameters.reduction_parameters.reduce = False
    parameters.use_milp_assignment = True
    parameters.milp_logs_prefix = str(tmp_path / "milp")
    pso.optimize(instance_builder.build(), parameters)
    assert list(tmp_path.glob("milp*.log"))
