# Project Report: Checkpoint 3

**Course:** Efficient Heterogeneous Computing (M.EIC033), M.Sc. in Informatics and Computing Engineering, FEUP, 2026/27  
**Project:** HAR-kNN (JACA Benchmark Suite): fixed-point versions on the CPU and on the ZedBoard FPGA  
**Authors:** Luís Pedro Neto Fiunte (up202208819)

> **Conventions.**
> - **Q*I*.*F*:** a W-bit two's-complement number with *F* fraction bits and *I* = W − F integer bits, **sign included**. This is the convention of `ap_fixed<W,I>`. For example, Q3.13 covers [−4, 4) with a step of 2^−13.
> - **Diff:** the number of test instances whose class differs from the float version of the same scenario and K.
> - **Pass:** one classification of the whole test set (streaming, one query after the other, as the original program does).

## Summary

* **What was asked.** The professor changed Step 3 to fixed point (guidance for Checkpoint 3):
  - 32-bit and 16-bit versions;
  - a search for C/C++ libraries;
  - conversion of the training and test data, and fixed-point arithmetic;
  - accuracy on WISDM and PAMAP2;
  - CPU performance;
  - FPGA performance and resources for at least one format;
  - experiments on the position of the binary point for each format.
* **Libraries (Section 3).**
  - Six options were compared.
  - The FPGA kernel uses the AMD/Xilinx `ap_int`/`ap_fixed` types, the native HLS types.
  - The CPU versions use plain C integers with shifts. They do exactly the same arithmetic, so the ARM code can check the kernel bit by bit.
  - CMSIS-DSP `q15`/`q31` (range [−1, 1)) and libfixmath (Q16.16 only) cannot cover the formats and ranges needed. GCC `_Fract` is not supported on x86-64.
* **Two arithmetic modes (Section 5):**
  - **mode 0:** only the data are W-bit; the products are exact and the accumulator is wide;
  - **mode 1:** every operation is done in the W-bit format, with saturation.
* **Binary-point experiments (Section 6).**
  - Sweep: 16-bit F = 2..15 and 32-bit F = 2..30, both modes, both scenarios, K = 3/5/20. That is 516 fixed-point runs (plus 12 float/double references), each on the full original test set.
  - **16-bit Q3.13 (mode 0) and 32-bit Q8.24 (both modes) give exactly the float classes in all six cases.** The accuracy is therefore unchanged: WISDM 74.99/75.91/75.66 %, PAMAP2 76.59/78.57/78.47 % for K = 3/5/20.
  - 16-bit mode 1 is best at Q4.12. It matches float on PAMAP2 but differs in 2–10 instances on WISDM, with equal or slightly higher accuracy.
* **Exactness.** The project slides require the kNN to stay exact ("it must be maintained exact!"), with similar accuracy. Q3.13 (16-bit, mode 0) and Q8.24 (32-bit) keep exactly the classes of the original program in every scenario and K tested, so they meet that requirement. Q4.12 (16-bit, mode 1) does not: it differs from float in 2–10 WISDM instances, with similar accuracy.
* **Data conversion.** The training set is converted once when the program starts. This is equivalent to embedding it already in fixed point, since `READ=2` data are static. The test instances are converted in the timed streaming loop.
* **CPU performance on x86 (Section 7, desktop i7-7700K).**
  - **At `-O3 -march=native`, 16-bit fixed point is 2.0× faster than float with the same flags, with half the energy per pass.** The integer sum is vectorised; the float sum is not, without fast-math.
  - **With the CP1 fast-math OpenMP flags, float wins** (0.0357 against 0.0609 s per pass on 6 threads). Float uses 8 FMA lanes; fixed point needs 64-bit lanes for the squares. In all six scenario × K cases, the best fixed-point streaming version takes 1.4–1.5× the time of the best float one (Table 7c).
  - **The best streaming x86 version is float in a blocked layout** (one SIMD lane per training point) with PCA block pruning and a sorted scan. It gives 143,681 inferences/s on 6 threads (1.63× the CP1 best) and 2.62 inferences/mJ on one thread (2.2×), measured in session s9.
  - **Intel Advisor rooflines (Figures 6-8)** place this loop above the DRAM roof and close to the L3 roof (84% on 6 threads): the 1.3 MB training set stays in the 8 MB L3. They also explain why 6 threads give only 1.14× over one: the 6-thread run does 1.40× the arithmetic, because PCA pruning skips fewer blocks when each thread scans its own chunk.
  - Float with query blocking (64 queries per pass, a batch method) on 6 threads is 2.94× faster than the CP1 best, with 2.85 inferences/mJ.
* **FPGA (Section 8).**
  - `knn_v2`: 16-bit Q3.13, mode 0. Four features fit in one 64-bit beat, so a training row takes 11 beats instead of 22 and the compute loop runs at II = 11 instead of 22.
  - Prediction: about 81.2 k cycles per query and 2.57 s per pass at 100 MHz, against 5.14 s for the float kernel `knn_v1` of Checkpoint 2.
  - Measured on the board: 81.3 k cycles per query, 2.59 s per pass (4.48× the ARM float code, 3.60× the ARM fixed-point code), Fmax ≈ 119 MHz, 43 DSP, 4344 LUT; 2.34 s at 111 MHz.
  - `knn_v3` (Section 8.4): one 64-bit word per cycle, up to 48 queries per pass, exact 10-bit decimal training rows, two HP ports.
    - **Batch: 54.6 ms of kernel time for the test set** (47× `knn_v2`, 209 DSP); 56.3 ms in total once the ARM converts with `vcvtr` and packs the next chunk while the kernel runs.
    - Strict streaming (one query per start): 0.956 s (2.71× `knn_v2`, 20 DSP).
    - Squaring 16 of the queries in LUTs allows 64 queries per pass. That misses 100 MHz but meets 90.9 MHz, where the batch takes **47.5 ms in total** (45.8 ms kernel), 1.19× faster than t16q48. This is the fastest FPGA result.
    - At 90.9 MHz the clock is limited by wires, not arithmetic (Vivado, Figure 18): the worst paths are one output of the query FIFO driving the buffers of all 64 lanes across the nearly full chip, with no logic and 77% of the delay in routing.
  - 32-bit kernel (Section 8.5): reads as many bytes as float, so it cannot be faster than `knn_v1`. The first build missed 100 MHz (Fmax ≈ 67 MHz); with the multiplier pipelined it meets it (Fmax ≈ 110 MHz, 8 DSP, 6106 LUT).
  - Every kernel gives exactly the float classes.
* **ARM (Section 9).** The ARM code also improved a lot:
  - one A9 core takes 4.37 s with a blocked NEON layout and early abandoning, and 2.38 s with PCA pruning (float bound);
  - two cores take 1.30 s with PCA pruning, and 2.40 s in fixed point with early abandoning.
  - Against that software, only `knn_v3` is a clear accelerator: 1.34× in streaming (one query per start, against the 2-core PCA batch), 17× in batch.
  - The FPGA plus both cores sharing the batch takes 1.08 s (`knn_v1`, cores with PCA).
* **Energy (estimate, Section 9.3):** using Vivado's chip power estimate:
  - 0.16 inferences/mJ for the ARM with the original float code;
  - 1.45 for two cores with PCA pruning;
  - 1.88 for `knn_v3` in streaming;
  - 29.5 for `knn_v3` t16q48 in batch (with the faster host code), and 34.5 for t16q64l16 at 90.9 MHz.

---

## 1. Requirements and Where They Are Answered

| Professor's item (guidance for Checkpoint 3) | Section |
|---|---|
| Fixed-point versions with 32 and 16 bits | 5 |
| Look for C/C++ libraries | 3 |
| Convert the training and test data, use the fixed-point operations | 4, 5 |
| Accuracy on WISDM and PAMAP2 | 6 |
| CPU performance | 7 |
| At least one format on the FPGA: performance and resources | 8 (16-bit: `knn_v2`, `knn_v3`; 32-bit: 8.5), 9 |
| Binary-point position experiments for each format | 6, Appendix A |

The assignment's Step 3 items are answered in these sections:
- 3.1 (versions): Section 5.3.
- 3.2 (analysis and extensions): Sections 6, 7 and 10.
- 3.3 (CPU vs CPU + FPGA): Section 9.

As in Checkpoint 2, the FPGA work uses the scenario of assignment Note 2 (WISDM, K = 3), with 7383 training and 3163 test instances. That note explains why these are the data files' counts and not the 4336/1082 printed in the assignment table.

## 2. Experimental Setup

| | Use | Details |
|---|---|---|
| Desktop PC | x86 timing and power (as in Checkpoint 1) | Intel Core i7-7700K (not overclocked), Windows 10 + WSL2, gcc 15.2, HWiNFO logging at 100 ms; fans fixed at maximum in every session |
| ZedBoard (lab machine `micro-03`) | ARM timing, FPGA kernel | xc7z020clg484-1, Cortex-A9 at 666.7 MHz, PL at 100 MHz, Vitis HLS / Vivado 2025.1. Same harness as Checkpoint 2 (`fpga/arm/main_arm.c`, mode `-DKNN_KERNEL_V2=1`) |
| Laptop | Accuracy sweep only | Intel Core i7-4720HQ, Ubuntu 22.04, gcc 11.4. The classes do not depend on the machine: integer arithmetic, and float data loaded with the same code. **No time from the laptop is reported.** |

Every version here is built **without the square root** (`USE_SQRT=0`): the ranking only needs the squared distance. This matches the professor's HLS defines and the Checkpoint 2 kernel. Without the square root the float and double classes are identical in all six cases (WISDM and PAMAP2, K = 3/5/20).

## 3. Fixed-Point Libraries

kNN needs only a few fixed-point operations:
- conversion from float, with rounding and saturation;
- subtraction, multiplication and accumulation;
- comparison.

There is no division and no square root. The options were checked in their repositories on 2026-12-11; the full table is in `cp3/LIBRARIES.md`.

| Option | Formats / binary point | Overflow | FPGA (HLS) | Decision |
|---|---|---|---|---|
| AMD/Xilinx `ap_fixed<W,I,Q,O>` / `ap_int<W>` (Apache-2.0, header-only C++) | any W and I | wrap (default) or saturate | native | **FPGA kernel** and its C simulation (vendored in `third_party/hls_ap_types`) |
| fpm (MIT, C++11) | `fixed<int16_t,int32_t,F>`, `fixed<int32_t,int64_t,F>` | wraps, no saturation | no | not used: the CPU code is C, and fpm has no saturation |
| libfixmath (MIT, C99) | Q16.16 only | saturating `fix16_s*` | no | rejected: one point of the 32-bit sweep, and no 16-bit type |
| CNL (Boost, C++20) | any (`scaled_integer`) | composable | no | too heavy for bare-metal C |
| Arm CMSIS-DSP `q15_t`/`q31_t` (Apache-2.0) | Q1.15 / Q1.31 (range [−1, 1)) | saturating | no | rejected: test values reach 1.50, so a pre-scale equal to our F = 14 or 30 would be needed |
| GCC `_Fract`/`_Accum` (ISO TR 18037) | target-defined | `_Sat` | no | not supported on x86-64 (gcc 11.4: *"fixed-point types not supported for this target"*) |
| **Plain integers + shifts** (`knn-ver1.0a/src/knn_fx.c`) | int16/int32 storage, any F (compile time `-DFX_FRAC` or run time `FX_FRAC=`) | our choice per mode | same arithmetic as `ap_int` | **CPU versions** (x86 and ARM) |

Using plain integers on the CPU and `ap_int` in the kernel gives the same results bit for bit. On the board, the ARM fixed-point code is therefore the exact reference for the kernel, just as the float ARM code was for `knn_v1`.

## 4. Number Format and Data Ranges

**Conversion.**
- The program loads the data and min-max normalises the test instances in float, exactly as the original code does.
- Each value is then converted with q = sat_W(rint(x · 2^F)): round to nearest even, then saturate to the W-bit range.
- The training set is converted once, outside the timed passes, because it is the model. Each query is converted inside the streaming loop, so its conversion cost is timed.

**Ranges** (`cp3/scripts/data_ranges.py` → `cp3/results/data_ranges.md`):

| | WISDM | PAMAP2 |
|---|---|---|
| Training / test instances, features | 7383 / 3163, 43 | 6186 / 1008, 90 |
| Training values (stored normalised, 3 decimals) | [0, 1], step 0.001 ≈ 2^−10 | [0, 1], step 0.001 |
| Test values after normalisation | [−0.0745, 1.3601], 0.054 % outside [0, 1] | [−0.4828, 1.4951], 0.076 % outside [0, 1] |
| Integer bits for the data (sign included) | 2, so F ≤ 14 (16-bit) and F ≤ 30 (32-bit) | 2 |
| Squared distance to the 3rd nearest: median / max | 0.196 / 3.07 | 1.43 / 6.05 |
| Largest squared distance of any pair | 10.2 | 26.6 |
| Gap between the 3rd and 4th nearest: median; queries with gap < 2^−8 | 0.0061; 36.8 % | 0.0256; 16.0 % |

Consequences:
- The data need 2 integer bits.
- A format whose distances are also W-bit (mode 1) needs about 3 integer bits on WISDM and 4 on PAMAP2, so that the distances that decide the 3rd neighbour are not saturated. Larger distances may saturate without changing any decision.
- The small gaps between neighbours make the K-th neighbour sensitive to rounding, especially on WISDM.

## 5. Fixed-Point kNN

### 5.1 Arithmetic modes

For each training point, the distance is the sum over the features of (q_j − t_j)².

| | Mode 0: "wide accumulator" | Mode 1: "all operations in W bits" |
|---|---|---|
| Difference | exact (W + 1 bits) | saturated to W bits |
| Square | exact (2W bits) | (d²) >> F, saturated to W bits (a Q*I*.*F* number again) |
| Sum | exact: 64-bit accumulator. For 32-bit data it saturates at 2^64 − 1, which never happens with these data | saturated to the W-bit maximum |
| Distance stored and compared | 64-bit | W-bit |
| Precision lost | only in the conversion of the data | conversion + truncation of each square + saturation |
| Hardware cost per feature | (W+1)×(W+1) multiplier, wide adder tree | W×W multiplier, W-bit adder tree |

In mode 0, F only changes the conversion: the distance is exactly 2^(2F) times the squared distance of the quantised data. The datapath of the kernel is therefore independent of F. The same bitstream serves every binary-point position, because the ARM does the conversion.

**Fast form of mode 1 on the CPU.** All the terms are ≥ 0. A running saturating sum, acc = min(MAX, acc + p), therefore equals min(MAX, Σ p): once it reaches MAX it stays there. The CPU code adds the capped terms in a wide integer and saturates once at the end. This gives the same distances and lets gcc vectorise the loop. The per-operation form, which also counts the saturations, is kept in the `FX_STATS=1` builds used by the sweep. The two forms give identical classes for every F of the sweep, on both scenarios and both widths.

### 5.2 Selection and vote

The selection and the vote are those of the original code:
- **Selection:** sort the first K, then insert with a strict `<`, so the lower index wins ties.
- **Vote:** `plurality_voting_3` / `plurality_voting`, with the same tie rules.
- **K = 3 copy quirk:** the original `select_3_nearest` copies the winners into slots 0..2 of the same array, in place. A winner that is training point 0 or 1 is read after its slot was overwritten. This is reproduced, as in the Checkpoint 2 kernels.

