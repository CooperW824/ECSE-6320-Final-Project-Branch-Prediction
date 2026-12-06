#!/usr/bin/env python3
"""Run every branch predictor simulator on the selected traces and aggregate the results.

Outputs (under results/):
  logs/<simulator>/<trace>.log   raw simulator output for each run (reused on re-runs)
  per_trace.csv                  IPC, MR and MPKI (plus the rest of the table) for every
                                 simulator, trace and window
  summary.csv                    per simulator and window: IPC geometric mean,
                                 MR harmonic mean (%), MPKI geometric mean
  errors.txt                     runs that failed (written only when there are failures)

Re-running the script skips any run whose log already parses successfully.
"""

from __future__ import annotations

import argparse
import csv
import math
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor, as_completed
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SIM_BUILD_DIR = ROOT / "simulator" / "build"
TRACE_DIR = ROOT / "simulator-traces"
RESULTS_DIR = ROOT / "results"
LOG_DIR = RESULTS_DIR / "logs"

WORKLOADS = ["compress", "fp", "infra", "int", "media", "web"]
TRACES_PER_WORKLOAD = 2
WINDOWS = ["full", "last_10M", "last_25M", "50_perc"]

TABLE_TITLE_RE = re.compile(r"DIRECT CONDITIONAL BRANCH PREDICTION MEASUREMENTS \((.+?)\)")
LAST_WINDOW_RE = re.compile(r"Last (\d+M) instructions")
PERC_WINDOW_RE = re.compile(r"(\d+) Perc instructions")

TABLE_COLUMNS = ["Instr", "Cycles", "IPC", "NumBr", "MispBr", "BrPerCyc",
                 "MispBrPerCyc", "MR", "MPKI", "CycWP", "CycWPAvg", "CycWPPKI"]
INT_COLUMNS = {"Instr", "Cycles", "NumBr", "MispBr", "CycWP"}
COLUMN_NAMES = {
    "Instr": "instr",
    "Cycles": "cycles",
    "IPC": "ipc",
    "NumBr": "num_br",
    "MispBr": "misp_br",
    "BrPerCyc": "br_per_cyc",
    "MispBrPerCyc": "misp_br_per_cyc",
    "MR": "mr_pct",
    "MPKI": "mpki",
    "CycWP": "cyc_wp",
    "CycWPAvg": "cyc_wp_avg",
    "CycWPPKI": "cyc_wp_pki",
}


def window_name(label: str) -> str | None:
    if label.startswith("Full Simulation"):
        return "full"
    match = LAST_WINDOW_RE.match(label)
    if match:
        return f"last_{match.group(1)}"
    match = PERC_WINDOW_RE.match(label)
    if match:
        return f"{match.group(1)}_perc"
    return None


def parse_log(text: str) -> dict[str, dict[str, float]]:
    """Return {window: {column: value}} from the DIRECT CONDITIONAL tables of one run."""
    lines = text.splitlines()
    windows = {}
    for i, line in enumerate(lines):
        match = TABLE_TITLE_RE.search(line)
        if not match:
            continue
        window = window_name(match.group(1))
        if window is None:
            continue
        header = next(
            (j for j in range(i + 1, min(i + 4, len(lines))) if lines[j].split()[:1] == ["Instr"]),
            None,
        )
        if header is None or header + 1 >= len(lines):
            raise ValueError(f"no data table found for window '{window}'")
        columns = lines[header].split()
        values = lines[header + 1].split()
        if columns != TABLE_COLUMNS or len(values) != len(columns):
            raise ValueError(f"unexpected table layout for window '{window}'")
        windows[window] = {
            col: float(val.rstrip("%")) for col, val in zip(columns, values)
        }
    missing = [w for w in WINDOWS if w not in windows]
    if missing:
        raise ValueError(f"missing windows: {', '.join(missing)}")
    return windows


def geometric_mean(values: list[float]) -> float:
    if not values or any(v < 0 for v in values):
        return float("nan")
    if any(v == 0 for v in values):
        return 0.0
    return math.exp(sum(math.log(v) for v in values) / len(values))


def harmonic_mean(values: list[float]) -> float:
    if not values or any(v < 0 for v in values):
        return float("nan")
    if any(v == 0 for v in values):
        return 0.0
    return len(values) / sum(1.0 / v for v in values)


def find_simulators() -> list[Path]:
    sims = sorted(
        p for p in SIM_BUILD_DIR.iterdir() if p.is_file() and os.access(p, os.X_OK)
    )
    if not sims:
        sys.exit(f"no simulator binaries found in {SIM_BUILD_DIR}")
    return sims


