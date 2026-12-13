# Board runs (ZedBoard, micro-03, 2026-11-24)

Each run: `scripts/run_board.sh <app> <tag>` → `uart_<app>_<tag>.log` (UART output), `.log.ts` (same lines with the host arrival time, Unix seconds), `.log.xsdb.log` (JTAG programming log + host wall time).

| Runs | Valid? | Why |
|---|---|---|
| `knn_app_base_run1` | ❌ times | global timer stopped after the JTAG reset (all times 0); classes and checksums valid |
| `knn_app_base_run2`, `run3`, `diag1` | ❌ times (×4 too small) | BSP `COUNTS_PER_SECOND` macro without parentheses; classes valid; multiply the times by 4 |
| `knn_app_base_run4`, `run5`, `run6` | ✅ | original serial ARM code (`knn.c` baseline path) vs knn_v1 |
| `knn_app_best_run1`, `run2`, `run3` | ✅ | CP1 best serial ARM code (`KNN_FUSED_SERIAL=1 FIXED_NF KNN_ROWS2=1`) vs knn_v1 |
| `knn_app_v0_run1`, `run2` | ✅ | original serial ARM code vs knn_v0 (naive kernel, platform `zed_platform_v0`) |
| `knn_app_memtest_run1`, `knn_app_memtest_best_run1` | ✅ (timing only) | `MEMTEST=1`: ARM time per training point vs training-subset size (L1 / L2 / DDR), original and CP1-best serial code; classes of these runs are not valid results (subsets) |

Valid results (each run: SW = 1 pass, HW = median of 5 passes; whole test set, 3163 queries):

| Build | Run | SW (s) | HW-stream (s) | HW-batch total (s) | HW-batch kernel (s) |
|---|---|---|---|---|---|
| base | run4 | 11.432448 | 5.151513 | 5.145734 | 5.139945 |
| base | run5 | 11.422322 | 5.151512 | 5.145733 | 5.139945 |
| base | run6 | 11.421953 | 5.151492 | 5.145734 | 5.139945 |
| best | run1 | 10.696656 | 5.151496 | 5.145730 | 5.139945 |
| best | run2 | 10.686994 | 5.151530 | 5.145729 | 5.139945 |
| best | run3 | 10.696681 | 5.151512 | 5.145737 | 5.139945 |
| v0 | run1 | 11.695413 | 38.584272 | 38.580714 | 38.574968 |
| v0 | run2 | 11.696742 | 38.645030 | 38.641503 | 38.635694 |

All valid runs: checksum `C80B5E6030CFAFC9` (= CP1) for SW, HW-stream and HW-batch; 2372/3163 correct; 0 classes differ. Clock check: 2.00 CPU cycles per global-timer tick; board phase times agree with the host timestamps to within 1 ms.

# CP3 board runs (micro-03, 2026-12-12)

Every run below printed the CP1 checksum `C80B5E6030CFAFC9` (fx16-m1 Q4.12: its own `7A35EEC8FC66DE82`) and 0 differing classes.
The key lines are `RESULT`, `RESULTFX`, `RESULTDUAL`, `RESULTC5`, `RESULTV3` and `RESULTSW`.

| Runs | What |
|---|---|
| `knn_app_base_ns_run*`, `knn_app_best_ns_run*` | CP2 baselines rebuilt with `USE_SQRT=0` (original and CP1-best serial ARM code) vs knn_v1 |
| `knn_app_dual_run*`, `knn_app_smp_run2` | float on both A9 cores: two programs (AMP, `main_core1.c`) / one program (CPU0 wakes CPU1, `smp_wake.c`) |
| `knn_app_smp_run1` | ❌ two-core part: CPU1 never started (before `run_board.tcl` parked CPU1 in the boot-ROM loop); the log stops in the FPGA part |
| `knn_app_v2_run*` | knn_v2 (Q3.13) at 100 MHz; ARM fx16 and float |
| `knn_app_v2dual_run*`, `knn_app_v2smp_run*` | knn_v2 + fx16 on both A9 cores (AMP / one program) |
| `knn_app_v2_111_run1`, `run2` | knn_v2 with the PL clock at 111.1 MHz (C1; Vivado `vivado_v2_111/`) |
| `knn_app_v2c5_run1` | knn_v2 @111 MHz, both cores; C5: FPGA + both cores share one batch (`KNN_C5=1`) |
| `knn_app_v2c5ea_run1`, `run2` | the same with `FIXED_NF` + early abandoning (float EA24 fused, fixed EA8 in variance order) |
| `knn_app_v3_<tag>_run1`, `run2` | knn_v3 (`t16q48`, `t10q32`: batch of NQ queries per pass; `t10q1p2`, `t16q1p2`: one query, two HP ports); `v3_apps.out`, `queue_cp3b.out` hold the `RESULTV3` lines |
| `knn_app_v1smppca_run1`, `run2` | float `knn_v1` + both cores with the blocked PCA scan (float bound): SW, SW-2core, C5 (`queue_cp3c.sh`) |
| `knn_app_v3_<tag>_{p,fc,ov}_run1` | knn_v3 host side (`queue_cp3e.sh`): `_p` original preparation, `_fc` `KNN_FAST_CVT=1`, `_ov` `KNN_FAST_CVT=1 KNN_V3_OVERLAP=1`; every log has a `PREP prep_us=` line |
| `knn_app_v3_t16q64l16f91_ov_run1`, `run2` | knn_v3 with 64 queries per pass (16 squared in LUTs) at 90.9 MHz (`vivado_v3_t16q64l16f91/`), host `_ov`; `v3_f91.out` |
| `knn_app_a9lat_run1` | A9 instruction-level tests (`main_a9lat.c`, PMU cycle counter; `A9LAT` lines; CP2 report Table 7b) |
| `armflags/` | one-core ARM studies with `main_swbench.c` (`scripts/arm_flag_study.sh`): study 1 = `base16 o2_16 os16 unrl16 lto16 nofm16 pfa16 l2pf16 m1_16 m0_32 m1_32`; study 2/2b = `fnf16 ea16 ea16b qb8 ltol2 ltol2ea blk16 blk32 blk16ea`; study 3 = `blk8 blk16ea4 blk8ea8 qb16 qb32 best`; study 4 = `qb8nu qb16nu qb32nu pcasort pcasortf pcasortfea pcaf pcasortf4 best4`; study 5 (WISDM K=5/20, checksums `93AE10E981016A07` / `16FE485553EBF54E`) = `k5base k5blkea k5pca k20base k20blkea k20pca`; study 6 (PAMAP2, checksums `E64FF930CB515D76` / `C24835CE6E5FE690` / `1582C76351578293` for K=3/5/20) = `p3base p3blkea p3pca p5* p20*` (configs in `fpga/scripts/arm_study*.txt`) |

Timing anomalies: none. The two runs of each configuration agree within 0.32% on every reported time (`best_ns`; most within 0.2%, knn_v3 within 0.03%).
