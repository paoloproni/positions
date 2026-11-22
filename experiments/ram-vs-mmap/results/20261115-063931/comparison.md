# msgpack: 20261115-063931 compared with 20261115-031209

Each cell: median [min..max] over the runs. Change: new median / old median - 1.
Spread: "separate" when the new min..max does not overlap the old min..max,
so the change is larger than the run to run spread; "overlap" otherwise.

## small-v2 (new) against small (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 75745 [74970..76361] | 76634 [74508..77000] | +1.2% | overlap |
| /positions p50 ms | 0.403 [0.4..0.405] | 0.398 [0.396..0.41] | -1.2% | overlap |
| /positions p99 ms | 3.85 [3.38..4.48] | 3.59 [3.04..3.85] | -6.9% | overlap |
| /italiancaps req/s | 105716 [99458..106670] | 105510 [102692..106488] | -0.2% | overlap |
| /italiancaps p50 ms | 0.288 [0.286..0.304] | 0.289 [0.287..0.298] | +0.3% | overlap |
| /italiancaps p99 ms | 0.9 [0.847..1.02] | 0.918 [0.826..0.941] | +2.0% | overlap |
| /tree (province) req/s | 42513 [41390..42982] | 43094 [42598..43321] | +1.4% | overlap |
| /tree (province) p50 ms | 0.73 [0.559..0.75] | 0.724 [0.72..0.733] | -0.8% | overlap |
| /tree (province) p99 ms | 4.06 [3.59..84.0] | 4.19 [3.6..5.08] | +3.2% | overlap |
| start time ms | 22.9 [22.4..24.4] | 22.3 [22.3..22.8] | -2.6% | overlap |
| update visible after ms | 2065 [1060..2070] | 2470 [2461..2472] | +19.6% | separate |
| update with a file built elsewhere (copy, rename, restart) ms | 26.0 [16.3..27.7] | 22.4 [19.1..1029] | -13.8% | overlap |
| data file size kB | 918.7 [918.7..918.7] | 914.2 [914.2..914.2] | -0.5% | separate |
| data file build time ms (warm cache, server CPUs) | 72.9 [70.9..73.2] | 111.9 [107.6..112.3] | +53.5% | separate |
| memory after start kB (cgroup) | 23496 [21676..23552] | 23336 [17364..24132] | -0.7% | overlap |
| memory after load kB (cgroup) | 28084 [25396..29452] | 27996 [25920..28452] | -0.3% | overlap |
| memory after load kB (cgroup): of which anon kB | 13320 [11040..13896] | 13092 [11056..13176] | -1.7% | overlap |
| memory after load kB (cgroup): of which page cache kB | 9196 [9108..9224] | 9440 [9436..9456] | +2.7% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1733 [1719..1946] | 1721 [1713..1725] | -0.7% | overlap |
| server processes after load kB (PSS, shared pages once) | 10206 [10196..12938] | 11319 [11179..11327] | +10.9% | overlap |
| memory after update kB (cgroup) | 189280 [182712..191612] | 245436 [243240..245508] | +29.7% | separate |
| memory after update kB (cgroup): of which anon kB | 9056 [2844..11044] | 9052 [7224..9072] | -0.0% | overlap |
| peak memory kB (cgroup) | 196264 [196224..200124] | 253140 [252756..253316] | +29.0% | separate |
| container after cache reclaim kB (cgroup) | 14720 [10296..17028] | 15360 [10824..16932] | +4.3% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 7004 [2840..9284] | 7004 [2840..9056] | +0.0% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1269 [1243..1287] | 1291 [1247..1295] | +1.7% | overlap |
| server processes after reclaim kB (PSS) | 5770 [5678..5771] | 6628 [6587..6639] | +14.9% | separate |

