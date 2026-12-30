#!/usr/bin/env python3
"""The Shuttle's other end: hands out builds, collects logs and screenshots.
Plain HTTP because XP has no modern TLS; answers the home network only.
Orders are given by link/ctl on this box, never over the network."""
import http.client, json, os, pathlib, re, threading, time, unicodedata, urllib.parse, zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
ROOT = pathlib.Path(os.environ.get("ROOT", pathlib.Path(__file__).resolve().parent.parent / "live"))
ALLOW = tuple(os.environ.get("ALLOW", "192.168.1.").split(","))
PORT = int(os.environ.get("PORT", 8011))
ROOT.mkdir(exist_ok=True)
def read(n):
    try: return (ROOT / n).read_bytes()
    except FileNotFoundError: return b""
# ---- guests' requests: fetched from the public site over HTTPS, handed to XP in plain text ----
# XP can't do modern TLS and shouldn't face the internet. If the site is out of reach, what was
# already here keeps playing until its time is up.
G = {"qr": [], "vis": {}, "msgs": [], "tv": 0, "now": 0, "shown": 0, "bad": set(), "up": None}; L = threading.Lock()
def load():
    try: d = json.loads(read("guest.json")); G["vis"] = {int(k): v for k, v in d["vis"].items()}; G["qr"] = d["qr"]; G["shown"] = d["shown"]
    except (ValueError, KeyError): pass
def plain(t):
    """Tahoma on XP has no emoji and no comma-below letters."""
    t = "".join(f" *{unicodedata.name(c, 'something').lower()}* " if ord(c) > 0xFFFF or unicodedata.category(c) == "So" else "" if c in "\ufe0f\u200d" else c for c in unicodedata.normalize("NFC", t or ""))
    return re.sub(r"\s+", " ", t.translate(str.maketrans("șțȘȚ", "şţŞŢ"))).strip()[:300]
def relay(url, token):
    u = urllib.parse.urlsplit(url); con = None; saved = None
    while True:
        time.sleep(2)
        try:
            if not con: con = (http.client.HTTPSConnection if u.scheme == "https" else http.client.HTTPConnection)(u.netloc, timeout=10)
            with L: b = {"tv": time.time() - G["tv"] < 10, "have": list(G["vis"]), "now": G["now"], "shown": G["shown"], "bad": list(G["bad"])}
            con.request("POST", "/api/show", json.dumps(b), {"Authorization": "Bearer " + token, "Content-Type": "application/json"}); r = con.getresponse(); d = json.loads(r.read())
            if r.status != 200: raise OSError(r.status)
            with L:
                new = {}
                for v in d["visuals"]:
                    o = G["vis"].get(v["id"]) or {"title": plain(v["title"]), "by": plain(v["by"]), "lua": v["lua"]}; new[v["id"]] = o | {"ends": time.time() + v["left"]}
                G["vis"], G["qr"] = new, d["qr"]; G["msgs"] = [(m["id"], plain(m["by"]), plain(m["text"])) for m in d["msgs"]]; G["bad"] &= set(new)
                k = (list(new), G["qr"], G["shown"])
                if k != saved: t = ROOT / "guest.part"; t.write_text(json.dumps({"vis": new, "qr": G["qr"], "shown": G["shown"]})); t.rename(ROOT / "guest.json"); saved = k
            if G["up"] is not True: print("requests: connected", flush=True); G["up"] = True
        except Exception as e:
            if con: con.close()
            con = None
            if G["up"] is not False: print("requests: no answer:", type(e).__name__, e, flush=True); G["up"] = False
            time.sleep(3)
def ids(q, k): return [int(x) for x in q.get(k, [""])[0].split(",") if x.isdigit()]
def guest(query):
    q = urllib.parse.parse_qs(query); have = set(ids(q, "v")); o = bytearray(); now = time.time()
    with L:
        G["tv"] = now; G["now"] = (ids(q, "now") or [0])[0]; G["shown"] = max([G["shown"], *ids(q, "m")]); G["bad"] |= set(ids(q, "bad"))
        if G["qr"]: o += f"Q {len(G['qr'])}\n{''.join(G['qr'])}\n".encode()
        for i, v in G["vis"].items():
            if v["ends"] < now or i in G["bad"]: continue
            t, b, l = v["title"].encode(), v["by"].encode(), b"" if i in have else v["lua"].encode(); o += f"V {i} {int(v['ends'] - now)} {len(t)} {len(b)} {len(l)}\n".encode() + t + b + l + b"\n"
        for i, b, t in G["msgs"]: b, t = b.encode(), t.encode(); o += f"M {i} {len(b)} {len(t)}\n".encode() + b + t + b"\n"
    return bytes(o + b"E\n")

class H(BaseHTTPRequestHandler):
    timeout = 15
    def log_message(self, *a): pass
    def out(self, body, kind="text/plain", code=200):
        self.send_response(code); self.send_header("Content-Type", kind); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def ok(self):
        if self.client_address[0].startswith(ALLOW): return True
        self.out(b"no", code=403)
    def do_GET(self):
        if not self.ok(): return
        if self.path == "/state":
            # a VM follows its host's clock; setting it from here as well makes the two fight
            clock = time.strftime("time %Y %m %d %H %M %S\n") if os.environ.get("CLOCK") else ""
            b = read("show.exe"); (ROOT / "seen").write_text(f"{time.time()} {self.client_address[0]}")
            self.out(f"build {zlib.crc32(b):08x} {len(b)}\n{clock}want {read('want').decode() or '0 none'}\n".encode())
        elif self.path.startswith("/guest?"): self.out(guest(self.path[7:]))
        elif self.path == "/show.exe": self.out(read("show.exe"), "application/octet-stream")
        elif self.path == "/xp-party.zip": self.out(read("xp-party.zip"), "application/zip")
        elif self.path == "/": self.out(b'<h1>XP party</h1><p><a href="/xp-party.zip">xp-party.zip</a>: unzip it, then run setup.bat</p>', "text/html")
        else: self.out(b"?", code=404)
    def do_POST(self):
        if not self.ok(): return
        n = int(self.headers.get("Content-Length") or 0); name = {"/report": "report.txt", "/shot": "shot.bmp"}.get(self.path)
        if not name or not 0 <= n < 12_000_000: return self.out(b"?", code=400)
        body = self.rfile.read(n); tmp = ROOT / (name + ".part"); tmp.write_bytes(body); tmp.rename(ROOT / name); self.out(b"ok")
load()
if os.environ.get("SHOW_TOKEN") and os.environ.get("PARTY_URL"): threading.Thread(target=relay, args=(os.environ["PARTY_URL"], os.environ["SHOW_TOKEN"]), daemon=True).start()
ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
