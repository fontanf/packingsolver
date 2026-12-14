"""'maximum_size_of_the_solution_pool' sets how many solutions
'Output.solutions' keeps, best first."""

import importlib
import os

import pytest

import packingsolver.rectangleguillotine as psg


DATA_DIR = os.path.join(os.path.dirname(__file__), "..", "..", "data")

PROBLEM_TYPES = [
    "rectangleguillotine",
    "rectangle",
    "box",
    "boxstacks",
    "onedimensional",
    "irregular",
]


def build_small(problem_type):
    """Four items, two per bin, four bins offered: two bins are used."""
    ps = importlib.import_module("packingsolver." + problem_type)
    instance_builder = ps.InstanceBuilder()
    instance_builder.set_objective(ps.Objective.BinPacking)
    if problem_type in ("rectangleguillotine", "rectangle"):
        instance_builder.add_bin_type(10, 10, copies=4)
        instance_builder.add_item_type(5, 10, copies=4)
    elif problem_type in ("box", "boxstacks"):
        instance_builder.add_bin_type(10, 10, 10, copies=4)
        instance_builder.add_item_type(5, 10, 10, copies=4)
    elif problem_type == "onedimensional":
        instance_builder.add_bin_type(10, copies=4)
        instance_builder.add_item_type(5, copies=4)
    else:
        instance_builder.add_bin_type(ps.build_rectangle(0, 10, 0, 10), copies=4)
        instance_builder.add_item_type(ps.build_rectangle(0, 5, 0, 10), copies=4)
    return ps, instance_builder.build()


def build_users_2025_03_04():
    path = os.path.join(DATA_DIR, "rectangleguillotine", "users", "2025-03-04")
    instance_builder = psg.InstanceBuilder()
    instance_builder.read_item_types(os.path.join(path, "items.csv"))
    instance_builder.read_bin_types(os.path.join(path, "bins.csv"))
    instance_builder.read_parameters(os.path.join(path, "parameters.csv"))
    return instance_builder.build()


def optimize_anytime(ps, instance, pool_size, time_limit):
    reported = []
    parameters = ps.OptimizeParameters()
    parameters.verbosity_level = 0
    parameters.optimization_mode = ps.OptimizationMode.Anytime
    parameters.time_limit = time_limit
    parameters.maximum_size_of_the_solution_pool = pool_size
    parameters.new_solution_callback = (
        lambda output: reported.append(output.solution.number_of_bins()))
    return ps.optimize(instance, parameters), reported


@pytest.mark.parametrize("problem_type", PROBLEM_TYPES)
@pytest.mark.parametrize("pool_size", [1, 10])
def test_pool_holds_complete_solutions_only(problem_type, pool_size):
    """The empty placeholder solution never takes a slot of the pool."""
    ps, instance = build_small(problem_type)
    output, _ = optimize_anytime(ps, instance, pool_size, 1.0)
    solutions = output.solutions
    assert 1 <= len(solutions) <= pool_size
    for solution in solutions:
        assert solution.number_of_items() == instance.number_of_items()
    assert solutions[0].number_of_bins() == output.solution.number_of_bins()


def test_default_pool_keeps_one_solution():
    instance = build_users_2025_03_04()
    parameters = psg.OptimizeParameters()
    assert parameters.maximum_size_of_the_solution_pool == 1
    output, reported = optimize_anytime(psg, instance, 1, 2.0)
    assert len(reported) > 1
    assert len(output.solutions) == 1


def test_pool_keeps_several_solutions_best_first():
    instance = build_users_2025_03_04()
    output, reported = optimize_anytime(psg, instance, 10, 2.0)
    # The search reports several improving solutions: the pool keeps them.
    assert len(reported) > 1
    solutions = output.solutions
    assert 1 < len(solutions) <= 10
    for solution in solutions:
        assert solution.number_of_items() == instance.number_of_items()
    numbers_of_bins = [solution.number_of_bins() for solution in solutions]
    assert numbers_of_bins == sorted(numbers_of_bins)
    assert solutions[0].number_of_bins() == output.solution.number_of_bins()
