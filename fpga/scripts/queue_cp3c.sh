#!/bin/bash
# queue_cp3c.sh - board queue 2 of 2026-12-12 (micro-03, from ~/CHE/fpga, Vitis settings sourced); waits for ARM study 4.
#   knn_v1 platform (float), both A9 cores in one program, SW = blocked training set sorted by the first principal
#   component with the float PCA bound (one A9: 2.38 s in study 4), SW-2core-batch and C5 (knn_v1 + both cores).
#   SW-2core-stream keeps the plain split scan of knn_split.c.
# Output: runs/queue_cp3c.out (RESULT* lines), logs in runs/.
set -u
while pgrep -u "$(id -u)" -f "arm_flag_study.sh scripts/arm_study4" > /dev/null; do sleep 30; done
D="USE_SQRT=0 FIXED_NF KNN_BLK=16 KNN_VBYTES=16 KNN_PCA=8 KNN_PCA2=16 KNN_BLK_SORT=1 KNN_PCA_F32=1 KNN_C5=1"
KERNEL=v1 DUAL=2 APP_TAG=v1smppca EXTRA_DEFS="$D" EXTRA_LDFLAGS="-Wl,--defsym=_HEAP_SIZE=0x800000" \
    vitis -s scripts/build_app.py > build_app_v1smppca.log 2>&1
if ! grep -q "APP_BUILD: 0" build_app_v1smppca.log; then echo "v1smppca BUILD FAILED"; exit 1; fi
for r in run1 run2; do
    CORE1_APP=pen scripts/run_board.sh knn_app_v1smppca $r > runs/run_v1smppca_$r.out 2>&1
    grep -h -E "^RESULT|CPU1 ready|ERROR|TEST|blocked" runs/uart_knn_app_v1smppca_$r.log | tr -d '\r' | sed "s/^/v1smppca $r /"
done
echo "QUEUE DONE"
