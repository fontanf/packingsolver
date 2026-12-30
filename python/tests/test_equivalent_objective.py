"""Instances solved as instances of an equivalent objective: 'BinPacking' and
'VariableSizedBinPacking' with a single bin ('Feasibility'), and
'VariableSizedBinPacking' with a single bin type ('BinPacking')."""

import importlib

import pytest


PROBLEM_TYPES = [
    "rectangleguillotine",
    "rectangle",
    "box",
    "boxstacks",
    "onedimensional",
    "irregular",
]


def build(problem_type, objective, item_copies, **bin_keywords):
    """Bins 10 (x 10 (x 10)) and items 5 (x 10 (x 10)): two items per bin."""
    ps = importlib.import_module("packingsolver." + problem_type)
    instance_builder = ps.InstanceBuilder()
    instance_builder.set_objective(getattr(ps.Objective, objective))
    if problem_type in ("rectangleguillotine", "rectangle"):
        instance_builder.add_bin_type(10, 10, **bin_keywords)
        instance_builder.add_item_type(5, 10, copies=item_copies)
    elif problem_type in ("box", "boxstacks"):
        instance_builder.add_bin_type(10, 10, 10, **bin_keywords)
        instance_builder.add_item_type(5, 10, 10, copies=item_copies)
    elif problem_type == "onedimensional":
        instance_builder.add_bin_type(10, **bin_keywords)
        instance_builder.add_item_type(5, copies=item_copies)
    else:
        instance_builder.add_bin_type(ps.build_rectangle(0, 10, 0, 10), **bin_keywords)
        instance_builder.add_item_type(ps.build_rectangle(0, 5, 0, 10), copies=item_copies)
    instance = instance_builder.build()
    parameters = ps.OptimizeParameters()
    parameters.verbosity_level = 0
    parameters.optimization_mode = ps.OptimizationMode.NotAnytimeSequential
    return ps.optimize(instance, parameters)


@pytest.mark.parametrize("objective", ["BinPacking", "VariableSizedBinPacking"])
@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_single_bin(problem_type, objective):
    """A single bin: solved as a 'Feasibility' instance."""
    output = build(problem_type, objective, 2, cost=7, copies=1)
    assert output.solution.feasible()
    assert output.solution.number_of_bins() == 1
    assert output.solution.cost() == 7
    assert output.is_proven_optimal()


@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_single_bin_type_copies_min(problem_type):
    """'VariableSizedBinPacking' with a single bin type: solved as a
    'BinPacking' instance. The 4 items fit in 2 bins, and 3 bins are
    mandatory: an empty bin is added."""
    output = build(problem_type, "VariableSizedBinPacking", 4, cost=7, copies=5, copies_min=3)
    assert output.solution.feasible()
    assert output.solution.number_of_bins() == 3
    assert output.solution.cost() == 21
    assert output.is_proven_optimal()
