# Results

```
date: 2026-11-15T21:14:40Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: mmap (byte comparison: disk msgpack mmap)
sizes: large-v3
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-v3-mmap-oak positions-exp-client-oak
other containers at start: 
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 0
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of mmap.

## large-v3

| metric | mmap |  |
|---|---|
| /positions req/s | 102731 [99480..103350] cv 2% n=5 |  |
| /positions p50 ms | 0.297 [0.296..0.302] cv 1% n=5 |  |
| /positions p99 ms | 0.957 [0.949..1.09] cv 7% n=5 |  |
| /italiancaps req/s | 106733 [105791..107858] cv 1% n=5 |  |
| /italiancaps p50 ms | 0.285 [0.283..0.289] cv 1% n=5 |  |
| /italiancaps p99 ms | 0.876 [0.857..0.924] cv 3% n=5 |  |
| /tree (province) req/s | 84448 [80486..84860] cv 2% n=5 |  |
| /tree (province) p50 ms | 0.361 [0.357..0.365] cv 1% n=5 |  |
| /tree (province) p99 ms | 2.57 [2.39..2.9] cv 8% n=5 |  |
| start time ms | 25.8 [24.8..31.1] cv 10% n=5 |  |
| update visible after ms | 16533 [16522..16602] cv 0% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 61.1 [60.1..64.9] cv 4% n=5 |  |
| data file size kB | 222272 [222272..222272] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 2372 [2341..2384] cv 1% n=5 |  |
| memory after start kB (cgroup) | 37428 [37068..39204] cv 3% n=5 |  |
| memory after load kB (cgroup) | 207600 [206864..210596] cv 1% n=5 |  |
|   of which anon kB | 9740 [7312..11860] cv 19% n=5 |  |
|   of which page cache kB | 191768 [191580..191788] cv 0% n=5 |  |
|   of which kernel slab kB | 2171 [2157..2341] cv 4% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 103191 [103111..105183] cv 1% n=5 |  |
| memory after update kB (cgroup) | 2656104 [2649524..2656332] cv 0% n=5 |  |
|   of which anon kB | 9008 [2808..9260] cv 37% n=5 |  |
| peak memory kB (cgroup) | 3628996 [3625928..3635388] cv 0% n=5 |  |
| container after cache reclaim kB (cgroup) | 17700 [15340..19456] cv 8% n=5 |  |
|   of which anon kB | 9016 [6968..11024] cv 16% n=5 |  |
|   of which kernel slab kB | 1314 [1304..1324] cv 1% n=5 |  |
| server processes after reclaim kB (PSS) | 7446 [7270..7463] cv 1% n=5 |  |

## Runs that overlapped other containers

none

## Errors during load

- large-v3 mmap positions_socket_errors: 1
- large-v3 mmap caps_socket_errors: 39

## Byte comparison, large-v3

```
requests: 176349
servers: positions-exp-oak-disk-large-v3 positions-exp-oak-msgpack-large-v3 positions-exp-oak-mmap-large-v3 (baseline positions-exp-oak-disk-large-v3)
accept-language: (none)
status counts (baseline): 200=176339, 403=2, 404=6, 405=2
baseline body bytes: 2051132
baseline sha256 of all responses: 99efc45c8da424d0cbc1c4e2c52ed8f9df69096af8121143720d0bc25c623896
mismatches: 0
```
