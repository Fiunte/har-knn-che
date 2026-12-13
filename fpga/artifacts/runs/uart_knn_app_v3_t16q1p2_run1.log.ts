1797084186.087932443 
1797084186.095740308 === knn_v3: TW=16 NQ=1 PORTS=2, 11 training words/row, 11 query words/row, Q3.13 rows ===
1797084186.136624581 conversion saturations: 0
1797084186.139638502 [1] SW fixed point, one A9 core ...
1797084195.497958355     9358321 us, correct 2372, checksum C80B5E6030CFAFC9
1797084195.499503620 [2] HW-batch x5 ...
1797084196.805413580     rep 0: prep 21303 us, kernel 1285426 us, bad 0
1797084198.112128226     rep 1: prep 21284 us, kernel 1285426 us, bad 0
1797084199.418866602     rep 2: prep 21294 us, kernel 1285426 us, bad 0
1797084200.725601108     rep 3: prep 21289 us, kernel 1285426 us, bad 0
1797084202.032393764     rep 4: prep 21288 us, kernel 1285426 us, bad 0
1797084202.035641595 [3] HW-group (1 queries per start) ...
1797084203.346854078 [4] HW-single (1 query per start) ...
1797084204.660384698   checksum SW        = C80B5E6030CFAFC9
1797084204.663681380   checksum HW-batch  = C80B5E6030CFAFC9
1797084204.667300627   checksum HW-group  = C80B5E6030CFAFC9
1797084204.670990404   checksum HW-single = C80B5E6030CFAFC9
1797084204.686072856 RESULTV3 TW=16 NQ=1 PORTS=2 sw_us=9358321 batch_total_us=1306710 batch_kernel_us=1285426 group_us=1313247 single_us=1313227 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797084204.696497806 RESULT sw_us=9358321 hw_stream_us=1313247 hw_batch_total_us=1306710 hw_batch_kernel_us=1285426 bad_stream=0 bad_batch=0
