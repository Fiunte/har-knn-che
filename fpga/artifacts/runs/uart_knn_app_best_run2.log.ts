1795489193.957492395 
1795489193.961959549 ==================================================
1795489193.966263984   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795489193.970748678 ==================================================
1795489193.976315490 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795489193.978132526 compiler: gcc 13.3.0
1795489193.983158760 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795489193.987898227 timer: 333333343 counts/s (A9 global timer, running)
1795489194.022927137 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795489194.027939793 STAMP start xtime=0000000000C92FC5 gtimer=0000000000C92FDA
1795489194.032283014   setup: pack training set           0.004398 s
1795489194.036420370   setup: cache flush of training set 0.002326 s
1795489194.044418407 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795489194.044959221 
1795489194.048075704 [1] SW baseline on the ARM (1 pass)...
1795489194.053598321 STAMP sw_begin xtime=00000000015B5A64 gtimer=00000000015B5A72
1795489204.740495106 STAMP sw_end xtime=00000000D5BAC87C gtimer=00000000D5BAC88A
1795489204.744706028 [2] ARM + FPGA, one start per query (5 passes)...
1795489230.502401473 STAMP hs_end xtime=00000002D5926AE5 gtimer=00000002D5926AF3
1795489230.507180173 [3] ARM + FPGA, one start for all queries (5 passes)...
1795489256.235748744 STAMP hb_end xtime=00000004D4D7FEB3 gtimer=00000004D4D7FEC2
1795489256.236293488 
1795489256.241919212 ---- times (median of the passes, whole test set of 3163 queries) ----
1795489256.246258648   SW  (ARM only)                     10.686994 s
1795489256.250630769       best pass                      10.686994 s
1795489256.254883270   HW-stream (ARM + FPGA)             5.151530 s
1795489256.259082442       best pass                      5.151474 s
1795489256.263349233   HW-batch  total                    5.145729 s
1795489256.267712026       ARM prep (norm+pack+flush)     0.005783 s
1795489256.271882741       kernel (start..results)        5.139945 s
1795489256.272448811 
1795489256.275214552 ---- per instance / throughput ----
1795489256.279709654   SW         3378 us/inference   295 inferences/s
1795489256.284175812   HW-stream  1628 us/inference   613 inferences/s
1795489256.291597673   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795489256.292142501 
1795489256.295283680 ---- speedup over the ARM baseline ----
1795489256.299175411   HW-stream  (streaming, fair)       2.07 x
1795489256.303198541   HW-batch   (incl. ARM prep)        2.07 x
1795489256.307084926   HW-batch   (kernel only)           2.07 x
1795489256.307771475 
1795489256.313245182 ---- correctness (classes of the SW baseline are the reference) ----
1795489256.316830385   checksum SW        = C80B5E6030CFAFC9
1795489256.320403176   checksum HW-stream = C80B5E6030CFAFC9
1795489256.323956441   checksum HW-batch  = C80B5E6030CFAFC9
1795489256.328955925   classes different from SW: HW-stream = 0, HW-batch = 0
1795489256.336203383   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795489256.336748787 
1795489256.342061290 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795489256.352591983 RESULT sw_us=10686994 hw_stream_us=5151530 hw_batch_total_us=5145729 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
