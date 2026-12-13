# HAR-kNN, Checkpoint 1 (CPU): profiling, compiler flags, code transformations and OpenMP

Course: Efficient Heterogeneous Computing (M.EIC033), FEUP, 2026/27.
Scope of this README: how to build, run, verify and re-measure everything reported for Checkpoint 1.
All numbers below are medians of three rounds from the power sessions (`power_s3_summary.txt`, `power_s4_*_summary.txt`). They are measurements on one machine, not general claims.

## 1. Environment

| Item | Value |
| --- | --- |
| CPU | Intel Core i7-7700K, 4 cores / 8 threads, 4.20 GHz base, AVX2, 8 MB L3 |
| Memory | 16 GB RAM |
| OS | Ubuntu 26.04 LTS under WSL2 (kernel 6.18.58.1-microsoft-standard-WSL2) on Windows |
| Compiler | gcc 15.2.0 (Ubuntu 26.04) |
| GPU | NVIDIA GTX 1070, not used in Checkpoint 1 |
| Profilers | gprof, gcov, Intel VTune 2026.6 (CLI in WSL, GUI in Windows), Intel Advisor 2026.0 |
| Power / temperature | HWiNFO, 100 ms polling, CPU package power. Turbo on: average clock 4.40 GHz (all-core turbo) in all 294 power runs. Not overclocked; fans fixed at maximum. Windows *High performance* power plan |

Limits of this setup:

- WSL2 exposes no hardware performance counters, so VTune runs in software (user-mode) sampling and its Spin and Overhead Time read 0 s. Those zeros are not evidence.
- Power is CPU package power from HWiNFO, not wall power.
- 8 threads (T=8) are slow and noisy on this setup. The likely cause is that Windows needs a logical CPU, which stalls the per-query barrier. This is an explanation, not a verified fact. T=6 is the best stable setting.

## 2. Data

Scenario WISDM: 7383 training instances, 3163 test instances, 43 features, 6 classes. Scenario PAMAP2: 6186 training, 1008 test, 90 features, 22 classes.
The assignment table lists 4336 / 1082 for WISDM, but the provided code, the data files and the assignment's own example output use 7383 / 3163, so this work uses 7383 / 3163. (`wc -l` shows 7382 and 3162 lines because the last line has no newline.)
Data are embedded in the binary (`READ=2`), so file loading is outside every measurement.

Reference accuracies (K=3): WISDM 74.99% (2372 right, 791 wrong), PAMAP2 76.59% (236 wrong). The course slides print 76.69% (235 wrong) for PAMAP2; this machine and code give 76.59%.

## 3. Build

```bash
export JBSPATH=~/CHE/JACABenchSuite          # the folder that contains sources/
cd $JBSPATH/sources/har-knn/knn-ver1.0a

BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
# mk NAME SCENARIO K DT OPT OMP DEFS [extra make variables]
#   SCENARIO: wisdm | pamap2    K: 3 | 5 | 20    DT: 1 = double, 2 = float    OMP: 0 | 1
mk() { make comp NAME=$1 SCENARIO=$2 K=$3 DT=$4 READ=2 OPT="$5" OMP=$6 DEFS="$7" $8; }

mk w_k3_d_V0         wisdm 3 1 "-O2" 0 ""                                                   # baseline
mk w_k3_d_Vbest      wisdm 3 1 "$BESTS" 0 ""                                                # flags only
mk w_k3_d_Vfx_r2     wisdm 3 1 "$BESTS" 0 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_ROWS2=1"   # best serial
mk w_k3_d_OMP_fixnf  wisdm 3 1 "$BESTS -fopenmp" 1 "-DKNN_SIMD=0 -DFIXED_NF"                # best OpenMP
mk w_k3_d_OMP_fixnf_nosqrt wisdm 3 1 "$BESTS -fopenmp" 1 "-DKNN_SIMD=0 -DFIXED_NF" "USE_SQRT=0"
```

- Always build with `make comp NAME=...`, one binary per configuration. Do not use `make run`.
- Every `make comp` writes the exact compile command to `bin/<NAME>.cmd`.
- Never time a `-g`, `-pg` or `--coverage` build.

## 4. Run

```bash
REPEAT=30 ./bin/w_k3_d_V0                                   # serial
OMP_NUM_THREADS=6 REPEAT=30 ./bin/w_k3_d_OMP_fixnf          # OpenMP, 6 threads
```

Environment variables read by the program:

