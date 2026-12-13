#ifndef KNN_TYPES_H
#define KNN_TYPES_H

#include "params.h"

/* PAD_ROWS (-DPAD_ROWS): pad each feature vector with zeros up to a multiple of the AVX2
   register width and align every Point to 64 B. The pad entries are never written (io.c and
   features.c stop at NUM_FEATURES, Point arrays are global), so they stay 0.0 in training and
   query points and add exactly 0 to every distance. */
#ifdef PAD_ROWS
  #if DT == 1
    #define PAD_LANES 4   /* doubles per 256-bit register */
  #else
    #define PAD_LANES 8   /* floats per 256-bit register */
  #endif
  #define NUM_FEATURES_PAD (((NUM_FEATURES + PAD_LANES - 1) / PAD_LANES) * PAD_LANES)
  #define POINT_ALIGN __attribute__((aligned(64)))
#else
  #define NUM_FEATURES_PAD NUM_FEATURES
  #define POINT_ALIGN
#endif

typedef struct POINT_ALIGN {
    DATA_TYPE features[NUM_FEATURES_PAD];
    CLASS_ID_TYPE classification_id;
} Point;

typedef struct {
    CLASS_ID_TYPE classification_id;
    DATA_TYPE distance;
} BestPoint;

#endif //KNN_TYPES_H