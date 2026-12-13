/**
 *  knn_linux.c - the ZedBoard measurements under Linux (PetaLinux) instead of bare metal (TODO 2.5, option 3).
 *
 *  SW : the project code built with -fopenmp (the OpenMP paths of knn.c / knn_fx.c, as in CP1), streaming over
 *       the test set, with 1 and 2 threads (the two Cortex-A9 cores). N_REP passes each, median.
 *  HW : with -DKNN_LINUX_HW=1, the FPGA kernel (knn_v1 float, or knn_v2 fixed point with -DKNN_KERNEL_V2=1)
 *       driven from user space through /dev/mem:
 *         registers  at KNN_HW_BASE (0x40000000, from the block design), offsets from the HLS-generated
 *                    x<top>_hw.h (build_linux_app.sh adds its directory to the include path);
 *         buffers    at KNN_PHYS_BUF (0x1C000000, 64 MB): Linux must be booted with mem=448M so that it never
 *                    uses this DDR; /dev/mem maps it uncached (O_SYNC), so no cache maintenance is needed and
 *                    every store is word-sized and aligned (device memory does not allow unaligned accesses).
 *       HW-stream (one start per query) and HW-batch (one start for the whole test set), as main_arm.c.
 *  Classes of every run are compared with the 1-thread SW classes (FNV-1a checksum, as the project's main.c).
 *  Same defines as the bare-metal app (K=3, DT, FX_*, USE_SQRT=0, ...). Build: fpga/linux/build_linux_app.sh
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef _OPENMP
#include <omp.h>
#endif
#include "params.h"
#include "types.h"
#include "features.h"
#include "knn.h"
#if DT >= 3
#include "knn_fx.h"
static FxPoint fx_train[NUM_KNOWN_POINTS];
#endif

#ifndef N_REP
#define N_REP 3
#endif
#ifndef KNN_LINUX_HW
#define KNN_LINUX_HW 0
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

static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + 1e-9 * t.tv_nsec; }
static int cmp_d(const void *a, const void *b) { double x = *(const double *) a, y = *(const double *) b; return (x > y) - (x < y); }
static double median_d(double *v, int n) { qsort(v, n, sizeof(double), cmp_d); return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]); }
static uint64_t checksum(const uint32_t *c, int n) {            /* FNV-1a, as in main.c of the project */
    uint64_t h = 1469598103934665603ULL;                       /* same constants and byte cast as main_arm.c */
    for (int i = 0; i < n; i++) h = (h ^ (unsigned char) c[i]) * 1099511628211ULL;
    return h;
}
static int mismatches(const uint32_t *a, const uint32_t *b, int n) { int m = 0; for (int i = 0; i < n; i++) m += a[i] != b[i]; return m; }
static int hits(const uint32_t *c, int n) { int h = 0; for (int i = 0; i < n; i++) h += c[i] == (uint32_t) new_points[i].classification_id; return h; }

