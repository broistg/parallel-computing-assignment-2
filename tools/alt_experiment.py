#!/usr/bin/env python3
"""ALT landmark heuristic: one experiment on one machine (docs/ALT_PLAN.md).  Compares the base heuristic (great-circle / top speed)
with ALT (landmarks, free-flow static distances; the landmark bound alone, K = 4 by default) on the sequential and the windowed parallel search.

    python3 tools/alt_experiment.py --platform ryzen-wsl2 --dry-run
    python3 tools/alt_experiment.py --platform ryzen-wsl2                 # about 10-15 minutes on the Ryzen laptop
    python3 tools/alt_experiment.py --platform ryzen-wsl2 --no-vector     # scalar only (shorter)

Blocks (all in one results folder, results/<platform>/alt/, CSVs + alt_summary.md; send alt_summary.md):
  1. scalar time objective: sequential heap, base vs ALT (K from --ks, default 4), and the windowed lists at the scalar preset at 1 and T threads;
  2. scalar distance objective: sequential heap, base vs ALT (K = 16);
  3. heuristic quality: sequential, noise / inflation settings, base vs ALT (K = 16);
  4. vector search (Pareto): sequential and win_coarse_ttas at the vector preset, base vs ALT (K = 16).
Every exact configuration is checked against the golden files; a non-zero gap is flagged in the summary.  Standard library only.
"""
import argparse
import csv
import json
import os
import statistics
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def default_binary(name):
    path = os.path.join(ROOT, "build", name)
    return path


def read_rows(path):
    with open(path) as f:
        return [r for r in csv.DictReader(f) if r["warmup"] != "1"]


def per_rep_total_ms(rows, bin_=None):
    per = {}
    for r in rows:
        if bin_ is not None and r["bin"] != bin_:
            continue
        per[r["rep"]] = per.get(r["rep"], 0) + int(r["search_ns"])
    return statistics.median(per.values()) / 1e6 if per else float("nan")


def queries_per_rep(rows):
    reps = {r["rep"] for r in rows}
    return len(rows) / max(1, len(reps))


def exp_per_query(rows):
    return sum(int(r["expansions"]) for r in rows) / max(1, len(rows))


