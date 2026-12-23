.. _datasets_rectangle:

Rectangle datasets
==================

The datasets of this page are in the :code:`data/rectangle` directory. They are used by the :ref:`rectangle <rectangle>` and :ref:`rectangle-guillotine <rectangleguillotine>` solvers.

Each instance is made of two files, :code:`<name>_items.csv` and :code:`<name>_bins.csv`. They don't define the problem variant (objective, rotations, cutting constraints): it is given by the options of the benchmark.

.. _datasets_rectangle_berkey1987_martello1998:

Berkey and Wang (1987), Martello and Vigo (1998)
------------------------------------------------

The 500 classical instances of the two-dimensional bin packing problem, divided into 10 classes. Each class contains 10 instances for each number of items: 20, 40, 60, 80 and 100. Each item type has a single copy, and each instance has a single bin type.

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

The instances are named :code:`Class_<class>.2bp_<number of items>_<index>`, and are in the :code:`data/rectangle/berkey1987` (classes 1 to 6) and :code:`data/rectangle/martello1998` (classes 7 to 10) directories.

Used by: :ref:`benchmarks_rectangleguillotine_bin_packing_uo`.

.. _datasets_rectangle_cui2004:

Cui (2004)
----------

The 10 test problems of Table 7 of Cui (2004). They have few item types and many copies per item type (tens of thousands of items), as cutting stock problems, and a single bin type (the sheet).

.. list-table::
   :header-rows: 1
   :align: center

   * - Instance
     - Sheet
     - Item types
     - Items
     - Copies per item type
   * - 1
     - 2048 × 1735
     - 5
     - 48047
     - 2075 – 16943
   * - 2
     - 1511 × 1574
     - 10
     - 119652
     - 3107 – 18656
   * - 3
     - 2128 × 2486
     - 9
     - 90331
     - 3265 – 15290
   * - 4
     - 1834 × 1819
     - 7
     - 92474
     - 7857 – 19317
   * - 5
     - 1683 × 2435
     - 15
     - 135775
     - 2751 – 16866
   * - 6
     - 1660 × 1678
     - 4
     - 35089
     - 2723 – 14884
   * - 7
     - 2363 × 2358
     - 16
     - 143250
     - 1274 – 19141
   * - 8
     - 1836 × 2127
     - 13
     - 113450
     - 1686 – 19682
   * - 9
     - 1819 × 1948
     - 14
     - 141734
     - 2594 – 17660
   * - 10
     - 2363 × 2474
     - 15
     - 124184
     - 1240 – 17994

The instances are in the :code:`data/rectangle/cui2004` directory.

Used by: :ref:`benchmarks_rectangleguillotine_cutting_stock_ur_cui2004`.

.. _datasets_rectangle_alvarez2002:

Alvarez-Valdés et al. (2002)
----------------------------

The 40 randomly generated instances :code:`ATP10` to :code:`ATP49` of Alvarez-Valdés et al. (2002), for the two-dimensional guillotine cutting problem: a single bin, and items with a profit to maximize.

.. list-table::
   :header-rows: 1
   :align: center

   * - Instances
     - Item types
     - Bin sides
     - Copies per item type
     - Profits
   * - :code:`ATP10` to :code:`ATP19`
     - 30–60
     - 1500–3000
     - unconstrained
     - areas
   * - :code:`ATP20` to :code:`ATP29`
     - 30–60
     - 1500–3000
     - unconstrained
     - weighted
   * - :code:`ATP30` to :code:`ATP39`
     - 25–60
     - 100–1000
     - 1–10
     - areas
   * - :code:`ATP40` to :code:`ATP49`
     - 25–60
     - 100–1000
     - 1–10
     - weighted

The sides of the items are between 5 % and 40 % of the corresponding side of the bin. In the weighted instances, the profit of an item is its area multiplied by a random factor in [0.25, 0.75]. The instances :code:`ATP10` to :code:`ATP29` are unconstrained: their files don't give numbers of copies, so each item type has a single copy unless the benchmark sets them. In the instances :code:`ATP30` to :code:`ATP49`, the number of copies of an item type is the minimum of a random number in [1, 10] and of the number of copies which fit in the bin.

