.. _benchmarks_onedimensional_bin_packing_gschwind2016:

Bin packing, Gschwind and Irnich (2016)
=======================================

This page reports the results of the :ref:`one-dimensional <onedimensional>` solver on the one-dimensional bin packing problem, on the GI instances of Gschwind and Irnich (2016). Their bins are large (capacity 500 000 or 1 500 000), which makes the pseudo-polynomial approaches expensive.

Summary:

* With a time limit of 300 seconds, PackingSolver **finds and proves the optimal solution of the 240 instances**, in 4.7 seconds on average and at most 50 seconds.
* Its mean times are of the same order as those of the branch-and-cut-and-price algorithm of Belov and Scheithauer (2006), which also solves all the instances, and lower than those of the other exact algorithms of the literature.

Problem
-------

* Problem type: :ref:`one-dimensional <onedimensional>`
* Objective: :code:`bin-packing`
* Bins: a single bin type with an unlimited number of copies
* Items: 125 to 500 item types, with about 10 copies per item type

Instances
---------

The instances are those of the :ref:`Gschwind and Irnich (2016) dataset <datasets_onedimensional_gschwind2016>`: 4 sets of 60 instances, each one made of 3 families of 20 instances with 125, 250 and 500 item types. The best known values, which are optimal, are in the :code:`data/onedimensional/data_gschwind2016.csv` file.

Solver configuration
--------------------

Each instance is solved with the following command (see :code:`scripts/run_benchmarks.py`):

.. code-block:: shell

    packingsolver_onedimensional \
            --items data/onedimensional/gschwind2016/csAA125_1.txt \
            --bin-infinite-copies \
            --objective bin-packing \
            --time-limit 300

* **Optimization mode:** :ref:`anytime <optimization_modes>` (the default). The algorithms are run concurrently, in threads, until an optimal solution is proven or the time limit is reached.
* **Time limit:** 300 seconds per instance.
* **Version:** commit :code:`3a2976946` of PackingSolver (January 2027), with commit :code:`de7276f` of ColumnGenerationSolver and commit :code:`9eea53f` of MultipleChoiceKnapsackSolver.
* **Machine:** Intel Core Ultra 5 135U, one instance at a time.

The best solution is found by the :ref:`column generation <internals_generic_algorithms_column_generation>` on 218 instances, and by the :ref:`sequential value correction <internals_generic_algorithms_sequential_value_correction>` on 22 instances (1 of the set AA, 11 of the set AB and 10 of the set BB). The optimality is proven by the bound of the linear relaxation of the column generation (142 instances) or by the trivial bound, the total length of the items divided by the capacity of the bins, rounded up (98 instances).

Results
-------

The results are given for the run :code:`master_3a2976946`. The times are the times at which the optimality is proven.

Per family
~~~~~~~~~~

The table below gives, for each family of 20 instances, the number of item types, the capacity of the bins, the mean number of items and of bins of the optimal solutions, and the number of instances solved to optimality and the times of PackingSolver.

.. list-table::
   :header-rows: 1
   :align: center

   * - Family
     - Instances
     - Item types
     - Capacity
     - Items (mean)
     - Bins (mean)
     - Optimal
     - Time (s, mean)
     - Time (s, max)
   * - AA 125
     - 20
     - 125
     - 500 000
     - 1329
     - 554.5
     - 20
     - 0.1
     - 0.2
   * - AA 250
     - 20
     - 250
     - 500 000
     - 2587
     - 1060.5
     - 20
     - 0.8
     - 1.0
   * - AA 500
     - 20
     - 500
     - 500 000
     - 5161
     - 2066.2
     - 20
     - 7.9
     - 9.6
   * - AB 125
     - 20
     - 125
     - 500 000
     - 1319
     - 454.6
     - 20
     - 0.3
     - 1.2
   * - AB 250
     - 20
     - 250
     - 500 000
     - 2651
     - 905.1
     - 20
     - 1.8
     - 2.6
   * - AB 500
     - 20
     - 500
     - 500 000
     - 5259
     - 1795.2
     - 20
     - 15.9
     - 24.0
   * - BA 125
     - 20
     - 125
     - 1 500 000
     - 1340
     - 552.2
     - 20
     - 0.2
     - 0.2
   * - BA 250
     - 20
     - 250
     - 1 500 000
     - 2640
     - 1067.4
     - 20
     - 3.3
     - 49.8
   * - BA 500
     - 20
     - 500
     - 1 500 000
     - 5240
     - 2120.6
     - 20
     - 7.4
     - 9.7
   * - BB 125
     - 20
     - 125
     - 1 500 000
     - 1333
     - 469.2
     - 20
     - 0.3
     - 0.4
   * - BB 250
     - 20
     - 250
     - 1 500 000
     - 2631
     - 895.5
     - 20
     - 1.8
     - 3.2
   * - BB 500
     - 20
     - 500
     - 1 500 000
     - 5233
     - 1791.3
     - 20
     - 16.2
     - 24.0

