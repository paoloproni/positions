# Results

```
date: 2026-11-18T17:04:01Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: msgpack (byte comparison: disk mmap msgpack)
sizes: large-v3
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-v3-msgzone-oak positions-exp-client-oak
other containers at start: 
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 2
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of msgpack.

## large-v3

| metric | msgpack |  |
|---|---|
| /positions req/s | 84270 [67549..85840] cv 10% n=5 |  |
| /positions p50 ms | 0.363 [0.356..0.448] cv 10% n=5 |  |
| /positions p99 ms | 1.99 [1.89..2.25] cv 9% n=5 |  |
| /italiancaps req/s | 101774 [95489..103912] cv 3% n=5 |  |
| /italiancaps p50 ms | 0.299 [0.294..0.315] cv 3% n=5 |  |
| /italiancaps p99 ms | 1.07 [0.865..1.36] cv 18% n=5 |  |
| /tree (province) req/s | 22607 [22512..22806] cv 1% n=5 |  |
| /tree (province) p50 ms | 1.39 [1.39..1.4] cv 0% n=5 |  |
| /tree (province) p99 ms | 2.48 [2.36..2.54] cv 3% n=5 |  |
| start time ms | 26.5 [25.0..31.2] cv 9% n=5 |  |
| update visible after ms | 14524 [14379..15452] cv 3% n=5 |  |
| update with a file built elsewhere (copy, rename, restart) ms | 21.9 [20.8..24.0] cv 6% n=5 |  |
| data file size kB | 18446 [18446..18446] cv 0% n=5 |  |
| data file build time ms (warm cache, server CPUs) | 1256 [1240..1388] cv 5% n=5 |  |
| memory after start kB (cgroup) | 31004 [25456..31432] cv 9% n=5 |  |
| memory after load kB (cgroup) | 48632 [46308..49468] cv 2% n=5 |  |
|   of which anon kB | 15760 [13512..15944] cv 7% n=5 |  |
|   of which page cache kB | 27172 [27152..27428] cv 0% n=5 |  |
|   of which kernel slab kB | 1832 [1832..1898] cv 2% n=5 |  |
| server processes after load kB (PSS, shared pages once) | 31287 [31240..31388] cv 0% n=5 |  |
| memory after update kB (cgroup) | 2279172 [2211160..2281832] cv 1% n=5 |  |
|   of which anon kB | 9048 [2848..11232] cv 40% n=5 |  |
| peak memory kB (cgroup) | 2467728 [2394732..2468016] cv 1% n=5 |  |
| container after cache reclaim kB (cgroup) | 15712 [15584..17688] cv 6% n=5 |  |
|   of which anon kB | 7008 [6992..9044] cv 12% n=5 |  |
|   of which kernel slab kB | 1339 [1330..1400] cv 2% n=5 |  |
| server processes after reclaim kB (PSS) | 7388 [6935..7423] cv 3% n=5 |  |

## Runs that overlapped other containers

none

## Errors during load

- large-v3 msgpack positions_socket_errors: 12
- large-v3 msgpack caps_socket_errors: 10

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
