# positions

An Apache HTTP Server module that serves geographical positions as JSON.

## How it works

The places are directories on disk. Each level of the hierarchy is a directory, for example `/tree/austria/tirol/innsbruck-stadt/innsbruck`. A place directory can hold a `metadata` file with its official names, their languages, its type and its codes. A country directory holds a `country-code` file with its ISO 3166-1 alpha-2 code. The postal codes of a place are `postal:` lines in its `metadata` file. The old symbolic links in `/cap`, for example `/cap/48026 -> /tree/italy/emilia-romagna/ravenna/russi`, are still read by `positions-build-msgpack`, but the module no longer uses them.

The module does not read the directories. The program `positions-build-msgpack` (source `build_msgpack.c`) reads them and writes one MessagePack file, `/data/positions.msgpack`. The module (source `mod_positions.c`, it depends on msgpack-c) maps that file into memory at startup and answers every request from it. After a change on disk, rebuild the file and restart Apache gracefully:

```sh
positions-build-msgpack /tree /cap /data/positions.msgpack
apachectl -k graceful
```

The file carries, for every node, its directory name, its children, and, from the `metadata` file, its official names with their languages, its roles with their codes, and on country nodes the types of each position. `build_msgpack.c` describes the layout in its header comment.

## Endpoints

All endpoints accept only `GET` and answer with `Content-Type: application/json`. Errors are JSON with the HTTP status:

| Status | Body |
| ------ | ---- |
| 400 | `{"error":"bad_request"}` (`/v1/children`: bad `limit` or `offset`) |
| 403 | `{"error":"forbidden"}` (the path contains `..`) |
| 404 | `{"error":"not_found"}` |
| 405 | `{"error":"method_not_allowed"}` |

### /v1

Every `/v1` answer, errors included, carries `Access-Control-Allow-Origin: *`.

**Positions.** A position is the number of a piece of the path after `/v1`. The country code is position 1. In `/v1/AT/wien` the piece `wien` is position 2. The country code is two capital letters, taken from the `country-code` file of the country directory; any other code is 404.

**Types.** Each country has its own types:

| Country | Types |
| ------- | ----- |
| IT | `regione`, `provincia`, `comune` |
| AT | `bundesland`, `bezirk`, `gemeinde`; the districts inside Vienna are `gemeindebezirk` |

The country node itself has the type `country`, with its ISO code as its code. A node without a `metadata` file has no type: its `type`, `code` and `name` are `null`.

#### GET /v1/{CC}/{path}

Answers with one node. It does not list the children; `children_count` counts them.

```
GET /v1/AT/tirol/innsbruck-stadt/innsbruck
```

```json
{"key":"innsbruck","id":"70101","name":"Innsbruck","name_language":"de","names":{"de":"Innsbruck"},"position":4,"type":"gemeinde","code":"70101","other_roles":[],"postal_codes":["6020","6022","6023","6024","6026","6028","6029","6080"],"children_count":0}
```

| Field | Meaning |
| ----- | ------- |
| `key` | directory name, the piece of the path |
| `id` | identifier of the place, a string, or `null` (see Identifiers) |
| `name` | official name of the place in the language chosen by `Accept-Language` (see Names and languages), or `null` |
| `name_language` | language of `name`, for example `de`, or `null` |
| `names` | every official name of the place, `{language: name}`, its own language first; `{}` when it has none |
| `position` | position of the node |
| `type`, `code` | the role the node answers with; every code is a string |
| `other_roles` | the other roles of the node, `[{"type":..,"code":..}]`, highest level first; empty for a node with one role |
| `postal_codes` | the postal codes of the place, sorted; empty when it has none |
| `children_count` | number of children |
| `levels` | country nodes only: for each position, the types a node at that position can have |

A node with more roles answers with the role of the highest level, the one nearest to the country, and lists the others in `other_roles`. Vienna is a bundesland, a bezirk and a gemeinde:

```
GET /v1/AT/wien
```

```json
{"key":"wien","id":"AT-9","name":"Wien","name_language":"de","names":{"de":"Wien","en":"Vienna"},"position":2,"type":"bundesland","code":"9","other_roles":[{"type":"bezirk","code":"900"},{"type":"gemeinde","code":"90001"}],"postal_codes":[],"children_count":23}
```

