1797085265.204214991 
1797085265.211980241 === knn_v3: TW=16 NQ=1 PORTS=2, 11 training words/row, 11 query words/row, Q3.13 rows ===
1797085265.252817652 conversion saturations: 0
1797085265.255814879 [1] SW fixed point, one A9 core ...
1797085274.614357841     9358664 us, correct 2372, checksum C80B5E6030CFAFC9
1797085274.616091189 [2] HW-batch x5 ...
1797085275.921923277     rep 0: prep 21300 us, kernel 1285426 us, bad 0
1797085277.228524402     rep 1: prep 21288 us, kernel 1285426 us, bad 0
1797085278.535532000     rep 2: prep 21288 us, kernel 1285425 us, bad 0
1797085279.842154378     rep 3: prep 21284 us, kernel 1285426 us, bad 0
1797085281.148943671     rep 4: prep 21287 us, kernel 1285426 us, bad 0
1797085281.152247918 [3] HW-group (1 queries per start) ...
1797085282.463414809 [4] HW-single (1 query per start) ...
1797085283.776939987   checksum SW        = C80B5E6030CFAFC9
1797085283.780469329   checksum HW-batch  = C80B5E6030CFAFC9
1797085283.783946382   checksum HW-group  = C80B5E6030CFAFC9
1797085283.787481797   checksum HW-single = C80B5E6030CFAFC9
1797085283.802716694 RESULTV3 TW=16 NQ=1 PORTS=2 sw_us=9358664 batch_total_us=1306710 batch_kernel_us=1285425 group_us=1313264 single_us=1313252 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797085283.813274932 RESULT sw_us=9358664 hw_stream_us=1313264 hw_batch_total_us=1306710 hw_batch_kernel_us=1285425 bad_stream=0 bad_batch=0
