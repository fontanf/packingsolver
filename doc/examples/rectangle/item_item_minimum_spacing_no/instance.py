import packingsolver.rectangle as psr

instance_builder = psr.InstanceBuilder()
instance_builder.set_objective(psr.Objective.BinPacking)
instance_builder.add_bin_type(800, 500, copies=2)
instance_builder.add_item_type(400, 200, oriented=True, copies=4)
instance = instance_builder.build()
