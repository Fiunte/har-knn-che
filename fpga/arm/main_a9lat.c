/**
 *  main_a9lat.c - instruction-level analysis of the A9 inner loop (CP2 leftover, report Checkpoint 2 section 4 #10).
 *  One Cortex-A9 core, PMU cycle counter (CPU cycles, 667 MHz), no FPGA. Every test runs REPS iterations of a block
 *  of instructions and prints cycles per instruction or per training point.
 *    1. latency and throughput of the instructions of the distance loop: dependent and independent chains of
 *       vmla.f32 (q and d registers), vadd.f32 q, and the scalar VFP vmla.f32 (s registers)
 *    2. cycles per training point from L1 (64 points, 11 KB): the baseline distance loop of knn.c (one vector
 *       accumulator, runtime feature count: GCC's code), the same with NEON intrinsics and one accumulator, with
 *       4 independent accumulators, and the blocked layout (4 training points per q register, one query value
 *       broadcast: knn_blk.h's idea).
 *  Build: SWBENCH=1 SWMAIN=main_a9lat.c APP_TAG=a9lat build_app.py (CP2 flags). Output: "A9LAT <test> <value>".
 */
#include <stdio.h>
#include <arm_neon.h>
#include "xil_printf.h"
#include "xil_types.h"
#include "xil_cache.h"
#include "params.h"
#include "types.h"

#define REPS 100000
#define NPT  64                      /* training points of the L1 test (64 x 176 B = 11 KB < 32 KB L1 D) */
#define NFT  43
#define ROW  44                      /* floats per row as in the app's Point: 43 features + class (176 bytes) */

static inline void pmu_init(void) {
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 0" :: "r"(1U | 4U));          /* PMCR: enable, reset the cycle counter */
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 1" :: "r"(0x80000000U));      /* PMCNTENSET: cycle counter on */
}
static inline u32 cyc(void) { u32 c; __asm__ volatile ("mrc p15, 0, %0, c9, c13, 0" : "=r"(c)); return c; }

static void milli(const char *name, u32 c, u32 n) {              /* prints c / n with 2 decimals */
    const u64 x = ((u64) c * 100ULL + n / 2) / n;
    xil_printf("A9LAT %s %u.%02u\r\n", name, (u32) (x / 100), (u32) (x % 100));
}

/* Each test is one asm loop: q0-q3 = 0, q4 = q5 = 1.0 (normal numbers: no NaN or denormal operand), then REPS
   iterations of 8 instructions + subs/bne (integer, issued beside the NEON/VFP queue) */
#define INIT "vmov.i32 q0, #0\n\tvmov.i32 q1, #0\n\tvmov.i32 q2, #0\n\tvmov.i32 q3, #0\n\t" \
             "vmov.f32 q4, #1.0\n\tvmov.f32 q5, #1.0\n"
#define TEST8(fn, i0, i1, i2, i3) static u32 fn(void) {                                                   \
    int n = REPS;                                                                                          \
    const u32 c0 = cyc();                                                                                  \
    __asm__ volatile (INIT "1:\n\t" i0 "\n\t" i1 "\n\t" i2 "\n\t" i3 "\n\t" i0 "\n\t" i1 "\n\t" i2 "\n\t" i3 \
                      "\n\tsubs %0, %0, #1\n\tbne 1b"                                                     \
                      : "+r"(n) :: "q0", "q1", "q2", "q3", "q4", "q5", "cc", "memory");                     \
    return cyc() - c0;                                                                                     \
}
TEST8(t_vmlaq_dep,  "vmla.f32 q0, q4, q5", "vmla.f32 q0, q4, q5", "vmla.f32 q0, q4, q5", "vmla.f32 q0, q4, q5")
TEST8(t_vmlaq_ind4, "vmla.f32 q0, q4, q5", "vmla.f32 q1, q4, q5", "vmla.f32 q2, q4, q5", "vmla.f32 q3, q4, q5")
TEST8(t_vmlad_dep,  "vmla.f32 d0, d8, d10", "vmla.f32 d0, d8, d10", "vmla.f32 d0, d8, d10", "vmla.f32 d0, d8, d10")
TEST8(t_vaddq_dep,  "vadd.f32 q0, q0, q5", "vadd.f32 q0, q0, q5", "vadd.f32 q0, q0, q5", "vadd.f32 q0, q0, q5")
TEST8(t_vsubq_ind,  "vsub.f32 q0, q4, q5", "vsub.f32 q1, q4, q5", "vsub.f32 q2, q4, q5", "vsub.f32 q3, q4, q5")
TEST8(t_vmlas_dep,  "vmla.f32 s0, s16, s20", "vmla.f32 s0, s16, s20", "vmla.f32 s0, s16, s20", "vmla.f32 s0, s16, s20")
TEST8(t_vmlas_ind4, "vmla.f32 s0, s16, s20", "vmla.f32 s4, s16, s20", "vmla.f32 s8, s16, s20", "vmla.f32 s12, s16, s20")

