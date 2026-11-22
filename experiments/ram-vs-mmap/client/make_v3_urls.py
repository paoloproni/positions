#!/usr/bin/env python3
"""Builds the request lists of a v3 size from the v2 ones (same paths, same
codes: v3 reuses the v2 directories and only adds names and coordinates).

usage: make_v3_urls.py V2_URL_DIR V3_URL_DIR

- positions.txt, caps.txt, tree.txt, expected.jsonl, stats.txt: copied
  (the postal code answers do not change in v3).
- compare.txt: only the lines that are still byte-identical to the disk
  variant: /positions (readdir order of the first-language names, which are
  the directory names) and the error answers. The 200 answers of /tree gain
  coordinates, so they are checked semantically by check_localized.py instead.
- checkpaths.txt: the /tree paths of compare.txt, reused as the sample for
  check_localized.py.
- localized: marker telling bench.sh to run check_localized.py for this size.
- bytes-lang.txt, lang-headers.txt: requests and Accept-Language variants for a
  byte comparison between two variants that both serve v3 answers (all tree
  paths of checkpaths.txt with /tree and /positions, the root, 500 postal
  codes and the error answers), see LANG_COMPARE_VARIANTS in bench.sh.
"""
import os
import shutil
import sys

v2, v3 = sys.argv[1], sys.argv[2]
os.makedirs(v3)
for f in ("positions.txt", "caps.txt", "tree.txt", "expected.jsonl", "stats.txt"):
    shutil.copy(os.path.join(v2, f), os.path.join(v3, f))

keep, checkpaths = [], []
for line in open(os.path.join(v2, "compare.txt"), encoding="utf-8"):
    line = line.rstrip("\n")
    if not line:
        continue
    method, path = line.split(" ", 1)
    is_tree = path == "/tree" or path.startswith(("/tree/", "/treefoo"))
    error = (path.endswith("/nope") or ".." in path or "%2e" in path.lower()
             or path.startswith("/treefoo") or method != "GET")
    if not is_tree or error:
        if not is_tree or method != "HEAD":
            keep.append(line)
    elif path not in ("/tree", "/tree/") and not path.endswith("/"):
        checkpaths.append(path[len("/tree"):])

with open(os.path.join(v3, "compare.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(keep) + "\n")
with open(os.path.join(v3, "checkpaths.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(checkpaths) + "\n")
errors = [l for l in keep if l.split(" ", 1)[1].startswith(("/tree", "/treefoo")) or l.endswith("/nope")
          or ".." in l or "%2e" in l.lower() or not l.startswith("GET ")]
caps = [l.strip() for l in open(os.path.join(v2, "caps.txt"), encoding="utf-8") if l.strip()][:500]
byte_lines = (["GET /tree" + p for p in checkpaths] + ["GET /positions" + p for p in checkpaths]
              + ["GET /tree", "GET /positions"] + ["GET " + c for c in caps] + errors)
with open(os.path.join(v3, "bytes-lang.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(byte_lines) + "\n")
with open(os.path.join(v3, "lang-headers.txt"), "w") as f:
    f.write("\n".join(["-", "it", "de", "fr", "de-DE,de;q=0.9", "xx, fr;q=0.5, de", "en-GB,en",
                        "IT,de", "*", "fr;q=0, de"]) + "\n")
with open(os.path.join(v3, "localized"), "w") as f:
    f.write("check_localized.py runs for this size\n")
with open(os.path.join(v3, "stats.txt"), "a") as f:
    f.write("v3: same directories as v2; every place adds names in it, de, fr"
            " (vowel permutations of the directory name) and lat/lon from an FNV-1a hash of its path\n")
print("%s: %d compare lines, %d tree paths to check semantically" % (v3, len(keep), len(checkpaths)))
