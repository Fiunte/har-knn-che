#!/bin/bash
# Run one ELF on the ZedBoard and capture its UART output (micro-03).
# Usage: [PLAT=zed_platform_v0] [CORE1_APP=knn_core1_<tag>] run_board.sh <app_name> [log_tag]      e.g. run_board.sh knn_app_base run1
#        CORE1_APP: also start the CPU1 program of the two-core runs (build_app.py DUAL=1)
#        CORE1_APP=pen: one-program two-core runs (DUAL=2): park CPU1 in a wait loop for smp_wake.c
# Output: ~/CHE/fpga/runs/uart_<app_name>_<tag>.log (+ .xsdb.log). Ends when the RESULT line arrives or after 15 min.
source /home/cadmgr/xilinx/2025.1.1/Vitis/settings64.sh >/dev/null 2>&1   # before set -u (it uses unset vars)
set -u
APP=${1:?app name}
TAG=${2:-$(date +%Y%m%d_%H%M%S)}
FPGA=~/CHE/fpga
PLAT=${PLAT:-zed_platform}
HW=$FPGA/workspace/$PLAT/export/$PLAT/hw/sdt
ELF=$FPGA/workspace/$APP/build/$APP.elf
UART=/dev/ttyACM0
OUT=$FPGA/runs; mkdir -p "$OUT"
LOG=$OUT/uart_${APP}_${TAG}.log

[ -f "$ELF" ] || { echo "missing $ELF"; exit 1; }
ELF1=""
if [ "${CORE1_APP:-}" = pen ]; then
    ELF1=pen
elif [ -n "${CORE1_APP:-}" ]; then
    ELF1=$FPGA/workspace/$CORE1_APP/build/$CORE1_APP.elf
    [ -f "$ELF1" ] || { echo "missing $ELF1"; exit 1; }
fi

stty -F $UART 115200 cs8 -cstopb -parenb raw -echo -hupcl || exit 1
# raw log + a copy with the host arrival time of every line (cross-check of the board timer per phase)
( while IFS= read -r l; do printf '%s\n' "$l" >> "$LOG"; printf '%s %s\n' "$(date +%s.%N)" "$l" >> "$LOG.ts"; done < $UART ) &
CAT=$!
: > "$LOG"; : > "$LOG.ts"
trap 'pkill -P $CAT 2>/dev/null; kill $CAT 2>/dev/null' EXIT

xsdb $FPGA/scripts/run_board.tcl "$HW/zed_knn_platform.bit" "$HW/ps7_init.tcl" "$ELF" $ELF1 > "$LOG.xsdb.log" 2>&1
echo "xsdb exit: $?"; grep -E "FPGA programmed|PS7 init|ELF downloaded|RUNNING|rror" "$LOG.xsdb.log"

T0=$(date +%s.%N)                             # host wall clock, to cross-check the board timer
for i in $(seq 1 900); do                     # up to 15 min
    grep -q "^RESULT " "$LOG" && break   # final line only (not RESULTSW/RESULTFX/RESULTDUAL)
    grep -q "ERROR" "$LOG" && break
    sleep 1
done
T1=$(date +%s.%N)
sleep 1
echo "UART log: $LOG ($(wc -l < "$LOG") lines)"
echo "host wall clock from RUNNING to RESULT: $(echo "$T1 - $T0" | bc) s (1 s polling)" | tee -a "$LOG.xsdb.log"
