/**
 *  knn_v2 - fixed-point version of knn_v1 (Checkpoint 3). See knn_fx_hls.h for the data layout and arithmetic.
 *
 *  Same DATAFLOW structure as knn_v1 (load -> compute -> store). Differences:
 *   - 16-bit features: 4 per 64-bit beat, so a WISDM row is 11 words and the compute loop runs at II=11
 *     (knn_v1: II=22). The training set is still streamed from the DDR once per query.
 *   - integer arithmetic: a 17-bit subtractor and a 17x17 multiplier per feature (DSP48), and an
 *     integer adder tree with 1-cycle adders (no fadd latency).
 *   - the top-3 registers hold integer distances. A sentinel one bit wider than any distance starts
 *     them, so a saturated distance can still enter the top 3 (as in the C code).
 */
#include "hls_stream.h"
#include "knn_fx_hls.h"

#define KNN_II KNN_FX_WPR

#if KNN_FX_MODE == 0
  #define KNN_SUMB  (2 * KNN_FXW + 8)                     /* exact sum of up to 256 squares */
  #define KNN_DISTB (KNN_SUMB < 64 ? KNN_SUMB : 64)       /* C code: uint64_t, saturating */
#else
  #define KNN_SUMB  (KNN_FXW - 1 + 8)
  #define KNN_DISTB (KNN_FXW - 1)                         /* C code: W-bit, saturating, >= 0 */
#endif
typedef ap_int<KNN_FXW>        fx_t;
typedef ap_uint<KNN_SUMB>      sum_t;
typedef ap_uint<KNN_DISTB + 1> dist_t;                    /* one spare bit for the sentinel */

/* balanced adder tree over a[LO .. LO+N-1] */
template <int LO, int N> struct TreeSumU {
    static inline sum_t run(const sum_t *a) {
#pragma HLS INLINE
        return TreeSumU<LO, N / 2>::run(a) + TreeSumU<LO + N / 2, N - N / 2>::run(a);
    }
};
template <int LO> struct TreeSumU<LO, 1> {
    static inline sum_t run(const sum_t *a) {
#pragma HLS INLINE
        return a[LO];
    }
};

/* one squared-difference term, exactly as knn_fx.c */
#ifndef KNN_MUL_LAT
#define KNN_MUL_LAT 0   /* > 0: pipeline the d*d multiplier over this many cycles (32-bit: the 33x33 product through
                           cascaded DSP48s + a 64-bit carry chain missed 100 MHz by 4.8 ns after place and route) */
#endif
static inline sum_t term(fx_t a, fx_t b) {
#pragma HLS INLINE
    ap_int<KNN_FXW + 1> d = (ap_int<KNN_FXW + 1>) a - (ap_int<KNN_FXW + 1>) b;
#if KNN_FX_MODE == 0
    ap_uint<2 * KNN_FXW> p = (ap_uint<2 * KNN_FXW>) (d * d);
#if KNN_MUL_LAT
#pragma HLS BIND_OP variable=p op=mul impl=dsp latency=KNN_MUL_LAT
#endif
    return (sum_t) p;
#else
    const ap_int<KNN_FXW + 1> MX = (ap_int<KNN_FXW + 1>) ((1LL << (KNN_FXW - 1)) - 1);
    const ap_int<KNN_FXW + 1> MN = -MX - 1;
    if (d > MX) d = MX; else if (d < MN) d = MN;
    ap_uint<2 * KNN_FXW> sq = (ap_uint<2 * KNN_FXW>) (d * d);
    ap_uint<2 * KNN_FXW> p = sq >> KNN_FXF;
    const ap_uint<2 * KNN_FXW> PMAX = (ap_uint<2 * KNN_FXW>) ((1ULL << (KNN_FXW - 1)) - 1);
    if (p > PMAX) p = PMAX;
    return (sum_t) p;
#endif
}

static inline dist_t saturate(sum_t s) {
#pragma HLS INLINE
#if KNN_SUMB > KNN_DISTB
    const sum_t MAXD = (sum_t) ((((ap_uint<KNN_DISTB + 1>) 1) << KNN_DISTB) - 1);
    return (dist_t) (s > MAXD ? MAXD : s);
#else
    return (dist_t) s;
#endif
}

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

/* ------------------------------------------------------------------------------------------------- */
static void load_stage(const knn_fx_word_t *train, const knn_fx_word_t *queries,
                       hls::stream<knn_fx_word_t> &qs, hls::stream<knn_fx_word_t> &ts,
                       int num_train, int num_queries) {
    for (int q = 0; q < num_queries; q++) {
        for (int j = 0; j < KNN_FX_WPR; j++) {
#pragma HLS PIPELINE II=1
            qs.write(queries[q * KNN_FX_WPR + j]);
        }
        for (int i = 0; i < num_train * KNN_FX_WPR; i++) {
#pragma HLS LOOP_TRIPCOUNT min=3*KNN_FX_WPR max=KNN_N_MAX*KNN_FX_WPR
#pragma HLS PIPELINE II=1
            ts.write(train[i]);
        }
    }
}

