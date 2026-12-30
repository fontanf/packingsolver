.. _objectives:

Objectives
==========

First, the objectives can be classified in two categories:

* **input minimization**: pack/cut all items using as few space as possible
* **output maximization**: pack/cut as many items as possible inside all the provided containers

There is a single output maximization objective called **knapsack**.

There is also a **feasibility** objective that simply checks whether a valid packing exists.

For input minimization, there are 3 objective types (each with a variant which values the leftovers, see :ref:`leftovers`):

* **Open-dimension**: there is a single bin and the objective is to minimize the space used in this bin
* **Bin packing**: there are multiple bins, the objective is to use as few bins as possible; bins must be used in the order they are provided
* **Variable-sized bin packing**: there are multiple bins, the objective is to use as few bins as possible; there is no constraint in the order bins are used

The objective of an instance is set as follows (here, bin packing; the examples below use the :ref:`rectangle<rectangle>` problem type):

.. tab-set::
   :sync-group: interface

   .. tab-item:: Online solver
      :sync: web

      Choose the **Objective** of the project.

   .. tab-item:: JSON
      :sync: json

      In the instance: ``"objective": "bin-packing"``.

   .. tab-item:: Python
      :sync: python

      ``instance_builder.set_objective(psr.Objective.BinPacking)``

   .. tab-item:: C++
      :sync: cpp

      ``instance_builder.set_objective(Objective::BinPacking);``

Bin packing
-----------

In bin packing problems, the objective is to **pack/cut all items** in **as few bins as possible**.
Bins must be used **in the order they are provided**.

PackingSolver supports two variants of this type of objective:

* :code:`bin-packing`: minimize the number of bins
* :code:`bin-packing-with-leftovers`: minimize the number of bins; and then maximize the value of the leftover of the last bin of the solution (see :ref:`leftovers`)

**Example**

In this example, there are two bin types. The first bin type has 10 copies. To use bins of the second bin type, the solution should already contain the first 10 copies of the first bin type. The solver only needs to use 2 copies of the first bin type to pack all items. Therefore, only the first bin type is used. Since the objective is bin packing with leftovers, the solver optimizes the leftover of the last bin of the solution.

.. image:: img/objective_bin_packing_with_leftovers_solution.png
   :align: center

.. example-tabs:: rectangle/objective_bin_packing_with_leftovers

Variable-sized bin packing
--------------------------

In variable-sized bin packing problems, the objective is to **pack/cut all items** in **the cheapest bins as possible**.
There is **no constraint in the order** bins are used.

Each bin has an associated cost. If no cost is provided, then the cost of a bin is its space (length, area, volume).

**Example**

The input is the same as the previous one. With the variable-sized bin packing objective, the solver can use the second bin type to minimize the overall waste.

.. image:: img/objective_variable_sized_bin_packing_solution.png
   :align: center

.. example-tabs:: rectangle/objective_variable_sized_bin_packing

Variable-sized bin packing with leftovers
-----------------------------------------

The :code:`variable-sized-bin-packing-with-leftovers` objective also accounts for what goes back into stock after packing the items: the leftovers of the bins which are used (see :ref:`leftovers`). It is available for all the problem types.

The objective is to minimize the **net cost** of the bins: the cost of the bins which are used, minus a **refund** for each of their leftovers. A leftover is refunded at the price of its bin per unit of space (the cost of the bin divided by its area, or its volume), for the space equivalent to its value: the value of the leftover times a factor which makes the largest bin type worth its own space. With the default ``squared-area`` value type, a leftover of area :math:`a` in a bin of cost :math:`c` and area :math:`A` is refunded :math:`c / A \times a^2 / A_{\max}`, where :math:`A_{\max}` is the area of the largest bin type.

Therefore:

* the cost of the bins and the value of their leftovers are traded off in a single quantity, whether costs are set for the bin types or not (if no cost is set, the cost of a bin is its space, and the net cost is the space of the bins which is not refunded);
* a leftover is refunded less than its space, and the smaller it is, the less it is refunded per unit of space: a large leftover as large as the largest bin type is refunded in full, and a single large leftover is worth more than several smaller ones of the same total space.

The solutions are found by the algorithms of the :code:`variable-sized-bin-packing` objective; only the comparison of the solutions differs. Since there is no bound on the net cost, the solver never proves a solution optimal for this objective. The net cost of a solution is given in the field ``NetCost`` of the output, and by ``Solution.net_cost()`` in Python and in C++.

**Example**

The bin types are the same as in the previous examples, with fewer items, and no cost is set for the bin types. Both the variable-sized bin packing objective and the variable-sized bin packing with leftovers objective use a bin of each type, for a cost of 1000 × 500 + 700 × 400 = 780000. With the variable-sized bin packing objective, the space left is spread over the two bins. With the variable-sized bin packing with leftovers objective, the large bin is filled entirely, and the space left forms a single 250 × 400 leftover on the right of the small bin. It is refunded 100000² / 500000 = 20000, for a net cost of 760000.

.. image:: img/objective_variable_sized_bin_packing_with_leftovers_solution.png
   :align: center

.. example-tabs:: rectangle/objective_variable_sized_bin_packing_with_leftovers

**Example: remnants**

The leftovers of previous cuts, the remnants, are often kept in stock, and should be used before new bins. To use them first, give them a lower cost than the new bins, for example a fraction of their space, since they have already been paid for; the variable-sized bin packing with leftovers objective then also keeps a large leftover in the new bins which have to be used, as a new remnant.

