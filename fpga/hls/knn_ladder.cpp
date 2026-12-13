/**
 *  knn_ladder.cpp - the optimisation ladder from knn_v0 to knn_v1 (CP2 leftover, report Checkpoint 2 section 2.1),
 *  one change per step, for the HLS estimates (II, iteration latency, resources) of each step.
 *    step 0  knn_v0.cpp as built for CP2 (sqrt kept; one gmem bundle; dist_points array + separate selection pass)
 *    step 1  knn_v0.cpp with -DKNN_USE_SQRT=0
 *    step 2  this file: the selection fused into the scan (3 registers, no dist_points array, no second pass),
 *            the query copied on chip once, training set and queries on two bundles (gmem0 / gmem1)
 *    step 3  + PIPELINE of the training-point loop, feature loop unrolled, sequential sum (32-bit ports)
 *    step 4  + 64-bit ports (2 floats per beat, as knn_v1): KNN_W = 22 beats per point
 *    step 5  + balanced adder tree (TreeSum) instead of the sequential sum
 *    step 6  knn_v1.cpp = step 5 + DATAFLOW (load / compute / store stages with FIFOs)
 *  Steps 2-4 sum the features in the original order j = 0..d-1, so their distances are bit-identical to knn_v0
 *  without sqrt; step 5 changes the order of the additions (exactness: identical classes, checked in C-sim).
 *  Build: -DKNN_STEP=<2..5>, top knn_lad (scripts/run_ladder.sh). Testbench: tb_ladder.cpp (g++, against knn_v0).
 */
#include <float.h>
#include <stdint.h>
#include "knn_hls.h"

#ifndef KNN_STEP
#define KNN_STEP 5
#endif
#ifndef KNN_TC
#define KNN_TC 7383           /* training points of WISDM: tripcount of the latency estimate */
#endif
#if KNN_STEP < 2 || KNN_STEP > 5
#error "knn_ladder.cpp builds steps 2..5 (step 0/1: knn_v0.cpp, step 6: knn_v1.cpp)"
#endif

#if KNN_STEP <= 3
typedef float port_t;         /* one float per 32-bit beat */
#define KNN_ROWW KNN_DROW
#else
typedef knn_word_t port_t;    /* KNN_VEC floats per 64-bit beat */
#define KNN_ROWW KNN_W
#endif

template <int LO, int N> struct LadSum {
    static inline float run(const float *a) {
#pragma HLS INLINE
        return LadSum<LO, N / 2>::run(a) + LadSum<LO + N / 2, N - N / 2>::run(a);
    }
};
template <int LO> struct LadSum<LO, 1> {
    static inline float run(const float *a) {
#pragma HLS INLINE
        return a[LO];
    }
};

/* the same ordered insertion as knn_v1 (strict '<' on an ascending scan: the lowest index wins ties) */
static inline void lad_insert(float bd[3], uint16_t bi[3], uint8_t bl[3], float d, uint16_t i, uint8_t l) {
#pragma HLS INLINE
    const float    o0 = bd[0], o1 = bd[1], o2 = bd[2];
    const uint16_t i0 = bi[0], i1 = bi[1], i2 = bi[2];
    const uint8_t  l0 = bl[0], l1 = bl[1], l2 = bl[2];
    const bool lt0 = d < o0, lt1 = d < o1, lt2 = d < o2;
    bd[0] = lt0 ? d : o0;              bi[0] = lt0 ? i : i0;              bl[0] = lt0 ? l : l0;
    bd[1] = lt0 ? o0 : (lt1 ? d : o1); bi[1] = lt0 ? i0 : (lt1 ? i : i1); bl[1] = lt0 ? l0 : (lt1 ? l : l1);
    bd[2] = lt1 ? o1 : (lt2 ? d : o2); bi[2] = lt1 ? i1 : (lt2 ? i : i2); bl[2] = lt1 ? l1 : (lt2 ? l : l2);
}

