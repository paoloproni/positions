#!/usr/bin/env python3
"""Builds the Austrian tree (states, districts, municipalities) for Positions.

    tools/build_austria_tree.py [--download] [--sources DIR] [--out DIR]

Reads two classification files of the Statistik Austria open-data portal
(data.statistik.gv.at, licence CC BY 4.0) and writes <out>/austria with one
directory per place, in the layout of the Italian sample data:

    austria/<state>/<district>/<municipality>

Sources (both semicolon separated, UTF-8, columns code;name;FK;...):
  - states and districts: OGD_f0743_VZ_HIS_GEM_4_C-GRGEMAKT-0.csv
    rows GRBDL-<n> are the states, rows GRBEZAKT-<nnn> the political districts,
    FK of a district is the code of its state;
  - municipalities: OGD_bevstandjbab2002_BevStand_2026_C-GRGEMAKT-0.csv
    rows GRGEMAKT-<nnnnn>, without FK. The first three digits of the
    Gemeindekennziffer are the code of the political district, so the district
    is found from the code; a municipality whose district is not in the
    district file is reported, not guessed.

Vienna is a state (GRBDL-9), a district (GRBEZAKT-900) and a municipality
(GRGEMAKT-90001) at once: it becomes one node, austria/wien, with the three
roles and codes in its metadata file. The Vienna rows 9xx01 of the
municipality file (the Gemeindebezirke) become its children.

Every node directory gets a file named "metadata", one "key: value" per line:
    name: <official name as the source writes it, without the " <code>" tail>
    language: de (the language of "name")
    name-en: <the English name (column en_name) without the " <code>" tail;
             bundeslaender and bezirke only, the municipality file has none>
    label: <the name column exactly as in the source>
    id: <identifier: ISO 3166-2 code for a bundesland (Wikidata P300, joined
        on the NUTS code: Wikidata P605 = the <ATnn> of the source), the
        official code below it; the country's id is AT>
    type: bundesland|bezirk|gemeinde|gemeindebezirk
    role: <type>
    code: <official code, a string: 9, 900, 90001>
    (one "role:"/"code:" pair per role, highest level first; Vienna has three:
    bundesland 9, bezirk 900, gemeinde 90001; "type" is the first role)
    nuts: <NUTS code, states only>
    source: <file name of the source row>
The country directory gets "country-code" (AT), read by positions-build-msgpack,
and a "metadata" file with type country, code AT.

Directory names: lower case ASCII, words joined by hyphens. German letters are
written in their standard ASCII form (ae oe ue ss), other accents are removed,
every other non-alphanumeric run becomes one hyphen.

Rows that cannot be loaded are listed on stderr with the reason, and counted.
The output directory <out>/austria is removed and written again on every run.
"""
import argparse
import csv
import os
import re
import shutil
import sys
import unicodedata
import urllib.request

BASE = "https://data.statistik.gv.at/data/"
FILE_UPPER = "OGD_f0743_VZ_HIS_GEM_4_C-GRGEMAKT-0.csv"
FILE_GEM = "OGD_bevstandjbab2002_BevStand_2026_C-GRGEMAKT-0.csv"

VIENNA_STATE, VIENNA_DISTRICT, VIENNA_MUNI = "9", "900", "90001"

LABEL = re.compile(r"^(.*\S)\s*<([^<>]+)>$")


def slug(name):
    s = name.lower()
    for a, b in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        s = s.replace(a, b)
    s = unicodedata.normalize("NFKD", s)
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = re.sub(r"[^a-z0-9]+", "-", s).strip("-")
    if not s or not s.isascii():
        raise ValueError("no ASCII directory name for %r" % name)
    return s


