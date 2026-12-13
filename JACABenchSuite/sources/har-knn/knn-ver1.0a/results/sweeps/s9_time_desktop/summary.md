# x86 timing (time_fx.sh / time_s9.sh)

Median of separate executions (one pass each). Speedup = float time / format time with the same flags; vs O2 = float -O2 time / this time. '= float' means the same class checksum as the float build (same flags, else float -O2). (!) = the executions disagree.

## WISDM, O2: -O2 (original build flags)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.633 / 0.83x / 0.83x / 74.99% / yes | 0.738 / 0.85x / 0.85x / 75.91% / yes | 1.058 / 0.90x / 0.90x / 75.66% / yes |
| float | 0.523 / 1.00x / 1.00x / 74.99% / yes | 0.625 / 1.00x / 1.00x / 75.91% / yes | 0.953 / 1.00x / 1.00x / 75.66% / yes |
| fx16m0 | 0.587 / 0.89x / 0.89x / 74.99% / yes | 0.535 / 1.17x / 1.17x / 75.91% / yes | 0.703 / 1.36x / 1.36x / 75.66% / yes |
| fx16m1 | 0.714 / 0.73x / 0.73x / 75.02% / no | 0.763 / 0.82x / 0.82x / 75.94% / no | 0.933 / 1.02x / 1.02x / 75.66% / no |
| fx32m0 | 0.677 / 0.77x / 0.77x / 74.99% / yes | 0.615 / 1.02x / 1.02x / 75.91% / yes | 0.784 / 1.22x / 1.22x / 75.66% / yes |
| fx32m1 | 1.207 / 0.43x / 0.43x / 74.99% / yes | 1.140 / 0.55x / 0.55x / 75.91% / yes | 1.312 / 0.73x / 0.73x / 75.66% / yes |

## WISDM, O3n: -O3 -march=native

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.486 / 0.97x / 1.08x / 74.99% / yes | 0.573 / 0.97x / 1.09x / 75.91% / yes | 0.900 / 0.98x / 1.06x / 75.66% / yes |
| float | 0.470 / 1.00x / 1.11x / 74.99% / yes | 0.554 / 1.00x / 1.13x / 75.91% / yes | 0.878 / 1.00x / 1.09x / 75.66% / yes |
| fx16m0 | 0.234 / 2.01x / 2.24x / 74.99% / yes | 0.288 / 1.92x / 2.17x / 75.91% / yes | 0.456 / 1.92x / 2.09x / 75.66% / yes |
| fx16m1 | 0.261 / 1.80x / 2.01x / 75.02% / no | 0.349 / 1.59x / 1.79x / 75.94% / no | 0.518 / 1.69x / 1.84x / 75.66% / no |
| fx32m0 | 0.621 / 0.76x / 0.84x / 74.99% / yes | 0.615 / 0.90x / 1.02x / 75.91% / yes | 0.785 / 1.12x / 1.21x / 75.66% / yes |
| fx32m1 | 0.642 / 0.73x / 0.81x / 74.99% / yes | 0.727 / 0.76x / 0.86x / 75.91% / yes | 0.906 / 0.97x / 1.05x / 75.66% / yes |

## WISDM, omp6: CP1 best OpenMP flags, 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.047 / 0.73x / 11.15x / 74.99% / yes | 0.159 / 0.89x / 3.93x / 75.91% / yes | 0.484 / 0.97x / 1.97x / 75.66% / yes |
| float | 0.034 / 1.00x / 15.37x / 74.99% / yes | 0.141 / 1.00x / 4.43x / 75.91% / yes | 0.468 / 1.00x / 2.04x / 75.66% / yes |
| fx16m0 | 0.058 / 0.59x / 9.06x / 74.99% / yes | 0.134 / 1.05x / 4.67x / 75.91% / yes | 0.315 / 1.49x / 3.03x / 75.66% / yes |
| fx16m1 | 0.065 / 0.52x / 8.06x / 75.02% / no | 0.134 / 1.05x / 4.66x / 75.94% / no | 0.314 / 1.49x / 3.03x / 75.66% / no |
| fx32m0 | 0.225 / 0.15x / 2.33x / 74.99% / yes | 0.233 / 0.61x / 2.69x / 75.91% / yes | 0.413 / 1.13x / 2.30x / 75.66% / yes |
| fx32m1 | 0.193 / 0.18x / 2.71x / 74.99% / yes | 0.253 / 0.56x / 2.47x / 75.91% / yes | 0.435 / 1.08x / 2.19x / 75.66% / yes |

## WISDM, omp6T1: the omp6 build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.139 / 0.75x / 3.77x / 74.99% / yes | 0.260 / 0.78x / 2.41x / 75.91% / yes | 0.583 / 0.91x / 1.63x / 75.66% / yes |
| float | 0.105 / 1.00x / 5.00x / 74.99% / yes | 0.202 / 1.00x / 3.10x / 75.91% / yes | 0.528 / 1.00x / 1.80x / 75.66% / yes |
| fx16m0 | 0.166 / 0.63x / 3.15x / 74.99% / yes | 0.260 / 0.78x / 2.41x / 75.91% / yes | 0.429 / 1.23x / 2.22x / 75.66% / yes |

## WISDM, O3nfu: fused serial loop (K=3 KNN_FUSED_SERIAL, K=5/20 KNN_FUSED_K)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.427 / 1.00x / 1.23x / 74.99% / yes | 0.431 / 1.00x / 1.45x / 75.91% / yes | 0.443 / 1.01x / 2.15x / 75.66% / yes |
| float | 0.428 / 1.00x / 1.22x / 74.99% / yes | 0.430 / 1.00x / 1.45x / 75.91% / yes | 0.446 / 1.00x / 2.13x / 75.66% / yes |

## WISDM, O3nEA: early abandoning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.310 / 0.99x / 1.69x / 74.99% / yes | 0.323 / 0.99x / 1.94x / 75.91% / yes | 0.374 / 0.97x / 2.54x / 75.66% / yes |
| float | 0.308 / 1.00x / 1.70x / 74.99% / yes | 0.319 / 1.00x / 1.96x / 75.91% / yes | 0.363 / 1.00x / 2.63x / 75.66% / yes |
| fx16m0 | 0.134 / 2.29x / 3.89x / 74.99% / yes |  |  |
| fx16m1 | 0.188 / 1.64x / 2.79x / 75.02% / no |  |  |
| fx32m0 | 0.421 / 0.73x / 1.24x / 74.99% / yes |  |  |
| fx32m1 | 0.516 / 0.60x / 1.01x / 74.99% / yes |  |  |

