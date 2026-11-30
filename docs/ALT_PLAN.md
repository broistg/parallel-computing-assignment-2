# ALT (landmark) heuristic — plan (28 Nov, decisions of the group the same day)

Status (29 Nov): **implemented and tested on the sandbox, on a separate branch (`alt`), not merged** (tests: consistency and admissibility on both objectives, k = 1/4/16, tables independent of the thread count, exact searches equal Dijkstra sequential and parallel including the windowed list, never more expansions than the base heuristic, relaxed mode, vector fronts equal the reference; two mutations of the tables / bound are caught; TSan clean; the default path is byte-identical to the code before ALT on every counter). Not measured on the real graph yet: `tools/alt_experiment.py` (TASKS A.30). Group decision of 21 Nov: ALT starts only after a clean submission candidate exists (tagged commit, tests green, PDF builds). Spec section 4 is optional.

## What ALT gives and why it fits this code
Pick K landmarks L. Precompute exact shortest distances to and from every landmark on the *static* graph. For a node v and target t:
`h_alt(v,t) = max over L of max( d(L,t) - d(L,v), d(v,L) - d(t,L) )`, then `h = max(h_alt, h_great_circle)`.
* Distance objective: `d` = path length (dm), static, so h is admissible and consistent.
* Time objective: `d` = shortest **free-flow** time (ms). The profile multiplier is >= 1000 permille, so free-flow time is a lower bound of the time-dependent cost. h stays admissible and consistent (same argument as the current max-speed bound). The time dependence is NOT used by the bound; that is the price of a cheap, exact precomputation. Say this in the report.
* Noise / inflation (`HeuristicConfig`) are applied on top of `h`, unchanged. Exact mode stays optimal, so every golden file still applies.
* Vector search: `h_time` and `h_dist` each get their own table; `pareto.h` already builds one `Heuristic` per objective.

## Design
1. `include/astar/landmarks.h` (new): `struct Landmarks { K; vector<uint32_t> id; vector<int32_t> to_l[K], from_l[K]; for both objectives }`. Built from the CSR graph by K x 2 x 2 Dijkstras (forward and on the reversed graph; the reverse CSR is built once).
2. Selection: farthest-point heuristic (deterministic: start from the node nearest the centroid, then repeatedly take the node farthest from the chosen set by free-flow time); **K = 16 is the default, K = 8 is measured for comparison** (no wider sweep); integers only, so the result is identical on all platforms. The hash of the tables is printed in the run header.
3. Memory and layout (decided 28 Nov): tables are **node-major** (the K values of a node are contiguous: 2 cache lines per node and direction), int32. K=16, 2 directions: about 25 MB per objective; a scalar run loads only the objective it uses, a vector run both (about 50 MB). Report it next to the memory table.
4. **Per query only the 4 best landmarks are active** (chosen at source and target; still a valid lower bound), so one `h` call costs 8 reads, not 32.
5. Cost and caching (decided 28 Nov): **tables are computed at startup, not stored on disk** (64 Dijkstras, estimated a few seconds per process, outside the timed search; to be measured). No file is added to the snapshot folder. Fallback only if startup exceeds about 10 s or the driver's one-process-per-configuration design costs too much total time: an optional cache OUTSIDE the snapshot, header = graph hash + K + objective, git-ignored.
6. `Heuristic` gets an optional `const Landmarks*`; `operator()` takes the max when present. The call cost must be measured: per-node work is tiny, so it shifts the sequential/parallel balance. Selected by `--heuristic base|alt` and `--landmarks K`; default stays `base`, so the frozen presets and all submitted numbers are untouched.
7. Search driver unchanged otherwise.

## Tests
* Admissibility and consistency: random (v,w) edge samples, `h(v) <= c(v,w) + h(w)` on both objectives, and `h(v) <= golden` for sampled pairs.
* Exact mode: all golden queries (time and distance, bins 0-4) give gap 0 with ALT, sequential and parallel; vector front equals the golden front (HV ratio 1.000).
* Cross-platform determinism of landmark ids and tables (hash printed in the run header).
* Mutation: break the reverse graph (use forward distances twice) and confirm the consistency test fails.

## Experiments (decided 28 Nov: machine 1 first; the other two machines only if time allows, then ALT also goes into the S3 text)
A separate stage `alt` of `tools/experiment.py` (not part of the common full run), so that extending to the other machines is one command.
* Expansions and sequential time, base vs ALT, K in {8,16}, per bin (bin 0 shorter queries gain less).
* Parallel: `win_coarse_ttas` and `win_fine_ttas` at 1/2/6 threads with ALT. Expectation to test: fewer expansions mean less parallel work per query, so speedup over the sequential heap may drop even when absolute time improves; report both against the sequential-with-ALT baseline and the old baseline.
* Interaction with noise / inflation (ALT is the sharper bound, so inflation 120% should now prune less).

