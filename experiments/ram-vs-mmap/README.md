# Experiment: where the service keeps its data

This folder compares ways for the module to keep its data. It does not change
the service. The real Dockerfile, `mod_positions.c` and `test.sh` are not used
or modified, except that the build copies `mod_positions.c` as the baseline.

| Variant | Source | Data |
| ------- | ------ | ---- |
| `disk` (baseline) | `../../mod_positions.c`, as it is in the repository | Reads the directories and links on every request. |
| `ram` | `variants/ram/mod_positions_ram.c` | Reads the whole tree and all links once, in `post_config` (Apache parent, before the children fork). A graceful restart reloads it. |
| `mmap` | `variants/mmap/mod_positions_mmap.c` | Maps one precompiled binary file (`tools/build_index.c`) with mmap in `post_config`. The file holds the complete body of every 200 response; a request is a lookup and one write of the stored bytes. An update means rebuilding the file (atomically, write and rename) and a graceful restart. |
| `msgpack` | `variants/msgpack/mod_positions_msgpack.c` | Maps one MessagePack document (`tools/build_msgpack.c`) with mmap in `post_config`. On each request it decodes only the nodes it needs with msgpack-c (`msgpack_unpack_next`), found through an offset table stored in the document, and writes the JSON text itself in the exact format of the other variants. An update means rebuilding the file and a graceful restart. On v2 data (format 2) a postal code answers a list of places. |

