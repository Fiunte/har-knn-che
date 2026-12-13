/* knn_fx.c - CP3 fixed-point kNN (see knn_fx.h). Compiled only for DT=3 (32-bit) and DT=4 (16-bit). */
#include "knn_fx.h"
#if DT >= 3
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _OPENMP
#include <omp.h>
#endif

/* -DFIXED_NF: number of features known at compile time, as in knn.c (CP1's best builds use it) */
#if defined(FIXED_NF)
#define FX_NF(nf) (NUM_FEATURES)
#else
#define FX_NF(nf) (nf)
#endif

#ifdef FX_FRAC
int fx_frac = FX_FRAC;
#define FXF FX_FRAC              /* compile-time shift */
#else
int fx_frac = -1;
#define FXF fx_frac              /* run-time shift (accuracy sweeps) */
#endif
unsigned long long fx_sat_conv = 0, fx_sat_dist = 0, fx_ops_dist = 0;

int fx_init(void) {
#ifndef FX_FRAC
    const char *e = getenv("FX_FRAC");
    if (!e) { fprintf(stderr, "FX_FRAC not set (macro or environment variable)\n"); return -1; }
    fx_frac = atoi(e);
#endif
    if (fx_frac < 0 || fx_frac > FX_W - 1) { fprintf(stderr, "FX_FRAC=%d out of range\n", fx_frac); return -1; }
#if KNN_FAST_CVT
    {   /* vcvtr rounds in the FPSCR mode: it must be round to nearest (RMode, bits 23:22, = 0) */
        uint32_t fpscr;
        __asm__ volatile ("vmrs %0, fpscr" : "=r"(fpscr));
        if ((fpscr >> 22) & 3U) { fprintf(stderr, "KNN_FAST_CVT: FPSCR rounding mode is not round to nearest\n"); return -1; }
    }
#endif
    return fx_frac;
}

#ifndef KNN_FAST_CVT
#define KNN_FAST_CVT 0
#endif
#if KNN_FAST_CVT
#if !(defined(__arm__) && defined(__ARM_FP) && (__ARM_FP & 8))
#error "KNN_FAST_CVT is for the ARM VFP with double precision (vcvtr.s32.f64)"
#endif
#if FX_W != 16
#error "KNN_FAST_CVT: 16-bit formats only (the int32 saturation of vcvtr must lie outside the fixed-point range)"
#endif
/* CP3 (Cortex-A9): rint() is a software routine in newlib, because ARMv7 has no vrint. vcvtr converts a double
   to int32 in the FPSCR rounding mode, which is round to nearest even after reset (fx_init checks it): the same
   integer as rint() for |v| < 2^31, and its int32 saturation lies outside the 16-bit range, so the clamps below
   return exactly what the rint() versions return. */
static inline fx_t fx_cvtr_sat(double v) {
    int32_t i;
    float s;
    __asm__ ("vcvtr.s32.f64 %1, %P2\n\tvmov %0, %1" : "=r"(i), "=&t"(s) : "w"(v));
    if (i > FX_MAXV) { fx_sat_conv++; return (fx_t) FX_MAXV; }
    if (i < FX_MINV) { fx_sat_conv++; return (fx_t) FX_MINV; }
    return (fx_t) i;
}
#endif

static inline fx_t fx_from(DATA_TYPE x) {
#if KNN_FAST_CVT
    return fx_cvtr_sat((double) x * (double) (1LL << FXF));
#else
    double v = rint((double) x * (double) (1LL << FXF));   /* exact scaling, round to nearest even */
    if (v > (double) FX_MAXV) { fx_sat_conv++; return (fx_t) FX_MAXV; }
    if (v < (double) FX_MINV) { fx_sat_conv++; return (fx_t) FX_MINV; }
    return (fx_t) v;
#endif
}

#ifndef FX_DEC
#define FX_DEC 0      /* 1: decimal scale (CP3 idea C2), see fx_from_train */
#endif
#ifndef FX_DECS
#define FX_DECS 4     /* extra binary digits of the queries in decimal mode: query scale 1000 * 2^FX_DECS */
#endif
#if FX_DEC
#if FX_MODE != 0
#error "FX_DEC is defined for mode 0 (exact integer distance)"
#endif
/* Decimal scale: the normalised training values are exactly k/1000 with k in 0..1000 (checked on both data sets),
   so k = rint(1000 x) holds them with no error in 10 bits (6 per 64-bit word on the FPGA). The queries are
   normalised at run time and are not decimal: they get 1000 * 2^FX_DECS. A training value is stored as
   k * 2^FX_DECS, so both use the same scale and the mode 0 distance is unchanged (an integer scale factor
   cannot change the order of the distances). */
