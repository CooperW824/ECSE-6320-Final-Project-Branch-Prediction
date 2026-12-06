import re
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

RESULTS_DIR = Path("results")
PLOTS_DIR = RESULTS_DIR / "plots"
WINDOW = "full"
TAGE = "tage-sc-l"
TAGE_SIZE = 32 * 1024
PREDICTORS = ["bimodal", "bi-mode", "gshare", "perceptron"]
SIZES = [256, 512, 1024, 2048, 4096, 8192, 16384, 32768]


def size_to_bytes(label):
    if label == "default":
        return TAGE_SIZE
    m = re.match(r"(\d+)(B|KiB)", label)
    value = int(m.group(1))
    return value * 1024 if m.group(2) == "KiB" else value


def bytes_to_label(n):
    return f"{n}B" if n < 1024 else f"{n // 1024}KiB"


def read_csv(path):
    df = pd.read_csv(path, skipinitialspace=True)
    df.columns = df.columns.str.strip()
    for col in df.columns:
        if pd.api.types.is_string_dtype(df[col]):
            df[col] = df[col].str.strip()
    return df


def load_summary():
    df = read_csv(RESULTS_DIR / "summary.csv")
    df = df[df["window"] == WINDOW].copy()
    df["size"] = df["config"].apply(size_to_bytes)
    return df


def load_per_trace():
    df = read_csv(RESULTS_DIR / "per_trace.csv")
    df = df[df["window"] == WINDOW].copy()
    df["size"] = df["config"].apply(size_to_bytes)
    return df


def bar_chart(labels, values, ylabel, title, out_path):
    fig, ax = plt.subplots(figsize=(8, 5))
    bars = ax.bar(labels, values, color="steelblue")
    ax.bar_label(bars, fmt="%.2f", padding=3)
    ax.set_ylabel(ylabel)
    ax.set_title(title)
    ax.grid(axis="y", linestyle="--", alpha=0.5)
    fig.tight_layout()
    fig.savefig(out_path, dpi=150)
    plt.close(fig)


def scatter_chart(df, metric, ylabel, title, out_path):
    fig, ax = plt.subplots(figsize=(8, 5))
    for predictor in PREDICTORS:
        sub = df[df["predictor"] == predictor].sort_values("size")
        ax.plot(sub["size"], sub[metric], marker="o", label=predictor)
    ax.set_xscale("log", base=2)
    ax.set_xticks(SIZES)
    ax.set_xticklabels([bytes_to_label(s) for s in SIZES])
    ax.set_xlabel("Resource usage")
    ax.set_ylabel(ylabel)
    ax.set_title(title)
    ax.legend()
    ax.grid(linestyle="--", alpha=0.5)
    fig.tight_layout()
    fig.savefig(out_path, dpi=150)
    plt.close(fig)


def mpki_per_trace_chart(df, size, predictors, out_path):
    sub = df[(df["size"] == size) & (df["predictor"].isin(predictors))]
    pivot = sub.pivot_table(index="trace", columns="predictor", values="mpki")
    pivot = pivot[predictors].sort_index()

    fig, ax = plt.subplots(figsize=(12, 5))
    pivot.plot(kind="bar", ax=ax, width=0.8)
    ax.set_xlabel("Trace")
    ax.set_ylabel("MPKI")
    ax.set_title(f"MPKI per trace ({bytes_to_label(size)} predictors) (lower is better)")
    ax.legend(title="Predictor")
    ax.grid(axis="y", linestyle="--", alpha=0.5)
    plt.setp(ax.get_xticklabels(), rotation=45, ha="right")
    fig.tight_layout()
    fig.savefig(out_path, dpi=150)
    plt.close(fig)


def main():
    PLOTS_DIR.mkdir(parents=True, exist_ok=True)
    summary = load_summary()
    per_trace = load_per_trace()

    at_32k = summary[summary["size"] == 32768]
    at_32k = at_32k[at_32k["predictor"].isin(PREDICTORS + [TAGE])]
    at_32k = at_32k.set_index("predictor").loc[PREDICTORS + [TAGE]]

    bar_chart(
        at_32k.index,
        at_32k["mr_pct_harmonic"],
        "Miss rate (%)",
        "Average miss rate at 32KiB (lower is better)",
        PLOTS_DIR / "01_miss_rate_32KiB.png",
    )
    bar_chart(
        at_32k.index,
        at_32k["ipc_geomean"],
        "IPC",
        "Average IPC at 32KiB (higher is better)",
        PLOTS_DIR / "02_ipc_32KiB.png",
    )

    no_tage = summary[summary["predictor"].isin(PREDICTORS)]
    scatter_chart(
        no_tage,
        "mr_pct_harmonic",
        "Miss rate (%)",
        "Average miss rate vs. resource usage (lower is better)",
        PLOTS_DIR / "03_miss_rate_scatter.png",
    )
    scatter_chart(
        no_tage,
        "ipc_geomean",
        "IPC",
        "Average IPC vs. resource usage (higher is better)",
        PLOTS_DIR / "04_ipc_scatter.png",
    )

    mpki_per_trace_chart(
        per_trace, 8192, PREDICTORS, PLOTS_DIR / "05a_mpki_per_trace_8KiB.png"
    )
    mpki_per_trace_chart(
        per_trace, 16384, PREDICTORS, PLOTS_DIR / "05b_mpki_per_trace_16KiB.png"
    )
    mpki_per_trace_chart(
        per_trace,
        32768,
        PREDICTORS + [TAGE],
        PLOTS_DIR / "05c_mpki_per_trace_32KiB.png",
    )


if __name__ == "__main__":
    main()
