/**
 *  Testbench for knn_v2 (fixed point, Checkpoint 3). C simulation with g++ or vitis-run:
 *
 *    g++ -std=c++14 -O2 -I$XILINX_HLS/include -I. [-DKNN_FXW=16 -DKNN_FXF=12 -DKNN_FX_MODE=0] \
 *        knn_v2.cpp tb_knn_fx.cpp -o tb_knn_fx
 *    ./tb_knn_fx                                   synthetic data (n=2000, m=300) + corner cases
 *    ./tb_knn_fx real <scenario dir> [m] [dump]    real data: har-knn scenario-wisdm (train1_norm.dat,
 *                                                  test1_notnorm.dat, min.dat, max.dat), first m queries;
 *                                                  optional: classes dumped by the CPU fixed-point build
 *                                                  (DUMP=... ./bin/<DT=4 build>) must match too
 *
 *  REFERENCE = the CPU fixed-point code of har-knn (knn_fx.c) re-typed here: same conversion
 *  (rint(x*2^F), saturation), same distance loop with the same saturations, select_3_nearest order with the
 *  in-place copy quirk, plurality_voting_3. knn_v2 must give identical classes, in one batch call and with one
 *  query per call (streaming). Exit code 0 = PASS.
 *  hls_stream.h comes with Vitis HLS: build this on micro-03 (no stub on the laptop).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "knn_fx_hls.h"

#define NUM_CLASSES (KNN_D > 50 ? 22 : 6)
static const int64_t FXMAX = (int64_t) ((1ULL << (KNN_FXW - 1)) - 1), FXMIN = -FXMAX - 1;

/* ---- the CPU reference (knn_fx.c) ------------------------------------------------------------- */
static int64_t fx_from(float x) {
    double v = rint((double) x * (double) (1LL << KNN_FXF));
    if (v > (double) FXMAX) return FXMAX;
    if (v < (double) FXMIN) return FXMIN;
    return (int64_t) v;
}
#if KNN_FX_MODE == 0
typedef uint64_t refd_t;
#else
typedef int64_t refd_t;
#endif
static refd_t ref_dist(const int64_t *a, const int64_t *b) {
#if KNN_FX_MODE == 0
    uint64_t acc = 0;
    for (int j = 0; j < KNN_D; j++) {
        int64_t d = a[j] - b[j];
        uint64_t p = (uint64_t) (d * d);
        uint64_t s = acc + p;
        if (s < acc) s = UINT64_MAX;
        acc = s;
    }
    return acc;
#else
    int64_t acc = 0;
    for (int j = 0; j < KNN_D; j++) {
        int64_t d = a[j] - b[j];
        if (d > FXMAX) d = FXMAX; else if (d < FXMIN) d = FXMIN;
        int64_t p = (int64_t) (((uint64_t) (d * d)) >> KNN_FXF);
        if (p > FXMAX) p = FXMAX;
        acc += p;
        if (acc > FXMAX) acc = FXMAX;
    }
    return acc;
#endif
}
static uint32_t ref_classify(const int64_t *q, const std::vector<int64_t> &tr, const std::vector<int> &cl, int n) {
    refd_t md1 = ref_dist(q, &tr[0]), md2 = ref_dist(q, &tr[KNN_D]), md3 = ref_dist(q, &tr[2 * KNN_D]), t;
    int di1 = 0, di2 = 1, di3 = 2, ti;
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
    if (md2 > md3) { t = md2; md2 = md3; md3 = t; ti = di2; di2 = di3; di3 = ti; }
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
    for (int i = 3; i < n; i++) {
        refd_t d = ref_dist(q, &tr[(size_t) i * KNN_D]);
        if (d < md1)      { md3 = md2; di3 = di2; md2 = md1; di2 = di1; md1 = d; di1 = i; }
        else if (d < md2) { md3 = md2; di3 = di2; md2 = d; di2 = i; }
        else if (d < md3) { md3 = d; di3 = i; }
    }
    int s0 = cl[di1], s1 = cl[di2], s2 = cl[di3];
#if KNN_BASELINE_QUIRK
    s1 = (di2 == 0) ? s0 : cl[di2];
    s2 = (di3 == 0) ? s0 : (di3 == 1) ? s1 : cl[di3];
#endif
    int c = s0;
    if (s0 == s2) c = s0; else if (s1 == s2) c = s1;
    return (uint32_t) c;
}

/* ---- packing into 64-bit words (knn_fx_hls.h layout) ------------------------------------------- */
static void pack(const std::vector<int64_t> &fx, const std::vector<int> &cl, int rows, std::vector<knn_fx_word_t> &w) {
    w.assign((size_t) rows * KNN_FX_WPR, 0);
    for (int r = 0; r < rows; r++)
        for (int s = 0; s < KNN_FX_DROW; s++) {
            uint64_t v = 0;
            if (s < KNN_D) v = (uint64_t) fx[(size_t) r * KNN_D + s];
            else if (s == KNN_D) v = (uint64_t) (cl.empty() ? 0 : cl[r]);
            knn_fx_word_t &word = w[(size_t) r * KNN_FX_WPR + s / KNN_FX_L];
            int l = s % KNN_FX_L;
            word.range(KNN_FXW * l + KNN_FXW - 1, KNN_FXW * l) = (ap_uint<KNN_FXW>) v;   /* two's complement */
        }
}

static unsigned long long checksum(const std::vector<uint32_t> &c) {
    unsigned long long h = 1469598103934665603ULL;
    for (uint32_t x : c) h = (h ^ (unsigned char) x) * 1099511628211ULL;
    return h;
}

