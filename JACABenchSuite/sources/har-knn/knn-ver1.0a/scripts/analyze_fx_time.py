#!/usr/bin/env python3
"""CP3: summary of time_fx.sh / time_s9.sh (fixed point vs float/double, CP1 section 4 ideas, on x86).
usage: python3 scripts/analyze_fx_time.py <OUTDIR> [<OUTDIR2> ...]  ->  <last OUTDIR>/summary.md, summary.csv
       (several directories are merged, e.g. results/sweeps/fx_time_desktop results/sweeps/s9_time_desktop)
Median of the separate executions per config; speedup vs float with the same flags; speedup vs the float -O2 build
of the same scenario and K (the original code); accuracy from `fail`; 'classes = float' compares the FNV-1a checksum
with the float build of the same scenario, K and flags (or, when that flag set has no float build, with float -O2)."""
import csv, math, statistics, sys
from collections import defaultdict

dirs = sys.argv[1:] or ["."]
out = dirs[-1]
rows = [r for d in dirs for r in csv.DictReader(open(f"{d}/runs.csv"))]
NTEST = {"wisdm": 3163, "pamap2": 1008}
FMT = ["double", "float", "fx16m0", "fx16m1", "fx32m0", "fx32m1"]
LABEL = {   # flag sets of time_fx.sh and time_s9.sh, in report order
    "O2": "-O2 (original build flags)", "O3n": "-O3 -march=native", "omp6": "CP1 best OpenMP flags, 6 threads",
    "omp6T1": "the omp6 build at 1 thread", "O3nfu": "fused serial loop (K=3 KNN_FUSED_SERIAL, K=5/20 KNN_FUSED_K)",
    "O3nEA": "early abandoning, serial", "omp6EA": "early abandoning, OpenMP 6 threads",
    "O3nQB": "query blocking, serial (batch)", "omp6QB": "query blocking, OpenMP 6 threads (batch)",
    "O3nPCA": "principal-component pruning, serial", "omp6PCA": "principal-component pruning, OpenMP 6 threads",
    "O3nBLK": "blocked training set (one SIMD lane per training point), serial",
    "O3nBLKEA": "blocked training set + early abandoning per block, serial",
    "omp6BLK": "blocked training set, OpenMP 6 threads", "omp6BLKEA": "blocked + early abandoning, OpenMP 6 threads",
    "O3nBLKPCA": "blocked + PCA block pruning, serial",
    "O3nBLKSORT": "blocked + PCA, sorted by the first component, outward scan, serial",
    "omp6BLKSORT": "blocked + PCA + sorted outward scan, OpenMP 6 threads (shared K-th distance)",
    "O3nQB16": "query blocking, 16 queries",
    "O3nQB16NU": "query blocking, 16 queries, query-lane loop not unrolled (KNN_QB_NOUNROLL)",
    "O3nQBNU": "query blocking, usual size, KNN_QB_NOUNROLL",
    "O3nQB64NU": "query blocking, 64 queries, KNN_QB_NOUNROLL",
    "O3nBLKPCAF": "blocked + PCA, float bound, serial",
    "O3nBLKSORTF": "blocked + PCA (float bound) + sorted outward scan, serial",
    "omp6BLKSORTF": "blocked + PCA (float bound) + sorted outward scan, OpenMP 6 threads",
    "O3nBLKSEED": "blocked, bound from the previous query's K neighbours, serial",
    "O3nBLKPCASEED": "blocked + PCA + bound from the previous query's K neighbours, serial",
    "O3nBLKh": "blocked, half block size", "O3nBLKd": "blocked, double block size",
    "omp6STRICT": "OpenMP K=3 strict '<' scan", "omp6STRICTEA": "strict scan + early abandoning",
    "omp6STRICTPCA": "strict scan + PCA pruning", "omp6STRICTT1": "strict scan build at 1 thread",
    "omp6PERS1": "one parallel region, strict streaming", "omp6PERS2": "one parallel region, double-buffered merge",
    "omp6PERS2BLK": "one parallel region (2) + blocked training set",
    "omp6PS": "OpenMP top-K path (KNN_PAR_SELECT=1)", "omp6PST1": "KNN_PAR_SELECT=1 build at 1 thread",
    "omp6spread": "omp6, OMP_PROC_BIND=spread OMP_PLACES=threads", "omp8close": "omp6 build, 8 threads, close/threads",
    "O3nfuPF": "fused + -fprefetch-loop-arrays", "O3nfuNSI": "fused + -fno-semantic-interposition",
    "O3nfuAF": "fused + -falign-functions=32", "O3nPF": "-O3 -march=native -fprefetch-loop-arrays",
}
g = defaultdict(list)
for r in rows:
    if r["time_s"]:
        g[(r["scenario"], int(r["K"]), r["opt"], r["fmt"])].append(r)
