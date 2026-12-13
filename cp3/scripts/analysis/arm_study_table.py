#!/usr/bin/env python3
"""arm_study_table.py - markdown table of the one-core ARM studies (main_swbench.c) from the UART logs.

Reads fpga/artifacts/runs/armflags/uart_knn_app_sw_<tag>_run1.log and the configs fpga/scripts/arm_study*.txt
(and arm_flag_study.txt); prints one row per tag: study, flags/defines, and the median time per pass of every
variant (float, float_blk, float_qb, fixed), its speedup against the study-1 base (-O3, float and fixed), and
whether every checksum is the CP1 one (fx16 mode 1: its own).
Usage (repo root): python3 cp3/scripts/analysis/arm_study_table.py
"""
import glob, os, re

ROOT = os.path.join(os.path.dirname(__file__), "..", "..", "..")
LOGS = os.path.join(ROOT, "fpga", "artifacts", "runs", "armflags")
CFGS = sorted(glob.glob(os.path.join(ROOT, "fpga", "scripts", "arm_*stud*.txt")))
CP1 = "C80B5E6030CFAFC9"
CP1_K5, CP1_K20 = "93AE10E981016A07", "16FE485553EBF54E"   # WISDM K=5 / K=20 (CP1 reference, FNV-1a)
PAMAP2 = {3: "E64FF930CB515D76", 5: "C24835CE6E5FE690", 20: "1582C76351578293"}   # PAMAP2 K=3/5/20 (CP1)
M1 = "7A35EEC8FC66DE82"            # fx16 mode 1 Q4.12

def configs():
    out = []
    for f in CFGS:
        study = os.path.basename(f).replace(".txt", "")
        for line in open(f):
            if not line.strip() or line.startswith("#"):
                continue
            p = [x.strip() for x in line.split("|")]
            out = [o for o in out if o[1] != p[0]]       # a later study re-ran this tag (study 2b: link fix)
            out.append((study, p[0], p[1], p[3], p[4], p[5]))
    return out

def results(tag):
    f = os.path.join(LOGS, f"uart_knn_app_sw_{tag}_run1.log")
    if not os.path.exists(f):
        return None
    r = {}
    for line in open(f, errors="ignore"):
        m = re.match(r"RESULTSW name=(\w+) us=(\d+) best_us=\d+ correct=(\d+) checksum=(\w+)", line.strip())
        if m:
            r[m.group(1)] = (int(m.group(2)) / 1e6, m.group(4))
    return r

def main():
    rows = configs()
    bases = {}
    for key, tag in (((1, 3), "base16"), ((1, 5), "k5base"), ((1, 20), "k20base"),
                     ((2, 3), "p3base"), ((2, 5), "p5base"), ((2, 20), "p20base")):
        b = results(tag) or {}
        bases[key] = (b.get("float", (None,))[0], b.get("fixed", (None,))[0])
    bf, bx = bases[(1, 3)]
    print(f"Base (study 1, -O3): float {bf:.3f} s, fixed {bx:.3f} s per pass (WISDM K=3, 3163 queries, one A9); "
          "K=5 and K=20 rows (study 5) and PAMAP2 rows (study 6) against their own -O3 base build (k5base, k20base, p<K>base).\n")
    print("| Tag | Study | Flags / defines | float | float_blk | float_qb | fixed | best float vs base | fixed vs base | checksums |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for study, tag, opt, ecf, eld, defs in rows:
        r = results(tag)
        km = re.search(r"\bK=(\d+)", defs)
        k = int(km.group(1)) if km else 3
        sc = 2 if "SCENARIO_FEATURES=2" in defs.split() else 1
        bf, bx = bases.get((sc, k), (None, None))
        refs = {3: (CP1, M1), 5: (CP1_K5,), 20: (CP1_K20,)}[k] if sc == 1 else (PAMAP2[k],)
        if r is None:
            print(f"| {tag} | {study} | `{opt} {ecf} {defs}` | not run | | | | | | |")
            continue
        cell = lambda k: f"{r[k][0]:.3f}" if k in r else ""
        fl = [r[k][0] for k in ("float", "float_blk", "float_qb") if k in r]
        sp_f = f"{bf / min(fl):.2f}x" if fl and bf else ""
        sp_x = f"{bx / r['fixed'][0]:.2f}x" if "fixed" in r and bx else ""
        ok = all(c in refs for _, c in r.values())
        toks = []
        for x in " ".join((opt, ecf, eld.replace("-Wl,--defsym=_HEAP_SIZE=", "heap="), defs)).split():
            if x != "-" and x not in toks:
                toks.append(x)
        flags = " ".join(toks)
        print(f"| {tag} | {study} | `{flags}` | {cell('float')} | {cell('float_blk')} | {cell('float_qb')} | "
              f"{cell('fixed')} | {sp_f} | {sp_x} | {'OK' if ok else 'MISMATCH'} |")

if __name__ == "__main__":
    main()
