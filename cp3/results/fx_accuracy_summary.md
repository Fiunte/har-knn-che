# CP3 binary-point sweep: summary

Q*I*.*F*: I = W - F integer bits including the sign. *diff* = test instances whose class differs from the float version.

## WISDM (3163 test instances)

| K | float accuracy | format | F range with 0 diff | best F (fewest diff, then largest F) | accuracy there | diff there | min accuracy over the sweep (F) |
|---|---|---|---|---|---|---|---|
| 3 | 74.99% | fx16_m0 | 13..15 (not contiguous) | Q1.15 | 74.99% | 0 | 70.63% (F=2) |
| 3 | 74.99% | fx16_m1 | none | Q3.13 | 75.09% | 4 | 61.37% (F=2) |
| 3 | 74.99% | fx32_m0 | 13..30 (not contiguous) | Q2.30 | 74.99% | 0 | 70.63% (F=2) |
| 3 | 74.99% | fx32_m1 | 18..29 | Q3.29 | 74.99% | 0 | 61.37% (F=2) |
| 5 | 75.91% | fx16_m0 | 13..15 | Q1.15 | 75.91% | 0 | 72.87% (F=2) |
| 5 | 75.91% | fx16_m1 | none | Q4.12 | 75.94% | 2 | 61.18% (F=2) |
| 5 | 75.91% | fx32_m0 | 13..30 | Q2.30 | 75.91% | 0 | 72.87% (F=2) |
| 5 | 75.91% | fx32_m1 | 14..29 | Q3.29 | 75.91% | 0 | 61.18% (F=2) |
| 20 | 75.66% | fx16_m0 | 13..15 | Q1.15 | 75.66% | 0 | 73.22% (F=2) |
| 20 | 75.66% | fx16_m1 | none | Q3.13 | 75.69% | 1 | 57.07% (F=2) |
| 20 | 75.66% | fx32_m0 | 13..30 | Q2.30 | 75.66% | 0 | 73.22% (F=2) |
| 20 | 75.66% | fx32_m1 | 16..29 | Q3.29 | 75.66% | 0 | 57.07% (F=2) |

## PAMAP2 (1008 test instances)

| K | float accuracy | format | F range with 0 diff | best F (fewest diff, then largest F) | accuracy there | diff there | min accuracy over the sweep (F) |
|---|---|---|---|---|---|---|---|
| 3 | 76.59% | fx16_m0 | 11..14 (not contiguous) | Q2.14 | 76.59% | 0 | 75.20% (F=3) |
| 3 | 76.59% | fx16_m1 | 11..12 | Q4.12 | 76.59% | 0 | 31.35% (F=15) |
| 3 | 76.59% | fx32_m0 | 11..30 (not contiguous) | Q2.30 | 76.59% | 0 | 75.20% (F=3) |
| 3 | 76.59% | fx32_m1 | 11..28 | Q4.28 | 76.59% | 0 | 52.58% (F=2) |
| 5 | 78.57% | fx16_m0 | 11..14 | Q2.14 | 78.57% | 0 | 77.38% (F=3) |
| 5 | 78.57% | fx16_m1 | 12..12 | Q4.12 | 78.57% | 0 | 22.72% (F=15) |
| 5 | 78.57% | fx32_m0 | 11..30 | Q2.30 | 78.57% | 0 | 77.38% (F=3) |
| 5 | 78.57% | fx32_m1 | 12..28 | Q4.28 | 78.57% | 0 | 55.65% (F=2) |
| 20 | 78.47% | fx16_m0 | 10..14 | Q2.14 | 78.47% | 0 | 77.28% (F=3) |
| 20 | 78.47% | fx16_m1 | 12..12 | Q4.12 | 78.47% | 0 | 18.45% (F=15) |
| 20 | 78.47% | fx32_m0 | 10..30 | Q2.30 | 78.47% | 0 | 77.28% (F=3) |
| 20 | 78.47% | fx32_m1 | 12..28 (not contiguous) | Q4.28 | 78.47% | 0 | 55.95% (F=2) |

