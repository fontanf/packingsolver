.. _benchmarks_rectangleguillotine_cutting_stock_3hao:

Cutting stock, three stages, homogenous strips
==============================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the two-dimensional cutting stock problem with three-staged guillotine cuts and homogenous strips: bin packing instances with many copies per item type and many bins, the sets C and D of Chen et al. (2016). The instances with few copies per item type are on the page :ref:`benchmarks_rectangleguillotine_bin_packing_3hvo`.

Summary:

* On the 12 instances of Cintra et al. (2008), with a time limit of 5 seconds, PackingSolver finds the **best known solution on all the instances**, and **proves its optimality**. It improves the solutions of Chen et al. (2016) on 2 of them.
* On the 60 instances of Imahori et al. (2005), with a time limit of 60 seconds, PackingSolver uses **86 bins fewer** than Chen et al. (2016) in total (15788 against 15874), but **37 bins more** than the best known solutions (15751). It finds the best known solution on 41 instances, and improves it on :code:`DVY` (581 bins against 582).

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies, without trims
* Items: oriented (no rotation), up to 200 copies per item type (50 on average for set C, 84 for set D)
* Cutting constraints: three stages, homogenous strips, zero cut thickness, first-stage cuts in any direction, chosen for each bin (:code:`--predefined 3HAO`: **3** stages, **H**\ omogenous strips, **A**\ ny direction of the first-stage cuts, **O**\ riented items)

In a three-staged pattern, the first-stage cuts split the bin into segments, the second-stage cuts split each segment into strips, and the third-stage cuts split each strip into items. A strip is homogenous if all its items are copies of the same item type. So no trimming is needed: the third-stage cuts directly produce the items. These patterns are simple to cut, and some cutting machines require them (Chen et al., 2016).

Instances
---------

.. list-table::
   :header-rows: 1
   :align: center

   * - Set of Chen et al. (2016)
     - Instances
     - Dataset
     - Benchmark
   * - C
     - 12
     - :ref:`Cintra et al. (2008) <datasets_rectangle_cintra2008>`, original bin only
     - :code:`rectangleguillotine_bin_packing_3hao_cintra2008`
   * - D
     - 60
     - :ref:`Imahori et al. (2005) <datasets_rectangle_imahori2005>`
     - :code:`rectangleguillotine_bin_packing_3hao_imahori2005`

The instances have 225 to 7813 items, and the solutions use 6 to 1287 bins. The best known values are in the :code:`data/rectangle/data_bin_packing_3hao_cintra2008.csv` and :code:`data/rectangle/data_bin_packing_3hao_imahori2005.csv` files.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_rectangleguillotine \
            --items data/rectangle/imahori2005/ALX \
            --bin-infinite-copies \
            --objective bin-packing \
            --predefined 3HAO \
            --time-limit 60

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default). The algorithms are run concurrently, in threads, until the time limit is reached.
* **Time limit:** 5 seconds per instance for the instances of Cintra et al. (2008), and 60 seconds for the instances of Imahori et al. (2005).
* **Version:** commit :code:`417840d7d` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, with:

* the :ref:`column generation <internals_generic_algorithms_column_generation>`, on the instances where the item types have many copies compared to the number of items in a bin, or where few items fit in a bin;
* the :ref:`tree search <internals_rectangleguillotine_tree_search>` on the other instances.

Results
-------

The results are given for the runs :code:`master_417840d7d` of the two benchmarks.

The solutions of PackingSolver are compared with those of the sequential value correction heuristic SVC3H of Chen et al. (2016), run on a 2.53 GHz Intel Core i3. For each instance or group of instances, the best of the two solutions is in bold. The times of Chen et al. (2016) are their total computation times; for PackingSolver, the time is the time at which the best solution was found.

Cintra et al. (2008)
~~~~~~~~~~~~~~~~~~~~

.. table::
   :align: center

   +-----------------+---------------------+--------------------+----------+------------------+
   | Instance        | Best known solution | Chen et al. (2016) | PackingSolver               |
   |                 |                     |                    +----------+------------------+
   |                 |                     |                    | Solution | Time to best (s) |
   +=================+=====================+====================+==========+==================+
   | :code:`gcut1d`  | 294                 | **294**            | **294**  | 0.02             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut2d`  | 345                 | **345**            | **345**  | 0.05             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut3d`  | 332                 | **332**            | **332**  | 1.41             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut4d`  | 836                 | **836**            | **836**  | 1.18             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut5d`  | 197                 | **197**            | **197**  | 0.02             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut6d`  | 343                 | **343**            | **343**  | 0.16             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut7d`  | 591                 | **591**            | **591**  | 0.20             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut8d`  | 690                 | 697                | **690**  | 1.20             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut9d`  | 131                 | **131**            | **131**  | 0.02             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut10d` | 293                 | 295                | **293**  | 0.07             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut11d` | 330                 | **330**            | **330**  | 0.83             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | :code:`gcut12d` | 672                 | **672**            | **672**  | 2.25             |
   +-----------------+---------------------+--------------------+----------+------------------+
   | **Total**       | **5054**            | **5063**           | **5054** |                  |
   +-----------------+---------------------+--------------------+----------+------------------+

