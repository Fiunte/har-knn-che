# Project Report: Checkpoint 1

**Course:** Efficient Heterogeneous Computing (M.EIC033), M.Sc. in Informatics and Computing Engineering, FEUP, 2026/27
**Project:** HAR-kNN (JACA Benchmark Suite), WISDM and PAMAP2 scenarios
**Authors:** Luís Pedro Neto Fiunte (up202208819)

> **Conventions.** A *pass* is the classification of the whole test set (3163 instances for WISDM, 1008 for PAMAP2). "(derived)" marks arithmetic on reported values. "(hypothesis)" marks an interpretation that our measurements do not prove. Energy is CPU package energy, not wall energy.

## Summary

* **Hotspot.** `get_3_NN` takes 96.6% of the gprof self time (99.9% together with its callee `select_3_nearest`) and 95.8% of the VTune CPU time. Its feature loop alone is 83.4% of the whole program. At `-O2` it is fully scalar, with an arithmetic intensity of 0.188 FLOP/byte.
* **Compiler flags (item 1.2).** Letting GCC vectorise the distance reduction (`-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math`) makes the WISDM, K=3, double case 3.5x faster and 3.1x to 3.2x cheaper in energy per pass. Adding `-flto` to the plain source raises this to 4.3x to 4.4x (about 3.7x to 3.9x less energy, derived), whereas `-Ofast -march=native` and `-funroll-loops` gave no gain. Section 1.3 builds on Vbest without LTO, because the compile-time feature count (`FIXED_NF`) already recovers the LTO gain: `-flto` adds nothing on the final builds (Section 1.2.3).
* **Source changes, serial (item 1.3).** Fusing distance and top-3 selection, a compile-time feature count, two training points per iteration and dropping the square root give 5.7x in time and 4.9x in energy over the original.
* **OpenMP, 6 threads.** 13.6x in time and 6.9x in energy (14.1x and 7.0x without the square root). Scaling over the same build with one thread is only 2.9x, and about 2.5x over the best serial build. We explain why with VTune and Advisor.
* **Six configurations (WISDM and PAMAP2, K=3, 5, 20, float).** The best builds are 15.5x to 26.9x faster and 8.3x to 13.2x more energy-efficient than the original of each configuration. Best throughput: 94,491 inferences/s (WISDM, K=5) and 70,990 inferences/s (PAMAP2, K=5).
* **Negative results.** Row padding (serial), two rows per iteration (OpenMP), `KNN_SIMD=1`, the generic (non-specialised) K path, the passive OpenMP wait policy and 8 threads all lose. `-Ofast`, `-funroll-loops`, thread binding and the active wait policy give no gain.
* **Exactness.** Every configuration measured gives the same classes as the `-O2` original of its own scenario, K and data type.
* **After Checkpoint 3 (added).**
  - The all-combinations flag sweep (Table 2e, 1120 configurations) confirms that only `-Ofast -march=native` gives a large gain.
  - The Section 4 ideas are all implemented and measured. The blocked training set with PCA block pruning is the best streaming version on the PC: 143,681 inferences/s on 6 threads (1.63× the best of this report) and 2.62 inferences/mJ on one thread (2.2×), measured in session 9.

---

## Experimental Setup

### Machine and software

| Component | Description |
| ----- | ----- |
| CPU | Intel Core i7-7700K (Kaby Lake), 4 cores / 8 threads, 4.20 GHz base, AVX2 and FMA (no AVX-512). Stock settings, not overclocked. Turbo Boost: enabled (maximum observed core clock 4.50 GHz in the HWiNFO log) |
| Caches | L1d 32 KiB and L2 256 KiB per core, L3 8 MiB shared (`lscpu`: 128 KiB, 1 MiB and 8 MiB in total) |
| Memory | 16 GB RAM |
| GPU | NVIDIA GTX 1070, not used in this checkpoint |
| Operating system | Windows 10 host (build 19045.6466) with the *High performance* power plan, running WSL2 with Ubuntu 26.04 LTS (kernel 6.18.58.1-microsoft-standard-WSL2) |
| Compiler | gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0, `-std=gnu99` |
| Profilers | GNU gprof and gcov; Intel VTune Profiler 2026.6 and Intel Advisor 2026.0 (command line inside WSL2, results opened in the Windows GUIs) |
| Power | HWiNFO on Windows, CPU package power (`CPU Package Power [W]`) and CPU package temperature (`CPU Package [°C]`, 1 °C resolution), polling period 100 ms |
| Cooling | Case and CPU fans fixed at maximum speed in every session (not on automatic control), so the cooling was the same for all runs. This lowers the temperatures compared with automatic fan control. It does not change the clocks, because no run reached the thermal limit, and it may lower the package power by a few percent (less leakage when cooler) for every version alike |
| Background load | Windows Defender real-time protection and HWiNFO were active in every session. All other applications were closed. |

WSL2 gives no access to hardware performance counters, so VTune ran in user-mode (software) sampling and Advisor's cache-aware metrics were not available.

### Benchmark and datasets

| Scenario | Classes | Features (d) | Training (n) | Test (m) | Point size (`sizeof(Point)`, double) |
| ----- | ----- | ----- | ----- | ----- | ----- |
| WISDM | 6 | 43 | 7383 | 3163 | 352 B, training set about 2.6 MB |
| PAMAP2 | 22 | 90 | 6186 | 1008 | 728 B (measured), training set about 4.5 MB (derived: 6186 x 728 B) |

We run K in {3, 5, 20} and double and float data types. The assignment table lists 4336 training and 1082 test instances for WISDM, but the program provided by the course, the data files and the sample output in the assignment all use 7383 and 3163. We followed the provided code. The same sample output shows 791 wrong classifications (74.99%), which our baseline reproduces exactly. The lecture slides print 789 wrong (75.06%) for the same WISDM configuration, so the slides and the assignment disagree with each other, and we follow the assignment's sample output. For PAMAP2 and K=3 our `-O2` baseline gives 76.59% (236 wrong), against 76.69% (235 wrong) in the lecture slides. We did not investigate either difference, and every optimised version is compared with our own baseline. The assignment's Note 2 uses the 4336 / 1082 table for checkpoints 2 and 3. This checkpoint uses the 7383 / 3163 data of the provided code throughout.

The work per pass is 3 FLOP per feature (subtract, multiply, add), so WISDM costs 3 x 43 x 7383 x 3163 = 3.01 GFLOP per pass (derived). The training set (about 2.6 MB for WISDM and 4.5 MB for PAMAP2) fits in the 8 MB L3 but not in a core's private L2.

### Measurement harness

The original `main.c` was changed so that timings are reliable and results can be checked:

* Data are embedded in the executable (`READ=2`), as the assignment prescribes, so loading is outside every measurement.
* Streaming is kept. Each query is min-max normalised inside the timed loop and the queries are processed one after another.
* The timer wraps one pass. A pass is repeated `REPEAT` times (environment variable). We report the **median** of the per-pass times, with min, mean and standard deviation. One untimed warm-up query runs first. gprof and gcov builds use `-DNO_WARMUP` so that call counts are exact.
* Predicted classes are stored during the loop. Accuracy, a 64-bit FNV-1a checksum of the class array and an optional class dump (`DUMP=file`) are computed after the timer stops. The per-instance `class id:` printing of the original was removed from the timed loop.
* One binary is built per configuration (`make comp NAME=...`), and a `.cmd` file stores its exact compile command. Builds with `-g`, `-pg` or `--coverage` are never timed.

### Power and temperature methodology

* Power is **CPU package power** from HWiNFO (not wall power), polled every 100 ms (median actual interval 109 ms) and logged to CSV. Package temperature was logged at the same time, together with throttling and power-limit flags. The temperature is the HWiNFO sensor `CPU Package [°C]` (1 °C resolution). HWiNFO exports this sensor twice, and the analysis uses the first copy. Using the second copy instead changed the per-run peak by up to 2 °C on the serial builds and not at all on the OpenMP builds (session 3), so every temperature in this report carries an uncertainty of about 2 °C. The reported peak temperature (Tpk) is the maximum of the sensor over the plateau of a run and, in the summaries, the maximum over the three rounds.
* Each session is a shuffled list of configurations run in 3 rounds. Every run is sized to about 20 to 25 s, with 30 s of cooldown between runs, 60 s of idle at the start and end, and 30 s of heat-soak before the session.
* HWiNFO and WSL2 timestamps are aligned with the offset measured from the power edge at each run start (+0.12 to +0.18 s over the five sessions). Using a manual 1 s offset instead changed plateau power and median energy by less than 0.2%, and whole-run energy by less than 2%.
* For each run we drop the first 2 s and the last 1 s and compute the plateau power **P**. The energy per pass is **E = P x median pass time**. We also report E_int, the integral of the measured power over the whole run divided by the number of passes, as a cross-check. Efficiency is inferences per mJ (`m / E`).
* The idle power was measured in the cooldown windows before each run (27.6 to 28.9 W across sessions, with HWiNFO and Defender running; session 5 had the highest cooldown median, 28.9 W). **Idle-subtracted** efficiency uses `(P - P_idle) x time`.
* The reported value of a configuration is the median over the 3 rounds, and the *spread* is (max - min) / median of E over the rounds.
* **Average clock frequency.** For each run we average HWiNFO's `Core Clocks (avg)` (the mean current clock of the four cores) over the same plateau window as P. It was **4.40 GHz in all 318 power runs** (sessions 1 to 6) (4,399 to 4,400 MHz; the all-core turbo of the i7-7700K), for serial and OpenMP builds alike (column `clk_avg_MHz` of `results/power/s*/power_*_summary.csv`). The clock is therefore the same for every version, so none of the time or energy differences below comes from a frequency change.
* No run had thermal throttling or power-limit samples, and HWiNFO covered 100% of every run. Closing HWiNFO changed the OpenMP pass time by 3% or less (T=4, 6, 7 and 8), so the logging does not bias the timings.

The table below defines the session names used in the rest of the report. The power sessions have a HWiNFO log and an analysis file (`power_s*_summary.txt`). The timing-only runs have no power log and use `REPEAT` of 10 to 30 passes.

**Table 0: measurement sessions and timing-only runs**

| Name | Content | Builds | Used in |
| ----- | ----- | ----- | ----- |
| Session 1 (and 1b) | Power. Serial flag ladder and the first OpenMP builds at T=1, 2, 4 and 8 (1b: T=5, 6 and 7) | WISDM, K=3, double | Table 2 |
| Session 2 | Power. K = 3, 5, 20, double and float, WISDM and PAMAP2, with the OpenMP builds before `FIXED_NF` (`OMP` at K=3, `OMPpar` at K=5 and 20), T=6 | six configurations | Section 2.2 (Table 10) |
| Session 3 | Power. Final WISDM ladder, serial and OpenMP | WISDM, K=3, double | Tables 5 and 6 |
| Session 4 (WISDM) and session 4 (PAMAP2) | Power. Leaderboard builds, float | K = 3, 5, 20 | Table 9, Appendix B |
| Session 5 | Power. Flag experiments, serial | WISDM, K=3, double | Table 2b |
| Session 6 | Power. The remaining optimisation levels (`-Os`, `-O1`, `-Ofast` without `-march=native`) and two `-O3` switches (`-fno-tree-vectorize`, `-fno-inline`), with `-O2`, `-O3` and `-O3 -march=native` as anchors, serial | WISDM, K=3, double | Table 2d |
| Session 9 (after Checkpoint 3) | Power. The Section 4 ideas: blocked layout, strict OpenMP scan, persistent region, general K | WISDM, K=3 and 20, float and fx16 | Section 4, CP3 Table 7d |
| Timing-only runs | No power log. `results/sweeps/allcombos_desktop/` (all-combinations flag sweep, 1120 configurations, after Checkpoint 3), `results/sweeps/{fx_time,s9_time}_desktop/` (Section 4 ideas and fixed point, 540 configurations, after Checkpoint 3), `phaseC_time.txt` (effect of `FIXED_NF` and of dropping `sqrt` on all scenarios, K values and types, float, T=6), `step9_*.txt` (OpenMP builds and thread sweeps), `step_flags.txt` and `step_lto.txt` (flag experiments), `sweep_threads_simd1.txt` and `sweep_threads_simd0_short.txt` (`KNN_SIMD`, thread binding, wait policy, T=1 to 8) | various | Tables 2c, 3 and 4, Section 1.3.4 |

### Exactness policy

