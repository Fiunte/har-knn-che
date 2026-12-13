#!/bin/bash
# v3_apps.sh - build the ARM app of each knn_v3 variant and run it on the board (micro-03, from ~/CHE/fpga, Vitis
# settings sourced). Tags: t<TW>q<NQ>[p2], e.g. t16q48 = KNN_TW=16 KNN_NQ=48 KNN_PORTS=1; needs vivado_v3_<tag>/.
# V3_DEFS="..." adds defines (e.g. KNN_FAST_CVT=1 KNN_V3_OVERLAP=1), V3_SUFFIX names that app (knn_app_v3_<tag><suffix>).
# Prints the RESULTV3 line of each run (every bad_* must be 0). Logs: build_app_v3_<tag>.log, runs/uart_knn_app_v3_<tag>_<run>.log
set -u
RUN=${RUN:-run1}
for tag in "$@"; do
    tw=$(sed -n 's/^t\([0-9]*\)q.*/\1/p' <<< "$tag"); nq=$(sed -n 's/^t[0-9]*q\([0-9]*\).*/\1/p' <<< "$tag")
    ports=1; [[ $tag == *p2 ]] && ports=2
    if [ "${SKIP_BUILD:-0}" != 1 ]; then                 # SKIP_BUILD=1: rerun the existing app (e.g. RUN=run2)
        KERNEL=v3 HW_SUFFIX=_$tag APP_TAG=v3_$tag${V3_SUFFIX:-} EXTRA_DEFS="KNN_TW=$tw KNN_NQ=$nq KNN_PORTS=$ports ${V3_DEFS:-}" \
            vitis -s scripts/build_app.py > build_app_v3_$tag${V3_SUFFIX:-}.log 2>&1
        if ! grep -q "APP_BUILD: 0" build_app_v3_$tag${V3_SUFFIX:-}.log; then echo "$tag BUILD FAILED (build_app_v3_$tag${V3_SUFFIX:-}.log)"; continue; fi
    fi
    PLAT=zed_platform_v3_$tag scripts/run_board.sh knn_app_v3_$tag${V3_SUFFIX:-} $RUN > runs/run_v3_${tag}${V3_SUFFIX:-}_$RUN.out 2>&1
    L=runs/uart_knn_app_v3_${tag}${V3_SUFFIX:-}_$RUN.log
    grep -h -E "^RESULTV3|^PREP|ERROR" $L | tr -d '\r' | sed "s/^/$tag /"
    grep -q "^RESULT " $L || echo "$tag NO RESULT (see $L)"
done
