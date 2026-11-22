#!/bin/bash
PORT=${PORT:-8081}
BASE_URL="http://localhost:${PORT}"

response_tree=$(curl -s -w "\n%{http_code}" "${BASE_URL}/tree/italy/emilia-romagna")
http_tree=$(echo "$response_tree" | tail -n 1)
response_tree=$(echo "$response_tree" | sed '$d')
if [[ "$http_tree" != "200" ]]; then
	echo "HTTP 200 expected from /tree/italy/emilia-romagna, got '$http_tree'."
	exit 7
fi
russi_48026=$(echo "$response_tree" | jq -r '.["ravenna"].russi["48026"]')
if [[ -z "$russi_48026" || "$russi_48026" == "null" ]]; then
	echo "'russi: { \"48026\": {} }' not found in the response."
	exit 1
fi
trento=$(echo "$response_tree" | jq -r '.["trento"]')
if [[ "$trento" != "null" ]]; then
	echo "Found Trento in Emilia Romagna ?"
	exit 2
fi
http_tree_missing=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/tree/italy/nope")
if [[ "$http_tree_missing" != "404" ]]; then
	echo "Not found expected for /tree/italy/nope"
	exit 10
fi
response_positions=$(curl -s -w "\n%{http_code}" "${BASE_URL}/positions/italy/emilia-romagna/ravenna")
http_positions=$(echo "$response_positions" | tail -n 1)
response_positions=$(echo "$response_positions" | sed '$d')
if [[ "$http_positions" != "200" ]]; then
	echo "HTTP 200 expected from /positions/italy/emilia-romagna/ravenna, got '$http_positions'."
	exit 8
fi
russi=$(echo "$response_positions" | jq -r '. | index("russi")')
if [[ -z "$russi" || "$russi" == "null" ]]; then
	echo "Russi not found under ravenna"
	exit 3
fi
er_under_ra=$(echo "$response_positions" | jq -r '. | index("emilia-romagna")')
if [[ "$er_under_ra" != "null" ]]; then
	echo "emilia-romagna found under ravenna ?!"
	exit 4
fi
response_cap=$(curl -s -w "\n%{http_code}" "${BASE_URL}/italiancaps/48026")
http_cap=$(echo "$response_cap" | tail -n 1)
response_cap=$(echo "$response_cap" | sed '$d')
if [[ "$http_cap" != "200" ]]; then
	echo "HTTP 200 expected from /italiancaps/48026, got '$http_cap'."
	exit 9
