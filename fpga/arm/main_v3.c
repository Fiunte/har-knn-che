/**
 *  main_v3.c - bare-metal ARM app for the knn_v3 kernel (CP3 ideas C2-C4, see fpga/hls/knn_v3_hls.h).
 *
 *  Build: KERNEL=v3 HW_SUFFIX=<_tag> build_app.py with EXTRA_DEFS="KNN_TW=<10|16> KNN_NQ=<n> KNN_PORTS=<1|2>"
 *         (the same values as the HLS build; build_app adds DT=4 FX_FRAC=13 USE_SQRT=0 and, for KNN_TW=10,
 *          FX_DEC=1 FX_DECS=4: the ARM reference is then the decimal fixed-point code of knn_fx.c)
 *  Runs (WISDM, 3163 queries, K=3):
 *    SW        : the fixed-point code on one A9 core (reference of the kernel; streaming)
 *    HW-batch  : normalise + convert + pack every query, one start (N_REP_HW times; kernel time = start .. results)
 *    HW-group  : streaming in groups of KNN_NQ queries (normalise + pack the group, flush, start, wait, read)
 *    HW-single : streaming, one query per start (the latency of one query)
 *  KNN_V3_OVERLAP=1 (CP3): HW-batch in KNN_V3_CHUNKS chunks (multiples of KNN_NQ queries) and HW-group, both
 *    double-buffered: the ARM packs chunk c+1 while the kernel runs chunk c, so only the first chunk's preparation
 *    is exposed (batch "prep" = that chunk; "kernel" = the rest). HW-single unchanged.
 *  KNN_FAST_CVT=1 (knn_fx.c): the query conversion with vcvtr instead of newlib's software rint() (same integers).
 *  Output: "RESULTV3 ..." with every time and the bad counts, then the final "RESULT ..." line (run_board.sh).
 */
#include <stdio.h>
#include <string.h>
#include "xil_printf.h"
#include "xil_types.h"
#include "xil_io.h"
#include "xil_cache.h"
#include "xparameters.h"
#include "xstatus.h"
#if __has_include("xiltimer.h")
#include "xiltimer.h"
#else
#include "xtime_l.h"
#endif
#include "xknn_v3.h"
#include "params.h"
#include "types.h"
#include "utils.h"
#include "features.h"
#include "knn.h"
#include "knn_fx.h"

#ifndef FX_DEC
#define FX_DEC 0
#endif
#ifndef FX_DECS
#define FX_DECS 4
#endif
#ifndef KNN_TW
#define KNN_TW 10
#endif
#ifndef KNN_NQ
#define KNN_NQ 1
#endif
#ifndef KNN_PORTS
#define KNN_PORTS 1
#endif
#if DT != 4 || FX_MODE != 0
#error "knn_v3 is the 16-bit mode 0 kernel: build with DT=4 FX_MODE=0"
#endif
#if KNN_TW == 10 && !FX_DEC
#error "KNN_TW=10 needs the decimal fixed-point code (FX_DEC=1)"
#endif
#if KNN_TW == 16 && (FX_DEC || FX_FRAC != 13)
#error "KNN_TW=16 is Q3.13 (FX_FRAC=13, no FX_DEC)"
#endif
#if K != 3
#error "K=3 only"
#endif

#define KNN_D     NUM_FEATURES
#define KNN_TL    (64 / KNN_TW)
#define KNN_TWPR  ((KNN_D + 1 + KNN_TL - 1) / KNN_TL)
#define KNN_QWPJ  ((KNN_TL * 16 + 63) / 64)
#define KNN_QWPR  (KNN_TWPR * KNN_QWPJ)
#define KNN_V3_NA(n) (((n) + 1) / 2)

#ifndef N_REP_HW
#define N_REP_HW 5
#endif
#define HW_TIMEOUT_S 60
#define ALIGNED(n) __attribute__((aligned(n)))
#define ROUNDUP(x, m) ((((x) + (m) - 1) / (m)) * (m))

