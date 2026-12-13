1797044210.125625412 
1797044210.130059311 ==================================================
1797044210.134465472   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797044210.139033612 ==================================================
1797044210.144428844 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797044210.146875241 kernel: knn_v1 (optimised)
1797044210.148756861 compiler: gcc 13.3.0
1797044210.153767070 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797044210.158497069 timer: 333333343 counts/s (A9 global timer, running)
1797044210.193532125 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797044210.198561821 STAMP start xtime=0000000000C92FCC gtimer=0000000000C92FE0
1797044210.202759585   setup: pack training set           0.004534 s
1797044210.207143358   setup: cache flush of training set 0.002339 s
1797044210.215052300 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1797044210.215606410 
1797044210.218707716 [1] SW baseline on the ARM (1 pass)...
1797044210.224226832 STAMP sw_begin xtime=00000000015A6A5A gtimer=00000000015A6A68
1797044220.230465999 STAMP sw_end xtime=00000000C835421C gtimer=00000000C835422A
1797044220.234694708 [2] ARM + FPGA, one start per query (5 passes)...
1797044245.992803603 STAMP hs_end xtime=00000002C80E92C4 gtimer=00000002C80E92D2
1797044245.997597269 [3] ARM + FPGA, one start for all queries (5 passes)...
1797044271.726092383 STAMP hb_end xtime=00000004C7545A6F gtimer=00000004C7545A7D
1797044271.726768662 
1797044271.732326269 ---- times (median of the passes, whole test set of 3163 queries) ----
1797044271.736700641   SW  (ARM only)                     10.006431 s
1797044271.741109323       best pass                      10.006431 s
1797044271.745255294   HW-stream (ARM + FPGA)             5.151605 s
1797044271.749555137       best pass                      5.151553 s
1797044271.753837574   HW-batch  total                    5.145740 s
1797044271.758072785       ARM prep (norm+pack+flush)     0.005795 s
1797044271.762303181       kernel (start..results)        5.139945 s
1797044271.762867762 
1797044271.765698116 ---- per instance / throughput ----
1797044271.770059427   SW         3163 us/inference   316 inferences/s
1797044271.774551698   HW-stream  1628 us/inference   613 inferences/s
1797044271.781963238   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797044271.782531467 
1797044271.785757363 ---- speedup over the ARM baseline ----
1797044271.789697548   HW-stream  (streaming, fair)       1.94 x
1797044271.793581282   HW-batch   (incl. ARM prep)        1.94 x
1797044271.797517837   HW-batch   (kernel only)           1.94 x
1797044271.798103863 
1797044271.803814690 ---- correctness (classes of the SW baseline are the reference) ----
1797044271.807223269   checksum SW        = C80B5E6030CFAFC9
1797044271.810846105   checksum HW-stream = C80B5E6030CFAFC9
1797044271.814332521   checksum HW-batch  = C80B5E6030CFAFC9
1797044271.819439429   classes different from SW: HW-stream = 0, HW-batch = 0
1797044271.826676925   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797044271.827198356 
1797044271.832426816 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797044271.843019621 RESULT sw_us=10006431 hw_stream_us=5151605 hw_batch_total_us=5145740 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
