# mmap (new) and msgpack (old): 20261115-221438 compared with 20261115-174615

Each cell: median [min..max] over the runs. Change: new median / old median - 1.
Spread: "separate" when the new min..max does not overlap the old min..max,
so the change is larger than the run to run spread; "overlap" otherwise.

## large-v3 (new) against large-v3 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 57620 [57410..58275] | 102731 [99480..103350] | +78.3% | separate |
| /positions p50 ms | 0.527 [0.521..0.528] | 0.297 [0.296..0.302] | -43.6% | separate |
| /positions p99 ms | 9.68 [8.64..12.0] | 0.957 [0.949..1.09] | -90.1% | separate |
| /italiancaps req/s | 104206 [103655..105147] | 106733 [105791..107858] | +2.4% | separate |
| /italiancaps p50 ms | 0.293 [0.29..0.295] | 0.285 [0.283..0.289] | -2.7% | separate |
| /italiancaps p99 ms | 0.926 [0.901..0.98] | 0.876 [0.857..0.924] | -5.4% | overlap |
| /tree (province) req/s | 21990 [21870..22084] | 84448 [80486..84860] | +284.0% | separate |
| /tree (province) p50 ms | 1.44 [1.43..1.44] | 0.361 [0.357..0.365] | -74.9% | separate |
| /tree (province) p99 ms | 2.38 [2.3..2.84] | 2.57 [2.39..2.9] | +7.8% | overlap |
| start time ms | 25.5 [24.4..28.4] | 25.8 [24.8..31.1] | +1.2% | overlap |
| update visible after ms | 14593 [14361..15478] | 16533 [16522..16602] | +13.3% | separate |
| update with a file built elsewhere (copy, rename, restart) ms | 28.2 [20.0..30.0] | 61.1 [60.1..64.9] | +116.7% | separate |
| data file size kB | 16631 [16631..16631] | 222272 [222272..222272] | +1236.5% | separate |
| data file build time ms (warm cache, server CPUs) | 1330 [1297..2540] | 2372 [2341..2384] | +78.3% | overlap |
| memory after start kB (cgroup) | 31040 [29132..32716] | 37428 [37068..39204] | +20.6% | separate |
| memory after load kB (cgroup) | 45344 [39356..45828] | 207600 [206864..210596] | +357.8% | separate |
| memory after load kB (cgroup): of which anon kB | 15052 [8792..15264] | 9740 [7312..11860] | -35.3% | overlap |
| memory after load kB (cgroup): of which page cache kB | 25020 [25020..25456] | 191768 [191580..191788] | +666.5% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1762 [1727..1784] | 2171 [2157..2341] | +23.2% | separate |
| server processes after load kB (PSS, shared pages once) | 29008 [28853..29054] | 103191 [103111..105183] | +255.7% | separate |
| memory after update kB (cgroup) | 2277364 [2275360..2277900] | 2656104 [2649524..2656332] | +16.6% | separate |
| memory after update kB (cgroup): of which anon kB | 9060 [6996..9068] | 9008 [2808..9260] | -0.6% | overlap |
| peak memory kB (cgroup) | 2447484 [2446928..2447704] | 3628996 [3625928..3635388] | +48.3% | separate |
| container after cache reclaim kB (cgroup) | 17100 [10592..17256] | 17700 [15340..19456] | +3.5% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 9048 [2848..9284] | 9016 [6968..11024] | -0.4% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1289 [1253..1298] | 1314 [1304..1324] | +1.9% | separate |
| server processes after reclaim kB (PSS) | 6954 [6937..7131] | 7446 [7270..7463] | +7.1% | separate |

## Largest changes

Only changes larger than the run to run spread ("separate"), largest first.

| new | old | metric | change |
|---|---|---|---|
| large-v3 | large-v3 | data file size kB | +1236.5% |
| large-v3 | large-v3 | memory after load kB (cgroup): of which page cache kB | +666.5% |
| large-v3 | large-v3 | memory after load kB (cgroup) | +357.8% |
| large-v3 | large-v3 | /tree (province) req/s | +284.0% |
| large-v3 | large-v3 | server processes after load kB (PSS, shared pages once) | +255.7% |
| large-v3 | large-v3 | update with a file built elsewhere (copy, rename, restart) ms | +116.7% |
| large-v3 | large-v3 | /positions p99 ms | -90.1% |
| large-v3 | large-v3 | /positions req/s | +78.3% |
| large-v3 | large-v3 | /tree (province) p50 ms | -74.9% |
| large-v3 | large-v3 | peak memory kB (cgroup) | +48.3% |
| large-v3 | large-v3 | /positions p50 ms | -43.6% |
| large-v3 | large-v3 | memory after load kB (cgroup): of which kernel slab kB | +23.2% |
| large-v3 | large-v3 | memory after start kB (cgroup) | +20.6% |
| large-v3 | large-v3 | memory after update kB (cgroup) | +16.6% |
| large-v3 | large-v3 | update visible after ms | +13.3% |
| large-v3 | large-v3 | server processes after reclaim kB (PSS) | +7.1% |
| large-v3 | large-v3 | /italiancaps p50 ms | -2.7% |
| large-v3 | large-v3 | /italiancaps req/s | +2.4% |
| large-v3 | large-v3 | container after cache reclaim kB (cgroup): of which kernel slab kB | +1.9% |
