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
])
@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_all_cpp_parameters_are_bound(problem_type, header, struct):
    """All the parameters available in C++ are available in Python, and can be
    set."""
    ps = importlib.import_module("packingsolver." + problem_type)
    parameters = getattr(ps, struct)()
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
        else:
            continue
        setattr(parameters, field, new_value)
        assert getattr(parameters, field) == new_value
