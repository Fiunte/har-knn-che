/**
 *  knn_v2 (Checkpoint 3) - fixed-point kNN kernel, common definitions.
 *
 *  Same task as knn_v1 (K=3, squared Euclidean distance, plurality vote of 3, the baseline's in-place copy
 *  quirk), but the features are W-bit signed fixed-point numbers with F fraction bits, computed by the host
 *  exactly as the CPU version does (har-knn knn_fx.c: q = sat_W(rint(x * 2^F))).
 *
 *  DDR layout: rows of KNN_FX_DROW W-bit slots, packed little-endian into 64-bit words
 *  (lane l of a word = slot word*KNN_FX_L + l, bits [W*l+W-1 : W*l]).
 *    slots [0 .. KNN_D-1]  features (two's complement, W bits)
 *    slot  [KNN_D]         class id (raw, training rows only)
 *    slots [KNN_D+1 ..]    zero padding up to a whole number of words
 *  W=16: 4 features per 64-bit HP beat, so 11 words per WISDM row and II=11, half of knn_v1's II=22.
 *  W=32: 2 features per beat (II=22, as knn_v1); built only to compare resources.
 *
 *  Arithmetic, bit-exact with knn_fx.c:
 *    KNN_FX_MODE 0: d = a - b (W+1 bits), d*d exact, sum exact, saturated to 64 bits (never for W=16)
 *    KNN_FX_MODE 1: d = sat_W(a-b), p = sat_W((d*d) >> F), dist = sat_W(sum p)
 *                   (the C code saturates after every add; all p >= 0, so that equals one final saturation)
 */
#ifndef KNN_FX_HLS_H
#define KNN_FX_HLS_H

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
#ifndef KNN_FXW
#define KNN_FXW 16             /* bits per feature: 16 or 32 */
#endif
#ifndef KNN_FXF
#define KNN_FXF 13             /* fraction bits: Q3.13 (mode 0, chosen in cp3/); mode 1 uses Q4.12 (-DKNN_FXF=12); the mode 0 datapath does not depend on F */
#endif
#ifndef KNN_FX_MODE
#define KNN_FX_MODE 0
#endif
#ifndef KNN_BASELINE_QUIRK
#define KNN_BASELINE_QUIRK 1
#endif

#define KNN_FX_L     (64 / KNN_FXW)                                         /* slots per 64-bit word */
#define KNN_FX_DROW  ((((KNN_D) + 1 + KNN_FX_L - 1) / KNN_FX_L) * KNN_FX_L)   /* slots per row */
#define KNN_FX_WPR   (KNN_FX_DROW / KNN_FX_L)                                /* words per row = II */

typedef ap_uint<64> knn_fx_word_t;

void knn_v2(const knn_fx_word_t *train, const knn_fx_word_t *queries, uint32_t *classes,
            int num_train, int num_queries);

#endif
