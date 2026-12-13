#!/bin/bash
# run_linux.sh - boot the PetaLinux image over JTAG and run the kNN programs, logging the UART (micro-03).
# Usage (from ~/CHE/fpga):  linux/run_linux.sh <log_tag> [program ...]   e.g.  linux/run_linux.sh run1 knn_linux_v1 knn_linux_v2
# Log: artifacts/runs/linux_<log_tag>.log. Board: power-cycle it first if a bare-metal app is still running.
set -e
TAG=${1:?log tag}; shift
PROGS=${@:-knn_linux_v1}
PL=${PETALINUX_SETTINGS:-$(find /home/cadmgr/xilinx /opt /tools 2>/dev/null -maxdepth 4 -name settings.sh -path '*etalinux*' | head -1)}
source "$PL" >/dev/null
cd ~/CHE/fpga
mkdir -p artifacts/runs
LOG=artifacts/runs/linux_${TAG}.log
python3 linux/run_linux.py --log $LOG --wait 900 $PROGS &      # starts listening before the boot
SER=$!
sleep 2
cd linux/plnx
petalinux-boot jtag --kernel --fpga 2>&1 | tail -5 || petalinux-boot --jtag --kernel --fpga 2>&1 | tail -5
wait $SER
grep -E 'RESULTLINUX|ERROR' ~/CHE/fpga/$LOG || true