#if defined(XPAR_XKNN_V3_0_BASEADDR)
#define KNN_BASEADDR XPAR_XKNN_V3_0_BASEADDR
#elif defined(XPAR_KNN_V3_0_BASEADDR)
#define KNN_BASEADDR XPAR_KNN_V3_0_BASEADDR
#else
#error "base address of knn_v3 not found in xparameters.h"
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

static u64 train_hw[NUM_KNOWN_POINTS * KNN_TWPR]          ALIGNED(64);
static u64 query_hw[NUM_NEW_POINTS * KNN_QWPR]            ALIGNED(64);
static volatile u32 classes_hw[ROUNDUP(NUM_NEW_POINTS, 16)] ALIGNED(64);
static volatile u32 class_slot[ROUNDUP(KNN_NQ, 16)]       ALIGNED(64);   /* results of one group / one query */
static FxPoint fx_train[NUM_KNOWN_POINTS];
static u32 cls_sw[NUM_NEW_POINTS], cls_hb[NUM_NEW_POINTS], cls_hg[NUM_NEW_POINTS], cls_h1[NUM_NEW_POINTS];
static XKnn_v3 knn_ip;

#define A9_GTIMER_CTRL 0xF8F00208U
static void start_global_timer(void) { Xil_Out32(A9_GTIMER_CTRL, Xil_In32(A9_GTIMER_CTRL) | 0x1U); }
#define TIMER_HZ ((u64) (COUNTS_PER_SECOND))                  /* see main_arm.c: the BSP macro lacks parentheses */
static u32 us(XTime t) { return (u32) (((u64) t * 1000000ULL) / TIMER_HZ); }
static u64 checksum(const u32 *c, int n) {
    u64 h = 1469598103934665603ULL;
    for (int i = 0; i < n; i++) h = (h ^ (u8) c[i]) * 1099511628211ULL;
    return h;
}
static int hits(const u32 *c) {
    int ok = 0;
    for (int i = 0; i < NUM_NEW_POINTS; i++) ok += c[i] == (u32) new_points[i].classification_id;
    return ok;
}
static int diffs(const u32 *a, const u32 *b) {
    int d = 0;
    for (int i = 0; i < NUM_NEW_POINTS; i++) d += a[i] != b[i];
    return d;
}

/* ---- layouts (knn_v3_hls.h) ---------------------------------------------------------------------- */
static void pack_train(void) {
    for (int r = 0; r < NUM_KNOWN_POINTS; r++) {
        u64 *w = &train_hw[(size_t) r * KNN_TWPR];
        for (int s = 0; s < KNN_TWPR * KNN_TL; s++) {
            u64 v = 0;
#if KNN_TW == 16
            if (s < KNN_D) v = (u16) fx_train[r].f[s];
#else
            if (s < KNN_D) v = (u64) (fx_train[r].f[s] >> FX_DECS);      /* k = 0..1000 */
#endif
            else if (s == KNN_D) v = (u64) fx_train[r].c;
            w[s / KNN_TL] |= (v & ((1ULL << KNN_TW) - 1)) << (KNN_TW * (s % KNN_TL));
        }
    }
}
static void pack_query(u64 *w, const Point *p) {
    Point np = *p;
    fx_t q[NUM_FEATURES];
    minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
    fx_convert(np.features, q, NUM_FEATURES);
    for (int j = 0; j < KNN_QWPR; j++) w[j] = 0;
    for (int s = 0; s < KNN_D; s++) {
        const int j = s / KNN_TL, l = s % KNN_TL;
        w[j * KNN_QWPJ + l / 4] |= (u64) (u16) q[s] << (16 * (l % 4));
    }
}