| Variable | Meaning |
| --- | --- |
| `REPEAT` | number of timed passes (default 1, maximum 4096). One pass classifies all test instances |
| `DUMP` | file that receives the predicted class of every test instance |
| `OMP_NUM_THREADS` | thread count (OpenMP builds). The program prints `max threads = N`, check it |

Timing method: one untimed warm-up query (disable with `-DNO_WARMUP`), then `REPEAT` timed passes. Each pass normalizes a copy of every query (streaming scenario), classifies it and stores the class. Accuracy, checksum and the dump are computed outside the timer. The last output line is

```
RESULT passes=.. median_s=.. min_s=.. mean_s=.. sd_s=.. throughput=.. fail=.. checksum=..
```

Reports use the median over passes. Expected for WISDM, K=3, double: `fail=791`, `checksum=14414718799558193097`.

## 5. Exactness check

"Exact" in this project means identical predicted classes on every test instance, not bit-identical distances. `-fassociative-math` and FMA contraction can change the last bits of a distance. Ties are broken by the lowest training index, as in the original scan.

```bash
REPEAT=1 DUMP=dumps/w_k3_d_V0_golden.txt ./bin/w_k3_d_V0     # golden: this combination's own -O2 baseline
REPEAT=1 DUMP=dumps/new.txt ./bin/<build>
diff dumps/w_k3_d_V0_golden.txt dumps/new.txt | grep -c '^<' # must print 0
```

Each (scenario, K, data type) combination has its own `-O2` golden. Every build reported below passed this check with 0 differing classes.

## 6. Source switches (knn.c)

| Switch | Effect |
| --- | --- |
| `KNN_FUSED_SERIAL=1` | serial build with distance and top-3 selection fused in one loop: no distance array, no `select_3_nearest`, top-3 in three scalar variables |
| `KNN_ROWS2=1` | two training points per loop iteration (two independent accumulators, query value loaded once). Used with the serial fused build and in the OpenMP build (where it was slower) |
| `FIXED_NF` | feature count is the compile-time constant `NUM_FEATURES` instead of a runtime parameter. Legitimate because one binary is built per scenario |
| `PAD_ROWS` | pad each feature vector with zeros to a multiple of the AVX2 width and align every point to 64 B (`sizeof(Point)` 352 B to 384 B). Slower, kept as a negative result |
| `KNN_SIMD=0\|1` | OpenMP path: 0 sums each distance in the original order, 1 uses `#pragma omp simd reduction` |
| `KNN_BASELINE_QUIRK=0\|1` | K=3 OpenMP path: 1 (default) reproduces what `select_3_nearest` really returns. With 0, 0 of 3163 classes change on WISDM K=3 |
| `KNN_PAR_SELECT=0\|1` | general-K OpenMP path: 1 keeps a per-thread top-K merged in a critical section (no distance array, no O(K*N) serial selection) |
| `USE_SQRT=0` | rank by squared distance (no square root). Identical classes on every combination tested |
| `NO_WARMUP` | skip the warm-up query (used for gprof and gcov so call counts are exactly the number of queries) |

OpenMP design (K=3): one parallel region per query, `schedule(static)` over the training points, a private top-3 per thread with ties broken by `(distance, index)`, merged by a user-defined reduction (`top3_min`). Intra-query parallelism only: the assignment assumes streaming, so queries are not processed concurrently. The earlier query-level mode was removed.

## 7. Versions and results (WISDM, K=3, double)

Source: `power_s3_summary.txt`. Speedup is against V0 in the same session. E = plateau power x median pass time. "inf/mJ" is gross; subtract the idle floor (27.7 W) for the idle-subtracted view.

