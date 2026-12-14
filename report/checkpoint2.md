# Project Report: Checkpoint 2

**Course:** Efficient Heterogeneous Computing (M.EIC033), M.Sc. in Informatics and Computing Engineering, FEUP, 2026/27  
**Project:** HAR-kNN (JACA Benchmark Suite), WISDM scenario, K=3, float, on a Zynq-7000 (ZedBoard)  
**Authors:** Luís Pedro Neto Fiunte (up202208819)

> **Conventions.** A *pass* is the classification of the whole WISDM test set (3163 queries against 7383 training points). *SW* is the ARM Cortex-A9 alone; *HW* is the ARM plus the FPGA accelerator. *HW-stream* starts the accelerator once per query (the streaming semantics of the original program); *HW-batch* starts it once for the whole test set. "(derived)" marks arithmetic on reported values. "(hypothesis)" marks an interpretation that our measurements do not prove. "(HLS estimate)" marks a Vitis HLS synthesis figure that was not measured on the board.

## Summary

* **What is offloaded.** The whole classification of a query: the 7383 distances, the top-3 selection and the vote (`get_3_NN` + `select_3_nearest` + `plurality_voting_3`, 99.9% of the time in the checkpoint 1 profile). The ARM keeps the min-max normalisation of each query and the packing of the data. The training set (1.3 MB) does not fit in the 630 KB of block RAM, so the accelerator streams it from the DDR for every query.
* **Two kernels.** `knn_v0` is a literal port of the baseline with interface pragmas only. `knn_v1` is a three-stage dataflow design (load, compute, store) with long AXI bursts on a dedicated 64-bit HP port, a balanced adder tree, the top-3 kept in registers, and one training point every 22 cycles (II = 22 = 44 floats per row / 2 floats per 64-bit beat).
* **Resources and clock (item 2.1.1).** After place and route, `knn_v1` uses 5954 LUT (11.2%), 8287 FF (7.8%), 5 BRAM36 (3.6%) and 14 DSP (6.4%) of the xc7z020. Timing is met at 100 MHz with a worst slack of +1.183 ns, so the maximum clock is about **113 MHz** (the reset fan-out limits it; the kNN datapath alone allows 114.5 MHz). `knn_v0` reaches about 103 MHz.
* **Latency (item 2.1.1).** `knn_v1`: 22 cycles per training point, 71 cycles of iteration latency, about 162.5 k cycles per query (HLS estimate), **162.5 k cycles measured on the board** (5.140 s per pass at 100 MHz, +0.05% over the II-based prediction). `knn_v0`: II = 44 in the HLS schedule, but **1.22 M cycles per query on the board** (165 cycles per training point), 3.6x worse than its HLS estimate, because its short 32-bit bursts on a single port expose the DDR latency (hypothesis).
* **Times and speedup (items 2.1.2 and 2.2).** SW: **11.42 s** per pass with the original serial code and 10.70 s with the best serial code of checkpoint 1. HW with `knn_v1`: **5.15 s** in both modes. Speedup **2.22x** over the original ARM code and **2.08x** over the best serial ARM code. `knn_v0` takes 38.61 s (0.30x, slower than the ARM).
* **Exactness.** In every valid run, the SW, HW-stream and HW-batch classes are identical (0 differences), the FNV-1a checksum of the classes is `C80B5E6030CFAFC9`, the same value as checkpoint 1 on the PC, and 2372 of 3163 instances are classified correctly (74.99%, as in checkpoint 1).
* **Why about 2x.** The accelerator is limited by memory: it reads 4.11 GB per pass at 800 MB/s, 99.95% of one 64-bit HP port at 100 MHz, that is one training point every 220 ns (derived). The A9 is limited mostly by computation (measured): with the training subset in L1 it still needs 352 ns (235 cycles) per training point, and streaming the full set from the DDR adds 47%, to about 489 to 519 ns. Its distance loop is NEON-vectorised by gcc, and checkpoint 1's best serial code changes the time per point by less than 7%.
* **Energy (estimate only).** Power could not be measured on the remote board. With Vivado's chip-level power estimate, the energy efficiency is about 0.165 inferences/mJ for the ARM alone and **0.347 inferences/mJ** with `knn_v1` (2.1x), against a measured throughput of 277 and 614 inferences/s.

---

## Experimental Setup

### Platform

| Component | Description |
| ----- | ----- |
| Board | Avnet/Digilent ZedBoard, Zynq-7000 SoC **xc7z020clg484-1**, in the lab machine `micro-03` (FEUP), used remotely |
| Processing system (PS) | 2x ARM Cortex-A9 MPCore at **666.7 MHz** (ARM PLL 33.33 MHz x 40 / 2, verified from the SLCR registers), NEON and VFPv3, L1 32 KB I + 32 KB D per core, 512 KB shared L2. Only core 0 is used |
| Memory | 512 MB DDR3 on the PS memory controller |
| Programmable logic (PL) | 53200 LUT, 106400 FF, 140 BRAM36 (630 KB), 220 DSP48E1 |
| PL clock | FCLK_CLK0 = **100 MHz** (IO PLL 1000 MHz / 5 / 2, verified from the SLCR registers) |
| PS-PL interfaces | M_AXI_GP0 (ARM to accelerator registers, AXI-Lite); S_AXI_HP0 and S_AXI_HP1 (accelerator to DDR, 64 bit each, through AXI Interconnect IPs) |
| Tools | AMD Vitis HLS / Vivado / Vitis **2025.1.1** (unified installation), batch mode only. ARM compiler `arm-none-eabi-gcc` 13.3.0 (Xilinx build), standalone (bare-metal) BSP, system-device-tree flow |
| Lab host | `micro-03`: AlmaLinux 8.10, 8 cores, 30 GB RAM. Reached from a laptop over the U.Porto GlobalProtect VPN and SSH. Every step (HLS, Vivado, platform and application build, FPGA programming, ELF download, UART capture) runs from scripts, without the GUI |
| Timer | A9 global timer, 333.3 MHz (CPU clock / 2), read with `XTime_GetTime`. Verified on the board: 2.00 CPU cycles per timer tick, and the board times of each phase agree with host wall-clock timestamps of the UART lines to within 1 ms |

The 64-bit HP ports run at the PL clock, so one port moves at most 8 B x 100 MHz = 800 MB/s (derived).

### Benchmark and dataset

| Scenario | K | Data type | Classes | Features (d) | Training (n) | Test (m) |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| WISDM | 3 | float | 6 | 43 | 7383 | 3163 |

