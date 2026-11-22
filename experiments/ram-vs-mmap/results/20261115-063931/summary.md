# Results

```
date: 2026-11-15T05:40:33Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: msgpack (byte comparison: disk msgpack)
sizes: small small-v2 large-v2
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-v2-oak positions-exp-client-oak
other containers at start: positions-bench-oak-ram-small positions-bench-oak-disk-small
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 0
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of msgpack.

## small

| metric | msgpack |  |
|---|---|
| /positions req/s | 75849 [73312..76884] cv 2% n=5 |  |
| /positions p50 ms | 0.401 [0.398..0.415] cv 2% n=5 |  |
| /positions p99 ms | 3.8 [3.44..4.83] cv 13% n=5 |  |
| /italiancaps req/s | 106143 [103385..106610] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.287 [0.286..0.295] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.881 [0.853..0.959] cv 5% n=5 |  |
| /tree (province) req/s | 43164 [42539..43289] cv 1% n=5 |  |
| /tree (province) p50 ms | 0.725 [0.722..0.733] cv 1% n=5 |  |
| /tree (province) p99 ms | 3.96 [3.31..6.28] cv 26% n=5 |  |
| start time ms | 22.1 [21.3..24.8] cv 6% n=5 |  |
| update visible after ms | 2064 [1068..2078] cv 33% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 24.2 [18.0..1035] cv 130% n=5 |  |
| data file size kB | 918.7 [918.7..918.7] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 88.7 [87.1..92.9] cv 3% n=5 |  |
| memory after start kB (cgroup) | 23036 [21240..23820] cv 5% n=5 |  |
| memory after load kB (cgroup) | 26364 [25924..30052] cv 6% n=5 |  |
|   of which anon kB | 11052 [10968..15052] cv 15% n=5 |  |
|   of which page cache kB | 9456 [9444..9460] cv 0% n=5 |  |
|   of which kernel slab kB | 1727 [1722..1731] cv 0% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 11324 [11251..11326] cv 0% n=5 |  |
| memory after update kB (cgroup) | 188180 [186228..188996] cv 1% n=5 |  |
|   of which anon kB | 9056 [7008..9288] cv 11% n=5 |  |
| peak memory kB (cgroup) | 195744 [195380..195872] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 17320 [15008..17432] cv 6% n=5 |  |
|   of which anon kB | 9060 [7008..9312] cv 11% n=5 |  |
|   of which kernel slab kB | 1287 [1278..1302] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 6906 [6803..6915] cv 1% n=5 |  |

## small-v2

| metric | msgpack |  |
|---|---|
| /positions req/s | 76634 [74508..77000] cv 1% n=5 |  |
| /positions p50 ms | 0.398 [0.396..0.41] cv 1% n=5 |  |
| /positions p99 ms | 3.59 [3.04..3.85] cv 8% n=5 |  |
| /italiancaps req/s | 105510 [102692..106488] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.289 [0.287..0.298] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.918 [0.826..0.941] cv 5% n=5 |  |
| /tree (province) req/s | 43094 [42598..43321] cv 1% n=5 |  |
| /tree (province) p50 ms | 0.724 [0.72..0.733] cv 1% n=5 |  |
| /tree (province) p99 ms | 4.19 [3.6..5.08] cv 13% n=5 |  |
| start time ms | 22.3 [22.3..22.8] cv 1% n=5 |  |
| update visible after ms | 2470 [2461..2472] cv 0% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 22.4 [19.1..1029] cv 202% n=5 |  |
| data file size kB | 914.2 [914.2..914.2] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 111.9 [107.6..112.3] cv 2% n=5 |  |
| memory after start kB (cgroup) | 23336 [17364..24132] cv 13% n=5 |  |
| memory after load kB (cgroup) | 27996 [25920..28452] cv 4% n=5 |  |
|   of which anon kB | 13092 [11056..13176] cv 7% n=5 |  |
|   of which page cache kB | 9440 [9436..9456] cv 0% n=5 |  |
|   of which kernel slab kB | 1721 [1713..1725] cv 0% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 11319 [11179..11327] cv 1% n=5 |  |
| memory after update kB (cgroup) | 245436 [243240..245508] cv 0% n=5 |  |
|   of which anon kB | 9052 [7224..9072] cv 9% n=5 |  |
| peak memory kB (cgroup) | 253140 [252756..253316] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 15360 [10824..16932] cv 17% n=5 |  |
|   of which anon kB | 7004 [2840..9056] cv 36% n=5 |  |
|   of which kernel slab kB | 1291 [1247..1295] cv 2% n=5 |  |
| server processes after reclaim kB (PSS) | 6628 [6587..6639] cv 0% n=5 |  |

## large-v2

| metric | msgpack |  |
|---|---|
| /positions req/s | 68755 [67186..69294] cv 1% n=5 |  |
| /positions p50 ms | 0.44 [0.438..0.453] cv 1% n=5 |  |
| /positions p99 ms | 6.49 [6.03..7.46] cv 9% n=5 |  |
| /italiancaps req/s | 104881 [102735..105752] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.291 [0.288..0.297] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.97 [0.923..0.996] cv 3% n=5 |  |
| /tree (province) req/s | 41223 [40692..41344] cv 1% n=5 |  |
| /tree (province) p50 ms | 0.758 [0.756..0.769] cv 1% n=5 |  |
| /tree (province) p99 ms | 3.59 [2.76..3.92] cv 13% n=5 |  |
| start time ms | 24.0 [23.5..24.6] cv 2% n=5 |  |
| update visible after ms | 14022 [13965..14970] cv 3% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 24.7 [19.0..1030] cv 200% n=5 |  |
| data file size kB | 9244 [9244..9244] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 1696 [1421..1778] cv 9% n=5 |  |
| memory after start kB (cgroup) | 30960 [30744..31188] cv 1% n=5 |  |
| memory after load kB (cgroup) | 36576 [34116..37012] cv 3% n=5 |  |
|   of which anon kB | 13088 [11052..13320] cv 8% n=5 |  |
|   of which page cache kB | 17768 [17768..17784] cv 0% n=5 |  |
|   of which kernel slab kB | 1741 [1738..1747] cv 0% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 19639 [19580..19647] cv 0% n=5 |  |
| memory after update kB (cgroup) | 2185684 [2184192..2217500] cv 1% n=5 |  |
|   of which anon kB | 9044 [7000..9064] cv 12% n=5 |  |
| peak memory kB (cgroup) | 2290664 [2288492..2315456] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 17660 [11668..17908] cv 17% n=5 |  |
|   of which anon kB | 9048 [2848..9276] cv 37% n=5 |  |
|   of which kernel slab kB | 1297 [1257..1305] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 7256 [7201..7473] cv 1% n=5 |  |

## Runs that overlapped other containers

none

## Errors during load

- small msgpack positions_socket_errors: 15
- small msgpack caps_socket_errors: 8
- small msgpack tree_socket_errors: 16
- small-v2 msgpack positions_socket_errors: 7
- small-v2 msgpack caps_socket_errors: 19
- small-v2 msgpack tree_socket_errors: 6
- large-v2 msgpack positions_socket_errors: 18
- large-v2 msgpack caps_socket_errors: 3
- large-v2 msgpack tree_socket_errors: 8

## Byte comparison, small

```
requests: 29787
servers: positions-exp-oak-disk-small positions-exp-oak-msgpack-small (baseline positions-exp-oak-disk-small)
status counts (baseline): 200=29268, 403=2, 404=514, 405=3
baseline body bytes: 3789891
baseline sha256 of all responses: f8ac4127f24689fcf6478cb95b67c37990b6986c53985cd47c5c9738f53f0f3e
mismatches: 0
```

## Byte comparison, small-v2

```
requests: 19771
servers: positions-exp-oak-disk-small-v2 positions-exp-oak-msgpack-small-v2 (baseline positions-exp-oak-disk-small-v2)
status counts (baseline): 200=19761, 403=2, 404=6, 405=2
baseline body bytes: 3246377
baseline sha256 of all responses: 20dd958c8378cdb7babdd46ed1d082e843f379308429d2346d0e73179794c20e
mismatches: 0
```

## Byte comparison, large-v2

```
requests: 179723
servers: positions-exp-oak-disk-large-v2 positions-exp-oak-msgpack-large-v2 (baseline positions-exp-oak-disk-large-v2)
status counts (baseline): 200=179713, 403=2, 404=6, 405=2
baseline body bytes: 32113856
baseline sha256 of all responses: dd1a3db00ee6cf0158f58d71d58e98a9fa50e4b2a13766510a4050056e4e6fa0
mismatches: 0
```