| Build | Flags / switches | s/pass | Speedup | Power (W) | E (mJ/pass) | inf/mJ |
| --- | --- | --- | --- | --- | --- | --- |
| V0 | `-O2` | 0.693 | 1.00 | 42.1 | 29,124 | 0.11 |
| Vbest | BESTS | 0.198 | 3.51 | 46.8 | 9,308 | 0.34 |
| Vfused_fixnf | BESTS, `KNN_FUSED_SERIAL`, `FIXED_NF` | 0.136 | 5.10 | 48.1 | 6,572 | 0.48 |
| Vfused_fixnf_r2 | + `KNN_ROWS2` (best serial) | 0.128 | 5.42 | 48.7 | 6,232 | 0.51 |
| Vfused_fixnf_r2_nosqrt | + `USE_SQRT=0` | 0.122 | 5.70 | 49.0 | 5,972 | 0.53 |
| OMP_simd0, T=6 | BESTS, `-fopenmp`, runtime feature count | 0.076 | 9.14 | 80.3 | 6,084 | 0.52 |
| OMP_fixnf, T=1 | + `FIXED_NF` | 0.150 | 4.62 | 47.6 | 7,160 | 0.44 |
| OMP_fixnf, T=4 | | 0.066 | 10.54 | 73.3 | 4,825 | 0.66 |
| **OMP_fixnf, T=6** | headline OpenMP build | 0.051 | 13.55 | 82.2 | 4,204 | 0.75 |
| OMP_fixnf, T=7 | | 0.055 | 12.58 | 79.7 | 4,387 | 0.72 |
| OMP_fixnf_nosqrt, T=6 | one slow round (energy spread 20%) | 0.049 | 14.09 | 83.1 | 4,141 | 0.76 |
| OMP_fixnf_nosqrt, T=7 | | 0.050 | 13.77 | 82.3 | 4,107 | 0.77 |

What the ladder shows:

- Flags give 3.5x. `-fassociative-math` alone does nothing: GCC also needs `-fno-signed-zeros` and `-fno-trapping-math` before it vectorizes the reduction (see `build_w_k3_d_V3_noeffect.log`). FMA is used in the hot function of Vbest (`objdump` finds `vfmadd...pd`) and not in the `-ffp-contract=off` build.
- Fusing selection with the distance loop and fixing the feature count at compile time are the next steps. Compile-time feature count alone was worth about 1.5x on the OpenMP build and about 1.2x on the serial one. VTune had suggested up to 42% for the distance array and selection; the measured gain from fusion was about 11%.
- T=1 of the OpenMP build is about 10% slower than the serial fused build (fixed per-region cost, about 4.4 us per query). Scaling from T=1 to T=6 is 2.9x, at about 73% more power.
- Gross and idle-subtracted efficiency rank the builds differently: threads win gross inf/mJ, but the best serial build wins once the idle floor is subtracted.
- Negative results, kept on purpose: `PAD_ROWS` (about 5% slower in the serial build), `KNN_ROWS2` in the OpenMP build (about 18 to 23% slower), `KNN_SIMD=1` (slower than `KNN_SIMD=0`), T=8.

## 8. Leaderboard configurations (float)

Source: `power_s4_wisdm_summary.txt`, `power_s4_pamap2_summary.txt`. Build: OpenMP, `FIXED_NF`, `USE_SQRT=0`, T=6 (`KNN_PAR_SELECT=1` for K=5 and K=20). The speedup is against the same combination's `-O2` baseline. Gross inf/mJ uses package power, "act" subtracts the idle floor (27.8 W WISDM run, 28.1 W PAMAP2 run).

| Scenario, K | inf/s | inf/mJ | inf/mJ (act) | Speedup vs own V0 |
| --- | --- | --- | --- | --- |
| WISDM, K=3 | 88,698 | 1.18 | 1.88 | 15.4x |
| WISDM, K=5 | 94,491 | 1.22 | 1.90 | 19.2x |
| WISDM, K=20 | 69,614 | 0.92 | 1.45 | 21.3x |
| PAMAP2, K=3 | 70,398 | 0.85 | 1.29 | 24.0x |
| PAMAP2, K=5 | 70,990 | 0.86 | 1.29 | 25.8x |
| PAMAP2, K=20 | 59,924 | 0.73 | 1.11 | 27.0x |

At K=5 and K=20 much of the speedup comes from the new selection (`KNN_PAR_SELECT`), not from threads: the one-thread build is already 9.3x (WISDM K=20) and 10.7x (PAMAP2 K=20) faster than the baseline. Do not present those numbers as threading speedups.
Accuracies (float): WISDM K=3 74.99%, K=5 75.91%, K=20 75.66%. PAMAP2 K=3 76.59%, K=5 78.57%, K=20 78.47%.

## 9. Power and temperature method