The country node:

```
GET /v1/AT
```

```json
{"key":"austria","id":"AT","name":null,"name_language":null,"names":{},"position":1,"type":"country","code":"AT","other_roles":[],"postal_codes":[],"children_count":9,"levels":{"1":["country"],"2":["bezirk","bundesland","gemeinde"],"3":["bezirk","gemeindebezirk"],"4":["gemeinde"]}}
```

`levels` is computed from the data: position 2 of Austria can be `bezirk` and `gemeinde` because of Vienna. The types of a position are sorted by name. A position where no node has a type has an empty list (position 5 of the Italian sample data holds only the directory `48026`).

#### Names and languages

A place can have official names in more than one language. The answer gives `name` in the language the client asks for with `Accept-Language`, and all of them in `names`:

```
GET /v1/IT/trentino-alto-adige-sudtirol/bolzano-bozen/bolzano
Accept-Language: de-AT, it;q=0.5
```

```json
{"key":"bolzano","id":"021008","name":"Bozen","name_language":"de","names":{"it":"Bolzano","de":"Bozen"},"position":4,"type":"comune","code":"021008","other_roles":[],"postal_codes":[],"children_count":0}
```

- The language ranges of the header are tried in order of their q value, highest first; ranges with equal q keep the header order. `q=0` and malformed ranges are ignored.
- A range is compared by its primary subtag, so `de-AT` and `DE` ask for `de`.
- `*` asks for any language: the place answers with its own name.
- A place with no name in any of the ranges answers with its own name, the `name` of its `metadata` file (Italian for Italy, German for Austria). Without the header, every place answers with its own name, as before.
- `key`, the directory name, never changes with the language.
- The same rule applies to the node answer, to every child of `/v1/children` and to every place of `/v1/postal`.
- Every `/v1` answer, errors included, carries `Vary: Accept-Language`, so a cache keeps one answer per language. `/tree`, `/positions` and `/italiancaps` ignore the header and do not carry `Vary`.

The names come only from the sources recommended in `docs/data/sources/names-and-coordinates.md`:

| Country | Own language | Other names |
| ------- | ------------ | ----------- |
| IT | Italian, ISTAT | the second official name of a comune ("Denominazione altra lingua"), for the sample only Bolzano: `de` Bozen |
| AT | German, Statistik Austria | English (column `en_name`) for the 9 bundeslaender and the 93 bezirke, for example Kärnten -> Carinthia, Innsbruck (Stadt) -> Innsbruck urban area; the gemeinden and the districts of Vienna have no English name in the source |

#### Identifiers

Every place has an identifier, `id`, that does not depend on its name. It is a string, taken from the `id` line of the `metadata` file:

| Position | Identifier | Source | Examples |
| -------- | ---------- | ------ | -------- |
| 1, the country | ISO 3166-1 alpha-2 code | the `country-code` file | `IT`, `AT` |
| 2, first level below the country | ISO 3166-2 code | Wikidata, property P300 | `IT-45` (Emilia-Romagna), `AT-7` (Tirol), `AT-9` (Wien) |
| 3 and below | official national code | ISTAT for Italy, Statistik Austria for Austria | `039` (provincia di Ravenna), `039014` (comune di Ravenna), `701` (Innsbruck (Stadt)), `70101` (Innsbruck) |

The identifier is unique within its country: `positions-build-msgpack` stops if two nodes of a country have the same `id`. Places with the same name have different identifiers, for example the provincia Parma `034` and the comune Parma `034027`, or the bundesland Salzburg `AT-5` and the gemeinde Salzburg `50101`. Vienna has one identifier, `AT-9`, whatever role is chosen with `meta`. A node without a code has no identifier (`null`).

#### Choosing a role: meta

`meta=<position>,<type>` checks that the piece at that position has a role of that type. The query is optional and can be repeated.

- If the piece has no such role, the answer is 404 `not_found`. The same is true if the position does not exist or the value is not `<number>,<type>`.
- If the position is the last piece, the node answers with that role, and the other roles go to `other_roles`.
- If the position is not the last piece, the server only checks it.

```
GET /v1/AT/wien?meta=2,gemeinde
```