So any difference from float comes only from the arithmetic.

### 5.3 Versions evaluated (assignment item 3.1)

| Version | Where | Build | Format | Role |
|---|---|---|---|---|
| double, float | x86, ARM | `DT=1`, `DT=2` | — | references (float = original program without sqrt) |
| fx16-m0 | x86, ARM | `DT=4 FX_MODE=0 FX_FRAC=13` | Q3.13, mode 0 | best 16-bit: exact classes |
| fx16-m1 | x86 | `DT=4 FX_MODE=1 FX_FRAC=12` | Q4.12, mode 1 | 16-bit "all operations in 16 bits" |
| fx32-m0 | x86 | `DT=3 FX_MODE=0 FX_FRAC=24` | Q8.24, mode 0 | 32-bit: exact classes |
| fx32-m1 | x86 | `DT=3 FX_MODE=1 FX_FRAC=24` | Q8.24, mode 1 | 32-bit "all operations in 32 bits" |
| `knn_v2` | FPGA | `fpga/hls/knn_v2.cpp`, `KNN_FXW=16 KNN_FX_MODE=0` | Q3.13, mode 0 | the FPGA format (Section 8) |

The fixed-point code is part of the project's build: `DT=3` (32-bit) and `DT=4` (16-bit) in `params.h`, with `knn_fx.c/h`. `main.c` prints the format, the conversion time and the number of saturated values.

## 6. Binary-Point Experiments and Accuracy

**Sweep design** (`cp3/scripts/fx_accuracy_sweep.py`):
- 2 scenarios × K = 3/5/20 × {16-bit, 32-bit} × {mode 0, mode 1} × every F from 2 to W − 1;
- each run classifies the whole original test set;
- the classes are compared with the float and double builds.

Results: `cp3/results/fx_accuracy.csv`; summary in `cp3/results/fx_accuracy_summary.md`; every point in Appendix A.

![Figure 1: Accuracy vs binary-point position for the four fixed-point variants, WISDM and PAMAP2, K = 3/5/20 (16-bit: F = 2 to 15; 32-bit: F = 2 to 30). Dotted line: float. Thick lines are 32-bit and thin lines 16-bit; where both give the same classes the lines overlap. Each y axis spans 12 points below float to 3 above, so the lowest mode 1 points (small F, and the largest F, where mode 1 saturates) leave the panel.](media/cp3_fx_accuracy.png)

**Table 1: Format chosen per variant.** The criterion is the fewest diff over the 6 cases; among equals, the most integer bits.

| Variant | Chosen | 0-diff range of F (all 6 cases) | Diff at the chosen F: WISDM K=3/5/20, PAMAP2 K=3/5/20 | Saturations |
|---|---|---|---|---|
| 16-bit, mode 0 | **Q3.13** | 13 only | 0 0 0, 0 0 0 | none |
| 16-bit, mode 1 | **Q4.12** | none (WISDM never reaches 0) | 10 2 4, 0 0 0 | 0.6 % of PAMAP2 distance operations (harmless) |
| 32-bit, mode 0 | **Q8.24** | 13, 15..30 | 0 0 0, 0 0 0 | none |
| 32-bit, mode 1 | **Q8.24** | 18..28 | 0 0 0, 0 0 0 | none |

At the chosen formats, the accuracy equals float to the last instance, except 16-bit mode 1 on WISDM: 75.02 / 75.94 / 75.66 % against 74.99 / 75.91 / 75.66 %.

Observations:
1. **Too few fraction bits (small F).**
   - Quantisation merges distances that differ by less than the step, and the tie rules then decide.
   - The accuracy falls only slowly. At F = 2 (step 0.25!), mode 0 still reaches 70.6–73.2 % on WISDM and 76.2–77.6 % on PAMAP2.
   - The classes, however, change a lot: 620 diff on WISDM K=3.
   - Between F = 4 and 8, some points are even slightly *above* float (WISDM K=3, F = 4: 75.43 %). This is noise from the near-ties, not a better classifier.
2. **Too few integer bits (large F) only matter when the distance itself is W-bit (mode 1).**
   - With 16-bit mode 1 at F = 14 (Q2.14), every distance saturates at 2, below the 3rd-nearest distances of PAMAP2 (median 1.43, max 6.05). The accuracy collapses to 72.6 / 71.2 / 63.6 % at F = 14 and 31.4 / 22.7 / 18.5 % at F = 15.
   - The same happens to 32-bit mode 1 at F = 30 (Q2.30) on PAMAP2: 72.6 / 71.2 / 63.4 %, with a first small drop at F = 29.
   - WISDM's distances are smaller, so it degrades later and less.
   - This matches the range analysis: mode 1 needs I ≥ 3 (WISDM) and I ≥ 4 (PAMAP2).
3. **Mode 0 is insensitive to the integer bits as long as the data fit.**
   - 16-bit and 32-bit mode 0 give exactly the same classes for F ≤ 14 (Figure 1: the lines overlap), because only the conversion rounds.
   - At F = 15 (Q1.15), WISDM's test values above 1 saturate, yet still give 0 diff; PAMAP2 gets 1 diff.
4. **0 diff is not monotonic in F.** For example, 16-bit mode 0 on WISDM K=3 has 0 diff at F = 13 and 15 but 1 at F = 14. When the 3rd and 4th neighbours are within rounding of each other, the class depends on how each F rounds those few queries. The criterion therefore counts diff over all six cases, not one.
5. **16-bit mode 1 cannot be exact on WISDM.**
   - With I ≥ 3 there are at most 13 fraction bits.
   - Truncating each square to 2^−13 loses up to 43 × 2^−13 ≈ 0.005 per distance, comparable to WISDM's median 3rd/4th gap (0.0061).
   - Mode 0 keeps the products exact and avoids this. It is the format chosen for the FPGA.

## 7. CPU Performance (x86)

Desktop sessions (`docs/DESKTOP_RUNBOOK.md` parts 3 and 4; the desktop is the CP1 machine, i7-7700K):
- **s7 (power):** WISDM, K = 3, serial, `-O2` and `-O3 -march=native`; double, float and the four fixed-point versions. Time, average power, energy, inferences/mJ, average clock.
- **Timing (`time_fx.sh`):** WISDM and PAMAP2, K = 3/5/20, every format, with `-O2`, `-O3 -march=native` and the CP1 OpenMP flags at 6 threads; for K = 3 also the fused serial loop, early abandoning, query blocking and PCA pruning (serial and OpenMP). 10 separate executions each (median).
- **Timing (`time_s9.sh`, session s9):** the code transformations of Section 7.1, every scenario and K, float and double, with fixed point where they apply.
- **gprof:** top-5 hotspots of every new version (runbook 3c and 4c).

### 7.1 Code transformations (all exact)

Every transformation is a compile-time switch whose default leaves the earlier builds bit-identical. It must give exactly the classes of the `-O2` build of the same scenario, K and data type, checked by checksum. Exactness on the laptop (one pass per build; `cp3/scripts/analysis/s9_exact*.sh`, results in `cp3/results/s9_exact*_laptop.txt`): 160 + 42 + 120 + 72 + 84 + 56 + 84 (blocks of 16) = 618 builds over WISDM/PAMAP2 × K = 3/5/20 × float/double (fixed point: every format), serial and OpenMP at 1, 4 and 8 threads, all OK.

How each stays exact:
- An ascending scan with strict `<` keeps the lowest index on ties, as the original selection does.
- Lists from different parts of the training set merge in (distance, index) order.
- Any other scan order uses `<=` plus (distance, index) insertion.
- The K = 3 in-place copy quirk of the original is kept.