/* ---- IP control ------------------------------------------------------------------------------------ */
#ifndef KNN_V3_OVERLAP
#define KNN_V3_OVERLAP 0
#endif
#ifndef KNN_V3_CHUNKS
#define KNN_V3_CHUNKS 8
#endif
#if KNN_V3_OVERLAP
static void start_kernel(const u64 *queries, volatile u32 *classes, int nq) {
    XKnn_v3_Set_queries(&knn_ip, (u32) (UINTPTR) queries);
    XKnn_v3_Set_classes(&knn_ip, (u32) (UINTPTR) classes);
    XKnn_v3_Set_num_queries(&knn_ip, (u32) nq);
    XKnn_v3_Start(&knn_ip);
}
static int wait_kernel(void) {
    XTime t0, t;
    XTime_GetTime(&t0);
    while (!XKnn_v3_IsDone(&knn_ip)) {
        XTime_GetTime(&t);
        if ((t - t0) > (XTime) HW_TIMEOUT_S * TIMER_HZ) return XST_FAILURE;
    }
    return XST_SUCCESS;
}
#endif
static int run_kernel(const u64 *queries, volatile u32 *classes, int nq) {
    XTime t0, t;
    XKnn_v3_Set_queries(&knn_ip, (u32) (UINTPTR) queries);
    XKnn_v3_Set_classes(&knn_ip, (u32) (UINTPTR) classes);
    XKnn_v3_Set_num_queries(&knn_ip, (u32) nq);
    XKnn_v3_Start(&knn_ip);
    XTime_GetTime(&t0);
    while (!XKnn_v3_IsDone(&knn_ip)) {
        XTime_GetTime(&t);
        if ((t - t0) > (XTime) HW_TIMEOUT_S * TIMER_HZ) return XST_FAILURE;
    }
    return XST_SUCCESS;
}

static XTime run_sw(void) {
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        fx_t q[NUM_FEATURES];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        fx_convert(np.features, q, NUM_FEATURES);
        cls_sw[i] = (u32) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
    }
    XTime_GetTime(&t1);
    return t1 - t0;
}

#if KNN_V3_OVERLAP
static void pack_range(int lo, int hi) {
    for (int i = lo; i < hi; i++) pack_query(&query_hw[(size_t) i * KNN_QWPR], &new_points[i]);
    Xil_DCacheFlushRange((UINTPTR) &query_hw[(size_t) lo * KNN_QWPR], (u32) ((hi - lo) * KNN_QWPR * sizeof(u64)));
}
/* chunks of c queries (a multiple of KNN_NQ): the kernel runs chunk k while the ARM packs chunk k+1. Every chunk
   starts at a multiple of KNN_NQ, so the kernel sees the same query groups as in one start. */
static int run_overlap(int c, u32 *cls, XTime *t_first, XTime *t_rest) {
    XTime t0, t1, t2;
    XTime_GetTime(&t0);
    int lo = 0, hi = c < NUM_NEW_POINTS ? c : NUM_NEW_POINTS;
    pack_range(lo, hi);
    XTime_GetTime(&t1);
    while (lo < NUM_NEW_POINTS) {
        start_kernel(&query_hw[(size_t) lo * KNN_QWPR], &classes_hw[lo], hi - lo);
        const int nhi = hi + c < NUM_NEW_POINTS ? hi + c : NUM_NEW_POINTS;
        if (hi < NUM_NEW_POINTS) pack_range(hi, nhi);
        if (wait_kernel() != XST_SUCCESS) return XST_FAILURE;
        lo = hi; hi = nhi;
    }
    Xil_DCacheInvalidateRange((UINTPTR) classes_hw, sizeof(classes_hw));
    for (int i = 0; i < NUM_NEW_POINTS; i++) cls[i] = classes_hw[i];
    XTime_GetTime(&t2);
    *t_first = t1 - t0; *t_rest = t2 - t1;
    return XST_SUCCESS;
}
#define V3_CHUNK ((((NUM_NEW_POINTS + KNN_V3_CHUNKS - 1) / KNN_V3_CHUNKS) + KNN_NQ - 1) / KNN_NQ * KNN_NQ)
static int run_batch(XTime *t_prep, XTime *t_kernel) { return run_overlap(V3_CHUNK, cls_hb, t_prep, t_kernel); }
#else
static int run_batch(XTime *t_prep, XTime *t_kernel) {
    XTime t0, t1, t2;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) pack_query(&query_hw[(size_t) i * KNN_QWPR], &new_points[i]);
    Xil_DCacheFlushRange((UINTPTR) query_hw, sizeof(query_hw));
    XTime_GetTime(&t1);
    if (run_kernel(query_hw, classes_hw, NUM_NEW_POINTS) != XST_SUCCESS) return XST_FAILURE;
    Xil_DCacheInvalidateRange((UINTPTR) classes_hw, sizeof(classes_hw));
    for (int i = 0; i < NUM_NEW_POINTS; i++) cls_hb[i] = classes_hw[i];
    XTime_GetTime(&t2);
    *t_prep = t1 - t0; *t_kernel = t2 - t1;
    return XST_SUCCESS;
}
#endif

