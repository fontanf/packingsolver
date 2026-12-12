.. _internals_rectangleguillotine_small_patterns:

Small patterns
==============

Objectives
----------

This algorithm solves the :code:`knapsack` objective, with a single bin.

It generates guillotine patterns with few items and an unlimited number of stages, with the :code:`non-exact` and :code:`exact` cut types and any orientation of the first stage (a pattern which needs more stages than the instance allows isn't reported). It supports the cut thickness, the rotations of the items, the numbers of copies of the item types, and the resources (hard or penalized, with non-negative consumptions). It doesn't support the defects, the trims, the fixed items, the stacks, the minimum numbers of copies, the minimum waste length, the minimum and maximum distances between cuts, the maximum numbers of cuts, and the :code:`roadef2018` and :code:`homogenous` cut types.

Motivation
----------

In the pricing subproblems of the column generation, the profits of the items are dual values. The best pattern may then contain a few items of large profit, with a lot of waste around them. The tree searches miss these patterns: the blocks of the :ref:`tree search with maximal spaces <internals_rectangleguillotine_tree_search_maximal_spaces>` are built from the combinations of items of largest efficiency (profit per unit area), which are combinations of many small items, and with a small queue, the branches which place the few items of large profit are pruned. These patterns are then only found by the exact pricing, which takes much longer, and the column generation may run out of exact pricing calls before proving its bound.

Algorithm
---------

The algorithm enumerates the subsets of at most :math:`k` items, by decreasing profit of the items: a depth-first search adds the copies of the item types in this order.

**Dimensions of the patterns.** A guillotine pattern is a slicing tree: a pattern of a subset of items is obtained by placing a pattern of each part of a bipartition of the subset side by side (separated by a vertical cut) or one above the other (separated by a horizontal cut). Its dimensions are :math:`(w_1 + t + w_2, \max(h_1, h_2))` or :math:`(\max(w_1, w_2), h_1 + t + h_2)`, where :math:`t` is the cut thickness. For each subset, the Pareto-minimal dimensions of its patterns which fit in the bin are computed from the dimensions of the patterns of its bipartitions, and memoized. A subset without such dimensions doesn't fit in the bin, nor do its supersets.

**Pruning.** The profit of a pattern is the sum of the profits of its items minus the penalties of the penalized resources whose capacity is exceeded. A subset is pruned if:

* the profit of its items plus the profits of the next items which may still be added (the largest ones, since the items are sorted by decreasing profit) plus the sum of the negative penalties is not greater than the profit of the best known solution, or than the knapsack cutoff;
* the area of its items exceeds the area of the bin;
* it exceeds the capacity of a resource which is not penalized;
* it doesn't fit in the bin.

**Solution.** A pattern is converted into a solution from its slicing tree, where the consecutive cuts of the same orientation are merged; a sub-plate is added when the orientation of the cuts of a node of the slicing tree doesn't match the orientation of the stage, and to obtain the exact dimensions of the items.

**Maximum number of items.** In the non-anytime modes, :math:`k = 4` (:code:`--not-anytime-small-patterns-maximum-number-of-items`). In the :code:`anytime` and :code:`exact` modes, the enumeration is repeated with :math:`k = 1, 2, \dots` until the end. If an enumeration isn't limited by :math:`k` (no subset reaches :math:`k` items, and no subset is pruned only because of :math:`k`), all the patterns which may be better than the best known solution have been enumerated, whatever their number of items: the algorithm stops and proves the knapsack bound.

Automatic selection
-------------------

The algorithm is run for the :code:`knapsack` objective with a single bin whenever it supports the instance, in parallel with the other algorithms. In particular, it runs in the pricing of the :ref:`column generation <internals_generic_algorithms_column_generation>`, where it enumerates the patterns with at most 4 items in a few milliseconds.