static inline fx_t fx_from_train(DATA_TYPE x) {
    double k = rint((double) x * 1000.0);
    double v = k * (double) (1 << FX_DECS);
    if (v > (double) FX_MAXV) { fx_sat_conv++; return (fx_t) FX_MAXV; }
    if (v < (double) FX_MINV) { fx_sat_conv++; return (fx_t) FX_MINV; }
    return (fx_t) v;
}
#define FX_FROM_Q(x) fx_from_dec_q(x)
static inline fx_t fx_from_dec_q(DATA_TYPE x) {
#if KNN_FAST_CVT
    return fx_cvtr_sat((double) x * 1000.0 * (double) (1 << FX_DECS));
#else
    double v = rint((double) x * 1000.0 * (double) (1 << FX_DECS));
    if (v > (double) FX_MAXV) { fx_sat_conv++; return (fx_t) FX_MAXV; }
    if (v < (double) FX_MINV) { fx_sat_conv++; return (fx_t) FX_MINV; }
    return (fx_t) v;
#endif
}
#else
#define FX_FROM_Q(x) fx_from(x)
#define fx_from_train(x) fx_from(x)
#endif

#ifndef FX_EA
#define FX_EA 0       /* early abandoning in the K=3 paths: check every FX_EA features (0 = off) */
#endif
#ifndef FX_ORDER
#define FX_ORDER 0    /* 1: store and compare the features in order of decreasing training variance */
#endif
#ifndef FX_BLK
#define FX_BLK 0      /* CP3: blocked training set, FX_BLK points per block, one double lane per point (see the end) */
#endif
#if FX_BLK
static CLASS_ID_TYPE fxb_classify(const fx_t *q, const FxPoint *train, int n, int nf, int num_classes);
#endif
#if FX_EA && FX_STATS
#error "FX_EA is for timing builds (FX_STATS counts every operation)"
#endif
#if FX_ORDER
/* Feature order: decreasing variance of the training set, so that early abandoning stops sooner. Exact in
   fixed point: the distance is an integer sum (mode 1: sum of capped terms, one final saturation), so the order
   of the additions cannot change it. Set by the first fx_convert_train(); queries converted before that call
   would keep the file order, so every program converts the training set first. */
static int fx_perm[NUM_FEATURES];
static int fx_perm_ready = 0;
static void fx_make_order(const Point *known, int n, int nf) {
    double var[NUM_FEATURES];
    for (int j = 0; j < nf; j++) {
        double s1 = 0.0, s2 = 0.0;
        for (int i = 0; i < n; i++) { double v = (double) known[i].features[j]; s1 += v; s2 += v * v; }
        var[j] = s2 / n - (s1 / n) * (s1 / n);
        fx_perm[j] = j;
    }
    for (int a = 1; a < nf; a++)                       /* insertion sort: decreasing variance, ties by index */
        for (int b = a; b > 0 && var[fx_perm[b]] > var[fx_perm[b - 1]]; b--) {
            int t = fx_perm[b]; fx_perm[b] = fx_perm[b - 1]; fx_perm[b - 1] = t;
        }
    fx_perm_ready = 1;
}
#endif

void fx_convert(const DATA_TYPE *x, fx_t *q, int nf) {
#if FX_ORDER
    if (fx_perm_ready) { for (int j = 0; j < nf; j++) q[j] = FX_FROM_Q(x[fx_perm[j]]); return; }
#endif
    for (int j = 0; j < nf; j++) q[j] = FX_FROM_Q(x[j]);
}

#include "knn_pca.h"
#if KNN_PCA && FX_MODE != 0
#error "KNN_PCA in fixed point needs mode 0 (exact integer squared distance)"
#endif
#if KNN_PCA && FX_STATS
#error "KNN_PCA skips distances: no FX_STATS"
#endif
#if KNN_PCA
static PcaModel fx_pca_m;
static inline void fx_pca_query(const fx_t *q, double *pq) {
    double qd[PCA_D];
    for (int j = 0; j < PCA_D; j++) qd[j] = (double) q[j];
    pca_project(&fx_pca_m, qd, pq);
}
#endif

void fx_convert_train(const Point *known, FxPoint *out, int n, int nf) {
#if FX_ORDER
    if (!fx_perm_ready) fx_make_order(known, n, nf);
#endif
    for (int i = 0; i < n; i++) {
#if FX_DEC
  #if FX_ORDER
        for (int j = 0; j < nf; j++) out[i].f[j] = fx_from_train(known[i].features[fx_perm[j]]);
  #else
        for (int j = 0; j < nf; j++) out[i].f[j] = fx_from_train(known[i].features[j]);
  #endif
#else
        fx_convert(known[i].features, out[i].f, nf);
#endif
        out[i].c = known[i].classification_id;
    }
#if KNN_PCA   /* bound on the integer vectors: it bounds the exact integer distance */
    {
        double *X = (double *) malloc((size_t) n * PCA_D * sizeof(double));
        for (int i = 0; i < n; i++) for (int j = 0; j < PCA_D; j++) X[(size_t) i * PCA_D + j] = (double) out[i].f[j];
        pca_build(&fx_pca_m, X, n);
        free(X);
    }
#endif
}

