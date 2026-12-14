#!/usr/bin/env python3
"""
make_figures.py - the data figures added to the final report (overview, Parts I-III) after Checkpoint 3.

    fig_overview_ladder.svg      Overview Figure 1   time per pass along each machine's path
    fig_overview_landscape.svg   Overview Figure 2   throughput against energy efficiency, every machine (WISDM, K=3)
    fig_cp1_flag_sweep.svg       Part I Figure 5b    all 1120 builds of the all-combinations flag sweep
    fig_cp2_hls_ladder.svg       Part II Figure 3    HLS ladder: cycles per query and resources per step
    fig_cp2_memtest.svg          Part II Figure 6    ARM time per training point against the training-set size
    fig_cp3_x86_formats.svg      Part III Figure 2   session s7: number formats on x86
    fig_cp3_s8.svg               Part III Figure 3   session s8: transformations on x86
    fig_cp3_fx_vs_float.svg      Part III Figure 4   timing sweep: fixed point against float, 6 cases
    fig_cp3_s9.svg               Part III Figure 5   session s9: time and energy efficiency of 32 builds
    fig_cp3_fpga_resources.svg   Part III Figure 11  kernel resources of every FPGA design built
    fig_cp3_fpga_roofline.svg    Part III Figure 12  FPGA roofline: measured kernel times, derived intensities
    fig_cp3_arm_study.svg        Part III Figure 19  speedups on the ZedBoard (ARM, both cores, FPGA)

Not drawn here: Part II Figure 2 and Part III Figures 9-10 (diagrams.py: architecture diagrams, batch timeline);
Part III Figures 6-8 (advisor_figs.py: Intel Advisor rooflines); Vitis HLS and Vivado GUI screenshots taken on the lab
machine in a private Xvfb display: Part II Figure 4 (hls_sched_v1.png), Part III Figures 13-14 (hls_*_v3.png) and
15-18 (viv_*.png).
Where the numbers come from: the tables of the report itself (parsed from the .md files, so a figure always agrees
with its table), the flag sweep's summary.csv (Figure 5b) and the Vivado utilisation reports (Part III Figure 11).
Usage:  python3 report/media/generators/make_figures.py        (writes into report/media/)
"""
import csv
import os
import re
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.lines import Line2D
from matplotlib.ticker import FixedLocator, FuncFormatter, NullFormatter, NullLocator

ROOT = Path(__file__).resolve().parents[3]
REP = ROOT / "report"
OUT = REP / "media"
KNN = ROOT / "JACABenchSuite/sources/har-knn/knn-ver1.0a"
ART = ROOT / "fpga/artifacts"

# ---------------------------------------------------------------- style (same palette as make_plots.py, validated:
# 3 slots pass all-pairs, the 4th adjacent-only; aqua is below 3:1, so every figure has visible labels and its table)
SURFACE, INK, INK2, GRID, AXIS, TRACK = "#ffffff", "#0b0b0b", "#52514e", "#e7e6e2", "#b9b8b3", "#efeeea"
BLUE, ORANGE, AQUA, VIOLET = "#2a78d6", "#eb6834", "#1baf7a", "#6a4ce2"
W = 7.0  # inches, the PDF text width is about 6.7 in
plt.rcParams.update({
    "figure.facecolor": SURFACE, "axes.facecolor": SURFACE, "savefig.facecolor": SURFACE,
    "font.family": "DejaVu Sans", "font.size": 8, "svg.fonttype": "none",
    "axes.edgecolor": AXIS, "axes.linewidth": 0.8, "axes.labelcolor": INK2, "axes.labelsize": 8,
    "axes.titlecolor": INK, "axes.titlesize": 8.6, "axes.titleweight": "bold", "axes.titlelocation": "left",
    "axes.titlepad": 8, "xtick.color": INK2, "ytick.color": INK, "xtick.labelsize": 7.4, "ytick.labelsize": 7.6,
    "xtick.major.size": 0, "ytick.major.size": 0, "xtick.minor.size": 0, "xtick.major.pad": 4,
    "axes.spines.top": False, "axes.spines.right": False, "axes.spines.left": False,
    "legend.frameon": False, "legend.fontsize": 7.4, "text.color": INK,
})
MS = 6.4      # marker size in points (about 8.5 px at 96 dpi)
RING = 1.3    # white ring around markers

# ---------------------------------------------------------------- reading the report tables
def clean(c):
    return c.replace("**", "").replace("`", "").strip()


def tab(md, header, after=None):
    """Rows (lists of raw cells) of the first table in report/<md> whose header line starts with `header`,
    searching from the first line that contains `after`."""
    L = (REP / md).read_text(encoding="utf-8").split("\n")
    s = next(i for i, l in enumerate(L) if after in l) if after else 0
    i = next(i for i in range(s, len(L)) if L[i].startswith(header))
    rows, j = [], i + 2
    while j < len(L) and L[j].startswith("|"):
        rows.append([c.strip() for c in L[j].strip().strip("|").split("|")])
        j += 1
    return rows


def num(c, i=0):
    """i-th number of a cell ('1,327', '0.0759 (0.0546)', '6.038 / 6.655', '**0.0250**', '−0.494')."""
    v = re.findall(r"-?\d[\d,]*(?:\.\d+)?", clean(c).replace("−", "-"))
    return float(v[i].replace(",", ""))


def row(rows, start, after=0):
    """First row from index `after` whose cleaned first cell starts with `start`."""
    for k in range(after, len(rows)):
        if clean(rows[k][0]).startswith(start):
            return rows[k]
    raise KeyError(start)


def bold(c):
    return "**" in c


# ---------------------------------------------------------------- drawing helpers
def logfmt(unit="", digits=None):
    def f(v, _):
        if v <= 0:
            return ""
        s = f"{v:g}" if digits is None else f"{v:.{digits}f}"
        return s + unit
    return FuncFormatter(f)


def ticks(ax, vals, unit="", axis="x"):
    a = ax.xaxis if axis == "x" else ax.yaxis
    a.set_major_locator(FixedLocator(vals))
    a.set_major_formatter(logfmt(unit))
    a.set_minor_locator(NullLocator())


def grid(ax, axis="x"):
    ax.grid(True, axis=axis, color=GRID, linewidth=0.7, zorder=0)
    ax.set_axisbelow(True)


def dot(ax, x, y, color, marker="o", hollow=False, size=MS, z=4):
    ax.plot([x], [y], marker=marker, ms=size, color=color, mfc=SURFACE if hollow else color,
            mec=color if hollow else SURFACE, mew=1.4 if hollow else RING, zorder=z, clip_on=False)


