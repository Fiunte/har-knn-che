1795491297.481972054 
1795491297.486435289 ==================================================
1795491297.490822663   kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA
1795491297.495305854 ==================================================
1795491297.500780652 K=3  float  features=43  train=7383  test=3163  row=44 floats
1795491297.502885441 kernel: knn_v0 (naive)
1795491297.504811189 compiler: gcc 13.3.0
1795491297.509909702 optimisation: ON (__OPTIMIZE__), NEON: ON, fast-math: ON
1795491297.514495012 timer: 333333343 counts/s (A9 global timer, running)
1795491297.549569683 clock check: cpu_cycles=20000044 gtimer_ticks=10000022 cpu_per_tick=2.00 gtimer_ctrl=0x00000001 arm_clk_ctrl=0x1F000200
1795491297.554601963 STAMP start xtime=0000000000C92FC7 gtimer=0000000000C92FD5
1795491297.558833877   setup: pack training set           0.004416 s
1795491297.563100644   setup: cache flush of training set 0.002269 s
1795491297.571151909 train @ 0x00370680   query_row @ 0x002DC100   query_hw @ 0x002E87C0   classes @ 0x002E5640
1795491297.571692558 
1795491297.574717184 [1] SW baseline on the ARM (1 pass)...
1795491297.580211141 STAMP sw_begin xtime=00000000015D0244 gtimer=00000000015D0252
1795491309.276827321 STAMP sw_end xtime=00000000E9CAA042 gtimer=00000000E9CAA050
1795491309.281168224 [2] ARM + FPGA, one start per query (5 passes)...
1795491502.507338989 STAMP hs_end xtime=0000000FE8EA8C6F gtimer=0000000FE8EA8C84
1795491502.512047738 [3] ARM + FPGA, one start for all queries (5 passes)...
1795491695.720523409 STAMP hb_end xtime=0000001EE7B1DC2C gtimer=0000001EE7B1DC41
1795491695.721046385 
1795491695.726696209 ---- times (median of the passes, whole test set of 3163 queries) ----
1795491695.730927025   SW  (ARM only)                     11.696742 s
1795491695.735278940       best pass                      11.696742 s
1795491695.739671102   HW-stream (ARM + FPGA)             38.645030 s
1795491695.744058450       best pass                      38.644821 s
1795491695.748384778   HW-batch  total                    38.641503 s
1795491695.752591979       ARM prep (norm+pack+flush)     0.005796 s
1795491695.756908188       kernel (start..results)        38.635694 s
1795491695.757468552 
1795491695.760305727 ---- per instance / throughput ----
1795491695.764738833   SW         3697 us/inference   270 inferences/s
1795491695.769199105   HW-stream  12217 us/inference   81 inferences/s
1795491695.776723936   HW-batch   12216 us/inference   81 inferences/s   (kernel only: 12214 us/inference)
1795491695.777236935 
1795491695.780473490 ---- speedup over the ARM baseline ----
1795491695.784355529   HW-stream  (streaming, fair)       0.30 x
1795491695.788255284   HW-batch   (incl. ARM prep)        0.30 x
1795491695.792198607   HW-batch   (kernel only)           0.30 x
1795491695.792707683 
1795491695.798451218 ---- correctness (classes of the SW baseline are the reference) ----
1795491695.801981179   checksum SW        = C80B5E6030CFAFC9
1795491695.805566084   checksum HW-stream = C80B5E6030CFAFC9
1795491695.809073889   checksum HW-batch  = C80B5E6030CFAFC9
1795491695.814128628   classes different from SW: HW-stream = 0, HW-batch = 0
1795491695.821341982   correct classifications (of 3163): SW = 2372, HW-stream = 2372, HW-batch = 2372
1795491695.821946171 
1795491695.827208212 >>> TEST PASSED: FPGA classes identical to the ARM baseline <<<
1795491695.838031942 RESULT sw_us=11696742 hw_stream_us=38645030 hw_batch_total_us=38641503 hw_batch_kernel_us=38635694 bad_stream=0 bad_batch=0
