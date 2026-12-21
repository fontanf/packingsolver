.. _benchmarks_rectangleguillotine_bin_packing_uo:

Bin packing, unlimited stages, oriented items
=============================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the two-dimensional bin packing problem with guillotine cuts and without rotation, denoted 2BP|O|G by Lodi et al. (1999) and 2BPP-G by Wang et al. (2025), on the classical instances of Berkey and Wang (1987) and Martello and Vigo (1998).

Summary:

* **496 of the 500 instances are solved to optimality** within the time limit of 30 minutes.
* The solutions use **7230 bins** in total, 2 fewer than the state-of-the-art algorithm (NE-BPC, Wang et al., 2025), which proves 488 instances optimal with a time limit of one hour.
* The 4 remaining instances are open: the best solutions found use one bin more than the best bounds.

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies, without trims
* Items: oriented (no rotation), a single copy per item type
* Cutting constraints: unlimited number of stages, zero cut thickness (:code:`--predefined UO`: **U**\ nlimited number of stages, **O**\ riented items)

Instances
---------

The benchmark contains 500 instances, divided into 10 classes. Each class contains 10 instances for each number of items: 20, 40, 60, 80 and 100.

In classes 1 to 6 (Berkey and Wang, 1987), the widths and the heights of the items are drawn uniformly in the same interval:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Bin
     - Item widths and heights
   * - 1
     - 10 × 10
     - [1, 10]
   * - 2
     - 30 × 30
     - [1, 10]
   * - 3
     - 40 × 40
     - [1, 35]
   * - 4
     - 100 × 100
     - [1, 35]
   * - 5
     - 100 × 100
     - [1, 100]
   * - 6
     - 300 × 300
     - [1, 100]

In classes 7 to 10 (Martello and Vigo, 1998), the bins are 100 × 100, and the items are of four types:

* type 1: width in [67, 100], height in [1, 50] (wide items);
* type 2: width in [1, 50], height in [67, 100] (high items);
* type 3: width in [50, 100], height in [50, 100] (large items);
* type 4: width in [1, 50], height in [1, 50] (small items).

In class 7 (resp. 8, 9, 10), about 70% of the items are of type 1 (resp. 2, 3, 4), and 10% of each of the other types.

In classes 2, 4 and 6, the bins are large compared to the items: many items fit in a bin, and the instances need few bins. In class 9, most of the items are large, and most of the bins contain a single item.

The instances are in the :code:`data/rectangle/berkey1987` and :code:`data/rectangle/martello1998` directories, and the best known values and bounds in :code:`data/rectangle/data_bin_packing_uo.csv`.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_rectangleguillotine \
            --items data/rectangle/berkey1987/Class_01.2bp_20_1 \
            --bin-infinite-copies \
            --objective bin-packing \
            --predefined UO \
            --optimization-mode exact \
            --time-limit 1800

* **Optimization mode:** :ref:`exact <optimization_modes>`. The algorithms are run concurrently, in threads, until the best solution is proven optimal or the time limit is reached.
* **Time limit:** 1800 seconds per instance. The time limit isn't enforced precisely: the solver stopped after 2004 seconds on :code:`Class_06.2bp_40_6`.
* **Version:** commit :code:`70947ba40` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs:

* the reduction of the instance, then the trivial bound (the area of the items divided by the area of a bin), the bound of the one-dimensional relaxation and the bound of the :ref:`dual feasible functions <internals_rectangle_dual_feasible_functions>`;
* the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, which builds solutions;
* the :ref:`column generation <internals_generic_algorithms_column_generation>`, used through the :ref:`sequential feasibility <internals_generic_algorithms_sequential_feasibility>` scheme: starting from the best bound, it tries to find a solution with :math:`k` bins and, if its relaxation is infeasible, proves the bound :math:`k + 1`.

Results
-------

The results are given for the run :code:`2026-12-21_14-40-01`.

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Optimal
     - Sum of solutions
     - Sum of bounds
     - Mean time (s)
     - Max time (s)
   * - 1
     - 50
     - 997
     - 997
     - 0.3
     - 2
   * - 2
     - 50
     - 124
     - 124
     - 1.1
     - 1
   * - 3
     - 50
     - 697
     - 697
     - 14.6
     - 177
   * - 4
     - 49
     - 120
     - 119
     - 47.5
     - 1800
   * - 5
     - 50
     - 893
     - 893
     - 6.7
     - 80
   * - 6
     - 48
     - 110
     - 108
     - 76.9
     - 2004
   * - 7
     - 50
     - 825
     - 825
     - 3.5
     - 67
   * - 8
     - 50
     - 833
     - 833
     - 6.5
     - 244
   * - 9
     - 50
     - 2130
     - 2130
     - 0.2
     - 1
   * - 10
     - 49
     - 501
     - 500
     - 106.5
     - 1800
   * - **Total**
     - **496**
     - **7230**
     - **7226**
     - **26.4**
     - **2004**

