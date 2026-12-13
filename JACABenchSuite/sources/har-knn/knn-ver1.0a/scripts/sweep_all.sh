#!/bin/bash
# sweep_all.sh - CP1 "all combinations" timing sweep (the professor's "First Experiments" table).
#
#   code variants : K {3,5,20} x DT {double,float} x SPECIALIZED {0,1 (K=3 only)}
#                   x sqrt {sqrt, sqrtf (float only), none} x scenario {wisdm, pamap2}
#   GCC options   : {-Os,-O1,-O2,-O3,-Ofast,-O3 -fno-tree-vectorize,-O3 -fno-inline}
#                   x {without, with -march=native} x {without, with -flto}
#   = 40 code variants x 28 flag sets = 1120 configurations. Each one is built, executed NRUN times
#   as separate processes (REPEAT=1: one pass of the whole test set per process, after the program's
#   untimed warm-up query), and its binary is deleted. Serial builds only (no OpenMP).
#
# usage (from knn-ver1.0a/):  ./scripts/sweep_all.sh [OUTDIR]
#   env: NRUN=10   QUICK=1 (smoke test: wisdm, K=3, double+float, SPECIALIZED=1, 4 flag sets, NRUN=2)
#        SCENARIOS="wisdm pamap2"   KS="3 5 20"   (to restrict the sweep)
# Resumable: configurations that already have NRUN rows in OUTDIR/runs.csv are skipped.
# Analyse with:  python3 scripts/analyze_sweep.py OUTDIR
set -u
export LC_ALL=C
cd "$(dirname "$0")/.."
OUT=${1:-results/sweeps/allcombos_$(hostname)}
NRUN=${NRUN:-10}
SCENARIOS=${SCENARIOS:-"wisdm pamap2"}
KS=${KS:-"3 5 20"}
mkdir -p "$OUT" bin
RUNS=$OUT/runs.csv; BUILDS=$OUT/builds.csv
[ -f "$RUNS" ] || echo "config,scenario,K,DT,SPEC,sqrt,opt,march,lto,rep,time_s,fail,checksum" > "$RUNS"
[ -f "$BUILDS" ] || echo "config|status|seconds|command" > "$BUILDS"
{ echo "start $(date '+%F %T') host=$(hostname) nproc=$(nproc)"; gcc --version | head -1
  grep -m1 'model name' /proc/cpuinfo; uname -r; } >> "$OUT/env.txt"

# opt tag -> flags
declare -A OPTF=( [Os]="-Os" [O1]="-O1" [O2]="-O2" [O3]="-O3" [Ofast]="-Ofast"
                  [O3nv]="-O3 -fno-tree-vectorize" [O3ni]="-O3 -fno-inline" )
OPTS="Os O1 O2 O3 Ofast O3nv O3ni"; MARCH="0 1"; LTO="0 1"
if [ "${QUICK:-0}" = 1 ]; then
  SCENARIOS=wisdm; KS=3; OPTS="O2 O3"; MARCH="0 1"; LTO="0"; NRUN=${NRUN_QUICK:-2}; QSPEC=1
fi

# configuration list: config|scen|K|DT|SPEC|sqrt|opt|march|lto
list=$(
for sc in $SCENARIOS; do for k in $KS; do for dt in 1 2; do
  specs="1"; [ "$k" = 3 ] && specs="0 1"; [ "${QSPEC:-0}" = 1 ] && specs=1
  for sp in $specs; do
    sqs="sq ns"; [ "$dt" = 2 ] && sqs="sq sqf ns"
    for sq in $sqs; do for o in $OPTS; do for m in $MARCH; do for l in $LTO; do
      d=$([ $dt = 1 ] && echo d || echo f)
      echo "${sc:0:1}_k${k}_${d}_s${sp}_${sq}_${o}_m${m}_l${l}|$sc|$k|$dt|$sp|$sq|$o|$m|$l"
    done; done; done; done
  done
done; done; done | shuf --random-source=<(yes) )
total=$(echo "$list" | wc -l); i=0
echo "configurations: $total, executions each: $NRUN, output: $OUT"

while IFS='|' read -r cfg sc k dt sp sq o m l; do
  i=$((i+1))
  have=$(grep -c "^$cfg," "$RUNS")
  [ "$have" -ge "$NRUN" ] && continue
  flags="${OPTF[$o]}"; [ "$m" = 1 ] && flags="$flags -march=native"; [ "$l" = 1 ] && flags="$flags -flto"
  case $sq in sq) us=1; mt=0;; sqf) us=1; mt=1;; ns) us=0; mt=1;; esac
  [ "$dt" = 1 ] && [ "$sq" = sq ] && mt=1          # double: sqrt either way; keep the Makefile default
  t0=$(date +%s.%N)
  if make -s comp NAME="sw_$cfg" SCENARIO=$sc K=$k DT=$dt SPECIALIZED=$sp USE_SQRT=$us MATH_TYPE=$mt \
          READ=2 OPT="$flags" > "$OUT/last_build.log" 2>&1; then st=ok; else st=FAIL; fi
  bt=$(awk -v a="$t0" -v b="$(date +%s.%N)" 'BEGIN{printf "%.1f", b-a}')
  echo "$cfg|$st|$bt|$(cat bin/sw_$cfg.cmd 2>/dev/null)" >> "$BUILDS"
  rm -f "bin/sw_$cfg.cmd"
  if [ $st != ok ]; then echo "[$i/$total] $cfg BUILD FAILED (see $OUT/last_build.log)"; cp "$OUT/last_build.log" "$OUT/fail_$cfg.log"; continue; fi
  for r in $(seq $((have+1)) $NRUN); do
    res=$(REPEAT=1 ./bin/sw_$cfg </dev/null | grep '^RESULT')
    t=$(sed -n 's/.*median_s=\([0-9.]*\).*/\1/p' <<< "$res")
    f=$(sed -n 's/.* fail=\([0-9]*\).*/\1/p' <<< "$res")
    c=$(sed -n 's/.* checksum=\([0-9]*\).*/\1/p' <<< "$res")
    echo "$cfg,$sc,$k,$dt,$sp,$sq,$o,$m,$l,$r,$t,$f,$c" >> "$RUNS"
  done
  rm -f "bin/sw_$cfg"
  echo "[$i/$total] $cfg  build ${bt%.*}s  last ${t}s  fail=$f"
done <<< "$list"
echo "end $(date '+%F %T')" >> "$OUT/env.txt"
echo "done: $RUNS"