/* one streaming pass on the CPU: normalise + classify each query (OpenMP inside the classifier) */
static void sw_pass(uint32_t *cls) {
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
#if DT >= 3
        fx_t q[NUM_FEATURES];
        fx_convert(np.features, q, NUM_FEATURES);
        cls[i] = (uint32_t) fx_classify_3(q, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
        cls[i] = (uint32_t) knn_classifyinstance_3(&np, known_points, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    }
}

#if KNN_LINUX_HW
/* ---------------- FPGA through /dev/mem ---------------- */
#if KNN_KERNEL_V2
#include "xknn_v2_hw.h"
#define R(x) XKNN_V2_CTRL_BUS_ADDR_##x
typedef uint16_t slot_t;                                   /* FX_W = 16: 4 slots per 64-bit word (knn_fx_hls.h) */
#define KNN_VEC 4
#else
#include "xknn_v1_hw.h"
#define R(x) XKNN_V1_CTRL_BUS_ADDR_##x
typedef uint32_t slot_t;                                   /* float bits: 2 slots per 64-bit word (knn_hls.h) */
#define KNN_VEC 2
#endif
#define KNN_D    NUM_FEATURES
#define KNN_DROW ((((KNN_D) + 1 + (KNN_VEC) - 1) / (KNN_VEC)) * (KNN_VEC))
#ifndef KNN_HW_BASE
#define KNN_HW_BASE 0x40000000U
#endif
#ifndef KNN_PHYS_BUF
#define KNN_PHYS_BUF 0x1C000000U                           /* Linux booted with mem=448M */
#endif
#define BUF_SIZE  0x04000000U
#define AL(x)     ((((x) + 63U) / 64U) * 64U)
#define OFF_TRAIN 0U
#define OFF_QUERY AL(OFF_TRAIN + (uint32_t) (NUM_KNOWN_POINTS * KNN_DROW * sizeof(slot_t)))
#define OFF_ROW   AL(OFF_QUERY + (uint32_t) (NUM_NEW_POINTS * KNN_DROW * sizeof(slot_t)))
#define OFF_CLS   AL(OFF_ROW + (uint32_t) (KNN_DROW * sizeof(slot_t)))
#define OFF_SLOT  AL(OFF_CLS + (uint32_t) (NUM_NEW_POINTS * sizeof(uint32_t)))

static volatile uint32_t *regs;
static volatile uint8_t *buf;
static void wr(uint32_t off, uint32_t v) { regs[off / 4] = v; }
static uint32_t rd(uint32_t off) { return regs[off / 4]; }
static void wr_ptr(uint32_t off, uint32_t phys) {          /* m_axi offsets: 32-bit on Zynq-7000 (xknn_v1_hw.h, 2025.1) */
    wr(off, phys);
#if KNN_KERNEL_V2 ? XKNN_V2_CTRL_BUS_BITS_TRAIN_DATA == 64 : XKNN_V1_CTRL_BUS_BITS_TRAIN_DATA == 64
    wr(off + 4, 0);                                         /* 64-bit offsets: high word 0 */
#endif
}

static void pack_row(uint32_t off, const Point *p, uint32_t class_id) {   /* aligned, word/halfword stores */
    volatile slot_t *row = (volatile slot_t *) (buf + off);
#if KNN_KERNEL_V2
    fx_t q[NUM_FEATURES];
    fx_convert(p->features, q, KNN_D);
    for (int j = 0; j < KNN_D; j++) row[j] = (slot_t) q[j];
    row[KNN_D] = (slot_t) class_id;
#else
    for (int j = 0; j < KNN_D; j++) { float f = (float) p->features[j]; uint32_t u; memcpy(&u, &f, 4); row[j] = u; }
    row[KNN_D] = class_id;
#endif
    for (int j = KNN_D + 1; j < KNN_DROW; j++) row[j] = 0;
}

static int hw_run(void) {                                  /* start, wait for ap_done (bit 1) */
    wr(R(AP_CTRL), 1);
    double t0 = now_s();
    while (!(rd(R(AP_CTRL)) & 0x2)) if (now_s() - t0 > 60.0) return -1;
    return 0;
}

static int hw_open(void) {
    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) { perror("/dev/mem"); return -1; }
    regs = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, KNN_HW_BASE);
    buf  = mmap(NULL, BUF_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, KNN_PHYS_BUF);
    if (regs == MAP_FAILED || buf == MAP_FAILED) { perror("mmap"); return -1; }
    if (OFF_SLOT + 64 > BUF_SIZE) { fprintf(stderr, "buffers do not fit\n"); return -1; }
    for (int i = 0; i < NUM_KNOWN_POINTS; i++)
        pack_row(OFF_TRAIN + (uint32_t) (i * KNN_DROW * sizeof(slot_t)), &known_points[i], (uint32_t) known_points[i].classification_id);
    wr_ptr(R(TRAIN_DATA), KNN_PHYS_BUF + OFF_TRAIN);
    wr(R(NUM_TRAIN_DATA), NUM_KNOWN_POINTS);
    return 0;
}

static int hw_stream_pass(uint32_t *cls) {
    wr_ptr(R(QUERIES_DATA), KNN_PHYS_BUF + OFF_ROW);
    wr_ptr(R(CLASSES_DATA), KNN_PHYS_BUF + OFF_SLOT);
    wr(R(NUM_QUERIES_DATA), 1);
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        pack_row(OFF_ROW, &np, 0);
        if (hw_run() < 0) return -1;
        cls[i] = *(volatile uint32_t *) (buf + OFF_SLOT);
    }
    return 0;
}

