.. _benchmarks_rectangleguillotine_bin_packing_ur_cui2004:

Bin packing with many copies, unlimited stages, rotated items
=============================================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the 10 test problems of Cui (2004), also used by Pan (2026). They are two-dimensional guillotine bin packing problems with few item types and many copies per item type (tens of thousands of items), as in cutting stock problems.

Summary:

* **8 of the 10 instances are solved to optimality** within the time limit of 60 seconds, most of them in a few seconds.
* The solutions use **37465 sheets** in total, with a material usage between 96.78% and 99.67%.
* On the 9 instances where the data match, PackingSolver uses fewer sheets than the corner-occupying patterns of Pan (2026) on 6 instances, as many on 2, and more on 1 (instance 10, where the best known solution, also found by PackingSolver, uses 2 sheets fewer than Pan's).

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies, without trims
* Items: can be rotated, many copies per item type
* Cutting constraints: unlimited number of stages, zero cut thickness, exact cuts, first stage in any direction (:code:`--predefined UR`: **U**\ nlimited number of stages, **R**\ otated items)

Instances
---------

The 10 instances are the test problems of Table 7 of Cui (2004):

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Sheet
     - Item types
     - Items
     - Copies per item type
     - Items per sheet
   * - 1
     - 2048 × 1735
     - 5
     - 48047
     - 2075 – 16943
     - 24.8
   * - 2
     - 1511 × 1574
     - 10
     - 119652
     - 3107 – 18656
     - 16.6
   * - 3
     - 2128 × 2486
     - 9
     - 90331
     - 3265 – 15290
     - 35.8
   * - 4
     - 1834 × 1819
     - 7
     - 92474
     - 7857 – 19317
     - 26.8
   * - 5
     - 1683 × 2435
     - 15
     - 135775
     - 2751 – 16866
     - 31.2
   * - 6
     - 1660 × 1678
     - 4
     - 35089
     - 2723 – 14884
     - 17.6
   * - 7
     - 2363 × 2358
     - 16
     - 143250
     - 1274 – 19141
     - 47.9
   * - 8
     - 1836 × 2127
     - 13
     - 113450
     - 1686 – 19682
     - 35.3
   * - 9
     - 1819 × 1948
     - 14
     - 141734
     - 2594 – 17660
     - 21.1
   * - 10
     - 2363 × 2474
     - 15
     - 124184
     - 1240 – 17994
     - 40.5

The items per sheet are the number of items divided by the number of sheets of the best known solution.

The instances are in the :code:`data/rectangle/cui2004` directory, and the best known values in :code:`data/rectangle/data_bin_packing_ur_cui2004.csv`. The best known values are from PackingSolver.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_rectangleguillotine \
            --items data/rectangle/cui2004/1_items.csv \
            --bins data/rectangle/cui2004/1_bins.csv \
            --bin-infinite-copies \
            --objective bin-packing \
            --predefined UR \
            --cut-type exact \
            --first-stage-orientation any \
            --time-limit 60

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default). The solver stops as soon as the best solution is proven optimal.
* **Time limit:** 60 seconds per instance.
* **Version:** commit :code:`c289c6f52` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

The item types have many copies and many items fit in a sheet. With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs:

* the trivial bound (the area of the items divided by the area of a sheet);
* the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, which builds solutions;
* the :ref:`column generation <internals_generic_algorithms_column_generation>`, whose root relaxation gives a bound, and whose limited discrepancy search builds solutions. Its pricing subproblems are single-bin knapsack problems with many copies, solved with the :ref:`tree search hypergraph with infinite copies <internals_rectangleguillotine_tree_search_hypergraph_infinite_copies>`.

Results
-------

The results are given for the run :code:`2026-12-22_12-58-15`.

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Best known solution
     - Solution
     - Bound
     - Material usage (%)
     - Time to best (s)
     - Time (s)
   * - 1
     - 1936
     - 1936
     - 1936
     - 98.62
     - 0.5
     - 0.5
   * - 2
     - 7227
     - 7227
     - 7227
     - 98.73
     - 1.3
     - 1.3
   * - 3
     - 2524
     - 2524
     - 2524
     - 99.42
     - 12.6
     - 12.6
   * - 4
     - 3446
     - 3446
     - 3446
     - 98.90
     - 1.1
     - 1.1
   * - 5
     - 4352
     - 4352
     - 4352
     - 99.57
     - 22.7
     - 22.7
   * - 6
     - 1998
     - 1998
     - 1998
     - 96.78
     - 0.3
     - 0.4
   * - 7
     - 2992
     - 2992
     - 2983
     - 99.67
     - 50.6
     - 60.0
   * - 8
     - 3218
     - 3218
     - 3218
     - 99.46
     - 24.3
     - 24.3
   * - 9
     - 6704
     - 6704
     - 6704
     - 99.19
     - 5.5
     - 5.5
   * - 10
     - 3058
     - 3068
     - 3049
     - 99.36
     - 49.3
     - 60.0
   * - **Total**
     - **37455**
     - **37465**
     - **37437**
     -
     -
     -

The material usage is the area of the items divided by the area of the sheets of the solution.

On the 8 instances solved to optimality, the bound is the bound of the root node of the column generation, which is equal to the optimal value, and the optimal solution is found by the column generation. On instances 7 and 10, the bound of the column generation doesn't improve the trivial bound: the gap is 9 sheets (0.3%) on instance 7 and 19 sheets (0.6%) on instance 10. On instance 10, the best known solution, 10 sheets fewer than the solution of this run, was found by PackingSolver with other parameters.

Comparison with the literature
------------------------------

PackingSolver is compared with the algorithm of Pan (2026), a heuristic which solves the linear relaxation by column generation, then rounds its solution. Its patterns are corner-occupying patterns: several identical items are arranged in rows and columns at the lower-left corner of the sheet, then the remaining region is cut horizontally or vertically into two parts, which are packed recursively. The results of Pan (2026) are from its Table 5; its algorithm takes 6.23 s per instance on average on an Intel Core i3-3220 (3.3 GHz).

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Pan (2026)
     - PackingSolver
     - Best known solution
   * - 1
     - 1936
     - 1936
     - 1936
   * - 2
     - 7229
     - **7227**
     - 7227
   * - 3
     - 2526
     - **2524**
     - 2524
   * - 4
     - 3448
     - **3446**
     - 3446
   * - 6
     - 1998
     - 1998
     - 1998
   * - 7
     - 2993
     - **2992**
     - 2992
   * - 8
     - 3221
     - **3218**
     - 3218
   * - 9
     - 6706
     - **6704**
     - 6704
   * - 10
     - **3060**
     - 3068
     - 3058
   * - **Total**
     - **33117**
     - **33113**
     - **33103**

Instance 5 is left out: Pan (2026) reports 4023 sheets with a material usage of 99.54%, but with the data of Table 7 of Cui (2004), 4023 sheets can't hold the area of the items. The data of instance 5 used by Pan (2026) thus differ from those of Cui (2004).

PackingSolver uses 1 to 3 sheets fewer than Pan (2026) on instances 2, 3, 4, 7, 8 and 9, as many on instances 1 and 6, and 8 sheets more on instance 10. Its solutions are proven optimal on all these instances except 7 and 10.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_ur_cui2004
    streamlit run scripts/process_benchmarks.py

References
----------

* "Generating optimal T-shape cutting patterns for rectangular blanks" (Cui, 2004)

  * https://doi.org/10.1243/0954405041486037

* "An optimization algorithm for large-scale 2D guillotine cutting stock problem based on corner-occupying nesting pattern" (Pan, 2026)

  * https://doi.org/10.1016/j.array.2026.101310