/* streaming in groups of g queries (g = KNN_NQ: HW-group, g = 1: HW-single) */
static int run_groups(int g, u32 *cls, XTime *elapsed) {
    XTime t0, t1;
#if KNN_V3_OVERLAP
    if (g == KNN_NQ && g > 1) {                    /* double-buffered groups (HW-single keeps the plain loop) */
        XTime a, b;
        const int r = run_overlap(g, cls, &a, &b);
        *elapsed = a + b;
        return r;
    }
#endif
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i += g) {
        const int nq = NUM_NEW_POINTS - i < g ? NUM_NEW_POINTS - i : g;
        u64 *qw = &query_hw[(size_t) i * KNN_QWPR];
        for (int k = 0; k < nq; k++) pack_query(&qw[(size_t) k * KNN_QWPR], &new_points[i + k]);
        Xil_DCacheFlushRange((UINTPTR) qw, (u32) (nq * KNN_QWPR * sizeof(u64)));
        if (run_kernel(qw, class_slot, nq) != XST_SUCCESS) return XST_FAILURE;
        Xil_DCacheInvalidateRange((UINTPTR) class_slot, sizeof(class_slot));
        for (int k = 0; k < nq; k++) cls[i + k] = class_slot[k];
    }
    XTime_GetTime(&t1);
    *elapsed = t1 - t0;
    return XST_SUCCESS;
}

#define HEX64(x) (u32) ((x) >> 32), (u32) (x)

int main(void) {
    XTime tsw, tp, tk, tg, t1, best_k = 0, best_tot = 0;
    start_global_timer();
    xil_printf("\r\n=== knn_v3: TW=%d NQ=%d PORTS=%d, %d training words/row, %d query words/row, %s ===\r\n",
               KNN_TW, KNN_NQ, KNN_PORTS, KNN_TWPR, KNN_QWPR, FX_DEC ? "decimal rows (FX_DEC)" : "Q3.13 rows");
    xil_printf("host: overlap %d (%d chunks), fast conversion %d\r\n", KNN_V3_OVERLAP, KNN_V3_CHUNKS,
#ifdef KNN_FAST_CVT
               KNN_FAST_CVT);
#else
               0);
