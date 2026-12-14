#!/usr/bin/env python3
"""
make_plots.py - figures of the HAR-kNN Checkpoint 1 report that are drawn with matplotlib.

    fig_ladder_time_energy.png     Figure 5   time and energy per pass along the ladder
    fig_energy_vs_time.png         Figure 6   energy against time for the builds of Table 5
    fig_thread_scaling.png         Figure 7   thread scaling (sweeps + Table 6)
    fig_wait_policy.png            Figure 8   OMP_WAIT_POLICY and thread binding (sweep, 48 runs)
    fig_vtune_share.png            Figure 9   VTune CPU-time shares per version (Table 7)
    fig_leaderboard.png            Figure 16  throughput and efficiency (Table 9)
    fig_efficiency_gross_idle.png  Figure 17  gross against idle-subtracted efficiency (Tables B1, B2)

Where the numbers come from
  * Figures 5, 6, 9, 16, 17 and the OMP_fixnf line of Figure 7 use values printed in
    the tables of checkpoint1.md (copied below), so the figures always agree with the text.
  * The OMP_simd0 and KNN_SIMD=1 lines of Figure 7 and all of Figure 8 are parsed from the
    sweep files:
        sweep_threads_simd0_short.txt   (KNN_SIMD=0; 2 binding settings x 3 wait policies x T=1..8)
        sweep_threads_simd1.txt         (KNN_SIMD=1; only binding off, default wait policy is used)

Usage:
    python3 make_plots.py --out ~/CHE/report/media
"""
import argparse
import math
import re
import statistics
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch
from matplotlib.ticker import FuncFormatter, NullFormatter

# --------------------------------------------------------------------------
# Style: light surface, categorical slots 1 to 3 of the default palette
# (validated for all-pairs use; aqua is below 3:1 on the surface, so every
# series also has a distinct marker/position and visible labels).
# --------------------------------------------------------------------------
SURFACE = "#ffffff"
INK = "#0b0b0b"
INK2 = "#52514e"
GRID = "#e4e3df"
AXIS = "#b9b8b3"
BLUE, ORANGE, AQUA = "#2a78d6", "#eb6834", "#1baf7a"

plt.rcParams.update({
    "figure.facecolor": SURFACE,
    "axes.facecolor": SURFACE,
    "savefig.facecolor": SURFACE,
    "font.family": "DejaVu Sans",
    "font.size": 9.5,
    "axes.edgecolor": AXIS,
    "axes.labelcolor": INK2,
    "axes.titlecolor": INK,
    "axes.titlesize": 10.5,
    "axes.titleweight": "bold",
    "xtick.color": INK2,
    "ytick.color": INK2,
    "text.color": INK,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "legend.frameon": False,
})

# --------------------------------------------------------------------------
# Data copied from the report (WISDM, K=3, double unless stated otherwise)
# --------------------------------------------------------------------------
# Table 2, session 1: (label, s/pass, energy mJ/pass)
TABLE2 = [
    ("V0", 0.697, 29527),
    ("V1", 0.661, 27203),
    ("V2a", 0.523, 22121),
    ("V2b", 0.520, 22178),
    ("Vref", 0.526, 22038),
    ("V3", 0.206, 9588),
    ("Vbest", 0.200, 9272),
    ("Vbest, no sqrt", 0.185, 8812),
]
# Table 5, session 3
T5_SERIAL = [
    ("Vfused_fixnf", 0.136, 6572),
    ("Vfused_fixnf_r2", 0.128, 6232),
    ("Vfused_fixnf_r2, no sqrt", 0.122, 5972),
]
T5_OMP = [
    ("OMP_simd0, T=6", 0.076, 6084),
    ("OMP_fixnf, T=6", 0.051, 4204),
    ("OMP_fixnf, no sqrt, T=6", 0.049, 4141),
]
# Table 5, all rows: (label, kind, s/pass, energy mJ/pass)
TABLE5 = [
    ("V0", "serial", 0.693, 29124),
    ("Vbest", "serial", 0.198, 9308),
    ("Vfused_fixnf", "serial", 0.136, 6572),
    ("Vfused_fixnf_r2", "serial", 0.128, 6232),
    ("Vfused_fixnf_r2, no sqrt", "serial", 0.122, 5972),
    ("OMP_simd0, T=6", "omp", 0.076, 6084),
    ("OMP_fixnf, T=1", "omp", 0.150, 7160),
    ("OMP_fixnf, T=4", "omp", 0.066, 4825),
    ("OMP_fixnf, T=6", "omp", 0.051, 4204),
    ("OMP_fixnf, T=7", "omp", 0.055, 4387),
    ("OMP_fixnf, no sqrt, T=6", "omp", 0.049, 4141),
    ("OMP_fixnf, no sqrt, T=7", "omp", 0.050, 4107),
]
# Table 6, session 3, OMP_fixnf: T -> (s/pass, speedup over 1 thread as printed)
TABLE6 = {1: (0.150, 1.00), 4: (0.066, 2.28), 6: (0.051, 2.93), 7: (0.055, 2.72)}
# Table 9, float, OMP_fixnf without sqrt at T=6: (K, inferences/s, inferences/mJ gross)
TABLE9 = {
    "WISDM": [(3, 88698, 1.18), (5, 94491, 1.22), (20, 69614, 0.92)],
    "PAMAP2": [(3, 70398, 0.85), (5, 70990, 0.86), (20, 59924, 0.73)],
}


