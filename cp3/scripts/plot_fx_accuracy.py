#!/usr/bin/env python3
"""CP3: summary and figure of the binary-point sweep (cp3/results/fx_accuracy.csv).
usage: python3 cp3/scripts/plot_fx_accuracy.py  ->  cp3/results/fx_accuracy_summary.md, report/media/cp3_fx_accuracy.png"""
import csv, os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
rows = list(csv.DictReader(open(f"{ROOT}/cp3/results/fx_accuracy.csv")))
for r in rows:
    r["K"] = int(r["K"]); r["accuracy"] = float(r["accuracy"]); r["diff_float"] = int(r["diff_float"])
    r["F"] = int(r["F"]) if r["F"] else None
SC = ["wisdm", "pamap2"]; KS = [3, 5, 20]
FMTS = [("fx16_m0", "16-bit, mode 0 (wide accumulator)"), ("fx16_m1", "16-bit, mode 1 (all operations in 16 bits)"),
        ("fx32_m0", "32-bit, mode 0 (wide accumulator)"), ("fx32_m1", "32-bit, mode 1 (all operations in 32 bits)")]
N = {"wisdm": 3163, "pamap2": 1008}

# ---------------- summary table
md = ["# CP3 binary-point sweep: summary", "",
      "Q*I*.*F*: I = W - F integer bits including the sign. *diff* = test instances whose class differs from the float version.", ""]
for sc in SC:
    md += [f"## {sc.upper()} ({N[sc]} test instances)", "",
           "| K | float accuracy | format | F range with 0 diff | best F (fewest diff, then largest F) | accuracy there | diff there | min accuracy over the sweep (F) |",
           "|---|---|---|---|---|---|---|---|"]
    for k in KS:
        fl = next(r for r in rows if r["scenario"] == sc and r["K"] == k and r["format"] == "float")
        for f, _ in FMTS:
            g = sorted((r for r in rows if r["scenario"] == sc and r["K"] == k and r["format"] == f), key=lambda r: r["F"])
            if not g:
                continue
            zero = [r["F"] for r in g if r["diff_float"] == 0]
            zr = f"{min(zero)}..{max(zero)}" if zero else "none"
            if zero and len(zero) != max(zero) - min(zero) + 1:
                zr += " (not contiguous)"
            best = min(g, key=lambda r: (r["diff_float"], -r["F"]))
            worst = min(g, key=lambda r: r["accuracy"])
            md.append(f"| {k} | {fl['accuracy']:.2f}% | {f} | {zr} | Q{int(f[2:4]) - best['F']}.{best['F']} | "
                      f"{best['accuracy']:.2f}% | {best['diff_float']} | {worst['accuracy']:.2f}% (F={worst['F']}) |")
    md.append("")
open(f"{ROOT}/cp3/results/fx_accuracy_summary.md", "w").write("\n".join(md) + "\n")

# ---------------- figure: accuracy vs F, small multiples (scenario x K)
SURFACE, INK, INK2, GRID, REF = "#fcfcfb", "#0b0b0b", "#52514e", "#e4e3df", "#8a8984"
C16, C32 = "#2a78d6", "#eb6834"                      # validated categorical pair (CP2 figures)
style = {"fx16_m0": (C16, "-", "o"), "fx16_m1": (C16, "--", "s"), "fx32_m0": (C32, "-", "o"), "fx32_m1": (C32, "--", "s")}
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 8.5})
fig, axs = plt.subplots(2, 3, figsize=(10.5, 5.6), dpi=200, sharex=True)
fig.patch.set_facecolor(SURFACE)
for i, sc in enumerate(SC):
    for j, k in enumerate(KS):
        ax = axs[i][j]; ax.set_facecolor(SURFACE)
        fl = next(r for r in rows if r["scenario"] == sc and r["K"] == k and r["format"] == "float")["accuracy"]
        lo = fl
        for f, lab in FMTS[2:] + FMTS[:2]:      # 32-bit first (wide), 16-bit on top (narrow): mode 0 lines coincide
            g = sorted((r for r in rows if r["scenario"] == sc and r["K"] == k and r["format"] == f), key=lambda r: r["F"])
            if not g:
                continue
            c, ls, mk = style[f]
            w16 = f.startswith("fx16")
            ax.plot([r["F"] for r in g], [r["accuracy"] for r in g], color=c, linestyle=ls, linewidth=1.5 if w16 else 3.6,
                    marker=mk, markersize=2.6 if w16 else 4.2, label=lab, zorder=3 if w16 else 2)
            lo = min(lo, min(r["accuracy"] for r in g))
        ax.axhline(fl, color=REF, linewidth=1, linestyle=":", zorder=0)
        ax.set_ylim(max(0, fl - 12), fl + 3)
        ax.set_title(f"{sc.upper()}, K={k}  (float {fl:.2f}%)", color=INK, loc="left", fontsize=9)
        ax.yaxis.grid(True, color=GRID, linewidth=0.8); ax.set_axisbelow(True)
        for s in ("top", "right"):
            ax.spines[s].set_visible(False)
        for s in ("left", "bottom"):
            ax.spines[s].set_color(GRID)
        ax.tick_params(colors=INK2)
        if j == 0:
            ax.set_ylabel("accuracy (%)", color=INK2)
        if i == 1:
            ax.set_xlabel("fraction bits F", color=INK2)
        ax.set_xticks(range(2, 31, 4))
h, l = axs[0][0].get_legend_handles_labels()
order = [2, 3, 0, 1]; h = [h[i] for i in order]; l = [l[i] for i in order]
fig.legend(h, l, loc="lower center", ncol=2, frameon=False, fontsize=8.5, labelcolor=INK, bbox_to_anchor=(0.5, -0.01))
fig.suptitle("Accuracy vs binary-point position (16-bit: F = 2..15, 32-bit: F = 2..30). Dotted line = float.\n"
             "Thick = 32-bit, thin = 16-bit: where both give the same classes (no 16-bit saturation), the lines overlap.",
             color=INK, x=0.01, ha="left", fontsize=10)
fig.tight_layout(rect=(0, 0.08, 1, 0.93))
os.makedirs(f"{ROOT}/report/media", exist_ok=True)
fig.savefig(f"{ROOT}/report/media/cp3_fx_accuracy.png", facecolor=SURFACE)
print("wrote cp3/results/fx_accuracy_summary.md and report/media/cp3_fx_accuracy.png")
