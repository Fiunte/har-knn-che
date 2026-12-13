#!/bin/bash
# s9_exact_qb.sh - exactness of query blocking (KNN_QB) in every fixed-point format (16-bit mode 0/1, 32-bit mode 0/1,
# K=3) and of KNN_QB_NOUNROLL in float/double (K = 3, 5, 20). Reference = the serial build of the same scenario, K
# and format (fixed point: its own classes; 16-bit mode 1 differs from float on WISDM). Laptop only, one pass each.
# Usage (from knn-ver1.0a/): ../../../../cp3/scripts/analysis/s9_exact_qb.sh
set -u
O3N="-O3 -march=native -Wall -Wextra -std=gnu2x"
pass=0; fail=0
ck() { ./bin/$1 | sed -n 's/.*checksum=\([0-9]*\).*/\1/p'; }
bld() {   # bld <name> <sc> <K> <DT> "<defs>"
  make -s comp NAME=$1 SCENARIO=$2 K=$3 DT=$4 READ=2 USE_SQRT=0 OPT="$O3N" DEFS="-DFIXED_NF $5" > /tmp/exq_$$.log 2>&1 \
    && ! grep -q warning /tmp/exq_$$.log
}
cmp() {   # cmp <label> <ref checksum> <name>
  local c; c=$(ck $3)
  if [ -n "$c" ] && [ "$c" = "$2" ]; then pass=$((pass+1)); st=OK; else fail=$((fail+1)); st=MISMATCH; fi
  printf "%-8s %-40s ref=%s got=%s\n" $st "$1" "$2" "$c"; rm -f bin/$3 bin/$3.cmd
}
for sc in wisdm pamap2; do
  for f in "fx16m0 4 0 13" "fx16m1 4 1 12" "fx32m0 3 0 24" "fx32m1 3 1 24"; do
    set -- $f; fmt=$1; dt=$2; FD="-DFX_MODE=$3 -DFX_FRAC=$4"
    bld exq_ref $sc 3 $dt "$FD" || { echo "BUILD FAIL ref $sc $fmt"; fail=$((fail+1)); continue; }
    r=$(ck exq_ref); rm -f bin/exq_ref bin/exq_ref.cmd
    for q in 16 64; do for u in 0 1; do
      if bld exq_t $sc 3 $dt "$FD -DKNN_QB=$q -DKNN_QB_NOUNROLL=$u"; then cmp "$sc K=3 $fmt QB=$q NOUNROLL=$u" "$r" exq_t
      else echo "BUILD FAIL $sc $fmt QB=$q U=$u"; fail=$((fail+1)); fi
    done; done
  done
  for dt in 1 2; do for k in 3 5 20; do
    bld exq_ref $sc $k $dt "" || { echo "BUILD FAIL ref $sc DT=$dt K=$k"; fail=$((fail+1)); continue; }
    r=$(ck exq_ref); rm -f bin/exq_ref bin/exq_ref.cmd
    for q in 16 64; do
      if bld exq_t $sc $k $dt "-DKNN_QB=$q -DKNN_QB_NOUNROLL=1"; then cmp "$sc K=$k DT=$dt QB=$q NOUNROLL=1" "$r" exq_t
      else echo "BUILD FAIL $sc DT=$dt K=$k QB=$q"; fail=$((fail+1)); fi
    done
  done; done
done
rm -f /tmp/exq_$$.log
echo "exactness: $pass OK, $fail failed"
