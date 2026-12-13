/**
*	k-NN
*
*	Versions
*	- v1.0, January 2025 (from previous versions)
*	- OpenMP version (Checkpoint 1): intra-query parallelism, see the
*	  "#ifdef _OPENMP" blocks. Compiling WITHOUT -fopenmp gives exactly the
*	  original serial code, so the same file serves as baseline and as
*	  parallel version.
*
*	by João MP Cardoso
*	Email: jmpc@fe.up.pt
*
*	SPeCS, FEUP.DEI, University of Porto, Portugal
*/

#include <math.h>
#include <limits.h>
#include "knn.h"
#include "params.h"

#if defined(PAD_ROWS)
#define NF_FIXED NUM_FEATURES_PAD
#elif defined(FIXED_NF)
#define NF_FIXED NUM_FEATURES
#endif
#ifndef KNN_ROWS2
#define KNN_ROWS2 0
#endif

#ifndef KNN_FUSED_SERIAL
#define KNN_FUSED_SERIAL 0
#endif
#ifndef KNN_EA
#define KNN_EA 0   // early abandoning (CP3 ideas): K=3 fused serial / OpenMP paths, check every KNN_EA features
#endif
#if KNN_EA && (USE_SQRT == 1 || DIST_METHOD != 1)
#error "KNN_EA compares squared Euclidean partial distances: build with USE_SQRT=0"
#endif
#if KNN_EA && KNN_ROWS2
#error "KNN_EA is not implemented for KNN_ROWS2"
#endif
#if KNN_EA && !defined(_OPENMP) && !KNN_FUSED_SERIAL && !(defined(KNN_FUSED_K) && KNN_FUSED_K) && !(defined(KNN_BLK) && KNN_BLK)
#error "KNN_EA needs KNN_FUSED_SERIAL=1 (K=3), KNN_FUSED_K=1 (K != 3) or KNN_BLK in serial builds (the baseline path keeps every distance)"
#endif

#include "knn_pca.h"
#if KNN_PCA && (USE_SQRT == 1 || DIST_METHOD != 1 || KNN_ROWS2)
#error "KNN_PCA bounds the squared Euclidean distance: USE_SQRT=0, DIST_METHOD=1, no KNN_ROWS2"
#endif
#if KNN_PCA && DT <= 2 && !defined(_OPENMP) && !KNN_FUSED_SERIAL && !(defined(KNN_FUSED_K) && KNN_FUSED_K) && !(defined(KNN_BLK) && KNN_BLK)
#error "KNN_PCA needs KNN_FUSED_SERIAL=1 (K=3), KNN_FUSED_K=1 (K != 3) or KNN_BLK in serial builds"
#endif
#if KNN_PCA && DT <= 2
static PcaModel knn_pca_m;
/* once, before the timed passes: principal directions and projections of the training set */
double knn_pca_prepare(const Point *known, int n, int nf) {
    double *X = (double *) malloc((size_t) n * PCA_D * sizeof(double));
    for (int i = 0; i < n; i++) for (int j = 0; j < PCA_D; j++) X[(size_t) i * PCA_D + j] = (double) known[i].features[j];
    (void) nf;
    pca_build(&knn_pca_m, X, n);
    free(X);
    return knn_pca_m.ev_frac;
}
static inline void knn_pca_query(const DATA_TYPE *q, double *pq) {
    double qd[PCA_D];
    for (int j = 0; j < PCA_D; j++) qd[j] = (double) q[j];
    pca_project(&knn_pca_m, qd, pq);
}
#endif

#include "knn_blk.h"
#if KNN_BLK
/* once, before the timed passes (knn_blk.h); returns the size of the blocked copy in bytes */
double knn_blk_prepare(const Point *known, int n, int nf) {
#ifdef NF_FIXED
    nf = NF_FIXED;
#endif
    return blk_prepare(known, n, nf);
}
#endif

#ifdef _OPENMP
#include <omp.h>

/*
*  Compile-time switches of the OpenMP version (pass with -D...)
*
*  KNN_SIMD 0|1
*     0 (default): every distance is summed in the original order j=0..d-1
*                  => bit-identical to the serial baseline, PROVIDED the compiler
*                  does not contract a*b+c into fused multiply-adds (FMA). That
*                  holds without -march=native / -mfma, or when compiling with
*                  -ffp-contract=off. With FMA contraction the rounding of the
*                  sum changes and a distance may differ in the last bit(s).
*     1          : '#pragma omp simd reduction' lets the compiler vectorise the
*                  sum over j. The sum is re-associated, so a distance may differ
*                  from the baseline in the last bit(s). Mathematically identical,
*                  but check the output against the baseline.
*
*  KNN_BASELINE_QUIRK 0|1   (K==3 specialised path only)
*     1 (default): reproduce what the baseline really returns. select_3_nearest()
*                  copies the winners onto dist_points[0..2] in place and may read
*                  a slot it has already overwritten when one of the 3 true
*                  neighbours is training instance 0 or 1. 1 keeps the classes
*                  identical to the baseline (and to the VERIFY golden keys).
*     0          : return the true 3-NN.
*
*  KNN_PAR_SELECT 0|1       (general K path only)
*     0 (default): distances computed in parallel, then the ORIGINAL serial
*                  select_k_nearest(): identical to the baseline by construction,
*                  including the tie behaviour of its swap-based selection.
*     1          : every thread keeps its own top-k and the lists are merged
*                  (removes the O(k*n) serial part). Exact k-NN; ties between
*                  equal distances are broken by lowest training index, which
*                  can differ from the baseline only on EXACT distance ties.
*/
#ifndef KNN_SIMD
#define KNN_SIMD 0
#endif
#ifndef KNN_BASELINE_QUIRK
#define KNN_BASELINE_QUIRK 1
#endif
#ifndef KNN_PAR_SELECT
#define KNN_PAR_SELECT 0
#endif

