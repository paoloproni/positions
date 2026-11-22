#!/usr/bin/env bash
# Builds the benchmark images, checks that every variant answers with the same
# bytes as the baseline, measures every variant on every data size, and writes
# results/<timestamp>/{raw.csv,summary.md,compare-*.txt,env.txt}.
#
# Settings (environment variables, defaults in brackets):
#   VARIANTS     variants to measure, baseline first          [disk + the others in variants/]
#   COMPARE_VARIANTS  variants checked byte for byte, baseline first [VARIANTS]
#   SIZES        data sizes                                   [small large]
#   RUNS         fresh containers per variant and size        [5]
#   DURATION     seconds measured per scenario                [10]
#   WARMUP       seconds of unmeasured load per scenario      [3]
#   THREADS      wrk threads                                  [4]
#   CONNECTIONS  wrk connections                              [32]
#   SERVER_CPUS  cpuset of the server container               [0,1]
#   CLIENT_CPUS  cpuset of the client container               [4-7]
#   DROP_CACHES  1: drop the Docker VM page cache before each start [1]
#   SKIP_COMPARE 1: skip the byte comparison                  [0]
#   LOGS         quiet or today, see the Dockerfile             [quiet]
#   WAIT_IDLE    1: start a measured run only after every other container
#                on this engine stayed under 5% CPU for IDLE_SAMPLES
#                consecutive samples (about 2 s each)          [1]
#   IDLE_SAMPLES consecutive idle samples required             [8]
#   MAX_ATTEMPTS a measured run during which another container went over
#                5% CPU is discarded and run again, after a random back-off of
#                30 to 180 s, up to this many times          [6]
#   LANG_COMPARE_VARIANTS  variants that all serve v3 answers, compared byte
#                for byte under every Accept-Language variant of
#                lang-headers.txt; differences are recorded, not fatal []
#   SERVER_TARGET Dockerfile target of the server image: server (first data
#                set: small, large) or server-v2 (second data set: small-v2,
#                large-v2, plus small)                      [server]
#
# Names: every container, network, volume and image carries the last word of
# the worktree path (pwd), e.g. positions-exp-oak-*, and the label
# positions.experiment.dir=<this folder>. The script refuses to start if one
# of its names is taken by something without that label, and it removes only
# what it created.
set -euo pipefail
export LC_ALL=C   # decimal points, not commas, in awk and printf

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
TAG=$(basename "$ROOT")   # last word of the worktree path, e.g. elm or oak

if [[ -z "${VARIANTS:-}" ]]; then
	VARIANTS="disk $(ls "$HERE/variants" | grep -vx disk | tr '\n' ' ')"
fi
COMPARE_VARIANTS=${COMPARE_VARIANTS:-$VARIANTS}
SIZES=${SIZES:-"small large"}
RUNS=${RUNS:-5}
DURATION=${DURATION:-10}
WARMUP=${WARMUP:-3}
THREADS=${THREADS:-4}
CONNECTIONS=${CONNECTIONS:-32}
SERVER_CPUS=${SERVER_CPUS:-0,1}
CLIENT_CPUS=${CLIENT_CPUS:-4-7}
DROP_CACHES=${DROP_CACHES:-1}
SKIP_COMPARE=${SKIP_COMPARE:-0}
LOGS=${LOGS:-quiet}
WAIT_IDLE=${WAIT_IDLE:-1}
IDLE_SAMPLES=${IDLE_SAMPLES:-8}
MAX_ATTEMPTS=${MAX_ATTEMPTS:-6}
SCENARIOS="positions caps tree"

PREFIX=positions-exp-$TAG
SERVER_TARGET=${SERVER_TARGET:-server}
IMG_SERVER=positions-exp-$SERVER_TARGET-$TAG
IMG_CLIENT=positions-exp-client-$TAG
NET=$PREFIX-net
VOL=$PREFIX-staging
CLIENT=$PREFIX-client
OWNER_LABEL=positions.experiment.dir
OWNER="$HERE"
OUT=$HERE/results/$(date +%Y%m%d-%H%M%S)
RAW=$OUT/raw.csv
REC_FILE=$RAW
SAMPLES=$OUT/.samples
mkdir -p "$OUT"

