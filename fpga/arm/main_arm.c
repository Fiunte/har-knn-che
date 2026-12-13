/**
 *  main.c - bare-metal application for the Cortex-A9 of the ZedBoard (Vitis 2025.1, standalone BSP)
 *
 *  kNN HAR (K=3, float): ARM-only baseline versus ARM + knn_v1 accelerator in the FPGA.
 *
 *  What it does
 *    1. SW  : classifies the whole test set on the ARM with the project code (knn.c), streaming
 *             (each query is min-max normalised and classified one after the other), N_REP_SW passes.
 *    2. HW  : packs the training set once in the DDR layout of the kernel, writes its address (and the
 *             addresses of the query and result buffers) in the s_axilite registers of the IP and runs
 *             the kernel in two ways:
 *               HW-stream : one start per query (same streaming semantics as the SW version),
 *               HW-batch  : one start for all the queries.
 *             Before the FPGA reads a buffer, the buffer is written back with Xil_DCacheFlushRange();
 *             before the ARM reads a result written by the FPGA, the range is invalidated.
 *    3. Compares the classes (count + FNV-1a checksum, same hash as the PC main.c) and prints the times
 *       and the speedups. All time is measured with the A9 global timer (XTime_GetTime).
 *
 *  Build settings of the Vitis application component (apply to main.c AND knn.c / utils.c)
 *    C flags     : -O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math
 *                  (NEON only vectorises float loops with -ffast-math / -funsafe-math-optimizations;
 *                   if the link complains about the FPU/ABI, rebuild the platform BSP with the same options)
 *    Defines     : -DK=3 -DDT=2 -DSPECIALIZED=1 -DSCENARIO_FEATURES=1 -DNUM_FEATURES=43 -DREAD=2 -DDIMEM=0
 *                  -DSTREAMING=1 [-DUSE_SQRT=0]  and, optionally, the CP1 serial variants
 *                  [-DKNN_FUSED_SERIAL=1 -DFIXED_NF -DKNN_ROWS2=1] to run the best serial ARM code
 *    Sources     : main.c (this file, replaces the project's main.c), knn.c, utils.c, features.c (+ the headers
 *                  params.h, types.h, utils.h, features.h, knn.h and the data files train1_norm.dat,
 *                  test1_notnorm.dat, min.dat, max.dat of the project); do NOT add timer.c / io.c
 *    Link flags  : -Wl,--defsym=_STACK_SIZE=0x100000 (the baseline get_3_NN keeps a 59 KB array on the stack;
 *                  the default bare-metal stack is 8 KB). Scripted build: fpga/scripts/build_app.py
 *    Do not add -fopenmp (the ARM baseline is the serial path of knn.c).
 *    Drivers     : xknn_v1.h / xknn_v1.c are generated from the knn_v1 IP by the platform (BSP).
 *                  Build with -DKNN_KERNEL_V0=1 to drive knn_v0 instead (same DDR layout and registers).
 *    CP3         : -DKNN_KERNEL_V2=1 -DDT=4 -DFX_FRAC=<F> [-DFX_MODE=<0|1>] drives knn_v2 (16-bit fixed point,
 *                  fpga/hls/knn_fx_hls.h) and adds knn_fx.c to the sources. Then "SW" is the fixed-point ARM
 *                  code (the reference of the kernel), and an extra pass times the float ARM code (SW-float).
 *    Two cores   : -DKNN_DUAL=1 adds two-core ARM runs (bare-metal AMP, CPU1 runs main_core1.c, mailbox in
 *                  dual_shared.h; scripts/build_app.py DUAL=1, scripts/run_board.sh with CORE1_APP=...):
 *                    SW-2core-stream: per query, each core scans half of the training set, core 0 merges
 *                                     the two top-3 lists (streaming semantics, like CP1's OpenMP);
 *                    SW-2core-batch : each core classifies half of the test set.
 *                  Both use the same arithmetic as "SW" (float, or fixed point in v2 builds) and must give
 *                  the same classes.
 *                  -DKNN_DUAL=2 runs the same requests without a second program: CPU0 starts CPU1 on a
 *                  function of this program (smp_wake.c; no CPU1 domain, no USE_AMP, no CORE1_APP). Add
 *                  dual_worker.c, smp_wake.c and knn_split.c to the sources (build_app.py DUAL=2).
 *    Terminal    : 115200 baud.
 *
 *  Needs the PL clock of the block design to be the one used in the HLS (10 ns) and the HP port(s)
 *  enabled in the PS7.
 */
#include <stdio.h>
#include <string.h>

#include "xil_types.h"
#include "xil_printf.h"
#include "xil_cache.h"
#include "xil_io.h"
#include "xparameters.h"
#include "xstatus.h"
#if __has_include("xiltimer.h")
#include "xiltimer.h"                /* SDT BSP (Vitis 2023.2+): XTime_GetTime, COUNTS_PER_SECOND = CPU clock / 2 */
#else
#include "xtime_l.h"                 /* classic BSP */
#endif
#ifndef KNN_KERNEL_V0
#define KNN_KERNEL_V0 0              /* 0: knn_v1 (optimised), 1: knn_v0 (naive); same DDR layout and registers */
#endif
#ifndef KNN_KERNEL_V2
#define KNN_KERNEL_V2 0              /* 1: knn_v2, fixed point (CP3) */
#endif
#if KNN_KERNEL_V2
#include "xknn_v2.h"                 /* generated driver of the knn_v2 IP */
typedef XKnn_v2 KnnIp;
#define KNN_FN(f) XKnn_v2_##f
#define KNN_NAME "knn_v2 (fixed point)"
#elif KNN_KERNEL_V0
#include "xknn_v0.h"                 /* generated driver of the knn_v0 IP */
typedef XKnn_v0 KnnIp;
#define KNN_FN(f) XKnn_v0_##f
#define KNN_NAME "knn_v0 (naive)"
#else
#include "xknn_v1.h"                 /* generated driver of the knn_v1 IP */
typedef XKnn_v1 KnnIp;
#define KNN_FN(f) XKnn_v1_##f
#define KNN_NAME "knn_v1 (optimised)"
#endif