/*
*  Distance between two points: same operations, same order as the baseline.
*/
static inline DATA_TYPE knn_distance(const DATA_TYPE *a, const DATA_TYPE *b, int num_features) {
#ifdef NF_FIXED
    num_features = NF_FIXED;
#endif
	DATA_TYPE distance = (DATA_TYPE) 0.0;

	#if DIST_METHOD == 1 // Euclidean distance
	#if KNN_SIMD
	#pragma omp simd reduction(+:distance)
	#endif
	for (int j = 0; j < num_features; j++) {
		DATA_TYPE diff = (DATA_TYPE) a[j] - (DATA_TYPE) b[j];
		distance += diff * diff;
	}
	#if USE_SQRT == 1
		#if MATH_TYPE == 1 && DT == 2 // float
			distance = sqrtf(distance);
		#else // double
			distance = sqrt(distance);
		#endif
	#endif

	#elif DIST_METHOD == 2 // Manhattan distance
	#if KNN_SIMD
	#pragma omp simd reduction(+:distance)
	#endif
	for (int j = 0; j < num_features; j++) {
		#if MATH_TYPE == 1 && DT == 2 // float
		DATA_TYPE absdiff = fabsf((DATA_TYPE) a[j] - (DATA_TYPE) b[j]);
		#else // double
		DATA_TYPE absdiff = fabs((DATA_TYPE) a[j] - (DATA_TYPE) b[j]);
		#endif
		distance += absdiff;
	}
	#endif

	return distance;
}


/*
*  Total order used by every selection below: (distance, training index).
*  Serial scan => the lowest index wins a tie. Using the same order in the
*  per-thread lists and in the merge makes the result independent of the number
*  of threads and of the order in which threads finish.
*/
static inline int lex_less(DATA_TYPE da, int ia, DATA_TYPE db, int ib) {
	return (da < db) || (da == db && ia < ib);
}
#endif // _OPENMP

#if KNN_EA
/* Partial squared distance, KNN_EA features at a time. It stops once it reaches lim (strict: once it exceeds
   lim): every term is >= 0 and rounding is monotone, so the full distance would be at least as large and the
   point could not enter the top 3. The callers set lim and strict from their insertion rule. */
static inline DATA_TYPE knn_distance_ea(const DATA_TYPE *a, const DATA_TYPE *b, int num_features, DATA_TYPE lim, int strict) {
#ifdef NF_FIXED
    num_features = NF_FIXED;
#endif
    DATA_TYPE distance = (DATA_TYPE) 0.0;
    for (int j0 = 0; j0 < num_features; j0 += KNN_EA) {
        const int j1 = (j0 + KNN_EA < num_features) ? j0 + KNN_EA : num_features;
        for (int j = j0; j < j1; j++) {
            DATA_TYPE diff = (DATA_TYPE) a[j] - (DATA_TYPE) b[j];
            distance += diff * diff;
        }
        if (strict ? distance > lim : distance >= lim) break;
    }
    return distance;
}
#endif


#if SPECIALIZED == 1 && K == 3
#define SWAP(a,b,c) c = a; a = b; b = c;  