static int hw_batch_pass(uint32_t *cls, double *t_kernel) {
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, NUM_FEATURES);
        pack_row(OFF_QUERY + (uint32_t) (i * KNN_DROW * sizeof(slot_t)), &np, 0);
    }
    wr_ptr(R(QUERIES_DATA), KNN_PHYS_BUF + OFF_QUERY);
    wr_ptr(R(CLASSES_DATA), KNN_PHYS_BUF + OFF_CLS);
    wr(R(NUM_QUERIES_DATA), NUM_NEW_POINTS);
    double t0 = now_s();
    if (hw_run() < 0) return -1;
    for (int i = 0; i < NUM_NEW_POINTS; i++) cls[i] = ((volatile uint32_t *) (buf + OFF_CLS))[i];
    *t_kernel = now_s() - t0;
    return 0;
}
#endif /* KNN_LINUX_HW */

static uint32_t cls_ref[NUM_NEW_POINTS], cls_run[NUM_NEW_POINTS];

static void report(const char *what, double *t, const uint32_t *cls) {
    double m = median_d(t, N_REP);
    printf("%-28s median %.4f s  (%.1f inferences/s)  correct %d of %d  differ from SW-1T %d  checksum %016llx\n", what, m,
           NUM_NEW_POINTS / m, hits(cls, NUM_NEW_POINTS), NUM_NEW_POINTS, mismatches(cls_ref, cls, NUM_NEW_POINTS),
           (unsigned long long) checksum(cls, NUM_NEW_POINTS));
}

int main(void) {
    double t[N_REP], sw1, sw2 = 0;
    printf("kNN HAR on the ZedBoard under Linux: K=3 %s, train=%d test=%d, %d passes per run\n",
#if DT >= 3
           "fixed point",
#else
           "float",
#endif
           NUM_KNOWN_POINTS, NUM_NEW_POINTS, N_REP);
#if DT >= 3
    if (fx_init() < 0) return 1;
    printf("format: W=%d F=%d mode %d\n", FX_W, fx_frac, FX_MODE);
    fx_convert_train(known_points, fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
    int bad2 = -1;
    for (int th = 1; th <= 2; th++) {
#ifdef _OPENMP
        omp_set_num_threads(th);
#else
        if (th == 2) break;
#endif
        uint32_t *c = (th == 1) ? cls_ref : cls_run;
        sw_pass(c);                                        /* warm-up pass, untimed */
        for (int r = 0; r < N_REP; r++) { double t0 = now_s(); sw_pass(c); t[r] = now_s() - t0; }
        char lab[64]; snprintf(lab, sizeof lab, "SW %d thread%s (OpenMP)", th, th > 1 ? "s" : "");
        report(lab, t, c);
        if (th == 1) sw1 = median_d(t, N_REP); else { sw2 = median_d(t, N_REP); bad2 = mismatches(cls_ref, c, NUM_NEW_POINTS); }
    }
    if (sw2 > 0) printf("speedup 2 threads vs 1: %.2fx\n", sw1 / sw2);
    double hs = 0, hb = 0, hk = 0; int bad_hs = -1, bad_hb = -1;
#if KNN_LINUX_HW
    if (hw_open() < 0) return 1;
    for (int r = 0; r < N_REP; r++) { double t0 = now_s(); if (hw_stream_pass(cls_run) < 0) { fprintf(stderr, "ERROR: kernel timeout\n"); return 1; } t[r] = now_s() - t0; }
    report("HW-stream (ARM + FPGA)", t, cls_run); hs = median_d(t, N_REP); bad_hs = mismatches(cls_ref, cls_run, NUM_NEW_POINTS);
    double tk[N_REP];
    for (int r = 0; r < N_REP; r++) { double t0 = now_s(); if (hw_batch_pass(cls_run, &tk[r]) < 0) { fprintf(stderr, "ERROR: kernel timeout\n"); return 1; } t[r] = now_s() - t0; }
    report("HW-batch total", t, cls_run); hb = median_d(t, N_REP); hk = median_d(tk, N_REP); bad_hb = mismatches(cls_ref, cls_run, NUM_NEW_POINTS);
    printf("HW-batch kernel only: %.4f s; speedup HW-stream vs SW 1 thread %.2fx, vs SW 2 threads %.2fx\n", hk, sw1 / hs, sw2 > 0 ? sw2 / hs : 0);
#endif
    printf("RESULTLINUX sw1_us=%.0f sw2_us=%.0f hw_stream_us=%.0f hw_batch_us=%.0f hw_kernel_us=%.0f bad_sw2=%d bad_hs=%d bad_hb=%d checksum=%016llx\n",
           sw1 * 1e6, sw2 * 1e6, hs * 1e6, hb * 1e6, hk * 1e6, bad2, bad_hs, bad_hb, (unsigned long long) checksum(cls_ref, NUM_NEW_POINTS));
    return 0;
}
