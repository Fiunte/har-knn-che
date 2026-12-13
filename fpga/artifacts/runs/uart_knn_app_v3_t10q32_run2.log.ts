1797085208.695261584 
1797085208.703937904 === knn_v3: TW=10 NQ=32 PORTS=1, 8 training words/row, 16 query words/row, decimal rows (FX_DEC) ===
1797085208.755973089 conversion saturations: 0
1797085208.759062408 [1] SW fixed point, one A9 core ...
1797085218.118080972     9357515 us, correct 2372, checksum C80B5E6030CFAFC9
1797085218.118693208 [2] HW-batch x5 ...
1797085218.200800263     rep 0: prep 24168 us, kernel 59637 us, bad 0
1797085218.284762299     rep 1: prep 24233 us, kernel 59636 us, bad 0
1797085218.368819100     rep 2: prep 24231 us, kernel 59635 us, bad 0
1797085218.458756691     rep 3: prep 24219 us, kernel 59634 us, bad 0
1797085218.536469319     rep 4: prep 24223 us, kernel 59637 us, bad 0
1797085218.539876876 [3] HW-group (32 queries per start) ...
1797085218.622389039 [4] HW-single (1 query per start) ...
1797085220.539904418   checksum SW        = C80B5E6030CFAFC9
1797085220.543208301   checksum HW-batch  = C80B5E6030CFAFC9
1797085220.546838514   checksum HW-group  = C80B5E6030CFAFC9
1797085220.550337453   checksum HW-single = C80B5E6030CFAFC9
1797085220.565254167 RESULTV3 TW=10 NQ=32 PORTS=1 sw_us=9357515 batch_total_us=83806 batch_kernel_us=59634 group_us=84601 single_us=1917210 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797085220.575156990 RESULT sw_us=9357515 hw_stream_us=84601 hw_batch_total_us=83806 hw_batch_kernel_us=59634 bad_stream=0 bad_batch=0