## WISDM, omp6EA: early abandoning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.075 / 0.54x / 6.96x / 74.99% / yes | 0.049 / 0.81x / 12.73x / 75.91% / yes | 0.058 / 0.86x / 16.39x / 75.66% / yes |
| float | 0.041 / 1.00x / 12.77x / 74.99% / yes | 0.040 / 1.00x / 15.78x / 75.91% / yes | 0.050 / 1.00x / 19.10x / 75.66% / yes |
| fx16m0 | 0.048 / 0.85x / 10.90x / 74.99% / yes |  |  |
| fx16m1 | 0.063 / 0.65x / 8.30x / 75.02% / no |  |  |
| fx32m0 | 0.194 / 0.21x / 2.70x / 74.99% / yes |  |  |
| fx32m1 | 0.164 / 0.25x / 3.20x / 74.99% / yes |  |  |

## WISDM, O3nQB: query blocking, serial (batch)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.083 / 0.50x / 6.31x / 74.99% / yes | 0.085 / 0.51x / 7.35x / 75.91% / yes | 0.091 / 0.56x / 10.43x / 75.66% / yes |
| float | 0.041 / 1.00x / 12.72x / 74.99% / yes | 0.044 / 1.00x / 14.36x / 75.91% / yes | 0.051 / 1.00x / 18.56x / 75.66% / yes |
| fx16m0 | 0.099 / 0.42x / 5.31x / 74.99% / yes |  |  |

## WISDM, omp6QB: query blocking, OpenMP 6 threads (batch)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.021 / 0.54x / 25.47x / 74.99% / yes | 0.021 / 0.54x / 29.49x / 75.91% / yes | 0.023 / 0.57x / 41.10x / 75.66% / yes |
| float | 0.011 / 1.00x / 47.35x / 74.99% / yes | 0.011 / 1.00x / 54.65x / 75.91% / yes | 0.013 / 1.00x / 71.89x / 75.66% / yes |
| fx16m0 | 0.024 / 0.46x / 21.56x / 74.99% / yes |  |  |

## WISDM, O3nPCA: principal-component pruning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.104 / 1.04x / 5.02x / 74.99% / yes | 0.115 / 1.02x / 5.43x / 75.91% / yes | 0.159 / 1.00x / 6.01x / 75.66% / yes |
| float | 0.108 / 1.00x / 4.84x / 74.99% / yes | 0.118 / 1.00x / 5.32x / 75.91% / yes | 0.159 / 1.00x / 5.99x / 75.66% / yes |
| fx16m0 | 0.089 / 1.21x / 5.88x / 74.99% / yes |  |  |
| fx32m0 | 0.104 / 1.04x / 5.03x / 74.99% / yes |  |  |

## WISDM, omp6PCA: principal-component pruning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.043 / 0.97x / 12.06x / 74.99% / yes | 0.047 / 1.04x / 13.25x / 75.91% / yes | 0.064 / 0.99x / 14.88x / 75.66% / yes |
| float | 0.042 / 1.00x / 12.42x / 74.99% / yes | 0.049 / 1.00x / 12.79x / 75.91% / yes | 0.064 / 1.00x / 14.98x / 75.66% / yes |
| fx16m0 | 0.044 / 0.95x / 11.82x / 74.99% / yes |  |  |
| fx32m0 | 0.057 / 0.74x / 9.21x / 74.99% / yes |  |  |

## WISDM, O3nBLK: blocked training set (one SIMD lane per training point), serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.121 / 0.51x / 4.34x / 74.99% / yes | 0.118 / 0.52x / 5.29x / 75.91% / yes | 0.134 / 0.55x / 7.10x / 75.66% / yes |
| float | 0.062 / 1.00x / 8.42x / 74.99% / yes | 0.061 / 1.00x / 10.23x / 75.91% / yes | 0.073 / 1.00x / 13.02x / 75.66% / yes |
| fx16m0 | 0.120 / 0.52x / 4.36x / 74.99% / yes | 0.116 / 0.52x / 5.37x / 75.91% / yes | 0.126 / 0.58x / 7.59x / 75.66% / yes |

## WISDM, O3nBLKEA: blocked training set + early abandoning per block, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.097 / 0.49x / 5.42x / 74.99% / yes | 0.092 / 0.55x / 6.77x / 75.91% / yes | 0.107 / 0.61x / 8.87x / 75.66% / yes |
| float | 0.048 / 1.00x / 10.96x / 74.99% / yes | 0.051 / 1.00x / 12.30x / 75.91% / yes | 0.065 / 1.00x / 14.63x / 75.66% / yes |
| fx16m0 | 0.067 / 0.72x / 7.87x / 74.99% / yes | 0.068 / 0.75x / 9.23x / 75.91% / yes | 0.085 / 0.76x / 11.16x / 75.66% / yes |

## WISDM, omp6BLK: blocked training set, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.044 / 0.55x / 11.81x / 74.99% / yes | 0.045 / 0.57x / 13.77x / 75.91% / yes | 0.054 / 0.67x / 17.77x / 75.66% / yes |
| float | 0.024 / 1.00x / 21.55x / 74.99% / yes | 0.026 / 1.00x / 24.31x / 75.91% / yes | 0.036 / 1.00x / 26.56x / 75.66% / yes |
| fx16m0 | 0.045 / 0.54x / 11.71x / 74.99% / yes | 0.046 / 0.56x / 13.62x / 75.91% / yes | 0.054 / 0.66x / 17.55x / 75.66% / yes |

## WISDM, omp6BLKEA: blocked + early abandoning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.041 / 0.57x / 12.71x / 74.99% / yes | 0.043 / 0.58x / 14.56x / 75.91% / yes | 0.053 / 0.67x / 17.98x / 75.66% / yes |
| float | 0.023 / 1.00x / 22.37x / 74.99% / yes | 0.025 / 1.00x / 25.18x / 75.91% / yes | 0.035 / 1.00x / 26.86x / 75.66% / yes |
| fx16m0 | 0.030 / 0.77x / 17.20x / 74.99% / yes | 0.033 / 0.75x / 18.87x / 75.91% / yes | 0.047 / 0.76x / 20.30x / 75.66% / yes |

