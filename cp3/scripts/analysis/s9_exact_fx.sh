#!/bin/bash
# s9_exact_fx.sh - exactness of the fixed-point blocked training set (FX_BLK in src/knn_fx.c, 16-bit mode 0 Q3.13),
# with FX_EA / FX_ORDER, serial and OpenMP, K = 3/5/20, WISDM and PAMAP2. Laptop only: one pass per build; the
# checksum must equal the -O2 fx16 mode 0 build of the same scenario and K. Timing is NOT measured here.
# Usage (from knn-ver1.0a/): ../../../../cp3/scripts/analysis/s9_exact_fx.sh [threads]
set -u
T=${1:-4}
BN="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
CF="-Wall -Wextra -std=gnu2x"
FX="-DFX_MODE=0 -DFX_FRAC=13"
declare -A REF
ref() {   # $1 scenario $2 K -> reference checksum (fx16 mode 0, -O2)
  local key="$1_$2"
  if [ -z "${REF[$key]:-}" ]; then
    make -s comp NAME=exf_ref SCENARIO=$1 K=$2 DT=4 READ=2 USE_SQRT=0 OPT="-O2" DEFS="$FX" >/dev/null 2>&1 || { echo "REF BUILD FAIL $key"; exit 1; }
    REF[$key]=$(./bin/exf_ref | sed -n 's/.*checksum=\([0-9]*\).*/\1/p'); rm -f bin/exf_ref bin/exf_ref.cmd
  fi
  echo "${REF[$key]}"
}
pass=0; fail=0
run() {   # name scenario K OMP "defs"
  local name=$1 sc=$2 k=$3 omp=$4 defs=$5
  local r; r=$(ref $sc $k)
  if ! make -s comp NAME=exf_$name SCENARIO=$sc K=$k DT=4 READ=2 USE_SQRT=0 OMP=$omp OPT="$BN $CF" DEFS="$FX $defs" > /tmp/exf_build_$$.log 2>&1; then
    echo "BUILD FAIL $name ($sc K=$k): $(grep -m1 -E 'error' /tmp/exf_build_$$.log)"; fail=$((fail+1)); return; fi
  local w; w=$(grep -c "warning" /tmp/exf_build_$$.log)
  local out; out=$(OMP_NUM_THREADS=$T ./bin/exf_$name | grep '^RESULT')
  local c; c=$(echo "$out" | sed -n 's/.*checksum=\([0-9]*\).*/\1/p')
  if [ "$c" = "$r" ]; then pass=$((pass+1)); st=OK; else fail=$((fail+1)); st=MISMATCH; fi
  printf "%-8s %-16s %-6s K=%-2s warn=%s %s (ref %s)\n" "$st" "$name" "$sc" "$k" "$w" "$(echo "$out" | grep -o 'fail=[0-9]* checksum=[0-9]*')" "$r"
  rm -f bin/exf_$name bin/exf_$name.cmd
}
for sc in wisdm pamap2; do
  for k in 3 5 20; do
    run fxblk16       $sc $k 0 "-DFIXED_NF -DFX_BLK=16"
    run fxblk32       $sc $k 0 "-DFIXED_NF -DFX_BLK=32"
    run fxblk16nf     $sc $k 0 "-DFX_BLK=16"
    run fxblk16ea8    $sc $k 0 "-DFIXED_NF -DFX_BLK=16 -DFX_EA=8"
    run fxblk16ea8o   $sc $k 0 "-DFIXED_NF -DFX_BLK=16 -DFX_EA=8 -DFX_ORDER=1"
    run fxblk16omp    $sc $k 1 "-DFIXED_NF -DFX_BLK=16 -DKNN_SIMD=0"
    run fxblk32eaomp  $sc $k 1 "-DFIXED_NF -DFX_BLK=32 -DFX_EA=16 -DFX_ORDER=1 -DKNN_SIMD=0"
  done
done
rm -f /tmp/exf_build_$$.log
echo "exactness: $pass OK, $fail failed"
