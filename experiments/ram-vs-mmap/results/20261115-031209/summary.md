# Results

```
date: 2026-11-15T02:24:34Z
git: 4fa3084 1 changed files
docker: 29.9.2 linux/arm64
docker vm: 12 cpus, 8214519808 bytes, kernel 7.0.14-linuxkit
host: Darwin arm64
variants: mmap msgpack (byte comparison: disk ram mmap msgpack)
sizes: small large
runs: 5, duration: 10s, warmup: 3s, wrk: -t4 -c32
names: positions-exp-oak-*, images positions-exp-server-oak positions-exp-client-oak
other containers at start: positions-bench-elm-client positions-bench-oak-ram-small positions-bench-oak-disk-small
idle rule: wait for 30 idle samples; discard and repeat a measured step if another container went over 5% CPU (max 6 attempts)
server cpus: 0,1, client cpus: 4-7, drop caches: 1, logs: quiet
measured steps discarded and repeated because another container got busy: 0
note: all disk and ram numbers are carried over from 20261115-002052
```

Each cell: median over the runs, [min..max], cv = stdev/mean.
Ratio: median of the variant / median of disk.

## small

| metric | disk | ram | mmap | msgpack | ram/disk | mmap/disk | msgpack/disk |
|---|---|---|---|---|---|---|---|
| /positions req/s | 54776 [52362..56786] cv 3% n=5 | 95928 [82582..96387] cv 6% n=5 | 103957 [99934..105009] cv 2% n=5 | 75745 [74970..76361] cv 1% n=5 | 1.75 | 1.90 | 1.38 |
| /positions p50 ms | 0.517 [0.508..0.532] cv 2% n=5 | 0.319 [0.316..0.345] cv 4% n=5 | 0.293 [0.291..0.305] cv 2% n=5 | 0.403 [0.4..0.405] cv 0% n=5 | 0.62 | 0.57 | 0.78 |
| /positions p99 ms | 4.86 [3.91..5.55] cv 13% n=5 | 1.3 [1.14..1.4] cv 8% n=5 | 0.997 [0.918..1.04] cv 5% n=5 | 3.85 [3.38..4.48] cv 11% n=5 | 0.27 | 0.21 | 0.79 |
| /italiancaps req/s | 95151 [94371..96685] cv 1% n=5 | 102614 [101852..104594] cv 1% n=5 | 107652 [98554..108843] cv 4% n=5 | 105716 [99458..106670] cv 3% n=5 | 1.08 | 1.13 | 1.11 |
| /italiancaps p50 ms | 0.321 [0.316..0.324] cv 1% n=5 | 0.297 [0.292..0.3] cv 1% n=5 | 0.283 [0.281..0.308] cv 4% n=5 | 0.288 [0.286..0.304] cv 3% n=5 | 0.93 | 0.88 | 0.90 |
| /italiancaps p99 ms | 1.36 [1.16..1.5] cv 11% n=5 | 0.961 [0.919..0.977] cv 3% n=5 | 0.859 [0.795..0.951] cv 7% n=5 | 0.9 [0.847..1.02] cv 9% n=5 | 0.71 | 0.63 | 0.66 |
| /tree (province) req/s | 3116 [3086..3180] cv 1% n=5 | 30682 [30262..30701] cv 1% n=5 | 95007 [90616..95769] cv 2% n=5 | 42513 [41390..42982] cv 2% n=5 | 9.85 | 30.49 | 13.64 |
| /tree (province) p50 ms | 7.49 [7.11..7.8] cv 3% n=5 | 1.03 [1.02..1.04] cv 1% n=5 | 0.321 [0.32..0.339] cv 2% n=5 | 0.73 [0.559..0.75] cv 11% n=5 | 0.14 | 0.04 | 0.10 |
| /tree (province) p99 ms | 60.6 [58.8..70.0] cv 7% n=5 | 2.48 [2.38..2.56] cv 3% n=5 | 1.49 [1.42..1.68] cv 7% n=5 | 4.06 [3.59..84.0] cv 180% n=5 | 0.04 | 0.02 | 0.07 |
| start time ms | 20.4 [20.0..29.4] cv 18% n=5 | 934.4 [896.9..969.0] cv 3% n=5 | 23.1 [22.4..25.0] cv 5% n=5 | 22.9 [22.4..24.4] cv 4% n=5 | 45.80 | 1.13 | 1.12 |
| update visible after ms | 2.3 [1.3..2.6] cv 25% n=5 | 96.9 [86.5..99.4] cv 6% n=5 | 2058 [1070..2093] cv 33% n=5 | 2065 [1060..2070] cv 32% n=5 | 42.13 | 894.83 | 897.83 |
| update with a file built elsewhere (copy, rename, restart) ms | - | - | 24.5 [17.9..27.9] cv 17% n=5 | 26.0 [16.3..27.7] cv 20% n=5 | - | - | - |
| data file size kB | - | - | 3810 [3810..3810] cv 0% n=5 | 918.7 [918.7..918.7] cv 0% n=5 | - | - | - |
| data file build time ms (warm cache, server CPUs) | - | - | 91.8 [88.3..93.8] cv 2% n=5 | 72.9 [70.9..73.2] cv 1% n=5 | - | - | - |
| memory after start kB (cgroup) | 20988 [18980..23048] cv 7% n=5 | 187860 [186892..189964] cv 1% n=5 | 25672 [24340..26360] cv 3% n=5 | 23496 [21676..23552] cv 4% n=5 | 8.95 | 1.22 | 1.12 |
| memory after load kB (cgroup) | 217044 [211176..217444] cv 1% n=5 | 214980 [211052..217568] cv 1% n=5 | 28948 [28728..29524] cv 1% n=5 | 28084 [25396..29452] cv 5% n=5 | 0.99 | 0.13 | 0.13 |
|   of which anon kB | 45016 [39032..45400] cv 6% n=5 | 36900 [32540..39016] cv 7% n=5 | 11464 [11424..11664] cv 1% n=5 | 13320 [11040..13896] cv 9% n=5 | 0.82 | 0.25 | 0.30 |
|   of which page cache kB | 105804 [105780..105804] cv 0% n=5 | 110316 [110136..110424] cv 0% n=5 | 12000 [11996..12084] cv 0% n=5 | 9196 [9108..9224] cv 1% n=5 | 1.04 | 0.11 | 0.09 |
|   of which kernel slab kB | 61710 [61678..61728] cv 0% n=5 | 64183 [64147..64193] cv 0% n=5 | 1771 [1763..1781] cv 0% n=5 | 1733 [1719..1946] cv 5% n=5 | 1.04 | 0.03 | 0.03 |
| server processes after load kB (PSS, shared pages once) | 41584 [41344..41729] cv 0% n=5 | 34920 [34835..34985] cv 0% n=5 | 10125 [10119..10170] cv 0% n=5 | 10206 [10196..12938] cv 11% n=5 | 0.84 | 0.24 | 0.25 |
| memory after update kB (cgroup) | 217008 [215368..217608] cv 0% n=5 | 189844 [187564..191900] cv 1% n=5 | 193452 [193104..195160] cv 0% n=5 | 189280 [182712..191612] cv 2% n=5 | 0.87 | 0.89 | 0.87 |
|   of which anon kB | 45000 [43504..45252] cv 2% n=5 | 11544 [9492..13528] cv 14% n=5 | 6988 [6964..9036] cv 14% n=5 | 9056 [2844..11044] cv 38% n=5 | 0.26 | 0.16 | 0.20 |
| peak memory kB (cgroup) | 217944 [217752..219868] cv 0% n=5 | 218700 [217680..221524] cv 1% n=5 | 217200 [216752..218064] cv 0% n=5 | 196264 [196224..200124] cv 1% n=5 | 1.00 | 1.00 | 0.90 |
| container after cache reclaim kB (cgroup) | 51084 [46832..53020] cv 5% n=5 | 18360 [12084..18648] cv 17% n=5 | 14532 [14056..16524] cv 8% n=5 | 14720 [10296..17028] cv 24% n=5 | 0.36 | 0.28 | 0.29 |
|   of which anon kB | 43244 [38876..45380] cv 6% n=5 | 11536 [5336..11784] cv 28% n=5 | 7216 [6988..9244] cv 14% n=5 | 7004 [2840..9284] cv 51% n=5 | 0.27 | 0.17 | 0.16 |
|   of which kernel slab kB | 1466 [1437..1475] cv 1% n=5 | 1245 [1213..1249] cv 1% n=5 | 1312 [1306..1318] cv 0% n=5 | 1269 [1243..1287] cv 1% n=5 | 0.85 | 0.89 | 0.87 |
| server processes after reclaim kB (PSS) | 41502 [41375..41700] cv 0% n=5 | 7740 [7735..7746] cv 0% n=5 | 5430 [5423..5439] cv 0% n=5 | 5770 [5678..5771] cv 1% n=5 | 0.19 | 0.13 | 0.14 |