#include "params.h"
#include "types.h"
#include "utils.h"
#include "features.h"                /* minmax_normalize_point() */
#include "knn.h"
#if KNN_KERNEL_V2
#include "knn_fx.h"                  /* fixed-point ARM code (har-knn knn_fx.c): SW reference of knn_v2 */
#endif
#ifndef KNN_DUAL
#define KNN_DUAL 0                   /* 1: also run the classification on both A9 cores (main_core1.c on CPU1) */
#endif
#if KNN_DUAL
#include "xil_mmu.h"
#include "knn_split.h"
#include "dual_shared.h"
#endif
#if KNN_DUAL == 2
#include "dual_worker.h"
#include "smp_wake.h"
#endif

/* ---- configuration ----------------------------------------------------------------------------- */
#if K != 3
#error "knn_v1 implements K = 3 only (build with -DK=3)"
#endif
#if KNN_KERNEL_V2 && DT != 4 && DT != 3
#error "knn_v2 needs the fixed-point build of the project code (-DDT=4 for 16 bit, -DDT=3 for 32 bit)"
#elif !KNN_KERNEL_V2 && DT != 2
#error "knn_v0/knn_v1 work on float (build with -DDT=2)"
#endif
#if SPECIALIZED != 1
#error "the K = 3 specialised functions are needed (build with -DSPECIALIZED=1)"
#endif

#if KNN_KERNEL_V2
typedef fx_t slot_t;                 /* one W-bit slot of a row; 64/W slots per 64-bit word (knn_fx_hls.h) */
#define KNN_VEC   (64 / FX_W)
#else
typedef float slot_t;
#ifndef KNN_VEC
#define KNN_VEC 2                    /* floats per memory word of the kernel: MUST match knn_hls.h */
#endif
#endif
#define KNN_D     (NUM_FEATURES)
#define KNN_DROW  ((((KNN_D) + 1 + (KNN_VEC) - 1) / (KNN_VEC)) * (KNN_VEC))   /* same formula as knn_hls.h / knn_fx_hls.h */

#ifndef N_REP_SW
#define N_REP_SW 1                   /* SW pass over the whole test set (slow on the A9) */
#endif
#ifndef N_REP_HW
#define N_REP_HW 5                   /* HW passes over the whole test set */
#endif
#define HW_TIMEOUT_S 60              /* give up waiting for ap_done after this many seconds */

/* base address of the IP: take the name of the macro from xparameters.h of your platform */
#if KNN_KERNEL_V2 && defined(XPAR_XKNN_V2_0_BASEADDR)
#define KNN_BASEADDR XPAR_XKNN_V2_0_BASEADDR
#elif KNN_KERNEL_V2 && defined(XPAR_KNN_V2_0_BASEADDR)
#define KNN_BASEADDR XPAR_KNN_V2_0_BASEADDR
#elif KNN_KERNEL_V0 && defined(XPAR_XKNN_V0_0_BASEADDR)
#define KNN_BASEADDR XPAR_XKNN_V0_0_BASEADDR
#elif KNN_KERNEL_V0 && defined(XPAR_KNN_V0_0_BASEADDR)
#define KNN_BASEADDR XPAR_KNN_V0_0_BASEADDR
#elif !KNN_KERNEL_V0 && !KNN_KERNEL_V2 && defined(XPAR_XKNN_V1_0_BASEADDR)
#define KNN_BASEADDR XPAR_XKNN_V1_0_BASEADDR
#elif defined(XPAR_KNN_V1_0_BASEADDR)
#define KNN_BASEADDR XPAR_KNN_V1_0_BASEADDR
#elif defined(XPAR_KNN_V1_0_S_AXI_CTRL_BUS_BASEADDR)
#define KNN_BASEADDR XPAR_KNN_V1_0_S_AXI_CTRL_BUS_BASEADDR
#else
#error "base address of the knn IP not found: look for it in xparameters.h and define KNN_BASEADDR"
#endif

#define ALIGNED(n) __attribute__((aligned(n)))
#define ROUNDUP(x, m) ((((x) + (m) - 1) / (m)) * (m))

/* ---- data embedded in the program, as in main.c with READ == 2 ------------------------------------ */
static Point known_points1[NUM_KNOWN_POINTS] = {
#include "train1_norm.dat"           /* training set, already normalised */
};
static Point new_points1[NUM_NEW_POINTS] = {
#include "test1_notnorm.dat"         /* test set, normalised on the fly (streaming) */
};
static DATA_TYPE feat_min[NUM_FEATURES] = {
#include "min.dat"
};
static DATA_TYPE feat_max[NUM_FEATURES] = {
#include "max.dat"
};
static Point *known_points = known_points1;
static Point *new_points   = new_points1;

/* ---- buffers read/written by the FPGA (DDR, cache-line aligned: the A9/PL310 line is 32 bytes) ---- */
static slot_t train_hw[NUM_KNOWN_POINTS * KNN_DROW]                   ALIGNED(64);  /* training rows, kernel layout */
static slot_t query_hw[NUM_NEW_POINTS * KNN_DROW]                     ALIGNED(64);  /* all queries (HW-batch)       */
static slot_t query_row[ROUNDUP(KNN_DROW, 16)]                        ALIGNED(64);  /* one query   (HW-stream)      */
static volatile u32 classes_hw[ROUNDUP(NUM_NEW_POINTS, 8)]            ALIGNED(64);  /* results     (HW-batch)       */
static volatile u32 class_slot[8]                                     ALIGNED(64);  /* result      (HW-stream)      */

static u32 cls_sw[NUM_NEW_POINTS];
static u32 cls_hs[NUM_NEW_POINTS];
static u32 cls_hb[NUM_NEW_POINTS];
#if KNN_KERNEL_V2
static FxPoint fx_train[NUM_KNOWN_POINTS];                                         /* SW fixed-point training set */
static u32 cls_swf[NUM_NEW_POINTS];                                                /* SW float classes            */
#endif

#if KNN_DUAL
static u32 cls_d2s[NUM_NEW_POINTS];                                                /* SW-2core-stream classes     */
static u32 cls_d2b[NUM_NEW_POINTS];                                                /* SW-2core-batch classes      */
#endif

static KnnIp knn_ip;

