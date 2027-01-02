.. _benchmarks_onedimensional_pattern_minimization:

Pattern minimization
====================

This page reports the results of the :ref:`one-dimensional <onedimensional>` solver on the pattern minimization problem: minimize the number of bins, then the number of different patterns.

Summary:

* On the 39 fiber instances of Umetani et al. (2003), with a time limit of 60 seconds, PackingSolver finds **the same solution as Guimarães and Poldi (2026) on 33 instances**, 29 of which it proves optimal, and **one bin fewer on** :code:`fiber23_5180` (141 against 142). On the other 5 instances, it uses as many bins and one or two patterns more. In total, it uses 220 patterns against 214. Each of the two approaches of Guimarães and Poldi (2026) takes about 10 minutes per instance on average.
* On 90 CUTGEN1 instances, with a time limit of 60 seconds, PackingSolver finds the same mean number of bins as Guimarães and Poldi (2026) on all the 18 classes. It finds and proves **the optimal solutions of the classes 1, 2, 3, 5 and 7**, with **fewer patterns than Guimarães and Poldi (2026) on the classes 2 and 5**, finds the same mean number of patterns on the classes 8, 13 and 14, and uses 1.04 to 1.16 times as many patterns on the classes 9, 10 and 15 to 18, where each approach of Guimarães and Poldi (2026) takes about 10 minutes per instance on average.

Problem
-------

* Problem type: :ref:`one-dimensional <onedimensional>`
* Objective: :code:`variable-sized-bin-packing-cutting-cost` (see :ref:`objectives`), with costs which model the lexicographic objective (see :ref:`datasets_onedimensional_cutting_cost`)
* Bins: a single bin type with an unlimited number of copies
* Items: the item types with the same length are merged; the demand of an item type is its minimum number of copies; over-production is allowed

This is the problem solved by Guimarães and Poldi (2026). The pattern cost is 1, and the cost of a bin is larger than the number of patterns of any solution which isn't worse than the first fit decreasing solution: a solution with fewer bins is always better.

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
     - :ref:`Umetani et al. (2003) <datasets_onedimensional_umetani2003_fiber>`, :code:`umetani2003_fiber_pattern_minimization`
     - :code:`onedimensional_pattern_minimization_fiber`
   * - CUTGEN1
     - 90
     - :ref:`CUTGEN1 instances <datasets_onedimensional_umetani2006_cutgen>`, :code:`umetani2006_cutgen_pattern_minimization`, the first 5 instances of each class, as Guimarães and Poldi (2026)
     - :code:`onedimensional_pattern_minimization_cutgen`

The reference values, and the best known solutions, are in the :code:`data/onedimensional/data_pattern_minimization_fiber.csv` file, for each fiber instance, and in the :code:`data/onedimensional/data_pattern_minimization_cutgen_classes.csv` file, for each CUTGEN1 class.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_onedimensional \
            --items data/onedimensional/umetani2003_fiber_pattern_minimization/fiber06_5180.txt \
            --bin-infinite-copies \
            --objective variable-sized-bin-packing-cutting-cost \
            --time-limit 60

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default).
* **Time limit:** 60 seconds per instance.
* **Version:** commit :code:`595a81094` of PackingSolver (January 2027), with commit :code:`de7276f` of ColumnGenerationSolver and commit :code:`9eea53f` of MultipleChoiceKnapsackSolver.
* **Machine:** Intel Core Ultra 5 135U, one instance at a time.

Over-production is only supported by the :ref:`column generation with pattern costs <internals_generic_algorithms_column_generation_patterns>`, the :ref:`multiplicity enumeration <internals_onedimensional_multiplicity_enumeration>` and the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, so they are the only algorithms run on these instances:

