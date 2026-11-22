#!/usr/bin/env python3
"""Generates the second synthetic data set ("v2"). NEVER used by the real service.

Closer to real data than gen_data.py, with the same sizes:
  small-v2: 3 countries, 8000 municipalities in total
  large-v2: 10 countries, 80000 municipalities in total
Differences from v1:
  - Countries have different depths:
      standard: country/region/province/municipality          (like v1)
      shallow:  country/region/municipality
      deep:     country/region/province/district/municipality
    The parents of municipalities have about 75 children in every shape.
  - A postal code can belong to more than one municipality: about 20% of the
    municipalities share the code of a neighbour (same parent), so some codes
    have 2, 3 or more places.

Layout for each size:
  <out>/<size>/tree/<country>/.../<municipality>/<code>/
  <out>/<size>/cap/<code>/<n> -> <out>/<size>/tree/.../<municipality>   (one link per place)
  <out>/<size>/update.env
  <out>/urls/<size>/{positions,caps,tree,compare}.txt, expected.jsonl, stats.txt
The request lists live outside <out>/<size>, so the server image, which copies
<out>/<size>, does not change when only a list changes.

compare.txt holds /positions and /tree requests (and errors): they are
compared byte for byte with the disk version, which reads any depth.
expected.jsonl holds every /italiancaps request with its exact expected
status and body, because no older version can serve several places per code.

/italiancaps answer shape on v2 data: {"paths":["/a/...","/b/..."]}, always a
list, sorted by path (byte order), no spaces.
Everything is deterministic for a given seed.
"""
import argparse
import json
import os
import random
import urllib.parse

SYLLABLES = ["ba", "ca", "da", "fa", "ga", "la", "ma", "na", "pa", "ra", "sa", "ta", "va",
             "be", "ce", "de", "fe", "le", "me", "ne", "pe", "re", "se", "te", "ve",
             "bi", "ci", "di", "fi", "li", "mi", "ni", "pi", "ri", "si", "ti", "vi",
             "bo", "co", "do", "fo", "lo", "mo", "no", "po", "ro", "so", "to", "vo",
             "bru", "cra", "gli", "gno", "spa", "stra", "tre", "zza"]
ACCENTS = {"a": "à", "e": "è", "i": "ì", "o": "ò", "u": "ù"}

# Levels below the country, as (name, number of nodes for 8000 municipalities)
# from the top; the counts scale with the number of municipalities, so the
# parents of municipalities have about 75 children in every shape and size.
SHAPES = {
    "standard": [("region", 20), ("province", 107)],
    "shallow": [("region", 107)],
    "deep": [("region", 20), ("province", 50), ("district", 107)],
}
EXTRA_CODE_SHARE = 1500 / 8000     # municipalities with a second, own code (as in v1)
SHARED_CODE_SHARE = 0.20           # municipalities that reuse a neighbour's code


def make_name(rng, used):
    while True:
        n = "".join(rng.choice(SYLLABLES) for _ in range(rng.randint(2, 5)))
        r = rng.random()
        if r < 0.03 and n[-1] in ACCENTS:
            n = n[:-1] + ACCENTS[n[-1]]
        elif r < 0.05:
            n = "sant'" + n
        elif r < 0.15:
            n = n + "-" + "".join(rng.choice(SYLLABLES) for _ in range(rng.randint(2, 3)))
        if n not in used:
            used.add(n)
            return n


def split(rng, total, parts):
    weights = [rng.uniform(0.3, 3.0) for _ in range(parts)]
    s = sum(weights)
    counts = [max(1, int(total * w / s)) for w in weights]
    counts[-1] += total - sum(counts)
    return counts


