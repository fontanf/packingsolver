.. _internals_rectangleguillotine_tree_search_maximal_spaces:

Tree search with maximal spaces
===============================

Objectives
----------

This algorithm only handles instances with a single bin. It solves the :code:`feasibility` and :code:`knapsack` objectives directly, and the :code:`bin-packing`, :code:`open-dimension-x`, :code:`open-dimension-y` and :code:`bin-packing-with-leftovers` objectives through the :ref:`sequential feasibility <internals_generic_algorithms_sequential_feasibility>` algorithm.

It generates guillotine patterns with an unlimited number of stages. It doesn't support the defects, the stacks, the minimum waste length, the minimum and maximum distances between cuts, and the maximum numbers of cuts.

Principle
---------

It is the guillotine version of the :ref:`tree search with maximal spaces for rectangle <internals_rectangle_tree_search_maximal_spaces>`: a block of items is packed at each stage, in an empty space of the bin. The blocks are guillotine patterns themselves: grids of copies of an item type, and their combinations side by side or one above the other, generated before the search exactly as for :code:`rectangle` (same order, same limit of 10000 blocks, same rule dropping the blocks with waste when there are at most 3 item types), except that the cut thickness is added between the items of a grid and between the two parts of a combined block. Here is an example of block generation from 4 items:

.. image:: ../../img/rectangleguillotine_tree_search_maximal_spaces_blocks.svg
   :align: center

Unused rectangular spaces
-------------------------

To keep the patterns guillotine, the empty spaces are the leaves of the cut tree of the pattern: the *unused rectangular spaces*. Placing a block of width :math:`w_b` and height :math:`h_b` at the bottom-left corner of an unused space splits the rest of the space with two guillotine cuts, into two new unused spaces which don't overlap:

* with a vertical cut first: the part to the right of the block, over the whole height of the space, and the part above the block, over the width of the block;
* with a horizontal cut first: the part above the block, over the whole width of the space, and the part to the right of the block, over the height of the block.

The new spaces are separated from the block by the cut thickness. The direction of the first cut alternates with the depth of the space in the cut tree: if it is vertical at even depths, it is horizontal at odd depths; the space to the right of the block in the first case (above it in the second case) has the depth of the space plus one, and the other one the depth plus two. The orientation of the first stage is given by the parameters; when it is free, both orientations are tried for the first block, so two children are generated per candidate block, one with a vertical cut and one with a horizontal cut, and the orientation chosen holds for the rest of the pattern:

.. image:: ../../img/rectangleguillotine_tree_search_maximal_spaces_root_children.svg
   :align: center

Here are the two unused spaces of the first child generated above, with their areas and their depths in the cut tree:

.. image:: ../../img/rectangleguillotine_tree_search_maximal_spaces_spaces.svg
   :align: center

Unlike in the :code:`rectangle` case, the unused spaces never overlap. After each insertion, the blocks which use more copies of an item type than remaining are discarded, and so are the spaces in which no remaining block fits. To generate the children of a node, the unused space with the smallest area, the most constrained one, is selected (ties are broken by preferring the space closest to the bottom-left corner of the bin), and one child is generated per remaining block that fits inside:

.. image:: ../../img/rectangleguillotine_tree_search_maximal_spaces_children.svg
   :align: center

Greedy value and search
-----------------------

**Insertions.** Each block which fits in the selected space is inserted at its bottom-left corner, with each orientation of the first cut allowed. The insertions are sorted by decreasing *fitness*, as in the :ref:`tree search with maximal spaces for rectangle <internals_rectangle_tree_search_maximal_spaces>`, but without the contact factor (a block in a corner of an unused space always touches two of its sides):

.. math::

   V \times L^\beta \times N^{-\gamma}

where:

* :math:`V` is the *value* of the block: the area :math:`A` of its items weighted by their profit density to the power :math:`k`, :math:`V = A \times (p / A)^k`, where :math:`p` is the profit of the block minus the penalties of the *penalize* resources whose capacity it makes exceeded (:math:`V = p` if :math:`p \le 0`);
* :math:`L` is the *area-loss factor*: the fraction of the area of the space which remains usable after the insertion. The usable area of an unused space of width :math:`w` and height :math:`h` is :math:`\bar{w} \times \bar{h}`, where :math:`\bar{w}` (:math:`\bar{h}`) is the largest width (height) at most :math:`w` (:math:`h`) of a row (column) of items separated by cuts. :math:`L` is the area of the items of the block plus the usable areas of the two new unused spaces, divided by the area of the space. It counts the waste inside the block and the waste left in the new spaces, and it depends on the orientation of the first cut, which gives the dimensions of the new spaces;
* :math:`N` is the number of items of the block.

