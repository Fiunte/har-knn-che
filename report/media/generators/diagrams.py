#!/usr/bin/env python3
"""Architecture diagrams of knn_v1 (Part II) and knn_v3 t16q64l16 (Part III), and the knn_v3 batch timeline (Part III).
Drawn from the kernel sources (fpga/hls/knn_v1.cpp, knn_v3.cpp, knn_v3_hls.h) and the measured times of Part III
Section 8.4. Run from the repo root: python3 report/media/generators/diagrams.py  (PREVIEW=1 also writes PNGs)
"""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle

plt.rcParams.update({"font.family": "DejaVu Sans", "svg.fonttype": "none", "font.size": 7})
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BLUE, ORANGE, AQUA, VIOLET = "#2a78d6", "#eb6834", "#1baf7a", "#6a4ce2"
INK, MUTED = "#1f2328", "#57606a"


def tint(hex_, a):
    h = hex_.lstrip("#"); r, g, b = (int(h[i:i + 2], 16) for i in (0, 2, 4))
    return "#%02x%02x%02x" % tuple(round(255 - (255 - c) * a) for c in (r, g, b))


def box(ax, x, y, w, h, text="", col=BLUE, a=0.12, fs=7, bold=False, lw=0.9, va="center", ha="center", tx=None, ty=None):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0,rounding_size=0.8", fc=tint(col, a), ec=col, lw=lw))
    if text:
        ax.text(tx if tx is not None else (x + w / 2 if ha == "center" else x + 1.0),
                ty if ty is not None else (y + h / 2 if va == "center" else y + h - 1.2), text,
                ha=ha, va=va, fontsize=fs, color=INK, fontweight="bold" if bold else "normal", linespacing=1.25)


def arrow(ax, p, q, text="", col=MUTED, lw=1.0, fs=6.3, off=(0, 0.9), ha="center", style="-|>"):
    ax.annotate("", q, p, arrowprops=dict(arrowstyle=style, color=col, lw=lw, shrinkA=0, shrinkB=0, mutation_scale=8))
    if text:
        ax.text((p[0] + q[0]) / 2 + off[0], (p[1] + q[1]) / 2 + off[1], text, ha=ha, va="bottom", fontsize=fs, color=MUTED)


def fifo(ax, x, y, text):
    box(ax, x, y, 7, 5, "", VIOLET, 0.10, lw=0.8)
    for k in range(1, 4):
        ax.plot([x + 7 * k / 4] * 2, [y + 0.6, y + 4.4], color=VIOLET, lw=0.6)
    ax.text(x + 3.5, y - 0.6, text, ha="center", va="top", fontsize=5.8, color=MUTED)


def ps_column(ax, top, bottom):
    box(ax, 0.5, bottom, 21, top - bottom, "Zynq PS7 (hard ARM side)", BLUE, 0.06, fs=7, bold=True, va="top")
    box(ax, 2, top - 15, 18, 8, "ARM Cortex-A9 x 2\n667 MHz, NEON", BLUE, 0.16)
    box(ax, 2, bottom + 11, 18, 8, "DDR3 controller", BLUE, 0.16)
    box(ax, 2, bottom + 1.5, 18, 6.5, "DDR3, 512 MB", BLUE, 0.28)
    arrow(ax, (11, bottom + 8), (11, bottom + 11), style="<|-|>")
    arrow(ax, (11, top - 15), (11, bottom + 19), "", style="<|-|>")


def save(fig, name):
    fig.savefig(os.path.join(OUT, name))
    if os.environ.get("PREVIEW"):
        fig.savefig(os.path.join(OUT, name.replace(".svg", ".png")), dpi=150)
    plt.close(fig)
    print("wrote", name)


