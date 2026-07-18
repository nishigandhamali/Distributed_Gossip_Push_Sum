# Distributed Gossip / Push-Sum Simulator

A single-process C++ simulator of gossip and push-sum convergence protocols over
several network topologies, driven by a discrete-event message queue. Includes
a Python script for benchmarking and plotting runtime as node count scales.

## Build

```sh
cmake -B build
cmake --build build
```

Produces `build/distributed_gossip_sim`.

## Run

Single run:

```sh
./build/distributed_gossip_sim --topology <full|line|3d|imperfect3d> --algorithm <gossip|pushsum> --nodes 10000
```

Prints a summary line with `runtime_ms`, `rounds`, and `final_error`.

## Benchmark + plot

```sh
./build/distributed_gossip_sim --topology line --algorithm gossip --benchmark
```

Sweeps node counts `{2000, 5000, 10000, 25000}` and writes `results.csv`. Then:

```sh
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
python3 scripts/plot_results.py
```

Reads `results.csv` and writes `runtime_plot.png`.

## Topologies

- **full** — uniformly random target among all nodes.
- **line** — 1D chain, immediate left/right neighbor only.
- **3d** — nodes mapped onto a 3D grid, 6-connected (Von Neumann) neighbors.
- **imperfect3d** — mostly 3D-grid neighbors, with a 15% chance of rewiring to
  a uniformly random node (small-world-style perturbation).

## Known limitation

Incoming message payloads are not currently applied to the receiving node's
state in `process_actor` — each node's `value`/`sum`/`ratio` evolves from its
own prior state rather than from data carried by neighbors. As a result,
`final_error` (max-min value spread across nodes) is always `0`. The simulator
currently measures message-passing volume and runtime scaling correctly, but
does not yet model true cross-node value convergence.
