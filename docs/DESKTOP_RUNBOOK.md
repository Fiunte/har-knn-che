# Desktop runbook (i7-7700K, WSL2): everything that must run on the CP1 machine

Same conditions as CP1:
- Windows *High performance* power plan, fans fixed at maximum, Turbo on
- other applications closed; Defender as usual
- WSL2 Ubuntu with gcc 15.2

All commands run inside WSL2, from `JACABenchSuite/sources/har-knn/knn-ver1.0a/`.
Commit and push the results at the end of each part (`git pull --rebase` first: the laptop pushes to `cp3` too); Claude analyses them on the laptop.
The runs were started by hand in a WSL terminal, with every other program closed (no assistant or editor running, to keep RAM and CPU free), and HWiNFO logging and the temperatures were operated and watched on Windows.

## 0. Get the code (once)

The laptop must push first (Pedro asks Claude to push).

```bash
cd <repo> && git fetch && git checkout cp3 && git pull
cd JACABenchSuite/sources/har-knn/knn-ver1.0a
gcc --version | head -1     # write it down if it is no longer 15.2
```

## 1. Power session s6: the GCC options CP1 had not measured (TODO 1.2), about 25 min

1. Build: `./scripts/build_s6.sh`. It builds 8 binaries and prints one pass each; every line must show `fail=791 checksum=14414718799558193097`.
2. Heat-soak (about 30 s), before logging starts: `REPEAT=40 ./bin/w_k3_d_V0 >/dev/null`
3. HWiNFO: Sensors only. Logging every 100 ms, as in CP1. Start logging to `hwinfo_s6.csv`, then start step 4 right away.
4. Run the session (3 rounds, 30 s cooldown, about 22 s per run):
   ```bash
   mkdir -p results/power/s6
   ./scripts/run_power.sh configs/configs_s6.txt 3 30 22 results/power/s6/results_power_s6.csv
   ```
5. Stop HWiNFO logging. Copy the CSV into WSL: `cp /mnt/c/<where HWiNFO saved it>/hwinfo_s6.csv results/power/s6/`
6. Analyse, compress, commit:
   ```bash
   python3 scripts/analyze_power.py results/power/s6/hwinfo_s6.csv --runs results/power/s6/results_power_s6.csv \
           --configs configs/configs_s6.txt --baseline V0 --out results/power/s6/power_s6
   gzip results/power/s6/hwinfo_s6.csv
   git add results/power/s6 bin/*.cmd && git commit -m "CP1 s6: -Os/-O1/-O3 -fno-tree-vectorize/-O3 -fno-inline power session" && git push
   ```

## 2. All-combinations timing sweep (TODO 1.3), about 2 to 3 h, unattended

- 1120 configurations, each executed 10 times as separate processes (median).
- No HWiNFO needed (timing only). Disable Windows sleep for the duration.
- Resumable: if it stops, run the same command again and it continues where it stopped.

```bash
nohup ./scripts/sweep_all.sh results/sweeps/allcombos_desktop > sweep_desktop.log 2>&1 &
tail -f sweep_desktop.log                         # Ctrl+C stops only the tail
# when it prints "done":
python3 scripts/analyze_sweep.py results/sweeps/allcombos_desktop
git add results/sweeps/allcombos_desktop && git commit -m "CP1: all-combinations sweep (desktop)" && git push
```

Smoke test first, about 1 min: `QUICK=1 ./scripts/sweep_all.sh /tmp/sw_quick && python3 scripts/analyze_sweep.py /tmp/sw_quick`

## 3. CP3 fixed point on x86 (TODO 3.5)

The fraction bits chosen from the accuracy sweep are already the defaults in the scripts: Q3.13 (16-bit mode 0), Q4.12 (16-bit mode 1), Q8.24 (32-bit).

**3a. Power session s7, about 45 min.** Fixed point vs float and double: WISDM, K=3, no sqrt; serial at `-O2` and `-O3 -march=native`, plus float/fx16 with CP1's best OpenMP flags on 6 threads. Same procedure as part 1:

