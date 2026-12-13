1797043109.151682131 
1797043109.155931771 ==================================================
1797043109.160191836   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043109.164741457 ==================================================
1797043109.170168012 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797043109.172674243 kernel: knn_v1 (optimised)
1797043109.174607785 compiler: gcc 13.3.0
1797043109.179582471 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043109.184401142 timer: 333333343 counts/s (A9 global timer, running)
1797043109.219295068 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043109.224328829 STAMP start xtime=0000000000C92FA0 gtimer=0000000000C92FAE
1797043109.228570150   setup: pack training set           0.004003 s
1797043109.232840942   setup: cache flush of training set 0.002333 s
1797043109.240861531 train @ 0x00376940   query_row @ 0x002DC100   query_hw @ 0x002EEA80   classes @ 0x002EB900
1797043109.241384025 
1797043109.244515646 [1] SW baseline on the ARM (1 pass)...
1797043109.249927041 STAMP sw_begin xtime=00000000015CC432 gtimer=00000000015CC440
1797043120.805445472 STAMP sw_end xtime=00000000E6FCE932 gtimer=00000000E6FCE940
1797043120.811621391 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797043120.814549571 CPU1 ready (its init took 0 us)
1797043133.507640541 STAMP sw2_end xtime=00000001E35A73C1 gtimer=00000001E35A73D1
1797043133.511863992 [2] ARM + FPGA, one start per query (5 passes)...
1797043159.276979827 STAMP hs_end xtime=00000003E358513B gtimer=00000003E3585149
1797043159.281748939 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043185.015560934 STAMP hb_end xtime=00000005E2B8F9FB gtimer=00000005E2B8FA0B
1797043185.016152179 
1797043185.021857144 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043185.026155527   SW  (ARM only)                     11.555634 s
1797043185.030516424       best pass                      11.555634 s
1797043185.034761288   HW-stream (ARM + FPGA)             5.152979 s
1797043185.039071082       best pass                      5.152936 s
1797043185.043261514   HW-batch  total                    5.146797 s
1797043185.047558333       ARM prep (norm+pack+flush)     0.006825 s
1797043185.051807004       kernel (start..results)        5.139971 s
1797043185.052350173 
1797043185.055177371 ---- per instance / throughput ----
1797043185.059593715   SW         3653 us/inference   273 inferences/s
1797043185.064012405   HW-stream  1629 us/inference   613 inferences/s
1797043185.071534432   HW-batch   1627 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797043185.072100216 
1797043185.075230057 ---- speedup over the ARM baseline ----
1797043185.079158931   HW-stream  (streaming, fair)       2.24 x
1797043185.083037286   HW-batch   (incl. ARM prep)        2.24 x
1797043185.086944857   HW-batch   (kernel only)           2.24 x
1797043185.087495293 
1797043185.093238082 ---- correctness (classes of the SW baseline are the reference) ----
1797043185.096739152   checksum SW        = C80B5E6030CFAFC9
1797043185.100324452   checksum HW-stream = C80B5E6030CFAFC9
1797043185.103880686   checksum HW-batch  = C80B5E6030CFAFC9
1797043185.108967832   classes different from SW: HW-stream = 0, HW-batch = 0
1797043185.116166070   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043185.116734266 
1797043185.121932085 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043185.122487018 
1797043185.126594317 ---- two A9 cores (classes of SW = reference) ----
1797043185.131083989   SW-2core-stream (split training set) 6.038113 s
1797043185.135305684   SW-2core-batch  (split test set)   6.654992 s
1797043185.139601874   speedup 2 cores vs 1, stream       1.91 x
1797043185.143152178   speedup 2 cores vs 1, batch        1.73 x
1797043185.147035297   HW-stream vs SW-2core-stream       1.17 x
1797043185.154170856   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797043185.159754165   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797043185.166725261 RESULTDUAL sw2_stream_us=6038113 sw2_batch_us=6654992 bad_stream=0 bad_batch=0
1797043185.177335138 RESULT sw_us=11555634 hw_stream_us=5152979 hw_batch_total_us=5146797 hw_batch_kernel_us=5139971 bad_stream=0 bad_batch=0
