This report covers the whole project. This overview summarises it and gives the goals table of the project slides. Parts I–III are the three checkpoint reports, which hold the full experiments, tables and analysis:
- **Part I, Checkpoint 1:** the PC (profiling, compiler flags, code transformations, OpenMP, power);
- **Part II, Checkpoint 2:** the ZedBoard, ARM only against ARM + FPGA, float;
- **Part III, Checkpoint 3:** fixed point, more FPGA kernels, ARM optimisations, the energy estimate.

Each part numbers its own sections, tables and figures. A reference to another part names its checkpoint, for example "Checkpoint 3, Table 7c". Results obtained after a checkpoint are marked as such in its part ("after Checkpoint 3"). Code, scripts and raw results are in the repository https://github.com/Fiunte/har-knn-che (Section 9). "(derived)" marks arithmetic on reported values and "(hypothesis)" an interpretation our measurements do not prove.

## Summary

* **Exact throughout.** Every version reported gives the same classes as the original code of its scenario, K and data type, checked by an FNV-1a checksum of the classes in every run. WISDM K = 3: `C80B5E6030CFAFC9`, 2372 of 3163 correct (74.99%).
* **PC (i7-7700K, measured power).** In Checkpoint 1, compiler flags give 3.5×, source changes 5.7× and OpenMP at 6 threads 14.1× on WISDM, K = 3, double. The float leaderboard reaches 88,698 inferences/s and 1.18 inferences/mJ on WISDM, K = 3.
  - After Checkpoint 1, a blocked training set (one SIMD lane per training point) vectorises without reordering any sum. With PCA block pruning and a scan sorted on the first principal component, it reaches **143,681 inferences/s** on 6 threads (1.63× the CP1 build measured in the same session) and **2.62 inferences/mJ** on one thread (2.2×). Both are streaming and measured (desktop session s9). Intel Advisor explains why 6 threads give only 1.14× over one: the 6-thread run does 1.40× the arithmetic, because pruning skips fewer blocks when each thread scans its own chunk (Checkpoint 3, Figures 6-7).
  - Query blocking (64 queries per pass, a batch method) reaches 262,880 inferences/s and 2.86 inferences/mJ (session s8).
* **ZedBoard, ARM only (power estimated).** The original float code takes 11.61 s per pass on one A9 core. This is the build without the square root, the reference for the kernels, which drop it too; Checkpoint 2 measured 11.42 s with it (Checkpoint 3, Section 9).
  - The best one-core code takes **2.38 s** (4.87×): a blocked NEON layout, with a PCA lower bound that skips blocks of training points.
  - Both cores with the same code take 1.30 s.
* **ZedBoard, ARM + FPGA.**
  - The float kernel of Checkpoint 2 (`knn_v1`) takes 5.15 s (2.25×).
  - The 16-bit fixed-point kernel (`knn_v2`, Q3.13, exact) takes 2.59 s (4.48×) at 100 MHz and 2.34 s at 111 MHz.
  - `knn_v3` reads one 64-bit word per cycle, holds up to 48 queries per pass, uses exact 10-bit decimal training rows and two HP ports. It takes **0.956 s** with one query per start (12.1×), and 56.3 ms for the whole test set in batch (206×, 29.5 inferences/mJ estimated). With 16 more queries squared in LUTs (64 per pass) at 90.9 MHz, the batch takes **47.5 ms** (244×, 34.5 inferences/mJ).
* **What limits each machine.**
  - The PC is limited by memory once it is vectorised and parallel: Intel Advisor puts the best loop at 84% of the L3 roof on 6 threads (Checkpoint 3, Figure 7).
  - The A9 was limited by the latency of one NEON accumulator: a 9-cycle `vmla` chain, measured.
  - The FPGA is limited by the HP port in streaming. In batch it is limited by its 220 DSPs; squares in LUTs allow 64 queries per pass, which needs the clock lowered to 90.9 MHz. There the limit is wiring: one query FIFO output feeds the buffers of all 64 lanes, and 77% of that path's delay is routing (Checkpoint 3, Figure 18).

