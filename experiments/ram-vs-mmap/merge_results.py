#!/usr/bin/env python3
"""Carries the measurements of some variants over from an earlier results folder.

usage: merge_results.py <new_dir> <old_dir> <variant> [<variant>...] [--keep-new <prefix>]

Rewrites <new_dir>/raw.csv so that the rows of the given variants come from
<old_dir>/raw.csv. Rows of those variants in <new_dir> are dropped, except the
metrics that start with <prefix> when --keep-new is given (used once to keep
the new mem_reclaim_* numbers of a variant whose other numbers were carried).
The carried variants come first, in the order given, so the first one is the
baseline of the summary. Appends a note to env.txt and regenerates summary.md.

Examples:
  merge_results.py results/NEW results/OLD disk --keep-new mem_reclaim_
  merge_results.py results/NEW results/OLD disk ram
"""
import os
import subprocess
import sys


def rows(path):
    with open(path) as f:
        header = f.readline()
        return header, [l for l in f if l.strip()]


def main(argv):
    keep_new = None
    if "--keep-new" in argv:
        i = argv.index("--keep-new")
        keep_new = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    new_dir, old_dir, variants = argv[0], argv[1], argv[2:]
    new_raw = os.path.join(new_dir, "raw.csv")
    header, new_rows = rows(new_raw)
    _, old_rows = rows(os.path.join(old_dir, "raw.csv"))
    var = lambda l: l.split(",")[1]
    metric = lambda l: l.split(",")[4]
    out = []
    for v in variants:
        out += [l for l in old_rows if var(l) == v]
        if keep_new:
            out += [l for l in new_rows if var(l) == v and metric(l).startswith(keep_new)]
    out += [l for l in new_rows if var(l) not in variants]
    with open(new_raw, "w") as f:
        f.write(header)
        f.writelines(out)
    with open(os.path.join(new_dir, "env.txt"), "a") as f:
        what = "except %s* " % keep_new if keep_new else ""
        f.write("note: all %s numbers %sare carried over from %s\n"
                % (" and ".join(variants), what, os.path.basename(os.path.normpath(old_dir))))
    subprocess.run([sys.executable, "-I", os.path.join(os.path.dirname(os.path.abspath(__file__)),
                    "summarize.py"), new_dir], check=True)


main(sys.argv[1:])
