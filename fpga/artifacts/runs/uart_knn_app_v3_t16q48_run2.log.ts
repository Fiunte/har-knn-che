1797085183.275556988 
1797085183.283294466 === knn_v3: TW=16 NQ=48 PORTS=1, 11 training words/row, 11 query words/row, Q3.13 rows ===
1797085183.323982538 conversion saturations: 0
1797085183.327138545 [1] SW fixed point, one A9 core ...
1797085192.685527028     9358409 us, correct 2372, checksum C80B5E6030CFAFC9
1797085192.687164302 [2] HW-batch x5 ...
1797085192.761915058     rep 0: prep 21246 us, kernel 54624 us, bad 0
1797085192.837967605     rep 1: prep 21309 us, kernel 54622 us, bad 0
1797085192.913828489     rep 2: prep 21303 us, kernel 54623 us, bad 0
1797085192.989798233     rep 3: prep 21299 us, kernel 54622 us, bad 0
1797085193.065906318     rep 4: prep 21298 us, kernel 54623 us, bad 0
1797085193.069155637 [3] HW-group (48 queries per start) ...
1797085193.143538398 [4] HW-single (1 query per start) ...
1797085195.760681693   checksum SW        = C80B5E6030CFAFC9
1797085195.764053257   checksum HW-batch  = C80B5E6030CFAFC9
1797085195.767612327   checksum HW-group  = C80B5E6030CFAFC9
1797085195.771163621   checksum HW-single = C80B5E6030CFAFC9
1797085195.785924828 RESULTV3 TW=16 NQ=48 PORTS=1 sw_us=9358409 batch_total_us=75870 batch_kernel_us=54622 group_us=76494 single_us=2616771 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797085195.795882900 RESULT sw_us=9358409 hw_stream_us=76494 hw_batch_total_us=75870 hw_batch_kernel_us=54622 bad_stream=0 bad_batch=0
