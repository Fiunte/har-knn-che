1795488944.164923915 
1795488944.169137590 ==================================================
1795488944.173585654   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795488944.178116363 ==================================================
1795488944.183631560 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795488944.185471347 compiler: gcc 13.3.0
1795488944.190498472 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795488944.195203959 timer: 333333343 counts/s (A9 global timer, running)
1795488944.230265094 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795488944.235285999 STAMP start xtime=0000000000C92FC3 gtimer=0000000000C92FD9
1795488944.239476885   setup: pack training set           0.004391 s
1795488944.243725918   setup: cache flush of training set 0.002324 s
1795488944.251725251 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795488944.252245710 
1795488944.255365356 [1] SW baseline on the ARM (1 pass)...
1795488944.260861723 STAMP sw_begin xtime=00000000015C9996 gtimer=00000000015C99A4
1795488955.683103184 STAMP sw_end xtime=00000000E456DB18 gtimer=00000000E456DB26
1795488955.687348537 [2] ARM + FPGA, one start per query (5 passes)...
1795488981.445033498 STAMP hs_end xtime=00000002E42E58A6 gtimer=00000002E42E58B4
1795488981.449919860 [3] ARM + FPGA, one start for all queries (5 passes)...
1795489007.178272245 STAMP hb_end xtime=00000004E373FAC7 gtimer=00000004E373FAD5
1795489007.178850026 
1795489007.184589938 ---- times (median of the passes, whole test set of 3163 queries) ----
1795489007.188907026   SW  (ARM only)                     11.422322 s
1795489007.193225293       best pass                      11.422322 s
1795489007.197518024   HW-stream (ARM + FPGA)             5.151512 s
1795489007.201755271       best pass                      5.151473 s
1795489007.206030665   HW-batch  total                    5.145733 s
1795489007.210203381       ARM prep (norm+pack+flush)     0.005787 s
1795489007.214504897       kernel (start..results)        5.139945 s
1795489007.215005740 
1795489007.217914147 ---- per instance / throughput ----
1795489007.222300148   SW         3611 us/inference   276 inferences/s
1795489007.226748477   HW-stream  1628 us/inference   613 inferences/s
1795489007.234225348   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795489007.234774050 
1795489007.237949076 ---- speedup over the ARM baseline ----
1795489007.241856191   HW-stream  (streaming, fair)       2.21 x
1795489007.245755833   HW-batch   (incl. ARM prep)        2.21 x
1795489007.249661902   HW-batch   (kernel only)           2.22 x
1795489007.250169232 
1795489007.255901497 ---- correctness (classes of the SW baseline are the reference) ----
1795489007.259463667   checksum SW        = C80B5E6030CFAFC9
1795489007.263055109   checksum HW-stream = C80B5E6030CFAFC9
1795489007.266659849   checksum HW-batch  = C80B5E6030CFAFC9
1795489007.271636573   classes different from SW: HW-stream = 0, HW-batch = 0
1795489007.278826773   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795489007.279329026 
1795489007.284644444 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795489007.295190782 RESULT sw_us=11422322 hw_stream_us=5151512 hw_batch_total_us=5145733 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
