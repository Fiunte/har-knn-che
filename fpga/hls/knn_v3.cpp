/**
 *  knn_v3 - see knn_v3_hls.h. DATAFLOW: load queries / load training (one or two ports) -> compute -> store.
 *  Mode 0 arithmetic only, bit-exact with knn_fx.c (FX_MODE=0; FX_DEC=1 for KNN_TW=10).
 */
#include "hls_stream.h"
#include "knn_v3_hls.h"

typedef ap_int<KNN_QW>          q_t;
typedef ap_int<KNN_QW + 2>      diff_t;                   /* q - t, |q|, |t| < 2^15 */
typedef ap_uint<2 * KNN_QW + 2> sq_t;                     /* one square */
typedef ap_uint<2 * KNN_QW + 8> sum_t;                    /* exact sum of up to 256 squares */
typedef ap_uint<2 * KNN_QW + 9> dist_t;                   /* one spare bit for the sentinel */

/* training slot -> value in the query scale (knn_fx.c: fx_from / fx_from_train) */
static inline diff_t train_value(ap_uint<KNN_TW> raw) {
#pragma HLS INLINE
#if KNN_TW == 16
    return (diff_t) (q_t) raw;                             /* signed Q3.13 */
#else
    return (diff_t) (((ap_uint<KNN_TW + KNN_DECS>) raw) << KNN_DECS);   /* k * 2^DECS, k = 0..1000 */
#endif
}

static inline sq_t term(q_t q, diff_t t) {
#pragma HLS INLINE
    diff_t d = (diff_t) q - t;
    return (sq_t) (d * d);
}

#if KNN_NQ_LUT
/* the same square in LUTs (CP3: more queries per pass than the 220 DSP48s allow): |d| < 2^17 as an unsigned
   17 x 17 fabric multiplier */
static inline sq_t term_lut(q_t q, diff_t t) {
#pragma HLS INLINE
    const diff_t d = (diff_t) q - t;
    const ap_uint<KNN_QW + 1> a = (ap_uint<KNN_QW + 1>) (d < 0 ? (diff_t) -d : d);
    const sq_t p = (sq_t) (a * a);
#pragma HLS BIND_OP variable=p op=mul impl=fabric
    return p;
}
#endif

template <int LO, int N> struct TreeSum {
    static inline sum_t run(const sq_t *a) {
#pragma HLS INLINE
        return TreeSum<LO, N / 2>::run(a) + TreeSum<LO + N / 2, N - N / 2>::run(a);
    }
};
template <int LO> struct TreeSum<LO, 1> {
    static inline sum_t run(const sq_t *a) {
#pragma HLS INLINE
        return (sum_t) a[LO];
    }
};

/* strict '<' insertion on an ascending index scan: the lowest index wins ties (select_3_nearest) */
static inline void top3_insert(dist_t bd[3], uint16_t bi[3], uint8_t bl[3], dist_t d, uint16_t i, uint8_t l) {
#pragma HLS INLINE
    const dist_t   o0 = bd[0], o1 = bd[1], o2 = bd[2];
    const uint16_t i0 = bi[0], i1 = bi[1], i2 = bi[2];
    const uint8_t  l0 = bl[0], l1 = bl[1], l2 = bl[2];
    const bool lt0 = d < o0, lt1 = d < o1, lt2 = d < o2;
    bd[0] = lt0 ? d : o0;              bi[0] = lt0 ? i : i0;              bl[0] = lt0 ? l : l0;
    bd[1] = lt0 ? o0 : (lt1 ? d : o1); bi[1] = lt0 ? i0 : (lt1 ? i : i1); bl[1] = lt0 ? l0 : (lt1 ? l : l1);
    bd[2] = lt1 ? o1 : (lt2 ? d : o2); bi[2] = lt1 ? i1 : (lt2 ? i : i2); bl[2] = lt1 ? l1 : (lt2 ? l : l2);
}

/* one training word (word j of row idx) against every query of the group */
static inline void word_step(knn_word_t w, int j, uint16_t idx, q_t qf[KNN_NQ][KNN_TL][KNN_TWPR],
                             sum_t acc[KNN_NQ], dist_t bd[KNN_NQ][3], uint16_t bi[KNN_NQ][3], uint8_t bl[KNN_NQ][3]) {
#pragma HLS INLINE
    const bool last = (j == KNN_TWPR - 1);
    diff_t tv[KNN_TL];
#pragma HLS ARRAY_PARTITION variable=tv complete
    for (int l = 0; l < KNN_TL; l++) {
#pragma HLS UNROLL
        tv[l] = train_value((ap_uint<KNN_TW>) w.range(KNN_TW * l + KNN_TW - 1, KNN_TW * l));
    }
    const uint8_t label = (uint8_t) w.range(KNN_TW * KNN_LBL_LANE + 7, KNN_TW * KNN_LBL_LANE);
    for (int k = 0; k < KNN_NQ; k++) {
#pragma HLS UNROLL
        sq_t s[KNN_TL];
#pragma HLS ARRAY_PARTITION variable=s complete
        for (int l = 0; l < KNN_TL; l++) {
#pragma HLS UNROLL
            const bool valid = !last || l < KNN_LBL_LANE;  /* slot j*TL+l < KNN_D */
#if KNN_NQ_LUT
            if (k >= KNN_NQ - KNN_NQ_LUT) { s[l] = valid ? term_lut(qf[k][l][j], tv[l]) : (sq_t) 0; continue; }
#endif
            s[l] = valid ? term(qf[k][l][j], tv[l]) : (sq_t) 0;
        }
        const sum_t a = (j == 0 ? (sum_t) 0 : acc[k]) + TreeSum<0, KNN_TL>::run(s);
        acc[k] = a;
        if (last) top3_insert(bd[k], bi[k], bl[k], (dist_t) a, idx, label);
    }
}

