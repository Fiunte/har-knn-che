1797084063.043212211 
1797084063.052001814 === knn_v3: TW=10 NQ=32 PORTS=1, 8 training words/row, 16 query words/row, decimal rows (FX_DEC) ===
1797084063.104137533 conversion saturations: 0
1797084063.107123905 [1] SW fixed point, one A9 core ...
1797084072.465156836     9357973 us, correct 2372, checksum C80B5E6030CFAFC9
1797084072.466705245 [2] HW-batch x5 ...
1797084072.549349872     rep 0: prep 24152 us, kernel 59632 us, bad 0
1797084072.633222862     rep 1: prep 24224 us, kernel 59632 us, bad 0
1797084072.717163194     rep 2: prep 24226 us, kernel 59633 us, bad 0
1797084072.801068119     rep 3: prep 24225 us, kernel 59634 us, bad 0
1797084072.884993953     rep 4: prep 24214 us, kernel 59632 us, bad 0
1797084072.888303541 [3] HW-group (32 queries per start) ...
1797084072.970871623 [4] HW-single (1 query per start) ...
1797084074.888450242   checksum SW        = C80B5E6030CFAFC9
1797084074.891839526   checksum HW-batch  = C80B5E6030CFAFC9
1797084074.895294999   checksum HW-group  = C80B5E6030CFAFC9
1797084074.898874369   checksum HW-single = C80B5E6030CFAFC9
1797084074.913636182 RESULTV3 TW=10 NQ=32 PORTS=1 sw_us=9357973 batch_total_us=83784 batch_kernel_us=59632 group_us=84594 single_us=1917263 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797084074.923589998 RESULT sw_us=9357973 hw_stream_us=84594 hw_batch_total_us=83784 hw_batch_kernel_us=59632 bad_stream=0 bad_batch=0
