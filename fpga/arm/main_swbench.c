/**
 *  main_swbench.c - ARM-only timing of the kNN code on one Cortex-A9 core (no FPGA): float and, in DT=3/4 builds,
 *  the fixed-point code, under the compiler flags of the build. Used for the ARM flag study and for the
 *  fixed-point formats that have no kernel (fx16 mode 1, fx32). Streaming, as main_arm.c "SW": each query is
 *  copied, normalised (and converted) and classified against the whole training set.
 *
 *  Build: build_app.py SWBENCH=1 [OPT=-O2] [CFLAGS="..."] [EXTRA_CFLAGS="..."] [EXTRA_LDFLAGS="..."]
 *         EXTRA_DEFS="DT=4 FX_FRAC=13 [FX_MODE=1] [N_REP=2] [KNN_L2PF=0x70000007]"
 *  KNN_L2PF: value written to the L2 cache controller's prefetch control register (PL310 0xF60: bit 30 double
 *            linefill, 29/28 instruction/data prefetch, 4:0 prefetch offset), with the L2 disabled meanwhile.
 *  KNN_BLK=B (+ KNN_VBYTES=16): the float variant uses the blocked training set of knn_blk.h (NEON lanes over training
 *            points, streaming); with KNN_PCA (DT=2 builds) also PCA block pruning [KNN_BLK_SORT, KNN_PCA_F32]; KNN_QB=B: an extra "float_qb" variant, B queries per pass (batch, knn_classify_block_3)
 *  K=5 / K=20 (EXTRA_DEFS "K=5"): the general-K paths (knn_classifyinstance, fx_classify; KNN_BLK/KNN_PCA/KNN_EA
 *            with KNN_FUSED_K=1 or KNN_BLK), CP1 checksums 10641461564600838663 / 1656841244236313934 (WISDM)
 *  Output: one "RESULTSW name=<variant> us=<median> best_us=<min> correct=<n> checksum=<hex>" line per variant,
 *          then "RESULT swbench done".
 */
#include <stdio.h>
#include "xil_printf.h"
#include "xil_types.h"
#include "xil_io.h"
#include "xil_cache.h"
#include "xparameters.h"
#if __has_include("xiltimer.h")
#include "xiltimer.h"                /* SDT BSP (Vitis 2023.2+): XTime_GetTime, COUNTS_PER_SECOND */
#else
#include "xtime_l.h"                 /* classic BSP */
#endif
#include "params.h"
#include "types.h"
#include "features.h"
#include "knn.h"
#if DT >= 3
#include "knn_fx.h"
#endif

#ifndef N_REP
#define N_REP 2
#endif
#define TIMER_HZ ((u64) (COUNTS_PER_SECOND))
#define L2CC_PREFETCH_CTRL 0xF8F02F60U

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
#if DT >= 3
static FxPoint fx_train[NUM_KNOWN_POINTS];
#endif
static u32 cls[NUM_NEW_POINTS];
#if defined(KNN_BLK) && KNN_BLK
#define KNN_BLK_NAME "float_blk"
#else
#define KNN_BLK_NAME "float"
#endif

#define A9_GTIMER_CTRL 0xF8F00208U  /* stopped after a JTAG system reset: enable it (see main_arm.c) */
static void start_global_timer(void) { Xil_Out32(A9_GTIMER_CTRL, Xil_In32(A9_GTIMER_CTRL) | 0x1U); }
static u64 ticks_to_us(XTime t) { return ((u64) t * 1000000ULL) / TIMER_HZ; }
static u64 checksum(const u32 *c, int n) {                       /* FNV-1a, as in main.c of the project */
    u64 h = 1469598103934665603ULL;
    for (int i = 0; i < n; i++) h = (h ^ (unsigned char) c[i]) * 1099511628211ULL;
    return h;
}
static int hits(const u32 *c, int n) { int h = 0; for (int i = 0; i < n; i++) h += c[i] == (u32) new_points[i].classification_id; return h; }

