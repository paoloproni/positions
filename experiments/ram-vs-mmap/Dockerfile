# Benchmark images. Build context: the repository root.
#   docker build -f experiments/ram-vs-mmap/Dockerfile --target server -t <name> .
#   docker build -f experiments/ram-vs-mmap/Dockerfile --target client -t <name> .
# The synthetic data exists only in these images, never in the real one.

# server-v3-mmap starts from an image built before with --target server-v3.
ARG V3_BASE=positions-exp-server-v3-oak
# server-v3-msgzone starts from an image built before with --target server-v3-mmap.
ARG V3MMAP_BASE=positions-exp-server-v3-mmap-oak

# ---- build every variant module with the same flags as the real Dockerfile ----
FROM debian:bookworm AS build
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
	apache2-dev libapr1-dev libaprutil1-dev build-essential libjson-c-dev libmsgpack-dev \
	&& rm -rf /var/lib/apt/lists/*
COPY experiments/ram-vs-mmap/variants /src/variants
COPY experiments/ram-vs-mmap/tools /src/tools
# The baseline is the module exactly as it is in the repository today.
COPY mod_positions.c /src/variants/disk/mod_positions.c
# LOGS=quiet (default): Apache 2.4 writes NOTICE messages whatever LogLevel says,
# and the module logs at NOTICE on every request (the disk /tree once per
# directory). The same sed on every variant demotes those per-request calls to
# DEBUG, which LogLevel warn drops before formatting. Startup messages are kept.
# LOGS=today compiles the sources unchanged.
ARG LOGS=quiet
RUN set -e; mkdir /out; \
    if [ "$LOGS" = quiet ]; then sed -i '/ap_log_rerror/s/APLOG_NOTICE/APLOG_DEBUG/' /src/variants/*/*.c; fi; \
    for d in /src/variants/*/; do \
	v=$(basename "$d"); src=$(ls "$d"*.c | head -n 1); \
	extra=""; [ -f "$d/variant.libs" ] && extra=$(cat "$d/variant.libs"); \
	(cd "$d" && apxs -c -n "$v" "$(basename "$src")" -Wc,-I/usr/include/json-c -Wl, -ljson-c $extra); \
	cp "$d/.libs/$(basename "$src" .c).so" "/out/mod_positions_$v.so"; \
	cp "$d/variant.conf" "/out/variant-$v.conf"; \
    done; \
    gcc -O2 -o /out/positions-build-index /src/tools/build_index.c -ljson-c; \
    gcc -O2 -o /out/positions-build-msgpack /src/tools/build_msgpack.c -lmsgpackc; \
    ls -l /out

# ---- synthetic data: small (8000 municipalities) and large (80000) ----
FROM python:3.12-slim-bookworm AS data
COPY experiments/ram-vs-mmap/gen_data.py /gen_data.py
RUN python3 -I /gen_data.py --out /data
# Second synthetic data set (small-v2, large-v2): countries of different
# depths, postal codes with several places. Only the msgpack variant serves
# its postal codes; /positions and /tree are compared with the disk variant.
COPY experiments/ram-vs-mmap/gen_data_v2.py /gen_data_v2.py
RUN python3 -I /gen_data_v2.py --out /data

# ---- load generator and comparison client ----
FROM debian:bookworm AS client
RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends wrk python3 \
	&& rm -rf /var/lib/apt/lists/*
COPY experiments/ram-vs-mmap/client /client
COPY --from=data /data/small/urls /urls/small
COPY --from=data /data/large/urls /urls/large
COPY --from=data /data/urls/small-v2 /urls/small-v2
COPY --from=data /data/urls/large-v2 /urls/large-v2
# The v3 request lists: same paths and codes as v2 (v3 reuses the v2 directories).
RUN python3 -I /client/make_v3_urls.py /urls/small-v2 /urls/small-v3 && \
    python3 -I /client/make_v3_urls.py /urls/large-v2 /urls/large-v3
CMD ["sleep", "infinity"]

# ---- server runtime: same runtime as the real image, one module chosen at start ----
FROM debian:bookworm AS runtime
EXPOSE 80
RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends apache2 libjson-c5 libmsgpackc2 \
	&& apt-get clean && rm -rf /var/lib/apt/lists/*
COPY --from=build /out/*.so /usr/lib/apache2/modules/
COPY --from=build /out/positions-build-index /usr/local/bin/positions-build-index
COPY --from=build /out/positions-build-msgpack /usr/local/bin/positions-build-msgpack
COPY --from=build /out/*.conf /etc/apache2/bench/
COPY experiments/ram-vs-mmap/server/positions-bench.conf /etc/apache2/conf-enabled/positions-bench.conf
COPY experiments/ram-vs-mmap/server/bench-mem experiments/ram-vs-mmap/server/bench-update experiments/ram-vs-mmap/server/bench-update-prebuilt /usr/local/bin/
# LOGS=quiet: the access log is still formatted and written, but to /dev/null, so
# log pages do not grow the container memory in proportion to the request count.
ARG LOGS=quiet
RUN if [ "$LOGS" = quiet ]; then \
	sed -i 's|CustomLog .*|CustomLog /dev/null combined|' /etc/apache2/sites-available/000-default.conf; \
	rm /etc/apache2/conf-enabled/other-vhosts-access-log.conf; fi
ENV VARIANT=disk SIZE=small
# /tmp/t0 records when the container process started, to measure start time.
CMD ["sh", "-c", "date +%s.%N > /tmp/t0 && exec apachectl -D FOREGROUND"]

# ---- server: the first data set (small, large) for every variant ----
FROM runtime AS server
COPY --from=data /data/small /data/small
COPY --from=data /data/large /data/large
# Precompile the index files for the mmap variant from the same data.
RUN positions-build-index /data/small/tree /data/small/cap /data/small/index.bin && \
    positions-build-index /data/large/tree /data/large/cap /data/large/index.bin
# The MessagePack data files for the msgpack variant, from the same data.
RUN positions-build-msgpack /data/small/tree /data/small/cap /data/small/positions.msgpack && \
    positions-build-msgpack /data/large/tree /data/large/cap /data/large/positions.msgpack

# ---- server-v2: the second data set (small-v2, large-v2) for the msgpack variant ----
# Same runtime as "server". It also holds the first small data set, for a byte
# comparison and a control measurement on old data in the same run; the first
# large data set is left out because the Docker VM ran out of inodes (every
# copy of a data set is hundreds of thousands of directories and links).
FROM runtime AS server-v2
COPY --from=data /data/small /data/small
COPY --from=data /data/small-v2 /data/small-v2
COPY --from=data /data/large-v2 /data/large-v2
RUN positions-build-msgpack /data/small/tree /data/small/cap /data/small/positions.msgpack && \
    positions-build-msgpack /data/small-v2/tree /data/small-v2/cap /data/small-v2/positions.msgpack && \
    positions-build-msgpack /data/large-v2/tree /data/large-v2/cap /data/large-v2/positions.msgpack

# ---- server-v3: names in three languages and coordinates for every place ----
# The v3 "data sets" reuse the v2 directories through symbolic links; the
# v3-languages marker makes the builder derive the names and the coordinates
# from each place (see tools/build_msgpack.c), so no third copy of the data
# exists. The v2 files stay untouched for a control measurement on v2 data.
FROM server-v2 AS server-v3
RUN set -e; for s in small large; do \
	mkdir "/data/$s-v3" && cd "/data/$s-v3" && \
	ln -s "../$s-v2/tree" tree && ln -s "../$s-v2/cap" cap && \
	ln -s "../$s-v2/update.env" update.env && : > v3-languages; \
    done && \
    positions-build-msgpack /data/small-v3/tree /data/small-v3/cap /data/small-v3/positions.msgpack && \
    positions-build-msgpack /data/large-v3/tree /data/large-v3/cap /data/large-v3/positions.msgpack

# ---- server-v3-mmap: the mmap variant with names in three languages and coordinates ----
# Starts from the server-v3 image (V3_BASE) as it was measured, so the data
# and the other variants' modules stay exactly the same and no data is copied
# again: only the mmap module, the index builder and the version-2 index files
# of the v3 sets are added. Same compiler flags as the build stage.
FROM debian:bookworm AS build-mmap3
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
	apache2-dev libapr1-dev libaprutil1-dev build-essential libjson-c-dev libmsgpack-dev \
	&& rm -rf /var/lib/apt/lists/*
COPY experiments/ram-vs-mmap/variants/mmap /src/variants/mmap
COPY experiments/ram-vs-mmap/tools /src/tools
ARG LOGS=quiet
RUN set -e; mkdir /out; \
    if [ "$LOGS" = quiet ]; then sed -i '/ap_log_rerror/s/APLOG_NOTICE/APLOG_DEBUG/' /src/variants/mmap/*.c; fi; \
    cd /src/variants/mmap && apxs -c -n mmap mod_positions_mmap.c -Wc,-I/usr/include/json-c -Wl, -ljson-c; \
    cp /src/variants/mmap/.libs/mod_positions_mmap.so /out/mod_positions_mmap.so; \
    gcc -O2 -o /out/positions-build-index /src/tools/build_index.c -ljson-c; \
    ls -l /out

FROM ${V3_BASE} AS server-v3-mmap
COPY --from=build-mmap3 /out/mod_positions_mmap.so /usr/lib/apache2/modules/mod_positions_mmap.so
COPY --from=build-mmap3 /out/positions-build-index /usr/local/bin/positions-build-index
RUN positions-build-index /data/small-v3/tree /data/small-v3/cap /data/small-v3/index.bin && \
    positions-build-index /data/large-v3/tree /data/large-v3/cap /data/large-v3/index.bin

# ---- server-v3-msgzone: msgpack with a lower /positions tail ----
# Starts from the server-v3-mmap image (V3MMAP_BASE): the data and the other
# variants stay byte for byte as measured. Replaced: the msgpack module (zones
# reused per thread; lookups and first-language lists from the sorted child
# names) and the msgpack builder, and the two v3 msgpack files are rebuilt with
# the new "s" key. Same compiler flags as the build stage.
FROM debian:bookworm AS build-msgzone
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
	apache2-dev libapr1-dev libaprutil1-dev build-essential libjson-c-dev libmsgpack-dev \
	&& rm -rf /var/lib/apt/lists/*
COPY experiments/ram-vs-mmap/variants/msgpack /src/variants/msgpack
COPY experiments/ram-vs-mmap/tools /src/tools
ARG LOGS=quiet
RUN set -e; mkdir /out; \
    if [ "$LOGS" = quiet ]; then sed -i '/ap_log_rerror/s/APLOG_NOTICE/APLOG_DEBUG/' /src/variants/msgpack/*.c; fi; \
    cd /src/variants/msgpack && apxs -c -n msgpack mod_positions_msgpack.c -Wc,-I/usr/include/json-c -Wl, -ljson-c $(cat variant.libs); \
    cp /src/variants/msgpack/.libs/mod_positions_msgpack.so /out/mod_positions_msgpack.so; \
    gcc -O2 -o /out/positions-build-msgpack /src/tools/build_msgpack.c -lmsgpackc; \
    ls -l /out

FROM ${V3MMAP_BASE} AS server-v3-msgzone
COPY --from=build-msgzone /out/mod_positions_msgpack.so /usr/lib/apache2/modules/mod_positions_msgpack.so
COPY --from=build-msgzone /out/positions-build-msgpack /usr/local/bin/positions-build-msgpack
RUN positions-build-msgpack /data/small-v3/tree /data/small-v3/cap /data/small-v3/positions.msgpack && \
    positions-build-msgpack /data/large-v3/tree /data/large-v3/cap /data/large-v3/positions.msgpack