* in the model of the column generation with pattern costs, a column is a pattern together with its multiplicity, the number of bins cut with it, so that the cost of the patterns is part of the model. Its limited discrepancy search, which branches on the number of copies of the patterns, finds solutions with both few bins and few patterns;
* the multiplicity enumeration considers the pairs (number of bins, number of patterns) by increasing cost, and looks for a solution with as many bins and patterns. Its first solution is optimal, and each pair proven infeasible raises the bound. It finds the optimal solutions with few patterns, and proves their optimality, but the number of pairs to consider grows quickly with the number of patterns of the optimal solution.
* the sequential value correction builds solutions pattern by pattern, each pattern being used several times; with over-production, a pattern may contain one more copy of an item type than its remaining demand divided by the number of times the pattern is used, which yields solutions with fewer patterns, at the price of a few over-produced copies.

Results
-------

The results are given for the runs :code:`master_595a81094` (fiber and CUTGEN1).

The solutions of PackingSolver are compared with those of the exact approaches of Guimarães and Poldi (2026), which solve 33 of the 39 fiber instances to optimality. They report, for each instance, the best solution of their two approaches, which use Gurobi on an Intel Core Ultra 9 185H (16 cores), with a time limit of 1200 seconds per iteration for the first one (and termination after four consecutive time limits), and of 1800 seconds for the second one. On average, their approaches take 679 and 563 seconds per fiber instance, and 814 and 551 seconds per CUTGEN1 instance for which they find a solution, against a time limit of 60 seconds for PackingSolver.

The best known solution is the best solution among those of Guimarães and Poldi (2026), PackingSolver and the best known results of the literature gathered by Guimarães and Poldi (2026), which are never better than the solutions of Guimarães and Poldi (2026) or PackingSolver. The best known solutions are marked "(optimal)" when Guimarães and Poldi (2026) or PackingSolver prove their optimality.

Fiber
~~~~~

The pattern gap of a solution is 1 if its number of bins is larger than the one of the best known solution, and otherwise the relative difference between its number of patterns and the number of patterns of the best known solution, divided by its number of patterns; it is between 0 and 1. For each instance, the solutions which are the best known solution are in bold. In the total row, the pattern gap is the mean pattern gap over the instances.

