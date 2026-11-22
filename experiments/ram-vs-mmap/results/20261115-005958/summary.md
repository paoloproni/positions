# Results

```
date: 2026-11-15T00:00:00Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: ram (byte comparison: ram)
sizes: large
runs: 1, duration: 10s, warmup: 3s, wrk: -t4 -c32
other containers at start: ram-vs-mmap-oak-client positions-bench-oak-ram-small positions-bench-oak-disk-small
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of ram.

## large

| metric | ram |  |
|---|---|
| /positions req/s | 97277 [97277..97277] cv 0% n=1 |  |
| /positions p50 ms | 0.314 [0.314..0.314] cv 0% n=1 |  |
| /positions p99 ms | 1.3 [1.3..1.3] cv 0% n=1 |  |
| /italiancaps req/s | 102270 [102270..102270] cv 0% n=1 |  |
| /italiancaps p50 ms | 0.298 [0.298..0.298] cv 0% n=1 |  |
| /italiancaps p99 ms | 0.991 [0.991..0.991] cv 0% n=1 |  |
| /tree (province) req/s | 30434 [30434..30434] cv 0% n=1 |  |
| /tree (province) p50 ms | 1.03 [1.03..1.03] cv 0% n=1 |  |
| /tree (province) p99 ms | 3.87 [3.87..3.87] cv 0% n=1 |  |
| start time ms | 9077 [9077..9077] cv 0% n=1 |  |
| update visible after ms | 703.7 [703.7..703.7] cv 0% n=1 |  |
| memory after start kB (cgroup) | 1669676 [1669676..1669676] cv 0% n=1 |  |
| memory after load kB (cgroup) | 1698724 [1698724..1698724] cv 0% n=1 |  |
|   of which anon kB | 62432 [62432..62432] cv 0% n=1 |  |
|   of which page cache kB | 1007792 [1007792..1007792] cv 0% n=1 |  |
|   of which kernel slab kB | 624805 [624805..624805] cv 0% n=1 |  |
| server processes after load kB (PSS, shared pages once) | 60690 [60690..60690] cv 0% n=1 |  |
| memory after update kB (cgroup) | 1667848 [1667848..1667848] cv 0% n=1 |  |
|   of which anon kB | 31244 [31244..31244] cv 0% n=1 |  |
| peak memory kB (cgroup) | 1702772 [1702772..1702772] cv 0% n=1 |  |
| container after cache reclaim kB (cgroup) | 38132 [38132..38132] cv 0% n=1 |  |
|   of which anon kB | 31260 [31260..31260] cv 0% n=1 |  |
|   of which kernel slab kB | 1237 [1237..1237] cv 0% n=1 |  |
| server processes after reclaim kB (PSS) | 29498 [29498..29498] cv 0% n=1 |  |

## Runs that overlapped other containers

none

## Errors during load

- large ram tree_socket_errors: 23
