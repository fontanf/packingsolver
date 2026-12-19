.. _internals_rectangleguillotine_milp_two_staged:

MILP two-staged
===============

Objectives
----------

This algorithm solves the :code:`knapsack` objective, with a single bin, restricted to the two-staged patterns. It is not used by the automatic selection: it is enabled with :code:`use_milp_two_staged` (:code:`--use-milp-two-staged 1`).

It requires at least two stages, with the :code:`non-exact` or :code:`exact` cut type. It supports the cut thickness, the rotations of the items, and the penalized resources which count the item types packed in the bin or their packed copies (e.g. the subset-row cuts of the column generation), with non-negative penalties. It doesn't support the defects, the trims, the stacks, the minimum number of copies of the item types, the minimum waste length, the minimum and maximum distances between cuts, the maximum numbers of cuts, and the other resources.

With two stages, every pattern is a two-staged pattern: the model is exact, and the algorithm reports its bound. With more stages, the two-staged patterns are a restriction, and the bound is not reported.

Patterns
--------

With horizontal first cuts, the first cuts divide the bin into strips, and the second cuts divide each strip into items, placed side by side. An item lower than its strip is trimmed: with two stages, by the extra cut of the :code:`non-exact` cut type, and with more stages, by a cut of the third stage. With two stages and the :code:`exact` cut type, the items of a strip have its height. With vertical first cuts, the patterns are the same, transposed.

If the orientation of the first stage of the instance is :code:`horizontal` or :code:`vertical`, the model of this orientation is solved. Otherwise, the two models are solved in parallel (sequentially in :code:`not-anytime-sequential` mode), and the bound is the largest bound of the two models.

Model
-----

The model is the one of Lodi and Monaci (2003), "Integer linear programming models for 2-staged two-dimensional Knapsack problems", written with horizontal first cuts; with vertical first cuts, it is applied to the transposed bin and items. Let :math:`W \times H` be the bin and :math:`t` the cut thickness.

The items are the copies of the item types in each of their orientations which fit in the bin, with no more copies of an item type than fit in the area of the bin. They are sorted by non-increasing height: let :math:`w_i \times h_i` be the dimensions of item :math:`i` and :math:`p_i` its profit. Each strip is initialized by its first item, which is its highest one, and has its height.

Variables: :math:`x_{ik} \in \{0, 1\}`, for :math:`i \le k`, which is 1 iff item :math:`k` is in the strip initialized by item :math:`i`; :math:`x_{ii}` is 1 iff item :math:`i` initializes a strip. The variable doesn't exist if items :math:`i` and :math:`k` are two orientations of the same copy, if they don't fit side by side, or, with two stages and the :code:`exact` cut type, if :math:`h_k \ne h_i`.

The model maximizes :math:`\sum_{i \le k} p_k x_{ik}` subject to:

* each copy is packed at most once: :math:`\sum_{k} \sum_{i \le k} x_{ik} \le 1`, the first sum over the orientations of the copy;
* by symmetry, a copy of an item type is only packed if the previous copy is packed;
* the width of each strip, each item but the last one being followed by a cut: :math:`\sum_{k > i} (w_k + t) x_{ik} \le (W - w_i) x_{ii}`;
* the height of the strips: :math:`\sum_i (h_i + t) x_{ii} \le H + t`.

A penalized resource of capacity :math:`C` and penalty :math:`P` is encoded as in the assignment MILP of the :code:`onedimensional` problem type: a binary variable :math:`z_j` which is 1 iff item type :math:`j` is packed (the number of its packed copies is at most its number of copies times :math:`z_j`), a binary variable :math:`e` with a profit of :math:`-P`, and, for each subset :math:`S` of :math:`C + 1` item types of the resource, :math:`\sum_{j \in S} z_j - e \le C`. If the resource counts the packed copies of some item types, a single constraint is used instead: the sum of the :math:`z_j` of the item types counted once and of the numbers of packed copies of the item types counted by copies, minus :math:`(M - C) e`, is at most :math:`C`, where :math:`M` is the maximum consumption of the resource.

The model is solved with HiGHS, with a single thread and a relative gap of :math:`10^{-7}`. Each improving solution of the model is converted into a guillotine solution and reported.

As for the :ref:`MILP three spaces <internals_rectangleguillotine_milp_three_spaces>` algorithm, the primal heuristics of HiGHS can be disabled (:code:`milp_two_staged_disable_heuristics`, CLI :code:`--milp-two-staged-disable-heuristics 1`).
