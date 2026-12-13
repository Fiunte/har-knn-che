/**
 *  Testbench for knn_v0 / knn_v1 (K=3, float) - synthetic data, checks against the baseline.
 *
 *  Build with g++ (needs ap_int.h and hls_stream.h; both ship with Vitis HLS):
 *
 *     g++ -std=c++14 -O2 -ffp-contract=off -I$XILINX_HLS/include -I. \
 *         knn_v0.cpp knn_v1.cpp tb_knn.cpp -o tb_knn  &&  ./tb_knn [n] [m] [seed]
 *
 *  (-ffp-contract=off keeps the host arithmetic IEEE-strict, like the HLS operators.)
 *  The same file is used as the C-simulation testbench of the HLS components. Any
 *  -DKNN_D / -DKNN_VEC / -DKNN_BASELINE_QUIRK given to the kernels must be given here too.
 *
 *  What it checks
 *   1. REFERENCE : a copy of the baseline serial K=3 path of knn.c (distance with the original j order,
 *                  select_3_nearest with its in-place copy, plurality_voting_3), run on the same data.
 *   2. knn_v0    : classes must be identical to the reference (v0 is a literal port of the baseline).
 *   3. knn_v1    : classes must be identical to the reference, both in one batch call and in streaming
 *                  mode (num_queries = 1 per call). With -DKNN_BASELINE_QUIRK=0 the reference for knn_v1
 *                  is the true 3-NN instead of the baseline (the v0 check keeps using the baseline).
 *   4. CHECKSUM  : the 64-bit FNV-1a hash of the class array (same hash as main.c) is printed for every
 *                  version and must be equal to the reference checksum.
 *   5. Special queries (the first ones) that stress corner cases: queries lying on training points 0 and 1,
 *                  a case where the baseline in-place copy changes the vote, exact duplicate training points
 *                  with different classes, and one where the tie order decides the vote (lowest index wins).
 *  Exit code 0 = PASS, 1 = FAIL (what the HLS C-simulation expects).
 *
 *  Data layout: see knn_hls.h (KNN_DROW floats per row, class id as raw uint32 in slot KNN_D).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include "knn_hls.h"

#ifndef TB_REF_SQRT
#define TB_REF_SQRT 1          /* the baseline uses the root (USE_SQRT 1); V1 drops it, the classes must not change */
#endif

#define NUM_CLASSES (KNN_D > 50 ? 22 : 6)   /* PAMAP2 : 22, WISDM : 6 */

/* ------------------------------------------------------------------------------------------------- */
/* tiny deterministic generator, so the data do not depend on the libc                                */
static uint64_t rng_state = 88172645463325252ULL;
static uint32_t rnd32() {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 7; rng_state ^= rng_state << 17;
    return (uint32_t)(rng_state >> 16);
}
static float rnd01() { return (rnd32() & 0xFFFFFF) / 16777216.0f; }
static float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

/* ------------------------------------------------------------------------------------------------- */
/* REFERENCE: baseline serial K=3 path of knn.c                                                       */
typedef struct { float distance; uint8_t classification_id; } RefPoint;

static void ref_select_3_nearest(RefPoint *dp, int num_points) {   /* same logic as select_3_nearest() */
    float md1 = dp[0].distance, md2 = dp[1].distance, md3 = dp[2].distance, mdaux;
    int   di1 = 0, di2 = 1, di3 = 2, diaux;
    if (md1 > md2) { mdaux = md1; md1 = md2; md2 = mdaux; diaux = di1; di1 = di2; di2 = diaux; }
    if (md2 > md3) { mdaux = md2; md2 = md3; md3 = mdaux; diaux = di2; di2 = di3; di3 = diaux; }
    if (md1 > md2) { mdaux = md1; md1 = md2; md2 = mdaux; diaux = di1; di1 = di2; di2 = diaux; }
    for (int i = 3; i < num_points; i++) {
        mdaux = dp[i].distance; diaux = i;
        if (mdaux < md1)      { md3 = md2; di3 = di2; md2 = md1; di2 = di1; md1 = mdaux; di1 = diaux; }
        else if (mdaux < md2) { md3 = md2; di3 = di2; md2 = mdaux; di2 = diaux; }
        else if (mdaux < md3) { md3 = mdaux; di3 = diaux; }
    }
    dp[0] = dp[di1];      /* in place, as in the original: dp[1] and dp[2] may read an overwritten slot */
    dp[1] = dp[di2];
    dp[2] = dp[di3];
}

