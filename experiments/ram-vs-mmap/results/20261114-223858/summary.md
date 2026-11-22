# Results

```
date: 2026-11-14T21:39:00Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: disk ram 
sizes: small large
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
other containers at start: positions-bench-oak-ram-small positions-bench-oak-disk-small positions-bench-oak-client
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of disk.

## small

| metric | disk | ram | ram/disk |
|---|---|---|---|
| /positions req/s | 54776 [52362..56786] cv 3% n=5 | 96647 [96337..96856] cv 0% n=5 | 1.76 |
| /positions p50 ms | 0.517 [0.508..0.532] cv 2% n=5 | 0.316 [0.316..0.317] cv 0% n=5 | 0.61 |
| /positions p99 ms | 4.86 [3.91..5.55] cv 13% n=5 | 1.23 [1.16..1.33] cv 5% n=5 | 0.25 |
| /italiancaps req/s | 95151 [94371..96685] cv 1% n=5 | 104009 [103227..104720] cv 1% n=5 | 1.09 |
| /italiancaps p50 ms | 0.321 [0.316..0.324] cv 1% n=5 | 0.293 [0.291..0.296] cv 1% n=5 | 0.91 |
| /italiancaps p99 ms | 1.36 [1.16..1.5] cv 11% n=5 | 0.96 [0.884..1.02] cv 5% n=5 | 0.71 |
| /tree (province) req/s | 3116 [3086..3180] cv 1% n=5 | 30776 [30391..30848] cv 1% n=5 | 9.88 |
| /tree (province) p50 ms | 7.49 [7.11..7.8] cv 3% n=5 | 1.02 [1.02..1.03] cv 0% n=5 | 0.14 |
| /tree (province) p99 ms | 60.6 [58.8..70.0] cv 7% n=5 | 2.43 [2.34..2.59] cv 4% n=5 | 0.04 |
| start time ms | 20.4 [20.0..29.4] cv 18% n=5 | 975.4 [887.4..1015] cv 5% n=5 | 47.81 |
| update visible after ms | 2.3 [1.3..2.6] cv 25% n=5 | 93.8 [89.3..100.9] cv 4% n=5 | 40.78 |
| memory after start kB (cgroup) | 20988 [18980..23048] cv 7% n=5 | 187848 [185276..188156] cv 1% n=5 | 8.95 |
| memory after load kB (cgroup) | 217044 [211176..217444] cv 1% n=5 | 215312 [213004..217072] cv 1% n=5 | 0.99 |
|   of which anon kB | 45016 [39032..45400] cv 6% n=5 | 38816 [36708..40708] cv 4% n=5 | 0.86 |
|   of which page cache kB | 105804 [105780..105804] cv 0% n=5 | 108508 [108508..108508] cv 0% n=5 | 1.03 |
|   of which kernel slab kB | 61710 [61678..61728] cv 0% n=5 | 64081 [64076..64088] cv 0% n=5 | 1.04 |
| processes PSS after load kB | 41584 [41344..41729] cv 0% n=5 | 34985 [34933..35041] cv 0% n=5 | 0.84 |
| memory after update kB (cgroup) | 217008 [215368..217608] cv 0% n=5 | 186172 [185888..188244] cv 1% n=5 | 0.86 |
|   of which anon kB | 45000 [43504..45252] cv 2% n=5 | 9500 [9488..11792] cv 10% n=5 | 0.21 |
| peak memory kB (cgroup) | 217944 [217752..219868] cv 0% n=5 | 217940 [215584..218772] cv 1% n=5 | 1.00 |

## large

| metric | disk | ram | ram/disk |
|---|---|---|---|
| /positions req/s | 61517 [53996..63016] cv 6% n=5 | 95453 [89917..97095] cv 3% n=5 | 1.55 |
| /positions p50 ms | 0.493 [0.482..0.524] cv 3% n=5 | 0.321 [0.315..0.33] cv 2% n=5 | 0.65 |
| /positions p99 ms | 5.36 [4..6.93] cv 22% n=5 | 1.4 [1.27..2.16] cv 23% n=5 | 0.26 |
| /italiancaps req/s | 94005 [92740..95149] cv 1% n=5 | 102386 [101552..103350] cv 1% n=5 | 1.09 |
| /italiancaps p50 ms | 0.325 [0.322..0.33] cv 1% n=5 | 0.298 [0.295..0.302] cv 1% n=5 | 0.92 |
| /italiancaps p99 ms | 1.4 [1.21..1.43] cv 7% n=5 | 0.985 [0.947..1.03] cv 3% n=5 | 0.70 |
| /tree (province) req/s | 2785 [2783..2791] cv 0% n=5 | 30535 [30445..30730] cv 0% n=5 | 10.97 |
| /tree (province) p50 ms | 8.27 [8.18..8.59] cv 2% n=5 | 1.03 [1.02..1.03] cv 0% n=5 | 0.12 |
| /tree (province) p99 ms | 67.8 [64.6..80.4] cv 10% n=5 | 2.18 [2.08..2.39] cv 5% n=5 | 0.03 |
| start time ms | 20.5 [19.3..20.8] cv 3% n=5 | 9343 [9196..9592] cv 2% n=5 | 455.75 |
| update visible after ms | 2.4 [1.5..6.7] cv 71% n=5 | 697.1 [658.4..811.4] cv 9% n=5 | 290.46 |
| memory after start kB (cgroup) | 20940 [19700..21740] cv 4% n=5 | 1667316 [1664728..1668936] cv 0% n=5 | 79.62 |
| memory after load kB (cgroup) | 1329428 [1329132..1331172] cv 0% n=5 | 1698560 [1698140..1699036] cv 0% n=5 | 1.28 |
|   of which anon kB | 47144 [46844..49272] cv 3% n=5 | 64628 [64276..64832] cv 0% n=5 | 1.37 |
|   of which page cache kB | 825784 [825784..825784] cv 0% n=5 | 1005012 [1005012..1005012] cv 0% n=5 | 1.22 |
|   of which kernel slab kB | 451827 [451817..451832] cv 0% n=5 | 624891 [624874..624901] cv 0% n=5 | 1.38 |
| processes PSS after load kB | 45268 [45066..45523] cv 0% n=5 | 60778 [60508..61165] cv 0% n=5 | 1.34 |
| memory after update kB (cgroup) | 1331176 [1329132..1331892] cv 0% n=5 | 1667208 [1665032..1667828] cv 0% n=5 | 1.25 |
|   of which anon kB | 49168 [46844..49276] cv 2% n=5 | 33292 [31264..33552] cv 4% n=5 | 0.68 |
| peak memory kB (cgroup) | 1331296 [1329684..1331892] cv 0% n=5 | 1701916 [1699308..1704744] cv 0% n=5 | 1.28 |

## Runs that overlapped other containers

none

## Errors during load

- small disk positions_socket_errors: 275
- small disk caps_socket_errors: 2
- small disk tree_socket_errors: 14
- small ram positions_socket_errors: 3
- small ram caps_socket_errors: 37
- small ram tree_socket_errors: 18
- large disk positions_socket_errors: 45
- large disk caps_socket_errors: 2
- large disk tree_socket_errors: 6
- large ram positions_socket_errors: 103
- large ram caps_socket_errors: 18
- large ram tree_socket_errors: 2

## Byte comparison, small

```
requests: 29787
servers: positions-bench-elm-disk-small positions-bench-elm-ram-small (baseline positions-bench-elm-disk-small)
status counts (baseline): 200=29268, 403=2, 404=514, 405=3
baseline body bytes: 3789891
baseline sha256 of all responses: f8ac4127f24689fcf6478cb95b67c37990b6986c53985cd47c5c9738f53f0f3e
mismatches: 0
```

## Byte comparison, large

```
requests: 275091
servers: positions-bench-elm-disk-large positions-bench-elm-ram-large (baseline positions-bench-elm-disk-large)
status counts (baseline): 200=274572, 403=2, 404=514, 405=3
baseline body bytes: 37238629
baseline sha256 of all responses: ffb05ca87d8dd8fd982fdae1ab752a0ea5797df584f418403d83b50945fd6bf4
mismatches: 0
```
