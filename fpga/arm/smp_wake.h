/* smp_wake.h - start the second Cortex-A9 core (CPU1) on a function of THIS program (KNN_DUAL=2): no second
 * BSP domain, no USE_AMP, no second ELF. Zynq-7000 TRM, "Starting code on CPU1": after reset CPU1 waits in
 * the boot ROM (WFE) until an address is written to 0xFFFFFFF0 and an event (SEV) arrives. The entry code
 * sets CPU1 up like CPU0's boot code left CPU0: L1/TLB/branch predictor invalidated, VFP/NEON on, CPU0's
 * translation table, domain access, vector base, ACTLR and SCTLR (MMU + caches), then its own stack. */
#ifndef SMP_WAKE_H
#define SMP_WAKE_H
#include "xil_types.h"
/* fn runs on CPU1 with the given stack. Everything CPU1 reads must be in DDR (the whole D-cache is flushed
   here); CPU1's answers must go through non-cacheable memory (the dual_shared.h mailbox). */
int smp_start_core1(void (*fn)(void), void *stack_top);
#endif
