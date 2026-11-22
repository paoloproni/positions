"""Sends every request in a list to several servers and checks that status,
Content-Type and body bytes are identical to the first server (the baseline).
Every request carries the same Host header, because Apache's own HTML error
pages (for URLs outside the module) print the host name. When the environment
variable ACCEPT_LANGUAGE is set (and is not "-"), every request also carries
that Accept-Language header.

usage: compare.py LIST HOST [HOST...]
LIST lines are "METHOD PATH". Exit code 0 only if everything is identical."""
import concurrent.futures
import hashlib
import http.client
import sys
import os
import threading

local = threading.local()
HEADERS = {"Host": "positions-bench"}
if os.environ.get("ACCEPT_LANGUAGE", "-") != "-":
    HEADERS["Accept-Language"] = os.environ["ACCEPT_LANGUAGE"]


def fetch(host, method, path):
    conns = getattr(local, "conns", None)
    if conns is None:
        conns = local.conns = {}
    for attempt in range(3):
        c = conns.get(host)
        if c is None:
            c = conns[host] = http.client.HTTPConnection(host, 80, timeout=120)
        try:
            c.request(method, path, headers=HEADERS)
            r = c.getresponse()
            body = r.read()
            return r.status, r.getheader("Content-Type"), body
        except (http.client.HTTPException, OSError):
            c.close()
            conns.pop(host, None)
    raise RuntimeError("cannot fetch %s %s from %s" % (method, path, host))


def check(line, hosts):
    method, path = line.split(" ", 1)
    results = [fetch(h, method, path) for h in hosts]
    base = results[0]
    diffs = [h for h, r in zip(hosts[1:], results[1:]) if r != base]
    return line, base, diffs, results


def main():
    list_file, hosts = sys.argv[1], sys.argv[2:]
    lines = [l.rstrip("\n") for l in open(list_file, encoding="utf-8") if l.strip()]
    total = 0
    statuses = {}
    body_bytes = 0
    digest = hashlib.sha256()
    mismatches = []
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        for line, base, diffs, results in pool.map(lambda l: check(l, hosts), lines, chunksize=64):
            total += 1
            statuses[base[0]] = statuses.get(base[0], 0) + 1
            body_bytes += len(base[2])
            digest.update(line.encode() + b"\0" + str(base[0]).encode() + b"\0" + base[2] + b"\0")
            if diffs:
                mismatches.append((line, diffs, results))
    print("requests: %d" % total)
    print("servers: %s (baseline %s)" % (" ".join(hosts), hosts[0]))
    print("accept-language: %s" % HEADERS.get("Accept-Language", "(none)"))
    print("status counts (baseline): %s" % ", ".join("%d=%d" % kv for kv in sorted(statuses.items())))
    print("baseline body bytes: %d" % body_bytes)
    print("baseline sha256 of all responses: %s" % digest.hexdigest())
    print("mismatches: %d" % len(mismatches))
    for line, diffs, results in mismatches[:20]:
        print("  MISMATCH %s on %s" % (line, ",".join(diffs)))
        for h, r in zip(hosts, results):
            print("    %s: %d %s %r" % (h, r[0], r[1], r[2][:200]))
    sys.exit(1 if mismatches else 0)


main()