The assignment's table for checkpoints 2 and 3 lists 4336 training and 1082 test instances for WISDM, but the program and data files provided by the course, and the assignment's own sample output, use 7383 and 3163. As in checkpoint 1, we follow the provided code and data. The work per pass is 3 x 43 x 7383 x 3163 = 3.01 GFLOP (derived). The training set takes 7383 x 172 B = 1.27 MB as floats (derived; 176 B per point with the class id and alignment), which fits neither in the A9's 512 KB L2 nor in the 630 KB of block RAM of the PL.

### Tool flow

| Step | Script (repository `fpga/`) | Output |
| ----- | ----- | ----- |
| HLS (C synthesis + IP packaging) | `v++ -c --mode hls --config hls/hls_config_v{0,1}.cfg` (part xc7z020clg484-1, 10 ns, 12% uncertainty) | IP + `csynth.rpt` |
| Block design, bitstream, XSA | `scripts/build_hw.tcl` (Vivado batch): Zynq PS7 with the ZedBoard preset, the kernel, GP0 to the control registers, each `m_axi` port of the kernel to its own HP port, automatic address assignment (registers at `0x4000_0000`, 64 KB) | `.bit`, `.xsa`, utilisation, timing and power reports |
| Platform + application | `scripts/build_app.py` (Vitis Python API) | standalone BSP with the generated driver, `knn_app_*.elf` |
| Board run | `scripts/run_board.sh` + `run_board.tcl` (xsdb): system reset, program the PL, `ps7_init`, download the ELF, run, and capture the UART (`/dev/ttyACM0`, 115200 baud) with a host timestamp on every line | `artifacts/runs/uart_*.log` |
| Figures | `scripts/export_bd.tcl` (Vivado on a virtual X display), `scripts/plot_times.py` | `report/media/cp2_*.png` |

Figure 1 shows the block design of the `knn_v1` system.

![Figure 1: Block design of the knn_v1 system (Vivado 2025.1.1). The Zynq PS7 controls the accelerator through M_AXI_GP0 and the ps7_0_axi_periph interconnect (s_axi_CTRL_BUS, base address 0x4000_0000). The accelerator reads the training set through m_axi_gmem0, axi_mem_intercon and S_AXI_HP0, and reads the queries and writes the classes through m_axi_gmem1, axi_mem_intercon_1 and S_AXI_HP1. Everything runs on FCLK_CLK0 (100 MHz) with the reset of rst_ps7_0_100M.](media/cp2_block_design.png){width=100%}

### Measurement harness (`fpga/arm/main_arm.c`)

The application replaces the project's `main.c`. It uses `knn.c`, `utils.c` and `features.c` of the project unchanged, with the data embedded in the executable (`READ=2`), as in checkpoint 1.

