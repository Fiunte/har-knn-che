1797043672.246105628 
1797043672.250699930 ==================================================
1797043672.255051320   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043672.259479021 ==================================================
1797043672.267596102 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797043672.270190163 kernel: knn_v2 (fixed point)
1797043672.272148074 compiler: gcc 13.3.0
1797043672.277098880 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043672.281758973 timer: 333333343 counts/s (A9 global timer, running)
1797043672.316639221 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043672.321819222 STAMP start xtime=0000000000C92FC7 gtimer=0000000000C92FD5
1797043672.355253339   setup: pack training set           0.034590 s
1797043672.390037450   setup: training set to fixed point (SW) 0.034338 s
1797043672.393831480 saturated values in the conversion so far: 0
1797043672.398110277   setup: cache flush of training set 0.000999 s
1797043672.406077435 train @ 0x003DE600   query_row @ 0x002EC4C0   query_hw @ 0x0039A680   classes @ 0x00397500
1797043672.406591656 
1797043672.409769742 [1] SW baseline on the ARM (1 pass)...
1797043684.023583808   SW-float (ARM, original float code, one pass) 11.610080 s
1797043684.028256542 [1] SW fixed point on the ARM: the reference of knn_v2
1797043684.033720109 STAMP sw_begin xtime=00000000E9794D35 gtimer=00000000E9794D43
1797043693.390224691 STAMP sw_end xtime=00000001A37ABF2E gtimer=00000001A37ABF3C
1797043693.394343958 [2] ARM + FPGA, one start per query (5 passes)...
1797043706.361052403 STAMP hs_end xtime=00000002A52FF971 gtimer=00000002A52FF97F
1797043706.365827925 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043719.311101803 STAMP hb_end xtime=00000003A67B16D6 gtimer=00000003A67B16E5
1797043719.311851671 
1797043719.317330422 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043719.321642206   SW  (ARM only)                     9.356501 s
1797043719.325905333       best pass                      9.356501 s
1797043719.330119789   HW-stream (ARM + FPGA)             2.593317 s
1797043719.334394090       best pass                      2.593279 s
1797043719.338637753   HW-batch  total                    2.589093 s
1797043719.342924455       ARM prep (norm+pack+flush)     0.018839 s
1797043719.347122276       kernel (start..results)        2.570254 s
1797043719.347700687 
1797043719.350502123 ---- per instance / throughput ----
1797043719.354906030   SW         2958 us/inference   338 inferences/s
1797043719.359313901   HW-stream  819 us/inference   1219 inferences/s
1797043719.366841487   HW-batch   818 us/inference   1221 inferences/s   (kernel only: 812 us/inference)
1797043719.367353144 
1797043719.370479665 ---- speedup over the ARM baseline ----
1797043719.374346517   HW-stream  (streaming, fair)       3.60 x
1797043719.378254015   HW-batch   (incl. ARM prep)        3.61 x
1797043719.382192070   HW-batch   (kernel only)           3.64 x
1797043719.382733558 
1797043719.388447707 ---- correctness (classes of the SW baseline are the reference) ----
1797043719.391999464   checksum SW        = C80B5E6030CFAFC9
1797043719.395558839   checksum HW-stream = C80B5E6030CFAFC9
1797043719.399135201   checksum HW-batch  = C80B5E6030CFAFC9
1797043719.404144390   classes different from SW: HW-stream = 0, HW-batch = 0
1797043719.411327446   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043719.411842115 
1797043719.417122119 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043719.424974145   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797043719.428488871   checksum SW-float  = C80B5E6030CFAFC9
1797043719.434108003 RESULTFX sw_float_us=11610080 W=16 F=13 mode=0 diff_fx_float=0
1797043719.444626327 RESULT sw_us=9356501 hw_stream_us=2593317 hw_batch_total_us=2589093 hw_batch_kernel_us=2570254 bad_stream=0 bad_batch=0