## Order and cut-off
1. Clean submission candidate exists (prerequisite). 2. Landmarks + heuristic + tests (about one day). 3. Experiments on machine 1 (about half a day of run time, offloaded to the user). 4. Report paragraph in section 2.4 and one table. **Cut-off: if the tests are not green two days before the deadline, drop it** and replace the open note in section 2.4 by a paragraph saying ALT and CH were not done (CH needs time-dependent edge weights, which is the hard part).
Because ALT is additive and off by default, dropping it costs nothing.

## Commit and tag policy (SUPERSEDED 30 Nov by docs/MERGE_PLAN.md: ALT is merged into main before the freeze, one tag; the regression gate below is checked before the merge)
All report numbers must come from ONE tagged commit, but ALT is written after the freeze. Proposal: ALT lands in a later commit with the default path unchanged; the ALT experiment is run from its own tag (`alt`), and the submitted zip is built from the `alt` tag ONLY IF a regression check shows that the default (no-ALT) behaviour is identical to the main tag (same expansions per query, 23,026 on the scalar bins, `run_tests.sh` and TSan clean, sequential time within the run-to-run spread). The report then says: main numbers from tag X, ALT numbers from tag Y, which differs from X only by default-off ALT code. If the check fails or ALT is dropped, the zip is built from the main tag.

## Decided 28 Nov
K = 16 (plus K = 8 for comparison), 4 active landmarks per query, node-major tables, computed at startup (no file on disk), machine 1 first and the other two machines if time allows (S4 first, S3 if all three run).

## Results of the first run (29 Nov; see TASKS A.30)

Ryzen laptop, WSL2, K = 16 with 4 active landmarks, 5 repetitions, all exact configurations equal the golden costs / fronts. Expansions per query: time objective 23,026 -> 15,751 (K = 8: 15,459), distance 10,567 -> 4,394, vector 230,163 -> 133,593. Time does not follow: scalar time objective, sequential heap 1,315 ms (base) vs 1,280 (K = 8, 1.03x) vs 1,555 (K = 16, 0.85x): the cost per expansion rises from 127 ns to 184 ns (K = 8) and 219 ns (K = 16); per bin, ALT is slower in bins 1-4 although it expands 30% fewer nodes. Distance objective: 606 -> 411 ms (1.47x; 127 -> 208 ns per expansion). Parallel scalar at 6 threads: `win_coarse_ttas` 1.50x -> 1.47x, `win_fine_ttas` 1.33x -> 1.49x (against the base heap of the same run). Vector: sequential 7,316 -> 5,539 ms (1.32x) but `win_coarse_ttas` at 6 threads 2,492 -> 4,107 ms (2.94x -> 1.78x) with 41% fewer expansions: the window preset was tuned for the base heuristic and is not retuned; cause not measured. Quality under inflation: ALT at w = 120 has mean gap 3,881 ppm (48 for base) and 16.2% non-optimal (1.8%); base at w = 150 expands 13,069 nodes at 2,036 ppm, ALT at w = 120 expands 12,486 at 3,881 ppm, so inflating a stronger bound is the worse trade; ALT exact (15,751 expansions, gap 0) beats base at w = 120 (18,469 expansions, 48 ppm). Tables: build 340-370 ms (scalar), 720-790 ms (vector, both objectives), outside the timed search; peak memory vector 87 -> 121 MB.

Candidate fixes for the per-expansion cost (not done; need a decision): 64-byte alignment of the table (a K = 8 row is 64 bytes and straddles two cache lines when the table is only 16-byte aligned), K = 4 (one cache line per node), dropping the great-circle bound (ALT alone is admissible and consistent; saves the trigonometry per call), and retuning the vector window preset with ALT.

## Follow-ups implemented (29 Nov)

**Run 2 (follow-ups, 29 Nov; code in changes_52, branch alt).** The table is now 64-byte aligned (`CacheAlignedAllocator`), `--alt-only` drops the great-circle bound (h = landmark bound alone; admissible and consistent, but not always >= the base bound; the config id gets `|only`), and `tools/alt_experiment.py` takes `--alt-only` (all ALT runs) and `--ks-only 4,8` (extra sequential time-objective rows `t_seq_alt<K>_only`). Command on the Ryzen from the `alt` branch, after rebuilding: `python3 tools/alt_experiment.py --platform ryzen-wsl2 --ks 4,8,16 --ks-only 4,8` (about as long as the first run); K=4 is covered by `--ks`. `test_astar` / `test_pareto` pass in the sandbox (the ALT stage now covers both modes and the alignment).