## large

| metric | disk | ram | mmap | msgpack | ram/disk | mmap/disk | msgpack/disk |
|---|---|---|---|---|---|---|---|
| /positions req/s | 61517 [53996..63016] cv 6% n=5 | 96252 [95948..97277] cv 1% n=5 | 103647 [96604..104235] cv 3% n=5 | 74480 [69910..75139] cv 3% n=5 | 1.56 | 1.68 | 1.21 |
| /positions p50 ms | 0.493 [0.482..0.524] cv 3% n=5 | 0.317 [0.314..0.318] cv 0% n=5 | 0.294 [0.293..0.311] cv 3% n=5 | 0.409 [0.406..0.435] cv 3% n=5 | 0.64 | 0.60 | 0.83 |
| /positions p99 ms | 5.36 [4..6.93] cv 22% n=5 | 1.3 [1.24..1.48] cv 7% n=5 | 0.989 [0.965..1.41] cv 18% n=5 | 4.71 [3.72..4.77] cv 10% n=5 | 0.24 | 0.18 | 0.88 |
| /italiancaps req/s | 94005 [92740..95149] cv 1% n=5 | 103171 [99807..104289] cv 2% n=5 | 106412 [100336..108552] cv 3% n=5 | 105165 [100314..105896] cv 2% n=5 | 1.10 | 1.13 | 1.12 |
| /italiancaps p50 ms | 0.325 [0.322..0.33] cv 1% n=5 | 0.295 [0.292..0.306] cv 2% n=5 | 0.286 [0.28..0.303] cv 3% n=5 | 0.29 [0.288..0.304] cv 2% n=5 | 0.91 | 0.88 | 0.89 |
| /italiancaps p99 ms | 1.4 [1.21..1.43] cv 7% n=5 | 0.999 [0.932..1.13] cv 8% n=5 | 0.894 [0.838..0.915] cv 3% n=5 | 0.915 [0.87..0.924] cv 2% n=5 | 0.71 | 0.64 | 0.65 |
| /tree (province) req/s | 2785 [2783..2791] cv 0% n=5 | 30588 [30376..31254] cv 1% n=5 | 93960 [90748..95389] cv 2% n=5 | 42291 [41100..42428] cv 1% n=5 | 10.98 | 33.74 | 15.19 |
| /tree (province) p50 ms | 8.27 [8.18..8.59] cv 2% n=5 | 1.03 [1..1.03] cv 1% n=5 | 0.326 [0.321..0.338] cv 2% n=5 | 0.739 [0.737..0.757] cv 1% n=5 | 0.12 | 0.04 | 0.09 |
| /tree (province) p99 ms | 67.8 [64.6..80.4] cv 10% n=5 | 2.39 [2.26..3.87] cv 24% n=5 | 1.51 [1.36..1.72] cv 11% n=5 | 4 [3.51..5.05] cv 15% n=5 | 0.04 | 0.02 | 0.06 |
| start time ms | 20.5 [19.3..20.8] cv 3% n=5 | 9649 [9077..9760] cv 3% n=5 | 26.6 [24.5..32.5] cv 13% n=5 | 24.7 [23.3..28.6] cv 8% n=5 | 470.68 | 1.30 | 1.20 |
| update visible after ms | 2.4 [1.5..6.7] cv 71% n=5 | 678.5 [666.5..703.7] cv 2% n=5 | 10644 [10370..11452] cv 5% n=5 | 10256 [10020..10490] cv 2% n=5 | 282.71 | 4435.17 | 4273.38 |
| update with a file built elsewhere (copy, rename, restart) ms | - | - | 34.5 [26.5..41.3] cv 16% n=5 | 28.3 [24.7..1040] cv 197% n=5 | - | - | - |
| data file size kB | - | - | 38097 [38097..38097] cv 0% n=5 | 9413 [9413..9413] cv 0% n=5 | - | - | - |
| data file build time ms (warm cache, server CPUs) | - | - | 893.8 [880.9..928.8] cv 2% n=5 | 682.6 [669.8..690.2] cv 1% n=5 | - | - | - |
| memory after start kB (cgroup) | 20940 [19700..21740] cv 4% n=5 | 1669444 [1663256..1669676] cv 0% n=5 | 35584 [33740..36340] cv 3% n=5 | 30448 [28744..30728] cv 3% n=5 | 79.73 | 1.70 | 1.45 |
| memory after load kB (cgroup) | 1329428 [1329132..1331172] cv 0% n=5 | 1700804 [1698724..1700988] cv 0% n=5 | 63524 [61220..64276] cv 2% n=5 | 36888 [36612..37020] cv 0% n=5 | 1.28 | 0.05 | 0.03 |
|   of which anon kB | 47144 [46844..49272] cv 3% n=5 | 64596 [62432..64668] cv 2% n=5 | 11616 [9572..11624] cv 10% n=5 | 13648 [13568..13916] cv 1% n=5 | 1.37 | 0.25 | 0.29 |
|   of which page cache kB | 825784 [825784..825784] cv 0% n=5 | 1007676 [1007596..1007820] cv 0% n=5 | 46208 [46200..46296] cv 0% n=5 | 17676 [17592..17704] cv 0% n=5 | 1.22 | 0.06 | 0.02 |
|   of which kernel slab kB | 451827 [451817..451832] cv 0% n=5 | 624814 [624805..624816] cv 0% n=5 | 1839 [1827..1856] cv 1% n=5 | 1750 [1745..1768] cv 1% n=5 | 1.38 | 0.00 | 0.00 |
| server processes after load kB (PSS, shared pages once) | 45268 [45066..45523] cv 0% n=5 | 60777 [60690..60884] cv 0% n=5 | 30976 [30970..30992] cv 0% n=5 | 19251 [19182..19282] cv 0% n=5 | 1.34 | 0.68 | 0.43 |
| memory after update kB (cgroup) | 1331176 [1329132..1331892] cv 0% n=5 | 1667848 [1667152..1669808] cv 0% n=5 | 1720528 [1718364..1720824] cv 0% n=5 | 1662388 [1660360..1664040] cv 0% n=5 | 1.25 | 1.29 | 1.25 |
|   of which anon kB | 49168 [46844..49276] cv 2% n=5 | 31256 [31244..33556] cv 3% n=5 | 9024 [6980..9248] cv 14% n=5 | 9056 [7012..11008] cv 16% n=5 | 0.64 | 0.18 | 0.18 |
| peak memory kB (cgroup) | 1331296 [1329684..1331892] cv 0% n=5 | 1702772 [1701692..1710168] cv 0% n=5 | 1977984 [1976848..1978148] cv 0% n=5 | 1756796 [1756012..1758332] cv 0% n=5 | 1.28 | 1.49 | 1.32 |
| container after cache reclaim kB (cgroup) | 56552 [51804..57160] cv 4% n=5 | 38408 [38132..40444] cv 3% n=5 | 15408 [11060..17320] cv 16% n=5 | 18572 [12380..18916] cv 16% n=5 | 0.68 | 0.27 | 0.33 |
|   of which anon kB | 48728 [44496..49232] cv 4% n=5 | 31480 [31248..33524] cv 4% n=5 | 7196 [2824..9028] cv 34% n=5 | 9044 [2848..9068] cv 36% n=5 | 0.65 | 0.15 | 0.19 |
|   of which kernel slab kB | 1467 [1453..1476] cv 1% n=5 | 1239 [1235..1249] cv 1% n=5 | 1333 [1301..1355] cv 1% n=5 | 1325 [1297..1343] cv 1% n=5 | 0.84 | 0.91 | 0.90 |
| server processes after reclaim kB (PSS) | 45036 [39627..45296] cv 6% n=5 | 29501 [29498..29506] cv 0% n=5 | 5923 [5922..5932] cv 0% n=5 | 5618 [5611..5727] cv 1% n=5 | 0.66 | 0.13 | 0.12 |

