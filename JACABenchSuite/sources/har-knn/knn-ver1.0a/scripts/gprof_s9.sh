#!/bin/bash
# gprof_s9.sh - top-5 hotspots of every new version (professor's requirement), same gprof method as CP1 and runbook
# part 3c: -O2 -g -pg -fno-inline, WISDM, no sqrt, 20 passes; output results/gprof_s9_<name>.txt (flat profile head).
# Serial builds; the two OpenMP versions (strict scan, persistent region) run with OMP_NUM_THREADS=1 because gprof
# samples only the main thread (libgomp itself is not instrumented, so its time is not attributed); their outlined
# parallel regions appear as <function>__omp_fn_0 (dots of compiler-generated names become '_').
# usage (from knn-ver1.0a/):  ./scripts/gprof_s9.sh    (the fx16m0/fx32m0/fx16m1 rows redo runbook 3c with the symbol fix)
set -u
cd "$(dirname "$0")/.."
FX="-DFX_MODE=0 -DFX_FRAC=13 -DFIXED_NF"
while read -r n k dt omp defs; do
  [ -z "$n" ] && continue
  make -s comp NAME=pg_$n SCENARIO=wisdm K=$k DT=$dt READ=2 USE_SQRT=0 OMP=$omp OPT="-O2 -g -pg -fno-inline" DEFS="$defs" \
    || { echo "$n BUILD FAILED"; continue; }
  rm -f gmon.out
  OMP_NUM_THREADS=1 REPEAT=20 ./bin/pg_$n </dev/null | grep '^RESULT' | grep -o 'fail=[0-9]* checksum=[0-9]*' | sed "s/^/$n /"
  # gprof (binutils 2.38) drops some compiler-generated names (get_3_NN._omp_fn.0, knn_distance_ea.constprop.0) and
  # charges their samples to the previous symbol (e.g. frame_dummy): rename every dotted function symbol (same
  # addresses, '.' -> '_') before reading the profile
  ren=$(nm ./bin/pg_$n | awk '$2 ~ /^[tT]$/ && $3 ~ /\./ {s = $3; gsub(/\./, "_", s); printf "--redefine-sym %s=%s ", $3, s}')
  objcopy $ren ./bin/pg_$n ./bin/pg_${n}_g
  gprof -b -p ./bin/pg_${n}_g gmon.out | head -12 > results/gprof_s9_$n.txt
  rm -f gmon.out bin/pg_$n bin/pg_${n}_g bin/pg_$n.cmd
done <<EOF
f_ea        3  2 0 -DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_EA=24
f_qb        3  2 0 -DFIXED_NF -DKNN_QB=64
f_pca       3  2 0 -DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_PCA=4 -DKNN_PCA2=16
f_blk       3  2 0 -DFIXED_NF -DKNN_BLK=32
f_blkea     3  2 0 -DFIXED_NF -DKNN_BLK=32 -DKNN_EA=8
f_blksort   3  2 0 -DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1
f_blksortf  3  2 0 -DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1
f_strict_t1 3  2 1 -DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1
f_pers2_t1  3  2 1 -DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2
fx16_ea     3  4 0 $FX -DFX_EA=32 -DFX_ORDER=1
fx16_qb     3  4 0 $FX -DKNN_QB=32
fx16_pca    3  4 0 $FX -DKNN_PCA=4 -DKNN_PCA2=16
fx16_blk    3  4 0 $FX -DFX_BLK=16
k20_f_O2    20 2 0 -DFIXED_NF
k20_f_fuK   20 2 0 -DFIXED_NF -DKNN_FUSED_K=1
k20_f_blk   20 2 0 -DFIXED_NF -DKNN_BLK=32
k20_f_blksort 20 2 0 -DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1
fx16m0      3  4 0 -DFX_MODE=0 -DFX_FRAC=13
fx32m0      3  3 0 -DFX_MODE=0 -DFX_FRAC=24
fx16m1      3  4 0 -DFX_MODE=1 -DFX_FRAC=12
EOF
echo "done: results/gprof_s9_*.txt"