## Results of run 2 (29 Nov)

**Result of run 2 (29 Nov, ryzen-wsl2, one run; base heap 1,318.6 ms, the first run gave 1,314.7).** Time objective, sequential: K=4 with the great-circle bound 1,212 ms (1.09x, 16,617 expansions), K=8 1,291 (1.02x), K=16 1,571 (0.84x), so the 64-byte alignment changed nothing measurable (K=8 1,280 -> 1,291, K=16 1,555 -> 1,571). `--alt-only`: K=4 885 ms (1.49x, 17,306 expansions, 0 non-optimal), K=8 978 ms (1.35x, 15,782 expansions). Cost per expansion: base 127 ns, K=4 with great-circle about 143 ns, K=4 alone about 114 ns; so the extra cost of the first run came from the great-circle (trigonometry) term evaluated next to the table lookup, not from cache misses; dropping it costs 4% more expansions at K=4 and 2% at K=8. K=4 beats K=8 on time. Not yet measured with `--alt-only`: distance objective, parallel rows, vector rows, quality under inflation (those rows still used the great-circle bound). Vector with the great-circle bound again slower in parallel (win_coarse_ttas T6: base 2,955 ms 2.47x, ALT16 4,280 ms 1.71x, 135,888 expansions); the sequential vector gain this time was 1.17x (7,312 -> 6,267) against 1.32x in run 1, so the run-to-run spread on this machine is about 10-20%.

Next: one run with the ALT bound alone on every block: `python3 tools/alt_experiment.py --platform ryzen-wsl2 --ks 4 --alt-only` (K=4 everywhere; add a second run with `--ks 8` only if the vector or distance rows prefer more landmarks). Then decide whether `--alt-only` becomes the default of the ALT branch.

## Results of run 3 (29 Nov)

**Result of run 3 (29 Nov, ryzen-wsl2, K = 4, ALT bound alone, one run; base heap 1,279.7 ms).** Time objective, sequential: 874.9 ms (1.46x), 17,306 expansions, 0 non-optimal of 2,250; per bin 1.4-1.7x faster (bin 0 51.0 -> 30.8 ms, bin 4 581.9 -> 417.8 ms). Parallel (6 threads, base heap of the same run): win_coarse_ttas 1.47x -> 1.54x, win_fine_ttas 1.42x -> 1.52x; at 1 thread ALT is 1.5x faster than the same list with the base heuristic (1,825 -> 1,236 ms), but at 6 threads the gain shrinks to 5-7% because expansions rise from 17,330 to 18,285 (parallel overhead). Distance objective, sequential: 606.7 -> 303.1 ms (2.00x), 10,567 -> 6,139 expansions. Vector: sequential 7,233 -> 2,730 ms (2.65x, 135,934 expansions), win_coarse_ttas at 6 threads 2,555 -> 1,613 ms (2.83x -> 4.48x against the sequential base), exact fronts 171 / 171, peak memory unchanged (87 / 88 MB), table build 105-111 ms (scalar) and 205-215 ms (vector, both objectives). So the vector slowdown of runs 1-2 came from the great-circle term as well, not from the window preset; no retune is needed for the numbers above. Quality under inflation: ALT alone is worse than the base heuristic: at w = 120 mean gap 3,164 ppm (base 48) with 17.3% non-optimal (1.8%), and at w = 150 or with noise 250 it expands MORE nodes than the base (17,841 vs 13,069 at w = 150) with a larger gap, so inflation and noise should be reported with the base heuristic only; ALT is for exact mode.

## Decision 29 Nov

**Decision 29 Nov (after run 3):** on branch `alt` the ALT bound alone and K = 4 are the defaults (`--heuristic alt`); `--alt-with-base` keeps the great-circle bound (config id suffix `|gc`), `--alt-only` no longer exists, `alt_experiment.py` has `--with-base` instead of `--alt-only` / `--ks-only` and `--ks` defaults to 4. Inflation / noise experiments of the report use the base heuristic only. ALT on more machines and its text in section 2.4 are done after the freeze. Command: `python3 tools/alt_experiment.py --platform <id>` (about 10-15 min).