The assignment requires an exact kNN. We therefore define *exact* as **identical predicted classes for all test instances**, checked with `diff` against the `-O2` baseline of the same scenario, K and data type, and with the checksum. Re-association and FMA contraction can change the last bits of a distance, so the distances themselves are not bit-identical. Ties are broken like the baseline: the lowest training index wins. This held in every build we report: the OpenMP builds of the `step9_*.txt` runs, 64 of 64 runs of the K, type and scenario sweep (including both selection variants for K above 3 and the no-square-root builds), 14 of 14 float leaderboard builds, the six flag-experiment builds of Table 2b and the three LTO builds of Table 2c (all 74.99%, 0 differing classes, including `-Ofast`), and every timed run of the power sessions (one checksum in sessions 3, 5 and 6, one per K in session 4). After Checkpoint 3 it also held in all 11,200 executions of the all-combinations sweep (Table 2e), in the 5,400 executions of the timing sweeps and in power session 9 (one checksum per scenario and K).

---

## 1.1 Profiling and Hotspot Identification

### 1.1.1 gprof and gcov

The baseline (V0, `-O2`) was profiled with gprof (build with `-g -pg -fno-inline` so that every function stays separate in the call graph) over 20 passes of WISDM, K=3, double. gcov used an `-O0 --coverage` build and one pass.

**Table 1: gprof flat profile of V0 (WISDM, K=3, 20 passes)**

| % time | cum. s | self s | calls | self us/call | total us/call | function |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| 96.56 | 13.49 | 13.49 | 63,260 | 213.25 | 220.68 | `get_3_NN` |
| 3.36 | 13.96 | 0.47 | 63,260 | 7.43 | 7.43 | `select_3_nearest` |
| 0.07 | 13.97 | 0.01 | n/a | n/a | n/a | `main` |
| 0.00 | 13.97 | 0.00 | 63,260 | 0.00 | 0.00 | `copy_3_nearest` |

`knn_classifyinstance_3`, `plurality_voting_3` and `minmax_normalize_point` also show 0.00 s of self time. The call count 63,260 equals 20 passes x 3163 queries. `get_3_NN` takes 99.9% of the time inclusive of its callees (derived: (13.49 + 0.47) / 13.97). At 220.68 us per query, a pass takes about 0.70 s (derived), consistent with the unprofiled 0.693 s.

gcov reports 3,163 calls for each of `get_3_NN`, `select_3_nearest`, `copy_3_nearest`, `knn_classifyinstance_3`, `plurality_voting_3` and `minmax_normalize_point`, i.e. one call per test instance. The same holds for WISDM K=20 (all functions of the profile called 3,163 times) and for PAMAP2 K=3 (all called 1,008 times). The inner feature loop body (`distance += diff * diff`, line 308 of `knn.c`) executes 3163 x 7383 x 43 = 1,004,154,447 times per pass (derived), and gcov reports exactly that value. The loop over the training instances has its body executed 3163 x 7383 = 23,352,429 times (derived). The loop-header lines count one extra test per loop entry: line 302 shows 23,355,592 (= 7384 x 3163) and line 306, the feature-loop header, shows 1,027,506,876 (= 44 x 23,352,429). For PAMAP2 the same line 308 shows 561,193,920 executions, which equals 1008 x 6186 x 90 exactly (derived).

The two other profiled configurations (gprof, 20 passes, `-O2 -g -pg -fno-inline`, double) give the following flat profiles.

**Table 1b: gprof flat profile of V0 for WISDM K=20 and PAMAP2 K=3**

| Run | Function | % self | self s | calls | self us/call |
| ----- | ----- | ----- | ----- | ----- | ----- |
| WISDM K=20 | `get_k_NN` | 60.47 | 13.80 | 63,260 | 218.15 |
| WISDM K=20 | `select_k_nearest` | 39.53 | 9.02 | 63,260 | 142.59 |
| PAMAP2 K=3 | `get_3_NN` | 98.78 | 8.94 | 20,160 | 443.45 |
| PAMAP2 K=3 | `select_3_nearest` | 1.22 | 0.11 | 20,160 | 5.46 |

The share of the selection function is 3.36% for WISDM K=3, 1.22% for PAMAP2 K=3 and 39.53% for WISDM K=20. Its cost per query goes from 7.43 us (K=3) to 142.59 us (K=20), a factor of 19 (derived). This matches `select_k_nearest` making K passes over the n distances while `select_3_nearest` makes one (hypothesis, we did not read the generic selection code line by line). PAMAP2 is even more dominated by the distance loop than WISDM at K=3, which is consistent with its larger feature count (90 against 43; hypothesis). The K=20 selection costs about 0.451 s per pass according to gprof (derived: 9.02 s / 20 passes). As a cross-check, the original takes 0.9657 s per pass at K=20 against 0.5515 s at K=3 (float, WISDM, session 4), so the extra selection cost is about 0.41 s per pass (derived), which agrees with the gprof value within about 10%.

### 1.1.2 Call graph and task graph

![Figure 1: Call graph of V0. Nodes show the gprof self share and edges the gcov calls per pass (3163). `get_3_NN`, `select_3_nearest` and `copy_3_nearest` are the offload candidate.](media/callgraph.png){width=40%}

![Figure 2: Task graph of one query: normalise, 7383 independent distance tasks, top-3 selection, class copy and vote. The distance node carries the V0 profile values (83.4% of CPU time in the feature loop, 5.169 GFLOPS, 0.188 FLOP/byte).](media/taskgraph.png){width=85%}

The call graph (Figure 1) is main, then `minmax_normalize_point` (streaming normalisation) and `knn_classifyinstance_3`. The latter calls `get_3_NN` (which calls `select_3_nearest` and `copy_3_nearest`) and `plurality_voting_3`.

The task graph (Figure 2) shows the parallelism of the algorithm. For one query, the 7383 distance computations are independent. Each is a reduction over 43 features, i.e. 952,407 FLOP per query (derived). They feed a top-3 selection that is itself a reduction, followed by a very cheap vote. Different queries are also independent, but the assignment assumes that instances arrive sequentially (streaming), so **we parallelise inside one query** rather than across queries.

### 1.1.3 VTune and Advisor on the original (V0)

V0 was rebuilt with `-g` and profiled with VTune Hotspots (software sampling, 20 passes) and Advisor Roofline (survey plus FLOP collection, 5 passes). Profilers slow the program down, so we quote percentages and ratios, never profiled times. gprof and gcov cover WISDM K=3, WISDM K=20 and PAMAP2 K=3. VTune and Advisor were run on WISDM, K=3, double only, so the roofline analysis of Section 1.3.5 is limited to that configuration.

* **VTune.** One thread, fully busy. `get_3_NN` holds 95.8% of CPU time and `select_3_nearest` 4.0% (Appendix A: Figures A1 and A2). There is a single call path, and no libm or libc function appears, so `sqrt` is not a separate cost.
* **Source lines.** The feature loop, lines 306 to 308, takes **83.4%** of total CPU time (line 306: 49.7%, line 308: 23.4%, line 307: 10.3%; Figure 3). The class-label copy into the distance array (line 329) takes 9.0%, more than `sqrt` (line 314: 1.1%). Line 329 only copies one byte per training point per query (about 23.4 million times per pass), so its cost is probably sample skid or a cache miss (hypothesis). Line 306 should not be read as "loop control is expensive": at `-O2 -g` the compare, branch, address computation and loads are all attributed to the loop header, and only the three lines together are meaningful. Lines 329 and 330 plus `select_3_nearest` bound the cost of the "fill a distance array, then select" design at 13.4% (derived: 9.0% + 0.4% + 4.0%).
* **Advisor.** No vector instruction set is used and 100% of CPU time is scalar. The hot loop (`knn.c:306`) holds 79.6% of CPU time, reaches **5.169 GFLOPS** (4.17 GFLOPS for the whole program) at an arithmetic intensity of **0.188 FLOP/byte**, which is exactly 3 FLOP per 16 bytes (a subtract, a multiply and an add against two 8-byte loads). It reaches 59.8% of the single-core scalar add peak (8.64 GFLOPS) and lies above the DRAM roof, so its data come from cache. The vector peaks are 6.7x (DP add) and 13.4x (DP FMA) above it (Figure 4; Appendix A: Figures A3 and A4).
* **Why it was not vectorised.** Advisor does not say: the "Why No Vectorization?" column is empty for every row, because gcc builds carry no Intel-compiler diagnostics. The evidence is indirect (Section 1.2): V0 is `-O2` without the flags that allow reassociating the sum.

![Figure 3: VTune source view of `get_3_NN` in V0. The feature loop (lines 306 to 308) concentrates 83.4% of total CPU time. Percentages are relative to total program CPU time.](media/vtune_V0_source.png){width=85%}

![Figure 4: Advisor roofline of V0 (single core). The hot loop (5.17 GFLOPS at 0.188 FLOP/byte) lies below the scalar add peak and far below the vector peaks. It is limited by scalar execution, not by memory bandwidth.](media/adv_V0_roofline.png){width=80%}

### 1.1.4 Conclusion for optimisation and offloading

The distance computation inside `get_3_NN` is the dominant region (99.9% inclusive in gprof), and it is a regular, independent, reduction-style computation: an ideal candidate for vectorisation, multithreading and, in checkpoint 2, an FPGA accelerator. Its arithmetic intensity is low (0.188 FLOP/byte) and its working set (about 2.6 MB) is reused by every query, so the best code must keep the data in cache and avoid every extra pass over memory. The selection function is small in V0 at K=3, but it grows in relative importance as soon as the distance loop gets faster (Section 1.3.5) and it is already 40% of the profile at K=20 (Table 1b). All profiling in this section uses double precision, whereas checkpoints 2 and 3 use WISDM, K=3, float. We did not profile the float builds. The timing and energy results for float are in Section 2.

---

## 1.2 Characterisation of Software Code Versions (compiler flags)

### 1.2.1 Versions

All versions below compile the unchanged original source and differ only in flags or in one `Makefile` switch (WISDM, K=3, double). `BESTS` stands for the flags of Vbest: `-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math`. The rows V0 to Vbest without sqrt are the flag ladder (session 1). The rows Vofast to Vbest generic are the additional flag and variant experiments of session 5.

| Version | Flags |
| ----- | ----- |
| V0 | `-O2` |
| V1 | `-O3` |
| V2a | `-O3 -march=native` |
| V2b | `-O3 -march=native -fno-math-errno` |
| Vref | `-O3 -march=native -ffp-contract=off` (strict floating point, no FMA contraction; reference) |
| V3 | `-O3 -march=native -fassociative-math -fno-signed-zeros -fno-trapping-math` (as stored in `bin/w_k3_d_V3.cmd`) |
| V3b = **Vbest** | `BESTS` = V3 plus `-fno-math-errno` |
| Vbest without sqrt | Vbest with `-DUSE_SQRT=0` |
| Vofast | `-Ofast -march=native` |
| Vunroll | `BESTS -funroll-loops` |
| Vlto | `BESTS -flto` |
| Vall | `-Ofast -march=native -funroll-loops -flto` |
| V0 generic | `-O2` with the make variable `SPECIALIZED=0` |
| Vbest generic | `BESTS` with the make variable `SPECIALIZED=0` |
| Vos | `-Os` (session 6) |
| VO1 | `-O1` (session 6) |
| Vnovec | `-O3 -fno-tree-vectorize` (session 6) |
| Vnoinl | `-O3 -fno-inline` (session 6) |
| Vofast0 | `-Ofast` without `-march=native`, so SSE2 only (session 6) |

V3 and Vbest differ only in `-fno-math-errno`. The two run at 0.206 s and 0.200 s per pass in session 1, which is within the 5.7% energy spread of V3, so that flag has no measurable effect here. `-fassociative-math` only takes effect together with `-fno-signed-zeros` and `-fno-trapping-math`: GCC did not change the generated code for an early build with `-fassociative-math` alone. The only evidence for this claim is the compiler log of that early build (`build_w_k3_d_V3_noeffect.log`). We did not rebuild that configuration for this report. This is why the final flag set contains all three flags.

### 1.2.2 Results

**Table 2: time, power and energy of the flag ladder (session 1, WISDM, K=3, double)**

