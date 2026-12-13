#!/bin/bash
# queue_cp3e.sh - board queue 4 of 2026-12-12 (micro-03, from ~/CHE/fpga, Vitis settings sourced); waits for queue_cp3d.sh.
#   1. A9 instruction-level tests (main_a9lat.c; CP2 report section 4 #10)
#   2. knn_v3 host side: t16q48 with the old preparation (_p), with KNN_FAST_CVT (_fc), and with KNN_FAST_CVT +
#      KNN_V3_OVERLAP (_ov); the other variants with both (_ov). Every main_v3 build prints "PREP prep_us=".
# Output: runs/queue_cp3e.out
set -u
while pgrep -u "$(id -u)" -f "queue_cp3[d].sh" > /dev/null; do sleep 30; done
SWBENCH=1 SWMAIN=main_a9lat.c APP_TAG=a9lat vitis -s scripts/build_app.py > build_app_a9lat.log 2>&1
if grep -q "APP_BUILD: 0" build_app_a9lat.log; then
    scripts/run_board.sh knn_app_a9lat run1 > runs/run_a9lat_run1.out 2>&1
    grep -h -E "^A9LAT|^RESULT" runs/uart_knn_app_a9lat_run1.log | tr -d '\r'
else echo "a9lat BUILD FAILED"; fi
V3_SUFFIX=_p  V3_DEFS=""                                 scripts/v3_apps.sh t16q48
V3_SUFFIX=_fc V3_DEFS="KNN_FAST_CVT=1"                   scripts/v3_apps.sh t16q48
V3_SUFFIX=_ov V3_DEFS="KNN_FAST_CVT=1 KNN_V3_OVERLAP=1"  scripts/v3_apps.sh t16q48 t10q32 t10q1p2 t16q1p2
echo "QUEUE DONE"
