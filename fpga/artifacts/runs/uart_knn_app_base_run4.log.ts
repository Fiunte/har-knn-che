1795488848.741716482 
1795488848.746071628 ==================================================
1795488848.750507861   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795488848.755050043 ==================================================
1795488848.760486711 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795488848.762360232 compiler: gcc 13.3.0
1795488848.767413944 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795488848.772057875 timer: 333333343 counts/s (A9 global timer, running)
1795488848.807124547 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795488848.812199039 STAMP start xtime=0000000000C92FB1 gtimer=0000000000C92FBF
1795488848.816410353   setup: pack training set           0.004396 s
1795488848.820673061   setup: cache flush of training set 0.002324 s
1795488848.828673785 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795488848.829191554 
1795488848.832328999 [1] SW baseline on the ARM (1 pass)...
1795488848.837800242 STAMP sw_begin xtime=00000000015C96CA gtimer=00000000015C96D8
1795488860.270219309 STAMP sw_end xtime=00000000E48A5AF3 gtimer=00000000E48A5B01
1795488860.274307594 [2] ARM + FPGA, one start per query (5 passes)...
1795488886.032186074 STAMP hs_end xtime=00000002E4620DE7 gtimer=00000002E4620DF5
1795488886.036860690 [3] ARM + FPGA, one start for all queries (5 passes)...
1795488911.765587615 STAMP hb_end xtime=00000004E3A7CF74 gtimer=00000004E3A7CF82
1795488911.766183702 
1795488911.771688913 ---- times (median of the passes, whole test set of 3163 queries) ----
1795488911.775968354   SW  (ARM only)                     11.432448 s
1795488911.780460162       best pass                      11.432448 s
1795488911.784646803   HW-stream (ARM + FPGA)             5.151513 s
1795488911.788919939       best pass                      5.151487 s
1795488911.793177337   HW-batch  total                    5.145734 s
1795488911.797402075       ARM prep (norm+pack+flush)     0.005789 s
1795488911.801710501       kernel (start..results)        5.139945 s
1795488911.802275046 
1795488911.804985020 ---- per instance / throughput ----
1795488911.809380378   SW         3614 us/inference   276 inferences/s
1795488911.813851710   HW-stream  1628 us/inference   613 inferences/s
1795488911.821305459   HW-batch   1626 us/inference   614 inferences/s   (kernel only: 1625 us/inference)
1795488911.821839988 
1795488911.825034019 ---- speedup over the ARM baseline ----
1795488911.828975947   HW-stream  (streaming, fair)       2.21 x
1795488911.832862816   HW-batch   (incl. ARM prep)        2.22 x
1795488911.836751391   HW-batch   (kernel only)           2.22 x
1795488911.837263723 
1795488911.843018562 ---- correctness (classes of the SW baseline are the reference) ----
1795488911.846580670   checksum SW        = C80B5E6030CFAFC9
1795488911.850089884   checksum HW-stream = C80B5E6030CFAFC9
1795488911.853718284   checksum HW-batch  = C80B5E6030CFAFC9
1795488911.858786026   classes different from SW: HW-stream = 0, HW-batch = 0
1795488911.865925062   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795488911.866497865 
1795488911.871729658 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795488911.882292668 RESULT sw_us=11432448 hw_stream_us=5151513 hw_batch_total_us=5145734 hw_batch_kernel_us=5139945 bad_stream=0 bad_batch=0
