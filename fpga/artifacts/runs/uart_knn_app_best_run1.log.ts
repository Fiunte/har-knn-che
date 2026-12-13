1795489118.835356782 
1795489118.839911642 ==================================================
1795489118.844247613   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795489118.848763409 ==================================================
1795489118.854116481 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795489118.856036918 compiler: gcc 13.3.0
1795489118.861111235 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795489118.865817081 timer: 333333343 counts/s (A9 global timer, running)
1795489118.900904551 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795489118.905929518 STAMP start xtime=0000000000C92FBE gtimer=0000000000C92FCC
1795489118.910137116   setup: pack training set           0.004401 s
1795489118.914357295   setup: cache flush of training set 0.002327 s
1795489118.922353392 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795489118.922892467 
1795489118.925993428 [1] SW baseline on the ARM (1 pass)...
1795489118.931468918 STAMP sw_begin xtime=00000000015B5981 gtimer=00000000015B598F
1795489129.628113861 STAMP sw_end xtime=00000000D5EBECE7 gtimer=00000000D5EBECF5
1795489129.632255417 [2] ARM + FPGA, one start per query (5 passes)...
1795489155.389958700 STAMP hs_end xtime=00000002D5C32D4C gtimer=00000002D5C32D5A
1795489155.394706834 [3] ARM + FPGA, one start for all queries (5 passes)...
1795489181.123204091 STAMP hb_end xtime=00000004D508E054 gtimer=00000004D508E062
1795489181.123740119 
1795489181.129588610 ---- times (median of the passes, whole test set of 3163 queries) ----
1795489181.133818481   SW  (ARM only)                     10.696656 s
1795489181.138123108       best pass                      10.696656 s
1795489181.142433448   HW-stream (ARM + FPGA)             5.151496 s
1795489181.146641793       best pass                      5.151475 s
1795489181.150878668   HW-batch  total                    5.145730 s
1795489181.155115194       ARM prep (norm+pack+flush)     0.005784 s
1795489181.159430196       kernel (start..results)        5.139945 s
1795489181.159957650 
1795489181.162825493 ---- per instance / throughput ----
1795489181.167270333   SW         3381 us/inference   295 inferences/s
1795489181.171651766   HW-stream  1628 us/inference   613 inferences/s
1795489181.179087315   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795489181.179649863 
1795489181.182936858 ---- speedup over the ARM baseline ----
1795489181.186735053   HW-stream  (streaming, fair)       2.07 x
1795489181.190697557   HW-batch   (incl. ARM prep)        2.07 x
1795489181.194594232   HW-batch   (kernel only)           2.08 x
1795489181.195131037 
1795489181.200825604 ---- correctness (classes of the SW baseline are the reference) ----
1795489181.204340289   checksum SW        = C80B5E6030CFAFC9
1795489181.208018665   checksum HW-stream = C80B5E6030CFAFC9
1795489181.211482045   checksum HW-batch  = C80B5E6030CFAFC9
1795489181.216498762   classes different from SW: HW-stream = 0, HW-batch = 0
1795489181.223725266   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795489181.224263102 
1795489181.229527679 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795489181.240118030 RESULT sw_us=10696656 hw_stream_us=5151496 hw_batch_total_us=5145730 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
