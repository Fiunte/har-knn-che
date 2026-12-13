/**
*
*  JACA Benchmark Suite v1.0
*
*	Human Activity Recognition (HAR) using a kNN for inference.
*
*	FEUP.DEI,
*	v1.0 January 2025
*	Author: João MP Cardoso
*	Email: jmpc@fe.up.pt
*
*	Scenario 1, WISDM dataset
*	Files for scenario must be copied from scenario-wisdm/
*	READ 2 // default 4
*	NUM_TRAINING_SAMPLES 7383
*	NUM_TESTING_SAMPLES 3163
*	NUM_FEATURES 43 
*	NUM_CLASSES 6
*
*	Scenario 2, PAMAP2 dataset
*	Files for scenario must be copied from scenario-pamap2/
*	READ 2 // default 4
*	NUM_TRAINING_SAMPLES 6186
*	NUM_TESTING_SAMPLES 1008
*	NUM_FEATURES 90 
*	NUM_CLASSES 22 // 21 activities + 1 activity representing transient activities
*
*	TIMING 0 or *1* // 0: w/o timing measurements; 1: w/ timing measurements; default: 1
*	ACCURACY 0 or *1* // 0: w/o calculating and reporting; 1: w/ calculation and reporting; default: 1
*	K = *3*, 5, 7 or 20 // any value >= 1 but these 4 were the ones considered for the scenarios; default: 3
* 	DATA_TYPE = float or double // default: double
*	DIMEM 0 or *1* // 0: w/o dynamic memory allocation; 1: w/ dynamic memory allocation; default: 0
*	STREAMING 0 or *1* // 0: w/o considering a possible streaming scheme; 1: considering streaming; default: 1
*
*	Other code versions:
*	SPECIALIZED 0 or 1 // 0: w/o specialization based on K value; 1: use specialized functions according to, for now, K=3; default: 1
*	MATH_TYPE 0 or 1 // // 0: use the math.h functions in the code; 1: use the math.h functions according to the type float or double, e.g., sqrt or sqrtf; default: 1
*	DIST_METHOD 0 or 1 // 1: Euclidean distance; 2: Manhattan distance; default: 1
*	USE_SQRT 0 or 1 // 0: w/o sqrt in Enclidean distance; 1: w/ sqrt in Euclidean distance; default: 1
*
*	All use minmax normalization of features
*
*	Benchmarking additions (Checkpoint 1):
*	- The timed region only contains the classification loop (no printing, no accuracy
*	  computation). The classes are stored in results[] and checked afterwards.
*	- One untimed warm-up query is executed before the timed passes (disable with -DNO_WARMUP,
*	  which gprof/gcov builds use so that call counts are exactly NUM_NEW_POINTS).
*	- The whole test set is classified REPEAT times (environment variable, default 1,
*	  max MAX_REP); the time of every pass is recorded and median/min/mean/sd are reported.
*	- Environment variable DUMP=<file>: writes the class of every instance to <file>
*	  (use diff to compare the output of different versions with the baseline).
*	- A checksum of the classes is printed, to compare versions at a glance.
*	- The last printed line starts with "RESULT" and is easy to parse from scripts.
*
**/

/*
* Inputs
*	READ = 1			READ = 2			READ = 3			READ = 4
*	Static				static				From file			From file
*	-----------------------------------------------------------------------------
*	train1_notnorm.dat 	train1_norm.dat 	train2_notnorm.dat 	train2_norm.dat
*	-----------------------------------------------------------------------------
*	test1_notnorm.dat	test1_notnorm.dat	test2_notnorm.dat	test2_notnorm.dat
*/

#ifndef READ
	#define READ 4 // 1 and 3: static initalization; 2 and 4: read from .dat
#endif

#if READ == 3
#ifndef TRAIN_PATH
#define TRAIN_PATH "train2_notnorm.dat"
#endif
#ifndef TEST_PATH
#define TEST_PATH "test2_notnorm.dat"
#endif
#elif READ == 4
#ifndef TRAIN_PATH
#define TRAIN_PATH "train2_norm.dat"
#endif
#ifndef TEST_PATH
#define TEST_PATH "test2_notnorm.dat"
#endif
#endif

#ifndef TIMING
	#define TIMING 1 // kept for compatibility: timing is always measured now (build with TIMING=1)
#endif

#ifndef VERIFY
	#define VERIFY 0 	// 0: none verification;
						// 1: to verify if the results are according to the ones expected
#endif

#ifndef ACCURACY
	#define ACCURACY 1 	// 0: no; 1: to report the accuracy of the classification
#endif

#ifndef STREAMING
	#define STREAMING 1
	// 0: all the points are first normalized and only then the classification occurs;
	// 1: each point is normalized in the loop of the classification