## WISDM, O3nBLKPCA: blocked + PCA block pruning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.059 / 0.93x / 8.93x / 74.99% / yes | 0.064 / 0.89x / 9.77x / 75.91% / yes | 0.085 / 0.83x / 11.21x / 75.66% / yes |
| float | 0.055 / 1.00x / 9.56x / 74.99% / yes | 0.057 / 1.00x / 10.99x / 75.91% / yes | 0.071 / 1.00x / 13.44x / 75.66% / yes |

## WISDM, O3nBLKSORT: blocked + PCA, sorted by the first component, outward scan, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.043 / 0.85x / 12.15x / 74.99% / yes | 0.052 / 0.76x / 11.93x / 75.91% / yes | 0.073 / 0.80x / 13.08x / 75.66% / yes |
| float | 0.037 / 1.00x / 14.31x / 74.99% / yes | 0.040 / 1.00x / 15.71x / 75.91% / yes | 0.058 / 1.00x / 16.33x / 75.66% / yes |

## WISDM, omp6BLKSORT: blocked + PCA + sorted outward scan, OpenMP 6 threads (shared K-th distance)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.031 / 0.76x / 16.93x / 74.99% / yes | 0.035 / 0.79x / 18.09x / 75.91% / yes | 0.050 / 0.79x / 19.03x / 75.66% / yes |
| float | 0.023 / 1.00x / 22.32x / 74.99% / yes | 0.027 / 1.00x / 22.94x / 75.91% / yes | 0.040 / 1.00x / 23.98x / 75.66% / yes |

## WISDM, O3nQB16: query blocking, 16 queries

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.071 / 1.00x / 7.33x / 74.99% / yes |  |  |
| float | 0.071 / 1.00x / 7.34x / 74.99% / yes |  |  |

## WISDM, O3nQB16NU: query blocking, 16 queries, query-lane loop not unrolled (KNN_QB_NOUNROLL)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.167 / 0.42x / 3.13x / 74.99% / yes |  |  |
| float | 0.071 / 1.00x / 7.40x / 74.99% / yes |  |  |
| fx16m0 | 0.137 / 0.52x / 3.82x / 74.99% / yes |  |  |
| fx16m1 | 0.130 / 0.54x / 4.02x / 75.02% / no |  |  |
| fx32m0 | 0.879 / 0.08x / 0.60x / 74.99% / yes |  |  |
| fx32m1 | 0.776 / 0.09x / 0.67x / 74.99% / yes |  |  |

## WISDM, O3nQBNU: query blocking, usual size, KNN_QB_NOUNROLL

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.104 / 0.49x / 5.04x / 74.99% / yes |  |  |
| float | 0.051 / 1.00x / 10.34x / 74.99% / yes |  |  |

## WISDM, O3nQB64NU: query blocking, 64 queries, KNN_QB_NOUNROLL

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| fx16m1 | 0.117 / - / 4.47x / 75.02% / no |  |  |
| fx32m0 | 0.890 / - / 0.59x / 74.99% / yes |  |  |
| fx32m1 | 0.765 / - / 0.68x / 74.99% / yes |  |  |

## WISDM, O3nBLKPCAF: blocked + PCA, float bound, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.042 / 0.82x / 12.50x / 74.99% / yes | 0.046 / 0.83x / 13.50x / 75.91% / yes | 0.069 / 0.80x / 13.76x / 75.66% / yes |
| float | 0.035 / 1.00x / 15.17x / 74.99% / yes | 0.038 / 1.00x / 16.33x / 75.91% / yes | 0.055 / 1.00x / 17.24x / 75.66% / yes |

## WISDM, O3nBLKSORTF: blocked + PCA (float bound) + sorted outward scan, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.032 / 0.76x / 16.18x / 74.99% / yes | 0.037 / 0.75x / 17.08x / 75.91% / yes | 0.058 / 0.74x / 16.33x / 75.66% / yes |
| float | 0.025 / 1.00x / 21.32x / 74.99% / yes | 0.028 / 1.00x / 22.63x / 75.91% / yes | 0.043 / 1.00x / 22.20x / 75.66% / yes |

## WISDM, omp6BLKSORTF: blocked + PCA (float bound) + sorted outward scan, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.027 / 0.75x / 19.37x / 74.99% / yes | 0.032 / 0.73x / 19.83x / 75.91% / yes | 0.045 / 0.79x / 21.20x / 75.66% / yes |
| float | 0.020 / 1.00x / 25.85x / 74.99% / yes | 0.023 / 1.00x / 27.13x / 75.91% / yes | 0.036 / 1.00x / 26.81x / 75.66% / yes |

## WISDM, O3nBLKSEED: blocked, bound from the previous query's K neighbours, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.119 / 0.50x / 4.39x / 74.99% / yes | 0.122 / 0.51x / 5.13x / 75.91% / yes | 0.126 / 0.54x / 7.54x / 75.66% / yes |
| float | 0.060 / 1.00x / 8.69x / 74.99% / yes | 0.063 / 1.00x / 9.97x / 75.91% / yes | 0.068 / 1.00x / 13.95x / 75.66% / yes |

## WISDM, O3nBLKPCASEED: blocked + PCA + bound from the previous query's K neighbours, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.058 / 0.85x / 9.07x / 74.99% / yes | 0.063 / 0.84x / 9.98x / 75.91% / yes | 0.078 / 0.90x / 12.20x / 75.66% / yes |
| float | 0.049 / 1.00x / 10.66x / 74.99% / yes | 0.053 / 1.00x / 11.84x / 75.91% / yes | 0.070 / 1.00x / 13.56x / 75.66% / yes |

## WISDM, O3nBLKh: blocked, half block size

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.131 / 0.53x / 3.99x / 74.99% / yes |  |  |
| float | 0.069 / 1.00x / 7.58x / 74.99% / yes |  |  |
| fx16m0 | 0.125 / 0.55x / 4.20x / 74.99% / yes |  |  |

## WISDM, O3nBLKd: blocked, double block size

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.118 / 0.52x / 4.44x / 74.99% / yes |  |  |
| float | 0.061 / 1.00x / 8.59x / 74.99% / yes |  |  |
| fx16m0 | 0.116 / 0.53x / 4.52x / 74.99% / yes |  |  |

