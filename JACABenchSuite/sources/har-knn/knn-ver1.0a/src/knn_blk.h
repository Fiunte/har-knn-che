/*
*  knn_blk.h - CP1 section 4 ideas implemented for the final report (x86, float/double, exact). Header only,
*  included by knn.c. Every switch defaults to 0, so builds without them are unchanged.
*
*  KNN_OMP_STRICT=1  OpenMP K=3 scan: each thread scans a contiguous, ascending chunk, so inside the chunk a later
*                    point never wins a tie: a plain strict '<' test rejects most points with one compare, and the
*                    (distance, index) comparator is used only when the per-thread lists are merged.
*  KNN_BLK=B         blocked training set: blocks of B points stored feature-major, T[block][feature][B], one SIMD
*                    lane per TRAINING point (streaming-compatible: one query at a time). Per lane the operations
*                    and their order are those of the scalar loop (diff = q[j] - t[j]; acc += diff * diff, j in
*                    order), so the distances are those of the scalar code compiled with the same flags. The lanes
*                    of a block are inserted in ascending index order with strict '<'. Serial and OpenMP (chunks
*                    of blocks per thread), K = 3 and any K. With KNN_EA=E the whole block is abandoned when no
*                    lane's partial sum is below the current K-th distance after a multiple of E features.
*  KNN_FUSED_K=1     serial fused distance + top-K for K != 3 (the serial counterpart of KNN_PAR_SELECT=1: it
*                    separates the selection effect from threading, CP1 section 4 #8), with KNN_EA / KNN_PCA.
*  KNN_PERSIST=1|2   OpenMP: one parallel region for the whole pass (CP1 section 4 #4). Every thread normalises its
*                    own copy of the query and scans a fixed chunk; thread 0 merges after a barrier. 1 = a second
*                    barrier, so each query is classified before the next one starts (strict streaming); 2 = one
*                    barrier per query, thread 0 merges query q while the others already scan query q + 1
*                    (double-buffered partial lists).
*  KNN_VBYTES        vector width in bytes for KNN_BLK (default 32 = AVX2; 16 = NEON/SSE)
*  KNN_BLK + KNN_PCA (knn_pca.h): before a block is computed, the principal-component lower bounds of its B points
*                    are compared with the current K-th distance (first KNN_PCA components for all lanes, then up to
*                    KNN_PCA2 for the survivors); a block with no possible entrant is skipped. The block test and
*                    the insertion then use (distance, index) order ('<=' on the distance), valid in any scan order.
*  KNN_BLK_SORT=1    (with KNN_BLK + KNN_PCA) the training points are stored sorted by their first principal
*                    component (lanes keep their original index), and each scan starts at the block of the query's
*                    first component and walks outwards; it stops when the gap in the first component alone is
*                    larger than the current K-th distance (every block further out is further still). OpenMP:
*                    each thread walks its own contiguous range; the threads publish their K-th distances, and the
*                    smallest one (an upper bound of the final K-th distance) is used for pruning by all of them.
*/
#ifndef KNN_BLK_H
#define KNN_BLK_H
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef KNN_BLK
#define KNN_BLK 0
#endif
#ifndef KNN_OMP_STRICT
#define KNN_OMP_STRICT 0
#endif
#ifndef KNN_FUSED_K
#define KNN_FUSED_K 0
#endif
#ifndef KNN_PERSIST
#define KNN_PERSIST 0
#endif
#ifndef KNN_VBYTES
#define KNN_VBYTES 32
#endif