/* squared distance between the query and one training row */
static inline fx_dist_t fx_dist(const fx_t *a, const fx_t *b, int nf) {
    nf = FX_NF(nf);
#if FX_MODE == 0
    uint64_t acc = 0;
    for (int j = 0; j < nf; j++) {
        int64_t d = (int64_t) a[j] - (int64_t) b[j];
        uint64_t p = (uint64_t) (d * d);            /* |d| < 2^W, so d*d < 2^(2W) fits for W <= 32 */
  #if FX_W == 16
        acc += p;                                   /* < 43 or 90 x 2^32: never overflows */
  #else
        uint64_t s = acc + p;
        if (s < acc) { s = UINT64_MAX;
    #if FX_STATS
            fx_sat_dist++;
    #endif
        }
        acc = s;
  #endif
    }
  #if FX_STATS
    fx_ops_dist += nf;
  #endif
    return acc;
#elif !FX_STATS /* FX_MODE 1, fast form: same result as the per-operation form below */
    /* Every term p is >= 0, so the running saturating sum acc = min(MAX, acc + p) equals min(MAX, sum of p):
       once it reaches MAX it stays there. One saturation at the end gives the same distance and lets the
       compiler vectorise the loop. Checked bit-exact against the per-operation form (FX_STATS=1 builds, which
       also count the saturations). */
  #if FX_W == 16
    int32_t acc = 0;                                /* nf x (2^15 - 1) < 2^31 */
    for (int j = 0; j < nf; j++) {
        int32_t d = (int32_t) a[j] - (int32_t) b[j];
        d = d > FX_MAXV ? FX_MAXV : d;
        d = d < FX_MINV ? FX_MINV : d;
        int32_t p = (d * d) >> FXF;                 /* d*d <= 2^30 */
        acc += p > FX_MAXV ? FX_MAXV : p;
    }
  #else
    int64_t acc = 0;                                /* nf x (2^31 - 1) < 2^63 */
    for (int j = 0; j < nf; j++) {
        int64_t d = (int64_t) a[j] - (int64_t) b[j];
        d = d > FX_MAXV ? FX_MAXV : d;
        d = d < FX_MINV ? FX_MINV : d;
        int64_t p = (int64_t) (((uint64_t) (d * d)) >> FXF);   /* d*d <= 2^62 */
        acc += p > FX_MAXV ? FX_MAXV : p;
    }
  #endif
    return acc > FX_MAXV ? FX_MAXV : acc;
#else /* FX_MODE 1, per-operation form: every intermediate value is a W-bit Q number (saturating) */
    int64_t acc = 0;
    for (int j = 0; j < nf; j++) {
        int64_t d = (int64_t) a[j] - (int64_t) b[j];
        if (d > FX_MAXV) d = FX_MAXV; else if (d < FX_MINV) d = FX_MINV;
        int64_t p;
  #if FX_W == 16
        p = (d * d) >> FXF;                         /* d*d < 2^30 */
  #else
        p = (int64_t) (((uint64_t) (d * d)) >> FXF); /* d*d <= 2^62 */
  #endif
        if (p > FX_MAXV) p = FX_MAXV;
        acc += p;
        if (acc > FX_MAXV) {
            acc = FX_MAXV;
  #if FX_STATS
            fx_sat_dist++;
  #endif
        }
    }
  #if FX_STATS
    fx_ops_dist += nf;
  #endif
    return acc;
#endif
}

#if FX_EA
/* Early abandoning: the squared distance accumulated FX_EA features at a time. As soon as the partial
   distance (saturated like the final one in mode 1) reaches `limit`, it is returned: every term is >= 0, so the
   final distance would be at least as large and the point could not enter the top 3. Otherwise the exact
   distance is returned. The callers choose `limit` so that an abandoned point is never inserted. */
static inline fx_dist_t fx_dist_ea(const fx_t *a, const fx_t *b, int nf, fx_dist_t limit) {
    nf = FX_NF(nf);
  #if FX_MODE == 0
    uint64_t acc = 0;
    for (int j0 = 0; j0 < nf; j0 += FX_EA) {
        const int j1 = (j0 + FX_EA < nf) ? j0 + FX_EA : nf;
    #if FX_W == 16
        for (int j = j0; j < j1; j++) { int64_t d = (int64_t) a[j] - (int64_t) b[j]; acc += (uint64_t) (d * d); }
    #else
        for (int j = j0; j < j1; j++) {
            int64_t d = (int64_t) a[j] - (int64_t) b[j];
            uint64_t s = acc + (uint64_t) (d * d);
            acc = (s < acc) ? UINT64_MAX : s;
        }
    #endif
        if (acc >= limit) return acc;
    }
    return acc;
  #else
    #if FX_W == 16
    int32_t acc = 0;
    #else
    int64_t acc = 0;
    #endif
    for (int j0 = 0; j0 < nf; j0 += FX_EA) {
        const int j1 = (j0 + FX_EA < nf) ? j0 + FX_EA : nf;
        for (int j = j0; j < j1; j++) {
    #if FX_W == 16
            int32_t d = (int32_t) a[j] - (int32_t) b[j];
            d = d > FX_MAXV ? FX_MAXV : d;
            d = d < FX_MINV ? FX_MINV : d;
            int32_t p = (d * d) >> FXF;
    #else
            int64_t d = (int64_t) a[j] - (int64_t) b[j];
            d = d > FX_MAXV ? FX_MAXV : d;
            d = d < FX_MINV ? FX_MINV : d;
            int64_t p = (int64_t) (((uint64_t) (d * d)) >> FXF);
    #endif
            acc += p > FX_MAXV ? FX_MAXV : p;
        }
        const fx_dist_t sat = acc > FX_MAXV ? FX_MAXV : acc;
        if (sat >= limit) return sat;
    }
    return acc > FX_MAXV ? FX_MAXV : acc;
  #endif
}
#endif

