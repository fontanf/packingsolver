.. _internals_generic_algorithms_column_generation_patterns:

Column generation with pattern costs
====================================

Objectives
----------

This algorithm solves the :code:`variable-sized-bin-packing-cutting-cost` objective, for instances whose bin types have no fixed items. It also gives a bound on the cutting cost. It is generic, but this objective is only available for the onedimensional problem type.

It supports the over-production: item types with a minimum number of copies smaller than their number of copies (:code:`copies_min` < :code:`copies`).

Principle
---------

The cost of a solution is the cost of its bins plus the pattern cost of each of its patterns, a pattern being a content of a bin cut any number of times. In the model of the :ref:`column generation <internals_generic_algorithms_column_generation>`, a column is a pattern and its variable is its number of bins: the number of patterns of a solution, the number of non-zero variables, can't be expressed linearly.

Here, as in Vanderbeck (2000), a column is a pattern together with its *multiplicity*, the number of bins cut with it. The cost of a column is the cost of its bins plus its pattern cost, which is thus paid once per column. The linear relaxation of this model is solved by column generation, and the integer solutions are found by a limited discrepancy search which branches on the number of copies of the patterns.

Model
-----

**Input**:

* bin types :math:`t = 1, \ldots, m`; for each bin type :math:`t`: a minimum :math:`l_t` and a maximum :math:`u_t` number of copies, a cost :math:`c_t` and a pattern cost :math:`s_t`
* item types :math:`i = 1, \ldots, n`; for each item type :math:`i`: a minimum :math:`q_i^{\min}` and a maximum :math:`q_i` number of copies (:math:`q_i^{\min} = q_i` without over-production)
* for each bin type :math:`t`, the set :math:`K_t` of its columns; for each column :math:`k \in K_t`, :math:`m_t^k` is its multiplicity and :math:`a_{i,t}^k` its number of copies of item type :math:`i` in a bin

**Variables**:

* :math:`z_t^k \in \mathbb{N}`: the number of times column :math:`k` of bin type :math:`t` is selected

**Objective**: minimize the cost of the bins and of the patterns

.. math::

   \min \sum_t \sum_k \left( m_t^k \, c_t + s_t \right) z_t^k

**Constraints**:

* Number of bins of each bin type, with dual variables :math:`\pi_t`

.. math::

   \forall t \qquad l_t \le \sum_k m_t^k \, z_t^k \le u_t

* Number of copies of each item type, with dual variables :math:`\pi_i`

.. math::

   \forall i \qquad q_i^{\min} \le \sum_t \sum_k m_t^k \, a_{i,t}^k \, z_t^k \le q_i

A column never contains more copies of an item type than its number of copies: :math:`m_t^k \, a_{i,t}^k \le q_i`.

The costs are divided by the largest power of two not exceeding the largest bin cost or pattern cost, for the numerical stability of the linear programs.

Pricing problem
---------------

The reduced cost of a column is

.. math::

   s_t + m_t^k \Big( c_t - \pi_t - \sum_i \pi_i \, a_{i,t}^k \Big)