def rowchart(fig, axes, entries, panels, label_w):
    """Rows (top to bottom) of `entries`: dicts with label, group header flag, values per panel, color, marker.
    panels: list of dicts(key, title, ticks, unit, lim, fmt). Draws hairline row tracks, a dot per value and a
    value label at the dot."""
    n = len(entries)
    ys = np.arange(n)[::-1]
    for ax, p in zip(axes, panels):
        ax.set_xscale("log")
        ax.set_xlim(*p["lim"])
        ax.set_ylim(-0.7, n - 0.3)
        ticks(ax, p["ticks"], p.get("unit", ""))
        grid(ax)
        ax.set_title(p["title"])
        ax.tick_params(axis="y", length=0)
        ax.xaxis.set_ticks_position("top") if p.get("top") else None
        for e, y in zip(entries, ys):
            if e.get("header"):
                continue
            ax.axhline(y, color=TRACK, linewidth=0.6, zorder=0)
            vals = e[p["key"]]
            vals = vals if isinstance(vals, list) else [vals]
            mk = e.get("markers") or [e.get("marker", "o")] * len(vals)
            offs = [0.0] if len(vals) == 1 else [0.22, -0.22]
            for v, m, o in zip(vals, mk, offs):
                if v is not None:
                    dot(ax, v, y + o, e["color"], m, hollow=e.get("hollow", False),
                        size=MS if len(vals) == 1 else MS - 1.3)
            shown = [v for v in vals if v is not None]
            if shown and p.get("label", True):
                vmax = max(shown)
                txt = p["fmt"](e, p["key"])
                ax.annotate(txt, (vmax, y), xytext=(6, 0), textcoords="offset points", va="center",
                            fontsize=6.9, color=INK if e.get("best") else INK2,
                            fontweight="bold" if e.get("best") else "normal", zorder=5, clip_on=False)
    a0 = axes[0]
    a0.set_yticks(ys)
    a0.set_yticklabels([e["label"] for e in entries])
    for t, e in zip(a0.get_yticklabels(), entries):
        if e.get("header"):
            t.set_fontweight("bold")
            t.set_color(INK)
            t.set_fontsize(7.8)
        elif e.get("best"):
            t.set_fontweight("bold")
    for ax in axes[1:]:
        ax.tick_params(labelleft=False)
    for k, (e, y) in enumerate(zip(entries, ys)):
        if e.get("header") and k:
            for ax in axes:
                ax.axhline(y + 0.55, color=AXIS, linewidth=0.6, zorder=0)
    return ys


def fit_width(fig, target=7.0):
    """Resize the figure until its tight bounding box (labels included) is `target` inches wide, so the PDF prints
    it at 100% (no shrinking of the text) whatever the length of the row labels."""
    for _ in range(6):
        fig.canvas.draw()
        bb = fig.get_tightbbox(fig.canvas.get_renderer())
        w, h = fig.get_size_inches()
        d = bb.width + 0.12 - target
        if abs(d) < 0.02 or w - d < 3.5:
            break
        fig.set_size_inches(w - d, h)


def save(fig, name):
    fit_width(fig)
    fig.savefig(OUT / name, bbox_inches="tight", pad_inches=0.06)
    if os.environ.get("PREVIEW"):  # PNG copies to look at
        fig.savefig(Path(os.environ["PREVIEW"]) / name.replace(".svg", ".png"), dpi=110, bbox_inches="tight", pad_inches=0.06)
    plt.close(fig)
    print("wrote", name)


def legend_items(items, ax, **kw):
    hs = []
    for lab, color, marker, hollow in items:
        hs.append(Line2D([], [], linestyle="none", marker=marker, ms=MS, color=color,
                         mfc=SURFACE if hollow else color, mec=color if hollow else SURFACE,
                         mew=1.4 if hollow else RING, label=lab))
    return ax.legend(handles=hs, **kw)


# ================================================================ Overview Figure 1: landscape
def fig_landscape():
    pts = []  # (key, inf/s, inf/mJ, machine, mode)
    d2 = tab("checkpoint1.md", "| Version | Flags | s/pass", after="**Table 2d")
    r = row(d2, "V0")
    pts.append(("pc_orig", num(r[8]), num(r[7]), "PC", "s"))
    s9 = tab("checkpoint3.md", "| Build | Threads | s/pass", after="**Table 7d")
    for r in s9:
        lab = clean(r[0])
        if lab.startswith("K=20") or "pers1" in lab:
            continue
        tag = re.search(r"\((f\w+|fx\w+)\)\s*$", lab)
        pts.append((tag.group(1) if tag else lab, num(r[3]), num(r[5]), "PC", "s"))
    s8 = tab("checkpoint3.md", "| Configuration | Time per pass (s) | vs baseline", after="**Table 7b")
    for key, start in (("pc_qb_serial", "float, query blocking 64"), ("pc_qb_omp", "+ query blocking 64, OMP_PROC_BIND")):
        r = row(s8, start)
        pts.append((key, 3163 / num(r[1]), num(r[5]), "PC", "b"))
    cp2 = tab("checkpoint2.md", "| Configuration | Throughput (measured)")
    r = row(cp2, "HW knn_v1, HW-stream")
    pts.append(("v1", num(r[1]), num(r[4]), "FPGA", "s"))
    t5 = tab("checkpoint2.md", "| Configuration | ARM baseline in the same executable")
    ips = 3163 / num(row(t5, "HW knn_v0, HW-stream")[2])      # streaming, like knn_v1 (its batch time is the same)
    pts.append(("v0", ips, ips / (num(row(cp2, "HW knn_v0, HW-batch")[2]) * 1000), "FPGA", "s"))
    en = tab("checkpoint3.md", "| Configuration | Time per pass (s) | inferences/s | Power (W, est.)")
    for r in en:
        lab = clean(r[0])
        mach = "ARM" if lab.startswith("ARM") else "FPGA"
        batch = "batch" in lab or "split test set" in lab or "(C5)" in lab
        pts.append((lab, num(r[2]), num(r[5]), mach, "b" if batch else "s"))

    col = {"PC": BLUE, "ARM": ORANGE, "FPGA": AQUA}
    fig, ax = plt.subplots(figsize=(W, 5.3))
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlim(40, 3e6); ax.set_ylim(0.03, 80)
    for spine in ("left",):
        ax.spines[spine].set_visible(True)
    ax.tick_params(axis="y", colors=INK2, length=0)
    ticks(ax, [100, 1000, 1e4, 1e5, 1e6])
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:,.0f}"))
    ticks(ax, [0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50], axis="y")
    ax.grid(True, which="major", color=GRID, linewidth=0.7, zorder=0)
    ax.set_xlabel("Throughput (inferences per second, log scale)")
    ax.set_ylabel("Energy efficiency (inferences per mJ, log scale)")
    # iso-power lines: inferences/s divided by inferences/mJ = mJ/s = mW
    xs = np.array([40, 3e6])
    for pw, xl in ((1, 9e3), (10, 9e4), (100, 6.5e5)):
        ax.plot(xs, xs / (pw * 1000), color=INK2, linewidth=1.0, dashes=(5, 3.5), zorder=1)
        yl = xl / (pw * 1000)
        ax.text(xl, yl * 1.12, f"{pw} W", color=INK2, fontsize=7.2, rotation=0, ha="right", va="bottom")
    for key, x, y, m, mode in pts:
        dot(ax, x, y, col[m], "s" if mode == "b" else "o", size=MS if mode == "s" else MS - 0.4)
    lab = {  # key: (text, text position in data coordinates, ha)
        "pc_orig": ("PC, original code\n(-O2, double)", (1900, 0.085), "center"),
        "f_blksortf_O3n": ("PC, best streaming, 1 thread\n(blocked + PCA pruning)", (9.0e4, 6.2), "center"),
        "pc_qb_omp": ("PC, batch: 64 queries\nper pass, 6 threads", (4.2e5, 2.25), "left"),
        "f_OMP_T6_blksortf": ("PC, best streaming,\n6 threads", (4.2e5, 1.25), "left"),
        "f_OMP_T6": ("PC, Checkpoint 1 best\n(OpenMP, 6 threads)", (2.6e5, 0.58), "left"),
        "ARM, 1 core, float, original code (2 runs)": ("ARM, one core,\noriginal float code", (230, 0.27), "right"),
        "ARM, 2 cores, float, blocked PCA, split test set": ("ARM, both cores,\nblocked + PCA pruning", (4200, 0.9), "left"),
        "v1": ("ARM + knn_v1\n(Checkpoint 2, float)", (1050, 0.26), "left"),
        "v0": ("ARM + knn_v0 (literal port)", (120, 0.046), "left"),
        "knn_v3 t10q1p2, one query per start": ("ARM + knn_v3,\none query per start", (1400, 3.6), "right"),
        "knn_v3 t16q64l16 at 90.9 MHz, HW-batch, fast conversion + overlap": ("ARM + knn_v3, batch:\n64 queries per pass", (2.4e4, 40), "right"),
    }
    for key, x, y, m, mode in pts:
        if key in lab:
            t, xy, ha = lab[key]
            ax.annotate(t, (x, y), xytext=xy, textcoords="data", ha=ha, va="center", fontsize=7.0, color=INK,
                        linespacing=1.15, zorder=6, bbox=dict(boxstyle="round,pad=0.12", fc=SURFACE, ec="none"),
                        arrowprops=dict(arrowstyle="-", color=INK2, linewidth=0.6, shrinkA=1, shrinkB=4))
    legend_items([("PC, i7-7700K (power measured)", BLUE, "o", False),
                  ("ZedBoard, ARM only (power estimated)", ORANGE, "o", False),
                  ("ZedBoard, ARM + FPGA (power estimated)", AQUA, "o", False),
                  ("streaming: one query at a time", INK2, "o", True),
                  ("batch: the whole test set at once", INK2, "s", True)],
                 ax, loc="lower right", ncol=1, handletextpad=0.4, borderaxespad=0.3, frameon=True,
                 facecolor=SURFACE, edgecolor="none", framealpha=1)
    save(fig, "fig_overview_landscape.svg")


