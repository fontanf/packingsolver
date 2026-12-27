.. _benchmarks_onedimensional_pattern_minimization:

Pattern minimization
====================

This page reports the results of the :ref:`one-dimensional <onedimensional>` solver on the pattern minimization problem: minimize the number of bins, then the number of different patterns.

Summary:

* On the 39 fiber instances of Umetani et al. (2003), with a time limit of 60 seconds, PackingSolver finds the same number of bins as Guimarães and Poldi (2026) on 36 instances, and **one bin fewer on** :code:`fiber23_5180` (141 against 142). But it uses **twice as many patterns** (441 against 214), and finds the best known solution of a single other instance.
* On 90 CUTGEN1 instances, with a time limit of 60 seconds, PackingSolver finds the same mean number of bins as Guimarães and Poldi (2026) on 14 of the 18 classes, but **1.3 to 4.3 times as many patterns**.

These results are those of the current version, in which no algorithm minimizes the number of patterns of the instances with over-production (see below).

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

The reference values are in the :code:`data/onedimensional/data_pattern_minimization_fiber.csv` file, for each fiber instance, and in the :code:`data/onedimensional/data_pattern_minimization_cutgen_classes.csv` file, for each CUTGEN1 class.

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
* **Version:** commit :code:`960b7b687` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core Ultra 5 135U, one instance at a time.

Over-production is only supported by the :ref:`column generation <internals_generic_algorithms_column_generation>`, so it is the only algorithm run on these instances. In this version, its model only contains the cost of the bins: its solutions minimize the number of bins, and their number of patterns isn't optimized. When the number of bins of its solution reaches the bound of the linear relaxation, the search stops: this happens in less than a second on 23 of the 90 CUTGEN1 instances. The bound reported only adds the cost of a single pattern to the bound of the linear relaxation: it proves the optimality of no instance.

Results
-------

The results are given for the runs :code:`2026-12-27_00-20-37` (fiber) and :code:`2026-12-27_00-59-39` (CUTGEN1).

The solutions of PackingSolver are compared with those of the exact approaches of Guimarães and Poldi (2026), which solve 33 of the 39 fiber instances to optimality, and with the best known results of the literature before them, gathered in their Table 7.

Fiber
~~~~~

For each instance, the best solution is in bold. The solutions proven optimal by Guimarães and Poldi (2026) are marked "(optimal)".

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Previous best known bins
     - Previous best known patterns
     - Guimarães and Poldi bins
     - Guimarães and Poldi patterns
     - PackingSolver bins
     - PackingSolver patterns
   * - :code:`fiber06_5180`
     - **33**
     - **5**
     - **33**
     - **5 (optimal)**
     - 33
     - 8
   * - :code:`fiber07_5180`
     - **33**
     - **3**
     - **33**
     - **3 (optimal)**
     - 33
     - 5
   * - :code:`fiber08_5180`
     - **86**
     - **4**
     - **86**
     - **4 (optimal)**
     - **86**
     - **4**
   * - :code:`fiber09_5180`
     - **53**
     - **6**
     - **53**
     - **6 (optimal)**
     - 53
     - 8
   * - :code:`fiber10_5180`
     - **69**
     - **5**
     - **69**
     - **5 (optimal)**
     - 69
     - 7
   * - :code:`fiber11_5180`
     - **67**
     - **5**
     - **67**
     - **5 (optimal)**
     - 67
     - 8
   * - :code:`fiber13a_5180`
     - 56
     - 6
     - **56**
     - **4 (optimal)**
     - 56
     - 7
   * - :code:`fiber13b_5180`
     - **28**
     - **4**
     - **28**
     - **4 (optimal)**
     - 28
     - 9
   * - :code:`fiber14_5180`
     - **47**
     - **8**
     - **47**
     - **8 (optimal)**
     - 47
     - 11
   * - :code:`fiber15_5180`
     - **57**
     - **5**
     - **57**
     - **5 (optimal)**
     - 57
     - 7
   * - :code:`fiber16_5180`
     - 82
     - 9
     - **82**
     - **8 (optimal)**
     - 82
     - 12
   * - :code:`fiber17_5180`
     - **83**
     - **7**
     - **83**
     - **7**
     - 83
     - 16
   * - :code:`fiber18_5180`
     - **96**
     - **7**
     - **96**
     - **7 (optimal)**
     - 96
     - 13
   * - :code:`fiber19_5180`
     - **133**
     - **6**
     - **133**
     - **6 (optimal)**
     - 133
     - 16
   * - :code:`fiber20_5180`
     - **32**
     - **7**
     - **32**
     - **7 (optimal)**
     - 32
     - 17
   * - :code:`fiber23_5180`
     - 142
     - 13
     - 142
     - 11
     - **141**
     - **18**
   * - :code:`fiber26_5180`
     - 190
     - 12
     - **190**
     - **8**
     - 190
     - 15
   * - :code:`fiber28a_5180`
     - 83
     - 12
     - **83**
     - **11**
     - 83
     - 18
   * - :code:`fiber28b_5180`
     - 118
     - 12
     - **117**
     - **15**
     - 117
     - 22
   * - :code:`fiber29_5180`
     - 62
     - 8
     - **62**
     - **7 (optimal)**
     - 62
     - 19
   * - :code:`fiber06_9080`
     - **19**
     - **3**
     - **19**
     - **3 (optimal)**
     - 19
     - 7
   * - :code:`fiber07_9080`
     - **19**
     - **2**
     - **19**
     - **2 (optimal)**
     - 19
     - 4
   * - :code:`fiber08_9080`
     - **48**
     - **3**
     - **48**
     - **3 (optimal)**
     - 48
     - 4
   * - :code:`fiber09_9080`
     - **29**
     - **3**
     - **29**
     - **3 (optimal)**
     - 29
     - 5
   * - :code:`fiber10_9080`
     - **39**
     - **3**
     - **39**
     - **3 (optimal)**
     - 39
     - 6
   * - :code:`fiber11_9080`
     - **38**
     - **4**
     - **38**
     - **4 (optimal)**
     - 38
     - 8
   * - :code:`fiber13a_9080`
     - **32**
     - **4**
     - **32**
     - **4 (optimal)**
     - 32
     - 8
   * - :code:`fiber13b_9080`
     - **16**
     - **3**
     - **16**
     - **3 (optimal)**
     - 16
     - 7
   * - :code:`fiber14_9080`
     - **27**
     - **3**
     - **27**
     - **3 (optimal)**
     - 27
     - 7
   * - :code:`fiber15_9080`
     - **32**
     - **4**
     - **32**
     - **4 (optimal)**
     - 32
     - 10
   * - :code:`fiber16_9080`
     - **47**
     - **5**
     - **47**
     - **5 (optimal)**
     - 47
     - 12
   * - :code:`fiber17_9080`
     - **47**
     - **4**
     - **47**
     - **4 (optimal)**
     - 47
     - 12
   * - :code:`fiber18_9080`
     - **54**
     - **5**
     - **54**
     - **5 (optimal)**
     - 54
     - 13
   * - :code:`fiber19_9080`
     - 73
     - 10
     - **73**
     - **6 (optimal)**
     - 74
     - 12
   * - :code:`fiber20_9080`
     - **19**
     - **4**
     - **19**
     - **4 (optimal)**
     - 19
     - 15
   * - :code:`fiber23_9080`
     - **80**
     - **7**
     - **80**
     - **7**
     - 80
     - 17
   * - :code:`fiber26_9080`
     - **107**
     - **5**
     - **107**
     - **5 (optimal)**
     - 107
     - 16
   * - :code:`fiber28a_9080`
     - **48**
     - **5**
     - **48**
     - **5 (optimal)**
     - 48
     - 20
   * - :code:`fiber29_9080`
     - **35**
     - **5**
     - **35**
     - **5 (optimal)**
     - 36
     - 18
   * - Total
     - 2359
     - 226
     - 2358
     - 214
     - 2359
     - 441

