#!/usr/bin/env python3
"""Loads the Austrian postal codes of all the states into the tree.

    tools/build_austria_postal.py [--download] [--states all|07,09,...]

Every row of the source is either loaded or counted with its reason: the
program stops if loaded + not linked is not the number of rows of the file.

Source: GeoNames postal codes for Austria, https://download.geonames.org/export/zip/AT.zip
(CC BY 4.0), kept in data/sources/geonames/AT.zip. Tab separated, one row per
(postal code, place) pair; the columns used here are
  2 postal code, 4 state, 5 state code, 7 district code, 8 municipality name,
  9 municipality code.

It adds "postal: <code>" lines to the metadata file of the place the row names,
and removes the postal lines it wrote before, so it can be run again after
tools/build_austria_tree.py. Run order: build_austria_tree.py, then this.

Linking a row to a place:
  - Tirol (state 07): column 9 is the Gemeindekennziffer, the code of a
    gemeinde of the tree; the row goes to that node.
  - Wien (state 09): column 9 is the Gemeindebezirk number (901 .. 923), not a
    Gemeindekennziffer, so the row is linked by the name in column 8,
    "Gemeindebezirk <name>": the one child of wien whose name ends with that
    name, compared after the same lower-case ASCII folding as the directory
    names. The program checks that this join agrees with the numeric rule
    9NN01 for every row, and stops if it does not.
  - A row without a municipality code and name cannot be linked to a place: it
    is counted and printed, never dropped silently.

It prints how many rows it read and loaded, the rows it could not link with
the reason, how many codes cover more than one municipality and how many
municipalities have more than one code.
"""
import argparse
import collections
import io
import os
import re
import sys
import unicodedata
import urllib.request
import zipfile

URL = "https://download.geonames.org/export/zip/AT.zip"


def fold(name):
    s = name.lower()
    for a, b in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        s = s.replace(a, b)
    s = unicodedata.normalize("NFKD", s)
    s = "".join(c for c in s if not unicodedata.combining(c))
    return re.sub(r"[^a-z0-9]+", "-", s).strip("-")


def read_metadata(path):
    meta, roles = {}, []
    for line in open(path, encoding="utf-8"):
        k, _, v = line.partition(":")
        k, v = k.strip(), v.strip()
        if k == "role":
            roles.append([v, None])
        elif k == "code" and roles and roles[-1][1] is None:
            roles[-1][1] = v
        else:
            meta.setdefault(k, v)
    meta["roles"] = roles
    return meta