Most instances are solved quickly:

.. list-table::
   :header-rows: 1
   :align: center

   * - Time to prove optimality
     - < 1 s
     - < 10 s
     - < 60 s
     - < 600 s
     - < 1800 s
   * - Number of instances
     - 311
     - 449
     - 481
     - 493
     - 496

The longest instance solved to optimality is :code:`Class_10.2bp_100_2`, solved in 1106 seconds.

Unsolved instances
------------------

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Bound
     - Solution
   * - :code:`berkey1987/Class_04.2bp_80_9`
     - 3
     - 4
   * - :code:`berkey1987/Class_06.2bp_40_2`
     - 1
     - 2
   * - :code:`berkey1987/Class_06.2bp_40_6`
     - 1
     - 2
   * - :code:`martello1998/Class_10.2bp_80_2`
     - 10
     - 11

For all of them, the bound is the trivial bound, and the solution, found by the sequential value correction, is the best known solution.

The bound 1 of :code:`Class_06.2bp_40_2` and :code:`Class_06.2bp_40_6` means that the area of the items is smaller than the area of a bin: the difficulty is to prove that the items can't be cut from a single bin, which is a guillotine feasibility problem with 40 items. Neither the column generation, nor the cheap bounds of the 1-bin problem prove it.

Comparison with the literature
------------------------------

PackingSolver is compared with the state-of-the-art algorithm for this problem, the numerically exact branch-and-price-and-cut algorithm NE-BPC of Wang et al. (2025), run with a single thread (for CPLEX) and a time limit of one hour on an Intel Core i5-10400F.

The table below reports, for each class:

* #Best: the number of instances where the solution is the best known solution;
* Bins: the total number of bins of the solutions;
* #Opt: the number of instances proven optimal;
* Bound: the sum of the bounds.

The numbers of bins and of instances proven optimal of NE-BPC are from Table 4 of Wang et al. (2025). Its solutions and bounds per instance or per class aren't reported: its numbers of best known solutions and its bounds are deduced from its results per class and from its totals per number of items (Table EC.5 of Wang et al., 2025).