/* ---- timer --------------------------------------------------------------------------------------- */
/* The SDT BSP (xiltimer, Vitis 2023.2+) only starts the A9 global timer inside sleep()/usleep(). After the
   JTAG system reset it is stopped, so XTime_GetTime() would always return 0. Enable it explicitly
   (Zynq-7000 TRM: global timer at 0xF8F00200, control register at +0x08, bit 0 = enable, prescaler 0, so
   it counts at CPU clock / 2 = COUNTS_PER_SECOND). Harmless if the timer is already running. */
#define A9_GTIMER_CTRL 0xF8F00208U
static int start_global_timer(void) {
    XTime a, b;
    Xil_Out32(A9_GTIMER_CTRL, Xil_In32(A9_GTIMER_CTRL) | 0x1U);
    XTime_GetTime(&a);
    for (volatile int i = 0; i < 1000; i++) { }
    XTime_GetTime(&b);
    return (b > a) ? XST_SUCCESS : XST_FAILURE;
}

/* The SDT BSP defines COUNTS_PER_SECOND as "XPAR_CPU_CORE_CLOCK_FREQ_HZ/2" WITHOUT parentheses, so
   "x / (u64) COUNTS_PER_SECOND" expands to "x / 666666687 / 2" and every time comes out 4x too small.
   Always use TIMER_HZ. (Measured on the board: global timer = 333.4 MHz against the host clock, and
   exactly 2.00 CPU cycles per tick, so the CPU runs at 667 MHz.) */
#define TIMER_HZ ((u64) (COUNTS_PER_SECOND))

/* ---- clock diagnostics: raw global timer and the A9 PMU cycle counter ------------------------------- */
#define A9_GTIMER_LO 0xF8F00200U
#define A9_GTIMER_HI 0xF8F00204U
static u64 gtimer_raw(void) {                                    /* direct read, independent of the BSP */
    u32 hi, lo;
    do { hi = Xil_In32(A9_GTIMER_HI); lo = Xil_In32(A9_GTIMER_LO); } while (Xil_In32(A9_GTIMER_HI) != hi);
    return ((u64) hi << 32) | lo;
}
static void pmu_start(void) {                                    /* PMCR: E=1, C=1 (reset), no divider */
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 0" :: "r"(0x5U));
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 1" :: "r"(0x80000000U));   /* PMCNTENSET: cycle counter */
}
static u32 pmu_cycles(void) { u32 v; __asm__ volatile ("mrc p15, 0, %0, c9, c13, 0" : "=r"(v)); return v; }
static void print_stamp(const char *what) {                     /* host timestamps these lines */
    XTime x; XTime_GetTime(&x);
    u64 g = gtimer_raw();
    xil_printf("STAMP %s xtime=%08x%08x gtimer=%08x%08x\r\n", what,
               (u32) (x >> 32), (u32) x, (u32) (g >> 32), (u32) g);
}

/* ---- small helpers ------------------------------------------------------------------------------ */
static u64 ticks_to_us(XTime t) { return ((u64) t * 1000000ULL) / TIMER_HZ; }

static void print_time(const char *label, u64 us) {            /* xil_printf has no %f */
    xil_printf("  %-34s %u.%06u s\r\n", label, (u32) (us / 1000000ULL), (u32) (us % 1000000ULL));
}
static void print_ratio(const char *label, u64 num, u64 den) {  /* num/den with 2 decimals */
    u64 x100 = den ? (num * 100ULL) / den : 0;
    xil_printf("  %-34s %u.%02u x\r\n", label, (u32) (x100 / 100ULL), (u32) (x100 % 100ULL));
}

static XTime median(const XTime *a, int n) {
    XTime s[16];
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) {                                /* insertion sort of a copy */
        XTime v = a[i]; int j = i - 1;
        while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; }
        s[j + 1] = v;
    }
    return (n % 2) ? s[n / 2] : (s[n / 2 - 1] + s[n / 2]) / 2;
}
static XTime minimum(const XTime *a, int n) {
    XTime m = a[0];
    for (int i = 1; i < n; i++) if (a[i] < m) m = a[i];
    return m;
}

static u64 checksum(const u32 *c, int n) {                       /* FNV-1a, as in main.c of the project */
    u64 h = 1469598103934665603ULL;
    for (int i = 0; i < n; i++) h = (h ^ (unsigned char) c[i]) * 1099511628211ULL;
    return h;
}
static int mismatches(const u32 *a, const u32 *b, int n) {
    int bad = 0;
    for (int i = 0; i < n; i++) bad += (a[i] != b[i]);
    return bad;
}
static int hits(const u32 *c, int n) {
    int ok = 0;
    for (int i = 0; i < n; i++) ok += (c[i] == (u32) new_points[i].classification_id);
    return ok;
}

/* ---- kernel data layout (see knn_hls.h) ------------------------------------------------------------ */
#if KNN_KERNEL_V2
static void pack_row(slot_t *row, const Point *p, u32 class_id) {
    fx_convert(p->features, row, KNN_D);                         /* same conversion as the SW fixed-point code */
    row[KNN_D] = (slot_t) class_id;                              /* class id in slot D (little-endian lanes) */
}
#else
static void pack_row(float *row, const Point *p, u32 class_id) {
    for (int j = 0; j < KNN_D; j++) row[j] = (float) p->features[j];
    memcpy(&row[KNN_D], &class_id, sizeof(u32));                 /* class id as RAW uint32 in slot D */
    /* slots D+1 .. DROW-1 stay 0 (static buffers) */
}
#endif

static void pack_train(void) {
    for (int i = 0; i < NUM_KNOWN_POINTS; i++)
        pack_row(&train_hw[i * KNN_DROW], &known_points[i], (u32) known_points[i].classification_id);
}

/* ---- IP control ------------------------------------------------------------------------------------ */
/* the addresses of the buffers are passed to the kernel through its s_axilite registers */
static void hw_set_buffers(const void *queries, volatile void *classes, u32 num_queries) {
    KNN_FN(Set_queries)(&knn_ip, (u32) (UINTPTR) queries);
    KNN_FN(Set_classes)(&knn_ip, (u32) (UINTPTR) classes);
    KNN_FN(Set_num_queries)(&knn_ip, num_queries);
}