PackingSolver finds the best known solution on the 12 instances, and improves the solutions of Chen et al. (2016) on :code:`gcut8d` (690 bins against 697) and :code:`gcut10d` (293 against 295). The mean time of Chen et al. (2016) is 19.7 seconds; PackingSolver finds its best solutions after 0.62 seconds on average, at most 2.3 seconds. Its bound, given by the column generation, is equal to its solution on the 12 instances: it proves that they are optimal.

Imahori et al. (2005)
~~~~~~~~~~~~~~~~~~~~~

The table below gives the results per group of 5 instances with the same items (for example, :code:`AL*` stands for :code:`ALX`, :code:`ALY`, :code:`ALZ`, :code:`ALZZ` and :code:`ALZZZ`; see the :ref:`naming of the instances <datasets_rectangle_imahori2005>`):

* Best known, Chen et al., PackingSolver: the total numbers of bins;
* Time: the mean computation time of Chen et al. (2016);
* #Best: the number of instances where PackingSolver finds the best known solution;
* Better / worse: the numbers of instances where PackingSolver is better or worse than Chen et al. (2016);
* Time to best: the mean time at which PackingSolver finds its best solution.

.. table::
   :align: center

   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | Group       | Best known | Chen et al.           | PackingSolver                                          |
   |             |            +-----------+-----------+-----------+--------+----------------+------------------+
   |             |            | Bins      | Time (s)  | Bins      | #Best  | Better / worse | Time to best (s) |
   +=============+============+===========+===========+===========+========+================+==================+
   | :code:`AL*` | 1146       | 1162      | 164.0     | **1147**  | 4      | 2 / 0          | 24.2             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`AS*` | 122        | **122**   | 57.5      | **122**   | 5      | 0 / 0          | 0.4              |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`AV*` | 790        | 798       | 120.5     | **791**   | 4      | 3 / 1          | 12.2             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`BL*` | 2585       | 2591      | 351.4     | **2587**  | 3      | 2 / 1          | 10.2             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`BS*` | 181        | **181**   | 104.1     | 182       | 4      | 0 / 1          | 6.2              |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`BV*` | 1341       | 1360      | 253.6     | **1342**  | 4      | 3 / 0          | 9.3              |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`CL*` | 2740       | 2767      | 208.7     | **2746**  | 2      | 2 / 3          | 24.2             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`CS*` | 221        | 223       | 94.8      | **222**   | 4      | 1 / 0          | 7.9              |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`CV*` | 971        | 976       | 151.5     | **974**   | 4      | 1 / 1          | 15.7             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`DL*` | 3191       | 3210      | 169.3     | **3202**  | 1      | 1 / 3          | 31.1             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`DS*` | 266        | **267**   | 135.4     | 268       | 3      | 0 / 1          | 12.8             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | :code:`DV*` | 2197       | 2217      | 477.1     | **2205**  | 3      | 2 / 2          | 19.8             |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+
   | **Total**   | **15751**  | **15874** | **190.7** | **15788** | **41** | **17 / 13**    | **14.5**         |
   +-------------+------------+-----------+-----------+-----------+--------+----------------+------------------+

PackingSolver uses 86 bins fewer than Chen et al. (2016) in total. It is better on 17 instances and worse on 13. Its gap to the best known solutions is 0.23 % in total. It is mostly on the instances with large or variable numbers of copies: 15 of the 19 instances where PackingSolver doesn't find the best known solution are in the :code:`L` (large) and :code:`V` (variable) groups. On several of them, PackingSolver finds its best solution after 40 seconds or more (for example :code:`ALZ`, :code:`CLZ`, :code:`DLY`), so the time limit matters there. It proves the optimality of its solution on 9 instances.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_3hao_cintra2008
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_3hao_imahori2005
    streamlit run scripts/process_benchmarks.py

References
----------

* "Local Search Algorithms for the Two-Dimensional Cutting Stock Problem with a Given Number of Different Patterns" (Imahori, Yagiura, Umetani, Adachi and Ibaraki, 2005)

  * In "Metaheuristics: Progress as Real Problem Solvers", Springer

* "Algorithms for two-dimensional cutting stock and strip packing problems using dynamic programming and column generation" (Cintra, Miyazawa, Wakabayashi and Xavier, 2008)

  * https://doi.org/10.1016/j.ejor.2007.08.007

* "Sequential value correction heuristic for the two-dimensional cutting stock problem with three-staged homogenous patterns" (Chen, Cui and Chen, 2016)

  * https://doi.org/10.1080/10556788.2015.1048860