/* true 3-NN (ties: lowest index), the reference for knn_v1 when it is built with KNN_BASELINE_QUIRK=0 */
static void ref_true_3nn(RefPoint *dp, int num_points) {
    RefPoint best[3];
    std::vector<char> used(num_points, 0);
    for (int m = 0; m < 3; m++) {
        int bi = -1;
        for (int i = 0; i < num_points; i++)
            if (!used[i] && (bi < 0 || dp[i].distance < dp[bi].distance)) bi = i;
        used[bi] = 1;
        best[m] = dp[bi];
    }
    for (int m = 0; m < 3; m++) dp[m] = best[m];
}

static uint8_t ref_classify(const float *query, const float *train, int n, bool quirk) {
    std::vector<RefPoint> dp(n);
    for (int i = 0; i < n; i++) {
        float distance = 0.0f;
        for (int j = 0; j < KNN_D; j++) {
            float diff = query[j] - train[(size_t) i * KNN_DROW + j];
            distance += diff * diff;
        }
#if TB_REF_SQRT
        distance = sqrtf(distance);
#endif
        dp[i].distance = distance;
        dp[i].classification_id = (uint8_t) knn_f2u(train[(size_t) i * KNN_DROW + KNN_D]);
    }
    if (quirk) ref_select_3_nearest(dp.data(), n);
    else       ref_true_3nn(dp.data(), n);
    uint8_t ids0 = dp[0].classification_id, ids1 = dp[1].classification_id, ids2 = dp[2].classification_id;
    uint8_t c = ids0;                                   /* plurality_voting_3() */
    if (ids0 == ids2) c = ids0;
    else if (ids1 == ids2) c = ids1;
    return c;
}

/* ------------------------------------------------------------------------------------------------- */
/* checksum: FNV-1a over the class array, same constants as main.c                                    */
static unsigned long long checksum(const std::vector<uint32_t> &cls) {
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < cls.size(); i++) h = (h ^ (unsigned char) cls[i]) * 1099511628211ULL;
    return h;
}

/* pack a float buffer (rows of KNN_DROW) into the memory words of knn_v1 */
static void pack_words(const std::vector<float> &f, std::vector<knn_word_t> &w) {
    w.assign(f.size() / KNN_VEC, knn_word_t(0));
    for (size_t k = 0; k < w.size(); k++) {
        knn_word_t x = 0;
        for (int l = 0; l < KNN_VEC; l++) {
            uint32_t raw = knn_f2u(f[k * KNN_VEC + l]);
            x.range(32 * l + 31, 32 * l) = raw;
        }
        w[k] = x;
    }
}

static int compare(const char *name, const std::vector<uint32_t> &got, const std::vector<uint32_t> &ref,
                   unsigned long long ref_sum, int first_special) {
    int bad = 0, bad_special = 0;
    for (size_t q = 0; q < ref.size(); q++) {
        if (got[q] != ref[q]) {
            if (bad < 5) printf("    %s: query %zu -> %u, reference %u%s\n", name, q, got[q], ref[q],
                                (int) q < first_special ? " (special query)" : "");
            bad++;
            if ((int) q < first_special) bad_special++;
        }
    }
    unsigned long long s = checksum(got);
    printf("  %-22s mismatches = %d (special queries: %d)   checksum = %llu   %s\n", name, bad, bad_special, s,
           (bad == 0 && s == ref_sum) ? "OK" : "FAIL");
    return (bad != 0 || s != ref_sum);
}

