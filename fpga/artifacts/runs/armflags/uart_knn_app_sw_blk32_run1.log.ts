1797083852.044176384 
1797083852.048223996 ==== kNN SW bench (one A9 core, no FPGA) ====
1797083852.050098803 compiler: gcc 13.3.0
1797083852.055011438 flags: optimised NEON fast-math, passes per variant: 2
1797083852.064962076 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x30000000  L2 aux ctrl=0x72360000
1797083852.096550457 fixed point: W=16 F=13 mode 0
1797083852.105186149 blocked training set: B=32, 16-byte vectors, 1271424 bytes
1797083876.897030164 RESULTSW name=float_blk us=8262326 best_us=8262305 correct=2372 checksum=C80B5E6030CFAFC9
1797083896.784113924 RESULTSW name=fixed us=6628096 best_us=6627991 correct=2372 checksum=C80B5E6030CFAFC9
1797083896.785744565 RESULT swbench done