```json
{"key":"wien","id":"AT-9","name":"Wien","name_language":"de","names":{"de":"Wien","en":"Vienna"},"position":2,"type":"gemeinde","code":"90001","other_roles":[{"type":"bundesland","code":"9"},{"type":"bezirk","code":"900"}],"postal_codes":[],"children_count":23}
```

```
GET /v1/AT/tirol/innsbruck-stadt/innsbruck?meta=2,bundesland   -> 200, Innsbruck as gemeinde
GET /v1/AT/wien?meta=2,regione                                  -> 404
GET /v1/AT/wien?meta=3,gemeindebezirk                           -> 404, no position 3
```

#### GET /v1/postal/{CC}/{code}

The places a postal code covers. A code can cover several municipalities, and a municipality can have several codes, so this is the other direction of the `postal_codes` field above: the two answers always agree.

```
GET /v1/postal/AT/6020
```

```json
{"country":"AT","postal_code":"6020","places_count":4,"places":[{"path":"/tirol/innsbruck-land/mutters","place":{"key":"mutters","id":"70331","name":"Mutters","name_language":"de","names":{"de":"Mutters"},"position":4,"type":"gemeinde","code":"70331","other_roles":[],"postal_codes":["6020","6162"],"children_count":0}}]}
```

`path` starts at the country, so the place is `/v1/{CC}{path}`. An unknown code, or a code of another country, is 404 `not_found`. `meta`, `limit` and `offset` do not apply here. `/italiancaps` is now a deprecated alias of this endpoint for Italy (see below).

#### GET /v1/children/{CC}/{path}

Lists the children of the node `/v1/{CC}/{path}`, sorted by directory name (byte order). Each child is a node object as above, without `levels`.

| Query | Default | Rule |
| ----- | ------- | ---- |
| `limit` | 100 | decimal digits; above 1000 it becomes 1000 |
| `offset` | 0 | decimal digits; after the last child the list is empty |

A negative value or a value that is not a number gives 400 `bad_request`. The answer shows the `limit` and `offset` it used, and `children_count`. `meta` works as on `/v1/{CC}/{path}`, but only checks: the children of Vienna are always its 23 districts, whatever role is chosen.

```
GET /v1/children/AT/wien?limit=2&offset=1
```

```json
{"limit":2,"offset":1,"children_count":23,"children":[{"key":"wien-10-favoriten","id":"91001","name":"Wien 10.,Favoriten","name_language":"de","names":{"de":"Wien 10.,Favoriten"},"position":3,"type":"gemeindebezirk","code":"91001","other_roles":[],"postal_codes":["1100","1103","1104","1105","1106","1107","1108","1109"],"children_count":0},{"key":"wien-11-simmering","id":"91101","name":"Wien 11.,Simmering","name_language":"de","names":{"de":"Wien 11.,Simmering"},"position":3,"type":"gemeindebezirk","code":"91101","other_roles":[],"postal_codes":["1110","1114","1115"],"children_count":0}]}
```

### Old endpoints

These endpoints read the same file and keep their old answers. `/tree` and `/positions` know only directory names and do not use the metadata. `/italiancaps` is deprecated: it is now an alias of `/v1/postal/IT`, see below.

#### /tree/{path}

The full subtree under a path, as nested JSON objects. Each key is a directory name. A path that does not exist returns 404.

```
GET /tree/italy/emilia-romagna/ravenna
```

```json
{
  "russi":{
    "48026":{
    }
  },
  "ravenna":{
  }
}
```

#### /positions/{path}

The names of the direct subdirectories of a path, as a JSON array, in the order the directories were read when the file was built. A path that does not exist returns 404.

```
GET /positions/italy
```

```json
["trentino-alto-adige-sudtirol", "emilia-romagna"]
```

#### /italiancaps/{code} (deprecated)

`/italiancaps` is an alias of `/v1/postal/IT/{code}` and will be retired. Use `/v1/postal/IT/{code}` instead.

The code must be exactly five digits; anything else returns 404, as before. The answer has the old shape: the path of the place from the data root.

```
GET /italiancaps/48026
```

```
HTTP/1.1 200 OK
Deprecation: @1795132800
Link: </v1/postal/IT/48026>; rel="successor-version"
Content-Type: application/json

{"path":"/italy/emilia-romagna/ravenna/russi"}
```

