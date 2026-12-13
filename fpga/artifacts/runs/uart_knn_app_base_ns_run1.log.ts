1797043971.034056963 
1797043971.038275118 ==================================================
1797043971.042650456   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043971.047269346 ==================================================
1797043971.052673809 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797043971.055103694 kernel: knn_v1 (optimised)
1797043971.057004988 compiler: gcc 13.3.0
1797043971.062086800 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043971.066698810 timer: 333333343 counts/s (A9 global timer, running)
1797043971.101794790 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043971.107095030 STAMP start xtime=0000000000C92FB4 gtimer=0000000000C92FE6
1797043971.111077053   setup: pack training set           0.004368 s
1797043971.115306706   setup: cache flush of training set 0.002288 s
1797043971.123286294 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1797043971.123836424 
1797043971.126929072 [1] SW baseline on the ARM (1 pass)...
1797043971.132385933 STAMP sw_begin xtime=00000000015D085C gtimer=00000000015D086A
1797043982.750622197 STAMP sw_end xtime=00000000E83B8F38 gtimer=00000000E83B8F46
1797043982.754875294 [2] ARM + FPGA, one start per query (5 passes)...
1797044008.512933225 STAMP hs_end xtime=00000002E814E54E gtimer=00000002E814E55C
1797044008.517628943 [3] ARM + FPGA, one start for all queries (5 passes)...
1797044034.246276753 STAMP hb_end xtime=00000004E75AD4FE gtimer=00000004E75AD50C
1797044034.246881365 
1797044034.252582807 ---- times (median of the passes, whole test set of 3163 queries) ----
1797044034.256910674   SW  (ARM only)                     11.618282 s
1797044034.261136511       best pass                      11.618282 s
1797044034.265534372   HW-stream (ARM + FPGA)             5.151574 s
1797044034.269739673       best pass                      5.151538 s
1797044034.274003575   HW-batch  total                    5.145744 s
1797044034.278238959       ARM prep (norm+pack+flush)     0.005798 s
1797044034.282473144       kernel (start..results)        5.139946 s
1797044034.283011638 
1797044034.285846873 ---- per instance / throughput ----
1797044034.290225755   SW         3673 us/inference   272 inferences/s
1797044034.294721603   HW-stream  1628 us/inference   613 inferences/s
1797044034.302180519   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797044034.302722722 
1797044034.305956593 ---- speedup over the ARM baseline ----
1797044034.309806370   HW-stream  (streaming, fair)       2.25 x
1797044034.313729381   HW-batch   (incl. ARM prep)        2.25 x
1797044034.317619975   HW-batch   (kernel only)           2.26 x
1797044034.318162268 
1797044034.323872620 ---- correctness (classes of the SW baseline are the reference) ----
1797044034.327496653   checksum SW        = C80B5E6030CFAFC9
1797044034.330965040   checksum HW-stream = C80B5E6030CFAFC9
1797044034.334550690   checksum HW-batch  = C80B5E6030CFAFC9
1797044034.339555084   classes different from SW: HW-stream = 0, HW-batch = 0
1797044034.346856940   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797044034.347388506 
1797044034.352584733 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797044034.363173200 RESULT sw_us=11618282 hw_stream_us=5151574 hw_batch_total_us=5145744 hw_batch_kernel_us=5139946 bad_stream=0 bad_batch=0
