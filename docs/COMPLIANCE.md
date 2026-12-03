# Compliance with Assignment 2 (v1, 23 Oct 2026) — internal checklist

Status: done = implemented and tested; measured = results exist on the Ryzen/WSL2 machine only; open = not done.
Where a row says "report", the text still has to be written into the PDF. Updated 21 Nov 2026.

| Spec bullet | Where it is covered | Status |
|---|---|---|
| **S1** Sequential A* on a real road network (e.g. HCMC), two arbitrary locations | `include/astar/search.h` (`seq_astar`), snapshot `data/snapshot_hcmc` (195,823 nodes), queries `config/queries.csv` | done, measured |
| **S1** h dynamic and uncertain | `heuristic.h` (noise per node and 15-min bucket, inflation), time-dependent edge cost from `config/profile.csv` (synthetic curve: say so) | done; sensitivity grid in `headline` (noise x inflation) |
| **S1** f a vector function; re-implement the sequential A* | `include/astar/pareto.h` (NAMOA*-style label sets), `bench_pareto` | done; golden fronts for all 57 vector queries in bins 0-4 (3 queries over the oracle's label budget were dropped from the set: stated limit) |
| **S1** Approach to testing correctness | `docs/TESTING.md` (trust ladder: oracle vs brute force, C++ vs Dijkstra, vector front vs reference, golden files with fingerprints, mutation checks, TSan) | done; report section |
| **S2** Implement any two list variants (own or built-in locks) | `CoarseList` (coarse), `FineList` (hand-over-hand) in `openlist.h` / `fine_list.h`; locks from A1 `lock.h` + `std::mutex`. Group's own Section-2 lists plug in through `registry.h` | done: group's fine-grained and optimistic lists in `ex2/` (fixed 26 Nov) and in the A* framework (`FineList`, `OptimisticList`), plus a coarse baseline |
| **S2** Approach to testing the lists | list tests against a set model, concurrent stress, TSan (`tests/test_astar.cpp`) | done: `ex2_list` program (sequential vs std::set, sentinels, concurrent stress, structure check; ASan and TSan clean) and list / search / stress stages for every registered list, incl. concurrent add/remove/contains |
| **S2** Evaluate and compare list performance in a usage scenario of your choice | two scenarios: (1) A* itself (list operation mix and latency per list, `--latency`, `analysis/listops.csv`); (2) the stand-alone random add/remove/contains benchmark of the group (`ex2_list bench`, stage `ex2bench`: read-heavy, write-heavy, high / low contention, thread scaling; 1 warm-up + 10 repetitions, median and quartiles, list structure validated after every run; `results/<id>/ex2/ex2_bench.csv`, table and figure by `make_report_figures.py`) | done once the final run has produced the numbers (report Section 2) |
| **S2** Exponential backoff (mentioned as usable) | `ExponentialBackoff` in the group's optimistic list (`ex2/src/strategies/Optimistic.h`: spin with random exponential delay after a failed validation, one object per operation, released locks first); the A1 lock family has TTAS with pause | done in the ex2 list; not compared against a version without backoff (optional) |
| **S3** Adapt sequential A* and sorted list into parallel A* | duplicate inserts + stale check, CAS-min per-node cost word, `pending_items` termination (`search.h`, `docs/SPEC_2`) | done |
| **S3** Approach to testing parallel A* | same ladder, 1-16 threads, 3 locks, mutation checks, TSan | done |
| **S3** Performance and scalability study of ALL sequential and parallel versions | `tools/experiment.py` stages: heap, sorted list without lock, coarse / fine lists x locks x threads x pinned, distance objective, heuristic sensitivity, vector study, windowed lists | measured on one machine; other two machines open |
| **S3** Quality of outcomes AND execution time as metrics | gap to the golden cost (ppm), share not optimal, expansions; vector: hypervolume ratio, front size, exact points found; time and speedup tables | done (`analysis/quality.csv`, `pareto_quality.csv`) |
| **S3** All shared-memory platforms you possess, at least as many as members (3) | Ryzen 5 6600H / WSL2 done; Apple M3 and the third member's machine (WSL2; native Windows dropped 28 Nov) open | **open, required** |
| **S4** Other optimizations (optional) | incumbent pruning, CSR, largest SCC (done); windowed list + batching (done, labelled a variant); ALT landmarks: implemented on branch `alt` (29 Nov), unmeasured, merged only after the freeze tag (group decisions 21 and 28 Nov); contraction hierarchies: skipped, explain in report | partly done |
| Deliverable: ONE zip = final PDF report + all Python/C++ source, to the website by 5 Dec 2026 | `tools/make_submission.py --report report.pdf --verify` | script ready, report open |
| Report language | The spec does not state one; the group writes the report in Vietnamese (`REPORT_vi.md` is the working draft; `REPORT.md` is the English twin of the internal progress notes) | decided |
| Group of 2-3 | 3 members | - |

## Things the report must say (honesty list)
* Speed profile and its rush-hour curve are invented; 15-min buckets are a judgement call.
* Windowed lists change the specified sorted list (short shared list + per-thread bags); parameters were tuned on the scored queries; report the common preset and the per-platform best.
* Plain lists on the long vector queries are too slow to measure fully; the vector query set omits the 3 queries the oracle could not solve (ids 358, 402, 411).
* Windowed ticket / std::mutex variants were implemented but dropped unmeasured; macOS paths are tested only where the table says so; native Windows is not supported (dropped 28 Nov).
* Thread counts above the physical cores are oversubscribed; FIFO locks collapse there (convoy).
