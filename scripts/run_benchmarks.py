import os
import csv
import argparse
import sys
import signal
import datetime


def run_command(command):
    print(command)
    status = os.system(command)
    # Stop the benchmark if it is interrupted (Ctrl+C); otherwise, a failed
    # instance (e.g. which exceeds the memory limit) doesn't prevent running
    # the next ones.
    if os.WIFSIGNALED(status) and os.WTERMSIG(status) == signal.SIGINT:
        sys.exit(1)
    if os.WIFEXITED(status) and os.WEXITSTATUS(status) == 128 + signal.SIGINT:
        sys.exit(1)
    if status != 0:
        print("Command failed with status " + str(status) + ".")
    print()


rectangleguillotine_main = os.path.join(
        "install",
        "bin",
        "packingsolver_rectangleguillotine")

rectangle_main = os.path.join(
        "install",
        "bin",
        "packingsolver_rectangle")

boxstacks_main = os.path.join(
        "install",
        "bin",
        "packingsolver_boxstacks")

box_main = os.path.join(
        "install",
        "bin",
        "packingsolver_box")

onedimensional_main = os.path.join(
        "install",
        "bin",
        "packingsolver_onedimensional")

irregular_main = os.path.join(
        "install",
        "bin",
        "packingsolver_irregular")

# Benchmarks of the 'variable-sized-bin-packing-cutting-cost' objective on the
# instances of Umetani et al.: CSV file of the instances in
# 'data/onedimensional', and time limit in seconds.
ONEDIMENSIONAL_CUTTING_COST_BENCHMARKS = {
    "onedimensional_setup_cost_fiber": (
        "data_setup_cost_fiber.csv", 60),
    "onedimensional_setup_cost_cutgen": (
        "data_setup_cost_cutgen.csv", 10),
    "onedimensional_pattern_minimization_fiber": (
        "data_pattern_minimization_fiber.csv", 60),
    "onedimensional_pattern_minimization_cutgen": (
        "data_pattern_minimization_cutgen.csv", 60),
}