## Runs that overlapped other containers

none

## Errors during load

- small disk positions_socket_errors: 275
- small disk caps_socket_errors: 2
- small disk tree_socket_errors: 14
- small ram positions_socket_errors: 5
- small ram caps_socket_errors: 9
- small ram tree_socket_errors: 14
- small mmap positions_socket_errors: 8
- small mmap caps_socket_errors: 18
- small mmap tree_socket_errors: 22
- small msgpack positions_socket_errors: 7
- small msgpack caps_socket_errors: 10
- small msgpack tree_socket_errors: 9
- large disk positions_socket_errors: 45
- large disk caps_socket_errors: 2
- large disk tree_socket_errors: 6
- large ram positions_socket_errors: 14
- large ram caps_socket_errors: 12
- large ram tree_socket_errors: 23
- large mmap positions_socket_errors: 10
- large mmap caps_socket_errors: 2
- large mmap tree_socket_errors: 9
- large msgpack positions_socket_errors: 12
- large msgpack caps_socket_errors: 5
- large msgpack tree_socket_errors: 34

## Byte comparison, small

```
requests: 29787
servers: positions-exp-oak-disk-small positions-exp-oak-ram-small positions-exp-oak-mmap-small positions-exp-oak-msgpack-small (baseline positions-exp-oak-disk-small)
status counts (baseline): 200=29268, 403=2, 404=514, 405=3
baseline body bytes: 3789891
baseline sha256 of all responses: f8ac4127f24689fcf6478cb95b67c37990b6986c53985cd47c5c9738f53f0f3e
mismatches: 0
```

## Byte comparison, large

```
requests: 275091
servers: positions-exp-oak-disk-large positions-exp-oak-ram-large positions-exp-oak-mmap-large positions-exp-oak-msgpack-large (baseline positions-exp-oak-disk-large)
status counts (baseline): 200=274572, 403=2, 404=514, 405=3
baseline body bytes: 37238629
baseline sha256 of all responses: ffb05ca87d8dd8fd982fdae1ab752a0ea5797df584f418403d83b50945fd6bf4
mismatches: 0
```
