from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import pandas as pd


ROOT = Path(__file__).resolve().parents[1]

RESULTS = ROOT / "doc" / "experiments" / "results"
FIGURES = ROOT / "doc" / "experiments" / "figures"

FIGURES.mkdir(parents=True, exist_ok=True)

df = pd.read_csv(RESULTS / "E2_raw.csv")

summary = (
    df.groupby(["series", "files", "depth"])["elapsed_ms"]
    .agg(["count", "mean", "std", "min", "max"])
    .reset_index()
)

summary.to_csv(RESULTS / "E2_summary.csv", index=False)


def plot_series(data, x_column, xlabel, title, filename):
    data = data.sort_values(x_column)

    fig, ax = plt.subplots(figsize=(8, 5))

    ax.errorbar(
        data[x_column],
        data["mean"],
        yerr=data["std"],
        marker="o",
        linewidth=2,
        markersize=7,
        capsize=5,
        label="Mean ± standard deviation"
    )

    for x, y in zip(data[x_column], data["mean"]):
        ax.annotate(
            f"{y:.2f} ms",
            (x, y),
            xytext=(0, 15),
            textcoords="offset points",
            ha="center"
        )

    ax.set_title(title)
    ax.set_xlabel(xlabel)
    ax.set_ylabel("Execution Time (ms)")
    ax.set_xticks(data[x_column])
    ax.set_ylim(bottom=0)
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.legend()

    fig.tight_layout()

    fig.savefig(
        FIGURES / filename,
        dpi=300,
        bbox_inches="tight"
    )

    plt.close(fig)


plot_series(
    summary[summary["series"] == "A"],
    "files",
    "Number of Files",
    "E2-A: Effect of File Count on Traversal Time",
    "E2_file_count.png"
)

plot_series(
    summary[summary["series"] == "B"],
    "depth",
    "Directory Depth",
    "E2-B: Effect of Directory Depth on Traversal Time",
    "E2_directory_depth.png"
)

print(summary.round(4).to_string(index=False))

print("\nE2 figures generated successfully.")