log() { echo "[$(date +%H:%M:%S)] $*" >&2; }
server_name() { echo "$PREFIX-$1-$2"; }
record() { echo "$(date +%s),$1,$2,$3,$4,$5" >> "$REC_FILE"; }   # variant,size,run,metric,value

# ---- ownership: create, track and remove only our own resources ----
CREATED=()
NET_CREATED=0
VOL_CREATED=0
SAMPLER_PID=""
cleanup() {
	stop_sampler
	for c in ${CREATED[@]+"${CREATED[@]}"}; do docker rm -f "$c" >/dev/null 2>&1 || true; done
	[[ "$NET_CREATED" == 1 ]] && docker network rm "$NET" >/dev/null 2>&1 || true
	[[ "$VOL_CREATED" == 1 ]] && docker volume rm "$VOL" >/dev/null 2>&1 || true
	rm -f "$OUT/.ready" "$OUT/.cycle" "$SAMPLES"
}
trap cleanup EXIT

owner_of() {   # kind name -> value of the owner label ("" if none), or "absent" if the object does not exist
	local kind=$1 name=$2 field=.Labels
	docker "$kind" inspect "$name" >/dev/null 2>&1 || { echo absent; return 0; }
	[[ "$kind" == image ]] && field=.Config.Labels
	docker "$kind" inspect --format "{{ with $field }}{{ index . \"$OWNER_LABEL\" }}{{ end }}" "$name" 2>/dev/null || true
}

check_names() {
	local o
	for img in "$IMG_SERVER" "$IMG_CLIENT"; do
		o=$(owner_of image "$img")
		if [[ "$o" != absent && "$o" != "$OWNER" ]]; then log "image $img exists and is not ours, stopping"; exit 1; fi
	done
	o=$(owner_of network "$NET")
	[[ "$o" == absent ]] || { log "network $NET exists, stopping"; exit 1; }
	o=$(owner_of volume "$VOL")
	[[ "$o" == absent ]] || { log "volume $VOL exists, stopping"; exit 1; }
	local names; names=$(docker ps -a --format '{{.Names}}' | grep "^$PREFIX-" || true)
	if [[ -n "$names" ]]; then log "containers named $PREFIX-* already exist, stopping: $(echo $names)"; exit 1; fi
}

run_container() {   # name, then docker run arguments after the name
	local name=$1; shift
	docker run -d --name "$name" --label "$OWNER_LABEL=$OWNER" "$@" >/dev/null
	CREATED+=("$name")
}

venv() {   # variant VAR -> value of VAR in variants/<variant>/variant.env, empty if unset
	(
		RELOAD_ON_UPDATE=0 REBUILD_ON_UPDATE=0 BUILD_CMD="" DATA_FILE=""
		# shellcheck disable=SC1090
		. "$HERE/variants/$1/variant.env"
		eval "echo \"\${$2:-}\""
	)
}

# ---- other containers on the same engine ----
others() { docker ps --format '{{.Names}}' | grep -v "^$PREFIX-" || true; }

busy_filter() { awk -v mine="^$PREFIX-" '$1 !~ mine { sub("%", "", $2); if ($2 + 0 > 5) print $1 }'; }

# Other containers using more than 5% of a CPU right now (one sample, about 2 s).
busy_others() {
	docker stats --no-stream --format '{{.Name}} {{.CPUPerc}}' 2>/dev/null | busy_filter || true
}