- **Deprecation** (RFC 9745) says the endpoint is deprecated since 2026-11-20T00:00:00Z (Unix time 1795132800). It is on every answer of `/italiancaps`, errors included.
- **Link** with `rel="successor-version"` (RFC 5829) gives the URL to use instead. It is on every answer whose last piece has only letters and digits. `/italiancaps` and `/italiancaps/` have no code, so they get no Link.
- **No Sunset header** (RFC 8594): it needs the retirement date, and none is set yet.

The data is the same as `/v1/postal/IT`: the `postal:` lines of the metadata files. `/cap` and the `caps` entry of the MessagePack file are no longer read by the module. `positions-build-msgpack` still reads `/cap` and writes `caps`, so the file stays the same. A code that covers more than one place answers `{"paths":[...]}`, sorted. No Italian code does that today.

Differences from the version before the alias, found by comparing 4607 GET paths and 44 POST and HEAD requests with the previous image:

| Answers | Difference | Reason |
| ------- | ---------- | ------ |
| every `/italiancaps/...` answer with a code: 200, 404 and 405 | headers `Deprecation` and `Link` added; status and body unchanged | announce the retirement and the successor |
| `/italiancaps` and `/italiancaps/` | header `Deprecation` added; status and body unchanged | there is no code to link to |
| `/tree/...`, `/positions/...` | none | |

## Metadata files

One `key: value` per line. `name` is the own official name of the place and `language` its language (2 or 3 lower-case letters). `name-<language>:` lines give the other official names, one per language. `id` is the identifier of the place. A node with more roles has one `role:` line followed by its `code:` line per role, highest level first; `type` is the first role. `positions-build-msgpack` stops with an error if `type` is missing, if it is not the first role, or if a role has no code. It also reports how many nodes have no `metadata` file.

```
name: Wien
language: de
name-en: Vienna
label: Wien <AT13>
id: AT-9
type: bundesland
role: bundesland
code: 9
role: bezirk
code: 900
role: gemeinde
code: 90001
nuts: AT13
source: ...
postal: 1010
postal: 1015
```

`postal:` lines, one per postal code of the place, give the `postal_codes` field and `/v1/postal`. `name`, `language`, `name-<language>`, `id`, `type`, `role`, `code` and `postal` go into the MessagePack file. `label`, `nuts` and `source` are kept on disk only.

## Configuration

| Directive | Meaning |
| --------- | ------- |
| `PositionsMsgpackFile` | the MessagePack file the module serves |
| `PositionsDataRoot`, `PositionsPostalRoot` | accepted and ignored, for older configurations |

The handlers are mapped with `SetHandler`:

```apache
LoadModule positions_module /usr/lib/apache2/modules/mod_positions.so
PositionsMsgpackFile /data/positions.msgpack

<Location /positions>
  SetHandler positions
</Location>
<Location /tree>
  SetHandler tree
</Location>
<Location /italiancaps>
  SetHandler italiancaps
</Location>
<Location /v1>
  SetHandler v1
</Location>
```

`/v1/children` is served by the `v1` handler.

## Docker

The Dockerfile has two stages, both based on `debian:bookworm`. The first stage compiles the module with `apxs` and `positions-build-msgpack` with `gcc`. The second stage installs `apache2`, `libjson-c5` and `libmsgpackc2`, copies the two programs and writes the Apache configuration above. Then it creates the data and builds `/data/positions.msgpack`:

- the Italian sample data, copied from `data/tree/italy`, plus `/tree/italy/emilia-romagna/ravenna/russi/48026` and `/cap/48026 -> /tree/italy/emilia-romagna/ravenna/russi`, which have no metadata;
- the Austrian tree, copied from `data/tree/austria`.

```sh
docker build -t positions .
docker run -d --name positions -p 8081:80 positions
curl http://localhost:8081/v1/AT/wien
docker rm -f positions
```

With `-p 80` Docker chooses a free host port; `docker port positions 80` shows it.

## Tests

`test.sh` sends requests to a running container and checks the answers. It also runs `docker exec` in the container, to rebuild the MessagePack file and to read the metadata files. It needs `bash`, `curl`, `jq`, `docker`, `python3`, `unzip` and `bc` on the host, and it runs from the root of the repository: one check runs `tools/build_austria_postal.py` on a copy of the tree, then checks that every row of the GeoNames file is loaded or counted, and that the copy is the tree of the repository. It prints `Test OK` and exits with 0 on success; on failure it prints the failed check and exits with a non-zero code.

