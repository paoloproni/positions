# positions

An Apache HTTP Server module that serves geographical positions as JSON.

The positions are plain directories on disk. Each level of the hierarchy is a directory, for example `/tree/italy/emilia-romagna/ravenna/russi`. Italian postal codes (CAP) are symbolic links that point to a directory in that tree, for example `/cap/48026 -> /tree/italy/emilia-romagna/ravenna/russi`.

The module is a single source file, `mod_positions.c`. It registers three handlers: `positions`, `tree` and `italiancaps`. It depends on json-c.

## Endpoints

All endpoints accept only `GET`. All responses use `Content-Type: application/json`.

Errors are returned as JSON with the HTTP status:

| Status | Body |
| ------ | ---- |
| 403 | `{"error":"forbidden"}` (the path contains `..`) |
| 404 | `{"error":"not_found"}` |
| 405 | `{"error":"method_not_allowed"}` |

The examples below use the sample data created by the Dockerfile.

### /tree

Returns the full subtree under a path, as nested JSON objects. Each key is a directory name. A path that does not exist, or is not a directory, returns 404.

Request:

```
GET /tree/italy/emilia-romagna
```

Response:

```json
{
  "ravenna":{
    "russi":{
      "48026":{
      }
    }
  }
}
```

### /positions

Returns the names of the direct subdirectories of a path, as a JSON array. Only one level is listed. The order is the order returned by the filesystem. A path that does not exist returns 404.

Request:

```
GET /positions/italy
```

Response:

```json
["trentino", "emilia-romagna"]
```

### /italiancaps

Returns the position of an Italian postal code. The code must be exactly five digits. Anything else returns 404.

The module reads the symbolic link `<PositionsPostalRoot>/<code>`. It removes the `PositionsDataRoot` prefix from the target and returns the rest. If the link does not exist, or its target is not under `PositionsDataRoot`, the response is 404.

Request:

```
GET /italiancaps/48026
```

Response:

```json
{"path":"/italy/emilia-romagna/ravenna/russi"}
```

## Configuration

The module has two directives. Both are valid in the server configuration and in virtual hosts.

| Directive | Default | Meaning |
| --------- | ------- | ------- |
| `PositionsDataRoot` | `/tree` | Filesystem directory that contains the geographical tree. Used by all three endpoints. |
| `PositionsPostalRoot` | `/cap` | Filesystem directory that contains the postal code symbolic links. Used by `/italiancaps`. |

Example:

```apache
PositionsDataRoot /srv/positions/tree
PositionsPostalRoot /srv/positions/cap
```

`PositionsDataRoot` changes only the directory on disk. The URL prefix `/tree` does not change.

The handlers are mapped to URLs with `SetHandler`:

```apache
LoadModule positions_module /usr/lib/apache2/modules/mod_positions.so

<Location /positions>
  SetHandler positions
</Location>
<Location /tree>
  SetHandler tree
</Location>
<Location /italiancaps>
  SetHandler italiancaps
</Location>
```

The Docker image does not set either directive, so it uses the defaults.

## Docker

The Dockerfile has two stages, both based on `debian:bookworm`. The first stage compiles the module with `apxs`. The second stage installs only `apache2` and `libjson-c5`, then copies the compiled module. It also writes the Apache configuration above and creates sample data:

- `/tree/italy/emilia-romagna/ravenna/russi/48026`
- `/tree/italy/trentino`
- `/cap/48026 -> /tree/italy/emilia-romagna/ravenna/russi`

Build the image:

```sh
docker build -t positions .
```

Run the container, with port 80 of the container published on port 8081 of the host:

```sh
docker run -d --name positions -p 8081:80 positions
```

Try a request:

```sh
curl http://localhost:8081/italiancaps/48026
```

Stop and remove the container:

```sh
docker rm -f positions
```

## Tests

`test.sh` sends requests to a running container and checks the responses against the sample data. It needs `bash`, `curl` and `jq` on the host. It prints `Test OK` and exits with 0 on success. On failure it prints the failed check and exits with a non-zero code.

The default port is 8081:

```sh
./test.sh
```

To use another port, set `PORT`:

```sh
PORT=18081 ./test.sh
```

## Data

The Dockerfile creates a small sample tree for tests. The real data comes from several public archives on the Internet. Check the terms of each source before you reuse the data.
