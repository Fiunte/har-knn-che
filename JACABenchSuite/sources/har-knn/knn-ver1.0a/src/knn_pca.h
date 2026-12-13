/*
*  knn_pca.h - exact pruning with a principal-component lower bound (CP3 idea F1). Header only (static functions),
*  used by knn.c (float/double, KNN_PCA in DT=1/2 builds) and knn_fx.c (fixed point mode 0, DT=3/4 builds).
*
*  For orthonormal rows u_1..u_r, sum_k (u_k . (q - x))^2 <= |q - x|^2 (Bessel's inequality). The training set
*  is projected once on its first r principal directions (px, double); per query, pq = U (q - mu). A training
*  point whose bound, minus a safety margin, is above the current 3rd best distance cannot enter the top 3, so
*  its distance is not computed. The margin (relative PCA_REL, absolute PCA_ABS) covers the rounding of the
*  float distance (about 43 * 2^-24 relative) and of the bound (double), so a pruned point always has a computed
*  distance strictly above the 3rd best: same classes as the full scan, under strict '<' and (distance, index)
*  insertion alike. Fixed point: the bound is computed on the integer vectors, so it bounds the exact integer
*  distance (mode 0 only: mode 1 saturates every term and is not a Euclidean distance).
*
*  KNN_PCA  = r1: components checked first;  KNN_PCA2 = r2 > r1 (optional): the bound is extended to r2 for the
*  points that survive r1, before the full distance.
*/
#ifndef KNN_PCA_H
#define KNN_PCA_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "params.h"

#ifndef KNN_PCA
#define KNN_PCA 0
#endif
#ifndef KNN_PCA2
#define KNN_PCA2 0
#endif
#if KNN_PCA
#define PCA_R   (KNN_PCA2 > KNN_PCA ? KNN_PCA2 : KNN_PCA)
#define PCA_D   NUM_FEATURES
#define PCA_REL 1e-4
#define PCA_ABS 1e-12
#if PCA_R > PCA_D
#error "KNN_PCA/KNN_PCA2 must not exceed the number of features"
#endif

typedef struct {
    int n;
    double mu[PCA_D];
    double U[PCA_R][PCA_D];         /* orthonormal rows: the first PCA_R principal directions */
    double *px;                     /* n x PCA_R projections of the training points */
    double *pxT;                    /* the first KNN_PCA projections in blocks of 8 points: [n/8][KNN_PCA][8] */
    double ev_frac;                 /* fraction of the variance in the PCA_R components */
} PcaModel;

/* cyclic Jacobi eigen-decomposition of a symmetric d x d matrix A (destroyed: eigenvalues on the diagonal),
   eigenvectors in the columns of V */
__attribute__((unused)) static void pca_jacobi(double *A, double *V, int d) {
    for (int i = 0; i < d * d; i++) V[i] = 0.0;
    for (int i = 0; i < d; i++) V[i * d + i] = 1.0;
    for (int sweep = 0; sweep < 100; sweep++) {
        double off = 0.0, tot = 0.0;
        for (int p = 0; p < d; p++) for (int q = 0; q < d; q++) { double a = A[p * d + q] * A[p * d + q]; tot += a; if (p != q) off += a; }
        if (off <= 1e-30 * tot) break;
        for (int p = 0; p < d - 1; p++) for (int q = p + 1; q < d; q++) {
            double apq = A[p * d + q];
            if (fabs(apq) < 1e-300) continue;
            double theta = (A[q * d + q] - A[p * d + p]) / (2.0 * apq);
            double t = (theta >= 0 ? 1.0 : -1.0) / (fabs(theta) + sqrt(theta * theta + 1.0));
            double c = 1.0 / sqrt(t * t + 1.0), s = t * c;
            for (int k = 0; k < d; k++) {                     /* columns p, q */
                double akp = A[k * d + p], akq = A[k * d + q];
                A[k * d + p] = c * akp - s * akq; A[k * d + q] = s * akp + c * akq;
            }
            for (int k = 0; k < d; k++) {                     /* rows p, q */
                double apk = A[p * d + k], aqk = A[q * d + k];
                A[p * d + k] = c * apk - s * aqk; A[q * d + k] = s * apk + c * aqk;
            }
            for (int k = 0; k < d; k++) {
                double vkp = V[k * d + p], vkq = V[k * d + q];
                V[k * d + p] = c * vkp - s * vkq; V[k * d + q] = s * vkp + c * vkq;
            }
        }
    }
}

