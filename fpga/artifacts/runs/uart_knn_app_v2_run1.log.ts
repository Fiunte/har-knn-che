1797043600.193253387 
1797043600.197559617 ==================================================
1797043600.202115479   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1797043600.206473146 ==================================================
1797043600.214528682 K=3  fixed point W=16 F=13 (Q3.13) mode 0  features=43  train=7383  test=3163  row=44 slots
1797043600.217117890 kernel: knn_v2 (fixed point)
1797043600.219001729 compiler: gcc 13.3.0
1797043600.224072281 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1797043600.228841469 timer: 333333343 counts/s (A9 global timer, running)
1797043600.263792341 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1797043600.268836888 STAMP start xtime=0000000000C92FC4 gtimer=0000000000C92FD8
1797043600.302272020   setup: pack training set           0.034592 s
1797043600.337016968   setup: training set to fixed point (SW) 0.034335 s
1797043600.340849565 saturated values in the conversion so far: 0
1797043600.345058432   setup: cache flush of training set 0.001000 s
1797043600.353097822 train @ 0x003DE600   query_row @ 0x002EC4C0   query_hw @ 0x0039A680   classes @ 0x00397500
1797043600.353637461 
1797043600.356727201 [1] SW baseline on the ARM (1 pass)...
1797043611.983261795   SW-float (ARM, original float code, one pass) 11.622632 s
1797043611.987830222 [1] SW fixed point on the ARM: the reference of knn_v2
1797043611.993268362 STAMP sw_begin xtime=00000000E9B92F60 gtimer=00000000E9B92F6E
1797043621.349607018 STAMP sw_end xtime=00000001A3BA322F gtimer=00000001A3BA323D
1797043621.353825440 [2] ARM + FPGA, one start per query (5 passes)...
1797043634.320508551 STAMP hs_end xtime=00000002A56F87A2 gtimer=00000002A56F87B0
1797043634.325247695 [3] ARM + FPGA, one start for all queries (5 passes)...
1797043647.270543379 STAMP hb_end xtime=00000003A6BA9C4A gtimer=00000003A6BA9C58
1797043647.271137735 
1797043647.276898470 ---- times (median of the passes, whole test set of 3163 queries) ----
1797043647.281049939   SW  (ARM only)                     9.356416 s
1797043647.285359988       best pass                      9.356416 s
1797043647.289606814   HW-stream (ARM + FPGA)             2.593318 s
1797043647.293911408       best pass                      2.593313 s
1797043647.298045718   HW-batch  total                    2.589094 s
1797043647.302373978       ARM prep (norm+pack+flush)     0.018840 s
1797043647.306621167       kernel (start..results)        2.570254 s
1797043647.307193648 
1797043647.310040637 ---- per instance / throughput ----
1797043647.314429066   SW         2958 us/inference   338 inferences/s
1797043647.318830051   HW-stream  819 us/inference   1219 inferences/s
1797043647.326228304   HW-batch   818 us/inference   1221 inferences/s   (kernel only: 812 us/inference)
1797043647.326791575 
1797043647.329972718 ---- speedup over the ARM baseline ----
1797043647.333868033   HW-stream  (streaming, fair)       3.60 x
1797043647.337770141   HW-batch   (incl. ARM prep)        3.61 x
1797043647.341668304   HW-batch   (kernel only)           3.64 x
1797043647.342253115 
1797043647.347916925 ---- correctness (classes of the SW baseline are the reference) ----
1797043647.351469971   checksum SW        = C80B5E6030CFAFC9
1797043647.355070918   checksum HW-stream = C80B5E6030CFAFC9
1797043647.358615011   checksum HW-batch  = C80B5E6030CFAFC9
1797043647.363652049   classes different from SW: HW-stream = 0, HW-batch = 0
1797043647.370808467   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1797043647.371326479 
1797043647.376624260 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1797043647.384446162   fixed point vs float on the ARM: 0 classes differ; correct: float = 2372, fixed = 2372
1797043647.387988262   checksum SW-float  = C80B5E6030CFAFC9
1797043647.393538583 RESULTFX sw_float_us=11622632 W=16 F=13 mode=0 diff_fx_float=0
1797043647.404098875 RESULT sw_us=9356416 hw_stream_us=2593318 hw_batch_total_us=2589094 hw_batch_kernel_us=2570254 bad_stream=0 bad_batch=0
