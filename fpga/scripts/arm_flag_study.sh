#!/bin/bash
# arm_flag_study.sh - build and run every line of a config file with main_swbench.c (micro-03, from ~/CHE/fpga,
# Vitis settings sourced). Prints one line per variant: <tag> RESULTSW name=... us=... checksum=...
# Logs: runs/armflags/. Apps: workspace/knn_app_sw_<tag>.
set -u
CFG=${1:-scripts/arm_flag_study.txt}
OUT=runs/armflags; mkdir -p $OUT
trim() { local s="$*"; s="${s#"${s%%[![:space:]]*}"}"; echo "${s%"${s##*[![:space:]]}"}"; }
while IFS='|' read -r tag opt cf ecf eld defs; do
    tag=$(trim "$tag"); [[ -z "$tag" || "$tag" == \#* ]] && continue
    opt=$(trim "$opt"); cf=$(trim "$cf"); ecf=$(trim "$ecf"); eld=$(trim "$eld"); defs=$(trim "$defs")
    envs=(SWBENCH=1 APP_TAG=sw_$tag OPT="$opt" EXTRA_DEFS="$defs")
    [ "$cf" != "-" ] && envs+=(CFLAGS="$cf")
    [ -n "$ecf" ] && envs+=(EXTRA_CFLAGS="$ecf")
    [ -n "$eld" ] && envs+=(EXTRA_LDFLAGS="$eld")
    env "${envs[@]}" vitis -s scripts/build_app.py > $OUT/build_$tag.log 2>&1
    if ! grep -q "APP_BUILD: 0" $OUT/build_$tag.log; then echo "$tag BUILD FAILED (see $OUT/build_$tag.log)"; continue; fi
    scripts/run_board.sh knn_app_sw_$tag run1 > $OUT/run_$tag.out 2>&1
    L=runs/uart_knn_app_sw_${tag}_run1.log
    grep -h -E "^(RESULTSW|ACTLR|flags)" $L | tr -d '\r' | sed "s/^/$tag /"
    grep -q "^RESULT " $L || echo "$tag NO RESULT (see $L)"
done < "$CFG"