#endif
    if (fx_init() < 0) { xil_printf("ERROR fx_init\r\n"); return 1; }
    if (XKnn_v3_Initialize(&knn_ip, KNN_BASEADDR) != XST_SUCCESS) { xil_printf("ERROR XKnn_v3_Initialize\r\n"); return 1; }
    XKnn_v3_DisableAutoRestart(&knn_ip);

    fx_convert_train(known_points, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
    pack_train();
    Xil_DCacheFlushRange((UINTPTR) train_hw, sizeof(train_hw));
    XKnn_v3_Set_train(&knn_ip, (u32) (UINTPTR) train_hw);
#if KNN_PORTS == 2
    XKnn_v3_Set_train_b(&knn_ip, (u32) (UINTPTR) &train_hw[(size_t) KNN_V3_NA(NUM_KNOWN_POINTS) * KNN_TWPR]);
#endif
    XKnn_v3_Set_num_train(&knn_ip, NUM_KNOWN_POINTS);
    xil_printf("conversion saturations: %u\r\n", (u32) fx_sat_conv);
    {   /* preparation alone (normalise + convert + pack + flush every query), for the report */
        XTime p0, p1;
        XTime_GetTime(&p0);
        for (int i = 0; i < NUM_NEW_POINTS; i++) pack_query(&query_hw[(size_t) i * KNN_QWPR], &new_points[i]);
        Xil_DCacheFlushRange((UINTPTR) query_hw, sizeof(query_hw));
        XTime_GetTime(&p1);
        xil_printf("PREP prep_us=%u\r\n", us(p1 - p0));
    }

    xil_printf("[1] SW fixed point, one A9 core ...\r\n");
    tsw = run_sw();
    xil_printf("    %u us, correct %d, checksum %08x%08x\r\n", us(tsw), hits(cls_sw), HEX64(checksum(cls_sw, NUM_NEW_POINTS)));

    xil_printf("[2] HW-batch x%d ...\r\n", N_REP_HW);
    for (int r = 0; r < N_REP_HW; r++) {
        if (run_batch(&tp, &tk) != XST_SUCCESS) { xil_printf("ERROR HW-batch timeout\r\n"); return 1; }
        xil_printf("    rep %d: prep %u us, kernel %u us, bad %d\r\n", r, us(tp), us(tk), diffs(cls_hb, cls_sw));
        if (!best_k || tk < best_k) best_k = tk;
        if (!best_tot || tp + tk < best_tot) best_tot = tp + tk;
    }
    xil_printf("[3] HW-group (%d queries per start) ...\r\n", KNN_NQ);
    if (run_groups(KNN_NQ, cls_hg, &tg) != XST_SUCCESS) { xil_printf("ERROR HW-group timeout\r\n"); return 1; }
    xil_printf("[4] HW-single (1 query per start) ...\r\n");
    if (run_groups(1, cls_h1, &t1) != XST_SUCCESS) { xil_printf("ERROR HW-single timeout\r\n"); return 1; }

    xil_printf("  checksum SW        = %08x%08x\r\n", HEX64(checksum(cls_sw, NUM_NEW_POINTS)));
    xil_printf("  checksum HW-batch  = %08x%08x\r\n", HEX64(checksum(cls_hb, NUM_NEW_POINTS)));
    xil_printf("  checksum HW-group  = %08x%08x\r\n", HEX64(checksum(cls_hg, NUM_NEW_POINTS)));
    xil_printf("  checksum HW-single = %08x%08x\r\n", HEX64(checksum(cls_h1, NUM_NEW_POINTS)));
    xil_printf("RESULTV3 TW=%d NQ=%d PORTS=%d sw_us=%u batch_total_us=%u batch_kernel_us=%u group_us=%u single_us=%u "
               "correct=%d bad_batch=%d bad_group=%d bad_single=%d\r\n",
               KNN_TW, KNN_NQ, KNN_PORTS, us(tsw), us(best_tot), us(best_k), us(tg), us(t1), hits(cls_hb),
               diffs(cls_hb, cls_sw), diffs(cls_hg, cls_sw), diffs(cls_h1, cls_sw));
    xil_printf("RESULT sw_us=%u hw_stream_us=%u hw_batch_total_us=%u hw_batch_kernel_us=%u bad_stream=%d bad_batch=%d\r\n",
               us(tsw), us(tg), us(best_tot), us(best_k), diffs(cls_hg, cls_sw), diffs(cls_hb, cls_sw));
    return 0;
}
