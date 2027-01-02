.. _internals_generic_algorithms_sequential_value_correction:

Sequential value correction
===========================

Objectives
----------

This algorithm solves the :code:`knapsack`, :code:`bin-packing`, :code:`bin-packing-with-leftovers`, :code:`variable-sized-bin-packing` and :code:`variable-sized-bin-packing-cutting-cost` objectives, with several bins. It is available for all the problem types. For the :code:`variable-sized-bin-packing` objective, the bins of the bin types with a minimum number of copies are used first.

Principle
---------

A *pass* builds a solution bin by bin. For the first bin, it solves a *single knapsack* sub-problem: a :code:`knapsack` instance with this bin only and all the items. The items packed are removed, and the next bin is filled the same way with the remaining items, until all the items are packed or there is no bin left.

Between two passes, the profits of the items in the sub-problems are *corrected*: the items which were packed in bins with a lot of waste get a higher profit, so that they are packed earlier in the next pass, together with other items, and hopefully generate less waste.

Correcting the profits only helps while the bins are unevenly filled. Once they are all filled alike, or once the corrections stop improving the solution, only a greater effort for the sub-problems can improve it: in anytime mode, the effort is then increased.

A pass
------

**Sub-problems.** The sub-problem of a bin is a :code:`knapsack` instance with this bin only, and, for each item type, its remaining copies, with the current profit of the item type. It is solved with the regular algorithms of the problem type (e.g. the tree search), in a non-anytime mode, with a given effort: the size of the queue of the tree searches (see :ref:`Search <internals_generic_algorithms_sequential_value_correction_search>`).

**Repeated bins.** When the item types have many copies, the content of a bin can be used for several bins. Once the sub-problem of a bin is solved, its solution is used for as many bins as possible: for each item type in the bin, its number of remaining copies divided by its number of copies in the bin (rounded down), and at most the number of bins left of the bin type. A single sub-problem then fills many bins.

In the example below, with the initial profits, the bins have a length of 10. The first sub-problem fills a bin with an item A and an item B; since 4 copies of A remain, this bin is used 4 times. The second sub-problem only has the remaining items, B (2 copies) and C (5 copies), and so on:

.. image:: ../../img/generic_algorithms_sequential_value_correction_pass.svg
   :align: center

**Order of the bins.** For the :code:`knapsack` objective, the bins are filled by increasing space; for the :code:`bin-packing` and :code:`bin-packing-with-leftovers` objectives, in the order of the instance (the order in which they must be used). If the sub-problem of a bin packs no item, the bin is left empty, and the next bin is tried.

**Several bin types.** For the :code:`variable-sized-bin-packing` objective, the bin types are not used in a fixed order. At each step:

* if a bin type hasn't reached its minimum number of copies, the smallest such bin type is used;
* otherwise, the sub-problem is solved for each bin type with copies left, and the bin type whose solution has the largest ratio between its profit and the cost of the bin is kept. The solution of a bin type is kept from one step to the next, and only solved again once some of its items are packed in another bin.

The bin types tried are restricted: among the remaining item types, the one which fits in the fewest available bins (the largest one in case of a tie) must be packed in one of them anyway, so only the bin types in which it fits are tried. Whether an item type fits in a bin type is a cheap necessary condition: the dimensions of the item, in some allowed rotation, don't exceed those of the bin, and, for onedimensional and rectangle, the item type is eligible for the bin type (for the irregular problem type, the bounding box of the item is used; an item type with a continuous range of rotations is considered to fit in all the bin types). The restriction can be disabled with :code:`--sequential-value-correction-restrict-bin-types 0` (CLI) or :code:`sequential_value_correction_restrict_bin_types` (Python).

**Pattern costs.** For the :code:`variable-sized-bin-packing-cutting-cost` objective, a bin content used :math:`n` times costs :math:`n` times the cost of the bin plus the pattern cost of the bin type: the contents which can be used many times are preferred. For each bin type, the sub-problem is solved for several *multiplicities*: the sub-problem of multiplicity :math:`m` has, for each item type with :math:`r` remaining copies, :math:`\lfloor r / m \rfloor` copies, so that its solutions are exactly the contents which can be used at least :math:`m` times. The multiplicities are tried by increasing value: if the solution of multiplicity :math:`m` can be used :math:`c \ge m` times, the next multiplicity tried is :math:`c + 1`. The content kept is the one with the largest ratio between its profit and the cost of the bin, multiplied by :math:`n b / (n b + p)`, where :math:`n` is its number of uses, :math:`b` the cost of the bin and :math:`p` the pattern cost.