# ================================================================ Overview Figure 2: ladder
def fig_ladder():
    d2 = tab("checkpoint1.md", "| Version | Flags | s/pass", after="**Table 2d")
    s9 = tab("checkpoint3.md", "| Build | Threads | s/pass", after="**Table 7d")
    s8 = tab("checkpoint3.md", "| Configuration | Time per pass (s) | vs baseline", after="**Table 7b")
    arm = tab("checkpoint3.md", "| Version | Time per pass (s) | inferences/s | Speedup vs ARM float")
    cp2 = tab("checkpoint2.md", "| Configuration | ARM baseline in the same executable")
    E = []
    def add(label, t, color, marker="o", best=False):
        E.append(dict(label=label, t=t, color=color, marker=marker, best=best))
    E.append(dict(label="PC, i7-7700K", header=True))
    add("original code (-O2, double)", num(row(d2, "V0")[2]), BLUE)
    add("Checkpoint 1 best: OpenMP, 6 threads", num(row(s9, "CP1 OpenMP build")[2]), BLUE)
    add("blocked layout + PCA pruning, 6 threads", num(next(r for r in s9 if "(`f_OMP_T6_blksortf`)" in r[0])[2]),
        BLUE, best=True)
    add("query blocking, 64 queries per pass (batch)", num(row(s8, "+ query blocking 64, OMP_PROC_BIND")[1]), BLUE, "s")
    E.append(dict(label="ZedBoard, ARM only (no square root, like the kernels)", header=True))
    add("original float code, one core", num(row(arm, "ARM, float, original code")[1]), ORANGE)
    add("Checkpoint 1 best serial code", num(row(arm, "ARM, float, CP1 best")[1]), ORANGE)
    add("16-bit fixed point (Q3.13)", num(row(arm, "ARM, fx16-m0 Q3.13")[1]), ORANGE)
    add("blocked + PCA pruning, one core", num(row(arm, "ARM, 1 core, float, blocked set sorted")[1]), ORANGE)
    add("the same on both cores (batch split)", num(row(arm, "ARM, 2 cores, float, blocked set sorted")[1]), ORANGE, "s", best=True)
    E.append(dict(label="ZedBoard, ARM + FPGA", header=True))
    add("knn_v0: literal port (Checkpoint 2)", num(row(cp2, "HW knn_v0, HW-stream")[2]), AQUA)
    add("knn_v1: dataflow, float (Checkpoint 2)", num(row(arm, "ARM + knn_v1 (float), HW-stream")[1]), AQUA)
    add("knn_v2: 16-bit fixed point", num(row(arm, "ARM + knn_v2 (Q3.13), HW-stream")[1]), AQUA)
    add("knn_v3: one query per start", num(row(arm, "ARM + knn_v3 t10q1p2, one query per start, fast")[1]), AQUA, best=True)
    add("knn_v3: 64 queries per pass (batch)", num(row(arm, "ARM + knn_v3 t16q64l16")[1], 1), AQUA, "s", best=True)
    fig, ax = plt.subplots(figsize=(W, 4.9))
    fmt = lambda e, k: (f"{e[k]:.4f} s" if e[k] < 0.1 else f"{e[k]:.3f} s" if e[k] < 10 else f"{e[k]:.2f} s")
    rowchart(fig, [ax], E, [dict(key="t", title="Time per pass (s, log scale)",
                                  ticks=[0.01, 0.03, 0.1, 0.3, 1, 3, 10, 30], lim=(0.007, 90), fmt=fmt)], 2.6)
    legend_items([("streaming", INK2, "o", True), ("batch", INK2, "s", True)], ax, loc="lower right",
                 ncol=2, handletextpad=0.3, borderaxespad=0.1)
    save(fig, "fig_overview_ladder.svg")