def write_postal(path, codes):
    """Rewrites the metadata file with the given postal lines, after source."""
    lines = [l for l in open(path, encoding="utf-8").read().splitlines()
             if not l.startswith("postal:")]
    lines += ["postal: %s" % c for c in sorted(codes)]
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    data = os.path.join(here, "..", "data")
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--tree", default=os.path.join(data, "tree", "austria"))
    ap.add_argument("--zip", default=os.path.join(data, "sources", "geonames", "AT.zip"))
    ap.add_argument("--states", default="all", help="GeoNames state codes to load, or all")
    ap.add_argument("--download", action="store_true")
    a = ap.parse_args()
    states = None if a.states == "all" else a.states.split(",")
    if a.download:
        os.makedirs(os.path.dirname(a.zip), exist_ok=True)
        req = urllib.request.Request(URL, headers={"User-Agent": "positions-build-postal"})
        with urllib.request.urlopen(req, timeout=180) as r, open(a.zip, "wb") as f:
            f.write(r.read())

    # the tree: a gemeinde code -> its directory, and the children of wien
    by_code, wien_children, meta_files = {}, {}, []
    for d, _, fs in os.walk(a.tree):
        if "metadata" not in fs:
            continue
        path = os.path.join(d, "metadata")
        meta_files.append(path)
        m = read_metadata(path)
        for role, code in m["roles"]:
            if role in ("gemeinde", "gemeindebezirk"):
                by_code[code] = path
        if os.path.basename(os.path.dirname(d)) == "wien" and m.get("name"):
            # "Wien 1.,Innere Stadt" -> the district name after the comma
            short = fold(m["name"].split(",", 1)[-1])
            if short in wien_children:
                sys.exit("two districts of Wien fold to %s" % short)
            wien_children[short] = (path, m["roles"][0][1])

    with zipfile.ZipFile(a.zip) as z:
        text = io.TextIOWrapper(z.open("AT.txt"), encoding="utf-8")
        lines = [l.rstrip("\r\n") for l in text]
    rows = [l.split("\t") for l in lines if l.strip()]
    blank_lines = len(lines) - len(rows)
    read = loaded = 0
    not_linked = collections.Counter()
    examples = {}
    codes_of = collections.defaultdict(set)    # metadata path -> codes
    places_of = collections.defaultdict(set)   # code -> metadata paths
    for r in rows:
        read += 1
        if len(r) < 10:
            why = "row with %d columns, 10 or more expected" % len(r)
            not_linked[why] += 1
            examples.setdefault(why, "\t".join(r)[:40])
            continue
        if states is not None and r[4] not in states:
            why = "state %s not selected with --states" % r[4]
            not_linked[why] += 1
            examples.setdefault(why, "%s %s" % (r[1], r[2]))
            continue
        code, admin3name, admin3code = r[1], r[7], r[8]
        target = None
        if r[4] == "09":
            key = fold(admin3name.replace("Gemeindebezirk", "", 1)) if admin3name else ""
            hit = wien_children.get(key)
            if hit:
                target = hit[0]
                if admin3code and hit[1] != admin3code + "01":
                    sys.exit("Wien: name join %s gives %s, the numeric rule gives %s01"
                             % (admin3name, hit[1], admin3code))
        elif admin3code in by_code:
            target = by_code[admin3code]
        if not target:
            why = ("no municipality in the row (columns 8 and 9 empty)"
                   if not admin3code and not admin3name else
                   "Gemeindekennziffer %s (%s) not in the 2026 Gebietsstand of the tree"
                   % (admin3code, admin3name))
            not_linked[why] += 1
            examples.setdefault(why, "%s %s" % (code, r[2]))
            continue
        loaded += 1
        codes_of[target].add(code)
        places_of[code].add(target)

    for path in meta_files:
        write_postal(path, codes_of.get(path, set()))
    multi_code = sum(1 for c, p in places_of.items() if len(p) > 1)
    multi_place = sum(1 for p, c in codes_of.items() if len(c) > 1)
    total_not = sum(not_linked.values())
    if loaded + total_not != len(rows):
        sys.exit("internal error: %d loaded + %d not linked != %d rows" % (loaded, total_not, len(rows)))
    print("rows of the source: %d (states %s; %d blank lines ignored): %d loaded, %d not linked"
          % (len(rows), a.states, blank_lines, loaded, total_not), file=sys.stderr)
    for why, n in not_linked.most_common():
        print("  not linked, %d rows: %s (for example %s)" % (n, why, examples[why]), file=sys.stderr)
    print("distinct codes: %d; places with a code: %d" % (len(places_of), len(codes_of)), file=sys.stderr)
    print("codes covering more than one municipality: %d" % multi_code, file=sys.stderr)
    print("municipalities with more than one code: %d" % multi_place, file=sys.stderr)
    if codes_of:
        top_place = max(codes_of.items(), key=lambda kv: (len(kv[1]), kv[0]))
        top_code = max(places_of.items(), key=lambda kv: (len(kv[1]), kv[0]))
        print("most codes of one place: %d (%s)" % (len(top_place[1]), os.path.dirname(top_place[0])),
              file=sys.stderr)
        print("most places of one code: %d (%s)" % (len(top_code[1]), top_code[0]), file=sys.stderr)
    print("place-code pairs: %d" % sum(len(c) for c in codes_of.values()), file=sys.stderr)


if __name__ == "__main__":
    main()
