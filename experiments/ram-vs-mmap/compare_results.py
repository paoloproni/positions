#!/usr/bin/env python3
"""Compares one variant's numbers between two results folders.

usage: compare_results.py NEW_DIR OLD_DIR VARIANT NEWSIZE=OLDSIZE [NEWSIZE=OLDSIZE...]

VARIANT may also be NEWVARIANT=OLDVARIANT, to compare two different variants
(for example mmap=msgpack).

For every pair of sizes and every metric of summarize.py: the old and new
median with min..max over the runs, the change of the median in percent, and
whether the two spreads (min..max) overlap. "separate" means every new run is
outside the range of the old runs, so the change is larger than the run to run
spread. Writes NEW_DIR/comparison.md, ending with the changes ranked by size.
"""
import ast
import csv
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def metric_labels():
    """Reads the MAIN list of summarize.py without running it."""
    tree = ast.parse(open(os.path.join(HERE, "summarize.py")).read())
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == "MAIN":
            out, parent = [], ""
            for k, label, _ in ast.literal_eval(node.value):
                if label.startswith("  "):          # "  of which ..." rows belong to the row above
                    label = parent + ": " + label.strip()
                else:
                    parent = label
                out.append((k, label))
            return out
    raise SystemExit("MAIN not found in summarize.py")


def load(d, variant):
    data = {}
    with open(os.path.join(d, "raw.csv")) as f:
        for row in csv.DictReader(f):
            if row["variant"] == variant:
                data.setdefault((row["size"], row["metric"]), []).append(float(row["value"]))
    return data


def fmt(x):
    if abs(x) >= 1000:
        return "%.0f" % x
    if abs(x) >= 10:
        return "%.1f" % x
    return "%.3g" % x


def cell(vals):
    return "%s [%s..%s]" % (fmt(statistics.median(vals)), fmt(min(vals)), fmt(max(vals)))


def main(new_dir, old_dir, variant, pairs):
    labels = metric_labels()
    nv, ov = variant.split("=") if "=" in variant else (variant, variant)
    new, old = load(new_dir, nv), load(old_dir, ov)
    title = nv if nv == ov else "%s (new) and %s (old)" % (nv, ov)
    out = ["# %s: %s compared with %s" % (title, os.path.basename(os.path.normpath(new_dir)),
                                          os.path.basename(os.path.normpath(old_dir))), "",
           "Each cell: median [min..max] over the runs. Change: new median / old median - 1.",
           "Spread: \"separate\" when the new min..max does not overlap the old min..max,",
           "so the change is larger than the run to run spread; \"overlap\" otherwise.", ""]
    ranked = []
    for pair in pairs:
        ns, os_ = pair.split("=")
        out += ["## %s (new) against %s (old)" % (ns, os_), "",
                "| metric | old | new | change | spread |", "|---|---|---|---|---|"]
        for key, label in labels:
            o, n = old.get((os_, key)), new.get((ns, key))
            if not o or not n:
                continue
            mo, mn = statistics.median(o), statistics.median(n)
            change = (mn / mo - 1) * 100 if mo else float("nan")
            sep = max(n) < min(o) or min(n) > max(o)
            out.append("| %s | %s | %s | %+.1f%% | %s |" % (label, cell(o), cell(n), change,
                                                            "separate" if sep else "overlap"))
            ranked.append((abs(change), change, sep, ns, os_, label))
        out.append("")
    out += ["## Largest changes", "", "Only changes larger than the run to run spread (\"separate\"), largest first.", "",
            "| new | old | metric | change |", "|---|---|---|---|"]
    for _, change, sep, ns, os_, label in sorted(ranked, reverse=True):
        if sep:
            out.append("| %s | %s | %s | %+.1f%% |" % (ns, os_, label, change))
    out.append("")
    with open(os.path.join(new_dir, "comparison.md"), "w") as f:
        f.write("\n".join(out))
    print("\n".join(out))


if len(sys.argv) < 5:
    raise SystemExit(__doc__)
main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
