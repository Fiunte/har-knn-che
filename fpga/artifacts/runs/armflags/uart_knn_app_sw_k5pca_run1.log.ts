1797086530.332897266 
1797086530.336902952 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086530.339232790 compiler: gcc 13.3.0, K=5
1797086530.344018973 flags: optimised NEON fast-math, passes per variant: 2
1797086530.354039252 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086530.627538955 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797086530.649914615 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086538.539967704 RESULTSW name=float_blk us=2628930 best_us=2628815 correct=2401 checksum=93AE10E981016A07
1797086538.541516874 RESULT swbench done
