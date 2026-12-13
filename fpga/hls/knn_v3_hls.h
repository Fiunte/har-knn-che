/**
 *  knn_v3 (CP3 ideas C2-C4) - fixed-point kNN kernel, word-level pipeline, several queries per pass, one or two
 *  training ports. Same task and results as knn_v2 / knn_fx.c mode 0 (K=3, exact integer squared distance,
 *  plurality vote of 3, the baseline's in-place copy quirk).
 *
 *  knn_v2 computes one whole row per II=11 cycles with 43 multipliers. knn_v3 consumes ONE 64-bit training word
 *  per cycle (II=1) and compares it with KNN_NQ queries at once: per query, KNN_TL multipliers, a KNN_TL-input
 *  adder tree and an accumulator; the top-3 insert happens on the last word of a row. The training set streams by
 *  once per group of KNN_NQ queries, so the time per query is n * KNN_TWPR / (KNN_NQ * KNN_PORTS) cycles
 *  (WISDM: knn_v2 81.2 k; knn_v3 TW=10, NQ=32: 1.85 k).
 *
 *  Parameters (hls_config_v3*.cfg):
 *    KNN_TW     training slot width: 16 = knn_v2 rows (Q3.13, 4 per word, 11 words per WISDM row), or
 *               10 = decimal rows (har-knn FX_DEC=1: the normalised training values are exactly k/1000, k = 0..1000,
 *               stored as k, 6 per word, 8 words per row; queries use the scale 1000 * 2^KNN_DECS and a training
 *               value counts as k << KNN_DECS, exactly as knn_fx.c)
 *    KNN_NQ     queries per pass (multipliers: KNN_TL * KNN_NQ * KNN_PORTS DSP48s; the xc7z020 has 220)
 *    KNN_PORTS  1, or 2: rows [0, nA) arrive on gmem0 and [nA, n) on gmem2 (nA = KNN_V3_NA(n)), each half with its
 *               own top 3; the lists are merged in (distance, index) order, which is the serial result
 *
 *  DDR layout (64-bit words, little-endian lanes):
 *    training row = KNN_TWPR words; slot s = word s / KNN_TL, lane s % KNN_TL, bits [TW*lane + TW-1 : TW*lane];
 *                   slots 0..42 features, slot 43 class id, rest 0
 *    query row    = KNN_TWPR groups of KNN_QWPJ words: group j holds the KNN_TL 16-bit query slots that meet
 *                   training word j (slot j*KNN_TL + l in bits [16*l + 15 : 16*l] of the 64*KNN_QWPJ-bit group);
 *                   slots >= 43 are 0
 */
#ifndef KNN_V3_HLS_H
#define KNN_V3_HLS_H

#include <stdint.h>
#include "ap_int.h"

#ifndef KNN_D
#define KNN_D 43
#endif
#ifndef KNN_N_MAX
#define KNN_N_MAX 8192
#endif
#ifndef KNN_M_MAX
#define KNN_M_MAX 4096
#endif
#ifndef KNN_TW
#define KNN_TW 10
#endif
#ifndef KNN_DECS
#define KNN_DECS 4
#endif
#ifndef KNN_NQ
#define KNN_NQ 1
#endif
#ifndef KNN_NQ_LUT
#define KNN_NQ_LUT 0     /* CP3: the last KNN_NQ_LUT queries of a group square in LUTs instead of DSP48s */
#endif
#if KNN_NQ_LUT > KNN_NQ
#error "KNN_NQ_LUT must not exceed KNN_NQ"
#endif
#ifndef KNN_PORTS
#define KNN_PORTS 1
#endif
#ifndef KNN_BASELINE_QUIRK
#define KNN_BASELINE_QUIRK 1
#endif
#if KNN_TW != 16 && KNN_TW != 10
#error "KNN_TW must be 16 (Q3.13 rows) or 10 (decimal rows)"
#endif
#if KNN_PORTS != 1 && KNN_PORTS != 2
#error "KNN_PORTS must be 1 or 2"
#endif

#define KNN_QW    16                                            /* query slot width */
#define KNN_TL    (64 / KNN_TW)                                 /* training slots per word (16: 4, 10: 6) */
#define KNN_TWPR  ((KNN_D + 1 + KNN_TL - 1) / KNN_TL)           /* training words per row (11 or 8) */
#define KNN_QWPJ  ((KNN_TL * KNN_QW + 63) / 64)                 /* query words per training word (1 or 2) */
#define KNN_QWPR  (KNN_TWPR * KNN_QWPJ)                         /* query words per row (11 or 16) */
#define KNN_LBL_LANE (KNN_D - (KNN_TWPR - 1) * KNN_TL)          /* lane of the class id in the last word */
#define KNN_V3_NA(n) (((n) + 1) / 2)                            /* rows on gmem0 when KNN_PORTS == 2 */

typedef ap_uint<64> knn_word_t;

#if KNN_PORTS == 2
void knn_v3(const knn_word_t *train, const knn_word_t *train_b, const knn_word_t *queries, uint32_t *classes,
            int num_train, int num_queries);
#else
void knn_v3(const knn_word_t *train, const knn_word_t *queries, uint32_t *classes, int num_train, int num_queries);
#endif

#endif
