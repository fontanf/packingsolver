.. _internals_onedimensional_multiplicity_enumeration:

Multiplicity enumeration
========================

Objectives
----------

This algorithm solves the :code:`variable-sized-bin-packing-cutting-cost` objective, for instances with a single bin type, without fixed items, with positive bin and pattern costs, and without constraints other than the lengths and the maximum weight of the bins (no nesting lengths, maximum stackabilities, maximum weights after, eligibilities or resources). It supports the over-production (:code:`copies_min` < :code:`copies`).

It is an exact algorithm: it proves the optimality of its solution, and gives a bound on the cutting cost while it runs. It targets the solutions with few patterns.

Principle
---------

With a single bin type, of cost :math:`c` and pattern cost :math:`s`, the cutting cost of a solution with :math:`R` bins and :math:`P` patterns is :math:`c \, R + s \, P`. The algorithm considers the pairs :math:`(R, P)` by increasing cost. For a pair, it enumerates the *multiplicities* of the patterns, the numbers of bins cut with them: the vectors :math:`x_1 \ge \ldots \ge x_P \ge 1` with :math:`x_1 + \ldots + x_P = R`. Once the multiplicities are fixed, finding the patterns is a small integer linear program.

The first pair for which patterns are found gives an optimal solution, since all the pairs of smaller cost are infeasible. While the pairs are proven infeasible, the cost of the next pair is a lower bound on the cutting cost.

Pairs
-----

The first pair is made of lower bounds on the number of bins and on the number of patterns:

* the number of bins is at least the value of the linear relaxation of the cutting stock problem, rounded up (computed with the model of the :ref:`column generation <internals_generic_algorithms_column_generation>`, which minimizes the cost of the bins); at least the total length (and the total weight) of the minimum numbers of copies of the items divided by the length (and the maximum weight) of the bin, rounded up; and at least the minimum number of copies of the bin type;
* each item type with a positive minimum number of copies is in some pattern, so the number of patterns is at least the number of bins needed to pack one copy of each of them, bounded by the bound :math:`L_2` of Martello and Toth (1990): for a length :math:`a \le L / 2`, the items longer than :math:`L - a` and the items longer than :math:`L / 2` each need their own bin, and the items of lengths between :math:`a` and :math:`L / 2` first fill the space left in the bins of the items longer than :math:`L / 2`. On the 1968 instances of the cutting cost benchmarks, this bound is larger than the total length of one copy of each item type divided by the length of the bin, rounded up, on 634 instances.

The pairs are stored in a priority queue by increasing cost. When a pair :math:`(R, P)` is taken out of it, the pairs :math:`(R + 1, P)` and :math:`(R, P + 1)` are added, so that all the pairs above the first one are considered, in the order of their costs. The pairs with more patterns than bins are skipped, and the number of bins is at most the number of copies of the bin type and the number of items (each bin contains at least one item). If the queue gets empty without finding a solution, the instance is infeasible.

The pairs with more than 12 patterns are skipped (parameter :code:`multiplicity_enumeration_maximum_number_of_patterns`, -1 for no limit): the number of vectors of multiplicities grows quickly with the number of patterns, so they can't be considered within a reasonable time. On the 1968 instances of the cutting cost benchmarks, the algorithm never finds the returned solution nor the best bound when the lower bound on the number of patterns is at least 10. Once the first pair with more patterns is reached, the pairs of smaller cost aren't all proven infeasible anymore: the bound isn't updated anymore, a solution found afterwards, with at most 12 patterns, isn't proven optimal, and the instance can't be proven infeasible. If the lower bound on the number of patterns is larger than 12, the algorithm only gives the bound of the first pair.

Multiplicities
--------------

For a pair :math:`(R, P)`, the vectors of multiplicities are enumerated recursively, by non-increasing multiplicities. Before solving the integer linear program of a vector, necessary conditions are checked. A pattern of multiplicity :math:`x` contains at most :math:`\lfloor q_i / x \rfloor` copies of item type :math:`i`, where :math:`q_i` is its number of copies (and as many copies as fit in the bin by length and weight).

* **Production of each item type.** For each item type :math:`i` independently, a dynamic programming over the patterns checks that some numbers of copies :math:`a_1, \ldots, a_P` of the item type in the patterns, within the bounds above, produce :math:`\sum_j x_j \, a_j` copies between its minimum and maximum numbers of copies. For example, with the multiplicities :math:`(4, 4)`, an item type with 6 copies to produce can't be produced exactly.
* **Length.** The length of a pattern of multiplicity :math:`x` is at most the largest total length of items fitting in the bin with at most :math:`\lfloor q_i / x \rfloor` copies of each item type :math:`i`, computed by a bounded subset sum (for bins of length at most :math:`10^6`; otherwise, the length of the bin is used). The length of the patterns counted with their multiplicities must be at least the length of the smallest numbers of copies which can be produced (from the dynamic programming above).
* **Small item types.** An item type with :math:`q_i < x` copies can't be in a pattern of multiplicity :math:`x`: the item types with fewer copies than the multiplicity :math:`x_{j - 1}` can only be in the patterns :math:`j, \ldots, P`, of the smallest multiplicities. The smallest numbers of copies of these item types in these patterns, to produce their minimum numbers of copies, must fit in their length.

