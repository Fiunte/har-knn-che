#!/bin/bash
# queue_cp3b.sh - board queue of 2026-12-12 (micro-03, from ~/CHE/fpga, Vitis settings sourced):
#   1. knn_v2 @ 111 MHz + both A9 cores: C5 (FPGA + 2 cores share the batch), plain fixed point and with
#      FIXED_NF + early abandoning (float EA24 fused, fixed EA8 in variance order)
#   2. ARM study 3 (block size, EA interval, query blocks for the L2, best combination)
#   3. knn_v3 second runs (same apps)
# Output: runs/queue_cp3b.out (RESULT* lines), logs in runs/.
set -u
b() {   # b <tag> <defs>: knn_v2 @ 111 MHz, one program on both cores
    KERNEL=v2 HW_SUFFIX=_111 DUAL=2 APP_TAG=$1 EXTRA_DEFS="$2" vitis -s scripts/build_app.py > build_app_$1.log 2>&1
    if ! grep -q "APP_BUILD: 0" build_app_$1.log; then echo "$1 BUILD FAILED (build_app_$1.log)"; return 1; fi
}
r() {   # r <tag> <run>
    PLAT=zed_platform_v2_111 CORE1_APP=pen scripts/run_board.sh knn_app_$1 $2 > runs/run_$1_$2.out 2>&1
    grep -h -E "^RESULT|CPU1 ready|ERROR|TEST" runs/uart_knn_app_$1_$2.log | tr -d '\r' | sed "s/^/$1 $2 /"
}
b v2c5   "FX_FRAC=13 KNN_C5=1" && r v2c5 run1
b v2c5ea "FX_FRAC=13 KNN_C5=1 FIXED_NF KNN_FUSED_SERIAL=1 KNN_EA=24 FX_EA=8 FX_ORDER=1" && { r v2c5ea run1; r v2c5ea run2; }
scripts/arm_flag_study.sh scripts/arm_study3.txt
SKIP_BUILD=1 RUN=run2 scripts/v3_apps.sh t16q48 t10q32 t10q1p2 t16q1p2
echo "QUEUE DONE"
