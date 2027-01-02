.. _internals_rectangleguillotine_milp_three_spaces:

MILP three spaces
=================

Objectives
----------

This algorithm solves the :code:`knapsack` objective, with a single bin, restricted to the patterns with three spaces. It is not used by the automatic selection: it is enabled with :code:`use_milp_three_spaces` (:code:`--use-milp-three-spaces 1`).

It requires at least three stages, with the :code:`non-exact` or :code:`exact` cut type. With three stages and the :code:`exact` cut type, it is restricted to the patterns without trims (see below). It supports the cut thickness, the rotations of the items, and the penalized resources which count the item types packed in the bin or their packed copies (e.g. the subset-row cuts of the column generation), with non-negative penalties. It doesn't support the defects, the trims, the stacks, the minimum number of copies of the item types, the minimum waste length, the minimum and maximum distances between cuts, the maximum numbers of cuts, and the other resources.

Patterns
--------

With a horizontal first cut, the first cut divides the bin into a top space, of the width of the bin, and a bottom subplate. A vertical cut divides the subplate into a left space and a right space. In each space, the items are stacked on top of each other, each item being trimmed to the width of the space if it is narrower. With a vertical first cut, the patterns are the same, transposed.

If the orientation of the first stage of the instance is :code:`horizontal` or :code:`vertical`, the model of this orientation is solved. Otherwise, the two models are solved in parallel (sequentially in :code:`not-anytime-sequential` mode), as in the :ref:`column generation strips <internals_rectangleguillotine_column_generation_strips>` algorithm.

The pattern uses four stages: the subplate and the top space, the spaces of the subplate, the items of the stacks, and the trims. The trims are the extra cut of the :code:`non-exact` cut type: with this cut type, the pattern uses three stages.

With three stages and the :code:`exact` cut type, the items are not trimmed:

* the items of a space of the subplate have the same width, and the cut of the second stage after them leaves the rest of the space as waste;
* in the top space, the items are placed side by side instead of stacked, separated by the cuts of the second stage, and each item is trimmed to its height by a cut of the third stage.

Model
-----

The model is written with a horizontal first cut; with a vertical first cut, it is applied to the transposed bin and items. Let :math:`W \times H` be the bin, :math:`t` the cut thickness, and, for each item type :math:`j` in each of its orientations which fits in the bin, :math:`w_j \times h_j` its dimensions, :math:`p_j` its profit and :math:`c_j` its number of copies. The spaces are :math:`k = 0` (top), :math:`k = 1` (left) and :math:`k = 2` (right).

Variables:

* :math:`y \in \{0, \dots, H\}`: the height of the subplate;
* :math:`a \in \{0, \dots, \lfloor (W - t) / 2 \rfloor\}`: the width of the left space (by symmetry, it is not wider than the right space, of width :math:`W - a - t`);
* :math:`x_{jk} \in \{0, \dots, c_j\}`: the number of copies of item type :math:`j` in space :math:`k`;
* :math:`u_{jk} \in \{0, 1\}`: 1 iff item type :math:`j` is in space :math:`k`.

The model maximizes :math:`\sum_{j, k} p_j x_{jk}` subject to:

* :math:`x_{jk} \le c_j u_{jk}`, and the copies of the item types (summed over their orientations and the spaces);
* the widths of the spaces of the subplate: :math:`w_j u_{j1} \le a` and :math:`w_j u_{j2} + a + t\,l \le W`, where, if :math:`t > 0`, :math:`l \in \{0, 1\}` is 1 iff the left space is used (:math:`u_{j1} \le l`): the second cut only exists if both spaces of the subplate are used, and by symmetry, if only one of them is, it is the right one; if :math:`t = 0`, the variable :math:`l` doesn't exist;
* the heights of the items of the subplate: :math:`h_j u_{jk} \le y` for :math:`k \in \{1, 2\}`;
* the heights of the stacks, each item but the last one being followed by a cut: :math:`\sum_j (h_j + t) x_{j0} + y \le H` and :math:`\sum_j (h_j + t) x_{jk} \le y + t` for :math:`k \in \{1, 2\}`.

Without trims:

* a variable :math:`s_k` gives the width of the items of each space :math:`k` of the subplate (for the left space, :math:`s_1 = a`): :math:`w_j u_{jk} \le s_k` and :math:`s_k + W u_{jk} \le w_j + W`, and the width constraint of the right space becomes :math:`a + t\,l + s_2 \le W`. By symmetry, the left space is still not wider than the right one;
* the items of the top space are side by side: :math:`\sum_j (w_j + t) x_{j0} \le W + t`, and :math:`h_j u_{j0} + y + t\,f \le H`, where, if :math:`t > 0`, :math:`f \in \{0, 1\}` is 1 iff the subplate is used (:math:`u_{jk} \le f` for :math:`k \in \{1, 2\}`): if only the top space is used, there is no first cut, and the items, side by side, can't be the items of a space of the subplate as in the stacks.

The thickness of the first cut is always counted in the height of the top space, but the first cut needs no variable such as :math:`l`: if only the top space is used, the same pattern is a subplate of height :math:`H` with only its right space used, and if only the subplate is used, its height is :math:`H`. The model is therefore exact for the patterns with three spaces. The cut after the last item of a stack and the cuts trimming the items may fall in the waste: they don't need a free length of :math:`t`.

With a horizontal and a vertical first cut, every guillotine pattern with at most four items is a pattern with three spaces, up to the order of the strips: if the orientation of the first stage is :code:`any` and an optimal solution has at most four items, the algorithm finds an optimal solution.

A penalized resource of capacity :math:`C` and penalty :math:`P` is encoded as in the assignment MILP of the :code:`onedimensional` problem type: a binary variable :math:`z_j` which is 1 iff item type :math:`j` is packed (:math:`u_{jk} \le z_j`), a binary variable :math:`e` with a profit of :math:`-P`, and, for each subset :math:`S` of :math:`C + 1` item types of the resource, :math:`\sum_{j \in S} z_j - e \le C`. If the resource counts the packed copies of some item types, a single constraint is used instead: the sum of the :math:`z_j` of the item types counted once and of the numbers of packed copies of the item types counted by copies, minus :math:`(M - C) e`, is at most :math:`C`, where :math:`M` is the maximum consumption of the resource.

The model is solved with HiGHS, with a single thread and a relative gap of :math:`10^{-7}`. Each improving solution of the model is converted into a guillotine solution and reported. The bound of the model is only valid for the patterns with three spaces: it is not reported.

The primal heuristics of HiGHS can be disabled (:code:`milp_three_spaces_disable_heuristics`, CLI :code:`--milp-three-spaces-disable-heuristics 1`). In the pricing subproblems of the column generation, the knapsack cutoff is close to the optimum, so the solutions found by the heuristics are rarely above it, while the heuristics take a significant part of the time.
