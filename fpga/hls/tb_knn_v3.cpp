/**
 *  Testbench for knn_v3 (CP3). C simulation with g++ on micro-03 (hls_stream.h comes with Vitis HLS):
 *
 *    g++ -std=c++14 -O2 -I$XILINX_HLS/include -I. [-DKNN_TW=10|16 -DKNN_NQ=.. -DKNN_PORTS=1|2] \
 *        knn_v3.cpp tb_knn_v3.cpp -o tb_knn_v3
 *    ./tb_knn_v3                                   synthetic data (n=2001, m=301) + ties + out-of-range queries
 *    ./tb_knn_v3 real <scenario dir> [m] [dump]    real data (har-knn scenario dir), first m queries; optional
 *                                                  dump of the CPU build (DUMP=... ./bin/<build>) must match too
 *
 *  REFERENCE = knn_fx.c mode 0 re-typed: TW=16: Q3.13 (rint(x*2^13), 16-bit saturation) for both sets;
 *  TW=10: FX_DEC=1 (training k = rint(1000x) used as k << DECS, queries rint(x * 1000 * 2^DECS), 16-bit saturation).
 *  Exact uint64 distance, select_3_nearest with the in-place copy quirk, plurality_voting_3.
 *  knn_v3 must give identical classes in one batch call, in calls of KNN_NQ queries and in calls of one query.
 *  Exit code 0 = PASS.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "knn_v3_hls.h"

#define NUM_CLASSES (KNN_D > 50 ? 22 : 6)
static const int64_t QMAX = 32767, QMIN = -32768;

static int64_t sat16(double v) { return v > QMAX ? QMAX : v < QMIN ? QMIN : (int64_t) v; }
#if KNN_TW == 16
static int64_t q_from(float x) { return sat16(rint((double) x * 8192.0)); }
static int64_t t_from(float x) { return sat16(rint((double) x * 8192.0)); }
static uint64_t t_raw(int64_t t) { return (uint64_t) t; }                 /* two's complement in the slot */
#else
static int64_t q_from(float x) { return sat16(rint((double) x * 1000.0 * (double) (1 << KNN_DECS))); }
static int64_t t_from(float x) { return sat16(rint((double) x * 1000.0) * (double) (1 << KNN_DECS)); }
static uint64_t t_raw(int64_t t) { return (uint64_t) (t >> KNN_DECS); }  /* k */
#endif