* **SW** runs the project code exactly as `main.c` does in streaming mode: for each query, min-max normalisation (`minmax_normalize_point`) and `knn_classifyinstance_3`. One untimed warm-up query runs first, then one timed pass (a pass takes about 11 s on the A9).
* **HW-stream**, for each query: normalisation, packing into the kernel's row layout, `Xil_DCacheFlushRange` of the row, kernel start, polling of `ap_done`, `Xil_DCacheInvalidateRange` of the result, and reading the class. The time therefore includes everything the SW loop does per query plus every cost of using the accelerator.
* **HW-batch**: normalise and pack all queries, one flush (*ARM prep*), then one kernel start for the whole test set and one invalidate (*kernel*). *Total* = prep + kernel.
* The training set is packed and flushed once, before any timed region (packing takes 1.1 ms and the flush 0.6 ms, not included in the HW times).
* HW-stream and HW-batch are run 5 times each per execution, and the median is reported. Each configuration was executed 3 times (twice for `knn_v0`), with fresh FPGA programming and ELF download each time. The tables report the median of those executions.
* Compilation: `-O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math`, defines `K=3 DT=2 SPECIALIZED=1 SCENARIO_FEATURES=1 NUM_FEATURES=43 READ=2 DIMEM=0 STREAMING=1`, no OpenMP. The program prints at start that optimisation, NEON and fast-math are active. *Best serial* adds `KNN_FUSED_SERIAL=1 FIXED_NF KNN_ROWS2=1` (checkpoint 1's best serial version). `-ffast-math` cannot change the normalised values: no WISDM feature has max = min, so the division by zero that the `isnan`/`isinf` guards handle never happens.

### Exactness policy

As in checkpoint 1, *exact* means **identical predicted classes for all test instances**. On the board this is checked in two ways: the HW classes are compared one by one with the SW classes of the same execution, and the FNV-1a checksum of the class array is compared with the checkpoint 1 value for WISDM, K=3 (`14414718799558193097` = `0xC80B5E6030CFAFC9`, identical for float and double on the PC). The summation order of the distance differs between the kernels and the C code (adder tree in `knn_v1`, sequential in `knn_v0` and on the ARM), so distances may differ in the last bits; the classes do not.

Before the board, both kernels were checked in C simulation with `fpga/hls/tb_knn.cpp`, which compares them with a copy of the baseline's serial K=3 path (distance in the original order, `select_3_nearest` with its in-place copy, `plurality_voting_3`) on synthetic clustered data, and adds hand-made corner cases (queries on training points 0 and 1, a case where the in-place copy changes the vote, duplicate training points with different classes, ties decided by the index). On the lab machine, built with g++ 8.5 (`-O2 -ffp-contract=off`), it passes for n x m = 4336 x 1082, 7383 x 3163 (two seeds) and 2000 x 500: 0 mismatches for `knn_v0`, `knn_v1` in batch mode and `knn_v1` in streaming mode, with checksums equal to the reference. The Vitis HLS C-simulation step of the `knn_v1` component (`vitis-run --mode hls --csim`) also reports `TEST PASSED` and 0 errors (`fpga/artifacts/hls/`). Co-simulation of the RTL was not run; the board runs replace it.

---

## 2.1 Offloading Analysis and Accelerator Design

### 2.1.0 What to offload

Checkpoint 1 showed that `get_3_NN` takes 96.6% of the time and 99.9% together with `select_3_nearest`. Per query, the work is n = 7383 independent distances of d = 43 features, followed by a selection of the 3 smallest and a vote of 3 labels. We considered the following partitions.

| # | Alternative | Data moved per query | Assessment |
| ----- | ----- | ----- | ----- |
| A | Distances only on the FPGA, selection and vote on the ARM | in: query (176 B) + training set; out: 7383 distances (29.5 KB) | The ARM still scans 7383 values per query and must invalidate 29.5 KB of cache per query. Rejected |
| **B** | **Distances + top-3 + vote on the FPGA (chosen)** | in: query + training set; out: **one 32-bit class** | Moves the whole hotspot. The top-3 fits in registers and can be fused with the distance loop |
| C | B + the min-max normalisation on the FPGA | as B, plus min/max tables | Normalisation is 43 operations per query: on the ARM it costs 1.8 us per query (0.1% of the HW time, measured as HW-batch prep). Not worth the logic |
| D | Keep the training set in on-chip BRAM | training set read once per call | Does not fit: 1.27 MB of features against 630 KB of BRAM (half precision would still need 635 KB and would change the results). Partial caching is a checkpoint 3 candidate |
| E | Process several queries per sweep of the training set | training set read once per P queries | Conflicts with the streaming semantics of the program (queries arrive one at a time). Checkpoint 3 candidate, Section 4 |

We chose B, and both kernels implement the whole `knn_classifyinstance_3` for a set of queries. Because a training row is not reused within a query, the accelerator has to stream the training set from the DDR for every query: its speed is bounded by the PS-PL memory bandwidth from the start of the design.

### DDR data layout (both kernels)

Every row (training point or query) is 44 consecutive 32-bit slots: the 43 features as IEEE-754 floats, already normalised, then the class id as a raw `uint32` in slot 43 (training rows only). With 64-bit memory words, a row is 22 words. The class travels with its features, so the top-3 registers can carry (distance, index, class) without a second memory port or a random access. The ARM packs the training set once and each query when it arrives. The output is one `uint32` class per query.

### V0: naive port (`fpga/hls/knn_v0.cpp`)

A literal port of the baseline's serial path: for each query, a loop over the training points with an inner loop over the 43 features (`distance += diff * diff`, then `sqrtf`), the distances stored in a local array `dist_points[8192]`, a second pass that selects the 3 smallest (`select_3_nearest`, including its in-place copy), and the vote. The only pragmas are the interfaces: one `m_axi` bundle `gmem` for all three arrays (32-bit floats) and the AXI-Lite control bundle `CTRL_BUS`. Vitis HLS still applies two automatic optimisations: it pipelines the training-point loop and fully unrolls the 43-feature loop inside it.

### V1: optimised (`fpga/hls/knn_v1.cpp`)

* **Dataflow** (`#pragma HLS DATAFLOW`) of three stages connected by FIFOs (`hls::stream`): *load* reads the DDR with plain sequential loops (II=1 per word), so the tool infers long AXI bursts; *compute* consumes one training row per iteration; *store* performs the vote and writes one word per query. The three stages overlap: the next training row is loaded while the current one is computed, and the vote of a query overlaps the scan of the next one.
* **Memory interfaces.** The training set has its own bundle `gmem0` (connected to HP0, 64-bit words, bursts of up to 64 beats, 16 outstanding reads). Queries and results share `gmem1` on HP1, which carries 0.01% of the traffic (derived).
* **II = 22.** The compute loop is `PIPELINE II=KNN_W` with `KNN_W` = 44 slots / 2 floats per 64-bit word = 22. One HP port delivers one 64-bit word per cycle, so a smaller II would only starve on the input stream. Within the 22 cycles, HLS shares the operators: 2 subtractors, 2 multipliers and 2 adders (14 DSP) are enough for 43 subtractions, 43 multiplications and 42 additions per point.
* **No loop-carried floating-point accumulation.** The 43 squared differences are summed by an explicit balanced adder tree (a C++ template, depth 6). The fadd latency only lengthens the pipeline, it never limits the II. In V0 the same sum is a chain of 43 dependent fadds (247-cycle iteration latency).
* **Top-3 in registers.** A sorted insertion into three (distance, index, class) register triplets, written as three parallel comparisons on the old values plus selects. A strict `<` on an ascending scan means that the lowest index wins ties, as in the baseline. The fusion removes V0's second pass over a distance array.
* **No square root.** The ranking by squared distance is the same (checkpoint 1 verified that dropping `sqrt` keeps every class); this removes the square-root operator from the pipeline (in V0 it is an 11-cycle fabric `fsqrt`). V0 keeps it.
* **Baseline quirk.** `select_3_nearest` copies the winners in place, so when a true neighbour is training point 0 or 1 a later slot reads an already overwritten value. `KNN_BASELINE_QUIRK=1` reproduces this in the class registers (checkpoint 1 found no WISDM query affected; the switch keeps the kernel equivalent to the baseline in every case).

The design applies the concepts of the course checklist directly: loop pipelining with an explicit II, removal of a loop-carried dependence (adder tree instead of an accumulation), complete array partitioning of the query and of the top-3 registers, unrolling of the feature loop, dataflow with streams between functions, burst-friendly sequential accesses and separate `m_axi` bundles.

![Figure 2: Architecture of knn_v1 (drawn from fpga/hls/knn_v1.cpp). Three DATAFLOW stages connected by FIFOs. load_stage reads the query and then the whole training set from the DDR for every query (HP0 for the training rows, HP1 for the query). compute_stage consumes one training row every 22 cycles (2 floats per 64-bit word); HLS shares 2 subtractors, 2 multipliers and 2 adders over those cycles, the 43 squares are summed by a balanced adder tree, and the top 3 stay in registers. store_stage votes and writes one class per query.](media/dia_knn_v1.svg){width=100%}


### HLS optimisation ladder from V0 to V1 (added after Checkpoint 3)

To show what each change contributes, `fpga/hls/knn_ladder.cpp` builds the steps between V0 and V1, one change at a time (`scripts/run_ladder.sh`).
- Steps 2–5 passed C-sim against V0 without sqrt: 0 of 300 classes differ, on synthetic data with ties.
- The figures are HLS estimates for WISDM (7383 training points, 100 MHz target). Only V0 and V1 were built and measured on the board.
- Reports: `fpga/artifacts/hls_ladder/`.

**Table 3b: HLS ladder (estimates; cycles per query = all loops for one query)**

"≈": derived. V0's loops have runtime trip counts, so HLS prints "?" for them: 7383 × 44 (distances) + 7383 × 2 (selection pass) = 340 k cycles. BRAM in 18 Kbit units.

| Step | Change against the previous step | Point loop: II / iteration latency (cycles) | Cycles per query (HLS) | BRAM18 | DSP | FF | LUT | Est. clock (ns) |
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- |
| 0 | V0 as built (sqrt, one `gmem` bundle, `dist_points` array + selection pass) | 44 / 247 (auto-pipelined) | ≈ 340 k; **board: 1.22 M** (165 per point) | 22 | 7 | 12,152 | 10,340 | 9.52 |
| 1 | no square root | 44 / 235; selection pass II 2 | ≈ 340 k | 22 | 7 | 12,120 | 10,340 | 9.52 |
| 2 | selection fused into the scan (3 registers), query on chip, training set and queries on two bundles | not pipelined: feature loop II 6, 291 per point | 2,148 k | 4 | 5 | 4,627 | 4,587 | 8.80 |
| 3 | `PIPELINE` of the point loop, feature loop unrolled, sequential sum | 44 / 231 | 325 k | 4 | 7 | 8,166 | 6,438 | 9.52 |
| 4 | 64-bit ports (2 floats per beat) | 22 / 231 | 162.6 k | 8 | 14 | 10,576 | 8,591 | 9.45 |
| 5 | balanced adder tree instead of the sequential sum | 22 / 71 | 162.5 k | 8 | 14 | 7,650 | 7,468 | 9.45 |
| 6 | V1 = step 5 + `DATAFLOW` (load / compute / store) | 22 / 71 | 162.5 k; **board: 162.9 k** | 16 | 14 | 8,687 | 8,618 | |

![Figure 3: The HLS ladder of Table 3b: cycles per query (log scale) and kernel resources (HLS estimates) at each step from knn_v0 to knn_v1. Hollow circles are measured on the board: knn_v0 needs 1.22 M cycles per query, 3.6 times its HLS estimate, while knn_v1 matches its estimate (162.9 k against 162.5 k).](media/fig_cp2_hls_ladder.svg){width=100%}

* **V0 is slow on the board because it gets no bursts, not because of its schedule.** HLS schedules V0's point loop at II 44. But training set and queries share one bundle, so the tool reports "could not burst due to multiple potential reads to the same bundle" and "stride is incompatible" (`hls_ladder/step1/csynth.rpt`, M_AXI burst section). Every read then pays the DDR latency: 165 cycles per point on the board, 3.6× the schedule (44 + 2 cycles per point). From step 2 on, the training set has its own bundle, and the tool infers one read burst per query over the whole point loop.
* **Fusing alone made the estimate worse** (step 2: 2.15 M cycles). Without V0's array, the tool no longer pipelines the point loop automatically, only the 43-feature loop, whose float accumulation limits it to II 6. The explicit `PIPELINE` of the point loop is the change that matters (step 3: 325 k).
* **The port width halves the time** (step 4). With 32-bit reads, 44 slots need 44 cycles; 64-bit beats need 22, the rate one HP port delivers at 100 MHz.
* **The adder tree does not change the II** once the point loop is pipelined: the sequential sum is a long chain inside one iteration, not across iterations. It shortens the pipeline from 231 to 71 cycles and saves 28% of the FFs. It matters when the accumulation is loop-carried, as in step 2.
* **`DATAFLOW` adds nothing to the estimate** for one query. In V1 it separates the plain sequential load loops, which keep the bursts robust, from the compute loop, and lets the next query's load overlap the current one.
---

## 2.1.1 Resources, Maximum Clock Frequency and Latency

### Resources

**Table 1: HLS estimates (Vitis HLS 2025.1.1, xc7z020, 10 ns target with 12% uncertainty)**

| Kernel | BRAM18 | DSP | FF | LUT | HLS timing estimate |
| ----- | ----- | ----- | ----- | ----- | ----- |
| `knn_v0` | 22 (7%) | 7 (3%) | 12152 (11%) | 10340 (19%) | -0.72 ns slack |
| `knn_v1` | 16 (5%) | 14 (6%) | 8687 (8%) | 8620 (16%) | -0.65 ns slack |

**Table 2: post-implementation utilisation (Vivado 2025.1.1, after place and route)**

| Design | Instance | LUT | FF | BRAM36 | DSP |
| ----- | ----- | ----- | ----- | ----- | ----- |
| `knn_v1` system | whole design | 6623 (12.45%) | 9151 (8.60%) | 5 (3.57%) | 14 (6.36%) |
| | `knn_v1_0` | 5954 (11.2%) | 8287 (7.8%) | 5 (3.6%) | 14 (6.4%) |
| | 3 AXI interconnects | 653 | 831 | 0 | 0 |
| `knn_v0` system | whole design | 7724 (14.52%) | 13393 (12.59%) | 10.5 (7.50%) | 7 (3.2%) |
| | `knn_v0_0` | 6889 (12.9%) | 12329 (11.6%) | 10.5 | 7 (3.2%) |

The HLS figures overestimate the logic (8620 against 5954 LUT for `knn_v1`). `knn_v1` is smaller than `knn_v0` in every resource except DSP: the adder tree and operator sharing need 14 DSP, while V0 serialises everything through 4 floating-point units (2 add/sub, 1 multiplier, 1 square root). V0's distance array (8192 entries) and its AXI adapter account for its larger BRAM use (hypothesis). The design uses at most 14.5% of any PL resource, so there is ample room for replication in checkpoint 3.

### Maximum clock frequency

**Table 3: timing after place and route at 10 ns (100 MHz)**

| Design | WNS | Fmax = 1 / (10 ns - WNS) | Critical path |
| ----- | ----- | ----- | ----- |
| `knn_v1` system | +1.183 ns | **113.4 MHz** | reset fan-out from `rst_ps7_0_100M` into the read buffer of `gmem0` (8.16 ns, 93% routing, 1 logic level) |
| `knn_v1`, worst path not starting at the reset | +1.267 ns | 114.5 MHz | inside a DSP-based float adder of the compute loop (`fadd_..._full_dsp`) |
| `knn_v0` system | +0.271 ns | **102.8 MHz** | from the BRAM of the `gmem` read buffer to a register of the datapath |

Hold timing is met (WHS +0.019 ns for `knn_v1`). Fmax is the usual estimate from the slack of a 100 MHz implementation. A build at a higher target clock was not tried; it would re-place the design and could give a somewhat different value. The board ran at 100 MHz.

### Latency

**Table 4: latency in clock cycles (100 MHz)**

| | `knn_v0` | `knn_v1` |
| ----- | ----- | ----- |
| Cycles per training point (loop II, HLS) | 44 (II violation: one 32-bit `gmem` port for 87 reads per point) | **22** |
| Iteration latency of the distance loop (HLS) | 247 (sequential fadd chain + sqrt) | **71** (adder tree, no sqrt) |
| Top-3 selection | separate loop over the distance array, II = 2 (carried compare dependence), 5-cycle iteration | fused into the distance loop, registers |
| Cycles per query, HLS | not reported (variable loop bounds); ≈ 339.8 k by hand: 7382 x 44 + 247 + 7379 x 2 + 5 (derived) | ≈ 162.5 k: 7382 x 22 + 71 + query load (derived from the report) |
| Cycles per query, **measured on the board** | **1 220 529** (38.605 s / 3163 x 100 MHz, derived) | **162 502** (5.139945 s / 3163 x 100 MHz, derived) |
| Cycles per training point, measured | 165.3 | 22.01 |
| Pass of 3163 queries | 1.075 G cycles (HLS-based estimate) / **3.861 G cycles measured** | 513.75 M (prediction n x m x 22) / **514.0 M measured** (+0.05%) |

`knn_v1` delivers on the board exactly what its schedule predicts: 22.01 cycles per training point, the remaining 0.05% being pipeline fill, the query load and the start/stop of each query. `knn_v0` is 3.6x slower than its own HLS schedule (hypothesis for the cause in Section 2.2).

![Figure 4: Vitis HLS Schedule Viewer of the knn_v1 distance loop (compute_stage_Pipeline_VITIS_LOOP_120_5), Vitis 2025.1.1 unified IDE on the lab machine. Rows are operations, columns are clock cycles of one loop iteration. Each cycle reads one 64-bit word of the training row (w_19 in cycle 20, w_20 in cycle 21, and so on); its two floats then go through a subtraction (diff, fsub, about 5 cycles) and a multiplication (mul57, fmul, about 4 cycles), and the products enter the adder tree (fadd). The iteration takes 71 cycles but a new one starts every 22 (II = 22), so about three training rows are in flight at once.](media/hls_sched_v1.png){width=100%}

---

## 2.1.2 Execution Times (ARM only vs ARM + FPGA)

**Table 5: time per pass (whole test set, 3163 queries), median of 3 executions (2 for `knn_v0`)**

| Configuration | ARM baseline in the same executable | Time per pass | Per query | Throughput |
| ----- | ----- | ----- | ----- | ----- |
| SW, original serial code | | **11.422 s** | 3611 us | 277 inferences/s |
| SW, checkpoint 1 best serial code | | **10.697 s** | 3382 us | 296 inferences/s |
| SW, original serial code, no sqrt (`USE_SQRT=0`, as the kernel) | | 11.612 s | 3671 us | 272 inferences/s |
| SW, checkpoint 1 best serial code, no sqrt | | 9.991 s | 3159 us | 317 inferences/s |
| HW `knn_v1`, HW-stream (one start per query) | 11.422 s | **5.152 s** | 1629 us | 614 inferences/s |
| HW `knn_v1`, HW-batch total | 11.422 s | **5.146 s** | 1627 us | 615 inferences/s |
| of which ARM prep (normalise + pack + flush) | | 0.006 s | 1.8 us | |
| of which kernel (start to results visible) | | 5.140 s | 1625 us | |
| HW `knn_v0`, HW-stream | 11.696 s | 38.615 s | 12 208 us | 82 inferences/s |
| HW `knn_v0`, HW-batch total | 11.696 s | 38.611 s | 12 207 us | 82 inferences/s |

Per-query and throughput columns are derived from the pass time. The two no-sqrt rows were measured later (2026-12-12, mean of 2 executions each, logs `uart_knn_app_{base,best}_ns_run*` in `artifacts/runs/`), because the kernel has no square root while the baselines above keep it. Dropping `sqrt` makes the best serial code 7% faster but the original code 1.7% slower; the classes are the same. The `knn_v1` HW times do not depend on the ARM code, and they are the same in every execution to within 40 us (Appendix B); the `knn_v0` HW times differ by 0.16% between its two executions. The SW times vary by 0.09% between the three executions of the same build. The `knn_v0` executable measures its own SW baseline 2.4% slower (11.696 s in both executions) than the `knn_v1` executables, with identical ARM code and compiler flags; the binary differs only in the driver. We attribute this to a different placement of code and data in memory (hypothesis, not investigated). Figure 5 summarises the times.

![Figure 5: Time per pass on the ZedBoard (WISDM, K=3, float) and speedup over the original ARM code. Blue: ARM Cortex-A9 only. Orange: ARM plus the FPGA kernel.](media/cp2_times.png){width=95%}

---

## 2.2 Evaluation of the HW/SW System and Speedup

**Table 6: speedup of the HW/SW system over the ARM alone**

| HW/SW configuration | over the original serial ARM code | over checkpoint 1's best serial ARM code |
| ----- | ----- | ----- |
| `knn_v1`, HW-stream (streaming semantics) | **2.22x** | **2.08x** |
| `knn_v1`, HW-batch total | 2.22x | 2.08x |
| `knn_v1`, kernel only | 2.22x | 2.08x |
| `knn_v0`, HW-batch total | 0.30x (against its own SW baseline: 0.30x) | 0.28x |
| `knn_v1`, HW-stream, against the no-sqrt ARM baselines | 2.25x | 1.94x |

All speedups are ratios of medians (derived).

**The accelerator is bound by memory bandwidth (derived).** Per pass, the training data read is 7383 rows x 176 B x 3163 queries = 4.11 GB. The kernel reads it in 5.140 s, that is **800 MB/s, 99.95% of one 64-bit HP port at 100 MHz**. Its II of 22 cycles per row is exactly the time the port needs to deliver a 176 B row, and the board confirms it to 0.05%. Its arithmetic (14 DSP, 11% of the LUTs) is not the limit.

**The ARM is bound mostly by computation (measured).** To check whether the A9 waits on memory, the application has an optional timing mode (`-DMEMTEST=1`) that classifies the first 300 queries (normalised beforehand) against training subsets of growing size, so that the subset fits in the L1 data cache (32 KB), in the L2 (512 KB), or in neither (Table 7). These classifications use a subset of the training set, so they are timing measurements only.

**Table 7: ARM time per (query x training point) against the size of the training subset (best of 3 repetitions, 300 queries, 176 B per point)**

| Training points | Subset size | Fits in | Original serial code: ns (CPU cycles) per point | Best serial code: ns (CPU cycles) per point |
| ----- | ----- | ----- | ----- | ----- |
| 100 | 17 KB | L1 | 352.0 (235) | 341.0 (227) |
| 150 | 25 KB | L1 | 350.5 (234) | 337.6 (225) |
| 500 | 85 KB | L2 | 371.4 (248) | 374.4 (250) |
| 1000 | 171 KB | L2 | 374.8 (250) | 378.6 (252) |
| 2000 | 343 KB | L2 | 375.5 (250) | 377.9 (252) |
| 2500 | 429 KB | L2 | 375.8 (251) | 377.7 (252) |
| 3500 | 601 KB | DDR | 444.0 (296) | 429.5 (286) |
| 5000 | 859 KB | DDR | 495.2 (330) | 480.6 (320) |
| 7383 (all) | 1268 KB | DDR | 518.6 (346) | 504.5 (336) |

![Figure 6: ARM time per (query × training point) against the size of the training subset (Table 7; log x axis). The time is flat while the subset fits in L1 or L2 and rises once it spills to the DDR: +47% from L1 to the full training set (1268 KB).](media/fig_cp2_memtest.svg){width=100%}

Cycles = ns x 0.667 GHz (derived). With all the data in L1, the A9 still needs about 235 cycles per training point (5.5 cycles per feature), although gcc reports that the distance loop is vectorised with 16-byte NEON vectors in both variants (`-fopt-info-vec`). Moving the training set out of L1 and L2 into the DDR adds 47% (352 to 519 ns per point), so about two thirds of the SW time is computation and one third is waiting for memory (derived). Why the vectorised loop needs 235 cycles per point (NEON latency of the accumulation, the separate selection pass, the square root) was not analysed at the instruction level for Checkpoint 2; Table 7b below (added after Checkpoint 3) does it. Checkpoint 1's source transformations, which made the vectorised loop about 1.5x faster on the PC (5.4x against 3.5x for the flags alone, WISDM, K=3, double, derived), change the time per point by at most 4% on the A9 in every regime. The absolute values of Table 7 are up to 6% above those of the full SW pass (489 ns per point): this mode uses a different binary and only the first 300 queries, so only the trends are used.

**Instruction-level analysis of the A9 loop (added after Checkpoint 3, measured).** `fpga/arm/main_a9lat.c` reads the A9's PMU cycle counter. It times instruction chains, and the distance loop on 64 training points that stay in L1 (11 KB) (`fpga/artifacts/runs/uart_knn_app_a9lat_run1.log`; disassembly of the original loop in `fpga/artifacts/a9/get_3_NN_base_ns.dis`).

**Table 7b: Cortex-A9 cycles, one core at 667 MHz**

| Instruction | Dependent chain: cycles per instruction (latency) | Four independent chains: cycles per instruction |
| ----- | ----- | ----- |
| `vmla.f32` q (4 lanes, NEON) | 9.0 | 2.25 |
| `vmla.f32` d (2 lanes, NEON) | 9.0 | |
| `vadd.f32` q | 4.0 | |
| `vsub.f32` q | | 2.0 |
| `vmla.f32` s (scalar, VFP) | 5.0 | 1.25 |

| Distance loop, 43 features, data in L1 | Cycles per training point |
| ----- | ----- |
| C loop of `knn.c` (GCC: one vector accumulator, feature count known only at run time) | 186 |
| NEON intrinsics, one accumulator | 212 |
| NEON intrinsics, four independent accumulators | 133 |
| Blocked layout: 16 training points in four q registers, one query value broadcast (CP3 `knn_blk.h`) | **77** |

* **The loop is bound by the latency of one accumulator.** GCC turns the 43 features into ten 4-lane NEON chunks plus 3 scalar VFP features. All ten `vmla.f32` add into the same register (`q8`), so each one waits 9 cycles for the previous one: 90 cycles per point. The scalar tail adds a chain of 3 × 5 cycles after a NEON-to-VFP transfer, and the horizontal sum adds 2 × 4 cycles.
* **The rest is overhead of the runtime feature count.** The feature count is a run-time argument, so every chunk has a compare and branch, and reloads the query pointer from the stack. The original application's 235 cycles also include the separate selection pass over the 7383 distances (`select_3_nearest`).
* **Independent accumulators help, and transposing the data helps more.** Four accumulators cut the time to 133 cycles. With the blocked layout, every instruction works on 4 training points: there is no horizontal sum and no tail, and the query is a broadcast scalar. That gives 77 cycles, 2.4× the original loop. The same layout plus early abandoning brought one A9 core from 11.61 s to 4.37 s per pass, and PCA pruning to 2.38 s (Checkpoint 3 report, Section 9.1).

**Where the speedup comes from (derived).** The kernel processes one training point every 22 cycles at 100 MHz (220 ns) and overlaps everything else; the A9 needs about 489 ns per point in the full pass. The ratio, 489 / 220 = 2.2, is the measured speedup. Raising it requires more training points per cycle on the FPGA (more bandwidth or more reuse per byte, Section 4), not a faster ARM.

**Cost of using the accelerator per query.** HW-stream (one start per query, everything per query on the ARM) is only 11.6 ms slower per pass than the kernel-only time of HW-batch (5.152 s against 5.140 s), that is **3.7 us per query** (derived) for normalisation, packing, flush, start, polling, invalidate and read-back, against 1625 us of kernel time per query. The streaming use case is thus as fast as the batch use case, and the speedup does not need a batch of queries.

**Why `knn_v0` is slow on the board.** Its HLS schedule promises 44 cycles per training point, but the board shows 165 (derived). V0 reads 87 32-bit words per training point through one port: the 43 query features (re-read from the DDR for every training point), the 43 training features and the class, in bursts of 43 that cannot be chained across rows ("stride is incompatible" in the HLS burst report). HLS schedules the loop assuming a fixed short memory latency. On the board each short burst pays the round trip through the interconnect and the DDR controller, which the shallow pipeline cannot hide (hypothesis; 87 x 4 B per 1.653 us is 211 MB/s, about a quarter of the port's capacity, derived). V1 avoids this with long sequential bursts on a dedicated port, 16 outstanding reads and a FIFO between load and compute, and it reaches the scheduled rate. The lesson is that for memory-bound HLS loops, the latency in the synthesis report is a lower bound that holds only if the memory access pattern keeps the port busy.

**Energy (estimate only).** The ZedBoard has no power sensor that can be read remotely (its 12 V current-sense header needs a meter on site), so board power was not measured. Vivado's vectorless estimate of the chip gives 1.768 W for the `knn_v1` system: 1.537 W for the PS7 (ARM cores, caches, DDR controller), 0.087 W of PL dynamic power (logic, clocks, signals, BRAM and DSP of the kernel and the interconnects) and 0.144 W of static power. For the ARM-only runs we take the same chip without the PL dynamic power (1.681 W). With these powers and the measured times:

**Table 8: estimated energy per pass and energy efficiency (chip-level power from Vivado, not measured; times measured)**

| Configuration | Throughput (measured) | Power (Vivado estimate) | Energy per pass (estimate) | Energy efficiency (estimate) |
| ----- | ----- | ----- | ----- | ----- |
| SW, original serial code | 276.9 inferences/s | 1.681 W | 19.2 J | 0.165 inferences/mJ |
| SW, checkpoint 1 best serial code | 295.7 inferences/s | 1.681 W | 18.0 J | 0.176 inferences/mJ |
| HW `knn_v1`, HW-stream | 614.0 inferences/s | 1.768 W | 9.1 J | **0.347 inferences/mJ** |
| HW `knn_v0`, HW-batch | 81.9 inferences/s | 1.768 W | 68.3 J | 0.046 inferences/mJ |

The estimate does not depend on the workload (vectorless), excludes the DDR chips, the regulators and the rest of the board, and therefore only shows that the energy per pass falls roughly in proportion to the time (2.1x for `knn_v1`, derived). A real measurement (current-sense header or a power meter on the 12 V input) is left for checkpoint 3.

**Context.** For scale, the i7-7700K of checkpoint 1 runs the same original float code (WISDM, K=3) in 0.55 s per pass (checkpoint 1, session 4), 21x faster than the A9 and 9x faster than the ZedBoard with `knn_v1` (derived). The FPGA design is not meant to beat a desktop CPU in checkpoint 2; it is the baseline for the optimisations of checkpoint 3.

---

## 3. Discussion

Offloading the whole classification (distances, top-3 and vote) to the FPGA gives a 2.2x faster and exactly equivalent HW/SW system on the ZedBoard, in the streaming mode of the original program. The design choices that matter are the ones that make the memory port work at full rate: sequential accesses with long bursts on a dedicated HP port, 64-bit words, and a compute loop whose II equals the time the port needs to deliver a row. The arithmetic optimisations (adder tree, fused top-3, no sqrt) are necessary so that the compute stage can keep up with the port at II = 22, but they are not the bottleneck. The naive port shows the other side: it compiles, it is exact, and its HLS schedule looks only 2x worse than V1's, but on the board it is 7.5x slower than V1 and 3.4x slower than the ARM alone.

The resource use is small (at most 14.5% of any PL resource), the clock has some margin (113 MHz possible), and the PS-PL interface has 4 HP ports, of which `knn_v1` uses one for the bulk traffic. These numbers point to the checkpoint 3 directions: more bandwidth per training row (several HP ports) and, above all, more work per byte read from the DDR (several queries per sweep of the training set).

---

## 4. Optimisations Considered but Not Evaluated (status after Checkpoint 3 added)

| # | Transformation | Expected effect (derived or hypothesis) | Status at Checkpoint 2 | After Checkpoint 3 |
| ----- | ----- | ----- | ----- | ----- |
| 1 | Split the training set over 2 (or all 4) HP ports and compute 2 (or 4) rows in parallel | II 11 (or 5.5) cycles per row, up to 2x (4x) if the DDR controller sustains 1.6 (3.2) GB/s | Checkpoint 3 candidate. DDR3 peak on the ZedBoard is about 4.2 GB/s (32 bit at 533 MHz DDR, hypothesis from the board documentation), so 4 ports would be near the limit | **Done** (`knn_v3`, `KNN_PORTS = 2`): rows split over HP0 and HP2, each half keeps its own top 3, merged exactly; 1.97× from the second port alone (Checkpoint 3, Section 8.4) |
| 2 | Several queries per sweep of the training set (query blocking, P queries in registers) | Training traffic divided by P. Each query needs its own arithmetic at II = 22 (14 DSP), so P = 8 needs about 112 of the 220 DSP (derived) | Largest expected gain. Changes the use case from streaming to batches of P queries | **Done** (`knn_v3`): up to 64 queries per pass; batch 47.5 ms for the test set, 244× the original ARM code (Checkpoint 3, Section 8.4) |
| 3 | Cache part of the training set in BRAM (up to about 600 KB of 1.27 MB) | Up to about half the DDR traffic | Needs a split of the training set between BRAM and DDR | Not built, for lack of time. Only the exact 10-bit rows fit (61% of the BRAM), and the derived streaming gain is about 4× over `knn_v3` (Checkpoint 3, Section 10) |
| 4 | Raise the PL clock to about 110 MHz (the slack allows 113 MHz) | Up to 1.1x if the DDR keeps up | Needs re-implementation at the new clock | **Done**: `knn_v2` at 111 MHz (2.34 s against 2.59 s, Checkpoint 3, Section 8.3) |
| 5 | Pipeline the reset (or use a local synchroniser) to remove the critical reset fan-out | Fmax towards the datapath limit (114.5 MHz) | Small gain | Not done: small expected gain, and the later kernels are limited by their datapath and LUT use, not by the reset |
| 6 | Use the second A9 core (or both cores and the FPGA) | Up to 2x on the SW side; a HW/SW split of the training set | The bare-metal BSP has no OpenMP; needs AMP or a Linux system | **Done**: both A9 cores in bare-metal AMP (1.30 s), and the FPGA plus both cores sharing a batch (1.08 s) (Checkpoint 3, Sections 9.1–9.2) |
| 7 | Interrupt instead of polling | Frees the ARM during the kernel; no time gain | Not needed for the measurements | Not done: no time gain, and its only benefit (power while the A9 waits) could not be measured on the remote board |
| 8 | Fixed point or half precision for the features | Halves the traffic (2x) | Changes the distances and possibly the classes, so it breaks the exactness policy | **Done**: 16-bit Q3.13 gives exactly the float classes in every case, so the exactness concern did not apply (`knn_v2`, 2.59 s; Checkpoint 3, Sections 6 and 8) |
| 9 | Replace the discontinued AXI Interconnect IP by SmartConnect (as in the course tutorial) | None expected | Cosmetic for this design | Not done: no expected effect on time or resources |
| 10 | Analyse and tune the A9 inner loop (instruction schedule, several NEON accumulators, no square root on the ARM) | A faster SW baseline; the A9 spends about 235 cycles per point even from L1 (Table 7) | Not done; it would lower the speedup, which is why it matters for a fair comparison | **Done**: instruction-level analysis (Table 7b: a 9-cycle `vmla` chain), then a blocked NEON layout at 77 cycles per point and PCA pruning: 4.87× on one core (Checkpoint 3, Section 9.1) |

---

## 5. Limitations

* One board, one dataset (WISDM, K=3, float), as prescribed for checkpoints 2 and 3.
* The SW baseline is single-threaded on one A9 core; the second core is idle (Checkpoint 3 uses both cores, CP3 §9).
* The SW pass was timed once per execution (one pass takes about 11 s); the variation between executions is 0.09%. The HW passes were timed 5 times per execution.
* The SW baseline of the `knn_v0` executable is 2.4% slower than in the `knn_v1` executables for identical code (Section 2.1.2), so binary layout can move the ARM times by a few percent.
* Fmax is derived from the slack of a 100 MHz implementation, not from a run at a higher clock.
* Power is a vectorless, chip-level Vivado estimate; no power or energy was measured on the board, so the energy figures of Table 8 are estimates.
* Exactness is empirical (identical classes on the test set), not a proof.
* The V0 explanation (memory latency not hidden) is a hypothesis consistent with the burst report and the measured rate; no AXI trace was captured.
* The A9 analysis (Table 7) separates computation from memory time; the instruction-level explanation (Table 7b) was added after Checkpoint 3.

---

## 6. Reproducibility

All sources, scripts, logs and reports are in the repository under `fpga/` (sources in `hls/` and `arm/`, scripts in `scripts/`, evidence in `artifacts/`). On the lab machine, with the 2025.1.1 settings sourced:

```bash
# HLS (same for v0 with hls_config_v0.cfg and knn_v0_hls)
cd ~/CHE/fpga/hls && v++ -c --mode hls --config hls_config_v1.cfg --work_dir knn_v1_hls
# Vivado: block design, bitstream, XSA, reports (knn_v0: run in ../vivado_v0 with knn_v0)
cd ~/CHE/fpga/vivado && vivado -mode batch -source ../scripts/build_hw.tcl \
    -tclargs ../hls/knn_v1_hls/hls/impl/ip . 6 knn_v1
# platform + application (environment: KERNEL=v0|v1, APP_TAG, EXTRA_DEFS)
cd ~/CHE/fpga && vitis -s scripts/build_app.py
# board run and UART capture (PLAT=zed_platform_v0 for knn_v0)
scripts/run_board.sh knn_app_base run4
```

The cache-size experiment of Table 7 is the same application built with `APP_TAG=memtest EXTRA_DEFS="MEMTEST=1"` (and the best-serial defines for the second column). `artifacts/runs/README.md` lists every board run, which ones are valid and why. The application prints a `RESULT` line with the four times and the number of differing classes, a clock check (CPU cycles per timer tick), and `STAMP` lines whose host timestamps verify the board timer.

---

## Appendix A: Problems Found During Bring-up

The checkpoint 2 sources had been written and tested only on the PC (C testbench with g++). Bringing them up on the real tools exposed the following problems; each was fixed and verified.

| # | Problem | Symptom | Fix |
| ----- | ----- | ----- | ----- |
| 1 | `xtime_l.h` does not exist in the 2025.1 system-device-tree BSP | compile error | include `xiltimer.h` (same global timer) |
| 2 | `minmax_normalize_point` is in `features.c`, which the application did not build | link error | add `features.c` |
| 3 | The baseline `get_3_NN` keeps a 59 KB variable-length array on the stack; the bare-metal default stack is 8 KB | silent memory corruption (would have shown as wrong or random results) | link with `-Wl,--defsym=_STACK_SIZE=0x100000` |
| 4 | The Vitis template builds at `-O0` by default | slow, unfair SW baseline | `-O3` set explicitly; the program prints whether optimisation, NEON and fast-math are on |
| 5 | The 2025.1 `xiltimer` library starts the A9 global timer only inside `sleep()`; after the JTAG system reset it is stopped | every time printed as 0 | enable the timer at start (control register `0xF8F00208`, bit 0) and check that it counts |
| 6 | The BSP defines `COUNTS_PER_SECOND` as `XPAR_CPU_CORE_CLOCK_FREQ_HZ/2` **without parentheses**, so `x / COUNTS_PER_SECOND` divides by 1.33 GHz | every time 4x too small (the speedups were right). Detected because the host wall clock of the run was 4x longer than the sum of the printed times, and because the printed kernel time implied 3.2 GB/s through an 800 MB/s port | use `TIMER_HZ = ((u64)(COUNTS_PER_SECOND))`; per-run check of 2.00 CPU cycles per tick; host timestamps per phase |
| 7 | On a brand-new Vitis workspace, the first platform creation fails ("Couldnt find the src directory for empty_application") | platform not created | the build script retries once |

## Appendix B: Per-Execution Results

Times in seconds per pass. Each execution: fresh FPGA programming and ELF download, SW = 1 pass, HW = median of 5 passes. Every execution listed here reports 0 differing classes, checksum `C80B5E6030CFAFC9` and 2372/3163 correct classifications. Logs: `fpga/artifacts/runs/`.

| Executable | Execution | SW | HW-stream | HW-batch total | HW-batch kernel |
| ----- | ----- | ----- | ----- | ----- | ----- |
| `knn_v1`, original serial ARM code | 1 | 11.432448 | 5.151513 | 5.145734 | 5.139945 |
| | 2 | 11.422322 | 5.151512 | 5.145733 | 5.139945 |
| | 3 | 11.421953 | 5.151492 | 5.145734 | 5.139945 |
| `knn_v1`, CP1 best serial ARM code | 1 | 10.696656 | 5.151496 | 5.145730 | 5.139945 |
| | 2 | 10.686994 | 5.151530 | 5.145729 | 5.139945 |
| | 3 | 10.696681 | 5.151512 | 5.145737 | 5.139945 |
| `knn_v0`, original serial ARM code | 1 | 11.695413 | 38.584272 | 38.580714 | 38.574968 |
| | 2 | 11.696742 | 38.645030 | 38.641503 | 38.635694 |