# Returns only after IDLE_SAMPLES consecutive samples in which no other container was busy.
wait_idle() {
	[[ "$WAIT_IDLE" == 1 ]] || return 0
	local idle=0 waiting=0 b
	while (( idle < IDLE_SAMPLES )); do
		b=$(busy_others)
		if [[ -z "$b" ]]; then
			idle=$((idle + 1))
		else
			idle=0
			if [[ "$waiting" == 0 ]]; then log "waiting: other containers are busy: $(echo $b)"; waiting=1; fi
		fi
	done
	[[ "$waiting" == 1 ]] && log "engine idle again"
	return 0
}

# Samples every container's CPU in the background during a measured run.
start_sampler() {
	: > "$SAMPLES"
	( while :; do docker stats --no-stream --format '{{.Name}} {{.CPUPerc}}' 2>/dev/null; done ) >> "$SAMPLES" &
	SAMPLER_PID=$!
}

stop_sampler() {
	[[ -n "$SAMPLER_PID" ]] || return 0
	pkill -P "$SAMPLER_PID" 2>/dev/null || true
	kill "$SAMPLER_PID" 2>/dev/null || true
	wait "$SAMPLER_PID" 2>/dev/null || true
	SAMPLER_PID=""
}

# Names of other containers that went over 5% CPU while the sampler ran.
contended_by() { [[ -f "$SAMPLES" ]] && busy_filter < "$SAMPLES" | sort -u | tr '\n' ' ' || true; }

# Drops the page cache and reclaimable kernel memory of the Docker VM, so every
# variant starts cold and the kernel memory it uses is charged to its own
# container. Returns 1 without dropping while another container is busy,
# because it would disturb it, or when DROP_CACHES=0.
drop_caches() {
	[[ "$DROP_CACHES" == 1 ]] || return 1
	if [[ -n "$(busy_others)" ]]; then log "not dropping caches: other containers are busy"; return 1; fi
	docker run --rm --privileged --name "$PREFIX-dropcaches" --label "$OWNER_LABEL=$OWNER" "$IMG_SERVER" \
		sh -c 'sync; echo 3 > /proc/sys/vm/drop_caches'
}

# Starts a server and prints the milliseconds from container process start to the first 200.
# The poller is started before the container, so its delay does not hide a fast start.
start_server() {   # variant size cpus [extra docker run arguments...]
	local variant=$1 size=$2 cpus=$3 name; shift 3; name=$(server_name "$variant" "$size")
	local ready=$OUT/.ready
	docker exec "$CLIENT" python3 /client/ready.py "$name" /positions/ '[' 300 > "$ready" &
	local poller=$!
	local cpu_args=()
	[[ -n "$cpus" ]] && cpu_args=(--cpuset-cpus "$cpus")
	run_container "$name" --network "$NET" -p 127.0.0.1::80 ${cpu_args[@]+"${cpu_args[@]}"} "$@" \
		-e VARIANT="$variant" -e SIZE="$size" "$IMG_SERVER"
	wait "$poller"
	local t0; t0=$(docker exec "$name" cat /tmp/t0)
	awk -v a="$(cat "$ready")" -v b="$t0" 'BEGIN { printf "%.1f\n", (a - b) * 1000 }'
}

stop_server() { docker rm -f "$(server_name "$1" "$2")" >/dev/null; }

memory() {   # variant size run phase
	docker exec --privileged "$(server_name "$1" "$2")" bench-mem | while IFS== read -r k v; do
		record "$1" "$2" "$3" "mem_$4_${k}_kb" "$v"
	done
}

wrk_run() {   # name size scenario seconds
	docker exec "$CLIENT" wrk -t"$THREADS" -c"$CONNECTIONS" -d"$4"s --timeout 10s \
		-s /client/paths.lua "http://$1:80/" -- "/urls/$2/$3.txt" | grep '^RESULT'
}