# ================================================================ Part I Figure 5b: flag sweep
def fig_flag_sweep():
    rows = list(csv.DictReader(open(KNN / "results/sweeps/allcombos_desktop/summary.csv")))
    base = {}
    for r in rows:
        if r["flags"] == "-O2":
            base[(r["scenario"], r["K"], r["DT"], r["SPEC"], r["sqrt"])] = float(r["median_s"])
    levels = ["-Os", "-O1", "-O2", "-O3", "-O3 -fno-tree-vectorize", "-O3 -fno-inline", "-Ofast"]
    mods = [("", "alone"), (" -march=native", "+ -march=native"), (" -flto", "+ -flto"),
            (" -march=native -flto", "+ -march=native -flto")]
    data = defaultdict(list)
    for r in rows:
        sp = base[(r["scenario"], r["K"], r["DT"], r["SPEC"], r["sqrt"])] / float(r["median_s"])
        data[(r["flags"], r["scenario"])].append((sp, r["DT"]))
    order, ys, y = [], [], 0.0
    for lv in levels:
        for m, ml in mods:
            order.append((lv + m, lv, ml))
            ys.append(y)
            y -= 1
        y -= 1.0
    fig, ax = plt.subplots(figsize=(W, 9.0))
    ax.set_xscale("log")
    ax.set_xlim(0.55, 9)
    ax.set_ylim(min(ys) - 0.7, 1.4)
    ticks(ax, [0.6, 0.8, 1, 1.5, 2, 3, 4, 6, 8], "×")
    grid(ax)
    rng = np.random.default_rng(7)
    for (fl, lv, ml), yy in zip(order, ys):
        ax.axhline(yy, color=TRACK, linewidth=0.6, zorder=0)
        for sc, off, color in (("wisdm", 0.2, BLUE), ("pamap2", -0.2, ORANGE)):
            v = data[(fl, sc)]
            sp = np.array([a for a, _ in v])
            jit = rng.uniform(-0.11, 0.11, len(sp))
            ax.scatter(sp, yy + off + jit, s=11, color=color, alpha=0.8, linewidths=0.35, edgecolors=SURFACE, zorder=3)
            med = statistics.median(sp)
            ax.plot([med, med], [yy + off - 0.17, yy + off + 0.17], color=INK, linewidth=1.6, zorder=4,
                    solid_capstyle="butt")
            ax.text(10.8 if sc == "wisdm" else 15.6, yy, f"{med:.2f}×", ha="right", va="center", fontsize=7.0,
                    color=INK if lv == "-Ofast" and "native" in ml else INK2,
                    fontweight="bold" if lv == "-Ofast" and "native" in ml else "normal", clip_on=False)
    ax.text(10.8, 0.85, "WISDM", ha="right", va="center", fontsize=7.2, fontweight="bold", clip_on=False)
    ax.text(15.6, 0.85, "PAMAP2", ha="right", va="center", fontsize=7.2, fontweight="bold", clip_on=False)
    ax.text(13.0, 1.3, "medians", ha="center", va="center", fontsize=6.8, color=INK2, clip_on=False)
    ax.axvline(1, color=INK2, linewidth=1.0, dashes=(5, 3.5), zorder=2)
    ax.text(1.02, 0.85, "−O2 of the same code variant", fontsize=7.0, color=INK2, va="center")
    ax.set_yticks(ys)
    ax.set_yticklabels([ml for _, _, ml in order])
    k = 0
    for lv in levels:
        ax.text(-0.27, ys[k] + 0.85, lv.replace("-", "−"), transform=ax.get_yaxis_transform(), ha="left",
                va="center", fontsize=8, fontweight="bold")
        ax.axhline(ys[k] + 1.3, color=AXIS, linewidth=0.6, zorder=0) if k else None
        k += 4
    ax.set_xlabel("Speedup over −O2 of the same code variant (log scale): one dot per build, the bar is the median")
    legend_items([("WISDM (20 builds per row)", BLUE, "o", False), ("PAMAP2 (20 builds per row)", ORANGE, "o", False)],
                 ax, loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=2, handletextpad=0.3)
    save(fig, "fig_cp1_flag_sweep.svg")


# ================================================================ Part II: HLS ladder
def fig_hls_ladder():
    t = tab("checkpoint2.md", "| Step | Change against the previous step")
    labels = ["0  knn_v0 as built", "1  no square root", "2  selection fused, two bundles",
              "3  PIPELINE, features unrolled", "4  64-bit ports (2 floats per beat)", "5  balanced adder tree",
              "6  knn_v1 = 5 + DATAFLOW"]
    est, board = [], []
    for r in t:
        c = clean(r[3])
        est.append(num(c) * 1e3)
        m = re.search(r"board:\s*([\d.]+)\s*(M|k)", c)
        board.append(float(m.group(1)) * (1e6 if m.group(2) == "M" else 1e3) if m else None)
    res = {"LUT": [num(r[7]) for r in t], "FF": [num(r[6]) for r in t], "DSP": [num(r[5]) for r in t],
           "BRAM18": [num(r[4]) for r in t]}
    fig, axes = plt.subplots(1, 5, figsize=(W, 2.75), sharey=True, gridspec_kw=dict(width_ratios=[2.3, 1, 1, 1, 1], wspace=0.12))
    ys = np.arange(len(t))[::-1]
    ax = axes[0]
    ax.set_xscale("log"); ax.set_xlim(1e5, 6e6)
    ticks(ax, [1e5, 3e5, 1e6, 3e6])
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v/1e6:g} M" if v >= 1e6 else f"{v/1e3:g} k"))
    grid(ax)
    ax.set_title("Cycles per query")
    for y, e, b in zip(ys, est, board):
        ax.axhline(y, color=TRACK, linewidth=0.6, zorder=0)
        dot(ax, e, y, BLUE)
        if b:
            dot(ax, b, y, BLUE, hollow=True)
        fk = lambda v: f"{v/1e3:,.1f} k" if v < 2e5 else f"{v/1e3:,.0f} k"
        if b and abs(b - e) / e >= 0.05:   # board far from the estimate: estimate left of its dot, board right of its own
            ax.annotate(fk(e), (e, y), xytext=(-6, 0), textcoords="offset points", va="center", ha="right",
                        fontsize=6.9, color=INK2)
            ax.annotate(f"{b/1e6:.2f} M", (b, y), xytext=(6, 0), textcoords="offset points", va="center",
                        fontsize=6.9, color=INK2)
        else:
            ax.annotate(fk(e) + (f" (board {fk(b)})" if b else ""), (max(e, b or 0), y), xytext=(6, 0),
                        textcoords="offset points", va="center", fontsize=6.9, color=INK2)
    ax.set_yticks(ys); ax.set_yticklabels(labels)
    ax.set_ylim(-0.6, len(t) - 0.4)
    for a, (k, v), lim, tk in zip(axes[1:], res.items(), (19000, 22000, 24, 36),
                                  ([0, 10000], [0, 10000], [0, 7, 14], [0, 10, 20])):
        a.set_xlim(0, lim)
        grid(a)
        a.set_title(k)
        a.xaxis.set_major_locator(FixedLocator(tk))
        a.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"{x/1000:g}k" if x >= 1000 else f"{x:g}"))
        for y, val in zip(ys, v):
            a.axhline(y, color=TRACK, linewidth=0.6, zorder=0)
            dot(a, val, y, BLUE)
            a.annotate(f"{val:,.0f}", (val, y), xytext=(5, 0), textcoords="offset points", va="center",
                       fontsize=6.6, color=INK2)
    legend_items([("HLS estimate", BLUE, "o", False), ("measured on the board", BLUE, "o", True)], axes[0],
                 loc="upper center", bbox_to_anchor=(0.5, -0.13), ncol=2, handletextpad=0.3)
    save(fig, "fig_cp2_hls_ladder.svg")


