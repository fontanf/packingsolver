.. _internals_rectangle_benders_decomposition:

Benders decomposition
=====================

Objectives
----------

This algorithm solves the :code:`knapsack` objective, with one or several bins, and the :code:`bin-packing` and :code:`variable-sized-bin-packing` objectives. It supports the resources of the bins.

It is an exact method: when it converges, the solution found is optimal.

Principle
---------

It is a combinatorial Benders decomposition, in the spirit of Côté, Haouari and Iori (2021). The problem is split in two:

* the *master problem* decides which items go in which bin, ignoring the geometry: it is a one-dimensional problem, where each item is reduced to its area and each bin to its area;
* the *subproblems* check, for each bin of the solution of the master problem, whether its items actually fit together in the bin.

When the items of a bin don't fit, *cuts* are added to the master problem, forbidding this selection of items, and many others, in a bin of this type, and the master problem is solved again. Since the master problem is a relaxation of the problem, the value of its optimal solution is a bound. The algorithm stops when the items of every bin fit, or when the solution of the master problem can't be better than the best solution found: the best solution found is then optimal.

In the example below, the bin has an area of 15, and the items 1, 2 and 3 have an area of 6, 6 and 3. At iteration 1, with no cuts yet, the master problem selects the three items, the only selection filling the area of the bin. This selection turns out to be infeasible: once items 1 and 2 are packed, there is no room left for item 3. A cut excluding this selection is added, and at iteration 2 the master problem selects items 1 and 2 only (area 12), which fit:

.. image:: ../../img/rectangle_benders_decomposition_example.svg
   :align: center

Master problem
--------------

The master problem is a :ref:`onedimensional <internals_onedimensional>` instance, with the objective of the instance:

* each bin type has its area as length, and keeps its copies, its cost and its resources;
* each item type has its area as length, and keeps its copies and, for the :code:`knapsack` objective, its profit.

It is solved by the onedimensional solver, in non-anytime mode, with its :ref:`MILP assignment <internals_onedimensional_milp_assignment>` algorithm (or its :ref:`tree search <internals_onedimensional_tree_search>`, with the parameter :code:`master_problem_use_tree_search` of the algorithm), which supports all the features used below.

The cuts are only ever added, so the bound of a master problem is a bound for the next ones, even if the master problem isn't solved to optimality. The best of these bounds is the goal of the next master problem (a bin packing, knapsack or variable-sized bin packing goal of the onedimensional instance, see :ref:`MILP assignment <internals_onedimensional_milp_assignment>`): its search stops at the first solution reaching it, which is then optimal. For the :code:`bin-packing` objective, the sequence of feasibility problems of the MILP assignment also starts at it, instead of proving again that fewer bins are infeasible.

The geometric information the master problem can't see by itself, and the cuts, are expressed with the features of the onedimensional problem, so that the master problem never proposes a bin violating them. Most of them are *resources* of the bin types: a resource of a bin type has a capacity, and each copy of an item type in a bin consumes a quantity of it, given by a *consumption schedule*: the :math:`c`-th copy consumes the :math:`c`-th entry of the schedule, or its last entry beyond it. For example, with the schedule :math:`(1, \ldots, 1, 0)` with :math:`n` ones, the copies of an item type in a bin consume :math:`\min(c, n)` in total, where :math:`c` is their number: the resource counts the copies up to :math:`n`.

The following information is computed before the first iteration:

