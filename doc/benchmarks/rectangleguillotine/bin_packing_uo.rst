.. _benchmarks_rectangleguillotine_bin_packing_uo:

Bin packing, unlimited stages, oriented items
=============================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the two-dimensional bin packing problem with guillotine cuts and without rotation, denoted 2BP|O|G by Lodi et al. (1999) and 2BPP-G by Wang et al. (2025), on the classical instances of Berkey and Wang (1987) and Martello and Vigo (1998).

Summary:

* **497 of the 500 instances are solved to optimality** within the time limit of 30 minutes.
* The solutions use **7230 bins** in total, 2 fewer than the state-of-the-art algorithm (NE-BPC, Wang et al., 2025), which proves 488 instances optimal with a time limit of one hour.
* The 3 remaining instances are open: the best solutions found use one bin more than the best bounds.

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies, without trims
* Items: oriented (no rotation), a single copy per item type
* Cutting constraints: unlimited number of stages, zero cut thickness (:code:`--predefined UO`: **U**\ nlimited number of stages, **O**\ riented items)

Instances
---------

The benchmark uses the 500 instances of :ref:`Berkey and Wang (1987) and Martello and Vigo (1998) <datasets_rectangle_berkey1987_martello1998>`, divided into 10 classes of 50 instances. The best known values and bounds are in :code:`data/rectangle/data_bin_packing_uo.csv`.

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
* **Time limit:** 1800 seconds per instance.
* **Version:** commit :code:`417840d7d` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs:

* the reduction of the instance, then the trivial bound (the area of the items divided by the area of a bin), the bound of the one-dimensional relaxation and the bound of the :ref:`dual feasible functions <internals_rectangle_dual_feasible_functions>`;
* the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, which builds solutions;
* when the bound is 1 after the cheap bounds, the single bin feasibility: the :code:`feasibility` problem with a single bin, whose solution is a solution with a single bin, and whose infeasibility proves the bound 2;
* the :ref:`column generation <internals_generic_algorithms_column_generation>`, used through the :ref:`sequential feasibility <internals_generic_algorithms_sequential_feasibility>` scheme: starting from the best bound, it tries to find a solution with :math:`k` bins and, if its relaxation is infeasible, proves the bound :math:`k + 1`.

Results
-------

The results are given for the run :code:`master_417840d7d`.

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
     - 0.6
     - 6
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
     - 11.3
     - 95
   * - 4
     - 49
     - 120
     - 119
     - 45.4
     - 1800
   * - 5
     - 50
     - 893
     - 893
     - 6.0
     - 57
   * - 6
     - 49
     - 110
     - 109
     - 37.0
     - 1800
   * - 7
     - 50
     - 825
     - 825
     - 3.7
     - 37
   * - 8
     - 50
     - 833
     - 833
     - 7.5
     - 226
   * - 9
     - 50
     - 2130
     - 2130
     - 0.2
     - 0
   * - 10
     - 49
     - 501
     - 500
     - 69.3
     - 1800
   * - **Total**
     - **497**
     - **7230**
     - **7227**
     - **18.2**
     - **1800**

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
     - 294
     - 449
     - 487
     - 497
     - 497

The longest instance solved to optimality is :code:`Class_04.2bp_60_4`, solved in 418 seconds.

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
   * - :code:`berkey1987/Class_06.2bp_40_6`
     - 1
     - 2
   * - :code:`martello1998/Class_10.2bp_80_2`
     - 10
     - 11

For all of them, the bound is the trivial bound, and the solution, found by the sequential value correction, is the best known solution.

The bound 1 of :code:`Class_06.2bp_40_6` means that the area of the items is smaller than the area of a bin: the difficulty is to prove that the items can't be cut from a single bin, which is a guillotine feasibility problem with 40 items. The single bin feasibility doesn't prove it within the time limit. On :code:`Class_06.2bp_40_2`, the other instance of class 6 with 40 items and the bound 1, it proves it in 4 seconds, which solves the instance.

Comparison with the literature
------------------------------

PackingSolver is compared with the state-of-the-art algorithm for this problem, the numerically exact branch-and-price-and-cut algorithm NE-BPC of Wang et al. (2025), run with a single thread (for CPLEX) and a time limit of one hour on an Intel Core i5-10400F.

The table below reports, for each class:

* #Best: the number of instances where the solution is the best known solution;
* Bins: the total number of bins of the solutions;
* #Opt: the number of instances proven optimal;
* Bound: the sum of the bounds.

The numbers of bins and of instances proven optimal of NE-BPC are from Table 4 of Wang et al. (2025). Its solutions and bounds per instance or per class aren't reported: its numbers of best known solutions and its bounds are deduced from its results per class and from its totals per number of items (Table EC.5 of Wang et al., 2025).