## large-v2 (new) against large (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 74480 [69910..75139] | 68755 [67186..69294] | -7.7% | separate |
| /positions p50 ms | 0.409 [0.406..0.435] | 0.44 [0.438..0.453] | +7.6% | separate |
| /positions p99 ms | 4.71 [3.72..4.77] | 6.49 [6.03..7.46] | +37.9% | separate |
| /italiancaps req/s | 105165 [100314..105896] | 104881 [102735..105752] | -0.3% | overlap |
| /italiancaps p50 ms | 0.29 [0.288..0.304] | 0.291 [0.288..0.297] | +0.3% | overlap |
| /italiancaps p99 ms | 0.915 [0.87..0.924] | 0.97 [0.923..0.996] | +6.0% | overlap |
| /tree (province) req/s | 42291 [41100..42428] | 41223 [40692..41344] | -2.5% | overlap |
| /tree (province) p50 ms | 0.739 [0.737..0.757] | 0.758 [0.756..0.769] | +2.6% | overlap |
| /tree (province) p99 ms | 4 [3.51..5.05] | 3.59 [2.76..3.92] | -10.3% | overlap |
| start time ms | 24.7 [23.3..28.6] | 24.0 [23.5..24.6] | -2.8% | overlap |
| update visible after ms | 10256 [10020..10490] | 14022 [13965..14970] | +36.7% | separate |
| update with a file built elsewhere (copy, rename, restart) ms | 28.3 [24.7..1040] | 24.7 [19.0..1030] | -12.7% | overlap |
| data file size kB | 9413 [9413..9413] | 9244 [9244..9244] | -1.8% | separate |
| data file build time ms (warm cache, server CPUs) | 682.6 [669.8..690.2] | 1696 [1421..1778] | +148.4% | separate |
| memory after start kB (cgroup) | 30448 [28744..30728] | 30960 [30744..31188] | +1.7% | separate |
| memory after load kB (cgroup) | 36888 [36612..37020] | 36576 [34116..37012] | -0.8% | overlap |
| memory after load kB (cgroup): of which anon kB | 13648 [13568..13916] | 13088 [11052..13320] | -4.1% | separate |
| memory after load kB (cgroup): of which page cache kB | 17676 [17592..17704] | 17768 [17768..17784] | +0.5% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1750 [1745..1768] | 1741 [1738..1747] | -0.5% | overlap |
| server processes after load kB (PSS, shared pages once) | 19251 [19182..19282] | 19639 [19580..19647] | +2.0% | separate |
| memory after update kB (cgroup) | 1662388 [1660360..1664040] | 2185684 [2184192..2217500] | +31.5% | separate |
| memory after update kB (cgroup): of which anon kB | 9056 [7012..11008] | 9044 [7000..9064] | -0.1% | overlap |
| peak memory kB (cgroup) | 1756796 [1756012..1758332] | 2290664 [2288492..2315456] | +30.4% | separate |
| container after cache reclaim kB (cgroup) | 18572 [12380..18916] | 17660 [11668..17908] | -4.9% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 9044 [2848..9068] | 9048 [2848..9276] | +0.0% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1325 [1297..1343] | 1297 [1257..1305] | -2.1% | overlap |
| server processes after reclaim kB (PSS) | 5618 [5611..5727] | 7256 [7201..7473] | +29.2% | separate |

## small (new) against small (old)

