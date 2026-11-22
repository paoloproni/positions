# Where the answers of mmap and msgpack differ (v3 data, large-v3)

## Status, Content-Type and body: no difference found

| Check | Requests | Mismatches | File |
|---|---|---|---|
| disk, msgpack and mmap, no Accept-Language (/positions and errors) | 176349 | 0 | compare-large-v3.txt |
| mmap postal codes against the generator's exact answers | 79765 | 0 | expected-large-v3.txt |
| mmap names and coordinates, checked semantically against disk, 8 Accept-Language variants | 17984 | 0 | localized-large-v3-mmap.txt |
| msgpack and mmap byte for byte: /tree and /positions for all 3361 paths of checkpaths.txt, the root, 500 postal codes and the error answers, for each of 10 Accept-Language variants | 7257 x 10 | 0 | compare-lang-large-v3-1..10.txt |

Accept-Language variants: none, "it", "de", "fr", "de-DE,de;q=0.9",
"xx, fr;q=0.5, de", "en-GB,en", "IT,de", "*", "fr;q=0, de".

The mmap /tree bodies are serialized by json-c in the index builder, while
msgpack writes its JSON by hand, so the byte equality also cross-checks the
msgpack writer against json-c.

## Differences outside the body

From the smoke test on small-v3 with the same image and module code:

| Request | msgpack | mmap |
|---|---|---|
| GET /tree, body above about 8 kB (most province trees and every larger tree) | Content-Length | Transfer-Encoding: chunked, no Content-Length |
| HEAD /tree | Content-Length | no Content-Length |
| /positions, /italiancaps | Content-Length | Content-Length |

The mmap module writes /tree bodies without setting Content-Length (unchanged
from the first mmap version), so Apache streams the larger ones chunked. The
msgpack module always sets Content-Length. Neither sends
"Vary: Accept-Language".

## Differences in behaviour that this data cannot show

- mmap chooses one language per request, for the requested place, and serves
  the stored body for that language; msgpack chooses the language for every
  place in the answer. They give the same bytes because every place has the
  same three languages. If places had different language sets, a mmap /tree
  answer would need a stored body per combination, or would fall back to each
  place's first language where msgpack would still pick a requested one.
- Both ignore q values (so "fr;q=0, de" answers in fr in both) and "*".