def knn_v3():
    fig = plt.figure(figsize=(7.0, 4.25))
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, 100); ax.set_ylim(0, 61); ax.axis("off")
    ps_column(ax, 59, 1)
    box(ax, 31, 1, 68.5, 58, "knn_v3 t16q64l16 (programmable logic, 90.9 MHz): HLS DATAFLOW, 4 processes", ORANGE, 0.03,
        fs=7, bold=True, va="top")
    # ports
    arrow(ax, (20, 46), (33, 46), "GP0 AXI-Lite", style="-|>")
    arrow(ax, (20, 34.5), (33, 34.5), "HP0 64-bit", style="-|>")
    arrow(ax, (20, 23.5), (33, 23.5), "HP1 64-bit", style="-|>")
    arrow(ax, (33, 12.5), (20, 12.5), "HP1 (write)", style="-|>")
    ax.plot([20, 20], [12.5, 34.5], color=MUTED, lw=0.6, ls=":")
    box(ax, 33, 43.5, 13, 5, "CTRL_BUS\nstart, sizes", MUTED, 0.06, fs=6.3)
    box(ax, 33, 31, 13, 7, "load_train\nm_axi gmem0\nbursts of 64", ORANGE, 0.10, fs=6.3)
    box(ax, 33, 20, 13, 7, "load_queries\nm_axi gmem1", ORANGE, 0.10, fs=6.3)
    box(ax, 33, 9, 13, 7, "store_stage: vote\n(3 ids -> class)\nm_axi gmem1", ORANGE, 0.10, fs=6.3)
    fifo(ax, 48, 32, "ts0: 64 b x 128")
    fifo(ax, 48, 21, "qs: 64 b x 64")
    fifo(ax, 48, 10, "res: 24 b x 64")
    arrow(ax, (46, 34.5), (48, 34.5)); arrow(ax, (46, 23.5), (48, 23.5)); arrow(ax, (48, 12.5), (46, 12.5))
    # compute stage
    box(ax, 57, 3, 41.5, 49.5, "compute_stage", ORANGE, 0.05, fs=7, bold=True, va="top")
    box(ax, 59, 40.5, 37.5, 7.5, "query buffers: 64 queries x 44 values (16 bit),\nLUTRAM, filled once per group of 64 queries",
        VIOLET, 0.10, fs=6.3)
    arrow(ax, (55, 23.5), (59, 44), "")
    box(ax, 59, 24, 37.5, 12.5, "", ORANGE, 0.16)
    ax.text(77.75, 33.4, "lanes 0-47 (one per query)", ha="center", fontsize=6.6, color=INK, fontweight="bold")
    ax.text(77.75, 29.0, "4 x (q - t)^2 per cycle in DSP48s: 192 DSP48s\nadder tree + accumulator per lane", ha="center",
            va="center", fontsize=6.3, color=INK, linespacing=1.25)
    box(ax, 59, 15, 37.5, 7.5, "", AQUA, 0.16)
    ax.text(77.75, 18.75, "lanes 48-63: the same, squares in LUTs\n(KNN_NQ_LUT = 16, no DSP48 left)", ha="center",
            va="center", fontsize=6.3, color=INK, linespacing=1.25)
    box(ax, 59, 5, 37.5, 8, "on the 11th word of each row: insert the distance in the\nlane's top-3 (strict <);"
        " after the pass: the 3 class ids", MUTED, 0.06, fs=6.3)
    ax.text(77.75, 38.6, "one 64-bit training word (4 values) per cycle, II = 1, to all 64 lanes",
            ha="center", va="center", fontsize=6.0, color=MUTED)
    arrow(ax, (55, 34.5), (59, 31)); arrow(ax, (59, 9), (55, 12.5))
    for yy in (24, 15):
        arrow(ax, (77.75, yy + 0.0), (77.75, yy - 1.5), col=MUTED, lw=0.7)
    save(fig, "dia_knn_v3.svg")