/**
*  Get the 3 nearest points.
*  This version stores the 3 nearest points in the first 3 positions of dist_point
*/
void select_3_nearest(BestPoint *dist_points, int num_points) {

    DATA_TYPE md1, md2, md3, mdaux;
    int di1, di2, di3, diaux;

	md1 = dist_points[0].distance;
	di1 = 0;
	md2 = dist_points[1].distance;
	di2 = 1;
	md3 = dist_points[2].distance;
	di3 = 2;
	
	if(md1 > md2) {
		SWAP(md1, md2, mdaux);
		SWAP(di1, di2, diaux);
	} 
	if(md2 > md3) {
		SWAP(md2, md3, mdaux);
		SWAP(di2, di3, diaux);
	}
	if(md1 > md2) {
		SWAP(md1, md2, mdaux);
		SWAP(di1, di2, diaux);
	}
		
	for(int i = 3; i < num_points; i++) {
		mdaux = dist_points[i].distance;
		diaux = i;
		
		if(mdaux < md1) {
			md3 = md2; di3 = di2;
			md2 = md1; di2 = di1;
			md1 = mdaux; di1 = diaux;
		} else if(mdaux < md2) {
			md3 = md2; di3 = di2;
			md2 = mdaux; di2 = diaux;
		} else if(mdaux < md3) {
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

/*
*	Classify using the 3 nearest neighbors identified by the get_3_NN
*	function. The classification uses plurality voting.
*
*	Note: it assumes that classes are identified from 0 to num_classes - 1.
*/
CLASS_ID_TYPE plurality_voting_3(BestPoint *best_points) {

	CLASS_ID_TYPE ids0 = best_points[0].classification_id;
    CLASS_ID_TYPE ids1 = best_points[1].classification_id;
    CLASS_ID_TYPE ids2 = best_points[2].classification_id;
	
	CLASS_ID_TYPE classification_id = ids0; // assuming they are sorted then the first one is the class
		
    if(ids0 == ids2)
        classification_id = ids0;
    else if(ids1 == ids2)
        classification_id = ids1;
	
    return classification_id;
}

void copy_3_nearest(BestPoint *dist_points, BestPoint *best_points) {
    best_points[0].classification_id = dist_points[0].classification_id;
    best_points[0].distance = dist_points[0].distance;
	
    best_points[1].classification_id = dist_points[1].classification_id;
    best_points[1].distance = dist_points[1].distance;
	
    best_points[2].classification_id = dist_points[2].classification_id;
    best_points[2].distance = dist_points[2].distance;
}

#if KNN_BLK
/* ------------------------------------------------------------------------
*  get_3_NN on the blocked training set (KNN_BLK, knn_blk.h): B training points per SIMD step, one lane per
*  point. Serial: one ascending scan, strict '<' insertion. OpenMP: each thread scans a contiguous range of
*  blocks (ascending, strict '<'), the per-thread lists are merged in (distance, index) order.
* ------------------------------------------------------------------------ */
void get_3_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, int num_features) {
    #ifdef NF_FIXED
    num_features = NF_FIXED;
    #endif
    const DATA_TYPE *q = new_point->features;
    const int nb = knn_blk_m.nb;
    KCand best[3];
    kc_init(best, 3);
    (void) num_points;
    #if KNN_SEED
    blk_seed_begin(q, num_features, 3);
    #endif
    BLK_SLOTS_DECL
    #ifdef _OPENMP
    #pragma omp parallel if(!omp_in_parallel()) default(none) shared(best, q BLK_SLOTS_SHARED) firstprivate(nb, num_features)
    #endif
    {
        KCand loc[3];
        kc_init(loc, 3);
        #ifdef _OPENMP
        const int nt = omp_get_num_threads(), id = omp_get_thread_num();   /* contiguous range of blocks */
        #else
        const int nt = 1, id = 0;
        #endif
        blk_scan(q, (int) ((long long) nb * id / nt), (int) ((long long) nb * (id + 1) / nt), num_features, loc, 3,
                 BLK_SLOTS_ARG(nt), nt, id);
        #ifdef _OPENMP
        #pragma omp critical(knn_blk_merge)
        #endif
        for (int m = 0; m < 3; m++) kc_merge(best, 3, loc[m].d, loc[m].i);
    }
    #if KNN_SEED
    blk_seed_end(best, 3);
    #endif
    kc_finish_3(best, known_points, best_points);
}

#elif defined(_OPENMP)
/* ------------------------------------------------------------------------
*  OpenMP get_3_NN: fused distance + top-3, parallel over the training set.
*
*  Each thread scans a contiguous chunk of the training points, keeps its own
*  sorted top-3 (private, in registers/stack) and the per-thread lists are
*  combined by a user-defined reduction. No dist_points[] array is needed any
*  more, so there is no shared write traffic at all.
* ------------------------------------------------------------------------ */
typedef struct {
	DATA_TYPE d[3];   // distances, ascending
	int       ix[3];  // training-set indices of those distances
} Top3;

static inline void top3_init(Top3 *t) {
	for (int m = 0; m < 3; m++) { t->d[m] = MAX_FP_VAL; t->ix[m] = INT_MAX; }
}

// insert candidate (nd, ni); keeps the 3 smallest (distance, index) pairs sorted
static inline void top3_insert(Top3 *t, DATA_TYPE nd, int ni) {
	if (!lex_less(nd, ni, t->d[2], t->ix[2])) return; // common case: not among the 3 best
	if (lex_less(nd, ni, t->d[1], t->ix[1])) {
		t->d[2] = t->d[1]; t->ix[2] = t->ix[1];
		if (lex_less(nd, ni, t->d[0], t->ix[0])) {
			t->d[1] = t->d[0]; t->ix[1] = t->ix[0];
			t->d[0] = nd;      t->ix[0] = ni;
		} else {
			t->d[1] = nd;      t->ix[1] = ni;
		}
	} else {
		t->d[2] = nd; t->ix[2] = ni;
	}
}

static inline void top3_merge(Top3 *out, const Top3 *in) {
	for (int m = 0; m < 3; m++) top3_insert(out, in->d[m], in->ix[m]);
}

#if KNN_PCA && DT <= 2
#define KNN_PCA_SHARED shared(pq, px)
#else
#define KNN_PCA_SHARED
#endif
// combiner is commutative and associative (it computes "the 3 smallest of the union")
#pragma omp declare reduction(top3_min : Top3 : top3_merge(&omp_out, &omp_in)) \
	initializer(top3_init(&omp_priv))

void get_3_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, int num_features) {

	Top3 best;
	top3_init(&best);

    #if KNN_ROWS2
    #ifdef NF_FIXED
    num_features = NF_FIXED;
    #endif
    const DATA_TYPE *q = new_point->features;
    int npairs = num_points / 2;
    #pragma omp parallel for schedule(static) if(!omp_in_parallel()) \
        reduction(top3_min : best) \
        default(none) shared(q, known_points) firstprivate(npairs, num_features)
    for (int p = 0; p < npairs; p++) {
        int i = 2 * p;
        const DATA_TYPE *r0 = known_points[i].features;
        const DATA_TYPE *r1 = known_points[i + 1].features;
        DATA_TYPE s0 = (DATA_TYPE) 0.0, s1 = (DATA_TYPE) 0.0;
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE qj = q[j];
            DATA_TYPE d0 = qj - r0[j];
            DATA_TYPE d1 = qj - r1[j];
            s0 += d0 * d0;
            s1 += d1 * d1;
        }
        #if USE_SQRT == 1
            #if MATH_TYPE == 1 && DT == 2
                s0 = sqrtf(s0); s1 = sqrtf(s1);
            #else
                s0 = sqrt(s0);  s1 = sqrt(s1);
            #endif
        #endif
        top3_insert(&best, s0, i);
        top3_insert(&best, s1, i + 1);
    }
    if (num_points & 1) {   // odd last point (7383 is odd), done after the parallel loop
        int i = num_points - 1;
        DATA_TYPE s = (DATA_TYPE) 0.0;
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE d = q[j] - known_points[i].features[j];
            s += d * d;
        }
        #if USE_SQRT == 1
            #if MATH_TYPE == 1 && DT == 2
                s = sqrtf(s);
            #else
                s = sqrt(s);
            #endif
        #endif
        top3_insert(&best, s, i);
    }
    #else
	#if KNN_PCA && DT <= 2
	double pq[PCA_R];
	knn_pca_query(new_point->features, pq);
	const double *px = knn_pca_m.px;
	#endif
	#if KNN_OMP_STRICT
	// CP1 section 4 #1/#2: schedule(static) gives each thread one contiguous chunk, scanned in ascending order, so
	// inside the chunk a later point never wins a tie: one strict '<' rejects a point, the (distance, index)
	// comparator is only needed when the per-thread lists are merged.
	{
	KCand kbest[3];
	kc_init(kbest, 3);
	#pragma omp parallel if(!omp_in_parallel()) default(none) shared(kbest, new_point, known_points) \
		firstprivate(num_points, num_features) KNN_PCA_SHARED
	{
		DATA_TYPE bd0 = MAX_FP_VAL, bd1 = MAX_FP_VAL, bd2 = MAX_FP_VAL;
		int bi0 = INT_MAX, bi1 = INT_MAX, bi2 = INT_MAX;
		#pragma omp for schedule(static) nowait
		for (int i = 0; i < num_points; i++) {
			#if KNN_PCA && DT <= 2
			if (pca_prune(pq, px + (size_t) i * PCA_R, (double) bd2)) continue;
			#endif
			#if KNN_EA
			const DATA_TYPE d = knn_distance_ea(new_point->features, known_points[i].features, num_features, bd2, 0);
			#else
			const DATA_TYPE d = knn_distance(new_point->features, known_points[i].features, num_features);
			#endif
			if (!(d < bd2)) continue;                       // early reject: the common case
			if (d < bd1) {
				bd2 = bd1; bi2 = bi1;
				if (d < bd0) { bd1 = bd0; bi1 = bi0; bd0 = d; bi0 = i; }
				else         { bd1 = d; bi1 = i; }
			} else { bd2 = d; bi2 = i; }
		}
		#pragma omp critical(knn_strict_merge)
		{
			kc_merge(kbest, 3, bd0, bi0); kc_merge(kbest, 3, bd1, bi1); kc_merge(kbest, 3, bd2, bi2);
		}
	}
	for (int m = 0; m < 3; m++) { best.d[m] = kbest[m].d; best.ix[m] = kbest[m].i; }
	}
	#else
	// if(!omp_in_parallel()): when the caller already runs in a parallel region
	// (query-level parallelism in main.c) this loop simply runs serially.
	#pragma omp parallel for schedule(static) if(!omp_in_parallel()) \
		reduction(top3_min : best) \
		default(none) shared(new_point, known_points) firstprivate(num_points, num_features) KNN_PCA_SHARED
	for (int i = 0; i < num_points; i++) {
		#if KNN_PCA && DT <= 2  // the bound (with its margin) is above d[2]: the point cannot enter
		if (pca_prune(pq, px + (size_t) i * PCA_R, (double) best.d[2])) continue;
		#endif
		#if KNN_EA   // (d, i) enters if d < d[2], or d == d[2] and i < ix[2]
		DATA_TYPE dist = knn_distance_ea(new_point->features, known_points[i].features, num_features,
		                                 best.d[2], i < best.ix[2]);
		#else
		DATA_TYPE dist = knn_distance(new_point->features, known_points[i].features, num_features);
		#endif
		top3_insert(&best, dist, i);
	}
	#endif // KNN_OMP_STRICT
    #endif

	// true 3 nearest neighbours, sorted by (distance, index)
	BestPoint nb[3];
	for (int m = 0; m < 3; m++) {
		nb[m].classification_id = known_points[best.ix[m]].classification_id;
		nb[m].distance = best.d[m];
	}

	#if KNN_BASELINE_QUIRK
	// Emulate the in-place copy of select_3_nearest():
	//   dist_points[0] = dist_points[di1];
	//   dist_points[1] = dist_points[di2];   <- reads the NEW slot 0 when di2 == 0
	//   dist_points[2] = dist_points[di3];   <- reads the NEW slot 0/1 when di3 == 0/1
	best_points[0] = nb[0];
	best_points[1] = (best.ix[1] == 0) ? best_points[0] : nb[1];
	best_points[2] = (best.ix[2] == 0) ? best_points[0] :
	                 (best.ix[2] == 1) ? best_points[1] : nb[2];
	#else
	for (int m = 0; m < 3; m++) best_points[m] = nb[m];
	#endif
}

