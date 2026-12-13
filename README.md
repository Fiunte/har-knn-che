# HAR-kNN on a PC, an ARM Cortex-A9 and an FPGA

Project of the course *Efficient Heterogeneous Computing* (M.EIC033, M.Sc. in Informatics and Computing Engineering, FEUP, 2026/27), by Luís Pedro Neto Fiunte (up202208819).

This project accelerates the exact k-nearest-neighbour classifier of the JACA Benchmark Suite (HAR-kNN: human activity recognition on WISDM and PAMAP2, K = 3, 5, 20) on three targets:

- an Intel i7-7700K PC, with compiler flags, code transformations and OpenMP (Checkpoint 1);
- the ZedBoard, comparing ARM Cortex-A9 software with ARM + FPGA accelerators built in Vitis HLS (Checkpoint 2);
- fixed-point versions on the CPU and the FPGA, more FPGA kernels, ARM optimisations and an energy estimate (Checkpoint 3).

**The report is [`report/Final_Report.pdf`](report/Final_Report.pdf)**: an overview and goals table, then the three checkpoint reports as Parts I–III.

## Main results (WISDM, K = 3, every version exact)

| Machine and version | Mode | Time per pass | inferences/s | inferences/mJ |
|---|---|---|---|---|
| PC, original code (`-O2`, double) | streaming | 0.694 s | 4,557 | 0.10 |
| PC, blocked layout + PCA pruning, 6 threads | streaming | 0.0220 s | 143,681 | 1.94 |
| PC, the same on 1 thread | streaming | 0.0250 s | 126,574 | 2.62 |
| PC, query blocking (64 queries per pass), 6 threads | batch | 0.0120 s | 262,880 | 2.86 |
| ZedBoard, one A9 core, original float code | streaming | 11.61 s | 272 | 0.16 (est.) |
| ZedBoard, ARM + `knn_v1` (float, Checkpoint 2) | streaming | 5.15 s | 614 | 0.35 (est.) |
| ZedBoard, ARM + `knn_v3`, one query per start | streaming | 0.956 s | 3,309 | 1.89 (est.) |
| ZedBoard, ARM + `knn_v3`, 64 queries per pass, 90.9 MHz | batch | 0.0475 s | 66,598 | 34.5 (est.) |

PC energy is CPU package energy measured with HWiNFO. ZedBoard energy is Vivado's chip-power estimate (est.). The full goals table (both data sets, K = 3/5/20) is in the report's overview.

**Exactness.** Every version must give the same classes as the original program, checked in every run by an FNV-1a checksum of the predicted classes. The reference checksums per data set and K are in [`cp3/results/s9_reference.txt`](cp3/results/s9_reference.txt). For WISDM K = 3 it is `14414718799558193097` (`0xC80B5E6030CFAFC9`, 2372 of 3163 correct).

## Repository layout

```
report/                         the report
  Final_Report.pdf              THE deliverable (built by make_final.py)
  final_report.md               overview: summary, goals table, negative results, extensions
  checkpoint1.md .. checkpoint3.md   Parts I-III (also built alone as Checkpoint<N>_Report.pdf)
  make_final.py, make_pdf.py    markdown -> HTML -> PDF (headless Chrome)
  media/                        figures and screenshots used in the report

JACABenchSuite/sources/har-knn/
  scenario-wisdm/, scenario-pamap2/   the data sets (NOT included, see 'Data sets' below)
  knn-ver1.0a/                  the C code (CPU side: Checkpoints 1 and 3)
    src/                        knn.c, main.c, ... (original code + every transformation as a compile-time switch)
      knn_fx.c / knn_fx.h       fixed-point formats (16-bit and 32-bit, two arithmetic modes)
      knn_blk.h, knn_pca.h      blocked training set (one SIMD lane per training point), PCA block pruning
    Makefile                    one binary per configuration: make comp NAME=... (see below)
    bin/*.cmd                   the exact compile command of every binary measured (binaries are not kept)
    configs/                    the builds of each power session
    scripts/                    build_s6..s9.sh, run_power.sh, analyze_power.py (power sessions),
                                sweep_all.sh, time_fx.sh, time_s9.sh, analyze_*.py (timing sweeps), gprof_s9.sh
    results/power/s*/           power sessions: run logs, HWiNFO logs (.csv.gz), summaries
    results/sweeps/             timing sweeps (all-combinations flag sweep, fixed point, session 9)
    results/profiling/, gcov_results/   gprof and gcov logs
    dumps/                      predicted classes of measured builds (for the diff exactness check)
    results/builds/, results/env/   build logs and machine/compiler details of the runs

fpga/                           ZedBoard (Checkpoints 2 and 3)
  README.md                     step-by-step lab guide: Vitis HLS -> Vivado -> bare-metal app
  hls/                          HLS kernels knn_v0..knn_v3, the V0->V1 ladder, testbenches, v++ configs
  arm/                          bare-metal ARM apps: main_arm.c (CP2), main_v3.c, both-core (AMP) code,
                                software benchmarks (main_swbench.c), A9 latency test (main_a9lat.c)
  scripts/                      build_hw.tcl (Vivado), build_app.py, run_board.sh/.tcl (program + UART log),
                                the CP3 job queues and ARM flag studies
  artifacts/                    every result: HLS reports, Vivado utilisation/timing/power reports and .xsa,
                                board UART logs (runs/, indexed in runs/README.md)
  linux/                        scripts for a PetaLinux option (not used: it could not be built on the lab machine)

cp3/                            Checkpoint 3 analysis
  scripts/                      fixed-point accuracy sweep, data ranges, plots
  scripts/analysis/             goals table, energy estimate, ARM study tables, exactness sweeps (s9_exact*.sh)
  results/                      accuracy sweep, data ranges, exactness logs, reference checksums
  LIBRARIES.md                  the fixed-point library search

third_party/hls_ap_types/       AMD/Xilinx ap_int/ap_fixed headers (Apache-2.0), to compile the HLS testbenches with g++
docs/                           the Checkpoint 1 build guide and the desktop runbook (power sessions and timing sweeps)
```