def find_traces() -> list[tuple[str, str, Path]]:
    traces = []
    for workload in WORKLOADS:
        for n in range(TRACES_PER_WORKLOAD):
            name = f"{workload}_{n}"
            path = TRACE_DIR / workload / f"{name}_trace.gz"
            if not path.is_file():
                sys.exit(f"missing trace: {path}")
            traces.append((workload, name, path))
    return traces


def run_simulator(sim: Path, trace: Path, log_path: Path) -> str | None:
    """Run one simulator on one trace. Returns an error message, or None on success."""
    proc = subprocess.run(
        [str(sim), str(trace)], capture_output=True, text=True, cwd=sim.parent
    )
    output = proc.stdout + proc.stderr
    if proc.returncode != 0:
        return f"exit code {proc.returncode}: {output[-500:]}"
    log_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = log_path.with_name(log_path.name + ".tmp")
    tmp.write_text(output)
    os.replace(tmp, log_path)
    return None


def write_per_trace(path: Path, results, sims, traces) -> None:
    header = ["simulator", "predictor", "config", "workload", "trace", "window"]
    header += [COLUMN_NAMES[c] for c in TABLE_COLUMNS]
    with path.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(header)
        for sim in sims:
            predictor, config = split_simulator_name(sim.name)
            for workload, name, _ in traces:
                if (sim.name, name) not in results:
                    continue
                windows = results[(sim.name, name)]
                for window in WINDOWS:
                    values = [
                        int(windows[window][c]) if c in INT_COLUMNS else windows[window][c]
                        for c in TABLE_COLUMNS
                    ]
                    writer.writerow([sim.name, predictor, config, workload, name, window, *values])


def write_summary(path: Path, results, sims, traces) -> None:
    with path.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow([
            "simulator", "predictor", "config", "window", "n_traces",
            "ipc_geomean", "mr_pct_harmonic", "mpki_geomean",
        ])
        for sim in sims:
            predictor, config = split_simulator_name(sim.name)
            for window in WINDOWS:
                ipcs, mrs, mpkis = [], [], []
                for _, name, _ in traces:
                    if (sim.name, name) not in results:
                        continue
                    row = results[(sim.name, name)][window]
                    ipcs.append(row["IPC"])
                    mrs.append(row["MR"])
                    mpkis.append(row["MPKI"])
                writer.writerow([
                    sim.name, predictor, config, window, len(ipcs),
                    geometric_mean(ipcs), harmonic_mean(mrs), geometric_mean(mpkis),
                ])


def split_simulator_name(name: str) -> tuple[str, str]:
    predictor, _, config = name.partition("_")
    return predictor, config


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--workers", type=int, default=12,
                        help="number of simulator processes to run in parallel (default: 12)")
    args = parser.parse_args()

    sims = find_simulators()
    traces = find_traces()
    total = len(sims) * len(traces)
    print(f"{len(sims)} simulators x {len(traces)} traces = {total} runs, "
          f"{args.workers} workers")

    results: dict[tuple[str, str], dict[str, dict[str, float]]] = {}
    errors: list[tuple[str, str, str]] = []
    pending = []
    for sim in sims:
        for _, name, path in traces:
            log_path = LOG_DIR / sim.name / f"{name}.log"
            if log_path.is_file():
                try:
                    results[(sim.name, name)] = parse_log(log_path.read_text())
                    continue
                except ValueError:
                    pass
            pending.append((sim, name, path, log_path))

    print(f"{total - len(pending)} runs already complete, {len(pending)} to run")
    start = time.time()
    done = 0
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        futures = {
            pool.submit(run_simulator, sim, path, log_path): (sim, name, log_path)
            for sim, name, path, log_path in pending
        }
        for future in as_completed(futures):
            sim, name, log_path = futures[future]
            done += 1
            try:
                error = future.result()
            except Exception as exc:  # keep the batch going if one run crashes
                error = repr(exc)
            if error is None:
                try:
                    results[(sim.name, name)] = parse_log(log_path.read_text())
                except ValueError as exc:
                    error = str(exc)
            status = "ok" if error is None else "FAILED"
            print(f"[{done}/{len(pending)}] {sim.name} {name}: {status}", flush=True)
            if error is not None:
                errors.append((sim.name, name, error))

    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    write_per_trace(RESULTS_DIR / "per_trace.csv", results, sims, traces)
    write_summary(RESULTS_DIR / "summary.csv", results, sims, traces)

    errors_path = RESULTS_DIR / "errors.txt"
    if errors:
        with errors_path.open("w") as f:
            for sim_name, name, error in errors:
                f.write(f"{sim_name}\t{name}\t{error}\n")
        print(f"{len(errors)} runs failed, see {errors_path}")
    elif errors_path.exists():
        errors_path.unlink()

    print(f"Done in {time.time() - start:.0f}s. Results in {RESULTS_DIR}")


if __name__ == "__main__":
    main()