## WISDM, omp6STRICT: OpenMP K=3 strict '<' scan

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.045 / 0.68x / 11.55x / 74.99% / yes |  |  |
| float | 0.031 / 1.00x / 17.10x / 74.99% / yes |  |  |

## WISDM, omp6STRICTEA: strict scan + early abandoning

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.047 / 0.80x / 11.10x / 74.99% / yes |  |  |
| float | 0.038 / 1.00x / 13.89x / 74.99% / yes |  |  |

## WISDM, omp6STRICTPCA: strict scan + PCA pruning

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.043 / 0.96x / 12.11x / 74.99% / yes |  |  |
| float | 0.042 / 1.00x / 12.56x / 74.99% / yes |  |  |

## WISDM, omp6STRICTT1: strict scan build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.126 / 0.72x / 4.16x / 74.99% / yes |  |  |
| float | 0.091 / 1.00x / 5.74x / 74.99% / yes |  |  |

## WISDM, omp6PERS1: one parallel region, strict streaming

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.046 / 0.67x / 11.43x / 74.99% / yes | 0.047 / 0.68x / 13.38x / 75.91% / yes | 0.055 / 0.77x / 17.20x / 75.66% / yes |
| float | 0.031 / 1.00x / 16.99x / 74.99% / yes | 0.032 / 1.00x / 19.53x / 75.91% / yes | 0.043 / 1.00x / 22.31x / 75.66% / yes |

## WISDM, omp6PERS2: one parallel region, double-buffered merge

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.043 / 0.66x / 12.06x / 74.99% / yes | 0.044 / 0.67x / 14.14x / 75.91% / yes | 0.052 / 0.77x / 18.22x / 75.66% / yes |
| float | 0.029 / 1.00x / 18.25x / 74.99% / yes | 0.030 / 1.00x / 21.06x / 75.91% / yes | 0.040 / 1.00x / 23.73x / 75.66% / yes |

## WISDM, omp6PERS2BLK: one parallel region (2) + blocked training set

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.042 / 0.51x / 12.35x / 74.99% / yes | 0.043 / 0.53x / 14.45x / 75.91% / yes | 0.051 / 0.64x / 18.62x / 75.66% / yes |
| float | 0.022 / 1.00x / 24.06x / 74.99% / yes | 0.023 / 1.00x / 27.12x / 75.91% / yes | 0.033 / 1.00x / 29.25x / 75.66% / yes |

## WISDM, omp6PS: OpenMP top-K path (KNN_PAR_SELECT=1)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double |  | 0.046 / 0.69x / 13.47x / 75.91% / yes | 0.055 / 0.78x / 17.20x / 75.66% / yes |
| float |  | 0.032 / 1.00x / 19.39x / 75.91% / yes | 0.043 / 1.00x / 22.02x / 75.66% / yes |

## WISDM, omp6PST1: KNN_PAR_SELECT=1 build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double |  | 0.138 / 0.67x / 4.52x / 75.91% / yes | 0.139 / 0.75x / 6.85x / 75.66% / yes |
| float |  | 0.093 / 1.00x / 6.73x / 75.91% / yes | 0.104 / 1.00x / 9.12x / 75.66% / yes |

## WISDM, omp6spread: omp6, OMP_PROC_BIND=spread OMP_PLACES=threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.046 / 0.73x / 11.26x / 74.99% / yes |  |  |
| float | 0.034 / 1.00x / 15.36x / 74.99% / yes |  |  |

## WISDM, omp8close: omp6 build, 8 threads, close/threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.039 / 0.72x / 13.41x / 74.99% / yes |  |  |
| float | 0.028 / 1.00x / 18.66x / 74.99% / yes |  |  |

## WISDM, O3nfuPF: fused + -fprefetch-loop-arrays

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.426 / 1.00x / 1.23x / 74.99% / yes |  |  |
| float | 0.426 / 1.00x / 1.23x / 74.99% / yes |  |  |

## WISDM, O3nfuNSI: fused + -fno-semantic-interposition

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.427 / 1.00x / 1.22x / 74.99% / yes |  |  |
| float | 0.428 / 1.00x / 1.22x / 74.99% / yes |  |  |

## WISDM, O3nfuAF: fused + -falign-functions=32

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.428 / 1.00x / 1.22x / 74.99% / yes |  |  |
| float | 0.428 / 1.00x / 1.22x / 74.99% / yes |  |  |

## WISDM, O3nPF: -O3 -march=native -fprefetch-loop-arrays

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| fx16m0 | 0.172 / - / 3.05x / 74.99% / yes |  |  |

## PAMAP2, O2: -O2 (original build flags)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.410 / 0.81x / 0.81x / 76.59% / yes | 0.436 / 0.82x / 0.82x / 78.57% / yes | 0.521 / 0.85x / 0.85x / 78.47% / yes |
| float | 0.331 / 1.00x / 1.00x / 76.59% / yes | 0.356 / 1.00x / 1.00x / 78.57% / yes | 0.444 / 1.00x / 1.00x / 78.47% / yes |
| fx16m0 | 0.267 / 1.24x / 1.24x / 76.59% / yes | 0.307 / 1.16x / 1.16x / 78.57% / yes | 0.351 / 1.26x / 1.26x / 78.47% / yes |
| fx16m1 | 0.380 / 0.87x / 0.87x / 76.59% / yes | 0.395 / 0.90x / 0.90x / 78.57% / yes | 0.439 / 1.01x / 1.01x / 78.47% / yes |
| fx32m0 | 0.313 / 1.06x / 1.06x / 76.59% / yes | 0.359 / 0.99x / 0.99x / 78.57% / yes | 0.406 / 1.09x / 1.09x / 78.47% / yes |
| fx32m1 | 0.605 / 0.55x / 0.55x / 76.59% / yes | 0.646 / 0.55x / 0.55x / 78.57% / yes | 0.688 / 0.64x / 0.64x / 78.47% / yes |

