import os
import os.path
import csv
import re


def words(filename):
    f = open(os.path.join("data", "onedimensional_raw", filename), "r")
    for line in f:
        for word in line.split():
            yield word


def write_dict(dic, filename):
    p = os.path.join("data", "onedimensional", filename.replace(" ", "_"))
    d = os.path.dirname(p)
    if not os.path.exists(d):
        os.makedirs(d)
    print("Create " + p)
    f = open(p, "w")
    for i in range(-1, len(dic[next(iter(dic))])):
        if i == -1:
            f.write("ID")
        else:
            f.write(str(i))
        for k in dic.keys():
            if i == -1:
                f.write("," + k)
            else:
                f.write("," + str(dic[k][i]))
        f.write("\n")


def convert_bpplib(filename):
    w = words(filename)

    bins = {"X": []}
    number_of_item_types = int(next(w))
    bins["X"].append(int(next(w)))
    write_dict(bins, filename + "_bins.csv")

    items = {"X": [], "COPIES": []}
    for i in range(0, number_of_item_types):
        items["X"].append(int(next(w)))
        items["COPIES"].append(int(next(w)))
    write_dict(items, filename + "_items.csv")


def read_umetani(filename):
    """Read an instance of Umetani et al. (fiber and cutgen sets).

    Format: 'L= <stock length>', 'm= <number of item types>', then one line
    '<length> <demand>' per item type. Lengths may be written as decimals
    ('164.00') but are integral.

    Return the stock length and the list of (length, demand) of the item
    types.
    """
    w = words(filename)
    assert next(w) == "L="
    stock_length = int(float(next(w)))
    assert next(w) == "m="
    number_of_item_types = int(next(w))
    item_types = []
    for i in range(0, number_of_item_types):
        length = float(next(w))
        assert length == int(length)
        item_types.append((int(length), int(next(w))))
    return stock_length, item_types


def convert_umetani(filename):
    """Convert the instances of Umetani et al. (fiber and cutgen sets)."""
    stock_length, item_types = read_umetani(filename)

    bins = {"X": [stock_length]}
    write_dict(bins, filename + "_bins.csv")

    items = {
            "X": [length for length, _ in item_types],
            "COPIES": [demand for _, demand in item_types]}
    write_dict(items, filename + "_items.csv")


def first_fit_decreasing(stock_length, item_types):
    """Return the number of bins and the number of distinct patterns of the
    first fit decreasing solution."""
    lengths = sorted(
            (length for length, demand in item_types for _ in range(demand)),
            reverse=True)
    bins = []
    for length in lengths:
        for b in bins:
            if b[0] + length <= stock_length:
                b[0] += length
                b[1].append(length)
                break
        else:
            bins.append([length, [length]])
    number_of_patterns = len(set(tuple(b[1]) for b in bins))
    return len(bins), number_of_patterns


