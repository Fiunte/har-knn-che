1797086128.355119400 
1797086128.359125769 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086128.361321086 compiler: gcc 13.3.0
1797086128.365970595 flags: optimised NEON fast-math, passes per variant: 2
1797086128.375888333 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x70000007  L2 aux ctrl=0x72360000
1797086128.425800817 fixed point: W=16 F=13 mode 0
1797086128.433320940 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086141.872519883 RESULTSW name=float_blk us=4478572 best_us=4478481 correct=2372 checksum=C80B5E6030CFAFC9
1797086155.433079206 RESULTSW name=fixed us=4519638 best_us=4519621 correct=2372 checksum=C80B5E6030CFAFC9
1797086155.434766364 RESULT swbench done