| Version | s/pass | Speedup | Power (W) | Energy (mJ/pass) | Energy gain (derived) | inf/mJ | inf/s |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| V0 | 0.697 | 1.00x | 42.4 | 29,527 | 1.00x | 0.11 | 4,537 |
| V1 | 0.661 | 1.05x | 41.0 | 27,203 | 1.09x | 0.12 | 4,786 |
| V2a | 0.523 | 1.33x | 42.4 | 22,121 | 1.33x | 0.14 | 6,053 |
| V2b | 0.520 | 1.34x | 42.6 | 22,178 | 1.33x | 0.14 | 6,081 |
| Vref | 0.526 | 1.32x | 41.5 | 22,038 | 1.34x | 0.14 | 6,009 |
| V3 | 0.206 | 3.39x | 47.2 | 9,588 | 3.08x | 0.33 | 15,379 |
| **Vbest (V3b)** | 0.200 | 3.48x | 46.0 | 9,272 | 3.18x | 0.34 | 15,789 |
| Vbest without sqrt | 0.185 | 3.77x | 48.3 | 8,812 | 3.35x | 0.36 | 17,111 |

All rows come from the same power session, so the speedups share one baseline. V0 and Vbest agree with the same two builds in session 3 (Table 5) within 1.5% in time and energy (derived). The energy spread of Vref over the three rounds is 7.5%, above the 7% line we use for noisy rows (Section 2.2), so its row is borderline. The energy spread of V3 is 5.7%. Figure 5 plots these rows next to the later builds.

![Figure 5: Time and energy per pass along the optimisation ladder. Blue bars are the flag ladder of Table 2 (session 1). Orange and green bars are the serial source changes and the 6-thread OpenMP builds of Table 5 (session 3). The two sessions have slightly different baselines (V0: 0.697 s and 0.693 s), so compare bars within a group.](media/fig_ladder_time_energy.png){width=85%}

**Table 2b: additional flag and variant experiments (session 5, WISDM, K=3, double)**

| Version | Flags | s/pass | Speedup | Power (W) | Energy (mJ/pass) | Energy gain (derived) | inf/mJ | inf/s |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| V0 | `-O2` | 0.695 | 1.00x | 41.4 | 28,958 | 1.00x | 0.11 | 4,549 |
| Vbest | `BESTS` | 0.200 | 3.48x | 46.7 | 9,318 | 3.11x | 0.34 | 15,845 |
| Vofast | `-Ofast -march=native` | 0.200 | 3.47x | 47.3 | 9,437 | 3.07x | 0.34 | 15,800 |
| Vunroll | `BESTS -funroll-loops` | 0.202 | 3.45x | 46.8 | 9,385 | 3.09x | 0.34 | 15,678 |
| Vlto | `BESTS -flto` | 0.163 | 4.27x | 48.1 | 7,805 | 3.71x | 0.41 | 19,429 |
| Vall | `-Ofast -march=native -funroll-loops -flto` | 0.159 | 4.36x | 47.3 | 7,507 | 3.86x | 0.42 | 19,854 |
| V0 generic | `-O2`, `SPECIALIZED=0` | 0.741 | 0.94x | 42.8 | 31,824 | 0.91x | 0.10 | 4,271 |
| Vbest generic | `BESTS`, `SPECIALIZED=0` | 0.243 | 2.86x | 45.8 | 11,071 | 2.62x | 0.29 | 13,000 |

Session 5 has 24 runs (8 builds, 3 rounds, shuffled order, about 130 passes per run). No run was throttled or power-limited, every run gave the same checksum, and all energy spreads are 4.5% or less, so no row is noisy. The idle floor in this session was 28.9 W (cooldown median). V0 and Vbest agree with sessions 1 and 3 within 1% in time and within 2% in energy (derived).

* **`-Ofast -march=native` and `-funroll-loops` give no gain.** Their time and energy are within 1.3% of Vbest, which is inside the 3.4% to 4.5% spreads. The Vbest flags already contain the parts of `-ffast-math` that matter for this loop (hypothesis). Both are exact (0 differing classes).
* **`-flto` is 1.23x faster than Vbest and uses 16% less energy** (derived: 0.200 s against 0.163 s, 9,318 mJ against 7,805 mJ). An earlier timing-only run (`step_flags.txt`, 10 passes) gave 1.32x for `-flto`. We use session 5 as the headline because it has about 130 passes per run and shuffled order. The earlier run also had Vall slower than Vlto (0.160 s against 0.149 s). That ordering does not replicate in session 5, where Vall is 2% faster and uses 4% less energy than Vlto, so we treat the two as tied.
* **`SPECIALIZED=1` is the better setting.** The generic path (no specialisation on K) is 6.5% slower at `-O2` and 22% slower with the fast flags, and uses 10% and 19% more energy (derived). This fits the gprof result that the generic selection makes K passes over the distances (Table 1b), but we did not test that cause. `SPECIALIZED=1` stays in every other build.

**Table 2d: optimisation levels and `-O3` switches (session 6, WISDM, K=3, double, serial)**

| Version | Flags | s/pass | Speedup | Power (W) | Energy (mJ/pass) | Energy gain (derived) | inf/mJ | inf/s |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| V0 | `-O2` | 0.694 | 1.00x | 43.7 | 30,360 | 1.00x | 0.10 | 4,557 |
| Vos | `-Os` | 0.717 | 0.97x | 43.0 | 30,781 | 0.99x | 0.10 | 4,414 |
| VO1 | `-O1` | 0.695 | 1.00x | 40.9 | 28,473 | 1.07x | 0.11 | 4,554 |
| V1 | `-O3` | 0.659 | 1.05x | 41.1 | 26,960 | 1.13x | 0.12 | 4,804 |
| Vnovec | `-O3 -fno-tree-vectorize` | 0.693 | 1.00x | 43.4 | 30,102 | 1.01x | 0.11 | 4,562 |
| Vnoinl | `-O3 -fno-inline` | 0.658 | 1.06x | 42.0 | 27,617 | 1.10x | 0.11 | 4,809 |
| V2a | `-O3 -march=native` | 0.520 | 1.33x | 42.2 | 21,946 | 1.38x | 0.14 | 6,078 |
| Vofast0 | `-Ofast` | 0.378 | 1.83x | 43.7 | 16,509 | 1.84x | 0.19 | 8,360 |

Session 6 has 24 runs (8 builds, 3 rounds, shuffled order, about 34 passes per run); every run gave the reference checksum, none was throttled or power-limited, and the idle floor was 28.3 W. In round 2, five runs (V0, V1, V2a, Vnovec, Vos) started from an idle of 35 to 42 W instead of 26 to 32 W, so something else was running on the desktop, and they were 4% to 9% slower with 10 to 13 W more power. The table uses the median of the three rounds, which is one of the two clean rounds for each of these builds, but their energy spreads (20% to 39%) come from that round. Times of the clean rounds agree within 0.3%. V0, V1 and V2a agree with session 1 within 0.5% in time (derived).

* **`-O1` and `-Os` give nothing.** `-O1` runs as fast as `-O2` (0.695 s against 0.694 s); its 7% lower energy is inside the variation of V0's two clean rounds (40.6 W and 43.7 W), so we do not claim it. `-Os` is 3% slower.
* **The 5% of `-O3` over `-O2` comes from the vectoriser.** `-O3 -fno-tree-vectorize` falls back to the `-O2` time (0.693 s), while `-O3 -fno-inline` keeps it (0.658 s). Without the fast-math flags the reduction itself cannot be vectorised (Section 1.2.3), so the gain must come from other loops or straight-line code (hypothesis; we did not inspect the code). Inlining gives nothing measurable.
* **`-Ofast` without `-march=native` is 1.83x.** It vectorises the reduction with 16-byte SSE2 vectors (2 doubles). With `-march=native` (Vofast, Table 2b: 0.200 s, 3.47x) the same flag uses 32-byte AVX2 vectors with FMA, which accounts for the remaining 1.9x (derived: 0.378 s against 0.200 s, from two sessions).

**Table 2e: all-combinations flag sweep, median speedup over `-O2` of the same code variant (timing only, WISDM / PAMAP2; added after Checkpoint 3)**

| Level | alone | `-march=native` | `-flto` | `-march=native -flto` |
| ----- | ----- | ----- | ----- | ----- |
| `-Os` | 0.89× / 0.86× | 0.90× / 0.88× | 0.90× / 0.88× | 0.91× / 0.89× |
| `-O1` | 0.89× / 0.85× | 0.86× / 0.82× | 0.88× / 0.85× | 0.86× / 0.82× |
| `-O2` | 1.00× / 1.00× | 1.12× / 1.01× | 1.04× / 1.02× | 1.13× / 1.03× |
| `-O3` | 1.04× / 1.00× | 1.12× / 1.02× | 1.10× / 1.01× | 1.20× / 1.05× |
| `-O3 -fno-tree-vectorize` | 0.90× / 0.86× | 0.89× / 0.87× | 0.87× / 0.85× | 0.91× / 0.87× |
| `-O3 -fno-inline` | 1.04× / 1.00× | 1.12× / 1.02× | 1.09× / 1.02× | 1.21× / 1.06× |
| `-Ofast` | 1.86× / 1.99× | 2.95× / 3.50× | 1.89× / 2.07× | 3.37× / 3.33× |


The sweep (`results/sweeps/allcombos_desktop/`, `scripts/sweep_all.sh`) crosses every optimisation level with `-march=native` and `-flto`, for both data sets, K = 3/5/20, double and float, `SPECIALIZED` 0/1 (K = 3) and three square-root variants. That gives 1120 serial configurations with 10 separate executions each, all at 4.40 GHz. **All 11,200 executions give the classes of the `-O2` build of their own type, and no configuration varies between executions.**

* **Only `-Ofast` with `-march=native` gives a large gain** (median 2.95× on WISDM and 3.50× on PAMAP2). It confirms Section 1.2.3: the gain comes from vectorising the reduction.
* **`-flto` adds a median 1.15× on top of `-Ofast -march=native`.** The sweep builds have a runtime feature count, and this agrees with Table 2c, where LTO gave nothing once `FIXED_NF` fixes the count. The exception is double on PAMAP2 (0.98×).
* **Float is 1.66× faster than double under `-Ofast`** (median of the paired builds; 1.03× without it): 8 lanes per AVX2 instruction instead of 4. `SPECIALIZED=1` is 1.19× faster under `-Ofast` at K = 3 (1.05× over all flags). Dropping the square root gives 1.04× (median), the same as Section 2.2.
* **`-O3 -fno-tree-vectorize` is slower than `-O2`** (0.90× / 0.86×). Since GCC 12, `-O2` already vectorises with the very-cheap cost model, so switching the vectoriser off loses that too. `-O1` and `-Os` lose 10% to 15%, as in Table 2d.
* The fastest configuration of every case is float, `-Ofast -march=native -flto`: 6.33× (WISDM K=3), 3.96× (K=5), 2.10× (K=20), 9.82× (PAMAP2 K=3), 6.90× (K=5) and 3.54× (K=20) over the original `-O2` double build, serially.

![Figure 5b: Every build of the all-combinations flag sweep (Table 2e): 28 flag combinations, 40 builds each (both data sets, K = 3/5/20, double and float, the SPECIALIZED and square-root variants), each the median of 10 executions. The x axis is the speedup over -O2 of the same code variant (log scale); the black bar is the median per data set, repeated in the columns on the right. Only -Ofast with -march=native moves the whole distribution; -O3 -fno-tree-vectorize, -O1 and -Os are slower than -O2.](media/fig_cp1_flag_sweep.svg){width=100%}

### 1.2.3 Analysis