#else // serial baseline, unchanged

#if KNN_FUSED_SERIAL
// insert D (training index I) into the sorted top-3. Strict '<' on an ascending scan:
// the lowest index wins ties, like the baseline.
#define TOP3_PUSH(D, I)                                                        \
    do { DATA_TYPE d_ = (D);                                                   \
        if (d_ < bd2) {                                                        \
            if (d_ < bd1) {                                                    \
                bd2 = bd1; bi2 = bi1;                                          \
                if (d_ < bd0) { bd1 = bd0; bi1 = bi0; bd0 = d_; bi0 = (I); }   \
                else          { bd1 = d_; bi1 = (I); }                         \
            } else { bd2 = d_; bi2 = (I); }                                    \
        } } while (0)

void get_3_NN(Point *new_point, Point *known_points, int num_points,
    BestPoint *best_points, int num_features) {
    #ifdef NF_FIXED
    num_features = NF_FIXED;
    #endif
    DATA_TYPE bd0 = MAX_FP_VAL, bd1 = MAX_FP_VAL, bd2 = MAX_FP_VAL;
    int       bi0 = INT_MAX,    bi1 = INT_MAX,    bi2 = INT_MAX;
    const DATA_TYPE *q = new_point->features;
    int i = 0;
    #if KNN_ROWS2
    // two training points per iteration: two independent chains, query loaded once for both
    for (; i + 1 < num_points; i += 2) {
        const DATA_TYPE *r0 = known_points[i].features;
        const DATA_TYPE *r1 = known_points[i + 1].features;
        DATA_TYPE s0 = (DATA_TYPE) 0.0, s1 = (DATA_TYPE) 0.0;
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE qj = q[j];
            DATA_TYPE d0 = qj - r0[j];
            DATA_TYPE d1 = qj - r1[j];
            s0 += d0 * d0;
            s1 += d1 * d1;
        }
        #if USE_SQRT == 1
            #if MATH_TYPE == 1 && DT == 2
                s0 = sqrtf(s0); s1 = sqrtf(s1);
            #else
                s0 = sqrt(s0);  s1 = sqrt(s1);
            #endif
        #endif
        TOP3_PUSH(s0, i);       // order i, i+1 keeps the lowest-index-wins rule
        TOP3_PUSH(s1, i + 1);
    }
    #endif
    #if KNN_PCA && DT <= 2
    // blocks of 8 points: first-level bounds for the whole block (SIMD), then only the survivors, in index order.
    // strict '<' insertion: a point whose bound (with margin) is above bd2 cannot enter. The block mask uses the
    // bd2 of the block start, which can only be larger than the current one (prunes less, never wrongly).
    {
        double pq[PCA_R];
        knn_pca_query(q, pq);
        for (int b = 0; b < num_points; b += 8) {
            double lb[8];
            unsigned m = pca_block_mask(pq, knn_pca_m.pxT + (size_t) (b / 8) * KNN_PCA * 8, (double) bd2, lb);
            if (b + 8 > num_points) m &= (1u << (num_points - b)) - 1u;
            while (m) {
                const int l = __builtin_ctz(m), ii = b + l;
                m &= m - 1u;
                if (pca_prune_l2(pq, knn_pca_m.px + (size_t) ii * PCA_R, lb[l], (double) bd2)) continue;
                #if KNN_EA
                TOP3_PUSH(knn_distance_ea(q, known_points[ii].features, num_features, bd2, 0), ii);
                #else
                DATA_TYPE distance = (DATA_TYPE) 0.0;
                for (int j = 0; j < num_features; j++) {
                    DATA_TYPE diff = (DATA_TYPE) q[j] - (DATA_TYPE) known_points[ii].features[j];
                    distance += diff * diff;
                }
                TOP3_PUSH(distance, ii);
                #endif
            }
        }
        i = num_points;
    }
    #endif
    for (; i < num_points; i++) {   // every point, or just the last odd one with KNN_ROWS2
        #if KNN_EA   // strict '<' insertion: a partial distance >= bd2 can stop
        TOP3_PUSH(knn_distance_ea(q, known_points[i].features, num_features, bd2, 0), i);
        continue;
        #endif
        DATA_TYPE distance = (DATA_TYPE) 0.0;
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE diff = (DATA_TYPE) q[j] - (DATA_TYPE) known_points[i].features[j];
            distance += diff * diff;
        }
        #if USE_SQRT == 1
            #if MATH_TYPE == 1 && DT == 2
                distance = sqrtf(distance);
            #else
                distance = sqrt(distance);
            #endif
        #endif
        TOP3_PUSH(distance, i);
    }
    BestPoint nb[3];
    nb[0].classification_id = known_points[bi0].classification_id; nb[0].distance = bd0;
    nb[1].classification_id = known_points[bi1].classification_id; nb[1].distance = bd1;
    nb[2].classification_id = known_points[bi2].classification_id; nb[2].distance = bd2;
    // same in-place-copy quirk emulation as the OpenMP path
    best_points[0] = nb[0];
    best_points[1] = (bi1 == 0) ? best_points[0] : nb[1];
    best_points[2] = (bi2 == 0) ? best_points[0] : (bi2 == 1) ? best_points[1] : nb[2];
}
#else
void get_3_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, int num_features) {
#ifdef NF_FIXED
    num_features = NF_FIXED;
#endif
		      
	//printf("num points %d, num featurs %d\n", num_points, num_features);
	#if DIMEM == 0
	BestPoint dist_points[num_points];
    #else
	BestPoint *dist_points = (BestPoint *) malloc(num_points*sizeof(BestPoint));
	#endif 
	 
    // calculate the Euclidean distance between the Point to classify and each Point in the
    // training dataset (knowledge base)
    for (int i = 0; i < num_points; i++) {
        DATA_TYPE distance = (DATA_TYPE) 0.0;

		#if DIST_METHOD == 1 // calculate the Euclidean distance
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE diff = (DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j];
            distance += diff * diff;
        }
		#if USE_SQRT == 1
			#if MATH_TYPE == 1 && DT == 2 // float
				distance = sqrtf(distance);
			#else // double
				distance = sqrt(distance);
			#endif
		#endif
	
		#elif DIST_METHOD == 2 // calculate the Manhattan distance
		for (int j = 0; j < num_features; j++) {
			#if MATH_TYPE == 1 && DT == 2 // float
            DATA_TYPE absdiff = fabsf((DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j]);
            #else // double
            DATA_TYPE absdiff = fabs((DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j]);
			#endif
			distance += absdiff;
        }
		#endif
		
        dist_points[i].classification_id = known_points[i].classification_id;
        dist_points[i].distance = distance;
    }

	// select the k nearest Points: 3 first elements of dist_points
    select_3_nearest(dist_points, num_points);
	
	// copy the 3 first elements of dist_points to the best_points data structure
    copy_3_nearest(dist_points, best_points);
	
	#if DIMEM != 0
	free(dist_points);
	#endif
}
#endif // KNN_FUSED_SERIAL
#endif // _OPENMP