/* ------------------------------------------------------------------------------------------------- */
int main(int argc, char **argv) {
    const int n = argc > 1 ? atoi(argv[1]) : 4336;      /* training points (WISDM table of the assignment) */
    const int m = argc > 2 ? atoi(argv[2]) : 1082;      /* queries */
    if (argc > 3) rng_state ^= (uint64_t) strtoull(argv[3], 0, 10) * 0x9E3779B97F4A7C15ULL;

    if (n < 3 || n > KNN_N_MAX || m < 1 || m > KNN_M_MAX) {
        printf("n must be in [3, %d] and m in [1, %d]\n", KNN_N_MAX, KNN_M_MAX);
        return 1;
    }
    const int ncls = NUM_CLASSES;
    const bool can_special = (n >= 30 && m >= 10);
    const int  n_special   = can_special ? 10 : 0;       /* the first queries are the hand-made ones */

    printf("knn HLS testbench: D=%d  DROW=%d  VEC=%d  W=%d  n=%d  m=%d  classes=%d  quirk=%d\n",
           KNN_D, KNN_DROW, KNN_VEC, KNN_W, n, m, ncls, KNN_BASELINE_QUIRK);

    /* ---- synthetic data: one Gaussian-like cluster per class, features in [0,1] (already normalised) ---- */
    std::vector<float> centre((size_t) ncls * KNN_D);
    for (size_t i = 0; i < centre.size(); i++) centre[i] = 0.15f + 0.7f * rnd01();

    std::vector<float> train((size_t) n * KNN_DROW, 0.0f), query((size_t) m * KNN_DROW, 0.0f);
    std::vector<uint32_t> truth(m, 0);
    for (int i = 0; i < n; i++) {
        uint32_t c = rnd32() % ncls;
        for (int j = 0; j < KNN_D; j++)
            train[(size_t) i * KNN_DROW + j] = clamp01(centre[c * KNN_D + j] + 0.30f * (rnd01() - 0.5f));
        train[(size_t) i * KNN_DROW + KNN_D] = knn_u2f(c);        /* raw uint32 class id */
    }
    for (int q = 0; q < m; q++) {
        uint32_t c = rnd32() % ncls;
        truth[q] = c;
        for (int j = 0; j < KNN_D; j++)
            query[(size_t) q * KNN_DROW + j] = clamp01(centre[c * KNN_D + j] + 0.30f * (rnd01() - 0.5f));
    }

    /* ---- corner cases ---- */
    if (can_special) {
        /* exact duplicates of training points with a DIFFERENT class: tie rule = lowest index wins */
        for (int i = 10; i < n - 1; i += 37) {
            memcpy(&train[(size_t) (i + 1) * KNN_DROW], &train[(size_t) i * KNN_DROW], KNN_D * sizeof(float));
            uint32_t other = (knn_f2u(train[(size_t) i * KNN_DROW + KNN_D]) + 1) % ncls;
            train[(size_t) (i + 1) * KNN_DROW + KNN_D] = knn_u2f(other);
        }
        /* case A: points 0, 1 and 5 form a tight group; 5 has class 2, points 0 and 1 have class 1.
           A query sitting on point 5 has neighbours 5, 0, 1 -> true vote = 1, baseline (in-place copy) = 2 */
        for (int j = 0; j < KNN_D; j++) {
            float b = train[(size_t) 5 * KNN_DROW + j];
            train[(size_t) 0 * KNN_DROW + j] = clamp01(b - 0.001f);
            train[(size_t) 1 * KNN_DROW + j] = clamp01(b - 0.002f);
        }
        train[(size_t) 0 * KNN_DROW + KNN_D] = knn_u2f(1);
        train[(size_t) 1 * KNN_DROW + KNN_D] = knn_u2f(1);
        train[(size_t) 5 * KNN_DROW + KNN_D] = knn_u2f(2);
        /* case B (tie order decides the vote): points 20 and 21 are identical (classes 3 and 4), point 22 is
           the third neighbour (class 5). Lowest index first -> classes (3,4,5) -> vote 3. Highest first -> 4. */
        for (int j = 0; j < KNN_D; j++) {
            float b = train[(size_t) 20 * KNN_DROW + j];
            train[(size_t) 21 * KNN_DROW + j] = b;
            train[(size_t) 22 * KNN_DROW + j] = clamp01(b > 0.5f ? b - 0.002f : b + 0.002f);
        }
        train[(size_t) 20 * KNN_DROW + KNN_D] = knn_u2f(3 % ncls);
        train[(size_t) 21 * KNN_DROW + KNN_D] = knn_u2f(4 % ncls);
        train[(size_t) 22 * KNN_DROW + KNN_D] = knn_u2f(5 % ncls);
        for (int j = 0; j < KNN_D; j++) {
            query[(size_t) 0 * KNN_DROW + j] = train[(size_t) 0 * KNN_DROW + j];                 /* on point 0 */
            query[(size_t) 1 * KNN_DROW + j] = train[(size_t) 1 * KNN_DROW + j];                 /* on point 1 */
            query[(size_t) 2 * KNN_DROW + j] = train[(size_t) 10 * KNN_DROW + j];                /* on a duplicated pair */
            query[(size_t) 3 * KNN_DROW + j] = train[(size_t) 47 * KNN_DROW + j];                /* on the next duplicated pair */
            query[(size_t) 4 * KNN_DROW + j] = 0.5f * (train[j] + train[(size_t) 1 * KNN_DROW + j]);  /* between 0 and 1 */
            query[(size_t) 5 * KNN_DROW + j] = train[(size_t) 5 * KNN_DROW + j];                 /* case A */
            query[(size_t) 6 * KNN_DROW + j] = clamp01(train[(size_t) 5 * KNN_DROW + j] + 0.0005f); /* near case A */
            query[(size_t) 7 * KNN_DROW + j] = train[(size_t) (n - 1) * KNN_DROW + j];           /* last point (odd n) */
            query[(size_t) 8 * KNN_DROW + j] = train[(size_t) 3 * KNN_DROW + j];                 /* on point 3 */
            query[(size_t) 9 * KNN_DROW + j] = train[(size_t) 20 * KNN_DROW + j];                /* case B */
        }
    }

    /* ---- reference (baseline) ---- */
    std::vector<uint32_t> ref(m), ref1(m), c0(m, 0xFFFFFFFFu), c1(m, 0xFFFFFFFFu), c1s(m, 0xFFFFFFFFu);
    for (int q = 0; q < m; q++) {
        ref[q]  = ref_classify(&query[(size_t) q * KNN_DROW], train.data(), n, true);                 /* baseline */
        ref1[q] = KNN_BASELINE_QUIRK ? ref[q]
                                     : ref_classify(&query[(size_t) q * KNN_DROW], train.data(), n, false);
    }
    unsigned long long ref_sum = checksum(ref), ref1_sum = checksum(ref1);

    int right = 0;
    for (int q = n_special; q < m; q++) right += (ref[q] == truth[q]);
    printf("  reference (baseline)   checksum = %llu   accuracy on synthetic clusters = %.2f %%\n",
           ref_sum, m > n_special ? 100.0 * right / (m - n_special) : 0.0);
    if (!KNN_BASELINE_QUIRK) printf("  reference (true 3-NN)  checksum = %llu   (reference for knn_v1, quirk off)\n", ref1_sum);

    /* ---- knn_v0 : float buffers ---- */
    knn_v0(train.data(), query.data(), c0.data(), n, m);

    /* ---- knn_v1 : packed words, batch and streaming ---- */
    std::vector<knn_word_t> tw, qw;
    pack_words(train, tw);
    pack_words(query, qw);
    knn_v1(tw.data(), qw.data(), c1.data(), n, m);
    for (int q = 0; q < m; q++)                                /* streaming: one query per call */
        knn_v1(tw.data(), qw.data() + (size_t) q * KNN_W, &c1s[q], n, 1);

    /* ---- verdict ---- */
    int fail = 0;
    fail |= compare("knn_v0",            c0,  ref, ref_sum, n_special);
    fail |= compare("knn_v1 (batch)",    c1,  ref1, ref1_sum, n_special);
    fail |= compare("knn_v1 (streaming)", c1s, ref1, ref1_sum, n_special);

    printf("%s\n", fail ? "TEST FAILED" : "TEST PASSED");
    return fail ? 1 : 0;
}