PackingSolver finds the same number of bins as Guimarães and Poldi (2026) on 36 instances, and one bin more on :code:`fiber19_9080` and :code:`fiber29_9080`. On :code:`fiber23_5180`, it finds a solution with 141 bins, one fewer than Guimarães and Poldi (2026) and the previous best known solution; Cui et al. (2015) also report 141 bins on this instance. On :code:`fiber28b_5180`, it finds 117 bins as Guimarães and Poldi (2026), one fewer than the previous best known solution. But its number of patterns is about twice the one of Guimarães and Poldi (2026): it only finds the optimal solution of :code:`fiber08_5180`.

CUTGEN1
~~~~~~~

The table below gives the mean numbers of bins and patterns per class of 5 instances. Guimarães and Poldi (2026) don't report the number of patterns of the classes 4, 6, 11 and 12, where the enumeration of the patterns of their approaches exceeds their limit; the classes where they solve all the instances to optimality are marked "(optimal)". Time is the mean time of PackingSolver.

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Guimarães and Poldi bins
     - Guimarães and Poldi patterns
     - PackingSolver bins
     - PackingSolver patterns
     - Time (s)
   * - 1
     - 11.40
     - 3.20 (optimal)
     - 11.40
     - 8.60
     - 60.01
   * - 2
     - 109.40
     - 4.40
     - 109.40
     - 12.80
     - 60.01
   * - 3
     - 23.20
     - 4.20 (optimal)
     - 23.60
     - 15.40
     - 60.01
   * - 4
     - 225.80
     - -
     - 226.40
     - 23.00
     - 60.01
   * - 5
     - 42.40
     - 7.20
     - 46.00
     - 31.20
     - 60.01
   * - 6
     - 420.80
     - -
     - 424.80
     - 43.80
     - 60.01
   * - 7
     - 51.20
     - 6.20 (optimal)
     - 51.20
     - 9.00
     - 24.04
   * - 8
     - 510.00
     - 6.60 (optimal)
     - 510.00
     - 9.80
     - 24.04
   * - 9
     - 100.40
     - 12.20 (optimal)
     - 100.40
     - 18.20
     - 48.08
   * - 10
     - 1000.80
     - 13.80 (optimal)
     - 1000.80
     - 19.20
     - 36.07
   * - 11
     - 175.40
     - -
     - 175.40
     - 35.80
     - 36.15
   * - 12
     - 1756.00
     - -
     - 1756.00
     - 38.40
     - 48.07
   * - 13
     - 62.80
     - 7.80 (optimal)
     - 62.80
     - 10.20
     - 28.50
   * - 14
     - 625.40
     - 8.40 (optimal)
     - 625.40
     - 10.60
     - 24.31
   * - 15
     - 125.20
     - 13.60 (optimal)
     - 125.20
     - 19.40
     - 12.03
   * - 16
     - 1251.20
     - 14.80 (optimal)
     - 1251.20
     - 20.00
     - 48.17
   * - 17
     - 221.40
     - 24.80 (optimal)
     - 221.40
     - 40.20
     - 48.20
   * - 18
     - 2213.60
     - 27.60
     - 2213.60
     - 41.00
     - 48.27

PackingSolver finds the same mean number of bins as Guimarães and Poldi (2026) on the classes 1, 2 and 7 to 18, and more bins on the classes 3 to 6, where the items are small. It uses 1.3 to 4.3 times as many patterns (from 2.7 to 4.3 on the classes 1, 2, 3 and 5).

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