# Table 7, VTune Hotspots (percent of total CPU time). libgomp is the sum of its named
# entries (22.9% and 24.4%; with [Others] OMPfx6 would be 25.0%).
# (version, threads, get_3_NN or its parallel body, select_3_nearest, libgomp)
TABLE7 = [
    ("V0", 1, 95.8, 4.0, 0.0),
    ("Vbest", 1, 85.7, 14.1, 0.0),
    ("OMP6", 6, 77.0, 0.0, 22.9),
    ("Vfx_r2", 1, 99.8, 0.0, 0.0),
    ("OMPfx6", 6, 75.0, 0.0, 24.4),
]

# Tables B1 (WISDM) and B2 (PAMAP2), float, session 4:
# (scenario, K) -> [(tag, inf/mJ gross, inf/mJ idle-subtracted, energy spread %)]
EFFICIENCY = {
    ("WISDM", 3): [("V0", 0.14, 0.47, 2.6), ("Vbest", 0.46, 1.13, 3.9), ("Vfx_ns", 0.82, 1.98, 4.4),
                   ("OMPns_T1", 0.67, 1.72, 2.5), ("OMPns_T6", 1.18, 1.88, 0.4), ("OMP_T6", 1.10, 1.78, 0.8)],
    ("WISDM", 5): [("V0", 0.12, 0.39, 1.1), ("Vbest", 0.31, 0.87, 3.9),
                   ("OMPns_T1", 0.75, 1.88, 2.5), ("OMPns_T6", 1.22, 1.90, 1.1), ("OMP_T6", 1.15, 1.81, 0.3)],
    ("WISDM", 20): [("V0", 0.08, 0.25, 1.2), ("Vbest", 0.13, 0.39, 3.1),
                    ("OMPns_T1", 0.65, 1.61, 1.0), ("OMPns_T6", 0.92, 1.45, 0.6), ("OMP_T6", 0.87, 1.39, 7.8)],
    ("PAMAP2", 3): [("V0", 0.07, 0.24, 9.2), ("Vbest", 0.38, 0.96, 4.2), ("Vfx_ns", 0.58, 1.36, 10.8),
                    ("OMPns_T1", 0.48, 1.16, 2.4), ("OMPns_T6", 0.85, 1.29, 1.1), ("OMP_T6", 0.82, 1.25, 9.3)],
    ("PAMAP2", 5): [("V0", 0.07, 0.23, 0.9), ("Vbest", 0.28, 0.76, 5.6),
                    ("OMPns_T1", 0.52, 1.29, 7.8), ("OMPns_T6", 0.86, 1.29, 1.9), ("OMP_T6", 0.83, 1.26, 0.7)],
    ("PAMAP2", 20): [("V0", 0.06, 0.18, 3.0), ("Vbest", 0.14, 0.42, 8.1),
                     ("OMPns_T1", 0.50, 1.20, 2.7), ("OMPns_T6", 0.73, 1.11, 0.1), ("OMP_T6", 0.70, 1.08, 0.9)],
}
NOISY_SPREAD = 7.0  # percent; the report's threshold for noisy rows (Section 2.2)


# --------------------------------------------------------------------------
# Helpers
# --------------------------------------------------------------------------
def read_sweep(path):
    """Parse a sweep file. Returns {(bind, wait, T): (median_s, sd_s)}."""
    if not path.is_file():
        raise SystemExit(f"ERROR: {path} not found. Run from the folder that holds the sweep "
                         f"files or pass --sweeps-dir.")
    pat = re.compile(r"bind=(\d+)\s+wait=(\w+)\s+T=(\d+)\b.*?median_s=([0-9.]+).*?sd_s=([0-9.]+)")
    runs = {}
    for line in path.read_text(errors="replace").splitlines():
        m = pat.search(line)
        if m:
            b, w, t, med, sd = m.groups()
            runs.setdefault((int(b), w, int(t)), []).append((float(med), float(sd)))
    if not runs:
        raise SystemExit(f"ERROR: no sweep lines recognised in {path}")
    return {k: (statistics.median(x[0] for x in v), statistics.median(x[1] for x in v))
            for k, v in runs.items()}


