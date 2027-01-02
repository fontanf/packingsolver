.. _internals_rectangleguillotine:

:code:`rectangle-guillotine` algorithms
=======================================

See :ref:`rectangleguillotine<rectangleguillotine>` for the input/output format and CLI usage of this solver.

Tree search
------------

This algorithm solves the :code:`feasibility`, :code:`knapsack`, :code:`open-dimension-x`, :code:`open-dimension-y`, :code:`bin-packing`, :code:`bin-packing-with-leftovers` and :code:`bin-packing-cutting-cost` objectives.

It generates 2- and 3-staged guillotine patterns.

It is a tree search algorithm where a single item is packed at each stage. The root node is an empty partial solution (no item packed). Given a node, a child node is generated for each feasible insertion of each unpacked item.

The possible insertions for an unpacked item are:

* In the current second-level sub-plate, in a new third-level sub-plate
* In the current first-level sub-plate, in a new second-level sub-plate
* In the same bin, in a new first-level sub-plate
* In a new bin

.. image:: ../img/rectangleguillotine_tree_search_children.svg
   :align: center

The positions of the items are fixed once they are inserted, but the positions of the cuts might change when other items get inserted.

See :doc:`the detailed description <rectangleguillotine/tree_search>`.

.. toctree::
   :hidden:

   rectangleguillotine/tree_search

Tree search with maximal spaces
----------------------------------

This algorithm solves the :code:`feasibility` and :code:`knapsack` objectives, and, through sequential feasibility, the :code:`open-dimension-x`, :code:`open-dimension-y` and :code:`bin-packing-with-leftovers` objectives, with a single bin.

It generates unlimited-staged guillotine patterns.

It is a tree search algorithm where a block of items is packed at each stage, in the unused spaces of the bin, which are the leaves of the cut tree of the pattern and never overlap.

.. image:: ../img/rectangleguillotine_tree_search_maximal_spaces_root_children.svg
   :align: center

See :doc:`the detailed description <rectangleguillotine/tree_search_maximal_spaces>`.

.. toctree::
   :hidden:

   rectangleguillotine/tree_search_maximal_spaces

Column generation strips
---------------------------

This algorithm solves the :code:`knapsack`, :code:`open-dimension-x` and :code:`open-dimension-y` objectives.

It generates k-staged guillotine patterns. It is fast when k = 2. When k >= 4, it becomes impractical.

It is a tree search algorithm where a whole strip is packed at each stage. Contrary to the tree search maximal spaces algorithm, the strips are not generated beforehand, but dynamically in the nodes through column generation.

.. image:: ../img/rectangleguillotine_column_generation_strips.svg
   :align: center

See :doc:`the detailed description <rectangleguillotine/column_generation_strips>`.

.. toctree::
   :hidden:

   rectangleguillotine/column_generation_strips

Sequential strips / one-dimensional
---------------------------------------

This algorithm solves the :code:`bin-packing` and :code:`bin-packing-with-leftovers` objectives.

It is a two-phase heuristic: it first generates strips containing all the items by solving a strip packing problem, then groups the strips into bins by solving a one-dimensional bin packing problem.

.. image:: ../img/rectangleguillotine_sequential_strips_onedimensional.svg
   :align: center

See :doc:`the detailed description <rectangleguillotine/sequential_strips_onedimensional>`.

.. toctree::
   :hidden:

   rectangleguillotine/sequential_strips_onedimensional

Tree search hypergraph
-------------------------

This algorithm solves the :code:`feasibility` and :code:`knapsack` objectives exactly.

It generates guillotine patterns with any number of stages, or an unlimited number of stages.

It is a bidirectional labeling algorithm in a decision hypergraph whose states are the sub-plates of the patterns and whose hyperarcs are the guillotine cuts (Léonard and Clautiaux, 2026). A label of a state is the vector of the numbers of copies of the item types of a pattern of the state. Forward labels are built from the leaves towards the bin, backward labels from the bin towards the leaves, and the patterns are obtained by merging them, the two directions stopping half-way thanks to bounds from the linear relaxation of the flow formulation of the hypergraph.

.. image:: ../img/rectangleguillotine_tree_search_hypergraph_merge.svg
   :align: center

See :doc:`the detailed description <rectangleguillotine/tree_search_hypergraph>`.

.. toctree::
   :hidden:

   rectangleguillotine/tree_search_hypergraph

Tree search hypergraph with infinite copies
-------------------------------------------

This algorithm solves the :code:`feasibility` and :code:`knapsack` objectives.

It generates guillotine patterns with an unlimited number of stages, or with a limited number of stages and the :code:`non-exact`, :code:`exact` or :code:`homogenous` cut type.

This algorithm generates the guillotine patterns of each sub-rectangle from the patterns of the two parts of its cuts, as the tree search hypergraph algorithm, except that the item type quantities are not taken into account, so it can be solved by dynamic programming. Therefore, it is very fast, and it gives a bound, but the generated solution might be infeasible regarding the available number of item copies.

.. image:: ../img/rectangleguillotine_tree_search_hypergraph_infinite_copies_combinations.svg
   :align: center

See :doc:`the detailed description <rectangleguillotine/tree_search_hypergraph_infinite_copies>`.

.. toctree::
   :hidden:

   rectangleguillotine/tree_search_hypergraph_infinite_copies

MILP three spaces
-----------------

This algorithm solves the :code:`knapsack` objective with a single bin, restricted to the patterns with three spaces.

A first cut divides the bin into a first space and a subplate, and a second cut divides the subplate into two spaces. In each space, the items are stacked along the first cut. A MILP model, solved with HiGHS, decides the positions of the two cuts and the items of each space. If the orientation of the first stage is :code:`any`, a model with a horizontal first cut and a model with a vertical first cut are solved in parallel.

It finds the patterns made of a few items of large profit with a lot of waste around them, which the tree searches often miss in the pricing subproblems of the column generation. Its bound is only valid for the patterns with three spaces, so it is not reported.

See :doc:`the detailed description <rectangleguillotine/milp_three_spaces>`.

.. toctree::
   :hidden:

   rectangleguillotine/milp_three_spaces

MILP two-staged
---------------

This algorithm solves the :code:`knapsack` objective with a single bin, restricted to the two-staged patterns: the first cuts divide the bin into strips, and the second cuts divide each strip into items.

It solves the model of Lodi and Monaci (2003) with HiGHS: each strip is initialized by its highest item, and a binary variable tells whether an item is in the strip initialized by another one. If the orientation of the first stage is :code:`any`, a model with horizontal first cuts and a model with vertical first cuts are solved in parallel. With two stages, the model is exact and its bound is reported; with more stages, the two-staged patterns are a restriction.

See :doc:`the detailed description <rectangleguillotine/milp_two_staged>`.

.. toctree::
   :hidden:

   rectangleguillotine/milp_two_staged

Benders decomposition
---------------------

This algorithm solves the :code:`knapsack`, :code:`bin-packing` and :code:`variable-sized-bin-packing` objectives exactly.

It is a copy of the :ref:`Benders decomposition of the rectangle problem type <internals_rectangle_benders_decomposition>`, whose master problem decides which items go in which bin and whose cuts are built on the non-guillotine relaxation of the instance, with guillotine feasibility subproblems, solved by the tree search hypergraph.

See :doc:`the detailed description <rectangleguillotine/benders_decomposition>`.

.. toctree::
   :hidden:

   rectangleguillotine/benders_decomposition

Dual feasible functions
-------------------------

This algorithm computes a bound for the :code:`bin-packing` objective.

See :ref:`rectangle <internals_rectangle_dual_feasible_functions>`
