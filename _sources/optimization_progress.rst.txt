.. _optimization_progress:

Optimization progress
=====================

This page shows how to follow the optimization while it runs, how to stop it, and how to know afterwards which algorithms ran and why it stopped.

.. _new_solution_callback:

New solution callback
---------------------

The ``new_solution_callback`` parameter is a function called with the current output each time **a better solution or a better bound** is found. The output contains the best solution, the bounds, the label of the algorithm which found each of them, and the elapsed time.

.. tab-set::
   :sync-group: interface

   .. tab-item:: Python
      :sync: python

      .. code-block:: python

          def callback(output):
              print(
                      output.time,
                      output.solution_label,
                      output.solution.number_of_bins(),
                      output.bin_packing_bound)

          parameters = psr.OptimizeParameters()
          parameters.time_limit = 10
          parameters.new_solution_callback = callback
          output = psr.optimize(instance, parameters)

   .. tab-item:: C++
      :sync: cpp

      .. code-block:: cpp

          OptimizeParameters parameters;
          parameters.timer.set_time_limit(10);
          parameters.new_solution_callback = [](const rectangle::Output& output)
          {
              std::cout << output.time
                  << " " << output.solution_pool.best_label()
                  << " " << output.solution_pool.best().number_of_bins()
                  << " " << output.bin_packing_bound
                  << std::endl;
          };
          rectangle::Output output = optimize(instance, parameters);

* The calls never overlap, and each one contains the improvements of the previous ones. No lock is needed in the callback.
* The callback may be called from another thread than the one which called ``optimize``.
* The algorithms can't report another improvement while the callback runs: it should be short.
* In C++, the output is only valid during the call: copy what must be kept. In Python, the output can be kept.
* In the ``not-anytime-deterministic`` mode, the results of the algorithms are gathered once they have all terminated: the callback may only be called at the end of the optimization. To follow the optimization, use another :ref:`mode <optimization_modes>`.

Stopping the optimization
-------------------------

Besides the time limit and the memory limit, the optimization can be stopped at any time, for example when the solution is good enough:

.. tab-set::
   :sync-group: interface

   .. tab-item:: Python
      :sync: python

      An exception raised by the callback stops the optimization, and is raised again by ``optimize``. Keep the last output to retrieve the best solution:

      .. code-block:: python

          class Stop(Exception):
              pass

          last_output = None

          def callback(output):
              global last_output
              last_output = output
              if output.solution.full() and output.solution.number_of_bins() <= 2:
                  raise Stop

          parameters.new_solution_callback = callback
          try:
              last_output = psr.optimize(instance, parameters)
          except Stop:
              pass

   .. tab-item:: C++
      :sync: cpp

      Add an end boolean to the timer. It may be set by the callback, or by another thread. ``optimize`` then returns its best solution:

      .. code-block:: cpp

          std::atomic<bool> end(false);
          parameters.timer.add_end_boolean(&end);
          parameters.new_solution_callback = [&end](const rectangle::Output& output)
          {
              const Solution& solution = output.solution_pool.best();
              if (solution.full() && solution.number_of_bins() <= 2)
                  end = true;
          };
          rectangle::Output output = optimize(instance, parameters);

The algorithms check regularly whether they must stop: the optimization may continue for a short time.

.. _json_output:

JSON output
-----------

The JSON output contains the history of the optimization. It is not recorded by default:

.. tab-set::
   :sync-group: interface

   .. tab-item:: JSON
      :sync: json

      With the command-line solver: ``--output output.json``.

   .. tab-item:: Python
      :sync: python

      Set ``parameters.write_json_output = True``. Then, ``output.json`` contains the JSON output as a dictionary, and ``output.write_json_output("output.json")`` writes it to a file.

   .. tab-item:: C++
      :sync: cpp

      Set ``parameters.write_json_output = true;``. Then, ``output.json`` contains the JSON output, and ``output.write_json_output("output.json");`` writes it to a file.

It contains the following sections:

* ``Parameters``: the parameters of the optimization
* ``IntermediaryOutputs``: the output after each improvement of the solution or of a bound, that is, at each call to the :ref:`callback <new_solution_callback>`
* ``Algorithms``: the output of each algorithm which ran, with the name of the algorithm as key
* ``Output``: the final output

If the instance has been reduced, the only entry of ``Algorithms`` is ``Reduction``, and the algorithms which ran on the reduced instance are in its own ``Algorithms`` section:

.. code-block:: json

    {
        "Algorithms": {
            "Reduction": {
                "BinPackingBound": 9,
                "SolutionLabel": "TS g 1 d Vertical q 23",
                "Time": 0.042,
                "Algorithms": {
                    "ColumnGeneration": {},
                    "DualFeasibleFunctions": {},
                    "OnedimensionalBound": {},
                    "SequentialValueCorrection": {},
                    "TreeSearch": {}
                }
            }
        }
    }

The algorithms used to solve the subproblems of another algorithm are not included. The names of the algorithms and the labels may change from one version to another.

Why did the optimization stop?
------------------------------

.. list-table::
   :header-rows: 1
   :widths: 1, 2

   * - Reason
     - How to know
   * - The best solution is proven optimal
     - ``output.is_proven_optimal()`` is true.
   * - The instance is proven infeasible
     - ``output.is_proven_infeasible`` is true.
   * - Memory limit
     - A memory limit is set, and ``output.maximum_memory_megabytes`` is greater than or equal to it.
   * - Time limit
     - A time limit is set, and ``output.time`` is greater than or equal to it.
   * - The algorithms terminated by themselves
     - None of the above, and the optimization has not been stopped by the user.