def default_series(sweep):
    """bind=0, wait=default -> {T: (median_s, sd_s)} sorted by T."""
    s = {t: v for (b, w, t), v in sweep.items() if b == 0 and w == "default"}
    if sorted(s) != list(range(1, 9)):
        raise SystemExit(f"ERROR: expected T=1..8 for bind=0 wait=default, found {sorted(s)}")
    return dict(sorted(s.items()))


def style_axes(ax, grid_axis="y"):
    ax.set_axisbelow(True)
    ax.grid(axis=grid_axis, color=GRID, linewidth=0.8)
    ax.tick_params(length=0)
    for side in ("left", "bottom"):
        ax.spines[side].set_color(AXIS)


def save(fig, out_dir, name):
    path = out_dir / name
    fig.savefig(path, dpi=200, bbox_inches="tight")
    plt.close(fig)
    print(f"  wrote {path}")


def check(name, got, want, tol=0.02):
    ok = abs(got - want) <= tol
    print(f"    [{'ok' if ok else 'MISMATCH'}] {name}: {got:.2f} (report says {want})")


def check_le(name, got, bound):
    """For claims of the form 'X or less'."""
    print(f"    [{'ok' if got <= bound else 'MISMATCH'}] {name}: {got:.2f} (report says {bound} or less)")


# --------------------------------------------------------------------------
# Figure 5
# --------------------------------------------------------------------------
def fig5(out_dir):
    groups = [
        ("Flag ladder (session 1, Table 2)", BLUE, TABLE2),
        ("Serial source changes (session 3, Table 5)", ORANGE, T5_SERIAL),
        ("OpenMP, 6 threads (session 3, Table 5)", AQUA, T5_OMP),
    ]
    ys, names, times, energies, colors = [], [], [], [], []
    y = 0.0
    for _, color, rows in groups:
        for name, t, e in rows:
            ys.append(y)
            names.append(name)
            times.append(t)
            energies.append(e)
            colors.append(color)
            y += 1.0
        y += 0.7  # gap between groups

    fig, (ax1, ax2) = plt.subplots(1, 2, sharey=True, figsize=(10.5, 5.6))
    panels = ((ax1, times, "{:.3f}", "Time per pass (s)"),
              (ax2, energies, "{:,.0f}", "Energy per pass (mJ)"))
    for ax, vals, fmt, title in panels:
        ax.barh(ys, vals, height=0.62, color=colors, edgecolor=SURFACE, linewidth=1.0)
        top = max(vals)
        ax.set_xlim(0, top * 1.17)
        for yy, v in zip(ys, vals):
            ax.text(v + top * 0.012, yy, fmt.format(v), va="center", ha="left",
                    fontsize=8.5, color=INK2)
        ax.set_title(title, loc="left", pad=8)
        style_axes(ax, "x")
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:,.3g}" if v < 1 else f"{v:,.0f}"))
    ax1.set_yticks(ys)
    ax1.set_yticklabels(names, fontsize=9, color=INK)
    ax1.invert_yaxis()
    ax2.tick_params(axis="y", length=0)

    handles = [Patch(facecolor=c, label=lbl) for lbl, c, _ in groups]
    fig.legend(handles=handles, loc="upper left", ncol=3, bbox_to_anchor=(0.01, 1.01),
               fontsize=9, labelcolor=INK2, handlelength=1.2, columnspacing=1.8)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, out_dir, "fig_ladder_time_energy.png")

    print("    plotted values (compare with Tables 2 and 5):")
    for n, t, e in zip(names, times, energies):
        print(f"      {n:<28s} {t:.3f} s  {e:>7,d} mJ")


