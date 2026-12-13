1797044136.056639678 
1797044136.061063706 ==================================================
1797044136.065458630   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797044136.069956576 ==================================================
1797044136.075415406 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797044136.077852503 kernel: knn_v1 (optimised)
1797044136.079764311 compiler: gcc 13.3.0
1797044136.084781445 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797044136.089484053 timer: 333333343 counts/s (A9 global timer, running)
1797044136.124551581 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797044136.129546412 STAMP start xtime=0000000000C92FCF gtimer=0000000000C92FDD
1797044136.133861884   setup: pack training set           0.004540 s
1797044136.138085614   setup: cache flush of training set 0.002343 s
1797044136.146074192 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1797044136.146629907 
1797044136.149699011 [1] SW baseline on the ARM (1 pass)...
1797044136.155154098 STAMP sw_begin xtime=00000000015A568D gtimer=00000000015A569B
1797044146.130297870 STAMP sw_end xtime=00000000C796A70F gtimer=00000000C796A71D
1797044146.134511309 [2] ARM + FPGA, one start per query (5 passes)...
1797044171.892589031 STAMP hs_end xtime=00000002C76FF456 gtimer=00000002C76FF464
1797044171.897450895 [3] ARM + FPGA, one start for all queries (5 passes)...
1797044197.625901411 STAMP hb_end xtime=00000004C6B5A45F gtimer=00000004C6B5A474
1797044197.626495447 
1797044197.632112712 ---- times (median of the passes, whole test set of 3163 queries) ----
1797044197.636385723   SW  (ARM only)                     9.975248 s
1797044197.640659216       best pass                      9.975248 s
1797044197.644924298   HW-stream (ARM + FPGA)             5.151569 s
1797044197.649261606       best pass                      5.151562 s
1797044197.653428587   HW-batch  total                    5.145732 s
1797044197.657708333       ARM prep (norm+pack+flush)     0.005787 s
1797044197.661931101       kernel (start..results)        5.139945 s
1797044197.662508144 
1797044197.665260519 ---- per instance / throughput ----
1797044197.669748425   SW         3153 us/inference   317 inferences/s
1797044197.674102080   HW-stream  1628 us/inference   613 inferences/s
1797044197.681611796   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797044197.682138160 
1797044197.685348409 ---- speedup over the ARM baseline ----
1797044197.689314576   HW-stream  (streaming, fair)       1.93 x
1797044197.693185580   HW-batch   (incl. ARM prep)        1.93 x
1797044197.697057444   HW-batch   (kernel only)           1.94 x
1797044197.697614647 
1797044197.703279431 ---- correctness (classes of the SW baseline are the reference) ----
1797044197.706894019   checksum SW        = C80B5E6030CFAFC9
1797044197.710441938   checksum HW-stream = C80B5E6030CFAFC9
1797044197.713967152   checksum HW-batch  = C80B5E6030CFAFC9
1797044197.718973963   classes different from SW: HW-stream = 0, HW-batch = 0
1797044197.726261605   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797044197.726820761 
1797044197.731999222 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797044197.742536432 RESULT sw_us=9975248 hw_stream_us=5151569 hw_batch_total_us=5145732 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