.. table::
   :align: center

   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | Instance              | Best known         | Guimarães and Poldi              | PackingSolver                    |
   |                       +------+-------------+---------+----------+-------------+---------+----------+-------------+
   |                       | Bins | Patterns    | Bins    | Patterns | Pattern gap | Bins    | Patterns | Pattern gap |
   +=======================+======+=============+=========+==========+=============+=========+==========+=============+
   | :code:`fiber06_5180`  | 33   | 5 (optimal) | **33**  | **5**    | 0.00        | **33**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber07_5180`  | 33   | 3 (optimal) | **33**  | **3**    | 0.00        | **33**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber08_5180`  | 86   | 4 (optimal) | **86**  | **4**    | 0.00        | **86**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber09_5180`  | 53   | 6 (optimal) | **53**  | **6**    | 0.00        | **53**  | **6**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber10_5180`  | 69   | 5 (optimal) | **69**  | **5**    | 0.00        | **69**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber11_5180`  | 67   | 5 (optimal) | **67**  | **5**    | 0.00        | **67**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber13a_5180` | 56   | 4 (optimal) | **56**  | **4**    | 0.00        | **56**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber13b_5180` | 28   | 4 (optimal) | **28**  | **4**    | 0.00        | **28**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber14_5180`  | 47   | 8 (optimal) | **47**  | **8**    | 0.00        | **47**  | **8**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber15_5180`  | 57   | 5 (optimal) | **57**  | **5**    | 0.00        | **57**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber16_5180`  | 82   | 8 (optimal) | **82**  | **8**    | 0.00        | 82      | 9        | 0.11        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber17_5180`  | 83   | 7           | **83**  | **7**    | 0.00        | **83**  | **7**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber18_5180`  | 96   | 7 (optimal) | **96**  | **7**    | 0.00        | **96**  | **7**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber19_5180`  | 133  | 6 (optimal) | **133** | **6**    | 0.00        | 133     | 7        | 0.14        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber20_5180`  | 32   | 7 (optimal) | **32**  | **7**    | 0.00        | **32**  | **7**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber23_5180`  | 141  | 11          | 142     | 11       | 1.00        | **141** | **11**   | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber26_5180`  | 190  | 8           | **190** | **8**    | 0.00        | 190     | 10       | 0.20        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber28a_5180` | 83   | 11          | **83**  | **11**   | 0.00        | 83      | 12       | 0.08        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber28b_5180` | 117  | 15          | **117** | **15**   | 0.00        | **117** | **15**   | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber29_5180`  | 62   | 7 (optimal) | **62**  | **7**    | 0.00        | **62**  | **7**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber06_9080`  | 19   | 3 (optimal) | **19**  | **3**    | 0.00        | **19**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber07_9080`  | 19   | 2 (optimal) | **19**  | **2**    | 0.00        | **19**  | **2**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber08_9080`  | 48   | 3 (optimal) | **48**  | **3**    | 0.00        | **48**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber09_9080`  | 29   | 3 (optimal) | **29**  | **3**    | 0.00        | **29**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber10_9080`  | 39   | 3 (optimal) | **39**  | **3**    | 0.00        | **39**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber11_9080`  | 38   | 4 (optimal) | **38**  | **4**    | 0.00        | **38**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber13a_9080` | 32   | 4 (optimal) | **32**  | **4**    | 0.00        | **32**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber13b_9080` | 16   | 3 (optimal) | **16**  | **3**    | 0.00        | **16**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber14_9080`  | 27   | 3 (optimal) | **27**  | **3**    | 0.00        | **27**  | **3**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber15_9080`  | 32   | 4 (optimal) | **32**  | **4**    | 0.00        | **32**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber16_9080`  | 47   | 5 (optimal) | **47**  | **5**    | 0.00        | **47**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber17_9080`  | 47   | 4 (optimal) | **47**  | **4**    | 0.00        | **47**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber18_9080`  | 54   | 5 (optimal) | **54**  | **5**    | 0.00        | **54**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber19_9080`  | 73   | 6 (optimal) | **73**  | **6**    | 0.00        | **73**  | **6**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber20_9080`  | 19   | 4 (optimal) | **19**  | **4**    | 0.00        | **19**  | **4**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber23_9080`  | 80   | 7           | **80**  | **7**    | 0.00        | 80      | 8        | 0.12        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber26_9080`  | 107  | 5 (optimal) | **107** | **5**    | 0.00        | **107** | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber28a_9080` | 48   | 5 (optimal) | **48**  | **5**    | 0.00        | **48**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | :code:`fiber29_9080`  | 35   | 5 (optimal) | **35**  | **5**    | 0.00        | **35**  | **5**    | 0.00        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+
   | Total                 | 2357 | 214         | 2358    | 214      | 0.03        | 2357    | 220      | 0.02        |
   +-----------------------+------+-------------+---------+----------+-------------+---------+----------+-------------+

PackingSolver finds the same solution as Guimarães and Poldi (2026) on 33 instances. It proves the optimality of 29 of them, whose optimal solutions have at most 7 patterns, 22 in less than 2 seconds and all in at most 33 seconds. On :code:`fiber23_5180`, it finds the best known solution, with 141 bins, one fewer than Guimarães and Poldi (2026); Cui et al. (2015) also report 141 bins on this instance. On the other 5 instances, it finds the same number of bins as Guimarães and Poldi (2026), and one or two patterns more, with a pattern gap of 0.08 to 0.20. Its mean pattern gap is 0.02, against 0.03 for Guimarães and Poldi (2026), whose pattern gap is 1 on :code:`fiber23_5180`.

CUTGEN1
~~~~~~~

The table below gives the mean numbers of bins and patterns per class of 5 instances. Guimarães and Poldi (2026) don't report the number of patterns of the classes 4, 6, 11 and 12, where the enumeration of the patterns of their approaches exceeds their limit; for these classes, the best known solutions are those of PackingSolver. The best known solutions are marked "(optimal)" when Guimarães and Poldi (2026) or PackingSolver solve all the instances of the class to optimality. The pattern gap is computed from the mean numbers of bins and patterns of the class. Time is the mean time of PackingSolver.

.. table::
   :align: center

   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | Class | Best known                | Guimarães and Poldi              | PackingSolver                               |
   |       +---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   |       | Bins    | Patterns        | Bins    | Patterns | Pattern gap | Bins    | Patterns | Pattern gap | Time (s) |
   +=======+=========+=================+=========+==========+=============+=========+==========+=============+==========+
   | 1     | 11.40   | 3.20 (optimal)  | 11.40   | 3.20     | 0.00        | 11.40   | 3.20     | 0.00        | 0.03     |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 2     | 109.40  | 4.20 (optimal)  | 109.40  | 4.40     | 0.05        | 109.40  | 4.20     | 0.00        | 22.07    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 3     | 23.20   | 4.20 (optimal)  | 23.20   | 4.20     | 0.00        | 23.20   | 4.20     | 0.00        | 0.83     |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 4     | 225.80  | 10.00           | 225.80  | -        | -           | 225.80  | 10.00    | 0.00        | 60.08    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 5     | 42.40   | 6.60 (optimal)  | 42.40   | 7.20     | 0.08        | 42.40   | 6.60     | 0.00        | 29.49    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 6     | 420.80  | 15.40           | 420.80  | -        | -           | 420.80  | 15.40    | 0.00        | 60.10    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 7     | 51.20   | 6.20 (optimal)  | 51.20   | 6.20     | 0.00        | 51.20   | 6.20     | 0.00        | 4.18     |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 8     | 510.00  | 6.60 (optimal)  | 510.00  | 6.60     | 0.00        | 510.00  | 6.60     | 0.00        | 49.01    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 9     | 100.40  | 12.20 (optimal) | 100.40  | 12.20    | 0.00        | 100.40  | 12.80    | 0.05        | 60.03    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 10    | 1000.80 | 13.80 (optimal) | 1000.80 | 13.80    | 0.00        | 1000.80 | 14.60    | 0.05        | 60.03    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 11    | 175.40  | 25.00           | 175.40  | -        | -           | 175.40  | 25.00    | 0.00        | 60.02    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 12    | 1756.00 | 30.00           | 1756.00 | -        | -           | 1756.00 | 30.00    | 0.00        | 60.22    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 13    | 62.80   | 7.80 (optimal)  | 62.80   | 7.80     | 0.00        | 62.80   | 7.80     | 0.00        | 48.81    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 14    | 625.40  | 8.40 (optimal)  | 625.40  | 8.40     | 0.00        | 625.40  | 8.40     | 0.00        | 60.04    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 15    | 125.20  | 13.60 (optimal) | 125.20  | 13.60    | 0.00        | 125.20  | 14.20    | 0.04        | 60.05    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 16    | 1251.20 | 14.80 (optimal) | 1251.20 | 14.80    | 0.00        | 1251.20 | 15.40    | 0.04        | 60.02    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 17    | 221.40  | 24.80 (optimal) | 221.40  | 24.80    | 0.00        | 221.40  | 28.80    | 0.14        | 60.03    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+
   | 18    | 2213.60 | 27.60           | 2213.60 | 27.60    | 0.00        | 2213.60 | 32.00    | 0.14        | 60.02    |
   +-------+---------+-----------------+---------+----------+-------------+---------+----------+-------------+----------+

PackingSolver finds the same mean number of bins as Guimarães and Poldi (2026) on all the classes. On the classes 1, 2, 3, 5 and 7, it finds the optimal solutions of all the instances, and proves their optimality in at most 2 seconds on the classes 1 and 3, 11 seconds on the class 7, and 49 seconds on the classes 2 and 5. On the classes 2 and 5, these optimal solutions have fewer patterns than the solutions of Guimarães and Poldi (2026): 4.2 against 4.4, and 6.6 against 7.2, while Guimarães and Poldi (2026) don't prove the optimality of all their solutions, despite their longer running times. It also proves the optimality of one instance of the classes 8 and 13. On the classes 8, 13 and 14, it finds the same mean number of patterns as Guimarães and Poldi (2026); on the classes 9, 10 and 15 to 18, it uses 1.04 to 1.16 times as many patterns (pattern gaps of 0.04 to 0.14), in 60 seconds, while each approach of Guimarães and Poldi (2026) takes about 10 minutes per instance on average. On the classes 4 and 6, for which Guimarães and Poldi (2026) don't report the number of patterns, it uses 10.0 and 15.4 patterns on average.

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
     - 15
     - 4
     - 1
   * - Stock length 9080
     - 2
     - 14
     - 3
   * - **Total**
     - **17**
     - **18**
     - **4**

Origin of the optimality proof:

.. list-table::
   :header-rows: 1
   :align: center

   * - Instances
     - Multiplicity enumeration
     - Not proven optimal
   * - Stock length 5180
     - 11
     - 9
   * - Stock length 9080
     - 18
     - 1
   * - **Total**
     - **29**
     - **10**

The three algorithms contribute: the column generation with pattern costs finds most of the solutions of the instances with the stock length 5180, which have more patterns, and the multiplicity enumeration most of those of the instances with the stock length 9080. The multiplicity enumeration proves the optimality of all the solutions proven optimal.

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
     - 1
     - 1
     - 3
   * - 2
     - 0
     - 5
     - 0
   * - 3
     - 0
     - 5
     - 0
   * - 4
     - 5
     - 0
     - 0
   * - 5
     - 0
     - 5
     - 0
   * - 6
     - 1
     - 0
     - 4
   * - 7
     - 4
     - 0
     - 1
   * - 8
     - 5
     - 0
     - 0
   * - 9
     - 5
     - 0
     - 0
   * - 10
     - 5
     - 0
     - 0
   * - 11
     - 5
     - 0
     - 0
   * - 12
     - 5
     - 0
     - 0
   * - 13
     - 4
     - 0
     - 1
   * - 14
     - 5
     - 0
     - 0
   * - 15
     - 5
     - 0
     - 0
   * - 16
     - 5
     - 0
     - 0
   * - 17
     - 5
     - 0
     - 0
   * - 18
     - 5
     - 0
     - 0
   * - **Total**
     - **65**
     - **16**
     - **9**

Origin of the optimality proof:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Multiplicity enumeration
     - Column generation with pattern costs
     - Not proven optimal
   * - 1
     - 5
     - 0
     - 0
   * - 2
     - 5
     - 0
     - 0
   * - 3
     - 5
     - 0
     - 0
   * - 4
     - 0
     - 0
     - 5
   * - 5
     - 5
     - 0
     - 0
   * - 6
     - 0
     - 0
     - 5
   * - 7
     - 4
     - 1
     - 0
   * - 8
     - 0
     - 1
     - 4
   * - 9
     - 0
     - 0
     - 5
   * - 10
     - 0
     - 0
     - 5
   * - 11
     - 0
     - 0
     - 5
   * - 12
     - 0
     - 0
     - 5
   * - 13
     - 1
     - 0
     - 4
   * - 14
     - 0
     - 0
     - 5
   * - 15
     - 0
     - 0
     - 5
   * - 16
     - 0
     - 0
     - 5
   * - 17
     - 0
     - 0
     - 5
   * - 18
     - 0
     - 0
     - 5
   * - **Total**
     - **25**
     - **2**
     - **63**

The multiplicity enumeration finds the solutions of the classes 2, 3 and 5, which have few patterns, and proves their optimality. The sequential value correction finds 4 of the 5 solutions of the class 6, whose items are small. The column generation with pattern costs finds all the solutions of the classes 4, 8 to 12 and 14 to 18, where the solutions have more patterns.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py onedimensional_pattern_minimization_fiber
    python3 scripts/run_benchmarks.py onedimensional_pattern_minimization_cutgen
    streamlit run scripts/process_benchmarks.py

References
----------

* "One-dimensional cutting stock problem to minimize the number of different patterns" (Umetani, Yagiura and Ibaraki, 2003)

  * https://doi.org/10.1016/S0377-2217(02)00239-4

* "Pattern-set generation algorithm for the one-dimensional cutting stock problem with setup cost" (Cui, Zhong and Yao, 2015)

  * https://doi.org/10.1016/j.ejor.2014.12.015

* "Exact approaches for the pattern minimization problem" (Guimarães and Poldi, 2026)

  * https://doi.org/10.1016/j.cie.2026.112012
