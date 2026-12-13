#!/bin/bash
# check_linux.sh - does micro-03 have what the Linux option needs? Prints findings, changes nothing (~1 min).
X=/home/cadmgr/xilinx
echo "== PetaLinux installation (settings.sh):"
find $X /opt /tools 2>/dev/null -maxdepth 4 -iname 'settings.sh' -path '*etalinux*' | head; command -v petalinux-build
echo "== Linux ARM cross compiler shipped with Vitis:"
ls $X/2025.1.1/gnu/aarch32/lin/*/bin/*linux*-gcc 2>/dev/null | head -3
echo "== libgomp.a (static OpenMP build):"
find $X/2025.1.1/gnu/aarch32/lin -name 'libgomp.a' 2>/dev/null | head -2
echo "== prebuilt Linux images (BOOT.BIN / image.ub / zImage / u-boot.elf for zed or zynq):"
find $X ~ 2>/dev/null -maxdepth 6 \( -iname 'image.ub' -o -iname 'zImage' -o -iname 'u-boot*.elf' \) | grep -i -E 'zed|zynq|7z|zc70' | head
echo "== disk space (PetaLinux needs roughly 50+ GB for a full build, less with a local sstate mirror):"
df -h ~ /tmp 2>/dev/null
echo "== HLS register headers (for the HW part):"
find ~/CHE/fpga/hls -name 'xknn_v*_hw.h' 2>/dev/null
