# Plan: merge the ALT branch into main while the Section-2 benchmark is written in parallel (30 Nov)

## Decision this plan implements
ALT goes into `main` BEFORE the freeze, so the project has ONE tag and every report number (including the ALT table) comes from it.
This replaces the two-tag policy of 28 Nov (`docs/ALT_PLAN.md`, "Commit and tag policy"); its regression gate stays, but it is checked BEFORE the merge instead of before choosing a tag. ALT is off by default (`--heuristic base`), so the default path must not change.

## Lanes (they run at the same time)
| Lane | Work | Touches |
|---|---|---|
| A. ALT merge | gate on branch `alt`, merge into `main` | `include/astar/landmarks.h` (new), `heuristic.h`, `search.h`, `pareto.h`, `src/bench_main.cpp`, `src/bench_pareto.cpp`, `tests/test_astar.cpp`, `tests/test_pareto.cpp`, `tools/alt_experiment.py` (new), docs |
| B. Section-2 benchmark (teammate) | stand-alone list micro-benchmark and the usage-scenario evaluation | new files only, plus ONE block each in `Makefile`, `CMakeLists.txt` and the section text of `README.md`; `ex2/` if the benchmark lives there |
| C. Machines | `tools/experiment.py --stages setup,tests,inspect,smoke` (A.24) on the third machine and the M3 | nothing in the repository |

Why they do not collide: ALT adds no build-file entry (the Makefile uses `include/astar/*.h`, CMake lists targets, `make_submission.py` copies whole trees), and a stand-alone benchmark does not need the heuristic, search or Pareto code.

## File rules (so that the merge has no conflict)
* Lane B does NOT edit: `heuristic.h`, `search.h`, `pareto.h`, `landmarks.h`, `bench_main.cpp`, `bench_pareto.cpp`, `tests/test_astar.cpp`, `tests/test_pareto.cpp`. If the benchmark needs a change in one of them, ask first.
* Lane A does NOT edit: `Makefile`, `CMakeLists.txt`, `ex2/`, `registry.h`, the lists.
* Shared files (`README.md`, `docs/TASKS.md`, `docs/INTERFACES.md`, `docs/COMPLIANCE.md`): each lane edits only its own section; whoever merges second rebases onto `main` and resolves the text by hand. ALT adds only a short "ALT (optional)" paragraph to the README, after the merge.
* Branch from the current `main`; keep commits small and the branch short-lived.

## Steps, lane A
1. **Rebase.** Bring `alt` up to date with `main` (`git fetch`, `git rebase origin/main`; if main moved, re-apply nothing by hand: the zips changes_50 to 55 are already in the branch). Build with `make` and with CMake.
2. **Gate (all must pass on the Ryzen; this is the regression check of 28 Nov):**
   * `make test` (that is `run_tests.sh`) and `make test-tsan` green; `test_astar` ALT stage and `test_pareto` ALT stage green.
   * Default path unchanged: a smoke run of `bench` and `bench_pareto` with the default options, built from `main` and from `alt`, gives the same CSV in every column except the timing and memory columns (`search_ns`, `init_ns`, `peak_rss_kb`, list latency); expansions 23,026 per query on the scalar bins, 230,163 for the sequential vector run. The header and the column count are identical (no ALT columns without `--heuristic alt`).
   * Sequential time of the default path within the run-to-run spread of `main` (about 10-20% on this machine; compare the median of the same configuration run twice on each build).
   * `bench --version` lists the new options; a stale binary is refused as before.
   * `python3 tools/make_submission.py --verify` builds and tests the zip from `alt`.
3. **Merge.** One other member reads the diff (the file list above must be the whole diff apart from docs), then `git merge --no-ff alt` into `main`. No tag yet.
4. **After the merge:** README paragraph, `docs/COMPLIANCE.md` row (ALT is optional spec section 4), `docs/TASKS.md` and the project docs updated; the ALT experiment itself runs with the final runs (see below).
5. **If the gate fails:** fix on `alt` and repeat step 2; if it cannot pass in time, `alt` is NOT merged, the zip comes from `main` and section 2.4 says ALT was not done (cut-off of `ALT_PLAN.md`; because the merge must precede the freeze, the cut-off is the freeze day, not two days before the deadline).

## Steps, lane B (teammate)
1. Branch from `main` now; write the benchmark as new files; add one block to `Makefile` and `CMakeLists.txt`; run `make test` and `./tests/run_tests.sh`.
2. Run it on the Ryzen only for a smoke check; the real runs belong to the final run on all machines (it must therefore have a one-command entry point and a CSV output with `platform`, like the other benchmarks; ask if the `experiment.py` stage is wanted).
3. Merge into `main` when green. If lane A merged first, merge `main` into the branch first and resolve only the shared text files.

## Order and what blocks the freeze
Freeze needs, in any order: lane A merged (or dropped), lane B merged (or the A* scenario chosen, which needs no code), lane C reports green on both machines. Then:
1. Freeze: `main` unchanged, tag `v-final` (name decided by the group) on the merge result.
2. Re-run the gate step "default path" once on the tag (cheap; confirms nothing slipped in after the merge).
3. Final runs on all three machines from the tag, empty results folder, then `tools/alt_experiment.py --platform <id>` on each (about 10-15 minutes) and the Section-2 benchmark.
4. `analyze.py`, `make_report_figures.py`, fill the `\todo` numbers, report text for ALT (section 2.4) and Section 2, `make_submission.py --verify`.

## Risks
* The two lanes both edit the README or `Makefile`: handled by the file rules above.
* A late change in a shared header after the merge invalidates the gate: after the merge, source changes need a reason in writing and a rerun of the default-path check.
* Time: the final runs take hours per machine. Anything that is not merged when the freeze is called is dropped, not squeezed in.
