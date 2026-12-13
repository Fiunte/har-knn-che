#!/bin/bash
# build_s6.sh - binaries for power session s6 (CP1 item 1.2): the GCC options of the professor's
# "First Experiments" table that CP1 had not measured, plus anchors already in sessions 1/3/5.
# WISDM, K=3, double, serial, original source. Run from knn-ver1.0a/:  ./scripts/build_s6.sh
set -e
cd "$(dirname "$0")/.."
b() { make -s comp NAME=w_k3_d_$1 SCENARIO=wisdm K=3 DT=1 READ=2 OPT="$2"; echo "built w_k3_d_$1: $2"; }
b V0      "-O2"                          # anchor (sessions 1, 3, 5)
b V1      "-O3"                          # anchor (session 1)
b Vos     "-Os"
b VO1     "-O1"
b Vnovec  "-O3 -fno-tree-vectorize"
b Vnoinl  "-O3 -fno-inline"
b Vofast0 "-Ofast"                       # -Ofast alone (session 5 had -Ofast -march=native)
b V2a     "-O3 -march=native"            # anchor (session 1)
for t in V0 V1 Vos VO1 Vnovec Vnoinl Vofast0 V2a; do
  printf '%-8s ' $t; REPEAT=1 ./bin/w_k3_d_$t </dev/null | grep '^RESULT' | grep -o 'median_s=[0-9.]* .*fail=[0-9]* checksum=[0-9]*'
done
