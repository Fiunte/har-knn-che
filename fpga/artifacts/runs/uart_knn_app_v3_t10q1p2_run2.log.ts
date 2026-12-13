1797085233.334233104 
1797085233.342835736 === knn_v3: TW=10 NQ=1 PORTS=2, 8 training words/row, 16 query words/row, decimal rows (FX_DEC) ===
1797085233.394825419 conversion saturations: 0
1797085233.397996472 [1] SW fixed point, one A9 core ...
1797085242.755920421     9357765 us, correct 2372, checksum C80B5E6030CFAFC9
1797085242.757903304 [2] HW-batch x5 ...
1797085243.722089620     rep 0: prep 24206 us, kernel 935087 us, bad 0
1797085244.674885664     rep 1: prep 24195 us, kernel 935087 us, bad 0
1797085245.641650924     rep 2: prep 24189 us, kernel 935087 us, bad 0
1797085246.600668200     rep 3: prep 24190 us, kernel 935088 us, bad 0
1797085247.553533246     rep 4: prep 24194 us, kernel 935087 us, bad 0
1797085247.556215282 [3] HW-group (1 queries per start) ...
1797085248.520027506 [4] HW-single (1 query per start) ...
1797085249.485341149   checksum SW        = C80B5E6030CFAFC9
1797085249.488726330   checksum HW-batch  = C80B5E6030CFAFC9
1797085249.492301602   checksum HW-group  = C80B5E6030CFAFC9
1797085249.495810303   checksum HW-single = C80B5E6030CFAFC9
1797085249.511043361 RESULTV3 TW=10 NQ=1 PORTS=2 sw_us=9357765 batch_total_us=959277 batch_kernel_us=935087 group_us=965486 single_us=965469 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797085249.521077487 RESULT sw_us=9357765 hw_stream_us=965486 hw_batch_total_us=959277 hw_batch_kernel_us=935087 bad_stream=0 bad_batch=0