update_cost() {   # variant size -> ms from the start of the update to the first new answer
	local variant=$1 size=$2 name; name=$(server_name "$1" "$2")
	local code; code=$(docker exec "$name" sh -c ". /data/$size/update.env; echo \$UPDATE_CODE")
	local ready=$OUT/.ready
	docker exec "$CLIENT" python3 /client/ready.py "$name" "/italiancaps/$code" bench-update-town 300 > "$ready" &
	local poller=$!
	sleep 0.5
	local env_args=(-e RELOAD="$(venv "$variant" RELOAD_ON_UPDATE)" -e REBUILD="$(venv "$variant" REBUILD_ON_UPDATE)")
	local cmd file; cmd=$(venv "$variant" BUILD_CMD); file=$(venv "$variant" DATA_FILE)
	[[ -n "$cmd" ]] && env_args+=(-e BUILD_CMD="$cmd" -e DATA_FILE="$file")
	local t0; t0=$(docker exec "${env_args[@]}" "$name" bench-update 2>/dev/null | tail -n 1)
	wait "$poller"
	awk -v a="$(cat "$ready")" -v b="$t0" 'BEGIN { printf "%.1f\n", (a - b) * 1000 }'
}

# Update with a file already built outside the server container (in the
# staging volume): copy, rename, graceful restart. ms until the first new answer.
update_prebuilt_cost() {   # variant size
	local variant=$1 size=$2 name; name=$(server_name "$1" "$2")
	local code; code=$(docker exec "$name" sh -c ". /data/$size/update.env; echo \$UPDATE_CODE")
	local ready=$OUT/.ready
	docker exec "$CLIENT" python3 /client/ready.py "$name" "/italiancaps/$code" bench-prebuilt-town 300 > "$ready" &
	local poller=$!
	sleep 0.5
	local t0; t0=$(docker exec -e SIZE="$size" -e DATA_FILE="$(venv "$variant" DATA_FILE)" \
		-e STAGED="/staging/$variant-$size.bin" "$name" bench-update-prebuilt 2>/dev/null | tail -n 1)
	wait "$poller"
	awk -v a="$(cat "$ready")" -v b="$t0" 'BEGIN { printf "%.1f\n", (a - b) * 1000 }'
}

# One measured cycle of a variant on a size: fresh container, every metric.
# Rows go to $OUT/.cycle; the caller keeps them only if no other container got busy.
cycle() {   # variant size run
	local v=$1 size=$2 run=$3 name; name=$(server_name "$v" "$size")
	local cmd; cmd=$(venv "$v" BUILD_CMD)
	local mount=()
	if [[ -n "$cmd" ]]; then mount=(-v "$VOL:/staging:ro"); fi
	drop_caches || true
	# start_server runs in a command substitution, where CREATED changes are lost.
	# The name can only be ours: check_names refused to start if it existed.
	CREATED+=("$name")
	record "$v" "$size" "$run" start_ms "$(start_server "$v" "$size" "$SERVER_CPUS" ${mount[@]+"${mount[@]}"})"
	sleep 1
	memory "$v" "$size" "$run" start
	local s line kv k val
	for s in $SCENARIOS; do
		wrk_run "$name" "$size" "$s" "$WARMUP" >/dev/null
		line=$(wrk_run "$name" "$size" "$s" "$DURATION")
		for kv in $line; do
			[[ "$kv" == *=* ]] || continue
			k=${kv%%=*}; val=${kv#*=}
			case $k in
				rps) record "$v" "$size" "$run" "${s}_rps" "$val" ;;
				p50_us) record "$v" "$size" "$run" "${s}_p50_ms" "$(awk -v x="$val" 'BEGIN{printf "%.3f", x/1000}')" ;;
				p99_us) record "$v" "$size" "$run" "${s}_p99_ms" "$(awk -v x="$val" 'BEGIN{printf "%.3f", x/1000}')" ;;
				status_errors|socket_errors) record "$v" "$size" "$run" "${s}_${k}" "$val" ;;
			esac
		done
	done
	memory "$v" "$size" "$run" load
	record "$v" "$size" "$run" update_ms "$(update_cost "$v" "$size")"
	sleep 3
	memory "$v" "$size" "$run" update
	# Whole container after the kernel has freed every cache it can
	# free: what the variant needs, not what it merely filled.
	if drop_caches; then
		sleep 1
		memory "$v" "$size" "$run" reclaim
	fi
	# After every existing metric: the update with a file built elsewhere.
	if [[ -n "$cmd" ]]; then
		record "$v" "$size" "$run" update_prebuilt_ms "$(update_prebuilt_cost "$v" "$size")"
	fi
	stop_server "$v" "$size"
}