The `msgpack` variant uses msgpack-c 4.0.0 (Debian packages `libmsgpack-dev`
and `libmsgpackc2`, upstream https://github.com/msgpack/msgpack-c), under the
Boost Software License 1.0, a permissive licence without copyleft. CBOR also
has permissive C libraries (libcbor, TinyCBOR, both MIT), so MessagePack was
chosen as asked. The file is one standard MessagePack map: `format`, `index`
(a bin field with the byte offset of every node and postal code), `nodes`
(array of `{"n": name, "c": [child indices]}`) and `caps` (map from code to
path). Any MessagePack decoder can read the whole file; the builder checks this
after writing.

The `ram` variant uses the same response code as the baseline (the same brigade
code for `/positions`, the same json-c calls for `/tree` and `/italiancaps`), so
only the data source changes. The index builder of the `mmap` variant produces
the stored bodies with the same json-c calls and the same escaping code as the
baseline, so the bytes match by construction; the builder runs in the image
build and again on every data update (`server/bench-update` with `REBUILD=1`,
from `REBUILD_ON_UPDATE=1` in `variant.env`). The index is about 3.9 MB for
small and 39 MB for large.

## Synthetic data

`gen_data.py` writes the data inside the benchmark image only. The real image
never contains it. All names start under `synth-country-NN`.

| Size | Countries | Regions | Provinces | Municipalities | Postal codes | Directories |
| ---- | --------- | ------- | --------- | -------------- | ------------ | ----------- |
| small | 1 | 20 | 107 | 8000 | 9500 | about 17600 |
| large | 10 | 200 | 1070 | 80000 | 95000 | about 176000 |

Each synthetic country has the shape of Italy. "large" is ten countries rather
than ten times more municipalities per province, because the roadmap grows the
data by adding countries. About 3% of the names contain UTF-8 letters and 2%
contain an apostrophe. The generator is deterministic.

### Second data set (v2): closer to real data

`gen_data_v2.py` writes `small-v2` and `large-v2`, also synthetic and also only
inside the benchmark image (`server-v2` target), with the same sizes as v1
(8000 and 80000 municipalities, about 17600 and 176000 directories):

- Countries have different depths: standard (country/region/province/
  municipality, as in v1), shallow (country/region/municipality) and deep
  (country/region/province/district/municipality). small-v2 has one country of
  each shape (5000 + 1500 + 1500 municipalities); large-v2 has 4 standard, 3
  shallow and 3 deep countries of 8000 municipalities. The parents of
  municipalities have about 75 children in every shape, as the v1 provinces.
- A postal code can belong to several municipalities: about 20% of the
  municipalities share the code of a neighbour (same parent). In large-v2,
  79256 codes cover 94962 (code, place) pairs; 10746 codes have 2 to 12 places.
  In the source data a code is a directory `cap/<code>/` with one link per place.
- The `/tree` scenario uses the parents of municipalities (the provinces of v1).

Answer shape for postal codes on v2 data: `{"paths":["/a/...","/b/..."]}`,
always a list (also for one place), sorted by path in byte order, no spaces.
`/positions` and `/tree` keep their shape. Only the `msgpack` variant serves v2
postal codes: its builder writes format 2 (`positions-msgpack/2`, every
`caps` value is an array of paths) when a code is a directory, and its module
answers a format-2 array with `paths`; on v1 data both behave as before.

Checks on v2: `/positions` and `/tree` are compared byte for byte with the
`disk` variant, which reads any depth (`compare.txt`); postal codes are checked
against exact expected answers written by the generator
(`client/check_expected.py`, `expected.jsonl`), because no older variant can
answer several places per code.

The `server-v2` image holds only small, small-v2 and large-v2: the Docker VM
ran out of inodes (every copy of a data set is hundreds of thousands of
directories and links), so v1 large is left out of it.

`compare_results.py NEW_DIR OLD_DIR VARIANT NEWSIZE=OLDSIZE...` compares one
variant's numbers between two results folders and writes `comparison.md`.

### Third data set (v3): names in three languages and coordinates

The v3 sets (`small-v3`, `large-v3`, Dockerfile target `server-v3`) reuse the
v2 directories through symbolic links; no third copy of the data exists. Every
place gains names in three languages and coordinates, both computed
deterministically from the place itself (so any tool can recompute them, and
`tools/build_msgpack.c` and `client/check_localized.py` implement the same
rules):

- "it", the first language: the directory name;
- "de", "fr": fixed vowel permutations of the directory name (a bijection, so
  names stay unique among siblings);
- lat, lon: from a 64-bit FNV-1a hash of the place's path, 4 decimals.

The marker file `v3-languages` in the data set directory makes the builder
write format 3 (`positions-msgpack/3`): a node carries its primary language
("p"), its translations ("t") and its coordinates ("a", "o"); the caps stay
the format-2 arrays.

Answer shapes on v3 data: the name in an answer (/positions strings, /tree
keys) is the name in the first language of the Accept-Language header that the
place has (primary subtags in header order, q values ignored); without a
usable header, the place's first language. Every object of a /tree answer
starts with two number members, "lat" and "lon" (degrees, 4 decimals), before
its children; this includes the requested place itself at the top level.
/italiancaps is unchanged: paths are identifiers, not names.

Checks on v3: /positions and the error answers are compared byte for byte with
the disk variant (the first-language names are the directory names, so they
match); postal codes against the generator's exact expected answers; /tree and
the localized names and coordinates semantically with `check_localized.py`,
which fetches the slug tree from the disk variant, applies the same rules in
Python and requires equal parsed JSON including key order, for about 1200
paths and 8 Accept-Language variants per size. The measured scenarios send no
Accept-Language header, like before, so they take the default-language path.

### mmap on the v3 data sets

Image target `server-v3-mmap` starts from the `server-v3` image as it was
measured (build argument `V3_BASE`, set by `bench.sh`) and adds only the new
mmap module, the index builder and the index files of the v3 sets, so no data
is copied again and the other variants stay byte for byte the same.

`tools/build_index.c` writes index version 2 (`POSIDX2`, see
`tools/index_format.h`) when the v3 marker is present: the same places, names
and coordinates as the msgpack variant (rules in `tools/v3_places.h`, a copy
of the msgpack builder's rules), with one /positions body and one /tree body
per language for every node, all serialized by json-c. Postal codes that are
directories answer `{"paths":[...]}` as in msgpack. The module picks one
language per request, for the requested place: the first Accept-Language
language the place has (the same header parsing as msgpack), else the place's
first language, and writes the stored body for that language.

The JSON shape is the msgpack one, chosen so that the two can be compared byte
for byte: "lat" and "lon" (degrees, 4 decimals) at the start of every /tree
object. `LANG_COMPARE_VARIANTS="msgpack mmap"` makes `bench.sh` compare the
two byte for byte under every Accept-Language variant of `lang-headers.txt`.

### msgpack with a lower /positions tail (target server-v3-msgzone)

Starts from the `server-v3-mmap` image (build argument `V3MMAP_BASE`) and
replaces only the msgpack module and builder; the v3 msgpack files are rebuilt.
Two changes, neither changes an answer:

- Every Apache thread keeps one msgpack-c zone per depth and reuses it
  (`msgpack_unpack` into a cleared zone) instead of `msgpack_unpack_next`,
  which freed and allocated an 8 KB zone at every node decode.
- Format-3 nodes carry "s", the children's first-language names in sorted
  order (s[i] is child min(c) + i). Finding a path decodes one node per level
  instead of the parent and every probed child, and a /positions answer
  without a usable Accept-Language is written from "s" without decoding the
  children. Requests that ask for another language keep the per-child path.

The diagnosis (results/<run>/diagnosis-positions-p99.md): requests timed one
by one are fast for every list length; under load the tail followed the
number of node decodes per request, not the list length or the allocator.

## Running

Needs bash, docker and python3 on the host.

```sh
experiments/ram-vs-mmap/bench.sh
```

The script:

1. Builds two images: `positions-exp-server-<tag>` (Apache, every variant
   module, both data sets) and `positions-exp-client-<tag>` (wrk, python3).
   `<tag>` is the last word of the worktree path, for example `elm`.
2. For each size, starts every variant and sends the same list of requests
   (`compare.txt`: every node of /positions, every postal code, every subtree
   down to province, 2000 municipality subtrees, errors) to each of them. Status,
   Content-Type and body must be identical to the baseline, otherwise it stops.
3. For each run, size and variant (the order rotates every run), starts a fresh
   container and measures:
   - `start_ms`: from the container process start to the first 200 response.
     The page cache is dropped first, so this is a cold start.
   - memory after start;
   - for each scenario, `WARMUP` seconds of unmeasured load, then `DURATION`
     seconds measured: requests/s, p50 and p99 latency, errors;
   - memory after load;
   - `update_ms`: from the start of a data update to the first response with
     the new data. The update adds a municipality and points an existing postal
     code to it. Variants with `RELOAD_ON_UPDATE=1` in `variant.env` also get
     `apache2ctl -k graceful`;
   - memory 3 seconds after the update, and the peak memory of the container;
   - memory after the kernel has freed every cache it can free (the page cache
     of the whole VM is dropped again): what the variant needs, not what it
     merely filled;
   - for variants with a data file (`BUILD_CMD` in `variant.env`), after all
     of the above: `update_prebuilt_ms`, the update when the new file was
     already built outside the server container (in a staging volume). The
     update is a copy, a rename and a graceful restart
     (`server/bench-update-prebuilt`).
   Before the cycles, for the same variants: `build_ms` and `file_kb`, one
   warm-up build and then `RUNS` timed builds of the data file in a container
   on the server CPUs.
4. Writes `results/<timestamp>/raw.csv` (one line per run and metric),
   `summary.md` (median, min..max and coefficient of variation per metric),
   `compare-<size>.txt` and `env.txt`.

Settings are environment variables. They are listed at the top of `bench.sh`.
For example: `RUNS=3 DURATION=5 SIZES=small experiments/ram-vs-mmap/bench.sh`.

Scenarios:

| Name | Requests |
| ---- | -------- |
| positions | 20000 paths: 40% municipality, 40% province, 15% region, 5% country or root |
| caps | 20000 random existing postal codes |
| tree | every province subtree (about 75 municipalities each) |

## How memory is counted

`server/bench-mem` reads the container cgroup. Every page is charged once to
one cgroup, so shared pages are not counted twice:

- `cgroup_current`: the whole container (processes, page cache, kernel memory);
- `cgroup_anon`: process memory (heap, the in-memory tree);
- `cgroup_file`: page cache (directory blocks, binaries);
- `cgroup_slab`: kernel objects, mostly dentries and inodes of the tree;
- `pss`: sum of the proportional set size of all Apache processes, so every
  page is counted once however many processes share it. This includes the
  resident pages of the mmap index, because the children map the same file.

The disk variant pays for its data in page cache and slab. The ram variant pays
in anon, but also fills page cache and slab while it loads. The kernel can
reclaim page cache and slab, but not anon.

## Fairness choices

- Server and client run in separate containers on fixed CPU sets
  (`SERVER_CPUS=0,1`, `CLIENT_CPUS=4-7`) on a private Docker network. No
  traffic goes through the host port forwarding. The server port is still
  published on a free port chosen by Docker, for manual checks.
- `LOGS=quiet` (default). Apache 2.4 writes NOTICE messages whatever the
  LogLevel, and the module logs at NOTICE on every request (the disk /tree
  once per directory). The build demotes these per-request calls to DEBUG in
  every variant, with the same sed. The access log is written to /dev/null.
  Otherwise the log pages fill the container memory in proportion to the
  number of requests, and the faster variant looks bigger. `LOGS=today` builds
  everything as it is today.
- Apache uses the Debian defaults (event MPM, KeepAlive On,
  MaxKeepAliveRequests 100), the same as the real image.
- `WAIT_IDLE=1` (default). A measured step (one cycle, or one block of build
  timings) starts only after every other container on the Docker engine stayed
  under 5% of a CPU for `IDLE_SAMPLES` consecutive samples (about 2 s each).
  During the step a background sampler watches every other container; if one
  goes over 5%, the step is discarded and repeated (up to `MAX_ATTEMPTS`).
  `env.txt` reports how many steps were repeated. Caches are never dropped
  while another container is busy.
- Names carry the last word of the worktree path (`positions-exp-<tag>-*`)
  and the label `positions.experiment.dir=<this folder>`. The script refuses
  to start if one of its names is taken by something without that label, and
  it removes only what it created.

`merge_results.py NEW_DIR OLD_DIR VARIANT... [--keep-new PREFIX]` carries the
rows of some variants over from an earlier results folder and regenerates the
summary (used to keep the disk and ram numbers of earlier runs).

## Adding a variant

Create `variants/<name>/` with one `.c` file, a `variant.conf` with its
`LoadModule` line (module file `/usr/lib/apache2/modules/mod_positions_<name>.so`)
and a `variant.env` with `RELOAD_ON_UPDATE`. `bench.sh` picks it up, compares it
with `disk` and measures it. The handlers, directives and JSON output must
stay the same as the baseline.

## Cleaning up

`bench.sh` removes its containers and network when it ends. It keeps the two
images, so the next run builds faster. To remove them:

```sh
docker rmi positions-exp-server-<tag> positions-exp-client-<tag>
```