## PAMAP2, O3n: -O3 -march=native

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.350 / 0.93x / 0.94x / 76.59% / yes | 0.373 / 0.93x / 0.95x / 78.57% / yes | 0.458 / 0.95x / 0.97x / 78.47% / yes |
| float | 0.327 / 1.00x / 1.01x / 76.59% / yes | 0.348 / 1.00x / 1.02x / 78.57% / yes | 0.437 / 1.00x / 1.02x / 78.47% / yes |
| fx16m0 | 0.113 / 2.89x / 2.92x / 76.59% / yes | 0.127 / 2.74x / 2.80x / 78.57% / yes | 0.173 / 2.53x / 2.57x / 78.47% / yes |
| fx16m1 | 0.104 / 3.15x / 3.19x / 76.59% / yes | 0.131 / 2.65x / 2.71x / 78.57% / yes | 0.176 / 2.48x / 2.52x / 78.47% / yes |
| fx32m0 | 0.329 / 0.99x / 1.01x / 76.59% / yes | 0.325 / 1.07x / 1.09x / 78.57% / yes | 0.371 / 1.18x / 1.20x / 78.47% / yes |
| fx32m1 | 0.347 / 0.94x / 0.95x / 76.59% / yes | 0.378 / 0.92x / 0.94x / 78.57% / yes | 0.425 / 1.03x / 1.04x / 78.47% / yes |

## PAMAP2, omp6: CP1 best OpenMP flags, 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.033 / 0.42x / 10.00x / 76.59% / yes | 0.062 / 0.70x / 5.73x / 78.57% / yes | 0.149 / 0.87x / 2.98x / 78.47% / yes |
| float | 0.014 / 1.00x / 23.68x / 76.59% / yes | 0.043 / 1.00x / 8.23x / 78.57% / yes | 0.130 / 1.00x / 3.41x / 78.47% / yes |
| fx16m0 | 0.030 / 0.46x / 10.88x / 76.59% / yes | 0.055 / 0.79x / 6.46x / 78.57% / yes | 0.102 / 1.28x / 4.36x / 78.47% / yes |
| fx16m1 | 0.030 / 0.47x / 11.16x / 76.59% / yes | 0.048 / 0.89x / 7.34x / 78.57% / yes | 0.097 / 1.34x / 4.56x / 78.47% / yes |
| fx32m0 | 0.116 / 0.12x / 2.86x / 76.59% / yes | 0.116 / 0.37x / 3.07x / 78.57% / yes | 0.164 / 0.79x / 2.70x / 78.47% / yes |
| fx32m1 | 0.107 / 0.13x / 3.09x / 76.59% / yes | 0.123 / 0.35x / 2.88x / 78.57% / yes | 0.172 / 0.76x / 2.58x / 78.47% / yes |

## PAMAP2, omp6T1: the omp6 build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.106 / 0.38x / 3.11x / 76.59% / yes | 0.138 / 0.53x / 2.57x / 78.57% / yes | 0.231 / 0.69x / 1.92x / 78.47% / yes |
| float | 0.040 / 1.00x / 8.24x / 76.59% / yes | 0.073 / 1.00x / 4.88x / 78.57% / yes | 0.160 / 1.00x / 2.76x / 78.47% / yes |
| fx16m0 | 0.090 / 0.45x / 3.69x / 76.59% / yes | 0.125 / 0.58x / 2.85x / 78.57% / yes | 0.170 / 0.94x / 2.61x / 78.47% / yes |

## PAMAP2, O3nfu: fused serial loop (K=3 KNN_FUSED_SERIAL, K=5/20 KNN_FUSED_K)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.341 / 0.92x / 0.97x / 76.59% / yes | 0.341 / 0.93x / 1.04x / 78.57% / yes | 0.354 / 0.91x / 1.25x / 78.47% / yes |
| float | 0.314 / 1.00x / 1.05x / 76.59% / yes | 0.316 / 1.00x / 1.12x / 78.57% / yes | 0.323 / 1.00x / 1.37x / 78.47% / yes |

## PAMAP2, O3nEA: early abandoning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.286 / 0.91x / 1.16x / 76.59% / yes | 0.290 / 0.91x / 1.23x / 78.57% / yes | 0.314 / 0.91x / 1.41x / 78.47% / yes |
| float | 0.259 / 1.00x / 1.28x / 76.59% / yes | 0.263 / 1.00x / 1.35x / 78.57% / yes | 0.287 / 1.00x / 1.54x / 78.47% / yes |
| fx16m0 | 0.064 / 4.02x / 5.14x / 76.59% / yes |  |  |
| fx16m1 | 0.072 / 3.60x / 4.60x / 76.59% / yes |  |  |
| fx32m0 | 0.157 / 1.65x / 2.11x / 76.59% / yes |  |  |
| fx32m1 | 0.181 / 1.43x / 1.83x / 76.59% / yes |  |  |

## PAMAP2, omp6EA: early abandoning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.040 / 0.72x / 8.25x / 76.59% / yes | 0.045 / 0.64x / 7.98x / 78.57% / yes | 0.045 / 0.71x / 9.81x / 78.47% / yes |
| float | 0.029 / 1.00x / 11.52x / 76.59% / yes | 0.029 / 1.00x / 12.47x / 78.57% / yes | 0.032 / 1.00x / 13.73x / 78.47% / yes |
| fx16m0 | 0.027 / 1.08x / 12.47x / 76.59% / yes |  |  |
| fx16m1 | 0.027 / 1.05x / 12.09x / 76.59% / yes |  |  |
| fx32m0 | 0.069 / 0.42x / 4.79x / 76.59% / yes |  |  |
| fx32m1 | 0.067 / 0.43x / 4.91x / 76.59% / yes |  |  |

## PAMAP2, O3nQB: query blocking, serial (batch)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.046 / 0.50x / 7.21x / 76.59% / yes | 0.047 / 0.51x / 7.52x / 78.57% / yes | 0.050 / 0.54x / 8.81x / 78.47% / yes |
| float | 0.023 / 1.00x / 14.54x / 76.59% / yes | 0.024 / 1.00x / 14.61x / 78.57% / yes | 0.027 / 1.00x / 16.19x / 78.47% / yes |
| fx16m0 | 0.054 / 0.42x / 6.13x / 76.59% / yes |  |  |

## PAMAP2, omp6QB: query blocking, OpenMP 6 threads (batch)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.014 / 0.46x / 23.31x / 76.59% / yes | 0.014 / 0.47x / 24.73x / 78.57% / yes | 0.014 / 0.54x / 30.70x / 78.47% / yes |
| float | 0.007 / 1.00x / 50.36x / 76.59% / yes | 0.007 / 1.00x / 52.19x / 78.57% / yes | 0.008 / 1.00x / 56.91x / 78.47% / yes |
| fx16m0 | 0.015 / 0.44x / 22.09x / 76.59% / yes |  |  |

