.. _benchmarks_rectangleguillotine_variable_sized_cutting_stock_2nh:

Variable-sized cutting stock, two stages
========================================

This page reports the results of the :ref:`rectangle-guillotine <rectangleguillotine>` solver on the two-dimensional variable-sized cutting stock problem with two-staged guillotine cuts, also called the two-dimensional two-staged guillotine cutting stock problem with multiple stock sizes, on the instances of Cintra et al. (2008): a variable-sized bin packing problem, with many copies per item type (50 on average) and hundreds of bins.

Summary:

* With a time limit of 30 seconds, PackingSolver is **close to the column generation heuristic of Furini et al. (2012)**, the best algorithm of the literature on these instances: the total cost of its solutions is 0.16 % (without rotation) and 0.12 % (with rotation) above the sum of the best known bounds, against 0.17 % and 0.07 % for Furini et al. (2012). Without rotation, it is better on 6 of the 12 instances and worse on 6. With rotation, it is better on 3 and worse on 8.
* The bounds of PackingSolver are larger than the best known bounds on 12 of the 24 instances, and within 0.01 % of them on the others.

Problem
-------

* Problem type: :ref:`rectangle-guillotine <rectangleguillotine>`
* Objective: :code:`variable-sized-bin-packing`: minimize the total cost of the bins used
* Bins: three bin types with an unlimited number of copies, without trims; the cost of a bin is its area
* Items: several copies per item type; oriented (:code:`2NHO`) or with rotation allowed (:code:`2NHR`)
* Cutting constraints: two stages, with trimming, horizontal first-stage cuts, zero cut thickness

In a two-staged pattern, the first-stage cuts split the bin into strips, and the second-stage cuts split each strip into items. With trimming (non-exact cuts), an item may be shorter than its strip: a third cut separates it from the waste.

The two variants are:

* :code:`--predefined 2NHO`: **2** stages, **N**\ on-exact cuts, **H**\ orizontal first-stage cuts, **O**\ riented items;
* :code:`--predefined 2NHR`: the same, with **R**\ otation allowed.

Instances
---------

The benchmarks use the 12 instances :code:`gcut1d` to :code:`gcut12d` of :ref:`Cintra et al. (2008) <datasets_rectangle_cintra2008>`, with their three bin types. The cost of a bin is its area.

The best known values and bounds are in the :code:`data/rectangle/data_variable_sized_bin_packing_2nho_cintra2008.csv` and :code:`data/rectangle/data_variable_sized_bin_packing_2nhr_cintra2008.csv` files. The best known bounds are the bounds of Furini et al. (2012): the value of the linear relaxation of the set covering formulation, rounded up to the closest combination of bin areas.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_rectangleguillotine \
            --items data/rectangle/cintra2008/gcut1d.txt \
            --bin-infinite-copies \
            --objective variable-sized-bin-packing \
            --predefined 2NHO \
            --time-limit 30

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default). The algorithms are run concurrently, in threads, until the time limit is reached.
* **Time limit:** 30 seconds per instance.
* **Version:** commit :code:`417840d7d` of PackingSolver (December 2026), with commit :code:`77d2359` of ColumnGenerationSolver.
* **Machine:** Intel Core i5-8500 (6 cores, 3.0 GHz), one instance at a time.

With this configuration, the :ref:`algorithm selection <internals_algorithm_selection>` runs the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>` and the :ref:`column generation <internals_generic_algorithms_column_generation>`. The column generation gives the bound, and is also used as a heuristic, with a limited discrepancy search on its tree.

Results
-------

The results are given for the runs :code:`master_417840d7d` of the two benchmarks.

The solutions of PackingSolver are compared with those of the column generation heuristic of Furini et al. (2012) (their heuristic 3), run on one core of a 2.5 GHz Intel Core 2 Quad, with CPLEX 12.1 as linear and integer programming solver.

For each variant, the first table gives the gaps of the two solutions to the best known bound, in percent; for each instance, the best solution is in bold. The second table gives the computation times and the bound of PackingSolver:

* the time of Furini et al. (2012) is their total computation time; for PackingSolver, the time is the time at which the best solution was found;
* PackingSolver bound: the difference between the bound of PackingSolver and the best known bound, in percent (positive when the bound of PackingSolver is larger).

Without rotation (2NHO)
~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Best known bound
     - Furini et al. (%)
     - PackingSolver (%)
   * - :code:`gcut1d`
     - 14,823,125
     - 0.35
     - **0.33**
   * - :code:`gcut2d`
     - 16,741,250
     - 0.21
     - **0.09**
   * - :code:`gcut3d`
     - 20,150,000
     - **0.14**
     - 0.19
   * - :code:`gcut4d`
     - 46,523,750
     - **0.09**
     - 0.13
   * - :code:`gcut5d`
     - 41,667,500
     - **0.09**
     - 0.11
   * - :code:`gcut6d`
     - 77,622,500
     - 0.24
     - **0.02**
   * - :code:`gcut7d`
     - 123,947,500
     - 0.18
     - **0.04**
   * - :code:`gcut8d`
     - 161,075,000
     - **0.02**
     - 0.14
   * - :code:`gcut9d`
     - 130,810,000
     - 0.69
     - **0.55**
   * - :code:`gcut10d`
     - 260,450,000
     - **0.30**
     - 0.31
   * - :code:`gcut11d`
     - 303,140,000
     - 0.12
     - **0.09**
   * - :code:`gcut12d`
     - 609,520,000
     - **0.06**
     - 0.09
   * - **Total**
     - **1,806,470,625**
     - **0.17**
     - **0.16**

.. table::
   :align: center

   +-----------------+---------------+----------+-----------+
   | Instance        | Furini et al. | PackingSolver        |
   |                 +---------------+----------+-----------+
   |                 | Time (s)      | Time (s) | Bound (%) |
   +=================+===============+==========+===========+
   | :code:`gcut1d`  | 0.29          | 18.9     | +0.05     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut2d`  | 0.37          | 5.2      | +0.07     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut3d`  | 1.05          | 14.5     | +0.03     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut4d`  | 6.38          | 18.7     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut5d`  | 0.05          | 2.5      | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut6d`  | 5.35          | 11.6     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut7d`  | 5.45          | 12.2     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut8d`  | 7.01          | 10.4     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut9d`  | 1.08          | 9.0      | +0.01     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut10d` | 5.39          | 9.5      | +0.03     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut11d` | 2.65          | 16.7     | +0.05     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut12d` | 3.8           | 10.4     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | **Mean**        | **3.2**       | **11.6** |           |
   +-----------------+---------------+----------+-----------+

