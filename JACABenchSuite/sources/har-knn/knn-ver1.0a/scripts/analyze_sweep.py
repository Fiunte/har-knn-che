#!/usr/bin/env python3
"""analyze_sweep.py - summary, exactness check and charts for scripts/sweep_all.sh.

usage: python3 scripts/analyze_sweep.py OUTDIR      (OUTDIR holds runs.csv from sweep_all.sh)
writes OUTDIR/summary.csv, OUTDIR/summary.md and OUTDIR/heatmap_<scenario>.png

Per configuration: median, min and sd of the NRUN executions, accuracy, and two exactness checks:
  exact_ref  = same classes (checksum) as the original program at -O2 (double, SPECIALIZED=1, sqrt)
               of the same scenario and K
  exact_type = same classes as the -O2 build of the same type (double or float), SPEC=1, default sqrt
Speedup = median time of the original program at -O2 (same scenario and K) / median time.
"""
import csv, os, statistics as st, sys
from collections import defaultdict

OUT = sys.argv[1]
N_TEST = {"wisdm": 3163, "pamap2": 1008}
OPT_ORDER = ["Os", "O1", "O2", "O3", "O3nv", "O3ni", "Ofast"]
OPT_LABEL = {"Os": "-Os", "O1": "-O1", "O2": "-O2", "O3": "-O3", "O3nv": "-O3 -fno-tree-vectorize",
             "O3ni": "-O3 -fno-inline", "Ofast": "-Ofast"}
SQ_LABEL = {"sq": "sqrt", "sqf": "sqrtf", "ns": "no sqrt"}

runs = defaultdict(list)
meta = {}
with open(os.path.join(OUT, "runs.csv")) as f:
    for r in csv.DictReader(f):
        if not r["time_s"]:
            continue
        runs[r["config"]].append(r)
        meta[r["config"]] = r

rows = []
for cfg, rs in runs.items():
    m = meta[cfg]
    t = [float(x["time_s"]) for x in rs]
    cks = {x["checksum"] for x in rs}
    fails = {x["fail"] for x in rs}
    n = N_TEST[m["scenario"]]
    rows.append(dict(config=cfg, scenario=m["scenario"], K=int(m["K"]), DT=int(m["DT"]), SPEC=int(m["SPEC"]),
                     sqrt=m["sqrt"], opt=m["opt"], march=int(m["march"]), lto=int(m["lto"]), n=len(t),
                     median_s=st.median(t), min_s=min(t), sd_s=st.pstdev(t) if len(t) > 1 else 0.0,
                     fail=int(next(iter(fails))), stable=(len(cks) == 1 and len(fails) == 1),
                     checksum=next(iter(cks)), accuracy=100.0 * (n - int(next(iter(fails)))) / n))

def key(r, **over):
    d = dict(scenario=r["scenario"], K=r["K"], DT=r["DT"], SPEC=r["SPEC"], sqrt=r["sqrt"], opt=r["opt"],
             march=r["march"], lto=r["lto"])
    d.update(over)
    return tuple(d[k] for k in ("scenario", "K", "DT", "SPEC", "sqrt", "opt", "march", "lto"))

idx = {key(r): r for r in rows}
for r in rows:
    ref = idx.get(key(r, DT=1, SPEC=1, sqrt="sq", opt="O2", march=0, lto=0))
    reft = idx.get(key(r, SPEC=1, sqrt="sq" if r["DT"] == 1 else "sqf", opt="O2", march=0, lto=0))
    r["speedup"] = ref["median_s"] / r["median_s"] if ref else float("nan")
    r["exact_ref"] = (r["checksum"] == ref["checksum"]) if ref else None
    r["exact_type"] = (r["checksum"] == reft["checksum"]) if reft else None
    r["flags"] = OPT_LABEL[r["opt"]] + (" -march=native" if r["march"] else "") + (" -flto" if r["lto"] else "")

order = lambda r: (r["scenario"], r["K"], r["DT"], -r["SPEC"], r["sqrt"], OPT_ORDER.index(r["opt"]), r["march"], r["lto"])
rows.sort(key=order)
cols = ["config", "scenario", "K", "DT", "SPEC", "sqrt", "flags", "n", "median_s", "min_s", "sd_s", "speedup",
        "accuracy", "fail", "exact_ref", "exact_type", "stable", "checksum"]
with open(os.path.join(OUT, "summary.csv"), "w", newline="") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(cols)
    for r in rows:
        w.writerow([f"{r[c]:.6f}" if isinstance(r[c], float) else r[c] for c in cols])

# ---- markdown summary
md = [f"# All-combinations sweep ({OUT})", ""]
md.append(f"{len(rows)} configurations, {sum(r['n'] for r in rows)} executions. "
          f"Unstable (different classes between executions): {sum(1 for r in rows if not r['stable'])}. "
          f"Different classes from the original -O2 of the same type: {sum(1 for r in rows if r['exact_type'] is False)}.")