* **Eligibility.** An item type which doesn't fit a bin type by its dimensions (e.g. a 1 × 100 item in a 10 × 10 bin, although its area is small enough) is not eligible for it, with the eligibilities of the onedimensional problem.
* **Incompatible pairs.** Two rectangles in a rectangle can always be separated by a vertical or a horizontal line. So two items fit together in a bin if and only if they fit side by side or one above the other, in some orientations. For each pair of item types :math:`i` and :math:`i'` which don't, a resource of capacity 1 forbids them in the same bin: the copies of both item types consume :math:`(1, 0)`. When an item type doesn't fit with itself, its copies consume :math:`(1, 1, 0)`, so that two copies exceed the capacity.
* **Middle line cuts.** The oriented items higher than half the height of the bin all cross its horizontal middle line: they are side by side, so their total width is at most the width of the bin. An oriented item :math:`j` which can't be placed above or below any item of a subset :math:`K_j` of them (the sum of their heights is greater than the height of the bin) doesn't share any column with them either: :math:`\sum_{i \in K_j} w_i z_i + w_j \min(z_j, 1) \le W`, where :math:`z_i` is the number of copies of item type :math:`i` in the bin. Only one copy of :math:`j` is counted, since several copies may be stacked. The same holds with the items wider than half the width of the bin and its vertical middle line. These inequalities are resources: the copies of the item types of :math:`K_j` consume their width, and the copies of :math:`j` consume :math:`(w_j, 0)`.
* **Precedences**, for the :code:`knapsack` objective only. An item type :math:`j` *dominates* an item type :math:`i` if its profit is at least the one of :math:`i`, if it fits in the footprint of :math:`i` in all the orientations of :math:`i`, if it is eligible for all the bin types :math:`i` is eligible for, and if both item types have the same constant consumption in each resource of the bin types (or none). Then a copy of :math:`i` can always be replaced by a copy of :math:`j` if a copy of :math:`j` is left, without decreasing the profit, the penalties of the penalized resources included, and without changing the consumption of the other resources. So no copy of :math:`i` is packed unless all the copies of :math:`j` are: :math:`j` is a predecessor of :math:`i`, with the item type precedences of the onedimensional problem.

The cuts added during the iterations (see below) are resources of the bin type of the bin they were found for:

* a **dual feasible function cut**, with a coefficient :math:`f_i` for each item type and a right-hand side :math:`F`, is the resource of capacity :math:`F` where each copy of item type :math:`i` consumes :math:`f_i`;
* a **triplet cut**, forbidding three items together, is the resource of capacity 2 where the copies of each item type of the triplet consume :math:`(1, \ldots, 1, 0)`, with as many ones as copies of this item type in the triplet;
* a **chain cut** (see below), with a set :math:`S` of :math:`c_j` copies of each item type :math:`j`, and a set :math:`K` of item types, is the resource of capacity :math:`W + \mathrm{overlap}(S)` where the copies of the item types of :math:`K` consume their width, and the copies of item type :math:`j` of :math:`S` consume :math:`(w_j, \ldots, w_j, 0)` with :math:`c_j` times :math:`w_j`;
* a **no-good cut**, forbidding :math:`n_i` copies of each item type :math:`i` of a set :math:`S`, with lifted item types :math:`L` of coefficients :math:`\alpha_j`, is the resource of capacity :math:`\sum_{i \in S} n_i - 1` where the copies of item type :math:`i \in S` consume :math:`(1, \ldots, 1, 0)` with :math:`n_i` ones, and the copies of item type :math:`j \in L` consume :math:`(\alpha_j, 0)`: the first one consumes :math:`\alpha_j`, the other ones nothing.

Iterations
----------

At each iteration, the master problem is solved, then the bins of its solution are checked, from the cheapest checks to the most expensive ones. As soon as a check adds cuts, the master problem is solved again.

.. image:: ../../img/rectangle_benders_decomposition_iteration.svg
   :scale: 100%
   :align: center

1. **Master problem.** If all the cuts are proven (see below), the value of its solution is reported as a bound of the instance. If a solution has already been found, and the solution of the master problem can't be better (smaller profit for the :code:`knapsack` objective, as many bins or more for the :code:`bin-packing` objective, cost as large or larger for the :code:`variable-sized-bin-packing` objective), the algorithm stops.
2. **Dual feasible functions.** For each bin, the most violated inequality derived from the :ref:`dual feasible functions <internals_rectangle_dual_feasible_functions>` is searched. Such an inequality is valid for any selection of items in a bin of this type, so it is added as a permanent cut. If one is found for some bin, the master problem is solved again.
3. **Incompatible triplets.** For each bin, the triplets of items of the bin which can never fit together are searched. Three rectangles are considered to fit together in a bin if and only if they fit in one of the 8 *guillotine arrangements* below, in some orientations: all three in a row, all three in a column, or two of them side by side (or one above the other) and the third one above them (or to their right). This was checked exhaustively against a search over the positions of the items, on tens of thousands of random cases; it doesn't hold for four items. If none of the 8 arrangements fits, the triplet is added as a permanent cut, forbidding these three items in a bin of this type. If one is found for some bin, the master problem is solved again.

   .. image:: ../../img/rectangle_benders_decomposition_triplet_shapes.svg
      :scale: 100%
      :align: center

