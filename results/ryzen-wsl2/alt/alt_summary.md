# ALT landmark heuristic: ryzen-wsl2, 6 threads for the parallel rows (scalar preset divisor 4096, batch 8)

Sequential heap with the base heuristic: 1304.9 ms per full query set (median of 5 repetitions); every speedup below is relative to it, from this same run.
ALT: 4 landmarks, 4 active per query, static free-flow bound, ALT bound alone.

## 1. Scalar, time objective, exact heuristic

| configuration | total ms | speedup vs base heap | expansions / query | peak MB | ALT build ms | non-optimal / checked |
|---|---|---|---|---|---|---|
| seq_base | 1304.9 | 1.00 | 23026 | 80 | - | 0 / 2250 |
| seq_alt4 | 878.9 | 1.48 | 17306 | 80 | 107.2 | 0 / 2250 |
| win_coarse_ttas_T1_base | 1866.4 | 0.70 | 23026 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T1_alt4 | 1228.7 | 1.06 | 17330 | 80 | 105.5 | 0 / 2250 |
| win_coarse_ttas_T6_base | 877.1 | 1.49 | 23370 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T6_alt4 | 853.7 | 1.53 | 18276 | 80 | 106.2 | 0 / 2250 |
| win_fine_ttas_T1_base | 2263.8 | 0.58 | 23026 | 80 | - | 0 / 2250 |
| win_fine_ttas_T1_alt4 | 1498.8 | 0.87 | 17330 | 80 | 107.6 | 0 / 2250 |
| win_fine_ttas_T6_base | 989.3 | 1.32 | 23425 | 80 | - | 0 / 2250 |
| win_fine_ttas_T6_alt4 | 856.3 | 1.52 | 18370 | 80 | 108.5 | 0 / 2250 |

Expansions and sequential time per distance bin (time objective):

| bin | exp/query base | exp/query ALT4 | ms base | ms ALT4 |
|---|---|---|---|---|
| 0 | 2070 | 1325 | 51.8 | 32.2 |
| 1 | 9990 | 6858 | 119.2 | 74.9 |
| 2 | 27461 | 19614 | 168.6 | 104.7 |
| 3 | 58922 | 42669 | 369.2 | 239.6 |
| 4 | 92587 | 74452 | 594.5 | 427.6 |

## 2. Scalar, distance objective (sequential)

| configuration | total ms | expansions / query | non-optimal / checked |
|---|---|---|---|
| seq_base | 610.6 | 10567 | 0 / 2250 |
| seq_alt4 | 302.1 | 6139 | 0 / 2250 |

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
| seq_base | 7494.0 | 1.00 | 230163 | 1.0000 | 171 / 171 | 87 | - |
| seq_alt4 | 2827.0 | 2.65 | 135934 | 1.0000 | 171 / 171 | 87 | 269.6 |
| win_coarse_ttas_T6_base | 2584.9 | 2.90 | 230377 | 1.0000 | 171 / 171 | 92 | - |
| win_coarse_ttas_T6_alt4 | 1858.0 | 4.03 | 138241 | 1.0000 | 171 / 171 | 89 | 239.2 |

## Check

All exact configurations equal the golden costs / fronts.
