# Results

```
date: 2026-11-15T23:09:42Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: msgpack (byte comparison: disk mmap msgpack)
sizes: large-v3
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-v3-msgzone-oak positions-exp-client-oak
other containers at start: positions-p99-elm-build-msgpack-large-v3 positions-p99-elm-client
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 5
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of msgpack.

## large-v3

| metric | msgpack |  |
|---|---|
| /positions req/s | 86886 [86026..88088] cv 1% n=5 |  |
| /positions p50 ms | 0.351 [0.347..0.354] cv 1% n=5 |  |
| /positions p99 ms | 2.06 [1.87..2.14] cv 5% n=5 |  |
| /italiancaps req/s | 105314 [103116..106917] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.289 [0.284..0.294] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.975 [0.899..1.05] cv 7% n=5 |  |
| /tree (province) req/s | 22879 [22677..22998] cv 1% n=5 |  |
| /tree (province) p50 ms | 1.38 [1.37..1.39] cv 1% n=5 |  |
| /tree (province) p99 ms | 2.59 [2.38..2.63] cv 4% n=5 |  |
| start time ms | 23.9 [23.5..25.4] cv 3% n=5 |  |
| update visible after ms | 15165 [14200..15402] cv 4% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 27.5 [22.4..29.8] cv 10% n=5 |  |
| data file size kB | 18446 [18446..18446] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 1156 [1148..1185] cv 1% n=5 |  |
| memory after start kB (cgroup) | 31544 [29216..33540] cv 5% n=5 |  |
| memory after load kB (cgroup) | 46608 [46400..48908] cv 3% n=5 |  |
|   of which anon kB | 13616 [13588..15676] cv 8% n=5 |  |
|   of which page cache kB | 27320 [27168..27452] cv 0% n=5 |  |
|   of which kernel slab kB | 1839 [1831..1845] cv 0% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 31334 [31311..31404] cv 0% n=5 |  |
| memory after update kB (cgroup) | 2281544 [2279008..2282060] cv 0% n=5 |  |
|   of which anon kB | 9044 [6992..9056] cv 14% n=5 |  |
| peak memory kB (cgroup) | 2467224 [2467108..2468224] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 17596 [15452..17904] cv 7% n=5 |  |
|   of which anon kB | 9048 [7000..9284] cv 13% n=5 |  |
|   of which kernel slab kB | 1331 [1316..1339] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 7383 [7381..7464] cv 0% n=5 |  |

## Runs that overlapped other containers

none

## Errors during load

- large-v3 msgpack positions_socket_errors: 10
- large-v3 msgpack caps_socket_errors: 8

## Byte comparison, large-v3

```
requests: 176349
servers: positions-exp-oak-disk-large-v3 positions-exp-oak-mmap-large-v3 positions-exp-oak-msgpack-large-v3 (baseline positions-exp-oak-disk-large-v3)
accept-language: (none)
status counts (baseline): 200=176339, 403=2, 404=6, 405=2
baseline body bytes: 2051132
baseline sha256 of all responses: 99efc45c8da424d0cbc1c4e2c52ed8f9df69096af8121143720d0bc25c623896
mismatches: 0
```