def knn_v1():
    fig = plt.figure(figsize=(7.0, 3.5))
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, 100); ax.set_ylim(0, 50); ax.axis("off")
    ps_column(ax, 48.5, 1)   # ARM cores at y 33.5-41.5, DDR controller at 12-20
    box(ax, 31, 1, 68.5, 47.5, "knn_v1 (programmable logic, 100 MHz): HLS DATAFLOW, float", ORANGE, 0.03, fs=7, bold=True,
        va="top")
    # control from the ARM (GP0 master); data between the DDR controller and the kernel (HP slave ports)
    arrow(ax, (20, 40.5), (33, 40.5), "GP0 AXI-Lite", style="-|>")
    arrow(ax, (20, 31.5), (33, 31.5), "HP1 64-bit", style="-|>")
    arrow(ax, (20, 21.5), (33, 21.5), "HP0 64-bit", style="-|>")
    arrow(ax, (33, 13), (20, 13), "HP1 (write)", style="-|>")
    ax.plot([20, 20], [13, 31.5], color=MUTED, lw=0.6, ls=":")
    box(ax, 33, 38, 13, 5, "CTRL_BUS\nstart, sizes", MUTED, 0.06, fs=6.3)
    box(ax, 33, 18, 13, 17, "load_stage\ngmem1: the query\n\ngmem0: training\nrows, once per\nquery", ORANGE, 0.10, fs=6.3)
    box(ax, 33, 9.5, 13, 7, "store_stage: vote\n(3 ids -> class)\ngmem1", ORANGE, 0.10, fs=6.3)
    fifo(ax, 48, 29, "qs: 64 b x 32"); fifo(ax, 48, 19, "ts: 64 b x 64"); fifo(ax, 48, 10.5, "res: 24 b x 4")
    arrow(ax, (46, 31.5), (48, 31.5)); arrow(ax, (46, 21.5), (48, 21.5)); arrow(ax, (48, 13), (46, 13))
    box(ax, 57, 3, 41.5, 40, "compute_stage (one query at a time)", ORANGE, 0.05, fs=7, bold=True, va="top")
    box(ax, 59, 32.5, 37.5, 5.5, "query: 43 floats in registers", VIOLET, 0.10, fs=6.3)
    box(ax, 59, 21, 37.5, 9, "one training row per 22 cycles (II = 22: 2 floats per\n64-bit word); 43 subtractions and"
        " squares, operators\nshared by HLS over the 22 cycles", ORANGE, 0.16, fs=6.3)
    box(ax, 59, 14, 37.5, 4.5, "balanced adder tree (TreeSum), float", ORANGE, 0.10, fs=6.3)
    box(ax, 59, 7, 37.5, 4.5, "top-3 sorted insert (strict <) -> 3 class ids", MUTED, 0.06, fs=6.3)
    arrow(ax, (55, 31.5), (59, 34.5)); arrow(ax, (55, 21.5), (59, 24)); arrow(ax, (59, 9.25), (55, 12))
    for y0, y1 in ((21, 18.5), (14, 11.5)):
        arrow(ax, (77.75, y0), (77.75, y1), col=MUTED, lw=0.7)
    save(fig, "dia_knn_v1.svg")


def timeline():
    # measured (Part III Section 8.4): preparation alone, kernel time, batch total; chunks: 8, derived as equal shares
    rows = [("t16q48, original host code", 21.3, 54.6, 75.9, False),
            ("t16q48, fast conversion", 11.7, 54.6, 66.2, False),
            ("t16q48, fast conversion + overlap", 11.7, 54.6, 56.3, True),
            ("t16q64l16 at 90.9 MHz, fast conversion + overlap", 11.7, 45.8, 47.5, True)]
    fig, ax = plt.subplots(figsize=(7.0, 3.2))
    h = 0.32
    for i, (name, prep, kern, total, ov) in enumerate(rows):
        y = len(rows) - 1 - i
        ax.text(0, y + 0.43, name, fontsize=7, color=INK, va="bottom", fontweight="bold")
        if not ov:
            ax.add_patch(Rectangle((0, y + 0.02), prep, h - 0.04, fc=BLUE, ec="white", lw=1))
            ax.add_patch(Rectangle((prep, y - h + 0.02), kern, h - 0.04, fc=ORANGE, ec="white", lw=1))
        else:
            c = prep / 8; k = kern / 8
            for j in range(8):
                ax.add_patch(Rectangle((0 if j == 0 else c + (j - 1) * k, y + 0.02), c, h - 0.04, fc=BLUE, ec="white", lw=1))
                ax.add_patch(Rectangle((c + j * k, y - h + 0.02), k, h - 0.04, fc=ORANGE, ec="white", lw=1))
        ax.plot([total, total], [y - h - 0.02, y + h + 0.02], color=INK, lw=1)
        ax.text(total + 0.8, y, f"{total * 1e-3:.4f} s", va="center", fontsize=7, color=INK)
    ax.set_xlim(0, 86); ax.set_ylim(-0.55, len(rows) - 0.1)
    ax.set_yticks([]); ax.set_xlabel("time from the start of the batch (ms)", fontsize=7)
    ax.tick_params(labelsize=7)
    for s in ("left", "right", "top"):
        ax.spines[s].set_visible(False)
    ax.grid(axis="x", color="#d0d7de", lw=0.5); ax.set_axisbelow(True)
    ax.legend(handles=[Rectangle((0, 0), 1, 1, fc=BLUE), Rectangle((0, 0), 1, 1, fc=ORANGE)],
              labels=["ARM: normalise, convert and pack the queries, cache flush (upper bar)",
                      "FPGA: knn_v3 kernel (lower bar)"], loc="lower center", fontsize=6.5, frameon=False,
              ncol=2, bbox_to_anchor=(0.5, 1.0), handlelength=1.2)
    fig.tight_layout(pad=0.3)
    save(fig, "fig_cp3_batch_timeline.svg")


if __name__ == "__main__":
    knn_v3(); knn_v1(); timeline()