1. **Vectorising the reduction is what matters.** `distance += diff * diff` is a loop-carried floating-point dependency. GCC vectorises it only if it may reassociate the sum, and strict IEEE semantics forbid it. Vbest is 3.5x faster and uses 3.1x less energy per pass than V0 in session 3 (3.2x in session 1), although it draws 11% more power (46.8 W against 42.1 W in session 3; 46.0 W against 42.4 W in session 1).
2. **Vectorisation evidence.** With `-fopt-info-vec-all`, GCC reports the feature loop (`knn.c:306`) as vectorised with 32-byte vectors and a 16-byte epilogue vector. Advisor reports AVX2 with vector length 4 and 89.6% of CPU time in the vectorised loop (Section 1.3.5). `objdump` finds 10 packed FMA instructions (`vfmadd...pd`) in `get_3_NN` of Vbest and none in Vref (`-ffp-contract=off`), so Vbest uses FMA, and the FMA peak is the applicable compute ceiling.
3. **Exactness.** Vref and all later versions give the same classes as V0 (74.99%, 791 wrong, same checksum). The sum is reassociated, so distances can differ in the last bits, but no class changes.
4. **No square root.** Ranking by squared distance gives the same order as ranking by distance. Dropping `sqrt` removes a long-latency instruction (Section 1.3.5) and made the pass 4% to 9.5% faster in sessions 1 and 3 (8% on the plain-flag build in session 1, 5% on the best serial build and 4% to 9.5% on the OpenMP builds in session 3; derived from the speedup columns of Tables 2 and 5), and 3% to 8% faster in the float leaderboard builds of session 4 (derived from Tables B1 and B2). The 4% to 11% quoted for the timing sweep in Section 2.2 comes from a separate file. It could, in principle, change a tie, so classes were checked every time: no difference in any build.
5. **LTO helps the plain-source flag build, but not the final builds.** `-flto` is the only extra flag that helps Vbest (Table 2b). To decide whether the later sessions would change, we built each final configuration with and without `-flto` and timed them (timing only, `step_lto.txt`, medians of 3 rounds of 30 passes, WISDM, K=3, double, OpenMP at T=6).

   **Table 2c: `-flto` on the final builds**

   | Build | Without LTO (s/pass) | With LTO (s/pass) | LTO against its twin |
   | ----- | ----- | ----- | ----- |
   | Vbest + `FIXED_NF` | 0.1504 | 0.1601 | +6.5% (slower) |
   | Vfused_fixnf_r2 | 0.1272 | 0.1282 | +0.8% |
   | OMP_fixnf, T=6 | 0.04833 | 0.04831 | -0.04% |

   All three LTO builds are exact (74.99%, 0 differing classes), and LTO was never faster than its twin in any round. The 6.5% gap on the first row is above our 3% line but in the slower direction, and it is at noise level: the three rounds of the twin Vbest + `FIXED_NF` alone span 5% (0.1499 s to 0.1576 s). Plain-source Vbest with `-flto` ran at 0.149 s (`step_flags.txt`), the same as Vbest + `FIXED_NF` without LTO (0.150 s). This is consistent with `-flto` recovering what `FIXED_NF` does, by letting GCC see across files that the feature count is the constant 43 (hypothesis, we did not inspect the generated code). The two therefore do not stack. We keep Vbest without LTO as the base of Section 1.3, nothing in sessions 3 and 4 needs rerunning, and no power session was needed for LTO on the final builds.
6. **Flags that gave nothing.** `-Ofast -march=native` and `-funroll-loops` on top of the Vbest flags (Table 2b), and `-O1`, `-Os` and `-fno-inline` against `-O2`/`-O3` (Table 2d), are reported as measured no-gain results.

### 1.2.4 Other code variant options of the course

The slides list DT, READ, SPECIALIZED, MATH_TYPE, DIST_METHOD and USE_SQRT as code variant options to be explored. We varied DT (double and float, Sections 1.3 and 2), SPECIALIZED (Table 2b) and USE_SQRT (Tables 2 and 5). The others were fixed on purpose (Appendix C):

