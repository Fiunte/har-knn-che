#!/bin/bash
# build_s8.sh - binaries for power session s8 (CP3 ideas E1 + early abandoning), WISDM, K=3, no sqrt:
#   early abandoning (exact): float KNN_EA=24 (fused serial / OpenMP), fixed point FX_EA=32 + FX_ORDER=1 (variance order)
#   query blocking (KNN_QB: 64 float / 32 fx16 queries per pass over the training set, one SIMD lane per query),
#   principal-component pruning (KNN_PCA=4 KNN_PCA2=16: exact lower bound, see src/knn_pca.h),
#   PGO (-fprofile-generate, one pass, -fprofile-use), JCC-erratum alignment (Kaby Lake: -Wa,-mbranches-within-32B-boundaries
#   -falign-loops=32), clang if installed; OpenMP 6 threads with/without binding and active wait (runtime, configs_s8.txt)
# usage (from knn-ver1.0a/):  ./scripts/build_s8.sh      every line must show checksum=14414718799558193097
#   (19 binaries; 21 with clang)
set -e
cd "$(dirname "$0")/.."
O3N="-O3 -march=native"
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
FU="-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
FX="-DFX_MODE=0 -DFX_FRAC=13 -DFIXED_NF"
EAF="-DKNN_EA=24"; EAX="-DFX_EA=32 -DFX_ORDER=1"; PCA="-DKNN_PCA=4 -DKNN_PCA2=16"
b() { make -s comp NAME=w_k3_$1 SCENARIO=wisdm K=3 DT=$2 READ=2 USE_SQRT=0 OPT="$3" DEFS="$4" OMP=${5:-0} ${CCX:+CC=$CCX}; echo "built w_k3_$1: DT=$2 $3 $4 OMP=${5:-0} ${CCX:+CC=$CCX}"; }
pgo() {   # pgo <name> <DT> <defs>: instrumented build, one training pass, final build with the profile (same NAME)
  local d=$PWD/bin/pgo_$1; rm -rf $d; mkdir -p $d
  b $1 $2 "$O3N -fprofile-generate -fprofile-dir=$d" "$3" >/dev/null
  REPEAT=1 ./bin/w_k3_$1 </dev/null >/dev/null
  b $1 $2 "$O3N -fprofile-use -fprofile-dir=$d -fprofile-correction" "$3"
}
b f_fu_O3n        2 "$O3N" "$FU"
b f_fu_ea24_O3n   2 "$O3N" "$FU $EAF"
b f_fu_jcc        2 "$O3N -falign-loops=32 -Wa,-mbranches-within-32B-boundaries" "$FU"
pgo f_fu_pgo      2 "$FU"
b fx16_O3n        4 "$O3N" "$FX"
b fx16_ea32o_O3n  4 "$O3N" "$FX $EAX"
b fx16_ea32o_jcc  4 "$O3N -falign-loops=32 -Wa,-mbranches-within-32B-boundaries" "$FX $EAX"
pgo fx16_ea32o_pgo 4 "$FX $EAX"
b f_OMP6          2 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF" 1
b f_OMP6_ea24     2 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF $EAF" 1
b fx16_OMP6       4 "$BESTS -fopenmp" "-DKNN_SIMD=0 $FX" 1
b fx16_OMP6_ea32o 4 "$BESTS -fopenmp" "-DKNN_SIMD=0 $FX $EAX" 1
b f_qb64_O3n      2 "$O3N" "-DFIXED_NF -DKNN_QB=64"
b fx16_qb32_O3n   4 "$O3N" "$FX -DKNN_QB=32"
b f_pca_O3n       2 "$O3N" "$FU $PCA"
b fx16_pca_O3n    4 "$O3N" "$FX $PCA"
b f_OMP6_qb64     2 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF -DKNN_QB=64" 1
b fx16_OMP6_qb32  4 "$BESTS -fopenmp" "-DKNN_SIMD=0 $FX -DKNN_QB=32" 1
b f_OMP6_pca      2 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF $PCA" 1
L="f_fu_O3n f_fu_ea24_O3n f_fu_jcc f_fu_pgo fx16_O3n fx16_ea32o_O3n fx16_ea32o_jcc fx16_ea32o_pgo f_OMP6 f_OMP6_ea24 fx16_OMP6 fx16_OMP6_ea32o"
L="$L f_qb64_O3n fx16_qb32_O3n f_pca_O3n fx16_pca_O3n f_OMP6_qb64 fx16_OMP6_qb32 f_OMP6_pca"
if command -v clang >/dev/null; then
  CCX=clang b f_fu_clang 2 "$O3N" "$FU"; CCX=clang b fx16_ea32o_clang 4 "$O3N" "$FX $EAX"; L="$L f_fu_clang fx16_ea32o_clang"
else echo "clang not installed: clang configs skipped (sudo apt install clang adds them; remove their lines from configs_s8.txt otherwise)"; fi
for t in $L; do
  printf '%-17s ' $t; OMP_NUM_THREADS=6 REPEAT=1 ./bin/w_k3_$t </dev/null | grep '^RESULT' | grep -o 'median_s=[0-9.]* .*fail=[0-9]* checksum=[0-9]*'
done