fi
if [[ "$response_cap" != "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]]; then
	echo "Russi not found for cap 48026"
	exit 5
fi
http_error=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/italiancaps/00000")
if [[ "$http_error" != "404" ]]; then
	echo "Not found expected for cap 00000"
	exit 6
fi

http_bad=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/italiancaps/4802")
if [[ "$http_bad" != "404" ]]; then
	echo "Not found expected for cap 4802"
	exit 11
fi
http_bad=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/italiancaps/480266")
if [[ "$http_bad" != "404" ]]; then
	echo "Not found expected for cap 480266"
	exit 11
fi
http_bad=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/italiancaps/abcde")
if [[ "$http_bad" != "404" ]]; then
	echo "Not found expected for cap abcde"
	exit 11
fi

# ---- MessagePack data file: build and serving checks ----
# These checks run inside the container (default name: positions, see README).
CONTAINER=${CONTAINER:-positions}

# The builder rebuilds, from the directories, exactly the file being served.
if ! docker exec "$CONTAINER" positions-build-msgpack /tree /cap /tmp/check.msgpack 2>/dev/null; then
	echo "positions-build-msgpack failed inside the container"
	exit 12
fi
if ! docker exec "$CONTAINER" cmp -s /tmp/check.msgpack /data/positions.msgpack; then
	echo "Rebuilt MessagePack file differs from the served /data/positions.msgpack"
	exit 13
fi
docker exec "$CONTAINER" rm -f /tmp/check.msgpack

# Answers come from the file, not from the directories: a new directory must
# not appear until the file is rebuilt and Apache is restarted gracefully.
docker exec "$CONTAINER" mkdir /tree/italy/zz-msgpack-check || exit 14
in_list=$(curl -s "${BASE_URL}/positions/italy" | jq -r '. | index("zz-msgpack-check")')
if [[ "$in_list" != "null" ]]; then
	echo "New directory visible without rebuilding the MessagePack file"
	docker exec "$CONTAINER" rmdir /tree/italy/zz-msgpack-check
	exit 15
fi
docker exec "$CONTAINER" positions-build-msgpack /tree /cap /data/positions.msgpack 2>/dev/null || exit 16
docker exec "$CONTAINER" apachectl -k graceful || exit 17
seen=null
for i in $(seq 1 50); do
	seen=$(curl -s "${BASE_URL}/positions/italy" | jq -r '. | index("zz-msgpack-check")')
	[[ -n "$seen" && "$seen" != "null" ]] && break
	sleep 0.2
done
if [[ -z "$seen" || "$seen" == "null" ]]; then
	echo "New directory not served after rebuilding the file and a graceful restart"
	exit 18
fi

# Put the data back: remove the directory, rebuild, restart, old answer again.
docker exec "$CONTAINER" rmdir /tree/italy/zz-msgpack-check || exit 19
docker exec "$CONTAINER" positions-build-msgpack /tree /cap /data/positions.msgpack 2>/dev/null || exit 16
docker exec "$CONTAINER" apachectl -k graceful || exit 17
seen=0
for i in $(seq 1 50); do
	seen=$(curl -s "${BASE_URL}/positions/italy" | jq -r '. | index("zz-msgpack-check")')
	[[ "$seen" == "null" ]] && break
	sleep 0.2
done
if [[ "$seen" != "null" ]]; then
	echo "Removed directory still served after rebuilding the file and a graceful restart"
	exit 20
fi
response_positions=$(curl -s "${BASE_URL}/positions/italy/emilia-romagna/ravenna")
if [[ "$(echo "$response_positions" | jq -r '. | index("russi")')" == "null" ]]; then
	echo "Russi not found under ravenna after the rebuild checks"
	exit 21
fi

# ---- /v1: country answers under an ISO 3166-1 alpha-2 code ----
headers=$(mktemp)

# /v1/IT/{path} answers with the node; /v1/children/IT/{path} lists the same
# children as /positions/italy/{path}, sorted by directory name
for path in "" "/emilia-romagna" "/emilia-romagna/ravenna"; do
	v1_response=$(curl -s -D "$headers" -w "\n%{http_code}" "${BASE_URL}/v1/IT${path}")
	v1_http=$(echo "$v1_response" | tail -n 1)
	v1_body=$(echo "$v1_response" | sed '$d')
	if [[ "$v1_http" != "200" ]]; then
		echo "HTTP 200 expected from /v1/IT${path}, got '$v1_http'."
		exit 22
	fi
	if ! grep -qi '^access-control-allow-origin:' "$headers"; then
		echo "Access-Control-Allow-Origin missing on /v1/IT${path}"
		exit 23
	fi
	old_positions=$(curl -s "${BASE_URL}/positions/italy${path}" | jq -c 'sort')
	v1_children=$(curl -s "${BASE_URL}/v1/children/IT${path}")
	if [[ "$(echo "$v1_children" | jq -c '[.children[].key]')" != "$old_positions" ]]; then
		echo "/v1/children/IT${path} differs from /positions/italy${path}"
		exit 24
	fi
	if [[ "$(echo "$v1_body" | jq '.children_count')" != "$(echo "$old_positions" | jq length)" ]]; then
		echo "/v1/IT${path} children_count differs from /positions/italy${path}"
		exit 25
	fi
done

# unknown country code, unknown path, lowercase code: the not_found JSON
# error, with the CORS header on the error answers too
for bad in "/v1/XX" "/v1/IT/nope" "/v1/it" "/v1" "/v1/" "/v1/ITA"; do
	bad_response=$(curl -s -D "$headers" -w "\n%{http_code}" "${BASE_URL}${bad}")
	bad_http=$(echo "$bad_response" | tail -n 1)
	bad_body=$(echo "$bad_response" | sed '$d')
	if [[ "$bad_http" != "404" || "$bad_body" != "{\"error\":\"not_found\"}" ]]; then
		echo "not_found JSON error expected from ${bad}, got '$bad_http' '$bad_body'."
		exit 26
	fi
	if ! grep -qi '^access-control-allow-origin:' "$headers"; then
		echo "Access-Control-Allow-Origin missing on error answer ${bad}"
		exit 27
	fi
done

# the IT -> italy link lives in the metadata file of the country directory
code=$(docker exec "$CONTAINER" cat /tree/italy/country-code)
if [[ "$code" != "IT" ]]; then
	echo "Metadata file /tree/italy/country-code does not hold IT"
	exit 28
fi

# ---- /v1/AT: the Austrian tree from the Statistik Austria open data ----
# /v1/AT/{path} answers with the node; /v1/children/AT/{path} lists the same
# children as /positions/austria/{path}, sorted by directory name
for path in "" "/tirol" "/tirol/innsbruck-stadt" "/tirol/innsbruck-stadt/innsbruck" "/wien" "/kaernten/villach-stadt/villach"; do
	v1_response=$(curl -s -D "$headers" -w "\n%{http_code}" "${BASE_URL}/v1/AT${path}")
	v1_http=$(echo "$v1_response" | tail -n 1)
	v1_body=$(echo "$v1_response" | sed '$d')
	if [[ "$v1_http" != "200" ]]; then
		echo "HTTP 200 expected from /v1/AT${path}, got '$v1_http'."
		exit 29
	fi
	if ! grep -qi '^access-control-allow-origin:' "$headers"; then
		echo "Access-Control-Allow-Origin missing on /v1/AT${path}"
		exit 30
	fi
	old_positions=$(curl -s "${BASE_URL}/positions/austria${path}" | jq -c 'sort')
	if [[ "$(curl -s "${BASE_URL}/v1/children/AT${path}?limit=1000" | jq -c '[.children[].key]')" != "$old_positions" ]]; then
		echo "/v1/children/AT${path} differs from /positions/austria${path}"
		exit 31
	fi
	if [[ "$(echo "$v1_body" | jq '.children_count')" != "$(echo "$old_positions" | jq length)" ]]; then
		echo "/v1/AT${path} children_count differs from /positions/austria${path}"
		exit 32
	fi
done

# the nine states under the country, Vienna among them as one node
states=$(curl -s "${BASE_URL}/v1/children/AT" | jq -c '[.children[].key]')
if [[ "$states" != '["burgenland","kaernten","niederoesterreich","oberoesterreich","salzburg","steiermark","tirol","vorarlberg","wien"]' ]]; then
	echo "The nine Austrian states expected under /v1/AT, got $states"
	exit 33
fi
# real places at their level, and not elsewhere
for check in "tirol:innsbruck-stadt" "tirol/innsbruck-stadt:innsbruck" "niederoesterreich:sankt-poelten-stadt" \
	"salzburg/salzburg-stadt:salzburg" "wien:wien-1-innere-stadt" "wien:wien-23-liesing" "wien:wien-18-waehring" \
	"steiermark/graz-stadt:graz" "oberoesterreich/linz-stadt:linz"; do
	where=${check%%:*}
	what=${check#*:}
	found=$(curl -s "${BASE_URL}/v1/children/AT/${where}?limit=1000" | jq -r --arg w "$what" '[.children[].key] | index($w)')
	if [[ -z "$found" || "$found" == "null" ]]; then
		echo "${what} not found under /v1/AT/${where}"
		exit 34
	fi
done
if [[ "$(curl -s "${BASE_URL}/v1/children/AT/tirol" | jq -r '[.children[].key] | index("graz-stadt")')" != "null" ]]; then
	echo "graz-stadt found in Tirol ?"
	exit 35
fi
wien_count=$(curl -s "${BASE_URL}/v1/children/AT/wien" | jq '.children | length')
if [[ "$wien_count" != "23" ]]; then
	echo "23 districts expected under /v1/AT/wien, got '$wien_count'"
	exit 36
fi
for bad in "/v1/AT/nope" "/v1/AT/tirol/nope" "/v1/at" "/v1/AT/wien/wien"; do
	bad_response=$(curl -s -w "\n%{http_code}" "${BASE_URL}${bad}")
	if [[ "$(echo "$bad_response" | tail -n 1)" != "404" || "$(echo "$bad_response" | sed '$d')" != "{\"error\":\"not_found\"}" ]]; then
		echo "not_found JSON error expected from ${bad}"
		exit 37
	fi
done

# metadata: the country code, the official names, the three roles of Vienna
if [[ "$(docker exec "$CONTAINER" cat /tree/austria/country-code)" != "AT" ]]; then
	echo "Metadata file /tree/austria/country-code does not hold AT"
	exit 38
fi
for check in "kaernten:Kärnten" "tirol/kitzbuehel:Kitzbühel" "wien/wien-15-rudolfsheim-fuenfhaus:Wien 15.,Rudolfsheim-Fünfhaus" \
	"niederoesterreich/sankt-poelten-stadt:Sankt Pölten (Stadt)"; do
	where=${check%%:*}
	name=${check#*:}
	if [[ "$(docker exec "$CONTAINER" sed -n 's/^name: //p' "/tree/austria/${where}/metadata")" != "$name" ]]; then
		echo "Official name '${name}' expected in /tree/austria/${where}/metadata"
		exit 39
	fi
done
wien_meta=$(docker exec "$CONTAINER" cat /tree/austria/wien/metadata)
for line in "type: bundesland" "role: bundesland" "code: 9" "role: bezirk" "code: 900" "role: gemeinde" "code: 90001"; do
	if ! grep -qx "$line" <<< "$wien_meta"; then
		echo "'${line}' missing in /tree/austria/wien/metadata"
		exit 40
	fi
done
missing=$(docker exec "$CONTAINER" sh -c 'find /tree/austria -mindepth 1 -type d ! -exec test -f {}/metadata \; -print | wc -l')
if [[ "$missing" != "0" ]]; then
	echo "${missing} Austrian directories without a metadata file"
	exit 41
fi


# ---- /v1 levels, types, roles, codes, meta and /v1/children ----
# v1_get URL -> sets v1_http and v1_body, headers in $headers
v1_get() {
	local r
	r=$(curl -s -D "$headers" -w "\n%{http_code}" "${BASE_URL}$1")
	v1_http=$(echo "$r" | tail -n 1)
	v1_body=$(echo "$r" | sed '$d')
}
expect_404() {
	v1_get "$1"
	if [[ "$v1_http" != "404" || "$v1_body" != "{\"error\":\"not_found\"}" ]]; then
		echo "not_found JSON error expected from $1, got '$v1_http' '$v1_body'."
		exit "$2"
	fi
	if ! grep -qi '^access-control-allow-origin:' "$headers"; then
		echo "Access-Control-Allow-Origin missing on $1"
		exit "$2"
	fi
}
expect_400() {
	v1_get "$1"
	if [[ "$v1_http" != "400" || "$v1_body" != "{\"error\":\"bad_request\"}" ]]; then
		echo "bad_request JSON error expected from $1, got '$v1_http' '$v1_body'."
		exit "$2"
	fi
	if ! grep -qi '^access-control-allow-origin:' "$headers"; then
		echo "Access-Control-Allow-Origin missing on $1"
		exit "$2"
	fi
}
# expect_node URL key name position type code: the node fields, code a string
expect_node() {
	v1_get "$1"
	local got
	got=$(echo "$v1_body" | jq -c '[.key, .name, .position, .type, .code, (.code | type), (.children_count | type)]')
	local want
	want=$(jq -cn --arg k "$2" --arg n "$3" --argjson p "$4" --arg t "$5" --arg c "$6" '[$k, $n, $p, $t, $c, "string", "number"]')
	if [[ "$v1_http" != "200" || "$got" != "$want" ]]; then
		echo "$1: expected $want, got '$v1_http' $got"
		exit "$7"
	fi
}

# every country answers with its own levels: the types each position can have
v1_get "/v1/IT"
if [[ "$(echo "$v1_body" | jq -c '[.type, .code, .levels."2", .levels."3", .levels."4"]')" != '["country","IT",["regione"],["provincia"],["comune"]]' ]]; then
	echo "/v1/IT: levels regione, provincia, comune expected, got $v1_body"
	exit 42
fi
v1_get "/v1/AT"
if [[ "$(echo "$v1_body" | jq -c '[.type, .code, .levels."2", .levels."3", .levels."4"]')" != '["country","AT",["bezirk","bundesland","gemeinde"],["bezirk","gemeindebezirk"],["gemeinde"]]' ]]; then
	echo "/v1/AT: levels of Austria expected, got $v1_body"
	exit 43
fi

# a node has its name, its type and its code; codes are strings
expect_node "/v1/IT/emilia-romagna" "emilia-romagna" "Emilia-Romagna" 2 regione "08" 44
expect_node "/v1/IT/emilia-romagna/ravenna" "ravenna" "Ravenna" 3 provincia "039" 44
expect_node "/v1/IT/emilia-romagna/ravenna/russi" "russi" "Russi" 4 comune "039016" 44
expect_node "/v1/AT/tirol" "tirol" "Tirol" 2 bundesland "7" 45
expect_node "/v1/AT/kaernten" "kaernten" "Kärnten" 2 bundesland "2" 45
expect_node "/v1/AT/tirol/innsbruck-stadt" "innsbruck-stadt" "Innsbruck (Stadt)" 3 bezirk "701" 45
expect_node "/v1/AT/tirol/innsbruck-stadt/innsbruck" "innsbruck" "Innsbruck" 4 gemeinde "70101" 45
expect_node "/v1/AT/steiermark/graz-stadt/graz" "graz" "Graz" 4 gemeinde "60101" 45
expect_node "/v1/AT/wien/wien-1-innere-stadt" "wien-1-innere-stadt" "Wien 1.,Innere Stadt" 3 gemeindebezirk "90101" 46

# a node does not list its children, it counts them
v1_get "/v1/AT/tirol"
if [[ "$(echo "$v1_body" | jq -c 'keys')" != '["children_count","code","id","key","name","name_language","names","other_roles","position","postal_codes","type"]' || "$(echo "$v1_body" | jq .children_count)" != "9" ]]; then
	echo "/v1/AT/tirol: node fields and children_count 9 expected, got $v1_body"
	exit 47
fi

# Vienna: the role of the highest level, then other_roles
expect_node "/v1/AT/wien" "wien" "Wien" 2 bundesland "9" 48
if [[ "$(echo "$v1_body" | jq -c '.other_roles')" != '[{"type":"bezirk","code":"900"},{"type":"gemeinde","code":"90001"}]' ]]; then
	echo "/v1/AT/wien: other_roles bezirk 900, gemeinde 90001 expected, got $v1_body"
	exit 48
fi

# meta picks a role on the last piece
expect_node "/v1/AT/wien?meta=2,gemeinde" "wien" "Wien" 2 gemeinde "90001" 49
if [[ "$(echo "$v1_body" | jq -c '.other_roles')" != '[{"type":"bundesland","code":"9"},{"type":"bezirk","code":"900"}]' ]]; then
	echo "/v1/AT/wien?meta=2,gemeinde: other_roles bundesland, bezirk expected, got $v1_body"
	exit 49
fi
expect_node "/v1/AT/wien?meta=2,bezirk" "wien" "Wien" 2 bezirk "900" 49
expect_node "/v1/AT/wien?meta=2%2Cbundesland" "wien" "Wien" 2 bundesland "9" 49
v1_get "/v1/AT?meta=1,country"
if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.key, .name, .type, .code]')" != '["austria",null,"country","AT"]' ]]; then
	echo "/v1/AT?meta=1,country: the country node expected, got '$v1_http' $v1_body"
	exit 49
fi
# meta on a piece before the last one only checks it
expect_node "/v1/AT/tirol/innsbruck-stadt/innsbruck?meta=2,bundesland" "innsbruck" "Innsbruck" 4 gemeinde "70101" 50
expect_node "/v1/AT/tirol/innsbruck-stadt/innsbruck?meta=3,bezirk&meta=4,gemeinde" "innsbruck" "Innsbruck" 4 gemeinde "70101" 50
expect_node "/v1/IT/emilia-romagna/ravenna/russi?meta=2,regione&meta=3,provincia" "russi" "Russi" 4 comune "039016" 50
expect_node "/v1/AT/wien/wien-18-waehring?meta=2,gemeinde" "wien-18-waehring" "Wien 18.,Währing" 3 gemeindebezirk "91801" 50
# a wrong type, a missing position or a malformed meta: not_found
expect_404 "/v1/AT/wien?meta=2,regione" 51
expect_404 "/v1/AT/tirol?meta=2,gemeinde" 51
expect_404 "/v1/AT/tirol/innsbruck-stadt/innsbruck?meta=3,gemeinde" 51
expect_404 "/v1/IT/emilia-romagna/ravenna?meta=2,bundesland" 51
expect_404 "/v1/IT/emilia-romagna/ravenna?meta=3,comune" 51
expect_404 "/v1/AT/wien?meta=3,gemeindebezirk" 52
expect_404 "/v1/IT/emilia-romagna?meta=9,comune" 52
expect_404 "/v1/AT/wien?meta=0,bundesland" 52
expect_404 "/v1/AT/wien?meta=x,bundesland" 52
expect_404 "/v1/AT/wien?meta=2" 52
expect_404 "/v1/AT/wien?meta=2," 52

# /v1/children: defaults, sorted by directory name, children_count, CORS
v1_get "/v1/children/AT/wien"
if [[ "$v1_http" != "200" ]] || ! grep -qi '^access-control-allow-origin:' "$headers"; then
	echo "HTTP 200 with CORS expected from /v1/children/AT/wien, got '$v1_http'"
	exit 53
fi
if [[ "$(echo "$v1_body" | jq -c '[.limit, .offset, .children_count, (.children | length)]')" != '[100,0,23,23]' ]]; then
	echo "/v1/children/AT/wien: limit 100, offset 0, 23 children expected, got $(echo "$v1_body" | jq -c '[.limit, .offset, .children_count]')"
	exit 53
fi
keys=$(echo "$v1_body" | jq -c '[.children[].key]')
if [[ "$keys" != "$(echo "$keys" | jq -c 'sort')" ]]; then
	echo "/v1/children/AT/wien not sorted by directory name: $keys"
	exit 54
fi
# the children of Vienna are always its districts, whatever role is chosen
for q in "" "?meta=2,bundesland" "?meta=2,bezirk" "?meta=2,gemeinde"; do
	v1_get "/v1/children/AT/wien${q}"
	if [[ "$(echo "$v1_body" | jq -c '[.children_count, ([.children[].type] | unique)]')" != '[23,["gemeindebezirk"]]' ]]; then
		echo "/v1/children/AT/wien${q}: the 23 gemeindebezirk expected, got $v1_body"
		exit 55
	fi
done
# children are nodes with name, type, code and children_count
v1_get "/v1/children/AT/tirol/innsbruck-stadt"
if [[ "$(echo "$v1_body" | jq -c '.children')" != '[{"key":"innsbruck","id":"70101","name":"Innsbruck","name_language":"de","names":{"de":"Innsbruck"},"position":4,"type":"gemeinde","code":"70101","other_roles":[],"postal_codes":["6020","6022","6023","6024","6026","6028","6029","6080"],"children_count":0}]' ]]; then
	echo "/v1/children/AT/tirol/innsbruck-stadt: Innsbruck expected, got $v1_body"
	exit 56
fi
v1_get "/v1/children/IT/emilia-romagna"
if [[ "$(echo "$v1_body" | jq -c '.children[] | select(.key == "ravenna") | [.key, .type, .code, .children_count]')" != '["ravenna","provincia","039",2]' ]]; then
	echo "/v1/children/IT/emilia-romagna: Ravenna expected, got $v1_body"
	exit 56
fi
# limit and offset
v1_get "/v1/children/AT/wien?limit=2&offset=1"
if [[ "$(echo "$v1_body" | jq -c '[.limit, .offset, .children_count, [.children[].key]]')" != "[2,1,23,$(echo "$keys" | jq -c '.[1:3]')]" ]]; then
	echo "/v1/children/AT/wien?limit=2&offset=1: second and third district expected, got $v1_body"
	exit 57
fi
v1_get "/v1/children/AT/niederoesterreich/amstetten?limit=5000"
if [[ "$(echo "$v1_body" | jq -c '[.limit, .offset]')" != '[1000,0]' ]]; then
	echo "limit 5000 must become 1000, got $v1_body"
	exit 58
fi
v1_get "/v1/children/AT/wien?limit=0"
if [[ "$(echo "$v1_body" | jq -c '[.limit, .children_count, .children]')" != '[0,23,[]]' ]]; then
	echo "limit 0: empty list expected, got $v1_body"
	exit 58
fi
for off in 23 24 1000000 99999999999; do
	v1_get "/v1/children/AT/wien?offset=${off}"
	if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.children_count, .children]')" != '[23,[]]' ]]; then
		echo "offset ${off} after the last child: empty list expected, got '$v1_http' $v1_body"
		exit 59
	fi
done
v1_get "/v1/children/AT/wien?offset=22"
if [[ "$(echo "$v1_body" | jq -c '[.children[].key]')" != "$(echo "$keys" | jq -c '.[22:]')" ]]; then
	echo "offset 22: the last district expected, got $v1_body"
	exit 59
fi
for bad in "limit=-1" "offset=-1" "limit=-0" "limit=abc" "offset=1.5" "limit=" "offset=" "limit=1e3" "limit=+5" "limit=10&offset=x"; do
	expect_400 "/v1/children/AT/wien?${bad}" 60
done
# meta on /v1/children checks the same way
v1_get "/v1/children/IT/emilia-romagna/ravenna?meta=2,regione&meta=3,provincia"
if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.children[].key]')" != '["ravenna","russi"]' ]]; then
	echo "/v1/children/IT/emilia-romagna/ravenna with meta: ravenna and russi expected, got '$v1_http' $v1_body"
	exit 61
fi
expect_404 "/v1/children/AT/wien?meta=2,regione" 62
expect_404 "/v1/children/AT/wien?meta=3,gemeindebezirk" 62
expect_404 "/v1/children/AT/tirol?meta=2,bezirk" 62
# unknown places and countries on /v1/children
for bad in "/v1/children" "/v1/children/" "/v1/children/XX" "/v1/children/at" "/v1/children/AT/nope" "/v1/children/IT/emilia-romagna/nope"; do
	expect_404 "$bad" 63
done

# every Austrian and Italian typed node has its type in its metadata file
untyped=$(docker exec "$CONTAINER" sh -c 'for f in $(find /tree/austria -name metadata); do grep -q "^type: " "$f" || echo "$f"; done | wc -l')
if [[ "$untyped" != "0" ]]; then
	echo "${untyped} Austrian metadata files without a type"
	exit 64
fi
for check in "italy:country" "italy/emilia-romagna:regione" "italy/emilia-romagna/ravenna:provincia" "italy/emilia-romagna/ravenna/russi:comune" \
	"austria:country" "austria/wien:bundesland" "austria/tirol/innsbruck-stadt:bezirk" "austria/wien/wien-1-innere-stadt:gemeindebezirk"; do
	where=${check%%:*}
	type=${check#*:}
	if [[ "$(docker exec "$CONTAINER" sed -n 's/^type: //p' "/tree/${where}/metadata")" != "$type" ]]; then
		echo "type ${type} expected in /tree/${where}/metadata"
		exit 65
	fi
done
# the types, roles and codes are in the MessagePack file: a rebuild from the
# directories gives the served file (checked above), and the file holds them
if ! docker exec "$CONTAINER" grep -q gemeindebezirk /data/positions.msgpack; then
	echo "types not found in /data/positions.msgpack"
	exit 66
fi


# ---- identifiers: ISO 3166-2 below the country, national codes below ----
# expect_id URL id: the node answers with that id, a string
expect_id() {
	v1_get "$1"
	if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.id, (.id | type)]')" != "[\"$2\",\"string\"]" ]]; then
		echo "$1: id $2 expected, got '$v1_http' $v1_body"
		exit "$3"
	fi
}
# the country: its ISO 3166-1 code
expect_id "/v1/IT" "IT" 67
expect_id "/v1/AT" "AT" 67
# the first level below the country: ISO 3166-2 (Wikidata P300)
expect_id "/v1/IT/emilia-romagna" "IT-45" 68
expect_id "/v1/AT/tirol" "AT-7" 68
expect_id "/v1/AT/salzburg" "AT-5" 68
expect_id "/v1/AT/kaernten" "AT-2" 68
expect_id "/v1/AT/wien" "AT-9" 68
expect_id "/v1/AT/wien?meta=2,gemeinde" "AT-9" 68
# below: the national codes (ISTAT, Statistik Austria)
expect_id "/v1/IT/emilia-romagna/ravenna/russi" "039016" 69
expect_id "/v1/IT/emilia-romagna/forli-cesena" "040" 69
expect_id "/v1/IT/emilia-romagna/forli-cesena/forli" "040012" 69
expect_id "/v1/AT/tirol/innsbruck-stadt" "701" 69
expect_id "/v1/AT/wien/wien-1-innere-stadt" "90101" 69
# the sample data has every province of Emilia-Romagna, each with its capital
v1_get "/v1/children/IT/emilia-romagna"
if [[ "$(echo "$v1_body" | jq -c '[.children[] | [.key, .id, .type]]')" != '[["ferrara","038","provincia"],["forli-cesena","040","provincia"],["modena","036","provincia"],["parma","034","provincia"],["piacenza","033","provincia"],["ravenna","039","provincia"],["reggio-nell-emilia","035","provincia"],["rimini","099","provincia"]]' ]]; then
	echo "/v1/children/IT/emilia-romagna: the eight province expected, got $v1_body"
	exit 70
fi
# places with the same name have different identifiers: a provincia and its capital
for pair in "ferrara:038:038008" "modena:036:036023" "parma:034:034027" "piacenza:033:033032" \
	"ravenna:039:039014" "reggio-nell-emilia:035:035033" "rimini:099:099014"; do
	IFS=: read -r p pid cid <<< "$pair"
	pn=$(curl -s "${BASE_URL}/v1/IT/emilia-romagna/${p}" | jq -c '[.name, .id, .type]')
	cn=$(curl -s "${BASE_URL}/v1/IT/emilia-romagna/${p}/${p}" | jq -c '[.name, .id, .type]')
	if [[ "$(echo "$pn" | jq '.[0]')" != "$(echo "$cn" | jq '.[0]')" \
		|| "$(echo "$pn" | jq -r '.[1]')" != "$pid" || "$(echo "$cn" | jq -r '.[1]')" != "$cid" \
		|| "$(echo "$pn" | jq -r '.[2]')" != "provincia" || "$(echo "$cn" | jq -r '.[2]')" != "comune" ]]; then
		echo "same name, different ids expected for ${p}: provincia $pn, comune $cn"
		exit 71
	fi
done
# Austria: a bundesland and a gemeinde, a bezirk and a gemeinde, two gemeinden
for pair in "/v1/AT/salzburg|/v1/AT/salzburg/salzburg-stadt/salzburg|Salzburg|AT-5|50101" \
	"/v1/AT/steiermark/leoben|/v1/AT/steiermark/leoben/leoben|Leoben|611|61108" \
	"/v1/AT/kaernten/wolfsberg|/v1/AT/kaernten/wolfsberg/wolfsberg|Wolfsberg|209|20923" \
	"/v1/AT/vorarlberg/bregenz/krumbach|/v1/AT/niederoesterreich/wiener-neustadt-land/krumbach|Krumbach|80221|32315" \
	"/v1/AT/vorarlberg/bregenz/warth|/v1/AT/niederoesterreich/neunkirchen/warth|Warth|80239|31843"; do
	IFS='|' read -r a b name aid bid <<< "$pair"
	if [[ "$(curl -s "${BASE_URL}${a}" | jq -c '[.name, .id]')" != "[\"${name}\",\"${aid}\"]" \
		|| "$(curl -s "${BASE_URL}${b}" | jq -c '[.name, .id]')" != "[\"${name}\",\"${bid}\"]" ]]; then
		echo "same name ${name}, ids ${aid} and ${bid} expected on ${a} and ${b}"
		exit 72
	fi
done
# a node without a code has no identifier
for path in "/v1/IT/emilia-romagna/ravenna/russi/48026"; do
	if [[ "$(curl -s "${BASE_URL}${path}" | jq -c '[.key, .id, .code]')" != '["48026",null,null]' ]]; then
		echo "${path}: no id and no code expected"
		exit 73
	fi
done
# every metadata file of Italy and Austria has an id, unique in its country,
# and no two places with the same name share it
meta_dump=$(docker exec "$CONTAINER" sh -c 'for f in $(find /tree/italy /tree/austria -name metadata); do c=${f#/tree/}; c=${c%%/*}; n=$(sed -n "s/^name: //p" "$f"); i=$(sed -n "s/^id: //p" "$f"); printf "%s\t%s\t%s\t%s\n" "$c" "$i" "$n" "$f"; done')
if [[ "$(echo "$meta_dump" | awk -F'\t' '$2 == ""' | wc -l | tr -d ' ')" != "0" ]]; then
	echo "metadata files without an id:"; echo "$meta_dump" | awk -F'\t' '$2 == "" {print $4}'
	exit 74
fi
if [[ -n "$(echo "$meta_dump" | cut -f1,2 | sort | uniq -d)" ]]; then
	echo "ids given twice in a country: $(echo "$meta_dump" | cut -f1,2 | sort | uniq -d)"
	exit 75
fi
same_name_pairs=$(echo "$meta_dump" | awk -F'\t' '$3 != "" {k=$1 "\t" $3; n[k]++} END {p=0; for (k in n) p += n[k]*(n[k]-1)/2; print p}')
if [[ "$same_name_pairs" != "66" ]]; then
	echo "66 pairs of places with the same name expected (7 IT, 59 AT), got ${same_name_pairs}"
	exit 76
fi
# the identifiers are in the MessagePack file
if ! docker exec "$CONTAINER" grep -q "AT-9" /data/positions.msgpack; then
	echo "identifiers not found in /data/positions.msgpack"
	exit 77
fi


# ---- postal codes: a place gives its codes, a code gives its places ----
# a place gives its postal codes, in its own answer
for check in "/v1/AT/tirol/innsbruck-stadt/innsbruck:[\"6020\",\"6022\",\"6023\",\"6024\",\"6026\",\"6028\",\"6029\",\"6080\"]" \
	"/v1/AT/wien/wien-1-innere-stadt:[\"1010\",\"1015\"]" \
	"/v1/AT/tirol/kitzbuehel/kitzbuehel:[\"6370\"]" \
	"/v1/IT/emilia-romagna/ravenna/russi:[\"48026\"]"; do
	where=${check%%:*}
	want=${check#*:}
	got=$(curl -s "${BASE_URL}${where}" | jq -c '.postal_codes')
	if [[ "$got" != "$want" ]]; then
		echo "${where}: postal_codes ${want} expected, got ${got}"
		exit 78
	fi
done
# a place without codes has an empty list: an Italian comune not in the
# sample CAP, a bundesland, the country, and a municipality whose code the
# source does not know (GeoNames still uses its old Gemeindekennziffer)
for where in "/v1/IT/emilia-romagna/parma/parma" "/v1/AT/tirol" "/v1/AT" "/v1/AT/tirol/innsbruck-land/matrei-am-brenner"; do
	if [[ "$(curl -s "${BASE_URL}${where}" | jq -c '.postal_codes')" != "[]" ]]; then
		echo "${where}: an empty postal_codes expected"
		exit 79
	fi
done
# a postal code gives the places it covers
v1_get "/v1/postal/IT/48026"
if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.country, .postal_code, .places_count, [.places[].path], [.places[].place.name]]')" \
	!= '["IT","48026",1,["/emilia-romagna/ravenna/russi"],["Russi"]]' ]]; then
	echo "/v1/postal/IT/48026: Russi expected, got '$v1_http' $v1_body"
	exit 80
fi
v1_get "/v1/postal/AT/1010"
if [[ "$(echo "$v1_body" | jq -c '[.places_count, [.places[].path], [.places[].place.type], [.places[].place.id]]')" \
	!= '[1,["/wien/wien-1-innere-stadt"],["gemeindebezirk"],["90101"]]' ]]; then
	echo "/v1/postal/AT/1010: the first district of Vienna expected, got $v1_body"
	exit 80
fi
# a code that covers more than one municipality
v1_get "/v1/postal/AT/6020"
if [[ "$(echo "$v1_body" | jq -c '[.places_count, ([.places[].place.name] | sort)]')" \
	!= '[4,["Innsbruck","Mutters","Natters","Schönberg im Stubaital"]]' ]]; then
	echo "/v1/postal/AT/6020: four municipalities expected, got $v1_body"
	exit 81
fi
# the two answers agree: every place of a code lists that code
for code in 6020 6370 1010 1220 48026; do
	cc=AT
	[[ "$code" == "48026" ]] && cc=IT
	paths=$(curl -s "${BASE_URL}/v1/postal/${cc}/${code}" | jq -r '.places[].path')
	if [[ -z "$paths" ]]; then
		echo "/v1/postal/${cc}/${code}: no place"
		exit 82
	fi
	for path in $paths; do
		if [[ "$(curl -s "${BASE_URL}/v1/${cc}${path}" | jq -r --arg c "$code" '.postal_codes | index($c)')" == "null" ]]; then
			echo "/v1/${cc}${path} does not list the code ${code}"
			exit 82
		fi
	done
done
# an unknown or malformed code, and an unknown country
for bad in "/v1/postal/AT/9999" "/v1/postal/AT/0" "/v1/postal/IT/6020" "/v1/postal/AT" "/v1/postal/AT/" "/v1/postal" "/v1/postal/XX/6020" "/v1/postal/AT/6020/x" "/v1/postal/at/6020"; do
	expect_404 "$bad" 83
done
# the codes of all the states are loaded: counts computed from the metadata files.
# 19004 source rows give 4240 distinct (place, code) pairs: the source has one
# row per locality, and several localities share a code inside a municipality.
loaded=$(docker exec "$CONTAINER" sh -c 'cat $(find /tree/austria -name metadata) | grep -c "^postal: "')
if [[ "$loaded" != "4240" ]]; then
	echo "4240 place-code pairs expected in the Austrian metadata, got ${loaded}"
	exit 84
fi
# 1062 codes cover more than one place, 1099 places have more than one code
pairs=$(docker exec "$CONTAINER" sh -c 'find /tree/austria -name metadata -exec awk "/^postal: /{print FILENAME, \$2}" {} +')
multi_place=$(echo "$pairs" | awk '{print $2}' | sort | uniq -c | awk '$1 > 1' | wc -l)
multi_code=$(echo "$pairs" | awk '{print $1}' | sort | uniq -c | awk '$1 > 1' | wc -l)
if [[ "$(echo $multi_place)" != "1062" || "$(echo $multi_code)" != "1099" ]]; then
	echo "1062 codes with several places and 1099 places with several codes expected, got ${multi_place} and ${multi_code}"
	exit 84
fi
codes=$(docker exec "$CONTAINER" sh -c 'cat $(find /tree/austria -name metadata) | sed -n "s/^postal: //p" | sort -u | wc -l')
if [[ "$(echo $codes)" != "2372" ]]; then
	echo "2372 distinct Austrian codes expected, got ${codes}"
	exit 84
fi
# every state carries codes, and only the places of the lowest level
for st in burgenland kaernten niederoesterreich oberoesterreich salzburg steiermark tirol vorarlberg wien; do
	n=$(docker exec "$CONTAINER" sh -c "grep -l '^postal: ' \$(find /tree/austria/${st} -name metadata) | wc -l")
	if [[ "$(echo $n)" == "0" ]]; then
		echo "no postal code in ${st}"
		exit 85
	fi
done
not_lowest=$(docker exec "$CONTAINER" sh -c 'grep -l "^postal: " $(find /tree/austria -name metadata) | xargs grep -L "^type: \(gemeinde\|gemeindebezirk\)$" | wc -l')
if [[ "$(echo $not_lowest)" != "0" ]]; then
	echo "${not_lowest} places above the gemeinde carry a postal code"
	exit 85
fi
# /italiancaps keeps the old model: one place per code
if [[ "$(curl -s "${BASE_URL}/italiancaps/48026")" != "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]]; then
	echo "/italiancaps/48026 changed"
	exit 86
fi


# ---- postal codes of all the Austrian states ----
# real places of every state
for check in "/v1/AT/burgenland/eisenstadt-stadt/eisenstadt:[\"7000\",\"7002\"]" \
	"/v1/AT/salzburg/salzburg-stadt/salzburg:[\"5020\",\"5023\",\"5026\",\"5027\",\"5061\",\"5071\",\"5081\",\"5082\"]"; do
	where=${check%%:*}
	want=${check#*:}
	if [[ "$(curl -s "${BASE_URL}${where}" | jq -c '.postal_codes')" != "$want" ]]; then
		echo "${where}: postal_codes ${want} expected"
		exit 87
	fi
done
for check in "/v1/AT/kaernten/klagenfurt-stadt/klagenfurt-am-woerthersee" "/v1/AT/niederoesterreich/sankt-poelten-stadt/st-poelten" \
	"/v1/AT/oberoesterreich/linz-stadt/linz" "/v1/AT/vorarlberg/bregenz/bregenz"; do
	if [[ "$(curl -s "${BASE_URL}${check}" | jq '.postal_codes | length')" -lt 1 ]]; then
		echo "${check}: postal codes expected"
		exit 87
	fi
done
# the largest numbers: Graz has 27 codes, 8160 covers 9 municipalities
if [[ "$(curl -s "${BASE_URL}/v1/AT/steiermark/graz-stadt/graz" | jq '.postal_codes | length')" != "27" ]]; then
	echo "/v1/AT/steiermark/graz-stadt/graz: 27 postal codes expected"
	exit 88
fi
v1_get "/v1/postal/AT/8160"
if [[ "$(echo "$v1_body" | jq -c '[.places_count, [.places[].path]]')" != '[9,["/steiermark/graz-umgebung/kumberg","/steiermark/weiz/gutenberg","/steiermark/weiz/mitterdorf-an-der-raab","/steiermark/weiz/mortantsch","/steiermark/weiz/naas","/steiermark/weiz/passail","/steiermark/weiz/sankt-ruprecht-an-der-raab","/steiermark/weiz/thannhausen","/steiermark/weiz/weiz"]]' ]]; then
	echo "/v1/postal/AT/8160: the nine municipalities expected, got $v1_body"
	exit 88
fi
# a code across three states: 2852 covers six municipalities
v1_get "/v1/postal/AT/2852"
if [[ "$v1_http" != "200" || "$(echo "$v1_body" | jq -c '[.places_count, ([.places[].path | split("/")[1]] | unique)]')" != '[6,["burgenland","niederoesterreich","steiermark"]]' ]]; then
	echo "/v1/postal/AT/2852: places expected, got '$v1_http' $v1_body"
	exit 89
fi
# every row of the source is loaded or counted: rerun the loader on a copy
if command -v python3 >/dev/null && command -v unzip >/dev/null; then
	tmp_tree=$(mktemp -d)
	cp -R data/tree/austria "$tmp_tree/"
	report=$(python3 -I tools/build_austria_postal.py --tree "$tmp_tree/austria" 2>&1)
	rows=$(unzip -p data/sources/geonames/AT.zip AT.txt | grep -c .)
	line=$(echo "$report" | grep '^rows of the source:')
	total=$(echo "$line" | sed -n 's/^rows of the source: \([0-9]*\) .*/\1/p')
	loaded_rows=$(echo "$line" | sed -n 's/.*: \([0-9]*\) loaded, .*/\1/p')
	not_rows=$(echo "$line" | sed -n 's/.* loaded, \([0-9]*\) not linked/\1/p')
	reasons=$(echo "$report" | sed -n 's/^  not linked, \([0-9]*\) rows: .*/\1/p' | paste -sd+ - | bc)
	if [[ "$total" != "$rows" || $((loaded_rows + not_rows)) != "$rows" || "$reasons" != "$not_rows" \
		|| "$loaded_rows" != "19004" || "$not_rows" != "221" ]]; then
		echo "source rows: ${rows}; loader: total ${total}, loaded ${loaded_rows}, not linked ${not_rows}, by reason ${reasons}"
		rm -rf "$tmp_tree"
		exit 90
	fi
	# the copy written again is the tree in the repository
	if ! diff -r -q "$tmp_tree/austria" data/tree/austria >/dev/null; then
		echo "the loader does not reproduce data/tree/austria"
		rm -rf "$tmp_tree"
		exit 90
	fi
	rm -rf "$tmp_tree"
else
	echo "python3 or unzip missing: the row count check needs them"
	exit 90
fi


# ---- /italiancaps: deprecated alias of /v1/postal/IT ----
# every answer says the endpoint is deprecated (RFC 9745) and, for a code,
# where to go instead (Link rel="successor-version", RFC 5829)
for check in "48026:200" "00000:404" "4802:404" "480266:404" "abcde:404" "6020:404"; do
	code=${check%%:*}
	status=${check#*:}
	h=$(curl -s -o /dev/null -D - "${BASE_URL}/italiancaps/${code}" | tr -d '\r')
	if [[ "$(echo "$h" | head -n 1 | cut -d' ' -f2)" != "$status" ]]; then
		echo "/italiancaps/${code}: HTTP ${status} expected"
		exit 91
	fi
	if [[ "$(echo "$h" | sed -n 's/^[Dd]eprecation: //p')" != "@1795132800" ]]; then
		echo "/italiancaps/${code}: Deprecation: @1795132800 expected"
		exit 92
	fi
	if [[ "$(echo "$h" | sed -n 's/^[Ll]ink: //p')" != "</v1/postal/IT/${code}>; rel=\"successor-version\"" ]]; then
		echo "/italiancaps/${code}: Link to /v1/postal/IT/${code} expected, got $(echo "$h" | grep -i '^link:')"
		exit 93
	fi
	if echo "$h" | grep -qi '^sunset:'; then
		echo "/italiancaps/${code}: no Sunset header expected, no retirement date is set"
		exit 94
	fi
done
for path in "/italiancaps" "/italiancaps/" "/italiancaps/48026/x"; do
	h=$(curl -s -o /dev/null -D - "${BASE_URL}${path}" | tr -d '\r')
	if [[ "$(echo "$h" | head -n 1 | cut -d' ' -f2)" != "404" ]] || ! echo "$h" | grep -qi '^deprecation: @1795132800$'; then
		echo "${path}: 404 with the Deprecation header expected"
		exit 92
	fi
done
h=$(curl -s -o /dev/null -D - -X POST "${BASE_URL}/italiancaps/48026" | tr -d '\r')
if [[ "$(echo "$h" | head -n 1 | cut -d' ' -f2)" != "405" ]] || ! echo "$h" | grep -qi '^deprecation: @1795132800$'; then
	echo "POST /italiancaps/48026: 405 with the Deprecation header expected"
	exit 92
fi
# the successor gives the same place: the alias path is "/italy" + the v1 path
successor=$(curl -s -D - -o /dev/null "${BASE_URL}/italiancaps/48026" | tr -d '\r' | sed -n 's/^[Ll]ink: <\([^>]*\)>.*/\1/p')
v1_path=$(curl -s "${BASE_URL}${successor}" | jq -r '.places[0].path')
alias_path=$(curl -s "${BASE_URL}/italiancaps/48026" | jq -r '.path')
if [[ "/italy${v1_path}" != "$alias_path" ]]; then
	echo "the successor ${successor} gives ${v1_path}, the alias ${alias_path}"
	exit 95
fi
# the alias reads the data of /v1/postal (the metadata files), not /cap:
# without the /cap link 48026 still answers; without the postal line it is 404
docker exec "$CONTAINER" sh -c 'rm /cap/48026 && positions-build-msgpack /tree /cap /data/positions.msgpack 2>/dev/null && apachectl -k graceful' || exit 96
seen=""
for i in $(seq 1 50); do
	seen=$(curl -s "${BASE_URL}/italiancaps/48026")
	[[ "$seen" == "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]] && break
	sleep 0.2
done
docker exec "$CONTAINER" sh -c 'ln -s /tree/italy/emilia-romagna/ravenna/russi /cap/48026'
if [[ "$seen" != "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]]; then
	echo "/italiancaps/48026 without the /cap link: Russi expected, got ${seen}"
	exit 96
fi
docker exec "$CONTAINER" sh -c 'cp /tree/italy/emilia-romagna/ravenna/russi/metadata /tmp/russi.metadata && sed -i "/^postal: /d" /tree/italy/emilia-romagna/ravenna/russi/metadata && positions-build-msgpack /tree /cap /data/positions.msgpack 2>/dev/null && apachectl -k graceful' || exit 97
gone=""
for i in $(seq 1 50); do
	gone=$(curl -s -o /dev/null -w "%{http_code}" "${BASE_URL}/italiancaps/48026")
	[[ "$gone" == "404" ]] && break
	sleep 0.2
done
docker exec "$CONTAINER" sh -c 'cp /tmp/russi.metadata /tree/italy/emilia-romagna/ravenna/russi/metadata && positions-build-msgpack /tree /cap /data/positions.msgpack 2>/dev/null && apachectl -k graceful' || exit 97
if [[ "$gone" != "404" ]]; then
	echo "/italiancaps/48026 without the postal line: 404 expected, got ${gone}"
	exit 97
fi
back=""
for i in $(seq 1 50); do
	back=$(curl -s "${BASE_URL}/italiancaps/48026")
	[[ "$back" == "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]] && break
	sleep 0.2
done
if [[ "$back" != "{\"path\":\"/italy/emilia-romagna/ravenna/russi\"}" ]] \
	|| ! docker exec "$CONTAINER" positions-build-msgpack /tree /cap /tmp/check.msgpack 2>/dev/null \
	|| ! docker exec "$CONTAINER" cmp -s /tmp/check.msgpack /data/positions.msgpack; then
	echo "data not restored after the /italiancaps checks"
	exit 98
fi
docker exec "$CONTAINER" rm -f /tmp/check.msgpack /tmp/russi.metadata
# the other old endpoints carry no Deprecation header
for path in "/tree/italy" "/positions/italy" "/v1/IT"; do
	if curl -s -o /dev/null -D - "${BASE_URL}${path}" | grep -qi '^deprecation:'; then
		echo "${path}: no Deprecation header expected"
		exit 99
	fi
done


# ---- names in several languages, chosen by Accept-Language ----
BZ="/v1/IT/trentino-alto-adige-sudtirol/bolzano-bozen/bolzano"
# name_for HEADER PATH -> [name, name_language]
name_for() {
	if [[ -n "$1" ]]; then
		curl -s -H "Accept-Language: $1" "${BASE_URL}$2" | jq -c '[.name, .name_language]'
	else
		curl -s "${BASE_URL}$2" | jq -c '[.name, .name_language]'
	fi
}
# Bolzano and Bozen are one place: one node, two names
if [[ "$(curl -s "${BASE_URL}${BZ}" | jq -c '[.key, .id, .type, .code, .names]')" != '["bolzano","021008","comune","021008",{"it":"Bolzano","de":"Bozen"}]' ]]; then
	echo "${BZ}: the comune 021008 with the names Bolzano (it) and Bozen (de) expected"
	exit 100
fi
# under its real region and province
v1_get "/v1/IT/trentino-alto-adige-sudtirol"
if [[ "$(echo "$v1_body" | jq -c '[.name, .id, .type, .code, .children_count]')" != '["Trentino-Alto Adige/Südtirol","IT-32","regione","04",1]' ]]; then
	echo "/v1/IT/trentino-alto-adige-sudtirol: the regione 04, IT-32, expected, got $v1_body"
	exit 101
fi
v1_get "/v1/IT/trentino-alto-adige-sudtirol/bolzano-bozen"
if [[ "$(echo "$v1_body" | jq -c '[.name, .id, .type, .code]')" != '["Bolzano/Bozen","021","provincia","021"]' ]]; then
	echo "/v1/IT/trentino-alto-adige-sudtirol/bolzano-bozen: the provincia 021 expected, got $v1_body"
	exit 101
fi
# the placeholder is gone; the two regions are the children of Italy
expect_404 "/v1/IT/trentino" 102
if [[ "$(curl -s "${BASE_URL}/v1/children/IT" | jq -c '[.children[].key]')" != '["emilia-romagna","trentino-alto-adige-sudtirol"]' ]]; then
	echo "/v1/children/IT: emilia-romagna and trentino-alto-adige-sudtirol expected"
	exit 102
fi
if [[ "$(curl -s "${BASE_URL}/positions/italy" | jq -c 'sort')" != '["emilia-romagna","trentino-alto-adige-sudtirol"]' ]]; then
	echo "/positions/italy: emilia-romagna and trentino-alto-adige-sudtirol expected"
	exit 102
fi
# the header picks the name: primary subtag, q values, fallback to the own name
for check in ":[\"Bolzano\",\"it\"]" "de:[\"Bozen\",\"de\"]" "de-AT:[\"Bozen\",\"de\"]" "DE:[\"Bozen\",\"de\"]" \
	"it:[\"Bolzano\",\"it\"]" "it,de:[\"Bolzano\",\"it\"]" "de,it:[\"Bozen\",\"de\"]" \
	"en;q=0.9,de;q=0.8:[\"Bozen\",\"de\"]" "it;q=0.4,de;q=0.6:[\"Bozen\",\"de\"]" "de;q=0.4,it:[\"Bolzano\",\"it\"]" \
	"fr:[\"Bolzano\",\"it\"]" "*:[\"Bolzano\",\"it\"]" "de;q=0:[\"Bolzano\",\"it\"]" "de;q=0.000:[\"Bolzano\",\"it\"]" \
	"de;q=x:[\"Bolzano\",\"it\"]" "fr, de;q=0.5:[\"Bozen\",\"de\"]"; do
	h=${check%%:*}
	want=${check#*:}
	got=$(name_for "$h" "$BZ")
	if [[ "$got" != "$want" ]]; then
		echo "${BZ} with Accept-Language '${h}': ${want} expected, got ${got}"
		exit 103
	fi
done
# Austria: English names for the bundeslaender and the bezirke, German only below
for check in "/v1/AT/kaernten|en|[\"Carinthia\",\"en\"]" "/v1/AT/kaernten||[\"Kärnten\",\"de\"]" \
	"/v1/AT/wien|en|[\"Vienna\",\"en\"]" "/v1/AT/wien?meta=2,gemeinde|en|[\"Vienna\",\"en\"]" \
	"/v1/AT/tirol/innsbruck-stadt|en|[\"Innsbruck urban area\",\"en\"]" \
	"/v1/AT/tirol/innsbruck-stadt/innsbruck|en|[\"Innsbruck\",\"de\"]" \
	"/v1/AT/niederoesterreich|it, en;q=0.1|[\"Lower Austria\",\"en\"]"; do
	IFS='|' read -r where h want <<< "$check"
	got=$(name_for "$h" "$where")
	if [[ "$got" != "$want" ]]; then
		echo "${where} with Accept-Language '${h}': ${want} expected, got ${got}"
		exit 104
	fi
done
# children and postal answers are localised the same way
if [[ "$(curl -s -H 'Accept-Language: en' "${BASE_URL}/v1/children/AT" | jq -c '[.children[].name]')" != '["Burgenland","Carinthia","Lower Austria","Upper Austria","Salzburg","Styria","Tyrol","Vorarlberg","Vienna"]' ]]; then
	echo "/v1/children/AT in English: the English names of the nine bundeslaender expected"
	exit 105
fi
if [[ "$(curl -s -H 'Accept-Language: de' "${BASE_URL}/v1/children/IT/trentino-alto-adige-sudtirol/bolzano-bozen" | jq -c '[.children[] | [.key, .name]]')" != '[["bolzano","Bozen"]]' ]]; then
	echo "/v1/children of Bolzano/Bozen in German: Bozen expected"
	exit 105
fi
if [[ "$(curl -s -H 'Accept-Language: en' "${BASE_URL}/v1/postal/AT/1010" | jq -r '.places[0].place.name_language')" != "de" ]]; then
	echo "/v1/postal/AT/1010 in English: the German name of the district expected (it has no English name)"
	exit 105
fi
# the names and the keys stay apart: the key never changes with the language
if [[ "$(curl -s -H 'Accept-Language: de' "${BASE_URL}${BZ}" | jq -r '.key')" != "bolzano" ]]; then
	echo "${BZ}: the key must not depend on Accept-Language"
	exit 106
fi
# caches: every /v1 answer says it varies with Accept-Language, errors too;
# the old endpoints do not, and ignore the header
for path in "/v1/IT" "${BZ}" "/v1/children/IT" "/v1/postal/IT/48026" "/v1/IT/nope"; do
	if ! curl -s -o /dev/null -D - "${BASE_URL}${path}" | grep -qi '^vary: accept-language'; then
		echo "${path}: Vary: Accept-Language expected"
		exit 107
	fi
done
for path in "/tree/italy" "/positions/italy" "/italiancaps/48026"; do
	if curl -s -o /dev/null -D - "${BASE_URL}${path}" | grep -qi '^vary:'; then
		echo "${path}: no Vary header expected"
		exit 108
	fi
	if [[ "$(curl -s -H 'Accept-Language: de' "${BASE_URL}${path}")" != "$(curl -s "${BASE_URL}${path}")" ]]; then
		echo "${path}: the answer must not depend on Accept-Language"
		exit 108
	fi
done
# every metadata file with a name says its language; the names are in the file
nolang=$(docker exec "$CONTAINER" sh -c 'grep -l "^name: " $(find /tree/italy /tree/austria -name metadata) | xargs grep -L "^language: " | wc -l')
if [[ "$(echo $nolang)" != "0" ]]; then
	echo "${nolang} metadata files with a name and no language"
	exit 109
fi
if ! docker exec "$CONTAINER" grep -q "Bozen" /data/positions.msgpack; then
	echo "the second names are not in /data/positions.msgpack"
	exit 109
fi

rm -f "$headers"

echo "Test OK"
