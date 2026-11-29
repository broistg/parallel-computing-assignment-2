# ALT landmark heuristic: ryzen-wsl2, 6 threads for the parallel rows (scalar preset divisor 4096, batch 8)

Sequential heap with the base heuristic: 1279.7 ms per full query set (median of 5 repetitions); every speedup below is relative to it, from this same run.
ALT: 4 landmarks, 4 active per query, static free-flow bound, ALT bound alone.

## 1. Scalar, time objective, exact heuristic

| configuration | total ms | speedup vs base heap | expansions / query | peak MB | ALT build ms | non-optimal / checked |
|---|---|---|---|---|---|---|
| seq_base | 1279.7 | 1.00 | 23026 | 80 | - | 0 / 2250 |
| seq_alt4 | 874.9 | 1.46 | 17306 | 80 | 111.0 | 0 / 2250 |
| win_coarse_ttas_T1_base | 1824.6 | 0.70 | 23026 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T1_alt4 | 1235.5 | 1.04 | 17330 | 80 | 104.3 | 0 / 2250 |
| win_coarse_ttas_T6_base | 869.8 | 1.47 | 23378 | 80 | - | 0 / 2250 |
| win_coarse_ttas_T6_alt4 | 828.4 | 1.54 | 18285 | 80 | 109.3 | 0 / 2250 |
| win_fine_ttas_T1_base | 2188.2 | 0.58 | 23026 | 80 | - | 0 / 2250 |
| win_fine_ttas_T1_alt4 | 1517.8 | 0.84 | 17330 | 80 | 107.9 | 0 / 2250 |
| win_fine_ttas_T6_base | 900.8 | 1.42 | 23425 | 80 | - | 0 / 2250 |
| win_fine_ttas_T6_alt4 | 840.4 | 1.52 | 18330 | 80 | 107.4 | 0 / 2250 |

Expansions and sequential time per distance bin (time objective):

| bin | exp/query base | exp/query ALT4 | ms base | ms ALT4 |
|---|---|---|---|---|
| 0 | 2070 | 1325 | 51.0 | 30.8 |
| 1 | 9990 | 6858 | 117.2 | 74.5 |
| 2 | 27461 | 19614 | 162.7 | 104.5 |
| 3 | 58922 | 42669 | 357.7 | 238.7 |
| 4 | 92587 | 74452 | 581.9 | 417.8 |

## 2. Scalar, distance objective (sequential)

| configuration | total ms | expansions / query | non-optimal / checked |
|---|---|---|---|
| seq_base | 606.7 | 10567 | 0 / 2250 |
| seq_alt4 | 303.1 | 6139 | 0 / 2250 |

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
| seq_base | 7233.5 | 1.00 | 230163 | 1.0000 | 171 / 171 | 87 | - |
| seq_alt4 | 2730.4 | 2.65 | 135934 | 1.0000 | 171 / 171 | 87 | 214.9 |
| win_coarse_ttas_T6_base | 2555.4 | 2.83 | 230348 | 1.0000 | 171 / 171 | 92 | - |
| win_coarse_ttas_T6_alt4 | 1613.2 | 4.48 | 138290 | 1.0000 | 171 / 171 | 88 | 205.3 |

## Check

All exact configurations equal the golden costs / fronts.