def gap_stats(rows):
    gaps = [int(r["gap_ppm"]) for r in rows if r.get("gap_ppm", "") != ""]
    return (max(gaps) if gaps else 0, sum(1 for g in gaps if g != 0), len(gaps))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--platform", required=True)
    ap.add_argument("--threads", type=int, default=0, help="parallel thread count (default: physical cores of the platform file)")
    ap.add_argument("--reps", type=int, default=5)
    ap.add_argument("--vector-reps", type=int, default=3)
    ap.add_argument("--ks", default="4", help="landmark counts for block 1 (blocks 2-4 use the largest); e.g. 4,8,16")
    ap.add_argument("--alt-active", type=int, default=4)
    ap.add_argument("--with-base", action="store_true", help="keep the great-circle bound next to the landmark bound (--alt-with-base; the first, slower version)")
    ap.add_argument("--no-vector", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--bench", default=default_binary("bench"))
    ap.add_argument("--bench-pareto", default=default_binary("bench_pareto"))
    ap.add_argument("--snapshot", default=os.path.join(ROOT, "data", "snapshot_hcmc"))
    ap.add_argument("--profile", default=os.path.join(ROOT, "config", "profile.csv"))
    ap.add_argument("--queries", default=os.path.join(ROOT, "config", "queries.csv"))
    ap.add_argument("--golden-time", default=os.path.join(ROOT, "config", "golden_time.csv"))
    ap.add_argument("--golden-dist", default=os.path.join(ROOT, "config", "golden_dist.csv"))
    ap.add_argument("--queries-pareto", default=os.path.join(ROOT, "config", "queries_pareto.csv"))
    ap.add_argument("--golden-pareto", default=os.path.join(ROOT, "config", "golden_pareto.csv"))
    ap.add_argument("--out", default=os.path.join(ROOT, "results"))
    a = ap.parse_args()

    pf = os.path.join(a.out, "platform_%s.json" % a.platform)
    if not os.path.exists(pf):
        sys.exit("missing %s: run tools/inspect_platform.py --name %s first" % (pf, a.platform))
    platform = json.load(open(pf))
    threads = a.threads or platform["physical_cores"]
    ks = [int(x) for x in a.ks.split(",")]
    kmain = max(ks)
    presets = json.load(open(os.path.join(ROOT, "config", "presets.json")))
    sc, ve = presets["scalar"], presets["vector"]
    outdir = os.path.join(a.out, a.platform, "alt")
    os.makedirs(outdir, exist_ok=True)

    def cpus(t):
        return ",".join(str(x) for x in platform["pin_order_physical_first"][:t])

    def window_args(preset):
        args = ["--window-div", str(preset["window_div"]), "--batch", str(preset["batch"]), "--window-slack", str(preset["slack"])]
        if preset.get("skip_empty"):
            args.append("--window-skip-empty")
        return args

    scalar_base = [a.bench, "--snapshot", a.snapshot, "--profile", a.profile, "--queries", a.queries, "--reps", str(a.reps), "--platform", a.platform]
    vector_base = [a.bench_pareto, "--snapshot", a.snapshot, "--profile", a.profile, "--queries", a.queries_pareto, "--golden", a.golden_pareto,
                   "--reps", str(a.vector_reps), "--platform", a.platform]

    def alt(k):
        return ["--heuristic", "alt", "--landmarks", str(k), "--alt-active", str(a.alt_active)] + (["--alt-with-base"] if a.with_base else []) if k else []

    jobs = []  # (name, command-without-out)

    def scalar(name, obj, k, extra, rho=0, w=100):
        golden = a.golden_time if obj == "time" else a.golden_dist
        jobs.append((name, scalar_base + ["--golden", golden, "--obj", obj, "--rho", str(rho), "--w", str(w)] + alt(k) + extra))

    # block 1: time objective
    scalar("t_seq_base", "time", 0, ["--algo", "seq"])
    for k in ks:
        scalar("t_seq_alt%d" % k, "time", k, ["--algo", "seq"])
    for lst in ("win_coarse_ttas", "win_fine_ttas"):
        for t in sorted({1, threads}):
            par = ["--algo", "par", "--threads", str(t), "--list", lst, "--cpus", cpus(t)] + window_args(sc)
            scalar("t_%s_T%d_base" % (lst, t), "time", 0, par)
            scalar("t_%s_T%d_alt%d" % (lst, t, kmain), "time", kmain, par)
    # block 2: distance objective
    scalar("d_seq_base", "dist", 0, ["--algo", "seq"])
    scalar("d_seq_alt%d" % kmain, "dist", kmain, ["--algo", "seq"])
    # block 3: heuristic quality
    quality = [(0, 120), (0, 150), (250, 100), (250, 120)]
    for rho, w in quality:
        scalar("q_seq_rho%d_w%d_base" % (rho, w), "time", 0, ["--algo", "seq"], rho, w)
        scalar("q_seq_rho%d_w%d_alt%d" % (rho, w, kmain), "time", kmain, ["--algo", "seq"], rho, w)
    # block 4: vector search
    if not a.no_vector:
        for k in (0, kmain):
            tag = "base" if not k else "alt%d" % k
            jobs.append(("v_seq_" + tag, vector_base + ["--algo", "seq"] + alt(k)))
            par = ["--algo", "par", "--threads", str(threads), "--list", "win_coarse_ttas", "--cpus", cpus(threads)] + window_args(ve)
            jobs.append(("v_win_coarse_ttas_T%d_%s" % (threads, tag), vector_base + par + alt(k)))

    for name, cmd in jobs:
        path = os.path.join(outdir, name + ".csv")
        if os.path.exists(path) and not a.dry_run:
            os.remove(path)
        full = cmd + ["--out", path]
        print("\n>>> %s\n    %s" % (name, " ".join(full)), flush=True)
        if a.dry_run:
            continue
        if subprocess.call(full, cwd=ROOT) != 0:
            sys.exit("run %s failed" % name)
    if a.dry_run:
        return

    def rows_of(name):
        return read_rows(os.path.join(outdir, name + ".csv"))

    t_base = per_rep_total_ms(rows_of("t_seq_base"))
    lines = ["# ALT landmark heuristic: %s, %d threads for the parallel rows (scalar preset divisor %s, batch %s)" % (a.platform, threads, sc["window_div"], sc["batch"]), "",
             "Sequential heap with the base heuristic: %.1f ms per full query set (median of %d repetitions); every speedup below is relative to it, from this same run." % (t_base, a.reps),
             "ALT: %d landmarks, %d active per query, static free-flow bound, %s." % (kmain, a.alt_active, "max with the great-circle bound" if a.with_base else "ALT bound alone"), ""]
    problems = []

    def info(name):
        rows = rows_of(name)
        ms = per_rep_total_ms(rows)
        gmax, gbad, gn = gap_stats(rows)
        build = rows[0].get("alt_build_ms", "") if rows else ""
        peak = max(int(r["peak_rss_kb"]) for r in rows) / 1024.0 if rows else float("nan")
        return rows, ms, gmax, gbad, gn, build, peak

    lines += ["## 1. Scalar, time objective, exact heuristic", "",
              "| configuration | total ms | speedup vs base heap | expansions / query | peak MB | ALT build ms | non-optimal / checked |", "|---|---|---|---|---|---|---|"]
    names = ["t_seq_base"] + ["t_seq_alt%d" % k for k in ks]
    for lst in ("win_coarse_ttas", "win_fine_ttas"):
        for t in sorted({1, threads}):
            names += ["t_%s_T%d_base" % (lst, t), "t_%s_T%d_alt%d" % (lst, t, kmain)]
    for name in names:
        rows, ms, gmax, gbad, gn, build, peak = info(name)
        if gbad:
            problems.append("%s: %d of %d rows differ from the golden cost (max %d ppm)" % (name, gbad, gn, gmax))
        lines.append("| %s | %.1f | %.2f | %.0f | %.0f | %s | %d / %d |" % (name[2:], ms, t_base / ms, exp_per_query(rows), peak, build or "-", gbad, gn))
    lines += ["", "Expansions and sequential time per distance bin (time objective):", "", "| bin | exp/query base | exp/query ALT%d | ms base | ms ALT%d |" % (kmain, kmain), "|---|---|---|---|---|"]
    rb, ra = rows_of("t_seq_base"), rows_of("t_seq_alt%d" % kmain)
    for b in sorted({r["bin"] for r in rb}, key=int):
        sb = [r for r in rb if r["bin"] == b]
        sa = [r for r in ra if r["bin"] == b]
        lines.append("| %s | %.0f | %.0f | %.1f | %.1f |" % (b, exp_per_query(sb), exp_per_query(sa), per_rep_total_ms(rb, b), per_rep_total_ms(ra, b)))

    lines += ["", "## 2. Scalar, distance objective (sequential)", "", "| configuration | total ms | expansions / query | non-optimal / checked |", "|---|---|---|---|"]
    for name in ("d_seq_base", "d_seq_alt%d" % kmain):
        rows, ms, gmax, gbad, gn, _, _ = info(name)
        if gbad:
            problems.append("%s: %d of %d rows differ from the golden cost" % (name, gbad, gn))
        lines.append("| %s | %.1f | %.0f | %d / %d |" % (name[2:], ms, exp_per_query(rows), gbad, gn))

    lines += ["", "## 3. Heuristic quality (sequential, time objective)", "",
              "| noise permille | inflation % | heuristic | expansions / query | mean gap ppm | non-optimal share | max gap ppm |", "|---|---|---|---|---|---|---|"]
    for rho, w in quality:
        for tag in ("base", "alt%d" % kmain):
            rows = rows_of("q_seq_rho%d_w%d_%s" % (rho, w, tag))
            gaps = [int(r["gap_ppm"]) for r in rows if r.get("gap_ppm", "") != ""]
            lines.append("| %d | %d | %s | %.0f | %.0f | %.1f%% | %d |" % (rho, w, tag, exp_per_query(rows), statistics.mean(gaps) if gaps else 0,
                                                                         100.0 * sum(1 for g in gaps if g) / max(1, len(gaps)), max(gaps) if gaps else 0))

    if not a.no_vector:
        lines += ["", "## 4. Vector search (Pareto), exact heuristic", "",
                  "| configuration | total ms | speedup vs base seq | expansions / query | hypervolume ratio (mean) | exact-front rows | peak MB | ALT build ms |", "|---|---|---|---|---|---|---|---|"]
        v_base = per_rep_total_ms(rows_of("v_seq_base"))
        for name in ("v_seq_base", "v_seq_alt%d" % kmain, "v_win_coarse_ttas_T%d_base" % threads, "v_win_coarse_ttas_T%d_alt%d" % (threads, kmain)):
            rows = rows_of(name)
            ms = per_rep_total_ms(rows)
            hv = [int(r["hv_ratio_ppm"]) for r in rows if r.get("hv_ratio_ppm", "") not in ("", "-1")]
            bad = sum(1 for h in hv if h < 1000000)
            if bad:
                problems.append("%s: %d of %d rows below hypervolume ratio 1.000 with an exact heuristic" % (name, bad, len(hv)))
            peak = max(int(r["peak_rss_kb"]) for r in rows) / 1024.0
            lines.append("| %s | %.1f | %.2f | %.0f | %.4f | %d / %d | %.0f | %s |" % (name[2:], ms, v_base / ms, exp_per_query(rows),
                         (statistics.mean(hv) / 1e6) if hv else float("nan"), len(hv) - bad, len(hv), peak, rows[0].get("alt_build_ms", "") or "-"))
    lines += ["", "## Check", ""]
    lines += ["- " + p for p in problems] if problems else ["All exact configurations equal the golden costs / fronts."]
    path = os.path.join(outdir, "alt_summary.md")
    open(path, "w").write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print("\nwritten:", path)
    if problems:
        sys.exit(2)


if __name__ == "__main__":
    main()