/*
* Classify a given Point (instance) with a code version specialized for k=3.
* It returns the classified class ID.
*/
CLASS_ID_TYPE knn_classifyinstance_3(Point *new_point, Point *known_points, int num_points, int num_features) {

	//BestPoint *best_points = (BestPoint *) calloc(k, sizeof(BestPoint)) ;
    BestPoint best_points[3]; // Array with the k nearest points to the Point to classify

    // calculate the distances of the new point to each of the known points and get
    // the k nearest points
    get_3_NN(new_point, known_points, num_points, best_points, num_features);

	// use plurality voting of 3 classes to return the class inferred for the new point
	CLASS_ID_TYPE classID = plurality_voting_3(best_points);
	
	return classID;
}

#if KNN_QB
#if USE_SQRT == 1 || DIST_METHOD != 1
#error "KNN_QB: squared Euclidean distance only (USE_SQRT=0, DIST_METHOD=1)"
#endif
/*
*  CP3 (query blocking): classify nb <= KNN_QB queries with ONE pass over the training set. The queries are
*  transposed (feature-major), so each SIMD lane holds one query: every training row is loaded once for the
*  whole block and there is no horizontal sum. Each lane computes exactly the serial distance (same operations,
*  same order over the features) and keeps its own top 3 with strict '<' on the ascending scan, so the classes
*  are those of the serial code. Lanes nb..KNN_QB-1 repeat query 0 and are discarded.
*/
void knn_classify_block_3(const Point *qs, int nb, const Point *known, int n, int nf, CLASS_ID_TYPE *out) {
#ifdef NF_FIXED
    nf = NF_FIXED;
#endif
    DATA_TYPE qT[NUM_FEATURES][KNN_QB] __attribute__((aligned(64)));
    DATA_TYPE bd0[KNN_QB], bd1[KNN_QB], bd2[KNN_QB];
    int bi0[KNN_QB], bi1[KNN_QB], bi2[KNN_QB];
    for (int j = 0; j < nf; j++)
        for (int b = 0; b < KNN_QB; b++) qT[j][b] = qs[b < nb ? b : 0].features[j];
    for (int b = 0; b < KNN_QB; b++) { bd0[b] = bd1[b] = bd2[b] = MAX_FP_VAL; bi0[b] = bi1[b] = bi2[b] = INT_MAX; }
    for (int i = 0; i < n; i++) {
        const DATA_TYPE *t = known[i].features;
        DATA_TYPE acc[KNN_QB] __attribute__((aligned(64)));
        for (int b = 0; b < KNN_QB; b++) acc[b] = (DATA_TYPE) 0.0;
        for (int j = 0; j < nf; j++) {
            const DATA_TYPE tj = t[j];
#if KNN_QB_NOUNROLL
#pragma GCC unroll 1        // as in knn_fx.c: keeps this loop for the loop vectoriser at small KNN_QB
#endif
            for (int b = 0; b < KNN_QB; b++) { DATA_TYPE diff = qT[j][b] - tj; acc[b] += diff * diff; }
        }
        int any = 0;
        for (int b = 0; b < KNN_QB; b++) any |= acc[b] < bd2[b];
        if (!any) continue;
        for (int b = 0; b < KNN_QB; b++) {
            const DATA_TYPE d = acc[b];
            if (d < bd2[b]) {
                if (d < bd1[b]) {
                    bd2[b] = bd1[b]; bi2[b] = bi1[b];
                    if (d < bd0[b]) { bd1[b] = bd0[b]; bi1[b] = bi0[b]; bd0[b] = d; bi0[b] = i; }
                    else            { bd1[b] = d; bi1[b] = i; }
                } else { bd2[b] = d; bi2[b] = i; }
            }
        }
    }
    for (int b = 0; b < nb; b++) {
        BestPoint nbp[3], best[3];
        nbp[0].classification_id = known[bi0[b]].classification_id; nbp[0].distance = bd0[b];
        nbp[1].classification_id = known[bi1[b]].classification_id; nbp[1].distance = bd1[b];
        nbp[2].classification_id = known[bi2[b]].classification_id; nbp[2].distance = bd2[b];
        best[0] = nbp[0];                                   /* the in-place copy quirk, as get_3_NN */
        best[1] = (bi1[b] == 0) ? best[0] : nbp[1];
        best[2] = (bi2[b] == 0) ? best[0] : (bi2[b] == 1) ? best[1] : nbp[2];
        out[b] = plurality_voting_3(best);
    }
}
#endif

