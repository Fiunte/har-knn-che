#!/bin/bash
# s9_exact_seed.sh - exactness of KNN_SEED (the previous query's K neighbours bound the scan of the next one) on the
# plain blocked scan, with EA, with PCA block pruning (serial, OpenMP) and with the sorted outward scan (OpenMP).
# Laptop only: one pass per build; checksum = the -O2 build of the same
# scenario, K and data type. Usage (from knn-ver1.0a/): ../../../../cp3/scripts/analysis/s9_exact_seed.sh [threads]
set -u
T=${1:-4}
BN="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
CF="-Wall -Wextra -std=gnu2x"
P="-DKNN_PCA=8 -DKNN_PCA2=16"
declare -A REF
ref() {
  local key="$1_$2_$3"
  if [ -z "${REF[$key]:-}" ]; then
    make -s comp NAME=exs_ref SCENARIO=$1 K=$2 DT=$3 READ=2 USE_SQRT=0 OPT="-O2" >/dev/null 2>&1 || { echo "REF BUILD FAIL $key"; exit 1; }
    REF[$key]=$(./bin/exs_ref | sed -n 's/.*checksum=\([0-9]*\).*/\1/p'); rm -f bin/exs_ref bin/exs_ref.cmd
  fi
  echo "${REF[$key]}"
}
pass=0; fail=0
run() {   # name scenario K DT OMP "defs" [threads]
  local name=$1 sc=$2 k=$3 dt=$4 omp=$5 defs=$6 th=${7:-$T}
  local r; r=$(ref $sc $k $dt)
  if ! make -s comp NAME=exs_$name SCENARIO=$sc K=$k DT=$dt READ=2 USE_SQRT=0 OMP=$omp OPT="$BN $CF" DEFS="$defs" > /tmp/exs_build_$$.log 2>&1; then
    echo "BUILD FAIL $name ($sc K=$k DT=$dt): $(grep -m1 -E 'error' /tmp/exs_build_$$.log)"; fail=$((fail+1)); return; fi
  local w; w=$(grep -c "warning" /tmp/exs_build_$$.log)
  local out; out=$(OMP_NUM_THREADS=$th ./bin/exs_$name | grep '^RESULT')
  local c; c=$(echo "$out" | sed -n 's/.*checksum=\([0-9]*\).*/\1/p')
  if [ "$c" = "$r" ]; then pass=$((pass+1)); st=OK; else fail=$((fail+1)); st=MISMATCH; fi
  printf "%-8s %-18s %-6s K=%-2s DT=%s T=%s warn=%s %s\n" "$st" "$name" "$sc" "$k" "$dt" "$th" "$w" "$(echo "$out" | grep -o 'fail=[0-9]* checksum=[0-9]*')"
  rm -f bin/exs_$name bin/exs_$name.cmd
}
for sc in wisdm pamap2; do
  for dt in 2 1; do
    for k in 3 5 20; do
      run seed           $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 -DKNN_SEED=1"
      run seedea         $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 -DKNN_SEED=1 -DKNN_EA=8"
      run seedomp        $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 -DKNN_SEED=1"
      run seedpca        $sc $k $dt 0 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_SEED=1"
      run seedpcaomp     $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_SEED=1"
      run seedsortomp    $sc $k $dt 1 "-DFIXED_NF -DKNN_BLK=32 $P -DKNN_BLK_SORT=1 -DKNN_SEED=1"
    done
  done
done
rm -f /tmp/exs_build_$$.log
echo "exactness: $pass OK, $fail failed"
