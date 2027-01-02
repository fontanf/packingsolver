.. _benchmarks_onedimensional_cutting_stock_setup_cost:

Cutting stock with setup cost
=============================

This page reports the results of the :ref:`one-dimensional <onedimensional>` solver on the one-dimensional cutting stock problem with setup cost: each bin used has a cost, and each different pattern has a setup cost.

Summary:

* On the 39 fiber instances of Umetani et al. (2003), with a time limit of 60 seconds, PackingSolver finds **the best known solution of 36 instances**, 27 of which are better than those of Cui et al. (2015), and **proves the optimality of 25 instances**. On the other 3, its cost is within 0.03 % of the best known solution. In total, with 2357 bins and 269 patterns, **its cost gap is 0.003 %**, against 0.06 % for Cui et al. (2015), with 2358 bins and 308 patterns. Cui et al. (2015) take 1.4 seconds per instance on average.
* On the 1800 CUTGEN1 instances, with a time limit of 10 seconds, PackingSolver **proves the optimality of 370 instances**, among which all the 200 instances of the classes 1 and 3. It finds **the best known solutions of the classes 1 to 7**, those of the classes 2, 4, 5 and 6 having fewer patterns than the best solutions of the literature. On the other classes, its cost is **within 0.13 % of the best known solutions**.

Problem
-------

* Problem type: :ref:`one-dimensional <onedimensional>`
* Objective: :code:`variable-sized-bin-packing-cutting-cost` (see :ref:`objectives`)
* Bins: a single bin type with an unlimited number of copies; the cost of a bin is its length, and the cost of a pattern is 100, as in Cui et al. (2015)
* Items: the demand of an item type is its minimum number of copies; over-production is allowed

The cost of a solution is :math:`L \times NB + 100 \times NP`, where :math:`L` is the stock length, :math:`NB` the number of bins and :math:`NP` the number of patterns. Martin et al. (2022) use the costs 1000 and 100, the same as those of Cui et al. (2015) on the CUTGEN1 instances, whose stock length is 1000.

Instances
---------

.. list-table::
   :header-rows: 1
   :align: center

   * - Instances
     - Number
     - Dataset
     - Benchmark
   * - Fiber
     - 39
     - :ref:`Umetani et al. (2003) <datasets_onedimensional_umetani2003_fiber>`, :code:`umetani2003_fiber_setup_cost`
     - :code:`onedimensional_setup_cost_fiber`
   * - CUTGEN1
     - 1800
     - :ref:`CUTGEN1 instances <datasets_onedimensional_umetani2006_cutgen>`, :code:`umetani2006_cutgen_setup_cost`
     - :code:`onedimensional_setup_cost_cutgen`

The reference values, and the best known solutions, are in the :code:`data/onedimensional/data_setup_cost_fiber.csv` file, for each fiber instance, and in the :code:`data/onedimensional/data_setup_cost_cutgen_classes.csv` file, for each CUTGEN1 class.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_onedimensional \
            --items data/onedimensional/umetani2003_fiber_setup_cost/fiber06_5180.txt \
            --bin-infinite-copies \
            --objective variable-sized-bin-packing-cutting-cost \
            --time-limit 60

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default).
* **Time limit:** 60 seconds per instance for the fiber instances, and 10 seconds for the CUTGEN1 instances.
* **Version:** commit :code:`595a81094` of PackingSolver (January 2027), with commit :code:`de7276f` of ColumnGenerationSolver and commit :code:`9eea53f` of MultipleChoiceKnapsackSolver.
* **Machine:** Intel Core Ultra 5 135U, one instance at a time.

Over-production is only supported by the :ref:`column generation with pattern costs <internals_generic_algorithms_column_generation_patterns>`, the :ref:`multiplicity enumeration <internals_onedimensional_multiplicity_enumeration>` and the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, so they are the only algorithms run on these instances:

* in the model of the column generation with pattern costs, a column is a pattern together with its multiplicity, the number of bins cut with it, so that the cost of the patterns is part of the model. Its limited discrepancy search, which branches on the number of copies of the patterns, finds solutions with both few bins and few patterns;
* the multiplicity enumeration considers the pairs (number of bins, number of patterns) by increasing cost, and looks for a solution with as many bins and patterns. Its first solution is optimal, and each pair proven infeasible raises the bound. It finds the optimal solutions with few patterns, and proves their optimality, but the number of pairs to consider grows quickly with the number of patterns of the optimal solution.
* the sequential value correction builds solutions pattern by pattern, each pattern being used several times; with over-production, a pattern may contain one more copy of an item type than its remaining demand divided by the number of times the pattern is used, which yields solutions with fewer patterns, at the price of a few over-produced copies.