/* same voting rules as plurality_voting_3 / plurality_voting in knn.c (the baseline's tie quirk included) */
static CLASS_ID_TYPE vote_3(CLASS_ID_TYPE ids0, CLASS_ID_TYPE ids1, CLASS_ID_TYPE ids2) {
    CLASS_ID_TYPE c = ids0;
    if (ids0 == ids2) c = ids0;
    else if (ids1 == ids2) c = ids1;
    return c;
}

static CLASS_ID_TYPE vote_k(K_TYPE k, const CLASS_ID_TYPE *ids, int num_classes) {
    K_TYPE histogram[NUM_CLASSES];
    for (int i = 0; i < num_classes; i++) histogram[i] = 0;
    for (int i = 0; i < k; i++) histogram[(int) ids[i]] += 1;
    CLASS_ID_TYPE c = ids[0];
    K_TYPE max = 1;
    for (int i = 0; i < num_classes; i++)
        if (histogram[i] > max) { max = histogram[i]; c = (CLASS_ID_TYPE) i; }
    return c;
}

/* K=3: same selection as select_3_nearest (sort the first 3, then strict < insertion).
   OpenMP builds (-fopenmp): every thread keeps a top-3 of its chunk in (distance, index) order and the lists
   are merged (same classes for any number of threads, as the OpenMP path of knn.c). FX_STATS counters are
   only exact in serial builds. */
