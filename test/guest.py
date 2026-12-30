"""Stands in for the public site and runs link/server.py against it."""
import json, os, sys, threading, time, subprocess
from http.server import BaseHTTPRequestHandler, HTTPServer
rd = lambda n: open(f"/w/test/lua/{n}.lua").read(); t0 = time.time(); seen = {"bad": set(), "now": [], "shown": 0}
Q = ["".join("1" if (x * y + x) % 3 == 0 or (x < 7 and y < 7) else "0" for x in range(29)) for y in range(29)]
def now_():
    t = time.time() - t0 - float(os.environ.get("LATE", 0)); v = []; m = []
    if t > 8: v += [(1, "Lava lamp", "Ana Ș.", "good")]; m += [(2, "Mihai 🎉", "Bună! La mulți ani, ăâîșț 🎆"), (3, "", "Who took my jacket?")]
    if t > 16: v += [(4, "It breaks", "", "breaks")]
    if t > 24: v += [(5, "Cat DJ", "Ioana", "cat")]
    if t > 58: v = [x for x in v if x[0] != 5]
    return v, m
class H(BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_POST(s):
        b = json.loads(s.rfile.read(int(s.headers["Content-Length"]))); v, m = now_(); seen["bad"] |= set(b["bad"]); seen["shown"] = b["shown"]
        if b["now"] not in seen["now"][-1:]: seen["now"].append(b["now"])
        o = json.dumps({"qr": Q, "visuals": [{"id": i, "title": a, "by": c, "left": 2700, "lua": rd(d)} for i, a, c, d in v if i not in seen["bad"]], "msgs": [{"id": i, "by": a, "text": c} for i, a, c in m]}).encode()
        s.send_response(200 if s.headers["Authorization"] == "Bearer t" else 403); s.send_header("Content-Length", str(len(o))); s.end_headers(); s.wfile.write(o)
threading.Thread(target=HTTPServer(("127.0.0.1", 9000), H).serve_forever, daemon=True).start()
subprocess.Popen([sys.executable, "/w/link/server.py"], env={"ROOT": "/tmp/live", "ALLOW": "127.", "SHOW_TOKEN": "t", "PARTY_URL": "http://127.0.0.1:9000", "PATH": os.environ["PATH"]})
while True: time.sleep(5); print("on the TV", seen["now"], "bad", seen["bad"], "messages up to", seen["shown"], flush=True)
