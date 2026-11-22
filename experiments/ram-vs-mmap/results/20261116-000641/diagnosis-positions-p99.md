# Why /positions had a long p99 in msgpack, and what fixed it

Short diagnostic runs on large-v3 (server on CPUs 0,1, client on 4-7, wrk -t4
-c32, 3 s warm-up and 8 s measured), done before the measurement. They are
not the measurement of this folder (see summary.md and comparison.md); they
only explain which change helped.

## 1. One request at a time, no load (old module)

Every distinct path of positions.txt (8991), requested one after the other:
p50 0.096 ms, p99 0.232 ms, max 2.48 ms.

| children in the list | paths | median | max |
|---|---|---|---|
| up to 2 | 7782 | 0.095 ms | 2.482 ms |
| 3 to 20 | 198 | 0.096 ms | 0.305 ms |
| 21 to 60 | 351 | 0.103 ms | 0.335 ms |
| 61 to 120 | 520 | 0.116 ms | 0.293 ms |
| more than 120 | 140 | 0.126 ms | 0.287 ms |

Long lists are not slow on their own.

## 2. Under load, by group of paths (old module)

| list | req/s | p50 | p99 |
|---|---|---|---|
| whole positions.txt mix | 55420 | 0.547 ms | 7.54 ms |
| only lists of up to 2 children | 72572 | 0.417 ms | 5.23 ms |
| only lists of 3 to 60 | 64262 | 0.472 ms | 7.40 ms |
| only lists of more than 60 | 38088 | 0.816 ms | 3.18 ms |
| /italiancaps (one decode per request) | 106174 | 0.287 ms | 0.91 ms |

Even the shortest lists had a multi-millisecond p99, unlike /italiancaps.
What /positions does much more than /italiancaps is decode nodes: finding a
municipality decoded the parent and about 7 probed children at each of 4 to 5
levels, about 40 node decodes per request, each with a new 8 KB msgpack-c zone.

## 3. Two changes, A/B under the same conditions

| module | positions req/s | p50 | p95 | p99 | p99.9 |
|---|---|---|---|---|---|
| old (last turn) | 55736 | 0.54 | 1.18 | 7.33 | 37.8 |
| zones reused per thread only | 58620 | 0.52 | 1.17 | 8.59 | 35.9 |
| zones reused + sorted child names ("s") | 86030 | 0.35 | 0.58 | 1.91 | 8.23 |

Times in ms. Reusing the zones (no allocation per decode) raised throughput a
little but did not move the tail: the allocator was not the cause. Cutting
the number of decodes per request (lookups through "s", one decode per level;
default-language lists written from "s") removed most of the tail. The tail
followed the decode work per request.
