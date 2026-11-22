# Results

```
date: 2026-11-14T23:20:53Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: disk ram mmap (byte comparison: disk ram mmap)
sizes: small large
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
other containers at start: ram-vs-mmap-oak-mmap-small ram-vs-mmap-oak-client positions-bench-oak-ram-small positions-bench-oak-disk-small
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
note: another benchmark ran on the same Docker engine during parts of the first pass.
note: disk numbers except mem_reclaim_* are carried over from 20261114-223858 (same protocol, idle engine).
note: every small ram/mmap cycle and the small disk mem_reclaim numbers were re-measured on an idle engine (20261115-010151).
note: the large ram run 1 cycle was re-measured on an idle engine (20261115-005958).
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of disk.

## small

| metric | disk | ram | mmap | ram/disk | mmap/disk |
|---|---|---|---|---|---|
| /positions req/s | 54776 [52362..56786] cv 3% n=5 | 95928 [82582..96387] cv 6% n=5 | 101288 [101152..103430] cv 1% n=5 | 1.75 | 1.85 |
| /positions p50 ms | 0.517 [0.508..0.532] cv 2% n=5 | 0.319 [0.316..0.345] cv 4% n=5 | 0.302 [0.296..0.302] cv 1% n=5 | 0.62 | 0.58 |
| /positions p99 ms | 4.86 [3.91..5.55] cv 13% n=5 | 1.3 [1.14..1.4] cv 8% n=5 | 0.977 [0.97..1.03] cv 3% n=5 | 0.27 | 0.20 |
| /italiancaps req/s | 95151 [94371..96685] cv 1% n=5 | 102614 [101852..104594] cv 1% n=5 | 104522 [103494..107139] cv 1% n=5 | 1.08 | 1.10 |
| /italiancaps p50 ms | 0.321 [0.316..0.324] cv 1% n=5 | 0.297 [0.292..0.3] cv 1% n=5 | 0.292 [0.285..0.295] cv 1% n=5 | 0.93 | 0.91 |
| /italiancaps p99 ms | 1.36 [1.16..1.5] cv 11% n=5 | 0.961 [0.919..0.977] cv 3% n=5 | 0.864 [0.816..0.929] cv 6% n=5 | 0.71 | 0.64 |
| /tree (province) req/s | 3116 [3086..3180] cv 1% n=5 | 30682 [30262..30701] cv 1% n=5 | 92878 [92369..94929] cv 1% n=5 | 9.85 | 29.80 |
| /tree (province) p50 ms | 7.49 [7.11..7.8] cv 3% n=5 | 1.03 [1.02..1.04] cv 1% n=5 | 0.33 [0.324..0.333] cv 1% n=5 | 0.14 | 0.04 |
| /tree (province) p99 ms | 60.6 [58.8..70.0] cv 7% n=5 | 2.48 [2.38..2.56] cv 3% n=5 | 1.5 [1.4..1.53] cv 4% n=5 | 0.04 | 0.02 |
| start time ms | 20.4 [20.0..29.4] cv 18% n=5 | 934.4 [896.9..969.0] cv 3% n=5 | 21.7 [21.5..22.6] cv 2% n=5 | 45.80 | 1.06 |
| update visible after ms | 2.3 [1.3..2.6] cv 25% n=5 | 96.9 [86.5..99.4] cv 6% n=5 | 1069 [1061..1078] cv 1% n=5 | 42.13 | 464.74 |
| memory after start kB (cgroup) | 20988 [18980..23048] cv 7% n=5 | 187860 [186892..189964] cv 1% n=5 | 23308 [22792..25624] cv 5% n=5 | 8.95 | 1.11 |
| memory after load kB (cgroup) | 217044 [211176..217444] cv 1% n=5 | 214980 [211052..217568] cv 1% n=5 | 26864 [21972..28668] cv 10% n=5 | 0.99 | 0.12 |
|   of which anon kB | 45016 [39032..45400] cv 6% n=5 | 36900 [32540..39016] cv 7% n=5 | 9636 [5296..11692] cv 27% n=5 | 0.82 | 0.21 |
|   of which page cache kB | 105804 [105780..105804] cv 0% n=5 | 110316 [110136..110424] cv 0% n=5 | 11084 [11080..11084] cv 0% n=5 | 1.04 | 0.10 |
|   of which kernel slab kB | 61710 [61678..61728] cv 0% n=5 | 64183 [64147..64193] cv 0% n=5 | 1718 [1682..1727] cv 1% n=5 | 1.04 | 0.03 |
| server processes after load kB (PSS, shared pages once) | 41584 [41344..41729] cv 0% n=5 | 34920 [34835..34985] cv 0% n=5 | 10150 [10149..10187] cv 0% n=5 | 0.84 | 0.24 |
| memory after update kB (cgroup) | 217008 [215368..217608] cv 0% n=5 | 189844 [187564..191900] cv 1% n=5 | 195116 [194792..195796] cv 0% n=5 | 0.87 | 0.90 |
|   of which anon kB | 45000 [43504..45252] cv 2% n=5 | 11544 [9492..13528] cv 14% n=5 | 9192 [8928..9256] cv 2% n=5 | 0.26 | 0.20 |
| peak memory kB (cgroup) | 217944 [217752..219868] cv 0% n=5 | 218700 [217680..221524] cv 1% n=5 | 217156 [216692..217344] cv 0% n=5 | 1.00 | 1.00 |
| container after cache reclaim kB (cgroup) | 51084 [46832..53020] cv 5% n=5 | 18360 [12084..18648] cv 17% n=5 | 16276 [14116..16472] cv 6% n=5 | 0.36 | 0.32 |
|   of which anon kB | 43244 [38876..45380] cv 6% n=5 | 11536 [5336..11784] cv 28% n=5 | 9024 [6976..9236] cv 11% n=5 | 0.27 | 0.21 |
|   of which kernel slab kB | 1466 [1437..1475] cv 1% n=5 | 1245 [1213..1249] cv 1% n=5 | 1297 [1282..1305] cv 1% n=5 | 0.85 | 0.88 |
| server processes after reclaim kB (PSS) | 41502 [41375..41700] cv 0% n=5 | 7740 [7735..7746] cv 0% n=5 | 5419 [5414..5421] cv 0% n=5 | 0.19 | 0.13 |

## large

| metric | disk | ram | mmap | ram/disk | mmap/disk |
|---|---|---|---|---|---|
| /positions req/s | 61517 [53996..63016] cv 6% n=5 | 96252 [95948..97277] cv 1% n=5 | 101908 [100539..103290] cv 1% n=5 | 1.56 | 1.66 |
| /positions p50 ms | 0.493 [0.482..0.524] cv 3% n=5 | 0.317 [0.314..0.318] cv 0% n=5 | 0.3 [0.296..0.302] cv 1% n=5 | 0.64 | 0.61 |
| /positions p99 ms | 5.36 [4..6.93] cv 22% n=5 | 1.3 [1.24..1.48] cv 7% n=5 | 0.998 [0.934..1.31] cv 14% n=5 | 0.24 | 0.19 |
| /italiancaps req/s | 94005 [92740..95149] cv 1% n=5 | 103171 [99807..104289] cv 2% n=5 | 105440 [104514..106105] cv 1% n=5 | 1.10 | 1.12 |
| /italiancaps p50 ms | 0.325 [0.322..0.33] cv 1% n=5 | 0.295 [0.292..0.306] cv 2% n=5 | 0.288 [0.287..0.291] cv 1% n=5 | 0.91 | 0.89 |
| /italiancaps p99 ms | 1.4 [1.21..1.43] cv 7% n=5 | 0.999 [0.932..1.13] cv 8% n=5 | 0.942 [0.865..1.02] cv 6% n=5 | 0.71 | 0.67 |
| /tree (province) req/s | 2785 [2783..2791] cv 0% n=5 | 30588 [30376..31254] cv 1% n=5 | 93311 [91221..93884] cv 1% n=5 | 10.98 | 33.51 |
| /tree (province) p50 ms | 8.27 [8.18..8.59] cv 2% n=5 | 1.03 [1..1.03] cv 1% n=5 | 0.328 [0.326..0.335] cv 1% n=5 | 0.12 | 0.04 |
| /tree (province) p99 ms | 67.8 [64.6..80.4] cv 10% n=5 | 2.39 [2.26..3.87] cv 24% n=5 | 1.55 [1.48..1.58] cv 3% n=5 | 0.04 | 0.02 |
| start time ms | 20.5 [19.3..20.8] cv 3% n=5 | 9649 [9077..9760] cv 3% n=5 | 24.4 [23.4..25.7] cv 4% n=5 | 470.68 | 1.19 |
| update visible after ms | 2.4 [1.5..6.7] cv 71% n=5 | 678.5 [666.5..703.7] cv 2% n=5 | 10495 [10437..11563] cv 5% n=5 | 282.71 | 4372.79 |
| memory after start kB (cgroup) | 20940 [19700..21740] cv 4% n=5 | 1669444 [1663256..1669676] cv 0% n=5 | 35068 [32800..35376] cv 4% n=5 | 79.73 | 1.67 |
| memory after load kB (cgroup) | 1329428 [1329132..1331172] cv 0% n=5 | 1700804 [1698724..1700988] cv 0% n=5 | 61120 [60316..62704] cv 2% n=5 | 1.28 | 0.05 |
|   of which anon kB | 47144 [46844..49272] cv 3% n=5 | 64596 [62432..64668] cv 2% n=5 | 11608 [9564..11844] cv 11% n=5 | 1.37 | 0.25 |
|   of which page cache kB | 825784 [825784..825784] cv 0% n=5 | 1007676 [1007596..1007820] cv 0% n=5 | 45108 [43624..45112] cv 1% n=5 | 1.22 | 0.05 |
|   of which kernel slab kB | 451827 [451817..451832] cv 0% n=5 | 624814 [624805..624816] cv 0% n=5 | 1770 [1719..1775] cv 1% n=5 | 1.38 | 0.00 |
| server processes after load kB (PSS, shared pages once) | 45268 [45066..45523] cv 0% n=5 | 60777 [60690..60884] cv 0% n=5 | 30951 [30946..30977] cv 0% n=5 | 1.34 | 0.68 |
| memory after update kB (cgroup) | 1331176 [1329132..1331892] cv 0% n=5 | 1667848 [1667152..1669808] cv 0% n=5 | 1721140 [1720192..1723116] cv 0% n=5 | 1.25 | 1.29 |
|   of which anon kB | 49168 [46844..49276] cv 2% n=5 | 31256 [31244..33556] cv 3% n=5 | 9016 [6972..9040] cv 14% n=5 | 0.64 | 0.18 |
| peak memory kB (cgroup) | 1331296 [1329684..1331892] cv 0% n=5 | 1702772 [1701692..1710168] cv 0% n=5 | 1978396 [1977760..1979504] cv 0% n=5 | 1.28 | 1.49 |
| container after cache reclaim kB (cgroup) | 56552 [51804..57160] cv 4% n=5 | 38408 [38132..40444] cv 3% n=5 | 17160 [13364..19256] cv 13% n=5 | 0.68 | 0.30 |
|   of which anon kB | 48728 [44496..49232] cv 4% n=5 | 31480 [31248..33524] cv 4% n=5 | 9032 [6980..11236] cv 17% n=5 | 0.65 | 0.19 |
|   of which kernel slab kB | 1467 [1453..1476] cv 1% n=5 | 1239 [1235..1249] cv 1% n=5 | 1290 [1254..1305] cv 1% n=5 | 0.84 | 0.88 |
| server processes after reclaim kB (PSS) | 45036 [39627..45296] cv 6% n=5 | 29501 [29498..29506] cv 0% n=5 | 5939 [5917..6311] cv 3% n=5 | 0.66 | 0.13 |

## Runs that overlapped other containers

none

## Errors during load

- small disk positions_socket_errors: 275
- small disk caps_socket_errors: 2
- small disk tree_socket_errors: 14
- small ram positions_socket_errors: 5
- small ram caps_socket_errors: 9
- small ram tree_socket_errors: 14
- small mmap positions_socket_errors: 8
- small mmap caps_socket_errors: 4
- small mmap tree_socket_errors: 69
- large disk positions_socket_errors: 45
- large disk caps_socket_errors: 2
- large disk tree_socket_errors: 6
- large ram positions_socket_errors: 14
- large ram caps_socket_errors: 12
- large ram tree_socket_errors: 23
- large mmap positions_socket_errors: 10
- large mmap caps_socket_errors: 10
- large mmap tree_socket_errors: 7

## Byte comparison, small

```
requests: 29787
servers: positions-bench-elm-disk-small positions-bench-elm-ram-small positions-bench-elm-mmap-small (baseline positions-bench-elm-disk-small)
status counts (baseline): 200=29268, 403=2, 404=514, 405=3
baseline body bytes: 3789891
baseline sha256 of all responses: f8ac4127f24689fcf6478cb95b67c37990b6986c53985cd47c5c9738f53f0f3e
mismatches: 0
```

## Byte comparison, large

```
requests: 275091
servers: positions-bench-elm-disk-large positions-bench-elm-ram-large positions-bench-elm-mmap-large (baseline positions-bench-elm-disk-large)
status counts (baseline): 200=274572, 403=2, 404=514, 405=3
baseline body bytes: 37238629
baseline sha256 of all responses: ffb05ca87d8dd8fd982fdae1ab752a0ea5797df584f418403d83b50945fd6bf4
mismatches: 0
```
