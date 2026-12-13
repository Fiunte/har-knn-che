#!/bin/bash
# s9_exact.sh - exactness of the CP1 section 4 ideas (knn_blk.h: KNN_OMP_STRICT, KNN_BLK, KNN_FUSED_K, KNN_PERSIST)
# and of the general-K extensions (EA, PCA, query blocking for K = 5/20). Laptop only: one pass per build, the
# checksum must equal the -O2 build of the same scenario, K and data type (no sqrt). Timing is NOT measured here.
# Usage (from knn-ver1.0a/): ../../../../cp3/scripts/analysis/s9_exact.sh [threads]   -> one line per build
set -u
T=${1:-4}
BN="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
CF="-Wall -Wextra -std=gnu2x"
declare -A REF
ref() {   # $1 scenario $2 K $3 DT -> reference checksum
  local key="$1_$2_$3"
  if [ -z "${REF[$key]:-}" ]; then
    make -s comp NAME=ex_ref SCENARIO=$1 K=$2 DT=$3 READ=2 USE_SQRT=0 OPT="-O2" >/dev/null 2>&1 || { echo "REF BUILD FAIL $key"; exit 1; }
    REF[$key]=$(./bin/ex_ref | sed -n 's/.*checksum=\([0-9]*\).*/\1/p'); rm -f bin/ex_ref bin/ex_ref.cmd
  fi
  echo "${REF[$key]}"
}
pass=0; fail=0
run() {   # name scenario K DT OMP "defs" [env]
  local name=$1 sc=$2 k=$3 dt=$4 omp=$5 defs=$6 envs=${7:-}
  local r; r=$(ref $sc $k $dt)
  if ! make -s comp NAME=ex_$name SCENARIO=$sc K=$k DT=$dt READ=2 USE_SQRT=0 OMP=$omp OPT="$BN $CF" DEFS="$defs" > /tmp/ex_build_$$.log 2>&1; then
    echo "BUILD FAIL $name ($sc K=$k DT=$dt): $(grep -m1 -E 'error' /tmp/ex_build_$$.log)"; fail=$((fail+1)); return; fi
  local w; w=$(grep -c "warning" /tmp/ex_build_$$.log)
  local out; out=$(env OMP_NUM_THREADS=$T $envs ./bin/ex_$name | grep '^RESULT')
  local c; c=$(echo "$out" | sed -n 's/.*checksum=\([0-9]*\).*/\1/p')
  if [ "$c" = "$r" ]; then pass=$((pass+1)); st=OK; else fail=$((fail+1)); st=MISMATCH; fi
  printf "%-8s %-22s %-6s K=%-2s DT=%s warn=%s %s\n" "$st" "$name" "$sc" "$k" "$dt" "$w" "$(echo "$out" | grep -o 'fail=[0-9]* checksum=[0-9]*')"
  rm -f bin/ex_$name bin/ex_$name.cmd
}
for sc in wisdm pamap2; do
  for dt in 2 1; do
    # K = 3
    run strict      $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1"
    run strictEA    $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1 -DKNN_EA=24"
    run strictPCA   $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_OMP_STRICT=1 -DKNN_PCA=4 -DKNN_PCA2=16"
    for b in 16 32 64; do
      run blk$b       $sc 3 $dt 0 "-DFIXED_NF -DKNN_BLK=$b"
      run blk${b}omp  $sc 3 $dt 1 "-DFIXED_NF -DKNN_BLK=$b"
    done
    run blk32ea     $sc 3 $dt 0 "-DFIXED_NF -DKNN_BLK=32 -DKNN_EA=16"
    run blk32eaomp  $sc 3 $dt 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_EA=16"
    run pers1       $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=1"
    run pers2       $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2"
    run pers2ea     $sc 3 $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2 -DKNN_EA=24"
    run pers2blk    $sc 3 $dt 1 "-DFIXED_NF -DKNN_PERSIST=2 -DKNN_BLK=32"
    run pers1blk1t  $sc 3 $dt 1 "-DFIXED_NF -DKNN_PERSIST=1 -DKNN_BLK=32" "OMP_NUM_THREADS=1"
    # K = 5 and 20
    for k in 5 20; do
      run fusedK       $sc $k $dt 0 "-DFIXED_NF -DKNN_FUSED_K=1"
      run fusedKea     $sc $k $dt 0 "-DFIXED_NF -DKNN_FUSED_K=1 -DKNN_EA=24"
      run fusedKpca    $sc $k $dt 0 "-DFIXED_NF -DKNN_FUSED_K=1 -DKNN_PCA=4 -DKNN_PCA2=16"
      run parEA        $sc $k $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1 -DKNN_EA=24"
      run parPCA       $sc $k $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PAR_SELECT=1 -DKNN_PCA=4 -DKNN_PCA2=16"
      run blk32K       $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32"
      run blk32Komp    $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32"
      run blk32Kea     $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 -DKNN_EA=16"
      run qbK          $sc $k $dt 0 "-DFIXED_NF -DKNN_QB=64"
      run qbKomp       $sc $k $dt 1 "-DFIXED_NF -DKNN_QB=64"
      run persK        $sc $k $dt 1 "-DKNN_SIMD=0 -DFIXED_NF -DKNN_PERSIST=2"
      run persKblk     $sc $k $dt 1 "-DFIXED_NF -DKNN_PERSIST=1 -DKNN_BLK=32"
    done
  done
done
rm -f /tmp/ex_build_$$.log
echo "exactness: $pass OK, $fail failed"
