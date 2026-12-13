#!/usr/bin/env python3
"""CP3 accuracy sweep over the binary-point position (TODO 3.3).

For each scenario (WISDM, PAMAP2) and K (3, 5, 20) it builds the original program in float (DT=2) and double
(DT=1) as references, and the fixed-point builds (DT=4: 16-bit, DT=3: 32-bit) in both arithmetic modes
(knn_fx.h: mode 0 = wide accumulator, mode 1 = all operations in W bits). The fixed-point binaries read
the number of fraction bits F from the FX_FRAC environment variable, so each build runs once per F.
Every run dumps its classes, which are compared with the float and double references.
Accuracy does not depend on the machine (integer arithmetic), so this runs on any x86 or ARM host.

usage: python3 cp3/scripts/fx_accuracy_sweep.py [--quick]   -> cp3/results/fx_accuracy.csv
"""
import csv, os, re, subprocess, sys, tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
KNN = f"{ROOT}/JACABenchSuite/sources/har-knn/knn-ver1.0a"
OUT = f"{ROOT}/cp3/results/fx_accuracy.csv"
TMP = tempfile.mkdtemp(prefix="fxsweep_")
QUICK = "--quick" in sys.argv
N_TEST = {"wisdm": 3163, "pamap2": 1008}
F_RANGE = {16: range(2, 16), 32: range(2, 31)}
if QUICK:
    F_RANGE = {16: [8, 12], 32: [16, 24]}

def build(name, sc, k, dt, defs=""):
    cmd = ["make", "-s", "comp", f"NAME={name}", f"SCENARIO={sc}", f"K={k}", f"DT={dt}", "READ=2",
           "USE_SQRT=0", "OPT=-O3", f"DEFS={defs}"]
    r = subprocess.run(cmd, cwd=KNN, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"build failed: {' '.join(cmd)}\n{r.stderr}")
    os.remove(f"{KNN}/bin/{name}.cmd")

def run(name, env_extra):
    dump = f"{TMP}/{name}_{env_extra.get('FX_FRAC', 'ref')}.txt"
    env = dict(os.environ, REPEAT="1", DUMP=dump, **env_extra)
    out = subprocess.run([f"{KNN}/bin/{name}"], cwd=KNN, env=env, capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
    res = dict(re.findall(r"(\w+)=([0-9.]+)", next(l for l in out.splitlines() if l.startswith("RESULT"))))
    fx = next((l for l in out.splitlines() if l.startswith("FXRESULT")), "")
    res.update(dict(re.findall(r"(\w+)=([0-9.]+)", fx)))
    res["classes"] = [int(x) for x in open(dump).read().split()]
    return res

rows = []
for sc in ("wisdm", "pamap2"):
    for k in (3, 5, 20):
        refs = {}
        for dt, lab in ((2, "float"), (1, "double")):
            nm = f"fxs_{sc[0]}_k{k}_ref{dt}"
            build(nm, sc, k, dt)
            refs[lab] = run(nm, {})
            os.remove(f"{KNN}/bin/{nm}")
            rows.append(dict(scenario=sc, K=k, format=lab, W="", mode="", F="",
                             accuracy=100 * (N_TEST[sc] - int(refs[lab]["fail"])) / N_TEST[sc], fail=refs[lab]["fail"],
                             diff_float=sum(a != b for a, b in zip(refs[lab]["classes"], refs["float"]["classes"])),
                             diff_double="", sat_conv="", sat_dist_pct="", time_s=refs[lab]["median_s"]))
        rows[-1]["diff_double"] = 0
        rows[-2]["diff_double"] = sum(a != b for a, b in zip(refs["float"]["classes"], refs["double"]["classes"]))
        print(f"{sc} K={k}: float {rows[-2]['accuracy']:.2f}%  double {rows[-1]['accuracy']:.2f}%  "
              f"float vs double differ in {rows[-2]['diff_double']} classes", flush=True)
        for dt, W in ((4, 16), (3, 32)):
            for mode in (0, 1):
                nm = f"fxs_{sc[0]}_k{k}_w{W}_m{mode}"
                build(nm, sc, k, dt, f"-DFX_MODE={mode} -DFX_STATS=1")
                for F in F_RANGE[W]:
                    r = run(nm, {"FX_FRAC": str(F)})
                    ops = int(r.get("ops_dist", 0)) or 1
                    rows.append(dict(scenario=sc, K=k, format=f"fx{W}_m{mode}", W=W, mode=mode, F=F,
                                     accuracy=100 * (N_TEST[sc] - int(r["fail"])) / N_TEST[sc], fail=r["fail"],
                                     diff_float=sum(a != b for a, b in zip(r["classes"], refs["float"]["classes"])),
                                     diff_double=sum(a != b for a, b in zip(r["classes"], refs["double"]["classes"])),
                                     sat_conv=r["sat_conv"], sat_dist_pct=f"{100 * int(r['sat_dist']) / ops:.4f}",
                                     time_s=r["median_s"]))
                os.remove(f"{KNN}/bin/{nm}")
                best = min((x for x in rows if x["format"] == f"fx{W}_m{mode}" and x["scenario"] == sc and x["K"] == k),
                           key=lambda x: (x["diff_float"], -x["F"]))
                print(f"  fx{W} mode {mode}: fewest differences from float = {best['diff_float']} at F={best['F']} "
                      f"(accuracy {best['accuracy']:.2f}%)", flush=True)

os.makedirs(os.path.dirname(OUT), exist_ok=True)
out = OUT.replace(".csv", "_quick.csv") if QUICK else OUT
with open(out, "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=list(rows[0].keys()), lineterminator="\n")
    w.writeheader(); w.writerows(rows)
print("wrote", out)
