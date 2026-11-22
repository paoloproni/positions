"""Polls http://HOST/PATH until the status is 200 and the body contains EXPECT.
Prints the wall-clock time of the first such response (seconds since epoch).
Started before the server exists, so DNS and connection errors are retried."""
import http.client
import sys
import time

host, path, expect, timeout = sys.argv[1], sys.argv[2], sys.argv[3].encode(), float(sys.argv[4])
deadline = time.time() + timeout
while time.time() < deadline:
    try:
        c = http.client.HTTPConnection(host, 80, timeout=2)
        c.request("GET", path)
        r = c.getresponse()
        body = r.read()
        now = time.time()
        c.close()
        if r.status == 200 and expect in body:
            print("%.6f" % now)
            sys.exit(0)
    except Exception:
        pass
    time.sleep(0.002)
print("timeout", file=sys.stderr)
sys.exit(1)
