1797084780.812390778 
1797084780.816122251 ==== kNN SW bench (one A9 core, no FPGA) ====
1797084780.818128383 compiler: gcc 13.3.0
1797084780.822897078 flags: optimised NEON fast-math, passes per variant: 2
1797084780.832876317 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797084780.880705653 fixed point: W=16 F=13 mode 0
1797084780.889473577 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797084794.011361638 RESULTSW name=float_blk us=4373251 best_us=4373136 correct=2372 checksum=C80B5E6030CFAFC9
1797084822.968900732 RESULTSW name=fixed us=9652090 best_us=9652025 correct=2372 checksum=C80B5E6030CFAFC9
1797084822.970487341 RESULT swbench done
