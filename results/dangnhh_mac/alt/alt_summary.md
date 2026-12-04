# ALT landmark heuristic: dangnhh_mac, 8 threads for the parallel rows (scalar preset divisor 4096, batch 8)

Sequential heap with the base heuristic: 923.0 ms per full query set (median of 5 repetitions); every speedup below is relative to it, from this same run.
ALT: 4 landmarks, 4 active per query, static free-flow bound, ALT bound alone.

## 1. Scalar, time objective, exact heuristic

| configuration | total ms | speedup vs base heap | expansions / query | peak MB | ALT build ms | non-optimal / checked |
|---|---|---|---|---|---|---|
| seq_base | 923.0 | 1.00 | 23026 | 83 | - | 0 / 2250 |
| seq_alt4 | 575.9 | 1.60 | 17306 | 83 | 88.2 | 0 / 2250 |
| win_coarse_ttas_T1_base | 1557.5 | 0.59 | 23026 | 83 | - | 0 / 2250 |
| win_coarse_ttas_T1_alt4 | 861.4 | 1.07 | 17330 | 83 | 89.5 | 0 / 2250 |
| win_coarse_ttas_T8_base | 2385.5 | 0.39 | 23773 | 83 | - | 0 / 2250 |
| win_coarse_ttas_T8_alt4 | 2100.8 | 0.44 | 18827 | 83 | 88.6 | 0 / 2250 |
| win_fine_ttas_T1_base | 1813.3 | 0.51 | 23026 | 83 | - | 0 / 2250 |
| win_fine_ttas_T1_alt4 | 1057.6 | 0.87 | 17330 | 85 | 91.3 | 0 / 2250 |
| win_fine_ttas_T8_base | 4502.4 | 0.21 | 23528 | 84 | - | 0 / 2250 |
| win_fine_ttas_T8_alt4 | 3621.9 | 0.25 | 18635 | 82 | 100.5 | 0 / 2250 |

Expansions and sequential time per distance bin (time objective):

| bin | exp/query base | exp/query ALT4 | ms base | ms ALT4 |
|---|---|---|---|---|
| 0 | 2070 | 1325 | 36.0 | 18.4 |
| 1 | 9990 | 6858 | 86.8 | 48.6 |
| 2 | 27461 | 19614 | 120.1 | 70.6 |
| 3 | 58922 | 42669 | 261.4 | 157.1 |
| 4 | 92587 | 74452 | 418.2 | 281.5 |

## 2. Scalar, distance objective (sequential)

| configuration | total ms | expansions / query | non-optimal / checked |
|---|---|---|---|
| seq_base | 442.0 | 10567 | 0 / 2250 |
| seq_alt4 | 192.9 | 6139 | 0 / 2250 |

## 3. Heuristic quality (sequential, time objective)

| noise permille | inflation % | heuristic | expansions / query | mean gap ppm | non-optimal share | max gap ppm |
|---|---|---|---|---|---|---|
| 0 | 120 | base | 18469 | 48 | 1.8% | 15262 |
| 0 | 120 | alt4 | 16265 | 3164 | 17.3% | 127359 |
| 0 | 150 | base | 13069 | 2036 | 7.8% | 115257 |
| 0 | 150 | alt4 | 17841 | 15537 | 39.8% | 232317 |
| 250 | 100 | base | 30857 | 243 | 2.9% | 24932 |
| 250 | 100 | alt4 | 32551 | 5290 | 20.9% | 121949 |
| 250 | 120 | base | 26203 | 1851 | 8.7% | 80453 |
| 250 | 120 | alt4 | 29677 | 18406 | 38.2% | 285014 |

## 4. Vector search (Pareto), exact heuristic

| configuration | total ms | speedup vs base seq | expansions / query | hypervolume ratio (mean) | exact-front rows | peak MB | ALT build ms |
|---|---|---|---|---|---|---|---|
| seq_base | 4063.4 | 1.00 | 230163 | 1.0000 | 171 / 171 | 86 | - |
| seq_alt4 | 1627.5 | 2.50 | 135934 | 1.0000 | 171 / 171 | 86 | 173.3 |
| win_coarse_ttas_T8_base | 3604.6 | 1.13 | 230320 | 1.0000 | 171 / 171 | 94 | - |
| win_coarse_ttas_T8_alt4 | 3655.9 | 1.11 | 138965 | 1.0000 | 171 / 171 | 90 | 171.7 |

## Check

All exact configurations equal the golden costs / fronts.
