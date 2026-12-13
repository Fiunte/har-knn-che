1797084580.476623548 
1797084580.480795756 ==================================================
1797084580.485185808   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797084580.489684202 ==================================================
1797084580.497779479 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797084580.500346908 kernel: knn_v2 (fixed point)
1797084580.502267640 compiler: gcc 13.3.0
1797084580.507332012 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797084580.511999014 timer: 333333343 counts/s (A9 global timer, running)
1797084580.547036229 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797084580.552093518 STAMP start xtime=0000000000C92F85 gtimer=0000000000C92F99
1797084580.601126139   setup: training set to fixed point (SW) 0.049741 s
1797084580.604841073 saturated values in the conversion so far: 0
1797084580.642860508   setup: pack training set           0.039214 s
1797084580.646904453   setup: cache flush of training set 0.001232 s
1797084580.654918484 train @ 0x0042BB00   query_row @ 0x002F0540   query_hw @ 0x003E7B80   classes @ 0x003E4A00
1797084580.655491321 
1797084580.658585069 [1] SW baseline on the ARM (1 pass)...
1797084588.093231208   SW-float (ARM, original float code, one pass) 7.432155 s
1797084588.097907818 [1] SW fixed point on the ARM: the reference of knn_v2
1797084588.103296477 STAMP sw_begin xtime=0000000096CF359A gtimer=0000000096CF35A8
1797084593.038576045 STAMP sw_end xtime=00000000F8F9DB73 gtimer=00000000F8F9DB81
1797084593.044728605 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797084593.047631909 CPU1 ready (its init took 0 us)
1797084598.229236948 STAMP sw2_end xtime=000000016019CDA7 gtimer=000000016019CDB5
1797084598.233344147 [2] ARM + FPGA, one start per query (5 passes)...
1797084609.927456401 STAMP hs_end xtime=000000024886AFAD gtimer=000000024886AFBB
1797084609.932196306 [3] ARM + FPGA, one start for all queries (5 passes)...
1797084621.601165910 STAMP hb_end xtime=000000033075904A gtimer=0000000330759058
1797084621.608425125 [4] FPGA + both A9 cores share the batch: FPGA 1602 queries, cores 1561 (5 passes)...
1797084627.519321859 STAMP c5_end xtime=00000003A60B19A3 gtimer=00000003A60B19B1
1797084627.519911813 
1797084627.525662538 ---- times (median of the passes, whole test set of 3163 queries) ----
1797084627.529875202   SW  (ARM only)                     4.935417 s
1797084627.534081401       best pass                      4.935417 s
1797084627.538322124   HW-stream (ARM + FPGA)             2.338757 s
1797084627.542626294       best pass                      2.338693 s
1797084627.546903613   HW-batch  total                    2.333803 s
1797084627.551050985       ARM prep (norm+pack+flush)     0.020502 s
1797084627.555316122       kernel (start..results)        2.313301 s
1797084627.555882326 
1797084627.558747495 ---- per instance / throughput ----
1797084627.563108732   SW         1560 us/inference   640 inferences/s
1797084627.567634418   HW-stream  739 us/inference   1352 inferences/s
1797084627.574942787   HW-batch   737 us/inference   1355 inferences/s   (kernel only: 731 us/inference)
1797084627.575555153 
1797084627.578688786 ---- speedup over the ARM baseline ----
1797084627.582638919   HW-stream  (streaming, fair)       2.11 x
1797084627.586527231   HW-batch   (incl. ARM prep)        2.11 x
1797084627.590356982   HW-batch   (kernel only)           2.13 x
1797084627.590923387 
1797084627.596692744 ---- correctness (classes of the SW baseline are the reference) ----
1797084627.600229450   checksum SW        = C80B5E6030CFAFC9
1797084627.603756514   checksum HW-stream = C80B5E6030CFAFC9
1797084627.607316446   checksum HW-batch  = C80B5E6030CFAFC9
1797084627.612323936   classes different from SW: HW-stream = 0, HW-batch = 0
1797084627.619641039   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797084627.620206479 
1797084627.625390131 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797084627.633176672   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797084627.636727119   checksum SW-float  = C80B5E6030CFAFC9
1797084627.642217121 RESULTFX sw_float_us=7432155 W=16 F=13 mode=0 diff_fx_float=0
1797084627.642749910 
1797084627.646908029 ---- two A9 cores (classes of SW = reference) ----
1797084627.651335597   SW-2core-stream (split training set) 2.784028 s
1797084627.655613000   SW-2core-batch  (split test set)   2.397554 s
1797084627.659460802   speedup 2 cores vs 1, stream       1.77 x
1797084627.663392116   speedup 2 cores vs 1, batch        2.05 x
1797084627.667280220   HW-stream vs SW-2core-stream       1.19 x
1797084627.674412724   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797084627.679989866   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797084627.686917694 RESULTDUAL sw2_stream_us=2784028 sw2_batch_us=2397554 bad_stream=0 bad_batch=0
1797084627.691173878   FPGA + 2 cores, shared batch (C5)  1.182212 s
1797084627.695101271   C5 vs HW-batch total               1.97 x
1797084627.700698059   checksum C5 = C80B5E6030CFAFC9, classes different from SW: 0
1797084627.705219258 RESULTC5 h=1602 c5_us=1182212 best_us=1182142 bad=0
1797084627.715754764 RESULT sw_us=4935417 hw_stream_us=2338757 hw_batch_total_us=2333803 hw_batch_kernel_us=2313301 bad_stream=0 bad_batch=0
