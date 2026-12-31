# Hard pricing subproblems of the column generation

Knapsack subproblems of the pricing of the column generation for the `rectangleguillotine` problem type, exported while debugging bin packing instances (`data/rectangle/berkey1987`, `data/rectangle/martello1998`, UO, exact mode) on which the pricing algorithms missed improving columns or couldn't prove that there are none.

Each file is a JSON instance (`--input`) with the `Knapsack` objective and a single bin. The profits of the item types are the dual values; the subset-row cuts are penalized resources of the bin type. `knapsack_goal` and `knapsack_cutoff` are the ones of the pricing call: a column is improving iff its profit is greater than the goal.

The instances are split into two directories, each with an `index.csv`:

- `feasible`: a column with a profit greater than the goal is known. They are the instances on which the pricing algorithms missed this column;
- `infeasible`: it is proven that there is no column with a profit greater than the goal (by the bound of the tree search hypergraph algorithm, by another algorithm, or by hand, as explained in the note). The hard ones are those on which the exact pricing algorithms fail to prove it in a reasonable time.

Each `index.csv` has one row per file of its directory:

- `source_instance`: the bin packing instance;
- `pricing_type`: `intensified` (once the regular pricing has converged) or `dual` (exact pricing);
- `number_of_item_types`, `number_of_cut_resources`;
- `knapsack_goal`, `knapsack_cutoff`;
- `tree_search_hypergraph_profit`, `tree_search_hypergraph_bound`, `tree_search_hypergraph_time`: best profit and bound of the tree search hypergraph algorithm in exact mode, without the goal and the cutoff, with a time limit of 10 s (the profit is optimal when it equals the bound, and there is no column with a profit greater than the goal when the bound is not greater than the goal);
- `note`: why the subproblem is hard. Some notes mention the small patterns algorithm (`k`: the maximum number of items of its patterns), which enumerated the patterns of a few items; it was proposed in #941 and not merged.