Every main folder has its own `README.md` with more detail: `report/`, `JACABenchSuite/sources/har-knn/knn-ver1.0a/`, `fpga/` (the lab guide), `fpga/artifacts/` (with `runs/README.md`), `cp3/`, `docs/`.

## Data sets

The WISDM and PAMAP2 data of the JACA Benchmark Suite are **not included** (about 1 GB, provided by the course). To build and run, copy the suite's `scenario-wisdm/` and `scenario-pamap2/` folders into `JACABenchSuite/sources/har-knn/` (they are git-ignored).

## Where the data behind the report is

| In the report | Data and scripts |
|---|---|
| PC power sessions s1–s9 (Parts I and III) | `knn-ver1.0a/results/power/s<N>/power_s<N>_summary.txt`, builds in `knn-ver1.0a/configs/` and `bin/*.cmd` |
| All-combinations flag sweep (Part I, Table 2e) | `knn-ver1.0a/results/sweeps/allcombos_desktop/summary.md` |
| Fixed-point timing on x86 and the Section 4 ideas (Part III, Tables 7c–7d) | `knn-ver1.0a/results/sweeps/s9_time_desktop/summary.md`, `results/power/s9/` |
| Profiles (gprof, gcov, VTune, Advisor) | `knn-ver1.0a/results/profiling/`, `results/gprof_*.txt`, `gcov_results/`; screenshots in `report/media/` |
| Fixed-point accuracy (Part III, Section 6) | `cp3/results/fx_accuracy.csv`, `fx_accuracy_summary.md` |
| Exactness of every switch | `cp3/results/s9_exact*_laptop.txt`, reference checksums in `cp3/results/s9_reference.txt` |
| FPGA resources, clock, latency (Parts II and III) | `fpga/artifacts/hls*/` (HLS), `fpga/artifacts/vivado*/` (utilisation, timing, power) |
| Board times (ARM, ARM + FPGA) | `fpga/artifacts/runs/` (UART logs, indexed in `runs/README.md`) |
| Goals table and energy estimate (overview) | `cp3/scripts/analysis/goals_table.py`, `energy_estimate.py` |

(`knn-ver1.0a/` = `JACABenchSuite/sources/har-knn/knn-ver1.0a/`.)

**Paths in the report.** A path that starts with `src/`, `scripts/`, `configs/`, `results/` or `bin/` is relative to `JACABenchSuite/sources/har-knn/knn-ver1.0a/`. Every other path is relative to the repository root.

## Reproducing

**CPU (Linux or WSL2, GCC).** From `JACABenchSuite/sources/har-knn/knn-ver1.0a/`:

```bash
# the best streaming version of the report (WISDM, K=3, float, serial)
make comp NAME=best SCENARIO=wisdm K=3 DT=2 READ=2 USE_SQRT=0 OPT="-O3 -march=native" \
     DEFS="-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
./bin/best          # prints RESULT ... fail=791 checksum=14414718799558193097
```

- `DT=1` is double, `DT=2` float, `DT=3`/`DT=4` the 32-/16-bit fixed-point formats. `OMP=1` builds the OpenMP version (run it with `OMP_NUM_THREADS=6`), and `REPEAT=<n>` sets the number of timed passes.
- The `bin/*.cmd` file of each binary in the report holds its exact flags.
- Power sessions and timing sweeps are scripted: see `docs/DESKTOP_RUNBOOK.md` and the header of each script in `scripts/`.

**FPGA and ARM (Vitis 2025.1, ZedBoard).** Follow `fpga/README.md`. The whole flow runs from the command line:
- `v++ -c --mode hls --config fpga/hls/hls_config_<v>.cfg` builds the HLS kernel;
- `fpga/scripts/build_hw.tcl` builds the bitstream and XSA in Vivado;
- `fpga/scripts/build_app.py` builds the bare-metal app;
- `fpga/scripts/run_board.sh` programs the board and logs the UART output.

The testbenches also build with plain g++ (`fpga/hls/tb_*.cpp`, with `third_party/hls_ap_types/include`).

**Report.** `python3 report/make_final.py` rebuilds `report/Final_Report.pdf` from the markdown sources. It needs Python `markdown`, Google Chrome and poppler-utils.

## Machines

| Machine | Used for |
|---|---|
| Desktop: Intel i7-7700K (4 cores, 8 threads, 4.40 GHz), Windows 10 + WSL2 Ubuntu, GCC 15.2 | every PC time and power measurement |
| Laptop: Lenovo Y50-70, Ubuntu | exactness sweeps and ratio tests; drives the lab board over VPN and SSH |
| ZedBoard (Zynq-7000 xc7z020) in the FEUP lab (micro-03) | every ARM and FPGA measurement, bare-metal |
