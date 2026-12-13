#include "packingsolver/box/optimize.hpp"
#include "packingsolver/box/post_process.hpp"
#include "packingsolver/box/instance_builder.hpp"

#include <boost/program_options.hpp>
#include <boost/filesystem.hpp>

using namespace packingsolver;
using namespace packingsolver::box;
namespace po = boost::program_options;
namespace fs = boost::filesystem;

void read_args(
        packingsolver::Parameters<Instance, Solution, box::Output>& parameters,
        const po::variables_map& vm)
{
    parameters.timer.set_sigint_handler();
    parameters.messages_to_stdout = true;
    if (vm.count("time-limit"))
        parameters.timer.set_time_limit(vm["time-limit"].as<double>());
    if (vm.count("verbosity-level"))
        parameters.verbosity_level = vm["verbosity-level"].as<int>();
    if (vm.count("log2stderr"))
        parameters.log_to_stderr = vm["log-to-stderr"].as<bool>();
    if (vm.count("log"))
        parameters.log_path = vm["log"].as<std::string>();
    if (vm.count("json-search-tree"))
        parameters.json_search_tree_path = vm["json-search-tree"].as<std::string>();
    parameters.log_to_stderr = vm.count("log-to-stderr");
    if (vm.count("column-generation-messages"))
        parameters.column_generation_messages_path = vm["column-generation-messages"].as<std::string>();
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
            ("item-profits-auto", "")
            ("unweighted", "")
            ("no-item-rotation", "")

            ("objective,f", po::value<Objective>(), "Objective")
            ("leftover-mode,", po::value<box::LeftoverMode>(), "Leftover mode (bin-packing-with-leftovers): X, Y, Z, XY, XZ, YZ, XYZ, XYCut, XZCut, YZCut, XYZCut, Staircase")
            ("leftover-value-type,", po::value<LeftoverValueType>(), "Leftover value type (bin-packing-with-leftovers): area, depth")
            ("leftover-all-bins", po::value<bool>(), "also compare the leftover values of all the bins")
            ("static-stability", po::value<bool>(), "require the solutions to be in static mechanical equilibrium")

            ("output,o", po::value<std::string>(), "Output path")
            ("certificate,c", po::value<std::string>(), "Certificate path")
            ("log,l", po::value<std::string>(), "Log path")
            ("column-generation-messages,", po::value<std::string>(), "Path of the file to write the messages of the column generation to")
            ("time-limit,t", po::value<double>(), "Time limit in seconds")
            ("seed,s", po::value<Seed>(), "Seed (not used)")
            ("only-write-at-the-end,e", "Only write output and certificate files at the end")
            ("verbosity-level,v", po::value<int>(), "Verbosity level")
            ("log-to-stderr,w", "Write log in stderr")
            ("json-search-tree", po::value<std::string>(), "JSON search tree path")

            ("memory-limit,", po::value<Megabytes>(), "Memory limit in mebibytes (default: unlimited)")

            ("reduce,", po::value<bool>(), "enable/disable instance reduction (preprocessing)")

            ("linear-programming-solver,", po::value<columngenerationsolver::SolverName>(), "set linear programming solver")
            ("optimization-mode,", po::value<OptimizationMode>(), "set optimization mode")
            ("use-dual-feasible-functions,", po::value<bool>(), "force running the dual feasible functions bound/infeasibility check even if the instance has more items than the default criterion allows")
            ("use-tree-search,", po::value<bool>(), "enable tree search algorithm")
            ("use-tree-search-maximal-spaces,", po::value<bool>(), "enable tree search with maximal spaces")
            ("use-sequential-value-correction,", po::value<bool>(), "enable sequential-value-correction")
            ("use-column-generation,", po::value<bool>(), "enable column-generation")
            ("use-dichotomic-search,", po::value<bool>(), "enable dichotomic search")
            ("sequential-value-correction-restrict-bin-types,", po::value<bool>(), "")
            ("sequential-value-correction-scarce-item-types-profit-factor-exponent,", po::value<double>(), "")
            ("sequential-value-correction-initial-profit-relative-space-factor,", po::value<double>(), "")
            ("sequential-value-correction-minimum-fill-rate-spread,", po::value<double>(), "")
            ("sequential-value-correction-maximum-number-of-iterations-without-improvement,", po::value<Counter>(), "")
            ("column-generation-subproblem-tree-search-queue-size,", po::value<NodeId>(), "set column generation subproblem queue size")
            ("column-generation-subproblem-tree-search-maximal-spaces-queue-size,", po::value<NodeId>(), "set column generation subproblem maximal spaces queue size")
            ("post-process-last-bin-maximum-number-of-items,", po::value<ItemPos>(), "re-optimize the last bin in the post-process only if it contains fewer items")
            ("not-anytime-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-tree-search-maximal-spaces-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size,", po::value<Counter>(), "")
            ("not-anytime-sequential-value-correction-number-of-iterations,", po::value<Counter>(), "")
            ("not-anytime-dichotomic-search-subproblem-tree-search-queue-size,", po::value<Counter>(), "")

            ("group-identical-bins,", po::value<bool>(), "")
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

            if (vm.count("bin-infinite-x"))
                instance_builder.set_bin_types_infinite_x();
            if (vm.count("bin-infinite-y"))
                instance_builder.set_bin_types_infinite_y();
            if (vm.count("bin-infinite-copies"))
                instance_builder.set_bin_types_infinite_copies();
            if (vm.count("item-infinite-copies"))
                instance_builder.set_item_types_infinite_copies();
            if (vm.count("no-item-rotation"))
                instance_builder.set_item_types_oriented();
            if (vm.count("unweighted"))
                instance_builder.set_item_types_unweighted();
            if (vm.count("bin-unweighted"))
                instance_builder.set_bin_types_unweighted();
            if (vm.count("item-profits-auto"))
                instance_builder.set_item_types_profits_auto();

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
        if (vm.count("leftover-mode"))
            instance_builder.set_leftover_mode(vm["leftover-mode"].as<box::LeftoverMode>());
        if (vm.count("leftover-value-type"))
            instance_builder.set_leftover_value_type(vm["leftover-value-type"].as<LeftoverValueType>());
        if (vm.count("leftover-all-bins"))
            instance_builder.set_leftover_all_bins(vm["leftover-all-bins"].as<bool>());
        if (vm.count("static-stability"))
            instance_builder.set_static_stability(vm["static-stability"].as<bool>());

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
        if (vm.count("use-tree-search-maximal-spaces"))
            parameters.use_tree_search_maximal_spaces = vm["use-tree-search-maximal-spaces"].as<bool>();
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
        if (vm.count("column-generation-subproblem-tree-search-maximal-spaces-queue-size"))
            parameters.column_generation_subproblem_tree_search_maximal_spaces_queue_size = vm["column-generation-subproblem-tree-search-maximal-spaces-queue-size"].as<NodeId>();
        if (vm.count("post-process-last-bin-maximum-number-of-items"))
            parameters.post_process_last_bin_maximum_number_of_items = vm["post-process-last-bin-maximum-number-of-items"].as<ItemPos>();
        if (vm.count("not-anytime-tree-search-queue-size"))
            parameters.not_anytime_tree_search_queue_size = vm["not-anytime-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-tree-search-maximal-spaces-queue-size"))
            parameters.not_anytime_tree_search_maximal_spaces_queue_size = vm["not-anytime-tree-search-maximal-spaces-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"))
            parameters.not_anytime_sequential_value_correction_subproblem_tree_search_queue_size = vm["not-anytime-sequential-value-correction-subproblem-tree-search-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size"))
            parameters.not_anytime_sequential_value_correction_subproblem_tree_search_maximal_spaces_queue_size = vm["not-anytime-sequential-value-correction-subproblem-tree-search-maximal-spaces-queue-size"].as<Counter>();
        if (vm.count("not-anytime-sequential-value-correction-number-of-iterations"))
            parameters.not_anytime_sequential_value_correction_number_of_iterations = vm["not-anytime-sequential-value-correction-number-of-iterations"].as<Counter>();
        if (vm.count("not-anytime-dichotomic-search-subproblem-tree-search-queue-size"))
            parameters.not_anytime_dichotomic_search_subproblem_tree_search_queue_size = vm["not-anytime-dichotomic-search-subproblem-tree-search-queue-size"].as<Counter>();

        const box::Output output = optimize(instance, parameters);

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
