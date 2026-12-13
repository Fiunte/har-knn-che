1797086491.428927839 
1797086491.432892766 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086491.435273409 compiler: gcc 13.3.0, K=5
1797086491.440029266 flags: optimised NEON fast-math, passes per variant: 2
1797086491.450092065 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086491.455891911 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086505.379122092 RESULTSW name=float_blk us=4639956 best_us=4639876 correct=2401 checksum=93AE10E981016A07
1797086505.380756401 RESULT swbench done
