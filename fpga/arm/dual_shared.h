/* dual_shared.h - mailbox between the two Cortex-A9 cores (bare-metal AMP: one standalone program per core).
 * It lives in a 1 MB DDR section that BOTH cores map as normal NON-cacheable memory (Xil_SetTlbAttributes),
 * so no cache maintenance is needed; DMB orders the payload before the request/answer counters.
 * Memory map: core 0 program from 0x00100000 (< 0x10000000), core 1 program 0x10000000..0x1EFFFFFF,
 * mailbox 0x1F000000..0x1F0FFFFF (scripts/build_app.py DUAL=1 patches both linker scripts).
 * Protocol: core 0 clears `magic` at start; core 1 (started ~3 s later by run_board.tcl) initialises, sets
 * ack = seq and magic = DUAL_READY. Per request core 0 writes the payload, cmd, lo, hi, then seq + 1 and SEV;
 * core 1 (WFE loop) does the work, writes the answer, then ack = seq and SEV. Core 1 never prints. */
#ifndef DUAL_SHARED_H
#define DUAL_SHARED_H
#include "xil_types.h"
#include "params.h"
#include "types.h"
#include "knn_split.h"
#if DT >= 3
#include "knn_fx.h"
#endif

#define DUAL_BASE  0x1F000000U
#define DUAL_READY 0xC0DE0A11U
enum { DUAL_CMD_STREAM = 1, DUAL_CMD_BATCH = 2 };

typedef struct {
    u32 magic, seq, ack, cmd, lo, hi;
    u32 core1_init_ticks;                    /* core 1: global-timer ticks of its init (information only) */
#if DT >= 3
    fx_t q[NUM_FEATURES];                    /* STREAM: the converted query            */
    FxTop3 res;                              /* STREAM: top-3 of training points [lo, hi) */
#else
    DATA_TYPE q[NUM_FEATURES];               /* STREAM: the normalised query           */
    Top3f res;
#endif
    u32 classes[NUM_NEW_POINTS];             /* BATCH: classes of test points [lo, hi) */
} DualMailbox;

#define DUAL_MB ((volatile DualMailbox *) DUAL_BASE)
#define DUAL_DMB() __asm__ volatile ("dmb" ::: "memory")
#define DUAL_DSB() __asm__ volatile ("dsb" ::: "memory")
#define DUAL_SEV() __asm__ volatile ("sev" ::: "memory")
#define DUAL_WFE() __asm__ volatile ("wfe" ::: "memory")
#endif
