#include "packingsolver/onedimensional/optimize.hpp"
#include "packingsolver/onedimensional/post_process.hpp"
#include "packingsolver/onedimensional/instance_builder.hpp"

#include <boost/program_options.hpp>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::onedimensional;
namespace po = boost::program_options;
namespace fs = boost::filesystem;

void read_args(
        packingsolver::Parameters<Instance, Solution, onedimensional::Output>& parameters,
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
    if (vm.count("mps-prefix"))
        parameters.mps_prefix = vm["mps-prefix"].as<std::string>();
    parameters.log_to_stderr = vm.count("log-to-stderr");
    if (vm.count("column-generation-messages"))
        parameters.column_generation_messages_path = vm["column-generation-messages"].as<std::string>();
    if (vm.count("milp-logs-prefix"))
        parameters.milp_logs_prefix = vm["milp-logs-prefix"].as<std::string>();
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
        // Parse program options
        po::options_description desc("Allowed options");
        desc.add_options()
            (",h", "Produce help message")

            ("input,", po::value<std::string>(), "Input path (JSON format; alternative to --items/--bins/--parameters, required for instances using resources)")
            ("items,i", po::value<std::string>(), "Items path")
            ("bins,b", po::value<std::string>(), "Bins path")
            ("parameters", po::value<std::string>(), "Parameters path")

            ("bin-infinite-x", "")
            ("bin-infinite-y", "")
            ("bin-infinite-copies", "")
            ("bin-unweighted", "")
            ("item-infinite-copies", "")
            ("unweighted", "")
            ("no-item-rotation", "")

            ("objective,f", po::value<Objective>(), "Objective")
            ("bin-packing-goal,", po::value<BinPos>(), "goal of the bin-packing objective: stop as soon as a solution with at most this number of bins is found")
            ("knapsack-goal,", po::value<Profit>(), "goal of the knapsack objective: stop as soon as a solution with at least this profit is found")
            ("variable-sized-bin-packing-goal,", po::value<Profit>(), "goal of the variable-sized-bin-packing objective: stop as soon as a solution with at most this cost is found")
            ("item-item-minimum-spacing,", po::value<Length>(), "minimum spacing between two consecutive items of a bin")

            ("output,o", po::value<std::string>(), "Output path")
            ("certificate,c", po::value<std::string>(), "Certificate path")
            ("log,l", po::value<std::string>(), "Log path")
            ("column-generation-messages,", po::value<std::string>(), "Path of the file to write the messages of the column generation to")
            ("milp-logs-prefix,", po::value<std::string>(), "Prefix of the files to write the logs of the MILP solver to")
            ("mps-prefix,", po::value<std::string>(), "Prefix of the MPS file(s) to export the model(s) of every MILP solved during the search to, before solving each one")
            ("time-limit,t", po::value<double>(), "Time limit in seconds")
            ("seed,s", po::value<Seed>(), "Seed (not used)")
            ("only-write-at-the-end,e", "Only write output and certificate files at the end")
            ("verbosity-level,v", po::value<int>(), "Verbosity level")
            ("log2stderr,w", "Write log in stderr")

            ("memory-limit,", po::value<Megabytes>(), "Memory limit in mebibytes (default: unlimited)")

            ("linear-programming-solver,", po::value<columngenerationsolver::SolverName>(), "set linear programming solver")
            ("optimization-mode,", po::value<OptimizationMode>(), "set optimization mode")
            ("use-dual-feasible-functions,", po::value<bool>(), "force running the dual feasible functions bound/infeasibility check even if the instance has more items than the default criterion allows")
            ("use-tree-search,", po::value<bool>(), "enable tree search algorithm")
            ("use-sequential-value-correction,", po::value<bool>(), "enable sequential-value-correction")
            ("use-column-generation,", po::value<bool>(), "enable column-generation")
            ("use-dichotomic-search,", po::value<bool>(), "enable dichotomic search")
            ("use-milp-assignment,", po::value<bool>(), "enable MILP assignment algorithm")
            ("use-multiplicity-enumeration,", po::value<bool>(), "enable multiplicity enumeration algorithm")
            ("sequential-value-correction-number-of-iterations,", po::value<Counter>(), "set sequential value correction number of iterations")
            ("sequential-value-correction-restrict-bin-types,", po::value<bool>(), "")
            ("sequential-value-correction-scarce-item-types-profit-factor-exponent,", po::value<double>(), "")
            ("sequential-value-correction-initial-profit-relative-space-factor,", po::value<double>(), "")
            ("sequential-value-correction-minimum-fill-rate-spread,", po::value<double>(), "")
            ("sequential-value-correction-maximum-number-of-iterations-without-improvement,", po::value<Counter>(), "")
            ("sequential-value-correction-fractional-copies,", po::value<bool>(), "with pattern costs, add the copies whose profit is reduced to the knapsack problems of the sequential value correction")
            ("column-generation-subproblem-tree-search-queue-size,", po::value<NodeId>(), "set column generation subproblem queue size")
            ("multiplicity-enumeration-maximum-number-of-patterns,", po::value<BinPos>(), "set the maximum number of patterns of the multiplicity enumeration (-1 for no limit)")
            ("column-generation-pattern-branching,", po::value<bool>(), "with pattern costs, branch on the number of copies of the patterns")
            ("column-generation-pattern-branching-tie-break-setup-paid,", po::value<bool>(), "with pattern costs, break branching ties by the setup paid")
            ("dynamic-programming-subset-sum-maximum-size,", po::value<Counter>(), "set the maximum size of the dynamic programming of subset sum problems")
            ("dynamic-programming-knapsack-maximum-number-of-states,", po::value<Counter>(), "set the maximum number of states of the dynamic programming of knapsack problems")
            ("multiple-choice-knapsack-maximum-number-of-states,", po::value<Counter>(), "set the maximum number of states of the multiple-choice knapsack algorithm")
            ("not-anytime-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-number-of-iterations,", po::value<Counter>(), "")
            ("not-anytime-dichotomic-search-subproblem-tree-search-queue-size,", po::value<Counter>(), "")

            ("group-identical-bins,", po::value<bool>(), "")
            ("reduce,", po::value<bool>(), "enable/disable instance reduction (preprocessing)")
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
                throw std::invalid_argument(FUNC_SIGNATURE);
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

            if (vm.count("bin-infinite-copies"))
                instance_builder.set_bin_types_infinite_copies();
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
        if (vm.count("bin-packing-goal"))
            instance_builder.set_bin_packing_goal(vm["bin-packing-goal"].as<BinPos>());
        if (vm.count("knapsack-goal"))
            instance_builder.set_knapsack_goal(vm["knapsack-goal"].as<Profit>());
        if (vm.count("variable-sized-bin-packing-goal"))
            instance_builder.set_variable_sized_bin_packing_goal(vm["variable-sized-bin-packing-goal"].as<Profit>());
        if (vm.count("item-item-minimum-spacing"))
            instance_builder.set_item_item_minimum_spacing(vm["item-item-minimum-spacing"].as<Length>());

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

        if (vm.count("use-dual-feasible-functions"))
            parameters.use_dual_feasible_functions = vm["use-dual-feasible-functions"].as<bool>();
        if (vm.count("use-tree-search"))
            parameters.use_tree_search = vm["use-tree-search"].as<bool>();
        if (vm.count("use-sequential-value-correction"))
            parameters.use_sequential_value_correction = vm["use-sequential-value-correction"].as<bool>();
        if (vm.count("use-column-generation"))
            parameters.use_column_generation = vm["use-column-generation"].as<bool>();
        if (vm.count("use-dichotomic-search"))
            parameters.use_dichotomic_search = vm["use-dichotomic-search"].as<bool>();
        if (vm.count("use-milp-assignment"))
            parameters.use_milp_assignment = vm["use-milp-assignment"].as<bool>();
        if (vm.count("use-multiplicity-enumeration"))
            parameters.use_multiplicity_enumeration = vm["use-multiplicity-enumeration"].as<bool>();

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
        if (vm.count("sequential-value-correction-fractional-copies"))
            parameters.sequential_value_correction_fractional_copies = vm["sequential-value-correction-fractional-copies"].as<bool>();
        if (vm.count("column-generation-subproblem-tree-search-queue-size"))
            parameters.column_generation_subproblem_tree_search_queue_size = vm["column-generation-subproblem-tree-search-queue-size"].as<NodeId>();
        if (vm.count("multiplicity-enumeration-maximum-number-of-patterns"))
            parameters.multiplicity_enumeration_maximum_number_of_patterns = vm["multiplicity-enumeration-maximum-number-of-patterns"].as<BinPos>();
        if (vm.count("column-generation-pattern-branching"))
            parameters.column_generation_pattern_branching = vm["column-generation-pattern-branching"].as<bool>();
        if (vm.count("column-generation-pattern-branching-tie-break-setup-paid"))
            parameters.column_generation_pattern_branching_tie_break_setup_paid = vm["column-generation-pattern-branching-tie-break-setup-paid"].as<bool>();
        if (vm.count("dynamic-programming-subset-sum-maximum-size"))
            parameters.dynamic_programming_subset_sum_maximum_size = vm["dynamic-programming-subset-sum-maximum-size"].as<Counter>();
        if (vm.count("dynamic-programming-knapsack-maximum-number-of-states"))
            parameters.dynamic_programming_knapsack_maximum_number_of_states = vm["dynamic-programming-knapsack-maximum-number-of-states"].as<Counter>();
        if (vm.count("multiple-choice-knapsack-maximum-number-of-states"))
            parameters.multiple_choice_knapsack_maximum_number_of_states = vm["multiple-choice-knapsack-maximum-number-of-states"].as<Counter>();
        if (vm.count("not-anytime-tree-search-queue-size"))
            parameters.not_anytime_tree_search_queue_size = vm["not-anytime-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"))
            parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = vm["not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-number-of-iterations"))
            parameters.not_anytime_sequential_value_correction_number_of_iterations = vm["not-anytime-sequential-value-correction-number-of-iterations"].as<Counter>();
        if (vm.count("not-anytime-dichotomic-search-subproblem-tree-search-queue-size"))
            parameters.not_anytime_dichotomic_search_subproblem_tree_search_queue_size = vm["not-anytime-dichotomic-search-subproblem-tree-search-queue-size"].as<Counter>();
        if (vm.count("reduce"))
            parameters.reduction_parameters.reduce = vm["reduce"].as<bool>();
        const onedimensional::Output output = optimize(instance, parameters);

        if (vm.count("output"))
            output.write_json_output(vm["output"].as<std::string>());

        Solution solution = output.solution_pool.best();
        if (vm.count("group-identical-bins")) {
            GroupIdenticalBinsOutput gib_output = group_identical_bins(solution);
            solution = gib_output.solution_pool.best();
        }

        if (vm.count("certificate"))
            solution.write(vm["certificate"].as<std::string>());

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
