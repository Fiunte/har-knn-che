# CP3 data ranges (normalised features and squared distances)

## WISDM: 7383 training x 3163 test points, 43 features

| set | min | max | max abs | values outside [0,1] | features with values outside [0,1] |
|---|---|---|---|---|---|
| training (stored normalised) | 0.0000 | 1.0000 | 1.0000 | 0 of 317469 (0.000%) | 0 |
| test (normalised at run time) | -0.0745 | 1.3601 | 1.3601 | 74 of 136009 (0.054%) | 18 |

Largest |value| 1.3601: the format needs at least 2 integer bit(s) including the sign, i.e. F <= 14 for 16 bits and F <= 30 for 32 bits to represent every value without saturation.
Test |value| quantiles: 99% 0.877, 99.9% 0.964, 99.99% 1.060.
Training values are stored with 3 decimals (resolution 0.001, about 2^-10).

| squared distance | min | median | 99% | max |
|---|---|---|---|---|
| 1st nearest | 0.03447 | 0.166 | 1.058 | 3.012 |
| 3rd nearest | 0.06354 | 0.1956 | 1.32 | 3.067 |
| 20th nearest | 0.09746 | 0.2632 | 1.771 | 3.62 |
| any pair (largest) | | | | 10.2 |

Gap between the 3rd and 4th nearest squared distance: median 0.00609, 36.8% of queries below 2^-8, 2.6% below 2^-12, 0.1% below 2^-16 (small gaps make the 3rd neighbour sensitive to rounding).
Mode 1 (all operations in W bits) only has to represent the distances that matter: the 3rd-nearest distance is <= 3.07 (99%: 1.32), so about 3 integer bits incl. sign keep every K=3 decision; larger distances may saturate harmlessly.

## PAMAP2: 6186 training x 1008 test points, 90 features

| set | min | max | max abs | values outside [0,1] | features with values outside [0,1] |
|---|---|---|---|---|---|
| training (stored normalised) | -0.0000 | 1.0000 | 1.0000 | 0 of 556740 (0.000%) | 0 |
| test (normalised at run time) | -0.4828 | 1.4951 | 1.4951 | 69 of 90720 (0.076%) | 30 |

Largest |value| 1.4951: the format needs at least 2 integer bit(s) including the sign, i.e. F <= 14 for 16 bits and F <= 30 for 32 bits to represent every value without saturation.
Test |value| quantiles: 99% 0.950, 99.9% 0.991, 99.99% 1.161.
Training values are stored with 3 decimals (resolution 0.001, about 2^-10).

| squared distance | min | median | 99% | max |
|---|---|---|---|---|
| 1st nearest | 0.0652 | 1.247 | 2.525 | 5.69 |
| 3rd nearest | 0.07013 | 1.428 | 2.865 | 6.053 |
| 20th nearest | 0.08019 | 1.786 | 3.568 | 6.624 |
| any pair (largest) | | | | 26.58 |

Gap between the 3rd and 4th nearest squared distance: median 0.0256, 16.0% of queries below 2^-8, 1.4% below 2^-12, 0.1% below 2^-16 (small gaps make the 3rd neighbour sensitive to rounding).
Mode 1 (all operations in W bits) only has to represent the distances that matter: the 3rd-nearest distance is <= 6.05 (99%: 2.86), so about 4 integer bits incl. sign keep every K=3 decision; larger distances may saturate harmlessly.

