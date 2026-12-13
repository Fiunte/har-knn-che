1797043873.221952722 
1797043873.226288852 ==================================================
1797043873.230791398   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043873.235217111 ==================================================
1797043873.243287945 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797043873.245906364 kernel: knn_v2 (fixed point)
1797043873.247881148 compiler: gcc 13.3.0
1797043873.253000563 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043873.257552649 timer: 333333343 counts/s (A9 global timer, running)
1797043873.292397495 clock check: cpu_cycles=20000042 gtimer_ticks=10000021 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043873.297654464 STAMP start xtime=0000000000C92F9D gtimer=0000000000C92FAB
1797043873.331034554   setup: pack training set           0.034619 s
1797043873.365884221   setup: training set to fixed point (SW) 0.034327 s
1797043873.369692390 saturated values in the conversion so far: 0
1797043873.374016085   setup: cache flush of training set 0.000999 s
1797043873.381891320 train @ 0x00428900   query_row @ 0x002F04C0   query_hw @ 0x003E4980   classes @ 0x003E1800
1797043873.382466150 
1797043873.385519101 [1] SW baseline on the ARM (1 pass)...
1797043885.206344087   SW-float (ARM, original float code, one pass) 11.816783 s
1797043885.210859933 [1] SW fixed point on the ARM: the reference of knn_v2
1797043885.216288410 STAMP sw_begin xtime=00000000ED94F814 gtimer=00000000ED94F822
1797043894.571798549 STAMP sw_end xtime=00000001A791DE0F gtimer=00000001A791DE1D
1797043894.577922012 [1b] SW on both A9 cores (1 pass each: streaming split, batch split)...
1797043894.580788586 CPU1 ready (its init took 0 us)
1797043903.997756887 STAMP sw2_end xtime=0000000262D75E16 gtimer=0000000262D75E24
1797043904.001857519 [2] ARM + FPGA, one start per query (5 passes)...
1797043916.975028814 STAMP hs_end xtime=0000000364ADD58A gtimer=0000000364ADD598
1797043916.979734781 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043929.927753836 STAMP hb_end xtime=00000004660699C7 gtimer=00000004660699D5
1797043929.928339476 
1797043929.933968106 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043929.938181299   SW  (ARM only)                     9.355607 s
1797043929.942400356       best pass                      9.355607 s
1797043929.946719652   HW-stream (ARM + FPGA)             2.594568 s
1797043929.950951099       best pass                      2.594522 s
1797043929.955225381   HW-batch  total                    2.589622 s
1797043929.959438758       ARM prep (norm+pack+flush)     0.019343 s
1797043929.963816857       kernel (start..results)        2.570278 s
1797043929.964345798 
1797043929.967120093 ---- per instance / throughput ----
1797043929.971532928   SW         2957 us/inference   338 inferences/s
1797043929.975976263   HW-stream  820 us/inference   1219 inferences/s
1797043929.983356790   HW-batch   818 us/inference   1221 inferences/s   (kernel only: 812 us/inference)
1797043929.983957642 
1797043929.987099500 ---- speedup over the ARM baseline ----
1797043929.991015846   HW-stream  (streaming, fair)       3.60 x
1797043929.994893741   HW-batch   (incl. ARM prep)        3.61 x
1797043929.998784619   HW-batch   (kernel only)           3.63 x
1797043929.999374344 
1797043930.005012237 ---- correctness (classes of the SW baseline are the reference) ----
1797043930.008596858   checksum SW        = C80B5E6030CFAFC9
1797043930.012103813   checksum HW-stream = C80B5E6030CFAFC9
1797043930.015769216   checksum HW-batch  = C80B5E6030CFAFC9
1797043930.020754494   classes different from SW: HW-stream = 0, HW-batch = 0
1797043930.027970617   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043930.028558082 
1797043930.033784572 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043930.041555266   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797043930.045125500   checksum SW-float  = C80B5E6030CFAFC9
1797043930.050679027 RESULTFX sw_float_us=11816783 W=16 F=13 mode=0 diff_fx_float=0
1797043930.051214944 
1797043930.055421854 ---- two A9 cores (classes of SW = reference) ----
1797043930.059778819   SW-2core-stream (split training set) 4.734341 s
1797043930.064036874   SW-2core-batch  (split test set)   4.682479 s
1797043930.067924706   speedup 2 cores vs 1, stream       1.97 x
1797043930.071847577   speedup 2 cores vs 1, batch        1.99 x
1797043930.075738471   HW-stream vs SW-2core-stream       1.82 x
1797043930.082877158   checksum SW-2core-stream = C80B5E6030CFAFC9, SW-2core-batch = C80B5E6030CFAFC9
1797043930.088516081   classes different from SW: 2core-stream = 0, 2core-batch = 0
1797043930.095392558 RESULTDUAL sw2_stream_us=4734341 sw2_batch_us=4682479 bad_stream=0 bad_batch=0
1797043930.105928893 RESULT sw_us=9355607 hw_stream_us=2594568 hw_batch_total_us=2589622 hw_batch_kernel_us=2570278 bad_stream=0 bad_batch=0
