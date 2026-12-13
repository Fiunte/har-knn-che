1797084122.030739201 
1797084122.039491842 === knn_v3: TW=10 NQ=1 PORTS=2, 8 training words/row, 16 query words/row, decimal rows (FX_DEC) ===
1797084122.091295226 conversion saturations: 0
1797084122.094287699 [1] SW fixed point, one A9 core ...
1797084131.452273817     9357923 us, correct 2372, checksum C80B5E6030CFAFC9
1797084131.453752539 [2] HW-batch x5 ...
1797084132.412079331     rep 0: prep 24205 us, kernel 935088 us, bad 0
1797084133.371357075     rep 1: prep 24188 us, kernel 935087 us, bad 0
1797084134.330810934     rep 2: prep 24193 us, kernel 935087 us, bad 0
1797084135.290041746     rep 3: prep 24193 us, kernel 935087 us, bad 0
1797084136.249426006     rep 4: prep 24189 us, kernel 935087 us, bad 0
1797084136.252647710 [3] HW-group (1 queries per start) ...
1797084137.216043361 [4] HW-single (1 query per start) ...
1797084138.181855273   checksum SW        = C80B5E6030CFAFC9
1797084138.185191375   checksum HW-batch  = C80B5E6030CFAFC9
1797084138.188745485   checksum HW-group  = C80B5E6030CFAFC9
1797084138.192237313   checksum HW-single = C80B5E6030CFAFC9
1797084138.207065570 RESULTV3 TW=10 NQ=1 PORTS=2 sw_us=9357923 batch_total_us=959276 batch_kernel_us=935087 group_us=965448 single_us=965429 correct=2372 bad_batch=0 bad_group=0 bad_single=0
1797084138.217328572 RESULT sw_us=9357923 hw_stream_us=965448 hw_batch_total_us=959276 hw_batch_kernel_us=935087 bad_stream=0 bad_batch=0
