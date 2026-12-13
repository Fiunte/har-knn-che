/* smp_wake.c - see smp_wake.h */
#include "xil_types.h"
#include "xil_io.h"
#include "xil_cache.h"
#include "xstatus.h"
#include "smp_wake.h"

#define CPU1_START_ADDR 0xFFFFFFF0U          /* boot ROM of CPU1 jumps to the address stored here */

typedef struct { u32 ttbr0, ttbcr, dacr, vbar, actlr, sctlr, sp, entry; } SmpParams;
__attribute__((used)) volatile SmpParams smp_params __attribute__((aligned(32)));

#define RD_CP15(op1, crn, crm, op2) ({ u32 v_; __asm__ volatile ("mrc p15, " #op1 ", %0, " #crn ", " #crm ", " #op2 : "=r" (v_)); v_; })

__attribute__((used, noinline)) void smp_core1_c_entry(void) {   /* global: called from the asm below */
    ((void (*)(void)) (UINTPTR) smp_params.entry)();
    for (;;) __asm__ volatile ("wfe");
}

/* first instructions of CPU1 (MMU and caches off, secure SVC mode, coming from the boot ROM) */
__attribute__((naked, aligned(32))) static void core1_reset(void) {
    __asm__ volatile (
        "cpsid if                          \n"
        "mov   r0, #0                      \n"
        "mcr   p15, 0, r0, c7, c5, 0       \n"   /* ICIALLU: invalidate I-cache            */
        "mcr   p15, 0, r0, c7, c5, 6       \n"   /* BPIALL: invalidate branch predictor     */
        "mcr   p15, 0, r0, c8, c7, 0       \n"   /* TLBIALL                                 */
        /* invalidate the L1 D-cache by set/way: 32 KB, 4 ways (bits 31:30), 256 sets of 32 B (bits 12:5) */
        "mov   r1, #0                      \n"
        "1:    mov   r2, #0                \n"
        "2:    orr   r3, r1, r2            \n"
        "mcr   p15, 0, r3, c7, c6, 2       \n"   /* DCISW                                   */
        "add   r2, r2, #32                 \n"
        "cmp   r2, #8192                   \n"
        "blt   2b                          \n"
        "adds  r1, r1, #0x40000000         \n"   /* next way; 0 again after the 4th         */
        "bne   1b                          \n"
        "dsb                               \n"
        "isb                               \n"
        "mrc   p15, 0, r0, c1, c0, 2       \n"   /* CPACR: full access to CP10/CP11 (VFP, NEON) */
        "orr   r0, r0, #(0xF << 20)        \n"
        "mcr   p15, 0, r0, c1, c0, 2       \n"
        "isb                               \n"
        "mov   r0, #0x40000000             \n"   /* FPEXC.EN                                */
        "vmsr  fpexc, r0                   \n"
        "ldr   r4, =smp_params             \n"
        "ldr   r0, [r4, #0]                \n"
        "mcr   p15, 0, r0, c2, c0, 0       \n"   /* TTBR0 = CPU0's translation table        */
        "ldr   r0, [r4, #4]                \n"
        "mcr   p15, 0, r0, c2, c0, 2       \n"   /* TTBCR                                   */
        "ldr   r0, [r4, #8]                \n"
        "mcr   p15, 0, r0, c3, c0, 0       \n"   /* DACR                                    */
        "ldr   r0, [r4, #12]               \n"
        "mcr   p15, 0, r0, c12, c0, 0      \n"   /* VBAR                                    */
        "ldr   r0, [r4, #16]               \n"
        "mcr   p15, 0, r0, c1, c0, 1       \n"   /* ACTLR (SMP / FW bits as on CPU0)        */
        "isb                               \n"
        "ldr   r0, [r4, #20]               \n"
        "mcr   p15, 0, r0, c1, c0, 0       \n"   /* SCTLR: MMU, caches, branch prediction   */
        "dsb                               \n"
        "isb                               \n"
        "ldr   sp, [r4, #24]               \n"
        "b     smp_core1_c_entry           \n"
        ".ltorg                            \n"
    );
}


int smp_start_core1(void (*fn)(void), void *stack_top) {
    smp_params.ttbr0 = RD_CP15(0, c2, c0, 0);
    smp_params.ttbcr = RD_CP15(0, c2, c0, 2);
    smp_params.dacr  = RD_CP15(0, c3, c0, 0);
    smp_params.vbar  = RD_CP15(0, c12, c0, 0);
    smp_params.actlr = RD_CP15(0, c1, c0, 1);
    smp_params.sctlr = RD_CP15(0, c1, c0, 0);
    smp_params.sp    = ((u32) (UINTPTR) stack_top) & ~7U;
    smp_params.entry = (u32) (UINTPTR) fn;
    Xil_DCacheFlush();                                    /* CPU1 starts with its caches off: all data in DDR */
    Xil_Out32(CPU1_START_ADDR, (u32) (UINTPTR) core1_reset);
    Xil_DCacheFlushRange((INTPTR) (CPU1_START_ADDR & ~31U), 32);
    __asm__ volatile ("dsb\n sev" ::: "memory");
    return XST_SUCCESS;           /* CPU1 confirms through the non-cacheable mailbox (DUAL_READY) */
}
