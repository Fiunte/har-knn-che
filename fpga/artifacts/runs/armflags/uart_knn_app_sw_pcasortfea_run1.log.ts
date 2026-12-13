1797086020.109594594 
1797086020.113434368 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086020.115302307 compiler: gcc 13.3.0
1797086020.120156761 flags: optimised NEON fast-math, passes per variant: 2
1797086020.130153657 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086020.403991330 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797086020.426429012 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086027.693477519 RESULTSW name=float_blk us=2416698 best_us=2416679 correct=2372 checksum=C80B5E6030CFAFC9
1797086027.694298008 RESULT swbench done
