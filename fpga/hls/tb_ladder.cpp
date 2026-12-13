/* tb_ladder.cpp - C simulation (g++) of one ladder step (knn_ladder.cpp, -DKNN_STEP=2..5) against knn_v0.cpp
 * built without sqrt (step 1). Synthetic clustered data in [0,1], with duplicated training points of different
 * classes (ties) and queries placed on training points 0 and 1 (the in-place copy quirk). Prints PASS/FAIL. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "knn_hls.h"

void knn_v0(const float *train, const float *queries, uint32_t *classes, int num_train, int num_queries);
#if KNN_STEP <= 3
void knn_lad(const float *train, const float *queries, uint32_t *classes, int num_train, int num_queries);
#else
void knn_lad(const knn_word_t *train, const knn_word_t *queries, uint32_t *classes, int num_train, int num_queries);
#endif

static uint64_t s = 88172645463325252ULL;
static uint32_t rnd32() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t) s; }
static float rnd01() { return (rnd32() & 0xFFFFFF) / 16777216.0f; }
static float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

static void pack(const std::vector<float> &f, std::vector<knn_word_t> &w) {
    w.assign(f.size() / KNN_VEC, 0);
    for (size_t i = 0; i < w.size(); i++)
        for (int l = 0; l < KNN_VEC; l++) w[i].range(32 * l + 31, 32 * l) = knn_f2u(f[i * KNN_VEC + l]);
}

int main(int argc, char **argv) {
    const int n = argc > 1 ? atoi(argv[1]) : 2000, m = argc > 2 ? atoi(argv[2]) : 300, ncls = 6;
    std::vector<float> centre(ncls * KNN_D), train((size_t) n * KNN_DROW, 0.f), query((size_t) m * KNN_DROW, 0.f);
    for (auto &c : centre) c = 0.15f + 0.7f * rnd01();
    for (int i = 0; i < n; i++) {
        const uint32_t c = rnd32() % ncls;
        for (int j = 0; j < KNN_D; j++) train[(size_t) i * KNN_DROW + j] = clamp01(centre[c * KNN_D + j] + 0.3f * (rnd01() - 0.5f));
        train[(size_t) i * KNN_DROW + KNN_D] = knn_u2f(c);
    }
    for (int i = 10; i + 1 < n; i += 37) {                  /* duplicates with another class: ties */
        memcpy(&train[(size_t) (i + 1) * KNN_DROW], &train[(size_t) i * KNN_DROW], KNN_D * sizeof(float));
        train[(size_t) (i + 1) * KNN_DROW + KNN_D] = knn_u2f((knn_f2u(train[(size_t) i * KNN_DROW + KNN_D]) + 1) % ncls);
    }
    for (int q = 0; q < m; q++) {
        const int on = (q < 4) ? (q % 2) : (q < 20 ? 10 + 37 * (q - 4) % (n - 12) : -1);
        const uint32_t c = rnd32() % ncls;
        for (int j = 0; j < KNN_D; j++)
            query[(size_t) q * KNN_DROW + j] = on >= 0 ? train[(size_t) on * KNN_DROW + j]
                                                       : clamp01(centre[c * KNN_D + j] + 0.3f * (rnd01() - 0.5f));
    }
    std::vector<uint32_t> ref(m), got(m);
    knn_v0(train.data(), query.data(), ref.data(), n, m);
#if KNN_STEP <= 3
    knn_lad(train.data(), query.data(), got.data(), n, m);
#else
    std::vector<knn_word_t> tw, qw;
    pack(train, tw); pack(query, qw);
    knn_lad(tw.data(), qw.data(), got.data(), n, m);
#endif
    int bad = 0;
    for (int q = 0; q < m; q++) bad += got[q] != ref[q];
    printf("%s ladder step %d: n=%d m=%d, %d of %d classes differ from knn_v0 (no sqrt)\n", bad ? "FAIL" : "PASS",
           KNN_STEP, n, m, bad, m);
    return bad != 0;
}
