/* test_split.c - host check of the K=3 split used by the two-core ARM app (knn_split.c, fx_top3_* in knn_fx.c):
 * for every test query, the class from P workers (P = 2, 3, 5; even and uneven cuts) must equal the
 * serial reference (knn_classifyinstance_3 for DT=1/2, fx_classify_3 for DT=3/4).
 * Build (from fpga/arm, S = ../../JACABenchSuite/sources/har-knn):
 *   gcc -O3 -ffast-math -DK=3 -DDT=2 -DSPECIALIZED=1 -DSCENARIO_FEATURES=1 -DNUM_FEATURES=43 -DREAD=2 -DDIMEM=0 \
 *       -DSTREAMING=1 -DUSE_SQRT=0 -iquote $S/knn-ver1.0a/src -iquote $S/scenario-wisdm test_split.c knn_split.c \
 *       $S/knn-ver1.0a/src/{knn,utils,features,knn_fx}.c -lm -o test_split && ./test_split
 *   (fixed point: -DDT=4 -DFX_FRAC=13 [-DFX_MODE=1]; PAMAP2: -DSCENARIO_FEATURES=2 -DNUM_FEATURES=90 and scenario-pamap2) */
#include <stdio.h>
#include "params.h"
#include "types.h"
#include "features.h"
#include "knn.h"
#include "knn_split.h"
#if DT >= 3
#include "knn_fx.h"
static FxPoint fx_train[NUM_KNOWN_POINTS];
#endif
static Point known_points[NUM_KNOWN_POINTS] = {
#include "train1_norm.dat"
};
static Point new_points[NUM_NEW_POINTS] = {
#include "test1_notnorm.dat"
};
static DATA_TYPE feat_min[NUM_FEATURES] = {
#include "min.dat"
};
static DATA_TYPE feat_max[NUM_FEATURES] = {
#include "max.dat"
};

int main(void) {
    const int n = NUM_KNOWN_POINTS, nf = NUM_FEATURES;
    /* cut points per test: {P, cuts...} as fractions of n; 2 even, 2 at the very start (workers with 1-2 points) */
    const int tests[][6] = { {2, n / 2}, {2, 1}, {2, 2}, {3, n / 3, 2 * n / 3}, {5, 1, 2, 3, n - 1}, {2, n - 1} };
    const int ntests = sizeof(tests) / sizeof(tests[0]);
    int bad[8] = {0}, hits = 0;
#if DT >= 3
    if (fx_init() < 0) return 1;
    fx_convert_train(known_points, fx_train, n, nf);
#endif
    for (int i = 0; i < NUM_NEW_POINTS; i++) {
        Point np = new_points[i];
        minmax_normalize_point(feat_min, feat_max, &np, nf);
#if DT >= 3
        fx_t q[NUM_FEATURES];
        fx_convert(np.features, q, nf);
        CLASS_ID_TYPE ref = fx_classify_3(q, fx_train, n, nf);
#else
        CLASS_ID_TYPE ref = knn_classifyinstance_3(&np, known_points, n, nf);
#endif
        hits += (ref == np.classification_id);
        for (int t = 0; t < ntests; t++) {
            int P = tests[t][0], lo = 0;
#if DT >= 3
            FxTop3 all, part; fx_top3_init(&all);
#else
            Top3f all, part; top3f_init(&all);
#endif
            for (int w = 0; w < P; w++) {
                int hi = (w == P - 1) ? n : tests[t][1 + w];
#if DT >= 3
                fx_top3_init(&part); fx_top3_scan(q, fx_train, lo, hi, nf, &part); fx_top3_merge(&all, &part);
#else
                top3f_init(&part); top3f_scan(np.features, known_points, lo, hi, nf, &part); top3f_merge(&all, &part);
#endif
                lo = hi;
            }
#if DT >= 3
            CLASS_ID_TYPE c = fx_top3_finish(&all, fx_train);
#else
            CLASS_ID_TYPE c = top3f_finish(&all, known_points);
#endif
            bad[t] += (c != ref);
        }
    }
    int tot = 0;
    for (int t = 0; t < ntests; t++) { printf("split %d (P=%d): %d of %d classes differ\n", t, tests[t][0], bad[t], NUM_NEW_POINTS); tot += bad[t]; }
    printf("reference accuracy %.2f%%  ->  %s\n", 100.0 * hits / NUM_NEW_POINTS, tot ? "FAIL" : "PASS");
    return tot != 0;
}