# ================================================================ Part II: memory test
def fig_memtest():
    t = tab("checkpoint2.md", "| Training points | Subset size")
    kb = [num(r[1]) for r in t]
    o = [num(r[3]) for r in t]
    b = [num(r[4]) for r in t]
    fig, ax = plt.subplots(figsize=(W, 3.0))
    ax.set_xscale("log"); ax.set_xlim(12, 1900); ax.set_ylim(300, 560)
    ax.spines["left"].set_visible(True)
    ax.tick_params(axis="y", colors=INK2)
    ticks(ax, [17, 85, 171, 343, 601, 1268], " KB")
    ax.grid(True, axis="y", color=GRID, linewidth=0.7)
    ax.set_axisbelow(True)
    for x0, x1, name in ((12, 32, "fits in L1 (32 KB)"), (32, 512, "fits in L2 (512 KB)"), (512, 1900, "DDR")):
        ax.axvspan(x0, x1, color=TRACK if name != "fits in L2 (512 KB)" else SURFACE, zorder=0, linewidth=0)
        ax.text((x0 * x1) ** 0.5, 548, name, ha="center", va="center", fontsize=7.2, color=INK2)
    for x in (32, 512):
        ax.axvline(x, color=AXIS, linewidth=0.8, zorder=1)
    ax.plot(kb, o, color=ORANGE, linewidth=2, solid_capstyle="round", zorder=3)
    ax.plot(kb, b, color=BLUE, linewidth=2, solid_capstyle="round", zorder=3)
    for x, y1, y2 in zip(kb, o, b):
        dot(ax, x, y1, ORANGE); dot(ax, x, y2, BLUE)
    ax.annotate(f"{o[-1]:.0f} ns", (kb[-1], o[-1]), xytext=(7, 4), textcoords="offset points", fontsize=7, color=INK2)
    ax.annotate(f"{b[-1]:.0f} ns", (kb[-1], b[-1]), xytext=(7, -7), textcoords="offset points", fontsize=7, color=INK2)
    ax.annotate(f"{o[0]:.0f} ns", (kb[0], o[0]), xytext=(0, 8), textcoords="offset points", fontsize=7, color=INK2, ha="center")
    ax.annotate(f"+{(o[-1] / o[0] - 1) * 100:.0f}% from L1 to DDR\n({o[0]:.0f} → {o[-1]:.0f} ns, original code)", (601, 444),
                xytext=(250, 455), fontsize=7.2, color=INK, ha="center", va="center",
                arrowprops=dict(arrowstyle="->", color=INK2, linewidth=0.7, shrinkA=2, shrinkB=2))
    ax.set_xlabel("Size of the training subset scanned per query (log scale)")
    ax.set_ylabel("ns per (query × training point)")
    legend_items([("original serial code", ORANGE, "o", False), ("Checkpoint 1 best serial code", BLUE, "o", False)],
                 ax, loc="upper left", bbox_to_anchor=(0.0, 0.9), handletextpad=0.3)
    save(fig, "fig_cp2_memtest.svg")


# ================================================================ Part III: two-panel row charts
def fmt_t(e, k):
    v = e[k] if not isinstance(e[k], list) else max(x for x in e[k] if x is not None)
    return f"{v:.4f} s" if v < 0.1 else f"{v:.3f} s"


def fmt_e(e, k):
    v = e[k] if not isinstance(e[k], list) else max(x for x in e[k] if x is not None)
    return f"{v:.2f}"


def two_panel(name, entries, h, tlim, elim, tticks, eticks, legend, ttitle="Time per pass (s)",
              etitle="Inferences per mJ"):
    fig, axes = plt.subplots(1, 2, figsize=(W, h), sharey=True, gridspec_kw=dict(wspace=0.08))
    rowchart(fig, axes, entries, [dict(key="t", title=ttitle, ticks=tticks, lim=tlim, fmt=fmt_t),
                                  dict(key="e", title=etitle, ticks=eticks, lim=elim, fmt=fmt_e)], 2.4)
    for ax in axes:
        ax.set_ylim(-0.7, len(entries) - 0.3)
    if legend:
        legend_items(legend, axes[1], loc="upper center", bbox_to_anchor=(0.0, -0.035 * 8.5 / h), ncol=len(legend),
                     handletextpad=0.3, columnspacing=1.3)
    save(fig, name)


def fig_x86_formats():
    t = tab("checkpoint3.md", "| Version | Flags | Time per pass (s) | vs float", after="**Table 7a")
    col = lambda v: BLUE if v.startswith(("double", "float")) else ORANGE if v.startswith("fx16") else AQUA
    E, last = [], None
    heads = {"-O2": "−O2", "-O3 -march=native": "−O3 −march=native", "CP1 best, OpenMP 6 threads": "Checkpoint 1 best code, OpenMP, 6 threads"}
    for r in t:
        fl = clean(r[1])
        if fl != last:
            E.append(dict(label=heads[fl], header=True)); last = fl
        v = clean(r[0])
        E.append(dict(label=v, t=num(r[2]), e=num(r[6]), color=col(v), best=bold(r[2]) or bold(r[6])))
    two_panel("fig_cp3_x86_formats.svg", E, 4.3, (0.02, 4.5), (0.04, 2.5), [0.03, 0.1, 0.3, 1], [0.05, 0.1, 0.2, 0.5, 1, 2],
              [("float or double", BLUE, "o", False), ("16-bit fixed point", ORANGE, "o", False),
               ("32-bit fixed point", AQUA, "o", False)])