## PAMAP2, O3nPCA: principal-component pruning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.106 / 0.98x / 3.12x / 76.59% / yes | 0.111 / 1.02x / 3.21x / 78.57% / yes | 0.143 / 1.02x / 3.10x / 78.47% / yes |
| float | 0.104 / 1.00x / 3.18x / 76.59% / yes | 0.113 / 1.00x / 3.14x / 78.57% / yes | 0.146 / 1.00x / 3.03x / 78.47% / yes |
| fx16m0 | 0.060 / 1.74x / 5.51x / 76.59% / yes |  |  |
| fx32m0 | 0.103 / 1.01x / 3.20x / 76.59% / yes |  |  |

## PAMAP2, omp6PCA: principal-component pruning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.025 / 0.71x / 13.16x / 76.59% / yes | 0.027 / 0.72x / 13.33x / 78.57% / yes | 0.033 / 0.70x / 13.28x / 78.47% / yes |
| float | 0.018 / 1.00x / 18.61x / 76.59% / yes | 0.019 / 1.00x / 18.57x / 78.57% / yes | 0.023 / 1.00x / 18.91x / 78.47% / yes |
| fx16m0 | 0.023 / 0.77x / 14.40x / 76.59% / yes |  |  |
| fx32m0 | 0.055 / 0.32x / 5.97x / 76.59% / yes |  |  |

## PAMAP2, O3nBLK: blocked training set (one SIMD lane per training point), serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.071 / 0.49x / 4.62x / 76.59% / yes | 0.070 / 0.47x / 5.08x / 78.57% / yes | 0.072 / 0.54x / 6.20x / 78.47% / yes |
| float | 0.035 / 1.00x / 9.51x / 76.59% / yes | 0.033 / 1.00x / 10.76x / 78.57% / yes | 0.039 / 1.00x / 11.42x / 78.47% / yes |
| fx16m0 | 0.069 / 0.50x / 4.79x / 76.59% / yes | 0.072 / 0.46x / 4.92x / 78.57% / yes | 0.078 / 0.50x / 5.69x / 78.47% / yes |

## PAMAP2, O3nBLKEA: blocked training set + early abandoning per block, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.057 / 0.55x / 5.80x / 76.59% / yes | 0.057 / 0.53x / 6.20x / 78.57% / yes | 0.067 / 0.51x / 6.59x / 78.47% / yes |
| float | 0.031 / 1.00x / 10.63x / 76.59% / yes | 0.031 / 1.00x / 11.61x / 78.57% / yes | 0.034 / 1.00x / 13.03x / 78.47% / yes |
| fx16m0 | 0.039 / 0.80x / 8.55x / 76.59% / yes | 0.037 / 0.83x / 9.66x / 78.57% / yes | 0.048 / 0.72x / 9.33x / 78.47% / yes |

## PAMAP2, omp6BLK: blocked training set, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.024 / 0.53x / 13.79x / 76.59% / yes | 0.024 / 0.54x / 14.84x / 78.57% / yes | 0.027 / 0.59x / 16.68x / 78.47% / yes |
| float | 0.013 / 1.00x / 26.19x / 76.59% / yes | 0.013 / 1.00x / 27.41x / 78.57% / yes | 0.016 / 1.00x / 28.42x / 78.47% / yes |
| fx16m0 | 0.024 / 0.53x / 13.89x / 76.59% / yes | 0.025 / 0.52x / 14.38x / 78.57% / yes | 0.027 / 0.59x / 16.69x / 78.47% / yes |

## PAMAP2, omp6BLKEA: blocked + early abandoning, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.022 / 0.55x / 15.10x / 76.59% / yes | 0.022 / 0.57x / 16.11x / 78.57% / yes | 0.025 / 0.60x / 17.54x / 78.47% / yes |
| float | 0.012 / 1.00x / 27.41x / 76.59% / yes | 0.012 / 1.00x / 28.51x / 78.57% / yes | 0.015 / 1.00x / 29.05x / 78.47% / yes |
| fx16m0 | 0.017 / 0.70x / 19.27x / 76.59% / yes | 0.018 / 0.68x / 19.26x / 78.57% / yes | 0.023 / 0.67x / 19.39x / 78.47% / yes |

## PAMAP2, O3nBLKPCA: blocked + PCA block pruning, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.049 / 0.65x / 6.73x / 76.59% / yes | 0.051 / 0.67x / 6.96x / 78.57% / yes | 0.065 / 0.61x / 6.86x / 78.47% / yes |
| float | 0.032 / 1.00x / 10.38x / 76.59% / yes | 0.034 / 1.00x / 10.45x / 78.57% / yes | 0.039 / 1.00x / 11.25x / 78.47% / yes |

## PAMAP2, O3nBLKSORT: blocked + PCA, sorted by the first component, outward scan, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.038 / 0.68x / 8.79x / 76.59% / yes | 0.040 / 0.69x / 8.92x / 78.57% / yes | 0.052 / 0.64x / 8.54x / 78.47% / yes |
| float | 0.026 / 1.00x / 12.87x / 76.59% / yes | 0.028 / 1.00x / 12.86x / 78.57% / yes | 0.033 / 1.00x / 13.25x / 78.47% / yes |

## PAMAP2, omp6BLKSORT: blocked + PCA + sorted outward scan, OpenMP 6 threads (shared K-th distance)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.020 / 0.64x / 16.33x / 76.59% / yes | 0.021 / 0.65x / 17.14x / 78.57% / yes | 0.025 / 0.68x / 17.45x / 78.47% / yes |
| float | 0.013 / 1.00x / 25.39x / 76.59% / yes | 0.014 / 1.00x / 26.26x / 78.57% / yes | 0.017 / 1.00x / 25.68x / 78.47% / yes |

## PAMAP2, O3nQB16: query blocking, 16 queries

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.037 / 0.98x / 8.98x / 76.59% / yes |  |  |
| float | 0.036 / 1.00x / 9.19x / 76.59% / yes |  |  |

## PAMAP2, O3nQB16NU: query blocking, 16 queries, query-lane loop not unrolled (KNN_QB_NOUNROLL)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.091 / 0.40x / 3.65x / 76.59% / yes |  |  |
| float | 0.036 / 1.00x / 9.16x / 76.59% / yes |  |  |
| fx16m0 | 0.062 / 0.59x / 5.36x / 76.59% / yes |  |  |
| fx16m1 | 0.068 / 0.53x / 4.89x / 76.59% / yes |  |  |
| fx32m0 | 0.489 / 0.07x / 0.68x / 76.59% / yes |  |  |
| fx32m1 | 0.430 / 0.08x / 0.77x / 76.59% / yes |  |  |

