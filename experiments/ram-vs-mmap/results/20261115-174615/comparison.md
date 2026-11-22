# msgpack: 20261115-174615 compared with 20261115-063931

Each cell: median [min..max] over the runs. Change: new median / old median - 1.
Spread: "separate" when the new min..max does not overlap the old min..max,
so the change is larger than the run to run spread; "overlap" otherwise.

## small-v3 (new) against small-v2 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 76634 [74508..77000] | 64304 [63526..64757] | -16.1% | separate |
| /positions p50 ms | 0.398 [0.396..0.41] | 0.473 [0.469..0.477] | +18.8% | separate |
| /positions p99 ms | 3.59 [3.04..3.85] | 8.74 [8.47..8.96] | +143.6% | separate |
| /italiancaps req/s | 105510 [102692..106488] | 105846 [103132..106717] | +0.3% | overlap |
| /italiancaps p50 ms | 0.289 [0.287..0.298] | 0.288 [0.286..0.296] | -0.3% | overlap |
| /italiancaps p99 ms | 0.918 [0.826..0.941] | 0.941 [0.822..1.01] | +2.5% | overlap |
| /tree (province) req/s | 43094 [42598..43321] | 22741 [22547..22805] | -47.2% | separate |
| /tree (province) p50 ms | 0.724 [0.72..0.733] | 1.39 [1.39..1.4] | +92.4% | separate |
| /tree (province) p99 ms | 4.19 [3.6..5.08] | 2.29 [2.12..2.5] | -45.3% | separate |
| start time ms | 22.3 [22.3..22.8] | 26.6 [23.9..29.0] | +19.3% | separate |
| update visible after ms | 2470 [2461..2472] | 2480 [1478..2496] | +0.4% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 22.4 [19.1..1029] | 20.8 [17.8..25.8] | -7.1% | overlap |
| data file size kB | 914.2 [914.2..914.2] | 1652 [1652..1652] | +80.7% | separate |
| data file build time ms (warm cache, server CPUs) | 111.9 [107.6..112.3] | 140.6 [137.9..150.7] | +25.6% | separate |
| memory after start kB (cgroup) | 23336 [17364..24132] | 24528 [22520..26624] | +5.1% | overlap |
| memory after load kB (cgroup) | 27996 [25920..28452] | 30732 [28452..31236] | +9.8% | overlap |
| memory after load kB (cgroup): of which anon kB | 13092 [11056..13176] | 14828 [12752..15152] | +13.3% | overlap |
| memory after load kB (cgroup): of which page cache kB | 9440 [9436..9456] | 10180 [10036..10356] | +7.8% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1721 [1713..1725] | 1739 [1724..1745] | +1.0% | overlap |
| server processes after load kB (PSS, shared pages once) | 11319 [11179..11327] | 13862 [13838..13952] | +22.5% | separate |
| memory after update kB (cgroup) | 245436 [243240..245508] | 249248 [246860..249664] | +1.6% | separate |
| memory after update kB (cgroup): of which anon kB | 9052 [7224..9072] | 9060 [7008..9300] | +0.1% | overlap |
| peak memory kB (cgroup) | 253140 [252756..253316] | 265216 [264988..265492] | +4.8% | separate |
| container after cache reclaim kB (cgroup) | 15360 [10824..16932] | 16348 [10168..16576] | +6.4% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 7004 [2840..9056] | 9060 [2844..9068] | +29.4% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1291 [1247..1295] | 1271 [1239..1285] | -1.5% | overlap |
| server processes after reclaim kB (PSS) | 6628 [6587..6639] | 6759 [6630..6761] | +2.0% | overlap |