PackingSolver is better than Furini et al. (2012) on 6 instances and worse on 6, and its total gap is smaller (0.16 % against 0.17 %). The bound of PackingSolver is larger than the best known bound on 8 instances, and within 0.01 % of it on the others.

With rotation (2NHR)
~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Best known bound
     - Furini et al. (%)
     - PackingSolver (%)
   * - :code:`gcut1d`
     - 13,828,125
     - 0.13
     - **0.08**
   * - :code:`gcut2d`
     - 15,432,500
     - **0.07**
     - 0.21
   * - :code:`gcut3d`
     - 19,311,250
     - **0.17**
     - 0.29
   * - :code:`gcut4d`
     - 44,767,500
     - **0.02**
     - 0.02
   * - :code:`gcut5d`
     - 40,087,500
     - 0.06
     - **0.02**
   * - :code:`gcut6d`
     - 70,840,000
     - 0.11
     - **0.05**
   * - :code:`gcut7d`
     - 114,820,000
     - **0.06**
     - 0.13
   * - :code:`gcut8d`
     - 152,635,000
     - **0.07**
     - 0.14
   * - :code:`gcut9d`
     - 119,570,000
     - **0.25**
     - **0.25**
   * - :code:`gcut10d`
     - 247,880,000
     - **0.06**
     - 0.09
   * - :code:`gcut11d`
     - 286,980,000
     - **0.02**
     - 0.14
   * - :code:`gcut12d`
     - 562,900,000
     - **0.07**
     - 0.11
   * - **Total**
     - **1,689,051,875**
     - **0.07**
     - **0.12**

.. table::
   :align: center

   +-----------------+---------------+----------+-----------+
   | Instance        | Furini et al. | PackingSolver        |
   |                 +---------------+----------+-----------+
   |                 | Time (s)      | Time (s) | Bound (%) |
   +=================+===============+==========+===========+
   | :code:`gcut1d`  | 0.1           | 10.2     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut2d`  | 7.87          | 5.8      | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut3d`  | 7.5           | 12.2     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut4d`  | 14.33         | 21.7     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut5d`  | 0.26          | 9.2      | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut6d`  | 0.8           | 3.0      | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut7d`  | 3.5           | 24.8     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut8d`  | 20.57         | 24.1     | +0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut9d`  | 0.28          | 24.5     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut10d` | 1.18          | 27.5     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut11d` | 10.77         | 12.8     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | :code:`gcut12d` | 22.19         | 18.2     | -0.00     |
   +-----------------+---------------+----------+-----------+
   | **Mean**        | **7.4**       | **16.2** |           |
   +-----------------+---------------+----------+-----------+

PackingSolver is better than Furini et al. (2012) on 3 instances and worse on 8, and its total gap is larger (0.12 % against 0.07 %), but below 0.3 % on each instance. The bound of PackingSolver is larger than the best known bound on 4 instances, and within 0.01 % of it on the others.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py rectangleguillotine_variable_sized_bin_packing_2nho_cintra2008
    python3 scripts/run_benchmarks.py rectangleguillotine_variable_sized_bin_packing_2nhr_cintra2008
    streamlit run scripts/process_benchmarks.py

References
----------

* "Algorithms for two-dimensional cutting stock and strip packing problems using dynamic programming and column generation" (Cintra, Miyazawa, Wakabayashi and Xavier, 2008)

  * https://doi.org/10.1016/j.ejor.2007.08.007

* "A column generation heuristic for the two-dimensional two-staged guillotine cutting stock problem with multiple stock size" (Furini, Malaguti, Medina Durán, Persiani and Toth, 2012)

  * https://doi.org/10.1016/j.ejor.2011.10.018
