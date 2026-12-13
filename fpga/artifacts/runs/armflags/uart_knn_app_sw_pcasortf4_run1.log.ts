1797086093.711598889 
1797086093.715529613 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086093.717308004 compiler: gcc 13.3.0
1797086093.722210213 flags: optimised NEON fast-math, passes per variant: 2
1797086093.732317557 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086094.005711060 PCA: bounds over 4 then 16 components (88.9% of the variance), prepare 272 ms
1797086094.028103684 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086101.927655678 RESULTSW name=float_blk us=2632159 best_us=2632134 correct=2372 checksum=C80B5E6030CFAFC9
1797086101.929167754 RESULT swbench done
