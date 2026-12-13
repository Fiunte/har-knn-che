1797086698.155176558 
1797086698.159141946 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086698.161614155 compiler: gcc 13.3.0, K=20
1797086698.166521858 flags: optimised NEON fast-math, passes per variant: 2
1797086698.176371043 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086698.182259704 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086714.667986044 RESULTSW name=float_blk us=5494001 best_us=5493947 correct=2393 checksum=16FE485553EBF54E
1797086714.669672702 RESULT swbench done