## PAMAP2, O3nQBNU: query blocking, usual size, KNN_QB_NOUNROLL

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.056 / 0.49x / 5.93x / 76.59% / yes |  |  |
| float | 0.027 / 1.00x / 12.15x / 76.59% / yes |  |  |

## PAMAP2, O3nQB64NU: query blocking, 64 queries, KNN_QB_NOUNROLL

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| fx16m1 | 0.066 / - / 5.00x / 76.59% / yes |  |  |
| fx32m0 | 0.495 / - / 0.67x / 76.59% / yes |  |  |
| fx32m1 | 0.426 / - / 0.78x / 76.59% / yes |  |  |

## PAMAP2, O3nBLKPCAF: blocked + PCA, float bound, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.041 / 0.65x / 8.13x / 76.59% / yes | 0.044 / 0.63x / 8.08x / 78.57% / yes | 0.054 / 0.65x / 8.19x / 78.47% / yes |
| float | 0.027 / 1.00x / 12.43x / 76.59% / yes | 0.028 / 1.00x / 12.84x / 78.57% / yes | 0.035 / 1.00x / 12.63x / 78.47% / yes |

## PAMAP2, O3nBLKSORTF: blocked + PCA (float bound) + sorted outward scan, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.033 / 0.61x / 10.05x / 76.59% / yes | 0.035 / 0.59x / 10.22x / 78.57% / yes | 0.044 / 0.63x / 10.04x / 78.47% / yes |
| float | 0.020 / 1.00x / 16.37x / 76.59% / yes | 0.021 / 1.00x / 17.34x / 78.57% / yes | 0.028 / 1.00x / 16.04x / 78.47% / yes |

## PAMAP2, omp6BLKSORTF: blocked + PCA (float bound) + sorted outward scan, OpenMP 6 threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.018 / 0.64x / 17.99x / 76.59% / yes | 0.020 / 0.64x / 18.19x / 78.57% / yes | 0.024 / 0.67x / 18.65x / 78.47% / yes |
| float | 0.012 / 1.00x / 28.25x / 76.59% / yes | 0.013 / 1.00x / 28.39x / 78.57% / yes | 0.016 / 1.00x / 27.77x / 78.47% / yes |

## PAMAP2, O3nBLKSEED: blocked, bound from the previous query's K neighbours, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.072 / 0.46x / 4.61x / 76.59% / yes | 0.071 / 0.48x / 5.03x / 78.57% / yes | 0.076 / 0.48x / 5.86x / 78.47% / yes |
| float | 0.033 / 1.00x / 9.98x / 76.59% / yes | 0.034 / 1.00x / 10.54x / 78.57% / yes | 0.036 / 1.00x / 12.26x / 78.47% / yes |

## PAMAP2, O3nBLKPCASEED: blocked + PCA + bound from the previous query's K neighbours, serial

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.042 / 0.69x / 7.96x / 76.59% / yes | 0.045 / 0.64x / 7.86x / 78.57% / yes | 0.060 / 0.63x / 7.41x / 78.47% / yes |
| float | 0.029 / 1.00x / 11.54x / 76.59% / yes | 0.029 / 1.00x / 12.37x / 78.57% / yes | 0.038 / 1.00x / 11.71x / 78.47% / yes |

## PAMAP2, O3nBLKh: blocked, half block size

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.076 / 0.46x / 4.35x / 76.59% / yes |  |  |
| float | 0.035 / 1.00x / 9.49x / 76.59% / yes |  |  |
| fx16m0 | 0.072 / 0.48x / 4.56x / 76.59% / yes |  |  |

## PAMAP2, O3nBLKd: blocked, double block size

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.067 / 0.48x / 4.92x / 76.59% / yes |  |  |
| float | 0.032 / 1.00x / 10.19x / 76.59% / yes |  |  |
| fx16m0 | 0.066 / 0.49x / 5.00x / 76.59% / yes |  |  |

## PAMAP2, omp6STRICT: OpenMP K=3 strict '<' scan

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.032 / 0.42x / 10.30x / 76.59% / yes |  |  |
| float | 0.013 / 1.00x / 24.65x / 76.59% / yes |  |  |

## PAMAP2, omp6STRICTEA: strict scan + early abandoning

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.040 / 0.68x / 8.32x / 76.59% / yes |  |  |
| float | 0.027 / 1.00x / 12.21x / 76.59% / yes |  |  |

## PAMAP2, omp6STRICTPCA: strict scan + PCA pruning

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.024 / 0.71x / 13.55x / 76.59% / yes |  |  |
| float | 0.017 / 1.00x / 18.98x / 76.59% / yes |  |  |

## PAMAP2, omp6STRICTT1: strict scan build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.104 / 0.38x / 3.18x / 76.59% / yes |  |  |
| float | 0.039 / 1.00x / 8.38x / 76.59% / yes |  |  |

## PAMAP2, omp6PERS1: one parallel region, strict streaming

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.034 / 0.39x / 9.72x / 76.59% / yes | 0.034 / 0.40x / 10.42x / 78.57% / yes | 0.038 / 0.45x / 11.70x / 78.47% / yes |
| float | 0.013 / 1.00x / 24.69x / 76.59% / yes | 0.014 / 1.00x / 26.01x / 78.57% / yes | 0.017 / 1.00x / 25.80x / 78.47% / yes |

## PAMAP2, omp6PERS2: one parallel region, double-buffered merge

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.033 / 0.38x / 9.93x / 76.59% / yes | 0.033 / 0.39x / 10.67x / 78.57% / yes | 0.040 / 0.40x / 11.11x / 78.47% / yes |
| float | 0.013 / 1.00x / 26.43x / 76.59% / yes | 0.013 / 1.00x / 27.29x / 78.57% / yes | 0.016 / 1.00x / 27.55x / 78.47% / yes |