#ifdef _OPENMP
CLASS_ID_TYPE fx_classify_3(const fx_t *q, const FxPoint *train, int n, int nf) {
#if FX_BLK
    return fxb_classify(q, train, n, nf, NUM_CLASSES);
#endif
    FxTop3 all;
    fx_top3_init(&all);
    #pragma omp parallel
    {
        FxTop3 t;
        const int nt = omp_get_num_threads(), id = omp_get_thread_num();   /* contiguous chunk per thread */
        fx_top3_init(&t);
        fx_top3_scan(q, train, (int) ((long) n * id / nt), (int) ((long) n * (id + 1) / nt), nf, &t);
        #pragma omp critical(fx_top3_reduce)
        fx_top3_merge(&all, &t);
    }
    return fx_top3_finish(&all, train);
}
#else
CLASS_ID_TYPE fx_classify_3(const fx_t *q, const FxPoint *train, int n, int nf) {
#if FX_BLK
    return fxb_classify(q, train, n, nf, NUM_CLASSES);
#endif
    fx_dist_t md1 = fx_dist(q, train[0].f, nf), md2 = fx_dist(q, train[1].f, nf), md3 = fx_dist(q, train[2].f, nf), t;
    int di1 = 0, di2 = 1, di3 = 2, ti;
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
    if (md2 > md3) { t = md2; md2 = md3; md3 = t; ti = di2; di2 = di3; di3 = ti; }
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
#if KNN_PCA   /* blocks of 8 points, first-level bounds in SIMD, then the survivors in index order (see knn.c) */
    double pq[PCA_R];
    fx_pca_query(q, pq);
    for (int b = 0; b < n; b += 8) {
        double lb[8];
        unsigned m = pca_block_mask(pq, fx_pca_m.pxT + (size_t) (b / 8) * KNN_PCA * 8, (double) md3, lb);
        if (b == 0) m &= ~7u;                                    /* points 0..2 are already in */
        if (b + 8 > n) m &= (1u << (n - b)) - 1u;
        while (m) {
            const int l = __builtin_ctz(m), i = b + l;
            m &= m - 1u;
            if (pca_prune_l2(pq, fx_pca_m.px + (size_t) i * PCA_R, lb[l], (double) md3)) continue;
#else
    for (int i = 3; i < n; i++) {
        {
#endif
#if FX_EA
        fx_dist_t d = fx_dist_ea(q, train[i].f, nf, md3);   /* abandoned: d >= md3, never inserted (strict <) */
#else
        fx_dist_t d = fx_dist(q, train[i].f, nf);
#endif
        if (d < md1)      { md3 = md2; di3 = di2; md2 = md1; di2 = di1; md1 = d; di1 = i; }
        else if (d < md2) { md3 = md2; di3 = di2; md2 = d; di2 = i; }
        else if (d < md3) { md3 = d; di3 = i; }
        }
    }
#if FX_BASELINE_QUIRK
    /* select_3_nearest() copies the winners into slots 0..2 of the same array, in place: a winner that is
       training point 0 or 1 is read after its slot was overwritten. Reproduce it (as KNN_BASELINE_QUIRK does in
       the CP2 kernels), so fixed point and float differ only through the arithmetic. */
    CLASS_ID_TYPE s0 = train[di1].c;
    CLASS_ID_TYPE s1 = (di2 == 0) ? s0 : train[di2].c;
    CLASS_ID_TYPE s2 = (di3 == 0) ? s0 : (di3 == 1) ? s1 : train[di3].c;
    return vote_3(s0, s1, s2);
#else
    return vote_3(train[di1].c, train[di2].c, train[di3].c);
#endif
}
#endif /* _OPENMP */

/* ---- K=3 split (see knn_fx.h): total order (distance, index), as the OpenMP path of knn.c ---- */
static inline int fx_lex_less(fx_dist_t da, int ia, fx_dist_t db, int ib) {
    return (da < db) || (da == db && ia < ib);
}
#if FX_MODE == 0
#define FX_DIST_BIG UINT64_MAX
#else
#define FX_DIST_BIG INT64_MAX
#endif
void fx_top3_init(FxTop3 *t) {
    const fx_dist_t big = FX_DIST_BIG;
    for (int m = 0; m < 3; m++) { t->d[m] = big; t->ix[m] = INT32_MAX; }   /* (big, INT32_MAX) loses to any real pair */
}
static inline void fx_top3_insert(FxTop3 *t, fx_dist_t nd, int ni) {
    if (!fx_lex_less(nd, ni, t->d[2], t->ix[2])) return;
    if (fx_lex_less(nd, ni, t->d[1], t->ix[1])) {
        t->d[2] = t->d[1]; t->ix[2] = t->ix[1];
        if (fx_lex_less(nd, ni, t->d[0], t->ix[0])) { t->d[1] = t->d[0]; t->ix[1] = t->ix[0]; t->d[0] = nd; t->ix[0] = ni; }
        else                                        { t->d[1] = nd; t->ix[1] = ni; }
    } else { t->d[2] = nd; t->ix[2] = ni; }
}
void fx_top3_scan(const fx_t *q, const FxPoint *train, int lo, int hi, int nf, FxTop3 *t) {
#if KNN_PCA
    double pq[PCA_R];
    fx_pca_query(q, pq);
#endif
    for (int i = lo; i < hi; i++) {
#if KNN_PCA   /* bound (with margin) above d[2]: d > d[2], the point cannot enter in (distance, index) order */
        if (pca_prune(pq, fx_pca_m.px + (size_t) i * PCA_R, (double) t->d[2])) continue;
#endif
#if FX_EA
        /* (d, i) enters only if d < d[2], or d == d[2] and i < ix[2]: abandon at d[2], or above it if i < ix[2].
           (d[2] = the "big" sentinel only before 3 real points: no real distance in mode 1 reaches it, and in
           mode 0 one that does is saturated, so the returned value is the final one.) */
        fx_dist_t lim = t->d[2];
        if (i < t->ix[2] && lim < FX_DIST_BIG) lim++;
        fx_top3_insert(t, fx_dist_ea(q, train[i].f, nf, lim), i);
#else
        fx_top3_insert(t, fx_dist(q, train[i].f, nf), i);
#endif
    }
}
void fx_top3_merge(FxTop3 *out, const FxTop3 *in) {
    for (int m = 0; m < 3; m++) fx_top3_insert(out, in->d[m], in->ix[m]);
}
CLASS_ID_TYPE fx_top3_finish(const FxTop3 *t, const FxPoint *train) {
#if FX_BASELINE_QUIRK
    CLASS_ID_TYPE s0 = train[t->ix[0]].c;
    CLASS_ID_TYPE s1 = (t->ix[1] == 0) ? s0 : train[t->ix[1]].c;
    CLASS_ID_TYPE s2 = (t->ix[2] == 0) ? s0 : (t->ix[2] == 1) ? s1 : train[t->ix[2]].c;
    return vote_3(s0, s1, s2);
#else
    return vote_3(train[t->ix[0]].c, train[t->ix[1]].c, train[t->ix[2]].c);
#endif
}

/* generic K: same selection as select_k_nearest (selection sort with swaps on the distance array) */
CLASS_ID_TYPE fx_classify(const fx_t *q, K_TYPE k, int num_classes, const FxPoint *train, int n, int nf) {
#if FX_BLK
    (void) k;                                    /* k == K (main.c) */
    return fxb_classify(q, train, n, nf, num_classes);
#endif
    static fx_dist_t dist[NUM_KNOWN_POINTS];
    static CLASS_ID_TYPE cls[NUM_KNOWN_POINTS];
#ifdef _OPENMP
    #pragma omp parallel for schedule(static)
#endif
    for (int i = 0; i < n; i++) { dist[i] = fx_dist(q, train[i].f, nf); cls[i] = train[i].c; }
    for (int i = 0; i < k; i++) {
        fx_dist_t mn = dist[i]; int idx = i;
        for (int j = i + 1; j < n; j++)
            if (dist[j] < mn) { mn = dist[j]; idx = j; }
        if (idx != i) {
            fx_dist_t td = dist[idx]; CLASS_ID_TYPE tc = cls[idx];
            dist[idx] = dist[i]; cls[idx] = cls[i];
            dist[i] = td; cls[i] = tc;
        }
    }
    return vote_k(k, cls, num_classes);
}

#if FX_BLK
/* ---- CP3: blocked training set in fixed point (FX_BLK=B; the fixed-point counterpart of KNN_BLK in knn_blk.h) ----
   The training rows are copied once (lazily, at the first query: main.c's untimed warm-up) into blocks of B points,
   feature-major, T[block][feature][B], as doubles; one SIMD lane per training point, so one query at a time
   (streaming). In 16-bit mode 0 every difference (< 2^17), square (< 2^34) and sum (< 2^40) is an integer that a
   double holds exactly, whatever the evaluation order or FMA contraction: each lane is the exact mode 0 distance.
   Scans are ascending with strict '<' (a later point never wins a tie); parts (OpenMP: contiguous ranges of
   blocks per thread) are merged in (distance, index) order. K=3: fx_top3_finish (quirk + vote); other K: the K
   nearest in (distance, index) order and vote_k. FX_EA=E: a block is abandoned when, after a multiple of E
   features, no lane's partial sum is below the current K-th distance (every term is >= 0). */
#if FX_MODE != 0 || FX_W != 16
#error "FX_BLK: 16-bit mode 0 only (exact in double lanes)"
#endif
#if KNN_PCA || KNN_QB
#error "FX_BLK: not with KNN_PCA or KNN_QB"
#endif
#include <string.h>
#ifndef KNN_VBYTES
#define KNN_VBYTES 32
#endif
#define FXB_L  (KNN_VBYTES / 8)                              /* double lanes per vector */
#define FXB_NV (FX_BLK / FXB_L)
typedef double    fxb_vec  __attribute__((vector_size(KNN_VBYTES)));
typedef long long fxb_ivec __attribute__((vector_size(KNN_VBYTES)));
static struct { const FxPoint *train; int n, nb; double *T; void *raw; } fxb;

static void fxb_prepare(const FxPoint *train, int n) {
    _Static_assert(FX_BLK % FXB_L == 0, "FX_BLK must be a multiple of the double lanes per vector");
    const int nb = (n + FX_BLK - 1) / FX_BLK;
    const size_t bytes = (size_t) nb * NUM_FEATURES * FX_BLK * sizeof(double);
    void *raw = malloc(bytes + 64);                            /* manual 64-byte alignment (no posix_memalign */
    if (!raw) { fprintf(stderr, "FX_BLK: out of memory\n"); exit(1); }   /* in the ARM BSP's newlib) */
    free(fxb.raw);
    fxb.raw = raw; fxb.T = (double *) (((uintptr_t) raw + 63) & ~(uintptr_t) 63);
    fxb.train = train; fxb.n = n; fxb.nb = nb;
    memset(fxb.T, 0, bytes);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < NUM_FEATURES; j++)
            fxb.T[((size_t) (i / FX_BLK) * NUM_FEATURES + j) * FX_BLK + i % FX_BLK] = (double) train[i].f[j];
}
static inline int fxb_any(const fxb_vec *acc, const fxb_vec *thrv) {   /* by pointer: no vector ABI warning */
    fxb_ivec m = acc[0] < *thrv;
#pragma GCC unroll 16
    for (int v = 1; v < FXB_NV; v++) m |= acc[v] < *thrv;
    long long r = 0;
    for (int l = 0; l < FXB_L; l++) r |= m[l];
    return r != 0;
}
/* the B distances of one block, in out[]; 0 when no lane is below thr (the block cannot change the list) */
static inline int fxb_block(const double *q, const double *Tb, int nf, double thr, double *out) {
    fxb_vec acc[FXB_NV];
    const fxb_vec thrv = (fxb_vec) {0} + thr;
#pragma GCC unroll 16
    for (int v = 0; v < FXB_NV; v++) acc[v] = (fxb_vec) {0};
#if FX_EA
    for (int j0 = 0; j0 < nf; j0 += FX_EA) {
        const int j1 = (j0 + FX_EA < nf) ? j0 + FX_EA : nf;
#else
    {
        const int j0 = 0, j1 = nf;
#endif
        for (int j = j0; j < j1; j++) {
            const double qj = q[j];
            const fxb_vec *t = (const fxb_vec *) (Tb + (size_t) j * FX_BLK);
#pragma GCC unroll 16
            for (int v = 0; v < FXB_NV; v++) { fxb_vec d = qj - t[v]; acc[v] += d * d; }
        }
#if FX_EA
        if (j1 < nf && !fxb_any(acc, &thrv)) return 0;
#endif
    }
    if (!fxb_any(acc, &thrv)) return 0;
#pragma GCC unroll 16
    for (int v = 0; v < FXB_NV; v++) ((fxb_vec *) out)[v] = acc[v];
    return 1;
}
/* scan blocks [b0, b1): K-list (bd, bi), ascending, strict '<' */
static inline void fxb_scan(const double *qd, int b0, int b1, int nf, double *bd, int *bi) {
    double out[FX_BLK] __attribute__((aligned(64)));
    for (int b = b0; b < b1; b++) {
        if (!fxb_block(qd, fxb.T + (size_t) b * NUM_FEATURES * FX_BLK, nf, bd[K - 1], out)) continue;
        const int i0 = b * FX_BLK, nl = (fxb.n - i0 < FX_BLK) ? fxb.n - i0 : FX_BLK;
        for (int l = 0; l < nl; l++) {
            const double d = out[l];
            if (!(d < bd[K - 1])) continue;
            int p = K - 1;
            while (p > 0 && d < bd[p - 1]) { bd[p] = bd[p - 1]; bi[p] = bi[p - 1]; p--; }
            bd[p] = d; bi[p] = i0 + l;
        }
    }
}
static inline void fxb_merge(double *bd, int *bi, double d, int i) {      /* (distance, index) order */
    if (!((d < bd[K - 1]) || (d == bd[K - 1] && i < bi[K - 1]))) return;
    int p = K - 1;
    while (p > 0 && ((d < bd[p - 1]) || (d == bd[p - 1] && i < bi[p - 1]))) { bd[p] = bd[p - 1]; bi[p] = bi[p - 1]; p--; }
    bd[p] = d; bi[p] = i;
}
static CLASS_ID_TYPE fxb_classify(const fx_t *q, const FxPoint *train, int n, int nf, int num_classes) {
    double qd[NUM_FEATURES], bd[K];
    int bi[K];
    nf = FX_NF(nf);
    if (fxb.train != train || fxb.n != n) fxb_prepare(train, n);
    for (int j = 0; j < nf; j++) qd[j] = (double) q[j];
    for (int m = 0; m < K; m++) { bd[m] = 1e300; bi[m] = INT32_MAX; }   /* real distances are < 2^40 */
#ifdef _OPENMP
    #pragma omp parallel
    {
        double ld[K]; int li[K];
        const int nt = omp_get_num_threads(), id = omp_get_thread_num();    /* contiguous range of blocks */
        for (int m = 0; m < K; m++) { ld[m] = 1e300; li[m] = INT32_MAX; }
        fxb_scan(qd, (int) ((long) fxb.nb * id / nt), (int) ((long) fxb.nb * (id + 1) / nt), nf, ld, li);
        #pragma omp critical(fxb_merge)
        for (int m = 0; m < K; m++) if (li[m] != INT32_MAX) fxb_merge(bd, bi, ld[m], li[m]);
    }
#else
    fxb_scan(qd, 0, fxb.nb, nf, bd, bi);
#endif
#if K == 3
    (void) num_classes;
    FxTop3 t3;
    for (int m = 0; m < 3; m++) { t3.d[m] = (fx_dist_t) bd[m]; t3.ix[m] = bi[m]; }
    return fx_top3_finish(&t3, train);
#else
    CLASS_ID_TYPE ids[K];
    for (int m = 0; m < K; m++) ids[m] = train[bi[m]].c;
    return vote_k(K, ids, num_classes);
#endif
}
#endif /* FX_BLK */
#endif /* DT >= 3 */

#if DT >= 3 && KNN_QB
/* Query blocking (see knn_classify_block_3 in knn.c): KNN_QB queries per pass over the training set, one lane per
   query. Every lane computes exactly the distance of fx_dist, so the result is the serial one:
   - 16-bit mode 0: double lanes. The differences, their squares (< 2^32) and the sums (< 2^38) are integers that
     double represents exactly.
   - 16-bit mode 1: int32 lanes, d = sat16(a - b), p = sat16((d*d) >> F), one final saturation of the sum (every
     p >= 0, so it equals the per-operation saturation; nf x (2^15 - 1) < 2^31).
   - 32-bit mode 0: uint64 lanes, |d| < 2^32 so d*d < 2^64 is exact as an unsigned 32x32 -> 64 product, and the sum
     saturates at UINT64_MAX like fx_dist.
   - 32-bit mode 1: int64 lanes, d = sat32(a - b), p = sat32((d*d) >> F), one final saturation (nf x (2^31-1) < 2^63).
   Strict '<' on the ascending scan = the serial selection; fx_top3_finish adds the quirk and the vote. */
#if FX_MODE == 0 && FX_W == 16
typedef double qb_t;
#define QB_INF 1e300
static inline qb_t qb_term(qb_t q, qb_t t) { const qb_t d = q - t; return d * d; }
#define QB_ADD(a, p) ((a) + (p))
#define QB_FIN(a) (a)
#elif FX_MODE == 1 && FX_W == 16
typedef int32_t qb_t;
#define QB_INF INT32_MAX
static inline qb_t qb_term(qb_t q, qb_t t) {
    int32_t d = q - t;
    d = d > (int32_t) FX_MAXV ? (int32_t) FX_MAXV : d;
    d = d < (int32_t) FX_MINV ? (int32_t) FX_MINV : d;
    const int32_t p = (d * d) >> FXF;
    return p > (int32_t) FX_MAXV ? (int32_t) FX_MAXV : p;
}
#define QB_ADD(a, p) ((a) + (p))
#define QB_FIN(a) ((a) > (qb_t) FX_MAXV ? (qb_t) FX_MAXV : (a))
#elif FX_MODE == 0
typedef uint64_t qb_t;
#define QB_INF UINT64_MAX
static inline qb_t qb_term(qb_t q, qb_t t) {               /* q, t hold the int32 values (two's complement) */
    const int64_t d = (int64_t) (int32_t) q - (int64_t) (int32_t) t;
    const uint64_t u = (uint64_t) (uint32_t) (d < 0 ? -d : d);   /* |d| <= 2^32 - 1 */
    return u * u;
}
static inline qb_t qb_add_sat(qb_t a, qb_t p) { const qb_t s = a + p; return s < a ? UINT64_MAX : s; }
#define QB_ADD(a, p) qb_add_sat((a), (p))
#define QB_FIN(a) (a)
#else
typedef int64_t qb_t;
#define QB_INF INT64_MAX
static inline qb_t qb_term(qb_t q, qb_t t) {
    int64_t d = q - t;
    d = d > FX_MAXV ? FX_MAXV : d;
    d = d < FX_MINV ? FX_MINV : d;
    const uint64_t u = (uint64_t) (uint32_t) (d < 0 ? -d : d);   /* |d| <= 2^31 */
    const int64_t p = (int64_t) ((u * u) >> FXF);
    return p > FX_MAXV ? FX_MAXV : p;
}
#define QB_ADD(a, p) ((a) + (p))
#define QB_FIN(a) ((a) > FX_MAXV ? FX_MAXV : (a))
#endif
/* (d, i) < (bd, bi) on the ascending scan: d < bd, or an empty slot (sentinel index) when a distance can reach
   the sentinel value (32-bit mode 0 saturates at UINT64_MAX), as the (distance, index) test of fx_top3_insert */
#if FX_MODE == 0 && FX_W == 32
#define QB_LT(d, bd, bi) ((d) < (bd) || ((d) == (bd) && (bi) == INT32_MAX))
#else
#define QB_LT(d, bd, bi) ((d) < (bd))
#endif
#if FX_MODE == 0 && FX_W == 32
#define QB_LOAD(x) ((qb_t) (uint32_t) (int32_t) (x))        /* bit pattern; qb_term sign-extends it again */
#else
#define QB_LOAD(x) ((qb_t) (x))
#endif
void fx_classify_block_3(fx_t (*qs)[NUM_FEATURES], int nb, const FxPoint *train, int n, int nf, CLASS_ID_TYPE *out) {
    qb_t qT[NUM_FEATURES][KNN_QB] __attribute__((aligned(64)));
    qb_t bd0[KNN_QB], bd1[KNN_QB], bd2[KNN_QB];
    int bi0[KNN_QB], bi1[KNN_QB], bi2[KNN_QB];
    (void) nf;
    for (int j = 0; j < NUM_FEATURES; j++)
        for (int b = 0; b < KNN_QB; b++) qT[j][b] = QB_LOAD(qs[b < nb ? b : 0][j]);
    for (int b = 0; b < KNN_QB; b++) { bd0[b] = bd1[b] = bd2[b] = QB_INF; bi0[b] = bi1[b] = bi2[b] = INT32_MAX; }
    for (int i = 0; i < n; i++) {
        const fx_t *t = train[i].f;
        qb_t acc[KNN_QB] __attribute__((aligned(64)));
        for (int b = 0; b < KNN_QB; b++) acc[b] = 0;
        for (int j = 0; j < NUM_FEATURES; j++) {
            const qb_t tj = QB_LOAD(t[j]);
#if KNN_QB_NOUNROLL
#pragma GCC unroll 1        /* else GCC unrolls this loop fully for small KNN_QB before the loop vectoriser, which then
                               vectorises the j loop with strided accesses (QB=16: 2.7x slower than serial) */
#endif
            for (int b = 0; b < KNN_QB; b++) acc[b] = QB_ADD(acc[b], qb_term(qT[j][b], tj));
        }
        int any = 0;
        for (int b = 0; b < KNN_QB; b++) { acc[b] = QB_FIN(acc[b]); any |= QB_LT(acc[b], bd2[b], bi2[b]); }
        if (!any) continue;
        for (int b = 0; b < KNN_QB; b++) {
            const qb_t d = acc[b];
            if (QB_LT(d, bd2[b], bi2[b])) {
                if (QB_LT(d, bd1[b], bi1[b])) {
                    bd2[b] = bd1[b]; bi2[b] = bi1[b];
                    if (QB_LT(d, bd0[b], bi0[b])) { bd1[b] = bd0[b]; bi1[b] = bi0[b]; bd0[b] = d; bi0[b] = i; }
                    else            { bd1[b] = d; bi1[b] = i; }
                } else { bd2[b] = d; bi2[b] = i; }
            }
        }
    }
    for (int b = 0; b < nb; b++) {
        FxTop3 t3;
        t3.d[0] = (fx_dist_t) bd0[b]; t3.d[1] = (fx_dist_t) bd1[b]; t3.d[2] = (fx_dist_t) bd2[b];
        t3.ix[0] = bi0[b]; t3.ix[1] = bi1[b]; t3.ix[2] = bi2[b];
        out[b] = fx_top3_finish(&t3, train);
    }
}
#endif