The times grow with the number of item types. Except for one instance, the instances with the larger items (sets AA and BA) are solved faster than those with items of very different lengths (sets AB and BB). The instance :code:`csBA250_11` is the only one which takes more than 25 seconds (50 seconds).

Comparison with the literature
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The table below gives, for each set of 60 instances, the mean times of the exact algorithms of the literature, with a time limit of 3600 seconds:

* Belov: the branch-and-cut-and-price algorithm of Belov and Scheithauer (2006), run by Delorme and Iori (2020) on an Intel Xeon 3.10 GHz;
* reflect+: the pseudo-polynomial formulation and the algorithm of Delorme and Iori (2020), on the same machine;
* da Silva and Schouery: the branch-cut-and-price algorithm of da Silva and Schouery (2025), on an Intel Xeon E5-2630 v4 2.20 GHz.

Belov and reflect+ solve all the instances to optimality; da Silva and Schouery (2025) don't solve one instance of the set BA. The VPSolver of Brandão and Pedroso (2016) and the formulation reflect alone solve none of the instances of the sets AB and BB within one hour (Delorme and Iori, 2020).

.. table::
   :align: center

   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+
   | Set   | Instances | Belov (s) | reflect+ (s) | da Silva and Schouery (s) | PackingSolver                          |
   |       |           |           |              |                           +---------+---------------+--------------+
   |       |           |           |              |                           | Optimal | Mean time (s) | Max time (s) |
   +=======+===========+===========+==============+===========================+=========+===============+==============+
   | GI AA | 60        | 2.8       | 11.7         | 14.5                      | 60      | 2.9           | 9.6          |
   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+
   | GI AB | 60        | 10.9      | 29.6         | 7.9                       | 60      | 6.0           | 24.0         |
   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+
   | GI BA | 60        | 2.8       | 16.4         | 102.0 (59 optimal)        | 60      | 3.6           | 49.8         |
   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+
   | GI BB | 60        | 10.5      | 47.5         | 25.7                      | 60      | 6.1           | 24.0         |
   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+
   | Total | 240       | 6.8       | 26.3         | 37.5 (239 optimal)        | 240     | 4.7           | 49.8         |
   +-------+-----------+-----------+--------------+---------------------------+---------+---------------+--------------+

PackingSolver solves all the instances, with mean times close to those of Belov, and lower than those of reflect+ and of da Silva and Schouery (2025). The machines are different, so the times only give orders of magnitude.

Reproducing the results
-----------------------

.. code-block:: shell

    python3 scripts/download_data.py
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    cmake --install build --config Release --prefix install
    python3 scripts/run_benchmarks.py onedimensional_gschwind2016
    streamlit run scripts/process_benchmarks.py

References
----------

* "Dual inequalities for stabilized column generation revisited" (Gschwind and Irnich, 2016)

  * https://doi.org/10.1287/ijoc.2015.0670

* "A branch-and-cut-and-price algorithm for one-dimensional stock cutting and two-dimensional two-stage cutting" (Belov and Scheithauer, 2006)

  * https://doi.org/10.1016/j.ejor.2004.08.036

* "Bin packing and related problems: General arc-flow formulation with graph compression" (Brandão and Pedroso, 2016)

  * https://doi.org/10.1016/j.cor.2015.11.009

* "Enhanced pseudo-polynomial formulations for bin packing and cutting stock problems" (Delorme and Iori, 2020)

  * https://doi.org/10.1287/ijoc.2018.0880

* "Solving cutting stock problems via an extended Ryan-Foster branching scheme and fast column generation" (da Silva and Schouery, 2025)

  * https://doi.org/10.1287/ijoc.2023.0399