For a bin type :math:`t` and a multiplicity :math:`m`, the pricing problem is thus a :code:`knapsack` instance with a single bin of type :math:`t`, where item type :math:`i` has the profit :math:`\pi_i` and at most :math:`\lfloor q_i / m \rfloor` copies (counting only the copies which aren't in the fixed columns, see the search below). It is solved with the regular algorithms of the problem type, as for the column generation.

The multiplicities with the same bounds :math:`\lfloor q_i / m \rfloor` on the copies of the item types have the same knapsack instance, so a single knapsack instance is solved for each interval of such multiplicities. For a pattern of the solution pool of this instance, the reduced cost is linear in the multiplicity, plus the dual values of the cuts, which only depend on the multiplicity: the column is created with the multiplicity of the interval which minimizes it.

The intervals are considered by increasing multiplicities. The optimal values of their knapsack instances can only decrease, since the bounds on the copies decrease, so the bound returned by the algorithms solving a knapsack instance bounds the value of the patterns of all the following intervals. An interval is skipped if this bound shows that none of its multiplicities can give a negative reduced cost.

**Bound.** As for the column generation, the bounds on the values of the knapsack instances give a bound :math:`\bar{r}` on the reduced cost of the columns, and the value of the restricted master problem plus :math:`N \bar{r}` is a bound on the value of the linear relaxation, where :math:`N` is an upper bound on the number of columns of a solution: the number of items or of bins, whichever is smaller, and, once a solution is found, the number of columns of the cost of a bin plus a pattern cost fitting in its cost.

**Number of bins.** Before the search, the linear relaxation of the cutting stock problem, minimizing the number of bins without pattern costs, is solved with the same model and the same pricing problems. Rounded up, it is a lower bound on the number of bins of a solution, used by the cuts and by the rounding of the bound below. Otherwise, the relaxation could use a fractional number of bins, below the number of bins of any solution.

Cutting planes
--------------

The linear relaxation is tightened with cuts whose coefficient on a column only depends on its multiplicity, so that the pricing problems remain knapsack instances. After each convergence of the column generation, the most violated cut of each family is added:

* *Number of patterns* (Alves, Macedo and Valério de Carvalho, 2009): for a threshold :math:`h`, the item types with :math:`q_i \le h` only appear in the columns of multiplicity at most :math:`h`, and each of them with :math:`q_i^{\min} > 0` appears in some column. So these columns contain at least one copy of each of these item types, which needs at least :math:`P_h` bins, computed from their total length: :math:`\sum_{m_t^k \le h} z_t^k \ge P_h`;
* *Number of bins* (same reference): the bins of these columns contain the minimum numbers of copies of these item types, which need at least :math:`B_h` bins: :math:`\sum_{m_t^k \le h} m_t^k \, z_t^k \ge B_h`. For the largest threshold, the lower bound on the number of bins above is used if it is larger;

and, with :math:`k` an upper bound on the number of bins of a solution better than the best solution found (from its cost and the lower bound on the number of patterns):

* *Rounding* (Vanderbeck, 2000; Alves and Valério de Carvalho, 2008): the Chvátal-Gomory rounding of :math:`\sum (m_t^k - o) \, z_t^k \le k - o \, P`, with an offset :math:`o = 0` (the number of bins) or :math:`o = 1` (the number of bins minus the number of patterns, with :math:`P` the lower bound on the number of patterns), for each factor :math:`\alpha = 2, \ldots, k - o P`:

.. math::

   \sum_t \sum_k \left( \left\lceil \frac{\alpha \, (m_t^k - o)}{k - o P} \right\rceil - 1 \right) z_t^k \le \alpha - 1

* *Frequency* (Martin, Yanasse and Salles-Neto, 2022): at most :math:`\lfloor k / h \rfloor` columns have a multiplicity at least :math:`h`.

The last two families are only satisfied by the solutions better than the best solution found when they are generated. This is enough for a bound: a relaxation which can't be better than the best solution proves it optimal.

**Rounding of the bound.** With a single bin type, the cost of a solution is :math:`c \, R + s \, P`, with :math:`R` its number of bins and :math:`P` its number of patterns, integers at least their lower bounds. The bound of the relaxation is rounded up to the smallest such cost above it.

Search
------

The integer solutions are found by the limited discrepancy search of the column generation, without its heuristics at the root node (internal diving and rounding heuristic). Fixing columns, as the column generation does, would fix a multiplicity: several columns of the relaxation may have the same pattern with different multiplicities, and the relaxation often splits the copies of a pattern between them. Instead, the search branches on the number of copies of the patterns.

At a node, for each pattern of the solution of the relaxation, :math:`x` is its number of copies in the columns which aren't fixed, summed over its multiplicities. The pattern with the largest :math:`\lfloor x \rfloor` is chosen; ties are broken by the largest fractional part of :math:`x` (or, with an option, by the smallest part of its pattern cost paid by the relaxation). If :math:`x < 1` for every pattern, the pattern with the largest :math:`x` is chosen, with 1 instead of :math:`\lfloor x \rfloor`. Then:

* branch 0 (discrepancy 0): :math:`\lfloor x \rfloor` more copies of the pattern are fixed;
* branch 1 (discrepancy 1): the pattern gets at most :math:`\lfloor x \rfloor - 1` more copies. The columns of the pattern which would exceed this number are removed from the relaxation and from the pricing.

**Extension columns.** In branch 0, if the pattern has no fixed column yet, a column of the pattern with multiplicity :math:`\lfloor x \rfloor` is fixed, which pays its pattern cost. Otherwise, its pattern cost is already paid: its *extension column*, a single copy of the pattern at the cost of a bin, gets :math:`\lfloor x \rfloor` more copies. In the subtree of a node where the pattern cost of a pattern is paid, its other columns are removed, and the pricing adds its extension column if its reduced cost is negative. Thus the relaxation can complete a fixed pattern with more copies without paying its pattern cost again. The copies of a pattern in a column and in its extension column are a single pattern of the solution.

The nodes are explored by increasing discrepancy, then by increasing sum of the distances between the numbers of copies chosen and the ones of the relaxation, as in the column generation. The nodes which can't lead to a solution better than the best one found are pruned.

**Restarts.** In the :code:`anytime` mode, the search is run with a node limit: it stops once it has explored at least 64 nodes and 4 times the maximum depth reached, so that it reaches leaves. It is then restarted with a twice larger node limit, until the best solution is proven optimal, a search explores its whole tree, or the time limit is reached. Each search starts from the columns of the previous one (except the extension columns, which are only valid in a subtree), and prunes the nodes which can't lead to a solution better than the best one found by the previous ones. In the other modes, a single search is run, with the same node limit, except in the :code:`exact` mode, where it has no node limit.

Automatic selection
-------------------

For onedimensional, it is always run for the :code:`variable-sized-bin-packing-cutting-cost` objective when it applies: it replaces the column generation, and runs alongside the other algorithms. With over-production, it is the only algorithm run, with the :ref:`multiplicity enumeration <internals_onedimensional_multiplicity_enumeration>` when it applies: the other algorithms (and the reduction of the instance) assume that every copy is packed.

It can be forced with :code:`--use-column-generation 1` (CLI) or :code:`use_column_generation` (Python). The branching on the number of copies of the patterns can be disabled with :code:`--column-generation-pattern-branching 0`, to fix columns instead, and the tie-break by the pattern cost paid can be selected with :code:`--column-generation-pattern-branching-tie-break-setup-paid 1`.

Source files
------------

* :code:`src/algorithms/column_generation_patterns.hpp`: the model, the pricing problem, the cuts, the branching and the restarts
* :code:`src/onedimensional/optimize.cpp`: the pricing algorithm and the selection
* the column generation and the limited discrepancy search are provided by the `columngenerationsolver <https://github.com/fontanf/columngenerationsolver>`_ library

References:

* "Exact algorithm for minimising the number of setups in the one-dimensional cutting stock problem" (Vanderbeck, 2000)

  * https://doi.org/10.1287/opre.48.6.915.12391

* "A branch-and-price-and-cut algorithm for the pattern minimization problem" (Alves and Valério de Carvalho, 2008)

  * https://doi.org/10.1051/ro:2008027

* "New lower bounds based on column generation and constraint programming for the pattern minimization problem" (Alves, Macedo and Valério de Carvalho, 2009)

  * https://doi.org/10.1016/j.cor.2009.01.008

* "Pattern-based ILP models for the one-dimensional cutting stock problem with setup cost" (Martin, Yanasse and Salles-Neto, 2022)

  * https://doi.org/10.1007/s10878-022-00848-z
