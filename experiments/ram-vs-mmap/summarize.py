#!/usr/bin/env python3
"""Reads <dir>/raw.csv and writes <dir>/summary.md.

For every metric, variant and size: median over the runs, min..max, and the
coefficient of variation (stdev / mean). The ratio column divides each
variant's median by the baseline's (the first variant in raw.csv)."""
import collections
import csv
import os
import statistics
import sys

MAIN = [
    ("positions_rps", "/positions req/s", "higher"),
    ("positions_p50_ms", "/positions p50 ms", "lower"),
    ("positions_p99_ms", "/positions p99 ms", "lower"),
    ("caps_rps", "/italiancaps req/s", "higher"),
    ("caps_p50_ms", "/italiancaps p50 ms", "lower"),
    ("caps_p99_ms", "/italiancaps p99 ms", "lower"),
    ("tree_rps", "/tree (province) req/s", "higher"),
    ("tree_p50_ms", "/tree (province) p50 ms", "lower"),
    ("tree_p99_ms", "/tree (province) p99 ms", "lower"),
    ("start_ms", "start time ms", "lower"),
    ("update_ms", "update visible after ms", "lower"),
    ("update_prebuilt_ms", "update with a file built elsewhere (copy, rename, restart) ms", "lower"),
    ("file_kb", "data file size kB", "lower"),
    ("build_ms", "data file build time ms (warm cache, server CPUs)", "lower"),
    ("mem_start_cgroup_current_kb", "memory after start kB (cgroup)", "lower"),
    ("mem_load_cgroup_current_kb", "memory after load kB (cgroup)", "lower"),
    ("mem_load_cgroup_anon_kb", "  of which anon kB", "lower"),
    ("mem_load_cgroup_file_kb", "  of which page cache kB", "lower"),
    ("mem_load_cgroup_slab_kb", "  of which kernel slab kB", "lower"),
    ("mem_load_pss_kb", "server processes after load kB (PSS, shared pages once)", "lower"),
    ("mem_update_cgroup_current_kb", "memory after update kB (cgroup)", "lower"),
    ("mem_update_cgroup_anon_kb", "  of which anon kB", "lower"),
    ("mem_update_cgroup_peak_kb", "peak memory kB (cgroup)", "lower"),
    ("mem_reclaim_cgroup_current_kb", "container after cache reclaim kB (cgroup)", "lower"),
    ("mem_reclaim_cgroup_anon_kb", "  of which anon kB", "lower"),
    ("mem_reclaim_cgroup_slab_kb", "  of which kernel slab kB", "lower"),
    ("mem_reclaim_pss_kb", "server processes after reclaim kB (PSS)", "lower"),
]


def fmt(x):
    if abs(x) >= 1000:
        return "%.0f" % x
    if abs(x) >= 10:
        return "%.1f" % x
    return "%.3g" % x


def main(d):
    data = collections.defaultdict(list)
    variants, sizes = [], []
    with open(os.path.join(d, "raw.csv")) as f:
        for row in csv.DictReader(f):
            v, s = row["variant"], row["size"]
            if v not in variants:
                variants.append(v)
            if s not in sizes:
                sizes.append(s)
            data[(s, row["metric"], v)].append(float(row["value"]))
    if not variants:
        print("no measurements in %s/raw.csv" % d)
        return
    base = variants[0]
    out = ["# Results", ""]
    if os.path.exists(os.path.join(d, "env.txt")):
        out += ["```"] + open(os.path.join(d, "env.txt")).read().rstrip().split("\n") + ["```", ""]
    out += ["Each cell: median over the runs, [min..max], cv = stdev/mean.",
            "Ratio: median of the variant / median of %s." % base, ""]
    errors = []
    for size in sizes:
        out += ["## %s" % size, ""]
        head = "| metric | " + " | ".join(variants) + " | " + " | ".join(
            "%s/%s" % (v, base) for v in variants[1:]) + " |"
        out += [head, "|" + "---|" * (1 + 2 * len(variants) - 1)]
        for key, label, _ in MAIN:
            cells, medians = [], {}
            for v in variants:
                vals = data.get((size, key, v))
                if not vals:
                    cells.append("-")
                    continue
                med = statistics.median(vals)
                medians[v] = med
                mean = statistics.mean(vals)
                cv = statistics.stdev(vals) / mean * 100 if len(vals) > 1 and mean else 0.0
                cells.append("%s [%s..%s] cv %.0f%% n=%d" % (fmt(med), fmt(min(vals)), fmt(max(vals)), cv, len(vals)))
            ratios = ["%.2f" % (medians[v] / medians[base]) if v in medians and medians.get(base) else "-"
                      for v in variants[1:]]
            out.append("| %s | %s | %s |" % (label, " | ".join(cells), " | ".join(ratios)))
        out.append("")
        for (s, key, v), vals in data.items():
            if s == size and key.endswith("_errors") and sum(vals) > 0:
                errors.append("%s %s %s: %d" % (size, v, key, sum(vals)))
    contended = sorted("%s %s run %d" % (s, v, i + 1) for (s, k, v), vals in data.items()
                       if k == "contended" for i, x in enumerate(vals) if x)
    out += ["## Runs that overlapped other containers", ""] + (["- " + c for c in contended] or ["none"]) + [""]
    out += ["## Errors during load", ""] + (["- " + e for e in errors] or ["none"]) + [""]
    for size in sizes:
        p = os.path.join(d, "compare-%s.txt" % size)
        if os.path.exists(p):
            out += ["## Byte comparison, %s" % size, "", "```"] + open(p).read().rstrip().split("\n") + ["```", ""]
    with open(os.path.join(d, "summary.md"), "w") as f:
        f.write("\n".join(out))
    print("\n".join(out))


main(sys.argv[1])
