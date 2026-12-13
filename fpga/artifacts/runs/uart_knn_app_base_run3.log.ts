1795488515.702311365 
1795488515.706336244 ==================================================
1795488515.710800383   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795488515.715222828 ==================================================
1795488515.720718150 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795488515.722614694 compiler: gcc 13.3.0
1795488515.727698157 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795488515.732457460 timer: 333333343 counts/s (A9 global timer, running)
1795488515.736621007   setup: pack training set           0.001101 s
1795488515.740817707   setup: cache flush of training set 0.000581 s
1795488515.748804064 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795488515.749327216 
1795488515.752501365 [1] SW baseline on the ARM (1 pass)...
1795488527.190789046 [2] ARM + FPGA, one start per query (5 passes)...
1795488552.949213542 [3] ARM + FPGA, one start for all queries (5 passes)...
1795488578.673702337 
1795488578.679208885 ---- times (median of the passes, whole test set of 3163 queries) ----
1795488578.683463312   SW  (ARM only)                     2.858912 s
1795488578.687683301       best pass                      2.858912 s
1795488578.691917927   HW-stream (ARM + FPGA)             1.287883 s
1795488578.696166888       best pass                      1.287867 s
1795488578.700434425   HW-batch  total                    1.286434 s
1795488578.704680800       ARM prep (norm+pack+flush)     0.001448 s
1795488578.708919843       kernel (start..results)        1.284986 s
1795488578.709455973 
1795488578.712316979 ---- per instance / throughput ----
1795488578.716729079   SW         903 us/inference   1106 inferences/s
1795488578.721163318   HW-stream  407 us/inference   2455 inferences/s
1795488578.728570060   HW-batch   406 us/inference   2458 inferences/s   (kernel only: 406 us/inference)
1795488578.729079830 
1795488578.732284521 ---- speedup over the ARM baseline ----
1795488578.736187074   HW-stream  (streaming, fair)       2.21 x
1795488578.740080858   HW-batch   (incl. ARM prep)        2.22 x
1795488578.744014480   HW-batch   (kernel only)           2.22 x
1795488578.744547667 
1795488578.750249743 ---- correctness (classes of the SW baseline are the reference) ----
1795488578.753871733   checksum SW        = C80B5E6030CFAFC9
1795488578.757345205   checksum HW-stream = C80B5E6030CFAFC9
1795488578.760905380   checksum HW-batch  = C80B5E6030CFAFC9
1795488578.765990220   classes different from SW: HW-stream = 0, HW-batch = 0
1795488578.773162537   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795488578.773675976 
1795488578.779025866 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795488578.789517851 RESULT sw_us=2858912 hw_stream_us=1287883 hw_batch_total_us=1286434 hw_batch_kernel_us=1284986 bad_stream=0 bad_batch=0