Results
-------

The results are given for the runs :code:`master_595a81094` (fiber and CUTGEN1).

Fiber
~~~~~

The solutions of PackingSolver are compared with those of the pattern-set generation algorithm of Cui et al. (2015). Their algorithm takes 1.445 seconds per instance on average, with 4 threads on an Intel Core i7-3632QM, against a time limit of 60 seconds for PackingSolver. The bin lower bound is the one of Cui et al. (2015): the rounded-up value of the linear relaxation of the cutting stock problem. The best known solution is the solution of lowest cost among those of Cui et al. (2015) and PackingSolver; it is marked "(optimal)" when PackingSolver proves its optimality. The cost gap is the relative difference between the cost of a solution and the cost of the best known solution. For each instance, the solutions of the best known cost are in bold.

.. table::
   :align: center

   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | Instance              | Bin lower bound | Best known         | Cui et al.                        | PackingSolver                     |
   |                       |                 +------+-------------+---------+----------+--------------+---------+----------+--------------+
   |                       |                 | Bins | Patterns    | Bins    | Patterns | Cost gap (%) | Bins    | Patterns | Cost gap (%) |
   +=======================+=================+======+=============+=========+==========+==============+=========+==========+==============+
   | :code:`fiber06_5180`  | 33              | 33   | 5 (optimal) | **33**  | **5**    | 0.00         | **33**  | **5**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber07_5180`  | 33              | 33   | 4 (optimal) | **33**  | **4**    | 0.00         | **33**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber08_5180`  | 86              | 86   | 5 (optimal) | 86      | 6        | 0.02         | **86**  | **5**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber09_5180`  | 53              | 53   | 6 (optimal) | 53      | 7        | 0.04         | **53**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber10_5180`  | 69              | 69   | 6 (optimal) | 69      | 7        | 0.03         | **69**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber11_5180`  | 67              | 67   | 6 (optimal) | 67      | 7        | 0.03         | **67**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber13a_5180` | 56              | 56   | 6 (optimal) | 56      | 7        | 0.03         | **56**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber13b_5180` | 28              | 28   | 5 (optimal) | **28**  | **5**    | 0.00         | **28**  | **5**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber14_5180`  | 47              | 47   | 9           | 47      | 10       | 0.04         | **47**  | **9**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber15_5180`  | 57              | 57   | 6 (optimal) | 57      | 8        | 0.07         | **57**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber16_5180`  | 82              | 82   | 9           | 82      | 11       | 0.05         | **82**  | **9**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber17_5180`  | 83              | 83   | 7           | 83      | 8        | 0.02         | **83**  | **7**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber18_5180`  | 96              | 96   | 10          | **96**  | **10**   | 0.00         | **96**  | **10**   | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber19_5180`  | 133             | 133  | 9           | **133** | **9**    | 0.00         | **133** | **9**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber20_5180`  | 32              | 32   | 8           | **32**  | **8**    | 0.00         | **32**  | **8**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber23_5180`  | 141             | 141  | 14          | 141     | 18       | 0.05         | **141** | **14**   | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber26_5180`  | 190             | 190  | 13          | **190** | **13**   | 0.00         | 190     | 15       | 0.02         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber28a_5180` | 83              | 83   | 15          | 83      | 27       | 0.28         | **83**  | **15**   | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber28b_5180` | 117             | 117  | 17          | 118     | 13       | 0.79         | **117** | **17**   | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber29_5180`  | 62              | 62   | 11          | **62**  | **11**   | 0.00         | 62      | 12       | 0.03         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber06_9080`  | 19              | 19   | 3 (optimal) | **19**  | **3**    | 0.00         | **19**  | **3**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber07_9080`  | 19              | 19   | 2 (optimal) | 19      | 4        | 0.12         | **19**  | **2**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber08_9080`  | 48              | 48   | 4 (optimal) | **48**  | **4**    | 0.00         | **48**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber09_9080`  | 29              | 29   | 3 (optimal) | 29      | 5        | 0.08         | **29**  | **3**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber10_9080`  | 39              | 39   | 4 (optimal) | 39      | 5        | 0.03         | **39**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber11_9080`  | 38              | 38   | 4 (optimal) | 38      | 6        | 0.06         | **38**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber13a_9080` | 32              | 32   | 4 (optimal) | 32      | 5        | 0.03         | **32**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber13b_9080` | 16              | 16   | 3 (optimal) | 16      | 4        | 0.07         | **16**  | **3**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber14_9080`  | 27              | 27   | 4 (optimal) | 27      | 5        | 0.04         | **27**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber15_9080`  | 32              | 32   | 4 (optimal) | 32      | 5        | 0.03         | **32**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber16_9080`  | 47              | 47   | 5 (optimal) | 47      | 6        | 0.02         | **47**  | **5**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber17_9080`  | 47              | 47   | 5 (optimal) | 47      | 6        | 0.02         | **47**  | **5**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber18_9080`  | 54              | 54   | 6 (optimal) | 54      | 7        | 0.02         | **54**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber19_9080`  | 73              | 73   | 9           | 73      | 11       | 0.03         | **73**  | **9**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber20_9080`  | 19              | 19   | 4 (optimal) | 19      | 6        | 0.12         | **19**  | **4**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber23_9080`  | 80              | 80   | 9           | **80**  | **9**    | 0.00         | **80**  | **9**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber26_9080`  | 107             | 107  | 9           | **107** | **9**    | 0.00         | 107     | 10       | 0.01         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber28a_9080` | 48              | 48   | 6 (optimal) | 48      | 7        | 0.02         | **48**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | :code:`fiber29_9080`  | 35              | 35   | 6 (optimal) | 35      | 7        | 0.03         | **35**  | **6**    | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+
   | Total                 | 2357            | 2357 | 265         | 2358    | 308      | 0.06         | 2357    | 269      | 0.00         |
   +-----------------------+-----------------+------+-------------+---------+----------+--------------+---------+----------+--------------+

PackingSolver finds a solution of lower cost than Cui et al. (2015) on 27 instances, and of the same cost on 9. It proves the optimality of 25 instances, in at most 23 seconds. Among the 27 solutions of Cui et al. (2015) which it improves, it uses as many bins and 1 to 12 patterns fewer on 26 (12 on :code:`fiber28a_5180`), and one bin fewer and 4 patterns more on :code:`fiber28b_5180`. On the other 3 instances (:code:`fiber26_5180`, :code:`fiber29_5180` and :code:`fiber26_9080`), the solution of Cui et al. (2015) is the best known one: PackingSolver uses as many bins and one or two patterns more, and its cost gap is at most 0.03 % (:code:`fiber29_5180`). In total, the cost gap of PackingSolver is 0.003 %, against 0.06 % for Cui et al. (2015). The mean gap to the bound of PackingSolver is 0.043 % on the instances with the stock length 5180, and 0.006 % with the stock length 9080.

CUTGEN1
~~~~~~~

The table below gives the mean numbers of bins and patterns per class of 100 instances:

* Bin lower bound: the mean bin lower bound of Cui et al. (2015);
* Best known: the solutions with the lowest mean cost among PackingSolver and the best known results of the literature gathered by Guimarães and Poldi (2026), which come from Cui et al. (2015), Martin et al. (2022) and other heuristics. They are marked "(optimal)" when all the instances of the class are solved to optimality, by Martin et al. (2022) (classes 1, 3, 7 and 13) or by PackingSolver (classes 1 and 3);
* Cui et al.: the mean numbers of bins and patterns of the solutions of Cui et al. (2015), whose algorithm takes 1.14 seconds per instance on average, with 4 threads on an Intel Core i7-3632QM;
* Cost gap: the relative difference between the mean cost of the solutions of an approach and the mean cost of the best known solutions;
* Time: the mean time of PackingSolver, whose time limit is 10 seconds.

.. table::
   :align: center

   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | Class | Bin lower bound | Best known               | Cui et al.                        | PackingSolver                                |
   |       |                 +---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   |       |                 | Bins    | Patterns       | Bins    | Patterns | Cost gap (%) | Bins    | Patterns | Cost gap (%) | Time (s) |
   +=======+=================+=========+================+=========+==========+==============+=========+==========+==============+==========+
   | 1     | 11.48           | 11.48   | 2.90 (optimal) | 11.49   | 3.73     | 0.79         | 11.48   | 2.90     | 0.00         | 0.05     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 2     | 110.25          | 110.25  | 5.05           | 110.25  | 6.42     | 0.12         | 110.25  | 5.05     | 0.00         | 7.58     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 3     | 22.13           | 22.13   | 4.19 (optimal) | 22.13   | 5.42     | 0.55         | 22.13   | 4.19     | 0.00         | 0.73     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 4     | 215.93          | 215.93  | 7.86           | 215.93  | 8.84     | 0.05         | 215.93  | 7.86     | 0.00         | 10.15    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 5     | 42.95           | 42.95   | 7.57           | 42.95   | 8.01     | 0.10         | 42.95   | 7.57     | 0.00         | 8.57     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 6     | 424.68          | 424.68  | 11.93          | 424.68  | 12.98    | 0.02         | 424.68  | 11.93    | 0.00         | 10.49    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 7     | 50.24           | 50.24   | 6.32 (optimal) | 50.24   | 6.40     | 0.02         | 50.24   | 6.32     | 0.00         | 4.50     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 8     | 499.62          | 499.62  | 6.94           | 499.62  | 7.03     | 0.00         | 499.62  | 7.11     | 0.00         | 10.03    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 9     | 93.65           | 93.65   | 11.74          | 93.65   | 12.26    | 0.05         | 93.65   | 12.55    | 0.09         | 10.01    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 10    | 932.26          | 932.26  | 13.32          | 932.26  | 14.03    | 0.01         | 932.26  | 14.40    | 0.01         | 10.02    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 11    | 176.90          | 176.91  | 24.21          | 176.91  | 24.21    | 0.00         | 176.90  | 24.83    | 0.03         | 10.03    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 12    | 1763.45         | 1763.46 | 27.99          | 1763.46 | 28.06    | 0.00         | 1763.46 | 30.84    | 0.02         | 10.14    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 13    | 63.47           | 63.47   | 7.51 (optimal) | 63.47   | 7.52     | 0.00         | 63.47   | 7.52     | 0.00         | 8.64     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 14    | 632.36          | 632.36  | 8.08           | 632.36  | 8.10     | 0.00         | 632.36  | 8.16     | 0.00         | 9.63     |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 15    | 119.59          | 119.59  | 13.98          | 119.59  | 14.15    | 0.01         | 119.59  | 14.41    | 0.04         | 10.01    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 16    | 1192.00         | 1192.00 | 15.32          | 1192.00 | 15.66    | 0.00         | 1192.00 | 15.98    | 0.01         | 10.01    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 17    | 224.85          | 224.85  | 25.56          | 224.85  | 27.12    | 0.07         | 224.85  | 28.54    | 0.13         | 10.01    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+
   | 18    | 2242.59         | 2242.59 | 28.25          | 2242.59 | 30.26    | 0.01         | 2242.59 | 32.18    | 0.02         | 10.02    |
   +-------+-----------------+---------+----------------+---------+----------+--------------+---------+----------+--------------+----------+

On the classes 1 and 3, where the items are small (at most a fifth of the stock length), with few item types (10 and 20) and a low demand, PackingSolver proves the optimality of all the instances, in 0.05 and 0.73 seconds on average: its cost is the one of the best known solutions, which are optimal (Martin et al., 2022), and lower than the cost of the solutions of Cui et al. (2015). It also proves the optimality of 68 instances of the class 7, 45 of the class 2, 27 of the class 5, 21 of the class 13, 5 of the class 8 and 4 of the class 14. It reaches the mean bin lower bound on all the classes but the class 12 (one bin more over the 100 instances). On the classes 2, 4, 5 and 6, where the items are small, its solutions are the best known ones: they use fewer patterns than the best solutions of the literature (for example, 7.57 against 7.84 on the class 5). On the classes 8 to 18, its cost gap is at most 0.13 %: it uses up to 1.14 times as many patterns as the best known solutions. The cost gap of Cui et al. (2015) is 0.79 % and 0.55 % on the classes 1 and 3, and at most 0.12 % on the other classes. In the classes with a low average demand (odd classes), the cost of the patterns is a larger part of the total cost, so the cost gaps are larger.

Origin of the solutions
-----------------------

The tables below give, for each group of instances, the algorithm which found first the returned solution, and the algorithm which proved its optimality. When several algorithms find solutions of the same cost, only the first one is counted.

Fiber
~~~~~

Origin of the returned solution:

.. list-table::
   :header-rows: 1
   :align: center

   * - Instances
     - Column generation with pattern costs
     - Multiplicity enumeration
     - Sequential value correction
   * - Stock length 5180
     - 13
     - 5
     - 2
   * - Stock length 9080
     - 2
     - 16
     - 1
   * - **Total**
     - **15**
     - **21**
     - **3**

Origin of the optimality proof:

.. list-table::
   :header-rows: 1
   :align: center

   * - Instances
     - Multiplicity enumeration
     - Not proven optimal
   * - Stock length 5180
     - 9
     - 11
   * - Stock length 9080
     - 16
     - 3
   * - **Total**
     - **25**
     - **14**

As for the pattern minimization problem, the column generation with pattern costs finds most of the solutions of the instances with the stock length 5180, and the multiplicity enumeration most of those of the instances with the stock length 9080, which have fewer patterns. The multiplicity enumeration proves the optimality of all the solutions proven optimal.

CUTGEN1
~~~~~~~

Origin of the returned solution:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Column generation with pattern costs
     - Multiplicity enumeration
     - Sequential value correction
   * - 1
     - 0
     - 65
     - 35
   * - 2
     - 8
     - 40
     - 52
   * - 3
     - 0
     - 74
     - 26
   * - 4
     - 0
     - 0
     - 100
   * - 5
     - 0
     - 14
     - 86
   * - 6
     - 0
     - 0
     - 100
   * - 7
     - 73
     - 17
     - 10
   * - 8
     - 98
     - 0
     - 2
   * - 9
     - 89
     - 0
     - 11
   * - 10
     - 97
     - 0
     - 3
   * - 11
     - 90
     - 0
     - 10
   * - 12
     - 99
     - 0
     - 1
   * - 13
     - 83
     - 2
     - 15
   * - 14
     - 92
     - 0
     - 8
   * - 15
     - 95
     - 0
     - 5
   * - 16
     - 99
     - 0
     - 1
   * - 17
     - 93
     - 0
     - 7
   * - 18
     - 99
     - 0
     - 1
   * - **Total**
     - **1115**
     - **212**
     - **473**

Origin of the optimality proof:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Multiplicity enumeration
     - Column generation with pattern costs
     - Not proven optimal
   * - 1
     - 100
     - 0
     - 0
   * - 2
     - 45
     - 0
     - 55
   * - 3
     - 100
     - 0
     - 0
   * - 4
     - 0
     - 0
     - 100
   * - 5
     - 27
     - 0
     - 73
   * - 6
     - 0
     - 0
     - 100
   * - 7
     - 65
     - 3
     - 32
   * - 8
     - 4
     - 1
     - 95
   * - 9
     - 0
     - 0
     - 100
   * - 10
     - 0
     - 0
     - 100
   * - 11
     - 0
     - 0
     - 100
   * - 12
     - 0
     - 0
     - 100
   * - 13
     - 18
     - 3
     - 79
   * - 14
     - 4
     - 0
     - 96
   * - 15
     - 0
     - 0
     - 100
   * - 16
     - 0
     - 0
     - 100
   * - 17
     - 0
     - 0
     - 100
   * - 18
     - 0
     - 0
     - 100
   * - **Total**
     - **363**
     - **7**
     - **1430**

On the classes 1 to 6, where the items are small, the solutions are found by the multiplicity enumeration and by the sequential value correction: the multiplicity enumeration finds most of the solutions of the classes 1 and 3, with few item types, and the sequential value correction most of those of the classes 2, 4, 5 and 6, with a larger demand or more item types; it finds all the solutions of the classes 4 and 6. On the classes 7 to 18, where the items are larger, the column generation with pattern costs finds 73 to 99 of the 100 solutions of each class. The multiplicity enumeration proves the optimality of 363 of the 370 solutions proven optimal.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py onedimensional_setup_cost_fiber
    python3 scripts/run_benchmarks.py onedimensional_setup_cost_cutgen
    streamlit run scripts/process_benchmarks.py

References
----------

* "One-dimensional cutting stock problem to minimize the number of different patterns" (Umetani, Yagiura and Ibaraki, 2003)

  * https://doi.org/10.1016/S0377-2217(02)00239-4

* "Pattern-set generation algorithm for the one-dimensional cutting stock problem with setup cost" (Cui, Zhong and Yao, 2015)

  * https://doi.org/10.1016/j.ejor.2014.12.015

* "Pattern-based ILP models for the one-dimensional cutting stock problem with setup cost" (Martin, Yanasse and Salles-Neto, 2022)

  * https://doi.org/10.1007/s10878-022-00848-z

* "Exact approaches for the pattern minimization problem" (Guimarães and Poldi, 2026)

  * https://doi.org/10.1016/j.cie.2026.112012
