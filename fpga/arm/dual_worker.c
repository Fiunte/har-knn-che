/* dual_worker.c - see dual_worker.h */
#include "xil_types.h"
#include "params.h"
#include "types.h"
#include "features.h"
#include "knn.h"
#include "knn_split.h"
#include "dual_shared.h"
#include "dual_worker.h"

void dual_worker_loop(const DualData *dd, u32 init_ticks) {
    volatile DualMailbox *mb = DUAL_MB;
    u32 last = mb->seq;
    mb->core1_init_ticks = init_ticks;
    mb->ack = last;
    DUAL_DMB();
    mb->magic = DUAL_READY;
    DUAL_DSB(); DUAL_SEV();
    for (;;) {
        while (mb->seq == last) DUAL_WFE();
        DUAL_DMB();
        last = mb->seq;
        const u32 cmd = mb->cmd; const int lo = (int) mb->lo, hi = (int) mb->hi;
        if (cmd == DUAL_CMD_STREAM) {
#if DT >= 3
            fx_t q[NUM_FEATURES]; FxTop3 t;
            for (int j = 0; j < NUM_FEATURES; j++) q[j] = mb->q[j];
            fx_top3_init(&t);
            fx_top3_scan(q, dd->fx_train, lo, hi, NUM_FEATURES, &t);
#else
            DATA_TYPE q[NUM_FEATURES]; Top3f t;
            for (int j = 0; j < NUM_FEATURES; j++) q[j] = mb->q[j];
            top3f_init(&t);
            top3f_scan(q, dd->known, lo, hi, NUM_FEATURES, &t);
#endif
            for (int m = 0; m < 3; m++) { mb->res.d[m] = t.d[m]; mb->res.ix[m] = t.ix[m]; }
        } else if (cmd == DUAL_CMD_BATCH) {
            for (int i = lo; i < hi; i++) {
                Point np = dd->test[i];
                minmax_normalize_point((DATA_TYPE *) dd->fmin, (DATA_TYPE *) dd->fmax, &np, NUM_FEATURES);
#if DT >= 3
                fx_t q[NUM_FEATURES];
                fx_convert(np.features, q, NUM_FEATURES);
                mb->classes[i] = (u32) fx_classify_3(q, dd->fx_train, NUM_KNOWN_POINTS, NUM_FEATURES);
#else
                mb->classes[i] = (u32) knn_classifyinstance_3(&np, (Point *) dd->known, NUM_KNOWN_POINTS, NUM_FEATURES);
#endif
            }
        }
        DUAL_DMB();
        mb->ack = last;
        DUAL_DSB(); DUAL_SEV();
    }
}
