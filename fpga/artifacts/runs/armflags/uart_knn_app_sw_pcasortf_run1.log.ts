1797085986.341989755 
1797085986.346016014 ==== kNN SW bench (one A9 core, no FPGA) ====
1797085986.347896414 compiler: gcc 13.3.0
1797085986.352710808 flags: optimised NEON fast-math, passes per variant: 2
1797085986.362729376 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797085986.636496924 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797085986.659035049 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797085993.818288293 RESULTSW name=float_blk us=2384274 best_us=2383875 correct=2372 checksum=C80B5E6030CFAFC9
1797085993.819860866 RESULT swbench done