When these instances are used for a bin packing problem, as by Silva et al. (2010) and Chen et al. (2016), the numbers of copies are the numbers of items to pack, and the profits are ignored.

The instances are in the :code:`data/rectangle/alvarez2002` directory.

Used by: :ref:`benchmarks_rectangleguillotine_bin_packing_3hvo` (:code:`ATP30` to :code:`ATP49`).

.. _datasets_rectangle_constrained_cutting:

Classical instances of the constrained two-dimensional cutting problem
----------------------------------------------------------------------

Several directories contain the small classical instances of the constrained two-dimensional cutting problem: a single bin, and item types with a maximum number of copies and a profit to maximize. Many of them are also used by Cung et al. (2000) and Alvarez-Valdés et al. (2002).

.. list-table::
   :header-rows: 1
   :align: center

   * - Directory
     - Origin
     - Instances
     - Item types
     - Copies per item type
   * - :code:`wang1983`
     - Wang (1983)
     - :code:`W`, :code:`WANG1` to :code:`WANG3`
     - 20
     - 1–4
   * - :code:`oliveira1990`
     - Oliveira and Ferreira (1990)
     - :code:`OF1`, :code:`OF2`
     - 10
     - 1–4
   * - :code:`tschoke1995`
     - Tschöke and Holthöfer (1995)
     - :code:`STS2`, :code:`STS4`
     - 20–30
     - 1–5
   * - :code:`hifi1997a`
     - Hifi (1997) and others
     - :code:`2`, :code:`3`, :code:`A1` to :code:`A5`, :code:`HH`
     - 5–20
     - 1–6
   * - :code:`fayard1998`
     - Fayard et al. (1998)
     - :code:`CU1` to :code:`CU11`, :code:`CW1` to :code:`CW11`
     - 25–60
     - 1–12
   * - :code:`cung2000`
     - Cung et al. (2000)
     - :code:`CHL1` to :code:`CHL7`, :code:`Hchl1` to :code:`Hchl9`
     - 10–40
     - 1–8

The instances whose name ends with :code:`s` (for example :code:`CHL1s`) have the same items as the instance without the suffix, without profits: the profit of an item is then its area. The :code:`fayard1998` directory also contains the unconstrained instances :code:`UU1` to :code:`UU11` and :code:`UW1` to :code:`UW11` (a single copy per item type in the files).

When these instances are used for a bin packing problem, as by Silva et al. (2010) and Chen et al. (2016), the numbers of copies are the numbers of items to pack, and the profits are ignored.

Used by: :ref:`benchmarks_rectangleguillotine_bin_packing_3hvo` (30 instances of these directories).

.. _datasets_rectangle_cintra2008:

Cintra et al. (2008)
--------------------

The 12 instances :code:`gcut1d` to :code:`gcut12d` of Cintra et al. (2008), built from the instances :code:`gcut1` to :code:`gcut12` of Beasley (1985) for the two-dimensional cutting stock problem with several bin types:

* each item type has a random number of copies between 1 and 100; the instances have 10 to 50 item types and 590 to 2751 items;
* the original bins are squares of side 250 (:code:`gcut1d` to :code:`gcut4d`), 500 (:code:`gcut5d` to :code:`gcut8d`) and 1000 (:code:`gcut9d` to :code:`gcut12d`);
* each instance has three bin types: the original bin, of size :math:`L \times W`, and two bins of sizes :math:`1.1 L \times 0.9 W` and :math:`1.2 L \times 0.8 W`. The cost of a bin is its area.

The instances are in two directories:

* :code:`data/rectangle/cintra2008`: with the three bin types;
* :code:`data/rectangle/cintra2008_1bintype`: with the original bin only, as used by Chen et al. (2016).

Used by: :ref:`benchmarks_rectangleguillotine_cutting_stock_3hao` (one bin type) and :ref:`benchmarks_rectangleguillotine_variable_sized_cutting_stock_2nh` (three bin types).

.. _datasets_rectangle_imahori2005:

