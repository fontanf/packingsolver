.. _internals_rectangleguillotine_tree_search_hypergraph_infinite_copies:

Tree search hypergraph with infinite copies
===========================================

Objectives
----------

This algorithm solves the :code:`feasibility` and :code:`knapsack` objectives, with a single bin, and computes a bound for the :code:`knapsack` objective.

It generates guillotine patterns with an unlimited number of stages, or with a limited number of stages and the :code:`non-exact`, :code:`exact` or :code:`homogenous` cut type. It only considers the first bin type, and doesn't support the defects, the stacks, the minimum waste length, the minimum and maximum distances between cuts and the maximum numbers of cuts.

Principle
---------

Two blocks (guillotine patterns with their dimensions) are combined side by side or one above the other, as in the hypergraph of the :ref:`tree search hypergraph <internals_rectangleguillotine_tree_search_hypergraph>` with an unlimited number of stages, but the numbers of copies of the item types are not taken into account. Without them, a block is only described by its dimensions, and the best pattern for each dimensions can be computed by dynamic programming: the best profit in a :math:`w \times h` rectangle is the best of the items fitting exactly in it, and of the best patterns of the two parts of each vertical and horizontal guillotine cut of the rectangle.

.. image:: ../../img/rectangleguillotine_tree_search_hypergraph_infinite_copies_combinations.svg
   :align: center

**Raster points.** Any guillotine pattern can be transformed into a pattern with the same items whose cuts are at *normal positions*, the sums of item dimensions (with the cut thickness), by pushing its items towards the origin (Herz, 1972; Christofides and Whitlock, 1977). The dynamic program only needs the rectangles whose dimensions are *raster points*: what remains of the bin after cutting a normal position (Scheithauer and Terno, 1996). This makes the array of the dynamic program much smaller than one entry per integer width and height. With :math:`t` the cut thickness and :math:`\lfloor x \rfloor` the largest raster point not larger than :math:`x`, the recurrence on the raster points :math:`w` and :math:`h` is:

.. math::

   \text{dp}(w, h) = \max \begin{cases} \text{profit of an item type of size } w \times h \\ \text{dp}(w', h), \; \text{dp}(w, h') & w', h' \text{ the previous raster points} \\ \text{dp}(x, h) + \text{dp}(\lfloor w - x - t \rfloor, h) & x \text{ raster point}, \; 2x + t \le w \\ \text{dp}(w, y) + \text{dp}(w, \lfloor h - y - t \rfloor) & y \text{ raster point}, \; 2y + t \le h \end{cases}

**Limited number of stages.** With a limited number of stages :math:`S`, a sub-plate of stage :math:`s` (the bin for :math:`s = 1`) is cut by the parallel cuts of stage :math:`s` into pieces spanning its whole width or height, alternately along :math:`x` and along :math:`y`. With :math:`L` its length along the cuts and :math:`C` its width across them, its best profit :math:`K_s(L, C)` is an unbounded knapsack of its pieces along its length, as in the dynamic programs of Gilmore and Gomory (1965) for staged patterns:

