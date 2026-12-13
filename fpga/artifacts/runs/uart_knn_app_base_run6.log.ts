1795489020.204868835 
1795489020.209016890 ==================================================
1795489020.213324327   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795489020.217845492 ==================================================
1795489020.223288224 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795489020.225180171 compiler: gcc 13.3.0
1795489020.230281316 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795489020.234912640 timer: 333333343 counts/s (A9 global timer, running)
1795489020.269995149 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795489020.274986961 STAMP start xtime=0000000000C92FB4 gtimer=0000000000C92FC9
1795489020.279235338   setup: pack training set           0.004403 s
1795489020.283539434   setup: cache flush of training set 0.002329 s
1795489020.291536397 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795489020.292042319 
1795489020.295132835 [1] SW baseline on the ARM (1 pass)...
1795489020.300604737 STAMP sw_begin xtime=00000000015C99F2 gtimer=00000000015C9A00
1795489031.722493782 STAMP sw_end xtime=00000000E454F981 gtimer=00000000E454F98F
1795489031.726690097 [2] ARM + FPGA, one start per query (5 passes)...
1795489057.484659573 STAMP hs_end xtime=00000002E42C257F gtimer=00000002E42C258D
1795489057.489178328 [3] ARM + FPGA, one start for all queries (5 passes)...
1795489083.217794736 STAMP hb_end xtime=00000004E371EFB7 gtimer=00000004E371EFC5
1795489083.218450818 
1795489083.224115164 ---- times (median of the passes, whole test set of 3163 queries) ----
1795489083.228335244   SW  (ARM only)                     11.421953 s
1795489083.232646647       best pass                      11.421953 s
1795489083.236869526   HW-stream (ARM + FPGA)             5.151492 s
1795489083.241180810       best pass                      5.151467 s
1795489083.245372003   HW-batch  total                    5.145734 s
1795489083.249637415       ARM prep (norm+pack+flush)     0.005788 s
1795489083.253867786       kernel (start..results)        5.139945 s
1795489083.254418354 
1795489083.257204061 ---- per instance / throughput ----
1795489083.261752232   SW         3611 us/inference   276 inferences/s
1795489083.266112930   HW-stream  1628 us/inference   613 inferences/s
1795489083.273594896   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795489083.274117369 
1795489083.277269356 ---- speedup over the ARM baseline ----
1795489083.281188970   HW-stream  (streaming, fair)       2.21 x
1795489083.285176703   HW-batch   (incl. ARM prep)        2.21 x
1795489083.289049319   HW-batch   (kernel only)           2.22 x
1795489083.289640881 
1795489083.295248235 ---- correctness (classes of the SW baseline are the reference) ----
1795489083.298826989   checksum SW        = C80B5E6030CFAFC9
1795489083.302404951   checksum HW-stream = C80B5E6030CFAFC9
1795489083.305956741   checksum HW-batch  = C80B5E6030CFAFC9
1795489083.311016105   classes different from SW: HW-stream = 0, HW-batch = 0
1795489083.318270072   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795489083.318799810 
1795489083.324020126 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795489083.334590841 RESULT sw_us=11421953 hw_stream_us=5151492 hw_batch_total_us=5145734 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