#if (KNN_BLK || KNN_OMP_STRICT || KNN_FUSED_K || KNN_PERSIST) && (USE_SQRT == 1 || DIST_METHOD != 1)
#error "KNN_BLK / KNN_OMP_STRICT / KNN_FUSED_K / KNN_PERSIST: squared Euclidean distance (USE_SQRT=0, DIST_METHOD=1)"
#endif
#if KNN_PERSIST && !defined(_OPENMP)
#error "KNN_PERSIST needs OpenMP (OMP=1)"
#endif
#ifndef KNN_BLK_SORT
#define KNN_BLK_SORT 0
#endif
#if KNN_BLK_SORT && !(KNN_BLK && KNN_PCA)
#error "KNN_BLK_SORT needs KNN_BLK and KNN_PCA"
#endif
#ifndef KNN_SEED
#define KNN_SEED 0          /* 1: the previous query's K neighbours bound the scan of the next one (KNN_BLK only) */
#endif
#if KNN_SEED && (!KNN_BLK || KNN_PERSIST)
#error "KNN_SEED needs KNN_BLK and the get_3_NN / get_k_NN path (not KNN_PERSIST)"
#endif
#ifndef KNN_PCA_F32
#define KNN_PCA_F32 0       /* 1: blocked PCA bounds in float lanes, with a rigorous rounding margin (KNN_BLK + KNN_PCA) */
#endif
#if KNN_PCA_F32 && !(KNN_BLK && KNN_PCA)
#error "KNN_PCA_F32 needs KNN_BLK and KNN_PCA"
#endif
#if KNN_BLK && KNN_PCA && KNN_PERSIST
#error "KNN_PERSIST with KNN_BLK + KNN_PCA is not implemented"
#endif
#if (KNN_BLK || KNN_OMP_STRICT || KNN_FUSED_K || KNN_PERSIST) && KNN_ROWS2
#error "KNN_BLK / KNN_OMP_STRICT / KNN_FUSED_K / KNN_PERSIST: not with KNN_ROWS2"
#endif

/* in DT=3/4 builds DATA_TYPE is float: knn.c then holds the float reference path (used by the ARM bench) */
/* ---- candidate lists sorted by (distance, index) ------------------------------------------------------------ */
typedef struct { DATA_TYPE d; int i; } KCand;

__attribute__((unused)) static inline void kc_init(KCand *c, int k) {
    for (int m = 0; m < k; m++) { c[m].d = MAX_FP_VAL; c[m].i = INT_MAX; }
}
/* ascending index scan (every entry has a lower index than i): strict '<', a later point never wins a tie */
__attribute__((unused)) static inline void kc_push(KCand *c, int k, DATA_TYPE d, int i) {
    if (!(d < c[k - 1].d)) return;
    int p = k - 1;
    while (p > 0 && d < c[p - 1].d) { c[p] = c[p - 1]; p--; }
    c[p].d = d; c[p].i = i;
}
/* merge of lists from different parts of the training set: (distance, index) order */
__attribute__((unused)) static inline int kc_less(DATA_TYPE da, int ia, DATA_TYPE db, int ib) {
    return (da < db) || (da == db && ia < ib);
}
__attribute__((unused)) static inline void kc_merge(KCand *c, int k, DATA_TYPE d, int i) {
    if (!kc_less(d, i, c[k - 1].d, c[k - 1].i)) return;
    int p = k - 1;
    while (p > 0 && kc_less(d, i, c[p - 1].d, c[p - 1].i)) { c[p] = c[p - 1]; p--; }
    c[p].d = d; c[p].i = i;
}
/* K = 3 output with the in-place copy quirk of select_3_nearest (as get_3_NN) */
__attribute__((unused)) static inline void kc_finish_3(const KCand *c, const Point *known, BestPoint *best_points) {
    BestPoint nb[3];
    for (int m = 0; m < 3; m++) { nb[m].classification_id = known[c[m].i].classification_id; nb[m].distance = c[m].d; }
    best_points[0] = nb[0];
    best_points[1] = (c[1].i == 0) ? best_points[0] : nb[1];
    best_points[2] = (c[2].i == 0) ? best_points[0] : (c[2].i == 1) ? best_points[1] : nb[2];
}
/* general K: the K nearest in (distance, index) order (as the KNN_PAR_SELECT=1 path) */
__attribute__((unused)) static inline void kc_finish_k(const KCand *c, int k, const Point *known, BestPoint *best_points) {
    for (int m = 0; m < k; m++) { best_points[m].classification_id = known[c[m].i].classification_id; best_points[m].distance = c[m].d; }
}

/* ---- blocked, feature-major training set ------------------------------------------------------------------ */
#if KNN_BLK
#define BLK_B  KNN_BLK
#define BLK_L  (KNN_VBYTES / (int) sizeof(DATA_TYPE))       /* lanes per vector */
#define BLK_NV (BLK_B / BLK_L)                              /* vectors per block */
typedef DATA_TYPE blk_vec __attribute__((vector_size(KNN_VBYTES)));
#if DT == 1
typedef long long blk_ivec __attribute__((vector_size(KNN_VBYTES)));
#else
typedef int blk_ivec __attribute__((vector_size(KNN_VBYTES)));
#endif
typedef unsigned long long blk_u64v __attribute__((vector_size(KNN_VBYTES)));