In the following :ref:`one-dimensional<onedimensional>` example, the stock contains 3 remnants of length 60, of cost 6 (10% of their length), and new bins of length 100, of cost 100. The items are 3 items of length 50 and 2 items of length 30: they don't all fit in the remnants.

* With the variable-sized bin packing objective, 2 remnants and a new bin are used, for a cost of 6 + 6 + 100 = 112. The new bin is filled, and the third remnant stays in stock.
* With the variable-sized bin packing with leftovers objective, the 3 remnants and a new bin are used, for a cost of 6 + 6 + 6 + 100 = 118, but the new bin only contains an item of length 50: its leftover of length 50 is refunded 100 / 100 × 50² / 100 = 25, and the leftovers of length 10 of the two remnants with an item of length 50 are refunded 6 / 60 × 10² / 100 = 0.1 each. The net cost is 118 - 25 - 0.2 = 92.8, against 111.9 for the first solution.

.. |objective_remnants_vsbpp| image:: img/onedimensional_objective_remnants_variable_sized_bin_packing.png
   :scale: 50%

.. |objective_remnants_vsbppl| image:: img/onedimensional_objective_remnants_variable_sized_bin_packing_with_leftovers.png
   :scale: 50%

.. list-table::
   :widths: 1 1
   :header-rows: 1
   :align: center

   * - Variable-sized bin packing
     - Variable-sized bin packing with leftovers
   * - |objective_remnants_vsbpp|
     - |objective_remnants_vsbppl|

.. example-tabs:: onedimensional/objective_remnants_variable_sized_bin_packing onedimensional/objective_remnants_variable_sized_bin_packing_with_leftovers

Variable-sized bin packing with cutting costs
---------------------------------------------

The :code:`variable-sized-bin-packing-cutting-cost` objective accounts for the setups of the cutting machine: each distinct **pattern** has a cost. It is available for the :ref:`one-dimensional<onedimensional>` problem type.

Each different bin of a solution, that is, a bin type with the items cut from it and its number of copies, is a pattern: all its copies share a single setup. The objective is to minimize the **cutting cost** of the solution: the cost of the bins which are used, plus, for each pattern, the pattern cost of its bin type (``pattern_cost``). As for the variable-sized bin packing objective, there is no constraint in the order bins are used.

The cost of every bin type must be set explicitly: the default cost of a bin, its space, isn't comparable to the pattern costs.

The cutting cost of a solution is given in the field ``CuttingCost`` of the output, and its number of patterns in the field ``NumberOfDifferentBins``.

**Over-production.** An item type can have a minimum number of copies (``copies_min``) smaller than its number of copies (``copies``): between ``copies_min`` and ``copies`` copies are cut. Cutting a few more copies than needed often saves patterns. Only the column generation, the multiplicity enumeration and the sequential value correction support it.

The solutions are found by a :ref:`column generation algorithm <internals_generic_algorithms_column_generation_patterns>` in which each column is a pattern with the number of bins cut with it (Vanderbeck, 2000), which also gives a lower bound on the cutting cost, together with the algorithms of the :code:`variable-sized-bin-packing` objective.

With a single bin type, the :ref:`multiplicity enumeration <internals_onedimensional_multiplicity_enumeration>` targets the solutions with few patterns. It considers the pairs (number of bins, number of patterns) by increasing cutting cost. For each pair, it enumerates the numbers of copies of the patterns, and for each of them, solves a small integer linear program with HiGHS to find the patterns. The first feasible pair gives an optimal solution, and each pair proven infeasible raises the lower bound.

Open-dimension
--------------

In open-dimension problems, the objective is to **pack/cut all items** in a single bin using **as few space as possible** on the bin. As few space as possible may for example mean:

* minimize the width used
* minimize the height used
* minimize the rectangular area used
* minimize the circular area used

PackingSolver currently supports the objectives:

* :code:`open-dimension-x`: minimize the width used
* :code:`open-dimension-y`: minimize the height used
* :code:`open-dimension-z`: minimize the height used, for the :ref:`box<box>` problem type
* :code:`open-dimension-xy`: minimize the area used, with a given aspect ratio, for the :ref:`irregular<irregular>` problem type

The open-dimension objectives are available for all the problem types except :ref:`one-dimensional<onedimensional>`.

**Example**

.. image:: img/objective_open_dimension_x_solution.png
   :align: center

.. example-tabs:: rectangle/objective_open_dimension_x

Knapsack
--------

In knapsack problems, the objective is to **maximize the value of the items packed/cut** inside **all the provided containers**.

Each item has an associated profit. If no profit is provided, then the profit of an item is its space (length, area, volume).

For the :ref:`one-dimensional<onedimensional>` problem type with a single bin, the :code:`knapsack-with-leftovers` objective maximizes the profit of the items packed plus the refund of the leftover of the bin, if it contains items (see :ref:`leftovers-onedimensional`). It is the objective of the pricing problems of the column generation for the :code:`variable-sized-bin-packing-with-leftovers` objective.

**Example**

The items are the same as in the previous examples. Only 2 copies of the small bin type are available. This is not enough to pack all the items.

.. image:: img/objective_knapsack_solution.png
   :align: center

.. example-tabs:: rectangle/objective_knapsack

Feasibility
-----------

In feasibility problems, the objective is simply to **determine whether a valid packing exists** — no optimization is performed.

The solver returns a solution as soon as it finds one valid placement of all items, or reports that no feasible packing was found.
