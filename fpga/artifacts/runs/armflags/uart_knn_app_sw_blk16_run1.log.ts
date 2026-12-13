1797083785.891875417 
1797083785.895771423 ==== kNN SW bench (one A9 core, no FPGA) ====
1797083785.897763637 compiler: gcc 13.3.0
1797083785.902598552 flags: optimised NEON fast-math, passes per variant: 2
1797083785.912546775 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797083785.944144600 fixed point: W=16 F=13 mode 0
1797083785.952897239 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797083806.299271351 RESULTSW name=float_blk us=6776676 best_us=6776544 correct=2372 checksum=C80B5E6030CFAFC9
1797083826.181320807 RESULTSW name=fixed us=6626467 best_us=6626349 correct=2372 checksum=C80B5E6030CFAFC9
1797083826.182931772 RESULT swbench done
