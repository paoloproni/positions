# msgpack: 20261116-000641 compared with 20261115-174615

Each cell: median [min..max] over the runs. Change: new median / old median - 1.
Spread: "separate" when the new min..max does not overlap the old min..max,
so the change is larger than the run to run spread; "overlap" otherwise.

## large-v3 (new) against large-v3 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 57620 [57410..58275] | 86886 [86026..88088] | +50.8% | separate |
| /positions p50 ms | 0.527 [0.521..0.528] | 0.351 [0.347..0.354] | -33.4% | separate |
| /positions p99 ms | 9.68 [8.64..12.0] | 2.06 [1.87..2.14] | -78.7% | separate |
| /italiancaps req/s | 104206 [103655..105147] | 105314 [103116..106917] | +1.1% | overlap |
| /italiancaps p50 ms | 0.293 [0.29..0.295] | 0.289 [0.284..0.294] | -1.4% | overlap |
| /italiancaps p99 ms | 0.926 [0.901..0.98] | 0.975 [0.899..1.05] | +5.3% | overlap |
| /tree (province) req/s | 21990 [21870..22084] | 22879 [22677..22998] | +4.0% | separate |
| /tree (province) p50 ms | 1.44 [1.43..1.44] | 1.38 [1.37..1.39] | -3.9% | separate |
| /tree (province) p99 ms | 2.38 [2.3..2.84] | 2.59 [2.38..2.63] | +8.9% | overlap |
| start time ms | 25.5 [24.4..28.4] | 23.9 [23.5..25.4] | -6.3% | overlap |
| update visible after ms | 14593 [14361..15478] | 15165 [14200..15402] | +3.9% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 28.2 [20.0..30.0] | 27.5 [22.4..29.8] | -2.5% | overlap |
| data file size kB | 16631 [16631..16631] | 18446 [18446..18446] | +10.9% | separate |
| data file build time ms (warm cache, server CPUs) | 1330 [1297..2540] | 1156 [1148..1185] | -13.1% | separate |
| memory after start kB (cgroup) | 31040 [29132..32716] | 31544 [29216..33540] | +1.6% | overlap |
| memory after load kB (cgroup) | 45344 [39356..45828] | 46608 [46400..48908] | +2.8% | separate |
| memory after load kB (cgroup): of which anon kB | 15052 [8792..15264] | 13616 [13588..15676] | -9.5% | overlap |
| memory after load kB (cgroup): of which page cache kB | 25020 [25020..25456] | 27320 [27168..27452] | +9.2% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1762 [1727..1784] | 1839 [1831..1845] | +4.4% | separate |
| server processes after load kB (PSS, shared pages once) | 29008 [28853..29054] | 31334 [31311..31404] | +8.0% | separate |
| memory after update kB (cgroup) | 2277364 [2275360..2277900] | 2281544 [2279008..2282060] | +0.2% | separate |
| memory after update kB (cgroup): of which anon kB | 9060 [6996..9068] | 9044 [6992..9056] | -0.2% | overlap |
| peak memory kB (cgroup) | 2447484 [2446928..2447704] | 2467224 [2467108..2468224] | +0.8% | separate |
| container after cache reclaim kB (cgroup) | 17100 [10592..17256] | 17596 [15452..17904] | +2.9% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 9048 [2848..9284] | 9048 [7000..9284] | +0.0% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1289 [1253..1298] | 1331 [1316..1339] | +3.3% | separate |
| server processes after reclaim kB (PSS) | 6954 [6937..7131] | 7383 [7381..7464] | +6.2% | separate |

## Largest changes

Only changes larger than the run to run spread ("separate"), largest first.

| new | old | metric | change |
|---|---|---|---|
| large-v3 | large-v3 | /positions p99 ms | -78.7% |
| large-v3 | large-v3 | /positions req/s | +50.8% |
| large-v3 | large-v3 | /positions p50 ms | -33.4% |
| large-v3 | large-v3 | data file build time ms (warm cache, server CPUs) | -13.1% |
| large-v3 | large-v3 | data file size kB | +10.9% |
| large-v3 | large-v3 | memory after load kB (cgroup): of which page cache kB | +9.2% |
| large-v3 | large-v3 | server processes after load kB (PSS, shared pages once) | +8.0% |
| large-v3 | large-v3 | server processes after reclaim kB (PSS) | +6.2% |
| large-v3 | large-v3 | memory after load kB (cgroup): of which kernel slab kB | +4.4% |
| large-v3 | large-v3 | /tree (province) req/s | +4.0% |
| large-v3 | large-v3 | /tree (province) p50 ms | -3.9% |
| large-v3 | large-v3 | container after cache reclaim kB (cgroup): of which kernel slab kB | +3.3% |
| large-v3 | large-v3 | memory after load kB (cgroup) | +2.8% |
| large-v3 | large-v3 | peak memory kB (cgroup) | +0.8% |
| large-v3 | large-v3 | memory after update kB (cgroup) | +0.2% |
