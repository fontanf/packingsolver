.. _benchmarks_onedimensional_cutting_stock_setup_cost:

Cutting stock with setup cost
=============================

This page reports the results of the :ref:`one-dimensional <onedimensional>` solver on the one-dimensional cutting stock problem with setup cost: each bin used has a cost, and each different pattern has a setup cost.

Summary:

* On the 39 fiber instances of Umetani et al. (2003), with a time limit of 60 seconds, PackingSolver finds **a better solution than Cui et al. (2015) on 26 instances** and the same on 9, and **proves the optimality of 25 instances**. On the other 4, its cost is at most 0.06 % higher. In total, **its cost is 0.06 % lower**, with 2357 bins and 274 patterns against 2358 and 308.
* On the 1800 CUTGEN1 instances, with a time limit of 10 seconds, PackingSolver **proves the optimality of 366 instances**, among which all the 200 instances of the classes 1 and 3. On the classes 1 to 3 and 7 to 18, its cost is **within 0.14 % of the best known solutions**, and lower on the class 2; on the classes 4, 5 and 6, it uses more bins and 1.4 to 1.8 times as many patterns, and its cost is up to 1.8 % higher.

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

The reference values are in the :code:`data/onedimensional/data_setup_cost_fiber.csv` file, for each fiber instance, and in the :code:`data/onedimensional/data_setup_cost_cutgen_classes.csv` file, for each CUTGEN1 class.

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
* **Version:** commit :code:`a2b66cb36` of PackingSolver (December 2026), with commit :code:`ddbe269` of ColumnGenerationSolver.
* **Machine:** Intel Core Ultra 5 135U, one instance at a time.

Over-production is only supported by the :ref:`column generation with pattern costs <internals_generic_algorithms_column_generation_patterns>` and the :ref:`multiplicity enumeration <internals_onedimensional_multiplicity_enumeration>`, so they are the only algorithms run on these instances:

* in the model of the column generation with pattern costs, a column is a pattern together with its multiplicity, the number of bins cut with it, so that the cost of the patterns is part of the model. Its limited discrepancy search, which branches on the number of copies of the patterns, finds solutions with both few bins and few patterns;
* the multiplicity enumeration considers the pairs (number of bins, number of patterns) by increasing cost, and looks for a solution with as many bins and patterns. Its first solution is optimal, and each pair proven infeasible raises the bound. It finds the optimal solutions with few patterns, and proves their optimality, but the number of pairs to consider grows quickly with the number of patterns of the optimal solution.

Results
-------

The results are given for the runs :code:`prefix_check_1` (fiber and CUTGEN1).

Fiber
~~~~~

The solutions of PackingSolver are compared with those of the pattern-set generation algorithm of Cui et al. (2015), which are the best known solutions of these instances. The bin lower bound is the one of Cui et al. (2015): the rounded-up value of the linear relaxation of the cutting stock problem. The cost gap is the relative difference between the cost of the solution of PackingSolver and the cost of the solution of Cui et al. (2015). For each instance, the best solution is in bold.