summ = []
for (sc, k, opt, fmt), rs in g.items():
    summ.append(dict(scenario=sc, K=k, opt=opt, fmt=fmt, W=rs[0]["W"], mode=rs[0]["mode"], F=rs[0]["F"], n=len(rs),
                     median_s=statistics.median(float(r["time_s"]) for r in rs),
                     min_s=min(float(r["time_s"]) for r in rs), fail=int(rs[0]["fail"]), checksum=rs[0]["checksum"],
                     consistent=len({(r["fail"], r["checksum"]) for r in rs}) == 1))
idx = {(s["scenario"], s["K"], s["opt"], s["fmt"]): s for s in summ}
for s in summ:
    f = idx.get((s["scenario"], s["K"], s["opt"], "float"))
    o2 = idx.get((s["scenario"], s["K"], "O2", "float"))
    s["speedup_vs_float"] = f["median_s"] / s["median_s"] if f else float("nan")
    s["speedup_vs_O2_float"] = o2["median_s"] / s["median_s"] if o2 else float("nan")
    s["accuracy"] = 100.0 * (NTEST[s["scenario"]] - s["fail"]) / NTEST[s["scenario"]]
    ref = f or o2
    s["same_classes_as_float"] = (ref is not None and s["checksum"] == ref["checksum"])
cols = ["scenario", "K", "opt", "fmt", "W", "mode", "F", "n", "median_s", "min_s", "speedup_vs_float",
        "speedup_vs_O2_float", "accuracy", "fail", "same_classes_as_float", "consistent", "checksum"]
opts = list(LABEL) + sorted({s["opt"] for s in summ} - set(LABEL))
okey = lambda o: opts.index(o)
with open(f"{out}/summary.csv", "w", newline="") as fh:
    w = csv.DictWriter(fh, fieldnames=cols); w.writeheader()
    for s in sorted(summ, key=lambda s: (s["scenario"], s["K"], okey(s["opt"]), FMT.index(s["fmt"]))):
        w.writerow({c: s[c] for c in cols})
fx = lambda v, f: "-" if v is None or (isinstance(v, float) and math.isnan(v)) else f.format(v)
md = ["# x86 timing (time_fx.sh / time_s9.sh)", "",
      "Median of separate executions (one pass each). Speedup = float time / format time with the same flags; "
      "vs O2 = float -O2 time / this time. '= float' means the same class checksum as the float build "
      "(same flags, else float -O2). (!) = the executions disagree.", ""]
for sc in ("wisdm", "pamap2"):
    for opt in opts:
        if not any(s["scenario"] == sc and s["opt"] == opt for s in summ):
            continue
        md += [f"## {sc.upper()}, {opt}: {LABEL.get(opt, opt)}", "",
               "| format | " + " | ".join(f"K={k}: s / vs float / vs O2 / acc. / = float" for k in (3, 5, 20)) + " |",
               "|---|---|---|---|"]
        for fmt in FMT:
            if not any((sc, k, opt, fmt) in idx for k in (3, 5, 20)):
                continue
            cells = []
            for k in (3, 5, 20):
                s = idx.get((sc, k, opt, fmt))
                cells.append(f"{s['median_s']:.3f} / {fx(s['speedup_vs_float'], '{:.2f}x')} / "
                             f"{fx(s['speedup_vs_O2_float'], '{:.2f}x')} / {s['accuracy']:.2f}% / "
                             f"{'yes' if s['same_classes_as_float'] else 'no'}{'' if s['consistent'] else ' (!)'}"
                             if s else "")
            md.append(f"| {fmt} | " + " | ".join(cells) + " |")
        md.append("")
# best flag set per scenario, K and format (the leaderboard rows of the report)
md += ["## Best flag set per scenario, K and format", "",
       "| scenario | K | format | best flag set | median s | vs O2 float | streaming? |", "|---|---|---|---|---|---|---|"]
for sc in ("wisdm", "pamap2"):
    for k in (3, 5, 20):
        for fmt in FMT:
            c = [s for s in summ if s["scenario"] == sc and s["K"] == k and s["fmt"] == fmt and s["consistent"]]
            if not c:
                continue
            b = min(c, key=lambda s: s["median_s"])
            md.append(f"| {sc} | {k} | {fmt} | {b['opt']} | {b['median_s']:.3f} | {fx(b['speedup_vs_O2_float'], '{:.2f}x')} | "
                      f"{'no (batch)' if 'QB' in b['opt'] else 'yes'} |")
open(f"{out}/summary.md", "w").write("\n".join(md) + "\n")
print(f"wrote {out}/summary.md and {out}/summary.csv ({len(summ)} configs from {len(dirs)} directories)")