4. **Chain cuts.** For each bin, the chain cuts violated by its items are searched (see below). They are valid for any selection of items in a bin of this type, so they are added as permanent cuts. If one is found for some bin, the master problem is solved again.
5. **Feasibility subproblems.** For each bin, a :code:`feasibility` instance with the items of the bin is solved with the rectangle algorithms, in non-anytime mode, with a queue of size 512 for the tree search. A bin with exactly 3 items is packed directly in the guillotine arrangement which fits, without solving a subproblem. The bins whose items fit are assembled into a solution, which is reported if it is better than the best one (for the :code:`knapsack` objective, a subset of the bins is a feasible solution).
6. **Convergence.** If every bin fits, the solution of the master problem is feasible, and the algorithm stops. Otherwise, no-good cuts are added for the bins which don't fit, and the master problem is solved again.

Chain cuts
----------

The chain cuts generalize the middle line cuts to a set :math:`S` of items not crossing the middle line, instead of a single item :math:`j`. Consider the horizontal middle line, and the projection of the items on the horizontal axis: each item covers an interval of the axis, of the length of its width.

* The items of :math:`S` can be stacked, so their intervals may overlap: a point of the axis can be covered by several items of :math:`S`, as long as the sum of their heights is at most the height of the bin. They still cover at least :math:`\mathrm{covered}(S)`, the minimum length covered by items of these widths on a line, such that at each point, the sum of the heights of the items covering it is at most the height of the bin (the one-dimensional *contiguous* relaxation of the packing, along the axis).
* The items crossing the middle line which can't be placed above or below any item of :math:`S` (the set :math:`K`) don't share any point of the axis with the items of :math:`S`, nor with each other.

Therefore, :math:`\sum_{i \in K} w_i z_i + \mathrm{covered}(S) \le W`, which is written :math:`\sum_{i \in K} w_i z_i + \sum_{j \in S} w_j \min(z_j, c_j) \le W + \mathrm{overlap}(S)`, with :math:`\mathrm{overlap}(S) = \sum_{j \in S} c_j w_j - \mathrm{covered}(S)`. If only some of the items of :math:`S` are in the bin, the inequality still holds, since removing an item from :math:`S` decreases its covered length by at most its width. With a single item in :math:`S`, the overlap is 0, and it is a middle line cut. The same holds with the vertical middle line. As for the middle line cuts, only the oriented items are counted.

The covered length is computed by enumerating arrangements of the items on the line: at an arrangement of minimum covered length, the equalities between the endpoints of the intervals connect all the items, through a spanning tree. So the items are placed one by one, in any order, each one with an endpoint on an endpoint of an item already placed, and the arrangements where the sum of the heights exceeds the height of the bin at some point are discarded.

For each bin and each middle line, the sets :math:`S` of at most 5 items of the bin not crossing the middle line are enumerated by increasing size, and the cuts violated by the items of the bin are added, for the minimal ones only (the sets containing a set already violated are skipped).

For example, with tall items whose profits are proportional to their widths, and three short items of height 47 in a bin of height 100, of widths 47, 45 and 72, a point of the axis is covered by at most two of the short items, so they cover at least :math:`47 + 45 + 72 - 72 = 92`, and the tall items at most 8. Without this cut, the master problem proposes the three short items with each subset of the tall items of total width 18 in turn, each one forbidden by its own no-good cut.

No-good cuts
------------

**Infeasible subsets.** Instead of forbidding the whole selection of items of a bin which doesn't fit, the algorithm looks for infeasible subsets of it: forbidding a subset forbids every selection containing it, so these cuts are stronger. The items of the selection are sorted by increasing area, so that the small items, which are usually not the cause of the infeasibility, are removed first. Then a depth-first search removes them one at a time:

* from a selection which doesn't fit, each item placed after the last item removed is removed in turn, and the feasibility of the remaining selection is checked again;
* the search continues from each remaining selection which doesn't fit;
* a selection from which no such removal gives a selection which doesn't fit becomes a no-good cut.

