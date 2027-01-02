.. _optimization_modes:

Optimization modes
==================

PackingSolver provides 5 optimization modes:

* Anytime
* Not-anytime
* Not-anytime deterministic
* Not-anytime sequential
* Exact

.. list-table::
   :header-rows: 1

   * - Mode
     - Stops by itself
     - Threads
     - Deterministic
   * - ``anytime``
     - Not in general: use a time limit
     - Multiple
     - No
   * - ``not-anytime``
     - Yes
     - Multiple
     - No
   * - ``not-anytime-deterministic``
     - Yes
     - Multiple
     - Yes, if no limit is reached
   * - ``not-anytime-sequential``
     - Yes
     - Single
     - Yes, if no limit is reached
   * - ``exact``
     - When the solution is proven optimal: use a time limit
     - Multiple
     - No

See :ref:`determinism` for what is guaranteed, and :ref:`optimization_progress` to follow the optimization.

Anytime mode
------------

In anytime mode, PackingSolver tries to quickly get a solution and looks for improving ones as long as a stopping criterion is not met. This mode is typically meant to be used **with a time limit**.

The anytime mode uses **multiple threads**, in general about 8 threads.

In anytime mode, PackingSolver may still stop before any stopping criterion is met if it proved it would not be able to improve the current solution further.

.. note::

    Anytime mode: let the solver find the best possible solution within X seconds.

The optimization mode is a parameter of the solver:

.. tab-set::
   :sync-group: interface

   .. tab-item:: Online solver
      :sync: web

      In the **Parameters** section, choose the **Optimization mode**, and the **Time limit**.

   .. tab-item:: JSON
      :sync: json

      With the command-line solver: ``--optimization-mode anytime --time-limit 15``.

   .. tab-item:: Python
      :sync: python

      ``parameters.optimization_mode = psr.OptimizationMode.Anytime``, with ``parameters = psr.OptimizeParameters()``.

   .. tab-item:: C++
      :sync: cpp

      ``parameters.optimization_mode = OptimizationMode::Anytime;``, with ``OptimizeParameters parameters;``.

**Example**

.. example-tabs:: rectangle/modes_40_items

.. code-block:: shell

    packingsolver_rectangle \
            --input instance.json \
            --certificate solution_rectangle.csv \
            --optimization-mode anytime \
            --time-limit 15

.. code-block:: none

   =================================
             PackingSolver          
   =================================
   
   Problem type
   ------------
   Rectangle
   
   Instance
   --------
   Objective:             BinPackingWithLeftovers
   Number of item types:  40
   Number of items:       40
   Number of bin types:   1
   Number of bins:        20
   Number of groups:      1
   Number of defects:     0
   Unloading constraint:  None
   Total item area:       735860
   Total item width:      6340
   Total item height:     4340
   Smallest item width:   50
   Smallest item height:  50
   Total item weight:     0
   Maximum item copies:   1
   Total bin area:        10000000
   Total bin weight:      0
   Maximum bin cost:      500000
   
           Time      # bins    Leftover                         Comment
           ----      ------    --------                         -------
          0.005           2      166300                  TS g 1 d X q 1
          0.005           2      189800                  TS g 1 d X q 1
          0.018           2      212864                        SSK it 0
          0.070           2      216608                  TS g 0 d X q 6
          0.229           2      218000                 TS g 0 d X q 19
          0.229           2      221384                 TS g 0 d X q 19
          0.232           2      223988                 TS g 0 d X q 19
          0.808           2      224000                 TS g 0 d X q 63
          0.808           2      225000                 TS g 0 d X q 63
          0.815           2      226500                 TS g 0 d X q 63
          1.666           2      230500                        SSK it 6
         12.251           2      241518                        SSK it 9
         14.221           2      243015               TS g 1 d X q 1066
   
   Final statistics
   ----------------
   Time (s):  15.0054
   
   Solution
   --------
   Number of items:  40 / 40 (100%)
   Item area:        735860 / 735860 (100%)
   Item weight:      0 / 0 (-nan%)
   Item profit:      735860 / 735860 (100%)
   Number of bins:   2 / 20 (10%)
   Bin area:         1000000 / 10000000 (10%)
   Bin weight:       0 / 0 (-nan%)
   Bin cost:         1e+06
   Waste:            21125
   Waste (%):        2.79068
   Full waste:       264140
   Full waste (%):   26.414
   Area load:        0.073586
   Weight load:      -nan
   X max:            515
   Y max:            499
   Leftover value:   243015

Non-anytime modes
-----------------

In non-anytime modes, PackingSolver stops by itself. These modes are meant to always return solutions of similar quality even with instances of different sizes. The resolution time will be smaller for smaller instances and larger for larger instances.

Non-anytime modes are more complex to use, since defining accurately the desired quality requires tuning the algorithms parameters (for now).

.. note::

    Non-anytime mode: let the solver find a solution of a given quality

There are 3 non-anytime modes. The `not-anytime` mode uses multiple threads, typically about 8 threads. The `not-anytime-deterministic` mode uses multiple threads as well, but the result doesn't depend on the order in which the threads find their solutions. The `not-anytime-sequential` mode uses a single thread.

The `not-anytime-deterministic` and `not-anytime-sequential` modes are **deterministic**, see :ref:`determinism`.

**Example**

Same input as above. The solver terminates after 35 seconds.

.. code-block:: shell

    packingsolver_rectangle \
            --input instance.json \
            --certificate solution_rectangle.csv \
            --optimization-mode not-anytime

