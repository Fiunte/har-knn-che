#!/usr/bin/env python3
"""energy_estimate.py - estimated energy per pass and inferences/mJ of the ZedBoard runs (CP3; method of CP2).

Power: Vivado's vectorless chip-level estimate (fpga/artifacts/vivado_*/power.rpt), not a measurement. ARM-only runs
use the chip without the PL dynamic power (static + PS7 of the knn_v2 design), as in Checkpoint 2. Times: the
median of the passes in the UART logs (fpga/artifacts/runs/). C6 (estimate): while the FPGA works, the A9 clock
could drop to 222 MHz (or the core sleep); Vivado's PS7 model (fpga/artifacts/ps_power/, PS7 only) gives the PS7
power at 667 and 222 MHz, and that difference is removed for the time the ARM only waits.
Usage (repo root): python3 cp3/scripts/analysis/energy_estimate.py
"""
import os, re

ROOT = os.path.join(os.path.dirname(__file__), "..", "..", "..")
A = os.path.join(ROOT, "fpga", "artifacts")
N = 3163

def power(design):
    t = open(os.path.join(A, design, "power.rpt")).read()
    g = lambda pat: float(re.search(pat, t).group(1))
    tot, dyn = g(r"Total On-Chip Power \(W\)\s*\|\s*([0-9.]+)"), g(r"\| Dynamic \(W\)\s*\|\s*([0-9.]+)")
    st, ps = g(r"Device Static \(W\)\s*\|\s*([0-9.]+)"), g(r"\|\s*PS7\s*\|\s*([0-9.]+)")
    return dict(total=tot, ps7=ps, static=st, pl_dyn=dyn - ps)

def ps_clock_saving():
    w = {}
    for f in (667, 222):
        t = open(os.path.join(A, "ps_power", f"power_{f}.rpt")).read()
        w[f] = float(re.search(r"\|\s*PS7\s*\|\s*([0-9.]+)", t).group(1))
    return w[667] - w[222], w

def result(log, key, kind="RESULT"):
    for line in open(os.path.join(A, "runs", log), errors="ignore"):
        line = line.strip()
        if line.startswith(kind + " "):
            m = re.search(rf"\b{key}=(\d+)", line)
            if m:
                return int(m.group(1)) / 1e6
    raise KeyError((log, key))

def sw(tag, name):
    for line in open(os.path.join(A, "runs", "armflags", f"uart_knn_app_sw_{tag}_run1.log"), errors="ignore"):
        m = re.match(rf"RESULTSW name={name} us=(\d+)", line.strip())
        if m:
            return int(m.group(1)) / 1e6
    raise KeyError((tag, name))

