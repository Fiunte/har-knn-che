/* dual_worker.h - the request loop of the second A9 core (see dual_shared.h), shared by the two ways of
 * running it: KNN_DUAL=1, its own program (main_core1.c, bare-metal AMP), and KNN_DUAL=2, a function of the
 * core 0 program started by smp_wake.c. Signals DUAL_READY, then serves STREAM and BATCH requests forever. */
#ifndef DUAL_WORKER_H
#define DUAL_WORKER_H
#include "params.h"
#include "types.h"
#if DT >= 3
#include "knn_fx.h"
#endif
typedef struct {
    const Point *known, *test;               /* training set (normalised), test set (not normalised) */
    const DATA_TYPE *fmin, *fmax;            /* min-max normalisation                               */
#if DT >= 3
    const FxPoint *fx_train;                 /* training set in fixed point                         */
#endif
} DualData;
void dual_worker_loop(const DualData *d, u32 init_ticks);   /* never returns */
#endif
