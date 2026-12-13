# knn-ver1.0a: the C code (CPU side, Checkpoints 1 and 3)

The original HAR-kNN code of the JACA Benchmark Suite, plus every transformation measured in the report. Each transformation is a **compile-time switch that defaults to off**, so the original build stays bit-identical. Every binary prints one line `RESULT ... fail=<n> checksum=<FNV-1a of the classes>`, and every version must print the reference checksum (`cp3/results/s9_reference.txt`).

## Build and run

```bash
make comp NAME=<name> SCENARIO=<wisdm|pamap2> K=<3|5|20> DT=<1|2|3|4> READ=2 OPT="<gcc flags>" OMP=<0|1> DEFS="<-D...>" [USE_SQRT=0]
REPEAT=10 OMP_NUM_THREADS=6 ./bin/<name>
```

`DT`: 1 double, 2 float, 3 32-bit fixed point, 4 16-bit fixed point. `bin/<name>.cmd` keeps the exact compile command of every binary measured (the binaries themselves are not kept).

## Source (`src/`)

| File | Content |
|---|---|
| `main.c`, `io.c`, `utils.c`, `timer.c`, `params.h`, `types.h` | the benchmark harness (original), extended with the class checksum and repeated timed passes |
| `knn.c`, `knn.h` | distance, top-K selection and vote: original code, fused loops, OpenMP versions |
| `knn_fx.c`, `knn_fx.h` | fixed-point versions (Checkpoint 3) |
| `knn_blk.h` | blocked training set (one SIMD lane per training point), with early abandoning, PCA block pruning and the sorted scan |
| `knn_pca.h` | PCA lower bound used for pruning |

Main switches (see the report for each one's effect):

| Switch | Effect |
|---|---|
| `SPECIALIZED`, `USE_SQRT`, `FIXED_NF` | K = 3 specialised path; square root on or off; compile-time feature count |
| `KNN_FUSED_SERIAL`, `KNN_FUSED_K` | distance fused with the top-3 / top-K selection (serial) |
| `KNN_SIMD`, `KNN_PAR_SELECT`, `KNN_OMP_STRICT`, `KNN_PERSIST` | OpenMP variants: `omp simd` reduction, per-thread top-K, strict `<` scan, one persistent parallel region |
| `KNN_EA` | early abandoning: stop a distance once it exceeds the current K-th best |
| `KNN_QB`, `KNN_QB_NOUNROLL` | query blocking: several queries per pass over the training set (batch) |
| `KNN_PCA`, `KNN_PCA2`, `KNN_PCA_F32` | PCA pruning: a lower bound from the first principal components skips training points or blocks |
| `KNN_BLK`, `KNN_BLK_SORT`, `KNN_SEED`, `KNN_BLK_STATS` | blocked layout; scan sorted on the first component; previous query as seed; block counters |
| `FX_MODE`, `FX_FRAC`, `FX_EA`, `FX_ORDER`, `FX_BLK` | fixed point: arithmetic mode, binary point, early abandoning, feature order, blocked layout |
| `KNN_BASELINE_QUIRK` | reproduces the original's in-place copy in `select_3_nearest` (on by default, needed for the original classes) |

## Scripts and results

| Path | Content |
|---|---|
| `configs/configs_s<N>.txt`, `scripts/build_s<N>.sh` | the builds of each power session (s1–s9) |
| `scripts/run_power.sh`, `scripts/analyze_power.py` | run a session (shuffled rounds with cooldown) and join it with the HWiNFO log |
| `results/power/s<N>/` | per session: run log, HWiNFO log (`.csv.gz`), `power_s<N>_summary.txt` (the tables of the report) |
| `scripts/sweep_all.sh`, `scripts/analyze_sweep.py` → `results/sweeps/allcombos_desktop/` | all-combinations flag sweep (Part I, Table 2e) |
| `scripts/time_fx.sh`, `scripts/time_s9.sh`, `scripts/analyze_fx_time.py` → `results/sweeps/{fx_time,s9_time}_desktop/` | timing sweeps of the fixed-point formats and the Section 4 ideas (Part III, Table 7c) |
| `results/profiling/`, `results/gprof_*.txt`, `gcov_results/` | gprof and gcov |
| `dumps/` | predicted classes of measured builds (for the `diff` exactness check) |
| `results/builds/`, `results/env/` | build logs; compiler and machine details of the runs |

Step-by-step Checkpoint 1 commands: `docs/checkpoint1_build_run_measure.md` (repository root). Desktop sessions: `docs/DESKTOP_RUNBOOK.md`.