```bash
./scripts/build_s7.sh            # 12 binaries, one pass each printed; every one except fx16m1 must show checksum=14414718799558193097
# heat-soak first: REPEAT=40 ./bin/w_k3_f_O2 >/dev/null ; then HWiNFO logging on -> hwinfo_s7.csv and start run_power.sh right away
mkdir -p results/power/s7
./scripts/run_power.sh configs/configs_s7.txt 3 30 22 results/power/s7/results_power_s7.csv
# HWiNFO logging off, copy the CSV to results/power/s7/
python3 scripts/analyze_power.py results/power/s7/hwinfo_s7.csv --runs results/power/s7/results_power_s7.csv \
        --configs configs/configs_s7.txt --baseline f_O2 --out results/power/s7/power_s7
gzip results/power/s7/hwinfo_s7.csv
git add results/power/s7 bin/*.cmd && git commit -m "CP3 s7: fixed point vs float/double power session" && git push
```

**3a'. Power session s8, about 65 min (right after 3a, HWiNFO still open).** CP3 x86 ideas, all exact (same classes as the original code):
- early abandoning (float `KNN_EA=24`, fixed point `FX_EA=32 FX_ORDER=1`);
- query blocking (`KNN_QB`: 64 float / 32 fixed-point queries per pass over the training set, one SIMD lane per query; serial and OpenMP over blocks);
- principal-component pruning (`KNN_PCA=4 KNN_PCA2=16`: exact lower bound, skips most distances);
- PGO, JCC-erratum alignment (Kaby Lake), clang if installed, OpenMP 6 threads with thread binding and with active wait.

Same procedure:

```bash
./scripts/build_s8.sh            # 19 binaries (21 with clang), one pass each printed; EVERY line must show checksum=14414718799558193097
# no clang: delete the two *_clang lines from configs/configs_s8.txt first (or: sudo apt install clang, then rerun build_s8.sh)
# heat-soak first: REPEAT=40 ./bin/w_k3_f_fu_O3n >/dev/null ; then HWiNFO logging on -> hwinfo_s8.csv and start run_power.sh right away
mkdir -p results/power/s8
./scripts/run_power.sh configs/configs_s8.txt 3 30 22 results/power/s8/results_power_s8.csv
# HWiNFO logging off, copy the CSV to results/power/s8/
python3 scripts/analyze_power.py results/power/s8/hwinfo_s8.csv --runs results/power/s8/results_power_s8.csv \
        --configs configs/configs_s8.txt --baseline f_fu_O3n --out results/power/s8/power_s8
gzip results/power/s8/hwinfo_s8.csv
git add results/power/s8 configs/configs_s8.txt bin/*.cmd && git commit -m "CP3 s8: early abandoning, PGO, JCC alignment, OpenMP binding power session" && git push
```

**3b. Timing of every format, about 50 min, unattended.** WISDM and PAMAP2, K = 3/5/20, 3 flag sets (O2, O3n, omp6), plus at K=3 the fused serial loop (O3nfu), early abandoning (O3nEA, omp6EA), query blocking (O3nQB, omp6QB) and principal-component pruning (O3nPCA, omp6PCA); 10 executions each. Every row must show the reference checksum of its scenario and K (`cp3/results/s9_reference.txt`; e.g. WISDM K=3 14414718799558193097, PAMAP2 K=3 16595757139848420726), except the fx16 mode 1 rows (their own checksum, the same in every flag set).

```bash
nohup ./scripts/time_fx.sh results/sweeps/fx_time_desktop > fx_time.log 2>&1 &
# when done:
git add results/sweeps/fx_time_desktop && git commit -m "CP3: fixed-point timing (desktop)" && git push
# (Claude summarises it on the laptop: python3 scripts/analyze_fx_time.py results/sweeps/fx_time_desktop)
```

**3c. Top-5 hotspots of the fixed-point builds, about 2 min.** Same gprof method as CP1: `-O2 -g -pg -fno-inline`, 20 passes.

```bash
for v in "fx16m0 4 -DFX_MODE=0 -DFX_FRAC=13" "fx32m0 3 -DFX_MODE=0 -DFX_FRAC=24" "fx16m1 4 -DFX_MODE=1 -DFX_FRAC=12"; do
  set -- $v; n=$1; dt=$2; shift 2
  make -s comp NAME=pg_$n SCENARIO=wisdm K=3 DT=$dt READ=2 USE_SQRT=0 OPT="-O2 -g -pg -fno-inline" DEFS="$*"
  REPEAT=20 ./bin/pg_$n > /dev/null && gprof -b -p ./bin/pg_$n gmon.out | head -12 > results/gprof_$n.txt; rm -f gmon.out bin/pg_$n bin/pg_$n.cmd
done
git add results/gprof_fx*.txt && git commit -m "CP3: gprof of the fixed-point builds" && git push
```

