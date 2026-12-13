1797082691.510515244 
1797082691.521909154 ==================================================
1797082691.539926783   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797082691.550938074 ==================================================
1797082691.561933422 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797082691.572944345 kernel: knn_v2 (fixed point)
1797082691.590960431 compiler: gcc 13.3.0
1797082691.610943507 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797082691.621948205 timer: 333333343 counts/s (A9 global timer, running)
1797082691.632924478 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797082691.645919663 STAMP start xtime=0000000000C92FE4 gtimer=0000000000C92FF2
1797082691.668939743   setup: training set to fixed point (SW) 0.034367 s
1797082691.693934435 saturated values in the conversion so far: 0
1797082691.710767788   setup: pack training set           0.034595 s
1797082691.723981443   setup: cache flush of training set 0.001232 s
1797082691.736989892 train @ 0x003DE600   query_row @ 0x002EC4C0   query_hw @ 0x0039A680   classes @ 0x00397500
1797082691.752786909 
1797082691.765777109 [1] SW baseline on the ARM (1 pass)...
1797082703.231934328   SW-float (ARM, original float code, one pass) 11.550930 s
1797082703.254464506 [1] SW fixed point on the ARM: the reference of knn_v2
1797082703.274677719 STAMP sw_begin xtime=00000000E8445951 gtimer=00000000E844595F
1797082712.616958064 STAMP sw_end xtime=00000001A245FAE7 gtimer=00000001A245FAF5
1797082712.700942403 [2] ARM + FPGA, one start per query (5 passes)...
1797082724.265461572 STAMP hs_end xtime=000000028A6E6972 gtimer=000000028A6E6980
1797082724.298904771 [3] ARM + FPGA, one start for all queries (5 passes)...
1797082736.000355892 STAMP hb_end xtime=00000003723220DA gtimer=00000003723220E8
1797082736.074771362 
1797082736.096950016 ---- times (median of the passes, whole test set of 3163 queries) ----
1797082736.212951232   SW  (ARM only)                     9.356538 s
1797082736.256961144       best pass                      9.356538 s
1797082736.290971010   HW-stream (ARM + FPGA)             2.336138 s
1797082736.344650503       best pass                      2.336092 s
1797082736.431946615   HW-batch  total                    2.332108 s
1797082736.470957150       ARM prep (norm+pack+flush)     0.018830 s
1797082736.530198725       kernel (start..results)        2.313278 s
1797082736.571638979 
1797082736.627953984 ---- per instance / throughput ----
1797082736.650608214   SW         2958 us/inference   338 inferences/s
1797082736.721971631   HW-stream  738 us/inference   1353 inferences/s
1797082736.765946043   HW-batch   737 us/inference   1356 inferences/s   (kernel only: 731 us/inference)
1797082736.843962147 
1797082736.867401520 ---- speedup over the ARM baseline ----
1797082736.933944809   HW-stream  (streaming, fair)       4.00 x
1797082737.002107564   HW-batch   (incl. ARM prep)        4.01 x
1797082737.148791417   HW-batch   (kernel only)           4.04 x
1797082737.202730848 
1797082737.236064788 ---- correctness (classes of the SW baseline are the reference) ----
1797082737.285948471   checksum SW        = C80B5E6030CFAFC9
1797082737.324980160   checksum HW-stream = C80B5E6030CFAFC9
1797082737.399943351   checksum HW-batch  = C80B5E6030CFAFC9
1797082737.457947550   classes different from SW: HW-stream = 0, HW-batch = 0
1797082737.490958683   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797082737.568954279 
1797082737.594443043 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797082737.649262508   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797082737.685776022   checksum SW-float  = C80B5E6030CFAFC9
1797082737.784946170 RESULTFX sw_float_us=11550930 W=16 F=13 mode=0 diff_fx_float=0
1797082737.840943074 RESULT sw_us=9356538 hw_stream_us=2336138 hw_batch_total_us=2332108 hw_batch_kernel_us=2313278 bad_stream=0 bad_batch=0
