import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    data_path = os.path.join(os.path.dirname(os.path.dirname(__file__)), "results.csv")
    if not os.path.exists(data_path):
        print("results.csv not found; run the benchmark first.")
        return

    rows = []
    with open(data_path, newline="", encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        for row in reader:
            rows.append(row)

    if not rows:
        print("no benchmark rows found")
        return

    sizes = [int(row["nodes"]) for row in rows]
    runtime = [float(row["runtime_ms"]) for row in rows]

    plt.figure(figsize=(7, 4))
    plt.plot(sizes, runtime, marker="o", linewidth=2)
    plt.xlabel("Number of Nodes")
    plt.ylabel("Runtime (ms)")
    plt.title("Distributed Gossip / Push-Sum Simulation Runtime")
    plt.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(os.path.join(os.path.dirname(os.path.dirname(__file__)), "runtime_plot.png"))
    print("saved runtime_plot.png")


if __name__ == "__main__":
    main()
