/**
 *  knn_v1 - optimised HLS version (K=3, float, m_axi to the DDR).
 *
 *  Structure: DATAFLOW with three stages connected by FIFOs, each stage looping over the queries
 *
 *      load  --(ts: training words, qs: query words)--> compute --(res: 3 class ids)--> store
 *
 *  load    : plain sequential loops over the DDR, so the tool infers long AXI bursts (II=1 per word).
 *            The training set is streamed once per query, from the DDR: it does not fit in the BRAM.
 *  compute : one loop iteration = one training point = KNN_W memory words, PIPELINE II=KNN_W
 *            (II=22 for D=43, VEC=2). The memory delivers KNN_VEC floats per cycle, so II=KNN_W is the
 *            rate the memory can sustain; a smaller II would only starve on the stream.
 *
 *            fadd latency: there is NO loop-carried float accumulation. The D squared differences of a
 *            point are summed by an explicit balanced adder TREE (depth ceil(log2 D) = 6 for D=43), so the
 *            latency of the fadd only lengthens the pipeline (a few tens of cycles per query), it never
 *            limits the II. Within II=KNN_W the tool shares ~ceil(D/KNN_W) subtractors, multipliers and
 *            adders instead of instantiating D of each.
 *
 *            top-3: sorted insertion into 3 registers (distance, index, class), written as 3 parallel
 *            compares plus selects. Strict '<' on an ascending scan, so the lowest index wins a tie,
 *            like the baseline. Its recurrence (compare + select) is far shorter than II.
 *  store   : plurality vote of the 3 classes, one word written per query.
 *
 *  Numerical note: the tree changes the summation order against the baseline (j = 0..d-1), so a distance
 *  may differ in the last bit(s); the CP1 exactness policy (identical classes) applies, check it in the TB.
 *  The square root is dropped (KNN_USE_SQRT=0): ranking by squared distance gives the same order.
 */
#include <float.h>
#include <math.h>
#include "hls_stream.h"
#include "knn_hls.h"

#ifndef KNN_USE_SQRT
#define KNN_USE_SQRT 0        /* CP1: dropping the sqrt kept every class; it saves the fsqrt operator (11 cycles in V0) */
#endif

#define KNN_II KNN_W          /* one iteration consumes KNN_W words */

/* ------------------------------------------------------------------------------------------------- */
/* balanced adder tree: sum of a[LO .. LO+N-1], fixed shape and order, no loop-carried dependency      */
template <int LO, int N> struct TreeSum {
    static inline float run(const float *a) {
#pragma HLS INLINE
        return TreeSum<LO, N / 2>::run(a) + TreeSum<LO + N / 2, N - N / 2>::run(a);
    }
};
template <int LO> struct TreeSum<LO, 1> {
    static inline float run(const float *a) {
#pragma HLS INLINE
        return a[LO];
    }
};

/* ordered insertion into the 3 registers bd (distance), bi (index), bl (class), ascending by distance */
static inline void top3_insert(float bd[3], uint16_t bi[3], uint8_t bl[3],
                               float d, uint16_t i, uint8_t l) {
#pragma HLS INLINE
    const float    o0 = bd[0], o1 = bd[1], o2 = bd[2];
    const uint16_t i0 = bi[0], i1 = bi[1], i2 = bi[2];
    const uint8_t  l0 = bl[0], l1 = bl[1], l2 = bl[2];

    const bool lt0 = d < o0;          /* three independent compares on the OLD values */
    const bool lt1 = d < o1;
    const bool lt2 = d < o2;

    bd[0] = lt0 ? d : o0;             bi[0] = lt0 ? i : i0;             bl[0] = lt0 ? l : l0;
    bd[1] = lt0 ? o0 : (lt1 ? d : o1); bi[1] = lt0 ? i0 : (lt1 ? i : i1); bl[1] = lt0 ? l0 : (lt1 ? l : l1);
    bd[2] = lt1 ? o1 : (lt2 ? d : o2); bi[2] = lt1 ? i1 : (lt2 ? i : i2); bl[2] = lt1 ? l1 : (lt2 ? l : l2);
}

/* ------------------------------------------------------------------------------------------------- */
static void load_stage(const knn_word_t *train, const knn_word_t *queries,
                       hls::stream<knn_word_t> &qs, hls::stream<knn_word_t> &ts,
                       int num_train, int num_queries) {
    for (int q = 0; q < num_queries; q++) {
        for (int j = 0; j < KNN_W; j++) {
#pragma HLS PIPELINE II=1
            qs.write(queries[q * KNN_W + j]);
        }
        for (int i = 0; i < num_train * KNN_W; i++) {
#pragma HLS LOOP_TRIPCOUNT min=3*KNN_W max=KNN_N_MAX*KNN_W
#pragma HLS PIPELINE II=1
            ts.write(train[i]);            /* sequential address => AXI burst */
        }
    }
}

