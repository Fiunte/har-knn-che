1797083922.043886341 
1797083922.047886967 ==== kNN SW bench (one A9 core, no FPGA) ====
1797083922.049751425 compiler: gcc 13.3.0
1797083922.054584636 flags: optimised NEON fast-math, passes per variant: 2
1797083922.064574888 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797083922.096183003 fixed point: W=16 F=13 mode 0
1797083922.104978208 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797083935.509831367 RESULTSW name=float_blk us=4463951 best_us=4463773 correct=2372 checksum=C80B5E6030CFAFC9
1797083955.392445213 RESULTSW name=fixed us=6626635 best_us=6626553 correct=2372 checksum=C80B5E6030CFAFC9
1797083955.394124310 RESULT swbench done