def fig_s8():
    t = tab("checkpoint3.md", "| Configuration | Time per pass (s) | vs baseline", after="**Table 7b")
    spec = [
        ("Float, serial", None, None),
        ("fused serial loop (baseline)", "float fused serial", 0),
        ("+ early abandoning every 24 features", "+ early abandoning every 24", 0),
        ("+ JCC erratum alignment", "+ JCC erratum", 0),
        ("+ profile-guided optimisation", "+ PGO", 0),
        ("clang instead of gcc", "clang instead of gcc", 0),
        ("PCA pruning", "float, PCA pruning", 0),
        ("query blocking, 64 queries (batch)", "float, query blocking 64", 0),
        ("16-bit fixed point (Q3.13), serial", None, None),
        ("fused serial loop, FIXED_NF", "fx16-m0 (FIXED_NF)", 0),
        ("+ early abandoning every 32, variance order", "fx16-m0 + EA 32 in variance order", 0),
        ("+ EA 32 + JCC alignment", "fx16-m0 + EA 32: JCC", 0),
        ("+ EA 32 + profile-guided optimisation", "fx16-m0 + EA 32: JCC", 1),
        ("+ EA 32, clang", "fx16-m0 + EA 32: JCC", 2),
        ("PCA pruning", "fx16-m0, PCA pruning", 0),
        ("query blocking, 32 queries (batch)", "fx16-m0, query blocking 32", 0),
        ("Float, OpenMP, 6 threads", None, None),
        ("Checkpoint 1 best", "float OpenMP 6 threads", 0),
        ("+ OMP_PROC_BIND=close, OMP_PLACES=cores", "+ OMP_PROC_BIND=close", 0),
        ("+ OMP_WAIT_POLICY=active", "+ OMP_PROC_BIND=close", 1),
        ("+ early abandoning every 24", "+ EA 24", 0),
        ("+ PCA pruning", "+ PCA pruning", 0),
        ("+ query blocking 64 (batch)", "+ query blocking 64", 0),
        ("+ query blocking 64 + OMP_PROC_BIND (batch)", "+ query blocking 64, OMP_PROC_BIND", 0),
        ("+ query blocking 64, 8 threads (batch)", "+ query blocking 64, 8 threads", 0),
        ("16-bit fixed point, OpenMP, 6 threads", None, None),
        ("Checkpoint 1 code in fx16", "fx16-m0 OpenMP 6 threads", 0),
        ("+ early abandoning every 32, variance order", "+ EA 32 in variance order", 0),
        ("+ query blocking 32 (batch)", "+ query blocking 32", 0),
    ]
    E, fx = [], False
    for lab, start, i in spec:
        if start is None:
            E.append(dict(label=lab, header=True)); fx = lab.startswith("16-bit"); continue
        r = row(t, start)
        batch = "batch" in lab
        E.append(dict(label=lab, t=num(r[1], i), e=num(r[5], i), color=ORANGE if fx else BLUE,
                      marker="s" if batch else "o", best=bold(r[1])))
    two_panel("fig_cp3_s8.svg", E, 7.6, (0.008, 2.2), (0.075, 4.5), [0.01, 0.03, 0.1, 0.3, 1], [0.1, 0.2, 0.5, 1, 2, 4],
              [("float", BLUE, "o", False), ("16-bit fixed point", ORANGE, "o", False),
               ("streaming", INK2, "o", True), ("batch", INK2, "s", True)])


def fig_s9():
    t = tab("checkpoint3.md", "| Build | Threads | s/pass", after="**Table 7d")
    E, group = [], None
    for r in t:
        lab = clean(r[0])
        g = "K = 20 (WISDM)" if lab.startswith("K=20") else (
            "K = 3, OpenMP builds" if group and group != "K = 3, serial builds (1 thread)" or lab.startswith("CP1 OpenMP")
            else "K = 3, serial builds (1 thread)")
        if g != group:
            E.append(dict(label=g, header=True)); group = g
        short = re.sub(r"\s*\((f|fx|k20)[\w]*\)\s*$", "", lab).replace("K=20: ", "")
        th = int(num(r[1]))
        if th != 1 or g != "K = 3, serial builds (1 thread)":
            short += f"  [{th} thr.]"
        fx = lab.startswith("fx16")
        E.append(dict(label=short, t=num(r[2]), e=num(r[5]), color=ORANGE if fx else BLUE,
                      best=bold(r[2]) or bold(r[5]), hollow="pers1" in lab))
    two_panel("fig_cp3_s9.svg", E, 8.6, (0.015, 3.0), (0.06, 4.0), [0.02, 0.1, 0.3, 1], [0.1, 0.2, 0.5, 1, 2],
              [("float", BLUE, "o", False), ("16-bit fixed point", ORANGE, "o", False),
               ("not ranked (energy spread 177%)", BLUE, "o", True)])


# ================================================================ Part III: fixed point against float, 6 cases
def fig_fx_vs_float():
    t = tab("checkpoint3.md", "| Format, flags and code", after="**Table 7c")
    t = [r for r in t if not clean(r[0]).startswith("Best")]
    labels = [clean(r[0]) for r in t]
    fig, axes = plt.subplots(1, 2, figsize=(W, 3.5), sharey=True, gridspec_kw=dict(wspace=0.08))
    ys = np.arange(len(t))[::-1]
    for ax, (title, c0) in zip(axes, (("WISDM", 1), ("PAMAP2", 4))):
        ax.set_xscale("log"); ax.set_xlim(0.38, 4.2)
        ticks(ax, [0.5, 1, 2, 3], "×")
        grid(ax)
        ax.set_title(title)
        ax.set_xlabel("float time ÷ fixed-point time (log)")
        ax.axvline(1, color=INK2, linewidth=1.0, dashes=(5, 3.5), zorder=2)
        for y, r in zip(ys, t):
            ax.axhline(y, color=TRACK, linewidth=0.6, zorder=0)
            for j, (color, m, off) in enumerate(((BLUE, "o", 0.2), (ORANGE, "s", 0), (AQUA, "D", -0.2))):
                dot(ax, num(r[c0 + j]), y + off, color, m, size=MS - 0.8 if m == "D" else MS - 0.3)
        ax.text(1.04, len(t) - 0.42, "fixed point faster →", fontsize=7, color=INK2, va="center")
        ax.text(0.96, len(t) - 0.42, "← float faster", fontsize=7, color=INK2, va="center", ha="right")
        ax.set_ylim(-0.6, len(t) - 0.1)
    axes[0].set_yticks(ys); axes[0].set_yticklabels(labels)
    legend_items([("K = 3", BLUE, "o", False), ("K = 5", ORANGE, "s", False), ("K = 20", AQUA, "D", False)], axes[1],
                 loc="upper center", bbox_to_anchor=(0.0, -0.2), ncol=3, handletextpad=0.3)
    save(fig, "fig_cp3_fx_vs_float.svg")


