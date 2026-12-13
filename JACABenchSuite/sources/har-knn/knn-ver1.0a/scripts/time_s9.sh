#!/bin/bash
# time_s9.sh - second desktop session (CP1 section 4 ideas + CP3 extensions, all exact): x86 timing of
#   blocked training set (KNN_BLK / FX_BLK: one SIMD lane per training point, streaming), with early abandoning per
#   block, with PCA block pruning, and sorted by the first principal component with an outward scan (KNN_BLK_SORT); OpenMP strict '<' scan (KNN_OMP_STRICT, K=3) with EA / PCA; one persistent parallel region (KNN_PERSIST
#   1 = strict streaming, 2 = double-buffered merge), alone and with the blocked layout; general K (5, 20) for the
#   fused serial loop (KNN_FUSED_K), EA, PCA, query blocking and the OpenMP top-K path (KNN_PAR_SELECT=1);
#   OpenMP builds at 1 thread (CP1 section 4 #8); x86 flags not in the CP1 sweep; OMP_PLACES/OMP_PROC_BIND;
#   block-size sweep (K=3).
#   formats : double (DT=1), float (DT=2), fx16 mode 0 Q3.13 (DT=4); no sqrt; scenarios wisdm, pamap2
#   flag-set names (column opt) continue those of time_fx.sh: O3n* = -O3 -march=native, omp6* = CP1's best OpenMP
#   flags (BESTS -fopenmp) with 6 threads unless the name ends in T1 (1 thread) or says otherwise
# usage (from knn-ver1.0a/):  ./scripts/time_s9.sh [OUTDIR]        NRUN=10 executions per config (median in the analysis)
# Resumable like time_fx.sh. Output: OUTDIR/runs.csv (same columns as time_fx.sh).
# Every row must show the reference checksum of its data set and K (the -O2 float build: WISDM K=3
# 14414718799558193097, PAMAP2 K=3 16595757139848420726; K=5/20 see cp3/results/s9_reference.txt) - fx16 m0 Q3.13 has
# the float classes at every K and scenario tested.
set -u
export LC_ALL=C
cd "$(dirname "$0")/.."
OUT=${1:-results/sweeps/s9_time_$(hostname)}; NRUN=${NRUN:-10}
mkdir -p "$OUT" bin; RUNS=$OUT/runs.csv
[ -f "$RUNS" ] || echo "config,scenario,K,fmt,W,mode,F,opt,rep,time_s,fail,checksum" > "$RUNS"
{ echo "start $(date '+%F %T') host=$(hostname)"; gcc --version | head -1; grep -m1 'model name' /proc/cpuinfo; } >> "$OUT/env.txt"
O3N="-O3 -march=native"
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
FX="-DFX_MODE=0 -DFX_FRAC=13"
# block sizes: 4 AVX2 vectors per block (float 8 lanes -> 32, double and fx16-in-double 4 lanes -> 16)
blk() { [ "$1" = float ] && echo 32 || echo 16; }
qbn() { [ "$1" = float ] && echo 64 || echo 32; }

one() {   # one <sc> <K> <fmt> <opt> <flags> <omp> <threads> "<defs>" ["<env>"]
  local sc=$1 k=$2 fmt=$3 o=$4 fl=$5 omp=$6 th=$7 defs=$8 envs=${9:-}
  local dt W= m= F=
  case $fmt in double) dt=1;; float) dt=2;; fx16m0) dt=4; W=16; m=0; F=13; defs="$FX $defs";;
    fx16m1) dt=4; W=16; m=1; F=12; defs="-DFX_MODE=1 -DFX_FRAC=12 $defs";;
    fx32m0) dt=3; W=32; m=0; F=24; defs="-DFX_MODE=0 -DFX_FRAC=24 $defs";;
    fx32m1) dt=3; W=32; m=1; F=24; defs="-DFX_MODE=1 -DFX_FRAC=24 $defs";; esac
  local cfg="${sc:0:1}_k${k}_${fmt}_${o}"
  local have; have=$(grep -c "^$cfg," "$RUNS"); [ "$have" -ge "$NRUN" ] && return
  make -s comp NAME="t9_$cfg" SCENARIO=$sc K=$k DT=$dt READ=2 USE_SQRT=0 OPT="$fl" OMP=$omp DEFS="$defs" > "$OUT/last_build.log" 2>&1 \
    || { echo "$cfg BUILD FAILED"; return; }
  cp "bin/t9_$cfg.cmd" "$OUT/" 2>/dev/null; rm -f "bin/t9_$cfg.cmd"
  for r in $(seq $((have+1)) $NRUN); do
    res=$(env OMP_NUM_THREADS=$th $envs REPEAT=1 ./bin/t9_$cfg </dev/null | grep '^RESULT')
    echo "$cfg,$sc,$k,$fmt,$W,$m,$F,$o,$r,$(sed -n 's/.*median_s=\([0-9.]*\).*/\1/p' <<< "$res"),$(sed -n 's/.* fail=\([0-9]*\).*/\1/p' <<< "$res"),$(sed -n 's/.* checksum=\([0-9]*\).*/\1/p' <<< "$res")" >> "$RUNS"
  done
  rm -f "bin/t9_$cfg"; echo "$cfg done"
}