Imahori et al. (2005)
---------------------

The 60 instances of class 30 of Imahori et al. (2005), for the two-dimensional cutting stock problem. They form 12 groups of 5 instances; the instances of a group have the same items and different bins. Each instance has a single bin type. Their names give:

* the number of item types: 20 (:code:`A`), 30 (:code:`B`), 40 (:code:`C`) or 50 (:code:`D`);
* the numbers of copies of the item types: large, from 101 to 200 (:code:`L`), small, from 1 to 25 (:code:`S`), or variable, from 1 to 200 (:code:`V`);
* the size of the bin: 1400 × 700 (:code:`X`), 1700 × 850 (:code:`Y`), 2000 × 1000 (:code:`Z`), 2800 × 1400 (:code:`ZZ`) or 4000 × 2000 (:code:`ZZZ`).

For example, :code:`BVZ` has 30 item types with variable numbers of copies, and bins of size 2000 × 1000.

The instances are in the :code:`data/rectangle/imahori2005` directory.

Used by: :ref:`benchmarks_rectangleguillotine_cutting_stock_3hao`.

References
----------

* "Two Algorithms for Constrained Two-Dimensional Cutting Stock Problems" (Wang, 1983)

  * https://doi.org/10.1287/opre.31.3.573

* "Algorithms for Unconstrained Two-Dimensional Guillotine Cutting" (Beasley, 1985)

  * https://doi.org/10.1057/jors.1985.51

* "Two-Dimensional Finite Bin-Packing Algorithms" (Berkey and Wang, 1987)

  * https://doi.org/10.1057/jors.1987.70

* "An improved version of Wang's algorithm for two-dimensional cutting problems" (Oliveira and Ferreira, 1990)

  * https://doi.org/10.1016/0377-2217(90)90361-E

* "A new parallel approach to the constrained two-dimensional cutting stock problem" (Tschöke and Holthöfer, 1995)

  * https://doi.org/10.1007/3-540-60321-2_24

* "An improvement of Viswanathan and Bagchi's exact algorithm for constrained two-dimensional cutting stock" (Hifi, 1997)

  * https://doi.org/10.1016/S0305-0548(96)00095-0

* "Exact Solution of the Two-Dimensional Finite Bin Packing Problem" (Martello and Vigo, 1998)

  * https://doi.org/10.1287/mnsc.44.3.388

* "An efficient approach for large-scale two-dimensional guillotine cutting stock problems" (Fayard, Hifi and Zissimopoulos, 1998)

  * https://doi.org/10.1057/palgrave.jors.2600638

* "Constrained two-dimensional cutting stock problems a best-first branch-and-bound algorithm" (Cung, Hifi and Le Cun, 2000)

  * https://doi.org/10.1111/j.1475-3995.2000.tb00194.x

* "A tabu search algorithm for large-scale guillotine (un)constrained two-dimensional cutting problems" (Alvarez-Valdés, Parajón and Tamarit, 2002)

  * https://doi.org/10.1016/S0305-0548(00)00095-2

* "Generating optimal T-shape cutting patterns for rectangular blanks" (Cui, 2004)

  * https://doi.org/10.1243/0954405041486037

* "Local Search Algorithms for the Two-Dimensional Cutting Stock Problem with a Given Number of Different Patterns" (Imahori, Yagiura, Umetani, Adachi and Ibaraki, 2005)

  * In "Metaheuristics: Progress as Real Problem Solvers", Springer

* "Algorithms for two-dimensional cutting stock and strip packing problems using dynamic programming and column generation" (Cintra, Miyazawa, Wakabayashi and Xavier, 2008)

  * https://doi.org/10.1016/j.ejor.2007.08.007

* "An integer programming model for two- and three-stage two-dimensional cutting stock problems" (Silva, Alvelos and Valério de Carvalho, 2010)

  * https://doi.org/10.1016/j.ejor.2010.01.039

* "Sequential value correction heuristic for the two-dimensional cutting stock problem with three-staged homogenous patterns" (Chen, Cui and Chen, 2016)

  * https://doi.org/10.1080/10556788.2015.1048860