# ================================================================ Part III: FPGA resources
def fig_fpga_resources():
    def util(folder):
        L = (ART / folder / "utilization_hier.rpt").read_text().split("\n")
        hdr = [c.strip() for c in next(l for l in L if "Instance" in l and "Total LUTs" in l).split("|")]
        d = dict(zip(hdr, [c.strip() for c in next(l for l in L if re.match(r"\|\s+knn_v\d_0\s", l)).split("|")]))
        return float(d["Total LUTs"]), float(d["FFs"]), float(d["RAMB36"]) + float(d["RAMB18"]) / 2, float(d["DSP Blocks"])
    designs = [("knn_v0: literal port (float)", "vivado_v0", BLUE), ("knn_v1: dataflow (float)", "vivado", BLUE),
               ("knn_v2: 16-bit Q3.13", "vivado_v2", ORANGE), ("knn_v2 32-bit Q8.24", "vivado_v2_32", ORANGE),
               ("knn_v2 32-bit, pipelined multiplier", "vivado_v2_32b", ORANGE),
               ("knn_v3 t16q1p2 (2 HP ports)", "vivado_v3_t16q1p2", AQUA),
               ("knn_v3 t10q1p2 (decimal rows, 2 ports)", "vivado_v3_t10q1p2", AQUA),
               ("knn_v3 t10q32 (32 queries per pass)", "vivado_v3_t10q32", AQUA),
               ("knn_v3 t16q48 (48 queries per pass)", "vivado_v3_t16q48", AQUA),
               ("knn_v3 t16q56l8 (misses 100 MHz)", "vivado_v3_t16q56l8", AQUA),
               ("knn_v3 t16q64l16 (misses 100 MHz)", "vivado_v3_t16q64l16", AQUA),
               ("knn_v3 t16q64l16 at 90.9 MHz", "vivado_v3_t16q64l16f91", AQUA)]
    cap = (53200, 106400, 140, 220)
    names = ("LUT\n(of 53,200)", "FF\n(of 106,400)", "BRAM36\n(of 140)", "DSP48\n(of 220)")
    U = [util(f) for _, f, _ in designs]
    fig, axes = plt.subplots(1, 4, figsize=(W, 3.7), sharey=True, gridspec_kw=dict(wspace=0.22))
    ys = np.arange(len(designs))[::-1]
    for j, ax in enumerate(axes):
        ax.set_xlim(0, 100); ax.set_ylim(-0.6, len(designs) - 0.4)
        ax.xaxis.set_major_locator(FixedLocator([50, 100]))
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}%"))
        ax.set_title(names[j])
        for y, (lab, f, color), u in zip(ys, designs, U):
            p = u[j] / cap[j] * 100
            ax.barh(y, 100, height=0.42, color=TRACK, zorder=1, linewidth=0)
            ax.barh(y, p, height=0.42, color=color, zorder=2, linewidth=0)
            inside = p > 70   # a label after a long bar would run into the next panel
            ax.annotate(f"{p:.0f}%", (p, y), xytext=(-3 if inside else 4, 0), textcoords="offset points",
                        va="center", ha="right" if inside else "left", fontsize=6.7,
                        color=SURFACE if inside else INK2, fontweight="bold" if inside else "normal", zorder=3)
    axes[0].set_yticks(ys); axes[0].set_yticklabels([d[0] for d in designs])
    legend_items([("float kernels (Checkpoint 2)", BLUE, "s", False), ("knn_v2: fixed point, one query", ORANGE, "s", False),
                  ("knn_v3: several queries per pass", AQUA, "s", False)], axes[1], loc="upper center",
                 bbox_to_anchor=(1.05, -0.09), ncol=3, handletextpad=0.3)
    save(fig, "fig_cp3_fpga_resources.svg")


# ================================================================ Part III: ZedBoard speedups
def fig_arm_study():
    t = tab("checkpoint3.md", "| Version | Time per pass (s) | inferences/s | Speedup vs ARM float")
    S, B, G = "o", "s", "D"
    spec = [
        ("ARM only, one core", None, None, None),
        ("original float code, no sqrt (reference)", "ARM, float, original code", [0], [S]),
        ("Checkpoint 1 best serial code", "ARM, float, CP1 best", [0], [S]),
        ("16-bit fixed point (Q3.13)", "ARM, fx16-m0 Q3.13", [0], [S]),
        ("best float: blocked (B = 16) + early abandoning", "ARM, 1 core, best float", [0], [S]),
        ("best fx16: FIXED_NF, EA, -flto, L2 prefetch", "ARM, 1 core, best fx16", [0], [S]),
        ("blocked, sorted by PC1, PCA pruning", "ARM, 1 core, float, blocked set sorted", [0], [S]),
        ("ARM only, both cores", None, None, None),
        ("float, two programs", "ARM, 2 cores, float, two programs", [0, 1], [S, B]),
        ("float, one program", "ARM, 2 cores, float, one program", [0, 1], [S, B]),
        ("fx16, two programs", "ARM, 2 cores, fx16-m0, two programs", [0, 1], [S, B]),
        ("fx16, one program", "ARM, 2 cores, fx16-m0, one program", [0, 1], [S, B]),
        ("fx16 + FIXED_NF + EA, one program", "ARM, 2 cores, fx16-m0 + FIXED_NF", [0, 1], [S, B]),
        ("float, blocked + PCA pruning, split test set", "ARM, 2 cores, float, blocked set sorted", [0], [B]),
        ("ARM + FPGA", None, None, None),
        ("knn_v1 (float, Checkpoint 2)", "ARM + knn_v1 (float), HW-stream", [0], [S]),
        ("knn_v2 (Q3.13): one query per start / batch", "ARM + knn_v2 (Q3.13), HW-stream", [0], [S]),
        ("knn_v2 at 111 MHz", "ARM + knn_v2 at 111 MHz", [0], [S]),
        ("knn_v2 at 111 MHz + both cores share the batch", "knn_v2 at 111 MHz + both cores", [0], [B]),
        ("  the same, cores with FIXED_NF + EA", "the same, cores with FIXED_NF", [0], [B]),
        ("knn_v1 + both cores with PCA pruning", "knn_v1 (float) + both cores", [0], [B]),
        ("knn_v3 t10q1p2: one query per start", "ARM + knn_v3 t10q1p2, one query per start, fast", [0], [S]),
        ("knn_v3 t16q48: groups of 48 / batch", "ARM + knn_v3 t16q48, groups", [0], [G]),
        ("knn_v3 t16q48, faster host: groups / batch", "the same, host with fast conversion", [0, 1], [G, B]),
        ("knn_v3 t16q64l16 at 90.9 MHz: groups / batch", "ARM + knn_v3 t16q64l16", [0, 1], [G, B]),
    ]
    E, color = [], ORANGE
    for lab, start, idx, mk in spec:
        if start is None:
            E.append(dict(label=lab, header=True)); color = AQUA if lab.startswith("ARM + FPGA") else ORANGE; continue
        r = row(t, start)
        vals = [num(r[3], i) for i in idx]
        if lab.startswith("knn_v2 (Q3.13)"):
            vals.append(num(row(t, "ARM + knn_v2, HW-batch")[3])); mk = [S, B]
        if lab.startswith("knn_v3 t16q48: groups"):
            vals.append(num(row(t, "ARM + knn_v3 t16q48, HW-batch total")[3])); mk = [G, B]
        E.append(dict(label=lab, s=vals, markers=mk, color=color,
                      best=lab.startswith(("blocked, sorted", "float, blocked + PCA", "knn_v3 t10q1p2", "knn_v3 t16q64l16"))))
    fig, ax = plt.subplots(figsize=(W, 6.6))
    fmt = lambda e, k: " / ".join(f"{v:g}×" for v in e[k])
    rowchart(fig, [ax], E, [dict(key="s", title="Speedup over one A9 core, original float code (log scale)",
                                  ticks=[1, 2, 5, 10, 20, 50, 100, 200], unit="×", lim=(0.8, 700), fmt=fmt)], 3.0)
    legend_items([("ARM only", ORANGE, "o", False), ("ARM + FPGA", AQUA, "o", False),
                  ("one query at a time (streaming)", INK2, "o", True), ("groups of NQ queries", INK2, "D", True),
                  ("batch", INK2, "s", True)], ax, loc="upper center", bbox_to_anchor=(0.45, -0.03), ncol=3,
                 handletextpad=0.3, columnspacing=1.4)
    save(fig, "fig_cp3_arm_study.svg")


