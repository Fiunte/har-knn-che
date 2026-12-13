1797084003.123845395 
1797084003.131643313 === knn_v3: TW=16 NQ=48 PORTS=1, 11 training words/row, 11 query words/row, Q3.13 rows ===
1797084003.172472513 conversion saturations: 0
1797084003.175535101 [1] SW fixed point, one A9 core ...
1797084012.533841991     9358344 us, correct 2372, checksum C80B5E6030CFAFC9
1797084012.535550783 [2] HW-batch x5 ...
1797084012.610200291     rep 0: prep 21255 us, kernel 54624 us, bad 0
1797084012.686183402     rep 1: prep 21313 us, kernel 54625 us, bad 0
1797084012.762095116     rep 2: prep 21300 us, kernel 54624 us, bad 0
1797084012.838081857     rep 3: prep 21308 us, kernel 54624 us, bad 0
1797084012.914080794     rep 4: prep 21304 us, kernel 54623 us, bad 0
1797084012.917511228 [3] HW-group (48 queries per start) ...
1797084012.991845913 [4] HW-single (1 query per start) ...
1797084015.608923065   checksum SW        = C80B5E6030CFAFC9
1797084015.612341134   checksum HW-batch  = C80B5E6030CFAFC9
1797084015.615811412   checksum HW-group  = C80B5E6030CFAFC9
1797084015.619372000   checksum HW-single = C80B5E6030CFAFC9
1797084015.634139858 RESULTV3 TW=16 NQ=48 PORTS=1 sw_us=9358344 batch_total_us=75879 batch_kernel_us=54623 group_us=76495 single_us=2616762 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797084015.644045895 RESULT sw_us=9358344 hw_stream_us=76495 hw_batch_total_us=75879 hw_batch_kernel_us=54623 bad_stream=0 bad_batch=0
