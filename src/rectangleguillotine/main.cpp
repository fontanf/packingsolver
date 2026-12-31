#include "packingsolver/rectangleguillotine/optimize.hpp"
#include "packingsolver/rectangleguillotine/post_process.hpp"
#include "packingsolver/rectangleguillotine/instance_builder.hpp"

#include <boost/program_options.hpp>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::rectangleguillotine;
namespace po = boost::program_options;
namespace fs = boost::filesystem;

void read_args(
        packingsolver::Parameters<Instance, Solution, rectangleguillotine::Output>& parameters,
        const po::variables_map& vm)
{
    parameters.timer.set_sigint_handler();
    parameters.messages_to_stdout = true;
    if (vm.count("time-limit"))
        parameters.timer.set_time_limit(vm["time-limit"].as<double>());
    if (vm.count("verbosity-level"))
        parameters.verbosity_level = vm["verbosity-level"].as<int>();
    if (vm.count("log"))
        parameters.log_path = vm["log"].as<std::string>();
    parameters.log_to_stderr = vm.count("log-to-stderr");
    if (vm.count("column-generation-messages"))
        parameters.column_generation_messages_path = vm["column-generation-messages"].as<std::string>();
    if (vm.count("milp-logs-prefix"))
        parameters.milp_logs_prefix = vm["milp-logs-prefix"].as<std::string>();
    if (vm.count("dual-pricing-instances-prefix"))
        parameters.dual_pricing_instances_prefix = vm["dual-pricing-instances-prefix"].as<std::string>();
    if (vm.count("json-search-tree"))
        parameters.json_search_tree_path = vm["json-search-tree"].as<std::string>();
    if (vm.count("output"))
        parameters.write_json_output = true;
    bool only_write_at_the_end = vm.count("only-write-at-the-end");
    if (!only_write_at_the_end) {

        std::string certificate_path = "";
        if (vm.count("certificate"))
            certificate_path = vm["certificate"].as<std::string>();

        std::string json_output_path = "";
        if (vm.count("output"))
            json_output_path = vm["output"].as<std::string>();

        parameters.new_solution_callback = [
            json_output_path,
            certificate_path](
                    const packingsolver::Output<Instance, Solution>& output)
        {
            if (!json_output_path.empty())
                output.write_json_output(json_output_path);
            if (!certificate_path.empty())
                output.solution_pool.best().write(certificate_path);
        };
    }
}