# --------------------------------------------------------------------------
# Figure 6
# --------------------------------------------------------------------------
# label offsets in points: (dx, dy, horizontal alignment). A leader line is drawn
# whenever the label is moved far from its point.
LABEL_POS = {
    "V0": (-10, 10, "right"),
    "Vbest": (10, 8, "left"),
    "Vfused_fixnf": (55, -30, "left"),
    "Vfused_fixnf_r2": (64, -46, "left"),  # dx chosen so the three labels start at the same x
    "Vfused_fixnf_r2, no sqrt": (71, -62, "left"),
    "OMP_simd0, T=6": (-10, 16, "right"),
    "OMP_fixnf, T=1": (12, 12, "left"),
    "OMP_fixnf, T=4": (-12, 12, "right"),
    "OMP_fixnf, T=7": (10, -4, "left"),
}
# Three OpenMP points lie within about 4% of each other in both axes and cannot be
# told apart at this scale: they share one callout. (T=7 with sqrt, 0.055 s, sits apart and has its own label.)
CLUSTER = ("OMP_fixnf, T=6", "OMP_fixnf, no sqrt, T=6", "OMP_fixnf, no sqrt, T=7")


def fig6(out_dir):
    fig, ax = plt.subplots(figsize=(8.6, 6.2))
    ax.set_xscale("log")
    ax.set_yscale("log")
    xlo, xhi, ylo, yhi = 0.035, 1.0, 2800, 45000
    ax.set_xlim(xlo, xhi)
    ax.set_ylim(ylo, yhi)

    # constant-power guides: E[mJ] = P[W] * t[s] * 1000
    for p in (40, 80):
        xs = [xlo, xhi]
        ax.plot(xs, [p * 1000 * x for x in xs], color=AXIS, lw=1.0, ls=(0, (4, 3)), zorder=1)
    ax.text(0.93, 40 * 1000 * 0.93, "40 W", color=INK2, fontsize=8.5, ha="right", va="top")
    ax.text(0.50, 80 * 1000 * 0.50, "80 W", color=INK2, fontsize=8.5, ha="right", va="bottom")

    style = {"serial": (BLUE, "o", "Serial (1 thread)"), "omp": (ORANGE, "s", "OpenMP")}
    cluster_pts = []
    for label, kind, t, e in TABLE5:
        color, marker, _ = style[kind]
        ax.plot(t, e, marker=marker, ms=8, color=color, mec=SURFACE, mew=1.3, ls="none", zorder=3)
        if label in CLUSTER:
            cluster_pts.append((t, e))
            continue
        dx, dy, ha = LABEL_POS[label]
        far = abs(dx) > 20 or abs(dy) > 20
        ax.annotate(label, (t, e), xytext=(dx, dy), textcoords="offset points", ha=ha,
                    va="center", fontsize=8.5, color=INK,
                    arrowprops=dict(arrowstyle="-", color=AXIS, lw=0.7, shrinkA=0, shrinkB=5,
                                    relpos=(0.0, 0.5) if ha == "left" else (1.0, 0.5))
                    if far else None, zorder=4)
    cx = statistics.median(p[0] for p in cluster_pts)
    cy = statistics.median(p[1] for p in cluster_pts)
    ax.annotate("OMP_fixnf, T=6 with and without sqrt,\nand T=7 without sqrt\n(3 overlapping points)",
                (cx, cy), xytext=(34, -38), textcoords="offset points", ha="left", va="center",
                fontsize=8.5, color=INK, linespacing=1.25,
                arrowprops=dict(arrowstyle="-", color=AXIS, lw=0.7, shrinkA=0, shrinkB=6,
                                relpos=(0.0, 0.5)), zorder=4)

    ax.set_xlabel("Time per pass (s, log scale)")
    ax.set_ylabel("Energy per pass (mJ, log scale)")
    ax.set_xticks([0.05, 0.1, 0.2, 0.5, 1.0])
    ax.set_yticks([4000, 6000, 10000, 20000, 40000])
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
    ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:,.0f}"))
    ax.xaxis.set_minor_formatter(NullFormatter())
    ax.yaxis.set_minor_formatter(NullFormatter())
    ax.grid(color=GRID, linewidth=0.8, which="major")
    ax.set_axisbelow(True)
    ax.tick_params(length=0, which="both")

    handles = [Line2D([], [], marker=m, color=c, ms=8, mec=SURFACE, mew=1.2, ls="none", label=lbl)
               for c, m, lbl in style.values()]
    handles.append(Line2D([], [], color=AXIS, lw=1.0, ls=(0, (4, 3)), label="constant power (E = P x t)"))
    ax.legend(handles=handles, loc="upper left", fontsize=9, labelcolor=INK2, handletextpad=0.6)
    fig.tight_layout()
    save(fig, out_dir, "fig_energy_vs_time.png")


