# Results

```
date: 2026-11-15T16:48:21Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: msgpack (byte comparison: disk msgpack)
sizes: small-v2 small-v3 large-v3
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-v3-oak positions-exp-client-oak
other containers at start: positions-exp-elm-msgpack-small-v3 positions-exp-elm-disk-small-v3 positions-exp-elm-client
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 1
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of msgpack.

## small-v2

| metric | msgpack |  |
|---|---|
| /positions req/s | 76423 [75368..77458] cv 1% n=5 |  |
| /positions p50 ms | 0.4 [0.393..0.404] cv 1% n=5 |  |
| /positions p99 ms | 3.85 [3.71..4.33] cv 6% n=5 |  |
| /italiancaps req/s | 105268 [103680..107140] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.29 [0.285..0.294] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.932 [0.919..0.948] cv 1% n=5 |  |
| /tree (province) req/s | 42998 [42535..43205] cv 1% n=5 |  |
| /tree (province) p50 ms | 0.727 [0.722..0.732] cv 1% n=5 |  |
| /tree (province) p99 ms | 4.35 [3.71..4.64] cv 9% n=5 |  |
| start time ms | 24.4 [23.8..26.8] cv 6% n=5 |  |
| update visible after ms | 1470 [1448..2478] cv 30% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 25.2 [15.5..26.0] cv 23% n=5 |  |
| data file size kB | 914.2 [914.2..914.2] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 126.6 [119.5..139.1] cv 6% n=5 |  |
| memory after start kB (cgroup) | 21740 [17872..23780] cv 10% n=5 |  |
| memory after load kB (cgroup) | 25868 [21640..28004] cv 10% n=5 |  |
|   of which anon kB | 11256 [6820..13108] cv 23% n=5 |  |
|   of which page cache kB | 9308 [9300..9452] cv 1% n=5 |  |
|   of which kernel slab kB | 1727 [1685..1741] cv 1% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 11383 [11319..11402] cv 0% n=5 |  |
| memory after update kB (cgroup) | 245676 [240888..247680] cv 1% n=5 |  |
|   of which anon kB | 7228 [2840..9060] cv 36% n=5 |  |
| peak memory kB (cgroup) | 255952 [255892..256164] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 16512 [14620..16848] cv 6% n=5 |  |
|   of which anon kB | 9068 [7008..9300] cv 11% n=5 |  |
|   of which kernel slab kB | 1293 [1275..1304] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 6709 [6701..6714] cv 0% n=5 |  |

## small-v3

| metric | msgpack |  |
|---|---|
| /positions req/s | 64304 [63526..64757] cv 1% n=5 |  |
| /positions p50 ms | 0.473 [0.469..0.477] cv 1% n=5 |  |
| /positions p99 ms | 8.74 [8.47..8.96] cv 2% n=5 |  |
| /italiancaps req/s | 105846 [103132..106717] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.288 [0.286..0.296] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.941 [0.822..1.01] cv 8% n=5 |  |
| /tree (province) req/s | 22741 [22547..22805] cv 0% n=5 |  |
| /tree (province) p50 ms | 1.39 [1.39..1.4] cv 0% n=5 |  |
| /tree (province) p99 ms | 2.29 [2.12..2.5] cv 6% n=5 |  |
| start time ms | 26.6 [23.9..29.0] cv 8% n=5 |  |
| update visible after ms | 2480 [1478..2496] cv 27% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 20.8 [17.8..25.8] cv 15% n=5 |  |
| data file size kB | 1652 [1652..1652] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 140.6 [137.9..150.7] cv 4% n=5 |  |
| memory after start kB (cgroup) | 24528 [22520..26624] cv 6% n=5 |  |
| memory after load kB (cgroup) | 30732 [28452..31236] cv 4% n=5 |  |
|   of which anon kB | 14828 [12752..15152] cv 7% n=5 |  |
|   of which page cache kB | 10180 [10036..10356] cv 2% n=5 |  |
|   of which kernel slab kB | 1739 [1724..1745] cv 1% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 13862 [13838..13952] cv 0% n=5 |  |
| memory after update kB (cgroup) | 249248 [246860..249664] cv 0% n=5 |  |
|   of which anon kB | 9060 [7008..9300] cv 11% n=5 |  |
| peak memory kB (cgroup) | 265216 [264988..265492] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 16348 [10168..16576] cv 18% n=5 |  |
|   of which anon kB | 9060 [2844..9068] cv 36% n=5 |  |
|   of which kernel slab kB | 1271 [1239..1285] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 6759 [6630..6761] cv 1% n=5 |  |

## large-v3

| metric | msgpack |  |
|---|---|
| /positions req/s | 57620 [57410..58275] cv 1% n=5 |  |
| /positions p50 ms | 0.527 [0.521..0.528] cv 1% n=5 |  |
| /positions p99 ms | 9.68 [8.64..12.0] cv 15% n=5 |  |
| /italiancaps req/s | 104206 [103655..105147] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.293 [0.29..0.295] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.926 [0.901..0.98] cv 3% n=5 |  |
| /tree (province) req/s | 21990 [21870..22084] cv 0% n=5 |  |
| /tree (province) p50 ms | 1.44 [1.43..1.44] cv 0% n=5 |  |
| /tree (province) p99 ms | 2.38 [2.3..2.84] cv 9% n=5 |  |
| start time ms | 25.5 [24.4..28.4] cv 7% n=5 |  |
| update visible after ms | 14593 [14361..15478] cv 4% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 28.2 [20.0..30.0] cv 15% n=5 |  |
| data file size kB | 16631 [16631..16631] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 1330 [1297..2540] cv 33% n=5 |  |
| memory after start kB (cgroup) | 31040 [29132..32716] cv 4% n=5 |  |
| memory after load kB (cgroup) | 45344 [39356..45828] cv 6% n=5 |  |
|   of which anon kB | 15052 [8792..15264] cv 20% n=5 |  |
|   of which page cache kB | 25020 [25020..25456] cv 1% n=5 |  |
|   of which kernel slab kB | 1762 [1727..1784] cv 1% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 29008 [28853..29054] cv 0% n=5 |  |
| memory after update kB (cgroup) | 2277364 [2275360..2277900] cv 0% n=5 |  |
|   of which anon kB | 9060 [6996..9068] cv 11% n=5 |  |
| peak memory kB (cgroup) | 2447484 [2446928..2447704] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 17100 [10592..17256] cv 19% n=5 |  |
|   of which anon kB | 9048 [2848..9284] cv 37% n=5 |  |
|   of which kernel slab kB | 1289 [1253..1298] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 6954 [6937..7131] cv 1% n=5 |  |

## Runs that overlapped other containers

none

## Errors during load

- small-v2 msgpack positions_socket_errors: 3
- small-v2 msgpack caps_socket_errors: 6
- small-v2 msgpack tree_socket_errors: 18
- small-v3 msgpack positions_socket_errors: 18
- small-v3 msgpack caps_socket_errors: 8
- small-v3 msgpack tree_socket_errors: 1
- large-v3 msgpack positions_socket_errors: 27
- large-v3 msgpack caps_socket_errors: 8
- large-v3 msgpack tree_socket_errors: 6

## Byte comparison, small-v2

```
requests: 19771
servers: positions-exp-oak-disk-small-v2 positions-exp-oak-msgpack-small-v2 (baseline positions-exp-oak-disk-small-v2)
status counts (baseline): 200=19761, 403=2, 404=6, 405=2
baseline body bytes: 3246377
baseline sha256 of all responses: 20dd958c8378cdb7babdd46ed1d082e843f379308429d2346d0e73179794c20e
mismatches: 0
```

## Byte comparison, small-v3

```
requests: 17632
servers: positions-exp-oak-disk-small-v3 positions-exp-oak-msgpack-small-v3 (baseline positions-exp-oak-disk-small-v3)
status counts (baseline): 200=17622, 403=2, 404=6, 405=2
baseline body bytes: 207530
baseline sha256 of all responses: 9c0bb92d515da37dd7405d0987f0f0045224b150c7d0545b9940b29a3f7042a3
mismatches: 0
```

## Byte comparison, large-v3

```
requests: 176349
servers: positions-exp-oak-disk-large-v3 positions-exp-oak-msgpack-large-v3 (baseline positions-exp-oak-disk-large-v3)
status counts (baseline): 200=176339, 403=2, 404=6, 405=2
baseline body bytes: 2051132
baseline sha256 of all responses: 99efc45c8da424d0cbc1c4e2c52ed8f9df69096af8121143720d0bc25c623896
mismatches: 0
```
