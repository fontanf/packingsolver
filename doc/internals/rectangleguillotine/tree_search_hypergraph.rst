.. _internals_rectangleguillotine_tree_search_hypergraph:

Tree search hypergraph
======================

Objectives
----------

This algorithm solves the :code:`feasibility` and :code:`knapsack` objectives, with a single bin, exactly.

It generates guillotine patterns with any number of stages, or an unlimited number of stages, with the :code:`non-exact`, :code:`exact` and :code:`roadef2018` cut types (any cut type with an unlimited number of stages) and any orientation of the first stage. It supports the cut thickness, the rotations of the items, the hard trims, the soft right and top trims, and the resources. It doesn't support the defects, the stacks, the minimum waste length, the minimum and maximum distances between cuts, the maximum numbers of cuts, the soft left and bottom trims, and the :code:`homogenous` cut type with a limited number of stages.

It is the bidirectional labeling algorithm with b-values in a decision hypergraph of Léonard and Clautiaux (2026), with the bounds of the linear relaxation of the flow formulation of the hypergraph (Léonard and Clautiaux, 2026).

Decision hypergraph
-------------------

A *state* is a sub-plate of a pattern. A *hyperarc* decomposes a state, its *target*, into one or two smaller states, its *sources*: a pattern of the target is made of a pattern of each source. A state can also be a *leaf*: waste, or items. A pattern of the bin is then a tree of states, from the bin to the leaves.

**Limited number of stages.** With :math:`K` stages, there are two kinds of states, where :math:`o` is an orientation (vertical or horizontal), :math:`\bar{o}` the other orientation, and :math:`r` the number of stages left:

* :math:`N(w, h, o, r)`: a sub-plate of dimensions :math:`w \times h`, whose sub-plates, if it is cut, are obtained by cuts of orientation :math:`o`. The bin is :math:`N(W, H, o_1, K)`, where :math:`o_1` is the orientation of the first stage. It is a leaf: waste, an item of dimensions :math:`w \times h` (except for the bin itself), or, if :math:`r = 0`, the items separated by the extra cut of the cut type (one item and a waste for :code:`non-exact`, one or two items and a waste for :code:`roadef2018`). Otherwise, if :math:`r \ge 1`, it is cut: the hyperarc :math:`N(w, h, o, r) \leftarrow S(w, h, o, r)`.
* :math:`S(w, h, o, r)`: the part of a sub-plate which remains to be cut by cuts of orientation :math:`o`. For :math:`o` vertical, it is waste; or its first strip :math:`N(c, h, \bar{o}, r - 1)` followed by the rest :math:`S(\lfloor w - c - t \rfloor, h, o, r)`; or a single last strip :math:`N(c, h, \bar{o}, r - 1)`, the rest being waste. :math:`t` is the cut thickness and :math:`\lfloor x \rfloor` the largest normal position not larger than :math:`x`.

The lengths of the states are *normal positions*, the sums of item dimensions with the cut thickness (Herz, 1972; Christofides and Whitlock, 1977), except the dimensions of the bin: an item of a leaf fills its sub-plate exactly, so the dimension of a strip along its cut is never rounded down. With "any" orientation of the first stage, a goal state gathers the bins of both orientations.

The figure below shows a 2-staged pattern, and the two hyperarcs which cut the bin into its first strip and the rest, and the first strip into its first piece (item A) and the rest:

.. image:: ../../img/rectangleguillotine_tree_search_hypergraph_states.svg
   :align: center

**Unlimited number of stages.** A state :math:`P(w, h)` is a rectangle whose dimensions are *raster points* (Scheithauer and Terno, 1996), as for the :ref:`tree search hypergraph with infinite copies <internals_rectangleguillotine_tree_search_hypergraph_infinite_copies>`. It is waste, an item in its bottom left corner, or it is cut: :math:`P(w, h) \leftarrow P(c, h) + P(\lfloor w - c - t \rfloor, h)` and :math:`P(w, h) \leftarrow P(w, c) + P(w, \lfloor h - c - t \rfloor)`, with :math:`c` not larger than the rest: a cut whose first part is larger than the rest is dominated by the cut at the rest, a larger rectangle having more patterns.

The states are numbered in a topological order: the sources of a hyperarc come before its target.

Labels
------

A *label* of a state is the vector of the numbers of copies of each item type of a pattern of the state. The labels are packed into 64-bit words, with one more bit than needed for the number of copies of each item type: the sum of two labels is an addition of the words, and it doesn't exceed the numbers of copies iff adding the complement of the numbers of copies doesn't set any of the extra bits. The labels of a state are kept without duplicates (with a hash table), sorted by decreasing profit, so that merging two sets of labels stops as soon as the sum of the profits falls below a threshold.

