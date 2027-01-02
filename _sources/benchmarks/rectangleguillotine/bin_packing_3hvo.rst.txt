.. _benchmarks_rectangleguillotine_bin_packing_3hvo:

Bin packing, three stages, homogenous strips
============================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the two-dimensional bin packing problem with three-staged guillotine cuts and homogenous strips, on instances with few copies per item type and few bins: the sets A and B of Chen et al. (2016). The instances with many copies per item type are on the page :ref:`benchmarks_rectangleguillotine_cutting_stock_3hao`.

Summary:

* With a time limit of 5 seconds, PackingSolver finds the best known solution on **49 of the 50 instances**, and proves 33 of them optimal.
* It improves the solutions of Chen et al. (2016) on 2 instances, and is worse on 1.

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies, without trims
* Items: oriented (no rotation), 1 to 10 copies per item type (5 on average for set A, 2.4 for set B)
* Cutting constraints: three stages, homogenous strips, zero cut thickness, vertical first-stage cuts (:code:`--predefined 3HVO`: **3** stages, **H**\ omogenous strips, **V**\ ertical first-stage cuts, **O**\ riented items)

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
   * - A
     - 20
     - :ref:`Alvarez-Valdés et al. (2002) <datasets_rectangle_alvarez2002>`, :code:`ATP30` to :code:`ATP49`
     - :code:`rectangleguillotine_bin_packing_3hvo_alvarez2002`
   * - B
     - 30
     - :ref:`classical constrained cutting instances <datasets_rectangle_constrained_cutting>`
     - :code:`rectangleguillotine_bin_packing_3hvo_others`