static void pass_float(void) {
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if K == 3
        cls[i] = (u32) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (u32) knn_classifyinstance(&np, K, NUM_CLASSES, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
}
#if defined(KNN_QB) && KNN_QB
#if K != 3
#error "KNN_QB in the SW bench is K=3 only (knn_classify_block_3)"
#endif
static void pass_float_qb(void) {                                  /* batch variant: KNN_QB queries per pass */
    static Point blk[KNN_QB];
    static CLASS_ID_TYPE out[KNN_QB];
    for (int i0 = 0; i0 < NUM_NEW_POINTS; i0 += KNN_QB) {
        const int nb = NUM_NEW_POINTS - i0 < KNN_QB ? NUM_NEW_POINTS - i0 : KNN_QB;
        for (int b = 0; b < nb; b++) { blk[b] = new_points[i0 + b]; minmax_normalize_point(feat_min, feat_max, &blk[b], NUM_FEATURES); }
        knn_classify_block_3(blk, nb, known_points, NUM_KNOWN_POINTS, NUM_FEATURES, out);
        for (int b = 0; b < nb; b++) cls[i0 + b] = (u32) out[b];
    }
}
#endif
#if DT >= 3
static void pass_fixed(void) {
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        fx_t q[NUM_FEATURES];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        fx_convert(np.features, q, NUM_FEATURES);
#if K == 3
        cls[i] = (u32) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (u32) fx_classify(q, K, NUM_CLASSES, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
}
#endif

static void bench(const char *name, void (*pass)(void)) {
    XTime t[N_REP], t0, t1;
    for (int r = 0; r < N_REP; r++) { XTime_GetTime(&t0); pass(); XTime_GetTime(&t1); t[r] = t1 - t0; }
    for (int a = 1; a < N_REP; a++) for (int b = a; b > 0 && t[b] < t[b - 1]; b--) { XTime x = t[b]; t[b] = t[b - 1]; t[b - 1] = x; }
    XTime med = (N_REP % 2) ? t[N_REP / 2] : (t[N_REP / 2 - 1] + t[N_REP / 2]) / 2;
    u64 h = checksum(cls, NUM_NEW_POINTS);
    xil_printf("RESULTSW name=%s us=%u best_us=%u correct=%d checksum=%08x%08x\r\n", name, (u32) ticks_to_us(med),
               (u32) ticks_to_us(t[0]), hits(cls, NUM_NEW_POINTS), (u32) (h >> 32), (u32) h);
}

int main(void) {
    u32 actlr;
    xil_printf("\r\n==== kNN SW bench (one A9 core, no FPGA) ====\r\n");
    start_global_timer();
    xil_printf("compiler: gcc %s, K=%d\r\n", __VERSION__, K);
    xil_printf("flags:%s%s%s, passes per variant: %d\r\n",
#ifdef __OPTIMIZE__
               " optimised",
#else
               " NOT optimised",
#endif
#ifdef __ARM_NEON
               " NEON",
#else
               " no-NEON",
#endif
#ifdef __FAST_MATH__
               " fast-math",
#else
               " no-fast-math",
#endif
               N_REP);
#ifdef KNN_L2PF
    Xil_L2CacheDisable();
    Xil_Out32(L2CC_PREFETCH_CTRL, (u32) (KNN_L2PF));
    Xil_L2CacheEnable();
#endif
    __asm__ volatile ("mrc p15, 0, %0, c1, c0, 1" : "=r"(actlr));
    xil_printf("ACTLR=0x%08x (bit2 L1 D prefetch, bit1 L2 prefetch hint)  L2 prefetch ctrl=0x%08x  L2 aux ctrl=0x%08x\r\n",
               actlr, Xil_In32(L2CC_PREFETCH_CTRL), Xil_In32(0xF8F02104U));
#if DT >= 3
    if (fx_init() < 0) { xil_printf("ERROR: fx_init\r\n"); return 1; }
    fx_convert_train(known_points, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
    xil_printf("fixed point: W=%d F=%d mode %d\r\n", FX_W, fx_frac, FX_MODE);
#endif
#if defined(KNN_PCA) && KNN_PCA && DT <= 2
    {   /* principal components of the training set (double, once); the blocked layout below copies the projections */
        XTime p0, p1;
        XTime_GetTime(&p0);
        const double ev = knn_pca_prepare(known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
        XTime_GetTime(&p1);
        xil_printf("PCA: bounds over %d then %d components (%u.%u%% of the variance), prepare %u ms\r\n", KNN_PCA,
                   KNN_PCA2, (u32) (ev * 100.0), (u32) (ev * 1000.0) % 10, (u32) ((p1 - p0) * 1000ULL / TIMER_HZ));
    }
#endif
#if defined(KNN_BLK) && KNN_BLK
    xil_printf("blocked training set: B=%d, %d-byte vectors, %u bytes\r\n", KNN_BLK, KNN_VBYTES,
               (u32) knn_blk_prepare(known_points, NUM_KNOWN_POINTS, NUM_FEATURES));
#endif
    pass_float();                                                          /* warm-up, untimed */
    bench(KNN_BLK_NAME, pass_float);
#if defined(KNN_QB) && KNN_QB
    pass_float_qb();
    bench("float_qb", pass_float_qb);
#endif
#if DT >= 3
    pass_fixed();
    bench("fixed", pass_fixed);
#endif
    xil_printf("RESULT swbench done\r\n");
    return 0;
}