.. math::

   K_s(L, C) = \max \begin{cases} K_s(L', C) & L' \text{ the previous position} \\ P_s(L, C) & \text{a single piece} \\ K_s(x, C) + K_s(\lfloor L - x - t \rfloor, C) & x \text{ position}, \; 2x + t \le L \end{cases}

Before the last stage, a piece is a sub-plate of the next stage: :math:`P_s(L, C) = K_{s+1}(C, L)`. At the last stage, it is an item of length :math:`L` and of width :math:`C` with the :code:`exact` cut type, or at most :math:`C` with the :code:`non-exact` cut type (an extra cut then separates the item from the waste). With the :code:`homogenous` cut type, the pieces of a sub-plate of the last stage are the copies of a single item type of width :math:`C`, so :math:`K_S(L, C)` is the best profit of :math:`\lfloor (L + t) / (l + t) \rfloor` copies of an item type of length :math:`l` and of width :math:`C`.

The positions are the normal positions instead of the raster points: a sub-plate can't always be extended until the content of its neighbor, since at the last stage the items fill their sub-plate exactly across the cuts. With the first-stage cuts in any direction, the dynamic program is solved for both directions.

**Bound and solution.** Ignoring the numbers of copies is a relaxation, so the profit of the dynamic program is an upper bound for the :code:`knapsack` objective. Its solution is rebuilt from the dynamic program, and its number of stages is reduced. If it satisfies the numbers of copies, it is optimal. Otherwise, it is repaired: while it is rebuilt, the items exceeding the copies of their item type are replaced by waste. The repaired solution is reported, and another feasible solution is computed with the same dynamic program restricted to the *infinite* item types, whose copies can't run out in a bin: the item types with at least as many copies as the area of the bin divided by their area. The solutions of the restricted dynamic programs below are repaired the same way.

**Array size.** When the array of the dynamic program with all the item types is too large, the dynamic program is first solved with only the item types of largest profit per unit area whose array fits, with increasing maximum sizes (:math:`2^{14}`, :math:`2^{16}`, :math:`2^{18}`, ...): with fewer item types, there are much fewer raster points, and the solution is often almost as good. With a limited number of stages, the size counts all the tables of the dynamic program, one per stage and per allowed orientation of the first-stage cuts, so that a maximum size bounds the work as with unlimited stages. In the non-anytime modes, a maximum size is given (parameter :code:`not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size`, 1500000 by default): only two dynamic programs are then solved, with a quarter of the maximum size and with the maximum size, and the one with all the item types is only solved if it fits. The bound is only computed with all the item types.

If some item types are infinite and some are not, these restricted dynamic programs only consider infinite item types: the item types of largest profit per unit area may have few copies, for example in the sub-problems of the sequential value correction, whose profits are corrected, and the solutions of dynamic programs with them would exceed their copies. With a maximum size, the dynamic program with all the infinite item types is then also solved if it fits, even when the one with all the item types doesn't (otherwise, it is only solved after it, as above).

It is very fast, and its solution is often optimal when the items have many copies.

Automatic selection
-------------------

With a single bin, it is run for the :code:`knapsack` objective when the item types have many copies compared to the number of items fitting in the bin (e.g. in the sub-problems of the sequential value correction and column generation algorithms), the bin is not too large, and none of the features it doesn't support is used. It runs first, alone, and the algorithms that the selection would choose otherwise (the :ref:`tree search <internals_rectangleguillotine_tree_search>`, the :ref:`column generation strips <internals_rectangleguillotine_column_generation_strips>` or the :ref:`tree search with maximal spaces <internals_rectangleguillotine_tree_search_maximal_spaces>`, and the :ref:`tree search hypergraph <internals_rectangleguillotine_tree_search_hypergraph>`, which then gives a better bound) only run if it doesn't prove the optimality of its solution: its dynamic programs ignore the copies (their solutions are repaired) and the resources (e.g. the subset-row cuts of the column generation), so it misses the patterns with the item types which have few copies left. For example, without the other algorithms, the column generation doesn't converge on the variable-sized cutting stock instances of Cintra et al. (2008).

In the anytime :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, it only runs in the subproblems once the queue size of the tree search reaches :code:`sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size` (64 by default), with a maximum size which then grows as the queue size: before, the tree search is much faster, and finds solutions as good.

See :ref:`algorithm selection <internals_algorithm_selection>`.

In the :ref:`column generation <internals_generic_algorithms_column_generation>`, the regular pricing calls use the automatic selection. The intensified pricing calls run it without maximum size (parameter :code:`column_generation_intensified_subproblem_tree_search_hypergraph_infinite_copies_maximum_array_size`), instead of the tree search with maximal spaces and the MILP three spaces:

* alone, when each item type of the instance has enough copies to fill a bin alone, in all the nodes, if the instance has many copies. Its patterns are then the best ones, and the other algorithms make the column generation much slower (e.g. on the cutting stock instances of Cui (2004), where each item type can fill at least 6 bins, and usually hundreds);
* otherwise, when the automatic selection selects it on their pricing subproblem. In the nodes where the remaining copies aren't many anymore, they run the other algorithms: an intensified pricing call is also made after a regular one periodically and after each round of cuts, and when it finds no column, the column generation concludes that it has converged, so it must find the columns of the item types which have few copies left (e.g. on the instances of Imahori et al. (2005) with variable numbers of copies). In the nodes where it runs, the tree search hypergraph still runs after it if it doesn't prove the optimality of its solution: it then gives a better bound, with the subset-row cuts that it ignores (e.g. on some instances of Cintra et al. (2008) with a limited number of stages).

It can be forced with :code:`--use-tree-search-hypergraph-infinite-copies 1` (CLI) or :code:`use_tree_search_hypergraph_infinite_copies` (Python).

Source files
------------

* :code:`src/rectangleguillotine/tree_search_hypergraph_infinite_copies.hpp`, :code:`src/rectangleguillotine/tree_search_hypergraph_infinite_copies.cpp`

References:

* Herz (1972), for the normal positions

* "Multistage Cutting Stock Problems of Two and More Dimensions" (Gilmore and Gomory, 1965)

  * https://doi.org/10.1287/opre.13.1.94

* "An Algorithm for Two-Dimensional Cutting Problems" (Christofides and Whitlock, 1977)

  * https://doi.org/10.1287/opre.25.1.30

* Scheithauer and Terno (1996), for the raster points