The numbers of copies of the item types are the numbers of items to pack, and the profits of the items are ignored. The solutions use 2 to 23 bins. The best known values and bounds are in the :code:`data/rectangle/data_bin_packing_3hvo_alvarez2002.csv` and :code:`data/rectangle/data_bin_packing_3hvo_others.csv` files.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_rectangleguillotine \
            --items data/rectangle/alvarez2002/ATP30 \
            --bin-infinite-copies \
            --objective bin-packing \
            --predefined 3HVO \
            --time-limit 5

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default). The algorithms are run concurrently, in threads, until the time limit is reached.
* **Time limit:** 5 seconds per instance.
* **Version:** commit :code:`417840d7d` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>`, with:

* the :ref:`column generation <internals_generic_algorithms_column_generation>`, on the instances where the item types have many copies compared to the number of items in a bin, or where few items fit in a bin;
* the :ref:`tree search <internals_rectangleguillotine_tree_search>` on the other instances.

The bounds of PackingSolver are mostly the cheap bounds (the trivial bound and the bound of the dual feasible functions).

Results
-------

The results are given for the runs :code:`master_417840d7d` of the two benchmarks.

The solutions of PackingSolver are compared with those of the sequential value correction heuristic SVC3H of Chen et al. (2016), run on a 2.53 GHz Intel Core i3. For each instance, the best of the two solutions is in bold. The times of Chen et al. (2016) are their total computation times; for PackingSolver, the time is the time at which the best solution was found.

Alvarez-Valdés et al. (2002)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. table::
   :align: center

   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | Instance      | Best known         | Chen et al. (2016) | PackingSolver                         |
   |               +----------+---------+                    +----------+---------+------------------+
   |               | Solution | Bound   |                    | Solution | Bound   | Time to best (s) |
   +===============+==========+=========+====================+==========+=========+==================+
   | :code:`ATP30` | 9        | 8       | **9**              | **9**    | 8       | 0.01             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP31` | 14       | 14      | **14**             | **14**   | 14      | 0.08             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP32` | 12       | 12      | **12**             | 13       | 12      | 0.03             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP33` | 12       | 12      | **12**             | **12**   | 12      | 1.68             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP34` | 6        | 6       | **6**              | **6**    | 6       | 0.01             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP35` | 8        | 8       | **8**              | **8**    | 7       | 0.01             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP36` | 8        | 8       | **8**              | **8**    | 8       | 0.01             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP37` | 11       | 11      | **11**             | **11**   | 11      | 0.65             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP38` | 10       | 10      | **10**             | **10**   | 10      | 2.67             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP39` | 12       | 11      | **12**             | **12**   | 11      | 0.02             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP40` | 15       | 15      | **15**             | **15**   | 15      | 0.59             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP41` | 12       | 12      | **12**             | **12**   | 11      | 0.02             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP42` | 15       | 15      | **15**             | **15**   | 15      | 0.17             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP43` | 13       | 12      | **13**             | **13**   | 12      | 0.03             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP44` | 9        | 9       | **9**              | **9**    | 9       | 0.02             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP45` | 8        | 8       | **8**              | **8**    | 8       | 0.01             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP46` | 11       | 11      | **11**             | **11**   | 11      | 0.65             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP47` | 13       | 12      | **13**             | **13**   | 12      | 0.02             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP48` | 8        | 8       | **8**              | **8**    | 8       | 0.03             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`ATP49` | 5        | 5       | **5**              | **5**    | 5       | 0.07             |
   +---------------+----------+---------+--------------------+----------+---------+------------------+
   | **Total**     | **211**  | **207** | **211**            | **212**  | **205** |                  |
   +---------------+----------+---------+--------------------+----------+---------+------------------+

PackingSolver finds the best known solution on 19 of the 20 instances, and proves 13 of them optimal. On :code:`ATP32`, it uses 13 bins, one more than the best known solution of Chen et al. (2016). The mean time of Chen et al. (2016) is 4.9 seconds; PackingSolver finds its best solutions after 0.34 seconds on average.

Classical constrained cutting instances
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. table::
   :align: center

   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | Instance                 | Best known         | Chen et al. (2016) | PackingSolver                         |
   |                          +----------+---------+                    +----------+---------+------------------+
   |                          | Solution | Bound   |                    | Solution | Bound   | Time to best (s) |
   +==========================+==========+=========+====================+==========+=========+==================+
   | :code:`hifi1997a/A1`     | 23       | 23      | **23**             | **23**   | 23      | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/A2`     | 12       | 12      | **12**             | **12**   | 10      | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/A3`     | 8        | 8       | **8**              | **8**    | 7       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/A4`     | 5        | 5       | **5**              | **5**    | 4       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/A5`     | 4        | 4       | **4**              | **4**    | 4       | 0.65             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/CHL1`    | 6        | 6       | **6**              | **6**    | 6       | 2.12             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/CHL2`    | 3        | 3       | **3**              | **3**    | 3       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/CHL5`    | 4        | 4       | **4**              | **4**    | 4       | 0.08             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/CHL6`    | 6        | 5       | **6**              | **6**    | 5       | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/CHL7`    | 6        | 6       | **6**              | **6**    | 6       | 0.02             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`fayard1998/CU1`   | 12       | 12      | **12**             | **12**   | 11      | 0.08             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`fayard1998/CU2`   | 15       | 14      | **15**             | **15**   | 13      | 0.18             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`fayard1998/CW1`   | 9        | 9       | 10                 | **9**    | 9       | 4.30             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`fayard1998/CW2`   | 12       | 12      | **12**             | **12**   | 11      | 0.18             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`fayard1998/CW3`   | 16       | 16      | **16**             | **16**   | 15      | 1.24             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl2`   | 6        | 6       | **6**              | **6**    | 6       | 0.09             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl3s`  | 3        | 3       | **3**              | **3**    | 3       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl4s`  | 2        | 2       | **2**              | **2**    | 2       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl6s`  | 5        | 5       | **5**              | **5**    | 5       | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl7s`  | 7        | 7       | **7**              | **7**    | 7       | 0.09             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl8s`  | 2        | 2       | **2**              | **2**    | 2       | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`cung2000/Hchl9`   | 10       | 10      | **10**             | **10**   | 10      | 0.13             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/HH`     | 2        | 2       | **2**              | **2**    | 2       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`oliveira1990/OF1` | 4        | 4       | **4**              | **4**    | 3       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`oliveira1990/OF2` | 4        | 4       | **4**              | **4**    | 4       | 0.00             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`tschoke1995/STS2` | 12       | 12      | **12**             | **12**   | 11      | 0.13             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`tschoke1995/STS4` | 5        | 5       | **5**              | **5**    | 5       | 0.09             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`wang1983/W`       | 23       | 23      | 24                 | **23**   | 23      | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/2`      | 2        | 2       | **2**              | **2**    | 2       | 0.01             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | :code:`hifi1997a/3`      | 23       | 23      | **23**             | **23**   | 23      | 0.08             |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+
   | **Total**                | **251**  | **249** | **253**            | **251**  | **239** |                  |
   +--------------------------+----------+---------+--------------------+----------+---------+------------------+

PackingSolver finds the best known solution on the 30 instances, and proves 20 of them optimal. It uses one bin fewer than Chen et al. (2016) on :code:`fayard1998/CW1` and :code:`wang1983/W`. Both solutions are optimal: on :code:`wang1983/W`, the bound of 24 reported by Chen et al. (2016) is larger than the solution with 23 bins, which was checked.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_3hvo_alvarez2002
    python3 scripts/run_benchmarks.py rectangleguillotine_bin_packing_3hvo_others
    streamlit run scripts/process_benchmarks.py

References
----------

* "A tabu search algorithm for large-scale guillotine (un)constrained two-dimensional cutting problems" (Alvarez-Valdés, Parajón and Tamarit, 2002)

  * https://doi.org/10.1016/S0305-0548(00)00095-2

* "Sequential value correction heuristic for the two-dimensional cutting stock problem with three-staged homogenous patterns" (Chen, Cui and Chen, 2016)

  * https://doi.org/10.1080/10556788.2015.1048860
