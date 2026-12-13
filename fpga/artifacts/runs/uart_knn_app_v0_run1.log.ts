1795490862.323281370 
1795490862.327822151 ==================================================
1795490862.332100024   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795490862.336667694 ==================================================
1795490862.342151326 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795490862.344164371 kernel: knn_v0 (naive)
1795490862.346085366 compiler: gcc 13.3.0
1795490862.351114074 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795490862.355847434 timer: 333333343 counts/s (A9 global timer, running)
1795490862.390888021 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795490862.395898945 STAMP start xtime=0000000000C92FB7 gtimer=0000000000C92FC5
1795490862.400108047   setup: pack training set           0.004433 s
1795490862.404391929   setup: cache flush of training set 0.002307 s
1795490862.412388940 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795490862.412906422 
1795490862.415995296 [1] SW baseline on the ARM (1 pass)...
1795490862.421486362 STAMP sw_begin xtime=00000000015CF334 gtimer=00000000015CF342
1795490874.116809896 STAMP sw_end xtime=00000000E9C3DD54 gtimer=00000000E9C3DD63
1795490874.121063719 [2] ARM + FPGA, one start per query (5 passes)...
1795491067.043222280 STAMP hs_end xtime=0000000FE2D9ADC4 gtimer=0000000FE2D9ADD9
1795491067.048011493 [3] ARM + FPGA, one start for all queries (5 passes)...
1795491259.952442235 STAMP hb_end xtime=0000001EDB97B54A gtimer=0000001EDB97B55F
1795491259.952993807 
1795491259.958706434 ---- times (median of the passes, whole test set of 3163 queries) ----
1795491259.962960302   SW  (ARM only)                     11.695413 s
1795491259.967335435       best pass                      11.695413 s
1795491259.971715436   HW-stream (ARM + FPGA)             38.584272 s
1795491259.976001012       best pass                      38.584223 s
1795491259.980338847   HW-batch  total                    38.580714 s
1795491259.984675299       ARM prep (norm+pack+flush)     0.005799 s
1795491259.988940442       kernel (start..results)        38.574968 s
1795491259.989493576 
1795491259.992322251 ---- per instance / throughput ----
1795491259.996762789   SW         3697 us/inference   270 inferences/s
1795491260.001218948   HW-stream  12198 us/inference   81 inferences/s
1795491260.008780845   HW-batch   12197 us/inference   81 inferences/s   (kernel only: 12195 us/inference)
1795491260.009302930 
1795491260.012570428 ---- speedup over the ARM baseline ----
1795491260.016463410   HW-stream  (streaming, fair)       0.30 x
1795491260.020278864   HW-batch   (incl. ARM prep)        0.30 x
1795491260.024217125   HW-batch   (kernel only)           0.30 x
1795491260.024750352 
1795491260.030450379 ---- correctness (classes of the SW baseline are the reference) ----
1795491260.034036378   checksum SW        = C80B5E6030CFAFC9
1795491260.037590496   checksum HW-stream = C80B5E6030CFAFC9
1795491260.041123949   checksum HW-batch  = C80B5E6030CFAFC9
1795491260.046162701   classes different from SW: HW-stream = 0, HW-batch = 0
1795491260.053455964   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795491260.054003926 
1795491260.059189463 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795491260.070008498 RESULT sw_us=11695413 hw_stream_us=38584272 hw_batch_total_us=38580714 hw_batch_kernel_us=38574968 bad_stream=0 bad_batch=0
