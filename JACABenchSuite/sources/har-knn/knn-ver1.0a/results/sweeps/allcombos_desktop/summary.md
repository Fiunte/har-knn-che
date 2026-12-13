# All-combinations sweep (results/sweeps/allcombos_desktop)

1120 configurations, 11200 executions. Unstable (different classes between executions): 0. Different classes from the original -O2 of the same type: 0.

## pamap2, K=3 (original program at -O2: 0.4287 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.0436 | 9.82x | 76.59% | yes |
| 2 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.0446 | 9.60x | 76.59% | yes |
| 3 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.0457 | 9.38x | 76.59% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.0517 | 8.29x | 76.59% | yes |
| 5 | float | 0 | no sqrt | `-Ofast -march=native -flto` | 0.0528 | 8.12x | 76.59% | yes |
| 6 | float | 0 | sqrt | `-Ofast -march=native -flto` | 0.0544 | 7.88x | 76.59% | yes |
| 7 | float | 1 | sqrtf | `-Ofast -march=native` | 0.0551 | 7.77x | 76.59% | yes |
| 8 | float | 0 | sqrtf | `-Ofast -march=native -flto` | 0.0567 | 7.56x | 76.59% | yes |
| 9 | float | 1 | sqrt | `-Ofast -march=native` | 0.0575 | 7.45x | 76.59% | yes |
| 10 | float | 0 | sqrt | `-Ofast -march=native` | 0.0662 | 6.47x | 76.59% | yes |

## pamap2, K=5 (original program at -O2: 0.4504 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.0653 | 6.90x | 78.57% | yes |
| 2 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.0668 | 6.75x | 78.57% | yes |
| 3 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.0669 | 6.73x | 78.57% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.0777 | 5.79x | 78.57% | yes |
| 5 | float | 1 | sqrt | `-Ofast -march=native` | 0.0803 | 5.61x | 78.57% | yes |
| 6 | float | 1 | sqrtf | `-Ofast -march=native` | 0.0805 | 5.59x | 78.57% | yes |
| 7 | float | 1 | sqrtf | `-Ofast -flto` | 0.1308 | 3.44x | 78.57% | yes |
| 8 | float | 1 | sqrt | `-Ofast -flto` | 0.1311 | 3.44x | 78.57% | yes |
| 9 | float | 1 | no sqrt | `-Ofast -flto` | 0.1323 | 3.41x | 78.57% | yes |
| 10 | float | 1 | no sqrt | `-Ofast` | 0.1359 | 3.31x | 78.57% | yes |

## pamap2, K=20 (original program at -O2: 0.5373 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.1518 | 3.54x | 78.47% | yes |
| 2 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.1538 | 3.49x | 78.47% | yes |
| 3 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.1555 | 3.46x | 78.47% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.1622 | 3.31x | 78.47% | yes |
| 5 | float | 1 | sqrt | `-Ofast -march=native` | 0.1661 | 3.23x | 78.47% | yes |
| 6 | float | 1 | sqrtf | `-Ofast -march=native` | 0.1675 | 3.21x | 78.47% | yes |
| 7 | float | 1 | sqrt | `-Ofast -flto` | 0.2180 | 2.46x | 78.47% | yes |
| 8 | float | 1 | sqrtf | `-Ofast -flto` | 0.2188 | 2.46x | 78.47% | yes |
| 9 | float | 1 | no sqrt | `-Ofast -flto` | 0.2191 | 2.45x | 78.47% | yes |
| 10 | float | 1 | no sqrt | `-Ofast` | 0.2227 | 2.41x | 78.47% | yes |

## wisdm, K=3 (original program at -O2: 0.6851 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.1082 | 6.33x | 74.99% | yes |
| 2 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.1129 | 6.07x | 74.99% | yes |
| 3 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.1135 | 6.04x | 74.99% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.1314 | 5.21x | 74.99% | yes |
| 5 | float | 1 | no sqrt | `-Ofast -flto` | 0.1362 | 5.03x | 74.99% | yes |
| 6 | double | 1 | no sqrt | `-Ofast -march=native -flto` | 0.1471 | 4.66x | 74.99% | yes |
| 7 | float | 1 | sqrt | `-Ofast -march=native` | 0.1471 | 4.66x | 74.99% | yes |
| 8 | float | 1 | sqrtf | `-Ofast -march=native` | 0.1472 | 4.65x | 74.99% | yes |
| 9 | double | 1 | sqrt | `-Ofast -march=native -flto` | 0.1493 | 4.59x | 74.99% | yes |
| 10 | float | 1 | sqrt | `-Ofast -flto` | 0.1500 | 4.57x | 74.99% | yes |