```sh
PORT=8081 CONTAINER=positions ./test.sh
```

`PORT` defaults to 8081, `CONTAINER` to `positions`.

## Data

### Italy (IT), sample data

The Italian tree is a small sample for tests. It holds the regione Emilia-Romagna, its eight province, the capital comune of each provincia, and Russi. It also holds the regione Trentino-Alto Adige/Südtirol with the provincia autonoma Bolzano/Bozen and its capital, Bolzano (Bozen in German). It is in `data/tree/italy`, written by `tools/build_italy_sample.py`:

```sh
python3 tools/build_italy_sample.py --download   # fetch the ISTAT file again, then build
python3 tools/build_italy_sample.py              # build from data/sources
```

| Directory | Type | Code and id | Name |
| --------- | ---- | ----------- | ---- |
| emilia-romagna | regione | code 08, id IT-45 | Emilia-Romagna |
| piacenza, parma, reggio-nell-emilia, modena, ferrara, ravenna, forli-cesena, rimini | provincia | 033, 034, 035, 036, 038, 039, 040, 099 | Piacenza, Parma, Reggio nell'Emilia, Modena, Ferrara, Ravenna, Forlì-Cesena, Rimini |
| the capital under each provincia | comune | 033032, 034027, 035033, 036023, 038008, 039014, 040012 (Forlì), 099014 | the name of the provincia, Forlì for Forlì-Cesena |
| ravenna/russi | comune | 039016 | Russi |
| trentino-alto-adige-sudtirol | regione | code 04, id IT-32 | Trentino-Alto Adige/Südtirol |
| trentino-alto-adige-sudtirol/bolzano-bozen | provincia | 021 | Bolzano/Bozen |
| trentino-alto-adige-sudtirol/bolzano-bozen/bolzano | comune | 021008 | Bolzano, `de` Bozen |

- The provincia code is the ISTAT "Codice dell'Unita territoriale sovracomunale". The comune code is "Codice Comune formato alfanumerico". The capital is the comune with the ISTAT flag "capoluogo".
- Bologna is not in the sample. ISTAT gives it Tipologia 3, citta metropolitana (code 237), so it is not a provincia, and no type was given for it.
- Bolzano/Bozen has ISTAT Tipologia 2, provincia autonoma; it has the type `provincia`. Trento, the other provincia autonoma of the region, is not in the sample.
- ISTAT writes the names of the region and of the provincia in both languages in one field ("Trentino-Alto Adige/Südtirol", "Bolzano/Bozen"). They are kept as written, with the language `it`, and not split: "Südtirol" alone is the German name of the provincia, not of the region, so a split would give the region a wrong name.
- ISTAT gives the second name of a comune without saying its language. The program takes the language from a table by provincia (`SECOND_LANGUAGE`: the provincia autonoma di Bolzano/Bozen -> `de`) and stops if a comune of another provincia has a second name.
- The old placeholder directory `trentino` is gone. The directory names follow the ISTAT names, as for Emilia-Romagna.
- One sample directory has no metadata, so it has no type, no code and no id: `48026`, a postal code, not an administrative unit.

### Austria (AT)

The Austrian tree is in the repository, in `data/tree/austria`, with the same layout as the Italian data: `austria/<bundesland>/<bezirk>/<gemeinde>`, for example `/v1/AT/tirol/innsbruck-stadt/innsbruck`. It holds 9 bundeslaender (Wien among them), 93 bezirke, 2091 gemeinden plus Wien, and the 23 gemeindebezirke of Vienna. Every node directory has a `metadata` file. The codes are the official Statistik Austria codes: Bundesland number, Bezirk code, Gemeindekennziffer.

Directory names: lower case ASCII, words joined by hyphens. ä, ö, ü, ß become ae, oe, ue, ss, other accents are removed, and every other run of non-alphanumeric characters becomes one hyphen (`Sankt Pölten (Stadt)` -> `sankt-poelten-stadt`).

