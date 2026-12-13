1797084641.296644125 
1797084641.300972665 ==================================================
1797084641.305319443   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797084641.309898374 ==================================================
1797084641.317930784 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797084641.320595089 kernel: knn_v2 (fixed point)
1797084641.322440930 compiler: gcc 13.3.0
1797084641.327526598 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797084641.332150259 timer: 333333343 counts/s (A9 global timer, running)
1797084641.367289972 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797084641.372253756 STAMP start xtime=0000000000C92FAA gtimer=0000000000C92FB8
1797084641.421265425   setup: training set to fixed point (SW) 0.049795 s
1797084641.425053923 saturated values in the conversion so far: 0
1797084641.463146718   setup: pack training set           0.039261 s
1797084641.467184710   setup: cache flush of training set 0.001231 s
1797084641.475174393 train @ 0x0042BB00   query_row @ 0x002F0540   query_hw @ 0x003E7B80   classes @ 0x003E4A00
1797084641.475743549 
1797084641.478851318 [1] SW baseline on the ARM (1 pass)...
1797084648.926214428   SW-float (ARM, original float code, one pass) 7.444932 s
1797084648.930924511 [1] SW fixed point on the ARM: the reference of knn_v2
1797084648.936327307 STAMP sw_begin xtime=000000009710AEA2 gtimer=000000009710AEB0
1797084653.873888312 STAMP sw_end xtime=00000000F9465BCB gtimer=00000000F9465BD9
1797084653.880092844 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797084653.882860072 CPU1 ready (its init took 0 us)
1797084659.064740687 STAMP sw2_end xtime=0000000160684AF2 gtimer=0000000160684B00
1797084659.068991692 [2] ARM + FPGA, one start per query (5 passes)...
1797084670.763236412 STAMP hs_end xtime=0000000248D5A79F gtimer=0000000248D5A7AD
1797084670.767965499 [3] ARM + FPGA, one start for all queries (5 passes)...
1797084682.436892673 STAMP hb_end xtime=0000000330C4A1F6 gtimer=0000000330C4A204
1797084682.444277068 [4] FPGA + both A9 cores share the batch: FPGA 1602 queries, cores 1561 (5 passes)...
1797084688.355220210 STAMP c5_end xtime=00000003A65A324D gtimer=00000003A65A325B
1797084688.355802022 
1797084688.361284469 ---- times (median of the passes, whole test set of 3163 queries) ----
1797084688.365569402   SW  (ARM only)                     4.937585 s
1797084688.369905865       best pass                      4.937585 s
1797084688.374110758   HW-stream (ARM + FPGA)             2.338767 s
1797084688.378400759       best pass                      2.338712 s
1797084688.382567402   HW-batch  total                    2.333812 s
1797084688.386871636       ARM prep (norm+pack+flush)     0.020511 s
1797084688.391050202       kernel (start..results)        2.313300 s
1797084688.391609049 
1797084688.394440367 ---- per instance / throughput ----
1797084688.398911315   SW         1561 us/inference   640 inferences/s
1797084688.403346996   HW-stream  739 us/inference   1352 inferences/s
1797084688.410772364   HW-batch   737 us/inference   1355 inferences/s   (kernel only: 731 us/inference)
1797084688.411323438 
1797084688.414420185 ---- speedup over the ARM baseline ----
1797084688.418305494   HW-stream  (streaming, fair)       2.11 x
1797084688.422293585   HW-batch   (incl. ARM prep)        2.11 x
1797084688.426158665   HW-batch   (kernel only)           2.13 x
1797084688.426744663 
1797084688.432369216 ---- correctness (classes of the SW baseline are the reference) ----
1797084688.435975567   checksum SW        = C80B5E6030CFAFC9
1797084688.439516796   checksum HW-stream = C80B5E6030CFAFC9
1797084688.443079736   checksum HW-batch  = C80B5E6030CFAFC9
1797084688.448097728   classes different from SW: HW-stream = 0, HW-batch = 0
1797084688.455312542   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797084688.455854688 
1797084688.461077966 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797084688.468936267   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797084688.472470616   checksum SW-float  = C80B5E6030CFAFC9
1797084688.477990346 RESULTFX sw_float_us=7444932 W=16 F=13 mode=0 diff_fx_float=0
1797084688.478558425 
1797084688.482623718 ---- two A9 cores (classes of SW = reference) ----
1797084688.487119186   SW-2core-stream (split training set) 2.784021 s
1797084688.491366990   SW-2core-batch  (split test set)   2.397949 s
1797084688.495303342   speedup 2 cores vs 1, stream       1.77 x
1797084688.499230647   speedup 2 cores vs 1, batch        2.05 x
1797084688.503065035   HW-stream vs SW-2core-stream       1.19 x
1797084688.510221420   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797084688.515706403   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797084688.522705657 RESULTDUAL sw2_stream_us=2784021 sw2_batch_us=2397949 bad_stream=0 bad_batch=0
1797084688.526888257   FPGA + 2 cores, shared batch (C5)  1.182212 s
1797084688.530779983   C5 vs HW-batch total               1.97 x
1797084688.536360384   checksum C5 = C80B5E6030CFAFC9, classes different from SW: 0
1797084688.540995021 RESULTC5 h=1602 c5_us=1182212 best_us=1182140 bad=0
1797084688.551477295 RESULT sw_us=4937585 hw_stream_us=2338767 hw_batch_total_us=2333812 hw_batch_kernel_us=2313300 bad_stream=0 bad_batch=0
