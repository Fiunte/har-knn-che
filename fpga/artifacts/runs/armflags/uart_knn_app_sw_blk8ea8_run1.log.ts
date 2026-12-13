1797084849.832441726 
1797084849.836517080 ==== kNN SW bench (one A9 core, no FPGA) ====
1797084849.838341727 compiler: gcc 13.3.0
1797084849.843177695 flags: optimised NEON fast-math, passes per variant: 2
1797084849.853113405 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797084849.900804115 fixed point: W=16 F=13 mode 0
1797084849.910014839 blocked training set: B=8, 16-byte vectors, 1270080 bytes
1797084863.540600047 RESULTSW name=float_blk us=4544502 best_us=4544408 correct=2372 checksum=C80B5E6030CFAFC9
1797084880.434926264 RESULTSW name=fixed us=5630902 best_us=5630893 correct=2372 checksum=C80B5E6030CFAFC9
1797084880.436574950 RESULT swbench done
