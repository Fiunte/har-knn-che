1797086791.880519046 
1797086791.884531159 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086791.886903220 compiler: gcc 13.3.0, K=20
1797086791.891901132 flags: optimised NEON fast-math, passes per variant: 2
1797086791.901847974 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086792.175048847 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797086792.197457039 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086802.871645279 RESULTSW name=float_blk us=3557368 best_us=3556236 correct=2393 checksum=16FE485553EBF54E
1797086802.876120316 RESULT swbench done