The numbers of copies are limited by the number of items of each type which fit in the bin. With the :code:`feasibility` objective, the profit of an item is its area, and the patterns with all the items are the patterns of maximum profit.

Bounds
------

The numbers of copies are relaxed with non-negative multipliers :math:`\lambda_i`: the *reduced profit* of an item type is :math:`p_i - \lambda_i`, and the profit of a pattern is at most its reduced profit plus :math:`\Lambda = \sum_i \lambda_i b_i`, where :math:`b_i` is the number of copies of the item type. Without the numbers of copies, two dynamic programs on the hypergraph give, for each state :math:`v`:

* :math:`\text{dp}(v)`: the best reduced profit of a pattern of :math:`v`, computed in the topological order from its leaves and hyperarcs;
* :math:`\text{rdp}(v)`: the best reduced profit of a completion of a pattern of :math:`v` into a pattern of the bin, computed in the reverse order: along each hyperarc, the completion of a source is the completion of the target plus the best pattern of the other source.

The multipliers are the dual values of the linear relaxation of the flow formulation of the hypergraph, whose variables are the patterns of the bin:

.. math::

   \max \sum_p \text{profit}(p) \, x_p \quad \text{s.t.} \quad \sum_p n_i(p) \, x_p \le b_i \;\; (\lambda_i), \qquad \sum_p x_p \le 1, \qquad x \ge 0

It is solved by column generation (parameter :code:`linear_programming_solver_name`), the pricing problem being :math:`\text{dp}` with the reduced profits. Each pricing gives the bound :math:`\text{dp}(\text{bin}) + \Lambda` for its multipliers, and the multipliers of the best one are kept. This is the bound reported at the start.

With the :code:`feasibility` objective, if the linear relaxation packs all the items, even fractionally, the multipliers equal to the profits are optimal: all the reduced profits are zero, and so are :math:`\text{dp}` and :math:`\text{rdp}`, and the threshold of the search below prunes no label. The search is exact with any non-negative multipliers, so they are then dropped: the reduced profits are the areas of the items, and the area lost by a label brings it closer to the threshold. For example, on the feasibility problem with a single bin of the instance :code:`Class_06.2bp_40_2` of Berkey and Wang (1987), the search then proves the infeasibility in a few seconds, instead of not finishing in a minute.

Bidirectional search
--------------------

For a threshold :math:`T`, a search builds all the patterns of the bin of reduced profit at least :math:`T`:

* **Forward pass.** In the topological order, the forward labels of a state are its leaves, and the sums of the forward labels of the sources of its hyperarcs. A forward label of :math:`v` of reduced profit :math:`c` is kept iff its *b-value* is good enough: :math:`2c + \text{rdp}(v) - \text{dp}(v) \ge T`.
* **Backward pass.** In the reverse order, a backward label of a state is a pattern of the rest of the bin around it. The backward labels of a source of a hyperarc are the sums of the backward labels of its target and of the forward labels of the other source. A backward label of :math:`v` is kept iff :math:`2c + \text{dp}(v) - \text{rdp}(v) \ge T`. The bin has the empty backward label.
* **Merge.** For each hyperarc, the forward labels of its sources and the backward labels of its target are merged, the two smallest sets first; and for each leaf, the leaf and the backward labels of its state. The best pattern of profit at least the threshold is kept, and rebuilt from the origins of its labels.

.. image:: ../../img/rectangleguillotine_tree_search_hypergraph_merge.svg
   :align: center

For a pattern of reduced profit at least :math:`T` and any state of its tree, the b-values of the part of the pattern below the state and of the rest add up to at least :math:`2T`, so one of them passes its filter: the pattern is built by the merge at the hyperarc of the last state of its tree whose rest passes the filter. With these thresholds, the two passes stop half-way, measured by the gap between the bounds and the threshold rather than by a structural resource such as the area, and they keep far fewer labels than a single forward pass.

Thresholds
----------