## wisdm, K=5 (original program at -O2: 0.7742 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.1957 | 3.96x | 75.91% | yes |
| 2 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.1994 | 3.88x | 75.91% | yes |
| 3 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.1999 | 3.87x | 75.91% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.2165 | 3.58x | 75.91% | yes |
| 5 | float | 1 | no sqrt | `-Ofast -flto` | 0.2213 | 3.50x | 75.91% | yes |
| 6 | double | 1 | no sqrt | `-Ofast -march=native -flto` | 0.2332 | 3.32x | 75.91% | yes |
| 7 | float | 1 | sqrt | `-Ofast -march=native` | 0.2343 | 3.31x | 75.91% | yes |
| 8 | float | 1 | sqrtf | `-Ofast -march=native` | 0.2345 | 3.30x | 75.91% | yes |
| 9 | double | 1 | sqrt | `-Ofast -march=native -flto` | 0.2362 | 3.28x | 75.91% | yes |
| 10 | float | 1 | sqrtf | `-Ofast -flto` | 0.2488 | 3.11x | 75.91% | yes |

## wisdm, K=20 (original program at -O2: 1.0949 s/pass)

| rank | type | SPEC | sqrt | flags | s/pass (median) | speedup | accuracy | same classes as -O2 of its type |
|---|---|---|---|---|---|---|---|---|
| 1 | float | 1 | no sqrt | `-Ofast -march=native -flto` | 0.5203 | 2.10x | 75.66% | yes |
| 2 | float | 1 | sqrt | `-Ofast -march=native -flto` | 0.5256 | 2.08x | 75.66% | yes |
| 3 | float | 1 | sqrtf | `-Ofast -march=native -flto` | 0.5269 | 2.08x | 75.66% | yes |
| 4 | float | 1 | no sqrt | `-Ofast -march=native` | 0.5435 | 2.01x | 75.66% | yes |
| 5 | float | 1 | no sqrt | `-Ofast -flto` | 0.5488 | 2.00x | 75.66% | yes |
| 6 | float | 1 | sqrt | `-Ofast -march=native` | 0.5599 | 1.96x | 75.66% | yes |
| 7 | float | 1 | sqrtf | `-Ofast -march=native` | 0.5617 | 1.95x | 75.66% | yes |
| 8 | double | 1 | sqrt | `-Ofast -march=native -flto` | 0.5636 | 1.94x | 75.66% | yes |
| 9 | double | 1 | no sqrt | `-Ofast -march=native -flto` | 0.5713 | 1.92x | 75.66% | yes |
| 10 | float | 1 | sqrt | `-Ofast -flto` | 0.5744 | 1.91x | 75.66% | yes |

## Median speedup of each flag set over the -O2 build of the same code variant

| flags | pamap2 | wisdm |
|---|---|---|
| `-Os` | 0.86x | 0.89x |
| `-Os -flto` | 0.88x | 0.90x |
| `-Os -march=native` | 0.88x | 0.90x |
| `-Os -march=native -flto` | 0.89x | 0.91x |
| `-O1` | 0.85x | 0.89x |
| `-O1 -flto` | 0.85x | 0.88x |
| `-O1 -march=native` | 0.82x | 0.86x |
| `-O1 -march=native -flto` | 0.82x | 0.86x |
| `-O2` | 1.00x | 1.00x |
| `-O2 -flto` | 1.02x | 1.04x |
| `-O2 -march=native` | 1.01x | 1.12x |
| `-O2 -march=native -flto` | 1.03x | 1.13x |
| `-O3` | 1.00x | 1.04x |
| `-O3 -flto` | 1.01x | 1.10x |
| `-O3 -march=native` | 1.02x | 1.12x |
| `-O3 -march=native -flto` | 1.05x | 1.20x |
| `-O3 -fno-tree-vectorize` | 0.86x | 0.90x |
| `-O3 -fno-tree-vectorize -flto` | 0.85x | 0.87x |
| `-O3 -fno-tree-vectorize -march=native` | 0.87x | 0.89x |
| `-O3 -fno-tree-vectorize -march=native -flto` | 0.87x | 0.91x |
| `-O3 -fno-inline` | 1.00x | 1.04x |
| `-O3 -fno-inline -flto` | 1.02x | 1.09x |
| `-O3 -fno-inline -march=native` | 1.02x | 1.12x |
| `-O3 -fno-inline -march=native -flto` | 1.06x | 1.21x |
| `-Ofast` | 1.99x | 1.86x |
| `-Ofast -flto` | 2.07x | 1.89x |
| `-Ofast -march=native` | 3.50x | 2.95x |
| `-Ofast -march=native -flto` | 3.33x | 3.37x |