| metric | old | new | change | spread |
|---|---|---|---|---|
| /positions req/s | 75745 [74970..76361] | 75849 [73312..76884] | +0.1% | overlap |
| /positions p50 ms | 0.403 [0.4..0.405] | 0.401 [0.398..0.415] | -0.5% | overlap |
| /positions p99 ms | 3.85 [3.38..4.48] | 3.8 [3.44..4.83] | -1.3% | overlap |
| /italiancaps req/s | 105716 [99458..106670] | 106143 [103385..106610] | +0.4% | overlap |
| /italiancaps p50 ms | 0.288 [0.286..0.304] | 0.287 [0.286..0.295] | -0.3% | overlap |
| /italiancaps p99 ms | 0.9 [0.847..1.02] | 0.881 [0.853..0.959] | -2.1% | overlap |
| /tree (province) req/s | 42513 [41390..42982] | 43164 [42539..43289] | +1.5% | overlap |
| /tree (province) p50 ms | 0.73 [0.559..0.75] | 0.725 [0.722..0.733] | -0.7% | overlap |
| /tree (province) p99 ms | 4.06 [3.59..84.0] | 3.96 [3.31..6.28] | -2.5% | overlap |
| start time ms | 22.9 [22.4..24.4] | 22.1 [21.3..24.8] | -3.5% | overlap |
| update visible after ms | 2065 [1060..2070] | 2064 [1068..2078] | -0.0% | overlap |
| update with a file built elsewhere (copy, rename, restart) ms | 26.0 [16.3..27.7] | 24.2 [18.0..1035] | -6.9% | overlap |
| data file size kB | 918.7 [918.7..918.7] | 918.7 [918.7..918.7] | +0.0% | overlap |
| data file build time ms (warm cache, server CPUs) | 72.9 [70.9..73.2] | 88.7 [87.1..92.9] | +21.7% | separate |
| memory after start kB (cgroup) | 23496 [21676..23552] | 23036 [21240..23820] | -2.0% | overlap |
| memory after load kB (cgroup) | 28084 [25396..29452] | 26364 [25924..30052] | -6.1% | overlap |
| memory after load kB (cgroup): of which anon kB | 13320 [11040..13896] | 11052 [10968..15052] | -17.0% | overlap |
| memory after load kB (cgroup): of which page cache kB | 9196 [9108..9224] | 9456 [9444..9460] | +2.8% | separate |
| memory after load kB (cgroup): of which kernel slab kB | 1733 [1719..1946] | 1727 [1722..1731] | -0.3% | overlap |
| server processes after load kB (PSS, shared pages once) | 10206 [10196..12938] | 11324 [11251..11326] | +11.0% | overlap |
| memory after update kB (cgroup) | 189280 [182712..191612] | 188180 [186228..188996] | -0.6% | overlap |
| memory after update kB (cgroup): of which anon kB | 9056 [2844..11044] | 9056 [7008..9288] | +0.0% | overlap |
| peak memory kB (cgroup) | 196264 [196224..200124] | 195744 [195380..195872] | -0.3% | separate |
| container after cache reclaim kB (cgroup) | 14720 [10296..17028] | 17320 [15008..17432] | +17.7% | overlap |
| container after cache reclaim kB (cgroup): of which anon kB | 7004 [2840..9284] | 9060 [7008..9312] | +29.4% | overlap |
| container after cache reclaim kB (cgroup): of which kernel slab kB | 1269 [1243..1287] | 1287 [1278..1302] | +1.4% | overlap |
| server processes after reclaim kB (PSS) | 5770 [5678..5771] | 6906 [6803..6915] | +19.7% | separate |

## Largest changes

Only changes larger than the run to run spread ("separate"), largest first.

| new | old | metric | change |
|---|---|---|---|
| large-v2 | large | data file build time ms (warm cache, server CPUs) | +148.4% |
| small-v2 | small | data file build time ms (warm cache, server CPUs) | +53.5% |
| large-v2 | large | /positions p99 ms | +37.9% |
| large-v2 | large | update visible after ms | +36.7% |
| large-v2 | large | memory after update kB (cgroup) | +31.5% |
| large-v2 | large | peak memory kB (cgroup) | +30.4% |
| small-v2 | small | memory after update kB (cgroup) | +29.7% |
| large-v2 | large | server processes after reclaim kB (PSS) | +29.2% |
| small-v2 | small | peak memory kB (cgroup) | +29.0% |
| small | small | data file build time ms (warm cache, server CPUs) | +21.7% |
| small | small | server processes after reclaim kB (PSS) | +19.7% |
| small-v2 | small | update visible after ms | +19.6% |
| small-v2 | small | server processes after reclaim kB (PSS) | +14.9% |
| large-v2 | large | /positions req/s | -7.7% |
| large-v2 | large | /positions p50 ms | +7.6% |
| large-v2 | large | memory after load kB (cgroup): of which anon kB | -4.1% |
| small | small | memory after load kB (cgroup): of which page cache kB | +2.8% |
| small-v2 | small | memory after load kB (cgroup): of which page cache kB | +2.7% |
| large-v2 | large | server processes after load kB (PSS, shared pages once) | +2.0% |
| large-v2 | large | data file size kB | -1.8% |
| large-v2 | large | memory after start kB (cgroup) | +1.7% |
| large-v2 | large | memory after load kB (cgroup): of which page cache kB | +0.5% |
| small-v2 | small | data file size kB | -0.5% |
| small | small | peak memory kB (cgroup) | -0.3% |
