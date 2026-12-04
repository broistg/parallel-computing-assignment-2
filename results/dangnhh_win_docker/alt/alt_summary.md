# ALT landmark heuristic: dangnhh_win_docker, 14 threads for the parallel rows (scalar preset divisor 4096, batch 8)

Sequential heap with the base heuristic: 959.6 ms per full query set (median of 5 repetitions); every speedup below is relative to it, from this same run.
ALT: 4 landmarks, 4 active per query, static free-flow bound, ALT bound alone.

## 1. Scalar, time objective, exact heuristic

| configuration | total ms | speedup vs base heap | expansions / query | peak MB | ALT build ms | non-optimal / checked |
|---|---|---|---|---|---|---|
| seq_base | 959.6 | 1.00 | 23026 | 80 | - | 0 / 2250 |
| seq_alt4 | 665.4 | 1.44 | 17306 | 80 | 92.4 | 0 / 2250 |
| win_coarse_ttas_T1_base | 1445.8 | 0.66 | 23026 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T1_alt4 | 978.4 | 0.98 | 17330 | 80 | 91.8 | 0 / 2250 |
| win_coarse_ttas_T14_base | 2035.0 | 0.47 | 24130 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T14_alt4 | 1935.8 | 0.50 | 19570 | 79 | 90.9 | 0 / 2250 |
| win_fine_ttas_T1_base | 1725.5 | 0.56 | 23026 | 80 | - | 0 / 2250 |
| win_fine_ttas_T1_alt4 | 1211.5 | 0.79 | 17330 | 80 | 92.0 | 0 / 2250 |
| win_fine_ttas_T14_base | 1646.4 | 0.58 | 24412 | 80 | - | 0 / 2250 |
| win_fine_ttas_T14_alt4 | 1461.8 | 0.66 | 19965 | 80 | 90.8 | 0 / 2250 |

Expansions and sequential time per distance bin (time objective):

| bin | exp/query base | exp/query ALT4 | ms base | ms ALT4 |
|---|---|---|---|---|
| 0 | 2070 | 1325 | 38.1 | 22.3 |
| 1 | 9990 | 6858 | 88.6 | 56.0 |
| 2 | 27461 | 19614 | 122.9 | 80.2 |
| 3 | 58922 | 42669 | 272.6 | 180.2 |
| 4 | 92587 | 74452 | 433.1 | 322.3 |

## 2. Scalar, distance objective (sequential)

| configuration | total ms | expansions / query | non-optimal / checked |
|---|---|---|---|
| seq_base | 444.2 | 10567 | 0 / 2250 |
| seq_alt4 | 219.8 | 6139 | 0 / 2250 |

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
| seq_base | 4567.4 | 1.00 | 230163 | 1.0000 | 171 / 171 | 86 | - |
| seq_alt4 | 1885.5 | 2.42 | 135934 | 1.0000 | 171 / 171 | 86 | 182.8 |
| win_coarse_ttas_T14_base | 3015.7 | 1.51 | 230832 | 1.0000 | 171 / 171 | 100 | - |
| win_coarse_ttas_T14_alt4 | 3327.5 | 1.37 | 141442 | 1.0000 | 171 / 171 | 99 | 181.2 |

## Check

All exact configurations equal the golden costs / fronts.