static int hw_wait_done(void) {
    XTime t0, t;
    XTime_GetTime(&t0);
    while (!KNN_FN(IsDone)(&knn_ip)) {
        XTime_GetTime(&t);
        if ((t - t0) > (XTime) HW_TIMEOUT_S * TIMER_HZ) return XST_FAILURE;
    }
    return XST_SUCCESS;
}

/* ---- the three ways of classifying the test set ------------------------------------------------------ */

/* SW: ARM only, streaming (normalise + classify each instance), exactly the loop of the project's main.c */
static XTime run_sw(u32 *cls) {
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];                                /* copy: the test set is never mutated */
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if KNN_KERNEL_V2
        fx_t q[NUM_FEATURES];
        fx_convert(np.features, q, NUM_FEATURES);
        cls[i] = (u32) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (u32) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
    XTime_GetTime(&t1);
    return t1 - t0;
}

#if KNN_KERNEL_V2
/* SW-float: the original float code on the ARM, for comparison with the fixed-point versions */
static XTime run_sw_float(u32 *cls) {
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        cls[i] = (u32) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
    }
    XTime_GetTime(&t1);
    return t1 - t0;
}
#endif

/* HW-stream: one kernel start per query. The time includes everything the SW loop does per query
   (normalisation) plus packing, cache flush, start, wait for ap_done, cache invalidate and the read. */
static int run_hw_stream(u32 *cls, XTime *elapsed) {
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        pack_row(query_row, &np, 0);
        Xil_DCacheFlushRange((UINTPTR) query_row, sizeof(query_row));     /* FPGA reads this row from the DDR */

        KNN_FN(Start)(&knn_ip);
        if (hw_wait_done() != XST_SUCCESS) return XST_FAILURE;

        Xil_DCacheInvalidateRange((UINTPTR) class_slot, sizeof(class_slot)); /* FPGA wrote this result */
        cls[i] = class_slot[0];
    }
    XTime_GetTime(&t1);
    *elapsed = t1 - t0;
    return XST_SUCCESS;
}

/* HW-batch: normalise + pack every query, flush once, one start for the whole test set.
   t_prep = normalisation + packing + flush (ARM side), t_kernel = start .. results visible to the ARM. */
static int run_hw_batch(u32 *cls, XTime *t_prep, XTime *t_kernel) {
    XTime t0, t1, t2;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        pack_row(&query_hw[i * KNN_DROW], &np, 0);
    }
    Xil_DCacheFlushRange((UINTPTR) query_hw, sizeof(query_hw));            /* FPGA reads all the queries */
    XTime_GetTime(&t1);

    KNN_FN(Start)(&knn_ip);
    if (hw_wait_done() != XST_SUCCESS) return XST_FAILURE;
    Xil_DCacheInvalidateRange((UINTPTR) classes_hw, sizeof(classes_hw));   /* FPGA wrote all the results */
    for (int i = 0; i < NUM_NEW_POINTS; i++) cls[i] = classes_hw[i];
    XTime_GetTime(&t2);

    *t_prep   = t1 - t0;
    *t_kernel = t2 - t1;
    return XST_SUCCESS;
}

/* ---- optional timing experiment: is the SW pass memory-bound? (build with -DMEMTEST=1) ------------------ */
#if KNN_DUAL
/* ---- two cores (see dual_shared.h) --------------------------------------------------------------------- */
#define DUAL_TIMEOUT_S 60
static u32 dual_seq;                                             /* number of the last request */

static int dual_wait_ready(int seconds) {                        /* CPU1 sets DUAL_READY after its init */
    volatile DualMailbox *mb = DUAL_MB;
    XTime t0, t;
    XTime_GetTime(&t0);
    while (mb->magic != DUAL_READY) {
        XTime_GetTime(&t);
        if ((t - t0) > (XTime) seconds * TIMER_HZ) return XST_FAILURE;
    }
    DUAL_DMB();
    dual_seq = mb->ack;
    return XST_SUCCESS;
}

static void dual_request(u32 cmd, int lo, int hi) {              /* payload already written */
    volatile DualMailbox *mb = DUAL_MB;
    mb->cmd = cmd; mb->lo = (u32) lo; mb->hi = (u32) hi;
    DUAL_DMB();
    mb->seq = ++dual_seq;
    DUAL_DSB(); DUAL_SEV();
}

static int dual_wait_ack(void) {
    volatile DualMailbox *mb = DUAL_MB;
    XTime t0, t;
    XTime_GetTime(&t0);
    while (mb->ack != dual_seq) {
        XTime_GetTime(&t);
        if ((t - t0) > (XTime) DUAL_TIMEOUT_S * TIMER_HZ) return XST_FAILURE;
    }
    DUAL_DMB();
    return XST_SUCCESS;
}

#if KNN_DUAL == 2
static u8 core1_stack[256 * 1024] ALIGNED(64);          /* CPU1's stack (the baseline get_3_NN needs ~60 KB) */
static DualData smp_dd;
static void smp_core1_main(void) { dual_worker_loop(&smp_dd, 0); }
#endif

/* SW-2core-stream: streaming, one query at a time; core 0 scans training points [0, mid), core 1 [mid, n) */
static int run_sw2_stream(u32 *cls, XTime *elapsed) {
    volatile DualMailbox *mb = DUAL_MB;
    const int n = NUM_KNOWN_POINTS, mid = NUM_KNOWN_POINTS / 2;
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if KNN_KERNEL_V2
        fx_t q[NUM_FEATURES]; FxTop3 a, b;
        fx_convert(np.features, q, NUM_FEATURES);
        for (int j = 0; j < NUM_FEATURES; j++) mb->q[j] = q[j];
        dual_request(DUAL_CMD_STREAM, mid, n);
        fx_top3_init(&a);
        fx_top3_scan(q, fx_train, 0, mid, NUM_FEATURES, &a);
#else
        Top3f a, b;
        for (int j = 0; j < NUM_FEATURES; j++) mb->q[j] = np.features[j];
        dual_request(DUAL_CMD_STREAM, mid, n);
        top3f_init(&a);
        top3f_scan(np.features, known_points, 0, mid, NUM_FEATURES, &a);
#endif
        if (dual_wait_ack() != XST_SUCCESS) return XST_FAILURE;
        for (int m = 0; m < 3; m++) { b.d[m] = mb->res.d[m]; b.ix[m] = mb->res.ix[m]; }
#if KNN_KERNEL_V2
        fx_top3_merge(&a, &b);
        cls[i] = (u32) fx_top3_finish(&a, fx_train);
#else
        top3f_merge(&a, &b);
        cls[i] = (u32) top3f_finish(&a, known_points);
#endif
    }
    XTime_GetTime(&t1);
    *elapsed = t1 - t0;
    return XST_SUCCESS;
}

