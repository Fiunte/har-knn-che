#!/bin/bash
# run_c7b.sh - C7b on micro-03: the 32-bit knn_v2 (Q8.24) with the d*d multiplier pipelined (KNN_MUL_LAT=4):
# C-sim (synthetic + real WISDM), HLS, Vivado (bitstream, reports). Resources and timing only (no board app).
# Run from anywhere: nohup ~/CHE/fpga/scripts/run_c7b.sh > ~/CHE/fpga/c7b.out 2>&1 &
source /home/cadmgr/xilinx/2025.1.1/Vitis/settings64.sh >/dev/null 2>&1   # before set -u
set -u
cd ~/CHE/fpga/hls
SC=~/CHE/JACABenchSuite/sources/har-knn/scenario-wisdm
FL="-DKNN_FXW=32 -DKNN_MUL_LAT=4"
{
  g++ -std=c++14 -O2 -I$XILINX_HLS/include -I. $FL knn_v2.cpp tb_knn_fx.cpp -o tb_c7b || exit 1
  ./tb_c7b && ./tb_c7b real $SC 3163
} > v2_32b_csim.log 2>&1
echo "csim: $(grep -c '^PASS' v2_32b_csim.log) PASS, $(grep -c '^FAIL' v2_32b_csim.log) FAIL"; rm -f tb_c7b
grep -q "^FAIL" v2_32b_csim.log && exit 1
v++ -c --mode hls --config hls_config_v2_32b.cfg --work_dir knn_v2_32b_hls > v2_32b_hls.log 2>&1
echo "hls exit $?"
R=knn_v2_32b_hls/hls/syn/report/knn_v2_csynth.rpt
[ -f $R ] && grep -A 14 "== Utilization Estimates" $R | grep -E "Total|Available" | head -3
[ -f $R ] && grep -E "Estimated|ap_clk" $R | head -3
mkdir -p ~/CHE/fpga/vivado_v2_32b && cd ~/CHE/fpga/vivado_v2_32b
vivado -mode batch -nojournal -source ../scripts/build_hw.tcl -tclargs ../hls/knn_v2_32b_hls/hls/impl/ip . 4 knn_v2 > build_hw_v2_32b.log 2>&1
grep -E "^WNS_NS|^FMAX_MHZ|^BUILD_OK|BUILD_FAILED" build_hw_v2_32b.log
echo "C7B DONE"