void knn_lad(const port_t *train, const port_t *queries, uint32_t *classes, int num_train, int num_queries) {
#pragma HLS INTERFACE m_axi port=train   offset=slave bundle=gmem0 depth=KNN_N_MAX*KNN_ROWW
#pragma HLS INTERFACE m_axi port=queries offset=slave bundle=gmem1 depth=KNN_M_MAX*KNN_ROWW
#pragma HLS INTERFACE m_axi port=classes offset=slave bundle=gmem1 depth=KNN_M_MAX
#pragma HLS INTERFACE s_axilite port=train       bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=queries     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=classes     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_train   bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_queries bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL_BUS

    for (int q = 0; q < num_queries; q++) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=1
        float qf[KNN_DROW];
#pragma HLS ARRAY_PARTITION variable=qf complete
        for (int j = 0; j < KNN_ROWW; j++) {
#pragma HLS PIPELINE II=1
#if KNN_STEP <= 3
            qf[j] = queries[q * KNN_ROWW + j];
#else
            const knn_word_t w = queries[q * KNN_ROWW + j];
            for (int l = 0; l < KNN_VEC; l++) {
#pragma HLS UNROLL
                qf[j * KNN_VEC + l] = knn_u2f((uint32_t) w.range(32 * l + 31, 32 * l));
            }
#endif
        }
        float    bd[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
        uint16_t bi[3] = {0xFFFF, 0xFFFF, 0xFFFF};
        uint8_t  bl[3] = {0, 0, 0};
#pragma HLS ARRAY_PARTITION variable=bd complete
#pragma HLS ARRAY_PARTITION variable=bi complete
#pragma HLS ARRAY_PARTITION variable=bl complete

        for (int p = 0; p < num_train; p++) {
#pragma HLS LOOP_TRIPCOUNT min=KNN_TC max=KNN_TC
#if KNN_STEP >= 3
#pragma HLS PIPELINE II=KNN_ROWW
#endif
            float    dist = 0.0f;
            uint32_t label;
#if KNN_STEP <= 3
            for (int j = 0; j < KNN_D; j++) {
#if KNN_STEP == 3
#pragma HLS UNROLL
#endif
                const float diff = qf[j] - train[p * KNN_ROWW + j];
                dist += diff * diff;
            }
            label = knn_f2u(train[p * KNN_ROWW + KNN_D]);
#else
            float sq[KNN_DROW];
#pragma HLS ARRAY_PARTITION variable=sq complete
            label = 0;
            for (int j = 0; j < KNN_W; j++) {
#pragma HLS UNROLL
                const knn_word_t w = train[p * KNN_W + j];
                for (int l = 0; l < KNN_VEC; l++) {
#pragma HLS UNROLL
                    const int f = j * KNN_VEC + l;
                    const uint32_t raw = (uint32_t) w.range(32 * l + 31, 32 * l);
                    if (f < KNN_D) { const float diff = qf[f] - knn_u2f(raw); sq[f] = diff * diff; }
                    else if (f == KNN_D) label = raw;
                }
            }
#if KNN_STEP == 4
            for (int f = 0; f < KNN_D; f++) {
#pragma HLS UNROLL
                dist += sq[f];
            }
#else
            dist = LadSum<0, KNN_D>::run(sq);
#endif
#endif
            lad_insert(bd, bi, bl, dist, (uint16_t) p, (uint8_t) label);
        }
        /* in-place copy quirk of select_3_nearest() and plurality_voting_3(), as in knn_v0 / knn_v1 */
        const uint8_t c0 = bl[0];
#if KNN_BASELINE_QUIRK
        const uint8_t c1 = (bi[1] == 0) ? c0 : bl[1];
        const uint8_t c2 = (bi[2] == 0) ? c0 : (bi[2] == 1) ? c1 : bl[2];
#else
        const uint8_t c1 = bl[1], c2 = bl[2];
#endif
        classes[q] = (c0 == c2) ? c0 : (c1 == c2) ? c1 : c0;
    }
}
