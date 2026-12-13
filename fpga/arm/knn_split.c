/* knn_split.c - see knn_split.h */
#include <limits.h>
#include <math.h>
#include "knn_split.h"
#include "knn.h"                      /* plurality_voting_3(), BestPoint */

static inline int lex_less_f(DATA_TYPE da, int ia, DATA_TYPE db, int ib) {
    return (da < db) || (da == db && ia < ib);
}
void top3f_init(Top3f *t) {
    for (int m = 0; m < 3; m++) { t->d[m] = MAX_FP_VAL; t->ix[m] = INT_MAX; }
}
static inline void top3f_insert(Top3f *t, DATA_TYPE nd, int ni) {
    if (!lex_less_f(nd, ni, t->d[2], t->ix[2])) return;
    if (lex_less_f(nd, ni, t->d[1], t->ix[1])) {
        t->d[2] = t->d[1]; t->ix[2] = t->ix[1];
        if (lex_less_f(nd, ni, t->d[0], t->ix[0])) { t->d[1] = t->d[0]; t->ix[1] = t->ix[0]; t->d[0] = nd; t->ix[0] = ni; }
        else                                       { t->d[1] = nd; t->ix[1] = ni; }
    } else { t->d[2] = nd; t->ix[2] = ni; }
}
void top3f_scan(const DATA_TYPE *q, const Point *known, int lo, int hi, int nf, Top3f *t) {
    for (int i = lo; i < hi; i++) {
        DATA_TYPE distance = (DATA_TYPE) 0.0;          /* the loop of the serial get_3_NN in knn.c */
#if KNN_EA                                             /* early abandoning, as knn_distance_ea in knn.c */
  #if USE_SQRT == 1
    #error "KNN_EA needs USE_SQRT=0"
  #endif
        const int strict = i < t->ix[2];               /* (d, i) enters if d < d[2], or d == d[2] and i < ix[2] */
        for (int j0 = 0; j0 < nf; j0 += KNN_EA) {
            const int j1 = (j0 + KNN_EA < nf) ? j0 + KNN_EA : nf;
            for (int j = j0; j < j1; j++) {
                DATA_TYPE diff = (DATA_TYPE) q[j] - (DATA_TYPE) known[i].features[j];
                distance += diff * diff;
            }
            if (strict ? distance > t->d[2] : distance >= t->d[2]) break;
        }
#else
        for (int j = 0; j < nf; j++) {
            DATA_TYPE diff = (DATA_TYPE) q[j] - (DATA_TYPE) known[i].features[j];
            distance += diff * diff;
        }
#endif
#if USE_SQRT == 1
  #if MATH_TYPE == 1 && DT == 2
        distance = sqrtf(distance);
  #else
        distance = sqrt(distance);
  #endif
#endif
        top3f_insert(t, distance, i);
    }
}
void top3f_merge(Top3f *out, const Top3f *in) {
    for (int m = 0; m < 3; m++) top3f_insert(out, in->d[m], in->ix[m]);
}
CLASS_ID_TYPE top3f_finish(const Top3f *t, const Point *known) {
    BestPoint nb[3], bp[3];
    for (int m = 0; m < 3; m++) { nb[m].classification_id = known[t->ix[m]].classification_id; nb[m].distance = t->d[m]; }
#ifndef KNN_BASELINE_QUIRK
#define KNN_BASELINE_QUIRK 1
#endif
#if KNN_BASELINE_QUIRK                               /* in-place copy of select_3_nearest(), as knn.c */
    bp[0] = nb[0];
    bp[1] = (t->ix[1] == 0) ? bp[0] : nb[1];
    bp[2] = (t->ix[2] == 0) ? bp[0] : (t->ix[2] == 1) ? bp[1] : nb[2];
#else
    for (int m = 0; m < 3; m++) bp[m] = nb[m];
#endif
    return plurality_voting_3(bp);
}
