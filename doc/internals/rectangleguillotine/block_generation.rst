.. _internals_rectangleguillotine_block_generation:

Block generation
================

Objectives
----------

This algorithm solves the :code:`knapsack` objective with a single bin.

It generates guillotine patterns with an unlimited number of stages. It doesn't support the defects, the stacks, the minimum waste length, the minimum and maximum distances between cuts, and the maximum numbers of cuts.

Principle
---------

The algorithm generates the blocks of the :ref:`tree search with maximal spaces <internals_rectangleguillotine_tree_search_maximal_spaces>` (see the :ref:`blocks of the tree search with maximal spaces for rectangle <internals_rectangle_tree_search_maximal_spaces>`), with the profits of the instance: each block is a guillotine pattern, and the best block which fits in the bin is a solution.

The blocks to combine are taken by decreasing profit per unit of area of their rectangle, so the dense patterns of the item types of high profit come first, even when they combine many item types. The generation stops as soon as a block which fits in the bin reaches the knapsack goal (for example, in the pricing problems of the :ref:`column generation <internals_generic_algorithms_column_generation>`, a column with a negative reduced cost), or when the list of the blocks to process is empty.

The best block which fits in the bin, placed at its bottom-left corner, is the solution: it is reported each time it improves. With at most 3 item types, only the blocks without waste are generated for the tree search with maximal spaces, but the blocks with waste are still considered as solutions.

The same function generates the blocks of the tree search with maximal spaces, without stopping at the knapsack goal and without building solutions.

The blocks of the tree search with maximal spaces are generated once for the original instance of a sub-instance, with the profits of the original instance, and a sub-instance only keeps the blocks whose item types it contains. In the pricing problems of the column generation, whose profits are the dual values and which only contain the item types of positive dual value, few blocks are kept, mostly the blocks of a single item: the tree search with maximal spaces then has to assemble a dense pattern of many item types from small blocks, and often misses it. The block generation generates the blocks of the sub-instance itself, with its profits: the first blocks generated are often the best patterns.

Work
----

The work of the algorithm is measured by its number of combinations: the pairs of a block removed from the list and of a block already generated which fits next to it in the bin. In the non-anytime modes, it stops when this number reaches :code:`not_anytime_block_generation_number_of_combinations_per_item` (100 by default) times the number of items, as the queue sizes of the tree search algorithms, which set a work proportional to the number of items. In the pricing subproblems of the column generation, it uses :code:`column_generation_subproblem_block_generation_number_of_combinations_per_item` instead (800 by default), so that it takes at most about as long as the tree search with maximal spaces run in parallel.

Automatic selection
-------------------

It is run for the :code:`knapsack` objective with a single bin when the tree search with maximal spaces supports the instance, except in the :code:`exact` mode, together with the :ref:`tree search hypergraph <internals_rectangleguillotine_tree_search_hypergraph>`, when it supports the instance. See :ref:`algorithm selection <internals_algorithm_selection>`.

It can be forced with :code:`--use-block-generation 1` (CLI) or :code:`use_block_generation` (Python).

Source files
------------

* :code:`src/rectangleguillotine/block_generation.hpp`, :code:`src/rectangleguillotine/block_generation.cpp`
* :code:`src/rectangleguillotine/block.hpp`, :code:`src/rectangleguillotine/block.cpp`: the blocks, and their conversion into solutions
