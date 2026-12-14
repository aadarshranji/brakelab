#!/usr/bin/env python3
"""plot_run.py - turn brakesim CSV traces into one PNG for the README/video.

Usage: python3 host/plot_run.py build/out      (folder with run_*.csv)
Top row: speed over time per road surface (ABS vs locked wheel).
Bottom: stopping distance bars. Needs matplotlib (pip install matplotlib).
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

BLUE, ORANGE = "#257de0", "#f47230"     # categorical slots 1 and 2
INK, INK2, GRID = "#1f1f1f", "#6b6b6b", "#e6e6e6"
SURFACES = ["dry", "wet", "ice"]


def load(path):
    with open(path) as f:
        rows = list(csv.DictReader(f))
    col = lambda k: [float(r[k]) for r in rows]
    return {k: col(k) for k in ("t", "v", "wheel_v", "x")}


def style(ax):
    ax.grid(axis="y", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for s in ("top", "right"):
        ax.spines[s].set_visible(False)
    for s in ("left", "bottom"):
        ax.spines[s].set_color(INK2)
    ax.tick_params(colors=INK2, labelsize=8)


def main(folder):
    fig = plt.figure(figsize=(11, 6.5), dpi=120)
    gs = fig.add_gridspec(2, 3, height_ratios=[1.3, 1], hspace=0.45, wspace=0.25)
    dist = {}
    for i, s in enumerate(SURFACES):
        on = load(os.path.join(folder, f"run_{s}_abs.csv"))
        off = load(os.path.join(folder, f"run_{s}_noabs.csv"))
        dist[s] = (off["x"][-1], on["x"][-1])
        ax = fig.add_subplot(gs[0, i])
        kmh = lambda xs: [x * 3.6 for x in xs]
        ax.plot(on["t"], kmh(on["v"]), color=BLUE, lw=2, label="car speed, ABS")
        ax.plot(on["t"], kmh(on["wheel_v"]), color=BLUE, lw=1, alpha=0.55, label="wheel speed, ABS")
        ax.plot(off["t"], kmh(off["v"]), color=ORANGE, lw=2, label="car speed, no ABS")
        ax.plot(off["t"], kmh(off["wheel_v"]), color=ORANGE, lw=1, alpha=0.55, ls="--",
                label="wheel speed, no ABS (locked = 0)")
        ax.set_title(f"{s} road", color=INK, fontsize=10, loc="left")
        ax.set_xlabel("time (s)", color=INK2, fontsize=8)
        if i == 0:
            ax.set_ylabel("speed (km/h)", color=INK2, fontsize=8)
        style(ax)
    handles, labels = ax.get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper left", bbox_to_anchor=(0.01, 0.965), ncol=4, frameon=False, fontsize=8)

    ax = fig.add_subplot(gs[1, :])
    xs = range(len(SURFACES))
    w = 0.38
    b1 = ax.bar([x - w / 2 - 0.01 for x in xs], [dist[s][0] for s in SURFACES], w, color=ORANGE, label="no ABS")
    b2 = ax.bar([x + w / 2 + 0.01 for x in xs], [dist[s][1] for s in SURFACES], w, color=BLUE, label="with ABS")
    for bars in (b1, b2):
        for b in bars:
            ax.text(b.get_x() + b.get_width() / 2, b.get_height() + 4, f"{b.get_height():.0f} m",
                    ha="center", fontsize=8, color=INK)
    ax.set_xticks(list(xs), SURFACES)
    ax.set_ylabel("stopping distance from 100 km/h (m)", color=INK2, fontsize=8)
    ax.legend(frameon=False, fontsize=8, loc="upper left")
    style(ax)
    fig.suptitle("BrakeLab: ABS keeps the wheel turning and stops shorter", x=0.01, y=1.0,
                 ha="left", fontsize=12, color=INK)
    out = os.path.join(folder, "brakelab_comparison.png")
    fig.savefig(out, bbox_inches="tight")
    print("wrote", out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/out")