/* SW-2core-batch: core 0 classifies test points [0, m/2) with the SW loop, core 1 [m/2, m) */
static int run_sw2_batch(u32 *cls, XTime *elapsed) {
    volatile DualMailbox *mb = DUAL_MB;
    const int half = NUM_NEW_POINTS / 2;
    XTime t0, t1;
    XTime_GetTime(&t0);
    dual_request(DUAL_CMD_BATCH, half, NUM_NEW_POINTS);
    for (int i = 0; i < half; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if KNN_KERNEL_V2
        fx_t q[NUM_FEATURES];
        fx_convert(np.features, q, NUM_FEATURES);
        cls[i] = (u32) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (u32) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
    if (dual_wait_ack() != XST_SUCCESS) return XST_FAILURE;
    for (int i = half; i < NUM_NEW_POINTS; i++) cls[i] = mb->classes[i];
    XTime_GetTime(&t1);
    *elapsed = t1 - t0;
    return XST_SUCCESS;
}

#ifndef KNN_C5
#define KNN_C5 0
#endif
#if KNN_C5
/* C5: the FPGA and both A9 cores share one batch. The FPGA classifies test points [0, h) (one start, as HW-batch),
   CPU0 [h, m) and CPU1 [m, n) (as SW-2core-batch, same arithmetic as SW). h balances the measured HW-batch and
   SW-2core-batch rates of this run. Classes must equal SW. */
static u32 cls_c5[NUM_NEW_POINTS];
static int run_c5(int h, u32 *cls, XTime *elapsed) {
    volatile DualMailbox *mb = DUAL_MB;
    const int m = h + (NUM_NEW_POINTS - h) / 2;
    XTime t0, t1;
    XTime_GetTime(&t0);
    for (int i = 0; i < h; i++) {                                  /* FPGA part: normalise + pack, flush, start */
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        pack_row(&query_hw[i * KNN_DROW], &np, 0);
    }
    Xil_DCacheFlushRange((UINTPTR) query_hw, (u32) (h * KNN_DROW * sizeof(slot_t)));
    hw_set_buffers(query_hw, classes_hw, (u32) h);
    if (h > 0) KNN_FN(Start)(&knn_ip);
    dual_request(DUAL_CMD_BATCH, m, NUM_NEW_POINTS);               /* CPU1 part */
    for (int i = h; i < m; i++) {                                  /* CPU0 part */
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if KNN_KERNEL_V2
        fx_t q[NUM_FEATURES];
        fx_convert(np.features, q, NUM_FEATURES);
        cls[i] = (u32) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (u32) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
    if (h > 0 && hw_wait_done() != XST_SUCCESS) return XST_FAILURE;
    if (dual_wait_ack() != XST_SUCCESS) return XST_FAILURE;
    Xil_DCacheInvalidateRange((UINTPTR) classes_hw, sizeof(classes_hw));
    for (int i = 0; i < h; i++) cls[i] = classes_hw[i];
    for (int i = m; i < NUM_NEW_POINTS; i++) cls[i] = mb->classes[i];
    XTime_GetTime(&t1);
    *elapsed = t1 - t0;
    return XST_SUCCESS;
}
#endif
#endif /* KNN_DUAL */
#if KNN_C5 && !KNN_DUAL
#error "KNN_C5 needs KNN_DUAL (both A9 cores)"
#endif

#ifndef MEMTEST
#define MEMTEST 0
#endif
#if MEMTEST && KNN_KERNEL_V2
#error "MEMTEST is for the float build"
#endif
#if MEMTEST
/* Times the SW classification per (query x training point) for training subsets of growing size, with the
   queries normalised beforehand. A9: 32 KB L1 D-cache per core, 512 KB shared L2; one training point is
   sizeof(Point) bytes. If the time per point rises once the subset no longer fits in a cache level, the
   pass is limited by memory. These classes are NOT valid results (subset of the training set). */
#define MT_NQ 300
static Point mt_q[MT_NQ];
static void memtest(void) {
    static const int sizes[] = {100, 150, 500, 1000, 2000, 2500, 3500, 5000, NUM_KNOWN_POINTS};
    for (int i = 0; i < MT_NQ; i++) {
        mt_q[i] = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &mt_q[i], NUM_FEATURES);
    }
    xil_printf("\r\nMEMTEST sizeof(Point)=%u B, %d queries per size, best of 3 repetitions\r\n", (u32) sizeof(Point), MT_NQ);
    xil_printf("MEMTEST n_train subset_KB ns_per_point_x100 MB_per_s\r\n");
    for (unsigned s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
        int n = sizes[s];
        XTime best = ~0ULL;
        volatile u32 sink = 0;
        for (int r = 0; r < 3; r++) {
            XTime t0, t1;
            XTime_GetTime(&t0);
            for (int i = 0; i < MT_NQ; i++) {
                Point np = mt_q[i];
                sink += (u32) knn_classifyinstance_3(&np, known_points, n, NUM_FEATURES);
            }
            XTime_GetTime(&t1);
            if (t1 - t0 < best) best = t1 - t0;
        }
        u64 ns    = (best * 1000000000ULL) / TIMER_HZ;
        u64 pts   = (u64) MT_NQ * (u64) n;
        u64 bytes = pts * (u64) sizeof(Point);
        xil_printf("MEMTEST %u %u %u %u\r\n", (u32) n, (u32) ((u64) n * sizeof(Point) / 1024ULL),
                   (u32) (ns * 100ULL / pts), (u32) (bytes * 1000ULL / ns));
        (void) sink;
    }
}
#endif

/* ---- main ---------------------------------------------------------------------------------------------- */
int main(void) {
    XTime t0, t1;
    XTime ts[N_REP_SW], th[N_REP_HW], tb_prep[N_REP_HW], tb_ker[N_REP_HW], tb_tot[N_REP_HW];
#if KNN_DUAL
    XTime td_s[N_REP_SW], td_b[N_REP_SW];
    int dual_ok = 0;
    Xil_SetTlbAttributes(DUAL_BASE, NORM_NONCACHE);                       /* mailbox: non-cacheable, as CPU1 */
    DUAL_MB->magic = 0;                                                    /* CPU1 is started ~3 s later */
    DUAL_DSB();
#endif

    xil_printf("\r\n==================================================\r\n");
    xil_printf("  kNN HAR on ZedBoard: ARM baseline vs ARM + FPGA\r\n");
    xil_printf("==================================================\r\n");
#if KNN_KERNEL_V2
    xil_printf("K=3  fixed point W=%d F=%d (Q%d.%d) mode %d  features=%d  train=%d  test=%d  row=%d slots\r\n",
               FX_W, FX_FRAC, FX_W - FX_FRAC, FX_FRAC, FX_MODE, NUM_FEATURES, NUM_KNOWN_POINTS, NUM_NEW_POINTS, KNN_DROW);
    if (fx_init() < 0) return XST_FAILURE;
#else
    xil_printf("K=3  float  features=%d  train=%d  test=%d  row=%d floats\r\n",
               NUM_FEATURES, NUM_KNOWN_POINTS, NUM_NEW_POINTS, KNN_DROW);
#endif
    xil_printf("kernel: %s\r\n", KNN_NAME);
    xil_printf("compiler: gcc %s\r\n", __VERSION__);
#ifdef __OPTIMIZE__
    xil_printf("optimisation: ON (__OPTIMIZE__)");
#else
    xil_printf("optimisation: OFF  <-- Debug build, the SW time is NOT a fair baseline");
#endif
#ifdef __ARM_NEON
    xil_printf(", NEON: ON");
#else
    xil_printf(", NEON: OFF");
#endif
#ifdef __FAST_MATH__
    xil_printf(", fast-math: ON\r\n");
#else
    xil_printf(", fast-math: OFF\r\n");
#endif
    if (start_global_timer() != XST_SUCCESS) {
        xil_printf("ERROR: the A9 global timer is not counting, times would be invalid\r\n");
        return XST_FAILURE;
    }
    xil_printf("timer: %u counts/s (A9 global timer, running)\r\n", (u32) TIMER_HZ);
    {   /* CPU cycles per global-timer tick over ~1e7 ticks (expected 2.00: the timer runs at CPU clock / 2) */
        pmu_start();
        u64 g0 = gtimer_raw(); u32 c0 = pmu_cycles();
        while (gtimer_raw() - g0 < 10000000ULL) { }
        u64 g1 = gtimer_raw(); u32 c1 = pmu_cycles();
        u32 x100 = (u32) (((u64) (c1 - c0) * 100ULL) / (g1 - g0));
        xil_printf("clock check: cpu_cycles=%u gtimer_ticks=%u cpu_per_tick=%u.%02u gtimer_ctrl=0x%08x arm_clk_ctrl=0x%08x\r\n",
                   c1 - c0, (u32) (g1 - g0), x100 / 100, x100 % 100, Xil_In32(A9_GTIMER_CTRL), Xil_In32(0xF8000120U));
    }
    print_stamp("start");
#if MEMTEST
    memtest();
    xil_printf("RESULT memtest done\r\n");
    return 0;
#endif

    /* ---------------- IP and one-time data preparation ---------------- */
    if (KNN_FN(Initialize)(&knn_ip, KNN_BASEADDR) != XST_SUCCESS) {
        xil_printf("ERROR: cannot initialise the knn_v1 driver\r\n");
        return XST_FAILURE;
    }

#if KNN_KERNEL_V2
    XTime_GetTime(&t0);                    /* first: with FX_ORDER it fixes the feature order used by fx_convert */
    fx_convert_train(known_points, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);      /* SW fixed-point copy */
    XTime_GetTime(&t1);
    print_time("setup: training set to fixed point (SW)", ticks_to_us(t1 - t0));
    xil_printf("saturated values in the conversion so far: %u\r\n", (u32) fx_sat_conv);
#endif
#if defined(KNN_BLK) && KNN_BLK && !KNN_KERNEL_V2
    /* SW with the blocked training set (knn_blk.h), optionally with PCA block pruning: both re-lay the model once,
       like the fixed-point conversion; both cores then read it (SW, SW-2core-batch, C5) */
    XTime_GetTime(&t0);
  #if defined(KNN_PCA) && KNN_PCA
    (void) knn_pca_prepare(known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
  #endif
    const u32 blk_bytes = (u32) knn_blk_prepare(known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
    XTime_GetTime(&t1);
    xil_printf("blocked training set: B=%d, %u bytes%s\r\n", KNN_BLK, blk_bytes,
  #if defined(KNN_PCA) && KNN_PCA
               ", with PCA block pruning");
  #else
               "");
  #endif
    print_time("setup: blocked training set (SW)", ticks_to_us(t1 - t0));
#endif
    XTime_GetTime(&t0);
    pack_train();
    XTime_GetTime(&t1);
    print_time("setup: pack training set", ticks_to_us(t1 - t0));

    XTime_GetTime(&t0);
    Xil_DCacheFlushRange((UINTPTR) train_hw, sizeof(train_hw));            /* FPGA reads the training set */
    Xil_DCacheFlushRange((UINTPTR) classes_hw, sizeof(classes_hw));        /* no dirty line may be evicted over the results */
    Xil_DCacheFlushRange((UINTPTR) class_slot, sizeof(class_slot));
    XTime_GetTime(&t1);
    print_time("setup: cache flush of training set", ticks_to_us(t1 - t0));

    /* addresses through the registers: training set (fixed) and number of training points */
    KNN_FN(Set_train)(&knn_ip, (u32) (UINTPTR) train_hw);
    KNN_FN(Set_num_train)(&knn_ip, NUM_KNOWN_POINTS);
    xil_printf("train @ 0x%08x   query_row @ 0x%08x   query_hw @ 0x%08x   classes @ 0x%08x\r\n",
               (u32) (UINTPTR) train_hw, (u32) (UINTPTR) query_row, (u32) (UINTPTR) query_hw,
               (u32) (UINTPTR) classes_hw);

    /* ---------------- 1. SW baseline (ARM only) ---------------- */
    xil_printf("\r\n[1] SW baseline on the ARM (%d pass%s)...\r\n", N_REP_SW, N_REP_SW > 1 ? "es" : "");
    {   /* untimed warm-up: one query */
        Point w = new_points[0];
        minmax_normalize_point(feat_min, feat_max, &w, NUM_FEATURES);
        (void) knn_classifyinstance_3(&w, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
    }
#if KNN_KERNEL_V2
    XTime tsf = run_sw_float(cls_swf);                                     /* one float pass, for comparison */
    print_time("SW-float (ARM, original float code, one pass)", ticks_to_us(tsf));
    xil_printf("[1] SW fixed point on the ARM: the reference of knn_v2\r\n");
#endif
    print_stamp("sw_begin");
    for (int r = 0; r < N_REP_SW; r++) ts[r] = run_sw(cls_sw);
    print_stamp("sw_end");
#if KNN_DUAL
    xil_printf("[1b] SW on both A9 cores (%d pass%s each: streaming split, batch split)...\r\n", N_REP_SW, N_REP_SW > 1 ? "es" : "");
#if KNN_DUAL == 2
    smp_dd.known = known_points; smp_dd.test = new_points; smp_dd.fmin = feat_min; smp_dd.fmax = feat_max;
  #if KNN_KERNEL_V2
    smp_dd.fx_train = fx_train;
  #endif
    smp_start_core1(smp_core1_main, core1_stack + sizeof(core1_stack));   /* CPU1 leaves the boot ROM */
#endif
    if (dual_wait_ready(20) != XST_SUCCESS) {
        xil_printf("ERROR: CPU1 is not running (no DUAL_READY in the mailbox): two-core runs skipped\r\n");
    } else {
        xil_printf("CPU1 ready (its init took %u us)\r\n", (u32) ticks_to_us(DUAL_MB->core1_init_ticks));
        dual_ok = 1;
        for (int r = 0; r < N_REP_SW && dual_ok; r++)
            if (run_sw2_stream(cls_d2s, &td_s[r]) != XST_SUCCESS) { xil_printf("ERROR: timeout waiting for CPU1 (stream)\r\n"); dual_ok = 0; }
        for (int r = 0; r < N_REP_SW && dual_ok; r++)
            if (run_sw2_batch(cls_d2b, &td_b[r]) != XST_SUCCESS) { xil_printf("ERROR: timeout waiting for CPU1 (batch)\r\n"); dual_ok = 0; }
    }
    print_stamp("sw2_end");
#endif

    /* ---------------- 2. FPGA, one start per query ---------------- */
    xil_printf("[2] ARM + FPGA, one start per query (%d passes)...\r\n", N_REP_HW);
    hw_set_buffers(query_row, class_slot, 1);                              /* addresses written in the registers */
    for (int r = 0; r < N_REP_HW; r++) {
        if (run_hw_stream(cls_hs, &th[r]) != XST_SUCCESS) {
            xil_printf("ERROR: timeout waiting for the kernel (stream mode)\r\n");
            return XST_FAILURE;
        }
    }

    /* ---------------- 3. FPGA, one start for the whole test set ---------------- */
    print_stamp("hs_end");
    xil_printf("[3] ARM + FPGA, one start for all queries (%d passes)...\r\n", N_REP_HW);
    hw_set_buffers(query_hw, classes_hw, NUM_NEW_POINTS);
    for (int r = 0; r < N_REP_HW; r++) {
        if (run_hw_batch(cls_hb, &tb_prep[r], &tb_ker[r]) != XST_SUCCESS) {
            xil_printf("ERROR: timeout waiting for the kernel (batch mode)\r\n");
            return XST_FAILURE;
        }
        tb_tot[r] = tb_prep[r] + tb_ker[r];
    }

    print_stamp("hb_end");
#if KNN_C5
    XTime tc5[N_REP_HW];
    int c5_h = 0, c5_ok = 0;
    if (dual_ok) {   /* split from this run's rates: h / rate_hw = (n - h) / rate_2core */
        const u64 thb = ticks_to_us(median(tb_tot, N_REP_HW)), t2b = ticks_to_us(median(td_b, N_REP_SW));
        c5_h = (int) (((u64) NUM_NEW_POINTS * t2b) / (thb + t2b));
        xil_printf("[4] FPGA + both A9 cores share the batch: FPGA %d queries, cores %d (%d passes)...\r\n",
                   c5_h, NUM_NEW_POINTS - c5_h, N_REP_HW);
        c5_ok = 1;
        for (int r = 0; r < N_REP_HW && c5_ok; r++)
            if (run_c5(c5_h, cls_c5, &tc5[r]) != XST_SUCCESS) { xil_printf("ERROR: timeout (C5)\r\n"); c5_ok = 0; }
        hw_set_buffers(query_hw, classes_hw, NUM_NEW_POINTS);
    }
    print_stamp("c5_end");
#endif

    /* ---------------- results ---------------- */
    u64 sw      = ticks_to_us(median(ts, N_REP_SW));
    u64 hs      = ticks_to_us(median(th, N_REP_HW));
    u64 hb_prep = ticks_to_us(median(tb_prep, N_REP_HW));
    u64 hb_ker  = ticks_to_us(median(tb_ker, N_REP_HW));
    u64 hb_tot  = ticks_to_us(median(tb_tot, N_REP_HW));

    xil_printf("\r\n---- times (median of the passes, whole test set of %d queries) ----\r\n", NUM_NEW_POINTS);
    print_time("SW  (ARM only)", sw);
    print_time("    best pass", ticks_to_us(minimum(ts, N_REP_SW)));
    print_time("HW-stream (ARM + FPGA)", hs);
    print_time("    best pass", ticks_to_us(minimum(th, N_REP_HW)));
    print_time("HW-batch  total", hb_tot);
    print_time("    ARM prep (norm+pack+flush)", hb_prep);
    print_time("    kernel (start..results)", hb_ker);

    xil_printf("\r\n---- per instance / throughput ----\r\n");
    xil_printf("  SW         %u us/inference   %u inferences/s\r\n",
               (u32) (sw / NUM_NEW_POINTS), (u32) ((u64) NUM_NEW_POINTS * 1000000ULL / (sw ? sw : 1)));
    xil_printf("  HW-stream  %u us/inference   %u inferences/s\r\n",
               (u32) (hs / NUM_NEW_POINTS), (u32) ((u64) NUM_NEW_POINTS * 1000000ULL / (hs ? hs : 1)));
    xil_printf("  HW-batch   %u us/inference   %u inferences/s   (kernel only: %u us/inference)\r\n",
               (u32) (hb_tot / NUM_NEW_POINTS), (u32) ((u64) NUM_NEW_POINTS * 1000000ULL / (hb_tot ? hb_tot : 1)),
               (u32) (hb_ker / NUM_NEW_POINTS));

    xil_printf("\r\n---- speedup over the ARM baseline ----\r\n");
    print_ratio("HW-stream  (streaming, fair)", sw, hs);
    print_ratio("HW-batch   (incl. ARM prep)", sw, hb_tot);
    print_ratio("HW-batch   (kernel only)", sw, hb_ker);

    xil_printf("\r\n---- correctness (classes of the SW baseline are the reference) ----\r\n");
    xil_printf("  checksum SW        = %08x%08x\r\n", (u32) (checksum(cls_sw, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_sw, NUM_NEW_POINTS));
    xil_printf("  checksum HW-stream = %08x%08x\r\n", (u32) (checksum(cls_hs, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_hs, NUM_NEW_POINTS));
    xil_printf("  checksum HW-batch  = %08x%08x\r\n", (u32) (checksum(cls_hb, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_hb, NUM_NEW_POINTS));
    int bad_hs = mismatches(cls_sw, cls_hs, NUM_NEW_POINTS);
    int bad_hb = mismatches(cls_sw, cls_hb, NUM_NEW_POINTS);
    xil_printf("  classes different from SW: HW-stream = %d, HW-batch = %d\r\n", bad_hs, bad_hb);
    xil_printf("  correct classifications (of %d): SW = %d, HW-stream = %d, HW-batch = %d\r\n", NUM_NEW_POINTS,
               hits(cls_sw, NUM_NEW_POINTS), hits(cls_hs, NUM_NEW_POINTS), hits(cls_hb, NUM_NEW_POINTS));

    xil_printf("\r\n%s\r\n", (bad_hs == 0 && bad_hb == 0)
               ? ">>> TEST PASSED: FPGA classes identical to the ARM baseline <<<"
               : ">>> TEST FAILED: FPGA classes differ from the ARM baseline <<<");
#if KNN_KERNEL_V2
    xil_printf("  fixed point vs float on the ARM: %d classes differ; correct: float = %d, fixed = %d\r\n",
               mismatches(cls_sw, cls_swf, NUM_NEW_POINTS), hits(cls_swf, NUM_NEW_POINTS), hits(cls_sw, NUM_NEW_POINTS));
    xil_printf("  checksum SW-float  = %08x%08x\r\n", (u32) (checksum(cls_swf, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_swf, NUM_NEW_POINTS));
    xil_printf("RESULTFX sw_float_us=%u W=%d F=%d mode=%d diff_fx_float=%d\r\n", (u32) ticks_to_us(tsf), FX_W, FX_FRAC, FX_MODE,
               mismatches(cls_sw, cls_swf, NUM_NEW_POINTS));
#endif
#if KNN_DUAL
    if (dual_ok) {
        u64 d2s = ticks_to_us(median(td_s, N_REP_SW)), d2b = ticks_to_us(median(td_b, N_REP_SW));
        int bad_d2s = mismatches(cls_sw, cls_d2s, NUM_NEW_POINTS), bad_d2b = mismatches(cls_sw, cls_d2b, NUM_NEW_POINTS);
        xil_printf("\r\n---- two A9 cores (classes of SW = reference) ----\r\n");
        print_time("SW-2core-stream (split training set)", d2s);
        print_time("SW-2core-batch  (split test set)", d2b);
        print_ratio("speedup 2 cores vs 1, stream", sw, d2s);
        print_ratio("speedup 2 cores vs 1, batch", sw, d2b);
        print_ratio("HW-stream vs SW-2core-stream", d2s, hs);
        xil_printf("  checksum SW-2core-stream = %08x%08x, SW-2core-batch = %08x%08x\r\n",
                   (u32) (checksum(cls_d2s, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_d2s, NUM_NEW_POINTS),
                   (u32) (checksum(cls_d2b, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_d2b, NUM_NEW_POINTS));
        xil_printf("  classes different from SW: 2core-stream = %d, 2core-batch = %d\r\n", bad_d2s, bad_d2b);
        xil_printf("RESULTDUAL sw2_stream_us=%u sw2_batch_us=%u bad_stream=%d bad_batch=%d\r\n",
                   (u32) d2s, (u32) d2b, bad_d2s, bad_d2b);
#if KNN_C5
        if (c5_ok) {
            const u64 c5 = ticks_to_us(median(tc5, N_REP_HW));
            const int bad_c5 = mismatches(cls_sw, cls_c5, NUM_NEW_POINTS);
            print_time("FPGA + 2 cores, shared batch (C5)", c5);
            print_ratio("C5 vs HW-batch total", hb_tot, c5);
            xil_printf("  checksum C5 = %08x%08x, classes different from SW: %d\r\n",
                       (u32) (checksum(cls_c5, NUM_NEW_POINTS) >> 32), (u32) checksum(cls_c5, NUM_NEW_POINTS), bad_c5);
            xil_printf("RESULTC5 h=%d c5_us=%u best_us=%u bad=%d\r\n", c5_h, (u32) c5, (u32) ticks_to_us(minimum(tc5, N_REP_HW)), bad_c5);
        }
#endif
    } else {
        xil_printf("RESULTDUAL skipped\r\n");
    }
#endif
    xil_printf("RESULT sw_us=%u hw_stream_us=%u hw_batch_total_us=%u hw_batch_kernel_us=%u bad_stream=%d bad_batch=%d\r\n",
               (u32) sw, (u32) hs, (u32) hb_tot, (u32) hb_ker, bad_hs, bad_hb);

    return (bad_hs == 0 && bad_hb == 0) ? XST_SUCCESS : XST_FAILURE;
}