The identifier of a bundesland is its ISO 3166-2 code (Wikidata). Below that, it is the code: Bezirk code, Gemeindekennziffer.

Vienna is a bundesland, a bezirk and a gemeinde at the same time. It is one node directly under the country, `/v1/AT/wien`, with the three roles and codes (9, 900, 90001) and the id `AT-9`. Its children are the 23 gemeindebezirke (codes 90101 .. 92301) that the municipality file lists.

#### Postal codes of Austria

`tools/build_austria_postal.py` adds the `postal:` lines from the GeoNames postal file, for all the states. Run it after the tree:

```sh
python3 tools/build_austria_tree.py
python3 tools/build_austria_postal.py --download   # fetch AT.zip again, then load
```

Every row of the source is either loaded or counted with its reason. The program stops if the two numbers do not add up to the rows of the file. With the file of 2026-11-19:

| | Rows |
| - | ---: |
| rows of the source (AT.txt, no blank lines) | 19225 |
| loaded | 19004 |
| not linked: no municipality in the row (columns 8 and 9 empty), mostly `Postfach` codes, for example 7001 Eisenstadt Postfach | 124 |
| not linked: the Gemeindekennziffer of the row is not in the 2026 Gebietsstand of the tree | 97 |

The 97 rows carry 12 old Gemeindekennziffern. Some of these names are in the tree under another code, for example Helfenberg is 41310 in GeoNames and 41345 in the tree. Others are not in the tree at all (Ahorn, Afiesl, Sankt Stefan am Walde, Soechau, Murfeld). The rows are not linked by name, because that would be a guess:

| Gemeindekennziffer in GeoNames | Name in GeoNames | Rows |
| ------------------------------ | ---------------- | ---: |
| 61056 | Sankt Veit in der Südsteiermark | 18 |
| 41335 | Sankt Stefan am Walde | 14 |
| 41310 | Helfenberg | 12 |
| 62267 | Fürstenfeld | 11 |
| 41302 | Ahorn | 10 |
| 70330 | Mühlbachl | 8 |
| 61058 | Straß in Steiermark | 7 |
| 62252 | Söchau | 6 |
| 41301 | Afiesl | 5 |
| 62347 | Murfeld | 3 |
| 70341 | Pfons | 2 |
| 70327 | Matrei am Brenner | 1 |

So 6 places of the tree have no postal code: Sankt Veit in der Südsteiermark (61060), Straß in Steiermark (61061), Fürstenfeld (62280), Helfenberg (41345), St. Stefan Afiesl (41346) and Matrei am Brenner (70370).

The 19004 loaded rows give 4240 place-code pairs, because the source has one row per locality and several localities of a municipality share a code. There are 2372 distinct codes on 2108 places. 1062 codes cover more than one place, and 1099 places have more than one code. The largest numbers are 27 codes for Graz (`/v1/AT/steiermark/graz-stadt/graz`) and 9 municipalities for the code 8160 (`/v1/postal/AT/8160`).

In these numbers Vienna counts as its 23 gemeindebezirke, the places that carry the codes. The node `wien` itself has none. Counted as one municipality, Vienna would have 95 codes, the largest number of all.

A row is linked to a place by the Gemeindekennziffer in its municipality column. Vienna is the exception: there the source writes the Gemeindebezirk number (901 .. 923), not a Gemeindekennziffer, so the row is linked by the district name ("Gemeindebezirk Innere Stadt" -> `wien-1-innere-stadt`), after the same ASCII folding as the directory names. The program checks for every row that this name join agrees with the numeric rule 9NN01, and stops if it does not.

The tree is written by `tools/build_austria_tree.py` (Python 3, standard library only). It removes and rewrites `data/tree/austria`, and lists on stderr every source row it does not load, with the reason. To update the data when the source changes:

```sh
python3 tools/build_austria_tree.py --download   # fetch the sources again, then build
python3 tools/build_austria_tree.py              # build from data/sources/statistik-austria
```

For a new Gebietsstand, change the file name `FILE_GEM` in the program (the year is in the name).

Sources (copies in `data/sources/statistik-austria`):

