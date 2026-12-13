1797043218.071454503 
1797043218.075829298 ==================================================
1797043218.080192499   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043218.084754430 ==================================================
1797043218.090221728 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797043218.092667605 kernel: knn_v1 (optimised)
1797043218.094578270 compiler: gcc 13.3.0
1797043218.099578100 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043218.104276478 timer: 333333343 counts/s (A9 global timer, running)
1797043218.139141137 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043218.144330703 STAMP start xtime=0000000000C92F9A gtimer=0000000000C92FA8
1797043218.148669634   setup: pack training set           0.004027 s
1797043218.152861303   setup: cache flush of training set 0.002343 s
1797043218.160827959 train @ 0x003B6980   query_row @ 0x002DC100   query_hw @ 0x0032EAC0   classes @ 0x0032B940
1797043218.161353835 
1797043218.164476261 [1] SW baseline on the ARM (1 pass)...
1797043218.169959705 STAMP sw_begin xtime=00000000015CCDE8 gtimer=00000000015CCDF6
1797043229.733905194 STAMP sw_end xtime=00000000E7279271 gtimer=00000000E727927F
1797043229.740030326 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797043249.742288014 ERROR: CPU1 is not running (no DUAL_READY in the mailbox): two-core runs skipped
1797043249.747218010 STAMP sw2_end xtime=0000000274AC57B6 gtimer=0000000274AC57C4
1797043249.751725263 [2] ARM + FPGA, one start per query (5 passes)...