## large-v3 (new) against large-v2 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 68755 [67186..69294] | 57620 [57410..58275] | -16.2% | separate |
| /positions p50 ms | 0.44 [0.438..0.453] | 0.527 [0.521..0.528] | +19.8% | separate |
| /positions p99 ms | 6.49 [6.03..7.46] | 9.68 [8.64..12.0] | +49.1% | separate |
| /italiancaps req/s | 104881 [102735..105752] | 104206 [103655..105147] | -0.6% | overlap |
| /italiancaps p50 ms | 0.291 [0.288..0.297] | 0.293 [0.29..0.295] | +0.7% | overlap |
| /italiancaps p99 ms | 0.97 [0.923..0.996] | 0.926 [0.901..0.98] | -4.5% | overlap |
| /tree (province) req/s | 41223 [40692..41344] | 21990 [21870..22084] | -46.7% | separate |
| /tree (province) p50 ms | 0.758 [0.756..0.769] | 1.44 [1.43..1.44] | +89.6% | separate |
| /tree (province) p99 ms | 3.59 [2.76..3.92] | 2.38 [2.3..2.84] | -33.7% | overlap |
| start time ms | 24.0 [23.5..24.6] | 25.5 [24.4..28.4] | +6.2% | overlap |
| update visible after ms | 14022 [13965..14970] | 14593 [14361..15478] | +4.1% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 24.7 [19.0..1030] | 28.2 [20.0..30.0] | +14.2% | overlap |
| data file size kB | 9244 [9244..9244] | 16631 [16631..16631] | +79.9% | separate |
| data file build time ms (warm cache, server CPUs) | 1696 [1421..1778] | 1330 [1297..2540] | -21.5% | overlap |
| memory after start kB (cgroup) | 30960 [30744..31188] | 31040 [29132..32716] | +0.3% | overlap |
| memory after load kB (cgroup) | 36576 [34116..37012] | 45344 [39356..45828] | +24.0% | separate |
| memory after load kB (cgroup): of which anon kB | 13088 [11052..13320] | 15052 [8792..15264] | +15.0% | overlap |
| memory after load kB (cgroup): of which page cache kB | 17768 [17768..17784] | 25020 [25020..25456] | +40.8% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1741 [1738..1747] | 1762 [1727..1784] | +1.2% | overlap |
| server processes after load kB (PSS, shared pages once) | 19639 [19580..19647] | 29008 [28853..29054] | +47.7% | separate |
| memory after update kB (cgroup) | 2185684 [2184192..2217500] | 2277364 [2275360..2277900] | +4.2% | separate |
| memory after update kB (cgroup): of which anon kB | 9044 [7000..9064] | 9060 [6996..9068] | +0.2% | overlap |
| peak memory kB (cgroup) | 2290664 [2288492..2315456] | 2447484 [2446928..2447704] | +6.8% | separate |
| container after cache reclaim kB (cgroup) | 17660 [11668..17908] | 17100 [10592..17256] | -3.2% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 9048 [2848..9276] | 9048 [2848..9284] | +0.0% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1297 [1257..1305] | 1289 [1253..1298] | -0.6% | overlap |
| server processes after reclaim kB (PSS) | 7256 [7201..7473] | 6954 [6937..7131] | -4.2% | separate |

