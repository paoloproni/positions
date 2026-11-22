#!/usr/bin/env python3
"""Builds the Italian sample tree for Positions.

    tools/build_italy_sample.py [--download] [--out DIR]

Sources (the ones recommended in docs/data/sources/names-and-coordinates.md):
  - ISTAT, Elenco dei comuni italiani (CC BY 4.0), the only source of the
    Italian names and national codes: data/sources/istat/Elenco-comuni-italiani.csv
  - Wikidata, property P300 (ISO 3166-2, CC0), the only source of the ISO
    3166-2 code of a region: data/sources/wikidata/p300-AT-IT.csv
    (columns item,code,nuts,istat). A region is joined to its Wikidata item
    through the ISTAT region code (Wikidata P635 = ISTAT "Codice Regione").
    The NUTS code is not used for Italy: Trentino-Alto Adige/Suedtirol spans
    two NUTS 2 units (ITH1 Bolzano, ITH2 Trento), so a NUTS join is ambiguous.

Writes <out>/italy with, for each region of REGIONS:
  - the region;
  - its units with "Tipologia di Unita territoriale sovracomunale" 1
    (provincia) or 2 (provincia autonoma), all of them or only the codes
    listed. Other tipologie (3, citta metropolitana: Bologna) are not a
    provincia and are reported, not written;
  - under each provincia, the comuni flagged "capoluogo", and the comuni in
    EXTRA (Russi, the old sample).

Names. "name" is the ISTAT name of the unit as written ("Denominazione in
italiano" for a comune, the region and unit columns as they are, which ISTAT
writes in both languages for Trentino-Alto Adige/Suedtirol and Bolzano/Bozen);
"language: it". When ISTAT gives a comune a second official name ("Denominazione
altra lingua"), it is written as "name-<lang>:". ISTAT does not say which
language that column is in, so the language comes from SECOND_LANGUAGE, by
provincia; a second name in a provincia not listed there stops the program.

Each node gets a "metadata" file (name, language, name-<lang>, id, type, role,
code, source, postal). The id is the ISO 3166-2 code for a region (first level
below the country) and the ISTAT code below it; the country's id is its ISO
3166-1 code (country-code). The directory 48026 and the /cap link are not
written here: the Dockerfile creates them, as before.
"""
import argparse
import csv
import os
import re
import shutil
import sys
import unicodedata
import urllib.request

ISTAT_URL = "https://www.istat.it/storage/codici-unita-amministrative/Elenco-comuni-italiani.csv"
# region code -> None for every provincia of the region, or the list of codes
REGIONS = {"08": None, "04": ["021"]}
PROVINCIA_TIPOLOGIE = {"1": "provincia", "2": "provincia autonoma"}
EXTRA = ["039016"]   # Russi
# CAP of the sample data, from the /cap link of the repository (no new source)
POSTAL = {"039016": ["48026"]}
# language of "Denominazione altra lingua", by provincia: in the provincia
# autonoma di Bolzano/Bozen the second official name is the German one
SECOND_LANGUAGE = {"021": "de"}
SRC = "ISTAT Elenco-comuni-italiani.csv"


def slug(name):
    s = unicodedata.normalize("NFKD", name.lower())
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = re.sub(r"[^a-z0-9]+", "-", s).strip("-")
    if not s or not s.isascii():
        raise ValueError("no ASCII directory name for %r" % name)
    return s


