.. _datasets:

Datasets
========

This section describes the datasets of instances used by the :ref:`benchmarks <benchmarks>`: their origin, how they were generated, and their contents. A dataset can be used by several benchmarks, for different problem variants; each benchmark page refers to the datasets it uses.

The instances are in the :code:`data` directory, which is downloaded with :code:`scripts/download_data.py`. The files describing the benchmarks (the instances used, and their best known values and bounds) are next to them, in the :code:`data/<problem type>/data_*.csv` files.

.. toctree::
   :maxdepth: 2

   datasets/onedimensional
   datasets/rectangle