def read_rows(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        lines = f.read().splitlines()
    if not lines or not lines[0].startswith("code;name;"):
        sys.exit("%s: unexpected header %r" % (path, lines[:1]))
    for n, line in enumerate(lines[1:], start=2):
        yield n, line.split(";")


class Report:
    def __init__(self):
        self.skipped = []

    def skip(self, src, line, row, why):
        self.skipped.append((src, line, ";".join(row[:3]), why))


def parse_label(raw):
    m = LABEL.match(raw)
    if not m:
        return None, None
    return m.group(1), m.group(2)


def load(sources, report):
    states, districts, munis = {}, {}, {}
    for line, row in read_rows(os.path.join(sources, FILE_UPPER)):
        code, raw = row[0], row[1] if len(row) > 1 else ""
        fk = row[2] if len(row) > 2 else ""
        name, tail = parse_label(raw)
        # English name (column en_name), with the same "<code>" tail as the German one
        en_raw = row[3] if len(row) > 3 else ""
        en, en_tail = parse_label(en_raw) if en_raw.strip() else (None, None)
        if en is not None and en_tail != tail:
            en = None   # a tail that differs means the two columns are not the same unit
        kind, _, num = code.partition("-")
        if name is None:
            report.skip(FILE_UPPER, line, row, "name column without <code> tail")
            continue
        if num == "0":
            report.skip(FILE_UPPER, line, row, "'Nicht klassifizierbar': not a place")
            continue
        if kind == "GRBDL":
            states[num] = dict(name=name, label=raw, nuts=tail, src=FILE_UPPER, en=en)
        elif kind == "GRBEZAKT":
            if tail != num:
                report.skip(FILE_UPPER, line, row, "code in name differs from code column")
                continue
            districts[num] = dict(name=name, label=raw, state=fk.partition("-")[2], src=FILE_UPPER, en=en)
        else:
            report.skip(FILE_UPPER, line, row, "unknown code type %s" % kind)
    for line, row in read_rows(os.path.join(sources, FILE_GEM)):
        code, raw = row[0], row[1] if len(row) > 1 else ""
        name, tail = parse_label(raw)
        kind, _, num = code.partition("-")
        if kind != "GRGEMAKT" or not re.fullmatch(r"\d{5}", num):
            report.skip(FILE_GEM, line, row, "not a 5-digit GRGEMAKT code")
            continue
        if name is None or tail != num:
            report.skip(FILE_GEM, line, row, "name column without matching <code> tail")
            continue
        if num in munis:
            report.skip(FILE_GEM, line, row, "code given twice")
            continue
        munis[num] = dict(name=name, label=raw, src=FILE_GEM, line=line, row=row)
    return states, districts, munis


P300 = None   # NUTS -> ISO 3166-2 code, from the Wikidata file


def load_p300(path):
    found = {}
    with open(path, encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            if row["code"].startswith("AT-") and row["nuts"]:
                found.setdefault(row["nuts"], set()).add(row["code"])
    return {n: next(iter(c)) for n, c in found.items() if len(c) == 1}


def write_meta(path, node, roles, nuts=None, src=None):
    ident = roles[0][1]
    if roles[0][0] == "bundesland":
        ident = P300.get(nuts)
        if not ident:
            print("no single Wikidata P300 code for NUTS %s: %s has no id" % (nuts, node["name"]),
                  file=sys.stderr)
        else:
            src = (src or node["src"]) + "; id: Wikidata P300 (joined on NUTS %s)" % nuts
    with open(os.path.join(path, "metadata"), "w", encoding="utf-8") as f:
        f.write("name: %s\n" % node["name"])
        f.write("language: de\n")
        if node.get("en"):
            f.write("name-en: %s\n" % node["en"])
        f.write("label: %s\n" % node["label"])
        if ident:
            f.write("id: %s\n" % ident)
        f.write("type: %s\n" % roles[0][0])
        for role, code in roles:
            f.write("role: %s\n" % role)
            f.write("code: %s\n" % code)
        if nuts:
            f.write("nuts: %s\n" % nuts)
        f.write("source: %s\n" % (src or node["src"]))


def mkdir_child(parent, node, report, what, used):
    s = slug(node["name"])
    if s in used:
        raise SystemExit("directory name %s/%s given twice (%s); stopping, nothing guessed"
                         % (parent, s, what))
    used.add(s)
    path = os.path.join(parent, s)
    os.mkdir(path)
    return path


def build(states, districts, munis, out, report):
    root = os.path.join(out, "austria")
    if os.path.exists(root):
        shutil.rmtree(root)
    os.makedirs(root)
    with open(os.path.join(root, "country-code"), "w") as f:
        f.write("AT\n")
    with open(os.path.join(root, "metadata"), "w") as f:
        f.write("id: AT\ntype: country\nrole: country\ncode: AT\nsource: country-code\n")
    counts = dict(state=0, district=0, municipality=0, vienna_district=0)
    used_top = set()
    state_dir = {}
    for num in sorted(states):
        if num == VIENNA_STATE:
            continue
        state_dir[num] = mkdir_child(root, states[num], report, "state", used_top)
        write_meta(state_dir[num], states[num], [("bundesland", num)], nuts=states[num]["nuts"])
        counts["state"] += 1
    # Vienna: one node, three roles
    vs, vd, vm = states.get(VIENNA_STATE), districts.get(VIENNA_DISTRICT), munis.get(VIENNA_MUNI)
    if not (vs and vd and vm):
        raise SystemExit("Vienna is not complete in the sources (state, district, municipality)")
    vienna = mkdir_child(root, vs, report, "Vienna", used_top)
    write_meta(vienna, vs, [("bundesland", VIENNA_STATE), ("bezirk", VIENNA_DISTRICT),
                            ("gemeinde", VIENNA_MUNI)], nuts=vs["nuts"],
               src="%s (bundesland, bezirk); %s (gemeinde)" % (FILE_UPPER, FILE_GEM))
    district_dir, used_in = {}, {}
    for num in sorted(districts):
        if num == VIENNA_DISTRICT:
            continue
        d = districts[num]
        if d["state"] not in state_dir:
            report.skip(FILE_UPPER, "-", ["GRBEZAKT-" + num, d["label"], "GRBDL-" + d["state"]],
                        "state of the district not in the source")
            continue
        parent = state_dir[d["state"]]
        district_dir[num] = mkdir_child(parent, d, report, "district",
                                        used_in.setdefault(parent, set()))
        write_meta(district_dir[num], d, [("bezirk", num)])
        counts["district"] += 1
    used_in[vienna] = set()
    for num in sorted(munis):
        m = munis[num]
        if num == VIENNA_MUNI:
            continue
        if num[0] == VIENNA_STATE:
            # Gemeindebezirk of Vienna, codes 90101 .. 92301
            p = mkdir_child(vienna, m, report, "Vienna district", used_in[vienna])
            write_meta(p, m, [("gemeindebezirk", num)])
            counts["vienna_district"] += 1
            continue
        dnum = num[:3]
        if dnum not in district_dir:
            report.skip(FILE_GEM, m["line"], m["row"],
                        "district %s (first three digits) not in the district file" % dnum)
            continue
        parent = district_dir[dnum]
        p = mkdir_child(parent, m, report, "municipality", used_in.setdefault(parent, set()))
        write_meta(p, m, [("gemeinde", num)])
        counts["municipality"] += 1
    return counts


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    here = os.path.dirname(os.path.abspath(__file__))
    ap.add_argument("--sources", default=os.path.join(here, "..", "data", "sources", "statistik-austria"))
    ap.add_argument("--out", default=os.path.join(here, "..", "data", "tree"))
    ap.add_argument("--download", action="store_true",
                    help="download the two source files from data.statistik.gv.at first")
    ap.add_argument("--p300", default=os.path.join(here, "..", "data", "sources", "wikidata", "p300-AT-IT.csv"))
    a = ap.parse_args()
    global P300
    P300 = load_p300(a.p300)
    if a.download:
        os.makedirs(a.sources, exist_ok=True)
        for name in (FILE_UPPER, FILE_GEM):
            req = urllib.request.Request(BASE + name, headers={"User-Agent": "positions-build-austria"})
            with urllib.request.urlopen(req, timeout=120) as r:
                data = r.read()
            with open(os.path.join(a.sources, name), "wb") as f:
                f.write(data)
            print("downloaded %s (%d bytes)" % (name, len(data)), file=sys.stderr)
    report = Report()
    states, districts, munis = load(a.sources, report)
    counts = build(states, districts, munis, a.out, report)
    print("written: %(state)d states + Vienna, %(district)d districts, "
          "%(municipality)d municipalities, %(vienna_district)d districts of Vienna" % counts,
          file=sys.stderr)
    print("rows not loaded: %d" % len(report.skipped), file=sys.stderr)
    for src, line, row, why in report.skipped:
        print("  %s line %s [%s]: %s" % (src, line, row, why), file=sys.stderr)


if __name__ == "__main__":
    main()