![Figure 1: Time per pass over the 3163 WISDM test queries (K = 3, log scale) along each machine's path, from the original code to the fastest exact version. Circles are streaming (one query at a time), squares are batch. The ARM-only rows are the builds without the square root, like the kernels. All times are measured (Part I Table 2d, Part II Table 5, Part III Tables 7b and 7d and Section 9).](media/fig_overview_ladder.svg){width=100%}

## 1. Benchmark, Data and Exactness

HAR-kNN of the JACA suite: WISDM (43 features, 6 classes) and PAMAP2 (90 features, 22 classes), K = 3, 5, 20. We use the data files and `params.h` of the code provided: 7383 training and 3163 test instances for WISDM, and 6186 / 1008 for PAMAP2. The assignment table's 4336/1082 disagrees with its own code and sample output (Checkpoint 1 report, "Benchmark and datasets").

The slides require an exact kNN in a streaming scenario. Every transformation therefore keeps the classes:
- ties keep the lowest training index, as in the original;
- the original's in-place copy in `select_3_nearest` is reproduced (`KNN_BASELINE_QUIRK`);
- fixed-point formats are used only where they give the float classes, which Checkpoint 3 Section 6 checks per format, scenario and K.

Batch variants (several queries per pass) are reported separately, because they need the queries before they arrive.

## 2. Experimental Setup

| Machine | Use | Details |
|---|---|---|
| Desktop PC | all PC timing and power (Checkpoints 1 and 3) | Intel i7-7700K (4 cores, 8 threads, 4.40 GHz in every run), Windows 10 + WSL2 Ubuntu, GCC; CPU package power from HWiNFO, idle floor subtracted where stated (Checkpoint 1, "Power and temperature methodology") |
| Laptop | exactness checks and interleaved ratio tests only (its clock varies, so no absolute times are reported) | Lenovo Y50-70, Ubuntu; it also drives the lab machine over VPN and SSH |
| ZedBoard (lab machine micro-03) | ARM and FPGA (Checkpoints 2 and 3) | Zynq-7000 xc7z020clg484-1: two Cortex-A9 cores at 667 MHz with NEON; FPGA at 100 or 111 MHz; Vitis HLS / Vivado / Vitis 2025.1.1, bare-metal (standalone BSP), timing with the A9 global timer; power is Vivado's vectorless estimate (no meter on the remote board) |

## 3. Checkpoint 1: the PC

* **Profile.** `get_3_NN` (the distances) takes 96.6% of the time, and 99.9% together with the selection. At `-O2` the loop is scalar.
* **Flags.** Letting GCC vectorise the reduction (`-O3 -march=native` plus the four fast-math sub-flags) gives 3.5×; `-flto` raises it to 4.3×. `-Ofast`, `-funroll-loops`, `-O1` and `-Os` give nothing.
* **Source changes.** Fusing the distance with the top-3 selection, a compile-time feature count, two rows per iteration and no square root give 5.7×.
* **OpenMP.** 6 threads give 14.1× in time and 7.0× in energy. Scaling is only 2.9× over the same build at one thread: libgomp overhead per query, and a memory-bound loop (VTune and Advisor).
* **Six configurations, float, 6 threads.** 15.5× to 26.9× faster and 8.3× to 13.2× more energy-efficient (Table 9 of Checkpoint 1).
* **After Checkpoint 1** (Checkpoint 1 Section 4 and Table 2e; Checkpoint 3 Section 7.2). Every idea of its Section 4 became an exact compile-time switch. All 618 laptop builds and all 540 desktop timing configurations give the reference classes. Timing ratios on WISDM, float:
  - **Blocked training set**: 6.9× the fused serial loop at `-O3 -march=native` (0.0622 against 0.4278 s), because each point's sum stays in order and still vectorises.
  - **Blocked + PCA + sorted scan** (float bounds): 0.0246 s per pass on one thread and 0.0203 s on six (timing; 0.0250 and 0.0220 s in the power session).
  - **Strict OpenMP scan** 1.11×. **Persistent parallel region** (double-buffered) 1.19×.
  - **K = 20**: the per-thread top-K selection is 5.1× the shared selection at one thread. The best streaming version is 1.39× CP1's best K = 20 build (timing).
  - **All-combinations flag sweep** (1120 serial configurations, 11,200 runs, 0 differing classes): only `-Ofast -march=native` gives a large gain (2.95× on WISDM and 3.50× on PAMAP2, median over `-O2`). `-flto` adds 1.15× (median) on top while the feature count is a runtime value.

## 4. Checkpoint 2: ARM against ARM + FPGA (float)

* `knn_v0`, a literal HLS port, takes 38.6 s on the board, slower than the ARM. `knn_v1` is a dataflow design with bursts on one 64-bit HP port, an adder tree and the top 3 in registers: II = 22 per training point, 5.15 s per pass, 2.25× the original ARM code without sqrt.
* `knn_v1` reads 99.95% of the port's bandwidth, so it is memory bound. The **HLS ladder** from `knn_v0` to `knn_v1` shows which change gives what (Checkpoint 2, Table 3b):
  - V0 was slow on the board because sharing one bundle prevented AXI bursts, not because of its schedule;
  - the explicit pipeline of the point loop and the 64-bit port give the II of 22;
  - the adder tree only shortens the pipeline.
* The A9 needs 235 cycles per training point even from L1. The **instruction-level analysis** (Checkpoint 2, Table 7b) explains this: GCC accumulates the 43 features in one NEON register, and each `vmla.f32` waits 9 cycles for the previous one. A blocked layout with four independent accumulators needs 77 cycles.

## 5. Checkpoint 3: Fixed Point, More Kernels, Both A9 Cores

* **Formats.** We tested 32-bit and 16-bit formats, each in two arithmetic modes: mode 0 is the exact integer distance, mode 1 saturates. The best formats give the float classes in every scenario and K: Q3.13 (16-bit, mode 0) and Q8.24 (32-bit). The binary-point sweep is in Section 6 and Appendix A of that report.
* **`knn_v2`.** Q3.13 puts 4 features in a 64-bit beat, so the loop runs at II = 11. It takes 2.59 s, and 2.34 s at 111 MHz, with 43 DSPs. A 32-bit kernel reads as many bytes as float, so it cannot be faster than `knn_v1`. It needs a pipelined multiplier to meet 100 MHz.
* **`knn_v3`.** Section 2 above lists its features.
  - With a faster host side (a `vcvtr` conversion and double-buffered chunks), the t16q48 batch takes 56.3 ms for 54.6 ms of kernel time.
  - Squaring 16 more queries in LUTs (64 per pass) at 90.9 MHz brings the batch down to 47.5 ms: 244× the original ARM code, 34.5 inferences/mJ (estimate).
  - Its architecture, the batch timeline, the Vitis HLS reports and the Vivado layout, utilisation, timing and critical path are in Checkpoint 3, Figures 9, 10, 13-14 and 15-18.
* **ARM.** On one core: compiler flags, L2 prefetch, early abandoning, query blocking, the blocked layout and PCA pruning take it from 11.6 s to 2.38 s. With two cores, the best is 1.30 s. The FPGA and both cores sharing a batch take 1.08 s.
* **Energy (estimate).** The FPGA adds 0.04–0.22 W to a chip that draws 1.68 W with the ARM alone, so the energy falls with the time. Slowing the A9 to 222 MHz while it waits would save 8–11%.

## 6. Goals Table (project slides)

Streaming scenario: one query at a time, best exact version per cell (`cp3/scripts/analysis/goals_table.py`).
- PC: energy efficiency is measured CPU package power (HWiNFO), gross, with the idle-subtracted value in brackets. Tags and sessions refer to the CP1 and CP3 reports.
- ZedBoard: Vivado's chip power estimate (CP3, Section 9.3).
- The assignment asks for the ARM and FPGA only on WISDM, K = 3. The other ZedBoard rows are ARM-only extras.
- Session s9 measured power on WISDM only (K = 3 and 20). For the other cells, the fastest version is from the timing sweep, so a second PC row gives its measured throughput and a **derived** energy efficiency: that throughput divided by the package power measured for the same build in s9 on WISDM.

**Table 1: goals table**

| Benchmark | K | Target machine | Throughput (inferences/s) | Energy efficiency (inferences/mJ) | Version |
|---|---|---|---|---|---|
| kNN - WISDM | 3 | PC, i7-7700K (measured) | 143,681 | 2.62 (6.60 idle-subtracted) | f_OMP_T6_blksortf (s9); best inf/mJ: f_blksortf_O3n (s9) |
| kNN - WISDM | 3 | ZedBoard, 1 A9 core (power estimated) | 1,327 | 0.79 | pcasortf/float_blk |
| kNN - WISDM | 3 | ZedBoard, 2 A9 cores, split training set (power estimated) | 1,136 | 0.68 | fx16 + FIXED_NF + EA |
| kNN - WISDM | 3 | ZedBoard, ARM + FPGA (power estimated) | 3,309 | 1.89 | knn_v3 t10q1p2, one query per start |
| kNN - WISDM | 5 | PC, i7-7700K (measured) | 94,491 | 1.22 (1.90 idle-subtracted) | k5_OMPns_T6 (s4) |
| kNN - WISDM | 5 | PC, i7-7700K (time measured, energy derived) | 137,247 | 2.35 | omp6BLKSORTF (timing sweep; power of f_OMP_T6_blksortf, s9); best inf/mJ: O3nBLKSORTF (power of f_blksortf_O3n) |
| kNN - WISDM | 5 | ZedBoard, 1 A9 core (power estimated) | 1,203 | 0.72 | k5pca/float_blk |
| kNN - WISDM | 20 | PC, i7-7700K (measured) | 84,954 | 1.54 (4.15 idle-subtracted) | k20_f_OMP_T6_blk32 (s9); best inf/mJ: k20_f_blksortf_O3n (s9) |
| kNN - WISDM | 20 | PC, i7-7700K (time measured, energy derived) | 97,105 | 1.58 | omp6PERS2BLK (timing sweep; power of f_OMP_T6_pers2blk, s9); best inf/mJ: O3nBLKSORTF (power of k20_f_blksortf_O3n) |
| kNN - WISDM | 20 | ZedBoard, 1 A9 core (power estimated) | 889 | 0.53 | k20pca/float_blk |
| kNN - PAMAP2 | 3 | PC, i7-7700K (measured) | 70,398 | 0.85 (1.29 idle-subtracted) | k3_OMPns_T6 (s4) |
| kNN - PAMAP2 | 3 | PC, i7-7700K (time measured, energy derived) | 86,139 | 1.17 | omp6BLKSORTF (timing sweep; power of f_OMP_T6_blksortf, s9) |
| kNN - PAMAP2 | 3 | ZedBoard, 1 A9 core (power estimated) | 468 | 0.28 | p3pca/float_blk |
| kNN - PAMAP2 | 5 | PC, i7-7700K (measured) | 70,990 | 0.86 (1.29 idle-subtracted) | k5_OMPns_T6 (s4) |
| kNN - PAMAP2 | 5 | PC, i7-7700K (time measured, energy derived) | 82,098 | 1.09 | omp6PERS2BLK (timing sweep; power of f_OMP_T6_pers2blk, s9); best inf/mJ: omp6BLKSORTF (power of f_OMP_T6_blksortf) |
| kNN - PAMAP2 | 5 | ZedBoard, 1 A9 core (power estimated) | 437 | 0.26 | p5pca/float_blk |
| kNN - PAMAP2 | 20 | PC, i7-7700K (measured) | 59,924 | 0.73 (1.11 idle-subtracted) | k20_OMPns_T6 (s4) |
| kNN - PAMAP2 | 20 | PC, i7-7700K (time measured, energy derived) | 66,513 | 0.86 | omp6PERS2BLK (timing sweep; power of f_OMP_T6_pers2blk, s9); best inf/mJ: omp6BLKSORTF (power of f_OMP_T6_blksortf) |
| kNN - PAMAP2 | 20 | ZedBoard, 1 A9 core (power estimated) | 365 | 0.22 | p20pca/float_blk |

**Table 2: batches of queries (WISDM, K = 3)**

These are outside the streaming scenario: the query-blocking builds and the `knn_v3` batch modes need a buffer of queries before they answer any of them.

- PC, wisdm K=3, query blocking: 262,880 inferences/s, 2.86 inferences/mJ (4.13 idle-subtracted), f_OMP_T6_qb64_bind (s8)
- ZedBoard ARM + FPGA, knn_v3 t16q48 (power estimated): groups of 48 queries (a buffer of 48 arrivals) 57,290 inferences/s, 30.1 inferences/mJ; whole test set in one batch 56,211 inferences/s, 29.5 inferences/mJ
- ZedBoard ARM + FPGA, knn_v3 t16q64l16f91 (power estimated): groups of 64 queries (a buffer of 64 arrivals) 68,171 inferences/s, 35.3 inferences/mJ; whole test set in one batch 66,598 inferences/s, 34.5 inferences/mJ

Comparison:

- In streaming, the PC is 43× faster than the ZedBoard with the FPGA (143,681 against 3,309 inferences/s).
- In streaming, the PC is also 1.4× more energy-efficient (2.62 against 1.89 inferences/mJ). Before session s9 it was the other way round (1.19 against 1.89): the blocked layout with PCA pruning on one PC thread did it. This compares a measurement with Vivado's estimate: the PC figure is package power only, and the board figure has no DDR chips or regulators.
- In batches, the FPGA gives 34.5 inferences/mJ, 12× the PC (2.86), at a quarter of the PC's batch throughput.

![Figure 2: Throughput against energy efficiency of every version measured on WISDM, K = 3 (both axes log scale). The dashed lines are constant power (1, 10 and 100 W): the ZedBoard sits at 1.7 to 1.9 W, the PC between 39 and 92 W. PC power is measured (CPU package, HWiNFO); ZedBoard power is the Vivado estimate. In streaming the best PC builds lead in both throughput and efficiency; in batch, ARM + knn_v3 is 12 times more energy-efficient than the PC at a quarter of its throughput (Part I Table 2d, Part II Table 8, Part III Tables 7b and 7d and Section 9.3).](media/fig_overview_landscape.svg){width=100%}

## 7. Experiments That Did Not Improve Anything

| Where | Experiment | Result |
|---|---|---|
| PC | `-Ofast -march=native`, `-funroll-loops` on top of the best flags; `-O1`, `-Os`, `-O3 -fno-inline` against `-O2`/`-O3` | within the run-to-run spread (Checkpoint 1, Tables 2b and 2d) |
| PC | row padding (serial) | about 5% slower |
| PC | two rows per iteration in OpenMP | 23% slower at T = 1, 18% at T = 6 |
| PC | `#pragma omp simd reduction` (`KNN_SIMD=1`) | slower at every thread count |
| PC | generic (non-specialised) K path | 6.5–22% slower |
| PC | passive/active wait policy, 8 threads, thread binding (CP1 and desktop s8) | no gain or slower. Exception (s9 timing): 8 threads bound one per hardware thread (`OMP_PROC_BIND=close OMP_PLACES=threads`) are 1.21× the 6-thread build; spread binding at 6 threads changes nothing |
| PC | `-fprefetch-loop-arrays`, `-fno-semantic-interposition`, `-falign-functions=32` on the fused serial loop | within 0.4% (s9 timing) |
| PC | blocked layout with blocks of 16 or 64 training points instead of 32 | 0.90× and 1.02×: no gain |
| PC | fx16 in the blocked layout | 0.52× the float blocked layout (4 lanes of 64-bit sums against 8 floats) |
| PC | strict OpenMP scan with early abandoning or PCA pruning | 0.81× and 0.73× the strict scan alone |
| PC | PGO, JCC-erratum alignment (`-Wa,-mbranches-within-32B-boundaries`) | within 1% (desktop s8; Checkpoint 3, Table 7b) |
| PC | clang instead of gcc | 0.78× (float) and 0.84× (fx16) |
| PC | early abandoning and PCA pruning with OpenMP at 6 threads | 0.85× and 0.80× (they help serially: 1.40× and 3.96×); no EA chunk size from 8 to 40 features helps the vectorised fast-math loop (laptop) |
| PC | fixed point against float with fast-math and OpenMP | fx16 takes 1.71× the float time: its squares need 64-bit lanes (4 per AVX2 instruction against 8 floats) |
| PC (laptop) | squaring the absolute difference as unsigned 32 × 32 → 64 bits in fx16 | same instructions: GCC already uses `vpmuldq`; dropped |
| PC | the previous query's neighbours as a seed (`KNN_SEED`) | 1.03× on the blocked layout and 1.12× with PCA pruning, but both stay slower than the sorted scan with float bounds, which already starts near the answer (s9 timing) |
| PC (laptop) | query blocking in the 32-bit formats | no gain (64-bit products) |
| PC and ARM | query blocking with 16 queries, and `KNN_QB_NOUNROLL` | on the ARM and the laptop, 16 queries were 3× slower until GCC's full unrolling was disabled. On the desktop, 16 queries take 1.7× the time of 64 with or without it, and at 64 queries it is 0.81× (s9 timing) |
| ARM | `-Os` | 3.0× slower for fixed point |
| ARM | `-fprefetch-loop-arrays` | no change |
| ARM | `-flto` and L2 prefetch on the blocked float code | no gain (4.418 s against 4.373 s) |
| ARM | early abandoning on top of PCA pruning | no gain (2.417 s against 2.384 s) |
| ARM | NEON intrinsics with one accumulator | slower than GCC's own code (212 against 186 cycles per point) |
| ARM | fx16 mode 1 and the 32-bit formats | slower than mode 0 (saturation; 64-bit arithmetic on a 32-bit core) |
| FPGA | `knn_v0` (literal port) | 3.6× slower than its HLS estimate and slower than the ARM |
| FPGA | 32-bit kernel | no faster than float (same bytes); misses 100 MHz unless the multiplier is pipelined |
| FPGA | `knn_v3` with 48 queries per pass, used one query per start | no gain over `knn_v2` (2.617 s) |
| FPGA | squares in LUTs (56 and 64 queries per pass) at 100 MHz | miss timing (Fmax ≈ 95 MHz); at 90.9 MHz, 64 queries per pass do improve the batch (47.5 ms) |
| FPGA (HLS) | the adder tree once the point loop is pipelined; fusing the selection without pipelining the point loop | same II (22); the fused but unpipelined loop needs 13× the cycles of V1 (HLS estimate, Checkpoint 2, Table 3b) |
| ARM + FPGA | `knn_v1` + both cores with PCA | only 1.20× the two cores alone |

## 8. Possible Extensions Not Evaluated

Experiments that were run and gave no gain are listed in Section 7. The extensions below were not run, each for the reason given:

| Extension | Expected effect | Why it was not done |
|---|---|---|
| Keep the exact 10-bit decimal training set on chip: 3.17 Mbit, 61% of the BRAM (Checkpoint 3, Section 10) | about 4× `knn_v3` in strict streaming (derived), since the HP port would no longer limit it | Time: it needs a new kernel with the training set spread over about 85 BRAM36. The 16-bit set does not fit (98% of the BRAM) |
| A top-K network for K = 5 and 20, and the 90 PAMAP2 features, on the FPGA | the FPGA rows of the goals table for the other cases | Scope: the assignment fixes WISDM, K = 3 for the FPGA (Note 2). The ARM-only rows cover the other cases |
| Pipeline the long paths of t16q64l16: the 64-way query broadcast (limits 90.9 MHz) and the LUT squares (failed at 100 MHz) | back to 100 MHz: about 41.6 ms of kernel time instead of 45.8 ms (derived) | Time: each change needs a new place and route of a 90%-full device |
| `knn_v3` with both A9 cores sharing the batch | at most 3.7% (derived from the measured rates), about 1.8% in practice | Too small to be worth building |
| Kernel interrupt, so the A9 can sleep in WFI while it waits | power only, no time gain | Needs a block-design change, and the power effect could not be measured on the remote board |
| Measure the board power at the J21 shunt | measured energy instead of Vivado's estimate | Hardware access: it needs a meter on the board, on site, and the board was only reachable remotely |
| Linux on the board (OpenMP on both cores, the kernel from user space) | an easier dual-core version | Infrastructure: the scripts are in `fpga/linux/`, but the lab machine has no PetaLinux and too little disk to build it |
| On the PC: huge pages, and the GPU (GTX 1070) | fewer TLB misses (small: the training set is 1.3 MB); GPU offload | Time. The GPU is outside the course's CPU + FPGA focus |

## 9. Repository and Reproducibility

All code, scripts, raw results and logs behind this report are in the repository **https://github.com/Fiunte/har-knn-che** (branch `main`). Its `README.md` explains the layout and how to rebuild each version.

**Paths in this report.** A path that starts with `src/`, `scripts/`, `configs/`, `results/` or `bin/` is relative to `JACABenchSuite/sources/har-knn/knn-ver1.0a/`. Every other path is relative to the repository root.

| Folder | Content |
|---|---|
| `report/` | this report: the markdown sources (`final_report.md`, `checkpoint1.md`–`checkpoint3.md`), figures (`media/`) and the PDF builder (`make_final.py`) |
| `JACABenchSuite/sources/har-knn/knn-ver1.0a/` | the C code for the CPU (Checkpoints 1 and 3). `src/` holds the original code plus every transformation as a compile-time switch (`knn.c`, `knn_fx.c`, `knn_blk.h`, `knn_pca.h`). `bin/*.cmd` records the exact compile command of every binary measured. `scripts/` and `configs/` hold the power sessions and timing sweeps, and `results/` their raw logs, HWiNFO traces and summaries |
| `JACABenchSuite/sources/har-knn/scenario-*/` | the WISDM and PAMAP2 data sets of the JACA Benchmark Suite. They are not in the repository (about 1 GB, provided by the course): copy the suite's `scenario-wisdm/` and `scenario-pamap2/` folders here to build |
| `fpga/` | the ZedBoard work (Checkpoints 2 and 3): HLS kernels and testbenches (`hls/`), bare-metal ARM apps (`arm/`), the scripted Vivado and board flow (`scripts/`), a step-by-step guide (`README.md`), and every HLS and Vivado report and board UART log (`artifacts/`, indexed in `artifacts/runs/README.md`) |
| `cp3/` | Checkpoint 3 analysis: fixed-point accuracy sweep, data ranges, exactness sweeps, the goals-table and energy scripts (`scripts/analysis/`), reference checksums (`results/s9_reference.txt`) |
| `third_party/hls_ap_types/` | the AMD/Xilinx `ap_int`/`ap_fixed` headers (Apache-2.0), to compile the HLS testbenches with plain g++ |

To reproduce:
- **CPU builds:** `make comp NAME=<name> SCENARIO=<wisdm|pamap2> K=<3|5|20> DT=<1..4> READ=2 OPT="<flags>" OMP=<0|1> DEFS="<-D...>"` (Part I, Section 6). Every binary prints its class checksum.
- **Power sessions and timing sweeps on the desktop:** `docs/DESKTOP_RUNBOOK.md` and the `scripts/` named in each table.
- **Exactness sweeps on the laptop:** `cp3/scripts/analysis/s9_exact*.sh`.
- **FPGA and board:** `fpga/README.md`, the `fpga/scripts/` queues and `fpga/artifacts/runs/README.md`.
- **Tables of this overview:** `cp3/scripts/analysis/{goals_table,energy_estimate,arm_study_table}.py`.
- **This PDF:** `python3 report/make_final.py`.