| Switch | What it does | Why it is exact |
|---|---|---|
| `KNN_EA=E` (float), `FX_EA=E` + `FX_ORDER=1` (fixed) | **Early abandoning:** stop a distance after a multiple of E features once the partial sum reaches the current K-th distance; fixed point sums the features in decreasing-variance order | every term is ≥ 0 and rounding is monotone, so no abandoned point could have entered |
| `KNN_QB=B` | **Query blocking** (batch): B queries per pass over the training set, one SIMD lane per query; fixed point in every format (16-bit mode 0 in double lanes, mode 1 in int32 lanes, 32-bit in 64-bit lanes with exact products) | each lane computes the serial distance; ascending scan |
| `KNN_PCA=r` (+ `KNN_PCA2`) | **PCA pruning:** a lower bound of the distance from the first r principal components (Bessel's inequality) skips a point when it already exceeds the K-th distance | margins (relative 1e-4, absolute 1e-12) cover the double rounding of the projections |
| `KNN_BLK=B` (float/double), `FX_BLK=B` (fx16 mode 0) | **Blocked training set** (CP1 §4 #6): feature-major blocks of B training points, one SIMD lane per training point, streaming; with early abandoning per block | each lane computes the serial distance; ascending scan |
| `KNN_BLK` + `KNN_PCA` [+ `KNN_BLK_SORT=1`] | **PCA per block**, optionally with the training set **sorted by its first principal component** and scanned outwards from the query; the scan stops when the gap on the first component alone exceeds the K-th distance; OpenMP threads share their K-th distances | the same bounds and margins; (distance, index) insertion |
| `KNN_PCA_F32=1` | the block bounds in **float lanes** (8 per AVX2 vector instead of 4) | a rigorous rounding margin: a lane is pruned only if (√thr′ + E)²(1 + 10⁻⁵) < the float bound, E = √r · 2⁻²³ (max\|pq\| + max\|px\|) |
| `KNN_SEED=1` | the previous query's K neighbours give an upper bound of the next K-th distance (consecutive HAR windows are similar) | they are K real points; margin 1e-4 for the block rounding |
| `KNN_OMP_STRICT=1` | OpenMP K = 3 scan with a plain `<` (CP1 §4 #1, #2) | each thread scans an ascending contiguous range; (distance, index) merge |
| `KNN_PERSIST=1/2` | one parallel region for the whole test set (CP1 §4 #4) | same scan and merge per query |
| `KNN_FUSED_K=1`, general-K EA / PCA / QB / blocked | the K = 3 transformations for K = 5 and 20 | (distance, index) lists of size K |
| `KNN_QB_NOUNROLL=1`, rolled lane loops at B ≤ 16 | GCC fully unrolls loops of ≤ 16 iterations before the loop vectoriser, which then vectorised the feature loop with strided accesses: query blocking with 16 queries and blocks of 16 were 3× slower than with 32 | no change to the arithmetic |

### 7.2 Results

**Power sessions s7 and s8** (desktop i7-7700K, 4.40 GHz in every run, no throttling; WISDM, K = 3, 3163 queries; 3 rounds of about 20 s per configuration, median; the method of Checkpoint 1). Every run printed the CP1 checksum, except 16-bit mode 1, which printed its own (`7A35EEC8FC66DE82`, 790 wrong). Files: `results/power/s7`, `results/power/s8`.

**Table 7a: fixed point vs float and double (session s7)**

| Version | Flags | Time per pass (s) | vs float `-O2` | Power (W) | Energy per pass (J) | inferences/mJ | Accuracy |
|---|---|---|---|---|---|---|---|
| double | `-O2` | 0.638 | 0.82× | 42.7 | 27.3 | 0.12 | 74.99 % |
| float | `-O2` | 0.526 | 1.00× | 40.3 | 21.3 | 0.15 | 74.99 % |
| fx16-m0 Q3.13 | `-O2` | 0.589 | 0.89× | 40.9 | 24.1 | 0.13 | 74.99 % |
| fx16-m1 Q4.12 | `-O2` | 0.718 | 0.73× | 39.2 | 28.2 | 0.11 | 75.02 % |
| fx32-m0 Q8.24 | `-O2` | 0.682 | 0.77× | 41.3 | 28.1 | 0.11 | 74.99 % |
| fx32-m1 Q8.24 | `-O2` | 1.213 | 0.43× | 41.1 | 49.9 | 0.06 | 74.99 % |
| float | `-O3 -march=native` | 0.472 | 1.11× | 41.6 | 19.6 | 0.16 | 74.99 % |
| fx16-m0 | `-O3 -march=native` | **0.234** | **2.25×** | 42.8 | **10.0** | **0.32** | 74.99 % |
| fx16-m1 | `-O3 -march=native` | 0.292 | 1.80× | 43.0 | 12.6 | 0.25 | 75.02 % |
| float | CP1 best, OpenMP 6 threads | **0.0357** | **14.75×** | 74.4 | **2.65** | **1.19** | 74.99 % |
| fx16-m0 | CP1 best, OpenMP 6 threads | 0.0609 | 8.64× | 68.5 | 4.19 | 0.76 | 74.99 % |
| fx16-m1 | CP1 best, OpenMP 6 threads | 0.0685 | 7.69× | 69.5 | 4.77 | 0.66 | 75.02 % |

![Figure 2: Session s7 (Table 7a): time per pass and energy efficiency of each number format on the PC (WISDM, K = 3; both axes log scale). At -O3 -march=native the 16-bit format is 2.0 times faster than float and twice as efficient; with the Checkpoint 1 OpenMP code float is faster again (0.0357 s against 0.0609 s).](media/fig_cp3_x86_formats.svg){width=100%}

"CP1 best" = `-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math -fopenmp`, `FIXED_NF`.

Fixed point wins on x86 only when float cannot be vectorised:
- **At `-O2` it does not help.**
  - fx16-m0 is 11% slower than float.
  - Mode 1 and 32-bit are slower still. 32-bit mode 1 saturates every 64-bit operation, so it takes 2.3× the float time.
  - gprof (`results/gprof_fx*.txt`, `-O2 -pg -fno-inline`, 20 passes): the distance `fx_dist` takes 93.6% (fx16-m0), 95.5% (fx16-m1) and 94.0% (fx32-m0) of the time, with 467,055,963 calls (63,261 classifications × 7383 training points). The conversion (`fx_from`, `fx_convert`) is below 0.1%.
- **At `-O3 -march=native`, fx16-m0 is 2.0× faster than float with the same flags, with half the energy per pass.**
  - Integer addition is associative, so GCC vectorises the integer sum of squares with AVX2: `vpmovsxwd`, `vpmuldq` (32 × 32 → 64-bit products) and 64-bit adds, 4 lanes per instruction.
  - Without the fast-math flags, GCC keeps the float sum in source order and does not vectorise it (as in Checkpoint 1).
- **With the CP1 fast-math flags, float vectorises too and wins.**
  - float uses 8 FMA lanes. Fixed point still uses 4 lanes of 64 bits: the square of a 17-bit difference does not fit in a 16-bit multiply (`vpmaddwd`). So fx16-m0 takes 1.71× the float time on 6 threads.
  - A version that squares `|d|` as unsigned 32 × 32 → 64 gave the same instructions (GCC already uses `vpmuldq`), so it was dropped.
  - Fixed point draws about 6 W less (68.5 vs 74.4 W), but not enough to make up for the time.

**Table 7b: Section 7.1 transformations and other x86 ideas (session s8; baseline = the fused serial float loop `-O3 -march=native`, 0.432 s)**

| Configuration | Time per pass (s) | vs baseline | Power (W) | Energy per pass (J) | inferences/mJ |
|---|---|---|---|---|---|
| float fused serial (`KNN_FUSED_SERIAL`, `FIXED_NF`) | 0.432 | 1.00× | 41.1 | 17.7 | 0.18 |
| + early abandoning every 24 features | 0.307 | 1.40× | 41.1 | 12.6 | 0.25 |
| + JCC erratum alignment (`-Wa,-mbranches-within-32B-boundaries -falign-loops=32`) | 0.430 | 1.00× | 41.8 | 18.0 | 0.18 |
| + PGO (`-fprofile-use`) | 0.431 | 1.00× | 40.6 | 17.5 | 0.18 |
| clang instead of gcc | 0.551 | 0.78× | 39.5 | 21.8 | 0.15 |
| float, query blocking 64 (serial) | 0.0414 | 10.44× | 47.7 | 1.97 | 1.60 |
| float, PCA pruning (serial) | 0.109 | 3.96× | 42.1 | 4.57 | 0.69 |
| fx16-m0 (`FIXED_NF`) | 0.174 | 2.48× | 42.5 | 7.41 | 0.43 |
| fx16-m0 + EA 32 in variance order | 0.135 | 3.21× | 43.2 | 5.80 | 0.55 |
| fx16-m0 + EA 32: JCC / PGO / clang | 0.135 / 0.135 / 0.161 | 3.19× / 3.21× / 2.68× | 45.5 / 43.2 / 44.9 | 6.16 / 5.82 / 7.23 | 0.51 / 0.54 / 0.44 |
| fx16-m0, query blocking 32 (serial) | 0.0989 | 4.36× | 47.1 | 4.67 | 0.68 |
| fx16-m0, PCA pruning (serial) | 0.0893 | 4.83× | 43.0 | 3.83 | 0.83 |
| float OpenMP 6 threads (CP1 best) | 0.0355 | 12.15× | 74.8 | 2.66 | 1.19 |
| + `OMP_PROC_BIND=close OMP_PLACES=cores` / `OMP_WAIT_POLICY=active` | 0.0356 / 0.0357 | 12.13× / 12.10× | 74.9 / 74.7 | 2.67 / 2.67 | 1.19 / 1.19 |
| + EA 24 | 0.0420 | 10.27× | 74.7 | 3.14 | 1.01 |
| + PCA pruning | 0.0442 | 9.77× | 73.2 | 3.22 | 0.98 |
| **+ query blocking 64** | **0.0121** | **35.75×** | 91.7 | **1.11** | **2.85** |
| + query blocking 64, `OMP_PROC_BIND` | 0.0120 | 35.88× | 91.7 | 1.10 | 2.86 |
| + query blocking 64, 8 threads | 0.0131 | 32.98× | 90.1 | 1.18 | 2.68 |
| fx16-m0 OpenMP 6 threads | 0.0609 | 7.09× | 68.9 | 4.19 | 0.75 |
| + EA 32 in variance order (+ `OMP_PROC_BIND`) | 0.0500 (0.0498) | 8.63× (8.67×) | 68.8 | 3.44 | 0.92 |
| + query blocking 32 | 0.0268 | 16.10× | 83.9 | 2.25 | 1.41 |

![Figure 3: Session s8 (Table 7b): the Section 7.1 transformations and other x86 ideas, float and 16-bit fixed point, serial and OpenMP (WISDM, K = 3; both axes log scale). Squares are batch versions. Query blocking gives the largest gain in three of the four groups (for serial fx16, PCA pruning is slightly faster); JCC alignment, PGO, clang and the OpenMP binding settings change nothing or slow the code down.](media/fig_cp3_s8.svg){width=100%}

- **Query blocking is the x86 winner.** On 6 threads, float with 64 queries per pass is 2.94× faster than the CP1 best (0.0121 against 0.0355 s per pass, 262 k inferences/s). It draws 17 W more, but uses 2.4× less energy per pass (2.85 against 1.19 inferences/mJ).
  - Serial query blocking alone gives 10.4×, close to six threads of the plain loop (12.2×). Each training row loaded from cache serves 64 queries instead of one.
  - It is a batch method: it needs 64 queries before it answers any of them (Section 9).
- **Early abandoning and PCA help the serial loop but hurt with OpenMP** (EA 24: 1.40× serial, 0.85× on 6 threads; PCA 3.96× serial, 0.80× on 6 threads).
  - **EA chunk size (laptop, ratios of interleaved runs, 4 threads, all checksums OK; `cp3/results/ea_pca_omp_laptop.txt`):** chunks of 8, 16, 24, 32 and 40 features take 2.45×, 1.90×, 1.12×, 1.14× and 0.97× the time of no EA. So no chunk size helps; with one check at 40 features it only ties.
  - It is not a bandwidth effect: at 1 thread EA 24 is also 0.90× as fast. With fast-math, the 43-feature distance is a few 8-lane FMAs. Every check adds a horizontal sum of the vector accumulator and a branch, which costs about as much as the abandoned work. Without fast-math (the serial fused loop), the distance is scalar, so abandoning saves real work (1.40×).
  - **PCA with OpenMP** (laptop, same file): 1.10× faster than plain OpenMP at 1 thread, but 0.91× at 4 threads.
    - The OpenMP loop keeps the top 3 as a reduction variable, so each thread prunes with the 3rd distance of its own share of the training set. With more threads that share is smaller and the bound looser.
    - With fast-math the distance it saves is cheap anyway (1.10× at 1 thread, against 3.96× for the scalar serial loop).
    - The blocked OpenMP version of session s9 (`KNN_BLK` + PCA) publishes each thread's K-th distance so that all threads prune with the tightest one.
- **PGO, the JCC-erratum alignment, thread binding and active waiting change nothing** (within 1%, inside the 0.3–6.5% spread between rounds). The hot loop is one short vectorised block, and the threads already stay on their cores.
- **clang 0.78× / 0.84×.** It is slower than gcc on both the float and the fixed-point serial loops.
- **Fixed point never beats the best float version on x86.** With fast-math flags and vectorisation, the 16-bit format only saves memory: the arithmetic runs in 64-bit lanes. On the A9 and the FPGA it does pay (Sections 8–9).

The timing sweeps (`time_fx.sh` and `time_s9.sh`) cover every format on WISDM and PAMAP2 with K = 3/5/20: 540 configurations, 10 executions each, no power. Every execution gives the reference checksum of its scenario and K. 16-bit mode 1 is the exception: it has its own checksum on WISDM (1 class differs at K = 3) and is exact on PAMAP2. Session s9 measured the power of the new builds on WISDM with K = 3 and 20 (32 configurations of 29 binaries, 3 rounds, no throttling or power limit).

**Table 7c: fixed point against float on x86, every scenario and K (timing sweep, median of 10 executions; ratio = float time / format time with the same flags and code; above 1 = the format is faster)**

| Format, flags and code | WISDM K=3 | K=5 | K=20 | PAMAP2 K=3 | K=5 | K=20 |
|---|---|---|---|---|---|---|
| fx16 Q3.13, `-O2` | 0.89× | 1.17× | 1.36× | 1.24× | 1.16× | 1.26× |
| fx16 Q3.13, `-O3 -march=native` | 2.01× | 1.92× | 1.92× | 2.89× | 2.74× | 2.53× |
| fx16 Q4.12 mode 1, `-O3 -march=native` | 1.80× | 1.59× | 1.69× | 3.15× | 2.65× | 2.48× |
| fx32 Q8.24, `-O3 -march=native` | 0.76× | 0.90× | 1.12× | 0.99× | 1.07× | 1.18× |
| fx16 Q3.13, OpenMP 6 threads (CP1 flags) | 0.59× | 1.05× | 1.49× | 0.46× | 0.79× | 1.28× |
| fx16 Q3.13, blocked layout, serial | 0.52× | 0.52× | 0.58× | 0.50× | 0.46× | 0.50× |
| fx16 Q3.13, blocked + early abandoning, 6 threads | 0.77× | 0.75× | 0.76× | 0.70× | 0.68× | 0.67× |
| Best exact streaming version, float or double | 0.0203 s (float, omp6BLKSORTF) | 0.0230 s (float, omp6BLKSORTF) | 0.0326 s (float, omp6PERS2BLK) | 0.0114 s (float, omp8close) | 0.0123 s (float, omp6PERS2BLK) | 0.0152 s (float, omp6PERS2BLK) |
| Best exact streaming version in fixed point; ratio to the line above | 0.0304 s (omp6BLKEA); 0.67× | 0.0331 s (omp6BLKEA); 0.70× | 0.0469 s (omp6BLKEA); 0.69× | 0.0172 s (omp6BLKEA); 0.66× | 0.0185 s (omp6BLKEA); 0.66× | 0.0229 s (omp6BLKEA); 0.66× |

![Figure 4: Fixed point against float on the PC for every data set and K (Table 7c; timing sweep, medians of 10 executions): the time of the float version divided by the time of the fixed-point version with the same flags and code (log scale), so points right of the dashed line mean that fixed point is faster. 16-bit fixed point wins with the plain serial code at -O3 -march=native (1.6 to 3.2 times) and loses once the training set is blocked.](media/fig_cp3_fx_vs_float.svg){width=100%}


The K = 5/20 rows of the OpenMP line use the CP1 OpenMP build with the shared selection, where the selection takes most of the time. Mode 1 is not exact on WISDM.

**Table 7d: session s9, power (WISDM, float unless fx16; median of 3 rounds; CPU package power from HWiNFO)**

| Build | Threads | s/pass | inf/s | Power (W) | inf/mJ | Energy spread |
|---|---|---|---|---|---|---|
| fused serial loop, `-O3 -march=native` (baseline) (`f_fu_O3n`) | 1 | 0.4315 | 7,331 | 39.9 | 0.18 | 2.1% |
| blocked layout (32 points per block) (`f_blk32_O3n`) | 1 | 0.0605 | 52,281 | 49.6 | 1.05 | 2.5% |
| blocked + early abandoning per block (`f_blk32ea_O3n`) | 1 | 0.0496 | 63,738 | 49.4 | 1.30 | 8.1% |
| blocked + PCA pruning + sorted scan (`f_blksort_O3n`) | 1 | 0.0377 | 83,879 | 47.0 | 1.78 | 0.8% |
| the same with float bounds (`KNN_PCA_F32`) (`f_blksortf_O3n`) | 1 | **0.0250** | **126,574** | 48.7 | **2.62** | 2.2% |
| fx16 Q3.13, fused serial loop (`fx16_O3n`) | 1 | 0.1747 | 18,110 | 43.2 | 0.42 | 4.7% |
| fx16 blocked (`fx16_blk16_O3n`) | 1 | 0.1180 | 26,810 | 47.4 | 0.57 | 0.9% |
| fx16 blocked + early abandoning (`fx16_blk16ea_O3n`) | 1 | 0.0659 | 47,996 | 47.9 | 1.03 | 10.7% |
| CP1 OpenMP build (CP1 best) (`f_OMP_T6`) | 6 | 0.0358 | 88,329 | 74.6 | 1.19 | 0.9% |
| the same build at 1 thread (`f_OMP_T1`) | 1 | 0.1051 | 30,092 | 47.1 | 0.64 | 6.6% |
| strict scan (`KNN_OMP_STRICT`) (`f_OMP_T6_strict`) | 6 | 0.0319 | 99,078 | 77.0 | 1.29 | 0.6% |
| strict scan at 1 thread (`f_OMP_T1_strict`) | 1 | 0.0919 | 34,429 | 47.0 | 0.73 | 1.8% |
| strict + early abandoning (`f_OMP_T6_strict_ea24`) | 6 | 0.0399 | 79,224 | 74.7 | 1.06 | 0.6% |
| strict + PCA pruning (`f_OMP_T6_strict_pca`) | 6 | 0.0441 | 71,674 | 73.4 | 0.99 | 1.9% |
| persistent region, streaming (`KNN_PERSIST=1`) (`f_OMP_T6_pers1`) | 6 | 0.0318 | 99,332 | 78.0 | 1.27 | 176.9% |
| persistent region, double-buffered (`KNN_PERSIST=2`) (`f_OMP_T6_pers2`) | 6 | 0.0295 | 107,063 | 78.4 | 1.36 | 0.9% |
| double-buffered + blocked (`f_OMP_T6_pers2blk`) | 6 | 0.0227 | 139,316 | 83.6 | 1.66 | 21.2% |
| blocked (`f_OMP_T6_blk32`) | 6 | 0.0256 | 123,744 | 82.4 | 1.51 | 1.4% |
| blocked, 8 threads (no binding) (`f_OMP_T8_blk32`) | 8 | 0.0657 | 48,142 | 68.2 | 0.70 | 11.0% |
| blocked + early abandoning (`f_OMP_T6_blk32ea`) | 6 | 0.0244 | 129,476 | 81.2 | 1.60 | 0.7% |
| blocked + PCA + sorted scan (`f_OMP_T6_blksort`) | 6 | 0.0265 | 119,236 | 75.7 | 1.57 | 1.5% |
| the same with float bounds (`f_OMP_T6_blksortf`) | 6 | **0.0220** | **143,681** | 73.8 | **1.94** | 0.4% |
| fx16 blocked (`fx16_OMP_T6_blk16`) | 6 | 0.0470 | 67,234 | 79.9 | 0.84 | 0.6% |
| fx16 blocked + early abandoning (`fx16_OMP_T6_blk16ea`) | 6 | 0.0325 | 97,270 | 77.0 | 1.26 | 1.6% |
| K=20: original selection, `-O3 -march=native` (`k20_f_O3n`) | 1 | 0.8838 | 3,579 | 41.1 | 0.09 | 3.2% |
| K=20: fused top-K (`KNN_FUSED_K`) (`k20_f_fuK_O3n`) | 1 | 0.4501 | 7,027 | 41.6 | 0.17 | 15.7% |
| K=20: blocked (`k20_f_blk32_O3n`) | 1 | 0.0694 | 45,565 | 48.8 | 0.93 | 31.2% |
| K=20: blocked + PCA + sorted (`k20_f_blksort_O3n`) | 1 | 0.0584 | 54,204 | 48.1 | 1.12 | 0.4% |
| K=20: the same, float bounds (`k20_f_blksortf_O3n`) | 1 | 0.0438 | 72,259 | 46.7 | 1.54 | 4.0% |
| K=20: OpenMP per-thread top-K (`KNN_PAR_SELECT`) (`k20_f_OMP_T6_ps`) | 6 | 0.0460 | 68,827 | 75.0 | 0.92 | 0.7% |
| K=20: OpenMP blocked (`k20_f_OMP_T6_blk32`) | 6 | 0.0372 | 84,954 | 79.9 | 1.06 | 0.6% |
| K=20: OpenMP blocked + PCA + sorted (`k20_f_OMP_T6_blksort`) | 6 | 0.0428 | 73,898 | 76.3 | 0.97 | 1.2% |

![Figure 5: Session s9 (Table 7d): time per pass and energy efficiency of the 32 builds measured with power (WISDM; both axes log scale; thread count in brackets). The blocked layout with PCA pruning and float bounds is the fastest build on 6 threads (0.0220 s) and the most efficient on one thread (2.62 inferences/mJ). The hollow point (KNN_PERSIST=1) had a 177% energy spread between rounds and is not ranked.](media/fig_cp3_s9.svg){width=100%}

![Figure 6: Intel Advisor roofline of the fastest one-thread build of Table 7d (float, blocked layout with PCA pruning, float bounds and the sorted scan, f_blksortf_O3n, rebuilt with -g), measured on the desktop under WSL2: 100 passes of WISDM K = 3, checksum = float. Advisor's own chart (cache-aware roofline, roofs measured by Advisor for one core); the labels were added from the data in its report. Dot size and colour give the share of the time (red = largest). The two hot dots, blk_visit (47% of the time) and the vectorised distance loop of blk_block (33%), sit at about 0.75 FLOP/byte and 42-49 GFLOPS. That is 2.7-3.1x above the DRAM roof at this intensity (15.7 GFLOPS), so most of the traffic is served by the caches, which is what the blocked layout is for. The limits nearest to them are the L3 roof (53.5 GFLOPS, 78-92% reached) and the SP vector add peak (69 GFLOPS).](media/adv_cp3_blksortf_T1_roofline.png){width=100%}

![Figure 7: The same build on 6 threads (f_OMP_T6_blksortf, Table 7d), Advisor roofline for the 4 cores. The distance loop of blk_block (knn_blk.h:259, 27% of the CPU time) reaches 180 GFLOPS at 0.73 FLOP/byte: 8.4x the DRAM roof, 84% of the L3 roof and 85% of the SP vector add peak, and 3.7x its one-thread rate. Yet Table 7d measures this build at only 1.14x the one-thread time. Advisor's counts show why: the 6-thread run executes 1.40x the floating-point operations of the one-thread run (123 against 88 GFLOP for the 100 passes) and uses 2.2x its CPU time. The threads split each query's blocks into chunks, and pruning per chunk skips fewer blocks than the single outward scan of one thread, which starts at the query's own block and stops early.](media/adv_cp3_blksortf_T6_roofline.png){width=100%}

![Figure 8: Intel Advisor roofline of the fastest 16-bit build of Table 7d on 6 threads (fx16 Q3.13, blocked layout with early abandoning, fx16_OMP_T6_blk16ea, rebuilt with -g; checksum = float). In this mode the Q3.13 integers are held exactly in double lanes, so the work is double-precision FLOPs. The distance loop (64% of the CPU time) reaches 78.5 GFLOPS at 0.35 FLOP/byte: 7.5x the DRAM roof, 76% of the L3 roof and 73% of the DP vector add peak. Next to the float loop of Figure 7 (180 GFLOPS at 0.73 FLOP/byte), both its intensity and its rate are about halved: each training value takes 8 bytes instead of 4, and an AVX2 instruction holds 4 lanes instead of 8. That matches the 0.46-0.58x measured for fx16 against float in the blocked layout.](media/adv_cp3_fx16blkea_T6_roofline.png){width=100%}

- **On x86, fixed point pays only where float stays scalar.**
  - At `-O3 -march=native` without fast-math, GCC may not reorder the float sum, so it stays scalar, while the integer sum of fx16 vectorises. Q3.13 is 1.9–2.0× faster on WISDM, and 2.5–2.9× on PAMAP2 (90 features per point).
  - Once float is vectorised as well, float wins. That happens with the fast-math sub-flags (the OpenMP line) or with the blocked layout, which vectorises across training points without reordering any sum. fx16 needs 64-bit lanes for its squares, so it gets 4 per AVX2 instruction against 8 floats: 0.46–0.58× in the blocked layout.
  - In all six cases, the best fixed-point streaming version takes 1.4–1.5× the time of the best float one (Table 7c, last two lines).
  - Q8.24 stays between 0.76× and 1.18× (64-bit products). We did not investigate why fx16 is ahead in the K = 20 OpenMP line.
- **The blocked training set is the largest x86 gain after Checkpoint 1** (Table 7d; CP1 Section 4, #6).
  - It gives one SIMD lane to each training point, so no sum is reordered and the classes stay exact without fast-math.
  - Serially it is 7.1× the fused loop in time and 5.7× in energy.
  - With PCA block pruning, float bounds and the scan sorted on the first principal component, it takes **0.0250 s per pass and 2.62 inferences/mJ on one thread**. That is the most energy-efficient streaming version measured on the PC, 2.2× the CP1 best (1.19).
  - On 6 threads the same code takes **0.0220 s (143,681 inferences/s, 1.63× the CP1 best)**, but only 1.14× its one-thread time, at 74 W against 49 W. So one thread is the energy choice and six threads the throughput choice.
  - Intel Advisor shows why the threads gain so little (Figures 6-7): the distance loop runs 3.7× faster on 6 threads, but the run does 1.40× the floating-point operations of the one-thread run. The threads split each query's blocks into chunks, and pruning within a chunk skips fewer blocks than one thread's single outward scan.
- **Strict scan and persistent region** (CP1 Section 4, #1 and #4).
  - They give 1.12× and 1.21× in time (0.0319 and 0.0295 s against 0.0358 s) and 1.29 and 1.36 inferences/mJ (CP1 build: 1.19).
  - With the strict scan, the (distance, index) comparator falls from 36.4% of the CPU time (CP1, OMPfx6) to 0.0%: 506,088 calls for 467 million distances (`results/gprof_s9_f_strict_t1.txt`).
  - The streaming persistent region (`KNN_PERSIST=1`) has a 177% energy spread (one round far off), so its energy is not ranked.
- **K = 20.** The shared selection takes 46% of the time at `-O2` (`select_k_nearest`, `results/gprof_s9_k20_f_O2.txt`). The fused top-K selection makes the serial loop 1.96× faster (0.4501 against 0.8838 s). The blocked versions reach 0.0438 s serially (1.54 inferences/mJ) and 0.0372 s on 6 threads. The timing sweep's best (double-buffered region + blocked, 0.0326 s) is 1.39× CP1's best K = 20 build.
- **8 threads.**
  - Without binding, the blocked build on 8 threads is 2.6× slower than on 6 (0.0657 against 0.0256 s, 11% spread): the anomaly of CP1 Section 1.3.4.
  - Bound one thread per hardware thread (`OMP_PROC_BIND=close OMP_PLACES=threads`, timing only), the CP1 OpenMP build on 8 threads is 1.21× faster than on 6 on WISDM and 1.23× on PAMAP2. This was not combined with the blocked layout.
- **No gain** (timing, Table 7b's base): `-fprefetch-loop-arrays`, `-fno-semantic-interposition` and `-falign-functions=32` (within 0.4%), blocks of 16 or 64 points (0.90× and 1.02×), `KNN_SEED` (1.03–1.12×, still slower than the sorted scan), the strict scan combined with early abandoning or PCA pruning (0.81× and 0.73×), and `KNN_QB_NOUNROLL` on the desktop (0.81× at 64 queries).

## 8. FPGA Kernels (`knn_v2` 16-bit Q3.13, `knn_v3`, 32-bit)

### 8.1 Design

`knn_v2` (`fpga/hls/knn_v2.cpp`, `knn_fx_hls.h`) keeps the structure of `knn_v1`: DATAFLOW load → compute → store; training set on `gmem0` (HP0); queries and classes on `gmem1` (HP1); `s_axilite` control. It changes the data and the arithmetic:

| | `knn_v1` (Checkpoint 2) | `knn_v2` |
|---|---|---|
| Feature | float, 32 bits | Q3.13, 16 bits (converted by the ARM) |
| Row in the DDR | 43 features + class id + padding = 44 slots = **22** 64-bit words | 43 features + class id + 0 = 44 slots = **11** words (4 per beat) |
| Bytes read per training point | 176 | 88 |
| Compute loop | II = 22 (one training point per row read) | **II = 11** |
| Per feature | fsub + fmul (DSP), float adder tree | 17-bit subtractor, 17×17 multiplier (DSP48), integer adder tree (40-bit sum: 43 × 2^32 < 2^38) |
| Top-3 | float registers | integer registers, with a sentinel one bit wider than any distance |
| Selection, vote, quirk | as the original | identical (strict `<`, K=3 copy quirk, plurality rules) |

**Prediction.** The kernel stays memory bound, but reads half the bytes:
- 7383 × 11 = **81.2 k cycles per query**, against 162.5 k for `knn_v1`;
- one pass reads 2.06 GB, 0.81 ms per query, so **2.57 s per pass** at 100 MHz;
- that is 88 B per training point at the 800 MB/s of one 64-bit HP port at 100 MHz.

`knn_v1` measured 5.14 s. The expected speedup of `knn_v2` over the float ARM code (11.42 s) is therefore about **4.4×**.

**Verification.**
- `fpga/hls/tb_knn_fx.cpp` contains an independent model of `knn_fx.c`. It compares the kernel class by class in batch and streaming mode on:
  - a synthetic set with ties, duplicates and out-of-range values;
  - the real WISDM data.
- On the board, `main_arm.c` runs the fixed-point ARM code as the reference and also times the float ARM code. The kernel must give the same classes as the fixed-point ARM code, and here that is also the float checksum `C80B5E6030CFAFC9`.

### 8.2 Resources, maximum clock and latency

| | `knn_v1` (CP2, after place and route) | `knn_v2` |
|---|---|---|
| LUT | 5954 (11.2 %) | 4344 (8.2 %) |
| FF | 8287 (7.8 %) | 5926 (5.6 %) |
| BRAM36 | 5 (3.6 %) | 5 (3.6 %) |
| DSP48 | 14 (6.4 %) | 43 (19.5 %) |
| WNS at 100 MHz / Fmax | +1.183 ns / 113 MHz | +1.590 ns / 119 MHz |
| Cycles per query (HLS / board) | 162.5 k / 162.5 k | 81.2 k predicted / 81.3 k measured |

- HLS estimate for `knn_v2`: compute loop II = 11 (iteration depth 16), clock 8.80 ns; 16 BRAM18 / 43 DSP / 7294 FF / 8220 LUT before place and route (`fpga/artifacts/hls_v2/`).
- `knn_v2` uses 27 % fewer LUTs and 28 % fewer FFs than `knn_v1`: integer adders and comparators replace the floating-point ones. It uses 3× the DSPs: one 16 × 16 multiplier per feature (43) instead of the shared floating-point units.
- Board: kernel 2.570 s for 3163 queries = 812.6 µs = 81.3 k cycles per query at 100 MHz, the predicted 11 cycles × 7383 rows plus overhead. Identical in the two runs, to the microsecond.
- Vivado on-chip power estimate: 1.717 W, almost all of it the processing system (`fpga/artifacts/vivado_v2/power.rpt`).

### 8.3 Higher PL clock (`knn_v2` at 111 MHz)

The kernel clock `FCLK_CLK0` comes from the 1000 MHz IO PLL through integer dividers. With an Fmax of about 119 MHz the next setting above 100 MHz is 1000/9 = **111.1 MHz** (1000/8 = 125 MHz is above Fmax). The same design rebuilt at 111.1 MHz (`fpga/artifacts/vivado_v2_111/`):
- timing met with WNS +0.758 ns (Fmax ≈ 121 MHz); 4347 LUT, 5926 FF, 5 BRAM36, 43 DSP; 1.723 W on chip (estimate);
- board, 2 runs: kernel 2.313 s per pass (2.570 s at 100 MHz: 1.11×, the clock ratio), HW-stream 2.336 s; 0 differing classes.

The kernel is memory bound, so this only shows that one HP port delivers the same bytes per cycle at 111 MHz.

### 8.4 `knn_v3`: several queries per pass, decimal training rows, two HP ports

`knn_v2` reads the whole training set once per query: 88 bytes per training point and query. `knn_v3` (`fpga/hls/knn_v3.cpp`, `knn_v3_hls.h`, testbench `tb_knn_v3.cpp`) reduces this traffic in three ways, each a compile-time parameter.
- **Word-level pipeline, II = 1.** It consumes one 64-bit training word per cycle. Each query has `TL` multipliers (the slots of one word), an adder tree and an accumulator, and the top-3 insertion happens on the last word of a row.
- **`KNN_NQ` queries per pass.** Every training word is compared with NQ queries held on chip, so the training set streams by once per group of NQ queries.
- **`KNN_TW = 10`, decimal training rows.** The normalised training values in the data files have three decimals, so each is exactly k/1000 with k = 0..1000. Stored as the 10-bit integer k, six fit in a word, and a row takes 8 words instead of 11. The queries use the scale 1000 · 2^4, and the kernel multiplies k by 2^4. This is bit-exact with `knn_fx.c` built with `FX_DEC=1`, and it gives the float classes on WISDM K = 3.
- **`KNN_PORTS = 2`.** Rows [0, n/2) arrive on HP0 and the rest on HP2. Each half keeps its own top 3, and the two lists are merged in (distance, index) order, which is the serial result.

![Figure 9: Architecture of knn_v3 t16q64l16, the fastest FPGA design (drawn from fpga/hls/knn_v3.cpp). Four HLS DATAFLOW processes run at the same time and pass data through FIFOs. load_train streams the training rows from the DDR through HP0, one 64-bit word per cycle in bursts of 64; load_queries brings a group of 64 queries through HP1, and the compute stage keeps them in LUTRAM for the whole pass. Every cycle one training word (4 values of 16 bits) goes to all 64 query lanes. Each lane squares 4 differences (in DSP48s for lanes 0-47, in LUTs for lanes 48-63), adds them to its accumulator and, on the 11th word of a row, inserts the distance into its own top-3. One pass over the 7383 rows takes 81,213 cycles and serves 64 queries; the test set needs 50 passes (model 44.7 ms at 90.9 MHz, 45.8 ms measured). store_stage votes and writes one class per query.](media/dia_knn_v3.svg){width=100%}

Model: one query costs n · words_per_row / (NQ · PORTS) cycles. Every variant passed C-sim (synthetic set with ties, real WISDM data) and met timing at 100 MHz. Board, 2 runs each, all with the CP1 checksum in every mode:

| Variant | TW | NQ | Ports | Cycles per query (model) | LUT | FF | BRAM36 | DSP48 | WNS (ns) | Batch: kernel / total (s) | Groups of NQ (s) | One query per start (s) | Power (W, est.) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `knn_v2` (reference) | 16 | 1 | 1 | 81,213 | 4344 | 5926 | 5 | 43 | +1.590 | 2.570 / 2.590 | — | 2.593 | 1.717 |
| t16q48 | 16 | 48 | 1 | 1,692 | 23586 | 23804 | 5.5 | 209 | +0.092 | **0.0546** / 0.0759 | 0.0765 | 2.617 | 1.903 |
| t10q32 | 10 | 32 | 1 | 1,846 | 19710 | 19128 | 5.5 | 196 | +0.192 | 0.0596 / 0.0838 | 0.0846 | 1.917 | 1.833 |
| t10q1p2 | 10 | 1 | 2 | 29,532 | 4677 | 5663 | 8.5 | 20 | +0.209 | 0.935 / 0.959 | 0.965 | **0.965** | 1.747 |
| t16q1p2 | 16 | 1 | 2 | 40,607 | 4681 | 5652 | 8.5 | 16 | +0.213 | 1.285 / 1.307 | 1.313 | 1.313 | 1.743 |

Resources are those of the kernel instance after place and route; BRAM36 counts a BRAM18 as one half (`fpga/artifacts/vivado_v3_*/`, `hls_v3_*/`).

* **The model predicts every kernel time within 2%.** For example, t16q48 needs 66 passes × 7383 rows × 11 words = 5.36 M cycles = 53.6 ms, and 54.6 ms was measured. t10q1p2 needs 3163 × 29,532 cycles = 0.934 s, and 0.935 s was measured.
* **Batch: 47× `knn_v2`.** t16q48 classifies the test set in 54.6 ms of kernel time against 2.570 s. It uses 209 of the 220 DSP48s, which is what limits NQ. The ARM's share (normalising and packing the queries, then the cache flush) is now 21 ms, 28% of the total.
* **Groups of NQ queries** are a streaming variant with a buffer: the ARM starts the kernel once NQ queries have arrived. It costs a latency of up to NQ arrivals but almost no time (76.5 ms against 75.9 ms).
* **One query per start (strict streaming).** NQ does not help here: t16q48 runs at the `knn_v2` time (2.617 s). The decimal rows and the second port do help. t10q1p2 needs 0.965 s, **2.69× `knn_v2`**, with 20 DSPs. The second port alone gives 1.97× (t16q1p2: 1.313 s), and the decimal rows another 1.36× (8 words per row instead of 11).

**Host side (ARM).** At 21 ms, the query preparation had become 28% of the batch time. Two exact changes cut it down (`queue_cp3e.sh`; one run each, all classes = SW):
- **`KNN_FAST_CVT=1` (`knn_fx.c`).** newlib's `rint()` is a software routine on the A9, because ARMv7 has no `vrint`. The conversion now uses the VFP instruction `vcvtr.s32.f64`. It rounds to nearest even in the default FPSCR mode (`fx_init` checks the mode), so it gives the same integers, and the 16-bit clamps are unchanged. Preparing the test set drops from 21.3 ms to 11.7 ms.
- **`KNN_V3_OVERLAP=1` (`main_v3.c`).** The test set goes to the kernel in 8 chunks, each a multiple of NQ queries, so the kernel sees the same groups. The ARM packs chunk c+1 while the kernel runs chunk c, and only the first chunk's preparation is exposed. Groups of NQ queries are double-buffered the same way.

| Variant | Host code | Preparation alone (s) | Batch total (s) | Groups of NQ (s) | One query per start (s) |
|---|---|---|---|---|---|
| t16q48 | original | 0.0213 | 0.0759 | 0.0765 | 2.617 |
| t16q48 | fast conversion | 0.0117 | 0.0662 | 0.0668 | 2.607 |
| t16q48 | fast conversion + overlap | 0.0117 | **0.0563** | **0.0552** | 2.607 |
| t10q32 | fast conversion + overlap | 0.0146 | 0.0616 (was 0.0838) | 0.0603 (was 0.0846) | 1.907 |
| t10q1p2 | fast conversion + overlap | 0.0146 | 0.937 | 0.956 | **0.956** (was 0.965) |
| t16q1p2 | fast conversion + overlap | 0.0117 | 1.287 | 1.304 | 1.304 (was 1.313) |
| t16q64l16, 90.9 MHz (below) | fast conversion + overlap | 0.0117 | **0.0475** | **0.0464** | 2.873 |

With both changes, the t16q48 batch takes 56.3 ms against 54.6 ms of kernel time: **1.35× faster than before**, and 46× `knn_v2`. t10q32 prepares 16 query words per row instead of 11, so its preparation is longer (14.6 ms).

![Figure 10: Timeline of one knn_v3 batch on the ZedBoard (WISDM test set, 3163 queries). Upper bar: ARM work (normalising, converting and packing the queries, and the cache flush); lower bar: the knn_v3 kernel. The preparation and kernel lengths and the end marks (batch totals) are measured (tables above); with overlap, the 8 chunks are drawn as equal shares of those measured times (derived). The fast conversion nearly halves the ARM part (21.3 to 11.7 ms). The overlap then hides all but the first chunk's preparation behind the kernel, so the batch takes the kernel time plus about 1.7 ms. t16q64l16 then shortens the kernel itself.](media/fig_cp3_batch_timeline.svg){width=100%}

**More queries than the DSPs allow (`KNN_NQ_LUT`).** The last `KNN_NQ_LUT` queries of a group square |d| (17 × 17 bits, unsigned) in LUTs instead of DSP48s. Both variants passed C-sim, but both miss 100 MHz after routing:

| Variant | NQ (in LUTs) | LUT | FF | DSP48 | WNS at 100 MHz (ns) | Fmax (MHz) | Model at 100 MHz (ms per test set) |
|---|---|---|---|---|---|---|---|
| t16q48 (reference) | 48 (0) | 23,586 | 23,804 | 209 | +0.092 | 101 | 53.6 |
| t16q56l8 | 56 (8) | 35,680 | 28,496 | 211 | −0.529 | 95.0 | 46.3 |
| t16q64l16 | 64 (16) | 47,372 (89%) | 32,738 | 199 | −0.494 | 95.3 | 40.6 |

- Each query in LUTs costs about 1,500 LUTs: four squares of about 300 LUTs each, plus its accumulator and top-3 logic. 16 such queries fill the device to 89%.
- **t16q64l16 at 90.9 MHz.** This is the next PL clock below 95 MHz (IO PLL 1000/11). It meets timing: WNS +0.051 ns, Fmax 91.3 MHz, 47,688 LUT (90%), 33,599 FF, 199 DSP, 1.929 W (`fpga/artifacts/vivado_v3_t16q64l16f91/`).
  - Model: 50 passes × 81.2 k cycles = 44.7 ms. Measured on the board: 45.8 ms of kernel time (2 runs, within 0.01%), all 3163 classes = SW (`uart_knn_app_v3_t16q64l16f91_ov_run*.log`).
  - **Batch total: 47.5 ms, 1.19× t16q48 (56.3 ms).** The 33% more queries per pass outweigh the 9% lower clock.
  - One query per start gets slower in proportion to the clock (2.873 s against 2.607 s), so this variant is for batches only.

![Figure 11: Kernel resources of every FPGA design built, as a share of the xc7z020 (kernel instance after place and route, read from the Vivado utilisation reports in fpga/artifacts/vivado*/). The multi-query knn_v3 designs are limited by the DSP48s (up to 96%) and, with queries squared in LUTs, by the LUTs (89%); BRAM is never the limit.](media/fig_cp3_fpga_resources.svg){width=100%}

![Figure 12: Roofline of the FPGA kernels (derived from the measured kernel times; both axes log scale). Operational intensity = 129 operations per training point and query (subtract, multiply and accumulate for 43 features) divided by the DDR bytes read per training row in one pass: 176 B for float rows, 88 B for 16-bit rows, 64 B for 10-bit rows, shared by the NQ queries of the pass. The roofs are the HP-port bandwidth (8 bytes per cycle at 100 MHz; the 90.9 MHz design is compared with its own 0.73 GB/s) and the DSP48 peak. Every kernel after knn_v0 runs at 96 to 100% of its memory roof, so the kernels are bandwidth bound: knn_v3 gains by moving right (each row is reused by 32 to 64 queries), not by computing faster. t16q64l16 goes above the DSP48 peak of its 90.9 MHz clock (60 GOPS) because 16 of its 64 queries are squared in LUTs. knn_v0 reaches only 13%.](media/fig_cp3_fpga_roofline.svg){width=100%}

![Figure 13: Vitis HLS synthesis report of knn_v3 t16q64l16, in the Analysis view of the Vitis 2025.1.1 unified IDE on the lab machine. HLS estimates a 9.275 ns clock against a budget of 8.8 ns (10 ns minus 1.2 ns of uncertainty), hence the -0.47 ns slack flagged on the main loop; after place and route the design reached 95.3 MHz and runs at 90.9 MHz. The main loop VITIS_LOOP_173_8 is pipelined with II = 1 and an iteration latency of 6 cycles; its 90,112 trips are the bound for 8192 rows x 11 words (the run-time size is 7383 x 11). The function latencies at the top are worst-case bounds from the trip counts of loops whose sizes are run-time arguments, not real times. The compute stage holds 192 of the 198 DSP48s; the LUT count (107,619) is the HLS estimate before logic optimisation, and place and route needs 47,024 LUTs for the kernel (Figure 16).](media/hls_synth_v3.png){width=100%}

![Figure 14: Two more views of the same HLS run. Top: the Dataflow Viewer. entry_proc passes the arguments, load_queries and load_train feed compute_stage through FIFOs, and compute_stage feeds store_stage, which writes through gmem1. Bottom: the Function Call Graph with the DSP48 heat map. The main loop is the only hot node, with 192 DSP48s; the loads use 1 to 3 for address arithmetic.](media/hls_dataflow_callgraph_v3.png){width=100%}

![Figure 15: Vivado device view after place and route (Vivado 2025.1.1 GUI on the lab machine). Yellow cells belong to the kernel instance, teal cells to the AXI interconnects and reset logic, and the dark top-left area is the hard ARM processing system. knn_v1 (Part II, 11% of the LUTs) occupies the lower middle of the fabric; knn_v3 t16q64l16 (88% of the LUTs) fills nearly all of it, so the free resources set the number of queries per pass (Section 8.4).](media/viv_device_v1_v3.png){width=100%}

![Figure 16: Utilisation of the knn_v3 t16q64l16 system at 90.9 MHz in the Vivado GUI. Top: the Project Summary graph for the whole design, with LUTs and DSP48s at 90% and BRAM at 4%. Bottom: the hierarchical utilisation report: the kernel instance knn_v3_0 holds 47,024 of the 47,688 LUTs and all 199 DSP48s, and the three AXI interconnects together use 653 LUTs.](media/viv_util_v3.png){width=100%}

![Figure 17: Timing and power reports of the same design in the Vivado GUI. Setup and hold slack are positive (WNS +0.051 ns at an 11 ns period, so Fmax is about 91.3 MHz). The on-chip power estimate is 1.929 W, of which 1.536 W (85%) is the ARM processing system (PS7) and only about 0.24 W the dynamic power of the programmable logic; this is why the ZedBoard power estimates of Section 9.3 change so little between designs.](media/viv_timing_power_v3.png){width=100%}

![Figure 18: Critical path of knn_v3 t16q64l16 at 90.9 MHz in the Vivado GUI. Top: the device view with the worst net selected. One output bit of the query FIFO (a block RAM, left) drives the LUTRAM query buffers of all 64 lanes (65 pins), and these are spread over the whole, nearly full device. Bottom: the 10 worst setup paths are all this broadcast, with 0 logic levels, fan-out 64, 2.45 ns inside the block RAM and about 8 ns (77%) of routing. So at this clock the limit is wire length, not arithmetic. The same design at 100 MHz failed on the LUT squares instead (16 logic levels, 9 of them carry chains, -0.494 ns), and the worst path of t16q48 is again a broadcast, from the training FIFO to the DSP48 inputs (73% routing). A register stage, or one copy of the driver per region of the device, would shorten these nets; this was not tried.](media/viv_crit_path_v3.png){width=100%}

### 8.5 32-bit kernel (Q8.24)

The professor asks for FPGA results for at least one format. For the 32-bit format, `knn_v2` was also built with `-DKNN_FXW=32`. Two features fit in a 64-bit word, so a row takes 22 words, as in the float `knn_v1`, and the loop runs at II = 22 (`hls_config_v2_32.cfg`).
- C-sim: 0 differing classes (synthetic set and real WISDM, against `knn_fx.c` W=32 F=24 mode 0).
- HLS estimate: 16 BRAM18, 8 DSP, 10,020 FF, 10,834 LUT, clock 8.80 ns. 43 squares in 22 cycles need only two 33 × 33 multipliers, each of four DSP48s.
- Place and route: 6275 LUT, 9807 FF, 5 BRAM36, 8 DSP, but **WNS −4.839 ns at 100 MHz** (Fmax ≈ 67 MHz). The critical path (14.3 ns, 18 logic levels) runs through the two cascaded DSP48s of the 33 × 33 product and an 11-stage carry chain into the 64-bit product register. HLS estimated 8.80 ns for it.
- With the product pipelined over 4 cycles (`KNN_MUL_LAT=4`, `hls_config_v2_32b.cfg`, `scripts/run_c7b.sh`), the design **meets 100 MHz with WNS +0.918 ns (Fmax ≈ 110 MHz)**: 6106 LUT, 10,350 FF, 5 BRAM36, 8 DSP, 1.737 W on chip (estimate). The loop keeps II = 22, its iteration latency grows to 31 cycles, and C-sim gives 0 differences (`fpga/artifacts/hls_v2_32b/`, `vivado_v2_32b/`). The pipelining costs no time because the loop is memory bound.

The 32-bit kernel reads 176 bytes per training point, like `knn_v1`, so it would need the same 162.5 k cycles per query (5.14 s per pass) at 100 MHz. On this memory-bound design, a 32-bit format gives no speedup over float, and the 16-bit format is what halves the time.

## 9. CPU vs CPU + FPGA (assignment item 3.3)

WISDM, K = 3, one pass of 3163 queries; median of the passes; the ZedBoard.

The ARM-only rows include **both Cortex-A9 cores**: the assignment's Step 2 targets "a SoC with a multicore ARM CPU", and Checkpoint 2 compared against one core only. The two-core runs use bare-metal AMP:
- **Programs:** CPU1 runs its own program (`fpga/arm/main_core1.c`, BSP built with `USE_AMP=1`) and the cores talk through a non-cacheable DDR mailbox.
- **Streaming split:** each core scans half of the training set for the same query, and core 0 merges the two top-3 lists in (distance, index) order, as CP1's OpenMP version does. This keeps the original classes for any split; it was checked on the host for 6 splits × 8 configurations in `fpga/arm/test_split.c`.
- **Batch split:** each core classifies half of the test set.
- **Other ways to use both cores:** one program in which core 0 starts core 1 on a function (`fpga/arm/smp_wake.c`, `-DKNN_DUAL=2`; measured, rows below; under JTAG the debugger first parks CPU1 in the boot ROM's wait loop, copied to on-chip RAM), and Linux on the board (`fpga/linux/`: the OpenMP code with 1 and 2 threads, and the FPGA driven from user space through `/dev/mem`). The Linux option could not be run: the lab machine has no PetaLinux and too little free disk for a build (22 GB). Bare metal is the main result.

| Version | Time per pass (s) | inferences/s | Speedup vs ARM float | Classes |
|---|---|---|---|---|
| ARM, float, original code, no sqrt (2 runs) | 11.612 | 272 | 1.00 | reference |
| ARM, float, CP1 best serial code, no sqrt (2 runs) | 9.991 | 317 | 1.16 | = float |
| ARM, fx16-m0 Q3.13 | 9.357 | 338 | 1.24 | = float |
| ARM, 1 core, best float: blocked training set (B = 16) + EA every 4 features (Section 9.1) | 4.373 | 723 | 2.66 | = float |
| ARM, 1 core, best fx16-m0: `FIXED_NF`, EA every 8 features in variance order, `-flto`, L2 prefetch (Section 9.1) | 4.519 | 700 | 2.57 | = float |
| ARM, 1 core, float, blocked set sorted by the first principal component, PCA block pruning with a float bound (Section 9.1) | 2.384 | 1,327 | 4.87 | = float |
| ARM, 2 cores, float, two programs: split training set / split test set | 6.038 / 6.655 | 524 / 475 | 1.92 / 1.74 | = float |
| ARM, 2 cores, float, one program: split training set / split test set | 6.059 / 6.084 | 522 / 520 | 1.92 / 1.91 | = float |
| ARM, 2 cores, fx16-m0, two programs: split training set / split test set | 4.714 / 4.852 | 671 / 652 | 2.46 / 2.39 | = float |
| ARM, 2 cores, fx16-m0, one program: split training set / split test set | 4.734 / 4.682 | 668 / 675 | 2.45 / 2.48 | = float |
| ARM, 2 cores, fx16-m0 + `FIXED_NF` + EA, one program: split training set / split test set (2 runs) | 2.784 / 2.398 | 1,136 / 1,319 | 4.17 / 4.84 | = float |
| ARM, 2 cores, float, blocked set sorted by PC1 + float PCA bound, split test set (2 runs) | 1.297 | 2,440 | 8.95 | = float |
| ARM + `knn_v1` (float), HW-stream | 5.152 | 614 | 2.25 | = float |
| ARM + `knn_v2` (Q3.13), HW-stream | 2.593 | 1,220 | 4.48 | = float |
| ARM + `knn_v2`, HW-batch (kernel only) | 2.570 | 1,231 | 4.52 | = float |
| ARM + `knn_v2` at 111 MHz, HW-stream (2 runs, Section 8.3) | 2.336 | 1,354 | 4.97 | = float |
| `knn_v2` at 111 MHz + both cores (fx16-m0) share the batch (Section 9.2) | 1.581 | 2,001 | 7.34 | = float |
| the same, cores with `FIXED_NF` + EA (2 runs) | 1.182 | 2,676 | 9.82 | = float |
| `knn_v1` (float) + both cores with PCA pruning share the batch (2 runs) | 1.079 | 2,931 | 10.8 | = float |
| ARM + `knn_v3` t10q1p2, one query per start (2 runs, Section 8.4) | 0.965 | 3,278 | 12.0 | = float |
| ARM + `knn_v3` t16q48, groups of 48 queries | 0.0765 | 41,349 | 152 | = float |
| ARM + `knn_v3` t16q48, HW-batch total (kernel only) | 0.0759 (0.0546) | 41,685 (57,906) | 153 (213) | = float |
| the same, host with fast conversion + overlap (Section 8.4): groups of 48 / batch | 0.0552 / 0.0563 | 57,301 / 56,211 | 210 / 206 | = float |
| ARM + `knn_v3` t16q64l16 at 90.9 MHz (16 queries squared in LUTs), same host: groups of 64 / batch (kernel only) | 0.0464 / 0.0475 (0.0458) | 68,171 / 66,598 (69,010) | 250 / 244 (253) | = float |
| ARM + `knn_v3` t10q1p2, one query per start, fast conversion | 0.956 | 3,309 | 12.1 | = float |

![Figure 19: Speedup over the original float code on one A9 core for every ZedBoard version in the table above (WISDM, K = 3, log scale). Circles are one query at a time, diamonds groups of NQ queries, squares batch; rows with two markers show both (for both cores: the circle splits the training set, the square splits the test set). Both cores with PCA pruning reach 8.95 times, below knn_v3 one query at a time (12.1 times) and far below knn_v3 in batch (244 times).](media/fig_cp3_arm_study.svg){width=100%}

- **The ARM code gained more than the FPGA did in Checkpoint 2.**
  - One core with the blocked training set and early abandoning takes 4.373 s, 2.66× the original float code and faster than `knn_v1` (5.152 s).
  - With PCA block pruning, one core takes **2.384 s** (4.87×). Two cores in fixed point with early abandoning take 2.398 s.
  - Both are faster than `knn_v2` at 100 MHz (2.593 s) and close to `knn_v2` at 111 MHz (2.336 s). Against the best ARM software, the streaming `knn_v2` is no longer an accelerator.
  - The pruning works only because the queries have structure (Section 7.1). The kernels compute every distance, so their time does not depend on the data.
- **Streaming accelerator: `knn_v3` t10q1p2.** One query per start takes 0.965 s.
  - That is 2.47× the best one-core streaming run (2.384 s, PCA pruning) and 1.34× the best two-core run (1.297 s, PCA pruning, which needs the whole test set to split it).
  - Against the two-core runs without PCA it is 2.48× (2.398 s, fixed point + EA) and 2.88× in streaming (2.784 s).
- **Batch: `knn_v3` t16q48** is 17.1× the best two-core ARM run and 153× the original float code on one core. With the faster host code (Section 8.4) these become 23.0× and 206×, and with t16q64l16 at 90.9 MHz **27.3× and 244×**.
- **FPGA and both cores together (Section 9.2)** take 1.182 s with `knn_v2` (1.97× the FPGA alone and 2.03× the two cores alone). They take 1.079 s with `knn_v1` and PCA pruning on the cores, but that is only 1.20× the two cores alone (1.297 s), which are already faster than every kernel except `knn_v3`.
- **Against both ARM cores the FPGA gain of Checkpoint 2 is much smaller.** `knn_v1` is 1.17× faster than the best two-core float run (6.038 s), against 2.25× faster than one core. `knn_v2` is 1.81× faster than the best two-core fixed-point run without early abandoning (4.682 s) and 2.33× faster than the best two-core float run.
- **Two cores give 1.91–2.00×** in every case except the two-program float batch split (1.74×). The one-program version of the same run gives 1.90×; the cause of the difference was not investigated.
- **Fixed point on the ARM:** one core is 1.24× faster than float, with the same classes. Two ARM cores in fixed point (4.68–4.85 s) are faster than the CP2 float accelerator `knn_v1` (5.15 s).
- **sqrt:** without sqrt the original ARM code takes 11.61 s, slightly more than the 11.42 s with sqrt in CP2; the CP1 best serial code drops from 10.70 s to 9.99 s. The CP2 speedup over the original code becomes 2.25× (2.22× with sqrt) and 1.94× over the best serial code (2.08×).
- Every run printed checksum `C80B5E6030CFAFC9` for every version (logs in `fpga/artifacts/runs/`, 2 runs per configuration for the single-core and FPGA rows).


### 9.1 ARM optimisations (one core)

`fpga/arm/main_swbench.c` times the float and the fixed-point code on one A9 core, without the FPGA, with the same streaming loop as `main_arm.c`. The configurations are in `fpga/scripts/arm_flag_study.txt` and `arm_study2*.txt` to `arm_study4.txt`, and every run gave the CP1 checksum (fx16 mode 1: its own). Appendix B lists every configuration (`cp3/scripts/analysis/arm_study_table.py`). The base is `-O3` with the CP2 flags: float 12.066 s, fx16-m0 9.357 s per pass.
- **Compiler flags.**
  - `-O2` is 5% faster than `-O3` (float 11.423 s, fixed 8.915 s), and so is `-funroll-loops`.
  - `-Os` is much slower, 3.0× for fixed point (28.47 s).
  - `-flto` makes fixed point 1.38× faster (6.758 s), because it propagates the feature count across files, as `FIXED_NF` does. Float becomes 6% slower.
  - `-fprefetch-loop-arrays` changes nothing.
  - Without `-ffast-math`, float is 1.35× slower (16.29 s): GCC vectorises float with NEON only under fast-math, since NEON float is not IEEE-complete. Fixed point is unchanged (integer NEON).
- **L2 prefetch.** The PL310 prefetch control register (`KNN_L2PF=0x70000007`: double linefill, instruction and data prefetch, offset 7; the BSP leaves 0x30000000) makes float 1.20× faster (10.055 s) and fixed point 2% slower.
- **Compile-time feature count** (`FIXED_NF`): fixed point 1.41× (6.628 s), float 1.05×.
- **Early abandoning** (exact; Section 7): fixed point every 8 features in variance order 4.938 s (1.89×); float fused, every 24 features, 7.816 s (1.54×).
- **Blocked training set** (`KNN_BLK`, 4 NEON float lanes over training points, streaming): B = 8 / 16 / 32: 6.682 / 6.777 / 8.262 s. With early abandoning per block, B = 16 gives **4.373 s** with EA every 4 features (2.76×, the best float run) and 4.464 s every 8. B = 8 with EA 8 gives 4.545 s.
- **Query blocking** (batch, `KNN_QB`): QB = 8 / 16 / 32 gave 7.127 / 13.242 / 9.612 s. QB = 16 was slower than the serial code. As on x86 (Section 7), GCC fully unrolls the 16-lane loop before its loop vectoriser and then vectorises the feature loop with strided accesses. With the lane loop kept (`KNN_QB_NOUNROLL=1`): QB = 8 / 16 / 32 give 5.455 / 7.446 / 7.220 s, so QB = 16 is now 1.78× faster than before. Query blocking needs the whole batch, though, and the blocked streaming layout is faster.
- **Other formats:** fx16 mode 1 (Q4.12) 10.142 s, slower than mode 0 (saturation in every operation). fx32 takes 31.84 s (mode 0) and 41.63 s (mode 1): 64-bit products and sums on a 32-bit core.
- **Combination** (`-flto`, L2 prefetch, `FIXED_NF`, B = 16, EA 8, fixed EA 8 in variance order): float 4.418 s, fixed **4.519 s** (2.07×, the best fixed-point run). With EA every 4 features instead of 8, float takes 4.479 s, so `-flto` and the L2 prefetch add nothing to the blocked float code (4.373 s without them).
- **PCA block pruning on the ARM** (Section 7.1; DT = 2, float only, B = 16, PCA bounds over 8 and then 16 components, 88.9% of the variance, computed once in 272 ms):
  - training set sorted by the first component with the outward scan: 4.485 s with the bound in double on the VFP, and **2.384 s with the float bound on NEON** (`KNN_PCA_F32`). That is 5.06× the base and 4.87× the original float code, **the fastest one-core run**;
  - adding EA every 4 features: 2.417 s, no gain, since the pruning already removes most of the distances;
  - without the sort (float bound): 3.471 s; bounds over 4 then 16 components: 2.632 s.
- **K = 5 and K = 20** (study 5) and **PAMAP2** (study 6: 90 features, 6186 training points, 1008 queries): see the table below. Every run printed the CP1 checksum of its scenario and K, fixed point included (Q3.13 mode 0 is exact on both scenarios).

| Scenario | K | Original code, float / fx16-m0 (s) | Blocked + EA 4 (s) | Blocked PCA, sorted, float bound (s) | Best vs original float |
|---|---|---|---|---|---|
| WISDM | 3 | 12.066 / 9.357 | 4.373 | 2.384 | 5.06× |
| WISDM | 5 | 13.488 / 10.792 | 4.640 | 2.629 | 5.13× |
| WISDM | 20 | 18.805 / 16.574 | 5.494 | 3.557 | 5.29× |
| PAMAP2 | 3 | 6.066 / 4.235 | 3.326 | 2.154 | 2.82× |
| PAMAP2 | 5 | 6.355 / 4.647 | 3.388 | 2.307 | 2.75× |
| PAMAP2 | 20 | 7.695 / 6.077 | 3.636 | 2.765 | 2.78× |

The original code slows down with K because its selection does K passes over the training distances. The blocked scans keep a sorted list of K and stop sooner, so they lose less.

PAMAP2 gains less. Cycles per training point and feature at 667 MHz, derived from the table:

| | Original float | Blocked + EA 4 | Blocked PCA |
|---|---|---|---|
| WISDM K = 3 | 8.0 | 2.9 | 1.6 |
| PAMAP2 K = 3 | 7.2 | 4.0 | 2.6 |

- The original code is about 10% cheaper per feature on PAMAP2. 90 features fill 22 NEON chunks with 2 features left over; WISDM fills 10 with 3.
- **The PCA bound prunes far less in 90 dimensions.** The same build on x86 with `KNN_BLK_STATS=1` computes the distances of 42.8 of WISDM's 462 blocks per query (9.3%), but 124.5 of PAMAP2's 387 (32%). Before that, the bound visits 228 and 286 blocks. The bound has the same arithmetic on the A9, so the counts there should be close.
- **The blocked scans cost more per feature on PAMAP2** (blocked + EA: 4.0 cycles against 2.9). The training set is 2.2 MB in float against 1.3 MB for WISDM, both far beyond the 512 KB L2, so more data streams from DDR per query. How much early abandoning saves was not counted.

### 9.2 FPGA and both A9 cores share the batch

In HW-batch mode the ARM only waits while the kernel runs. With `KNN_C5=1`, `main_arm.c` splits the test set into three parts:
- the FPGA takes queries [0, h): normalise, pack, flush, one start;
- CPU0 takes [h, m) and CPU1 takes [m, n), with the same code as SW-2core-batch;
- h balances the measured HW-batch and SW-2core-batch rates of the same run.

The classes must equal SW.

| Cores run | FPGA share h | HW-batch alone (s) | 2 cores alone (s) | FPGA + 2 cores (s) | vs HW-batch | Classes |
|---|---|---|---|---|---|---|
| fx16-m0 | 2111 of 3163 | 2.333 | 4.682 | 1.581 | 1.48× | = float |
| fx16-m0 + `FIXED_NF` + EA (2 runs) | 1602 of 3163 | 2.334 | 2.398 | 1.182 | 1.97× | = float |
| float, blocked set sorted by PC1 + float PCA bound, with `knn_v1` (float, 100 MHz; 2 runs) | 636 of 3163 | 5.147 | 1.297 | **1.079** | 4.77× | = float |

The first two rows use `knn_v2` at 111 MHz; the last row uses the float kernel `knn_v1`, because the PCA pruning on the cores is float code (`queue_cp3c.sh`, `KERNEL=v1 DUAL=2`). In that build, one core takes 2.373 s with PCA, and both cores without the FPGA take 1.297 s. The FPGA then adds only 20%, because the pruned software is 4× faster than the kernel. With `knn_v3` the split would not pay: the two cores are about 17× slower than the batch kernel.

### 9.3 Energy (estimate)

As in Checkpoint 2, the board power could not be measured remotely (that needs a meter on the J21 current-sense header, on site). The figures below use Vivado's vectorless chip-level estimate. That estimate does not depend on the workload, so it is the same for one or two busy cores and for polling or idle. It also excludes the DDR chips and the rest of the board. ARM-only runs use the chip without the PL dynamic power: 0.143 W static + 1.537 W PS7 = 1.680 W. `cp3/scripts/analysis/energy_estimate.py` computes the table from the power reports and the UART logs.

| Configuration | Time per pass (s) | inferences/s | Power (W, est.) | Energy per pass (J) | inferences/mJ (est.) |
|---|---|---|---|---|---|
| ARM, 1 core, float, original code (2 runs) | 11.612 | 272 | 1.680 | 19.51 | 0.16 |
| ARM, 1 core, fx16-m0 | 9.356 | 338 | 1.680 | 15.72 | 0.20 |
| ARM, 1 core, best float | 4.373 | 723 | 1.680 | 7.35 | 0.43 |
| ARM, 1 core, blocked PCA, float bound | 2.384 | 1,327 | 1.680 | 4.01 | 0.79 |
| ARM, 2 cores, fx16-m0 + EA, split test set | 2.398 | 1,319 | 1.680 | 4.03 | 0.79 |
| ARM, 2 cores, float, blocked PCA, split test set | 1.297 | 2,440 | 1.680 | 2.18 | 1.45 |
| `knn_v2` 100 MHz, HW-stream | 2.593 | 1,220 | 1.717 | 4.45 | 0.71 |
| `knn_v2` 111 MHz, HW-stream | 2.336 | 1,354 | 1.723 | 4.03 | 0.79 |
| `knn_v2` 111 MHz + 2 cores + EA (C5) | 1.182 | 2,676 | 1.723 | 2.04 | 1.55 |
| `knn_v1` + 2 cores with PCA (C5) | 1.079 | 2,931 | 1.768 | 1.91 | 1.66 |
| `knn_v3` t10q1p2, one query per start | 0.965 | 3,276 | 1.747 | 1.69 | 1.88 |
| `knn_v3` t16q48, HW-batch total | 0.0759 | 41,685 | 1.903 | 0.144 | 21.9 |
| `knn_v3` t16q48, HW-batch, fast conversion + overlap | 0.0563 | 56,211 | 1.903 | 0.107 | 29.5 |
| `knn_v3` t16q64l16 at 90.9 MHz, HW-batch, fast conversion + overlap | 0.0475 | 66,598 | 1.929 | 0.092 | **34.5** |

* **The FPGA adds little power.** The PL dynamic power is 0.038 W for `knn_v2` and 0.218 W for `knn_v3` t16q48 (209 DSPs), against 1.54 W for the PS7. So the energy per pass falls almost in proportion to the time.
* **Slowing the A9 while the FPGA works** is an estimate only, from the PS7 model of Vivado (`fpga/scripts/ps_power.tcl`, PS7 alone; `fpga/artifacts/ps_power/`).
  - PS7 power: 1.527 W at 667 MHz, 1.389 W at 333 MHz, 1.343 W at 222 MHz and 1.330 W at 111 MHz. Only 0.18 W depends on the CPU clock; the rest is the DDR controller, the PLLs and the I/O.
  - Running the A9 at 222 MHz while it only waits for the kernel (the kernel clock comes from the IO PLL, so the kernel time does not change) would save 11% of the energy in HW-stream (`knn_v2` 3.98 J instead of 4.45 J; `knn_v3` t10q1p2 1.51 J instead of 1.69 J). It would save 7% in `knn_v3` batch mode, where the ARM is busy 28% of the time.
  - WFI instead of polling needs the kernel's interrupt wired to the PS (it is not in the current block design). Its effect is not in Vivado's model, which has no activity input for the PS7.
## 10. Discussion and Possible Extensions (assignment item 3.2)

**Implemented in this checkpoint** (beyond the fixed-point versions themselves):
- FPGA: several queries per pass over the training set, exact 10-bit decimal training rows, a second HP port, squares in LUTs, a faster host side (`knn_v3`, Section 8.4); a higher PL clock (8.3); the 32-bit kernel (8.5); the FPGA and both A9 cores sharing a batch (9.2); an energy estimate of slowing the A9 while the FPGA works (9.3).
- ARM: compiler flags, L2 prefetch, early abandoning, a blocked NEON layout, query blocking, PCA pruning, two cores with early abandoning (9.1, Table of Section 9).
- x86: blocked layout, early abandoning, PCA pruning with a sorted scan, query blocking for every format, the CP1 OpenMP ideas (Section 7).

**Not implemented** (numbers derived from the sizes above):
* **Training set on chip.**
  - At 16 bits the WISDM features need 5.08 Mbit, 98% of the 140 BRAM36 of the xc7z020, so they do not fit.
  - The exact 10-bit decimal rows of `knn_v3` need 7383 × 43 × 10 bit = 3.17 Mbit, **61% of the BRAM**. The training set would be loaded once (397 KB), and the kernel would no longer be bound by the HP port.
  - In strict streaming, 43 multipliers comparing one stored row per cycle with the query would take 7383 cycles = 74 µs per query, or 0.23 s per pass at 100 MHz: about 4× `knn_v3` t10q1p2. In batch mode the DSPs remain the limit, as in t16q48.
  - Not built for lack of time: it needs a new kernel with the training set spread over about 85 BRAM36 and loaded once. It is the most promising extension for strict streaming.
* **Two `knn_v3` instances** on the four HP ports. LUT squares were tried instead (Section 8.4: 64 queries per pass at 90% of the LUTs; Fmax 95 MHz, built and run at 90.9 MHz). Two instances of t16q24 would also need 2 × ~105 DSPs, so neither route goes far beyond NQ ≈ 64 on this device. The next limit is the PL clock, not the DDR: 64 queries per pass read 0.8 GB/s, against about 4.2 GB/s for the DDR3.
* **Shorter long paths in t16q64l16.** At 90.9 MHz the worst paths are the query broadcast (one FIFO output to 64 lane buffers, 77% routing, Figure 18); at 100 MHz the LUT squares failed (16 logic levels). A register stage or duplicated drivers on the broadcast, plus one more pipeline stage in the LUT squares, could bring the design back to 100 MHz: about 41.6 ms of kernel time instead of 45.8 ms (derived, the kernel time scales with the clock). Not tried for lack of time.
* **`knn_v3` with the A9 cores sharing the batch (C5 as in Section 9.2).** This is not worth it (derived from the measured rates):
  - `knn_v3` t16q64l16 classifies 66,598 queries/s; both A9 cores with PCA reach 2,440. Even an ideal split would add at most 3.7%.
  - CPU0 also prepares the FPGA's next chunk, about 25% of the batch time. So in practice only CPU1 is free: about 1.8%.
* **K = 5/20 and PAMAP2 on the FPGA.** They need a top-K insertion network, and PAMAP2 has D = 90 (23 words per row at 16 bits). The assignment fixes WISDM, K = 3 for the FPGA (Note 2).
* **Narrower formats.** 8-bit (F ≤ 6) would fit 8 features per word, but it costs accuracy and exactness (WISDM K = 3 at F = 6: 64 differing classes, 16-bit mode 0 sweep). The exact 10-bit decimal format of `knn_v3` already takes most of that gain.
* **Linux on the board** (OpenMP on both cores, the FPGA from user space): the code is in `fpga/linux/`, but it was not run, because micro-03 has no PetaLinux and too little disk for a build.
* **Measured energy.** This needs a meter on the 12 V input or on the J21 current-sense header, so someone in the lab.

## 11. Reproducibility

```bash
# accuracy sweep (any machine; about 2 h on the laptop) and its summary + figure
python3 cp3/scripts/fx_accuracy_sweep.py            # -> cp3/results/fx_accuracy.csv
python3 cp3/scripts/plot_fx_accuracy.py             # -> cp3/results/fx_accuracy_summary.md, report/media/cp3_fx_accuracy.png
# one fixed-point build (from knn-ver1.0a/)
make comp NAME=w_k3_fx16 SCENARIO=wisdm K=3 DT=4 READ=2 USE_SQRT=0 OPT="-O3 -march=native" DEFS="-DFX_MODE=0 -DFX_FRAC=13"
# desktop timing and power: docs/DESKTOP_RUNBOOK.md parts 3 and 4 ; FPGA: fpga/README.md and the fpga/scripts/queue_cp3*.sh job queues
# x86 exactness of every transformation (laptop, from knn-ver1.0a/)
../../../../cp3/scripts/analysis/s9_exact.sh ; ..._fx.sh ; ..._pca.sh ; ..._seed.sh ; ..._f32.sh ; ..._qb.sh ; ..._b16.sh
# micro-03, from ~/CHE/fpga with the Vitis settings sourced
scripts/run_v3_hls.sh t16q48 16 48 1                 # knn_v3: C-sim + HLS (also t10q32 10 32 1, t10q1p2 10 1 2, t16q1p2 16 1 2)
cd vivado_v3_t16q48 && vivado -mode batch -source ../scripts/build_hw.tcl -tclargs ../hls/knn_v3_t16q48_hls/hls/impl/ip . 4 knn_v3 ; cd ..
scripts/v3_apps.sh t16q48 t10q32 t10q1p2 t16q1p2      # ARM app + board run of each knn_v3 variant
scripts/queue_cp3b.sh                                # knn_v2 @111 MHz + C5, ARM study 3, knn_v3 second runs
scripts/arm_flag_study.sh scripts/arm_study4.txt     # one-core ARM studies (also arm_flag_study.txt, arm_study2*.txt, arm_study3.txt)
scripts/run_c7b.sh ; vivado -mode batch -source scripts/ps_power.tcl -tclargs vivado_pspower
scripts/queue_cp3c.sh ; scripts/queue_cp3e.sh        # float v1 + 2 cores PCA (C5); A9 latency tests + knn_v3 host variants (_p/_fc/_ov)
scripts/arm_flag_study.sh scripts/arm_study5.txt     # K = 5/20; arm_study6.txt = PAMAP2 (SCENARIO_FEATURES=2)
scripts/run_v3_lut.sh t16q64l16 16 64 16             # squares in LUTs (also t16q56l8 16 56 8); then at 90.9 MHz:
mkdir vivado_v3_t16q64l16f91 && cd vivado_v3_t16q64l16f91 && vivado -mode batch -source ../scripts/build_hw.tcl -tclargs ../hls/knn_v3_t16q64l16_hls/hls/impl/ip . 6 knn_v3 90.909 ; cd ..
V3_SUFFIX=_ov V3_DEFS="KNN_FAST_CVT=1 KNN_V3_OVERLAP=1" scripts/v3_apps.sh t16q48 t16q64l16f91
# tables of Sections 9.1 and 9.3, and the goals table of the final report (repo root)
python3 cp3/scripts/analysis/arm_study_table.py ; python3 cp3/scripts/analysis/energy_estimate.py ; python3 cp3/scripts/analysis/goals_table.py
```

## Appendix A: Every Point of the Binary-Point Sweep

Each cell: accuracy (%) / number of classes different from float.

**16-bit, mode 0**: accuracy (%) / classes different from float

| F | WISDM K=3 | WISDM K=5 | WISDM K=20 | PAMAP2 K=3 | PAMAP2 K=5 | PAMAP2 K=20 |
|---|---|---|---|---|---|---|
| 2 | 70.63 / 620 | 72.87 / 529 | 73.22 / 417 | 76.19 / 143 | 77.48 / 131 | 77.58 / 107 |
| 3 | 72.84 / 356 | 74.49 / 307 | 74.61 / 248 | 75.20 / 96 | 77.38 / 84 | 77.28 / 58 |
| 4 | 75.43 / 233 | 75.85 / 197 | 75.81 / 113 | 76.09 / 55 | 78.08 / 41 | 77.98 / 31 |
| 5 | 74.96 / 113 | 76.23 / 114 | 75.85 / 68 | 77.48 / 27 | 78.57 / 28 | 78.27 / 21 |
| 6 | 75.09 / 64 | 76.07 / 56 | 75.75 / 31 | 76.59 / 13 | 78.47 / 9 | 78.27 / 13 |
| 7 | 74.77 / 46 | 75.88 / 26 | 75.69 / 24 | 76.79 / 6 | 78.77 / 5 | 78.37 / 6 |
| 8 | 75.06 / 23 | 76.07 / 11 | 75.56 / 12 | 76.59 / 7 | 78.37 / 3 | 78.37 / 4 |
| 9 | 75.09 / 13 | 76.00 / 4 | 75.66 / 10 | 76.79 / 5 | 78.37 / 5 | 78.57 / 2 |
| 10 | 74.99 / 7 | 75.94 / 4 | 75.66 / 2 | 76.88 / 3 | 78.47 / 1 | 78.47 / 0 |
| 11 | 74.99 / 4 | 75.94 / 1 | 75.69 / 1 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 12 | 75.02 / 1 | 75.94 / 2 | 75.69 / 2 | 76.69 / 1 | 78.57 / 0 | 78.47 / 0 |
| 13 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 14 | 75.02 / 1 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 15 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.49 / 1 | 78.57 / 1 | 78.57 / 1 |

**16-bit, mode 1**: accuracy (%) / classes different from float

| F | WISDM K=3 | WISDM K=5 | WISDM K=20 | PAMAP2 K=3 | PAMAP2 K=5 | PAMAP2 K=20 |
|---|---|---|---|---|---|---|
| 2 | 61.37 / 1049 | 61.18 / 993 | 57.07 / 1104 | 52.58 / 409 | 55.65 / 361 | 55.95 / 331 |
| 3 | 64.65 / 994 | 65.32 / 890 | 63.39 / 917 | 58.23 / 321 | 59.92 / 288 | 60.22 / 260 |
| 4 | 68.80 / 678 | 69.30 / 612 | 73.25 / 449 | 66.87 / 168 | 69.15 / 156 | 69.84 / 141 |
| 5 | 72.34 / 505 | 73.73 / 395 | 74.20 / 296 | 70.34 / 114 | 73.02 / 109 | 73.71 / 75 |
| 6 | 74.68 / 255 | 74.96 / 224 | 74.26 / 160 | 74.11 / 62 | 75.79 / 49 | 76.59 / 40 |
| 7 | 74.39 / 188 | 75.88 / 129 | 74.96 / 96 | 75.00 / 27 | 76.88 / 32 | 77.58 / 14 |
| 8 | 75.34 / 100 | 75.91 / 82 | 75.40 / 51 | 75.69 / 15 | 77.68 / 17 | 77.88 / 14 |
| 9 | 74.96 / 57 | 76.16 / 31 | 75.66 / 31 | 76.59 / 9 | 78.37 / 6 | 78.08 / 7 |
| 10 | 74.93 / 28 | 75.94 / 19 | 75.66 / 15 | 76.88 / 5 | 78.37 / 4 | 78.27 / 3 |
| 11 | 75.09 / 11 | 75.85 / 9 | 75.69 / 6 | 76.59 / 0 | 78.37 / 2 | 78.27 / 3 |
| 12 | 75.02 / 10 | 75.94 / 2 | 75.66 / 4 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 13 | 75.09 / 4 | 76.00 / 3 | 75.69 / 1 | 76.39 / 3 | 78.37 / 3 | 78.27 / 5 |
| 14 | 74.99 / 5 | 75.78 / 7 | 75.50 / 11 | 72.62 / 110 | 71.23 / 167 | 63.59 / 304 |
| 15 | 74.45 / 40 | 74.74 / 66 | 74.11 / 73 | 31.35 / 680 | 22.72 / 771 | 18.45 / 824 |

**32-bit, mode 0**: accuracy (%) / classes different from float

| F | WISDM K=3 | WISDM K=5 | WISDM K=20 | PAMAP2 K=3 | PAMAP2 K=5 | PAMAP2 K=20 |
|---|---|---|---|---|---|---|
| 2 | 70.63 / 620 | 72.87 / 529 | 73.22 / 417 | 76.19 / 143 | 77.48 / 131 | 77.58 / 107 |
| 3 | 72.84 / 356 | 74.49 / 307 | 74.61 / 248 | 75.20 / 96 | 77.38 / 84 | 77.28 / 58 |
| 4 | 75.43 / 233 | 75.85 / 197 | 75.81 / 113 | 76.09 / 55 | 78.08 / 41 | 77.98 / 31 |
| 5 | 74.96 / 113 | 76.23 / 114 | 75.85 / 68 | 77.48 / 27 | 78.57 / 28 | 78.27 / 21 |
| 6 | 75.09 / 64 | 76.07 / 56 | 75.75 / 31 | 76.59 / 13 | 78.47 / 9 | 78.27 / 13 |
| 7 | 74.77 / 46 | 75.88 / 26 | 75.69 / 24 | 76.79 / 6 | 78.77 / 5 | 78.37 / 6 |
| 8 | 75.06 / 23 | 76.07 / 11 | 75.56 / 12 | 76.59 / 7 | 78.37 / 3 | 78.37 / 4 |
| 9 | 75.09 / 13 | 76.00 / 4 | 75.66 / 10 | 76.79 / 5 | 78.37 / 5 | 78.57 / 2 |
| 10 | 74.99 / 7 | 75.94 / 4 | 75.66 / 2 | 76.88 / 3 | 78.47 / 1 | 78.47 / 0 |
| 11 | 74.99 / 4 | 75.94 / 1 | 75.69 / 1 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 12 | 75.02 / 1 | 75.94 / 2 | 75.69 / 2 | 76.69 / 1 | 78.57 / 0 | 78.47 / 0 |
| 13 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 14 | 75.02 / 1 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 15 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 16 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 17 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 18 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 19 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 20 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 21 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 22 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 23 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 24 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 25 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 26 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 27 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 28 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 29 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 30 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |

**32-bit, mode 1**: accuracy (%) / classes different from float

| F | WISDM K=3 | WISDM K=5 | WISDM K=20 | PAMAP2 K=3 | PAMAP2 K=5 | PAMAP2 K=20 |
|---|---|---|---|---|---|---|
| 2 | 61.37 / 1049 | 61.18 / 993 | 57.07 / 1104 | 52.58 / 409 | 55.65 / 361 | 55.95 / 331 |
| 3 | 64.65 / 994 | 65.32 / 890 | 63.39 / 917 | 58.23 / 321 | 59.92 / 288 | 60.22 / 260 |
| 4 | 68.80 / 678 | 69.30 / 612 | 73.25 / 449 | 66.87 / 168 | 69.15 / 156 | 69.84 / 141 |
| 5 | 72.34 / 505 | 73.73 / 395 | 74.20 / 296 | 70.34 / 114 | 73.02 / 109 | 73.71 / 75 |
| 6 | 74.68 / 255 | 74.96 / 224 | 74.26 / 160 | 74.11 / 62 | 75.79 / 49 | 76.59 / 40 |
| 7 | 74.39 / 188 | 75.88 / 129 | 74.96 / 96 | 75.00 / 27 | 76.88 / 32 | 77.58 / 14 |
| 8 | 75.34 / 100 | 75.91 / 82 | 75.40 / 51 | 75.69 / 15 | 77.68 / 17 | 77.88 / 14 |
| 9 | 74.96 / 57 | 76.16 / 31 | 75.66 / 31 | 76.59 / 9 | 78.37 / 6 | 78.08 / 7 |
| 10 | 74.93 / 28 | 75.94 / 19 | 75.66 / 15 | 76.88 / 5 | 78.37 / 4 | 78.27 / 3 |
| 11 | 75.09 / 11 | 75.85 / 9 | 75.69 / 6 | 76.59 / 0 | 78.37 / 2 | 78.27 / 3 |
| 12 | 75.02 / 10 | 75.94 / 2 | 75.66 / 4 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 13 | 75.09 / 4 | 76.00 / 3 | 75.69 / 1 | 76.59 / 0 | 78.57 / 0 | 78.47 / 1 |
| 14 | 75.02 / 2 | 75.91 / 0 | 75.69 / 2 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 15 | 75.06 / 2 | 75.91 / 0 | 75.69 / 1 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 16 | 74.99 / 2 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 17 | 75.02 / 1 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 18 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 19 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 20 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 21 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 22 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 23 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 24 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 25 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 26 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 27 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 28 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.59 / 0 | 78.57 / 0 | 78.47 / 0 |
| 29 | 74.99 / 0 | 75.91 / 0 | 75.66 / 0 | 76.39 / 3 | 78.37 / 3 | 78.27 / 4 |
| 30 | 74.96 / 3 | 75.78 / 7 | 75.47 / 9 | 72.62 / 112 | 71.23 / 168 | 63.39 / 306 |

Float: WISDM K=3 74.99%, WISDM K=5 75.91%, WISDM K=20 75.66%, PAMAP2 K=3 76.59%, PAMAP2 K=5 78.57%, PAMAP2 K=20 78.47%

## Appendix B: One-Core ARM Studies

Generated by `cp3/scripts/analysis/arm_study_table.py` from the UART logs in `fpga/artifacts/runs/armflags/` (one run of 2 passes per configuration, median; WISDM K = 3 with 3163 queries, K = 5/20 in study 5, PAMAP2 K = 3/5/20 with 1008 queries in study 6; one Cortex-A9 at 667 MHz, `main_swbench.c`). Every build also has `-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math` and the CP2 defines, except `nofm16`, which drops `-ffast-math`. Columns: float = the original float code (the `KNN_BLK` builds replace it by `float_blk`); float_qb = query blocking (batch); fixed = fx16 mode 0 Q3.13 unless the defines say otherwise (`m1_16`: mode 1 Q4.12; `m0_32`, `m1_32`: 32-bit Q8.24). "vs base" divides the study-1 `-O3` times by the best float variant and by fixed.

Base (study 1, -O3): float 12.066 s, fixed 9.357 s per pass (WISDM K=3, 3163 queries, one A9); K=5 and K=20 rows (study 5) and PAMAP2 rows (study 6, p3/p5/p20) against their own -O3 base build (k5base, k20base, p3base, p5base, p20base).

| Tag | Study | Flags / defines | float | float_blk | float_qb | fixed | best float vs base | fixed vs base | checksums |
|---|---|---|---|---|---|---|---|---|---|
| base16 | arm_flag_study | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0` | 12.066 |  |  | 9.357 | 1.00x | 1.00x | OK |
| o2_16 | arm_flag_study | `-O2 DT=4 FX_FRAC=13 USE_SQRT=0` | 11.423 |  |  | 8.915 | 1.06x | 1.05x | OK |
| os16 | arm_flag_study | `-Os DT=4 FX_FRAC=13 USE_SQRT=0` | 16.470 |  |  | 28.470 | 0.73x | 0.33x | OK |
| unrl16 | arm_flag_study | `-O3 -funroll-loops DT=4 FX_FRAC=13 USE_SQRT=0` | 11.494 |  |  | 8.798 | 1.05x | 1.06x | OK |
| lto16 | arm_flag_study | `-O3 -flto DT=4 FX_FRAC=13 USE_SQRT=0` | 12.838 |  |  | 6.758 | 0.94x | 1.38x | OK |
| nofm16 | arm_flag_study | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0` | 16.288 |  |  | 9.362 | 0.74x | 1.00x | OK |
| pfa16 | arm_flag_study | `-O3 -fprefetch-loop-arrays DT=4 FX_FRAC=13 USE_SQRT=0` | 12.065 |  |  | 9.357 | 1.00x | 1.00x | OK |
| l2pf16 | arm_flag_study | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 KNN_L2PF=0x70000007` | 10.055 |  |  | 9.535 | 1.20x | 0.98x | OK |
| m1_16 | arm_flag_study | `-O3 DT=4 FX_FRAC=12 FX_MODE=1 USE_SQRT=0` | 12.055 |  |  | 10.142 | 1.00x | 0.92x | OK |
| m0_32 | arm_flag_study | `-O3 DT=3 FX_FRAC=24 USE_SQRT=0` | 12.057 |  |  | 31.840 | 1.00x | 0.29x | OK |
| m1_32 | arm_flag_study | `-O3 DT=3 FX_FRAC=24 FX_MODE=1 USE_SQRT=0` | 12.059 |  |  | 41.634 | 1.00x | 0.22x | OK |
| fnf16 | arm_study2 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF` | 11.495 |  |  | 6.628 | 1.05x | 1.41x | OK |
| ea16 | arm_study2 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_FUSED_SERIAL=1 KNN_EA=24 FX_EA=32 FX_ORDER=1` | 7.816 |  |  | 6.336 | 1.54x | 1.48x | OK |
| ea16b | arm_study2 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_FUSED_SERIAL=1 KNN_EA=8 FX_EA=8 FX_ORDER=1` | 8.320 |  |  | 4.938 | 1.45x | 1.89x | OK |
| qb8 | arm_study2 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=8` | 11.496 |  | 7.127 | 6.628 | 1.69x | 1.41x | OK |
| ltol2 | arm_study2 | `-O3 -flto DT=4 FX_FRAC=13 USE_SQRT=0 KNN_L2PF=0x70000007` | 9.038 |  |  | 6.470 | 1.34x | 1.45x | OK |
| ltol2ea | arm_study2 | `-O3 -flto DT=4 FX_FRAC=13 USE_SQRT=0 KNN_L2PF=0x70000007 FIXED_NF KNN_FUSED_SERIAL=1 KNN_EA=24 FX_EA=32 FX_ORDER=1` | 7.187 |  |  | 5.176 | 1.68x | 1.81x | OK |
| blk16 | arm_study2b | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16` |  | 6.777 |  | 6.626 | 1.78x | 1.41x | OK |
| blk32 | arm_study2b | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=32 KNN_VBYTES=16` |  | 8.262 |  | 6.628 | 1.46x | 1.41x | OK |
| blk16ea | arm_study2b | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=8` |  | 4.464 |  | 6.627 | 2.70x | 1.41x | OK |
| blk8 | arm_study3 | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=8 KNN_VBYTES=16` |  | 6.682 |  | 6.626 | 1.81x | 1.41x | OK |
| blk16ea4 | arm_study3 | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4 FX_EA=4 FX_ORDER=1` |  | 4.373 |  | 9.652 | 2.76x | 0.97x | OK |
| blk8ea8 | arm_study3 | `-O3 heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_BLK=8 KNN_VBYTES=16 KNN_EA=8 FX_EA=16 FX_ORDER=1` |  | 4.545 |  | 5.631 | 2.65x | 1.66x | OK |
| qb16 | arm_study3 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=16` | 11.495 |  | 13.242 | 6.628 | 1.05x | 1.41x | OK |
| qb32 | arm_study3 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=32` | 11.495 |  | 9.612 | 6.628 | 1.26x | 1.41x | OK |
| best | arm_study3 | `-O3 -flto heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 KNN_L2PF=0x70000007 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=8 FX_EA=8 FX_ORDER=1` |  | 4.418 |  | 4.519 | 2.73x | 2.07x | OK |
| qb8nu | arm_study4 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=8 KNN_QB_NOUNROLL=1` | 11.484 |  | 5.455 | 6.627 | 2.21x | 1.41x | OK |
| qb16nu | arm_study4 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=16 KNN_QB_NOUNROLL=1` | 11.526 |  | 7.446 | 6.626 | 1.62x | 1.41x | OK |
| qb32nu | arm_study4 | `-O3 DT=4 FX_FRAC=13 USE_SQRT=0 FIXED_NF KNN_QB=32 KNN_QB_NOUNROLL=1` | 11.496 |  | 7.220 | 6.628 | 1.67x | 1.41x | OK |
| pcasort | arm_study4 | `-O3 heap=0x800000 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1` |  | 4.485 |  |  | 2.69x |  | OK |
| pcasortf | arm_study4 | `-O3 heap=0x800000 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.384 |  |  | 5.06x |  | OK |
| pcasortfea | arm_study4 | `-O3 heap=0x800000 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1 KNN_EA=4` |  | 2.417 |  |  | 4.99x |  | OK |
| pcaf | arm_study4 | `-O3 heap=0x800000 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_PCA_F32=1` |  | 3.471 |  |  | 3.48x |  | OK |
| pcasortf4 | arm_study4 | `-O3 heap=0x800000 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=4 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.632 |  |  | 4.58x |  | OK |
| best4 | arm_study4 | `-O3 -flto heap=0x400000 DT=4 FX_FRAC=13 USE_SQRT=0 KNN_L2PF=0x70000007 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4 FX_EA=8 FX_ORDER=1` |  | 4.479 |  | 4.520 | 2.69x | 2.07x | OK |
| k5base | arm_study5 | `-O3 K=5 DT=4 FX_FRAC=13 USE_SQRT=0` | 13.488 |  |  | 10.792 | 1.00x | 1.00x | OK |
| k5blkea | arm_study5 | `-O3 heap=0x400000 K=5 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4` |  | 4.640 |  |  | 2.91x |  | OK |
| k5pca | arm_study5 | `-O3 heap=0x800000 K=5 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.629 |  |  | 5.13x |  | OK |
| k20base | arm_study5 | `-O3 K=20 DT=4 FX_FRAC=13 USE_SQRT=0` | 18.805 |  |  | 16.574 | 1.00x | 1.00x | OK |
| k20blkea | arm_study5 | `-O3 heap=0x400000 K=20 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4` |  | 5.494 |  |  | 3.42x |  | OK |
| k20pca | arm_study5 | `-O3 heap=0x800000 K=20 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 3.557 |  |  | 5.29x |  | OK |
| p3base | arm_study6 | `-O3 SCENARIO_FEATURES=2 K=3 DT=4 FX_FRAC=13 USE_SQRT=0` | 6.066 |  |  | 4.235 | 1.00x | 1.00x | OK |
| p3blkea | arm_study6 | `-O3 heap=0x800000 SCENARIO_FEATURES=2 K=3 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4` |  | 3.326 |  |  | 1.82x |  | OK |
| p3pca | arm_study6 | `-O3 heap=0x1000000 SCENARIO_FEATURES=2 K=3 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.154 |  |  | 2.82x |  | OK |
| p5base | arm_study6 | `-O3 SCENARIO_FEATURES=2 K=5 DT=4 FX_FRAC=13 USE_SQRT=0` | 6.355 |  |  | 4.647 | 1.00x | 1.00x | OK |
| p5blkea | arm_study6 | `-O3 heap=0x800000 SCENARIO_FEATURES=2 K=5 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4` |  | 3.388 |  |  | 1.88x |  | OK |
| p5pca | arm_study6 | `-O3 heap=0x1000000 SCENARIO_FEATURES=2 K=5 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.307 |  |  | 2.75x |  | OK |
| p20base | arm_study6 | `-O3 SCENARIO_FEATURES=2 K=20 DT=4 FX_FRAC=13 USE_SQRT=0` | 7.695 |  |  | 6.077 | 1.00x | 1.00x | OK |
| p20blkea | arm_study6 | `-O3 heap=0x800000 SCENARIO_FEATURES=2 K=20 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_EA=4` |  | 3.636 |  |  | 2.12x |  | OK |
| p20pca | arm_study6 | `-O3 heap=0x1000000 SCENARIO_FEATURES=2 K=20 DT=2 USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1` |  | 2.765 |  |  | 2.78x |  | OK |
