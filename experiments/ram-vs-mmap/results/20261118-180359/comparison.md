# msgpack: 20261118-180359 compared with 20261116-000641

Each cell: median [min..max] over the runs. Change: new median / old median - 1.
Spread: "separate" when the new min..max does not overlap the old min..max,
so the change is larger than the run to run spread; "overlap" otherwise.

## large-v3 (new) against large-v3 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 86886 [86026..88088] | 84270 [67549..85840] | -3.0% | separate |
| /positions p50 ms | 0.351 [0.347..0.354] | 0.363 [0.356..0.448] | +3.4% | separate |
| /positions p99 ms | 2.06 [1.87..2.14] | 1.99 [1.89..2.25] | -3.4% | overlap |
| /italiancaps req/s | 105314 [103116..106917] | 101774 [95489..103912] | -3.4% | overlap |
| /italiancaps p50 ms | 0.289 [0.284..0.294] | 0.299 [0.294..0.315] | +3.5% | overlap |
| /italiancaps p99 ms | 0.975 [0.899..1.05] | 1.07 [0.865..1.36] | +9.3% | overlap |
| /tree (province) req/s | 22879 [22677..22998] | 22607 [22512..22806] | -1.2% | overlap |
| /tree (province) p50 ms | 1.38 [1.37..1.39] | 1.39 [1.39..1.4] | +0.9% | overlap |
| /tree (province) p99 ms | 2.59 [2.38..2.63] | 2.48 [2.36..2.54] | -4.4% | overlap |
| start time ms | 23.9 [23.5..25.4] | 26.5 [25.0..31.2] | +10.9% | overlap |
| update visible after ms | 15165 [14200..15402] | 14524 [14379..15452] | -4.2% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 27.5 [22.4..29.8] | 21.9 [20.8..24.0] | -20.4% | overlap |
| data file size kB | 18446 [18446..18446] | 18446 [18446..18446] | +0.0% | overlap |
| data file build time ms (warm cache, server CPUs) | 1156 [1148..1185] | 1256 [1240..1388] | +8.6% | separate |
| memory after start kB (cgroup) | 31544 [29216..33540] | 31004 [25456..31432] | -1.7% | overlap |
| memory after load kB (cgroup) | 46608 [46400..48908] | 48632 [46308..49468] | +4.3% | overlap |
| memory after load kB (cgroup): of which anon kB | 13616 [13588..15676] | 15760 [13512..15944] | +15.7% | overlap |
| memory after load kB (cgroup): of which page cache kB | 27320 [27168..27452] | 27172 [27152..27428] | -0.5% | overlap |
| memory after load kB (cgroup): of which kernel slab kB | 1839 [1831..1845] | 1832 [1832..1898] | -0.4% | overlap |
| server processes after load kB (PSS, shared pages once) | 31334 [31311..31404] | 31287 [31240..31388] | -0.1% | overlap |
| memory after update kB (cgroup) | 2281544 [2279008..2282060] | 2279172 [2211160..2281832] | -0.1% | overlap |
| memory after update kB (cgroup): of which anon kB | 9044 [6992..9056] | 9048 [2848..11232] | +0.0% | overlap |
| peak memory kB (cgroup) | 2467224 [2467108..2468224] | 2467728 [2394732..2468016] | +0.0% | overlap |
| container after cache reclaim kB (cgroup) | 17596 [15452..17904] | 15712 [15584..17688] | -10.7% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 9048 [7000..9284] | 7008 [6992..9044] | -22.5% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1331 [1316..1339] | 1339 [1330..1400] | +0.6% | overlap |
| server processes after reclaim kB (PSS) | 7383 [7381..7464] | 7388 [6935..7423] | +0.1% | overlap |

## Largest changes

Only changes larger than the run to run spread ("separate"), largest first.

| new | old | metric | change |
|---|---|---|---|
| large-v3 | large-v3 | data file build time ms (warm cache, server CPUs) | +8.6% |
| large-v3 | large-v3 | /positions p50 ms | +3.4% |
| large-v3 | large-v3 | /positions req/s | -3.0% |