def write_umetani_cutting_cost(
        filename,
        stock_length,
        item_types,
        bin_cost,
        pattern_cost,
        maximum_number_of_bins):
    """Write an instance of Umetani et al. for the
    'variable-sized-bin-packing-cutting-cost' objective, with over-production
    allowed.

    The demand of an item type is its minimum number of copies. Its number of
    copies is bounded by the copies which fit in the waste of
    'maximum_number_of_bins' bins, which must be an upper bound on the number
    of bins of an optimal solution.
    """
    bins = {
            "X": [stock_length],
            "COST": [bin_cost],
            "PATTERN_COST": [pattern_cost]}
    write_dict(bins, filename + "_bins.csv")

    waste = (maximum_number_of_bins * stock_length
             - sum(length * demand for length, demand in item_types))
    assert waste >= 0
    items = {
            "X": [length for length, _ in item_types],
            "COPIES": [demand + waste // length for length, demand in item_types],
            "COPIES_MIN": [demand for _, demand in item_types]}
    write_dict(items, filename + "_items.csv")

    p = os.path.join("data", "onedimensional", filename + "_parameters.csv")
    with open(p, "w") as f:
        f.write("NAME,VALUE\n")
        f.write("objective,variable-sized-bin-packing-cutting-cost\n")


def convert_umetani_setup_cost(filename, dataset):
    """Convert an instance of Umetani et al. for the cutting stock problem with
    setup cost, with the costs of Cui et al. (2015): the cost of a bin is its
    length and the cost of a pattern is 100. Over-production is allowed, as in
    Cui et al. (2015) and Martin et al. (2022).
    """
    stock_length, item_types = read_umetani(filename)
    bin_cost = stock_length
    pattern_cost = 100
    # The cost of an optimal solution is at most the cost of the first fit
    # decreasing solution, which bounds its number of bins.
    number_of_bins, number_of_patterns = first_fit_decreasing(
            stock_length, item_types)
    maximum_number_of_bins = (
            number_of_bins
            + (pattern_cost * number_of_patterns) // bin_cost)
    write_umetani_cutting_cost(
            filename.replace(filename.split("/")[0], dataset, 1),
            stock_length,
            item_types,
            bin_cost,
            pattern_cost,
            maximum_number_of_bins)


def convert_umetani_pattern_minimization(filename, dataset):
    """Convert an instance of Umetani et al. for the pattern minimization
    problem, as in Guimarães and Poldi (2026): minimize the number of bins,
    then the number of patterns. Item types of the same length are merged and
    over-production is allowed.

    The lexicographic objective is modeled with a pattern cost of 1 and a bin
    cost larger than the number of patterns of any solution with at most as
    many bins as the first fit decreasing solution.
    """
    stock_length, item_types = read_umetani(filename)
    demands = {}
    for length, demand in item_types:
        demands[length] = demands.get(length, 0) + demand
    item_types = sorted(demands.items(), reverse=True)
    number_of_bins, _ = first_fit_decreasing(stock_length, item_types)
    write_umetani_cutting_cost(
            filename.replace(filename.split("/")[0], dataset, 1),
            stock_length,
            item_types,
            number_of_bins + 1,
            1,
            number_of_bins)


###############################################################################


if __name__ == "__main__":

    fiber_dir = os.path.join("data", "onedimensional_raw", "umetani2003_fiber")
    for f in sorted(os.listdir(fiber_dir)):
        convert_umetani(f"umetani2003_fiber/{f}")
        convert_umetani_setup_cost(
                f"umetani2003_fiber/{f}",
                "umetani2003_fiber_setup_cost")
        convert_umetani_pattern_minimization(
                f"umetani2003_fiber/{f}",
                "umetani2003_fiber_pattern_minimization")

    for t in range(1, 19):
        for i in range(1, 101):
            convert_umetani(f"umetani2006_cutgen/type{t:02}/TEST{i}")
            convert_umetani_setup_cost(
                    f"umetani2006_cutgen/type{t:02}/TEST{i}",
                    "umetani2006_cutgen_setup_cost")
            convert_umetani_pattern_minimization(
                    f"umetani2006_cutgen/type{t:02}/TEST{i}",
                    "umetani2006_cutgen_pattern_minimization")

    for f in ["falkenauer1996_t/Falkenauer_t" + n + "_" + str(i).zfill(2) + ".txt"
              for n in ['60', '120', '249', '501']
              for i in range(20)]:
        convert_bpplib(f)

    for f in ["falkenauer1996_u/Falkenauer_u" + n + "_" + str(i).zfill(2) + ".txt"
              for n in ['120', '250', '500', '1000']
              for i in range(20)]:
        convert_bpplib(f)

    for f in ["scholl1997_1/N" + n + "C" + c + "W" + w + "_" + letter + ".txt"
              for n in ['1', '2', '3', '4']
              for c in ['1', '2', '3']
              for w in ['1', '2', '4']
              for letter in 'ABCDEFGHIJKLMNOPQRST']:
        convert_bpplib(f)

    for f in ["scholl1997_2/N" + n + "W" + w + "B" + b + "R" + str(r) + ".txt"
              for n in ['1', '2', '3', '4']
              for w in ['1', '2', '3', '4']
              for b in ['1', '2', '3']
              for r in range(10)]:
        convert_bpplib(f)

    for f in ["scholl1997_3/HARD" + str(i) + ".txt"
              for i in range(10)]:
        convert_bpplib(f)

    for id_ in ["0005", "0014", "0022", "0030", "0044", "0049", "0054",
                "0055A", "0055B", "0058", "0065", "0068", "0075", "0082",
                "0084", "0095", "0097"]:
        convert_bpplib(f"wascher1996/Waescher_TEST{id_}.txt")

    for i in range(1, 101):
        convert_bpplib(f"schwerin1997_1/Schwerin1_BPP{i}.txt")

    for i in range(1, 101):
        convert_bpplib(f"schwerin1997_2/Schwerin2_BPP{i}.txt")

    for id_ in [13, 14, 40, 47, 60, 119, 144, 175, 178, 181, 195, 359, 360,
                419, 485, 531, 561, 640, 645, 709, 716, 742, 766, 781, 785, 814, 832, 900]:
        convert_bpplib(f"schoenfield2002/Hard28_BPP{id_}.txt")

    for f in ["delorme2016_random/BPP_" + n + "_" + C + "_" + a + "_" + b + "_" + str(i) + ".txt"
              for n in ['50', '100', '200', '300', '400', '500', '750', '1000']
              for C in ['50', '75', '100', '120', '125', '150', '200', '300', '400', '500', '750', '1000']
              for a in ['0.1', '0.2']
              for b in ['0.7', '0.8']
              for i in range(10)]:
        convert_bpplib(f)

    for prefix in ["201_2500", "402_10000", "600_20000", "801_40000", "1002_80000"]:
        for i in range(50):
            convert_bpplib(f"delorme2016_ai/{prefix}_DI_{i}.txt")

    for prefix in ["201_2500", "402_10000", "600_20000", "801_40000", "1002_80000"]:
        for i in range(50):
            convert_bpplib(f"delorme2016_ani/{prefix}_NR_{i}.txt")

    for f in ["gschwind2016/cs" + a + b + n + "_" + str(i) + ".txt"
              for a in ['A', 'B']
              for b in ['A', 'B']
              for n in ['125', '250', '500']
              for i in range(1, 21)]:
        convert_bpplib(f)
