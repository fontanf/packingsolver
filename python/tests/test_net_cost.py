"""'Solution.net_cost' is available for all the problem types."""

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


@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
def test_net_cost(problem_type):
    """An item of half the size of the bin: the leftover of the bin is
    refunded, so the net cost is positive and lower than the cost."""
    ps = importlib.import_module("packingsolver." + problem_type)
    instance_builder = ps.InstanceBuilder()
    instance_builder.set_objective(ps.Objective.VariableSizedBinPackingWithLeftovers)
    if problem_type in ("rectangleguillotine", "rectangle"):
        instance_builder.add_bin_type(10, 10, copies=2)
        instance_builder.add_item_type(5, 10)
    elif problem_type in ("box", "boxstacks"):
        instance_builder.add_bin_type(10, 10, 10, copies=2)
        instance_builder.add_item_type(5, 10, 10)
    elif problem_type == "onedimensional":
        instance_builder.add_bin_type(10, copies=2)
        instance_builder.add_item_type(5)
    else:
        instance_builder.add_bin_type(ps.build_rectangle(0, 10, 0, 10), copies=2)
        instance_builder.add_item_type(ps.build_rectangle(0, 5, 0, 10))
    instance = instance_builder.build()
    parameters = ps.OptimizeParameters()
    parameters.verbosity_level = 0
    parameters.optimization_mode = ps.OptimizationMode.NotAnytimeSequential
    solution = ps.optimize(instance, parameters).solution
    assert solution.feasible()
    assert solution.number_of_bins() == 1
    assert 0 < solution.net_cost() < solution.cost()