def main():
    v1, v2, v111 = power("vivado"), power("vivado_v2"), power("vivado_v2_111")
    p_arm = v2["static"] + v2["ps7"]
    d222, w = ps_clock_saving()
    v3 = {t: power(f"vivado_v3_{t}") for t in ("t16q48", "t10q32", "t10q1p2", "t16q1p2", "t16q64l16f91")}
    rows = [
        # label, time (s), power (W), ARM busy time (s) (the rest the ARM only waits for the FPGA)
        ("ARM, 1 core, float, original code", (result("uart_knn_app_base_ns_run1.log", "sw_us") + result("uart_knn_app_base_ns_run2.log", "sw_us")) / 2, p_arm, None),
        ("ARM, 1 core, fx16-m0", result("uart_knn_app_v2_run1.log", "sw_us"), p_arm, None),
        ("ARM, 1 core, best float (blocked B=16, EA every 4)", sw("blk16ea4", "float_blk"), p_arm, None),
        ("ARM, 1 core, best fx16-m0 (lto, L2 prefetch, EA 8, variance order)", sw("best", "fixed"), p_arm, None),
        ("ARM, 1 core, float, blocked PCA sorted, float bound", sw("pcasortf", "float_blk"), p_arm, None),
        ("ARM, 2 cores, fx16-m0 + EA, split test set", result("uart_knn_app_v2c5ea_run1.log", "sw2_batch_us", "RESULTDUAL"), p_arm, None),
        ("ARM, 2 cores, float, blocked PCA (float bound), split test set", result("uart_knn_app_v1smppca_run1.log", "sw2_batch_us", "RESULTDUAL"), p_arm, None),
        ("knn_v1 + 2 cores with blocked PCA, shared batch (C5)", result("uart_knn_app_v1smppca_run1.log", "c5_us", "RESULTC5"), v1["total"], None),
        ("knn_v2 100 MHz, HW-stream", result("uart_knn_app_v2_run1.log", "hw_stream_us"), v2["total"], 0.0),
        ("knn_v2 111 MHz, HW-stream", result("uart_knn_app_v2_111_run1.log", "hw_stream_us"), v111["total"], 0.0),
        ("knn_v2 111 MHz + 2 cores (fx16 + EA), shared batch (C5)", result("uart_knn_app_v2c5ea_run1.log", "c5_us", "RESULTC5"), v111["total"], None),
        ("knn_v3 t10q1p2 (2 ports), one query per start", result("uart_knn_app_v3_t10q1p2_run1.log", "single_us", "RESULTV3"), v3["t10q1p2"]["total"], 0.0),
        ("knn_v3 t16q48, groups of 48 queries", result("uart_knn_app_v3_t16q48_run1.log", "group_us", "RESULTV3"), v3["t16q48"]["total"], None),
        ("knn_v3 t16q48, HW-batch total", result("uart_knn_app_v3_t16q48_run1.log", "batch_total_us", "RESULTV3"), v3["t16q48"]["total"],
         result("uart_knn_app_v3_t16q48_run1.log", "batch_total_us", "RESULTV3") - result("uart_knn_app_v3_t16q48_run1.log", "batch_kernel_us", "RESULTV3")),
        ("knn_v3 t16q48, HW-batch total, fast conversion + overlap", result("uart_knn_app_v3_t16q48_ov_run1.log", "batch_total_us", "RESULTV3"), v3["t16q48"]["total"],
         result("uart_knn_app_v3_t16q48_ov_run1.log", "prep_us", "PREP")),   # the ARM works only while it prepares
        ("knn_v3 t16q64l16 at 90.9 MHz, HW-batch total, fast conversion + overlap", result("uart_knn_app_v3_t16q64l16f91_ov_run1.log", "batch_total_us", "RESULTV3"),
         v3["t16q64l16f91"]["total"], result("uart_knn_app_v3_t16q64l16f91_ov_run1.log", "prep_us", "PREP")),
        ("knn_v3 t10q1p2, one query per start, fast conversion", result("uart_knn_app_v3_t10q1p2_ov_run1.log", "single_us", "RESULTV3"), v3["t10q1p2"]["total"], 0.0),
        ("knn_v3 t10q32, HW-batch total", result("uart_knn_app_v3_t10q32_run1.log", "batch_total_us", "RESULTV3"), v3["t10q32"]["total"],
         result("uart_knn_app_v3_t10q32_run1.log", "batch_total_us", "RESULTV3") - result("uart_knn_app_v3_t10q32_run1.log", "batch_kernel_us", "RESULTV3")),
    ]
    print(f"Chip power (Vivado estimate): ARM only {p_arm:.3f} W (static {v2['static']:.3f} + PS7 {v2['ps7']:.3f}); "
          f"knn_v2 {v2['total']:.3f} W (PL dynamic {v2['pl_dyn']:.3f}); knn_v2 @111 {v111['total']:.3f} W; "
          + "; ".join(f"knn_v3 {t} {p['total']:.3f} W (PL dynamic {p['pl_dyn']:.3f})" for t, p in v3.items()) + ".")
    print(f"PS7 alone (Vivado): {w[667]:.3f} W at 667 MHz, {w[222]:.3f} W at 222 MHz: C6 saves {d222:.3f} W while the ARM waits.\n")
    print("| Configuration | Time per pass (s) | inferences/s | Power (W, estimate) | Energy per pass (J) | inferences/mJ | C6: A9 at 222 MHz while waiting (J / inf/mJ) |")
    print("|---|---|---|---|---|---|---|")
    for label, t, p, busy in rows:
        e = p * t
        c6 = ""
        if busy is not None:
            e6 = p * busy + (p - d222) * (t - busy)
            c6 = f"{e6:.3f} / {N / e6 / 1000:.2f} ({(1 - e6 / e) * 100:.0f}% less)"
        print(f"| {label} | {t:.4f} | {N / t:,.0f} | {p:.3f} | {e:.3f} | {N / e / 1000:.3f} | {c6} |")

if __name__ == "__main__":
    main()