static uint64_t ref_dist(const int64_t *a, const int64_t *b) {
    uint64_t acc = 0;
    for (int j = 0; j < KNN_D; j++) { int64_t d = a[j] - b[j]; acc += (uint64_t) (d * d); }
    return acc;
}
static uint32_t ref_classify(const int64_t *q, const std::vector<int64_t> &tr, const std::vector<int> &cl, int n) {
    uint64_t md1 = ref_dist(q, &tr[0]), md2 = ref_dist(q, &tr[KNN_D]), md3 = ref_dist(q, &tr[2 * KNN_D]), t;
    int di1 = 0, di2 = 1, di3 = 2, ti;
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
    if (md2 > md3) { t = md2; md2 = md3; md3 = t; ti = di2; di2 = di3; di3 = ti; }
    if (md1 > md2) { t = md1; md1 = md2; md2 = t; ti = di1; di1 = di2; di2 = ti; }
    for (int i = 3; i < n; i++) {
        uint64_t d = ref_dist(q, &tr[(size_t) i * KNN_D]);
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

/* ---- packing (knn_v3_hls.h layout) ------------------------------------------------------------- */
static void pack_train(const std::vector<int64_t> &fx, const std::vector<int> &cl, int n, std::vector<knn_word_t> &w) {
    w.assign((size_t) n * KNN_TWPR, 0);
    for (int r = 0; r < n; r++)
        for (int s = 0; s < KNN_TWPR * KNN_TL; s++) {
            uint64_t v = s < KNN_D ? t_raw(fx[(size_t) r * KNN_D + s]) : s == KNN_D ? (uint64_t) cl[r] : 0;
            int l = s % KNN_TL;
            w[(size_t) r * KNN_TWPR + s / KNN_TL].range(KNN_TW * l + KNN_TW - 1, KNN_TW * l) = (ap_uint<KNN_TW>) v;
        }
}
static void pack_queries(const std::vector<int64_t> &fx, int m, std::vector<knn_word_t> &w) {
    w.assign((size_t) m * KNN_QWPR, 0);
    for (int r = 0; r < m; r++)
        for (int s = 0; s < KNN_D; s++) {
            int j = s / KNN_TL, l = s % KNN_TL;                 /* group j, 16-bit lane l (4 per word) */
            knn_word_t &word = w[(size_t) r * KNN_QWPR + j * KNN_QWPJ + l / 4];
            word.range(16 * (l % 4) + 15, 16 * (l % 4)) = (ap_uint<16>) (uint64_t) fx[(size_t) r * KNN_D + s];
        }
}

static unsigned long long checksum(const std::vector<uint32_t> &c) {
    unsigned long long h = 1469598103934665603ULL;
    for (uint32_t x : c) h = (h ^ (unsigned char) x) * 1099511628211ULL;
    return h;
}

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

static void run(const std::vector<knn_word_t> &trw, const knn_word_t *q, uint32_t *cls, int n, int m) {
#if KNN_PORTS == 2
    knn_v3(trw.data(), &trw[(size_t) KNN_V3_NA(n) * KNN_TWPR], q, cls, n, m);
#else
    knn_v3(trw.data(), q, cls, n, m);
#endif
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
        n = 2001; m = 301;                                 /* odd n (two ports), m not a multiple of NQ */
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < KNN_D; j++) trf.push_back((float) (rnd32() % 1001) / 1000.0f);   /* k / 1000 */
            trc.push_back(rnd32() % NUM_CLASSES);
        }
        for (int j = 0; j < KNN_D; j++) trf[KNN_D + j] = trf[j];           /* point 1 = point 0, other class */
        trc[1] = (trc[0] + 1) % NUM_CLASSES;
        int last = KNN_V3_NA(n);                                           /* first row of the second half */
        for (int j = 0; j < KNN_D; j++) trf[(size_t) last * KNN_D + j] = trf[(size_t) 7 * KNN_D + j];   /* cross-half tie */
        trc[last] = (trc[7] + 2) % NUM_CLASSES;
        for (int i = 0; i < m; i++) {
            int base = rnd32() % n;
            for (int j = 0; j < KNN_D; j++) tef.push_back(trf[(size_t) base * KNN_D + j] + (rnd01() - 0.5f) * 0.2f);
            tec.push_back(trc[base]);
        }
        for (int j = 0; j < KNN_D; j++) { tef[j] = trf[j]; tef[KNN_D + j] = trf[(size_t) 7 * KNN_D + j]; }  /* ties */
        tef[2 * KNN_D] = 1.7f; tef[2 * KNN_D + 1] = -0.6f; tef[2 * KNN_D + 2] = 3.5f;   /* out of [0,1]; 3.5 saturates */
    }
    printf("knn_v3 TB: TW=%d DECS=%d NQ=%d PORTS=%d D=%d, %s data, n=%d m=%d, %d training words/row, %d query words/row\n",
           KNN_TW, KNN_DECS, KNN_NQ, KNN_PORTS, KNN_D, real ? "real" : "synthetic", n, m, KNN_TWPR, KNN_QWPR);

    std::vector<int64_t> trq(trf.size()), teq(tef.size());
    for (size_t i = 0; i < trf.size(); i++) trq[i] = t_from(trf[i]);
    for (size_t i = 0; i < tef.size(); i++) teq[i] = q_from(tef[i]);

    std::vector<uint32_t> ref(m);
    for (int i = 0; i < m; i++) ref[i] = ref_classify(&teq[(size_t) i * KNN_D], trq, trc, n);

    std::vector<knn_word_t> trw, tew;
    pack_train(trq, trc, n, trw);
    pack_queries(teq, m, tew);

    std::vector<uint32_t> hwb(m), hwg(m), hws(m);
    run(trw, tew.data(), hwb.data(), n, m);                                     /* one batch */
    int gm = real ? (m < 3 * KNN_NQ ? m : 3 * KNN_NQ) : m;
    for (int i = 0; i < gm; i += KNN_NQ)                                         /* calls of NQ queries */
        run(trw, &tew[(size_t) i * KNN_QWPR], &hwg[i], n, gm - i < KNN_NQ ? gm - i : KNN_NQ);
    int sm = real ? (m < 10 ? m : 10) : 40;                                      /* one query per call */
    for (int i = 0; i < sm; i++) run(trw, &tew[(size_t) i * KNN_QWPR], &hws[i], n, 1);

    int eb = 0, eg = 0, es = 0, wrong = 0;
    for (int i = 0; i < m; i++) { eb += hwb[i] != ref[i]; wrong += (int) ref[i] != tec[i]; }
    for (int i = 0; i < gm; i++) eg += hwg[i] != ref[i];
    for (int i = 0; i < sm; i++) es += hws[i] != ref[i];
    printf("reference   : accuracy %.2f%% on these %d queries, checksum %016llx\n", 100.0 * (m - wrong) / m, m, checksum(ref));
    printf("knn_v3 batch: %d of %d classes differ, checksum %016llx\n", eb, m, checksum(hwb));
    printf("knn_v3 NQ   : %d of %d differ;  one query per call: %d of %d differ\n", eg, gm, es, sm);
    int ed = 0;
    if (real && argc > 4) {
        std::vector<float> dump = read_numbers(argv[4]);
        for (int i = 0; i < m; i++) ed += (int) dump[i] != (int) ref[i];
        printf("CPU build (%s): %d of %d classes differ from the reference\n", argv[4], ed, m);
    }
    bool ok = eb == 0 && eg == 0 && es == 0 && ed == 0;
    printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