/* ------------------------------------------------------------------------------------------------- */
static void load_queries(const knn_word_t *queries, hls::stream<knn_word_t> &qs, int num_queries) {
    const int groups = (num_queries + KNN_NQ - 1) / KNN_NQ;
    for (int g = 0; g < groups; g++)
        for (int k = 0; k < KNN_NQ; k++)
            for (int j = 0; j < KNN_QWPR; j++) {
#pragma HLS PIPELINE II=1
                const int q = g * KNN_NQ + k;
                qs.write(q < num_queries ? queries[q * KNN_QWPR + j] : (knn_word_t) 0);   /* padding queries */
            }
}

/* part 0: rows [0, nA) (all rows when KNN_PORTS == 1); part 1: rows [nA, n), train points at row nA */
static void load_train(const knn_word_t *train, hls::stream<knn_word_t> &ts, int num_train, int num_queries,
                       int part) {
    const int groups = (num_queries + KNN_NQ - 1) / KNN_NQ;
#if KNN_PORTS == 2
    const int rows = part == 0 ? KNN_V3_NA(num_train) : num_train - KNN_V3_NA(num_train);
#else
    const int rows = num_train;
#endif
    for (int g = 0; g < groups; g++)
        for (int i = 0; i < rows * KNN_TWPR; i++) {
#pragma HLS LOOP_TRIPCOUNT min=3*KNN_TWPR max=KNN_N_MAX*KNN_TWPR/KNN_PORTS
#pragma HLS PIPELINE II=1
            ts.write(train[i]);
        }
}

static void compute_stage(hls::stream<knn_word_t> &qs, hls::stream<knn_word_t> &ts0,
#if KNN_PORTS == 2
                          hls::stream<knn_word_t> &ts1,
#endif
                          hls::stream<ap_uint<24> > &res, int num_train, int num_queries) {
    const int groups = (num_queries + KNN_NQ - 1) / KNN_NQ;
#if KNN_PORTS == 2
    const int na = KNN_V3_NA(num_train), nb = num_train - na;
#else
    const int na = num_train;
#endif
    q_t qf[KNN_NQ][KNN_TL][KNN_TWPR];                     /* per (query, lane): a small LUTRAM indexed by word */
#pragma HLS ARRAY_PARTITION variable=qf complete dim=1
#pragma HLS ARRAY_PARTITION variable=qf complete dim=2
#pragma HLS BIND_STORAGE variable=qf type=ram_1p impl=lutram

    for (int g = 0; g < groups; g++) {
        for (int kj = 0; kj < KNN_NQ * KNN_TWPR; kj++) {
#pragma HLS PIPELINE II=KNN_QWPJ
            const int k = kj / KNN_TWPR, j = kj % KNN_TWPR;
            ap_uint<64 * KNN_QWPJ> grp;
            for (int h = 0; h < KNN_QWPJ; h++) grp.range(64 * h + 63, 64 * h) = qs.read();
            for (int l = 0; l < KNN_TL; l++) {
#pragma HLS UNROLL
                qf[k][l][j] = (q_t) grp.range(KNN_QW * l + KNN_QW - 1, KNN_QW * l);
            }
        }

        sum_t    acc[KNN_PORTS][KNN_NQ];
        dist_t   bd[KNN_PORTS][KNN_NQ][3];
        uint16_t bi[KNN_PORTS][KNN_NQ][3];
        uint8_t  bl[KNN_PORTS][KNN_NQ][3];
#pragma HLS ARRAY_PARTITION variable=acc complete dim=0
#pragma HLS ARRAY_PARTITION variable=bd complete dim=0
#pragma HLS ARRAY_PARTITION variable=bi complete dim=0
#pragma HLS ARRAY_PARTITION variable=bl complete dim=0
        for (int h = 0; h < KNN_PORTS; h++)
            for (int k = 0; k < KNN_NQ; k++)
                for (int m = 0; m < 3; m++) {
#pragma HLS UNROLL
                    bd[h][k][m] = ((dist_t) 1) << (2 * KNN_QW + 8);   /* sentinel above any distance */
                    bi[h][k][m] = 0xFFFF;
                    bl[h][k][m] = 0;
                }

        int j = 0, p = 0;
        for (int it = 0; it < na * KNN_TWPR; it++) {
#pragma HLS LOOP_TRIPCOUNT min=3*KNN_TWPR max=KNN_N_MAX*KNN_TWPR/KNN_PORTS
#pragma HLS PIPELINE II=1
            word_step(ts0.read(), j, (uint16_t) p, qf, acc[0], bd[0], bi[0], bl[0]);
#if KNN_PORTS == 2
            if (p < nb) word_step(ts1.read(), j, (uint16_t) (na + p), qf, acc[1], bd[1], bi[1], bl[1]);
#endif
            if (j == KNN_TWPR - 1) { j = 0; p++; } else j++;
        }

        for (int k = 0; k < KNN_NQ; k++) {
#pragma HLS PIPELINE II=1
            dist_t d3[3]; uint16_t i3[3]; uint8_t l3[3];
            for (int m = 0; m < 3; m++) { d3[m] = bd[0][k][m]; i3[m] = bi[0][k][m]; l3[m] = bl[0][k][m]; }
#if KNN_PORTS == 2
            /* every index of the second half is larger: inserting its sorted list with strict '<' gives the
               (distance, index) order of the serial scan (as fx_top3_merge in knn_fx.c) */
            for (int m = 0; m < 3; m++) top3_insert(d3, i3, l3, bd[1][k][m], bi[1][k][m], bl[1][k][m]);
#endif
            uint8_t c0 = l3[0], c1, c2;
#if KNN_BASELINE_QUIRK
            c1 = (i3[1] == 0) ? c0 : l3[1];
            c2 = (i3[2] == 0) ? c0 : (i3[2] == 1) ? c1 : l3[2];
#else
            c1 = l3[1];
            c2 = l3[2];
#endif
            ap_uint<24> r = 0;
            r.range(7, 0) = c0; r.range(15, 8) = c1; r.range(23, 16) = c2;
            res.write(r);
        }
    }
}