/* ---- per training point, from L1 ---- */
static float train[NPT * ROW] __attribute__((aligned(64)));
static float trainb[NFT * NPT] __attribute__((aligned(64)));      /* blocked: feature-major, NPT lanes */
static float query[ROW] __attribute__((aligned(64)));
static volatile float sink[NPT];
static volatile int nf_rt = NFT;                                    /* runtime feature count, as in knn.c */

__attribute__((noinline)) static void d_baseline(const float *q, const float *t, int nf, float *out) {
    for (int i = 0; i < NPT; i++) {                                 /* the loop of knn.c (euclidean_distance) */
        float s = 0.0f;
        const float *x = &t[i * ROW];
        for (int j = 0; j < nf; j++) { const float d = q[j] - x[j]; s += d * d; }
        out[i] = s;
    }
}
__attribute__((noinline)) static void d_neon1(const float *q, const float *t, float *out) {
    for (int i = 0; i < NPT; i++) {
        const float *x = &t[i * ROW];
        float32x4_t a = vdupq_n_f32(0.0f);
        for (int j = 0; j < 40; j += 4) { const float32x4_t d = vsubq_f32(vld1q_f32(q + j), vld1q_f32(x + j)); a = vmlaq_f32(a, d, d); }
        float32x2_t h = vadd_f32(vget_low_f32(a), vget_high_f32(a));
        float s = vget_lane_f32(vpadd_f32(h, h), 0);
        for (int j = 40; j < NFT; j++) { const float d = q[j] - x[j]; s += d * d; }
        out[i] = s;
    }
}
__attribute__((noinline)) static void d_neon4(const float *q, const float *t, float *out) {
    for (int i = 0; i < NPT; i++) {
        const float *x = &t[i * ROW];
        float32x4_t a0 = vdupq_n_f32(0.0f), a1 = a0, a2 = a0, a3 = a0;
        for (int j = 0; j < 32; j += 16) {
            const float32x4_t d0 = vsubq_f32(vld1q_f32(q + j), vld1q_f32(x + j));
            const float32x4_t d1 = vsubq_f32(vld1q_f32(q + j + 4), vld1q_f32(x + j + 4));
            const float32x4_t d2 = vsubq_f32(vld1q_f32(q + j + 8), vld1q_f32(x + j + 8));
            const float32x4_t d3 = vsubq_f32(vld1q_f32(q + j + 12), vld1q_f32(x + j + 12));
            a0 = vmlaq_f32(a0, d0, d0); a1 = vmlaq_f32(a1, d1, d1); a2 = vmlaq_f32(a2, d2, d2); a3 = vmlaq_f32(a3, d3, d3);
        }
        const float32x4_t d0 = vsubq_f32(vld1q_f32(q + 32), vld1q_f32(x + 32));
        const float32x4_t d1 = vsubq_f32(vld1q_f32(q + 36), vld1q_f32(x + 36));
        a0 = vmlaq_f32(a0, d0, d0); a1 = vmlaq_f32(a1, d1, d1);
        float32x4_t d2 = vsubq_f32(vld1q_f32(q + 40), vld1q_f32(x + 40));   /* features 40..43: lane 3 is the class slot */
        d2 = vsetq_lane_f32(0.0f, d2, 3);
        a2 = vmlaq_f32(a2, d2, d2);
        const float32x4_t a = vaddq_f32(vaddq_f32(a0, a1), vaddq_f32(a2, a3));
        float32x2_t h = vadd_f32(vget_low_f32(a), vget_high_f32(a));
        out[i] = vget_lane_f32(vpadd_f32(h, h), 0);
    }
}
__attribute__((noinline)) static void d_blocked(const float *q, const float *tb, float *out) {
    for (int b = 0; b < NPT; b += 16) {                             /* 16 points per block: 4 q registers */
        float32x4_t a0 = vdupq_n_f32(0.0f), a1 = a0, a2 = a0, a3 = a0;
        for (int j = 0; j < NFT; j++) {
            const float32x4_t qj = vdupq_n_f32(q[j]);
            const float *x = &tb[j * NPT + b];
            const float32x4_t d0 = vsubq_f32(qj, vld1q_f32(x)), d1 = vsubq_f32(qj, vld1q_f32(x + 4));
            const float32x4_t d2 = vsubq_f32(qj, vld1q_f32(x + 8)), d3 = vsubq_f32(qj, vld1q_f32(x + 12));
            a0 = vmlaq_f32(a0, d0, d0); a1 = vmlaq_f32(a1, d1, d1); a2 = vmlaq_f32(a2, d2, d2); a3 = vmlaq_f32(a3, d3, d3);
        }
        vst1q_f32(&out[b], a0); vst1q_f32(&out[b + 4], a1); vst1q_f32(&out[b + 8], a2); vst1q_f32(&out[b + 12], a3);
    }
}

