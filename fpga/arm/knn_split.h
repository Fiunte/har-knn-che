/* knn_split.h - K=3 classification split over several workers (the two Cortex-A9 cores), float/double path.
 * Each worker scans a range of the training set into its own top-3, ordered by (distance, training index),
 * the same total order as the OpenMP path of knn.c (CP1). The lists are merged, then the original in-place
 * copy quirk of select_3_nearest() and plurality_voting_3() give the class. Same classes as
 * knn_classifyinstance_3() for any split, as long as each distance is computed with the same operations in
 * the same order (the loop below is the one of the serial get_3_NN). Fixed point: fx_top3_* in knn_fx.h. */
#ifndef KNN_SPLIT_H
#define KNN_SPLIT_H
#include "params.h"
#include "types.h"
typedef struct { DATA_TYPE d[3]; int ix[3]; } Top3f;
void top3f_init(Top3f *t);
void top3f_scan(const DATA_TYPE *q, const Point *known, int lo, int hi, int nf, Top3f *t);
void top3f_merge(Top3f *out, const Top3f *in);
CLASS_ID_TYPE top3f_finish(const Top3f *t, const Point *known);
#endif
