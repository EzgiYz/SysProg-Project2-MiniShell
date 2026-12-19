
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent
EXPERIMENT_DIR = ROOT / "doc" / "experiments"
CSV_FILE = EXPERIMENT_DIR / "E4_summary.csv"

with CSV_FILE.open(newline="") as file:
    rows = list(csv.DictReader(file))

# Figure 1: Average execution time.
labels = [
    f"{row['method']}\n{row['buffer_bytes']} B"
    for row in rows
]

real_times = [
    float(row["avg_real_s"])
    for row in rows
]

fig, ax = plt.subplots(figsize=(12, 6))

bars = ax.bar(labels, real_times, color="#2563eb")

ax.set_title("E4 - Average Execution Time")
ax.set_xlabel("Method and Buffer Size")
ax.set_ylabel("Average Real Time (seconds)")
ax.grid(axis="y", alpha=0.3)

for bar, value in zip(bars, real_times):
    ax.annotate(
        f"{value:.4f}",
        (bar.get_x() + bar.get_width() / 2, value),
        xytext=(0, 5),
        textcoords="offset points",
        ha="center",
        fontsize=9
    )

ax.set_ylim(0, max(real_times) * 1.15)

fig.tight_layout()
fig.savefig(
    EXPERIMENT_DIR / "E4_execution_time.png",
    dpi=200
)
plt.close(fig)

# Figure 2: Effect of buffer size.
fig, ax = plt.subplots(figsize=(10, 6))

for method, label in [
    ("B", "B - read/write"),
    ("D", "D - fread/fwrite")
]:
    selected = [
        row for row in rows
        if row["method"] == method
    ]

    buffers = [
        int(row["buffer_bytes"])
        for row in selected
    ]

    times = [
        float(row["avg_real_s"])
        for row in selected
    ]

    ax.plot(
        buffers,
        times,
        marker="o",
        linewidth=2,
        label=label
    )

ax.set_xscale("log", base=2)
ax.set_xticks([128, 1024, 8192, 65536])
ax.set_xticklabels(["128", "1024", "8192", "65536"])

ax.set_title("E4 - Effect of Buffer Size")
ax.set_xlabel("Buffer Size (bytes)")
ax.set_ylabel("Average Real Time (seconds)")
ax.legend()
ax.grid(True, alpha=0.3)

fig.tight_layout()
fig.savefig(
    EXPERIMENT_DIR / "E4_buffer_comparison.png",
    dpi=200
)
plt.close(fig)

# Figure 3: CPU time distribution for method A.
method_a = next(
    row for row in rows
    if row["method"] == "A"
)

cpu_times = [
    float(method_a["avg_user_s"]),
    float(method_a["avg_sys_s"])
]

fig, ax = plt.subplots(figsize=(7, 6))

ax.pie(
    cpu_times,
    labels=["User Time", "System Time"],
    colors=["#2563eb", "#f59e0b"],
    autopct="%1.1f%%",
    startangle=90
)

ax.set_title("E4 - Method A CPU Time Distribution")

fig.tight_layout()
fig.savefig(
    EXPERIMENT_DIR / "E4_cpu_distribution.png",
    dpi=200
)
plt.close(fig)

print("PASS: All three benchmark graphs generated.")