By default, :math:`k = 2` (:code:`profit_density_exponent`), :math:`\beta = 2.66` (:code:`loss_factor_exponent`) and :math:`\gamma = 0.40` (:code:`number_of_items_exponent`), the first set of parameters of the :code:`rectangle` case. Ties are broken by placing the insertions with a vertical first cut first. The children of a node are generated one at a time, in this order.

With the parameter :code:`use_loss_factor` set to false, the fitness is the fill rate of the block (the area of its items divided by the area of its rectangle) weighted by its profit density to the power :math:`k`; with :math:`k = 1`, it is the profit of the block per unit of area of its rectangle. This fitness doesn't count the waste left in the new spaces: with :math:`k = 2`, the blocks of high density with a lot of waste come before the full blocks of lower density.

**Greedy value.** A node is evaluated by completing it greedily: from the node, the insertion of best fitness in the selected space is applied repeatedly, until no space is left; when the orientation of the first cut is free, the vertical one is used. At each step, the blocks whose fitness can't exceed the best one found so far are skipped: with non-negative penalties and positive exponents, the fitness of a block is at most :math:`V \times N^{-\gamma}` computed with the profit of its items, since :math:`L \le 1`; this bound is computed once per block. The penalties are computed only over the resources consumed by the item types of the block, the consumption of the other ones being 0. The *greedy value* of the node is the profit of this completion. It is used:

* as guide: the nodes with the largest greedy value come first in the queues, then the ones with the largest profit;
* for the dominance: two nodes with the same number of copies of each item type packed are compared, and the one with the smallest greedy value is dominated. Since the depth of a node is its number of blocks, not its number of items, the nodes are compared to the nodes of all the queues (global dominance);
* for the solutions: the nodes are compared to the best solution found by their profit, and the solution returned is the greedy completion of the best node.

**Solutions.** Besides the nodes of the search, the branching scheme sees other solutions: when it generates the insertions of a node, each block which fits in the selected space gives a solution (the node with this block), and each greedy completion is a solution. Every time one of them is better than the best solution seen so far, it is stored. For example, a block containing the best packing of a small instance is often among the blocks generated, but it is far down the list of the insertions of the root: it is stored as soon as the insertions of the root are generated, even though its insertion is never explored.

**Bound.** For the :code:`knapsack` objective, the profit of the completions of a node is bounded by the profit of the node plus the fractional knapsack of the remaining copies of the item types which fit in some empty space, in the sum of the usable areas of the empty spaces (they are disjoint). A node is discarded when its bound doesn't exceed the profit of the best solution found, or is below the *knapsack cutoff*: initially the knapsack cutoff of the instance (for example, in the pricing problems of the :ref:`column generation <internals_generic_algorithms_column_generation>`, the profit below which a pattern has a non-negative reduced cost), raised to the profit of each new best solution. For the other objectives, the nodes are only discarded once a node packing all the items is found.

**Search.** The tree is explored by the :ref:`iterative beam search <internals_tree_search>` generating the children one at a time, with a growth factor of 2. A single search is run. In the non-anytime modes, the search is run with a queue of size 1, then with a queue of the size given by the parameter :code:`not_anytime_tree_search_maximal_spaces_queue_size` (16 by default).

Automatic selection
-------------------

With a single bin, it is run for the instances with an unlimited number of stages and none of the features it doesn't support (except when the hypergraph tree search with infinite copies is selected instead). See :ref:`algorithm selection <internals_algorithm_selection>`.

It can be forced with :code:`--use-tree-search-maximal-spaces 1` (CLI) or :code:`use_tree_search_maximal_spaces` (Python).

Source files
------------

* :code:`src/rectangleguillotine/block.hpp`, :code:`src/rectangleguillotine/block.cpp`: the blocks
* :code:`src/rectangleguillotine/tree_search_maximal_spaces.hpp`, :code:`src/rectangleguillotine/tree_search_maximal_spaces.cpp`: the branching scheme and the search

References:

* "A beam search algorithm for the biobjective container loading problem" (Araya, Moyano and Sanchez, 2020)

  * https://doi.org/10.1016/j.ejor.2020.03.040

* "A tree search-based heuristic for the three-dimensional single container loading problem" (Guesser, Alves De Queiroz and Miyazawa, 2026)

  * https://doi.org/10.1016/j.ejor.2026.01.039

* "EATKG: An Open-Source Efficient Exact Algorithm for the Two-Dimensional Knapsack Problem with Guillotine Constraints" (Wang, Baldacci, Liu and Wei, 2025)

  * https://doi.org/10.1016/j.ejor.2025.05.033
