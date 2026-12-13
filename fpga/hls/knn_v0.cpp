/**
 *  knn_v0 - naive HLS version (K=3, float).
 *
 *  Literal port of the baseline serial path of knn.c (get_3_NN, select_3_nearest, plurality_voting_3):
 *  one distance per training point stored in a local array, then a second pass that selects the 3 nearest.
 *  The only HLS-specific lines are the interface pragmas. No PIPELINE, UNROLL, ARRAY_PARTITION or DATAFLOW.
 *
 *  What to expect (for the report, to be confirmed in the synthesis report):
 *   - every training/query element is read from the DDR on its own (no burst can be inferred, the
 *     access is train[i*KNN_DROW + j] with the query read again for every pair (i, j));
 *   - the feature loop is a serial float accumulation: distance += diff*diff has a loop-carried fadd,
 *     so the loop II equals the fadd latency (several cycles) at best;
 *   - the sqrt of the baseline (USE_SQRT=1) is kept here.
 */
#include <math.h>
#include "knn_hls.h"

#ifndef KNN_USE_SQRT
#define KNN_USE_SQRT 1        /* the original code uses the root (USE_SQRT 1) */
#endif

typedef struct {
    float   distance;
    uint8_t classification_id;
} BestPoint;

/* same algorithm as select_3_nearest(): the 3 winners are copied IN PLACE onto dist_points[0..2] */
static void select_3_nearest(BestPoint *dist_points, int num_points) {
    float md1, md2, md3, mdaux;
    int   di1, di2, di3, diaux;

    md1 = dist_points[0].distance; di1 = 0;
    md2 = dist_points[1].distance; di2 = 1;
    md3 = dist_points[2].distance; di3 = 2;

    if (md1 > md2) { mdaux = md1; md1 = md2; md2 = mdaux; diaux = di1; di1 = di2; di2 = diaux; }
    if (md2 > md3) { mdaux = md2; md2 = md3; md3 = mdaux; diaux = di2; di2 = di3; di3 = diaux; }
    if (md1 > md2) { mdaux = md1; md1 = md2; md2 = mdaux; diaux = di1; di1 = di2; di2 = diaux; }

    for (int i = 3; i < num_points; i++) {
        mdaux = dist_points[i].distance;
        diaux = i;
        if (mdaux < md1) {
            md3 = md2; di3 = di2;
            md2 = md1; di2 = di1;
            md1 = mdaux; di1 = diaux;
        } else if (mdaux < md2) {
            md3 = md2; di3 = di2;
            md2 = mdaux; di2 = diaux;
        } else if (mdaux < md3) {
            md3 = mdaux; di3 = diaux;
        }
    }

    dist_points[0].distance = dist_points[di1].distance;
    dist_points[0].classification_id = dist_points[di1].classification_id;
    dist_points[1].distance = dist_points[di2].distance;
    dist_points[1].classification_id = dist_points[di2].classification_id;
    dist_points[2].distance = dist_points[di3].distance;
    dist_points[2].classification_id = dist_points[di3].classification_id;
}

static uint8_t plurality_voting_3(const BestPoint *best_points) {
    uint8_t ids0 = best_points[0].classification_id;
    uint8_t ids1 = best_points[1].classification_id;
    uint8_t ids2 = best_points[2].classification_id;

    uint8_t classification_id = ids0;
    if (ids0 == ids2)
        classification_id = ids0;
    else if (ids1 == ids2)
        classification_id = ids1;
    return classification_id;
}

void knn_v0(const float *train, const float *queries, uint32_t *classes, int num_train, int num_queries) {
#pragma HLS INTERFACE m_axi port=train   offset=slave bundle=gmem depth=KNN_N_MAX*KNN_DROW
#pragma HLS INTERFACE m_axi port=queries offset=slave bundle=gmem depth=KNN_M_MAX*KNN_DROW
#pragma HLS INTERFACE m_axi port=classes offset=slave bundle=gmem depth=KNN_M_MAX
#pragma HLS INTERFACE s_axilite port=train       bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=queries     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=classes     bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_train   bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=num_queries bundle=CTRL_BUS
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL_BUS

    BestPoint dist_points[KNN_N_MAX];

    for (int q = 0; q < num_queries; q++) {

        /* distance of the query to every training point (original order j = 0..d-1) */
        for (int i = 0; i < num_train; i++) {
            float distance = 0.0f;
            for (int j = 0; j < KNN_D; j++) {
                float diff = queries[q * KNN_DROW + j] - train[i * KNN_DROW + j];
                distance += diff * diff;
            }
#if KNN_USE_SQRT
            distance = sqrtf(distance);
#endif
            dist_points[i].classification_id = (uint8_t) knn_f2u(train[i * KNN_DROW + KNN_D]);
            dist_points[i].distance = distance;
        }

        /* 3 nearest, copied onto the first 3 slots (as copy_3_nearest would read them) */
        select_3_nearest(dist_points, num_train);

        BestPoint best_points[3];
        for (int m = 0; m < 3; m++) {
            best_points[m].classification_id = dist_points[m].classification_id;
            best_points[m].distance = dist_points[m].distance;
        }

        classes[q] = plurality_voting_3(best_points);
    }
}
