#!/bin/bash
# build_s9.sh - binaries for power session s9 (second desktop session: CP1 section 4 ideas, all exact), WISDM, no sqrt:
#   blocked training set (KNN_BLK=32 float / FX_BLK=16 fx16 in double lanes: one SIMD lane per training point,
#   streaming), with early abandoning per block, and with PCA block pruning + first-component sort (KNN_BLK_SORT); OpenMP strict '<' scan (KNN_OMP_STRICT) with EA / PCA; one
#   persistent parallel region (KNN_PERSIST 1/2); OpenMP builds at 1 and 8 threads (runtime, configs_s9.txt);
#   K=20: default, fused serial top-K (KNN_FUSED_K), blocked, OpenMP top-K (KNN_PAR_SELECT=1), OpenMP blocked.
#   f_fu_O3n, fx16_O3n and f_OMP6 are the s8 builds again (link between the sessions).
# usage (from knn-ver1.0a/):  ./scripts/build_s9.sh      every K=3 line must show checksum=14414718799558193097,
#   every K=20 line checksum=1656841244236313934   (29 binaries)
set -e
cd "$(dirname "$0")/.."
O3N="-O3 -march=native"
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
FU="-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
FX="-DFX_MODE=0 -DFX_FRAC=13 -DFIXED_NF"
OMPD="-DKNN_SIMD=0 -DFIXED_NF"
b() { make -s comp NAME=w_k$1_$2 SCENARIO=wisdm K=$1 DT=$3 READ=2 USE_SQRT=0 OPT="$4" DEFS="$5" OMP=${6:-0}; echo "built w_k$1_$2: DT=$3 $4 $5 OMP=${6:-0}"; }
b 3  f_fu_O3n            2 "$O3N"   "$FU"
b 3  f_blk32_O3n         2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32"
b 3  f_blk32ea_O3n       2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32 -DKNN_EA=8"
b 3  fx16_O3n            4 "$O3N"   "$FX"
b 3  fx16_blk16_O3n      4 "$O3N"   "$FX -DFX_BLK=16"
b 3  fx16_blk16ea_O3n    4 "$O3N"   "$FX -DFX_BLK=16 -DFX_EA=4 -DFX_ORDER=1"
b 3  f_blksort_O3n       2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1"
b 3  f_blksortf_O3n      2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
b 3  f_OMP6              2 "$BESTS -fopenmp" "$OMPD" 1
b 3  f_OMP6_strict       2 "$BESTS -fopenmp" "$OMPD -DKNN_OMP_STRICT=1" 1
b 3  f_OMP6_strict_ea24  2 "$BESTS -fopenmp" "$OMPD -DKNN_OMP_STRICT=1 -DKNN_EA=24" 1
b 3  f_OMP6_strict_pca   2 "$BESTS -fopenmp" "$OMPD -DKNN_OMP_STRICT=1 -DKNN_PCA=4 -DKNN_PCA2=16" 1
b 3  f_OMP6_blk32        2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32" 1
b 3  f_OMP6_blk32ea      2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32 -DKNN_EA=8" 1
b 3  f_OMP6_pers1        2 "$BESTS -fopenmp" "$OMPD -DKNN_PERSIST=1" 1
b 3  f_OMP6_pers2        2 "$BESTS -fopenmp" "$OMPD -DKNN_PERSIST=2" 1
b 3  f_OMP6_pers2blk     2 "$BESTS -fopenmp" "$OMPD -DKNN_PERSIST=2 -DKNN_BLK=32" 1
b 3  f_OMP6_blksort      2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1" 1
b 3  f_OMP6_blksortf     2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1" 1
b 3  fx16_OMP6_blk16     4 "$BESTS -fopenmp" "-DKNN_SIMD=0 $FX -DFX_BLK=16" 1
b 3  fx16_OMP6_blk16ea   4 "$BESTS -fopenmp" "-DKNN_SIMD=0 $FX -DFX_BLK=16 -DFX_EA=4 -DFX_ORDER=1" 1
b 20 f_O3n               2 "$O3N"   "-DFIXED_NF"
b 20 f_fuK_O3n           2 "$O3N"   "-DFIXED_NF -DKNN_FUSED_K=1"
b 20 f_blk32_O3n         2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32"
b 20 f_OMP6_ps           2 "$BESTS -fopenmp" "$OMPD -DKNN_PAR_SELECT=1" 1
b 20 f_OMP6_blk32        2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32" 1
b 20 f_blksort_O3n       2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1"
b 20 f_blksortf_O3n      2 "$O3N"   "-DFIXED_NF -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
b 20 f_OMP6_blksort      2 "$BESTS -fopenmp" "$OMPD -DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1" 1
for t in $(cut -d'|' -f2 configs/configs_s9.txt | sort -u); do
  printf '%-22s ' $t; OMP_NUM_THREADS=6 REPEAT=1 ./bin/$t </dev/null | grep '^RESULT' | grep -o 'median_s=[0-9.]* .*fail=[0-9]* checksum=[0-9]*'
done