typedef struct { int n, nb, nf; DATA_TYPE *T; const Point *known; } BlkModel;   /* T: [nb][nf][B], pad lanes 0 */
static BlkModel knn_blk_m;
#if KNN_PCA
#define BLK_PCA 1
#define BLK_ACCEPT(d, thr) ((d) <= (thr))                   /* (distance, index) insertion: ties may enter */
/* lane p of the blocked copy is training point perm[p]; pb = projections [nb][PCA_R][B] (pad lanes 1e150);
   lo0/hi0 = range of the first projection in each block */
static struct { int *perm; double *pb, *lo0, *hi0; float *pbf; double maxpx; } knn_blk_p;
static const double *blk_sort_key;
__attribute__((unused)) static int blk_sort_cmp(const void *a, const void *b) {
    const int i = *(const int *) a, j = *(const int *) b;
    const double x = blk_sort_key[(size_t) i * PCA_R], y = blk_sort_key[(size_t) j * PCA_R];
    return (x < y) ? -1 : (x > y) ? 1 : (i > j) - (i < j);
}
#else
#define BLK_PCA 0
#define BLK_ACCEPT(d, thr) ((d) < (thr))                    /* ascending scan, strict '<' */
#endif

/* once, before the timed passes: the training set in blocks of B points, feature-major (a re-layout of the model,
   like the fixed-point conversion and the PCA projections) */
__attribute__((unused)) static double blk_prepare(const Point *known, int n, int nf) {
    _Static_assert(BLK_B % BLK_L == 0 && BLK_B >= BLK_L, "KNN_BLK must be a multiple of the lanes per vector");
    knn_blk_m.n = n; knn_blk_m.nf = nf; knn_blk_m.nb = (n + BLK_B - 1) / BLK_B; knn_blk_m.known = known;
#if BLK_PCA                                                 /* needs knn_pca_prepare() first (main.c order) */
    knn_blk_p.perm = (int *) malloc((size_t) n * sizeof(int));
    for (int i = 0; i < n; i++) knn_blk_p.perm[i] = i;
#if KNN_BLK_SORT
    blk_sort_key = knn_pca_m.px;
    qsort(knn_blk_p.perm, (size_t) n, sizeof(int), blk_sort_cmp);
#endif
    const int nbp = knn_blk_m.nb;
    knn_blk_p.pb = (double *) malloc((size_t) nbp * PCA_R * BLK_B * sizeof(double));
    knn_blk_p.lo0 = (double *) malloc((size_t) nbp * sizeof(double));
    knn_blk_p.hi0 = (double *) malloc((size_t) nbp * sizeof(double));
#if KNN_PCA_F32
    knn_blk_p.pbf = (float *) malloc((size_t) nbp * PCA_R * BLK_B * sizeof(float));
    knn_blk_p.maxpx = 0.0;
    for (size_t x = 0; x < (size_t) n * PCA_R; x++)
        if (fabs(knn_pca_m.px[x]) > knn_blk_p.maxpx) knn_blk_p.maxpx = fabs(knn_pca_m.px[x]);
#endif
    for (int b = 0; b < nbp; b++) {
        knn_blk_p.lo0[b] = HUGE_VAL; knn_blk_p.hi0[b] = -HUGE_VAL;
        for (int l = 0; l < BLK_B; l++) {
            const int p = b * BLK_B + l;
            for (int k = 0; k < PCA_R; k++)
                knn_blk_p.pb[((size_t) b * PCA_R + k) * BLK_B + l] = (p < n) ? knn_pca_m.px[(size_t) knn_blk_p.perm[p] * PCA_R + k] : 1e150;
#if KNN_PCA_F32
            for (int k = 0; k < PCA_R; k++)                 /* pad lanes: 1e30f, squares overflow to +inf */
                knn_blk_p.pbf[((size_t) b * PCA_R + k) * BLK_B + l] = (p < n) ? (float) knn_pca_m.px[(size_t) knn_blk_p.perm[p] * PCA_R + k] : 1e30f;
#endif
            if (p < n) {
                const double x0 = knn_pca_m.px[(size_t) knn_blk_p.perm[p] * PCA_R];
                if (x0 < knn_blk_p.lo0[b]) knn_blk_p.lo0[b] = x0;
                if (x0 > knn_blk_p.hi0[b]) knn_blk_p.hi0[b] = x0;
            }
        }
    }
#define BLK_SRC(i) knn_blk_p.perm[i]
#else
#define BLK_SRC(i) (i)
#endif
    size_t bytes = (size_t) knn_blk_m.nb * nf * BLK_B * sizeof(DATA_TYPE);
    bytes = (bytes + 63) / 64 * 64;
    void *raw = malloc(bytes + 64);                         /* malloc + manual 64-byte alignment: the bare-metal */
    if (!raw) return -1.0;                                  /* newlib of the ARM BSP has no posix_memalign */
    knn_blk_m.T = (DATA_TYPE *) (((uintptr_t) raw + 63) & ~(uintptr_t) 63);
    memset(knn_blk_m.T, 0, bytes);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < nf; j++)
            knn_blk_m.T[((size_t) (i / BLK_B) * nf + j) * BLK_B + i % BLK_B] = known[BLK_SRC(i)].features[j];
    return (double) bytes;
}