/* X: n x PCA_D training matrix (double) */
__attribute__((unused)) static void pca_build(PcaModel *m, const double *X, int n) {
    const int d = PCA_D;
    double *C = (double *) calloc((size_t) d * d, sizeof(double)), *V = (double *) malloc((size_t) d * d * sizeof(double));
    int idx[PCA_D];
    m->n = n;
    for (int j = 0; j < d; j++) { double s = 0.0; for (int i = 0; i < n; i++) s += X[(size_t) i * d + j]; m->mu[j] = s / n; }
    for (int i = 0; i < n; i++) {
        const double *x = &X[(size_t) i * d];
        for (int a = 0; a < d; a++) { double xa = x[a] - m->mu[a]; for (int b = a; b < d; b++) C[a * d + b] += xa * (x[b] - m->mu[b]); }
    }
    for (int a = 0; a < d; a++) for (int b = 0; b < a; b++) C[a * d + b] = C[b * d + a];
    pca_jacobi(C, V, d);
    for (int k = 0; k < d; k++) idx[k] = k;
    for (int a = 1; a < d; a++) {                             /* sort by decreasing eigenvalue */
        int v = idx[a], b = a;
        while (b > 0 && C[idx[b - 1] * d + idx[b - 1]] < C[v * d + v]) { idx[b] = idx[b - 1]; b--; }
        idx[b] = v;
    }
    double all = 0.0, top = 0.0;
    for (int k = 0; k < d; k++) { double e = C[idx[k] * d + idx[k]]; all += e > 0 ? e : 0; if (k < PCA_R) top += e > 0 ? e : 0; }
    m->ev_frac = all > 0 ? top / all : 0.0;
    for (int k = 0; k < PCA_R; k++) {                         /* rows of U, re-orthonormalised (Gram-Schmidt, twice) */
        for (int j = 0; j < d; j++) m->U[k][j] = V[j * d + idx[k]];
        for (int pass = 0; pass < 2; pass++) {
            for (int l = 0; l < k; l++) {
                double dot = 0.0; for (int j = 0; j < d; j++) dot += m->U[k][j] * m->U[l][j];
                for (int j = 0; j < d; j++) m->U[k][j] -= dot * m->U[l][j];
            }
            double nn = 0.0; for (int j = 0; j < d; j++) nn += m->U[k][j] * m->U[k][j];
            nn = sqrt(nn); for (int j = 0; j < d; j++) m->U[k][j] /= nn;
        }
    }
    m->px = (double *) malloc((size_t) n * PCA_R * sizeof(double));
    for (int i = 0; i < n; i++)
        for (int k = 0; k < PCA_R; k++) {
            double s = 0.0;
            for (int j = 0; j < d; j++) s += m->U[k][j] * (X[(size_t) i * d + j] - m->mu[j]);
            m->px[(size_t) i * PCA_R + k] = s;
        }
    const int nb = (n + 7) / 8;
    m->pxT = (double *) calloc((size_t) nb * KNN_PCA * 8, sizeof(double));
    for (int i = 0; i < n; i++)
        for (int k = 0; k < KNN_PCA; k++) m->pxT[((size_t) (i / 8) * KNN_PCA + k) * 8 + i % 8] = m->px[(size_t) i * PCA_R + k];
    free(C); free(V);
}

/* first-level bounds of the 8 training points of one block (vectorisable: lanes = points); bit l of the result
   is set when point l survives (bound with margin <= d3); lb[] keeps the bounds for the second level */
static inline unsigned pca_block_mask(const double *pq, const double *blk, double d3, double lb[8]) {
    for (int l = 0; l < 8; l++) lb[l] = 0.0;
    for (int k = 0; k < KNN_PCA; k++)
        for (int l = 0; l < 8; l++) { double t = pq[k] - blk[k * 8 + l]; lb[l] += t * t; }
    unsigned m = 0;
    for (int l = 0; l < 8; l++) m |= (unsigned) (lb[l] * (1.0 - PCA_REL) - PCA_ABS <= d3) << l;
    return m;
}
/* second level for a survivor: extend its bound to KNN_PCA2 components */
static inline int pca_prune_l2(const double *pq, const double *px, double lb, double d3) {
#if KNN_PCA2 > KNN_PCA
    for (int k = KNN_PCA; k < KNN_PCA2; k++) { double t = pq[k] - px[k]; lb += t * t; }
    return lb * (1.0 - PCA_REL) - PCA_ABS > d3;
#else
    (void) pq; (void) px; (void) lb; (void) d3;
    return 0;
#endif
}

static inline void pca_project(const PcaModel *m, const double *q, double *pq) {
    for (int k = 0; k < PCA_R; k++) {
        double s = 0.0;
        for (int j = 0; j < PCA_D; j++) s += m->U[k][j] * (q[j] - m->mu[j]);
        pq[k] = s;
    }
}

/* 1: the point cannot enter a top 3 whose 3rd distance is d3 */
static inline int pca_prune(const double *pq, const double *px, double d3) {
    double lb = 0.0;
    for (int k = 0; k < KNN_PCA; k++) { double t = pq[k] - px[k]; lb += t * t; }
    if (lb * (1.0 - PCA_REL) - PCA_ABS > d3) return 1;
#if KNN_PCA2 > KNN_PCA
    for (int k = KNN_PCA; k < KNN_PCA2; k++) { double t = pq[k] - px[k]; lb += t * t; }
    if (lb * (1.0 - PCA_REL) - PCA_ABS > d3) return 1;
#endif
    return 0;
}
#endif /* KNN_PCA */
#endif
