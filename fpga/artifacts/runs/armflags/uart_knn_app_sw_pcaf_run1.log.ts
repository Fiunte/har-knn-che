1797086054.993627905 
1797086054.997504470 ==== kNN SW bench (one A9 core, no FPGA) ====
1797086054.999439015 compiler: gcc 13.3.0
1797086055.004267595 flags: optimised NEON fast-math, passes per variant: 2
1797086055.014471533 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797086055.287937375 PCA: bounds over 8 then 16 components (88.9% of the variance), prepare 272 ms
1797086055.302434278 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797086065.718695530 RESULTSW name=float_blk us=3471044 best_us=3471012 correct=2372 checksum=C80B5E6030CFAFC9
1797086065.720275657 RESULT swbench done