The threshold starts at the bound. In the dual pricing calls of the :ref:`column generation <internals_generic_algorithms_column_generation>`, it starts at the knapsack goal of the instance (minus :math:`\Lambda`) instead, when it is lower: only a pattern reaching the goal is useful there, and a single search finds the best one or proves that there is none, whereas starting from the bound, the searches would only reach the goal after many steps when the bound is far above it. Elsewhere, starting from the bound is better: a search at a lower threshold is more expensive, and when a pattern well above the goal exists, the first searches find it faster. Then it decreases by 0.1% of the bound at each search, but never below the profit of the best solution known (minus :math:`\Lambda`), including the solutions found by the other algorithms running in parallel. When a search ends with a pattern of profit at least the threshold plus :math:`\Lambda`, it is optimal. Otherwise, all the patterns of profit at least the threshold plus :math:`\Lambda` have been searched, which is a new bound. The threshold never decreases below the knapsack cutoff of the instance (minus :math:`\Lambda`), if any: the patterns below it are not useful, for example in the dual pricing calls of the :ref:`column generation <internals_generic_algorithms_column_generation>`, where a bound below the cutoff proves that the node is cut. The last threshold is slightly below the cutoff, so that its search proves that no pattern reaches it, or finds the best one which does. When the next threshold would be the cutoff, the search is done at the cutoff directly: when the goal and the cutoff are equal or almost equal, as in the pricing problems of the column generation, a single search finds the best pattern reaching the goal or proves that there is none. With the :code:`feasibility` objective, a single search, with the total profit of the items as threshold, finds a pattern with all the items or proves that there is none.

Widening searches
-----------------

When the patterns reaching the goal are close to perfect fillings of the bin, e.g. when the profits per unit area of the items are almost equal, or with the :code:`feasibility` objective, where the profits are the areas, the search at the goal keeps almost all the labels: the b-values of the labels which lose a little area are all close to the threshold. The *widening searches* (parameter :code:`use_widening`) look for a pattern reaching the knapsack goal of the instance, or with all the items with the :code:`feasibility` objective, by restricting the losses of the labels instead.

A widening search with a maximum loss :math:`B` is a search at the goal which only keeps the forward labels of a state :math:`v` of reduced profit :math:`c \ge \text{dp}(v) - B`, in addition to the filter of their b-value. The backward labels may then lose more: their threshold becomes :math:`\min\left(\frac{T + \text{rdp}(v) - \text{dp}(v)}{2}, T + B - \text{dp}(v)\right)`, i.e. they may lose the slack of their state, :math:`\text{dp}(v) + \text{rdp}(v) - T`, minus :math:`B`, instead of half of it. Otherwise, a pattern whose part below a state loses at most :math:`B` but whose rest loses more than half the slack would be missed on both sides. When :math:`B` is half the slack, the filters are the exact ones.

:math:`B` starts at :math:`10^{-4}` times the bound, and is multiplied by 1.25 after each widening search which doesn't find a pattern reaching the goal, until it doesn't remove any label anymore: the search would then be the search at the goal. A pattern is only accepted if its profit, not its reduced profit, reaches the goal: its reduced profit plus the multipliers of its copies may be less than its reduced profit plus :math:`\Lambda`. The widening searches stop on the first pattern reaching the goal, which is enough for the uses below; they prove nothing: if none is found, the searches of the previous section run.

They run before the other searches, with the same maximum work, or, in the :code:`exact` mode, in parallel with them, on a copy of the data (parameter :code:`parallel_widening`): there, the other searches are needed for the proofs, and the first one to end stops the other. They are used in the intensified and dual pricing calls of the :ref:`column generation <internals_generic_algorithms_column_generation>`, and in the single bin feasibility subproblems of the bin packing objectives. For example, on the instance :code:`Class_06.2bp_40_6` of Berkey and Wang (1987) with the :code:`UO` problem type, whose bound is one bin, the widening searches of the single bin feasibility subproblem find a pattern with all the items after 17 widening searches, and the instance is solved in about 27 seconds, whereas it isn't within 30 minutes without them.

They can be enabled with :code:`--tree-search-hypergraph-use-widening 1` (CLI).

Resources
---------

The resources are only taken into account in the profits of the complete patterns: the patterns which exceed the capacity of a resource which is not penalized are skipped, and the penalties of the penalized resources whose capacity is exceeded are subtracted from the profit, as in the solutions. The bounds ignore the resources, so they remain valid (with a negative penalty, the profit may increase: the sum of the negative penalties is added to the bounds). With many penalized resources, for example the subset-row cuts of the pricing problems of the column generation, the bounds are weak, so the optimal pattern is often found quickly, but proving its optimality takes long.

