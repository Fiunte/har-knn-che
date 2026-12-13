#!/bin/bash
# time_fx.sh - CP3 (TODO 3.5): x86 timing of the fixed-point builds against float and double.
#   formats : double (DT=1), float (DT=2), fx16 mode 0/1 (DT=4), fx32 mode 0/1 (DT=3); all without sqrt
#   flags   : -O2 (the original build), -O3 -march=native, and omp6 = the flags of CP1's best OpenMP build
#             (BESTS -fopenmp -DKNN_SIMD=0 -DFIXED_NF) run with 6 threads
#   K=3 only: O3nfu (float/double, CP1's fused serial loop), O3nEA and omp6EA = early abandoning (exact; float KNN_EA=24
#             with the fused loop, fixed point FX_EA=32 + FX_ORDER=1), O3nQB and omp6QB = query blocking (KNN_QB: float 64,
#             double and fx16 mode 0 32 queries per pass; other formats skipped), O3nPCA and omp6PCA = principal-component
#             pruning (KNN_PCA=4 KNN_PCA2=16; mode 1 skipped)
#   scenario: wisdm, pamap2; K = 3, 5, 20; NRUN separate executions each (median in the analysis)
# usage (from knn-ver1.0a/):  ./scripts/time_fx.sh [OUTDIR]
#   fraction bits from the accuracy sweep (cp3/results/fx_accuracy_summary.md): Q3.13 (16-bit mode 0), Q4.12
#   (16-bit mode 1), Q8.24 (32-bit); override with F16M0= F16M1= F32=
# Resumable like sweep_all.sh. Output: OUTDIR/runs.csv (same columns as sweep_all.sh plus W, mode, F).
set -u
export LC_ALL=C
cd "$(dirname "$0")/.."
F16M0=${F16M0:-13} F16M1=${F16M1:-12} F32=${F32:-24}
OUT=${1:-results/sweeps/fx_time_$(hostname)}; NRUN=${NRUN:-10}
mkdir -p "$OUT" bin; RUNS=$OUT/runs.csv
[ -f "$RUNS" ] || echo "config,scenario,K,fmt,W,mode,F,opt,rep,time_s,fail,checksum" > "$RUNS"
{ echo "start $(date '+%F %T') host=$(hostname) F16M0=$F16M0 F16M1=$F16M1 F32=$F32"; gcc --version | head -1; grep -m1 'model name' /proc/cpuinfo; } >> "$OUT/env.txt"
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
declare -A OPTF=( [O2]="-O2" [O3n]="-O3 -march=native" [omp6]="$BESTS -fopenmp" [O3nfu]="-O3 -march=native" [O3nEA]="-O3 -march=native" [omp6EA]="$BESTS -fopenmp" \
                  [O3nQB]="-O3 -march=native" [omp6QB]="$BESTS -fopenmp" [O3nPCA]="-O3 -march=native" [omp6PCA]="$BESTS -fopenmp" )
for sc in wisdm pamap2; do for k in 3 5 20; do for o in O2 O3n omp6 $([ $k = 3 ] && echo O3nfu O3nEA omp6EA O3nQB omp6QB O3nPCA omp6PCA); do
  omp=0; odefs=""; [[ $o = omp6* ]] && { omp=1; odefs="-DKNN_SIMD=0 -DFIXED_NF"; }
  for fmt in double float fx16m0 fx16m1 fx32m0 fx32m1; do
    case $o in
      O3nfu)  [[ $fmt = fx* ]] && continue; odefs="-DKNN_FUSED_SERIAL=1 -DFIXED_NF";;
      O3nEA)  [[ $fmt = fx* ]] && odefs="-DFIXED_NF -DFX_EA=32 -DFX_ORDER=1" || odefs="-DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_EA=24";;
      omp6EA) [[ $fmt = fx* ]] && odefs="-DKNN_SIMD=0 -DFIXED_NF -DFX_EA=32 -DFX_ORDER=1" || odefs="-DKNN_SIMD=0 -DFIXED_NF -DKNN_EA=24";;
      O3nQB|omp6QB)
              case $fmt in float) qb=64;; double|fx16m0) qb=32;; *) continue;; esac
              odefs="-DFIXED_NF -DKNN_QB=$qb"; [ $o = omp6QB ] && odefs="$odefs -DKNN_SIMD=0";;
      O3nPCA|omp6PCA)
              [[ $fmt = *m1 ]] && continue
              odefs="-DFIXED_NF -DKNN_PCA=4 -DKNN_PCA2=16"
              [ $o = omp6PCA ] && odefs="$odefs -DKNN_SIMD=0" || { [[ $fmt = fx* ]] || odefs="$odefs -DKNN_FUSED_SERIAL=1"; };;
    esac
    case $fmt in
      double) dt=1; defs=""; W=; m=; F=;;  float) dt=2; defs=""; W=; m=; F=;;
      fx16m*) dt=4; W=16; m=${fmt: -1}; F=$([ $m = 0 ] && echo $F16M0 || echo $F16M1); defs="-DFX_MODE=$m -DFX_FRAC=$F";;
      fx32m*) dt=3; W=32; m=${fmt: -1}; F=$F32; defs="-DFX_MODE=$m -DFX_FRAC=$F";;
    esac
    cfg="${sc:0:1}_k${k}_${fmt}_${o}"
    have=$(grep -c "^$cfg," "$RUNS"); [ "$have" -ge "$NRUN" ] && continue
    make -s comp NAME="tf_$cfg" SCENARIO=$sc K=$k DT=$dt READ=2 USE_SQRT=0 OPT="${OPTF[$o]}" OMP=$omp DEFS="$defs $odefs" > "$OUT/last_build.log" 2>&1 \
      || { echo "$cfg BUILD FAILED"; continue; }
    cp "bin/tf_$cfg.cmd" "$OUT/" 2>/dev/null; rm -f "bin/tf_$cfg.cmd"
    for r in $(seq $((have+1)) $NRUN); do
      res=$(OMP_NUM_THREADS=6 REPEAT=1 ./bin/tf_$cfg </dev/null | grep '^RESULT')
      echo "$cfg,$sc,$k,$fmt,$W,$m,$F,$o,$r,$(sed -n 's/.*median_s=\([0-9.]*\).*/\1/p' <<< "$res"),$(sed -n 's/.* fail=\([0-9]*\).*/\1/p' <<< "$res"),$(sed -n 's/.* checksum=\([0-9]*\).*/\1/p' <<< "$res")" >> "$RUNS"
    done
    rm -f "bin/tf_$cfg"; echo "$cfg done"
  done
done; done; done
echo "end $(date '+%F %T')" >> "$OUT/env.txt"; echo "done: $RUNS"
