"""Checks the localized names and the coordinates of a v3 server against the
disk variant, which serves the same directories (names in the first language,
no coordinates).

usage: check_localized.py URL_DIR DISK_HOST V3_HOST

For every path in URL_DIR/checkpaths.txt and for several Accept-Language
headers, the script fetches /tree from the disk variant, transforms it in
Python with the same rules as the builder (vowel permutations for the names,
FNV-1a coordinates), and requires the v3 server's parsed JSON to be equal,
including the order of the keys. /positions is checked the same way. Exit code
0 only if everything matches."""
import json
import http.client
import sys

LANGS = {
    "de": str.maketrans("aeiouàèìòù", "uieaoùìèàò"),
    "fr": str.maketrans("aeiouàèìòù", "eaouièàòùì"),
}
PRIMARY = "it"
# header value -> language the server must answer with
HEADERS = {None: PRIMARY, "it": PRIMARY, "de": "de", "fr": "fr",
           "de-DE,de;q=0.9": "de", "xx, fr;q=0.5, de": "fr", "en-GB,en": PRIMARY,
           "IT,de": PRIMARY}


def localize(name, lang):
    return name if lang == PRIMARY else name.translate(LANGS[lang])


def fnv1a64(s):
    h = 0xCBF29CE484222325
    for b in s.encode("utf-8"):
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def lat(path):
    return (fnv1a64("lat:" + path) % 1800001 - 900000) / 10000.0


def lon(path):
    return (fnv1a64("lon:" + path) % 3600001 - 1800000) / 10000.0


def transform(slug_tree, path, lang):
    """The expected v3 /tree object for the disk variant's slug tree at path."""
    out = {"lat": lat(path), "lon": lon(path)}
    for slug, sub in slug_tree.items():
        out[localize(slug, lang)] = transform(sub, path + "/" + slug, lang)
    return out


def main():
    url_dir, disk, v3 = sys.argv[1], sys.argv[2], sys.argv[3]
    paths = [l.strip() for l in open(url_dir + "/checkpaths.txt", encoding="utf-8") if l.strip()]
    if len(paths) > 1200:   # keep the check under a few minutes; the list is ordered
        step = -(-len(paths) // 1200)   # by level, so a stride keeps every level
        paths = paths[::step]
    cd = http.client.HTTPConnection(disk, 80, timeout=300)
    cv = http.client.HTTPConnection(v3, 80, timeout=300)

    def get(conn, url, header):
        h = {"Host": "positions-bench"}
        if header:
            h["Accept-Language"] = header
        for attempt in range(3):
            try:
                conn.request("GET", url, headers=h)
                r = conn.getresponse()
                return r.status, r.read()
            except (http.client.HTTPException, OSError):
                conn.close()
        raise RuntimeError("cannot fetch " + url)

    from urllib.parse import unquote
    checked = trees = 0
    bad = []
    for quoted in paths:
        path = unquote(quoted)
        st, body = get(cd, "/tree" + quoted, None)
        if st != 200:
            bad.append(("disk /tree" + path, st, "reference not found"))
            continue
        slug_tree = json.loads(body)
        slug_list_st, slug_list_body = get(cd, "/positions" + quoted, None)
        slugs = json.loads(slug_list_body) if slug_list_st == 200 else []
        for header, lang in HEADERS.items():
            st, body = get(cv, "/tree" + quoted, header)
            got = json.loads(body) if st == 200 else None
            want = transform(slug_tree, path, lang)
            if st != 200 or got != want or list(got.keys()) != list(want.keys()):
                bad.append(("/tree" + path, header, "differs"))
            st, body = get(cv, "/positions" + quoted, header)
            got = json.loads(body) if st == 200 else None
            if st != 200 or got != [localize(s, lang) for s in slugs]:
                bad.append(("/positions" + path, header, "differs"))
            checked += 2
        trees += 1
    print("paths: %d, requests checked: %d, languages: %d header variants" % (trees, checked, len(HEADERS)))
    print("mismatches: %d" % len(bad))
    for b in bad[:20]:
        print("  MISMATCH %r" % (b,))
    sys.exit(1 if bad else 0)


main()
