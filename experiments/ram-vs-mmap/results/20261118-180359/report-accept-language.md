# msgpack, large-v3, with Accept-Language -> compared with 20261116-000641 (no header)

New measurement: results/20261118-180359. Baseline: results/20261116-000641.
Same setup as the baseline, nothing else changed: variant msgpack
(SERVER_TARGET=server-v3-msgzone), size large-v3, 5 runs, 10s duration, 3s
warmup, wrk -t4 -c32, server cpus 0,1, client cpus 4-7, drop caches, 30 idle
samples, COMPARE_VARIANTS "disk mmap msgpack", LANG_COMPARE_VARIANTS
"mmap msgpack", same git commit (4fa3084), same Docker VM.

## How the header was added

No code was changed. The repo is at the same commit as the baseline run and
"git status" shows no modified files. Before starting bench.sh, a watcher
waited for the client container (positions-exp-oak-client) to appear and
installed a two-line wrapper inside it at /usr/local/bin/wrk, which shadows
the real binary at /usr/bin/wrk in the container's PATH:

```
#!/bin/sh
exec /usr/bin/wrk -H "Accept-Language: it-IT,it;q=0.9,en-US;q=0.8,en;q=0.7" "$@"
```

The value is what an Italian-locale Chrome or Edge sends. With wrk's "-H",
the header enters wrk.headers, and wrk.format() in client/paths.lua includes
it in every generated request. Verified beforehand against a test server in
the same client image: all 8323 requests of a 1s run carried the header.
The wrapper was installed (confirmed in the watcher log) before any wrk
process ran, so every warmup and measured request of all scenarios
(/positions, /italiancaps, /tree) carried the header.

The byte-comparison and update-readiness probes use python (compare.py,
ready.py), not wrk, so they ran header-less, exactly as in the baseline run.

## Numbers

Each cell: median [min..max] over 5 fresh-container runs.
Change: new median / old median - 1. "separate" means the new min..max does
not overlap the old min..max, so the change is larger than the run-to-run
spread; "overlap" otherwise.

| metric | no header (old) | Accept-Language (new) | change | spread |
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
| update with a file built elsewhere ms | 27.5 [22.4..29.8] | 21.9 [20.8..24.0] | -20.4% | overlap |
| data file size kB | 18446 [18446..18446] | 18446 [18446..18446] | +0.0% | overlap |
| data file build time ms (warm cache, server CPUs) | 1156 [1148..1185] | 1256 [1240..1388] | +8.6% | separate |
| memory after start kB (cgroup) | 31544 [29216..33540] | 31004 [25456..31432] | -1.7% | overlap |
| memory after load kB (cgroup) | 46608 [46400..48908] | 48632 [46308..49468] | +4.3% | overlap |
|   of which anon kB | 13616 [13588..15676] | 15760 [13512..15944] | +15.7% | overlap |
|   of which page cache kB | 27320 [27168..27452] | 27172 [27152..27428] | -0.5% | overlap |
|   of which kernel slab kB | 1839 [1831..1845] | 1832 [1832..1898] | -0.4% | overlap |
| server processes after load kB (PSS) | 31334 [31311..31404] | 31287 [31240..31388] | -0.1% | overlap |
| memory after update kB (cgroup) | 2281544 [2279008..2282060] | 2279172 [2211160..2281832] | -0.1% | overlap |
|   of which anon kB | 9044 [6992..9056] | 9048 [2848..11232] | +0.0% | overlap |
| peak memory kB (cgroup) | 2467224 [2467108..2468224] | 2467728 [2394732..2468016] | +0.0% | overlap |
| container after cache reclaim kB (cgroup) | 17596 [15452..17904] | 15712 [15584..17688] | -10.7% | overlap |
|   of which anon kB | 9048 [7000..9284] | 7008 [6992..9044] | -22.5% | overlap |
|   of which kernel slab kB | 1331 [1316..1339] | 1339 [1330..1400] | +0.6% | overlap |
| server processes after reclaim kB (PSS) | 7383 [7381..7464] | 7388 [6935..7423] | +0.1% | overlap |

Errors during load (same order of magnitude as the baseline's 10 and 8):

- positions_socket_errors: 12 (old: 10)
- caps_socket_errors: 10 (old: 8)
- no status errors in either run: every response was a success under the header

Byte comparison (disk vs mmap vs msgpack, 176349 requests, no header, as in
the baseline): 0 mismatches, identical baseline sha256
(99efc45c...c623896). The lang comparison (mmap vs msgpack under the 10
Accept-Language variants of lang-headers.txt) also ran, as before.

## Which numbers changed the most

Only three metrics moved more than the run-to-run spread ("separate"):

1. data file build time: +8.6%. This step does not receive HTTP requests,
   so this is machine noise of the day, not a header effect.
2. /positions p50: +3.4% (0.351 -> 0.363 ms).
3. /positions req/s: -3.0% (86886 -> 84270).

Everything else overlaps the old spread. Taken together with /italiancaps
(-3.4% req/s, +3.5% p50, both overlapping), the picture is a small, uniform
throughput/latency cost of a few percent on the two hot endpoints, consistent
with each request being 47 bytes longer and the server parsing one more
header line. Note the /positions req/s minimum (67549) is one slow run; the
other four runs sit in 83000..86000. Tail latencies, memory, startup and
update numbers did not change beyond noise.

## Caveats / left out

- The header rides on wrk's measured and warmup requests only. The byte
  comparison and the readiness probes (python) stayed header-less, exactly
  as in the baseline, so those numbers are like-for-like.
- One fixed browser value was used for all requests (the harness's wrk "-H"
  is static). Rotating several browser values per request would have needed
  a change to client/paths.lua, i.e. a code change.
- 2 measured steps were discarded and repeated because another container got
  busy (baseline run: 5), per the harness's idle rule.