# ================================================================ Part III: FPGA roofline (derived from measured times)
def fig_fpga_roofline():
    OPS = 3 * 43          # per training point and query: subtract, multiply, accumulate for each of the 43 features
    N = 3163 * 7383       # queries x training points per pass
    cp2 = tab("checkpoint2.md", "| Configuration | ARM baseline in the same executable")
    v3 = tab("checkpoint3.md", "| Variant | TW | NQ | Ports |")
    arm = tab("checkpoint3.md", "| Version | Time per pass (s) | inferences/s | Speedup vs ARM float")
    P = []  # (label, intensity ops/B, GOPS, color, ports, clock MHz)
    P.append(("knn_v0 (literal port)", OPS / 176, N * OPS / num(row(cp2, "HW knn_v0, HW-batch total")[2]) / 1e9, BLUE, 1, 100))
    P.append(("knn_v1 (float)", OPS / 176, N * OPS / num(row(cp2, "of which kernel")[2]) / 1e9, BLUE, 1, 100))
    for r in v3:
        tw, nq, ports = int(num(r[1])), int(num(r[2])), int(num(r[3]))
        rowbytes = (11 if tw == 16 else 8) * 8
        lab = clean(r[0]).replace(" (reference)", "")
        P.append((lab if lab.startswith("knn") else "knn_v3 " + lab, nq * OPS / rowbytes, N * OPS / num(r[10]) / 1e9,
                  ORANGE if lab.startswith("knn_v2") else AQUA, ports, 100))
    t91 = num(row(arm, "ARM + knn_v3 t16q64l16")[1], 2)
    P.append(("knn_v3 t16q64l16, 90.9 MHz", 64 * OPS / 88, N * OPS / t91 / 1e9, AQUA, 1, 90.9))
    fig, ax = plt.subplots(figsize=(W, 4.6))
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlim(0.3, 1000); ax.set_ylim(0.04, 200)
    ax.spines["left"].set_visible(True)
    ax.tick_params(axis="y", colors=INK2)
    ticks(ax, [0.3, 1, 3, 10, 30, 100, 300, 1000])
    ticks(ax, [0.1, 0.3, 1, 3, 10, 30, 100], axis="y")
    ax.grid(True, color=GRID, linewidth=0.7, zorder=0)
    peak = 220 * 3 * 0.1  # GOPS: one squared difference (pre-add, multiply, accumulate) per DSP48 per cycle at 100 MHz
    xs = np.logspace(np.log10(0.3), np.log10(1000), 200)
    fig.canvas.draw()
    for bw, name, xl in ((0.8, "1 HP port: 0.8 GB/s", 6), (1.6, "2 HP ports: 1.6 GB/s", 4.2),
                         (4.27, "DDR3 peak: 4.27 GB/s", 0.62)):
        ys = np.minimum(bw * xs, peak)
        ax.plot(xs, ys, color=INK2, linewidth=1.0, dashes=(5, 3.5), zorder=1)
        p0, p1 = ax.transData.transform([(xl, bw * xl), (xl * 2, bw * xl * 2)])
        ang = np.degrees(np.arctan2(p1[1] - p0[1], p1[0] - p0[0]))
        ax.text(xl, bw * xl * 1.22, name, fontsize=6.9, color=INK2, rotation=ang, rotation_mode="anchor",
                ha="left", va="bottom", transform_rotates_text=False)
    ax.text(950, peak * 1.1, f"DSP48 peak: {peak:.0f} GOPS\n(220 DSP48 × 3 operations × 100 MHz)", fontsize=6.9,
            color=INK2, va="bottom", ha="right", linespacing=1.15)
    off = {"knn_v0 (literal port)": (8, 0, "left"), "knn_v1 (float)": (8, -2, "left"), "knn_v2": (8, -3, "left"),
           "knn_v3 t16q1p2": (-8, 4, "right"), "knn_v3 t10q1p2": (8, 0, "left"), "knn_v3 t10q32": (-8, -10, "right"),
           "knn_v3 t16q48": (-10, 12, "right"), "knn_v3 t16q64l16, 90.9 MHz": (6, -20, "left")}
    for lab, I, g, color, ports, mhz in P:
        dot(ax, I, g, color, "s" if ports == 2 else "o")
        dx, dy, ha = off.get(lab, (8, 0, "left"))
        roof = I * 0.8 * ports * mhz / 100   # memory roof of the kernel at its own clock
        ax.annotate(f"{lab}\n{g:.3g} GOPS ({g / roof * 100:.0f}% of roof)", (I, g), xytext=(dx, dy),
                    textcoords="offset points", ha=ha, va="center", fontsize=6.9, color=INK, zorder=6,
                    linespacing=1.15, bbox=dict(boxstyle="round,pad=0.1", fc=SURFACE, ec="none"))
    ax.set_xlabel("Operational intensity (operations per byte read from DDR, log scale)")
    ax.set_ylabel("Performance (GOPS, log scale)")
    legend_items([("float kernels", BLUE, "o", False), ("knn_v2 (fixed point, one query)", ORANGE, "o", False),
                  ("knn_v3 (several queries per pass)", AQUA, "o", False), ("one HP port", INK2, "o", True),
                  ("two HP ports", INK2, "s", True)], ax, loc="lower right", frameon=True, facecolor=SURFACE,
                 edgecolor="none", framealpha=1, handletextpad=0.3)
    save(fig, "fig_cp3_fpga_roofline.svg")


if __name__ == "__main__":
    for f in (fig_landscape, fig_ladder, fig_flag_sweep, fig_hls_ladder, fig_memtest, fig_x86_formats, fig_s8,
              fig_fx_vs_float, fig_s9, fig_fpga_resources, fig_fpga_roofline, fig_arm_study):
        f()