/* ---- KNN_SEED: a bound from the previous query's K neighbours ------------------------------------------------
   Streaming queries come from consecutive windows, so the previous query's K neighbours are often near the new
   query too. Their exact distances (double) give U > the final K-th distance: they are K distinct real points, and
   the margin covers the rounding of the block arithmetic (float: < 50 ulp relative over 43 terms). Every block with
   no lane below U can then be skipped from the first block on; blocks that are not skipped go through the normal
   list update, so the result is unchanged. */
#if KNN_SEED
#define SEED_REL 1e-4
#define SEED_ABS 1e-30
static int blk_seed_ix[K], blk_seed_n;
static double blk_seed_u = HUGE_VAL;                       /* bound of the current query (set before the scan) */
static inline void blk_seed_begin(const DATA_TYPE *q, int nf, int k) {
    blk_seed_u = HUGE_VAL;
    if (blk_seed_n < k) return;                             /* first query */
    double kth = 0.0;                                       /* the K-th smallest of K distances is the largest */
    for (int m = 0; m < k; m++) {
        const DATA_TYPE *t = knn_blk_m.known[blk_seed_ix[m]].features;
        double s = 0.0;
        for (int j = 0; j < nf; j++) { const double x = (double) q[j] - (double) t[j]; s += x * x; }
        if (s > kth) kth = s;
    }
    blk_seed_u = kth * (1.0 + SEED_REL) + SEED_ABS;
}
static inline void blk_seed_end(const KCand *c, int k) {
    for (int m = 0; m < k; m++) blk_seed_ix[m] = c[m].i;
    blk_seed_n = k;
}
#define BLK_SEED_U blk_seed_u
#else
#define BLK_SEED_U HUGE_VAL
#endif

/* distances of the B points of one block to q, stored in out[]; returns 0 when no lane is below thr (the block
   cannot change the list). With KNN_EA=E it stops early, returning 0, when after a multiple of E features no lane's
   partial sum is below thr: every term is >= 0 and rounding is monotone, so no full distance could be either. */
