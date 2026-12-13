1797085144.283866604 
1797085144.288151133 ==== kNN SW bench (one A9 core, no FPGA) ====
1797085144.289712499 compiler: gcc 13.3.0
1797085144.294692485 flags: optimised NEON fast-math, passes per variant: 2
1797085144.304590359 ACTLR=0x00000047 (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x70000007  L2 aux ctrl=0x72360000
1797085144.354517426 fixed point: W=16 F=13 mode 0
1797085144.362070778 blocked training set: B=16, 16-byte vectors, 1271424 bytes
1797085157.620670575 RESULTSW name=float_blk us=4418257 best_us=4418241 correct=2372 checksum=C80B5E6030CFAFC9
1797085171.181289373 RESULTSW name=fixed us=4519227 best_us=4519179 correct=2372 checksum=C80B5E6030CFAFC9
1797085171.182904277 RESULT swbench done
