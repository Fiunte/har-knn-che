#!/usr/bin/env python3
"""goals_table.py - the goals table of the project slides (slide 20): for each benchmark (WISDM, PAMAP2), K (3, 5, 20)
and target machine, the best throughput (inferences/s) and the best energy efficiency (inferences/mJ), under the
streaming assumption of the slides (one query at a time; batch builds are listed apart). Every row is exact (same
classes as the original code).

PC (i7-7700K): every power session summary results/power/s*/power_s*[_<scenario>]_summary.txt (measured package
  power from HWiNFO, see the CP1 report; a summary without a scenario in its name is WISDM K=3); gross inf/mJ,
  idle-subtracted in brackets. Batch builds (query blocking, tag with "QB") are listed apart; 16-bit mode 1 (fx16m1)
  is not exact and is left out.
PC, derived row: where the x86 timing sweep (results/sweeps/s9_time_desktop/summary.csv: time_fx.sh + time_s9.sh,
  median of 10 separate executions, one pass each) has an exact streaming version more than 5% faster than every
  power-measured one, and that version itself was not power-measured for this case, a second PC row gives its measured throughput and a derived inf/mJ = throughput / the package
  power measured for the same build (float) in session s9 on WISDM (K=20 build at K=20, else the K=3 build).
ZedBoard: the UART logs in fpga/artifacts/runs/ (power = Vivado's chip estimate, see the CP3 report Section 9.3).
Usage (repo root): python3 cp3/scripts/analysis/goals_table.py
"""
import glob, os, re

ROOT = os.path.join(os.path.dirname(__file__), "..", "..", "..")
PW = os.path.join(ROOT, "JACABenchSuite", "sources", "har-knn", "knn-ver1.0a", "results", "power")
RUNS = os.path.join(ROOT, "fpga", "artifacts", "runs")
NTEST = {"wisdm": 3163, "pamap2": 1008}
P_ARM = 1.680                     # W: static + PS7 (CP3 Section 9.3)
TSUM = os.path.join(PW, "..", "sweeps", "s9_time_desktop", "summary.csv")
# timing-sweep flag set -> s9 power-session tag of the same float build (K=3 builds; K20 builds used at K=20)
TAG3 = {"omp6": "f_OMP_T6", "omp6BLKSORTF": "f_OMP_T6_blksortf", "omp6BLKSORT": "f_OMP_T6_blksort",
        "omp6BLK": "f_OMP_T6_blk32", "omp6BLKEA": "f_OMP_T6_blk32ea", "omp6PERS2": "f_OMP_T6_pers2",
        "omp6PERS2BLK": "f_OMP_T6_pers2blk", "omp6STRICT": "f_OMP_T6_strict", "O3nBLKSORTF": "f_blksortf_O3n",
        "O3nBLKSORT": "f_blksort_O3n", "O3nBLK": "f_blk32_O3n", "O3nBLKEA": "f_blk32ea_O3n", "O3nfu": "f_fu_O3n"}
TAG20 = {"O3n": "k20_f_O3n", "O3nfu": "k20_f_fuK_O3n", "O3nBLK": "k20_f_blk32_O3n", "omp6PS": "k20_f_OMP_T6_ps",
         "omp6BLK": "k20_f_OMP_T6_blk32", "O3nBLKSORT": "k20_f_blksort_O3n", "omp6BLKSORT": "k20_f_OMP_T6_blksort",
         "O3nBLKSORTF": "k20_f_blksortf_O3n"}

def s9_power():
    """{tag: plateau package power (W)} of session s9."""
    f = os.path.join(PW, "s9", "power_s9_summary.txt")
    hdr, out = None, {}
    for line in open(f, errors="ignore"):
        t = line.split()
        if t[:1] == ["tag"]:
            hdr = t
        elif hdr and len(t) == len(hdr):
            out[t[0]] = float(dict(zip(hdr, t))["P(W)"])
    return out

