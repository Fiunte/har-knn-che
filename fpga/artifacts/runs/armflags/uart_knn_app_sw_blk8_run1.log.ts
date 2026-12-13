1797084715.239526515 
1797084715.243470765 ==== kNN SW bench (one A9 core, no FPGA) ====
1797084715.245315928 compiler: gcc 13.3.0
1797084715.250298131 flags: optimised NEON fast-math, passes per variant: 2
1797084715.260194519 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797084715.291623009 fixed point: W=16 F=13 mode 0
1797084715.300698989 blocked training set: B=8, 16-byte vectors, 1270080 bytes
1797084735.364620161 RESULTSW name=float_blk us=6682344 best_us=6682313 correct=2372 checksum=C80B5E6030CFAFC9
1797084755.247089493 RESULTSW name=fixed us=6626415 best_us=6626230 correct=2372 checksum=C80B5E6030CFAFC9
1797084755.248790018 RESULT swbench done
