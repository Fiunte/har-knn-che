/**
 *  main_core1.c - program of the second Cortex-A9 core (CPU1) for the two-core ARM runs of main_arm.c
 *  (-DKNN_DUAL=1). Bare-metal AMP: its own standalone domain built with -DUSE_AMP=1 (so its boot code does
 *  not touch the shared L2 cache, the SCU or the global timer of core 0) and linked at 0x10000000.
 *  It embeds the same data as core 0 and waits for requests in the mailbox (dual_shared.h):
 *    STREAM: top-3 of the query against training points [lo, hi)  (core 0 scans [0, lo) at the same time)
 *    BATCH : classes of test points [lo, hi), each normalised and classified like the SW loop of core 0
 *  Same defines as the core 0 program (K=3, DT, FX_*, USE_SQRT, ...). Never prints (the UART is core 0's).
 */
#include "xil_types.h"
#include "xil_mmu.h"
#if __has_include("xiltimer.h")
#include "xiltimer.h"                /* SDT BSP (Vitis 2023.2+): XTime_GetTime */
#else
#include "xtime_l.h"                 /* classic BSP */
#endif
#include "params.h"
#include "types.h"
#include "features.h"
#include "knn.h"
#include "knn_split.h"
#include "dual_shared.h"
#include "dual_worker.h"
#if DT >= 3
#include "knn_fx.h"
static FxPoint fx_train[NUM_KNOWN_POINTS];
#endif

static Point known_points[NUM_KNOWN_POINTS] = {
#include "train1_norm.dat"
};
static Point new_points[NUM_NEW_POINTS] = {
#include "test1_notnorm.dat"
};
static DATA_TYPE feat_min[NUM_FEATURES] = {
#include "min.dat"
};
static DATA_TYPE feat_max[NUM_FEATURES] = {
#include "max.dat"
};

int main(void) {
    XTime t0, t1;
    Xil_SetTlbAttributes(DUAL_BASE, NORM_NONCACHE);           /* same attributes as core 0 */
    XTime_GetTime(&t0);
#if DT >= 3
    if (fx_init() < 0) for (;;) { }                            /* FX_FRAC is a compile-time define here */
    fx_convert_train(known_points, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    XTime_GetTime(&t1);
    static const DualData dd = { known_points, new_points, feat_min, feat_max
#if DT >= 3
                                 , fx_train
#endif
    };
    dual_worker_loop(&dd, (u32) (t1 - t0));                    /* never returns */
    return 0;
}