def iso_by_istat(path):
    """ISTAT region code (Wikidata P635) -> the one IT-nn P300 code."""
    found = {}
    with open(path, encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            if re.fullmatch(r"IT-\d+", row["code"]) and row.get("istat"):
                found.setdefault(row["istat"], set()).add(row["code"])
    return {n: next(iter(c)) for n, c in found.items() if len(c) == 1}


def col(header, start):
    for i, h in enumerate(header):
        if " ".join(h.split()).startswith(start):
            return i
    sys.exit("ISTAT column not found: %s" % start)


def write_meta(path, name, ident, role, code, src, postal=(), other_names=()):
    with open(os.path.join(path, "metadata"), "w", encoding="utf-8") as f:
        if name:
            f.write("name: %s\n" % name)
            f.write("language: it\n")
        for lang, n in other_names:
            f.write("name-%s: %s\n" % (lang, n))
        if ident:
            f.write("id: %s\n" % ident)
        f.write("type: %s\nrole: %s\ncode: %s\n" % (role, role, code))
        f.write("source: %s\n" % src)
        for c in sorted(postal):
            f.write("postal: %s\n" % c)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    data = os.path.join(here, "..", "data")
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(data, "tree"))
    ap.add_argument("--istat", default=os.path.join(data, "sources", "istat", "Elenco-comuni-italiani.csv"))
    ap.add_argument("--p300", default=os.path.join(data, "sources", "wikidata", "p300-AT-IT.csv"))
    ap.add_argument("--download", action="store_true", help="download the ISTAT file first")
    a = ap.parse_args()
    if a.download:
        req = urllib.request.Request(ISTAT_URL, headers={"User-Agent": "positions-build-italy"})
        with urllib.request.urlopen(req, timeout=120) as r, open(a.istat, "wb") as f:
            f.write(r.read())
    with open(a.istat, encoding="latin-1", newline="") as f:
        rows = list(csv.reader(f, delimiter=";"))
    h = rows[0]
    c_reg, c_regname = col(h, "Codice Regione"), col(h, "Denominazione Regione")
    c_uts = col(h, "Codice dell'Unità territoriale sovracomunale")
    c_utsname = col(h, "Denominazione dell'Unità territoriale sovracomunale")
    c_tip = col(h, "Tipologia di Unità territoriale sovracomunale")
    c_com, c_comname = col(h, "Codice Comune formato alfanumerico"), col(h, "Denominazione in italiano")
    c_alt = col(h, "Denominazione altra lingua")
    c_cap = col(h, "Flag Comune capoluogo")
    c_last = max(c_reg, c_regname, c_uts, c_utsname, c_tip, c_com, c_comname, c_alt, c_cap)
    rows = [r for r in rows[1:] if len(r) > c_last]
    iso = iso_by_istat(a.p300)

    root = os.path.join(a.out, "italy")
    if os.path.exists(root):
        shutil.rmtree(root)
    os.makedirs(root)
    with open(os.path.join(root, "country-code"), "w") as f:
        f.write("IT\n")
    with open(os.path.join(root, "metadata"), "w") as f:
        f.write("id: IT\ntype: country\nrole: country\ncode: IT\nsource: country-code\n")
    counts = dict(regione=0, provincia=0, comune=0)
    for region, only in REGIONS.items():
        rrows = [r for r in rows if r[c_reg] == region]
        if not rrows:
            sys.exit("region %s not in the ISTAT file" % region)
        regname = rrows[0][c_regname]
        reg_dir = os.path.join(root, slug(regname))
        os.mkdir(reg_dir)
        reg_iso = iso.get(region)
        if not reg_iso:
            print("no single Wikidata P300 code for ISTAT region %s: %s has no id" % (region, regname),
                  file=sys.stderr)
        write_meta(reg_dir, regname, reg_iso, "regione", region,
                   "%s; id: Wikidata P300 (joined on P635 = %s)" % (SRC, region))
        counts["regione"] += 1
        prov_dir, skipped = {}, set()
        for r in rrows:
            uts = r[c_uts]
            if uts in prov_dir or uts in skipped or (only is not None and uts not in only):
                continue
            if r[c_tip] not in PROVINCIA_TIPOLOGIE:
                print("not written: %s %s, Tipologia %s is not a provincia"
                      % (uts, r[c_utsname], r[c_tip]), file=sys.stderr)
                skipped.add(uts)
                continue
            p = os.path.join(reg_dir, slug(r[c_utsname]))
            os.mkdir(p)
            write_meta(p, r[c_utsname], uts, "provincia", uts,
                       "%s (Tipologia %s, %s)" % (SRC, r[c_tip], PROVINCIA_TIPOLOGIE[r[c_tip]]))
            prov_dir[uts] = p
            counts["provincia"] += 1
        for r in rrows:
            if r[c_cap] != "1" and r[c_com] not in EXTRA:
                continue
            parent = prov_dir.get(r[c_uts])
            if not parent:
                if only is None or r[c_uts] in only:
                    print("not written: comune %s %s, its unit %s is not written"
                          % (r[c_com], r[c_comname], r[c_uts]), file=sys.stderr)
                continue
            other = []
            if r[c_alt].strip():
                lang = SECOND_LANGUAGE.get(r[c_uts])
                if not lang:
                    sys.exit("comune %s %s has a second name %r but the language of the provincia %s "
                             "is not in SECOND_LANGUAGE" % (r[c_com], r[c_comname], r[c_alt], r[c_uts]))
                other.append((lang, r[c_alt].strip()))
            p = os.path.join(parent, slug(r[c_comname]))
            os.mkdir(p)
            write_meta(p, r[c_comname], r[c_com], "comune", r[c_com], SRC,
                       postal=POSTAL.get(r[c_com], ()), other_names=other)
            counts["comune"] += 1
    print("written: %(regione)d regioni, %(provincia)d province, %(comune)d comuni" % counts, file=sys.stderr)


if __name__ == "__main__":
    main()