#endif

#ifndef PRINT_CLASSES
	#define PRINT_CLASSES 0 // 1: print "class id: x" per instance AFTER the timed passes (never inside the timed loop)
#endif

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#include "params.h"
#include "types.h"
#include "utils.h"
#include "io.h"
#include "knn.h"
#include "features.h"
#include "timer.h"
#if DT >= 3
#include "knn_fx.h"
static FxPoint fx_train[NUM_KNOWN_POINTS];   /* training set in fixed point (CP3) */
#endif

#define MAX_REP 4096
static CLASS_ID_TYPE results[NUM_NEW_POINTS];
static double pass_t[MAX_REP];
static int cmp_d(const void *a, const void *b){
    double x = *(const double*)a, y = *(const double*)b; return (x>y)-(x<y);
}


#if READ == 1 // data embedded in program, arrays statically filled

	Point known_points1[NUM_KNOWN_POINTS] = {
					#include "train1_notnorm.dat"
				}; //{{{1,2,3,4,5},1}};
	Point *known_points = known_points1;

	Point new_points1[NUM_NEW_POINTS] = {
					#include "test1_notnorm.dat"
				}; //{{{2.0,1.0, 1.0},0},{{2.0,3.0,2.0},0},...};
	Point *new_points = new_points1;

#elif READ == 2 // data embedded in program, arrays statically filled

	Point known_points1[NUM_KNOWN_POINTS] = {
					#include "train1_norm.dat"
				}; //{{{1,2,3,4,5},1}};
	Point *known_points = known_points1;

	Point new_points1[NUM_NEW_POINTS] = {
					#include "test1_notnorm.dat"
				}; //{{{2.0,1.0, 1.0},0},{{2.0,3.0,2.0},0},...};
	Point *new_points = new_points1;

#elif READ == 3 || READ == 4 // data read from files

	#if DIMEM == 0
	Point known_points1[NUM_KNOWN_POINTS];
	Point *known_points = known_points1;

	Point new_points1[NUM_NEW_POINTS];
	Point *new_points = new_points1;

    #else
	Point *known_points;
	Point *new_points;

	#endif
#endif


#if VERIFY == 1  // verify if classifications are still as the golden ones
	CLASS_ID_TYPE key[NUM_NEW_POINTS] = {
		#if K == 20
			#include "key-READ4-k20.dat"
		#elif K == 3
			#include "key-READ4-k3.dat"
		#elif K == 5
			#include "key-READ4-k5.dat"
		#elif K == 7
			#include "key-READ4-k7.dat"
		#endif
	};
#endif

