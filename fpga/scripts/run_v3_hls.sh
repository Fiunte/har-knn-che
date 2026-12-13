#!/bin/bash
# knn_v3 variants on micro-03: C simulation (g++, synthetic + real WISDM) and HLS synthesis + IP export.
# Usage: run_v3_hls.sh <tag> <TW> <NQ> <PORTS> [csim-only]   e.g. run_v3_hls.sh t10q32 10 32 1
# Output: hls/knn_v3_<tag>_hls/ (IP in hls/impl/ip), logs hls/v3_<tag>_csim.log and hls/v3_<tag>_hls.log
source /home/cadmgr/xilinx/2025.1.1/Vitis/settings64.sh >/dev/null 2>&1   # before set -u (it reads unset PYTHONPATH)
set -u
TAG=$1; TW=$2; NQ=$3; PORTS=$4
cd ~/CHE/fpga/hls
FL="-DKNN_TW=$TW -DKNN_NQ=$NQ -DKNN_PORTS=$PORTS ${V3_EXTRA:-}"   # V3_EXTRA: e.g. -DKNN_NQ_LUT=8
SC=~/CHE/JACABenchSuite/sources/har-knn/scenario-wisdm
{
  g++ -std=c++14 -O2 -I$XILINX_HLS/include -I. $FL knn_v3.cpp tb_knn_v3.cpp -o tb_v3_$TAG || exit 1
  ./tb_v3_$TAG && ./tb_v3_$TAG real $SC 3163
} > v3_${TAG}_csim.log 2>&1
echo "csim $TAG: $(grep -c '^PASS' v3_${TAG}_csim.log) of 2 PASS"; rm -f tb_v3_$TAG
grep -q "^FAIL" v3_${TAG}_csim.log && exit 1
[ "${5:-}" = "csim-only" ] && exit 0
sed "s|@V3FLAGS@|$FL|" hls_config_v3.cfg > hls_config_v3_$TAG.cfg
v++ -c --mode hls --config hls_config_v3_$TAG.cfg --work_dir knn_v3_${TAG}_hls > v3_${TAG}_hls.log 2>&1
echo "hls $TAG exit $?"
R=knn_v3_${TAG}_hls/hls/syn/report/knn_v3_csynth.rpt
[ -f $R ] && grep -A 14 "== Utilization Estimates" $R | grep -E "Total|Available" | head -3
[ -f $R ] && grep -E "Estimated|ap_clk" $R | head -3
ls knn_v3_${TAG}_hls/hls/impl/ip/*.zip 2>/dev/null | head -1
