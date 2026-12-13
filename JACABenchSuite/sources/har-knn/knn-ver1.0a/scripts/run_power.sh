#!/bin/bash
# usage: ./scripts/run_power.sh configs/configs_sN.txt ROUNDS COOLDOWN_S TARGET_S LOGFILE
CFG=$1; ROUNDS=$2; CD=$3; TGT=$4; LOG=$5
echo "# session start $(date '+%F %T.%3N') | $(gcc --version | head -1) | nproc=$(nproc)" >> $LOG
echo "IDLE_START|$(date '+%F %T.%3N')" >> $LOG; sleep 60; echo "IDLE_END|$(date '+%F %T.%3N')" >> $LOG
for r in $(seq 1 $ROUNDS); do
  shuf $CFG | while IFS='|' read -r tag bin T bind wait; do
    ( export OMP_NUM_THREADS=$T
      [ "$wait" != default ] && export OMP_WAIT_POLICY=$wait
      [ "$bind" = 1 ] && export OMP_PROC_BIND=close OMP_PLACES=cores
      # </dev/null so the binary can't swallow the loop's input
      cal=$(REPEAT=3 ./bin/$bin </dev/null | grep -oP 'median_s=\K[0-9.]+')
      rep=$(awk -v t=$TGT -v m=$cal 'BEGIN{r=int(t/m)+1; if(r<3)r=3; print r}')
      sleep $CD
      t0=$(date '+%F %T.%3N')
      out=$(REPEAT=$rep ./bin/$bin </dev/null | grep '^RESULT')
      t1=$(date '+%F %T.%3N')
      echo "$r|$tag|$bin|$T|$bind|$wait|$rep|$t0|$t1|$out" >> $LOG )
  done
done
echo "IDLE2_START|$(date '+%F %T.%3N')" >> $LOG; sleep 60; echo "IDLE2_END|$(date '+%F %T.%3N')" >> $LOG