- HWiNFO logs CPU package power, package temperature, per-core clocks and throttling flags every 100 ms into one CSV per session.
- `run_power.sh configs.txt ROUNDS COOLDOWN TARGET_S results.csv` runs every configuration in shuffled order for ROUNDS rounds, with a cooldown between runs. It picks `REPEAT` so a run lasts about the target time (20 to 25 s), and logs the wall-clock start and end of every run.
- `analyze_power.py hwinfo.csv --runs results.csv --configs configs.txt --out NAME --baseline TAG` slices the HWiNFO log by those timestamps. The WSL and Windows clocks differ by about +0.15 s, which the script estimates from the idle-to-load power edge. Using a manual 1 s offset instead changed plateau power and E by under 0.2% and whole-run energy by under 2%.
- Per run it drops the first 2 s and the last 1 s, takes the plateau power, and reports `E_med` (plateau power x median pass time), `E_int` (integrated energy), gross and idle-subtracted inf/mJ, peak temperature, busy-core clock and throttling. No run in sessions 3 and 4 was throttled or power-limited.
- Headline energy figures use `E_med`. `E_int` is higher for OpenMP at T=6 and T=7 because of occasional stalled passes.
- Idle floor: 27.7 to 28.3 W across sessions, measured in the cooldown windows.
- Sessions: 1 (serial ladder and OpenMP at T=1, 2, 4, 8), 1b (T=5, 6, 7), 2 (K, float and PAMAP2 with the earlier builds), 3 (final WISDM ladder), 4a and 4b (leaderboard, float).

## 10. Profiling

Compile with `-g` for VTune and Advisor, and use `REPEAT` large enough for the run to last several seconds. Profiler times are never reported as results, only shares and ratios.

gprof and gcov (serial, `NO_WARMUP` is added by the Makefile targets, so call counts equal the number of queries times `REPEAT`):

```bash
make comprofiling NAME=prof_w_k3 SCENARIO=wisdm K=3 READ=2     # the first lines of prof_*.log record the exact commands
make cleancov && make rungcov SCENARIO=wisdm K=3 READ=2 NAME=gcov_w_k3
```

Results are in `prof_*.log` and `gcov_results/{w_k3,w_k20,p_k3}/`. V0, WISDM, K=3: `get_3_NN` 96.56% of self time, `select_3_nearest` 3.36%, `main` 0.07%. gcov counts 3163 calls of each function per pass.

VTune (software sampling, needs the ptrace restriction lifted until the next WSL restart) and Advisor roofline:

```bash
sudo sysctl -w kernel.yama.ptrace_scope=0
source /opt/intel/oneapi/setvars.sh > /dev/null 2>&1
REPEAT=60 vtune -collect hotspots -knob sampling-mode=sw -knob enable-characterization-insights=false \
      -result-dir vt_Vfx_r2 -- ./bin/w_k3_d_Vfx_r2_g
OMP_NUM_THREADS=6 REPEAT=20 advisor --collect=roofline --project-dir=adv_OMPfx6 -- ./bin/w_k3_d_OMPfx_g
sudo sysctl -w kernel.yama.ptrace_scope=1
```

Builds profiled: V0, Vbest and an early OpenMP build (OMP6), then the two final builds Vfx_r2 and OMPfx6. The result folders (`vt_*`, `adv_*`) are opened in the Windows GUIs through `\\wsl$\<distro>\...`.
Reading the output: Advisor's program-level GFLOPS and loop-level (Self) GFLOPS are different quantities. Its program-level arithmetic intensity (`<0.001`) is unreliable, use the loop-level value. gcc builds get no vectorization efficiency from Advisor. VTune does not resolve the libgomp functions, so any role assigned to them is a hypothesis.

## 11. Files

| Path | Content |
| --- | --- |
| `src/`, `Makefile` | kNN sources and build rules (`comp`, `comprofiling`, `rungcov`, `cleancov`) |
| `bin/` | binaries and their `.cmd` compile commands |
| `dumps/` | predicted classes per build, including the `*_golden.txt` references |
| `run_power.sh`, `analyze_power.py`, `configs_*.txt` | power sessions |
| `results_power_*.csv`, `power_s*_summary.{csv,txt}` | raw and summarized power results |
| `phaseB_*.txt`, `phaseC_*.txt`, `step9_*.txt`, `sweep_*.txt` | exactness and timing sweeps |
| `prof_*.log`, `gcov_results/` | gprof and gcov output |
| `vt_*`, `adv_*` | VTune and Advisor result folders |
| `callgraph.dot`, `taskgraph.dot` | call graph and task graph (render with `dot -Tpng`) |

## 12. Not done and known limitations

- Query-level parallelism (several queries at once) was left out because it breaks the streaming assumption.
- Higher-level restructurings were not tried: several queries per sweep over the training set (data reuse), a transposed or blocked feature layout, an early-reject test in the K=3 OpenMP loop (WISDM K=5 ran faster than K=3, probably because of the cheaper test, untested).
- GPU not used.
- Noisy rows (energy spread of 7% or more over three rounds) are footnoted in the summaries and are not headline rows.