# --------------------------------------------------------------------------
# Figure 7
# --------------------------------------------------------------------------
def fig7(out_dir, sweeps_dir):
    s0 = default_series(read_sweep(sweeps_dir / "sweep_threads_simd0_short.txt"))
    s1 = default_series(read_sweep(sweeps_dir / "sweep_threads_simd1.txt"))

    print("    checks against the numbers quoted in Section 1.3.2:")
    for t, want in ((1, 1.83), (4, 1.21), (6, 1.20), (8, 1.21)):
        check(f"KNN_SIMD=1 / KNN_SIMD=0 at T={t}", s1[t][0] / s0[t][0], want)
    check("scaling 1 to 6 threads, KNN_SIMD=1", s1[1][0] / s1[6][0], 4.9)
    check("scaling 1 to 6 threads, KNN_SIMD=0", s0[1][0] / s0[6][0], 3.2)

    t8_unstable = 8  # T=8 is shown with open markers (unstable passes, Section 1.3.4)
    series = [
        ("OMP_simd0 (KNN_SIMD=0, sweep)", "SIMD=0", BLUE, "o",
         {t: v[0] for t, v in s0.items()}, {t: s0[1][0] / v[0] for t, v in s0.items()}),
        ("KNN_SIMD=1 (omp simd pragma, sweep)", "SIMD=1", ORANGE, "s",
         {t: v[0] for t, v in s1.items()}, {t: s1[1][0] / v[0] for t, v in s1.items()}),
        ("OMP_fixnf (session 3, Table 6)", "fixnf", AQUA, "D",
         {t: v[0] for t, v in TABLE6.items()}, {t: v[1] for t, v in TABLE6.items()}),
    ]

    fig, (axt, axs) = plt.subplots(1, 2, figsize=(10.5, 4.7))
    for ax in (axt, axs):
        style_axes(ax, "y")
        ax.set_xlim(0.6, 9.4)
        ax.set_xticks(range(1, 9))
        ax.set_xlabel("OpenMP threads")

    for _, short, color, marker, times, speedups in series:
        for ax, data in ((axt, times), (axs, speedups)):
            ts = sorted(data)
            ax.plot(ts, [data[t] for t in ts], color=color, lw=1.8, zorder=2)
            for t in ts:
                hollow = (t == t8_unstable)
                ax.plot(t, data[t], marker=marker, ms=7.5, ls="none", zorder=3,
                        mfc=SURFACE if hollow else color, mec=color, mew=1.6)
            if ax is axs:  # direct labels only where the line ends are well separated
                last = ts[-1]
                ax.annotate(short, (last, data[last]), xytext=(9, 0), textcoords="offset points",
                            va="center", fontsize=8.5, color=INK)

    # ideal scaling reference on the speedup panel
    axs.plot([1, 8], [1, 8], color=AXIS, lw=1.0, ls=(0, (4, 3)), zorder=1)
    axs.annotate("ideal", (7.2, 7.2), xytext=(-6, 8), textcoords="offset points", ha="right",
                 fontsize=8.5, color=INK2)

    axt.set_title("Time per pass (s)", loc="left", pad=8)
    axs.set_title("Speedup over 1 thread of the same build", loc="left", pad=8)
    axt.set_ylim(0, 0.45)
    axs.set_ylim(0, 8.5)
    axt.set_ylabel("s/pass")
    axs.set_ylabel("t(1 thread) / t(T)")

    sd8 = s0[8][1]
    axt.annotate(f"T=8 (open markers): median is\nlow but passes are unstable\n(sd {sd8:.2f} s in the SIMD=0 sweep)",
                 (8, (s0[8][0] + s1[8][0]) / 2), xytext=(-6, 52), textcoords="offset points", ha="right",
                 fontsize=8.2, color=INK2,
                 arrowprops=dict(arrowstyle="-", color=AXIS, lw=0.7, shrinkB=6))

    handles = [Line2D([], [], color=c, marker=m, lw=1.8, ms=7, label=lbl)
               for lbl, _, c, m, _, _ in series]
    fig.legend(handles=handles, loc="upper left", ncol=3, bbox_to_anchor=(0.01, 1.02),
               fontsize=9, labelcolor=INK2, columnspacing=1.8)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    save(fig, out_dir, "fig_thread_scaling.png")


