#!/bin/bash
# exactness of early abandoning (FX_EA/FX_ORDER/KNN_EA): checksum of every variant vs its plain twin
cd /home/pedro/Desktop/CHE/JACABenchSuite/sources/har-knn/knn-ver1.0a
run() { # name scen dt omp threads defs...
  local n=$1 sc=$2 dt=$3 omp=$4 th=$5; shift 5
  make -s comp NAME=ea_$n SCENARIO=$sc K=3 DT=$dt READ=2 USE_SQRT=0 OPT="-O3 -march=native" DEFS="$*" OMP=$omp >/dev/null 2>$D/ea_err_$n.txt || { echo "$n BUILD FAILED: $(head -3 $D/ea_err_$n.txt)"; return; }
  local r; r=$(OMP_NUM_THREADS=$th ./bin/ea_$n 2>/dev/null | grep -o "median_s=[0-9.]*\|checksum=[0-9]*" | tr '\n' ' ')
  rm -f bin/ea_$n bin/ea_$n.cmd; echo "$n $r"
}
D=/tmp/claude-1000/s/231328013669/scratchpad
for f in "16m0 4 -DFX_MODE=0 -DFX_FRAC=13" "16m1 4 -DFX_MODE=1 -DFX_FRAC=12" "32m0 3 -DFX_MODE=0 -DFX_FRAC=24" "32m1 3 -DFX_MODE=1 -DFX_FRAC=24"; do
  set -- $f; tag=$1; dt=$2; shift 2
  for sc in wisdm pamap2; do
    run ${tag}_${sc}_ref $sc $dt 0 1 "$* -DFIXED_NF"
    for ea in 4 8; do for o in 0 1; do run ${tag}_${sc}_ea${ea}o$o $sc $dt 0 1 "$* -DFIXED_NF -DFX_EA=$ea -DFX_ORDER=$o"; done; done
  done
  for th in 1 3 8; do run ${tag}_wisdm_omp_ea4o1_T$th wisdm $dt 1 $th "$* -DKNN_SIMD=0 -DFIXED_NF -DFX_EA=4 -DFX_ORDER=1"; done
done
for sc in wisdm pamap2; do
  run f_${sc}_ref $sc 2 0 1 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF"
  for ea in 4 8; do run f_${sc}_ea$ea $sc 2 0 1 "-DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_EA=$ea"; done
  for th in 1 3 8; do run f_${sc}_omp_ea4_T$th $sc 2 1 $th "-DKNN_SIMD=0 -DFIXED_NF -DKNN_EA=4"; done
  run f_${sc}_omp_ref_T8 $sc 2 1 8 "-DKNN_SIMD=0 -DFIXED_NF"
done
echo DONE