/* ---- data ----------------------------------------------------------------------------------------- */
static uint64_t rs = 88172645463325252ULL;
static uint32_t rnd32() { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t) (rs >> 16); }
static float rnd01() { return (rnd32() & 0xFFFFFF) / 16777216.0f; }

static std::vector<float> read_numbers(const std::string &path) {
    std::vector<float> v; FILE *f = fopen(path.c_str(), "r");
    if (!f) { fprintf(stderr, "cannot open %s\n", path.c_str()); exit(1); }
    int c; std::string tok;
    while ((c = fgetc(f)) != EOF) {
        if ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == 'e' || c == 'E' || c == '+') tok += (char) c;
        else { if (!tok.empty()) v.push_back((float) atof(tok.c_str())); tok.clear(); }
    }
    if (!tok.empty()) v.push_back((float) atof(tok.c_str()));
    fclose(f); return v;
}

int main(int argc, char **argv) {
    std::vector<float> trf, tef; std::vector<int> trc, tec;
    int n, m;
    bool real = argc > 1 && !strcmp(argv[1], "real");
    if (real) {
        std::string d = argv[2];
        std::vector<float> a = read_numbers(d + "/train1_norm.dat"), b = read_numbers(d + "/test1_notnorm.dat");
        std::vector<float> mn = read_numbers(d + "/min.dat"), mx = read_numbers(d + "/max.dat");
        n = (int) (a.size() / (KNN_D + 1)); int mt = (int) (b.size() / (KNN_D + 1));
        m = argc > 3 ? atoi(argv[3]) : 200; if (m > mt) m = mt;
        for (int i = 0; i < n; i++) { for (int j = 0; j < KNN_D; j++) trf.push_back(a[(size_t) i * (KNN_D + 1) + j]); trc.push_back((int) a[(size_t) i * (KNN_D + 1) + KNN_D]); }
        for (int i = 0; i < m; i++) {
            for (int j = 0; j < KNN_D; j++) {           /* minmax_normalize_point, in float */
                float x = b[(size_t) i * (KNN_D + 1) + j];
                float v = (x - mn[j]) / (mx[j] - mn[j]);
                if (isnan(v)) v = 0.0f; else if (isinf(v)) v = 1.0f;
                tef.push_back(v);
            }
            tec.push_back((int) b[(size_t) i * (KNN_D + 1) + KNN_D]);
        }
    } else {
        n = 2000; m = 300;
        for (int i = 0; i < n; i++) { for (int j = 0; j < KNN_D; j++) trf.push_back(rnd01()); trc.push_back(rnd32() % NUM_CLASSES); }
        for (int j = 0; j < KNN_D; j++) trf[KNN_D + j] = trf[j];          /* point 1 = point 0, other class */
        trc[1] = (trc[0] + 1) % NUM_CLASSES;
        for (int i = 0; i < m; i++) {
            int base = rnd32() % n;
            for (int j = 0; j < KNN_D; j++) tef.push_back(trf[(size_t) base * KNN_D + j] + (rnd01() - 0.5f) * 0.2f);
            tec.push_back(trc[base]);
        }
        for (int j = 0; j < KNN_D; j++) { tef[j] = trf[j]; tef[KNN_D + j] = trf[j] + 1e-6f; }  /* ties on points 0/1 */
        tef[2 * KNN_D] = 1.7f; tef[2 * KNN_D + 1] = -0.6f;                    /* out of [0,1] (saturates for small I) */
    }
    printf("knn_v2 TB: W=%d F=%d mode=%d D=%d, %s data, n=%d m=%d, %d words/row (II=%d)\n",
           KNN_FXW, KNN_FXF, KNN_FX_MODE, KNN_D, real ? "real" : "synthetic", n, m, KNN_FX_WPR, KNN_FX_WPR);

    std::vector<int64_t> trq(trf.size()), teq(tef.size());
    for (size_t i = 0; i < trf.size(); i++) trq[i] = fx_from(trf[i]);
    for (size_t i = 0; i < tef.size(); i++) teq[i] = fx_from(tef[i]);

    std::vector<uint32_t> ref(m);
    for (int i = 0; i < m; i++) ref[i] = ref_classify(&teq[(size_t) i * KNN_D], trq, trc, n);

    std::vector<knn_fx_word_t> trw, tew;
    pack(trq, trc, n, trw);
    pack(teq, std::vector<int>(), m, tew);

    std::vector<uint32_t> hwb(m), hws(m);
    knn_v2(trw.data(), tew.data(), hwb.data(), n, m);
    int stream_m = real ? (m < 20 ? m : 20) : m;          /* streaming: one query per call */
    for (int i = 0; i < stream_m; i++) knn_v2(trw.data(), &tew[(size_t) i * KNN_FX_WPR], &hws[i], n, 1);

    int eb = 0, es = 0, wrong = 0;
    for (int i = 0; i < m; i++) { eb += hwb[i] != ref[i]; wrong += (int) ref[i] != tec[i]; }
    for (int i = 0; i < stream_m; i++) es += hws[i] != ref[i];
    printf("reference : accuracy %.2f%% on these %d queries, checksum %016llx\n", 100.0 * (m - wrong) / m, m, checksum(ref));
    printf("knn_v2 batch : %d of %d classes differ, checksum %016llx\n", eb, m, checksum(hwb));
    printf("knn_v2 stream: %d of %d classes differ\n", es, stream_m);
    int ed = 0;
    if (real && argc > 4) {                               /* classes of the CPU build (DUMP) */
        std::vector<float> dump = read_numbers(argv[4]);
        for (int i = 0; i < m; i++) ed += (int) dump[i] != (int) ref[i];
        printf("CPU fixed-point build (%s): %d of %d classes differ from the reference\n", argv[4], ed, m);
    }
    bool ok = eb == 0 && es == 0 && ed == 0;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
