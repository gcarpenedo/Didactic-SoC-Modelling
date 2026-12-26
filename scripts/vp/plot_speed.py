"""Draws the speed figures of vp/README.md from the numbers in doc/vp/speed.md.

Usage, from the repository root:  python scripts/vp/plot_speed.py
Writes speed_rate and speed_benchmarks to doc/vp/figures/, as SVG for the README
and as PDF for the report.
Needs matplotlib. If the measurements are repeated, update the numbers below.
"""
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter

OUT = Path(__file__).resolve().parents[2] / "doc" / "vp" / "figures"

BLUE, ORANGE = "#257de0", "#f47230"          # series colours
TEXT, MUTED, GRID = "#191919", "#666666", "#e5e5e5"

plt.rcParams.update({
    "font.size": 10, "text.color": TEXT, "axes.labelcolor": MUTED,
    "xtick.color": MUTED, "ytick.color": MUTED, "axes.edgecolor": GRID,
    "figure.facecolor": "white", "axes.facecolor": "white", "svg.fonttype": "none",
})


def short(x, _):
    """Axis labels: 100, 1 k, 10 k, 1 M."""
    if x >= 1_000_000:
        return f"{x / 1_000_000:.0f} M"
    if x >= 1000:
        return f"{x / 1000:.0f} k"
    return f"{x:.0f}"


def style(ax):
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.set_axisbelow(True)


OUT.mkdir(parents=True, exist_ok=True)

# 1. Simulation rate ("Simulation rate" in doc/vp/speed.md), log scale
names = ["Questa (RTL)", "VP, tracer on", "VP, tracer off"]
rates = [510, 329_000, 514_000]
fig, ax = plt.subplots(figsize=(6.4, 2.2))
bars = ax.barh(names, rates, color=BLUE, height=0.5)
ax.set_xscale("log")
ax.set_xlim(100, 3_000_000)
ax.invert_yaxis()
ax.xaxis.set_major_formatter(FuncFormatter(short))
ax.grid(axis="x", color=GRID, linewidth=0.8)
ax.set_xlabel("Simulated cycles per second (log scale)")
for bar, rate in zip(bars, rates):
    label = f"{rate} cycles/s" if rate < 1000 else f"{rate / 1000:.0f} k cycles/s"
    ax.text(rate * 1.15, bar.get_y() + bar.get_height() / 2, label, va="center", color=TEXT)
style(ax)
fig.tight_layout()
for ext in ("svg", "pdf"):
    fig.savefig(OUT / f"speed_rate.{ext}")

# 2. VP rate of each microbenchmark ("Whole run" in doc/vp/speed.md): cycles / wall time
bench = ["alu", "branch", "dmem", "imem", "periph", "mix"]
cycles = [460_808, 548_667, 512_402, 376_944, 924_677, 700_514]
wall_on = [1.357, 1.558, 1.467, 1.079, 2.642, 1.985]
wall_off = [0.881, 1.055, 0.965, 0.723, 1.755, 1.321]
on = [c / w for c, w in zip(cycles, wall_on)]
off = [c / w for c, w in zip(cycles, wall_off)]

fig, ax = plt.subplots(figsize=(6.4, 3.0))
x = range(len(bench))
width = 0.36
ax.bar([i - width / 2 - 0.01 for i in x], on, width, color=BLUE, label="tracer on")
ax.bar([i + width / 2 + 0.01 for i in x], off, width, color=ORANGE, label="tracer off")
ax.set_xticks(list(x), bench)
ax.set_ylim(0, 600_000)
ax.yaxis.set_major_formatter(FuncFormatter(short))
ax.grid(axis="y", color=GRID, linewidth=0.8)
ax.set_ylabel("Simulated cycles per second")
ax.legend(frameon=False, loc="upper left", ncols=2)
style(ax)
fig.tight_layout()
for ext in ("svg", "pdf"):
    fig.savefig(OUT / f"speed_benchmarks.{ext}")

print(f"wrote speed_rate and speed_benchmarks (.svg and .pdf) in {OUT}")
