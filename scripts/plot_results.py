#!/usr/bin/env python3
"""Render README charts from docs/results/summary.json -> docs/img/*.svg

usage: python3 scripts/plot_results.py [summary.json] [out_dir]
"""
import json
import pathlib
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = pathlib.Path(__file__).resolve().parent.parent
src = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "docs/results/summary.json"
out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "docs/img"
out.mkdir(parents=True, exist_ok=True)
S = json.loads(src.read_text())

# Validated reference palette (light): slot 1 blue, slot 2 orange.
PINNED, UNPINNED = "#257de0", "#f47230"
TEXT, MUTED, GRID, SURFACE = "#191919", "#666666", "#e6e6e6", "#ffffff"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 10, "text.color": TEXT,
    "axes.edgecolor": GRID, "axes.labelcolor": MUTED, "xtick.color": MUTED, "ytick.color": MUTED,
    "axes.spines.top": False, "axes.spines.right": False, "axes.spines.left": False,
    "svg.fonttype": "none",
})


def style(ax, title, ylabel):
    ax.set_title(title, loc="left", fontsize=11.5, fontweight="bold", color=TEXT, pad=12)
    ax.set_ylabel(ylabel)
    ax.yaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.tick_params(length=0)


def legend(ax):
    ax.legend(handles=[plt.Rectangle((0, 0), 1, 1, color=PINNED), plt.Rectangle((0, 0), 1, 1, color=UNPINNED)],
              labels=["threads pinned", "not pinned"], frameon=False, loc="upper left", fontsize=9)


rows = S["sweep"]
pick = lambda cap, rate, pin: next(r for r in rows if r["ring_capacity"] == cap and r["target_rate"] == rate and r["pinned"] == pin)

# 1) Median end-to-end latency by offered load (ring 4096).
fig, ax = plt.subplots(figsize=(6.2, 3.6), facecolor=SURFACE)
loads = [1e6, 2e6, 5e6]
xs = range(len(loads))
w = 0.36
for off, pin, color in ((-w / 2 - 0.01, True, PINNED), (w / 2 + 0.01, False, UNPINNED)):
    vals = [pick(4096, l, pin)["latency_ns"]["p50"] for l in loads]
    bars = ax.bar([x + off for x in xs], vals, width=w, color=color, linewidth=0)
    for b, v in zip(bars, vals):
        ax.text(b.get_x() + b.get_width() / 2, v + 6, f"{v} ns", ha="center", va="bottom", fontsize=9, color=TEXT)
ax.set_xticks(list(xs), [f"{l / 1e6:.0f}M events/s" for l in loads])
ax.set_ylim(0, max(r["latency_ns"]["p50"] for r in rows if r["target_rate"] > 0) * 1.25)
style(ax, "Median end-to-end latency, 4 stages", "nanoseconds")
legend(ax)
fig.tight_layout()
fig.savefig(out / "latency_by_load.svg", facecolor=SURFACE)

# 2) Latency distribution at 5M events/s (pinned, 10M events) - log scale, honest tail.
p = S["pipeline_paced"]["latency_ns"]
labels = ["min", "p50", "p90", "p99", "p99.9", "max"]
vals = [p["min"], p["p50"], p["p90"], p["p99"], p["p999"], p["max"]]
fig, ax = plt.subplots(figsize=(6.2, 3.6), facecolor=SURFACE)
bars = ax.bar(labels, vals, color=PINNED, width=0.55, linewidth=0)
ax.set_yscale("log")
fmt = lambda v: f"{v / 1e6:.1f} ms" if v >= 1e6 else f"{v / 1e3:.1f} µs" if v >= 1e3 else f"{v} ns"
for b, v in zip(bars, vals):
    ax.text(b.get_x() + b.get_width() / 2, v * 1.25, fmt(v), ha="center", va="bottom", fontsize=9, color=TEXT)
ax.set_ylim(80, max(vals) * 8)
style(ax, "Latency distribution at 5M events/s (10M events)", "nanoseconds (log)")
ax.axhline(1000, color=MUTED, linewidth=0.8, linestyle=(0, (3, 3)))
ax.text(5.45, 1350, "1 µs", ha="right", fontsize=8.5, color=MUTED)
fig.tight_layout()
fig.savefig(out / "latency_distribution.svg", facecolor=SURFACE)

# 3) Unthrottled throughput by ring capacity.
caps = [64, 512, 4096, 32768]
fig, ax = plt.subplots(figsize=(6.2, 3.6), facecolor=SURFACE)
xs = range(len(caps))
for off, pin, color in ((-w / 2 - 0.01, True, PINNED), (w / 2 + 0.01, False, UNPINNED)):
    vals = [pick(c, 0.0, pin)["throughput"] / 1e6 for c in caps]
    bars = ax.bar([x + off for x in xs], vals, width=w, color=color, linewidth=0)
    for b, v in zip(bars, vals):
        ax.text(b.get_x() + b.get_width() / 2, v + 0.3, f"{v:.1f}M", ha="center", va="bottom", fontsize=9, color=TEXT)
ax.set_xticks(list(xs), [f"{c:,} slots" for c in caps])
ax.set_ylim(0, max(r["throughput"] for r in rows) / 1e6 * 1.3)
style(ax, "Max throughput by ring capacity", "million events/s")
legend(ax)
fig.tight_layout()
fig.savefig(out / "throughput_by_ring.svg", facecolor=SURFACE)

print(f"wrote charts to {out}")
