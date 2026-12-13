/*
 * knn_fx.h - CP3: kNN in fixed point (DT=3: 32-bit, DT=4: 16-bit).
 *
 * Data are loaded and min-max normalised in float exactly as in the original program; each feature
 * is then converted to a signed W-bit fixed-point number with FX_FRAC fraction bits
 * (round to nearest even, saturation to the W-bit range): q = sat_W(rint(x * 2^F)).
 * The training set is converted once (outside the timed passes); each query is converted after its
 * normalisation (inside the timed loop, as part of the streaming work).
 *
 * Distance arithmetic (squared Euclidean distance, no sqrt, as the professor's HLS defines and the CP2 kernel):
 *   FX_MODE 0  "wide accumulator": d = a - b exact, d*d exact, 64-bit accumulator
 *              (saturating; it never saturates for W=16). Only the conversion loses precision.
 *   FX_MODE 1  "all operations in the W-bit format": d = sat_W(a - b), p = sat_W((d*d) >> F)
 *              (truncation), acc = sat_W(acc + p). Every intermediate value is a W-bit Q number.
 *
 * Selection and voting keep the original program's rules (strict <, so the lower index wins a tie;
 * the same plurality voting functions), so with enough bits the classes equal the float version.
 *
 * FX_FRAC: compile-time (-DFX_FRAC=12) for timing builds, or the FX_FRAC environment variable when
 * the macro is not defined (accuracy sweeps without recompiling). FX_STATS=1 counts saturations.
 */
#ifndef KNN_FX_H
#define KNN_FX_H
#include "params.h"
#if DT >= 3
#include <stdint.h>
#include "types.h"

#if DT == 3
typedef int32_t fx_t;
#define FX_W 32
#else
typedef int16_t fx_t;
#define FX_W 16
#endif
#define FX_MAXV ((int64_t)(((uint64_t)1 << (FX_W - 1)) - 1))
#define FX_MINV (-FX_MAXV - 1)

#ifndef FX_MODE
#define FX_MODE 0
#endif
#ifndef FX_STATS
#define FX_STATS 0
#endif
#ifndef FX_BASELINE_QUIRK
#define FX_BASELINE_QUIRK 1   /* K=3: reproduce the in-place copy of select_3_nearest() (see knn_fx.c) */
#endif

#if FX_MODE == 0
typedef uint64_t fx_dist_t;
#else
typedef int64_t fx_dist_t;      /* holds a W-bit value */
#endif

typedef struct {
    fx_t f[NUM_FEATURES];
    CLASS_ID_TYPE c;
} FxPoint;

extern int fx_frac;                       /* fraction bits in use */
extern unsigned long long fx_sat_conv;    /* conversions that saturated */
extern unsigned long long fx_sat_dist;    /* FX_STATS: distance operations that saturated */
extern unsigned long long fx_ops_dist;    /* FX_STATS: distance operations */

int  fx_init(void);                       /* sets fx_frac (macro or env), returns it; -1 on error */
void fx_convert(const DATA_TYPE *x, fx_t *q, int nf);
void fx_convert_train(const Point *known, FxPoint *out, int n, int nf);
CLASS_ID_TYPE fx_classify_3(const fx_t *q, const FxPoint *train, int n, int nf);
CLASS_ID_TYPE fx_classify(const fx_t *q, K_TYPE k, int num_classes, const FxPoint *train, int n, int nf);

/* K=3 split over several workers (the two A9 cores of the ZedBoard app): each worker scans a range of the
   training set into its own top-3, ordered by (distance, index); the lists are merged and then finished
   with the original quirk and vote. Same classes as fx_classify_3 for any split. */
typedef struct { fx_dist_t d[3]; int ix[3]; } FxTop3;
void fx_top3_init(FxTop3 *t);
void fx_top3_scan(const fx_t *q, const FxPoint *train, int lo, int hi, int nf, FxTop3 *t);
void fx_top3_merge(FxTop3 *out, const FxTop3 *in);
CLASS_ID_TYPE fx_top3_finish(const FxTop3 *t, const FxPoint *train);
#ifndef KNN_QB
#define KNN_QB 0
#endif
#ifndef KNN_QB_NOUNROLL
#define KNN_QB_NOUNROLL 0
#endif
#if KNN_QB   /* CP3 query blocking: nb <= KNN_QB queries per pass over the training set (every format) */
void fx_classify_block_3(fx_t (*qs)[NUM_FEATURES], int nb, const FxPoint *train, int n, int nf, CLASS_ID_TYPE *out);
#endif

#endif /* DT >= 3 */
#endif