def timing_rows():
    """{(scenario, K): [(inf_s, derived inf_mJ, opt, power tag)]}: exact float streaming builds of the timing sweep
    whose power was measured in s9."""
    import csv
    if not os.path.exists(TSUM):
        return {}
    pw, out = s9_power(), {}
    for r in csv.DictReader(open(TSUM)):
        if r["fmt"] != "float" or "QB" in r["opt"] or r["same_classes_as_float"] != "True" or r["consistent"] != "True":
            continue
        k = int(r["K"])
        tag = (TAG20.get(r["opt"]) if k == 20 else None) or TAG3.get(r["opt"])
        if tag not in pw:
            continue
        ips = NTEST[r["scenario"]] / float(r["median_s"])
        out.setdefault((r["scenario"], k), []).append((ips, ips / pw[tag] / 1000, r["opt"], tag))
    return out

def pc_rows(batch=False):
    """{(scenario, K): [(inf_s, inf_mJ, inf_mJ_act, tag, session)]} from every summary file; batch=True: only the
    query-blocking builds."""
    out = {}
    for f in sorted(glob.glob(os.path.join(PW, "s*", "power_s*_summary.txt"))):
        m = re.search(r"power_(s\w+?)(?:_(wisdm|pamap2))?_summary", os.path.basename(f))
        if not m:
            continue
        sess, sc = m.group(1), m.group(2) or "wisdm"
        hdr = None
        for line in open(f, errors="ignore"):
            t = line.split()
            if t[:1] == ["tag"]:
                hdr = t
                continue
            if not hdr or len(t) != len(hdr):
                continue
            r = dict(zip(hdr, t))
            km = re.match(r"k(\d+)_", r["tag"])
            k = int(km.group(1)) if km else 3
            if ("QB" in r["tag"].upper()) != batch or "fx16m1" in r["tag"]:
                continue                      # batch: not the streaming scenario of the slides; fx16m1: not exact
            try:
                out.setdefault((sc, k), []).append((float(r["inf/s"]), float(r["inf/mJ"]), float(r["inf/mJ_act"]),
                                                    r["tag"], sess))
            except (KeyError, ValueError):
                pass
    return out

def uart(path, kind, key):
    for line in open(path, errors="ignore"):
        line = line.strip()
        if line.startswith(kind + " "):
            m = re.search(rf"\b{key}=(\d+)", line)
            if m:
                return int(m.group(1)) / 1e6
    return None

def sw_best(tags):
    """best streaming one-core time over the armflags logs of the given tags (float, float_blk, fixed)."""
    best = None
    for tag in tags:
        f = os.path.join(RUNS, "armflags", f"uart_knn_app_sw_{tag}_run1.log")
        if not os.path.exists(f):
            continue
        for line in open(f, errors="ignore"):
            m = re.match(r"RESULTSW name=(float|float_blk|fixed) us=(\d+)", line.strip())
            if m and (best is None or int(m.group(2)) / 1e6 < best[0]):
                best = (int(m.group(2)) / 1e6, f"{tag}/{m.group(1)}")
    return best

def power(design):
    t = open(os.path.join(ROOT, "fpga", "artifacts", design, "power.rpt")).read()
    return float(re.search(r"Total On-Chip Power \(W\)\s*\|\s*([0-9.]+)", t).group(1))

