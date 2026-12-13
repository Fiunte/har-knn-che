1797085946.489375322 
1797085946.493356071 ==== kNN SW bench (one A9 core, no FPGA) ====
1797085946.495274300 compiler: gcc 13.3.0
1797085946.500071812 flags: optimised NEON fast-math, passes per variant: 2
1797085946.510055258 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797085946.783719740 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797085946.801740254 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797085960.259405937 RESULTSW name=float_blk us=4484770 best_us=4484742 correct=2372 checksum=C80B5E6030CFAFC9
1797085960.261044791 RESULT swbench done