+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| Class     | NE-BPC                                                       | PackingSolver                           |
|           +-------------------+----------+---------+---------------------+---------+----------+---------+----------+
|           | #Best             | Bins     | #Opt    | Bound               | #Best   | Bins     | #Opt    | Bound    |
+===========+===================+==========+=========+=====================+=========+==========+=========+==========+
| 1         | 50                | 997      | 50      | 997                 | 50      | 997      | 50      | 997      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 2         | 50                | 124      | 50      | 124                 | 50      | 124      | 50      | 124      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 3         | 50                | 697      | 50      | 697                 | 50      | 697      | 50      | 697      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 4         | 50                | 120      | 49      | 119                 | 50      | 120      | 49      | 119      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 5         | 50                | 893      | 50      | 893                 | 50      | 893      | 50      | 893      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 6         | 50                | 110      | 48      | 108                 | 50      | 110      | 48      | 108      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 7         | 50                | 825      | 50      | 825                 | 50      | 825      | 50      | 825      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 8         | 50                | 833      | 50      | 833                 | 50      | 833      | 50      | 833      |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 9         | 50                | 2130     | 50      | 2130                | 50      | 2130     | 50      | 2130     |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| 10        | 48 [#nebpc_best]_ | 503      | 41      | 494 [#nebpc_bound]_ | **50**  | **501**  | **49**  | **500**  |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
| **Total** | **498**           | **7232** | **488** | **7220**            | **500** | **7230** | **496** | **7226** |
+-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+

.. [#nebpc_best] Wang et al. (2025) don't report the solutions of NE-BPC per instance. In classes 1 to 9, its total number of bins equals the sum of the best known solution values, so all its solutions are best known solutions. In class 10, its total is 2 bins more than the sum of the best known solution values. Table EC.5 of Wang et al. (2025), which gives the total number of bins for each number of items, shows that NE-BPC uses one bin more than the best known solutions on the instances with 80 items and one bin more on the instances with 100 items. So 2 instances of class 10 are not solved to the best known solution value.

.. [#nebpc_bound] In a class where NE-BPC proves all the instances optimal, the sum of its bounds equals its total number of bins. Otherwise, the bound of each instance not proven optimal is at most its number of bins minus 1, so the sum of the bounds is at most the total number of bins minus the number of instances not proven optimal: 119 for class 4, 108 for class 6 and 494 for class 10. The sum of these values over all the classes is 7220, which is the total of the bounds of NE-BPC given in Table EC.5 of Wang et al. (2025). So all these values are reached.

PackingSolver uses 2 bins fewer than NE-BPC in class 10 and the same number of bins in the other classes. It proves 8 more instances optimal, all in class 10, and the sum of its bounds is larger by 6 bins, all in class 10.

Contribution of the column generation
-------------------------------------

The column generation is run on the 472 instances which are not solved by the reduction. The tables below give, for each instance, the algorithm which found first the final bound and the final solution. When several algorithms find the same value, only the first one is counted.

Origin of the optimal bound:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Reduction
     - Trivial bound
     - Dual feasible functions
     - One-dimensional relaxation
     - Column generation
     - Not found (open)
   * - 1
     - 
     - 20
     - 25
     - 1
     - 4
     - 
   * - 2
     - 
     - 50
     - 
     - 
     - 
     - 
   * - 3
     - 1
     - 11
     - 26
     - 
     - 12
     - 
   * - 4
     - 
     - 49
     - 
     - 
     - 
     - 1
   * - 5
     - 
     - 6
     - 27
     - 2
     - 15
     - 
   * - 6
     - 
     - 48
     - 
     - 
     - 
     - 2
   * - 7
     - 
     - 11
     - 34
     - 
     - 5
     - 
   * - 8
     - 
     - 13
     - 30
     - 
     - 7
     - 
   * - 9
     - 27
     - 
     - 9
     - 14
     - 
     - 
   * - 10
     - 
     - 30
     - 6
     - 
     - 13
     - 1
   * - **Total**
     - **28**
     - **238**
     - **157**
     - **17**
     - **56**
     - **4**

Origin of the optimal solution:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Reduction
     - Sequential value correction
     - Column generation
     - Not proven optimal (open)
   * - 1
     - 
     - 48
     - 2
     - 
   * - 2
     - 
     - 50
     - 
     - 
   * - 3
     - 1
     - 39
     - 10
     - 
   * - 4
     - 
     - 49
     - 
     - 1
   * - 5
     - 
     - 42
     - 8
     - 
   * - 6
     - 
     - 48
     - 
     - 2
   * - 7
     - 
     - 44
     - 6
     - 
   * - 8
     - 
     - 47
     - 3
     - 
   * - 9
     - 27
     - 15
     - 8
     - 
   * - 10
     - 
     - 42
     - 7
     - 1
   * - **Total**
     - **28**
     - **424**
     - **44**
     - **4**

So:

* the cheap bounds are enough to find the optimal bound on 440 instances; then the column generation is required to find the optimal bound on **56** more instances; on the 4 open instances, neither improves the trivial bound;
* the reduction solves 28 instances; the sequential value correction finds the optimal solution first on 424 more instances; then the column generation finds it first on **44** more instances; on the 4 open instances, the best solution is found by the sequential value correction.

The 56 instances whose bound comes from the column generation are mostly in classes 3, 5 and 10 (12, 15 and 13 instances). The 44 instances whose solution comes from the column generation are in the same classes (10, 8 and 7 instances), in classes 1, 7 and 8, and in class 9 (8 instances), where most bins contain a single item. They are mostly large instances: 27 of them have 80 or 100 items. Neither the bound nor the solution comes from the column generation on classes 2, 4 and 6, where many items fit in a bin.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_uo
    streamlit run scripts/process_benchmarks.py

References
----------

* "Two-Dimensional Finite Bin-Packing Algorithms" (Berkey and Wang, 1987)

  * https://doi.org/10.1057/jors.1987.70

* "Exact Solution of the Two-Dimensional Finite Bin Packing Problem" (Martello and Vigo, 1998)

  * https://doi.org/10.1287/mnsc.44.3.388

* "Heuristic and Metaheuristic Approaches for a Class of Two-Dimensional Bin Packing Problems" (Lodi, Martello and Vigo, 1999)

  * https://doi.org/10.1287/ijoc.11.4.345

* "A Highly Efficient Numerically Exact Algorithm for Two-Dimensional Bin-Packing Problems" (Wang, Baldacci, Furini, Wei and Liu, 2025)

  * https://doi.org/10.2139/ssrn.5515822