int main() {

	const K_TYPE k = K;
	const int num_features = NUM_FEATURES;
    const int num_classes = NUM_CLASSES;
    const int num_known_points = NUM_KNOWN_POINTS;
	const int num_new_points = NUM_NEW_POINTS;
	
	#if DIMEM == 1 && (READ == 3 || READ == 4)
	known_points = (Point *) malloc(NUM_KNOWN_POINTS*sizeof(Point));
	new_points = (Point *) malloc(NUM_NEW_POINTS*sizeof(Point));
	#endif
	
	#if READ == 1 || READ == 2 // data embedded in program
		printf("All statically initialized from data in files\n");
	#elif READ == 3  // data read from .dat files
		printf("Initializing non-normalized training vectors of features from .dat ...\n");
		read_data_points(TRAIN_PATH, num_features, num_known_points, known_points);
		printf("Initializing testing vectors of features from .dat ...\n");
		read_data_points(TEST_PATH, num_features, num_new_points, new_points);
		printf("Initialization done.\n\n");
	#elif READ == 4  // data read from .dat files
		printf("Initializing normalized training vectors of features from .dat ...\n");
		read_data_points(TRAIN_PATH, num_features, num_known_points, known_points);
		printf("Initializing testing vectors of features from .dat ...\n");
		read_data_points(TEST_PATH, num_features, num_new_points, new_points);
		printf("Initialization done.\n\n");
	#endif
	
	#if READ == 2 || READ == 4 // load min and max feature values for normalization
		DATA_TYPE min[NUM_FEATURES] = {
				#include "min.dat"
			};
		DATA_TYPE max[NUM_FEATURES] = {
				#include "max.dat"
			};
	#elif READ == 1 || READ == 3 // calculate min and max feature values for normalization
		DATA_TYPE min[NUM_FEATURES];
		DATA_TYPE max[NUM_FEATURES];
		
		// determine min and max from known points
		minmax(min, max, num_known_points, known_points, num_features);

		// normalize known points
		minmax_normalize(min, max, num_known_points, known_points, num_features);
		
	#endif
	
	#if STREAMING == 0 // no streaming: normalize all features of test vectors before 
		minmax_normalize(min, max, num_new_points, new_points, num_features);
	#endif
	
    printf("Executing kNN...\n");
	#ifdef _OPENMP
	printf("OpenMP: max threads = %d, mode = %s\n", omp_get_max_threads(), KNN_QB ? "blocks of queries" : "intra-query");
	#endif

	int repeat = 1;
	{ const char *e = getenv("REPEAT"); if (e && atoi(e) > 0) repeat = atoi(e); }
	if (repeat > MAX_REP) repeat = MAX_REP;

	#if DT >= 3
	if (fx_init() < 0) return 1;
	{   // training set -> fixed point, once, outside the timed passes
		Timer *tc = timer_init(); timer_start(tc);
		fx_convert_train(known_points, fx_train, num_known_points, num_features);
		timer_stop(tc);
		printf("FX: W=%d bits, F=%d fraction bits (Q%d.%d), mode %d, training set converted in %.6f s, %llu saturated values\n",
		       FX_W, fx_frac, FX_W - fx_frac, fx_frac, FX_MODE, timer_get_s(tc), fx_sat_conv);
		tc = timer_destroy(tc);
	}
	#endif

	#if defined(KNN_PCA) && KNN_PCA && DT <= 2
	{   // CP3: principal directions + projections of the training set, once, outside the timed passes
		Timer *tc = timer_init(); timer_start(tc);
		double evf = knn_pca_prepare(known_points, num_known_points, num_features);
		timer_stop(tc);
		printf("PCA: %d components (%.1f%% of the variance), prepared in %.6f s\n", KNN_PCA2 > KNN_PCA ? KNN_PCA2 : KNN_PCA, 100.0 * evf, timer_get_s(tc));
		tc = timer_destroy(tc);
	}
	#endif

	#if defined(KNN_BLK) && KNN_BLK && DT <= 2
	{   // CP1 #6: blocked, feature-major copy of the training set, once, outside the timed passes
		Timer *tc = timer_init(); timer_start(tc);
		double bytes = knn_blk_prepare(known_points, num_known_points, num_features);
		timer_stop(tc);
		printf("BLK: blocks of %d training points (%d-byte vectors), %.0f bytes, prepared in %.6f s\n", KNN_BLK, KNN_VBYTES, bytes, timer_get_s(tc));
		tc = timer_destroy(tc);
	}
	#endif

	#ifndef NO_WARMUP
	{   // warm-up: one query, not timed
		Point w = new_points[0];
		#if STREAMING == 1
		minmax_normalize_point(min, max, &w, num_features);
		#endif
		#if DT >= 3
		fx_t wq[NUM_FEATURES]; fx_convert(w.features, wq, num_features);
		#if SPECIALIZED == 1 && K == 3
		(void) fx_classify_3(wq, fx_train, num_known_points, num_features);
		#else
		(void) fx_classify(wq, k, num_classes, fx_train, num_known_points, num_features);
		#endif
		#elif SPECIALIZED == 1 && K == 3
		(void) knn_classifyinstance_3(&w, known_points, num_known_points, num_features);
		#else
		(void) knn_classifyinstance(&w, k, num_classes, known_points, num_known_points, num_features);
		#endif
	}
	#endif

	for (int rep = 0; rep < repeat; rep++) {
		Timer *timer = timer_init();                        // one timer per pass (created outside the timed region)
		timer_start(timer);
		#if KNN_QB   // CP3 query blocking: blocks of KNN_QB queries, one pass over the training set per block
		#ifdef _OPENMP
		#pragma omp parallel for schedule(dynamic, 1)
		#endif
		for (int i0 = 0; i0 < num_new_points; i0 += KNN_QB) {
			const int nb = (num_new_points - i0 < KNN_QB) ? num_new_points - i0 : KNN_QB;
			Point blk[KNN_QB];
			for (int b = 0; b < nb; b++) {
				blk[b] = new_points[i0 + b];
				#if STREAMING == 1
				minmax_normalize_point(min, max, &blk[b], num_features);
				#endif
			}
			#if DT >= 3
			#if !(SPECIALIZED == 1 && K == 3)
			#error "KNN_QB with fixed point: K=3 specialised path only"
			#endif
			fx_t qb[KNN_QB][NUM_FEATURES];
			for (int b = 0; b < nb; b++) fx_convert(blk[b].features, qb[b], num_features);
			fx_classify_block_3(qb, nb, fx_train, num_known_points, num_features, &results[i0]);
			#elif SPECIALIZED == 1 && K == 3
			knn_classify_block_3(blk, nb, known_points, num_known_points, num_features, &results[i0]);
			#else
			knn_classify_block_k(blk, nb, known_points, num_known_points, num_features, num_classes, &results[i0]);
			#endif
		}
		#elif defined(KNN_PERSIST) && KNN_PERSIST && DT <= 2
		// CP1 #4: one parallel region for the whole pass (streaming: one query after the other)
		knn_stream_pass(new_points, num_new_points, min, max, known_points, num_known_points, num_features, num_classes, results);
		#else
		for (int i = 0; i < num_new_points; i++) {
			Point np = new_points[i];                       // copy: test set is never mutated
			#if STREAMING == 1
			minmax_normalize_point(min, max, &np, num_features);
			#endif
			#if DT >= 3
			fx_t q[NUM_FEATURES];
			fx_convert(np.features, q, num_features);       // query -> fixed point (part of the streaming work)
			#if SPECIALIZED == 1 && K == 3
			results[i] = fx_classify_3(q, fx_train, num_known_points, num_features);
			#else
			results[i] = fx_classify(q, k, num_classes, fx_train, num_known_points, num_features);
			#endif
			#elif SPECIALIZED == 1 && K == 3
			results[i] = knn_classifyinstance_3(&np, known_points, num_known_points, num_features);
			#else
			results[i] = knn_classifyinstance(&np, k, num_classes, known_points, num_known_points, num_features);
			#endif
		}
		#endif
		timer_stop(timer);
		pass_t[rep] = timer_get_s(timer);
		timer = timer_destroy(timer);
	}

	// ---- outside the timer: accuracy, checksum, optional dump, stats ----
	int fail = 0;
	unsigned long long h = 1469598103934665603ULL;
	for (int i = 0; i < num_new_points; i++) {
		if (new_points[i].classification_id != results[i]) fail++;
		h = (h ^ (unsigned char)results[i]) * 1099511628211ULL;
	}
	{
		const char *d = getenv("DUMP");
		if (d) {
			FILE *f = fopen(d, "w");
			if (f) {
				for (int i = 0; i < num_new_points; i++) fprintf(f, "%d\n", (int)results[i]);
				fclose(f);
			}
		}
	}
	double sum = 0, sq = 0;
	for (int r = 0; r < repeat; r++) { sum += pass_t[r]; sq += pass_t[r]*pass_t[r]; }
	double mean = sum/repeat, sd = sqrt(fmax(0.0, sq/repeat - mean*mean));
	qsort(pass_t, repeat, sizeof(double), cmp_d);
	double med = (repeat % 2) ? pass_t[repeat/2] : 0.5*(pass_t[repeat/2-1] + pass_t[repeat/2]);

	#if PRINT_CLASSES
	for (int i = 0; i < num_new_points; i++) put(&results[i], 0, "class id:");
	#endif

    printf("kNN done.\n\n");

    printf("HAR: number of features = %d\n", num_features);
    printf("HAR: number of classes = %d\n", num_classes);
	
	printf("kNN: k = %d\n", k);
    printf("kNN: number of training instances = %d\n", num_known_points);
    printf("kNN: number of testing instances = %d\n", num_new_points);

	#if DT == 2
      printf("kNN: data type used = float\n");
    #elif DT == 1
      printf("kNN: data type used = double\n");
	#else
      printf("kNN: data type used = fixed point, %d bits, Q%d.%d (mode %d)\n", FX_W, FX_W - fx_frac, fx_frac, FX_MODE);
	#endif
	
    printf("kNN: number of classified instances = %d\n", num_new_points);

	#if ACCURACY == 1
		printf("kNN: number of classifications wrong = %d\n", fail);
		printf("kNN: number of classifications right = %d\n", num_new_points-fail);
		printf("kNN: accuracy = %.2f %s\n\n", 100*((float)(num_new_points-fail)/(float) num_new_points),"%");
	#endif

	#if VERIFY == 1
		verify_results(num_new_points, new_points, key);
	#endif

	printf("kNN: class checksum = %llu\n", h);
	printf("RESULT passes=%d median_s=%.6f min_s=%.6f mean_s=%.6f sd_s=%.6f throughput=%.2f fail=%d checksum=%llu\n",
	       repeat, med, pass_t[0], mean, sd, num_new_points/med, fail, h);
	#if DT >= 3
	printf("FXRESULT W=%d F=%d mode=%d sat_conv=%llu sat_dist=%llu ops_dist=%llu\n",
	       FX_W, fx_frac, FX_MODE, fx_sat_conv, fx_sat_dist, fx_ops_dist);
	#endif

	#if DIMEM != 0
		free(new_points);
		free(known_points);
	#endif

    return 0;
}