## small-v2 (new) against small-v2 (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 76634 [74508..77000] | 76423 [75368..77458] | -0.3% | overlap |
| /positions p50 ms | 0.398 [0.396..0.41] | 0.4 [0.393..0.404] | +0.5% | overlap |
| /positions p99 ms | 3.59 [3.04..3.85] | 3.85 [3.71..4.33] | +7.4% | overlap |
| /italiancaps req/s | 105510 [102692..106488] | 105268 [103680..107140] | -0.2% | overlap |
| /italiancaps p50 ms | 0.289 [0.287..0.298] | 0.29 [0.285..0.294] | +0.3% | overlap |
| /italiancaps p99 ms | 0.918 [0.826..0.941] | 0.932 [0.919..0.948] | +1.5% | overlap |
| /tree (province) req/s | 43094 [42598..43321] | 42998 [42535..43205] | -0.2% | overlap |
| /tree (province) p50 ms | 0.724 [0.72..0.733] | 0.727 [0.722..0.732] | +0.4% | overlap |
| /tree (province) p99 ms | 4.19 [3.6..5.08] | 4.35 [3.71..4.64] | +3.7% | overlap |
| start time ms | 22.3 [22.3..22.8] | 24.4 [23.8..26.8] | +9.4% | separate |
| update visible after ms | 2470 [2461..2472] | 1470 [1448..2478] | -40.5% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 22.4 [19.1..1029] | 25.2 [15.5..26.0] | +12.5% | overlap |
| data file size kB | 914.2 [914.2..914.2] | 914.2 [914.2..914.2] | +0.0% | overlap |
| data file build time ms (warm cache, server CPUs) | 111.9 [107.6..112.3] | 126.6 [119.5..139.1] | +13.1% | separate |
| memory after start kB (cgroup) | 23336 [17364..24132] | 21740 [17872..23780] | -6.8% | overlap |
| memory after load kB (cgroup) | 27996 [25920..28452] | 25868 [21640..28004] | -7.6% | overlap |
| memory after load kB (cgroup): of which anon kB | 13092 [11056..13176] | 11256 [6820..13108] | -14.0% | overlap |
| memory after load kB (cgroup): of which page cache kB | 9440 [9436..9456] | 9308 [9300..9452] | -1.4% | overlap |
| memory after load kB (cgroup): of which kernel slab kB | 1721 [1713..1725] | 1727 [1685..1741] | +0.3% | overlap |
| server processes after load kB (PSS, shared pages once) | 11319 [11179..11327] | 11383 [11319..11402] | +0.6% | overlap |
| memory after update kB (cgroup) | 245436 [243240..245508] | 245676 [240888..247680] | +0.1% | overlap |
| memory after update kB (cgroup): of which anon kB | 9052 [7224..9072] | 7228 [2840..9060] | -20.2% | overlap |
| peak memory kB (cgroup) | 253140 [252756..253316] | 255952 [255892..256164] | +1.1% | separate |
| container after cache reclaim kB (cgroup) | 15360 [10824..16932] | 16512 [14620..16848] | +7.5% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 7004 [2840..9056] | 9068 [7008..9300] | +29.5% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1291 [1247..1295] | 1293 [1275..1304] | +0.2% | overlap |
| server processes after reclaim kB (PSS) | 6628 [6587..6639] | 6709 [6701..6714] | +1.2% | separate |

## Largest changes

Only changes larger than the run to run spread ("separate"), largest first.

| new | old | metric | change |
|---|---|---|---|
| small-v3 | small-v2 | /positions p99 ms | +143.6% |
| small-v3 | small-v2 | /tree (province) p50 ms | +92.4% |
| large-v3 | large-v2 | /tree (province) p50 ms | +89.6% |
| small-v3 | small-v2 | data file size kB | +80.7% |
| large-v3 | large-v2 | data file size kB | +79.9% |
| large-v3 | large-v2 | /positions p99 ms | +49.1% |
| large-v3 | large-v2 | server processes after load kB (PSS, shared pages once) | +47.7% |
| small-v3 | small-v2 | /tree (province) req/s | -47.2% |
| large-v3 | large-v2 | /tree (province) req/s | -46.7% |
| small-v3 | small-v2 | /tree (province) p99 ms | -45.3% |
| large-v3 | large-v2 | memory after load kB (cgroup): of which page cache kB | +40.8% |
| small-v3 | small-v2 | data file build time ms (warm cache, server CPUs) | +25.6% |
| large-v3 | large-v2 | memory after load kB (cgroup) | +24.0% |
| small-v3 | small-v2 | server processes after load kB (PSS, shared pages once) | +22.5% |
| large-v3 | large-v2 | /positions p50 ms | +19.8% |
| small-v3 | small-v2 | start time ms | +19.3% |
| small-v3 | small-v2 | /positions p50 ms | +18.8% |
| large-v3 | large-v2 | /positions req/s | -16.2% |
| small-v3 | small-v2 | /positions req/s | -16.1% |
| small-v2 | small-v2 | data file build time ms (warm cache, server CPUs) | +13.1% |
| small-v2 | small-v2 | start time ms | +9.4% |
| small-v3 | small-v2 | memory after load kB (cgroup): of which page cache kB | +7.8% |
| large-v3 | large-v2 | peak memory kB (cgroup) | +6.8% |
| small-v3 | small-v2 | peak memory kB (cgroup) | +4.8% |
| large-v3 | large-v2 | memory after update kB (cgroup) | +4.2% |
| large-v3 | large-v2 | server processes after reclaim kB (PSS) | -4.2% |
| small-v3 | small-v2 | memory after update kB (cgroup) | +1.6% |
| small-v2 | small-v2 | server processes after reclaim kB (PSS) | +1.2% |
| small-v2 | small-v2 | peak memory kB (cgroup) | +1.1% |