static void compute_stage(hls::stream<knn_fx_word_t> &qs, hls::stream<knn_fx_word_t> &ts,
                          hls::stream<ap_uint<24> > &res, int num_train, int num_queries) {
    for (int q = 0; q < num_queries; q++) {
        fx_t qf[KNN_FX_DROW];
#pragma HLS ARRAY_PARTITION variable=qf complete
        for (int j = 0; j < KNN_FX_WPR; j++) {
#pragma HLS PIPELINE II=1
            knn_fx_word_t w = qs.read();
            for (int l = 0; l < KNN_FX_L; l++) {
#pragma HLS UNROLL
                qf[j * KNN_FX_L + l] = (fx_t) w.range(KNN_FXW * l + KNN_FXW - 1, KNN_FXW * l);
            }
        }

        dist_t   bd[3];
        uint16_t bi[3];
        uint8_t  bl[3];
#pragma HLS ARRAY_PARTITION variable=bd complete
#pragma HLS ARRAY_PARTITION variable=bi complete
#pragma HLS ARRAY_PARTITION variable=bl complete
        for (int m = 0; m < 3; m++) {
#pragma HLS UNROLL
            bd[m] = ((dist_t) 1) << KNN_DISTB;      /* sentinel: larger than any (saturated) distance */
            bi[m] = 0xFFFF;
            bl[m] = 0;
        }

        for (int p = 0; p < num_train; p++) {
#pragma HLS LOOP_TRIPCOUNT min=3 max=KNN_N_MAX
#pragma HLS PIPELINE II=KNN_II
            sum_t sq[KNN_D];
#pragma HLS ARRAY_PARTITION variable=sq complete
            uint32_t label = 0;
            for (int j = 0; j < KNN_FX_WPR; j++) {
#pragma HLS UNROLL
                knn_fx_word_t w = ts.read();
                for (int l = 0; l < KNN_FX_L; l++) {
#pragma HLS UNROLL
                    const int f = j * KNN_FX_L + l;
                    ap_uint<KNN_FXW> raw = w.range(KNN_FXW * l + KNN_FXW - 1, KNN_FXW * l);
                    if (f < KNN_D)       sq[f] = term(qf[f], (fx_t) raw);
                    else if (f == KNN_D) label = (uint32_t) raw;
                }
            }
            dist_t dist = saturate(TreeSumU<0, KNN_D>::run(sq));
            top3_insert(bd, bi, bl, dist, (uint16_t) p, (uint8_t) label);
        }

        uint8_t c0 = bl[0], c1, c2;
#if KNN_BASELINE_QUIRK
        c1 = (bi[1] == 0) ? c0 : bl[1];
        c2 = (bi[2] == 0) ? c0 : (bi[2] == 1) ? c1 : bl[2];
#else
        c1 = bl[1];
        c2 = bl[2];
#endif
        ap_uint<24> r = 0;
        r.range(7, 0) = c0; r.range(15, 8) = c1; r.range(23, 16) = c2;
        res.write(r);
    }
}

static void store_stage(hls::stream<ap_uint<24> > &res, uint32_t *classes, int num_queries) {
    for (int q = 0; q < num_queries; q++) {
#pragma HLS PIPELINE II=1
        ap_uint<24> r = res.read();
        uint8_t ids0 = r.range(7, 0), ids1 = r.range(15, 8), ids2 = r.range(23, 16);
        uint8_t cls = ids0;                       /* plurality_voting_3 of the baseline */
        if (ids0 == ids2)      cls = ids0;
        else if (ids1 == ids2) cls = ids1;
        classes[q] = cls;
    }
}

void knn_v2(const knn_fx_word_t *train, const knn_fx_word_t *queries, uint32_t *classes,
            int num_train, int num_queries) {
#pragma HLS INTERFACE m_axi port=train   offset=slave bundle=gmem0 depth=KNN_N_MAX*KNN_FX_WPR max_read_burst_length=64 num_read_outstanding=16
#pragma HLS INTERFACE m_axi port=queries offset=slave bundle=gmem1 depth=KNN_M_MAX*KNN_FX_WPR max_read_burst_length=16 num_read_outstanding=4
#pragma HLS INTERFACE m_axi port=classes offset=slave bundle=gmem1 depth=KNN_M_MAX max_write_burst_length=16 num_write_outstanding=4
#pragma HLS INTERFACE s_axilite port=train       bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=queries     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=classes     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_train   bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_queries bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL_BUS

#pragma HLS DATAFLOW
    hls::stream<knn_fx_word_t> qs("qs");
    hls::stream<knn_fx_word_t> ts("ts");
    hls::stream<ap_uint<24> >  res("res");
#pragma HLS STREAM variable=qs  depth=32
#pragma HLS STREAM variable=ts  depth=64
#pragma HLS STREAM variable=res depth=4

    load_stage(train, queries, qs, ts, num_train, num_queries);
    compute_stage(qs, ts, res, num_train, num_queries);
    store_stage(res, classes, num_queries);
}
