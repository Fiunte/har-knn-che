1797082779.035904691 
1797082779.036732419 ==================================================
1797082779.037438248   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797082779.042694268 ==================================================
1797082779.049999822 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797082779.052664069 kernel: knn_v2 (fixed point)
1797082779.054531316 compiler: gcc 13.3.0
1797082779.059583422 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797082779.064287470 timer: 333333343 counts/s (A9 global timer, running)
1797082779.099050892 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797082779.104294880 STAMP start xtime=0000000000C92FE1 gtimer=0000000000C92FEF
1797082779.137804524   setup: training set to fixed point (SW) 0.034368 s
1797082779.141663298 saturated values in the conversion so far: 0
1797082779.174951536   setup: pack training set           0.034596 s
1797082779.179114358   setup: cache flush of training set 0.001235 s
1797082779.187190112 train @ 0x003DE600   query_row @ 0x002EC4C0   query_hw @ 0x0039A680   classes @ 0x00397500
1797082779.187827198 
1797082779.190700987 [1] SW baseline on the ARM (1 pass)...
1797082790.756897166   SW-float (ARM, original float code, one pass) 11.562759 s
1797082790.761607926 [1] SW fixed point on the ARM: the reference of knn_v2
1797082790.767116782 STAMP sw_begin xtime=00000000E880914F gtimer=00000000E880915D
1797082800.122636793 STAMP sw_end xtime=00000001A27DA83A gtimer=00000001A27DA848
1797082800.127085602 [2] ARM + FPGA, one start per query (5 passes)...
1797082811.824970156 STAMP hs_end xtime=000000028AA6CAA6 gtimer=000000028AA6CAB4
1797082811.840281995 [3] ARM + FPGA, one start for all queries (5 passes)...
1797082823.472780341 STAMP hb_end xtime=00000003726AB372 gtimer=00000003726AB380
1797082823.473422238 
1797082823.479301848 ---- times (median of the passes, whole test set of 3163 queries) ----
1797082823.483423995   SW  (ARM only)                     9.355645 s
1797082823.489031587       best pass                      9.355645 s
1797082823.492989660   HW-stream (ARM + FPGA)             2.336160 s
1797082823.496125048       best pass                      2.336136 s
1797082823.500432074   HW-batch  total                    2.332112 s
1797082823.504948653       ARM prep (norm+pack+flush)     0.018833 s
1797082823.508862825       kernel (start..results)        2.313278 s
1797082823.509868484 
1797082823.512901110 ---- per instance / throughput ----
1797082823.516926381   SW         2957 us/inference   338 inferences/s
1797082823.521191228   HW-stream  738 us/inference   1353 inferences/s
1797082823.528529600   HW-batch   737 us/inference   1356 inferences/s   (kernel only: 731 us/inference)
1797082823.529883473 
1797082823.532137104 ---- speedup over the ARM baseline ----
1797082823.536128457   HW-stream  (streaming, fair)       4.00 x
1797082823.540737112   HW-batch   (incl. ARM prep)        4.01 x
1797082823.544139887   HW-batch   (kernel only)           4.04 x
1797082823.544805427 
1797082823.550303047 ---- correctness (classes of the SW baseline are the reference) ----
1797082823.556043647   checksum SW        = C80B5E6030CFAFC9
1797082823.564050584   checksum HW-stream = C80B5E6030CFAFC9
1797082823.564675457   checksum HW-batch  = C80B5E6030CFAFC9
1797082823.565865779   classes different from SW: HW-stream = 0, HW-batch = 0
1797082823.573215049   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797082823.573894494 
1797082823.578916146 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797082823.608924906   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797082823.609760745   checksum SW-float  = C80B5E6030CFAFC9
1797082823.610367969 RESULTFX sw_float_us=11562759 W=16 F=13 mode=0 diff_fx_float=0
1797082823.610969101 RESULT sw_us=9355645 hw_stream_us=2336160 hw_batch_total_us=2332112 hw_batch_kernel_us=2313278 bad_stream=0 bad_batch=0
