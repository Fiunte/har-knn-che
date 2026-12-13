#!/bin/bash
# queue_cp3d.sh - board queue 3 of 2026-12-12 (micro-03, from ~/CHE/fpga, Vitis settings sourced): waits for
# queue_cp3c.sh, then ARM study 5 (WISDM K=5 / K=20 on one A9). Output: runs/arm_study5.out.
set -u
while pgrep -u "$(id -u)" -f "queue_cp3[c].sh" > /dev/null; do sleep 30; done
scripts/arm_flag_study.sh scripts/arm_study5.txt > runs/arm_study5.out 2>&1
echo "QUEUE DONE" >> runs/arm_study5.out