#else
/**
*  Copy the top k nearest points (first k elements of dist_points)
*  to a data structure (best_points) with k points
*/
void copy_k_nearest(BestPoint *dist_points, BestPoint *best_points, K_TYPE k) {

    for(int i = 0; i < k; i++) {   // we only need the top k minimum distances
       best_points[i].classification_id = dist_points[i].classification_id;
       best_points[i].distance = dist_points[i].distance;
    }

}

/**
*  Get the k nearest points.
*  This version stores the k nearest points in the first k positions of dist_point
*/
void select_k_nearest(BestPoint *dist_points, int num_points, K_TYPE k) {

    DATA_TYPE min_distance, distance_i;
    CLASS_ID_TYPE class_id_1;
    int index;

    for(int i = 0; i < k; i++) {  // we only need the top k minimum distances
		min_distance = dist_points[i].distance;
		index = i;
		for(int j = i+1; j < num_points; j++) {
            if(dist_points[j].distance < min_distance) {
                min_distance = dist_points[j].distance;
                index = j;
            }
		}
		if(index != i) { //swap
			distance_i = dist_points[index].distance;
			class_id_1 = dist_points[index].classification_id;

			dist_points[index].distance = dist_points[i].distance;
			dist_points[index].classification_id = dist_points[i].classification_id;

			dist_points[i].distance = distance_i;
			dist_points[i].classification_id = class_id_1;
		}
    }
}

#if KNN_BLK || (KNN_FUSED_K && !defined(_OPENMP))
/*
* get_k_NN, CP1 section 4 ideas for any K (knn_blk.h): KNN_BLK = blocked training set (serial, or OpenMP over
* contiguous ranges of blocks); KNN_FUSED_K = serial fused distance + top-K (optionally with KNN_EA / KNN_PCA).
* Each scan is ascending with strict '<' insertion; parts are merged in (distance, index) order, which is the
* order of the KNN_PAR_SELECT=1 OpenMP path.
*/
void get_k_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, K_TYPE k,  int num_features) {
    #ifdef NF_FIXED
    num_features = NF_FIXED;
    #endif
    const DATA_TYPE *q = new_point->features;
    (void) k;                                       // k == K (main.c): the compile-time K sizes every list
    KCand best[K];
    kc_init(best, K);
    #if KNN_BLK
    const int nb = knn_blk_m.nb;
    (void) num_points;
    #if KNN_SEED
    blk_seed_begin(q, num_features, K);
    #endif
    BLK_SLOTS_DECL
    #ifdef _OPENMP
    #pragma omp parallel if(!omp_in_parallel()) default(none) shared(best, q BLK_SLOTS_SHARED) firstprivate(nb, num_features)
    #endif
    {
        KCand loc[K];
        kc_init(loc, K);
        #ifdef _OPENMP
        const int nt = omp_get_num_threads(), id = omp_get_thread_num();   /* contiguous range of blocks */
        #else
        const int nt = 1, id = 0;
        #endif
        blk_scan(q, (int) ((long long) nb * id / nt), (int) ((long long) nb * (id + 1) / nt), num_features, loc, K,
                 BLK_SLOTS_ARG(nt), nt, id);
        #ifdef _OPENMP
        #pragma omp critical(knn_blk_merge_k)
        #endif
        for (int m = 0; m < K; m++) kc_merge(best, K, loc[m].d, loc[m].i);
    }
    #else
    #if KNN_PCA && DT <= 2
    double pq[PCA_R];
    knn_pca_query(q, pq);
    #endif
    for (int i = 0; i < num_points; i++) {
        #if KNN_PCA && DT <= 2
        if (pca_prune(pq, knn_pca_m.px + (size_t) i * PCA_R, (double) best[K - 1].d)) continue;
        #endif
        #if KNN_EA
        const DATA_TYPE d = knn_distance_ea(q, known_points[i].features, num_features, best[K - 1].d, 0);
        #else
        DATA_TYPE d = (DATA_TYPE) 0.0;
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE diff = (DATA_TYPE) q[j] - (DATA_TYPE) known_points[i].features[j];
            d += diff * diff;
        }
        #endif
        kc_push(best, K, d, i);
    }
    #endif
    #if KNN_SEED
    blk_seed_end(best, K);
    #endif
    kc_finish_k(best, K, known_points, best_points);
}

#elif defined(_OPENMP)
#if KNN_PAR_SELECT == 0
/*
* OpenMP get_k_NN, variant A (default): the n distances are computed in
* parallel, the selection is the unchanged serial select_k_nearest().
* Each iteration writes its own dist_points[i] => no race, no synchronisation.
*/
void get_k_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, K_TYPE k,  int num_features) {

	#if DIMEM == 0
	BestPoint dist_points[num_points];
    #else
	BestPoint *dist_points = (BestPoint *) malloc(num_points*sizeof(BestPoint));
	#endif 

	#pragma omp parallel for schedule(static) if(!omp_in_parallel()) \
		default(none) shared(dist_points, new_point, known_points) \
		firstprivate(num_points, num_features)
	for (int i = 0; i < num_points; i++) {
		dist_points[i].classification_id = known_points[i].classification_id;
		dist_points[i].distance = knn_distance(new_point->features, known_points[i].features, num_features);
	}

	// select the k nearest Points: k first elements of dist_points
	select_k_nearest(dist_points, num_points, k);

	// copy the k first elements of dist_points to the best_points data structure
	copy_k_nearest(dist_points, best_points, k);

	#if DIMEM != 0
	free(dist_points);
	#endif
}

#else
/*
* OpenMP get_k_NN, variant B (-DKNN_PAR_SELECT=1): fused distance + per-thread
* top-k, merged in a critical section. No dist_points[] array, no O(k*n) serial
* selection.
*/
typedef struct {
	DATA_TYPE d;
	int       idx;
} Cand;

