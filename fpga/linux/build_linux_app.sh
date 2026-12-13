#!/bin/bash
# build_linux_app.sh - cross-compile knn_linux.c for Linux on the A9 (static, OpenMP), on micro-03.
# Usage (from ~/CHE/fpga): KERNEL=v1|v2 [HW=1] [FX_FRAC=13] linux/build_linux_app.sh   -> linux/knn_linux_<KERNEL>
# The 64 MB at 0x1C000000 used by HW=1 must be outside Linux's memory (bootargs mem=448M, build_petalinux.sh).
set -e
KERNEL=${KERNEL:-v1}; HW=${HW:-1}
X=/home/cadmgr/xilinx/2025.1.1
CC=${CC:-$(ls $X/gnu/aarch32/lin/gcc-arm-linux-gnueabi/bin/arm-linux-gnueabihf-gcc 2>/dev/null || command -v arm-linux-gnueabihf-gcc)}
[ -x "$CC" ] || { echo "no arm-linux-gnueabihf-gcc found (set CC=...)"; exit 1; }
KNN=~/CHE/JACABenchSuite/sources/har-knn
DEFS="-DK=3 -DSPECIALIZED=1 -DSCENARIO_FEATURES=1 -DNUM_FEATURES=43 -DREAD=2 -DDIMEM=0 -DSTREAMING=1 -DUSE_SQRT=0 -DKNN_SIMD=0 -DFIXED_NF"
if [ "$KERNEL" = v2 ]; then DEFS="$DEFS -DDT=4 -DFX_FRAC=${FX_FRAC:-13} -DKNN_KERNEL_V2=1"; else DEFS="$DEFS -DDT=2"; fi
INC=""
if [ "$HW" = 1 ]; then
    HDR=$(find ~/CHE/fpga/hls/knn_${KERNEL}_hls -name "xknn_${KERNEL}_hw.h" 2>/dev/null | head -1)
    [ -n "$HDR" ] || { echo "xknn_${KERNEL}_hw.h not found: run the HLS synthesis of knn_${KERNEL} first (or HW=0)"; exit 1; }
    DEFS="$DEFS -DKNN_LINUX_HW=1"; INC="-I$(dirname $HDR)"
fi
OUT=~/CHE/fpga/linux/knn_linux_${KERNEL}
# -iquote: the project's features.h must not hide glibc's <features.h>
$CC -O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math -fopenmp -static -Wall $DEFS \
    -iquote $KNN/knn-ver1.0a/src -iquote $KNN/scenario-wisdm $INC \
    ~/CHE/fpga/linux/knn_linux.c $KNN/knn-ver1.0a/src/{knn,utils,features,knn_fx}.c -lm -o $OUT
file $OUT; ls -l $OUT