static void compute_stage(hls::stream<knn_word_t> &qs, hls::stream<knn_word_t> &ts,
                          hls::stream<ap_uint<24> > &res, int num_train, int num_queries) {
    for (int q = 0; q < num_queries; q++) {

        /* local copy of the query, all registers */
        float qf[KNN_DROW];
#pragma HLS ARRAY_PARTITION variable=qf complete
        for (int j = 0; j < KNN_W; j++) {
#pragma HLS PIPELINE II=1
            knn_word_t w = qs.read();
            for (int l = 0; l < KNN_VEC; l++) {
#pragma HLS UNROLL
                uint32_t raw = w.range(32 * l + 31, 32 * l);
                qf[j * KNN_VEC + l] = knn_u2f(raw);
            }
        }

        /* top-3 registers */
        float    bd[3];
        uint16_t bi[3];
        uint8_t  bl[3];
#pragma HLS ARRAY_PARTITION variable=bd complete
#pragma HLS ARRAY_PARTITION variable=bi complete
#pragma HLS ARRAY_PARTITION variable=bl complete
        for (int m = 0; m < 3; m++) {
#pragma HLS UNROLL
            bd[m] = FLT_MAX;
            bi[m] = 0xFFFF;
            bl[m] = 0;
        }

        for (int p = 0; p < num_train; p++) {
#pragma HLS LOOP_TRIPCOUNT min=3 max=KNN_N_MAX
#pragma HLS PIPELINE II=KNN_II
            float sq[KNN_D];
#pragma HLS ARRAY_PARTITION variable=sq complete
            uint32_t label = 0;

            /* KNN_W words of the row, one per cycle; every lane is constant after unrolling */
            for (int j = 0; j < KNN_W; j++) {
#pragma HLS UNROLL
                knn_word_t w = ts.read();
                for (int l = 0; l < KNN_VEC; l++) {
#pragma HLS UNROLL
                    const int f = j * KNN_VEC + l;
                    uint32_t raw = w.range(32 * l + 31, 32 * l);
                    if (f < KNN_D) {
                        float diff = qf[f] - knn_u2f(raw);
                        sq[f] = diff * diff;
                    } else if (f == KNN_D) {
                        label = raw;               /* class id travels in slot KNN_D */
                    }                              /* remaining slots are padding */
                }
            }

            float dist = TreeSum<0, KNN_D>::run(sq);
#if KNN_USE_SQRT
            dist = sqrtf(dist);
#endif
            top3_insert(bd, bi, bl, dist, (uint16_t) p, (uint8_t) label);
        }

        /* same in-place copy as select_3_nearest() in the baseline: best[1], best[2] read an already
           overwritten slot when the true neighbour is training point 0 (or 1) */
        uint8_t c0 = bl[0], c1, c2;
#if KNN_BASELINE_QUIRK
        c1 = (bi[1] == 0) ? c0 : bl[1];
        c2 = (bi[2] == 0) ? c0 : (bi[2] == 1) ? c1 : bl[2];
#else
        c1 = bl[1];
        c2 = bl[2];
#endif
        ap_uint<24> r = 0;
        r.range(7, 0)   = c0;
        r.range(15, 8)  = c1;
        r.range(23, 16) = c2;
        res.write(r);
    }
}

static void store_stage(hls::stream<ap_uint<24> > &res, uint32_t *classes, int num_queries) {
    for (int q = 0; q < num_queries; q++) {
#pragma HLS PIPELINE II=1
        ap_uint<24> r = res.read();
        uint8_t ids0 = r.range(7, 0);
        uint8_t ids1 = r.range(15, 8);
        uint8_t ids2 = r.range(23, 16);

        /* plurality_voting_3 of the baseline */
        uint8_t cls = ids0;
        if (ids0 == ids2)
            cls = ids0;
        else if (ids1 == ids2)
            cls = ids1;
        classes[q] = cls;
    }
}

/* ------------------------------------------------------------------------------------------------- */
void knn_v1(const knn_word_t *train, const knn_word_t *queries, uint32_t *classes,
            int num_train, int num_queries) {
/* training set on its own AXI master (own HP port); queries and results share a second, low-traffic one */
#pragma HLS INTERFACE m_axi port=train   offset=slave bundle=gmem0 depth=KNN_N_MAX*KNN_W max_read_burst_length=64 num_read_outstanding=16
#pragma HLS INTERFACE m_axi port=queries offset=slave bundle=gmem1 depth=KNN_M_MAX*KNN_W max_read_burst_length=16 num_read_outstanding=4
#pragma HLS INTERFACE m_axi port=classes offset=slave bundle=gmem1 depth=KNN_M_MAX max_write_burst_length=16 num_write_outstanding=4
#pragma HLS INTERFACE s_axilite port=train       bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=queries     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=classes     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_train   bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_queries bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL_BUS

#pragma HLS DATAFLOW
    hls::stream<knn_word_t>    qs("qs");
    hls::stream<knn_word_t>    ts("ts");
    hls::stream<ap_uint<24> >  res("res");
#pragma HLS STREAM variable=qs  depth=32
#pragma HLS STREAM variable=ts  depth=64
#pragma HLS STREAM variable=res depth=4

    load_stage(train, queries, qs, ts, num_train, num_queries);
    compute_stage(qs, ts, res, num_train, num_queries);
    store_stage(res, classes, num_queries);
}