def json_string(s):
    """json-c escaping with JSON_C_TO_STRING_NOSLASHESCAPE."""
    out = []
    for ch in s:
        c = ord(ch)
        if ch == '"':
            out.append('\\"')
        elif ch == "\\":
            out.append("\\\\")
        elif ch in "\b\n\r\t\f":
            out.append({"\b": "\\b", "\n": "\\n", "\r": "\\r", "\t": "\\t", "\f": "\\f"}[ch])
        elif c < 0x20:
            out.append("\\u%04x" % c)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def generate(out, size, countries, seed):
    rng = random.Random(seed)
    base = os.path.join(out, size)
    tree = os.path.join(base, "tree")
    cap = os.path.join(base, "cap")
    urls = os.path.join(out, "urls", size)
    for d in (tree, cap, urls):
        os.makedirs(d)
    code_pool = list(range(100000))
    rng.shuffle(code_pool)
    code_pool = iter(code_pool)

    lists = {"country": [""], "upper": [], "parent": [], "municipality": []}
    places = {}          # code -> list of municipality paths
    stats = []
    for c, (shape, munis) in enumerate(countries):
        cname = "synth-country-%02d" % (c + 1)
        lists["country"].append("/" + cname)
        levels = SHAPES[shape]
        # Build the intermediate levels top-down; each level splits over the previous one.
        nodes = ["/" + cname]
        for depth, (level, count) in enumerate(levels):
            count = max(len(nodes), round(count * munis / 8000))
            counts = split(rng, count, len(nodes))
            new_nodes = []
            for parent, k in zip(nodes, counts):
                used = set()
                for _ in range(k):
                    new_nodes.append(parent + "/" + make_name(rng, used))
            nodes = new_nodes
            target = "parent" if depth == len(levels) - 1 else "upper"
            lists[target] += nodes
        mun_counts = split(rng, munis, len(nodes))
        n_shared = n_extra = 0
        for parent, k in zip(nodes, mun_counts):
            used = set()
            siblings = []    # (path, primary code) of the municipalities already made here
            for _ in range(k):
                mpath = parent + "/" + make_name(rng, used)
                lists["municipality"].append(mpath)
                codes = []
                if siblings and rng.random() < SHARED_CODE_SHARE:
                    codes.append(rng.choice(siblings)[1])
                    n_shared += 1
                else:
                    codes.append("%05d" % next(code_pool))
                if rng.random() < EXTRA_CODE_SHARE:
                    codes.append("%05d" % next(code_pool))
                    n_extra += 1
                siblings.append((mpath, codes[0]))
                for code in codes:
                    os.makedirs(tree + mpath + "/" + code)
                    places.setdefault(code, []).append(mpath)
        stats.append((cname, shape, 1 + len(levels) + 1, munis, n_shared, n_extra))

    # Postal codes: one directory per code with one link per place, in path order.
    for code, paths in places.items():
        paths.sort(key=lambda p: p.encode("utf-8"))
        d = os.path.join(cap, code)
        os.makedirs(d)
        for i, p in enumerate(paths):
            os.symlink(tree + p, os.path.join(d, str(i)))

    q = lambda p: urllib.parse.quote(p, safe="/")
    all_codes = sorted(places)
    used_codes = set(all_codes)
    unused = [("%05d" % c) for c in range(100000) if ("%05d" % c) not in used_codes]

    mix = []
    weights = [("municipality", 0.40), ("parent", 0.40), ("upper", 0.15), ("country", 0.05)]
    for _ in range(20000):
        x = rng.random()
        for level, w in weights:
            if x < w:
                break
            x -= w
        mix.append("/positions" + q(rng.choice(lists[level])))
    write(urls, "positions.txt", mix)
    write(urls, "caps.txt", ["/italiancaps/" + rng.choice(all_codes) for _ in range(20000)])
    parents = ["/tree" + q(p) for p in lists["parent"]]
    rng.shuffle(parents)
    write(urls, "tree.txt", parents)

    leaves = [m + "/" + code for code, ps in places.items() for m in ps]
    cmp = []
    for level in ("country", "upper", "parent", "municipality"):
        cmp += ["GET /positions" + q(p) for p in lists[level]]
    cmp += ["GET /positions" + q(p) for p in sorted(leaves)]
    cmp += ["GET /tree" + q(p) for p in lists["country"] + lists["upper"] + lists["parent"]]
    cmp += ["GET /tree" + q(p) for p in rng.sample(lists["municipality"], 2000)]
    p0 = lists["parent"][0]
    cmp += [
        "GET /positions", "GET /positions/", "GET /tree", "GET /tree/",
        "GET /positions" + q(p0) + "/", "GET /positions/" + q(p0) + "//",
        "GET /tree" + q(p0) + "/", "GET /positions/nope", "GET /tree/nope",
        "GET /positions" + q(p0) + "/nope", "GET /tree" + q(p0) + "/nope",
        "GET /positions" + q(p0) + "/%2e%2e", "GET /tree" + q(p0) + "/a..b",
        "GET /positions" + q(p0) + "/a..b", "GET /positionsfoo", "GET /treefoo",
        "POST /positions" + q(p0), "POST /tree" + q(p0), "HEAD /positions" + q(p0),
    ]
    write(urls, "compare.txt", cmp)

    nf, fb, mna = '{"error":"not_found"}', '{"error":"forbidden"}', '{"error":"method_not_allowed"}'
    exp = []
    for code in all_codes:
        body = '{"paths":[' + ",".join(json_string(p) for p in places[code]) + "]}"
        exp.append({"m": "GET", "p": "/italiancaps/" + code, "s": 200, "b": body})
    exp += [{"m": "GET", "p": "/italiancaps/" + c, "s": 404, "b": nf} for c in unused[:500]]
    exp += [{"m": "GET", "p": p, "s": 404, "b": nf} for p in (
        "/italiancaps", "/italiancaps/", "/italiancaps/1234", "/italiancaps/123456",
        "/italiancaps/abcde", "/italiancaps/12a45", "/italiancaps/" + all_codes[0] + "/")]
    # "/italiancaps/.." never reaches the module (Apache turns it into "/"), so the
    # forbidden case uses ".." inside a segment, which Apache leaves alone.
    exp += [{"m": "GET", "p": "/italiancaps/1..23", "s": 403, "b": fb},
            {"m": "POST", "p": "/italiancaps/" + all_codes[0], "s": 405, "b": mna}]
    with open(os.path.join(urls, "expected.jsonl"), "w", encoding="utf-8") as f:
        for e in exp:
            f.write(json.dumps(e, ensure_ascii=False) + "\n")

    hist = {}
    for ps in places.values():
        hist[len(ps)] = hist.get(len(ps), 0) + 1
    with open(os.path.join(urls, "stats.txt"), "w") as f:
        f.write("data set %s (synthetic, generated by gen_data_v2.py, seed %d)\n" % (size, seed))
        f.write("country           shape     levels (country..municipality)  municipalities  shared-code munis  second-code munis\n")
        for s in stats:
            f.write("%-17s %-9s %30d  %14d  %17d  %17d\n" % s)
        f.write("municipalities: %d, nodes: %d\n" % (len(lists["municipality"]),
                1 + len(lists["country"]) - 1 + len(lists["upper"]) + len(lists["parent"])
                + len(lists["municipality"]) + len(leaves)))
        f.write("postal codes: %d, (code, place) pairs: %d\n" % (len(all_codes), len(leaves)))
        f.write("codes by number of places: %s\n" % ", ".join("%d place%s: %d" % (k, "" if k == 1 else "s", v)
                                                          for k, v in sorted(hist.items())))
        f.write("/tree scenario: %d parents of municipalities\n" % len(lists["parent"]))

    with open(os.path.join(base, "update.env"), "w") as f:
        f.write("UPDATE_PROVINCE='%s'\nUPDATE_CODE='%s'\n" % (lists["parent"][1], all_codes[1]))
    print(open(os.path.join(urls, "stats.txt")).read())


def write(d, name, lines):
    with open(os.path.join(d, name), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--seed", type=int, default=20261115)
    a = ap.parse_args()
    generate(a.out, "small-v2", [("standard", 5000), ("shallow", 1500), ("deep", 1500)], a.seed)
    generate(a.out, "large-v2", [("standard", 8000)] * 4 + [("shallow", 8000)] * 3 + [("deep", 8000)] * 3,
             a.seed + 1)
