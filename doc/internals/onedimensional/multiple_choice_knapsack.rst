.. _internals_onedimensional_multiple_choice_knapsack:

Multiple-choice knapsack
========================

Objectives
----------

This algorithm solves the :code:`knapsack` objective with a single bin whose resources each involve a single item type, and without other constraints than the length of the bin. It solves these instances to optimality.

Principle
---------

With such resources, the profit of the copies of an item type packed in the bin only depends on their number:

* a penalized resource subtracts its penalty from the profit when the consumption of the copies crosses its capacity; with a negative penalty, it is a bonus;
* a hard resource bounds the number of copies.

The profit of :math:`t` copies of item type :math:`j` is therefore a function :math:`f_j(t)`, which isn't linear in :math:`t` in general, so the problem isn't a knapsack problem with copies anymore. It is a multiple-choice knapsack problem:

* each item type :math:`j` is a group;
* the items of the group are the numbers of copies :math:`t = 1, \dots, \min(q_j, \lfloor C / \ell_j \rfloor)`, with weight :math:`t \ell_j` and profit :math:`f_j(t)`, computed copy by copy as in the solution, which charges the penalty of a resource each time its consumption crosses its capacity; the numbers of copies for which a hard resource is exceeded, and the following ones, are left out;
* at most one item of each group is selected, so a group may be left empty; the items with a profit which isn't positive are left out, since leaving the group empty is better.

Algorithm
---------

The lengths and the capacity are divided by the greatest common divisor of the lengths of the item types, and the profits are multiplied by the largest power of 2 such that the sum of the largest profit of each group is at most :math:`2^{53}`, then rounded to integers. The problem is solved with the dynamic programming of Bellman over the capacity, implemented in `multiplechoiceknapsacksolver <https://github.com/fontanf/multiplechoiceknapsacksolver>`_, with a recursive scheme to retrieve the solution with a memory linear in the capacity: the groups are split in two halves, the values of each half are computed for all the capacities, which gives the share of the capacity of each half in an optimal solution, and each half is solved recursively with its share.

Its running time is proportional to the number of items of the multiple-choice knapsack problem times the capacity. The algorithm is used if this size is at most :math:`2^{27}` (parameter :code:`multiple_choice_knapsack_maximum_size`).

Automatic selection
-------------------

It is run first, before the other algorithms, for the :code:`knapsack` objective with a single bin, when it applies and its size is small enough. Its solution is optimal, so the other algorithms aren't run.

Source files
------------

* :code:`src/onedimensional/multiple_choice_knapsack.hpp`, :code:`src/onedimensional/multiple_choice_knapsack.cpp`
