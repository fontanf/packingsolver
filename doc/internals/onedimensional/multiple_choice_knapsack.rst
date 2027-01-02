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

The lengths and the capacity are divided by the greatest common divisor of the lengths of the item types, and the profits are multiplied by the largest power of 2 such that the sum of the largest profit of each group is at most :math:`2^{53}`, then rounded to integers. The problem is solved with the primal-dual dynamic programming algorithm (the minimal algorithm of Pisinger, 1995), implemented in `multiplechoiceknapsacksolver <https://github.com/fontanf/multiplechoiceknapsacksolver>`_:

* the linear relaxation is solved; its solution, the break solution, selects one item in each group, and is feasible;
* the groups are added one by one to a core, those whose items are the most likely to replace the item of the break solution first, according to their gradients; the selections of items of the groups of the core are enumerated by dynamic programming over their weight, the other groups keeping the item of the break solution;
* the states which can't lead to a better solution, according to the gradients of the groups outside the core, are removed, and the items of a group which can't lead to a better solution, according to the linear relaxation, are removed before the group is added to the core;
* the algorithm stops when no state remains: the best solution found is optimal.

The core usually contains few groups, so the running time doesn't grow with the capacity, contrary to the dynamic programming over the whole capacity. In the worst case, it is proportional to the number of items of the multiple-choice knapsack problem times the capacity. The algorithm stops if its number of states exceeds :math:`2^{20}` (parameter :code:`multiple_choice_knapsack_maximum_number_of_states`): its solution isn't proven optimal, so it is discarded, and the problem is solved by the other algorithms.

Automatic selection
-------------------

It is run first, before the other algorithms, for the :code:`knapsack` objective with a single bin, when it applies. If it proves the optimality of its solution, which it usually does, the other algorithms aren't run.

Source files
------------

* :code:`src/onedimensional/multiple_choice_knapsack.hpp`, :code:`src/onedimensional/multiple_choice_knapsack.cpp`

References:

* "A minimal algorithm for the multiple-choice knapsack problem" (Pisinger, 1995)

  * https://doi.org/10.1016/0377-2217(95)00015-I
