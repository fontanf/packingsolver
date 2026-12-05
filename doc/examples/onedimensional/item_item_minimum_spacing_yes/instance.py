import packingsolver.onedimensional as pso

instance_builder = pso.InstanceBuilder()
instance_builder.set_objective(pso.Objective.BinPacking)
instance_builder.set_item_item_minimum_spacing(5)
instance_builder.add_bin_type(500, copies=10)
instance_builder.add_item_type(125, copies=4)
instance = instance_builder.build()