static void store_stage(hls::stream<ap_uint<24> > &res, uint32_t *classes, int num_queries) {
    const int groups = (num_queries + KNN_NQ - 1) / KNN_NQ;
    for (int q = 0; q < groups * KNN_NQ; q++) {
#pragma HLS PIPELINE II=1
        ap_uint<24> r = res.read();
        uint8_t ids0 = r.range(7, 0), ids1 = r.range(15, 8), ids2 = r.range(23, 16);
        uint8_t cls = ids0;                                   /* plurality_voting_3 of the baseline */
        if (ids0 == ids2)      cls = ids0;
        else if (ids1 == ids2) cls = ids1;
        if (q < num_queries) classes[q] = cls;                /* padding queries are dropped */
    }
}

#if KNN_PORTS == 2
void knn_v3(const knn_word_t *train, const knn_word_t *train_b, const knn_word_t *queries, uint32_t *classes,
            int num_train, int num_queries) {
#pragma HLS INTERFACE m_axi port=train_b offset=slave bundle=gmem2 depth=KNN_N_MAX*KNN_TWPR/2 max_read_burst_length=64 num_read_outstanding=16
#pragma HLS INTERFACE s_axilite port=train_b     bundle=CTRL_BUS
#else
void knn_v3(const knn_word_t *train, const knn_word_t *queries, uint32_t *classes, int num_train, int num_queries) {
#endif
#pragma HLS INTERFACE m_axi port=train   offset=slave bundle=gmem0 depth=KNN_N_MAX*KNN_TWPR max_read_burst_length=64 num_read_outstanding=16
#pragma HLS INTERFACE m_axi port=queries offset=slave bundle=gmem1 depth=KNN_M_MAX*KNN_QWPR max_read_burst_length=16 num_read_outstanding=4
#pragma HLS INTERFACE m_axi port=classes offset=slave bundle=gmem1 depth=KNN_M_MAX max_write_burst_length=16 num_write_outstanding=4
#pragma HLS INTERFACE s_axilite port=train       bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=queries     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=classes     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_train   bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_queries bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL_BUS

#pragma HLS DATAFLOW
    hls::stream<knn_word_t>   qs("qs");
    hls::stream<knn_word_t>   ts0("ts0");
    hls::stream<ap_uint<24> > res("res");
#pragma HLS STREAM variable=qs  depth=64
#pragma HLS STREAM variable=ts0 depth=128
#pragma HLS STREAM variable=res depth=64
    load_queries(queries, qs, num_queries);
    load_train(train, ts0, num_train, num_queries, 0);
#if KNN_PORTS == 2
    hls::stream<knn_word_t>   ts1("ts1");
#pragma HLS STREAM variable=ts1 depth=128
    load_train(train_b, ts1, num_train, num_queries, 1);
    compute_stage(qs, ts0, ts1, res, num_train, num_queries);
#else
    compute_stage(qs, ts0, res, num_train, num_queries);
#endif
    store_stage(res, classes, num_queries);
}
