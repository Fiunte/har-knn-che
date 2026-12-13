1797043804.081681851 
1797043804.085991776 ==================================================
1797043804.090325501   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043804.094919570 ==================================================
1797043804.102952662 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797043804.105549752 kernel: knn_v2 (fixed point)
1797043804.107466573 compiler: gcc 13.3.0
1797043804.112528597 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043804.117168470 timer: 333333343 counts/s (A9 global timer, running)
1797043804.152294444 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043804.157271874 STAMP start xtime=0000000000C92FA5 gtimer=0000000000C92FB3
1797043804.190701998   setup: pack training set           0.034591 s
1797043804.225514141   setup: training set to fixed point (SW) 0.034365 s
1797043804.229299647 saturated values in the conversion so far: 0
1797043804.233565484   setup: cache flush of training set 0.000999 s
1797043804.241575048 train @ 0x003E88C0   query_row @ 0x002F04C0   query_hw @ 0x003A4940   classes @ 0x003A17C0
1797043804.242136236 
1797043804.245187885 [1] SW baseline on the ARM (1 pass)...
1797043815.813645119   SW-float (ARM, original float code, one pass) 11.564760 s
1797043815.818331835 [1] SW fixed point on the ARM: the reference of knn_v2
1797043815.823844025 STAMP sw_begin xtime=00000000E892D818 gtimer=00000000E892D826
1797043825.177835329 STAMP sw_end xtime=00000001A2880B0F gtimer=00000001A2880B1D
1797043825.183993502 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797043825.187190062 CPU1 ready (its init took 34488 us)
1797043834.753028606 STAMP sw2_end xtime=0000000260C5663D gtimer=0000000260C5664B
1797043834.757217522 [2] ARM + FPGA, one start per query (5 passes)...
1797043847.730922998 STAMP hs_end xtime=00000003629DF196 gtimer=00000003629DF1A4
1797043847.735575395 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043860.683643544 STAMP hb_end xtime=0000000463F6C933 gtimer=0000000463F6C949
1797043860.684322454 
1797043860.689974722 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043860.694098606   SW  (ARM only)                     9.354094 s
1797043860.698253672       best pass                      9.354094 s
1797043860.702536819   HW-stream (ARM + FPGA)             2.594661 s
1797043860.706908471       best pass                      2.594608 s
1797043860.711077284   HW-batch  total                    2.589629 s
1797043860.715290375       ARM prep (norm+pack+flush)     0.019352 s
1797043860.719536409       kernel (start..results)        2.570277 s
1797043860.720167484 
1797043860.722900883 ---- per instance / throughput ----
1797043860.727354385   SW         2957 us/inference   338 inferences/s
1797043860.731935444   HW-stream  820 us/inference   1219 inferences/s
1797043860.739127368   HW-batch   818 us/inference   1221 inferences/s   (kernel only: 812 us/inference)
1797043860.739664514 
1797043860.743003590 ---- speedup over the ARM baseline ----
1797043860.746958916   HW-stream  (streaming, fair)       3.60 x
1797043860.750843501   HW-batch   (incl. ARM prep)        3.61 x
1797043860.754625566   HW-batch   (kernel only)           3.63 x
1797043860.755132874 
1797043860.760957516 ---- correctness (classes of the SW baseline are the reference) ----
1797043860.764456034   checksum SW        = C80B5E6030CFAFC9
1797043860.767987799   checksum HW-stream = C80B5E6030CFAFC9
1797043860.771604990   checksum HW-batch  = C80B5E6030CFAFC9
1797043860.776628016   classes different from SW: HW-stream = 0, HW-batch = 0
1797043860.783863604   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043860.784373541 
1797043860.789610505 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043860.797391247   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797043860.800981415   checksum SW-float  = C80B5E6030CFAFC9
1797043860.806531227 RESULTFX sw_float_us=11564760 W=16 F=13 mode=0 diff_fx_float=0
1797043860.807075208 
1797043860.811175054 ---- two A9 cores (classes of SW = reference) ----
1797043860.815643432   SW-2core-stream (split training set) 4.713957 s
1797043860.819945380   SW-2core-batch  (split test set)   4.851914 s
1797043860.823836913   speedup 2 cores vs 1, stream       1.98 x
1797043860.827766389   speedup 2 cores vs 1, batch        1.92 x
1797043860.831623147   HW-stream vs SW-2core-stream       1.81 x
1797043860.838784554   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797043860.844257268   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797043860.851206807 RESULTDUAL sw2_stream_us=4713957 sw2_batch_us=4851914 bad_stream=0 bad_batch=0
1797043860.861748469 RESULT sw_us=9354094 hw_stream_us=2594661 hw_batch_total_us=2589629 hw_batch_kernel_us=2570277 bad_stream=0 bad_batch=0