# --------------------------------------------------------------------------
# Figure 16 (leaderboard)
# --------------------------------------------------------------------------
def fig14(out_dir):
    fig, (axa, axb) = plt.subplots(1, 2, figsize=(10.5, 4.5))
    colors = {"WISDM": BLUE, "PAMAP2": ORANGE}
    width = 0.36
    gap = 0.19
    ks = [k for k, _, _ in TABLE9["WISDM"]]
    panels = ((axa, 1, "{:,.0f}", "Throughput (inferences/s)"),
              (axb, 2, "{:.2f}", "Energy efficiency (inferences/mJ, gross)"))
    for ax, col, fmt, title in panels:
        top = 0
        for i, (scen, rows) in enumerate(TABLE9.items()):
            xs = [j + (-gap if i == 0 else gap) for j in range(len(rows))]
            vals = [r[col] for r in rows]
            top = max(top, max(vals))
            ax.bar(xs, vals, width=width, color=colors[scen], edgecolor=SURFACE, linewidth=1.0)
        for i, (scen, rows) in enumerate(TABLE9.items()):
            for j, r in enumerate(rows):
                ax.text(j + (-gap if i == 0 else gap), r[col] + top * 0.015, fmt.format(r[col]),
                        ha="center", va="bottom", fontsize=8.5, color=INK2)
        ax.set_ylim(0, top * 1.14)
        ax.set_xticks(range(len(ks)))
        ax.set_xticklabels([f"K={k}" for k in ks], color=INK)
        ax.set_title(title, loc="left", pad=8)
        style_axes(ax, "y")
        ax.yaxis.set_major_formatter(FuncFormatter(
            (lambda v, _: f"{v:,.0f}") if col == 1 else (lambda v, _: f"{v:.1f}")))
    handles = [Patch(facecolor=c, label=s) for s, c in colors.items()]
    fig.legend(handles=handles, loc="upper left", ncol=2, bbox_to_anchor=(0.01, 1.02),
               fontsize=9, labelcolor=INK2, handlelength=1.2, columnspacing=1.8)
    fig.tight_layout(rect=(0, 0, 1, 0.92))
    save(fig, out_dir, "fig_leaderboard.png")


# --------------------------------------------------------------------------
# Figure 8: wait policy and thread binding
# --------------------------------------------------------------------------
POLICIES = (("default", BLUE, "o"), ("active", ORANGE, "s"), ("passive", AQUA, "D"))


def fig_wait(out_dir, sweeps_dir):
    sw = read_sweep(sweeps_dir / "sweep_threads_simd0_short.txt")
    ts = list(range(1, 9))
    missing = [(b, w, t) for b in (0, 1) for w, _, _ in POLICIES for t in ts if (b, w, t) not in sw]
    if missing:
        raise SystemExit(f"ERROR: sweep_threads_simd0_short.txt lacks {len(missing)} of the 48 runs "
                         f"(first missing: bind={missing[0][0]} wait={missing[0][1]} T={missing[0][2]})")

    def med(b, w, t):
        return sw[(b, w, t)][0]

    # binding effect in percent: bound against unbound, same policy and thread count
    effect = {w: {t: (med(1, w, t) / med(0, w, t) - 1) * 100 for t in ts} for w, _, _ in POLICIES}
    worst = max(abs(effect[w][t]) for w, _, _ in POLICIES for t in range(4, 9))
    band = math.ceil(worst * 10) / 10  # rounded up to 0.1%, as quoted in the report

    print("    checks against the numbers quoted in Section 1.3.4:")
    check_le("binding effect, largest |change| for T=4..8, all policies (%)", worst, 1.3)
    check("passive / default at T=2 (unbound)", med(0, "passive", 2) / med(0, "default", 2), 1.7, tol=0.1)
    check("passive / default at T=8 (unbound; report: 10x)", med(0, "passive", 8) / med(0, "default", 8), 10.0, tol=0.3)
    act = max(abs(med(b, "active", t) / med(b, "default", t) - 1) * 100
              for b in (0, 1) for t in (1, 4, 5, 6, 7, 8))
    check_le("active against default, T=1 and T=4..8, largest |difference| (%)", act, 1.5)
    sd8 = [sw[(b, w, 8)][1] for b in (0, 1) for w in ("default", "active")]
    print(f"    T=8 sd, default and active: {min(sd8):.2f} to {max(sd8):.2f} s (report: 0.06 to 0.29 s)")

    fig, (axt, axe) = plt.subplots(1, 2, figsize=(10.5, 4.7))

    # left: time per pass without binding; active is drawn wider underneath so that the
    # overlap with the default policy is visible
    for w, color, marker in POLICIES:
        under = (w == "active")
        axt.plot(ts, [med(0, w, t) for t in ts], color=color, lw=3.4 if under else 1.6,
                 marker=marker, ms=8.5 if under else 5.5, mfc=color, mec=color,
                 zorder=2 if under else 3)
    style_axes(axt, "y")
    axt.set_xlim(0.6, 8.4)
    axt.set_xticks(ts)
    axt.set_ylim(0, 0.65)
    axt.set_xlabel("OpenMP threads")
    axt.set_ylabel("s/pass")
    axt.set_title("Time per pass, binding off (s)", loc="left", pad=8)
    axt.text(4.2, 0.165, "default and active overlap", ha="center", va="bottom", fontsize=8.2, color=INK2)
    axt.annotate(f"T=8, default and active: unstable\npasses (sd {min(sd8):.2f} to {max(sd8):.2f} s)",
                 (8, med(0, "default", 8)), xytext=(-8, 62), textcoords="offset points", ha="right",
                 fontsize=8.2, color=INK2, linespacing=1.25,
                 arrowprops=dict(arrowstyle="-", color=AXIS, lw=0.7, shrinkB=7))

    # right: effect of binding, in percent
    style_axes(axe, "y")
    axe.set_xlim(0.6, 8.4)
    axe.set_xticks(ts)
    axe.set_ylim(-7, 13)
    axe.axhspan(-band, band, xmin=(3.5 - 0.6) / 7.8, xmax=1.0, color=GRID, zorder=0)
    axe.axvspan(1.5, 3.5, color="#f1f0ec", zorder=0)
    axe.axhline(0, color=AXIS, lw=1.0, zorder=1)
    for w, color, marker in POLICIES:
        axe.plot(ts, [effect[w][t] for t in ts], color=color, lw=1.6, marker=marker, ms=5.5, zorder=3)
    axe.text(2.5, -6.6, "T=2 and 3:\nnoisy passes,\nsd 0.010 to 0.015 s", ha="center", va="bottom",
             fontsize=7.8, color=INK2, linespacing=1.25)
    axe.annotate(f"T=4 to 8: all within\n\u00b1{band:.1f}% (grey band)", (6.0, band), xytext=(0, 26),
                 textcoords="offset points", ha="center", fontsize=8.2, color=INK2, linespacing=1.25,
                 arrowprops=dict(arrowstyle="-", color=AXIS, lw=0.7, shrinkB=2))
    axe.set_xlabel("OpenMP threads")
    axe.set_ylabel("change with binding on (%)")
    axe.set_title("Effect of thread binding (bound against unbound)", loc="left", pad=8)

    handles = [Line2D([], [], color=c, marker=m, lw=1.8, ms=6.5, label=f"OMP_WAIT_POLICY={w}")
               for w, c, m in POLICIES]
    fig.legend(handles=handles, loc="upper left", ncol=3, bbox_to_anchor=(0.01, 1.02),
               fontsize=9, labelcolor=INK2, columnspacing=1.8)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    save(fig, out_dir, "fig_wait_policy.png")