Order for the first visit (done up to 3c; now see STATUS at the top): 1 → 3a → 3a' (all need HWiNFO) → 3c → start 2 and 3b, one after the other (`./scripts/sweep_all.sh ... ; ./scripts/time_fx.sh ...`), and leave them running.

## 4. Second desktop session (s9): CP1 section 4 ideas + general K, all exact (after parts 1-3 are pushed)

New code since the first session (laptop: 160 + 42 exactness builds = reference checksums, `cp3/results/s9_exact*_laptop.txt`): blocked training set with one SIMD lane per training point (`KNN_BLK`, fixed point `FX_BLK`; with PCA block pruning and the first-component-sorted outward scan `KNN_BLK_SORT`), OpenMP strict `<` scan (`KNN_OMP_STRICT`), one persistent parallel region (`KNN_PERSIST`), general K (5, 20) for the fused loop, early abandoning, PCA pruning and query blocking. Reference checksums for every scenario and K: `cp3/results/s9_reference.txt`. First `git pull` (the laptop pushes these files first).

**4a. (Not needed if 3b was first run after the 2026-12-12 evening pull: see STATUS.) Fill the rows the first run could not build, about 10 min, unattended.** At commit c9029a4 every OpenMP build with K = 5 or 20 failed to compile (`KNN_QB` undefined in main.c; fixed). `time_fx.sh` is resumable: the same command builds only the missing configs (omp6 at K=5/20).

```bash
./scripts/time_fx.sh results/sweeps/fx_time_desktop > fx_time_fill.log 2>&1; grep -c "BUILD FAILED" fx_time_fill.log   # must be 0
git add results/sweeps/fx_time_desktop && git commit -m "CP3: time_fx.sh omp6 K=5/20 rows (desktop)" && git push
```

**4b. Power session s9, about 65 min (HWiNFO as in part 1).**

```bash
./scripts/build_s9.sh            # 29 binaries; every w_k3_* line checksum=14414718799558193097, every w_k20_* line 1656841244236313934
# HWiNFO logging on -> hwinfo_s9.csv ; heat-soak: REPEAT=40 ./bin/w_k3_f_fu_O3n >/dev/null
mkdir -p results/power/s9
./scripts/run_power.sh configs/configs_s9.txt 3 30 22 results/power/s9/results_power_s9.csv
# HWiNFO logging off, copy the CSV to results/power/s9/
python3 scripts/analyze_power.py results/power/s9/hwinfo_s9.csv --runs results/power/s9/results_power_s9.csv \
        --configs configs/configs_s9.txt --baseline f_fu_O3n --out results/power/s9/power_s9
gzip results/power/s9/hwinfo_s9.csv
git add results/power/s9 bin/*.cmd && git commit -m "CP1/CP3 s9: blocked training set, strict OpenMP scan, persistent region, K=20 power session" && git push
```

**4c. Top-5 hotspots of every new version, about 15 min.** Same gprof method as part 3c (19 builds; each line printed must show the reference checksum: K=3 14414718799558193097, K=20 1656841244236313934; fx16m1 its own). The script renames compiler-generated symbols (`get_3_NN._omp_fn.0`, `*.constprop.0`) before gprof reads them: gprof 2.38 drops some of these names and charges their time to the previous symbol (e.g. `frame_dummy`), so it also redoes the three fixed-point builds of part 3c.

```bash
./scripts/gprof_s9.sh
git add results/gprof_s9_*.txt && git commit -m "CP1/CP3: gprof of the new versions (s9)" && git push
```

**4d. Timing of the new versions, about 1.5 h, unattended.** WISDM and PAMAP2, K = 3/5/20, double/float/fx16 mode 0, 10 executions each (flag sets listed at the top of `scripts/time_s9.sh`). Every row must show the reference checksum of its scenario and K (`cp3/results/s9_reference.txt`).

```bash
nohup ./scripts/time_s9.sh results/sweeps/s9_time_desktop > s9_time.log 2>&1 &
# when done:
grep -c "BUILD FAILED" s9_time.log      # must be 0
git add results/sweeps/s9_time_desktop && git commit -m "CP1/CP3: s9 timing (desktop)" && git push
# (Claude analyses on the laptop: python3 scripts/analyze_fx_time.py results/sweeps/fx_time_desktop results/sweeps/s9_time_desktop)
```

Order for part 4 (now see STATUS at the top): 4b (needs HWiNFO) → 4c → start 4a and 4d chained (`./scripts/time_fx.sh ... ; ./scripts/time_s9.sh ...`) and leave them running.