## PAMAP2, omp6PERS2BLK: one parallel region (2) + blocked training set

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.024 / 0.52x / 14.05x / 76.59% / yes | 0.024 / 0.52x / 15.07x / 78.57% / yes | 0.027 / 0.57x / 16.57x / 78.47% / yes |
| float | 0.012 / 1.00x / 27.25x / 76.59% / yes | 0.012 / 1.00x / 28.96x / 78.57% / yes | 0.015 / 1.00x / 29.27x / 78.47% / yes |

## PAMAP2, omp6PS: OpenMP top-K path (KNN_PAR_SELECT=1)

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double |  | 0.033 / 0.42x / 10.83x / 78.57% / yes | 0.036 / 0.46x / 12.31x / 78.47% / yes |
| float |  | 0.014 / 1.00x / 26.04x / 78.57% / yes | 0.017 / 1.00x / 26.88x / 78.47% / yes |

## PAMAP2, omp6PST1: KNN_PAR_SELECT=1 build at 1 thread

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double |  | 0.107 / 0.38x / 3.31x / 78.57% / yes | 0.111 / 0.41x / 3.99x / 78.47% / yes |
| float |  | 0.041 / 1.00x / 8.61x / 78.57% / yes | 0.046 / 1.00x / 9.69x / 78.47% / yes |

## PAMAP2, omp6spread: omp6, OMP_PROC_BIND=spread OMP_PLACES=threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.032 / 0.44x / 10.25x / 76.59% / yes |  |  |
| float | 0.014 / 1.00x / 23.56x / 76.59% / yes |  |  |

## PAMAP2, omp8close: omp6 build, 8 threads, close/threads

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.026 / 0.44x / 12.71x / 76.59% / yes |  |  |
| float | 0.011 / 1.00x / 29.06x / 76.59% / yes |  |  |

## PAMAP2, O3nfuPF: fused + -fprefetch-loop-arrays

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.341 / 0.92x / 0.97x / 76.59% / yes |  |  |
| float | 0.313 / 1.00x / 1.06x / 76.59% / yes |  |  |

## PAMAP2, O3nfuNSI: fused + -fno-semantic-interposition

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.342 / 0.92x / 0.97x / 76.59% / yes |  |  |
| float | 0.314 / 1.00x / 1.05x / 76.59% / yes |  |  |

## PAMAP2, O3nfuAF: fused + -falign-functions=32

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| double | 0.341 / 0.92x / 0.97x / 76.59% / yes |  |  |
| float | 0.314 / 1.00x / 1.05x / 76.59% / yes |  |  |

## PAMAP2, O3nPF: -O3 -march=native -fprefetch-loop-arrays

| format | K=3: s / vs float / vs O2 / acc. / = float | K=5: s / vs float / vs O2 / acc. / = float | K=20: s / vs float / vs O2 / acc. / = float |
|---|---|---|---|
| fx16m0 | 0.087 / - / 3.79x / 76.59% / yes |  |  |

## Best flag set per scenario, K and format

| scenario | K | format | best flag set | median s | vs O2 float | streaming? |
|---|---|---|---|---|---|---|
| wisdm | 3 | double | omp6QB | 0.021 | 25.47x | no (batch) |
| wisdm | 3 | float | omp6QB | 0.011 | 47.35x | no (batch) |
| wisdm | 3 | fx16m0 | omp6QB | 0.024 | 21.56x | no (batch) |
| wisdm | 3 | fx16m1 | omp6EA | 0.063 | 8.30x | yes |
| wisdm | 3 | fx32m0 | omp6PCA | 0.057 | 9.21x | yes |
| wisdm | 3 | fx32m1 | omp6EA | 0.164 | 3.20x | yes |
| wisdm | 5 | double | omp6QB | 0.021 | 29.49x | no (batch) |
| wisdm | 5 | float | omp6QB | 0.011 | 54.65x | no (batch) |
| wisdm | 5 | fx16m0 | omp6BLKEA | 0.033 | 18.87x | yes |
| wisdm | 5 | fx16m1 | omp6 | 0.134 | 4.66x | yes |
| wisdm | 5 | fx32m0 | omp6 | 0.233 | 2.69x | yes |
| wisdm | 5 | fx32m1 | omp6 | 0.253 | 2.47x | yes |
| wisdm | 20 | double | omp6QB | 0.023 | 41.10x | no (batch) |
| wisdm | 20 | float | omp6QB | 0.013 | 71.89x | no (batch) |
| wisdm | 20 | fx16m0 | omp6BLKEA | 0.047 | 20.30x | yes |
| wisdm | 20 | fx16m1 | omp6 | 0.314 | 3.03x | yes |
| wisdm | 20 | fx32m0 | omp6 | 0.413 | 2.30x | yes |
| wisdm | 20 | fx32m1 | omp6 | 0.435 | 2.19x | yes |
| pamap2 | 3 | double | omp6QB | 0.014 | 23.31x | no (batch) |
| pamap2 | 3 | float | omp6QB | 0.007 | 50.36x | no (batch) |
| pamap2 | 3 | fx16m0 | omp6QB | 0.015 | 22.09x | no (batch) |
| pamap2 | 3 | fx16m1 | omp6EA | 0.027 | 12.09x | yes |
| pamap2 | 3 | fx32m0 | omp6PCA | 0.055 | 5.97x | yes |
| pamap2 | 3 | fx32m1 | omp6EA | 0.067 | 4.91x | yes |
| pamap2 | 5 | double | omp6QB | 0.014 | 24.73x | no (batch) |
| pamap2 | 5 | float | omp6QB | 0.007 | 52.19x | no (batch) |
| pamap2 | 5 | fx16m0 | omp6BLKEA | 0.018 | 19.26x | yes |
| pamap2 | 5 | fx16m1 | omp6 | 0.048 | 7.34x | yes |
| pamap2 | 5 | fx32m0 | omp6 | 0.116 | 3.07x | yes |
| pamap2 | 5 | fx32m1 | omp6 | 0.123 | 2.88x | yes |
| pamap2 | 20 | double | omp6QB | 0.014 | 30.70x | no (batch) |
| pamap2 | 20 | float | omp6QB | 0.008 | 56.91x | no (batch) |
| pamap2 | 20 | fx16m0 | omp6BLKEA | 0.023 | 19.39x | yes |
| pamap2 | 20 | fx16m1 | omp6 | 0.097 | 4.56x | yes |
| pamap2 | 20 | fx32m0 | omp6 | 0.164 | 2.70x | yes |
| pamap2 | 20 | fx32m1 | omp6 | 0.172 | 2.58x | yes |