if __name__ == "__main__":

    parser = argparse.ArgumentParser(
            prog='run_benchmarks',
            usage='%(prog)s [options]')
    parser.add_argument('benchmark', help='benchmark to run')
    parser.add_argument(
            '--sub',
            help='sub-benchmark',
            default=None)
    parser.add_argument(
            '--directory',
            help='benchmark directory',
            default="benchmark_results")
    parser.add_argument('--name', help='output directory', default=None)
    parser.add_argument('--options', help='options', default="")
    parser.add_argument(
            '--memory-limit',
            type=float,
            help='memory limit of each command, in GB (0: no limit)',
            default=16)
    args = parser.parse_args()

    # The limit of the address space of this process is inherited by the
    # commands it runs: a command which exceeds it fails with
    # 'std::bad_alloc' instead of being killed by the OOM killer, which may
    # also kill other processes.
    if args.memory_limit > 0:
        import resource
        memory_limit = int(args.memory_limit * 1024 ** 3)
        resource.setrlimit(resource.RLIMIT_AS, (memory_limit, memory_limit))

    benchmark = args.benchmark
    options = args.options
    output_directory = os.path.join(args.directory, benchmark)
    if args.name:
        output_directory = os.path.join(output_directory, args.name)
    else:
        date = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
        output_directory = os.path.join(output_directory, date)


    if benchmark == "rectangleguillotine_roadef2018":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_roadef2018.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if args.sub and args.sub != row["Dataset"][-1]:
                    continue

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective bin-packing-with-leftovers"
                        + " --predefined roadef2018"
                        + "  --optimization-mode anytime"
                        + " --use-tree-search 1"
                        + " --time-limit 3600"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_uo":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_uo.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                column_generation_messages_path = os.path.join(
                        output_directory,
                        row["Path"] + "_column_generation.log")

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined UO"
                        + "  --time-limit 1800"
                        + " --optimization-mode exact"
                        + "  --column-generation-messages \"" + column_generation_messages_path + "\""
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_ur":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_ur.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                column_generation_messages_path = os.path.join(
                        output_directory,
                        row["Path"] + "_column_generation.log")

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined UR"
                        + "  --time-limit 1800"
                        + " --optimization-mode exact"
                        + "  --column-generation-messages \"" + column_generation_messages_path + "\""
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3nho":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3nho.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3NHO"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3nhr":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3nhr.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3NHR"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_ur_cui2004":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_ur_cui2004.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                column_generation_messages_path = os.path.join(
                        output_directory,
                        row["Path"] + "_column_generation.log")

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "_items.csv\""
                        + "  --bins \"" + instance_path + "_bins.csv\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined UR"
                        + " --cut-type exact"
                        + " --first-stage-orientation any"
                        + "  --time-limit 120"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\""
                        + "  --column-generation-messages \"" + column_generation_messages_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_long2020":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_long2020.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if args.sub and args.sub != row["Dataset"][-1]:
                    continue

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3NVO"
                        + " --maximum-number-2-cuts 1"
                        + "  --time-limit 5"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3hao_cintra2008":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3hao_cintra2008.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3HAO"
                        + "  --time-limit 5"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3hao_imahori2005":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3hao_imahori2005.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3HAO"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3hvo_alvarez2002":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3hvo_alvarez2002.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3HVO"
                        + "  --time-limit 5"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_bin_packing_3hvo_others":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_3hvo_others.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + " --predefined 3HVO"
                        + "  --time-limit 5"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_variable_sized_bin_packing_2nho_cintra2008":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_variable_sized_bin_packing_2nho_cintra2008.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                column_generation_messages_path = os.path.join(
                        output_directory,
                        row["Path"] + "_column_generation.log")

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective variable-sized-bin-packing"
                        + " --predefined 2NHO"
                        + "  --time-limit 30"
                        + "  --column-generation-messages \"" + column_generation_messages_path + "\""
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_variable_sized_bin_packing_2nhr_cintra2008":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_variable_sized_bin_packing_2nhr_cintra2008.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                column_generation_messages_path = os.path.join(
                        output_directory,
                        row["Path"] + "_column_generation.log")

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective variable-sized-bin-packing"
                        + " --predefined 2NHR"
                        + "  --time-limit 30"
                        + "  --column-generation-messages \"" + column_generation_messages_path + "\""
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_3nvo_alvarez2002":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_3nvo_alvarez2002.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + " --predefined 3NVO"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_3nvo_cui2015":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_3nvo_cui2015.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + " --predefined 3NVO"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_3hao_others":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_3hao_others.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + " --predefined 3HAO"
                        + "  --time-limit 2"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_3hao_cui2008":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_3hao_cui2008.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                if row["Options"] == "unweighted":
                    s = "_unweighted"
                    options = " --unweighted"
                else:
                    s = ""
                    options = ""

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + options
                        + " --predefined 3HAO"
                        + "  --time-limit 180"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_2nho_2nvo_others":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_2nho_2nvo_others.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                if row["Options"] == "Horizontal":
                    s = "_horizontal"
                    options = " --predefined 2NHO"
                else:
                    s = "_vertical"
                    options = " --predefined 2NVO"

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + options
                        + "  --time-limit 3"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_2nho_2nvo_alvarez2002":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_2nho_2nvo_alvarez2002.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                if row["Options"] == "Horizontal":
                    s = "_horizontal"
                    options = " --predefined 2NHO"
                else:
                    s = "_vertical"
                    options = " --predefined 2NVO"

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + options
                        + "  --time-limit 5"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangleguillotine_knapsack_2nho_2nvo_hifi2012":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_2nho_2nvo_hifi2012.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                if row["Options"] == "Horizontal":
                    s = "_horizontal"
                    options = " --predefined 2NHO"
                else:
                    s = "_vertical"
                    options = " --predefined 2NVO"

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + s + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangleguillotine_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + options
                        + "  --time-limit 300"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_knapsack_oriented":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_oriented.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + " --no-item-rotation"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_knapsack_rotation":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_rotation.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_knapsack_oriented_egeblad2009":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_oriented_egeblad2009.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + " --no-item-rotation"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_knapsack_rotation_egeblad2009":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_knapsack_rotation_egeblad2009.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_bin_packing_oriented":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_oriented.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if not row["Path"]:
                    break

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --no-item-rotation"
                        + " --objective bin-packing"
                        + "  --optimization-mode not-anytime"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_bin_packing_rotation":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_bin_packing_rotation.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if not row["Path"]:
                    break

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + "  --optimization-mode not-anytime"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "rectangle_variable_sized_bin_packing_oriented_pisinger2005":

        datacsv_path = os.path.join(
                "data",
                "rectangle",
                "data_variable_sized_bin_packing_oriented_pisinger2005.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if not row["Path"]:
                    break

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        rectangle_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --bin-unweighted"
                        + " --no-item-rotation"
                        + " --objective variable-sized-bin-packing"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    if benchmark == "boxstacks_knapsack_roadef2022_2024-04-25":

        datacsv_path = os.path.join(
                "data",
                "boxstacks",
                "data_knapsack_roadef2022_2024-04-25.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if args.sub and args.sub != row["Dataset"][-1]:
                    continue

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        boxstacks_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + "  --optimization-mode not-anytime"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    if benchmark in ["box_knapsack_bischoff1995_davies1999"]:

        datacsv_path = os.path.join(
                "data",
                "box",
                "data_knapsack_bischoff1995_davies1999.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                if args.sub and args.sub != row["Dataset"][-1]:
                    continue

                print(row)
                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        box_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + "  --time-limit 10"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "box_knapsack_egeblad2009":

        datacsv_path = os.path.join(
                "data",
                "box",
                "data_knapsack_egeblad2009.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        box_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --objective knapsack"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "onedimensional_gschwind2016":

        datacsv_path = os.path.join(
                "data",
                "onedimensional",
                "data_gschwind2016.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        onedimensional_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective bin-packing"
                        + "  --time-limit 300"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark in ONEDIMENSIONAL_CUTTING_COST_BENCHMARKS:

        datacsv_name, time_limit = ONEDIMENSIONAL_CUTTING_COST_BENCHMARKS[benchmark]
        datacsv_path = os.path.join(
                "data",
                "onedimensional",
                datacsv_name)

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        onedimensional_main
                        + "  --verbosity-level 1"
                        + "  --items \"" + instance_path + "\""
                        + " --bin-infinite-copies"
                        + " --objective variable-sized-bin-packing-cutting-cost"
                        + "  --time-limit " + str(time_limit)
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark in ("irregular_cgshop2024_100",
                       "irregular_cgshop2024_1000",
                       "irregular_cgshop2024_10000",
                       "irregular_cgshop2024_100000"):

        datacsv_path = os.path.join(
                "data",
                "irregular",
                "data_cgshop2024.csv")

        time_limit = 300
        if benchmark == "irregular_cgshop2024_100":
            time_limit = 300
        elif benchmark == "irregular_cgshop2024_1000":
            time_limit = 900
        elif benchmark == "irregular_cgshop2024_10000":
            time_limit = 3600
        elif benchmark == "irregular_cgshop2024_100000":
            time_limit = 10800

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:
                n = int(row["Number of items"])
                if benchmark == "irregular_cgshop2024_100":
                    if n >= 100:
                        continue
                elif benchmark == "irregular_cgshop2024_1000":
                    if n < 100 or n >= 1000:
                        continue
                elif benchmark == "irregular_cgshop2024_10000":
                    if n < 1000 or n >= 10000:
                        continue
                elif benchmark == "irregular_cgshop2024_100000":
                    if n < 10000:
                        continue

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        irregular_main
                        + "  --verbosity-level 1"
                        + "  --input \"" + instance_path + "\""
                        + "  --time-limit " + str(time_limit)
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "irregular_opencutlist":

        datacsv_path = os.path.join(
                "data",
                "irregular",
                "data_opencutlist.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        irregular_main
                        + "  --verbosity-level 1"
                        + "  --input \"" + instance_path + "\""
                        + "  --time-limit 30"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "irregular_literature":

        datacsv_path = os.path.join(
                "data",
                "irregular",
                "data_literature.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        irregular_main
                        + "  --verbosity-level 1"
                        + "  --input \"" + instance_path + "\""
                        + "  --time-limit 30"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)


    elif benchmark == "irregular_user2025":

        datacsv_path = os.path.join(
                "data",
                "irregular",
                "data_user2025.csv")

        data_dir = os.path.dirname(os.path.realpath(datacsv_path))
        with open(datacsv_path, newline='') as csvfile:
            reader = csv.DictReader(csvfile)
            for row in reader:

                instance_path = os.path.join(
                        data_dir,
                        row["Path"])

                json_output_path = os.path.join(
                        output_directory,
                        row["Path"] + "_output.json")
                if not os.path.exists(os.path.dirname(json_output_path)):
                    os.makedirs(os.path.dirname(json_output_path))

                certificate_path = os.path.join(
                        output_directory,
                        row["Path"] + "_solution.csv")
                if not os.path.exists(os.path.dirname(certificate_path)):
                    os.makedirs(os.path.dirname(certificate_path))

                command = (
                        irregular_main
                        + "  --verbosity-level 1"
                        + "  --input \"" + instance_path + "\""
                        + " --objective bin-packing"
                        + "  --time-limit 60"
                        + "  --output \"" + json_output_path + "\""
                        + " --certificate \"" + certificate_path + "\"")
                run_command(command)
