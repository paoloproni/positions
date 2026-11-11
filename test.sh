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

echo "Test OK"