int main(int argc, char *argv[])
{
    try {
        po::options_description desc("Allowed options");
        desc.add_options()
            (",h", "Produce help message")

            ("input,", po::value<std::string>(), "Input path (JSON format; alternative to --items/--bins/--defects/--parameters, required for instances using resources)")
            ("items,i", po::value<std::string>(), "Items path")
            ("bins,b", po::value<std::string>(), "Bins path")
            ("defects,d", po::value<std::string>(), "Defects path")
            ("parameters", po::value<std::string>(), "Parameters path")

            ("bin-infinite-x", "")
            ("bin-infinite-y", "")
            ("bin-infinite-copies", "")
            ("bin-unweighted", "")
            ("item-infinite-copies", "")
            ("item-multiply-copies", po::value<ItemPos>(), "")
            ("unweighted", "")
            ("no-item-rotation", "")

            ("objective,f", po::value<Objective>(), "Objective")

            ("predefined,p", po::value<std::string>(), "")

            ("number-of-stages,", po::value<Counter>(), "")
            ("number-of-stages-unlimited,", "")
            ("cut-type,", po::value<rectangleguillotine::CutType>(), "")
            ("first-stage-orientation,", po::value<rectangleguillotine::CutOrientation>(), "")
            ("min1cut,", po::value<Length>(), "")
            ("minimum-distance-1-cuts,", po::value<Length>(), "")
            ("max1cut,", po::value<Length>(), "")
            ("maximum-distance-1-cuts,", po::value<Length>(), "")
            ("min2cut,", po::value<Length>(), "")
            ("minimum-distance-2-cuts,", po::value<Length>(), "")
            ("max2cut,", po::value<Length>(), "")
            ("maximum-distance-2-cuts,", po::value<Length>(), "")
            ("min-waste,", po::value<Length>(), "")
            ("minimum-waste-length,", po::value<Length>(), "")
            ("maximum-number-1-cuts,", po::value<Counter>(), "")
            ("maximum-number-2-cuts,", po::value<Counter>(), "")
            ("cut-through-defects", po::value<bool>(), "")
            ("cut-thickness", po::value<Length>(), "")
            ("leftover-value-type,", po::value<LeftoverValueType>(), "Leftover value type (variable-sized-bin-packing-with-leftovers): squared-area, depth")
            ("fixed-cutting-costs", po::value<std::vector<CuttingCost>>()->multitoken(), "")
            ("variable-cutting-costs", po::value<std::vector<CuttingCost>>()->multitoken(), "")
            ("waste-cost", po::value<CuttingCost>(), "")

            ("output,o", po::value<std::string>(), "Output path")
            ("certificate,c", po::value<std::string>(), "Certificate path")
            ("log,l", po::value<std::string>(), "Log path")
            ("column-generation-messages,", po::value<std::string>(), "Path of the file to write the messages of the column generation to")
            ("milp-logs-prefix,", po::value<std::string>(), "Prefix of the files to write the logs of the MILP solver to")
            ("dual-pricing-instances-prefix,", po::value<std::string>(), "Prefix of the files to export the instances of the dual pricing calls of the column generation to")
            ("time-limit,t", po::value<double>(), "Time limit in seconds")
            ("seed,s", po::value<Seed>(), "Seed (not used)")
            ("only-write-at-the-end,e", "Only write output and certificate files at the end")
            ("verbosity-level,v", po::value<int>(), "Verbosity level")
            ("log2stderr,w", "Write log in stderr")
            ("json-search-tree", po::value<std::string>(), "JSON search tree path")

            ("memory-limit,", po::value<Megabytes>(), "Memory limit in mebibytes (default: unlimited)")

            ("linear-programming-solver,", po::value<columngenerationsolver::SolverName>(), "set linear programming solver")
            ("optimization-mode,", po::value<OptimizationMode>(), "set optimization mode")
            ("reduce,", po::value<bool>(), "enable/disable instance reduction (preprocessing)")
            ("use-dual-feasible-functions,", po::value<bool>(), "force running the dual feasible functions bound/infeasibility check even if the instance has more items than the default criterion allows")
            ("use-tree-search,", po::value<bool>(), "enable tree search algorithm")
            ("tree-search-guides", po::value<std::vector<GuideId>>()->multitoken(), "set the guides of the tree search algorithm")
            ("tree-search-growth-factors", po::value<std::vector<double>>()->multitoken(), "set the queue growth factors of the tree search algorithm")
            ("use-tree-search-maximal-spaces,", po::value<bool>(), "enable tree search maximal spaces algorithm")
            ("use-column-generation-strips,", po::value<bool>(), "enable column generation strips algorithm")
            ("use-sequential-strips-onedimensional,", po::value<bool>(), "enable sequential strips onedimensional algorithm")
            ("use-tree-search-hypergraph-infinite-copies,", po::value<bool>(), "enable tree search hypergraph (infinite copies) algorithm")
            ("use-tree-search-hypergraph,", po::value<bool>(), "enable tree search hypergraph algorithm")
            ("tree-search-hypergraph-start-at-knapsack-goal,", po::value<bool>(), "start the thresholds of the tree search hypergraph algorithm at the knapsack goal")
            ("tree-search-hypergraph-use-widening,", po::value<bool>(), "run widening searches at the knapsack goal in the tree search hypergraph algorithm")
            ("use-milp-three-spaces,", po::value<bool>(), "enable MILP three spaces algorithm")
            ("milp-three-spaces-disable-heuristics,", po::value<bool>(), "disable the heuristics of the MILP solver in the MILP three spaces algorithm")
            ("use-milp-two-staged,", po::value<bool>(), "enable MILP two-staged algorithm")
            ("milp-two-staged-disable-heuristics,", po::value<bool>(), "disable the heuristics of the MILP solver in the MILP two-staged algorithm")
            ("use-benders-decomposition,", po::value<bool>(), "enable Benders decomposition algorithm")
            ("use-single-bin-feasibility,", po::value<bool>(), "enable the single bin feasibility algorithm")
            ("use-sequential-value-correction,", po::value<bool>(), "enable sequential-value-correction")
            ("use-column-generation,", po::value<bool>(), "enable column-generation")
            ("use-dichotomic-search,", po::value<bool>(), "enable dichotomic search")
            ("sequential-value-correction-restrict-bin-types,", po::value<bool>(), "")
            ("sequential-value-correction-scarce-item-types-profit-factor-exponent,", po::value<double>(), "")
            ("sequential-value-correction-initial-profit-relative-space-factor,", po::value<double>(), "")
            ("sequential-value-correction-minimum-fill-rate-spread,", po::value<double>(), "")
            ("sequential-value-correction-maximum-number-of-iterations-without-improvement,", po::value<Counter>(), "")
            ("column-generation-subproblem-tree-search-queue-size,", po::value<NodeId>(), "set column generation subproblem queue size")
            ("column-generation-intensified-subproblem-tree-search-queue-size,", po::value<NodeId>(), "set column generation intensified subproblem queue size")
            ("column-generation-subproblem-tree-search-maximal-spaces-queue-size,", po::value<NodeId>(), "set column generation subproblem maximal spaces queue size")
            ("column-generation-intensified-subproblem-tree-search-maximal-spaces-queue-size,", po::value<NodeId>(), "set column generation intensified subproblem maximal spaces queue size")
            ("column-generation-intensified-subproblem-use-milp-three-spaces,", po::value<bool>(), "use the MILP three spaces algorithm in the column generation intensified subproblems")
            ("column-generation-intensified-subproblem-use-column-generation-strips,", po::value<bool>(), "use the column generation strips algorithm in the column generation intensified subproblems")
            ("column-generation-intensified-subproblem-tree-search-hypergraph-number-of-operations-per-item,", po::value<Counter>(), "set column generation intensified subproblem tree search hypergraph number of operations per item")
            ("column-generation-intensified-subproblem-tree-search-hypergraph-infinite-copies-maximum-array-size,", po::value<Counter>(), "set column generation intensified subproblem tree search hypergraph infinite copies maximum array size")
            ("column-generation-subproblem-use-tree-search-hypergraph,", po::value<bool>(), "use the tree search hypergraph algorithm in the column generation subproblems")
            ("column-generation-maximum-number-of-node-cutting-plane-iterations,", po::value<Counter>(), "set the maximum number of cutting-plane iterations at the nodes of the column generation other than the root")
            ("column-generation-subproblem-tree-search-hypergraph-number-of-operations-per-item,", po::value<Counter>(), "")
            ("not-anytime-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-tree-search-maximal-spaces-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-number-of-iterations,", po::value<Counter>(), "")
            ("not-anytime-column-generation-strips-automatic-stop-factor,", po::value<double>(), "")
            ("sequential-value-correction-column-generation-strips-minimum-queue-size,", po::value<NodeId>(), "")
            ("sequential-value-correction-tree-search-hypergraph-minimum-queue-size,", po::value<NodeId>(), "")
            ("sequential-value-correction-tree-search-hypergraph-infinite-copies-minimum-queue-size,", po::value<NodeId>(), "")
            ("not-anytime-column-generation-strips-automatic-stop-minimum-number-of-nodes,", po::value<Counter>(), "")
            ("column-generation-strips-use-cutting-planes,", po::value<bool>(), "separate subset-row cuts in the column generation strips algorithm")
            ("not-anytime-tree-search-hypergraph-infinite-copies-maximum-array-size,", po::value<Counter>(), "")
            ("not-anytime-dichotomic-search-subproblem-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-tree-search-hypergraph-number-of-operations-per-item,", po::value<Counter>(), "")

            ("minimize-number-of-stages,", po::value<bool>(), "")
            ("group-identical-bins,", po::value<bool>(), "")
            ("sort-subplates,", po::value<bool>(), "")
            ;
        po::variables_map vm;
        po::store(po::parse_command_line(argc, argv, desc), vm);
        if (vm.count("help")) {
            std::cout << desc << std::endl;;
            return 1;
        }
        try {
            po::notify(vm);
        } catch (const po::required_option& e) {
            std::cout << desc << std::endl;;
            return 1;
        }

        // Build instance.

        InstanceBuilder instance_builder;

        if (vm.count("input")) {
            instance_builder.read(vm["input"].as<std::string>());
        } else if (vm.count("items")) {
            std::string instance_path = vm["items"].as<std::string>();
            if (fs::is_regular_file(instance_path)) {
                instance_path = "";
            } else if (fs::is_regular_file(instance_path + "_items.csv")) {
                instance_path = instance_path + "_";
            } else if (fs::is_regular_file(instance_path + "items.csv")) {
                instance_path = instance_path;
            } else if (fs::is_regular_file(instance_path + "/items.csv")) {
                instance_path = instance_path + "/";
            } else {
                throw std::invalid_argument("");
            }

            if (instance_path.empty()) {
                instance_builder.read_item_types(vm["items"].as<std::string>());
            } else {
                instance_builder.read_item_types(instance_path + "items.csv");
            }

            if (vm.count("bins")) {
                instance_builder.read_bin_types(vm["bins"].as<std::string>());
            } else {
                instance_builder.read_bin_types(instance_path + "bins.csv");
            }

            if (vm.count("defects")) {
                instance_builder.read_defects(vm["defects"].as<std::string>());
            } else if (fs::is_regular_file(instance_path + "defects.csv")) {
                instance_builder.read_defects(instance_path + "defects.csv");
            }

            if (vm.count("item-multiply-copies"))
                instance_builder.multiply_item_types_copies(vm["item-multiply-copies"].as<ItemPos>());
            if (vm.count("bin-infinite-x"))
                instance_builder.set_bin_types_infinite_x();
            if (vm.count("bin-infinite-y"))
                instance_builder.set_bin_types_infinite_y();
            if (vm.count("bin-infinite-copies"))
                instance_builder.set_bin_types_infinite_copies();
            if (vm.count("no-item-rotation"))
                instance_builder.set_item_types_oriented();
            if (vm.count("item-infinite-copies"))
                instance_builder.set_item_types_infinite_copies();
            if (vm.count("unweighted"))
                instance_builder.set_item_types_unweighted();
            if (vm.count("bin-unweighted"))
                instance_builder.set_bin_types_unweighted();

            if (vm.count("parameters")) {
                instance_builder.read_parameters(vm["parameters"].as<std::string>());
            } else if (fs::is_regular_file(instance_path + "parameters.csv")) {
                instance_builder.read_parameters(instance_path + "parameters.csv");
            }
        } else {
            std::cout << "Missing --input or --items." << std::endl
                << desc << std::endl;
            return 1;
        }

        if (vm.count("objective"))
            instance_builder.set_objective(vm["objective"].as<Objective>());
        if (vm.count("predefined"))
            instance_builder.set_predefined(vm["predefined"].as<std::string>());

        if (vm.count("number-of-stages"))
            instance_builder.set_number_of_stages(vm["number-of-stages"].as<Counter>());
        if (vm.count("number-of-stages-unlimited"))
            instance_builder.set_number_of_stages_unlimited();
        if (vm.count("cut-type"))
            instance_builder.set_cut_type(vm["cut-type"].as<CutType>());
        if (vm.count("first-stage-orientation"))
            instance_builder.set_first_stage_orientation(vm["first-stage-orientation"].as<CutOrientation>());
        if (vm.count("min1cut"))
            instance_builder.set_minimum_distance_1_cuts(vm["min1cut"].as<Length>());
        if (vm.count("minimum-distance-1-cuts"))
            instance_builder.set_minimum_distance_1_cuts(vm["minimum-distance-1-cuts"].as<Length>());
        if (vm.count("max1cut"))
            instance_builder.set_maximum_distance_1_cuts(vm["max1cut"].as<Length>());
        if (vm.count("maximum-distance-1-cuts"))
            instance_builder.set_maximum_distance_1_cuts(vm["maximum-distance-1-cuts"].as<Length>());
        if (vm.count("min2cut"))
            instance_builder.set_minimum_distance_2_cuts(vm["min2cut"].as<Length>());
        if (vm.count("minimum-distance-2-cuts"))
            instance_builder.set_minimum_distance_2_cuts(vm["minimum-distance-2-cuts"].as<Length>());
        if (vm.count("max2cut"))
            instance_builder.set_maximum_distance_2_cuts(vm["max2cut"].as<Length>());
        if (vm.count("maximum-distance-2-cuts"))
            instance_builder.set_maximum_distance_2_cuts(vm["maximum-distance-2-cuts"].as<Length>());
        if (vm.count("min-waste"))
            instance_builder.set_minimum_waste_length(vm["min-waste"].as<Length>());
        if (vm.count("minimum-waste-length"))
            instance_builder.set_minimum_waste_length(vm["minimum-waste-length"].as<Length>());
        if (vm.count("maximum-number-1-cuts"))
            instance_builder.set_maximum_number_1_cuts(vm["maximum-number-1-cuts"].as<Counter>());
        if (vm.count("maximum-number-2-cuts"))
            instance_builder.set_maximum_number_2_cuts(vm["maximum-number-2-cuts"].as<Counter>());
        if (vm.count("cut-through-defects"))
            instance_builder.set_cut_through_defects(vm["cut-through-defects"].as<bool>());
        if (vm.count("cut-thickness"))
            instance_builder.set_cut_thickness(vm["cut-thickness"].as<Length>());
        if (vm.count("leftover-value-type"))
            instance_builder.set_leftover_value_type(vm["leftover-value-type"].as<LeftoverValueType>());
        if (vm.count("fixed-cutting-costs")) {
            const auto& fixed_cutting_costs = vm["fixed-cutting-costs"].as<std::vector<CuttingCost>>();
            for (Counter stage_id = 0;
                    stage_id < (Counter)fixed_cutting_costs.size();
                    ++stage_id) {
                instance_builder.set_fixed_cutting_cost(stage_id, fixed_cutting_costs[stage_id]);
            }
        }
        if (vm.count("variable-cutting-costs")) {
            const auto& variable_cutting_costs = vm["variable-cutting-costs"].as<std::vector<CuttingCost>>();
            for (Counter stage_id = 0;
                    stage_id < (Counter)variable_cutting_costs.size();
                    ++stage_id) {
                instance_builder.set_variable_cutting_cost(stage_id, variable_cutting_costs[stage_id]);
            }
        }
        if (vm.count("waste-cost"))
            instance_builder.set_waste_cost(vm["waste-cost"].as<CuttingCost>());

        Instance instance = instance_builder.build();

        // Read algorithm parameters.

        OptimizeParameters parameters;
        read_args(parameters, vm);
        if (vm.count("linear-programming-solver"))
            parameters.linear_programming_solver_name = vm["linear-programming-solver"].as<columngenerationsolver::SolverName>();
        if (vm.count("optimization-mode"))
            parameters.optimization_mode = vm["optimization-mode"].as<OptimizationMode>();
        if (vm.count("memory-limit"))
            parameters.memory_limit_megabytes = vm["memory-limit"].as<Megabytes>();

        if (vm.count("reduce"))
            parameters.reduction_parameters.reduce = vm["reduce"].as<bool>();
        if (vm.count("use-dual-feasible-functions"))
            parameters.use_dual_feasible_functions = vm["use-dual-feasible-functions"].as<bool>();
        if (vm.count("use-tree-search"))
            parameters.use_tree_search = vm["use-tree-search"].as<bool>();
        if (vm.count("tree-search-guides"))
            parameters.tree_search_guides = vm["tree-search-guides"].as<std::vector<GuideId>>();
        if (vm.count("tree-search-growth-factors"))
            parameters.tree_search_growth_factors = vm["tree-search-growth-factors"].as<std::vector<double>>();
        if (vm.count("use-tree-search-maximal-spaces"))
            parameters.use_tree_search_maximal_spaces = vm["use-tree-search-maximal-spaces"].as<bool>();
        if (vm.count("use-column-generation-strips"))
            parameters.use_column_generation_strips = vm["use-column-generation-strips"].as<bool>();
        if (vm.count("use-sequential-strips-onedimensional"))
            parameters.use_sequential_strips_onedimensional = vm["use-sequential-strips-onedimensional"].as<bool>();
        if (vm.count("use-tree-search-hypergraph-infinite-copies"))
            parameters.use_tree_search_hypergraph_infinite_copies = vm["use-tree-search-hypergraph-infinite-copies"].as<bool>();
        if (vm.count("use-tree-search-hypergraph"))
            parameters.use_tree_search_hypergraph = vm["use-tree-search-hypergraph"].as<bool>();
        if (vm.count("tree-search-hypergraph-start-at-knapsack-goal"))
            parameters.tree_search_hypergraph_start_at_knapsack_goal = vm["tree-search-hypergraph-start-at-knapsack-goal"].as<bool>();
        if (vm.count("tree-search-hypergraph-use-widening"))
            parameters.tree_search_hypergraph_use_widening = vm["tree-search-hypergraph-use-widening"].as<bool>();
        if (vm.count("use-milp-three-spaces"))
            parameters.use_milp_three_spaces = vm["use-milp-three-spaces"].as<bool>();
        if (vm.count("milp-three-spaces-disable-heuristics"))
            parameters.milp_three_spaces_disable_heuristics = vm["milp-three-spaces-disable-heuristics"].as<bool>();
        if (vm.count("use-milp-two-staged"))
            parameters.use_milp_two_staged = vm["use-milp-two-staged"].as<bool>();
        if (vm.count("milp-two-staged-disable-heuristics"))
            parameters.milp_two_staged_disable_heuristics = vm["milp-two-staged-disable-heuristics"].as<bool>();
        if (vm.count("use-benders-decomposition"))
            parameters.use_benders_decomposition = vm["use-benders-decomposition"].as<bool>();
        if (vm.count("use-single-bin-feasibility"))
            parameters.use_single_bin_feasibility = vm["use-single-bin-feasibility"].as<bool>();
        if (vm.count("use-sequential-value-correction"))
            parameters.use_sequential_value_correction = vm["use-sequential-value-correction"].as<bool>();
        if (vm.count("use-column-generation"))
            parameters.use_column_generation = vm["use-column-generation"].as<bool>();
        if (vm.count("use-dichotomic-search"))
            parameters.use_dichotomic_search = vm["use-dichotomic-search"].as<bool>();

        if (vm.count("sequential-value-correction-restrict-bin-types"))
            parameters.sequential_value_correction_restrict_bin_types = vm["sequential-value-correction-restrict-bin-types"].as<bool>();
        if (vm.count("sequential-value-correction-scarce-item-types-profit-factor-exponent"))
            parameters.sequential_value_correction_scarce_item_types_profit_factor_exponent = vm["sequential-value-correction-scarce-item-types-profit-factor-exponent"].as<double>();
        if (vm.count("sequential-value-correction-initial-profit-relative-space-factor"))
            parameters.sequential_value_correction_initial_profit_relative_space_factor = vm["sequential-value-correction-initial-profit-relative-space-factor"].as<double>();
        if (vm.count("sequential-value-correction-minimum-fill-rate-spread"))
            parameters.sequential_value_correction_minimum_fill_rate_spread = vm["sequential-value-correction-minimum-fill-rate-spread"].as<double>();
        if (vm.count("sequential-value-correction-maximum-number-of-iterations-without-improvement"))
            parameters.sequential_value_correction_maximum_number_of_iterations_without_improvement = vm["sequential-value-correction-maximum-number-of-iterations-without-improvement"].as<Counter>();
        if (vm.count("column-generation-subproblem-tree-search-queue-size"))
            parameters.column_generation_subproblem_tree_search_queue_size = vm["column-generation-subproblem-tree-search-queue-size"].as<NodeId>();
        if (vm.count("column-generation-intensified-subproblem-tree-search-queue-size"))
            parameters.column_generation_intensified_subproblem_tree_search_queue_size = vm["column-generation-intensified-subproblem-tree-search-queue-size"].as<NodeId>();
        if (vm.count("column-generation-subproblem-tree-search-maximal-spaces-queue-size"))
            parameters.column_generation_subproblem_tree_search_maximal_spaces_queue_size = vm["column-generation-subproblem-tree-search-maximal-spaces-queue-size"].as<NodeId>();
        if (vm.count("column-generation-intensified-subproblem-tree-search-maximal-spaces-queue-size"))
            parameters.column_generation_intensified_subproblem_tree_search_maximal_spaces_queue_size = vm["column-generation-intensified-subproblem-tree-search-maximal-spaces-queue-size"].as<NodeId>();
        if (vm.count("column-generation-intensified-subproblem-use-milp-three-spaces"))
            parameters.column_generation_intensified_subproblem_use_milp_three_spaces = vm["column-generation-intensified-subproblem-use-milp-three-spaces"].as<bool>();
        if (vm.count("column-generation-intensified-subproblem-use-column-generation-strips"))
            parameters.column_generation_intensified_subproblem_use_column_generation_strips = vm["column-generation-intensified-subproblem-use-column-generation-strips"].as<bool>();
        if (vm.count("column-generation-intensified-subproblem-tree-search-hypergraph-number-of-operations-per-item"))
            parameters.column_generation_intensified_subproblem_tree_search_hypergraph_number_of_operations_per_item = vm["column-generation-intensified-subproblem-tree-search-hypergraph-number-of-operations-per-item"].as<Counter>();
        if (vm.count("column-generation-intensified-subproblem-tree-search-hypergraph-infinite-copies-maximum-array-size"))
            parameters.column_generation_intensified_subproblem_tree_search_hypergraph_infinite_copies_maximum_array_size = vm["column-generation-intensified-subproblem-tree-search-hypergraph-infinite-copies-maximum-array-size"].as<Counter>();
        if (vm.count("column-generation-subproblem-use-tree-search-hypergraph"))
            parameters.column_generation_subproblem_use_tree_search_hypergraph = vm["column-generation-subproblem-use-tree-search-hypergraph"].as<bool>();
        if (vm.count("column-generation-maximum-number-of-node-cutting-plane-iterations"))
            parameters.column_generation_maximum_number_of_node_cutting_plane_iterations = vm["column-generation-maximum-number-of-node-cutting-plane-iterations"].as<Counter>();
        if (vm.count("column-generation-subproblem-tree-search-hypergraph-number-of-operations-per-item"))
            parameters.column_generation_subproblem_tree_search_hypergraph_number_of_operations_per_item = vm["column-generation-subproblem-tree-search-hypergraph-number-of-operations-per-item"].as<Counter>();
        if (vm.count("not-anytime-tree-search-queue-size"))
            parameters.not_anytime_tree_search_queue_size = vm["not-anytime-tree-search-queue-size"].as<Counter>();
        if (vm.count("sequential-value-correction-column-generation-strips-minimum-queue-size"))
            parameters.sequential_value_correction_column_generation_strips_minimum_queue_size = vm["sequential-value-correction-column-generation-strips-minimum-queue-size"].as<NodeId>();
        if (vm.count("sequential-value-correction-tree-search-hypergraph-minimum-queue-size"))
            parameters.sequential_value_correction_tree_search_hypergraph_minimum_queue_size = vm["sequential-value-correction-tree-search-hypergraph-minimum-queue-size"].as<NodeId>();
        if (vm.count("sequential-value-correction-tree-search-hypergraph-infinite-copies-minimum-queue-size"))
            parameters.sequential_value_correction_tree_search_hypergraph_infinite_copies_minimum_queue_size = vm["sequential-value-correction-tree-search-hypergraph-infinite-copies-minimum-queue-size"].as<NodeId>();
        if (vm.count("not-anytime-column-generation-strips-automatic-stop-factor"))
            parameters.not_anytime_column_generation_strips_automatic_stop_factor = vm["not-anytime-column-generation-strips-automatic-stop-factor"].as<double>();
        if (vm.count("not-anytime-column-generation-strips-automatic-stop-minimum-number-of-nodes"))
            parameters.not_anytime_column_generation_strips_automatic_stop_minimum_number_of_nodes = vm["not-anytime-column-generation-strips-automatic-stop-minimum-number-of-nodes"].as<Counter>();
        if (vm.count("column-generation-strips-use-cutting-planes"))
            parameters.column_generation_strips_use_cutting_planes = vm["column-generation-strips-use-cutting-planes"].as<bool>();
        if (vm.count("not-anytime-tree-search-maximal-spaces-queue-size"))
            parameters.not_anytime_tree_search_maximal_spaces_queue_size = vm["not-anytime-tree-search-maximal-spaces-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"))
            parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = vm["not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size"))
            parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = vm["not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-number-of-iterations"))
            parameters.not_anytime_sequential_value_correction_number_of_iterations = vm["not-anytime-sequential-value-correction-number-of-iterations"].as<Counter>();
        if (vm.count("not-anytime-tree-search-hypergraph-infinite-copies-maximum-array-size"))
            parameters.not_anytime_tree_search_hypergraph_infinite_copies_maximum_array_size = vm["not-anytime-tree-search-hypergraph-infinite-copies-maximum-array-size"].as<Counter>();
        if (vm.count("not-anytime-dichotomic-search-subproblem-tree-search-queue-size"))
            parameters.not_anytime_dichotomic_search_subproblem_tree_search_queue_size = vm["not-anytime-dichotomic-search-subproblem-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-tree-search-hypergraph-number-of-operations-per-item"))
            parameters.not_anytime_tree_search_hypergraph_number_of_operations_per_item = vm["not-anytime-tree-search-hypergraph-number-of-operations-per-item"].as<Counter>();
        const rectangleguillotine::Output output = optimize(instance, parameters);

        if (vm.count("output"))
            output.write_json_output(vm["output"].as<std::string>());

        Solution solution = output.solution_pool.best();
        if (vm.count("minimize-number-of-stages")
                && vm["minimize-number-of-stages"].as<bool>()) {
            solution = minimize_number_of_stages(solution);
        }
        if (vm.count("group-identical-bins")
                && vm["group-identical-bins"].as<bool>()) {
            GroupIdenticalBinsOutput gib_output = group_identical_bins(solution);
            solution = gib_output.solution_pool.best();
        }
        if (vm.count("sort-subplates")
                && vm["sort-subplates"].as<bool>()) {
            solution = sort_subplates(solution);
        }

        if (vm.count("certificate"))
            solution.write(vm["certificate"].as<std::string>());

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
