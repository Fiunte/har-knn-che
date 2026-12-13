1797043343.035918589 
1797043343.040169102 ==================================================
1797043343.044881289   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043343.049126776 ==================================================
1797043343.054627221 K=3  float  features=43  train=7383  test=3163  row=44 floats
1797043343.057062424 kernel: knn_v1 (optimised)
1797043343.058990837 compiler: gcc 13.3.0
1797043343.064035401 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043343.068691390 timer: 333333343 counts/s (A9 global timer, running)
1797043343.103800956 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043343.108743532 STAMP start xtime=0000000000C92F77 gtimer=0000000000C92F85
1797043343.112986894   setup: pack training set           0.004010 s
1797043343.117248694   setup: cache flush of training set 0.002343 s
1797043343.125236008 train @ 0x003B6980   query_row @ 0x002DC100   query_hw @ 0x0032EAC0   classes @ 0x0032B940
1797043343.125765003 
1797043343.128889467 [1] SW baseline on the ARM (1 pass)...
1797043343.134323674 STAMP sw_begin xtime=00000000015CC594 gtimer=00000000015CC5A2
1797043354.686779762 STAMP sw_end xtime=00000000E6ECEFB2 gtimer=00000000E6ECEFC0
1797043354.693011239 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797043354.695844472 CPU1 ready (its init took 0 us)
1797043366.839041468 STAMP sw2_end xtime=00000001D85DDFD0 gtimer=00000001D85DDFDE
1797043366.843224706 [2] ARM + FPGA, one start per query (5 passes)...
1797043392.608590826 STAMP hs_end xtime=00000003D85C5E90 gtimer=00000003D85C5E9E
1797043392.613392677 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043418.347238350 STAMP hb_end xtime=00000005D7BD256B gtimer=00000005D7BD2579
1797043418.347770861 
1797043418.353470119 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043418.357754439   SW  (ARM only)                     11.552493 s
1797043418.362092299       best pass                      11.552493 s
1797043418.366422218   HW-stream (ARM + FPGA)             5.153039 s
1797043418.370599504       best pass                      5.152942 s
1797043418.374945159   HW-batch  total                    5.146800 s
1797043418.379142442       ARM prep (norm+pack+flush)     0.006830 s
1797043418.383320075       kernel (start..results)        5.139969 s
1797043418.383962828 
1797043418.386749484 ---- per instance / throughput ----
1797043418.391190967   SW         3652 us/inference   273 inferences/s
1797043418.395611407   HW-stream  1629 us/inference   613 inferences/s
1797043418.403091555   HW-batch   1627 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1797043418.403667854 
1797043418.406864706 ---- speedup over the ARM baseline ----
1797043418.410732581   HW-stream  (streaming, fair)       2.24 x
1797043418.414726460   HW-batch   (incl. ARM prep)        2.24 x
1797043418.418558158   HW-batch   (kernel only)           2.24 x
1797043418.419147529 
1797043418.424882868 ---- correctness (classes of the SW baseline are the reference) ----
1797043418.428518527   checksum SW        = C80B5E6030CFAFC9
1797043418.432015924   checksum HW-stream = C80B5E6030CFAFC9
1797043418.435523939   checksum HW-batch  = C80B5E6030CFAFC9
1797043418.440545549   classes different from SW: HW-stream = 0, HW-batch = 0
1797043418.447769936   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043418.448318317 
1797043418.453510467 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043418.454094301 
1797043418.458158628 ---- two A9 cores (classes of SW = reference) ----
1797043418.462597510   SW-2core-stream (split training set) 6.059088 s
1797043418.466925054   SW-2core-batch  (split test set)   6.084184 s
1797043418.470778521   speedup 2 cores vs 1, stream       1.90 x
1797043418.474643536   speedup 2 cores vs 1, batch        1.89 x
1797043418.478570737   HW-stream vs SW-2core-stream       1.17 x
1797043418.485691511   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797043418.491237958   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797043418.498188081 RESULTDUAL sw2_stream_us=6059088 sw2_batch_us=6084184 bad_stream=0 bad_batch=0
1797043418.508810313 RESULT sw_us=11552493 hw_stream_us=5153039 hw_batch_total_us=5146800 hw_batch_kernel_us=5139969 bad_stream=0 bad_batch=0
