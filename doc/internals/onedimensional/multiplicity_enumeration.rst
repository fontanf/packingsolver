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
* each item type with a positive minimum number of copies is in some pattern, so the number of patterns is at least the total length of one copy of each of them divided by the length of the bin, rounded up.

The pairs are stored in a priority queue by increasing cost. When a pair :math:`(R, P)` is taken out of it, the pairs :math:`(R + 1, P)` and :math:`(R, P + 1)` are added, so that all the pairs above the first one are considered, in the order of their costs. The pairs with more patterns than bins are skipped, and the number of bins is at most the number of copies of the bin type and the number of items (each bin contains at least one item). If the queue gets empty without finding a solution, the instance is infeasible.

Multiplicities
--------------

For a pair :math:`(R, P)`, the vectors of multiplicities are enumerated recursively, by non-increasing multiplicities. Before solving the integer linear program of a vector, necessary conditions are checked. A pattern of multiplicity :math:`x` contains at most :math:`\lfloor q_i / x \rfloor` copies of item type :math:`i`, where :math:`q_i` is its number of copies (and as many copies as fit in the bin by length and weight).

* **Production of each item type.** For each item type :math:`i` independently, a dynamic programming over the patterns checks that some numbers of copies :math:`a_1, \ldots, a_P` of the item type in the patterns, within the bounds above, produce :math:`\sum_j x_j \, a_j` copies between its minimum and maximum numbers of copies. For example, with the multiplicities :math:`(4, 4)`, an item type with 6 copies to produce can't be produced exactly.
* **Length.** The length of a pattern of multiplicity :math:`x` is at most the largest total length of items fitting in the bin with at most :math:`\lfloor q_i / x \rfloor` copies of each item type :math:`i`, computed by a bounded subset sum (for bins of length at most :math:`10^6`; otherwise, the length of the bin is used). The length of the patterns counted with their multiplicities must be at least the length of the smallest numbers of copies which can be produced (from the dynamic programming above).
* **Small item types.** An item type with :math:`q_i < x` copies can't be in a pattern of multiplicity :math:`x`: the item types with fewer copies than the multiplicity :math:`x_{j - 1}` can only be in the patterns :math:`j, \ldots, P`, of the smallest multiplicities. The smallest numbers of copies of these item types in these patterns, to produce their minimum numbers of copies, must fit in their length.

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

There is no objective: any feasible solution gives a solution of the pair. The programs are solved with HiGHS, with a single thread. If a program is stopped by the time limit, the algorithm stops.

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