# --------------------------------------------------------------------------
# Figure 9: VTune shares per version
# --------------------------------------------------------------------------
def fig_vtune(out_dir):
    series = (("get_3_NN (OpenMP: parallel body)", BLUE, "#ffffff", 2),
              ("select_3_nearest", ORANGE, INK, 3),
              ("libgomp (named entries)", AQUA, INK, 4))
    fig, ax = plt.subplots(figsize=(9.2, 3.9))
    ys = list(range(len(TABLE7)))
    for y, row in zip(ys, TABLE7):
        left = 0.0
        vals = row[2:]
        for (name, color, txt, _), v in zip(series, vals):
            if v <= 0:
                continue
            ax.barh(y, v, left=left, height=0.62, color=color, edgecolor=SURFACE, linewidth=1.0)
            if v >= 3.0:
                ax.text(left + v / 2, y, f"{v:.1f}%", ha="center", va="center",
                        fontsize=9 if v >= 8 else 7.8, color=txt)
            left += v
        rest = 100.0 - left
        if rest > 0.05:  # share not listed in Table 7 (at most 0.6%)
            ax.barh(y, rest, left=left, height=0.62, color=GRID, edgecolor=SURFACE, linewidth=1.0)
    ax.set_yticks(ys)
    ax.set_yticklabels([f"{r[0]}\n{r[1]} thread{'s' if r[1] > 1 else ''}" for r in TABLE7],
                       fontsize=9, color=INK)
    ax.invert_yaxis()
    ax.set_xlim(0, 100)
    ax.set_xlabel("Share of total CPU time (%)")
    style_axes(ax, "x")
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:.0f}"))
    handles = [Patch(facecolor=c, label=n) for n, c, _, _ in series]
    handles.append(Patch(facecolor=GRID, label="not listed in Table 7 (0.6% at most)"))
    fig.legend(handles=handles, loc="upper left", ncol=4, bbox_to_anchor=(0.01, 1.03),
               fontsize=8.6, labelcolor=INK2, handlelength=1.2, columnspacing=1.5)
    fig.tight_layout(rect=(0, 0, 1, 0.92))
    save(fig, out_dir, "fig_vtune_share.png")