for sc in wisdm pamap2; do
  for k in 3 5 20; do
    for fmt in double float; do
      B=$(blk $fmt)
      # blocked training set (streaming), serial and OpenMP, with early abandoning per block (every 8 features; fixed point every 4, variance order)
      one $sc $k $fmt O3nBLK      "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=$B"
      one $sc $k $fmt O3nBLKEA    "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=$B -DKNN_EA=8"
      one $sc $k $fmt omp6BLK     "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_BLK=$B"
      one $sc $k $fmt omp6BLKEA   "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_BLK=$B -DKNN_EA=8"
      # + PCA block pruning (B=32: with the sorted scan B=16 is much slower on the laptop), and the scan of the
      # training set sorted by its first principal component, outwards from the query (serial and OpenMP)
      one $sc $k $fmt O3nBLKPCA   "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16"
      one $sc $k $fmt O3nBLKSORT  "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1"
      one $sc $k $fmt omp6BLKSORT "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1"
      # the same with the PCA bounds in float lanes (rigorous rounding margin; KNN_PCA_F32)
      one $sc $k $fmt O3nBLKPCAF  "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_PCA_F32=1"
      one $sc $k $fmt O3nBLKSORTF "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
      one $sc $k $fmt omp6BLKSORTF "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
      # the previous query's K neighbours bound the next scan (KNN_SEED; streaming state, exact)
      one $sc $k $fmt O3nBLKSEED  "$O3N"   0 1 "-DFIXED_NF -DKNN_BLK=$B -DKNN_SEED=1"
      one $sc $k $fmt O3nBLKPCASEED "$O3N" 0 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_SEED=1"
      # one persistent parallel region
      one $sc $k $fmt omp6PERS1   "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=1"
      one $sc $k $fmt omp6PERS2   "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2"
      one $sc $k $fmt omp6PERS2BLK "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2 -DKNN_BLK=$B"
      # the OpenMP builds of time_fx.sh (omp6) at 1 thread
      one $sc $k $fmt omp6T1      "$BESTS" 1 1 "-DKNN_SIMD=0 -DFIXED_NF"
      if [ $k = 3 ]; then
        one $sc $k $fmt omp6STRICT    "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1"
        one $sc $k $fmt omp6STRICTEA  "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1 -DKNN_EA=24"
        one $sc $k $fmt omp6STRICTPCA "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1 -DKNN_PCA=4 -DKNN_PCA2=16"
        one $sc $k $fmt omp6STRICTT1  "$BESTS" 1 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1"
        # thread placement (s8 measured OMP_PROC_BIND=close OMP_PLACES=cores in the power session)
        one $sc $k $fmt omp6spread    "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF" "OMP_PROC_BIND=spread OMP_PLACES=threads"
        one $sc $k $fmt omp8close     "$BESTS" 1 8 "-DKNN_SIMD=0 -DFIXED_NF" "OMP_PROC_BIND=close OMP_PLACES=threads"
        # x86 flags not in the CP1 sweep, on the fused serial loop
        one $sc $k $fmt O3nfuPF   "$O3N -fprefetch-loop-arrays"       0 1 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
        one $sc $k $fmt O3nfuNSI  "$O3N -fno-semantic-interposition"  0 1 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
        one $sc $k $fmt O3nfuAF   "$O3N -falign-functions=32"         0 1 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
        # block-size sweep (B/2 and 2B)
        one $sc $k $fmt O3nBLKh   "$O3N" 0 1 "-DFIXED_NF -DKNN_BLK=$((B/2))"
        one $sc $k $fmt O3nBLKd   "$O3N" 0 1 "-DFIXED_NF -DKNN_BLK=$((B*2))"
        # query blocking at 16 queries, without and with KNN_QB_NOUNROLL (GCC fully unrolls the 16-lane loop before
        # the loop vectoriser, which then vectorises the feature loop with strided accesses), and at the usual size
        one $sc $k $fmt O3nQB16   "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=16"
        one $sc $k $fmt O3nQB16NU "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=16 -DKNN_QB_NOUNROLL=1"
        one $sc $k $fmt O3nQBNU   "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=$(qbn $fmt) -DKNN_QB_NOUNROLL=1"
      else
        # general K: serial fused loop, with EA / PCA; query blocking; OpenMP top-K path (alone, with EA / PCA)
        one $sc $k $fmt O3nfu     "$O3N"   0 1 "-DFIXED_NF -DKNN_FUSED_K=1"
        one $sc $k $fmt O3nEA     "$O3N"   0 1 "-DFIXED_NF -DKNN_FUSED_K=1 -DKNN_EA=24"
        one $sc $k $fmt O3nPCA    "$O3N"   0 1 "-DFIXED_NF -DKNN_FUSED_K=1 -DKNN_PCA=4 -DKNN_PCA2=16"
        one $sc $k $fmt O3nQB     "$O3N"   0 1 "-DFIXED_NF -DKNN_QB=$(qbn $fmt)"
        one $sc $k $fmt omp6PS    "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1"
        one $sc $k $fmt omp6EA    "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1 -DKNN_EA=24"
        one $sc $k $fmt omp6PCA   "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1 -DKNN_PCA=4 -DKNN_PCA2=16"
        one $sc $k $fmt omp6QB    "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_QB=$(qbn $fmt)"
        one $sc $k $fmt omp6PST1  "$BESTS" 1 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1"
      fi
    done
    # fixed point 16-bit mode 0: blocked training set in double lanes (FX_BLK), with EA in variance order
    one $sc $k fx16m0 O3nBLK    "$O3N"   0 1 "-DFIXED_NF -DFX_BLK=16"
    one $sc $k fx16m0 O3nBLKEA  "$O3N"   0 1 "-DFIXED_NF -DFX_BLK=16 -DFX_EA=4 -DFX_ORDER=1"
    one $sc $k fx16m0 omp6BLK   "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DFX_BLK=16"
    one $sc $k fx16m0 omp6BLKEA "$BESTS" 1 6 "-DKNN_SIMD=0 -DFIXED_NF -DFX_BLK=16 -DFX_EA=4 -DFX_ORDER=1"
    one $sc $k fx16m0 omp6T1    "$BESTS" 1 1 "-DKNN_SIMD=0 -DFIXED_NF"
    if [ $k = 3 ]; then
      one $sc $k fx16m0 O3nBLKh "$O3N" 0 1 "-DFIXED_NF -DFX_BLK=8"
      one $sc $k fx16m0 O3nBLKd "$O3N" 0 1 "-DFIXED_NF -DFX_BLK=32"
      one $sc $k fx16m0 O3nPF   "$O3N -fprefetch-loop-arrays" 0 1 "-DFIXED_NF"
      # query blocking in every fixed-point format (int32 lanes for 16-bit mode 1, 64-bit lanes for 32-bit), with
      # the serial build of each format in the same session
      one $sc $k fx16m0 O3nQB16NU "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=16 -DKNN_QB_NOUNROLL=1"
      for f in fx16m1 fx32m0 fx32m1; do
        one $sc $k $f O3n       "$O3N" 0 1 "-DFIXED_NF"
        one $sc $k $f O3nQB16NU "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=16 -DKNN_QB_NOUNROLL=1"
        one $sc $k $f O3nQB64NU "$O3N" 0 1 "-DFIXED_NF -DKNN_QB=64 -DKNN_QB_NOUNROLL=1"
      done
    fi
  done
done
echo "end $(date '+%F %T')" >> "$OUT/env.txt"; echo "done: $RUNS"