static inline int blk_block(const DATA_TYPE *q, const DATA_TYPE *Tb, int nf, DATA_TYPE thr, DATA_TYPE *out) {
    blk_vec acc[BLK_NV];
    const blk_vec thrv = (blk_vec) {0} + thr;
#pragma GCC unroll 16
    for (int v = 0; v < BLK_NV; v++) acc[v] = (blk_vec) {0};
#if KNN_EA
    for (int j0 = 0; j0 < nf; j0 += KNN_EA) {
        const int j1 = (j0 + KNN_EA < nf) ? j0 + KNN_EA : nf;
        for (int j = j0; j < j1; j++) {
#else
    {
        for (int j = 0; j < nf; j++) {
#endif
            const DATA_TYPE qj = q[j];
            const blk_vec *t = (const blk_vec *) (Tb + (size_t) j * BLK_B);
#pragma GCC unroll 16
            for (int v = 0; v < BLK_NV; v++) { blk_vec d = qj - t[v]; acc[v] += d * d; }
        }
#if KNN_EA
        if (j1 < nf) {
            blk_ivec any = BLK_ACCEPT(acc[0], thrv);
#pragma GCC unroll 16
            for (int v = 1; v < BLK_NV; v++) any |= BLK_ACCEPT(acc[v], thrv);
            blk_u64v a = (blk_u64v) any;
            unsigned long long r = 0;
            for (int l = 0; l < (int) (KNN_VBYTES / 8); l++) r |= a[l];
            if (!r) return 0;
        }
#endif
    }
    blk_ivec any = BLK_ACCEPT(acc[0], thrv);
#pragma GCC unroll 16
    for (int v = 1; v < BLK_NV; v++) any |= BLK_ACCEPT(acc[v], thrv);
    blk_u64v a = (blk_u64v) any;
    unsigned long long r = 0;
    for (int l = 0; l < (int) (KNN_VBYTES / 8); l++) r |= a[l];
    if (!r) return 0;
#pragma GCC unroll 16
    for (int v = 0; v < BLK_NV; v++) ((blk_vec *) out)[v] = acc[v];
    return 1;
}

/* ---- the scan of blocks [b0, b1) into the k-list c (one query) ------------------------------------------- */
#if !BLK_PCA
__attribute__((unused)) static inline void blk_scan(const DATA_TYPE *q, int b0, int b1, int nf, KCand *c, int k,
                                                    double *slots, int nslots, int me) {
    DATA_TYPE out[BLK_B] __attribute__((aligned(64)));
    (void) slots; (void) nslots; (void) me;
    for (int b = b0; b < b1; b++) {
        DATA_TYPE thr = c[k - 1].d;
#if KNN_SEED
        if (BLK_SEED_U < (double) thr) thr = (DATA_TYPE) BLK_SEED_U;
#endif
        if (!blk_block(q, knn_blk_m.T + (size_t) b * nf * BLK_B, nf, thr, out)) continue;
        const int i0 = b * BLK_B, nl = (knn_blk_m.n - i0 < BLK_B) ? knn_blk_m.n - i0 : BLK_B;
        for (int l = 0; l < nl; l++) kc_push(c, k, out[l], i0 + l);
    }
}
#else
#define BLK_SLOT 8                                          /* doubles per slot: one 64-byte line per thread */
#ifndef KNN_BLK_STATS
#define KNN_BLK_STATS 0     /* 1: count visited / computed blocks (serial builds; printed at exit) */
#endif
#if KNN_BLK_STATS
static unsigned long long blk_st_q, blk_st_visit, blk_st_comp;
static void blk_st_print(void) {
    fprintf(stderr, "BLK_STATS: %llu scans, %.1f blocks visited, %.1f computed per scan (of %d)\n", blk_st_q,
            (double) blk_st_visit / blk_st_q, (double) blk_st_comp / blk_st_q, knn_blk_m.nb);
}
#define BLK_ST(x) x
#else
#define BLK_ST(x)
#endif
static inline double blk_thr(const KCand *c, int k, const double *slots, int nslots) {
    double t = (double) c[k - 1].d;
    if (BLK_SEED_U < t) t = BLK_SEED_U;
    for (int s = 0; s < nslots; s++) {
        double v;
#ifdef _OPENMP
        #pragma omp atomic read
#endif
        v = slots[s * BLK_SLOT];
        if (v < t) t = v;                                   /* every published value is >= the final K-th distance */
    }
    return t;
}
/* one block: PCA bounds first, then the B distances; entrants in (distance, original index) order */
#if KNN_PCA_F32
/* Float bound. v = pq - px (double projections) and its float version v' (pq, px rounded to float, then subtracted)
   differ per component by at most 2^-23 (|pq_k| + |px_k|), so ||v|| >= ||v'|| - E with E = sqrt(r) 2^-23
   (max|pq| + max|px|). The float sum s of the r squares of v' is <= ||v'||^2 (1 + G) (r <= 16 terms: < 1e-6, plus
   the rounding of T). A lane is pruned only when s > T = (sqrt(thr') + E)^2 (1 + G), thr' = (thr + ABS) / (1 - REL):
   then ||v||^2 > thr', which is the double test lb (1 - REL) - ABS > thr. Blocks that pass go to the same tests. */
#define PCA_F32_G 1e-5
typedef struct { float pq[PCA_R]; double e1, e2; } BlkQf;
static inline float blk_f32_thr(double thr, double e) {
    if (!(thr < HUGE_VAL)) return HUGE_VALF;
    const double tp = sqrt((thr + PCA_ABS) / (1.0 - PCA_REL)) + e;
    return (float) (tp * tp * (1.0 + PCA_F32_G));
}
#endif
/* GCC fully unrolls loops of <= 16 iterations before the loop vectoriser; for B = 16 the lane loops below were then
   vectorised poorly or not at all (B=16 ran 3x slower than B=32 on x86), so they are kept as loops (B <= 16 only:
   at B = 32 GCC vectorises them as they are) */
#if BLK_B <= 16
#define BLK_LANES _Pragma("GCC unroll 1")
#else
#define BLK_LANES
#endif
static inline void blk_visit(const DATA_TYPE *q, const double *pq, int b, int nf, double thr, KCand *c, int k,
                             double *slots, int me
#if KNN_PCA_F32
                             , const BlkQf *qf
#endif
                             ) {
    DATA_TYPE out[BLK_B] __attribute__((aligned(64)));
    const int i0 = b * BLK_B, nl = (knn_blk_m.n - i0 < BLK_B) ? knn_blk_m.n - i0 : BLK_B;
    BLK_ST(blk_st_visit++;)
#if KNN_PCA_F32
    (void) pq;
    {
        float lbf[BLK_B] __attribute__((aligned(64)));
        const float *pbf = knn_blk_p.pbf + (size_t) b * PCA_R * BLK_B;
        int alivef = 0;
        BLK_LANES
        for (int l = 0; l < BLK_B; l++) lbf[l] = 0.0f;
        for (int kk = 0; kk < KNN_PCA; kk++) {
            const float p = qf->pq[kk];
            BLK_LANES
            for (int l = 0; l < BLK_B; l++) { const float t = p - pbf[kk * BLK_B + l]; lbf[l] += t * t; }
        }
        const float T1 = blk_f32_thr(thr, qf->e1);
        BLK_LANES
        for (int l = 0; l < BLK_B; l++) alivef |= (lbf[l] <= T1);
        if (!alivef) return;
#if KNN_PCA2 > KNN_PCA
        for (int kk = KNN_PCA; kk < KNN_PCA2; kk++) {
            const float p = qf->pq[kk];
            BLK_LANES
            for (int l = 0; l < BLK_B; l++) { const float t = p - pbf[kk * BLK_B + l]; lbf[l] += t * t; }
        }
        const float T2 = blk_f32_thr(thr, qf->e2);
        alivef = 0;
        BLK_LANES
        for (int l = 0; l < BLK_B; l++) alivef |= (lbf[l] <= T2);
        if (!alivef) return;
#endif
    }
#else
    double lb[BLK_B] __attribute__((aligned(64)));
    const double *pb = knn_blk_p.pb + (size_t) b * PCA_R * BLK_B;
    long long alive = 0;                                   /* pad lanes: bounds ~1e300, never alive */
    BLK_LANES
    for (int l = 0; l < BLK_B; l++) lb[l] = 0.0;
    for (int kk = 0; kk < KNN_PCA; kk++) {                 /* first level: KNN_PCA components, every lane */
        const double p = pq[kk];
        BLK_LANES
        for (int l = 0; l < BLK_B; l++) { const double t = p - pb[kk * BLK_B + l]; lb[l] += t * t; }
    }
    BLK_LANES
    for (int l = 0; l < BLK_B; l++) alive |= (lb[l] * (1.0 - PCA_REL) - PCA_ABS <= thr);
    if (!alive) return;
#if KNN_PCA2 > KNN_PCA
    for (int kk = KNN_PCA; kk < KNN_PCA2; kk++) {          /* second level: up to KNN_PCA2 (as pca_prune_l2) */
        const double p = pq[kk];
        BLK_LANES
        for (int l = 0; l < BLK_B; l++) { const double t = p - pb[kk * BLK_B + l]; lb[l] += t * t; }
    }
    alive = 0;
    BLK_LANES
    for (int l = 0; l < BLK_B; l++) alive |= (lb[l] * (1.0 - PCA_REL) - PCA_ABS <= thr);
    if (!alive) return;
#endif
#endif /* KNN_PCA_F32 */
    BLK_ST(blk_st_comp++;)
    /* the block test may use thr (<= every list's K-th distance that matters): a lane above it cannot enter */
    const DATA_TYPE tb = (thr < (double) c[k - 1].d) ? (DATA_TYPE) thr : c[k - 1].d;
    if (!blk_block(q, knn_blk_m.T + (size_t) b * nf * BLK_B, nf, tb, out)) return;
    const DATA_TYPE old = c[k - 1].d;
    for (int l = 0; l < nl; l++) if (out[l] <= tb) kc_merge(c, k, out[l], knn_blk_p.perm[i0 + l]);
    if (slots && c[k - 1].d < old) {
#ifdef _OPENMP
        #pragma omp atomic write
#endif
        slots[me * BLK_SLOT] = (double) c[k - 1].d;
    }
}
#endif /* BLK_PCA */
/* OpenMP callers: per-query slots for the published K-th distances (BLK_PCA only), set before the parallel region */
#define BLK_MAXT 64
#if BLK_PCA && defined(_OPENMP)
#define BLK_SLOTS_DECL double blk_slots[BLK_MAXT * 8] __attribute__((aligned(64))); \
                       for (int s_ = 0; s_ < BLK_MAXT; s_++) blk_slots[s_ * 8] = HUGE_VAL;
#define BLK_SLOTS_SHARED , blk_slots
#define BLK_SLOTS_ARG(nt) ((nt) <= BLK_MAXT ? blk_slots : NULL)
#else
#define BLK_SLOTS_DECL
#define BLK_SLOTS_SHARED
#define BLK_SLOTS_ARG(nt) NULL
#endif
#if BLK_PCA
/* slots: NULL (one list) or the published K-th distances of nslots threads (this one is slot me) */
__attribute__((unused)) static inline void blk_scan(const DATA_TYPE *q, int b0, int b1, int nf, KCand *c, int k,
                                                    double *slots, int nslots, int me) {
    double pq[PCA_R];
    knn_pca_query(q, pq);
    if (!slots) nslots = 0;
#if KNN_PCA_F32
    BlkQf qf;
    double m1 = 0.0, m2 = 0.0;
    for (int kk = 0; kk < PCA_R; kk++) {
        qf.pq[kk] = (float) pq[kk];
        if (kk < KNN_PCA && fabs(pq[kk]) > m1) m1 = fabs(pq[kk]);
        if (fabs(pq[kk]) > m2) m2 = fabs(pq[kk]);
    }
    qf.e1 = 1.01 * sqrt((double) KNN_PCA) * 0x1p-23 * (m1 + knn_blk_p.maxpx);
    qf.e2 = 1.01 * sqrt((double) PCA_R) * 0x1p-23 * (m2 + knn_blk_p.maxpx);
#define BLK_QF , &qf
#else
#define BLK_QF
#endif
    BLK_ST(if (!blk_st_q++) atexit(blk_st_print);)
#if KNN_BLK_SORT
    int lo = b0, hi = b1;                                   /* first block of the range with hi0 >= pq[0] */
    while (lo < hi) { const int mid = lo + (hi - lo) / 2; if (knn_blk_p.hi0[mid] < pq[0]) lo = mid + 1; else hi = mid; }
    int L = lo - 1, R = lo;
    for (;;) {                                              /* outwards: the nearer side (first component) first */
        const double gR = (R < b1) ? ((knn_blk_p.lo0[R] > pq[0]) ? knn_blk_p.lo0[R] - pq[0] : 0.0) : HUGE_VAL;
        const double gL = (L >= b0) ? ((pq[0] > knn_blk_p.hi0[L]) ? pq[0] - knn_blk_p.hi0[L] : 0.0) : HUGE_VAL;
        int b; double g;
        if (gR <= gL) { if (R >= b1) break; b = R++; g = gR; } else { b = L--; g = gL; }
        const double thr = blk_thr(c, k, slots, nslots);
        if (g * g * (1.0 - PCA_REL) - PCA_ABS > thr) break;  /* the lo0/hi0 are sorted: every block left is further */
        blk_visit(q, pq, b, nf, thr, c, k, slots, me BLK_QF);
    }
#else
    for (int b = b0; b < b1; b++) blk_visit(q, pq, b, nf, blk_thr(c, k, slots, nslots), c, k, slots, me BLK_QF);
#endif
}
#undef BLK_QF
#endif /* BLK_PCA */
#endif /* KNN_BLK */
#endif
