import packingsolver.onedimensional as pso

instance_builder = pso.InstanceBuilder()
instance_builder.set_objective(pso.Objective.VariableSizedBinPackingWithLeftovers)
instance_builder.add_bin_type(70, cost=49, copies=3)
instance_builder.add_bin_type(100, cost=100, copies=10)
instance_builder.add_item_type(50, copies=3)
instance_builder.add_item_type(30, copies=1)
instance = instance_builder.build()
