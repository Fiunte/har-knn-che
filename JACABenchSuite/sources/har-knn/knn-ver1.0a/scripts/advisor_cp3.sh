#!/bin/bash
# advisor_cp3.sh - Intel Advisor roofline of the three Checkpoint 3 PC builds (desktop, WSL2), for the report figures.
#   adv_cp3_blksortf_T1   float, blocked + PCA pruning + sorted scan, float bounds, 1 thread   (s9 f_blksortf_O3n)
#   adv_cp3_blksortf_T6   the same, OpenMP 6 threads                                          (s9 f_OMP_T6_blksortf)
#   adv_cp3_fx16blkea_T6  fx16 Q3.13, blocked + early abandoning, OpenMP 6 threads            (s9 fx16_OMP_T6_blk16ea)
# Same build lines as scripts/build_s9.sh plus -g. All three runs must print checksum=14414718799558193097 (fx16 Q3.13
# gives the same classes as float on WISDM K=3).
# Profiler times are never results; only the roofline position of the hot loop is used.
# Run from knn-ver1.0a/:  bash scripts/advisor_cp3.sh 2>&1 | tee results/profiling/advisor_cp3.log
# Output committed for the report: results/profiling/advisor_cp3/<run>_roofline.html (Advisor's own roofline page)
# and <run>_survey.csv (per-loop self time, GFLOPS/GINTOPS, arithmetic intensity).
# Needs Intel Advisor in WSL (once):
#   sudo apt install -y gpg wget
#   wget -O- https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB | gpg --dearmor | sudo tee /usr/share/keyrings/oneapi-archive-keyring.gpg > /dev/null
#   echo "deb [signed-by=/usr/share/keyrings/oneapi-archive-keyring.gpg] https://apt.repos.intel.com/oneapi all main" | sudo tee /etc/apt/sources.list.d/oneAPI.list
#   sudo apt update && sudo apt install -y intel-oneapi-advisor
set -e
set -o pipefail
cd "$(dirname "$0")/.."
source /opt/intel/oneapi/setvars.sh > /dev/null 2>&1 || true
command -v advisor > /dev/null || source /opt/intel/oneapi/advisor/latest/env/vars.sh > /dev/null 2>&1 || true
command -v advisor > /dev/null || { echo "ERROR: advisor not found. Install it with the commands at the top of this script."; exit 1; }
OUT=results/profiling/advisor_cp3; mkdir -p $OUT
O3N="-O3 -march=native -g"
BESTS="-O3 -march=native -fno-math-errno -fassociative-math -fno-signed-zeros -fno-trapping-math -g"
FX="-DFX_MODE=0 -DFX_FRAC=13 -DFIXED_NF"
OMPD="-DKNN_SIMD=0 -DFIXED_NF"
PCA="-DKNN_BLK=32 -DKNN_PCA=8 -DKNN_PCA2=16 -DKNN_BLK_SORT=1 -DKNN_PCA_F32=1"
b() { make -s comp NAME=$1 SCENARIO=wisdm K=3 DT=$2 READ=2 USE_SQRT=0 OPT="$3" DEFS="$4" OMP=${5:-0}; echo "built $1"; }
b w_k3_f_blksortf_g      2 "$O3N"             "-DFIXED_NF $PCA"
b w_k3_f_OMP6_blksortf_g 2 "$BESTS -fopenmp"  "$OMPD $PCA" 1
b w_k3_fx16_OMP6_blkea_g 4 "$BESTS -fopenmp"  "-DKNN_SIMD=0 $FX -DFX_BLK=16 -DFX_EA=4 -DFX_ORDER=1" 1

sudo sysctl -w kernel.yama.ptrace_scope=0
run() {  # $1 project dir, $2 threads, $3 binary, $4 roofline data type (float|int)
  rm -rf "$1"
  OMP_NUM_THREADS=$2 OMP_PROC_BIND=false REPEAT=100 advisor --collect=roofline --project-dir="$1" -- ./bin/$3 > $OUT/$1_run.log 2>&1
  grep -q "checksum=14414718799558193097" $OUT/$1_run.log || { echo "ERROR: wrong or missing checksum in $OUT/$1_run.log"; exit 1; }
  grep -E "checksum" $OUT/$1_run.log | tail -1
  advisor --report=roofline --data-type=$4 --project-dir="$1" --report-output=$OUT/$1_roofline.html > /dev/null 2>&1 \
    || advisor --report=roofline --project-dir="$1" --report-output=$OUT/$1_roofline.html
  advisor --report=survey --show-all-columns --format=csv --project-dir="$1" --report-output=$OUT/$1_survey.csv > /dev/null 2>&1 \
    || advisor --report=survey --format=csv --project-dir="$1" --report-output=$OUT/$1_survey.csv
  echo "done $1"
}
run adv_cp3_blksortf_T1  1 w_k3_f_blksortf_g      float
run adv_cp3_blksortf_T6  6 w_k3_f_OMP6_blksortf_g float
run adv_cp3_fx16blkea_T6 6 w_k3_fx16_OMP6_blkea_g float  # FX_BLK mode 0 holds the Q3.13 integers in double lanes (exact FMAs), so its work is FLOPs
sudo sysctl -w kernel.yama.ptrace_scope=1
ls -la $OUT
echo "ALL DONE: now commit and push $OUT and results/profiling/advisor_cp3.log"