#if KNN_PCA && DT <= 2
#define KNN_PCA_SHARED_K shared(pq, px)
#else
#define KNN_PCA_SHARED_K
#endif
// c[0..k-1] is sorted ascending by (distance, index); insert (nd, ni) if it belongs
static inline void topk_insert(Cand *c, int k, DATA_TYPE nd, int ni) {
	if (!lex_less(nd, ni, c[k-1].d, c[k-1].idx)) return;
	int p = k - 1;
	while (p > 0 && lex_less(nd, ni, c[p-1].d, c[p-1].idx)) {
		c[p] = c[p-1];
		p--;
	}
	c[p].d = nd;
	c[p].idx = ni;
}

void get_k_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, K_TYPE k,  int num_features) {

	Cand best[k];                                   // global result (shared)
	for (int m = 0; m < k; m++) { best[m].d = MAX_FP_VAL; best[m].idx = INT_MAX; }

	#if KNN_PCA && DT <= 2
	double pq[PCA_R];
	knn_pca_query(new_point->features, pq);
	const double *px = knn_pca_m.px;
	#endif
	#pragma omp parallel if(!omp_in_parallel()) \
		default(none) shared(best, new_point, known_points) \
		firstprivate(num_points, num_features, k) KNN_PCA_SHARED_K
	{
		Cand loc[k];                                // private to each thread
		for (int m = 0; m < k; m++) { loc[m].d = MAX_FP_VAL; loc[m].idx = INT_MAX; }
		DATA_TYPE worst = MAX_FP_VAL;               // current k-th best of this thread

		#pragma omp for schedule(static) nowait
		for (int i = 0; i < num_points; i++) {
			#if KNN_PCA && DT <= 2   // CP3 pruning for any K: the bound (with margin) is above the k-th best
			if (pca_prune(pq, px + (size_t) i * PCA_R, (double) worst)) continue;
			#endif
			#if KNN_EA   // ascending chunk: an equal distance cannot enter (later index), stop at >= worst
			DATA_TYPE dist = knn_distance_ea(new_point->features, known_points[i].features, num_features, worst, 0);
			#else
			DATA_TYPE dist = knn_distance(new_point->features, known_points[i].features, num_features);
			#endif
			if (dist <= worst) {                    // rare after the first few points
				topk_insert(loc, k, dist, i);
				worst = loc[k-1].d;
			}
		}

		#pragma omp critical(knn_merge)             // T short merges per query
		for (int m = 0; m < k; m++) topk_insert(best, k, loc[m].d, loc[m].idx);
	}

	for (int m = 0; m < k; m++) {
		best_points[m].classification_id = known_points[best[m].idx].classification_id;
		best_points[m].distance = best[m].d;
	}
}
#endif // KNN_PAR_SELECT

#else // serial baseline, unchanged

/*
* Main kNN function.
* It calculates the distances and calculates the nearest k points.
*/
void get_k_NN(Point *new_point, Point *known_points, int num_points,
	BestPoint *best_points, K_TYPE k,  int num_features) {
		      
	//printf("num points %d, num featurs %d\n", num_points, num_features);
	#if DIMEM == 0
	BestPoint dist_points[num_points];
    #else
	BestPoint *dist_points = (BestPoint *) malloc(num_points*sizeof(BestPoint));
	#endif 
	 
    // calculate the Euclidean distance between the Point to classify and each Point in the
    // training dataset (knowledge base)
    for (int i = 0; i < num_points; i++) {
        DATA_TYPE distance = (DATA_TYPE) 0.0;

		#if DIST_METHOD == 1 // calculate the Euclidean distance
        for (int j = 0; j < num_features; j++) {
            DATA_TYPE diff = (DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j];
            distance += diff * diff;
        }
		#if USE_SQRT == 1
			#if MATH_TYPE == 1 && DT == 2 // float
				distance = sqrtf(distance);
			#else // double
				distance = sqrt(distance);
			#endif
		#endif
	
		#elif DIST_METHOD == 2 // calculate the Manhattan distance
		for (int j = 0; j < num_features; j++) {
			#if MATH_TYPE == 1 && DT == 2 // float
            DATA_TYPE absdiff = fabsf((DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j]);
            #else // double
            DATA_TYPE absdiff = fabs((DATA_TYPE) new_point->features[j] - (DATA_TYPE) known_points[i].features[j]);
			#endif
			distance += absdiff;
        }
		#endif
		
        dist_points[i].classification_id = known_points[i].classification_id;
        dist_points[i].distance = distance;
    }

	
	// select the k nearest Points: k first elements of dist_points
    select_k_nearest(dist_points, num_points, k);
	
	// copy the k first elements of dist_points to the best_points data structure
    copy_k_nearest(dist_points, best_points, k);
	
	#if DIMEM != 0
	free(dist_points);
	#endif
}
#endif // _OPENMP

#if KNN_QB
#if USE_SQRT == 1 || DIST_METHOD != 1
#error "KNN_QB: squared Euclidean distance only (USE_SQRT=0, DIST_METHOD=1)"
#endif
/*
*  CP3 query blocking for any K (as knn_classify_block_3): nb <= KNN_QB queries per pass over the training set, one
*  SIMD lane per query, the serial per-lane distance, a per-lane top-K with strict '<' on the ascending scan, then
*  plurality_voting of the K nearest in (distance, index) order (as KNN_PAR_SELECT=1).
*/
void knn_classify_block_k(const Point *qs, int nb, const Point *known, int n, int nf, int num_classes, CLASS_ID_TYPE *out) {
#ifdef NF_FIXED
    nf = NF_FIXED;
#endif
    DATA_TYPE qT[NUM_FEATURES][KNN_QB] __attribute__((aligned(64)));
    DATA_TYPE bd[K][KNN_QB] __attribute__((aligned(64)));
    int bi[K][KNN_QB];
    for (int j = 0; j < nf; j++)
        for (int b = 0; b < KNN_QB; b++) qT[j][b] = qs[b < nb ? b : 0].features[j];
    for (int m = 0; m < K; m++) for (int b = 0; b < KNN_QB; b++) { bd[m][b] = MAX_FP_VAL; bi[m][b] = INT_MAX; }
    for (int i = 0; i < n; i++) {
        const DATA_TYPE *t = known[i].features;
        DATA_TYPE acc[KNN_QB] __attribute__((aligned(64)));
        for (int b = 0; b < KNN_QB; b++) acc[b] = (DATA_TYPE) 0.0;
        for (int j = 0; j < nf; j++) {
            const DATA_TYPE tj = t[j];
#if KNN_QB_NOUNROLL
#pragma GCC unroll 1        // as in knn_fx.c: keeps this loop for the loop vectoriser at small KNN_QB
#endif
            for (int b = 0; b < KNN_QB; b++) { DATA_TYPE diff = qT[j][b] - tj; acc[b] += diff * diff; }
        }
        int any = 0;
        for (int b = 0; b < KNN_QB; b++) any |= acc[b] < bd[K - 1][b];
        if (!any) continue;
        for (int b = 0; b < KNN_QB; b++) {
            const DATA_TYPE d = acc[b];
            if (!(d < bd[K - 1][b])) continue;
            int p = K - 1;
            while (p > 0 && d < bd[p - 1][b]) { bd[p][b] = bd[p - 1][b]; bi[p][b] = bi[p - 1][b]; p--; }
            bd[p][b] = d; bi[p][b] = i;
        }
    }
    for (int b = 0; b < nb; b++) {
        BestPoint best[K];
        for (int m = 0; m < K; m++) { best[m].classification_id = known[bi[m][b]].classification_id; best[m].distance = bd[m][b]; }
        out[b] = plurality_voting(K, best, num_classes);
    }
}
#endif

