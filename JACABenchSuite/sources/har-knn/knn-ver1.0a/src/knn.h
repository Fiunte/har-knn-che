/**
*	k-NN
*
*	Versions
*	- v1.0, January 2025 (from previous versions)
*
*	by João MP Cardoso
*	Email: jmpc@fe.up.pt
*
*	SPeCS, FEUP.DEI, University of Porto, Portugal
*/

#ifndef KNN_H
#define KNN_H

#include "params.h"
#include "types.h"

#ifndef DIMEM
#define DIMEM 0 // 0: not using dynamic memory allocation
#endif

#if DIMEM != 0
#include <stdlib.h>
#endif

#ifndef KNN_QB
#define KNN_QB 0
#endif
#ifndef KNN_QB_NOUNROLL
#define KNN_QB_NOUNROLL 0   // 1: keep the query-lane loop of query blocking out of full unrolling (see knn_fx.c)
#endif
#if defined(KNN_PCA) && KNN_PCA && DT <= 2
#ifndef KNN_PCA2
#define KNN_PCA2 0
#endif
double knn_pca_prepare(const Point *known, int n, int nf);   /* CP3: principal-component pruning (knn_pca.h) */
#endif
#if defined(KNN_BLK) && KNN_BLK
#ifndef KNN_VBYTES
#define KNN_VBYTES 32
#endif
double knn_blk_prepare(const Point *known, int n, int nf);   /* CP1 #6: blocked training set (knn_blk.h) */
#endif
#if defined(KNN_PERSIST) && KNN_PERSIST
void knn_stream_pass(const Point *new_points, int m, DATA_TYPE *min, DATA_TYPE *max, const Point *known, int n,
                     int nf, int num_classes, CLASS_ID_TYPE *results);   /* CP1 #4: one parallel region per pass */
#endif

#if SPECIALIZED == 1 && K == 3
void copy_3_nearest(BestPoint *dist_points, BestPoint *best_points);

void select_3_nearest(BestPoint *dist_points, int num_points);

void get_3_NN(Point *new_point, Point *known_points, int num_points, BestPoint *best_points, int num_features);

CLASS_ID_TYPE plurality_voting_3(BestPoint *best_points);

CLASS_ID_TYPE knn_classifyinstance_3(Point *new_point, Point *known_points, int num_points, int num_features);
#if KNN_QB
void knn_classify_block_3(const Point *qs, int nb, const Point *known, int n, int nf, CLASS_ID_TYPE *out);   /* CP3: query blocking */
#endif

#else
void copy_k_nearest(BestPoint *dist_points, BestPoint *best_points, K_TYPE k);

void select_k_nearest(BestPoint *dist_points, int num_points, K_TYPE k);

void get_k_NN(Point *new_point, Point *known_points, int num_points, BestPoint *best_points, K_TYPE k,  int num_features);

CLASS_ID_TYPE plurality_voting(K_TYPE k, BestPoint *best_points, int num_classes);

CLASS_ID_TYPE knn_classifyinstance(Point *new_point, K_TYPE k, int num_classes, Point *known_points, int num_points, int num_features);
#if KNN_QB
void knn_classify_block_k(const Point *qs, int nb, const Point *known, int n, int nf, int num_classes, CLASS_ID_TYPE *out);   /* CP3: query blocking, any K */
#endif
#endif	

#endif