**Prefixes.** The patterns of the largest multiplicities are the most constrained ones, and they make most of the vectors infeasible. While the vectors are enumerated, once the multiplicities :math:`x_1 \ge \ldots \ge x_p` of a prefix are fixed (:math:`p \le 3`), the algorithm searches contents :math:`a_1, \ldots, a_p` of these patterns, within the bounds above and producing at most :math:`q_i` copies of each item type :math:`i`, such that the remaining minimum numbers of copies fit in the remaining bins:

.. math::

   \sum_i \ell_i \, \max\Big(0, q_i^{\min} - \sum_{j \le p} x_j \, a_{i,j}\Big) \le \Big(R - \sum_{j \le p} x_j\Big) \, L

Equivalently, the *loss* of these patterns, :math:`x_j \, L` minus the length of the copies which cover minimum numbers of copies, is at most the *slack* :math:`R \, L - \sum_i q_i^{\min} \, \ell_i` in total: a pattern of multiplicity :math:`x` loses :math:`x` times its waste, plus the length of its over-produced copies. When the number of bins is close to its lower bound, the slack is small, and a pattern of large multiplicity can only have a small waste, which leaves it few possible contents. The contents are searched by depth-first search, pattern by pattern, the item types by decreasing length, and a branch is cut as soon as its loss exceeds the remaining slack. If no contents exist, all the vectors starting with the prefix are skipped. The search is stopped after :math:`10^6` nodes, in which case the prefix is kept, and the results are cached, since they only depend on the prefix and on the number of bins.

For example, on the instance :code:`fiber19_9080` of the pattern minimization benchmark, which has an optimal solution with 73 bins and 6 patterns, the prefix check reduces the number of integer linear programs solved from 10301 to 1329.

The vectors which satisfy the conditions are sorted by decreasing number of combinations of the first condition (the product over the item types of the number of ways to produce them), so that the most flexible ones are tried first.

Integer linear program
----------------------

For given multiplicities :math:`x_1, \ldots, x_P`:

**Variables**:

* :math:`a_{i,j} \in \mathbb{N}`: the number of copies of item type :math:`i` in pattern :math:`j`, at most :math:`\lfloor q_i / x_j \rfloor` and the number of copies fitting in the bin

**Constraints**:

* Number of copies of each item type, between its minimum :math:`q_i^{\min}` and its maximum :math:`q_i`

.. math::

   \forall i \qquad q_i^{\min} \le \sum_j x_j \, a_{i,j} \le q_i

* Length of each pattern, which contains at least one item

.. math::

   \forall j \qquad 1 \le \sum_i \ell_i \, a_{i,j} \le L

* Weight of each pattern, if the bin has a maximum weight :math:`W`

.. math::

   \forall j \qquad \sum_i w_i \, a_{i,j} \le W

* Symmetry breaking: the patterns with the same multiplicity are interchangeable; they are sorted by non-increasing length

.. math::

   \forall j \text{ such that } x_j = x_{j + 1} \qquad \sum_i \ell_i \, a_{i,j} \ge \sum_i \ell_i \, a_{i,j+1}

There is no objective: any feasible solution gives a solution of the pair. The programs are solved with HiGHS, with a single thread. Most of them are infeasible, and HiGHS proves it at the root node, with its cutting planes and its conflict analysis; so the presolve and the primal heuristics, which only slow down these proofs, are disabled. If a program is stopped by the time limit, the algorithm stops.

The number of vectors of multiplicities grows quickly with the number of patterns. So the algorithm is efficient when the optimal solutions have few patterns, which is the case when the pattern cost is large compared to the cost of a bin. The other algorithms cover the other cases.

Automatic selection
-------------------

For the :code:`variable-sized-bin-packing-cutting-cost` objective, it is run whenever it applies, alongside the other algorithms, including with over-production.

It can be forced with :code:`--use-multiplicity-enumeration 1` (CLI) or :code:`use_multiplicity_enumeration` (Python).

Source files
------------

* :code:`src/onedimensional/multiplicity_enumeration.hpp`, :code:`src/onedimensional/multiplicity_enumeration.cpp`
* :code:`src/algorithms/column_generation.hpp`: the lower bound on the number of bins (:code:`column_generation_number_of_bins_lower_bound`)
* :code:`src/onedimensional/optimize.cpp`: the selection
