#!/usr/bin/env python3
"""CP2 figure: time per pass (whole WISDM test set, 3163 queries) on the ZedBoard.
Values = medians of the valid board runs in fpga/artifacts/runs (see its README).
Usage: python3 fpga/scripts/plot_times.py  ->  report/media/cp2_times.png"""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

SURFACE, INK, INK2, GRID = "#fcfcfb", "#0b0b0b", "#52514e", "#e4e3df"
ARM, FPGA = "#2a78d6", "#eb6834"          # categorical slots 1 and 2 (validated, light surface)

SW_ORIG = 11.422322                        # ARM only, original serial knn.c (median of base run4-6)
rows = [  # label, seconds, colour, annotation
    ("ARM only: original serial code",          SW_ORIG,   ARM,  "1.00x"),
    ("ARM only: CP1 best serial code",          10.696656, ARM,  f"{SW_ORIG/10.696656:.2f}x"),
    ("ARM + FPGA: knn_v0 (naive), batch",       38.611109, FPGA, f"{SW_ORIG/38.611109:.2f}x"),  # median of 2 runs
    ("ARM + FPGA: knn_v1, one start per query", 5.151512,  FPGA, f"{SW_ORIG/5.151512:.2f}x"),
    ("ARM + FPGA: knn_v1, one start for all",   5.145734,  FPGA, f"{SW_ORIG/5.145734:.2f}x"),
]

plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 10})
fig, ax = plt.subplots(figsize=(8.6, 3.4), dpi=200)
fig.patch.set_facecolor(SURFACE); ax.set_facecolor(SURFACE)
y = list(range(len(rows)))[::-1]
for yi, (lab, t, col, ann) in zip(y, rows):
    ax.barh(yi, t, height=0.56, color=col, edgecolor=SURFACE, linewidth=2)
    ax.text(t + 0.5, yi, f"{t:.2f} s  ·  {ann}", va="center", ha="left", color=INK, fontsize=9,
            bbox=dict(facecolor=SURFACE, edgecolor="none", pad=1.5))
ax.set_yticks(y, [r[0] for r in rows], color=INK)
ax.set_xlim(0, 48)
ax.set_xlabel("time per pass (s), lower is better   ·   x = speedup over the original ARM code", color=INK2, fontsize=9)
ax.xaxis.grid(True, color=GRID, linewidth=0.8); ax.set_axisbelow(True)
for s in ("top", "right", "left"):
    ax.spines[s].set_visible(False)
ax.spines["bottom"].set_color(GRID)
ax.tick_params(axis="x", colors=INK2); ax.tick_params(axis="y", length=0)
handles = [plt.Rectangle((0, 0), 1, 1, color=ARM), plt.Rectangle((0, 0), 1, 1, color=FPGA)]
ax.legend(handles, ["ARM Cortex-A9 only (667 MHz)", "ARM + FPGA kernel (100 MHz)"], loc="upper right", fontsize=9,
          frameon=False, labelcolor=INK)
ax.set_title("WISDM, K=3, float, ZedBoard: time per pass (median of the board runs)", color=INK, loc="left", fontsize=10.5)
fig.tight_layout()
fig.savefig("report/media/cp2_times.png", facecolor=SURFACE)
print("wrote report/media/cp2_times.png")