**Over-production.** For the :code:`variable-sized-bin-packing-cutting-cost` objective, the copies of an item type beyond its minimum number of copies are optional: only the minimum numbers of copies remain to be packed, and a solution is complete once they are all packed. Cutting a few more copies than needed often allows using a content more times, and saves patterns. In the sub-problem of multiplicity :math:`m`, an item type with :math:`r` remaining copies, where :math:`r` isn't a multiple of :math:`m`, gets an additional copy whose profit is the profit of the item type multiplied by :math:`(r \bmod m) / m`, if :math:`m (\lfloor r / m \rfloor + 1)` copies don't exceed its number of copies. A content with this copy is used :math:`m` times: it cuts :math:`m - (r \bmod m)` copies more than needed, and its profit only counts the needed ones. This additional copy can be disabled with the parameter :code:`sequential_value_correction_fractional_copies` (one-dimensional only, enabled by default).

For example, with bins of length 10 and an item type of length 5 with 3 to 4 copies, the sub-problem of multiplicity 2 has one copy of the item type and one copy with half its profit: its solution, with both copies, is used twice, and cuts 4 copies with a single pattern. Without the additional copy, the best content is a single item, used 3 times.

**Leftovers.** For the :code:`bin-packing-with-leftovers` objective, when the content of a bin packs all the remaining items, this last bin is solved again as a :code:`bin-packing-with-leftovers` sub-problem with these items, to maximize its leftover.

Profit correction
-----------------

**Initial profits.** For the :code:`knapsack` objective, the profit of an item is its own profit. For the other objectives, it is based on its space (length, area or volume), so that each bin is filled as much as possible. An item of space :math:`s` gets the initial profit

.. math::

   s \left( 1 + \beta \frac{s}{\bar{B}} \right)

where :math:`\bar{B}` is the mean space of the bin types and :math:`\beta` is the parameter :code:`sequential_value_correction_initial_profit_relative_space_factor` (0.5 by default, 0 gives the space itself). An item which is small compared to the bins gets a profit close to its space; an item whose space is close to the space of the bins gets a larger profit, up to :math:`1 + \beta` times its space. The large items, which are the hardest to combine, are packed first, and the small items fill the remaining space.

For the :code:`variable-sized-bin-packing` objective, the item types which only fit in a few bin types also get an initial profit increased by a factor: the ratio between the space of the items competing for these bin types divided by the space of these bins, and the same ratio for all the bins (when it is larger than 1), raised to the power given by the parameter :code:`sequential_value_correction_scarce_item_types_profit_factor_exponent` (1 by default, 0 disables it). They are packed first.

**Adjusted space.** During a pass, each bin spreads its waste over its items, in proportion to their space: an item of space :math:`s` in a bin of space :math:`B` whose items have a total space :math:`S` gets an *adjusted space*

.. math::

   s + \frac{s}{S} (B - S)

An item packed in a full bin keeps its space; an item packed in a bin with a lot of waste gets a large adjusted space.

**New profits.** After the pass, for each item type :math:`j` with :math:`q_j` copies:

* for the :code:`knapsack` objective, if some copies are packed, the new profit is its profit per unit of space times the mean adjusted space of its packed copies; otherwise, the profit is unchanged;
* for the other objectives, each copy left unpacked counts for an adjusted space of 100 times the space of the largest bin, and the new profit is the total adjusted space of the copies divided by :math:`q_j`: an item type left unpacked gets a very large profit. With over-production, :math:`q_j` is the largest of the minimum number of copies of the item type and of its number of copies packed.

The profit used in the next pass is the mean of the previous profit and of the new one.

**Example.** The bins have a length of 10, and there are 5 items A of length 7 and 5 items B of length 2. To show the corrections, the initial profits are the spaces (:math:`\beta = 0`); with the default :math:`\beta = 0.5`, A starts with a profit of 9.45 and B with 2.2, and the first pass already packs an A and a B in each bin. In the first pass, five B (profit 10) are worth more than an A and a B (profit 9): the first bin gets the five B. Each A is then alone in a bin: 6 bins. The waste of these bins goes to A, whose adjusted space is 10, while the adjusted space of B is 2: A gets a profit of 8.5 and B keeps a profit of 2. In the second pass, an A and a B (10.5) are worth more than five B (10), and each bin gets an A and a B: 5 bins.

.. image:: ../../img/generic_algorithms_sequential_value_correction.svg
   :align: center

The corrections can also overshoot: after the second pass, where A had no waste, the profit of A decreases to 8.14 and the profit of B increases to 2.11, and the third pass finds the solution of the first pass again. The best solution of all the passes is kept.

.. _internals_generic_algorithms_sequential_value_correction_search:

Search
------