.. table::
   :align: center

   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | Instance              | Bin lower bound | Cui et al.         | PackingSolver                     |
   |                       |                 +---------+----------+---------+----------+--------------+
   |                       |                 | Bins    | Patterns | Bins    | Patterns | Cost gap (%) |
   +=======================+=================+=========+==========+=========+==========+==============+
   | :code:`fiber06_5180`  | 33              | **33**  | **5**    | **33**  | **5**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber07_5180`  | 33              | **33**  | **4**    | **33**  | **4**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber08_5180`  | 86              | 86      | 6        | **86**  | **5**    | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber09_5180`  | 53              | 53      | 7        | **53**  | **6**    | -0.04        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber10_5180`  | 69              | 69      | 7        | **69**  | **6**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber11_5180`  | 67              | 67      | 7        | **67**  | **6**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber13a_5180` | 56              | 56      | 7        | **56**  | **6**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber13b_5180` | 28              | **28**  | **5**    | **28**  | **5**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber14_5180`  | 47              | 47      | 10       | **47**  | **9**    | -0.04        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber15_5180`  | 57              | 57      | 8        | **57**  | **6**    | -0.07        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber16_5180`  | 82              | 82      | 11       | **82**  | **10**   | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber17_5180`  | 83              | **83**  | **8**    | **83**  | **8**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber18_5180`  | 96              | **96**  | **10**   | **96**  | **10**   | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber19_5180`  | 133             | **133** | **9**    | **133** | **9**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber20_5180`  | 32              | **32**  | **8**    | **32**  | **8**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber23_5180`  | 141             | 141     | 18       | **141** | **14**   | -0.05        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber26_5180`  | 190             | **190** | **13**   | 190     | 15       | 0.02         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber28a_5180` | 83              | 83      | 27       | **83**  | **16**   | -0.25        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber28b_5180` | 117             | 118     | 13       | **117** | **17**   | -0.78        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber29_5180`  | 62              | **62**  | **11**   | 62      | 13       | 0.06         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber06_9080`  | 19              | **19**  | **3**    | **19**  | **3**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber07_9080`  | 19              | 19      | 4        | **19**  | **2**    | -0.12        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber08_9080`  | 48              | **48**  | **4**    | **48**  | **4**    | 0.00         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber09_9080`  | 29              | 29      | 5        | **29**  | **3**    | -0.08        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber10_9080`  | 39              | 39      | 5        | **39**  | **4**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber11_9080`  | 38              | 38      | 6        | **38**  | **4**    | -0.06        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber13a_9080` | 32              | 32      | 5        | **32**  | **4**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber13b_9080` | 16              | 16      | 4        | **16**  | **3**    | -0.07        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber14_9080`  | 27              | 27      | 5        | **27**  | **4**    | -0.04        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber15_9080`  | 32              | 32      | 5        | **32**  | **4**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber16_9080`  | 47              | 47      | 6        | **47**  | **5**    | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber17_9080`  | 47              | 47      | 6        | **47**  | **5**    | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber18_9080`  | 54              | 54      | 7        | **54**  | **6**    | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber19_9080`  | 73              | 73      | 11       | **73**  | **9**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber20_9080`  | 19              | 19      | 6        | **19**  | **4**    | -0.12        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber23_9080`  | 80              | **80**  | **9**    | 80      | 10       | 0.01         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber26_9080`  | 107             | **107** | **9**    | 107     | 10       | 0.01         |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber28a_9080` | 48              | 48      | 7        | **48**  | **6**    | -0.02        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | :code:`fiber29_9080`  | 35              | 35      | 7        | **35**  | **6**    | -0.03        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+
   | Total                 | 2357            | 2358    | 308      | 2357    | 274      | -0.06        |
   +-----------------------+-----------------+---------+----------+---------+----------+--------------+

PackingSolver finds a solution of lower cost than Cui et al. (2015) on 26 instances, and of the same cost on 9. It proves the optimality of 25 instances, in at most 21 seconds. Among the 26 solutions of Cui et al. (2015) which it improves, it uses as many bins and 1 to 11 patterns fewer on 25 (11 on :code:`fiber28a_5180`), and one bin fewer and 4 patterns more on :code:`fiber28b_5180`. On the other 4 instances (:code:`fiber26_5180`, :code:`fiber29_5180`, :code:`fiber23_9080` and :code:`fiber26_9080`), it uses as many bins and one or two patterns more, and its cost is at most 0.06 % higher (:code:`fiber29_5180`). In total, its cost is 0.06 % lower than the one of Cui et al. (2015). The mean gap to the bound of PackingSolver is 0.048 % on the instances with the stock length 5180, and 0.007 % with the stock length 9080.

CUTGEN1
~~~~~~~

The table below gives the mean numbers of bins and patterns per class of 100 instances:

* Bin lower bound, Cui et al.: the mean bin lower bound and the mean numbers of bins and patterns of the solutions of Cui et al. (2015);
* Best known: the solution with the lowest mean cost among those of Cui et al. (2015), Martin et al. (2022) and the best known results gathered by Guimarães and Poldi (2026). Martin et al. (2022) solved the classes 1, 3, 7 and 13 to optimality;
* Cost gap: the relative difference between the mean cost of the solutions of PackingSolver and the mean cost of the best known solutions;
* Time: the mean time of PackingSolver.

.. table::
   :align: center

   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | Class | Bin lower bound | Cui et al.         | Best known               | PackingSolver                                |
   |       |                 +---------+----------+---------+----------------+---------+----------+--------------+----------+
   |       |                 | Bins    | Patterns | Bins    | Patterns       | Bins    | Patterns | Cost gap (%) | Time (s) |
   +=======+=================+=========+==========+=========+================+=========+==========+==============+==========+
   | 1     | 11.48           | 11.49   | 3.73     | 11.48   | 2.90 (optimal) | 11.48   | 2.90     | 0.00         | 0.07     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 2     | 110.25          | 110.25  | 6.42     | 110.25  | 6.27           | 110.27  | 5.37     | -0.06        | 7.47     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 3     | 22.13           | 22.13   | 5.42     | 22.13   | 4.19 (optimal) | 22.13   | 4.19     | 0.00         | 0.73     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 4     | 215.93          | 215.93  | 8.84     | 215.93  | 8.25           | 216.02  | 11.18    | 0.18         | 10.17    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 5     | 42.95           | 42.95   | 8.01     | 42.95   | 7.84           | 43.30   | 12.21    | 1.80         | 9.36     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 6     | 424.68          | 424.68  | 12.98    | 424.68  | 12.48          | 425.23  | 22.57    | 0.37         | 10.64    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 7     | 50.24           | 50.24   | 6.40     | 50.24   | 6.32 (optimal) | 50.24   | 6.32     | 0.00         | 4.40     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 8     | 499.62          | 499.62  | 7.03     | 499.62  | 6.94           | 499.62  | 7.12     | 0.00         | 10.01    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 9     | 93.65           | 93.65   | 12.26    | 93.65   | 11.74          | 93.65   | 12.64    | 0.09         | 10.01    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 10    | 932.26          | 932.26  | 14.03    | 932.26  | 13.32          | 932.26  | 14.48    | 0.01         | 10.02    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 11    | 176.90          | 176.91  | 24.21    | 176.91  | 24.21          | 176.90  | 25.13    | 0.05         | 10.03    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 12    | 1763.45         | 1763.46 | 28.06    | 1763.46 | 27.99          | 1763.47 | 31.20    | 0.02         | 10.15    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 13    | 63.47           | 63.47   | 7.52     | 63.47   | 7.51 (optimal) | 63.47   | 7.52     | 0.00         | 8.57     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 14    | 632.36          | 632.36  | 8.10     | 632.36  | 8.08           | 632.36  | 8.16     | 0.00         | 9.63     |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 15    | 119.59          | 119.59  | 14.15    | 119.59  | 13.98          | 119.59  | 14.46    | 0.04         | 10.01    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 16    | 1192.00         | 1192.00 | 15.66    | 1192.00 | 15.32          | 1192.00 | 16.02    | 0.01         | 10.01    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 17    | 224.85          | 224.85  | 27.12    | 224.85  | 25.56          | 224.85  | 28.66    | 0.14         | 10.01    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+
   | 18    | 2242.59         | 2242.59 | 30.26    | 2242.59 | 28.25          | 2242.59 | 32.48    | 0.02         | 10.02    |
   +-------+-----------------+---------+----------+---------+----------------+---------+----------+--------------+----------+

On the classes 1 and 3, where the items are small (at most a fifth of the stock length), with few item types (10 and 20) and a low demand, PackingSolver proves the optimality of all the instances, in 0.07 and 0.73 seconds on average: its cost is the one of the best known solutions, which are optimal (Martin et al., 2022), and lower than the cost of the solutions of Cui et al. (2015). It also proves the optimality of 70 instances of the class 7, 45 of the class 2, 23 of the class 13, 20 of the class 5, and 4 of the classes 8 and 14. On the classes 7 to 18, it reaches the mean bin lower bound on all the classes but the class 12 (2 bins more over the 100 instances), and its cost is within 0.14 % of the best known solutions: it uses up to 1.15 times as many patterns. On the class 2, its cost is 0.06 % lower than the best known solutions: it uses fewer patterns (5.37 against 6.27), and 2 bins more over the 100 instances. On the classes 4, 5 and 6, where the items are small and many patterns use the same number of bins, PackingSolver uses more bins than the bin lower bound, and 1.4 to 1.8 times as many patterns: its cost is 0.18 %, 1.80 % and 0.37 % higher than the best known solutions. In the classes with a low average demand (odd classes), the cost of the patterns is a larger part of the total cost, so the cost gaps are larger.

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