.. table::
   :align: center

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
   | 6         | 50                | 110      | 48      | 108                 | 50      | 110      | **49**  | **109**  |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   | 7         | 50                | 825      | 50      | 825                 | 50      | 825      | 50      | 825      |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   | 8         | 50                | 833      | 50      | 833                 | 50      | 833      | 50      | 833      |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   | 9         | 50                | 2130     | 50      | 2130                | 50      | 2130     | 50      | 2130     |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   | 10        | 48 [#nebpc_best]_ | 503      | 41      | 494 [#nebpc_bound]_ | **50**  | **501**  | **49**  | **500**  |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   | **Total** | **498**           | **7232** | **488** | **7220**            | **500** | **7230** | **497** | **7227** |
   +-----------+-------------------+----------+---------+---------------------+---------+----------+---------+----------+
   
.. [#nebpc_best] Wang et al. (2025) don't report the solutions of NE-BPC per instance. In classes 1 to 9, its total number of bins equals the sum of the best known solution values, so all its solutions are best known solutions. In class 10, its total is 2 bins more than the sum of the best known solution values. Table EC.5 of Wang et al. (2025), which gives the total number of bins for each number of items, shows that NE-BPC uses one bin more than the best known solutions on the instances with 80 items and one bin more on the instances with 100 items. So 2 instances of class 10 are not solved to the best known solution value.

.. [#nebpc_bound] In a class where NE-BPC proves all the instances optimal, the sum of its bounds equals its total number of bins. Otherwise, the bound of each instance not proven optimal is at most its number of bins minus 1, so the sum of the bounds is at most the total number of bins minus the number of instances not proven optimal: 119 for class 4, 108 for class 6 and 494 for class 10. The sum of these values over all the classes is 7220, which is the total of the bounds of NE-BPC given in Table EC.5 of Wang et al. (2025). So all these values are reached.

PackingSolver uses 2 bins fewer than NE-BPC in class 10 and the same number of bins in the other classes. It proves 9 more instances optimal, 8 in class 10 and 1 in class 6, and the sum of its bounds is larger by 7 bins, 6 in class 10 and 1 in class 6.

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
     - Single bin feasibility
     - Not found (open)
   * - 1
     - 0
     - 20
     - 25
     - 1
     - 4
     - 0
     - 0
   * - 2
     - 0
     - 50
     - 0
     - 0
     - 0
     - 0
     - 0
   * - 3
     - 1
     - 11
     - 26
     - 0
     - 12
     - 0
     - 0
   * - 4
     - 0
     - 49
     - 0
     - 0
     - 0
     - 0
     - 1
   * - 5
     - 0
     - 6
     - 27
     - 2
     - 15
     - 0
     - 0
   * - 6
     - 0
     - 48
     - 0
     - 0
     - 0
     - 1
     - 1
   * - 7
     - 0
     - 11
     - 34
     - 0
     - 5
     - 0
     - 0
   * - 8
     - 0
     - 13
     - 30
     - 0
     - 7
     - 0
     - 0
   * - 9
     - 27
     - 0
     - 9
     - 14
     - 0
     - 0
     - 0
   * - 10
     - 0
     - 30
     - 6
     - 0
     - 13
     - 0
     - 1
   * - **Total**
     - **28**
     - **238**
     - **157**
     - **17**
     - **56**
     - **1**
     - **3**

Origin of the optimal solution:

.. list-table::
   :header-rows: 1
   :align: center

   * - Class
     - Reduction
     - Sequential value correction
     - Single bin feasibility
     - Column generation
     - Not proven optimal (open)
   * - 1
     - 0
     - 48
     - 0
     - 2
     - 0
   * - 2
     - 0
     - 47
     - 3
     - 0
     - 0
   * - 3
     - 1
     - 38
     - 0
     - 11
     - 0
   * - 4
     - 0
     - 41
     - 8
     - 0
     - 1
   * - 5
     - 0
     - 42
     - 0
     - 8
     - 0
   * - 6
     - 0
     - 44
     - 5
     - 0
     - 1
   * - 7
     - 0
     - 43
     - 0
     - 7
     - 0
   * - 8
     - 0
     - 48
     - 0
     - 2
     - 0
   * - 9
     - 27
     - 21
     - 0
     - 2
     - 0
   * - 10
     - 0
     - 44
     - 0
     - 5
     - 1
   * - **Total**
     - **28**
     - **416**
     - **16**
     - **37**
     - **3**

So:

* the cheap bounds are enough to find the optimal bound on 440 instances; then the column generation is required to find the optimal bound on **56** more instances, and the single bin feasibility on 1 more instance; on the 3 open instances, none of them improves the trivial bound;
* the reduction solves 28 instances; the sequential value correction finds the optimal solution first on 416 more instances; the single bin feasibility finds it first on 16 more instances, with a single bin; then the column generation finds it first on **37** more instances; on the 3 open instances, the best solution is found by the sequential value correction.

The 56 instances whose bound comes from the column generation are mostly in classes 3, 5 and 10 (12, 15 and 13 instances). The 37 instances whose solution comes from the column generation are mostly in the same classes (11, 8 and 5 instances) and in class 7 (7 instances). They are mostly large instances: 24 of them have 80 or 100 items. Neither the bound nor the solution comes from the column generation on classes 2, 4 and 6, where many items fit in a bin.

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