After each pass, the algorithm checks whether correcting the profits can still improve the solution. It can't when:

* :code:`bin-packing`: a solution packs all the items in at most 2 bins: if all the items didn't fit in a single bin in the first pass, the next passes are very unlikely to manage it with the same effort;
* all the items are packed, and the bins, except the last one, are filled alike: the coefficient of variation of their fill rates, weighted by the space of their items, is smaller than the parameter :code:`sequential_value_correction_minimum_fill_rate_spread` (0.05 by default). The new profit of an item type is its space multiplied by the mean of 1 / fill rate of the bins containing its copies: with the same fill rate in all the bins, all the profits are multiplied by the same factor, and the next pass would find the same solution. The last bin is excluded since it is usually not full, even in an optimal solution, except for the :code:`variable-sized-bin-packing` objective, where the type of the last bin is chosen like the others;
* or, in anytime mode, the last passes didn't improve (parameter :code:`sequential_value_correction_maximum_number_of_iterations_without_improvement`, 100 passes by default): a pass improves if its solution is better than the ones of the previous passes with the current effort. The corrections may need many passes before finding a better solution: on the instances of class 3 of Berkey and Wang (1987), with 5 items per bin, the solutions with one bin less are found after 28 to 71 passes with a queue of size 1.

In anytime mode, the effort of the sub-problems then doubles: it starts with a queue of size 1 for the tree searches. If all the sub-problems solved with the current effort have been solved to optimality, for example the one-dimensional knapsack sub-problems solved by dynamic programming, a greater effort would give the same solutions: the algorithm keeps correcting the profits with the current effort instead, until the time limit; the fill rates may be uniform while the solution can still improve, for example its number of patterns with the variable-sized bin packing with cutting cost objective. For the irregular problem type, the effort of each algorithm of the sub-problems grows the same way from its own initial value (queue of size 1 for the tree search, 4 for the tree search with periodic packings, a factor 4 on the number of moves of the local search), and the shapes are simplified with a smaller approximation. For the rectangleguillotine problem type, the maximum number of operations of the tree search hypergraph and the maximum array size of the tree search hypergraph with infinite copies also grow, from their non-anytime values. The first pass with a new effort uses the initial profits: the corrected profits favor the item types which ended up in poorly filled bins, which may prevent the greater effort from finding the denser packing it finds with the initial profits. If correcting the profits can't improve the solution of this pass either, the effort is increased again right away, as with a single pass per effort; otherwise, the next passes continue from the corrected profits.

In the non-anytime modes, the effort is fixed (e.g. :code:`not_anytime_sequential_value_correction_subproblem_tree_search_queue_size`), and the algorithm stops instead of increasing it, or after at most :code:`not_anytime_sequential_value_correction_number_of_iterations` passes (32 by default). Since stopping doesn't increase the effort, the passes without improvement are not counted: a better solution may still come after many passes without improvement. When many items fit in a bin, the bins of the first pass are usually filled alike already, and a single pass is performed.

Each pass is a new solution, and the best one is kept. The algorithm also stops when:

* :code:`bin-packing`: a solution packs all the items in a single bin;
* :code:`knapsack`: a solution packs all the items;
* the time limit is reached.

Automatic selection
-------------------

With several bins, it is run when the item types have many copies compared to the number of items fitting in a bin, and in some other cases depending on the problem type. For the one-dimensional :code:`variable-sized-bin-packing-cutting-cost` objective with over-production, it is always run, together with the column generation with pattern costs and the multiplicity enumeration. See :ref:`algorithm selection <internals_algorithm_selection>`.

It can be forced with :code:`--use-sequential-value-correction 1` (CLI) or :code:`use_sequential_value_correction` (Python).

Source files
------------

* :code:`src/algorithms/sequential_value_correction.hpp`
* :code:`src/<problem type>/optimize.cpp`: the sub-problems and their effort
* :code:`scripts/doc_figures/generic_algorithms.py`, :code:`scripts/doc_figures/generic_algorithms_model.py`: the figures, computed with the rules above

References:

* "Linear one-dimensional cutting-packing problems: numerical experiments with the sequential value correction method (SVC) and a modified branch-and-bound method (MBB)" (Mukhacheva et al., 2000)

  * https://doi.org/10.1590/S0101-74382000000200002

* "Parallelized sequential value correction procedure for the one-dimensional cutting stock problem with multiple stock lengths" (Cui and Tang, 2014)

  * https://doi.org/10.1080/0305215X.2013.841903

* "Sequential value correction heuristic for the two-dimensional cutting stock problem with three-staged homogenous patterns" (Chen et al., 2016)

  * https://doi.org/10.1080/10556788.2015.1048860