.. code-block:: none

   =================================
             PackingSolver          
   =================================
   
   Problem type
   ------------
   Rectangle
   
   Instance
   --------
   Objective:             BinPackingWithLeftovers
   Number of item types:  40
   Number of items:       40
   Number of bin types:   1
   Number of bins:        20
   Number of groups:      1
   Number of defects:     0
   Unloading constraint:  None
   Total item area:       735860
   Total item width:      6340
   Total item height:     4340
   Smallest item width:   50
   Smallest item height:  50
   Total item weight:     0
   Maximum item copies:   1
   Total bin area:        10000000
   Total bin weight:      0
   Maximum bin cost:      500000
   
           Time      # bins    Leftover                         Comment
           ----      ------    --------                         -------
         17.920           2      234000                      TS g 0 d X
         17.921           2      241518                      TS g 1 d X
         28.537           2      246020                       SSK it 11
   
   Final statistics
   ----------------
   Time (s):  34.1616
   
   Solution
   --------
   Number of items:  40 / 40 (100%)
   Item area:        735860 / 735860 (100%)
   Item weight:      0 / 0 (-nan%)
   Item profit:      735860 / 735860 (100%)
   Number of bins:   2 / 20 (10%)
   Bin area:         1000000 / 10000000 (10%)
   Bin weight:       0 / 0 (-nan%)
   Bin cost:         1e+06
   Waste:            18120
   Waste (%):        2.40325
   Full waste:       264140
   Full waste (%):   26.414
   Area load:        0.073586
   Weight load:      -nan
   X max:            510
   Y max:            498
   Leftover value:   246020

Now if we remove half of the items, the solver terminates after 22 seconds.

.. example-tabs:: rectangle/modes_20_items

.. code-block:: shell

    packingsolver_rectangle \
            --input instance.json \
            --certificate solution_rectangle.csv \
            --optimization-mode not-anytime

.. code-block:: none



   =================================
             PackingSolver          
   =================================
   
   Problem type
   ------------
   Rectangle
   
   Instance
   --------
   Objective:             BinPackingWithLeftovers
   Number of item types:  20
   Number of items:       20
   Number of bin types:   1
   Number of bins:        20
   Number of groups:      1
   Number of defects:     0
   Unloading constraint:  None
   Total item area:       359920
   Total item width:      3140
   Total item height:     2140
   Smallest item width:   50
   Smallest item height:  50
   Total item weight:     0
   Maximum item copies:   1
   Total bin area:        10000000
   Total bin weight:      0
   Maximum bin cost:      500000
   
           Time      # bins    Leftover                         Comment
           ----      ------    --------                         -------
          5.982           1      131000                      TS g 0 d X
   
   Final statistics
   ----------------
   Time (s):  22.0075
   
   Solution
   --------
   Number of items:  20 / 20 (100%)
   Item area:        359920 / 359920 (100%)
   Item weight:      0 / 0 (-nan%)
   Item profit:      359920 / 359920 (100%)
   Number of bins:   1 / 20 (5%)
   Bin area:         500000 / 10000000 (5%)
   Bin weight:       0 / 0 (-nan%)
   Bin cost:         500000
   Waste:            9080
   Waste (%):        2.4607
   Full waste:       140080
   Full waste (%):   28.016
   Area load:        0.035992
   Weight load:      -nan
   X max:            738
   Y max:            500
   Leftover value:   131000

Exact mode
----------

The exact mode is similar to the anytime mode, but it is aimed at proving the optimality of the solution rather than at finding good solutions quickly. It is mainly meant for **research purposes**.

In exact mode, the subproblems whose result a bound relies on are also solved in exact mode. For example, the master problem and the subproblems of the Benders decomposition, and the pricing subproblems solved to compute a dual bound in the column generation.

.. code-block:: shell

    packingsolver_rectangle \
            --input instance.json \
            --certificate solution_rectangle.csv \
            --optimization-mode exact

.. _determinism:

Determinism
-----------

The `not-anytime-deterministic` and `not-anytime-sequential` modes are **deterministic**: the same input gives the same solution and the same bounds when PackingSolver is run again with the same build on the same machine: same operating system, same compiler and standard library, same versions. The result may differ on another platform or with another standard library, since, for example, the order of elements that compare equal when sorting, the iteration order of hash containers and the last bits of floating-point computations may differ.

* **Limits.** This is only guaranteed if the optimization stops by itself. If it is stopped by a time limit, by a memory limit or by the user, the result depends on the speed of the machine at this moment. To get reproducible results in less time, reduce the effort of the algorithms with their :code:`not_anytime_*` parameters instead of setting a time limit.
* **Times.** The elapsed times are never deterministic.
* **Both modes may return different solutions.** Each one is reproducible, but they don't run the algorithms the same way.

In the `anytime`, `not-anytime` and `exact` modes, the algorithms run concurrently and share their solutions and bounds: the result may depend on the order in which the threads find them. Two runs often give the same result, but it is not guaranteed. A small difference between two runs in these modes is therefore not enough to conclude that a parameter has an effect.

**Randomness.** Only some algorithms for the :ref:`irregular<irregular>` problem type use random numbers. Their seed is fixed by default, and can be changed with the ``seed`` parameter (``--seed`` with the command-line solver). For the other problem types, the ``--seed`` option has no effect.

**Number of threads.** The number of threads can't be set. It depends on the optimization mode and on the algorithms selected. Use the `not-anytime-sequential` mode to run the algorithms in a single thread.
