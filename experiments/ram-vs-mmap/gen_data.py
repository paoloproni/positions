#!/usr/bin/env python3
"""Generates synthetic benchmark data. NEVER used by the real service.

Layout for each size:
  <out>/<size>/tree/<country>/<region>/<province>/<municipality>/<code>/
  <out>/<size>/cap/<code> -> <out>/<size>/tree/<country>/<region>/<province>/<municipality>
  <out>/<size>/urls/{positions,caps,tree,compare}.txt
  <out>/<size>/update.env

Each synthetic country has the shape of Italy: 20 regions, 107 provinces,
8000 municipalities and 9500 postal codes. "small" has 1 country, "large" has 10.
Everything is deterministic for a given seed.
"""
import argparse
import os
import random
import urllib.parse

REGIONS = 20
PROVINCES = 107
MUNICIPALITIES = 8000
EXTRA_CODES = 1500  # municipalities with a second postal code
SYLLABLES = ["ba", "ca", "da", "fa", "ga", "la", "ma", "na", "pa", "ra", "sa", "ta", "va",
             "be", "ce", "de", "fe", "le", "me", "ne", "pe", "re", "se", "te", "ve",
             "bi", "ci", "di", "fi", "li", "mi", "ni", "pi", "ri", "si", "ti", "vi",
             "bo", "co", "do", "fo", "lo", "mo", "no", "po", "ro", "so", "to", "vo",
             "bru", "cra", "gli", "gno", "spa", "stra", "tre", "zza"]
ACCENTS = {"a": "à", "e": "è", "i": "ì", "o": "ò", "u": "ù"}


def make_name(rng, used):
    while True:
        n = "".join(rng.choice(SYLLABLES) for _ in range(rng.randint(2, 5)))
        r = rng.random()
        if r < 0.03 and n[-1] in ACCENTS:          # UTF-8, e.g. forli -> forl<i grave>
            n = n[:-1] + ACCENTS[n[-1]]
        elif r < 0.05:                              # apostrophe, e.g. sant'agata
            n = "sant'" + n
        elif r < 0.15:                              # compound name
            n = n + "-" + "".join(rng.choice(SYLLABLES) for _ in range(rng.randint(2, 3)))
        if n not in used:
            used.add(n)
            return n


def split(rng, total, parts):
    """Splits total into parts uneven positive integers."""
    weights = [rng.uniform(0.3, 3.0) for _ in range(parts)]
    s = sum(weights)
    counts = [max(1, int(total * w / s)) for w in weights]
    counts[-1] += total - sum(counts)
    return counts


def generate(out, size, countries, seed):
    rng = random.Random(seed)
    base = os.path.join(out, size)
    tree = os.path.join(base, "tree")
    cap = os.path.join(base, "cap")
    urls = os.path.join(base, "urls")
    for d in (tree, cap, urls):
        os.makedirs(d)
    codes = list(range(100000))
    rng.shuffle(codes)
    codes_per_country = MUNICIPALITIES + EXTRA_CODES
    unused = codes[countries * codes_per_country:]
    codes = iter(codes)

    lists = {"country": [""], "region": [], "province": [], "municipality": [], "leaf": []}
    all_codes = []
    for c in range(countries):
        cname = "synth-country-%02d" % (c + 1)
        lists["country"].append("/" + cname)
        used_r = set()
        prov_counts = split(rng, PROVINCES, REGIONS)
        mun_counts = split(rng, MUNICIPALITIES, PROVINCES)
        extra = set(rng.sample(range(MUNICIPALITIES), EXTRA_CODES))
        m_index = 0
        p_index = 0
        for r in range(REGIONS):
            rpath = "/%s/%s" % (cname, make_name(rng, used_r))
            lists["region"].append(rpath)
            used_p = set()
            for _ in range(prov_counts[r]):
                ppath = "%s/%s" % (rpath, make_name(rng, used_p))
                lists["province"].append(ppath)
                used_m = set()
                for _ in range(mun_counts[p_index]):
                    mpath = "%s/%s" % (ppath, make_name(rng, used_m))
                    lists["municipality"].append(mpath)
                    n_codes = 2 if m_index in extra else 1
                    for _ in range(n_codes):
                        code = "%05d" % next(codes)
                        os.makedirs(tree + mpath + "/" + code)
                        os.symlink(tree + mpath, os.path.join(cap, code))
                        lists["leaf"].append(mpath + "/" + code)
                        all_codes.append(code)
                    m_index += 1
                p_index += 1

    q = lambda p: urllib.parse.quote(p, safe="/")

    # Load mix for /positions: what a cascading selector asks for.
    mix = []
    weights = [("municipality", 0.40), ("province", 0.40), ("region", 0.15), ("country", 0.05)]
    for _ in range(20000):
        x = rng.random()
        for level, w in weights:
            if x < w:
                break
            x -= w
        mix.append("/positions" + q(rng.choice(lists[level])))
    write(urls, "positions.txt", mix)
    write(urls, "caps.txt", ["/italiancaps/" + rng.choice(all_codes) for _ in range(20000)])
    provinces = ["/tree" + q(p) for p in lists["province"]]
    rng.shuffle(provinces)
    write(urls, "tree.txt", provinces)

    # Byte-for-byte comparison: every node, every code, every subtree down to province, errors.
    cmp = []
    for level in ("country", "region", "province", "municipality", "leaf"):
        cmp += ["GET /positions" + q(p) for p in lists[level]]
    cmp += ["GET /tree" + q(p) for p in lists["country"] + lists["region"] + lists["province"]]
    cmp += ["GET /tree" + q(p) for p in rng.sample(lists["municipality"], 2000)]
    cmp += ["GET /italiancaps/" + c for c in all_codes]
    cmp += ["GET /italiancaps/%05d" % c for c in unused[:500]]
    p0 = lists["province"][0]
    cmp += [
        "GET /positions", "GET /positions/", "GET /tree", "GET /tree/",
        "GET /positions" + q(p0) + "/", "GET /positions/" + q(p0) + "//",
        "GET /tree" + q(p0) + "/", "GET /positions/nope", "GET /tree/nope",
        "GET /positions" + q(p0) + "/nope", "GET /tree" + q(p0) + "/nope",
        "GET /positions" + q(p0) + "/%2e%2e", "GET /tree" + q(p0) + "/a..b",
        "GET /positions" + q(p0) + "/a..b", "GET /positionsfoo", "GET /treefoo",
        "GET /italiancaps", "GET /italiancaps/", "GET /italiancaps/1234", "GET /italiancaps/123456",
        "GET /italiancaps/abcde", "GET /italiancaps/12a45", "GET /italiancaps/" + all_codes[0] + "/",
        "GET /italiancaps/..", "GET /italiancapsx/12345",
        "POST /positions" + q(p0), "POST /tree" + q(p0), "POST /italiancaps/" + all_codes[0],
        "HEAD /positions" + q(p0),
    ]
    write(urls, "compare.txt", cmp)

    with open(os.path.join(base, "update.env"), "w") as f:
        f.write("UPDATE_PROVINCE='%s'\nUPDATE_CODE='%s'\n" % (lists["province"][1], all_codes[1]))
    print("%s: %d countries, %d municipalities, %d codes, %d compare requests"
          % (size, countries, len(lists["municipality"]), len(all_codes), len(cmp)))


def write(d, name, lines):
    with open(os.path.join(d, name), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--seed", type=int, default=20261114)
    a = ap.parse_args()
    generate(a.out, "small", 1, a.seed)
    generate(a.out, "large", 10, a.seed + 1)
