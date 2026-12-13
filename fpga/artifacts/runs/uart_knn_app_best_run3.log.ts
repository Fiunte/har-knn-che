1795489269.162340743 
1795489269.166778467 ==================================================
1795489269.171051404   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795489269.175706668 ==================================================
1795489269.181069714 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795489269.182937290 compiler: gcc 13.3.0
1795489269.187993970 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795489269.192735823 timer: 333333343 counts/s (A9 global timer, running)
1795489269.227767366 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795489269.232746515 STAMP start xtime=0000000000C92FAD gtimer=0000000000C92FBB
1795489269.237092750   setup: pack training set           0.004417 s
1795489269.241254318   setup: cache flush of training set 0.002330 s
1795489269.249303834 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795489269.249856349 
1795489269.252912573 [1] SW baseline on the ARM (1 pass)...
1795489269.258438532 STAMP sw_begin xtime=00000000015B5A07 gtimer=00000000015B5A15
1795489279.954936731 STAMP sw_end xtime=00000000D5EC0D1B gtimer=00000000D5EC0D29
1795489279.959165153 [2] ARM + FPGA, one start per query (5 passes)...
1795489305.716874017 STAMP hs_end xtime=00000002D5C35700 gtimer=00000002D5C3570E
1795489305.721668145 [3] ARM + FPGA, one start for all queries (5 passes)...
1795489331.450182147 STAMP hb_end xtime=00000004D5090FAA gtimer=00000004D5090FBF
1795489331.450849620 
1795489331.456422267 ---- times (median of the passes, whole test set of 3163 queries) ----
1795489331.460761820   SW  (ARM only)                     10.696681 s
1795489331.465122018       best pass                      10.696681 s
1795489331.469334204   HW-stream (ARM + FPGA)             5.151512 s
1795489331.473578031       best pass                      5.151448 s
1795489331.477828853   HW-batch  total                    5.145737 s
1795489331.482110522       ARM prep (norm+pack+flush)     0.005791 s
1795489331.486347808       kernel (start..results)        5.139945 s
1795489331.487096591 
1795489331.489765026 ---- per instance / throughput ----
1795489331.494177598   SW         3381 us/inference   295 inferences/s
1795489331.498606151   HW-stream  1628 us/inference   613 inferences/s
1795489331.506182463   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795489331.506722532 
1795489331.509769567 ---- speedup over the ARM baseline ----
1795489331.513726931   HW-stream  (streaming, fair)       2.07 x
1795489331.517651481   HW-batch   (incl. ARM prep)        2.07 x
1795489331.521571230   HW-batch   (kernel only)           2.08 x
1795489331.522091568 
1795489331.527771577 ---- correctness (classes of the SW baseline are the reference) ----
1795489331.531318936   checksum SW        = C80B5E6030CFAFC9
1795489331.534850815   checksum HW-stream = C80B5E6030CFAFC9
1795489331.538476886   checksum HW-batch  = C80B5E6030CFAFC9
1795489331.543480284   classes different from SW: HW-stream = 0, HW-batch = 0
1795489331.550697231   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795489331.551225559 
1795489331.556546548 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795489331.567098663 RESULT sw_us=10696681 hw_stream_us=5151512 hw_batch_total_us=5145737 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
