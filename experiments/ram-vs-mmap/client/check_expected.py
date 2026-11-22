"""Checks a server's answers against exact expected answers.

usage: check_expected.py EXPECTED.jsonl HOST [HOST...]
Each line of EXPECTED.jsonl is {"m": method, "p": path, "s": status, "b": body}.
The status, the Content-Type (application/json) and the body bytes must match
exactly. Used for requests that no older variant can answer (on the v2 data,
postal codes with several places). Exit code 0 only if everything matches."""
import concurrent.futures
import hashlib
import http.client
import json
import sys
import threading

local = threading.local()


def fetch(host, method, path):
    conns = getattr(local, "conns", None)
    if conns is None:
        conns = local.conns = {}
    for attempt in range(3):
        c = conns.get(host)
        if c is None:
            c = conns[host] = http.client.HTTPConnection(host, 80, timeout=120)
        try:
            c.request(method, path, headers={"Host": "positions-bench"})
            r = c.getresponse()
            return r.status, r.getheader("Content-Type"), r.read()
        except (http.client.HTTPException, OSError):
            c.close()
            conns.pop(host, None)
    raise RuntimeError("cannot fetch %s %s from %s" % (method, path, host))


def main():
    expected = [json.loads(l) for l in open(sys.argv[1], encoding="utf-8") if l.strip()]
    hosts = sys.argv[2:]
    failed = 0
    for host in hosts:
        def check(e):
            got = fetch(host, e["m"], e["p"])
            want = (e["s"], "application/json", e["b"].encode("utf-8"))
            return e, got, got == want
        bad = []
        digest = hashlib.sha256()
        with concurrent.futures.ThreadPoolExecutor(8) as pool:
            for e, got, ok in pool.map(check, expected, chunksize=64):
                digest.update(e["p"].encode() + b"\0" + str(got[0]).encode() + b"\0" + got[2] + b"\0")
                if not ok:
                    bad.append((e, got))
        multi = sum(1 for e in expected if e["b"].count('","') > 0)
        print("host: %s" % host)
        print("expected answers: %d (of which %d postal codes with several places)" % (len(expected), multi))
        print("sha256 of all answers: %s" % digest.hexdigest())
        print("mismatches: %d" % len(bad))
        for e, got in bad[:20]:
            print("  MISMATCH %s %s: want %d %r, got %d %s %r" % (e["m"], e["p"], e["s"], e["b"][:120],
                                                                got[0], got[1], got[2][:120]))
        failed += len(bad)
    sys.exit(1 if failed else 0)


main()