* **READ.** We use `READ=2`, the embedded-data mode, because the assignment prescribes embedded data and this keeps file loading outside every measurement. The file-reading modes (for example `READ=4` with `TRAIN_PATH` and `TEST_PATH` in the slides' compile line) were not used.
* **MATH_TYPE.** `MATH_TYPE=1` chooses `sqrt` or `sqrtf` according to the data type. It only matters where a square root is computed, and the leaderboard builds drop the square root.
* **DIST_METHOD.** `DIST_METHOD=1` is the Euclidean distance. `DIST_METHOD=2` is the Manhattan distance, which does not rank the neighbours like the Euclidean distance, so it would not be exact. The assignment requires the Euclidean distance, and we did not run the Manhattan variant.

---

## 1.3 Performance Improvement: Code Transformations and OpenMP

### 1.3.1 Transformations

**Serial.**

* **Fusion** (`KNN_FUSED_SERIAL`): distance and top-3 selection run in one pass. The three best distances and indices live in six scalar variables, so there is no `dist_points[7383]` array, no class-label copy and no `select_3_nearest` pass. A strict `<` on an ascending scan keeps the lowest-index-wins rule of the baseline.
* **Compile-time feature count** (`-DFIXED_NF`): `NUM_FEATURES` is a compile-time macro and one binary is built per scenario, so the distance loop uses it as its trip count instead of the runtime parameter of the original. This is a missed specialisation in the provided code.
* **Two rows per iteration** (`KNN_ROWS2`): two training points per iteration, with two independent accumulators and the query value loaded once for both.
* **Row padding** (`PAD_ROWS`): feature vectors padded with zeros to a multiple of the AVX2 width (44 doubles) and `Point` aligned to 64 B (`sizeof(Point)` goes from 352 B to 384 B). The pad entries stay 0.0 in both operands and add exactly 0 to every distance.

**OpenMP** (`-fopenmp`). Each query opens one parallel region over the training set (`schedule(static)`). Each thread scans a contiguous chunk, keeps a private top-3 and the lists are combined by a user-defined reduction (`declare reduction`). Ordering uses (distance, index), so the result does not depend on thread count or timing. No shared array is written during the scan. The baseline's `select_3_nearest` copies winners in place and can read an already overwritten slot when a true neighbour is training instance 0 or 1. `KNN_BASELINE_QUIRK=1` (default) emulates this to keep classes identical to the baseline. With it disabled, **0 of 3163** WISDM K=3 classes change. For K above 3, `KNN_PAR_SELECT=0` computes distances in parallel and keeps the original serial selection, while `KNN_PAR_SELECT=1` keeps a top-K per thread and merges them in a critical section (lowest index wins ties). `KNN_SIMD=1` adds `#pragma omp simd reduction`, while `KNN_SIMD=0` leaves the loop to GCC's auto-vectoriser. A query-level (batch) parallel mode would break the streaming assumption and is not used.

Naming used from here on: **Vfused_fixnf_r2** is the best serial build (fusion, `FIXED_NF`, `KNN_ROWS2`). **OMP_simd0** is OpenMP with `KNN_SIMD=0` and a runtime feature count (called *OMP6* in the profiling at 6 threads). **OMP_fixnf** adds `-DFIXED_NF` (*OMPfx6* in the profiling at 6 threads). All use the Vbest flags.

### 1.3.2 Incremental experiments (timing only)

Medians of 3 interleaved rounds of 30 passes (WISDM, K=3, double). Batch B has its own Vbest anchor.

**Table 3: serial experiments**

| Batch | Build | s/pass | vs Vbest in the same batch |
| ----- | ----- | ----- | ----- |
| A | Vbest | 0.197 | 1.00x |
| A | Vbest + `FIXED_NF` | 0.158 | 1.24x |
| A | Vfused (fusion only) | 0.176 | 1.12x |
| A | Vfused + `FIXED_NF` | 0.130 | 1.52x |
| B | Vbest | 0.202 | 1.00x |
| B | Vfused + `FIXED_NF` | 0.131 | 1.55x |
| B | + row padding | 0.138 | 1.47x |
| B | + two rows per iteration (**Vfused_fixnf_r2**) | 0.123 | 1.65x |
| B | + padding + two rows | 0.130 | 1.55x |

* A compile-time feature count is worth about 20%. A plausible reason is that GCC no longer needs a runtime remainder for a 43-long loop (hypothesis, not checked).
* Fusion is worth 12%. VTune suggested up to 42% for the distance array and selection pass, but that was an upper bound inflated by sample skid (Section 1.3.5). The measured gain is much smaller.
* The two effects combine to 1.52x, more than the product of the separate gains (1.24 x 1.12 = 1.39). We did not investigate why.
* **Negative result: padding.** It is about 5% slower in both comparisons, possibly because of the 9% larger working set (hypothesis).
* Two rows per iteration gain about 6% in the serial code.

**Table 4: OpenMP experiments (median s/pass of 3 interleaved rounds)**

| Build | T=1 | T=6 | T=7 |
| ----- | ----- | ----- | ----- |
| OMP_simd0 | 0.2286 | 0.0732 | 0.0666 |
| OMP_fixnf | 0.1511 | 0.0493 | 0.0455 |
| OMP_fixnf + two rows per iteration | 0.1855 | 0.0582 | 0.0545 |

* The compile-time feature count makes OpenMP 1.5x faster at every thread count (1.51x, 1.49x and 1.46x). We do not know why it helps this much, as the serial gain was only 1.24x.
* **Negative result: two rows per iteration.** It is the best serial variant but **23% slower** at T=1 and 18% slower at T=6 in OpenMP, so it is not used there.
* **`KNN_SIMD=1` loses at every thread count.** `KNN_SIMD=1` (`#pragma omp simd reduction`) was slower than `KNN_SIMD=0` (sum in the original order) for T=1 to 8, so `KNN_SIMD=0` is the final choice. Medians of the two separate sweeps (`sweep_threads_simd1.txt` and `sweep_threads_simd0_short.txt`; WISDM, K=3, double, runtime feature count, default wait policy, no binding): T=1 0.415 s against 0.227 s (1.83x), T=4 0.121 s against 0.100 s (1.21x), T=6 0.085 s against 0.071 s (1.20x) and T=8 0.069 s against 0.057 s (1.21x). `KNN_SIMD=1` scales better (4.9x from 1 to 6 threads against 3.2x) but starts from a base that is 1.8x slower. The sweeps are not interleaved, but the gaps are far larger than the drift between sweeps. We did not investigate why the pragma version is slower.

### 1.3.3 Final results: time, power and energy (WISDM, K=3, double)

**Table 5: power session 3 (3 rounds, shuffled; the main table of the report)**

| Version | Threads | s/pass | Speedup | Power (W) | Energy (mJ/pass) | Energy gain (derived) | inf/s | inf/mJ |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| V0 | 1 | 0.693 | 1.00x | 42.1 | 29,124 | 1.0x | 4,561 | 0.11 |
| Vbest | 1 | 0.198 | 3.51x | 46.8 | 9,308 | 3.1x | 16,016 | 0.34 |
| Vfused_fixnf | 1 | 0.136 | 5.10x | 48.1 | 6,572 | 4.4x | 23,242 | 0.48 |
| Vfused_fixnf_r2 | 1 | 0.128 | 5.42x | 48.7 | 6,232 | 4.7x | 24,724 | 0.51 |
| Vfused_fixnf_r2, no sqrt | 1 | 0.122 | 5.70x | 49.0 | 5,972 | 4.9x | 26,014 | 0.53 |
| OMP_simd0 | 6 | 0.076 | 9.14x | 80.3 | 6,084 | 4.8x | 41,693 | 0.52 |
| OMP_fixnf | 1 | 0.150 | 4.62x | 47.6 | 7,160 | 4.1x | 21,083 | 0.44 |
| OMP_fixnf | 4 | 0.066 | 10.54x | 73.3 | 4,825 | 6.0x | 48,077 | 0.66 |
| **OMP_fixnf** | **6** | **0.051** | **13.55x** | 82.2 | **4,204** | **6.9x** | **61,803** | **0.75** |
| OMP_fixnf | 7 | 0.055 | 12.58x | 79.7 | 4,387 | 6.6x | 57,398 | 0.72 |
| OMP_fixnf, no sqrt | 6 | 0.049 | 14.09x | 83.1 | 4,141 | 7.0x | 64,251 | 0.76 |
| OMP_fixnf, no sqrt | 7 | 0.050 | 13.77x | 82.3 | 4,107 | 7.1x | 62,807 | 0.77 |

Energy is `P x median pass time`. Idle power in this session was 27.7 W. The T=6 row (energy spread 0.5% over the rounds) is the headline OpenMP result. The no-sqrt T=6 row has the best numbers but a 20% energy spread, because one round was slow (median pass time 0.0607 s against 0.0492 s and 0.0490 s). Its pass times, not the power measurement, explain the spread. T=7 has a 6.0% spread. Figure 6 plots energy against time for these builds.

![Figure 6: Energy per pass against time per pass for the builds of Table 5 (both axes logarithmic). The dashed lines mark constant package power (E = P x t) at 40 W and 80 W. The serial builds and the one-thread OpenMP build draw 42 W to 49 W, the OpenMP builds with 4 to 7 threads 73 W to 83 W (Table 5), so they trade power for time. Three OpenMP points (T=6 with and without sqrt, T=7 without sqrt) overlap and share one label.](media/fig_energy_vs_time.png){width=75%}

Derived throughput: 3.01 GFLOP per pass divided by s/pass gives about 4.3 GFLOPS for V0, 15.2 GFLOPS for Vbest, 23.5 GFLOPS for Vfused_fixnf_r2 and 58.9 GFLOPS for OMP_fixnf at 6 threads. The last one is about 28% of the 4-core DP FMA roof that Advisor measured (209.5 GFLOPS, Section 1.3.5).

### 1.3.4 Thread scaling and the 8-thread limit

**Table 6: thread scaling of OMP_fixnf (session 3, WISDM, K=3, double)**

| Threads | s/pass | Speedup over 1 thread | Power (W) | Energy (mJ/pass) |
| ----- | ----- | ----- | ----- | ----- |
| 1 | 0.150 | 1.00x | 47.6 | 7,160 |
| 4 | 0.066 | 2.28x | 73.3 | 4,825 |
| 6 | 0.051 | 2.93x | 82.2 | 4,204 |
| 7 | 0.055 | 2.72x | 79.7 | 4,387 |

* Six threads are 2.9x faster than one (49% of ideal 6x; Figure 7), for 73% more power. Against the **best serial build** the gain is only 2.5x to 2.7x (0.128 s and 0.136 s against 0.051 s). Going from 4 to 6 threads still gains 29%, so the two extra logical threads help even though there are only 4 physical cores.
* At one thread the OpenMP build is 10% slower than the equivalent serial build (0.150 s against 0.136 s of Vfused_fixnf, same session), about 4.4 us per query (derived). This is the fixed cost of entering a parallel region and of the heavier top-3 logic. The two are not separated.
* A pass takes about 16 us per query in the final OpenMP build (derived: 0.0512 s / 3163), so a fixed cost of a few microseconds per region is a first-order effect.
* **8 threads.** Quiet sweeps of OMP_simd0 (three rounds, apps closed) give medians of 0.095 to 0.100 s at T=4, 0.083 s at T=5, 0.072 s at T=6, 0.066 to 0.070 s at T=7 and **0.101 s at T=8**, with a mean far above the median. T=8 is not stable across sessions: it was 0.057 s in one early sweep (`sweep_threads_simd0_short.txt`), about 0.10 s in later quiet sweeps and 0.14 to 0.16 s in the first power session. In that early sweep T=8 has the lowest median of any thread count (0.056 to 0.057 s), but its passes are unstable (standard deviation 0.06 to 0.29 s, against about 0.001 s at T=5 and T=6). Our explanation is that the Windows host and the WSL2 virtual machine need a logical CPU, so that with 8 threads one is descheduled and, because each query ends at a barrier, the whole team waits for it (hypothesis, not tested). We therefore do not use T=8. T=7 is the fastest thread count with stable passes in the timing sweeps (Table 4: 0.0455 s against 0.0493 s at T=6 for OMP_fixnf). We still use **T=6** as the headline for two reasons. In power session 3, T=6 was faster and cheaper than T=7 (0.051 s and 4,204 mJ against 0.055 s and 4,387 mJ, Table 6) and its energy spread was 0.5% against 6.0%. The leaderboard configurations (session 4) were measured at T=6 only, and T=7 was not run there. The no-sqrt T=7 row of Table 5 has slightly lower energy than the no-sqrt T=6 row (4,107 mJ against 4,141 mJ), but the latter has a 20% spread caused by one slow round, so we do not rank them.
* **Thread placement and wait policy.** `sweep_threads_simd0_short.txt` holds 48 runs of OMP_simd0 (WISDM, K=3, double): thread binding off or on (`OMP_PROC_BIND` and `OMP_PLACES` set) times `OMP_WAIT_POLICY` default, active or passive, for T=1 to 8. Binding had no measurable effect: from T=4 to T=8 the medians with and without binding differ by 1.3% or less for every wait policy (T=6, default policy: 0.0704 s with binding and 0.0707 s without). `OMP_WAIT_POLICY=active` equals the default within 1.5% at T=1 and from T=4 to T=8 (T=6: 0.0709 s against 0.0707 s), so the default already behaves like spinning for these short regions (hypothesis, not checked in libgomp). At T=2 and T=3 the passes are noisy (standard deviation 0.010 s to 0.015 s) and the medians of the default and active policies differ by up to 8%, so we draw no conclusion there. `passive` is far slower from T=2 and gets worse with the thread count: 0.228 s at T=2, 0.326 s at T=4, 0.464 s at T=6 and 0.587 s at T=8, against 0.131 s, 0.100 s, 0.071 s and 0.057 s with the default (1.7x to 10x slower). At T=1 the three policies agree (0.227 s). With one barrier per query, waking sleeping threads is evidently expensive here (hypothesis). Binding did not help `passive` either (T=6: 0.463 s with binding, 0.464 s without). Figure 8 plots all 48 runs.

![Figure 7: Thread scaling of the OpenMP builds. Left: time per pass. Right: speedup over the same build at one thread, with ideal scaling dashed. OMP_simd0 (`KNN_SIMD=0`) and `KNN_SIMD=1` come from the timing sweeps (WISDM, K=3, double, runtime feature count, default wait policy, no binding). OMP_fixnf comes from power session 3 (Table 6). Open markers at T=8 mark a thread count with unstable passes (Section 1.3.4).](media/fig_thread_scaling.png){width=85%}

![Figure 8: Wait policy and thread binding of OMP_simd0 (WISDM, K=3, double, runtime feature count; `sweep_threads_simd0_short.txt`, 48 runs, one run per setting). Left: time per pass without binding for the three `OMP_WAIT_POLICY` values. Default and active overlap, and passive gets slower with every thread added from T=2. Right: change of the median pass time when binding is switched on, against the same policy and thread count without binding. T=2 and T=3 are noisy, and from T=4 to T=8 every policy stays within 1.3%.](media/fig_wait_policy.png){width=85%}

### 1.3.5 Profiling the subsequent versions with VTune and Advisor

Item 1.3 asks for the roofline positions of the later versions. We profiled five builds of WISDM, K=3, double. They are listed in the table below and use `-g` together with their usual flags. The profiled builds **keep `sqrt`**, whereas the leaderboard builds of Section 2 drop it.

| Name | Build |
| ----- | ----- |
| V0 | original, `-O2` |
| Vbest | Vbest flags |
| OMP6 | OMP_simd0, 6 threads |
| Vfx_r2 | Vfused_fixnf_r2 |
| OMPfx6 | OMP_fixnf, 6 threads |

VTune used 20 passes for the first three builds and 60 for the last two. Advisor used 5 and 20 passes. GFLOPS and shares are rates and remain comparable.

#### VTune Hotspots

**Table 7: VTune profile across versions**

| | V0 | Vbest | OMP6 | Vfx_r2 | OMPfx6 |
| ----- | ----- | ----- | ----- | ----- | ----- |
| Threads | 1 | 1 | 6 | 1 | 6 |
| `get_3_NN` (parallel body) | 95.8% | 85.7% | 77.0% | 99.8% | 75.0% |
| `select_3_nearest` | 4.0% | 14.1% | absent | absent | absent |
| libgomp | n/a | n/a | 22.9% | n/a | 24.4% to 25.0% |
| Body mean/max per thread | n/a | n/a | 95.2% | n/a | 97.4% |
| Profiled time vs unprofiled | +5% | about 0% | +38% | +1% | +26% |

Unprofiled references: 0.697 s (V0), 0.200 s (Vbest), 0.072 s (OMP6), 0.128 s (Vfx_r2) and 0.0512 s (OMPfx6). They come from the sweeps and from session 3. Figure 9 plots the shares of this table.

![Figure 9: Share of the VTune CPU time of each profiled build (Table 7). `select_3_nearest` grows from 4.0% to 14.1% once the distance loop is vectorised and is absent from the three later builds (fusion in Vfx_r2, the per-thread top-3 in the OpenMP builds). The OpenMP builds spend 22.9% and 24.4% of their CPU time in libgomp (named entries). For them the first segment is the parallel body of `get_3_NN`. The grey remainder (0.6% at most) is time that Table 7 does not list.](media/fig_vtune_share.png){width=85%}

* **V0 to Vbest.** The vectorised distance loop made `get_3_NN` 4.1x faster in CPU time (14.028 s to 3.412 s), while `select_3_nearest` stayed practically unchanged (0.588 s to 0.560 s). Its share therefore grew from 4.0% to 14.1% (Amdahl's law). The feature loop fell from 83.4% to 50.7% of the program, and the cheap-looking lines 329 and 307 became the hottest ones (28.3% and 25.6%). The distance-array design (line 329 plus `select_3_nearest`) accounts for up to 42.4% of the Vbest profile, an upper bound because of skid. (Appendix A: Figures A5 to A7)
* **Vbest to Vfx_r2.** Fusion removes the selection function and the distance array: `get_3_NN` is 99.8% of the CPU time. By role, distance arithmetic is 59.3%, the top-3 test and insertion 31.6%, the square root 6.3% and the pair-loop control 2.6%. At instruction level the scalar compare and branch of the top-3 test (`vcomisd` 16.2% and `jbe` 12.6%, together 28.8%) and the two scalar `vsqrtsd` (3.4% and 2.8%) are the hottest instructions, while the packed 256-bit arithmetic takes 0.5% to 2.7% per row. The compare directly follows the square root, so waiting for the root is a plausible cause of its cost (hypothesis). Per-line splits among lines 385 to 388 reflect instruction scheduling, not per-statement cost. (Figure 10; Appendix A: Figures A16 to A18)
* **OMP6 to OMPfx6.** The parallel body is 77.0% and 75.0% of CPU time. libgomp grows from 22.9% to 24.4% (named entries) or 25.0% (with `[Others]`), i.e. from about 0.30 to 0.33 s of CPU per second of body. This fits a fixed per-region cost against less work per query (hypothesis), and the figures may be inflated by the profiler (+26% to +38%). libgomp symbols are unresolved, so no role can be assigned to its functions, and VTune reports Spin and Overhead Time as 0 s, which is not reliable in user-mode sampling on WSL2. The merge of the per-thread top-3 lists (`GOMP_atomic_start`) costs about 0.2% of CPU time. (Appendix A: Figures A10, A11, A19 and A20)
* **Thread balance.** OMPfx6 runs 5.9 CPUs on average (derived: 22.840 s / 3.871 s), which is 73.8% parallelism on 8 logical CPUs and the maximum for 6 threads. Per-thread body time has a mean/max of 97.4% and min/max of 94.7%, better than OMP6 (95.2%). The master thread is neither overloaded nor starved. Stack unwinding fails for the worker threads (50.1% of CPU time has no call stack), so the caller views are unreliable for them, but per-function and per-thread totals are not affected. (Figure 11; Appendix A: Figure A12)
* **Where OMPfx6 spends its time.** The comparator with the index tie-break (`lex_less`, line 129) takes 36.4% of CPU time, or 48.6% of the parallel body (derived). The distance difference and accumulation (lines 94 and 95) take 31.7% of CPU time, or 42.3% of the body. `sqrt` takes 4.4% and the top-3 insertion stores about 2.1%. Selection logic is therefore a larger part of the OpenMP body than of the serial kernel (51% against 31.6%, derived, line layouts differ). (Appendix A: Figure A21)

![Figure 10: VTune source view of `get_3_NN` in Vfx_r2 (percentages of total CPU time). The top-3 test of the first point of each pair (line 397, 29.1%) is hottest, followed by the distance differences (line 385, 21.2%) and the squared-difference accumulations (lines 387 and 388, 11.8% each).](media/vtune_Vfx_r2_source.png){width=85%}

![Figure 11: Per-thread CPU time of OMPfx6 (thread-grouped view). Each thread is busy for 3.80 to 3.82 s and its body time ranges from 2.774 s to 2.929 s (mean/max 97.4%).](media/vtune_OMPfx6_threads.png){width=85%}

#### Advisor Roofline

Advisor reports GFLOPS at two scopes: for the whole program (summary) and for one loop (survey table). We always say which one we use, and each loop is read against the roofs of its own chart. The roofs are re-measured in each run, so they differ slightly between charts. Advisor's program-level FP arithmetic intensity ("<0.001") contradicts the loop-level one and is not quoted.

**Table 8: Advisor profile across versions**

| | V0 | Vbest | OMP6 | Vfx_r2 | OMPfx6 |
| ----- | ----- | ----- | ----- | ----- | ----- |
| Threads / roofline cores | 1 / 1 | 1 / 1 | 6 / 4 | 1 / 1 | 6 / 4 |
| Program GFLOPS | 4.17 | 13.28 | 31.24 | 24.45 | 40.66 |
| Hot-loop self GFLOPS | 5.169 | 14.822 | 89.8 (b) | 24.479 | 59.7 (b) |
| Hot-loop arithmetic intensity (FLOP/byte) | 0.188 | 0.189 | 0.188 | 0.369 | 0.332 |
| Vector ISA of the hot loop | scalar | AVX2 | AVX2 plus a scalar row | AVX2 | AVX2 plus a scalar row |
| CPU time in vectorised loops | 0% | 89.6% | 25.0% | 100% (a) | 68.3% |
| Hot loop vs DP vector add peak | n/a (59.8% of scalar add peak) | 43% | 86.9% | 72.3% | 57.5% |
| Hot loop vs DP FMA peak | 7.5% | 22% | 45.9% | 35.4% | 28.5% |
| Hot loop vs L3 roof at its AI | 37.4% | 110% | 178% | 94.5% | 62.3% |

(a) This is Advisor's loop classification. About 29% of the CPU time of this loop sits on the scalar compare and branch of the top-3 test (Table 7 discussion). (b) The loop-level GFLOPS of a multithreaded run is not on the same basis as the loop's CPU time (summed over threads): 89.8 GFLOPS x 0.685 s would be four times the program's FLOP count. We use these two values only as positions on the 4-core roofline.

* **Constant intensity, rising GFLOPS (V0 to Vbest).** Vectorisation moves the hot loop from 5.2 to 14.8 GFLOPS at an unchanged intensity of 0.19 FLOP/byte, crossing the scalar add peak. The gain comes from compute throughput, not from less traffic. The vector length is 4 (full AVX2 width for doubles) and 89.6% of CPU time is in the vectorised loop. Advisor gives no vectorisation efficiency or gain for gcc binaries. (Figure 12; Appendix A: Figures A8 and A9)
* **Fused serial build (Vfx_r2).** The scalar selection loop is gone, and Advisor reports 100% of CPU time in one vectorised loop. The loop reaches 24.5 GFLOPS (program-level 24.45 GFLOPS, 35.3% of the 69.2 GFLOPS DP FMA peak). Its arithmetic intensity nearly doubled (0.189 to 0.369). The cause is unverified: the old OMP6 build (runtime feature count) had 0.188 and OMPfx6 (compile-time feature count, no two-row trick) has 0.332, so the jump follows `FIXED_NF` rather than the two-row trick (hypothesis). (Figure 13; Appendix A: Figures A22 and A23)
* **Position and headroom.** Vfx_r2 is at 72% of the DP vector add peak. That is a position, not a limit, because the loop uses FMA. Its mix of one subtract and one FMA per feature averages 1.5 FLOP per instruction, so the realistic ceiling is about 51 GFLOPS (derived: 75% of the FMA peak), about 2.1x above the loop. The loop is also close to the L3 diagonal (94.5%), but this is a geometric position: Advisor counts all loaded bytes (traffic is labelled CPU-to-memory L1 plus NTS, 66.2 GB/s, which is 18% of the L1 bandwidth), and the 2.6 MB working set is not proven to be L3-bound. The remaining cost is not vector arithmetic: the scalar compare and branch (28.8%), the square root (6.2%), the horizontal reduction of the accumulators (4.7%) and loop control (2.6%) add up to about 42% of CPU time (derived, Table 7 discussion).
* **OpenMP builds.** OMP6 spends only 25% of its CPU time in vectorised code (the scalar share was 75%). OMPfx6 raises this to 68.3% (5.93 s of 8.68 s), so the scalar share fell from 75% to 31.7%. The location of the remaining scalar time is not visible in the screenshots. The comparator `lex_less` (36.4% of CPU in VTune) is a plausible owner, but the two tools come from different, perturbed runs (hypothesis). Program GFLOPS are 31.24 (OMP6) and 40.66 (OMPfx6), i.e. 16% and 19.4% of the 4-core DP peak. The loop-level position of OMPfx6 is 57.5% of the DP add peak and 28.5% of the FMA peak, and memory traffic is only 9.6% of the L1 bandwidth (122.8 GB/s of 1284.6 GB/s). (Figures 14 and 15; Appendix A: Figures A13 to A15, A24 and A25)
* **The 4-core roofs do not scale by 4.** DP add is 3.07x, DP FMA 3.03x, L3 4.11x and DRAM only 1.37x the 1-core values (Vfx_r2 and OMPfx6 charts). Parallel efficiency should be judged against about 3x for compute on this machine, not 4x or 6x.
* **Ratios between profiled builds.** The ratio of program GFLOPS between two builds (for example 1.66x from Vfx_r2 to OMPfx6) equals the inverse ratio of the profiled elapsed times, because the FLOP count is the same. It is not an independent efficiency measure. The unprofiled speedup (2.5x) is the figure to quote.

![Figure 12: Advisor roofline of Vbest (single core). The hot loop (14.8 GFLOPS at 0.189 FLOP/byte) lies at 43% of the DP vector add peak and between the L3 and L2 roofs.](media/adv_VBest_roofline.png){width=80%}

![Figure 13: Advisor roofline of Vfx_r2 (1 core, 1 thread). The hot loop reaches 24.5 GFLOPS at 0.369 FLOP/byte, about 72% of the DP vector add peak (33.84 GFLOPS) and close to the L3 diagonal.](media/adv_Vfx_r2_roofline.png){width=80%}

![Figure 14: Advisor roofline of OMPfx6 (4 cores, 6 application threads). The hot loop (about 60 GFLOPS, 0.33 FLOP/byte) lies at about 58% of the DP vector add peak (103.82 GFLOPS) and 62% of the L3 diagonal.](media/adv_OMPfx6_roofline.png){width=80%}

![Figure 15: Advisor roofline comparison of Vfx_r2 and OMPfx6, both drawn on single-core roofs. It shows only the shift in arithmetic intensity and loop GFLOPS, and the OMPfx6 loop must not be read against these roofs.](media/adv_compare_roofline_final.png){width=80%}

---

## 2. Results for All Scenarios, K Values and Data Types

### 2.1 Float leaderboard (power session 4)

The best builds for the leaderboard are **OMP_fixnf without sqrt at 6 threads** (`-DFIXED_NF`, `USE_SQRT=0`, and for K=5 and 20 `-DKNN_PAR_SELECT=1`). Speedup and energy gain are measured against the `-O2` original of the same scenario, K and type (float, one thread), in the same session. Idle power was 27.8 W (WISDM session) and 28.1 W (PAMAP2 session). All leaderboard builds use T=6, chosen in session 3 (Section 1.3.4), where T=6 was faster and cheaper than T=7. T=7 was not run in session 4.

**Table 9: leaderboard (float, 6 threads)**

| Scenario | K | V0 s/pass | inf/s | inf/mJ (gross) | inf/mJ (idle-subtracted) | Speedup | Energy gain | Accuracy |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| WISDM | 3 | 0.5515 | 88,698 | 1.18 | 1.88 | 15.5x | 8.3x | 74.99% |
| WISDM | 5 | 0.6417 | 94,491 | 1.22 | 1.90 | 19.2x | 10.0x | 75.91% |
| WISDM | 20 | 0.9657 | 69,614 | 0.92 | 1.45 | 21.3x | 11.4x | 75.66% |
| PAMAP2 | 3 | 0.3430 | 70,398 | 0.85 | 1.29 | 24.0x | 11.6x | 76.59% |
| PAMAP2 | 5 | 0.3666 | 70,990 | 0.86 | 1.29 | 25.8x | 12.5x | 78.57% |
| PAMAP2 | 20 | 0.4530 | 59,924 | 0.73 | 1.11 | 26.9x | 13.2x | 78.47% |

Speedups and energy gains are computed from the throughput and `E_med` columns of the summary files (`power_s4_*_summary.txt`) and are exact to rounding. The full per-build tables are in Appendix B, and Figure 16 plots the headline rows. Float and double give the same classes at K=3 (WISDM: 791 wrong and the same checksum in both types; PAMAP2: 236 wrong). Energy spreads over the rounds of the headline rows are between 0.1% and 1.9%, except for the baseline of PAMAP2 K=3, which has a 9.2% spread and therefore also affects the energy gain of that row (11.6x).

![Figure 16: Throughput (inferences/s) and gross energy efficiency (inferences/mJ) of the best build for each scenario and K (OMP_fixnf without sqrt, 6 threads, float; Table 9). The idle-subtracted efficiency is in Table 9.](media/fig_leaderboard.png){width=85%}

### 2.2 Analysis

* **Faster usually means less energy, but the gain in energy is smaller than the gain in time.** The OpenMP builds draw 75 W to 83 W against 40 W to 49 W for serial builds, because six threads keep more of the chip busy.
* **Gross and idle-subtracted efficiency rank the builds differently** (same effect as in session 3). Gross, the 6-thread build has the highest inferences/mJ in all six configurations. Idle-subtracted, the best serial build wins at K=3 (WISDM 1.98 against 1.88 inf/mJ; PAMAP2 1.36 against 1.29, although the serial row has a 10.8% spread and we do not claim a winner). At K=20 the one-thread OpenMP build beats six threads (WISDM 1.61 against 1.45; PAMAP2 1.20 against 1.11). The gross metric rewards finishing quickly and amortising the idle floor of 28 W. The idle-subtracted metric shows that each extra thread costs more energy per inference than it saves. Both should be reported with the idle value stated. In session 3, the old OMP_simd0 at 6 threads (0.80 inf/mJ idle-subtracted) was even below Vbest (0.84), whereas the best serial build gave 1.24 and OMP_fixnf without sqrt 1.14. Figure 17 shows both metrics for all 32 rows of Tables B1 and B2.

  ![Figure 17: Gross and idle-subtracted energy efficiency (inferences/mJ) of the leaderboard builds in power session 4 (float; WISDM and PAMAP2; K=3, 5 and 20; Tables B1 and B2). `Vfx_ns` is the fused serial build (K=3 only), `OMPns` is OMP_fixnf without sqrt and `OMP` is OMP_fixnf with sqrt (T1 and T6: one and six threads). Black outlines mark the highest bar of each metric in a panel, and hatched bars mark rows whose energy spread over the rounds is 7% or more. Gross, the 6-thread build is highest in every panel. Idle-subtracted, the serial Vfx_ns is highest at K=3 (the PAMAP2 value is a noisy row), the one- and six-thread builds are within about 1% at K=5 (WISDM) or tied (PAMAP2), and one thread is highest at K=20.](media/fig_efficiency_gross_idle.png){width=95%}
* **The K=5 and K=20 speedups are mostly a change of selection, not of threads.** The serial Vbest improves only 1.7x to 2.7x (WISDM) and 2.7x to 4.6x (PAMAP2) at K=20 and K=5, because the O(K x n) selection of the original stays serial. The one-thread OpenMP build with the per-thread top-K selection is already 9.3x and 10.7x faster than V0 at K=20 (WISDM and PAMAP2). A serial build with the new selection would be needed to split the effects, and we did not build it. Do not present the 21x and 27x as threading speedups.
* **Thread scaling from 1 to 6 threads is 2.3x to 3.0x** (38% to 51% efficiency), lower at K=20 (WISDM K=3: 2.9x, K=5: 2.7x, K=20: 2.3x; PAMAP2 K=3: 3.0x, K=5: 2.9x, K=20: 2.5x). At K=3 the fused serial build is faster than the one-thread OpenMP build (WISDM 0.0808 s against 0.1047 s, PAMAP2 0.0360 s against 0.0435 s), so the fair parallel gain at K=3 is 2.3x (WISDM) and 2.5x (PAMAP2).
* **Compile-time feature count generalises.** In the Phase C timing sweep (`phaseC_time.txt`, float, T=6, Table 0) it gives 1.36x to 1.49x on both datasets and all K, and dropping `sqrt` adds 4% to 11% on top. In the power session 4, dropping `sqrt` gave 3% to 8% at T=6 (derived from Tables B1 and B2). Both are exact in our sense.
* **Double against float (session 2, builds before `FIXED_NF`).** The OpenMP speedups over the original of the same K and scenario were 9.1x to 13.3x in double and 12.5x to 20.9x in float (Table 10). Float halves the memory traffic and doubles the SIMD lanes.

  **Table 10: double against float, 6 threads (session 2)**

  | Scenario | K | V0 double (s/pass) | OMP double (s/pass) | Speedup | OMP float (s/pass) | Speedup | Float over double |
  | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
  | WISDM | 3 | 0.6955 | 0.0761 | 9.14x | 0.0557 | 12.48x | 1.36x |
  | WISDM | 5 | 0.7831 | 0.0738 | 10.61x | 0.0530 | 14.78x | 1.39x |
  | WISDM | 20 | 1.1122 | 0.0869 | 12.80x | 0.0655 | 16.98x | 1.33x |
  | PAMAP2 | 3 | 0.4399 | 0.0380 | 11.59x | 0.0225 | 19.53x | 1.68x |
  | PAMAP2 | 5 | 0.4608 | 0.0366 | 12.58x | 0.0225 | 20.45x | 1.63x |
  | PAMAP2 | 20 | 0.5495 | 0.0414 | 13.28x | 0.0263 | 20.85x | 1.57x |

  "OMP" is the 6-thread build before `FIXED_NF` (K=3: `OMP`, K=5 and K=20: `OMPpar`, i.e. `KNN_PAR_SELECT=1`). Both speedup columns are against the double `-O2` baseline of the same scenario and K, because session 2 has no float `-O2` baseline. The float speedup therefore mixes two effects (data type and threads). The last column, the ratio of the two OpenMP builds, isolates the data type at 6 threads. Round 1 of the PAMAP2 half of session 2 was disturbed by background activity (power before the run 41 to 42 W instead of 27 to 33 W). The summary takes the median over rounds, so this round does not enter the table. It is the reason for the large energy spreads of the PAMAP2 K=20 baseline (40.5%) and of the PAMAP2 K=5 float OpenMP row (19.5%). In these two rows the remaining two rounds agree within 0.6% in time. The PAMAP2 K=20 double speedup is 13.2x to 13.3x depending on which of the two clean baseline rounds is used, and the energy of that baseline differs by 4% between them.
* **Noisy rows.** Energy spread of 7% or more over the three rounds occurs in PAMAP2 K=3 V0 (9.2%), Fx_ns serial (10.8%) and OMP T6 (9.3%), PAMAP2 K=5 OMPns T1 (7.8%), PAMAP2 K=20 Vbest (8.1%) and WISDM K=20 OMP T6 (7.8%). They are not headline rows.
* **Temperature.** Peak CPU package temperature in session 4 was 65 to 72 C for serial builds and 74 to 78 C for 6-thread builds (each with an uncertainty of about 2 C, see the temperature sensor description in the setup). In session 3 the OpenMP builds reached 78 to 79 C. The sensor is the CPU package temperature. There was no thermal throttling.

---

## 3. Discussion

The optimisation path on WISDM, K=3, double is: flags (3.5x), then source changes in the serial code (5.4x, and 5.7x without sqrt), then OpenMP at 6 threads (13.6x, and 14.1x without sqrt). Energy follows the same order (3.1x, 4.7x and 4.9x, 6.9x and 7.0x). Among the flags we added later, only `-flto` helped the plain-source build (a further 1.23x, Table 2b), and it gives nothing on the source-transformed builds, where the compile-time feature count already provides the information LTO would (consistent with, not proven; Table 2c).

Profiling explains each step. The original is a scalar loop at 59.8% of the scalar add peak, so vectorisation brings the first large gain. Once the loop is vectorised, the work around it (class-label copy, distance array, second pass over the array) becomes visible, and fusion removes it, although by less than VTune's upper bound suggested. At that point the loop is at about 72% of the DP vector add peak. The realistic FMA-mix ceiling is about 51 GFLOPS, so only about 2x of arithmetic headroom remains, and a large part of the time is the scalar top-3 compare and the square root. OpenMP gives the next factor, but only 2.5x to 2.9x with 6 threads, for four reasons that our measurements support or suggest. The machine has 4 physical cores. The compute roofs scale by about 3x rather than 4x. Each query is only about 16 us long, so libgomp costs 24% to 25% of CPU time. And the scalar selection logic (`lex_less`) is a large part of the parallel body.

---

## 4. Optimisations Considered but Not Evaluated (status after Checkpoint 3 added)

Every transformation implemented after Checkpoint 1 is a compile-time switch whose default leaves the reported builds bit-identical. Each one gives exactly the classes of the original code: a laptop sweep over WISDM and PAMAP2, K = 3/5/20, float and double, serial and OpenMP at 1, 4 and 8 threads, 618 builds, all OK (`cp3/results/s9_exact*_laptop.txt`). How each stays exact is in the CP3 report, Section 7.1. Laptop times are only ratios of interleaved runs (the laptop clock varies). The desktop numbers come from power session s9 (CP3 Table 7d) and the timing sweeps (CP3 Table 7c, `results/sweeps/s9_time_desktop/summary.md`). Ratios are against the CP1 OpenMP build (`f_OMP_T6`, 0.0358 s, 1.19 inferences/mJ in s9).

| # | Transformation | Evidence | Status | After Checkpoint 3 |
| ----- | ----- | ----- | ----- | ----- |
| 1 | In the OpenMP scan use a plain strict `<` and keep the (distance, index) comparator only in the merge. Chunks are scanned in ascending order, so a later point never wins a tie. | `lex_less` takes 36.4% of CPU time (48.6% of the body) in OMPfx6 | Hotness supported, gain not measured | `KNN_OMP_STRICT`, exact. s9: 1.12× in time and 1.29 inferences/mJ (0.0319 s, 6 threads), 1.14× at 1 thread. The comparator falls from 36.4% to 0.0% of the CPU time (gprof, `results/gprof_s9_f_strict_t1.txt`) |
| 2 | Early-reject test in the K=3 OpenMP loop. WISDM K=5 (0.0335 s) is faster than K=3 (0.0357 s), although it does more selection work, and the K above 3 path rejects with a single compare. | Timing difference only | Speculation | Part of `KNN_OMP_STRICT`: one strict `<` rejects a point before any list work. s9 timing: with it, K=3 (0.0306 s) is faster than K=5 with the per-thread selection (0.0322 s). The gap of CP1 is gone, which is consistent with the early-reject explanation |
| 3 | Query blocking: classify several queries per sweep over the training set to raise arithmetic intensity | Loop at 94.5% of the L3 diagonal (Vfx_r2) | Partly supported. It needs a batch of queries, so it conflicts with the streaming assumption | `KNN_QB`, exact. Desktop s8: float, 64 queries per pass, 6 threads: 0.0121 s per pass, **2.94× the CP1 best** and 2.85 inferences/mJ (CP1 best 1.19). Batch only (CP3 Table 7b) |
| 4 | Fewer, longer parallel regions (persistent region, or query-level parallelism) | libgomp 24% to 25% of CPU time | Cost supported, gain speculative. Query-level parallelism is a non-streaming variant | `KNN_PERSIST` (1: streaming, 2: overlapped queries), exact. s9: double-buffered 1.21× in time and 1.36 inferences/mJ; streaming 1.13× (its energy spread is 177%, not ranked); with the blocked layout 0.0227 s (1.58×) |
| 5 | Partial-distance termination: stop the feature loop once the partial sum exceeds the current third-best distance. This is exact. | None yet | Speculation: it may interfere with SIMD | `KNN_EA`, exact. Desktop s8: serial 1.40×, but 0.85× on 6 threads: it does interfere with the vectorised loop (CP3 Table 7b) |
| 6 | Layout changes (structure-of-arrays, blocked training set) | Padding lost (Table 3) | Speculation | `KNN_BLK` (blocked SoA, one SIMD lane per training point; PCA block pruning), exact. On one A9: 2.8× (EA) and 5.1× (PCA) the original float code (CP3 Section 9.1). **x86, s9: the largest gain after CP1.** Serial, 7.1× the fused loop (0.0605 s). With PCA pruning and the sorted scan, 0.0250 s and **2.62 inferences/mJ on one thread** (2.2× this report's best), and 0.0220 s on six (**143,681 inferences/s, 1.63×**). Each point's sum stays in order, so it vectorises without fast-math |
| 7 | Finer thread placement (`OMP_PLACES`, `OMP_PROC_BIND` variants) beyond the on/off sweep of Section 1.3.4 | 6 threads on 4 cores; T=8 anomaly. Binding on/off and the wait policy gave no gain in the sweep | Partly evaluated, finer placement not tried | Desktop s8: `OMP_PROC_BIND=close OMP_PLACES=cores` and `OMP_WAIT_POLICY=active` change nothing (within 0.6%); 8 threads stay slower than 6, also with query blocking (0.0131 vs 0.0120 s). s9 timing: bound one per hardware thread (`OMP_PROC_BIND=close OMP_PLACES=threads`), 8 threads are 1.21× faster than 6 (WISDM) and 1.23× (PAMAP2) |
| 8 | Serial build with the per-thread top-K selection for K above 3, to separate the selection effect from threading | K=5 and K=20 speedups (Section 2.2) | Supported as a measurement, not built | General-K fused selection and OpenMP at 1 thread, exact. s9 timing at one thread: the per-thread top-K selection is 2.2× (K=5) and 5.1× (K=20) the shared selection; the threads then add 2.9× and 2.4×. So at K=20 the selection limited the OpenMP build more than the threading did. The serial fused top-K is 1.96× at K=20 (s9) |
| 9 | Offload of distance and top-3 selection to the GTX 1070 or to the FPGA of checkpoint 2 | Hotspot analysis (Section 1.1) | Next checkpoints | Done: FPGA in CP2 (`knn_v1`, 2.25× the original ARM code without sqrt, 2.22× with it) and CP3 (`knn_v2`/`knn_v3`, fixed point). GPU not done |

---

## 5. Limitations

* WSL2 offers no hardware counters. VTune therefore profiles in user-mode sampling, and its Spin and Overhead Time are unreliable. Libgomp functions and the call stacks of worker threads are unresolved.
* Advisor does not give vectorisation efficiency or gain for gcc binaries, its VL column does not match the hardware width (for example 16 for Vfx_r2, where the assembly shows 4 doubles per instruction), and its loop line labels differ from VTune's.
* Profilers perturb the run (up to +38% in elapsed time for the OpenMP builds), so only percentages and ratios are used.
* Power is CPU package power, sampled every 100 ms, with Windows Defender and HWiNFO running. The idle floor (about 28 W) is part of the gross energy and is subtracted in the idle-subtracted metric.
* Absolute times change slightly between sessions (V0: 0.693 s in session 3, 0.697 s in session 1 and in the sweeps, 0.695 s in session 5 and 0.684 s in the timing-only flag run). Each table therefore uses the baseline measured in its own session.
* VTune and Advisor were run on WISDM, K=3, double only. gprof and gcov also cover WISDM K=20 and PAMAP2 K=3. No float build was profiled.
* Peak temperatures come from a sensor that HWiNFO exports twice, and the two copies differ by up to 2 C in the per-run peak on the serial builds (Setup).
* The 8-thread timing is not reproducible on this setup (Section 1.3.4).
* `FIXED_NF` hard-wires the feature count of the scenario, which is legitimate because it is a compile-time macro, but the resulting binary is specific to that scenario.
* Exactness is empirical (identical classes on the test instances), not a proof.
* All results come from a single machine.

---

## 6. Reproducibility

Every binary is built with `make comp NAME=<name> SCENARIO=<wisdm|pamap2> K=<3|5|20> DT=<1|2> READ=2 OPT="<flags>" OMP=<0|1> DEFS="<-D...>"`, with `USE_SQRT=0` as an extra make variable for the no-sqrt builds. The exact compile command of each binary is stored in `bin/<name>.cmd`. Runs use `REPEAT=<passes>`, `OMP_NUM_THREADS=<T>` and optionally `DUMP=<file>`; the output ends with a `RESULT` line (median, min, mean and sd of the pass time, throughput, wrong count and checksum). Power sessions use `run_power.sh` (shuffled rounds with timestamps) and `analyze_power.py` (HWiNFO CSV alignment and energy computation), with one `configs_*.txt` per session in the format `tag|binary|OMP_NUM_THREADS|bind|wait_policy`. Table 0 lists the sessions and the timing-only result files. Profiling commands: `advisor --collect=roofline` and `vtune -collect hotspots -knob sampling-mode=sw -knob enable-characterization-insights=false`, with `kernel.yama.ptrace_scope=0` during collection.

---

## Appendix A: Additional Screenshots

Percentages are relative to total CPU time unless stated. Every file is in `media/`.

![Figure A1: VTune Hotspots summary of V0 (20 passes): one thread, `get_3_NN` 95.8% and `select_3_nearest` 4.0% of CPU time.](media/vtune_V0_summary.png){width=85%}

![Figure A2: Bottom-up view of V0: all cost sits on the path main, `knn_classifyinstance_3`, `get_3_NN`, `select_3_nearest`.](media/vtune_V0_bottomup.png){width=85%}

![Figure A3: Advisor summary of V0: no vector instruction set, 100% scalar code, 4.17 GFLOPS (program level).](media/adv_V0_summary.png){width=85%}

![Figure A4: Advisor survey table of V0: all loops scalar. The hot loop at `knn.c:306` holds 79.6% of CPU time at 5.17 GFLOPS and 0.188 FLOP/byte. "Why no vectorization" is empty.](media/adv_V0_table.png){width=85%}

![Figure A5: Vbest summary: `get_3_NN` 85.7%, `select_3_nearest` 14.1%.](media/vtune_VBest_summary.png){width=85%}

![Figure A6: Vbest bottom-up view: same call structure as V0, only the time split changes.](media/vtune_VBest_bottomup.png){width=85%}

![Figure A7: Vbest source view: the multiply-accumulate (line 308) falls to 3.0%. The class-label copy (line 329, 28.3%), operand loads (line 307, 25.6%) and loop header (line 306, 22.0%) dominate.](media/vtune_VBest_source.png){width=85%}

![Figure A8: Advisor summary of Vbest: 89.6% of CPU time in one AVX2 vectorised loop, 10.4% scalar, 13.28 GFLOPS (program level).](media/adv_VBest_summary.png){width=85%}

![Figure A9: Advisor survey table of Vbest: the loop in `get_3_NN` is AVX2 with vector length 4 at 14.82 GFLOPS and 0.189 FLOP/byte; the loop in `select_3_nearest` is scalar (about 9.7% of CPU time).](media/adv_VBest_table.png){width=85%}

![Figure A10: OMP6 summary (6 threads, 20 passes): parallel body 77.0%, four libgomp functions add 22.2%, `select_3_nearest` is absent.](media/vtune_OMP6_summary.png){width=85%}

![Figure A11: OMP6 bottom-up view: the body is entered through `GOMP_parallel` on the master and through the libgomp thread entry on the workers.](media/vtune_OMP6_bottomup.png){width=85%}

![Figure A12: OMP6 per-thread CPU time (a thread-grouped table, not a time axis): the six threads accumulate 1.92 to 1.94 s, with body times between 1.360 s and 1.557 s (mean/max 95.2%).](media/vtune_OMP6_timeline.png){width=85%}

![Figure A13: Advisor summary of OMP6: 31.24 GFLOPS (16.0% of the DP peak), 25% of CPU time in the vectorised loop.](media/adv_OMP6_summary.png){width=85%}

![Figure A14: Advisor survey table of OMP6: a scalar row (41.8% of CPU time) and an AVX2 row (25.0%, vector length 4) in `get_3_NN._omp_fn.0`.](media/adv_OMP6_table.png){width=85%}

![Figure A15: Advisor roofline of OMP6 (4 cores, 6 threads): the AVX2 loop at about 87% of the DP vector add peak (loop-level value).](media/adv_OMP6_roofline.png){width=80%}

![Figure A16: Vfx_r2 summary (60 passes): one thread, `get_3_NN` 99.8%.](media/vtune_Vfx_r2_summary.png){width=85%}

![Figure A17: Vfx_r2 bottom-up view: `get_3_NN` (7.724 s) is reached only through `knn_classifyinstance_3` and main, and the thread is continuously busy.](media/vtune_Vfx_r2_bottomup.png){width=85%}

![Figure A18: Vfx_r2 assembly view: packed 256-bit FMA arithmetic, and the scalar compare and branch (`vcomisd` 16.2%, `jbe` 12.6%) right after the scalar square roots as the hottest instructions.](media/vtune_Vfx_r2_assembly.png){width=85%}

![Figure A19: OMPfx6 summary (6 threads, 60 passes): parallel body 75.0%, unresolved libgomp functions about 25%, parallelism 73.8%.](media/vtune_OMPfx6_summary.png){width=85%}

![Figure A20: OMPfx6 bottom-up view: about half the CPU time (50.1%) has no call stack because unwinding fails on worker threads.](media/vtune_OMPfx6_bottomup.png){width=85%}

![Figure A21: OMPfx6 source view: the comparator `lex_less` (line 129, 36.4%) is hottest, followed by the distance lines 94 and 95 (16.0% and 15.7%). Line 323 is the parallel-for line, an inclusive total that is not additive.](media/vtune_OMPfx6_source.png){width=85%}

![Figure A22: Advisor summary of Vfx_r2: all CPU time in one vectorised loop, 24.45 GFLOPS (program level, 35.3% of the DP FMA peak).](media/adv_Vfx_r2_summary.png){width=85%}

![Figure A23: Advisor survey table of Vfx_r2: the only hot loop (`knn.c:379`) is AVX2 vectorised at 24.5 GFLOPS and 0.369 FLOP/byte.](media/adv_Vfx_r2_table.png){width=85%}

![Figure A24: Advisor summary of OMPfx6 (6 threads): 68.3% of CPU time in one vectorised loop and 31.7% scalar, 40.66 GFLOPS (program level, 19.4% of the DP peak).](media/adv_OMPfx6_summary.png){width=85%}

![Figure A25: Advisor survey table of OMPfx6: the OpenMP loop is AVX2 vectorised with loop-level 59.7 GFLOPS and 0.332 FLOP/byte (different basis from the program-level value).](media/adv_OMPfx6_table.png){width=85%}


---

## Appendix B: Leaderboard Details (power session 4, float)

Columns: threads, s/pass, inferences/s, plateau power, energy per pass (E_med), inferences/mJ (gross), inferences/mJ (idle-subtracted), energy spread over the rounds, peak temperature. Tags: `Vfx_ns` is the fused serial build with compile-time feature count, two rows and no sqrt; `OMPns` is OMP_fixnf without sqrt; `OMP` is OMP_fixnf with sqrt. Peak temperatures have an uncertainty of about 2 C (Setup).

**Table B1: WISDM (idle 27.8 W)**

| Tag | T | s/pass | inf/s | P (W) | E (mJ) | inf/mJ | inf/mJ idle-sub. | Spread | Peak temp. (C) |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| k3_V0 | 1 | 0.5515 | 5735 | 40.1 | 22079.0 | 0.14 | 0.47 | 2.6% | 66 |
| k3_Vbest | 1 | 0.1492 | 21197 | 46.5 | 6921.1 | 0.46 | 1.13 | 3.9% | 69 |
| k3_Vfx_ns | 1 | 0.0808 | 39154 | 48.3 | 3842.4 | 0.82 | 1.98 | 4.4% | 72 |
| k3_OMPns_T1 | 1 | 0.1047 | 30206 | 45.4 | 4756.1 | 0.67 | 1.72 | 2.5% | 68 |
| k3_OMPns_T6 | 6 | 0.0357 | 88698 | 75.1 | 2670.7 | 1.18 | 1.88 | 0.4% | 75 |
| k3_OMP_T6 | 6 | 0.0386 | 81856 | 73.9 | 2862.5 | 1.10 | 1.78 | 0.8% | 74 |
| k5_V0 | 1 | 0.6417 | 4929 | 40.5 | 26016.7 | 0.12 | 0.39 | 1.1% | 68 |
| k5_Vbest | 1 | 0.2354 | 13437 | 43.2 | 10156.6 | 0.31 | 0.87 | 3.9% | 68 |
| k5_OMPns_T1 | 1 | 0.0919 | 34421 | 46.0 | 4238.3 | 0.75 | 1.88 | 2.5% | 70 |
| k5_OMPns_T6 | 6 | 0.0335 | 94491 | 77.5 | 2593.1 | 1.22 | 1.90 | 1.1% | 75 |
| k5_OMP_T6 | 6 | 0.0360 | 87759 | 76.2 | 2745.5 | 1.15 | 1.81 | 0.3% | 76 |
| k20_V0 | 1 | 0.9657 | 3275 | 40.7 | 39264.0 | 0.08 | 0.25 | 1.2% | 67 |
| k20_Vbest | 1 | 0.5626 | 5622 | 42.4 | 23846.0 | 0.13 | 0.39 | 3.1% | 69 |
| k20_OMPns_T1 | 1 | 0.1038 | 30481 | 46.9 | 4830.9 | 0.65 | 1.61 | 1.0% | 70 |
| k20_OMPns_T6 | 6 | 0.0454 | 69614 | 75.6 | 3436.7 | 0.92 | 1.45 | 0.6% | 74 |
| k20_OMP_T6 | 6 | 0.0484 | 65377 | 74.8 | 3623.8 | 0.87 | 1.39 | 7.8% | 74 |

**Table B2: PAMAP2 (idle 28.1 W)**

| Tag | T | s/pass | inf/s | P (W) | E (mJ) | inf/mJ | inf/mJ idle-sub. | Spread | Peak temp. (C) |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| k3_V0 | 1 | 0.3430 | 2938 | 40.1 | 13726.2 | 0.07 | 0.24 | 9.2% | 65 |
| k3_Vbest | 1 | 0.0560 | 17993 | 46.3 | 2639.9 | 0.38 | 0.96 | 4.2% | 70 |
| k3_Vfx_ns | 1 | 0.0360 | 27995 | 49.0 | 1732.0 | 0.58 | 1.36 | 10.8% | 69 |
| k3_OMPns_T1 | 1 | 0.0435 | 23169 | 48.1 | 2082.4 | 0.48 | 1.16 | 2.4% | 70 |
| k3_OMPns_T6 | 6 | 0.0143 | 70398 | 82.8 | 1185.1 | 0.85 | 1.29 | 1.1% | 78 |
| k3_OMP_T6 | 6 | 0.0149 | 67656 | 82.1 | 1222.4 | 0.82 | 1.25 | 9.3% | 77 |
| k5_V0 | 1 | 0.3666 | 2750 | 40.2 | 14703.2 | 0.07 | 0.23 | 0.9% | 67 |
| k5_Vbest | 1 | 0.0804 | 12530 | 44.4 | 3586.8 | 0.28 | 0.76 | 5.6% | 68 |
| k5_OMPns_T1 | 1 | 0.0412 | 24456 | 47.5 | 1950.1 | 0.52 | 1.29 | 7.8% | 71 |
| k5_OMPns_T6 | 6 | 0.0142 | 70990 | 83.0 | 1178.0 | 0.86 | 1.29 | 1.9% | 78 |
| k5_OMP_T6 | 6 | 0.0146 | 68891 | 82.9 | 1213.4 | 0.83 | 1.26 | 0.7% | 78 |
| k20_V0 | 1 | 0.4530 | 2225 | 40.1 | 18158.9 | 0.06 | 0.18 | 3.0% | 67 |
| k20_Vbest | 1 | 0.1681 | 5995 | 42.4 | 7083.7 | 0.14 | 0.42 | 8.1% | 68 |
| k20_OMPns_T1 | 1 | 0.0425 | 23712 | 47.9 | 2036.0 | 0.50 | 1.20 | 2.7% | 69 |
| k20_OMPns_T6 | 6 | 0.0168 | 59924 | 81.9 | 1377.4 | 0.73 | 1.11 | 0.1% | 78 |
| k20_OMP_T6 | 6 | 0.0178 | 56493 | 80.5 | 1435.7 | 0.70 | 1.08 | 0.9% | 78 |

---

## Appendix C: Build Flags of the Reported Versions

Common to all builds: `gcc 15.2.0`, `-Wall -Wextra -std=gnu99`, `-D K=<K> -D DT=<1 double, 2 float> -D SPECIALIZED=1 -D MATH_TYPE=1 -D DIST_METHOD=1 -D USE_SQRT=<1|0> -D NUM_FEATURES=<43|90> -D SCENARIO_FEATURES=<1|2> -D READ=2 -D DIMEM=0 -D VERIFY=0 -D STREAMING=1 -D NORMALIZE=1`, `-lm`. `BESTS` stands for `-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math`.

| Name | Additional flags |
| ----- | ----- |
| V0 | `-O2` |
| Vbest | `BESTS` |
| Vfused_fixnf_r2 | `BESTS -DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_ROWS2=1` |
| OMP_simd0 | `BESTS -fopenmp -DKNN_SIMD=0` |
| OMP_fixnf | `BESTS -fopenmp -DKNN_SIMD=0 -DFIXED_NF` |
| `*_nosqrt` and `*_ns` | same as above, with make variable `USE_SQRT=0` |
| K=5 and K=20 OpenMP | add `-DKNN_PAR_SELECT=1` |
| V1, V2a, V2b, Vref, V3 | flags of Section 1.2.1 |
| Vofast, Vunroll, Vlto, Vall | `-Ofast -march=native`, `BESTS -funroll-loops`, `BESTS -flto`, `-Ofast -march=native -funroll-loops -flto` |
| V0 generic, Vbest generic | `-O2` and `BESTS`, with make variable `SPECIALIZED=0` (the only builds without `-D SPECIALIZED=1`) |
| `Vbest_fixnf_lto`, `Vfused_fixnf_r2_lto`, `OMP_fixnf_lto` | the same flags as the non-LTO build, plus `-flto` (Table 2c) |
| Profiling builds | same flags plus `-g` (`-O2 -g` for V0) |
| gprof / gcov builds | `-O2 -g -pg -fno-inline -DNO_WARMUP` / `-O0 -g --coverage -DNO_WARMUP` |