The subset-row cuts are an exception: their penalties are also subtracted from the profits of the labels (parameter :code:`use_label_penalties`). A subset-row cut on a set :math:`S` of item types, with a dual value :math:`-\sigma`, arrives in the pricing problem as penalized resources of capacities 1, 3, 5, ..., each of penalty :math:`\sigma`, which each copy of an item type of :math:`S` consumes once: a pattern with :math:`n` copies of the item types of :math:`S` pays :math:`\sigma \lfloor n / 2 \rfloor`. These groups of resources are recognized in the instance. This penalty is superadditive, :math:`\lfloor a / 2 \rfloor + \lfloor b / 2 \rfloor \le \lfloor (a + b) / 2 \rfloor`, so the penalized profit of a pattern is at most the sum of the penalized profits of its parts: the argument of the bidirectional search above still holds with the penalized profits, and a label kept with them is also kept without them. :math:`\text{dp}` and :math:`\text{rdp}` ignore the penalties, so they remain upper bounds. The labels get one more bit per subset-row cut, the parity of their number of copies of the item types of :math:`S`, after the numbers of copies: the parity of the sum of two labels is the exclusive or of their parities, and its penalty is the sum of their penalties, plus :math:`\sigma` for each cut odd in both of them. In the merges, this penalty is subtracted before testing the threshold again. Since the parities depend on the numbers of copies only, the labels without duplicates are the same. On the pricing problems of the column generation of the instances :code:`Class_10.2bp_80_2` and :code:`Class_10.2bp_100_4` of Martello and Vigo (1998), the search keeps 3 to 6 times fewer backward labels, and is about 2.7 times faster (geometric mean), with the same results.

Work
----

The work of the algorithm is measured by its number of elementary operations: the pairs of labels considered by the merges, and the leaves and hyperarcs considered by the dynamic programming algorithms computing the bounds, including the ones of the column generation computing the multipliers of the Lagrangian relaxation, which dominate the work on the instances with many items in the bin, and the work of the widening searches when they run before the other searches. In the non-anytime modes, it stops when this number reaches :code:`not_anytime_tree_search_hypergraph_number_of_operations_per_item` (:math:`10^4` by default) times the number of items, as the queue sizes of the other tree search algorithms, which set a work proportional to the number of items. It then returns the best solution found and the bound of its last complete search. In the pricing subproblems of the column generation, it uses :code:`column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item` instead (:math:`2 \cdot 10^4` by default), so that it takes about as long as the tree search with maximal spaces run in parallel. The work needed varies by several orders of magnitude between instances of the same size: it mostly depends on the gap between the bound and the profit of the optimal solution.

Automatic selection
-------------------

It is run for the :code:`knapsack` objective with a single bin when it supports the instance and the hypergraph has at most :code:`tree_search_hypergraph_maximum_number_of_states` states (:math:`2^{22}` by default), together with the other algorithms of the automatic selection (when the :ref:`tree search hypergraph with infinite copies <internals_rectangleguillotine_tree_search_hypergraph_infinite_copies>` is selected, only if it doesn't prove the optimality of its solution), and the same way for the :code:`feasibility` objective (e.g. the subproblems of a Benders decomposition), where a single search finds a pattern with all the items or proves that there is none. For the :code:`knapsack` objective, when few patterns have a profit close to the bound, it finds and proves the optimal solutions quickly, which the heuristic algorithms may miss; otherwise, it improves the bound while the other algorithms find good solutions. This includes the pricing problems of the :ref:`column generation <internals_generic_algorithms_column_generation>`, where it is also used alone when a bound on the best pattern is needed: without maximum work in the :code:`exact` mode, to prove whether a column with an improving reduced cost exists, and with the same maximum work as the other pricing calls in the other modes, where the time is better spent finding solutions. See :ref:`algorithm selection <internals_algorithm_selection>`.

It can be forced with :code:`--use-tree-search-hypergraph 1` (CLI) or :code:`use_tree_search_hypergraph` (Python).

Source files
------------

* :code:`src/rectangleguillotine/tree_search_hypergraph.hpp`, :code:`src/rectangleguillotine/tree_search_hypergraph.cpp`
* :code:`src/rectangleguillotine/normal_positions.hpp`, :code:`src/rectangleguillotine/normal_positions.cpp`: the normal positions and the raster points

References:

* "Bidirectional labeling with b-values in directed graphs and decision hypergraphs" (Léonard and Clautiaux, 2026)

  * https://github.com/Arturgo/Papier_BIDIR

* "An efficient solver for integral flows in decision hypergraphs with applications to orthogonal knapsack problems" (Léonard and Clautiaux, 2026)

  * https://doi.org/10.1287/ijoc.2025.1692