| Level | Dataset | File |
| ----- | ------- | ---- |
| Bundeslaender, Bezirke | Bevölkerung seit 1869 für Politische Bezirke und Bundesland (OGD_f0743_VZ_HIS_GEM_4), classification file | https://data.statistik.gv.at/data/OGD_f0743_VZ_HIS_GEM_4_C-GRGEMAKT-0.csv |
| Gemeinden, Gebietsstand 2026 | Bevölkerungsstand zu Jahresbeginn 2026 (OGD_bevstandjbab2002_BevStand_2026), classification file | https://data.statistik.gv.at/data/OGD_bevstandjbab2002_BevStand_2026_C-GRGEMAKT-0.csv |

- Publisher: Statistik Austria, open-data portal https://data.statistik.gv.at
- Licence: Creative Commons Namensnennung 4.0 International (CC BY 4.0), https://creativecommons.org/licenses/by/4.0/legalcode
- Attribution: "Datenquelle: Statistik Austria - data.statistik.gv.at"
- Changes: the data were edited. Names were turned into directory names, and the code was removed from the name. Municipalities were placed under their district through the first three digits of the Gemeindekennziffer. Vienna's three entries were merged into one node, and the "Nicht klassifizierbar" rows were left out.
- Download date: 2026-11-19

### Sources of the identifiers and codes

| Source | Used for | Licence | Attribution | Downloaded |
| ------ | -------- | ------- | ----------- | ---------- |
| Wikidata, property P300 (ISO 3166-2 code), file `data/sources/wikidata/p300-AT-IT.csv` | ids of the first level below the country: Emilia-Romagna, Trentino-Alto Adige/Südtirol and the nine Austrian bundeslaender | CC0 1.0, https://creativecommons.org/publicdomain/zero/1.0/legalcode | none required; source: Wikidata, https://www.wikidata.org | 2026-11-20 (the P300 and P605 columns are the same as in the download of 2026-11-19; the P635 column is new) |
| ISTAT, Elenco dei comuni italiani, https://www.istat.it/storage/codici-unita-amministrative/Elenco-comuni-italiani.csv (file dated 2024-01-26), copy in `data/sources/istat/` | Italian names, codes and ids | CC BY 4.0, https://www.istat.it/note-legali/ | CC BY 4.0 asks for the source; text used here: "Fonte: ISTAT, Elenco dei comuni italiani" (the wording is ours; I did not find a fixed wording from ISTAT) | 2026-11-19 |
| Statistik Austria, the two files in `data/sources/statistik-austria` (see Austria above) | Austrian names, codes and ids | CC BY 4.0 | "Datenquelle: Statistik Austria - data.statistik.gv.at" | 2026-11-19 |
| GeoNames postal codes for Austria, https://download.geonames.org/export/zip/AT.zip, copy in `data/sources/geonames/AT.zip` (file dated 2026-11-19) | the postal codes of Austria | CC BY 4.0, https://creativecommons.org/licenses/by/4.0/, stated in the readme.txt of the archive | "GeoNames, https://www.geonames.org" | 2026-11-19 |

The Italian postal code 48026 of Russi is not from GeoNames: it is the postal code of the sample data, the one the `/cap/48026` link of the repository already carried.

- **Wikidata query:** the file is the answer of this query to https://query.wikidata.org/sparql, every item with a P300 code starting with AT- or IT-, together with its NUTS code (P605) and its ISTAT code (P635):

```sparql
SELECT ?item ?code ?nuts ?istat WHERE {
  ?item wdt:P300 ?code .
  FILTER(STRSTARTS(?code, "AT-") || STRSTARTS(?code, "IT-"))
  OPTIONAL { ?item wdt:P605 ?nuts }
  OPTIONAL { ?item wdt:P635 ?istat }
} ORDER BY ?code ?nuts ?istat
```

- **Joining Wikidata to the national data:** the programs join on a code, not on the name.
  - **Italy:** Wikidata P635 is matched to the ISTAT "Codice Regione" (08, 04). The NUTS code is not used, because Trentino-Alto Adige/Südtirol is two NUTS 2 units (ITH1 Bolzano, ITH2 Trento), and Wikidata gives the region item ITH2.
  - **Austria:** Wikidata P605 is matched to the NUTS code that Statistik Austria writes after each Bundesland name (AT11 .. AT34).
  - A code that leads to more than one P300 code is not used, and the node is reported without an id; this happens for none of the current nodes.

