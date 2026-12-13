/**
 *  kNN HLS kernels (Checkpoint 2) - common definitions
 *
 *  Fixed by design: K = 3, data type float, Euclidean distance, plurality vote of 3.
 *  Target: Zynq-7000 (xc7z020, ZedBoard), 10 ns clock, data read from the DDR through m_axi.
 *
 *  DDR layout (identical for knn_v0 and knn_v1, so the host packs the data only once)
 *  ---------------------------------------------------------------------------------
 *  Training set : num_train rows of KNN_DROW 32-bit slots, row-major, already min-max normalised.
 *  Query set    : num_queries rows of KNN_DROW 32-bit slots, already min-max normalised
 *                 (the host normalises each instance, as main.c does in streaming mode).
 *  Row          : slots [0 .. KNN_D-1]  the features, as IEEE-754 float
 *                 slot  [KNN_D]         the class id as a RAW uint32 (training rows only; ignored in queries)
 *                 slots [KNN_D+1 ..]    zero padding up to KNN_DROW
 *  Output       : classes[q] (uint32_t) = class id inferred for query q.
 *
 *  Why the class id travels inside the row: the class of a point arrives with its features, so the
 *  top-3 registers carry (distance, index, class) and no second memory port or random DDR read is needed.
 *
 *  knn_v1 reads the same buffers as 64/128/256-bit words (KNN_VEC floats per word). The word is
 *  little-endian: lane l holds bits [32*l+31 : 32*l] = float number (word*KNN_VEC + l) of the flat buffer.
 */
#ifndef KNN_HLS_H
#define KNN_HLS_H

#include <stdint.h>
#include "ap_int.h"

/* ---- problem size (compile time) --------------------------------------------------------------- */
#ifndef KNN_D
#define KNN_D 43              /* number of features (WISDM = 43; PAMAP2 = 90) */
#endif
#ifndef KNN_N_MAX
#define KNN_N_MAX 8192        /* upper bound on training points (V0 array size, cosim depth, tripcount) */
#endif
#ifndef KNN_M_MAX
#define KNN_M_MAX 4096        /* upper bound on queries per call (cosim depth only) */
#endif

/* ---- memory word of knn_v1 ---------------------------------------------------------------------- */
#ifndef KNN_VEC
#define KNN_VEC 2             /* floats per memory beat: 2 = 64 bit = width of one Zynq-7000 HP port */
#endif

/* row stride in floats: room for D features + the class slot, rounded up to a whole number of words */
#define KNN_DROW  ((((KNN_D) + 1 + (KNN_VEC) - 1) / (KNN_VEC)) * (KNN_VEC))
#define KNN_W     ((KNN_DROW) / (KNN_VEC))     /* memory words per row = cycles per training point at II=W */

typedef ap_uint<32 * KNN_VEC> knn_word_t;

/* ---- reproduce the in-place copy quirk of the baseline select_3_nearest() ----------------------- */
#ifndef KNN_BASELINE_QUIRK
#define KNN_BASELINE_QUIRK 1  /* 1: same classes as the baseline when a true neighbour is training point 0 or 1
                                 0: return the true 3-NN (CP1 measured 0 of 3163 classes differ on WISDM K=3) */
#endif

/* ---- helpers ------------------------------------------------------------------------------------ */
static inline float knn_u2f(uint32_t u) { union { uint32_t u; float f; } c; c.u = u; return c.f; }
static inline uint32_t knn_f2u(float f) { union { uint32_t u; float f; } c; c.f = f; return c.u; }

/* ---- tops --------------------------------------------------------------------------------------- */
/* V0: naive port of the baseline (get_3_NN + select_3_nearest + plurality_voting_3) */
void knn_v0(const float *train, const float *queries, uint32_t *classes, int num_train, int num_queries);

/* V1: optimised (burst loads, fused distance + top-3 in registers, adder tree, dataflow) */
void knn_v1(const knn_word_t *train, const knn_word_t *queries, uint32_t *classes, int num_train, int num_queries);

#endif /* KNN_HLS_H */