def main():
    pc = pc_rows()
    tr = timing_rows()
    one_core = {("wisdm", 3): ["pcasortf", "blk16ea4", "best", "base16"], ("wisdm", 5): ["k5pca", "k5blkea", "k5base"],
                ("wisdm", 20): ["k20pca", "k20blkea", "k20base"], ("pamap2", 3): ["p3pca", "p3blkea", "p3base"],
                ("pamap2", 5): ["p5pca", "p5blkea", "p5base"], ("pamap2", 20): ["p20pca", "p20blkea", "p20base"]}
    print("| Benchmark | K | Target machine | Throughput (inferences/s) | Energy efficiency (inferences/mJ) | Version |")
    print("|---|---|---|---|---|---|")
    for sc in ("wisdm", "pamap2"):
        for k in (3, 5, 20):
            name = "kNN - WISDM" if sc == "wisdm" else "kNN - PAMAP2"
            rows = pc.get((sc, k), [])
            if rows:
                bt = max(rows, key=lambda r: r[0])
                be = max(rows, key=lambda r: r[1])
                ver = f"{bt[3]} ({bt[4]})" + ("" if be[3:] == bt[3:] else f"; best inf/mJ: {be[3]} ({be[4]})")
                print(f"| {name} | {k} | PC, i7-7700K (measured) | {bt[0]:,.0f} | {be[1]:.2f} ({be[2]:.2f} idle-subtracted) | {ver} |")
            else:
                print(f"| {name} | {k} | PC, i7-7700K (measured) | not measured | | |")
            trs = tr.get((sc, k), [])
            measured = {(r[3][4:] if k == 20 and r[3].startswith("k20_") else r[3]) for r in rows}
            if trs and max(trs)[3].replace("k20_", "") not in measured and (
                    not rows or max(trs)[0] > 1.05 * max(r[0] for r in rows)):
                bt, be = max(trs), max(trs, key=lambda r: r[1])
                ver = f"{bt[2]} (timing sweep; power of {bt[3]}, s9)" + ("" if be[2] == bt[2] else
                      f"; best inf/mJ: {be[2]} (power of {be[3]})")
                print(f"| {name} | {k} | PC, i7-7700K (time measured, energy derived) | {bt[0]:,.0f} | {be[1]:.2f} | {ver} |")
            b = sw_best(one_core[(sc, k)])
            n = NTEST[sc]
            if b:
                print(f"| {name} | {k} | ZedBoard, 1 A9 core (power estimated) | {n / b[0]:,.0f} | {n / b[0] / P_ARM / 1000:.2f} | {b[1]} |")
            else:
                print(f"| {name} | {k} | ZedBoard, 1 A9 core | not measured | | |")
            if sc == "wisdm" and k == 3:
                t2 = uart(os.path.join(RUNS, "uart_knn_app_v2c5ea_run1.log"), "RESULTDUAL", "sw2_stream_us")
                if t2:
                    print(f"| {name} | {k} | ZedBoard, 2 A9 cores, split training set (power estimated) | {n / t2:,.0f} | "
                          f"{n / t2 / P_ARM / 1000:.2f} | fx16 + FIXED_NF + EA |")
                t3 = uart(os.path.join(RUNS, "uart_knn_app_v3_t10q1p2_ov_run1.log"), "RESULTV3", "single_us")
                p3 = power("vivado_v3_t10q1p2")
                print(f"| {name} | {k} | ZedBoard, ARM + FPGA (power estimated) | {n / t3:,.0f} | {n / t3 / p3 / 1000:.2f} | "
                      f"knn_v3 t10q1p2, one query per start |")
    print("\nNot the strict streaming scenario (batches of queries; WISDM K=3):")
    for (sc, k), rows in sorted(pc_rows(batch=True).items()):
        bt = max(rows, key=lambda r: r[0])
        print(f"- PC, {sc} K={k}, query blocking: {bt[0]:,.0f} inferences/s, {bt[1]:.2f} inferences/mJ ({bt[2]:.2f} "
              f"idle-subtracted), {bt[3]} ({bt[4]})")
    for tag, design, nq in (("t16q48", "vivado_v3_t16q48", 48), ("t16q64l16f91", "vivado_v3_t16q64l16f91", 64)):
        L = os.path.join(RUNS, f"uart_knn_app_v3_{tag}_ov_run1.log")
        tb, tg = uart(L, "RESULTV3", "batch_total_us"), uart(L, "RESULTV3", "group_us")
        pb = power(design)
        print(f"- ZedBoard ARM + FPGA, knn_v3 {tag} (power estimated): groups of {nq} queries (a buffer of {nq} arrivals) "
              f"{3163 / tg:,.0f} inferences/s, {3163 / tg / pb / 1000:.1f} inferences/mJ; whole test set in one batch "
              f"{3163 / tb:,.0f} inferences/s, {3163 / tb / pb / 1000:.1f} inferences/mJ")
    print("PC power sessions read:", ", ".join(sorted({os.path.basename(os.path.dirname(f))
                                                      for f in glob.glob(os.path.join(PW, "s*", "power_s*_summary.txt"))})))

if __name__ == "__main__":
    main()
