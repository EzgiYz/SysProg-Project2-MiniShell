from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import pandas as pd
import numpy as np


ROOT = Path(__file__).resolve().parents[1]

RESULTS = ROOT / "doc" / "experiments" / "results"
FIGURES = ROOT / "doc" / "experiments" / "figures"

FIGURES.mkdir(parents=True, exist_ok=True)

df = pd.read_csv(RESULTS / "E3_raw.csv")

labels = {
    "empty": "Empty",
    "no_links": "No Links",
    "single_link": "Single Link",
    "multiple_links": "Multiple Links",
    "cross_directory": "Cross-directory",
    "large_dataset": "Large Dataset"
}

df["label"] = df["fixture"].map(labels)

data = df[df["expected_bytes"] > 0].copy()

x = np.arange(len(data))
width = 0.25

# Figure 1: Logical size comparison.

fig, ax = plt.subplots(figsize=(11, 6))

ax.bar(
    x - width,
    data["expected_bytes"],
    width,
    label="Expected"
)

ax.bar(
    x,
    data["tracked_bytes"],
    width,
    label="Tracking Enabled"
)

ax.bar(
    x + width,
    data["untracked_bytes"],
    width,
    label="Tracking Disabled"
)

ax.set_title("E3: Logical File Size Comparison")
ax.set_ylabel("Logical Size (Bytes, Log Scale)")
ax.set_yscale("log")
ax.set_xticks(x)
ax.set_xticklabels(data["label"], rotation=15)
ax.grid(axis="y", linestyle="--", alpha=0.3)
ax.legend()

fig.tight_layout()

fig.savefig(
    FIGURES / "E3_size_comparison.png",
    dpi=300,
    bbox_inches="tight"
)

plt.close(fig)

# Figure 2: Error percentage comparison.

fig, ax = plt.subplots(figsize=(11, 6))

tracked = ax.bar(
    x - 0.18,
    data["tracked_error_percent"],
    0.36,
    label="Tracking Enabled"
)

untracked = ax.bar(
    x + 0.18,
    data["untracked_error_percent"],
    0.36,
    label="Tracking Disabled"
)

ax.bar_label(tracked, fmt="%.1f%%", padding=3)
ax.bar_label(untracked, fmt="%.1f%%", padding=3)

ax.set_title("E3: Effect of Inode Tracking on Calculation Error")
ax.set_ylabel("Absolute Error (%)")
ax.set_xticks(x)
ax.set_xticklabels(data["label"], rotation=15)
ax.set_ylim(0, 230)
ax.grid(axis="y", linestyle="--", alpha=0.3)
ax.legend()

fig.tight_layout()

fig.savefig(
    FIGURES / "E3_error_comparison.png",
    dpi=300,
    bbox_inches="tight"
)

plt.close(fig)

print("E3 figures generated successfully.")