int main(void) {
    static float out[4][NPT] __attribute__((aligned(16)));
    xil_printf("\r\n==== A9 instruction-level analysis (PMU cycle counter, one core) ====\r\n");
    pmu_init();
    {   /* cost of the counter read itself */
        u32 a = cyc(), b = cyc();
        xil_printf("A9LAT counter_read_cycles %u\r\n", b - a);
    }
    milli("vmla.f32_q_dependent_cycles_per_instr", t_vmlaq_dep(), 8U * REPS);
    milli("vmla.f32_q_4_independent_cycles_per_instr", t_vmlaq_ind4(), 8U * REPS);
    milli("vmla.f32_d_dependent_cycles_per_instr", t_vmlad_dep(), 8U * REPS);
    milli("vadd.f32_q_dependent_cycles_per_instr", t_vaddq_dep(), 8U * REPS);
    milli("vsub.f32_q_independent_cycles_per_instr", t_vsubq_ind(), 8U * REPS);
    milli("vfp_vmla.f32_s_dependent_cycles_per_instr", t_vmlas_dep(), 8U * REPS);
    milli("vfp_vmla.f32_s_4_independent_cycles_per_instr", t_vmlas_ind4(), 8U * REPS);

    for (int i = 0; i < NPT; i++)
        for (int j = 0; j < ROW; j++) {
            train[i * ROW + j] = (j < NFT) ? (float) ((i * 37 + j * 11) % 1000) / 1000.0f : 0.0f;
            if (j < NFT) trainb[j * NPT + i] = train[i * ROW + j];
        }
    for (int j = 0; j < ROW; j++) query[j] = (j < NFT) ? (float) ((j * 13) % 1000) / 1000.0f : 0.0f;
    const int R = 2000;
    u32 c0, c[4];
    d_baseline(query, train, nf_rt, out[0]); d_neon1(query, train, out[1]); d_neon4(query, train, out[2]); d_blocked(query, trainb, out[3]);
    c0 = cyc(); for (int r = 0; r < R; r++) d_baseline(query, train, nf_rt, out[0]); c[0] = cyc() - c0;
    c0 = cyc(); for (int r = 0; r < R; r++) d_neon1(query, train, out[1]); c[1] = cyc() - c0;
    c0 = cyc(); for (int r = 0; r < R; r++) d_neon4(query, train, out[2]); c[2] = cyc() - c0;
    c0 = cyc(); for (int r = 0; r < R; r++) d_blocked(query, trainb, out[3]); c[3] = cyc() - c0;
    milli("point_L1_baseline_C_loop_cycles", c[0], (u32) R * NPT);
    milli("point_L1_neon_1_accumulator_cycles", c[1], (u32) R * NPT);
    milli("point_L1_neon_4_accumulators_cycles", c[2], (u32) R * NPT);
    milli("point_L1_blocked_16_lanes_cycles", c[3], (u32) R * NPT);
    {   /* the four must agree to float rounding (they sum in different orders) */
        float md = 0.0f;
        for (int k = 1; k < 4; k++) for (int i = 0; i < NPT; i++) { float d = out[k][i] - out[0][i]; d = d < 0 ? -d : d; if (d > md) md = d; }
        sink[0] = md;
        xil_printf("A9LAT max_abs_difference_x1e6 %u\r\n", (u32) (md * 1e6f));
    }
    xil_printf("RESULT a9lat done\r\n");
    return 0;
}
