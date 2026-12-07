# ECSE-6320-Final-Project-Branch-Prediction

Branch predictor evaluation for ECSE-6320 (Advanced Computer Systems). The project builds one simulator binary for each branch predictor configuration in the sizing table, runs every binary on a fixed set of traces, and aggregates the results into CSV files.

The simulator is the Championship Branch Prediction 2025 (CBP2025) framework, and the design details are in [`simulator/README.md`](simulator/README.md).

## Repository layout

| Path | Contents |
| --- | --- |
| `run_sims.py` | Runner. Executes every simulator on every trace in parallel and writes the results. |
| `simulator/` | CBP2025 simulator source, Makefile, and predictor implementations. |
| `simulator/build/` | Prebuilt simulator binaries (one per predictor configuration). Created by `build_all.sh`. |
| `simulator/build_all.sh` | Builds every predictor configuration into `simulator/build/`. |
| `simulator/predictors/` | Predictor implementations: `bimodal`, `gshare`, `bi-mode`, `perceptron`, `tage-sc-l`. |
| `Utils/Predictor_Sizes.csv` | Table of predictor sizes and their index and history bits. Read by `build_all.sh`. |
| `simulator-traces/` | Trace files (`<workload>/<workload>_<n>_trace.gz`). Not tracked by git. |
| `results/` | Output of `run_sims.py` (see below). |
| `results/plots` | The matplotlib output images for all of the plots in the paper. |
| `example_simulator_output.txt` | Example of the raw output one simulator run prints. |
| `paper/` | LaTeX source and PDF of the project report. |
| `references/` | Reference papers (Bi-Mode, Perceptron, TAGE-SC-L, and industrial designs). |
| `opencode/` | Session logs from my work with OpenCode for setting up build, runner, and plotting scripts. |

## Prerequisites

- A C++17 compiler (`g++`) and `make`
- `zlib` development headers (the simulator links with `-lz`)
- Python 3.7 or newer (`run_sims.py` uses only the standard library)
- Enough free disk space for the trace files. The 12 traces used by the runner are about 1.6 GB compressed.

## Getting the traces

Traces are not stored in git. Download the CBP2025 training set from [the CBP Google Drive](https://drive.google.com/drive/folders/10CL13RGDW3zn-Dx7L0ineRvl7EpRsZDW) and extract the archives so that each workload has its own folder under `simulator-traces/`:

```
simulator-traces/
  compress/compress_0_trace.gz
  fp/fp_0_trace.gz
  ...
```

The runner uses the first two traces (`_0` and `_1`) from each of the six workloads: `compress`, `fp`, `infra`, `int`, `media`, and `web`. That is 12 traces in total.

## Step 1: Build the simulators

Build every predictor configuration with:

```sh
./simulator/build_all.sh
```

This script runs `make` once for each row of `Utils/Predictor_Sizes.csv` and for each predictor type, then copies the resulting binary to `simulator/build/`. Binary names encode the configuration:

```
bimodal_256B_idx10
gshare_1KiB_idx12_hist6
bi-mode_4KiB_idx12_hist11
perceptron_8KiB_idx8_hist34
tage-sc-l_default
```

The default configuration produces 33 binaries: 8 each for bimodal, gshare, bi-mode, and perceptron, plus one `tage-sc-l_default`.

To build a single predictor by hand, run `make` inside `simulator/`:

```sh
cd simulator
make PREDICTOR=gshare INDEX_BITS=12 HISTORY_LENGTH=6
```

- `PREDICTOR` selects the predictor: `bimodal` (default), `bi-mode`, `gshare`, `perceptron`, or `tage-sc-l`.
- `INDEX_BITS` and `HISTORY_LENGTH` are optional. If they are unset, the predictor's built-in defaults are used.
- The output is `simulator/cbp`. Run `make clean` before building a different configuration so the objects are rebuilt.

`build_all.sh` runs its builds one at a time because they all write to the same `simulator/cbp` and `simulator/lib` paths.

To simulate one trace with one binary, run:

```sh
./simulator/build/gshare_4KiB_idx14_hist8 simulator-traces/int/int_0_trace.gz
```

The output is the same as `example_simulator_output.txt`.

## Step 2: Run all simulations

Run the runner from the repository root:

```sh
python3 run_sims.py              # uses 12 worker processes
python3 run_sims.py --workers 4  # use fewer workers to keep the machine responsive
```

It runs every binary in `simulator/build/` on each of the 12 traces, which is 396 runs for the default build. The batch took about 1 hour 50 minutes on the 12-worker setting used to produce the current results.

The runner does not build anything. Run `build_all.sh` first.

Progress is printed one line per run:

```
[252/396] gshare_4KiB_idx14_hist8 int_1: ok
```

Each run's output is saved to `results/logs/<simulator>/<trace>.log`. If a run fails, it is listed in `results/errors.txt` and the rest of the batch continues.

### Resuming an interrupted run

Re-running `run_sims.py` skips any run whose saved log parses correctly. If a batch is interrupted, run the same command again and only the missing or unparseable runs are executed. To force a run to repeat, delete its log file.

## Step 3: Read the results

All results are written to `results/` when the batch finishes.

### `results/per_trace.csv`

One row per simulator, trace, and window: 33 × 12 × 4 = 1,584 rows.

| Column | Meaning |
| --- | --- |
| `simulator`, `predictor`, `config` | Binary name, predictor type, and configuration |
| `workload`, `trace` | Workload (for example `int`) and trace name (for example `int_0`) |
| `window` | `full`, `last_10M`, `last_25M`, or `50_perc` |
| `instr`, `cycles`, `ipc` | Instructions, cycles, and IPC for the window |
| `num_br`, `misp_br` | Conditional branches and mispredicted conditional branches |
| `br_per_cyc`, `misp_br_per_cyc` | Branches and mispredictions per cycle |
| `mr_pct` | Miss rate (mispredicted / conditional branches), in percent |
| `mpki` | Mispredictions per thousand instructions |
| `cyc_wp`, `cyc_wp_avg`, `cyc_wp_pki` | Cycles on the wrong path, and their average and per-kilo-instruction values |

Use this file for any other aggregation or statistic.

### `results/summary.csv`

One row per simulator and window, aggregated across the 12 traces:

| Column | Aggregation |
| --- | --- |
| `ipc_geomean` | Geometric mean of IPC |
| `mr_pct_harmonic` | Harmonic mean of miss rate (in percent) |
| `mpki_geomean` | Geometric mean of MPKI |

Zero values are handled as follows. If any miss rate or MPKI in a group is 0, the harmonic or geometric mean for that group is 0. Negative values give NaN.

## The window definitions

Each run reports four windows of the same run:

- `full`: the entire trace.
- `last_10M`: the final 10 million instructions.
- `last_25M`: the final 25 million instructions.
- `50_perc`: the window covering the last 50% of the trace.

IPC, miss rate, and MPKI are all taken from the `DIRECT CONDITIONAL BRANCH PREDICTION MEASUREMENTS` table for each window.

## Troubleshooting

- **`no simulator binaries found in .../simulator/build`**: Run `./simulator/build_all.sh` first.
- **`missing trace: ...`**: Check that the trace files are at the paths shown under "Getting the traces". The runner exits without running anything if any of the 12 traces is missing.
- **`make: Unknown PREDICTOR`**: Check the spelling. The valid names are `bimodal`, `bi-mode`, `gshare`, `perceptron`, and `tage-sc-l`.
- **Runs listed in `results/errors.txt`**: Open the matching log in `results/logs/` to see the output, then re-run `run_sims.py` to retry only those runs.
- **The machine becomes slow**: Lower the worker count with `--workers`.
