#!/bin/bash
# run_v3_lut.sh - knn_v3 with some squares in LUTs (KNN_NQ_LUT, CP3 idea: more queries per pass than the 220 DSPs
# allow). Usage (micro-03, from ~/CHE/fpga): scripts/run_v3_lut.sh <tag> <TW> <NQ> <NQ_LUT>, e.g. t16q56l8 16 56 8
# C-sim + HLS (run_v3_hls.sh), then Vivado into vivado_v3_<tag>/ (4 = jobs). Output: v3lut_<tag>.out
TAG=$1; TW=$2; NQ=$3; NL=$4
cd ~/CHE/fpga
{
  V3_EXTRA="-DKNN_NQ_LUT=$NL" scripts/run_v3_hls.sh $TAG $TW $NQ 1 || { echo "HLS FAILED"; exit 1; }
  ls hls/knn_v3_${TAG}_hls/hls/impl/ip/*.zip > /dev/null 2>&1 || { echo "NO IP"; exit 1; }
  source /home/cadmgr/xilinx/2025.1.1/Vitis/settings64.sh > /dev/null 2>&1
  mkdir -p vivado_v3_$TAG && cd vivado_v3_$TAG
  vivado -mode batch -nojournal -source ../scripts/build_hw.tcl -tclargs ../hls/knn_v3_${TAG}_hls/hls/impl/ip . 4 knn_v3 > build_hw.log 2>&1
  grep -E "WNS_NS|FMAX_MHZ|BUILD_OK|BUILD_FAILED" build_hw.log
  grep -m1 -E "^\|\s+knn_v3_0 " utilization_hier.rpt
  echo "V3LUT DONE"
} > v3lut_$TAG.out 2>&1
