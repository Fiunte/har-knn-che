#!/bin/bash
# run_ladder.sh - HLS optimisation ladder knn_v0 -> knn_v1 (CP2 leftover; hls/knn_ladder.cpp). micro-03, any dir.
# C-sim of steps 2..5 against knn_v0 without sqrt (tb_ladder.cpp), then C synthesis of steps 1..5 (step 1 = knn_v0
# with -DKNN_USE_SQRT=0). Output: hls/ladder.out (C-sim lines, then per step the loop table and the resources).
source /home/cadmgr/xilinx/2025.1.1/Vitis/settings64.sh >/dev/null 2>&1
set -u
cd ~/CHE/fpga/hls
{
for st in 2 3 4 5; do
    g++ -std=c++14 -O2 -I$XILINX_HLS/include -I. -DKNN_USE_SQRT=0 -DKNN_STEP=$st knn_ladder.cpp knn_v0.cpp tb_ladder.cpp -o tb_lad_$st && ./tb_lad_$st
    rm -f tb_lad_$st
done
for st in 1 2 3 4 5; do
    if [ $st = 1 ]; then F=knn_v0.cpp; T=knn_v0; FL="-DKNN_USE_SQRT=0"; else F=knn_ladder.cpp; T=knn_lad; FL="-DKNN_STEP=$st"; fi
    sed -e "s|@FILE@|$F|g" -e "s|@TOP@|$T|" -e "s|@FLAGS@|$FL|" hls_config_lad.cfg > hls_config_lad$st.cfg
    v++ -c --mode hls --config hls_config_lad$st.cfg --work_dir knn_lad${st}_hls > lad${st}_hls.log 2>&1
    echo "=== step $st: hls exit $?"
    R=knn_lad${st}_hls/hls/syn/report/${T}_csynth.rpt
    [ -f $R ] || { echo "no report"; continue; }
    grep -E "^\s*\|\s*[- o]*(VITIS_LOOP|Loop)" $R | head -12
    grep -A 14 "== Utilization Estimates" $R | grep -E "Total" | head -1
    grep -E "ap_clk  \|" $R | head -1
done
echo "LADDER DONE"
} > ladder.out 2>&1
