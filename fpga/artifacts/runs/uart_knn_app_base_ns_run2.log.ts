1797044047.081675221 
1797044047.086045006 ==================================================
1797044047.090471850   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797044047.095015350 ==================================================
1797044047.100456790 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797044047.102848569 kernel: knn_v1 (optimised)
1797044047.104780044 compiler: gcc 13.3.0
1797044047.109805665 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797044047.114533826 timer: 333333343 counts/s (A9 global timer, running)
1797044047.149558720 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797044047.154580861 STAMP start xtime=0000000000C92FBF gtimer=0000000000C92FCD
1797044047.158869145   setup: pack training set           0.004405 s
1797044047.163050046   setup: cache flush of training set 0.002298 s
1797044047.171046934 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1797044047.171580051 
1797044047.174689672 [1] SW baseline on the ARM (1 pass)...
1797044047.180156960 STAMP sw_begin xtime=00000000015CF72F gtimer=00000000015CF73D
1797044058.785901182 STAMP sw_end xtime=00000000E7FC41C5 gtimer=00000000E7FC41D3
1797044058.790127691 [2] ARM + FPGA, one start per query (5 passes)...
1797044084.548263160 STAMP hs_end xtime=00000002E7D5B8DF gtimer=00000002E7D5B8ED
1797044084.553103571 [3] ARM + FPGA, one start for all queries (5 passes)...
1797044110.281637234 STAMP hb_end xtime=00000004E71BB8BC gtimer=00000004E71BB8CA
1797044110.282213951 
1797044110.287936248 ---- times (median of the passes, whole test set of 3163 queries) ----
1797044110.292167367   SW  (ARM only)                     11.605837 s
1797044110.296546684       best pass                      11.605837 s
1797044110.300846275   HW-stream (ARM + FPGA)             5.151593 s
1797044110.305009602       best pass                      5.151547 s
1797044110.309283132   HW-batch  total                    5.145743 s
1797044110.313557468       ARM prep (norm+pack+flush)     0.005797 s
1797044110.317808712       kernel (start..results)        5.139945 s
1797044110.318362365 
1797044110.321209343 ---- per instance / throughput ----
1797044110.325628238   SW         3669 us/inference   272 inferences/s
1797044110.329994999   HW-stream  1628 us/inference   613 inferences/s
1797044110.337518531   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797044110.338103280 
1797044110.341224104 ---- speedup over the ARM baseline ----
1797044110.345107956   HW-stream  (streaming, fair)       2.25 x
1797044110.349036882   HW-batch   (incl. ARM prep)        2.25 x
1797044110.352959712   HW-batch   (kernel only)           2.25 x
1797044110.353530650 
1797044110.359176500 ---- correctness (classes of the SW baseline are the reference) ----
1797044110.362766354   checksum SW        = C80B5E6030CFAFC9
1797044110.366308472   checksum HW-stream = C80B5E6030CFAFC9
1797044110.369938264   checksum HW-batch  = C80B5E6030CFAFC9
1797044110.375028175   classes different from SW: HW-stream = 0, HW-batch = 0
1797044110.382122650   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797044110.382628126 
1797044110.387969303 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797044110.398498462 RESULT sw_us=11605837 hw_stream_us=5151593 hw_batch_total_us=5145743 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