/*
*	Classify using the k nearest neighbors identified by the get_k_NN
*	function. The classification uses plurality voting.
*
*	Note: it assumes that classes are identified from 0 to num_classes - 1.
*/
CLASS_ID_TYPE plurality_voting(K_TYPE k, BestPoint *best_points, int num_classes) {

	#if DIMEM == 0
	K_TYPE histogram[num_classes];  // maximum equals the value of k;
	//initialize the histogram
    for (int i = 0; i < num_classes; i++) {
        histogram[i] = 0;
    }
    #else
	K_TYPE *histogram = (K_TYPE *) calloc(NUM_CLASSES, sizeof(CLASS_ID_TYPE)) ;
	#endif

    // build the histogram
    for (int i = 0; i < k; i++) {
        BestPoint p = best_points[i];
        histogram[(int) p.classification_id] += 1;
    }
	
	CLASS_ID_TYPE classification_id = best_points[0].classification_id;
    K_TYPE max = 1; // maximum is k
    for (int i = 0; i < num_classes; i++) {

        if (histogram[i] > max) {
            max = histogram[i];
            classification_id = (CLASS_ID_TYPE) i;
        }
    }

	#if DIMEM != 0
	free(histogram);
	#endif
	
    return classification_id;
}

/*
* Classify a given Point (instance).
* It returns the classified class ID.
*/
CLASS_ID_TYPE knn_classifyinstance(Point *new_point, K_TYPE k, int num_classes, Point *known_points, int num_points, int num_features) {

	#if DIMEM != 0
	BestPoint *best_points = (BestPoint *) calloc(k, sizeof(BestPoint)) ;
    #else
	BestPoint best_points[k]; // Array with the k nearest points to the Point to classify
	#endif
	
    // calculate the distances of the new point to each of the known points and get
    // the k nearest points
    get_k_NN(new_point, known_points, num_points, best_points, k, num_features);

	// use plurality voting to return the class inferred for the new point
	CLASS_ID_TYPE classID = plurality_voting(k, best_points, num_classes);

	// content of the k best
	//for (int i = 0; i < k; i++) {
		//printf("ID = %d | distance = %e\n",best_points[i].classification_id, best_points[i].distance);
    //}
	#if DIMEM != 0
	free(best_points);
	#endif
	
	return classID;
}

#endif


#if KNN_PERSIST
/*
*  CP1 section 4 #4: one parallel region for the whole pass (KNN_PERSIST, knn_blk.h). Streaming: the queries are
*  still classified one after the other; only the thread team persists. Every thread normalises its own copy of
*  query qi (43 or 90 operations, the same code as main.c), scans a fixed contiguous chunk of the training set
*  (points, or blocks with KNN_BLK) in ascending order with strict '<', and stores its list in kp_part[qi & 1];
*  after a barrier thread 0 merges the lists in (distance, index) order and votes. KNN_PERSIST=1 adds a second
*  barrier (query qi is classified before qi + 1 starts); with KNN_PERSIST=2 the other threads go on with qi + 1
*  while thread 0 merges qi (the double buffer keeps qi's lists until the next barrier).
*/
#include "features.h"
#define KP_MAXT 64
typedef struct { KCand c[K]; } __attribute__((aligned(64))) KpList;
static KpList kp_part[2][KP_MAXT];

void knn_stream_pass(const Point *new_points, int m, DATA_TYPE *min, DATA_TYPE *max, const Point *known, int n,
                     int nf, int num_classes, CLASS_ID_TYPE *results) {
    (void) num_classes; (void) n;
    #pragma omp parallel
    {
        const int T = omp_get_num_threads() < KP_MAXT ? omp_get_num_threads() : KP_MAXT;
        const int t = omp_get_thread_num();
        #if KNN_BLK
        const int units = knn_blk_m.nb;
        #else
        const int units = n;
        #endif
        const int lo = (int) ((long long) units * t / T), hi = (int) ((long long) units * (t + 1) / T);
        for (int qi = 0; qi < m; qi++) {
            Point np = new_points[qi];                      /* copy: the test set is never mutated */
            minmax_normalize_point(min, max, &np, nf);
            #ifdef NF_FIXED
            const int nfs = NF_FIXED;
            #else
            const int nfs = nf;
            #endif
            KCand loc[K];
            kc_init(loc, K);
            if (t < T) {
                #if KNN_BLK
                blk_scan(np.features, lo, hi, nfs, loc, K, NULL, 0, t);
                #else
                for (int i = lo; i < hi; i++) {
                    #if KNN_EA
                    const DATA_TYPE d = knn_distance_ea(np.features, known[i].features, nfs, loc[K - 1].d, 0);
                    #else
                    const DATA_TYPE d = knn_distance(np.features, known[i].features, nfs);
                    #endif
                    kc_push(loc, K, d, i);
                }
                #endif
                for (int mm = 0; mm < K; mm++) kp_part[qi & 1][t].c[mm] = loc[mm];
            }
            #pragma omp barrier
            if (t == 0) {
                KCand best[K];
                kc_init(best, K);
                for (int tt = 0; tt < T; tt++)
                    for (int mm = 0; mm < K; mm++) kc_merge(best, K, kp_part[qi & 1][tt].c[mm].d, kp_part[qi & 1][tt].c[mm].i);
                BestPoint bp[K];
                #if SPECIALIZED == 1 && K == 3
                kc_finish_3(best, known, bp);
                results[qi] = plurality_voting_3(bp);
                #else
                kc_finish_k(best, K, known, bp);
                results[qi] = plurality_voting(K, bp, num_classes);
                #endif
            }
            #if KNN_PERSIST == 1
            #pragma omp barrier
            #endif
        }
    }
}
#endif