# --------------------------------------------------------------------------
# Figure 17: gross against idle-subtracted efficiency
# --------------------------------------------------------------------------
EFF_LABELS = {"V0": "V0", "Vbest": "Vbest", "Vfx_ns": "Vfx_ns", "OMPns_T1": "OMPns\nT1",
              "OMPns_T6": "OMPns\nT6", "OMP_T6": "OMP\nT6"}


def fig_efficiency(out_dir):
    plt.rcParams["hatch.linewidth"] = 1.0
    fig, axes = plt.subplots(2, 3, sharey=True, figsize=(11.8, 6.6))
    width = 0.38
    print("    best build per panel, (gross | idle-subtracted); '*' = energy spread of the best row is 7% or more:")
    for r, scen in enumerate(("WISDM", "PAMAP2")):
        for c, k in enumerate((3, 5, 20)):
            ax = axes[r][c]
            rows = EFFICIENCY[(scen, k)]
            # the best bars are all those that tie with the maximum at the printed precision
            top_g = round(max(r_[1] for r_ in rows), 2)
            top_i = round(max(r_[2] for r_ in rows), 2)
            best_g = {i for i, r_ in enumerate(rows) if round(r_[1], 2) == top_g}
            best_i = {i for i, r_ in enumerate(rows) if round(r_[2], 2) == top_i}
            for i, (tag, gross, idle, spread) in enumerate(rows):
                noisy = spread >= NOISY_SPREAD
                for off, val, color, is_best in ((-width / 2, gross, BLUE, i in best_g),
                                                 (width / 2, idle, ORANGE, i in best_i)):
                    ax.bar(i + off, val, width=width, color=color,
                           edgecolor=INK if is_best else SURFACE, linewidth=1.6 if is_best else 0.8,
                           hatch="////" if noisy else None, zorder=2)
                    ax.text(i + off, val + 0.03, f"{val:.2f}", ha="center", va="bottom", fontsize=6.9,
                            color=INK if is_best else INK2, fontweight="bold" if is_best else "normal")
            ax.set_xticks(range(len(rows)))
            ax.set_xticklabels([EFF_LABELS[t[0]] for t in rows], fontsize=8, color=INK)
            ax.set_xlim(-0.6, len(rows) - 0.4)
            ax.set_ylim(0, 2.3)
            ax.set_title(f"{scen}, K={k}", loc="left", pad=6)
            style_axes(ax, "y")
            if c == 0:
                ax.set_ylabel("inferences/mJ")
            names = lambda idx: " = ".join(rows[i][0] + ("*" if rows[i][3] >= NOISY_SPREAD else "")
                                           for i in sorted(idx))
            print(f"      {scen:<6s} K={k:<2d} gross: {names(best_g)} ({top_g:.2f})"
                  f" | idle-subtracted: {names(best_i)} ({top_i:.2f})")

    handles = [Patch(facecolor=BLUE, label="gross (inferences/mJ)"),
               Patch(facecolor=ORANGE, label="idle-subtracted (inferences/mJ)"),
               Patch(facecolor="#9b9a95", edgecolor=SURFACE, hatch="////",
                     label=f"hatched: energy spread {NOISY_SPREAD:.0f}% or more"),
               Patch(facecolor=SURFACE, edgecolor=INK, linewidth=1.6,
                     label="outlined: highest in the panel for that metric (ties included)")]
    fig.legend(handles=handles, loc="upper left", ncol=4, bbox_to_anchor=(0.01, 1.0),
               fontsize=8.8, labelcolor=INK2, handlelength=1.3, columnspacing=1.6)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    save(fig, out_dir, "fig_efficiency_gross_idle.png")


# --------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sweeps-dir", default="~/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/results/sweeps", help="folder with the two sweep_threads_*.txt files (default: ~/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a/results/sweeps)")
    ap.add_argument("--out", default="media", help="output folder for the PNG files (default: media)")
    args = ap.parse_args()
    out_dir = Path(args.out).expanduser()
    out_dir.mkdir(parents=True, exist_ok=True)
    sweeps_dir = Path(args.sweeps_dir).expanduser()

    print("Figure 5"); fig5(out_dir)
    print("Figure 6"); fig6(out_dir)
    print("Figure 7"); fig7(out_dir, sweeps_dir)
    print("Figure 8"); fig_wait(out_dir, sweeps_dir)
    print("Figure 9"); fig_vtune(out_dir)
    print("Figure 16"); fig14(out_dir)
    print("Figure 17"); fig_efficiency(out_dir)


if __name__ == "__main__":
    main()