1797084491.860603063 
1797084491.865047325 ==================================================
1797084491.869424064   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797084491.873904675 ==================================================
1797084491.881935389 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797084491.884718245 kernel: knn_v2 (fixed point)
1797084491.886566856 compiler: gcc 13.3.0
1797084491.891588956 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797084491.896205933 timer: 333333343 counts/s (A9 global timer, running)
1797084491.931289862 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797084491.936423766 STAMP start xtime=0000000000C92F90 gtimer=0000000000C92FA4
1797084491.969889751   setup: training set to fixed point (SW) 0.034333 s
1797084491.973709565 saturated values in the conversion so far: 0
1797084492.007091861   setup: pack training set           0.034602 s
1797084492.011165443   setup: cache flush of training set 0.001232 s
1797084492.019154374 train @ 0x0042BA80   query_row @ 0x002F04C0   query_hw @ 0x003E7B00   classes @ 0x003E4980
1797084492.019719681 
1797084492.022787159 [1] SW baseline on the ARM (1 pass)...
1797084503.851305389   SW-float (ARM, original float code, one pass) 11.824785 s
1797084503.855928115 [1] SW fixed point on the ARM: the reference of knn_v2
1797084503.861343628 STAMP sw_begin xtime=00000000EDB58CDE gtimer=00000000EDB58CEC
1797084513.216168498 STAMP sw_end xtime=00000001A7AED4FC gtimer=00000001A7AED50A
1797084513.222385379 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797084513.225169843 CPU1 ready (its init took 0 us)
1797084522.642355940 STAMP sw2_end xtime=0000000262F5E105 gtimer=0000000262F5E113
1797084522.646534403 [2] ARM + FPGA, one start per query (5 passes)...
1797084534.334913129 STAMP hs_end xtime=000000034B456EA9 gtimer=000000034B456EB7
1797084534.339597261 [3] ARM + FPGA, one start for all queries (5 passes)...
1797084546.002780436 STAMP hb_end xtime=000000043317094B gtimer=0000000433170959
1797084546.010079666 [4] FPGA + both A9 cores share the batch: FPGA 2111 queries, cores 1052 (5 passes)...
1797084553.914478354 STAMP c5_end xtime=00000004D0474D4B gtimer=00000004D0474D59
1797084553.915156631 
1797084553.920602240 ---- times (median of the passes, whole test set of 3163 queries) ----
1797084553.924771689   SW  (ARM only)                     9.354896 s
1797084553.929095673       best pass                      9.354896 s
1797084553.933338564   HW-stream (ARM + FPGA)             2.337592 s
1797084553.937553379       best pass                      2.337542 s
1797084553.941847951   HW-batch  total                    2.332654 s
1797084553.946142755       ARM prep (norm+pack+flush)     0.019354 s
1797084553.950270471       kernel (start..results)        2.313300 s
1797084553.950812744 
1797084553.953753253 ---- per instance / throughput ----
1797084553.958168276   SW         2957 us/inference   338 inferences/s
1797084553.962552287   HW-stream  739 us/inference   1353 inferences/s
1797084553.969886296   HW-batch   737 us/inference   1355 inferences/s   (kernel only: 731 us/inference)
1797084553.970440855 
1797084553.973646223 ---- speedup over the ARM baseline ----
1797084553.977616250   HW-stream  (streaming, fair)       4.00 x
1797084553.981510970   HW-batch   (incl. ARM prep)        4.01 x
1797084553.985351374   HW-batch   (kernel only)           4.04 x
1797084553.985971590 
1797084553.991710174 ---- correctness (classes of the SW baseline are the reference) ----
1797084553.995175191   checksum SW        = C80B5E6030CFAFC9
1797084553.998788466   checksum HW-stream = C80B5E6030CFAFC9
1797084554.002353591   checksum HW-batch  = C80B5E6030CFAFC9
1797084554.007347189   classes different from SW: HW-stream = 0, HW-batch = 0
1797084554.014606694   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797084554.015165601 
1797084554.020311106 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797084554.028190002   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797084554.031707637   checksum SW-float  = C80B5E6030CFAFC9
1797084554.037316728 RESULTFX sw_float_us=11824785 W=16 F=13 mode=0 diff_fx_float=0
1797084554.037858369 
1797084554.041940724 ---- two A9 cores (classes of SW = reference) ----
1797084554.046460704   SW-2core-stream (split training set) 4.734693 s
1797084554.050629634   SW-2core-batch  (split test set)   4.682431 s
1797084554.054561203   speedup 2 cores vs 1, stream       1.97 x
1797084554.058440313   speedup 2 cores vs 1, batch        1.99 x
1797084554.062359762   HW-stream vs SW-2core-stream       2.02 x
1797084554.069452373   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797084554.075028287   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797084554.081994474 RESULTDUAL sw2_stream_us=4734693 sw2_batch_us=4682431 bad_stream=0 bad_batch=0
1797084554.086284006   FPGA + 2 cores, shared batch (C5)  1.580888 s
1797084554.090205317   C5 vs HW-batch total               1.47 x
1797084554.095710361   checksum C5 = C80B5E6030CFAFC9, classes different from SW: 0
1797084554.100289046 RESULTC5 h=2111 c5_us=1580888 best_us=1580735 bad=0
1797084554.110769541 RESULT sw_us=9354896 hw_stream_us=2337592 hw_batch_total_us=2332654 hw_batch_kernel_us=2313300 bad_stream=0 bad_batch=0