for sc in sorted({r["scenario"] for r in rows}):
    for k in sorted({r["K"] for r in rows if r["scenario"] == sc}):
        g = [r for r in rows if r["scenario"] == sc and r["K"] == k]
        base = idx.get((sc, k, 1, 1, "sq", "O2", 0, 0))
        md += ["", f"## {sc}, K={k}" + (f" (original program at -O2: {base['median_s']:.4f} s/pass)" if base else ""), "",
               "| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |",
               "|---|---|---|---|---|---|---|---|---|"]
        for i, r in enumerate(sorted(g, key=lambda r: r["median_s"])[:10], 1):
            md.append(f"| {i} | {'double' if r['DT'] == 1 else 'float'} | {r['SPEC']} | {SQ_LABEL[r['sqrt']]} | `{r['flags']}` | "
                      f"{r['median_s']:.4f} | {r['speedup']:.2f}x | {r['accuracy']:.2f}% | {'yes' if r['exact_type'] else 'NO'} |")
# effect of each GCC option set, median over all code variants
md += ["", "## Median speedup of each flag set over the -O2 build of the same code variant", "",
       "| flags | " + " | ".join(sorted({r['scenario'] for r in rows})) + " |", "|---|" + "---|" * len({r['scenario'] for r in rows})]
for o in OPT_ORDER:
    for m in (0, 1):
        for l in (0, 1):
            cells = []
            for sc in sorted({r["scenario"] for r in rows}):
                v = [idx[key(r, opt="O2", march=0, lto=0)]["median_s"] / r["median_s"] for r in rows
                     if r["scenario"] == sc and r["opt"] == o and r["march"] == m and r["lto"] == l
                     and key(r, opt="O2", march=0, lto=0) in idx]
                cells.append(f"{st.median(v):.2f}x" if v else "-")
            if any(c != "-" for c in cells):
                md.append(f"| `{OPT_LABEL[o]}{' -march=native' if m else ''}{' -flto' if l else ''}` | " + " | ".join(cells) + " |")
open(os.path.join(OUT, "summary.md"), "w").write("\n".join(md) + "\n")

# ---- heatmaps: speedup over the original program at -O2 (diverging around 1.0: blue faster, red slower)
try:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import LinearSegmentedColormap, TwoSlopeNorm
except ImportError:
    print("matplotlib not installed: no charts"); sys.exit(0)
SURFACE, INK, INK2 = "#fcfcfb", "#0b0b0b", "#52514e"
cmap = LinearSegmentedColormap.from_list("div", ["#a52a2b", "#ec4647", "#efefef", "#338ced", "#0e3d7e"])
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 8})
for sc in sorted({r["scenario"] for r in rows}):
    g = [r for r in rows if r["scenario"] == sc]
    rkeys = sorted({(r["K"], r["DT"], -r["SPEC"], r["sqrt"]) for r in g})
    ckeys = sorted({(OPT_ORDER.index(r["opt"]), r["march"], r["lto"]) for r in g})
    M = [[float("nan")] * len(ckeys) for _ in rkeys]
    for r in g:
        M[rkeys.index((r["K"], r["DT"], -r["SPEC"], r["sqrt"]))][ckeys.index((OPT_ORDER.index(r["opt"]), r["march"], r["lto"]))] = r["speedup"]
    vals = [v for row in M for v in row if v == v]
    lo, hi = min(vals + [0.99]), max(vals + [1.01])
    fig, ax = plt.subplots(figsize=(max(6, 0.36 * len(ckeys) + 3), max(2.5, 0.3 * len(rkeys) + 1.6)), dpi=200)
    fig.patch.set_facecolor(SURFACE); ax.set_facecolor(SURFACE)
    im = ax.pcolormesh(M, cmap=cmap, norm=TwoSlopeNorm(vmin=lo, vcenter=1.0, vmax=hi), edgecolors=SURFACE, linewidth=1.5)
    ax.invert_yaxis()
    ax.set_xticks([i + 0.5 for i in range(len(ckeys))], [OPT_LABEL[OPT_ORDER[o]].replace("-fno-tree-vectorize", "-fno-tree-vec") +
                                      (" +native" if m else "") + (" +lto" if l else "") for o, m, l in ckeys],
                  rotation=60, ha="right", color=INK)
    ax.set_yticks([i + 0.5 for i in range(len(rkeys))], [f"K={k} {'double' if dt == 1 else 'float'} {'spec' if -s else 'generic'} {SQ_LABEL[q]}"
                                      for k, dt, s, q in rkeys], color=INK)
    ax.tick_params(length=0)
    for s in ax.spines.values():
        s.set_visible(False)
    cb = fig.colorbar(im, ax=ax, fraction=0.03, pad=0.02)
    cb.set_label("speedup (x)", color=INK2)
    cb.outline.set_visible(False)
    ax.set_title(f"{sc.upper()}: speedup over the original program at -O2 (same K)",
                 color=INK, loc="left", fontsize=9)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, f"heatmap_{sc}.png"), facecolor=SURFACE)
    plt.close(fig)
print("wrote", os.path.join(OUT, "summary.csv"), os.path.join(OUT, "summary.md"), "and the heatmaps")
