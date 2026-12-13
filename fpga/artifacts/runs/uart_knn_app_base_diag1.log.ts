1795488721.913026709 
1795488721.917431359 ==================================================
1795488721.921939304   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795488721.926367990 ==================================================
1795488721.931908855 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795488721.933792682 compiler: gcc 13.3.0
1795488721.938812314 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795488721.943462117 timer: 333333343 counts/s (A9 global timer, running)
1795488721.978478125 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795488721.983503460 STAMP start xtime=0000000000C92FC0 gtimer=0000000000C92FCE
1795488721.987752906   setup: pack training set           0.001099 s
1795488721.991985057   setup: cache flush of training set 0.000581 s
1795488721.999994976 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795488722.000541672 
1795488722.003677764 [1] SW baseline on the ARM (1 pass)...
1795488722.009072852 STAMP sw_begin xtime=00000000015C9359 gtimer=00000000015C9367
1795488733.431284555 STAMP sw_end xtime=00000000E456AF9B gtimer=00000000E456AFA9
1795488733.435502902 [2] ARM + FPGA, one start per query (5 passes)...
1795488759.193127166 STAMP hs_end xtime=00000002E42D9E61 gtimer=00000002E42D9E6F
1795488759.197934265 [3] ARM + FPGA, one start for all queries (5 passes)...
1795488784.926520066 STAMP hb_end xtime=00000004E37364F1 gtimer=00000004E37364FF
1795488784.927044120 
1795488784.932769436 ---- times (median of the passes, whole test set of 3163 queries) ----
1795488784.936921319   SW  (ARM only)                     2.855572 s
1795488784.941202833       best pass                      2.855572 s
1795488784.945412822   HW-stream (ARM + FPGA)             1.287873 s
1795488784.949772260       best pass                      1.287860 s
1795488784.953905301   HW-batch  total                    1.286434 s
1795488784.958151985       ARM prep (norm+pack+flush)     0.001447 s
1795488784.962455938       kernel (start..results)        1.284986 s
1795488784.962997992 
1795488784.965864146 ---- per instance / throughput ----
1795488784.970252567   SW         902 us/inference   1107 inferences/s
1795488784.974676723   HW-stream  407 us/inference   2455 inferences/s
1795488784.982045910   HW-batch   406 us/inference   2458 inferences/s   (kernel only: 406 us/inference)
1795488784.982614468 
1795488784.985800527 ---- speedup over the ARM baseline ----
1795488784.989716710   HW-stream  (streaming, fair)       2.21 x
1795488784.993647505   HW-batch   (incl. ARM prep)        2.21 x
1795488784.997537485   HW-batch   (kernel only)           2.22 x
1795488784.998066673 
1795488785.003760005 ---- correctness (classes of the SW baseline are the reference) ----
1795488785.007347598   checksum SW        = C80B5E6030CFAFC9
1795488785.010887839   checksum HW-stream = C80B5E6030CFAFC9
1795488785.014439787   checksum HW-batch  = C80B5E6030CFAFC9
1795488785.019494215   classes different from SW: HW-stream = 0, HW-batch = 0
1795488785.026670234   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795488785.027210349 
1795488785.032497654 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795488785.042984796 RESULT sw_us=2855572 hw_stream_us=1287873 hw_batch_total_us=1286434 hw_batch_kernel_us=1284986 bad_stream=0 bad_batch=0
