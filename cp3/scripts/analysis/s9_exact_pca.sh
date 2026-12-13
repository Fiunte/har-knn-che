#!/bin/bash
# s9_exact_pca.sh - exactness of the blocked training set with PCA block pruning (KNN_BLK + KNN_PCA) and the
# first-component-sorted outward scan (KNN_BLK_SORT), serial and OpenMP (shared K-th distance), with EA, and of the
# refactored plain blocked paths (blk_scan). Laptop only: one pass per build; checksum = the -O2 build of the same
# scenario, K and data type. Usage (from knn-ver1.0a/): ../../../../cp3/scripts/analysis/s9_exact_pca.sh [threads]
set -u
T=${1:-4}
BN="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
CF="-Wall -Wextra -std=gnu2x"
P="-DKNN_PCA=8 -DKNN_PCA2=16"
declare -A REF
ref() {
  local key="$1_$2_$3"
  if [ -z "${REF[$key]:-}" ]; then
    make -s comp NAME=exp_ref SCENARIO=$1 K=$2 DT=$3 READ=2 USE_SQRT=0 OPT="-O2" >/dev/null 2>&1 || { echo "REF BUILD FAIL $key"; exit 1; }
    REF[$key]=$(./bin/exp_ref | sed -n 's/.*checksum=\([0-9]*\).*/\1/p'); rm -f bin/exp_ref bin/exp_ref.cmd
  fi
  echo "${REF[$key]}"
}
pass=0; fail=0
run() {   # name scenario K DT OMP "defs" [threads]
  local name=$1 sc=$2 k=$3 dt=$4 omp=$5 defs=$6 th=${7:-$T}
  local r; r=$(ref $sc $k $dt)
  if ! make -s comp NAME=exp_$name SCENARIO=$sc K=$k DT=$dt READ=2 USE_SQRT=0 OMP=$omp OPT="$BN $CF" DEFS="$defs" > /tmp/exp_build_$$.log 2>&1; then
    echo "BUILD FAIL $name ($sc K=$k DT=$dt): $(grep -m1 -E 'error' /tmp/exp_build_$$.log)"; fail=$((fail+1)); return; fi
  local w; w=$(grep -c "warning" /tmp/exp_build_$$.log)
  local out; out=$(OMP_NUM_THREADS=$th ./bin/exp_$name | grep '^RESULT')
  local c; c=$(echo "$out" | sed -n 's/.*checksum=\([0-9]*\).*/\1/p')
  if [ "$c" = "$r" ]; then pass=$((pass+1)); st=OK; else fail=$((fail+1)); st=MISMATCH; fi
  printf "%-8s %-18s %-6s K=%-2s DT=%s T=%s warn=%s %s\n" "$st" "$name" "$sc" "$k" "$dt" "$th" "$w" "$(echo "$out" | grep -o 'fail=[0-9]* checksum=[0-9]*')"
  rm -f bin/exp_$name bin/exp_$name.cmd
}
for sc in wisdm pamap2; do
  for dt in 2 1; do
    for k in 3 5 20; do
      run blk32          $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32"
      run blk32omp       $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32"
      run blkpca         $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 $P"
      run blkpcaomp      $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P"
      run blksort        $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1"
      run blksortea      $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1 -DKNN_EA=8"
      run blksortomp     $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1"
      run blksortomp8    $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1" 8
      run blksortomp1    $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1" 1
      run pers2blk       $sc $k $dt 1 "-DFIXED_NF -DKNN_PERSIST=2 -DKNN_BLK=32"
    done
  done
done
rm -f /tmp/exp_build_$$.log
echo "exactness: $pass OK, $fail failed"