The selections of at most 3 items are known to fit: the incompatible pairs and triplets would have forbidden them. The search stops after 8 cuts.

In the example below, the selection *abcde* doesn't fit. Removing *a* gives *bcde*, which doesn't fit either; removing any further item of *bcde* gives a selection of 3 items, which fits, so *bcde* becomes a cut. In the same way, *abde* becomes a cut. The selections *acde*, *abce* and *abcd* fit.

.. image:: ../../img/rectangle_benders_decomposition_minimal_subsets.svg
   :scale: 100%
   :align: center

**Lifting.** Each cut is then *lifted*, following the sequential lifting procedure of Balas (1975) and Wolsey (1975), as adapted by Côté, Haouari and Iori (2021). Let :math:`|C|` be the number of items of the cut: at most :math:`|C| - 1` of them can be in a bin. The item types not in the cut which fit the bin type are visited one by one, by increasing index. For an item type :math:`j`, a knapsack problem is built in the bin, with:

* the items of the cut, with a profit of 1 each;
* the item types already lifted, one copy each, with their coefficient as profit;
* one copy of :math:`j`, which must be packed, with a profit of 0.

Its value :math:`z` is the largest number of items of the cut (counting a lifted item type for its coefficient) which can be packed together with :math:`j`. It is bounded with the :ref:`bar relaxation <internals_rectangle_bar_relaxation>`, which gives an upper bound :math:`\bar{z} \ge z`. If :math:`\alpha_j = \lfloor |C| - 1 - \bar{z} \rfloor > 0`, the presence of :math:`j` in a bin excludes at least :math:`\alpha_j` items of the cut, and :math:`j` is added to the cut with the coefficient :math:`\alpha_j`: in the master problem, its first copy in a bin consumes :math:`\alpha_j`, and its other copies nothing.

**Proofs.** A feasibility subproblem may be inconclusive: it neither finds a packing nor proves that there is none. Its selection is still treated as infeasible, so that the algorithm keeps converging, but its cuts are marked as unproven. While a cut is unproven, the value of the master problem is not reported as a bound of the instance, and the solution found is not proven optimal. The dual feasible function cuts, the triplet cuts and the chain cuts are always proven.

Search parameters
-----------------

In anytime mode, the algorithm runs until it converges or reaches the time limit. In the non-anytime modes, it also stops after 100 iterations solving feasibility subproblems. In the :code:`exact` mode, it runs as in anytime mode, and its master problem and its feasibility subproblems are also solved in :code:`exact` mode, so that their results are proven.

Automatic selection
-------------------

In the :code:`exact` mode, it is run for the :code:`knapsack` objective with a single bin, alongside the other algorithms. The :ref:`column generation <internals_generic_algorithms_column_generation>` algorithm uses it to solve its pricing problems when it needs to prove a bound.

It can be selected with :code:`--use-benders-decomposition 1` (CLI) or :code:`use_benders_decomposition` (Python).

Source files
------------

* :code:`src/rectangle/benders_decomposition.hpp`, :code:`src/rectangle/benders_decomposition.cpp`: the decomposition
* :code:`src/rectangle/item_subset_incompatibility.hpp`, :code:`src/rectangle/item_subset_incompatibility.cpp`: the incompatible triplets
* :code:`scripts/doc_figures/rectangle_benders_decomposition.py`: the figures of this page

References:

* "On the Two-Dimensional Knapsack Problem" (Caprara and Monaci, 2004)

  * https://doi.org/10.1016/S0167-6377(03)00057-9

* "A Cutting-Plane Approach for the Two-Dimensional Orthogonal Non-Guillotine Cutting Problem" (Baldacci and Boschetti, 2007)

  * https://doi.org/10.1016/j.ejor.2005.11.060

* "Combinatorial Benders Decomposition for the Two-Dimensional Bin Packing Problem" (Côté, Haouari and Iori, 2021)

  * https://doi.org/10.1287/ijoc.2020.1014

* "Optimisation de plans de palettisation hétérogène" (Le Jean, 2021, PhD thesis, Université Grenoble Alpes)

  * https://theses.fr/2021GRALM032
