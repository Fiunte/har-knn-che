#!/bin/bash
# build_s7.sh - binaries for power session s7 (CP3, TODO 3.5): fixed point vs float/double on x86,
# WISDM, K=3, serial, no sqrt. Fraction bits chosen from the accuracy sweep (cp3/results/fx_accuracy_summary.md):
# Q3.13 (16-bit mode 0), Q4.12 (16-bit mode 1), Q8.24 (32-bit). Override with F16M0= F16M1= F32=.
# usage (from knn-ver1.0a/):  ./scripts/build_s7.sh
set -e
cd "$(dirname "$0")/.."
F16M0=${F16M0:-13} F16M1=${F16M1:-12} F32=${F32:-24}
b() { make -s comp NAME=w_k3_$1 SCENARIO=wisdm K=3 DT=$2 READ=2 USE_SQRT=0 OPT="$3" DEFS="$4" OMP=${5:-0}; echo "built w_k3_$1: DT=$2 $3 $4 OMP=${5:-0}"; }
# OpenMP builds: the flags of CP1's best build (OMPfx_ns: BESTS -fopenmp, -DKNN_SIMD=0 -DFIXED_NF, no sqrt), run with 6 threads
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math"
b d_O2        1 "-O2" ""
b f_O2        2 "-O2" ""
b fx16m0_O2   4 "-O2" "-DFX_MODE=0 -DFX_FRAC=$F16M0"
b fx16m1_O2   4 "-O2" "-DFX_MODE=1 -DFX_FRAC=$F16M1"
b fx32m0_O2   3 "-O2" "-DFX_MODE=0 -DFX_FRAC=$F32"
b fx32m1_O2   3 "-O2" "-DFX_MODE=1 -DFX_FRAC=$F32"
b f_O3n       2 "-O3 -march=native" ""
b fx16m0_O3n  4 "-O3 -march=native" "-DFX_MODE=0 -DFX_FRAC=$F16M0"
b fx16m1_O3n  4 "-O3 -march=native" "-DFX_MODE=1 -DFX_FRAC=$F16M1"
b f_OMP6      2 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF" 1
b fx16m0_OMP6 4 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF -DFX_MODE=0 -DFX_FRAC=$F16M0" 1
b fx16m1_OMP6 4 "$BESTS -fopenmp" "-DKNN_SIMD=0 -DFIXED_NF -DFX_MODE=1 -DFX_FRAC=$F16M1" 1
for t in d_O2 f_O2 fx16m0_O2 fx16m1_O2 fx32m0_O2 fx32m1_O2 f_O3n fx16m0_O3n fx16m1_O3n f_OMP6 fx16m0_OMP6 fx16m1_OMP6; do
  printf '%-11s ' $t; OMP_NUM_THREADS=6 REPEAT=1 ./bin/w_k3_$t </dev/null | grep '^RESULT' | grep -o 'median_s=[0-9.]* .*fail=[0-9]* checksum=[0-9]*'
done