# Build time and file size of a variant's data file: one warm-up build, then
# RUNS timed builds in a container on the server CPUs (warm page cache).
builds() {   # variant size
	local v=$1 size=$2 cmd; cmd=$(venv "$1" BUILD_CMD)
	local name=$PREFIX-build-$v-$size r out
	run_container "$name" --cpuset-cpus "$SERVER_CPUS" --entrypoint sleep "$IMG_SERVER" infinity
	docker exec "$name" "$cmd" "/data/$size/tree" "/data/$size/cap" /tmp/out.bin 2>/dev/null
	for ((r = 1; r <= RUNS; r++)); do
		out=$(docker exec "$name" sh -c "t0=\$(date +%s%N); $cmd /data/$size/tree /data/$size/cap /tmp/out.bin 2>/dev/null; \
			t1=\$(date +%s%N); echo \$(( (t1 - t0) / 1000 )) \$(stat -c %s /tmp/out.bin)")
		record "$v" "$size" "$r" build_ms "$(awk -v x="${out% *}" 'BEGIN{printf "%.1f", x/1000}')"
		record "$v" "$size" "$r" file_kb "$(awk -v x="${out#* }" 'BEGIN{printf "%.1f", x/1024}')"
	done
	docker rm -f "$name" >/dev/null
}

# Runs a measured step, discarding and repeating it while another container
# got busy during it. Usage: measured <label> <command...>
RETRIED=0
measured() {
	local label=$1; shift
	local attempt by
	for ((attempt = 1; attempt <= MAX_ATTEMPTS; attempt++)); do
		wait_idle
		if (( attempt == 1 )); then log "$label"; else log "$label (attempt $attempt)"; fi
		: > "$OUT/.cycle"
		REC_FILE=$OUT/.cycle
		start_sampler
		"$@"
		stop_sampler
		REC_FILE=$RAW
		by=$(contended_by)
		if [[ -z "$by" ]]; then
			cat "$OUT/.cycle" >> "$RAW"
			return 0
		fi
		RETRIED=$((RETRIED + 1))
		log "discarded: other containers were busy during it: $by"
		# Random back-off, so that two benchmarks that wait for each other do not
		# restart in lockstep and collide again.
		local backoff=$((30 + RANDOM % 150))
		log "backing off ${backoff}s before the next attempt"
		sleep "$backoff"
	done
	log "kept after $MAX_ATTEMPTS attempts, marked contended"
	cat "$OUT/.cycle" >> "$RAW"
	local first; first=$(head -n 1 "$OUT/.cycle" | cut -d, -f2-4)
	echo "$(date +%s),$first,contended,1" >> "$RAW"
}

# ---- build ----
cd "$ROOT"
check_names
log "building $IMG_SERVER and $IMG_CLIENT (variants: $VARIANTS)"
wait_idle
docker build -q --label "$OWNER_LABEL=$OWNER" -f "$HERE/Dockerfile" --build-arg LOGS="$LOGS" --build-arg V3_BASE="positions-exp-server-v3-$TAG" --build-arg V3MMAP_BASE="positions-exp-server-v3-mmap-$TAG" --target "$SERVER_TARGET" -t "$IMG_SERVER" . >/dev/null
docker build -q --label "$OWNER_LABEL=$OWNER" -f "$HERE/Dockerfile" --build-arg LOGS="$LOGS" --target client -t "$IMG_CLIENT" . >/dev/null
docker network create --label "$OWNER_LABEL=$OWNER" "$NET" >/dev/null
NET_CREATED=1
run_container "$CLIENT" --network "$NET" --cpuset-cpus "$CLIENT_CPUS" "$IMG_CLIENT"

{
	echo "date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
	echo "git: $(git -C "$ROOT" rev-parse --short HEAD) $(git -C "$ROOT" status --porcelain | wc -l | tr -d ' ') changed files"
	echo "docker: $(docker version --format '{{.Server.Version}} {{.Server.Os}}/{{.Server.Arch}}')"
	echo "docker vm: $(docker info --format '{{.NCPU}} cpus, {{.MemTotal}} bytes, kernel {{.KernelVersion}}')"
	echo "host: $(uname -sm)"
	echo "variants: $VARIANTS (byte comparison: $COMPARE_VARIANTS)"
	echo "sizes: $SIZES"
	echo "runs: $RUNS, duration: ${DURATION}s, warmup: ${WARMUP}s, wrk: -t$THREADS -c$CONNECTIONS"
	echo "names: $PREFIX-*, images $IMG_SERVER $IMG_CLIENT"
	echo "other containers at start: $(echo $(others))"
	echo "idle rule: wait for $IDLE_SAMPLES idle samples; discard and repeat a measured step if another container went over 5% CPU (max $MAX_ATTEMPTS attempts)"
	echo "server cpus: $SERVER_CPUS, client cpus: $CLIENT_CPUS, drop caches: $DROP_CACHES, logs: $LOGS"
} > "$OUT/env.txt"
echo "time,variant,size,run,metric,value" > "$RAW"
# Description of each data set, when the generator wrote one.
for size in $SIZES; do
	docker exec "$CLIENT" cat "/urls/$size/stats.txt" > "$OUT/data-$size.txt" 2>/dev/null || rm -f "$OUT/data-$size.txt"
done

# ---- same bytes ----
if [[ "$SKIP_COMPARE" != 1 ]]; then
	for size in $SIZES; do
		wait_idle
		hosts=()
		for v in $COMPARE_VARIANTS; do start_server "$v" "$size" "" >/dev/null; hosts+=("$(server_name "$v" "$size")"); done
		log "comparing $COMPARE_VARIANTS on $size"
		if ! docker exec "$CLIENT" python3 /client/compare.py "/urls/$size/compare.txt" "${hosts[@]}" > "$OUT/compare-$size.txt"; then
			cat "$OUT/compare-$size.txt"; log "responses differ, stopping"; exit 1
		fi
		grep -E '^(requests|mismatches)' "$OUT/compare-$size.txt" | tr '\n' ' ' >&2; echo >&2
		# Data sets with answers no older variant can give (v2) also carry
		# exact expected answers; check the measured variants against them.
		if docker exec "$CLIENT" test -f "/urls/$size/expected.jsonl"; then
			ehosts=()
			for v in $VARIANTS; do
				for c in $COMPARE_VARIANTS; do [[ "$c" == "$v" ]] && ehosts+=("$(server_name "$v" "$size")"); done
			done
			log "checking $VARIANTS on $size against the expected answers"
			if ! docker exec "$CLIENT" python3 /client/check_expected.py "/urls/$size/expected.jsonl" "${ehosts[@]}" > "$OUT/expected-$size.txt"; then
				cat "$OUT/expected-$size.txt"; log "answers differ from the expected ones, stopping"; exit 1
			fi
			grep -E '^(expected|mismatches)' "$OUT/expected-$size.txt" | tr '\n' ' ' >&2; echo >&2
		fi
		# Localized names and coordinates (v3) cannot be byte-compared with any
		# older variant: they are checked semantically against the first
		# comparison variant, which serves the same directories.
		if docker exec "$CLIENT" test -f "/urls/$size/localized"; then
			read -r -a chosts <<< "$COMPARE_VARIANTS"
			for v in $VARIANTS; do
				log "checking localized names and coordinates of $v on $size"
				if ! docker exec "$CLIENT" python3 /client/check_localized.py "/urls/$size" \
					"$(server_name "${chosts[0]}" "$size")" "$(server_name "$v" "$size")" > "$OUT/localized-$size-$v.txt"; then
					cat "$OUT/localized-$size-$v.txt"; log "localized answers differ, stopping"; exit 1
				fi
				grep -E '^(paths|mismatches)' "$OUT/localized-$size-$v.txt" | tr '\n' ' ' >&2; echo >&2
			done
		fi
		# Byte comparison of variants that serve v3 answers, with every
		# Accept-Language variant. A difference is a finding: recorded, not fatal.
		if [[ -n "${LANG_COMPARE_VARIANTS:-}" ]] && docker exec "$CLIENT" test -f "/urls/$size/bytes-lang.txt"; then
			lhosts=()
			for v in $LANG_COMPARE_VARIANTS; do lhosts+=("$(server_name "$v" "$size")"); done
			n=0
			while IFS= read -r header; do
				n=$((n + 1))
				log "comparing $LANG_COMPARE_VARIANTS on $size, Accept-Language: $header"
				docker exec -e ACCEPT_LANGUAGE="$header" "$CLIENT" python3 /client/compare.py \
					"/urls/$size/bytes-lang.txt" "${lhosts[@]}" > "$OUT/compare-lang-$size-$n.txt" || true
				grep -E '^(requests|mismatches)' "$OUT/compare-lang-$size-$n.txt" | tr '\n' ' ' >&2; echo >&2
			done < <(docker exec "$CLIENT" cat "/urls/$size/lang-headers.txt")
		fi
		for v in $COMPARE_VARIANTS; do stop_server "$v" "$size"; done
	done
fi

# ---- data files: build time and size, and the prebuilt files for the update ----
FILE_VARIANTS=""
for v in $VARIANTS; do
	if [[ -n "$(venv "$v" BUILD_CMD)" ]]; then FILE_VARIANTS="$FILE_VARIANTS $v"; fi
done
if [[ -n "$FILE_VARIANTS" ]] && (( RUNS > 0 )); then
	for size in $SIZES; do
		for v in $FILE_VARIANTS; do
			measured "build time $v $size" builds "$v" "$size"
		done
	done
	docker volume create --label "$OWNER_LABEL=$OWNER" "$VOL" >/dev/null
	VOL_CREATED=1
	wait_idle
	for size in $SIZES; do
		for v in $FILE_VARIANTS; do
			cmd=$(venv "$v" BUILD_CMD)
			log "prebuilding the updated $v file for $size (not timed)"
			docker run --rm --name "$PREFIX-prebuild" --label "$OWNER_LABEL=$OWNER" -v "$VOL:/staging" \
				-e SIZE="$size" "$IMG_SERVER" sh -c '
					set -e
					. /data/$SIZE/update.env
					t=/data/$SIZE/tree
					mkdir -p "$t$UPDATE_PROVINCE/bench-update-town/$UPDATE_CODE" "$t$UPDATE_PROVINCE/bench-prebuilt-town/$UPDATE_CODE"
					ln -sfn "$t$UPDATE_PROVINCE/bench-prebuilt-town" "/data/$SIZE/cap/$UPDATE_CODE"
					'"$cmd"' "$t" "/data/$SIZE/cap" "/staging/'"$v"'-$SIZE.bin" 2>/dev/null'
		done
	done
fi

# ---- measurements ----
read -r -a VLIST <<< "$VARIANTS"
for ((run = 1; run <= RUNS; run++)); do
	# Rotate the order every run so no variant always goes first.
	order=()
	for i in "${!VLIST[@]}"; do order+=("${VLIST[$(( (i + run - 1) % ${#VLIST[@]} ))]}"); done
	for size in $SIZES; do
		for v in "${order[@]}"; do
			measured "run $run/$RUNS $v $size" cycle "$v" "$size" "$run"
		done
	done
done
echo "measured steps discarded and repeated because another container got busy: $RETRIED" >> "$OUT/env.txt"

python3 -I "$HERE/summarize.py" "$OUT"
log "results in $OUT"
