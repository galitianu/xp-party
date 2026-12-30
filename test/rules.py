"""The rules of web/app.py against a fake model, with short times. Runs inside the web image."""
import asyncio, json, os, pathlib, sqlite3, subprocess, sys, threading, time, datetime as dt, urllib.request, urllib.error
from http.server import BaseHTTPRequestHandler, HTTPServer
GOOD = pathlib.Path("/w/test/lua/good.lua").read_text(); calls = []
class LLM(BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_POST(s):
        b = json.loads(s.rfile.read(int(s.headers["Content-Length"]))); w = b["messages"][1]["content"]; n = len(b["messages"]); calls.append((b["model"], n))
        c = GOOD if "good" in w or ("second" in w and n > 2) or ("hard" in w and b["model"] == "big") else "Sorry, I can't." if "refuse" in w else "function draw() end"
        o = json.dumps({"choices": [{"message": {"content": f"```lua\n{c}\n```"}}]}).encode(); s.send_response(200); s.send_header("Content-Type", "application/json"); s.send_header("Content-Length", str(len(o))); s.end_headers(); s.wfile.write(o)
threading.Thread(target=HTTPServer(("127.0.0.1", 9100), LLM).serve_forever, daemon=True).start()
iso = lambda s: dt.datetime.fromtimestamp(time.time() + s, dt.timezone.utc).isoformat(); bad = 0
def app(d, a, **env):
    os.makedirs(d, exist_ok=True); e = {**os.environ, "DATA": d, "URL": "http://x", "LLM_URL": "http://127.0.0.1:9100", "LLM_KEY": "k", "SHOW_TOKEN": "t", "CHEAP": "small", "BETTER": "big", "WAIT_V": "0", "WAIT_M": "0", "HOLD_FROM": iso(9e6), "HOLD_TO": iso(9e6), "CLOSES": iso(9e6), "PORT_8080": str(a), "PORT_8081": str(a + 1), **env}
    p = subprocess.Popen([sys.executable, "/w/web/app.py"], env=e)
    for _ in range(80):
        try: urllib.request.urlopen(f"http://127.0.0.1:{a}/healthz"); return a
        except OSError: time.sleep(.1)
def req(port, path, body=None, cookie=None, **h):
    class No(urllib.request.HTTPRedirectHandler):
        def redirect_request(*a): return None
    r = urllib.request.Request(f"http://127.0.0.1:{port}{path}", json.dumps(body).encode() if body is not None else None, {"Content-Type": "application/json", "X-Party": "1", **({"Cookie": "party=" + cookie} if cookie else {}), **h})
    try: x = urllib.request.build_opener(No).open(r); return x.status, x.read(), x.headers
    except urllib.error.HTTPError as e: return e.code, e.read(), e.headers
def host(a): return json.loads(req(a + 1, "/state")[1])
def enter(a): h = req(a, "/?k=" + host(a)["link"].split("k=")[1])[2]["Set-Cookie"]; assert "HttpOnly" in h; return h.split("party=")[1].split(";")[0]
def send(a, c, k, t): return req(a, "/send", {"kind": k, "text": t, "name": "N"}, c)[0]
def st(a, t): return next((r["state"] for r in host(a)["reqs"] if r["text"] == t), None)
def show(a, **b): return json.loads(req(a, "/api/show", {"tv": True, **b}, Authorization="Bearer t")[1])
def until(f, s=15):
    e = time.time() + s
    while time.time() < e:
        if f(): return True
        time.sleep(.2)
    return False
def ok(n, v):
    global bad; print("ok  " if v else "FAIL", n); bad += not v
A = app("/tmp/a", 7000); c = enter(A)
for t in ("good one", "second try", "hard one", "refuse this"): send(A, c, "v", t)
ok("a good script goes live", until(lambda: st(A, "good one") == "live")); ok("fixed on the second try", until(lambda: st(A, "second try") == "live")); ok("the better model steps in", until(lambda: st(A, "hard one") == "live")); ok("a hopeless one fails", until(lambda: st(A, "refuse this") == "failed"))
ok("the cheap model is asked first", calls[0][0] == "small" and sum(m == "big" for m, _ in calls) == 2)
m = send(A, c, "m", "hello"); until(lambda: st(A, "hello") == "live"); d = show(A); ok("the TV gets 3 visuals and the message", len(d["visuals"]) == 3 and [x["text"] for x in d["msgs"]] == ["hello"])
v = d["visuals"]; d = show(A, have=[x["id"] for x in v], now=v[0]["id"], shown=d["msgs"][0]["id"]); ok("scripts are sent once", not any("lua" in x for x in d["visuals"])); ok("shown on the phone", json.loads(req(A, "/mine", cookie=c)[1])["reqs"][0]["state"] == "shown")
show(A, bad=[v[1]["id"]]); ok("one that breaks on the TV leaves", len(show(A)["visuals"]) == 2)
req(A + 1, "/do", {"do": "remove", "id": v[0]["id"]}); ok("removed by the host", [x["id"] for x in show(A)["visuals"]] == [v[2]["id"]])
req(A + 1, "/do", {"do": "pause", "kind": "v", "on": True}); ok("paused visuals, not messages", send(A, c, "v", "abc") == 403 and send(A, c, "m", "abc") == 200); req(A + 1, "/do", {"do": "pause", "kind": "v", "on": False})
c2 = enter(A); t2 = host(A)["reqs"][0]["sid"]; req(A + 1, "/do", {"do": "block", "id": t2}); ok("a blocked phone is out, others are not", send(A, c, "m", "abc") == 403 and send(A, c2, "m", "abcd") == 200 and not show(A)["visuals"])
old = host(A)["link"]; q0 = show(A)["qr"]; req(A + 1, "/do", {"do": "newqr"}); ok("new QR: old link and old phones are out", req(A, "/?k=" + old.split("k=")[1])[0] == 403 and send(A, c2, "m", "abc") == 403 and show(A)["qr"] != q0)
ok("dashboard needs its own header", req(A + 1, "/do", {"do": "clear"}, **{"X-Party": "0"})[0] == 400)
c = enter(A); db = sqlite3.connect("/tmp/a/party.db"); now = time.time()
for i in range(22): db.execute("insert into req(sid,kind,name,text,state,title,lua,made,live_at,ends_at) values(?,'v','',?,'live','t','x',?,?,?)", (c, f"old {i}", now, now - 100 + i, now + 999))
db.commit(); send(A, c, "v", "good new"); ok("the 23rd pushes out the oldest", until(lambda: st(A, "good new") == "live") and until(lambda: st(A, "old 0") == "pushed") and st(A, "old 1") == "live" and len(show(A)["visuals"]) == 22)
B = app("/tmp/b", 7100, LIFE="4"); c = enter(B); send(B, c, "v", "good short"); ok("goes live, then expires", until(lambda: st(B, "good short") == "live") and until(lambda: st(B, "good short") == "gone", 8) and show(B)["visuals"] == [])
C = app("/tmp/c", 7200, HOLD_FROM=iso(-5), HOLD_TO=iso(9)); c = enter(C); send(C, c, "v", "good hold"); send(C, c, "m", "hold me"); ok("held at midnight", until(lambda: st(C, "good hold") == "held", 6) and st(C, "hold me") == "held" and show(C)["visuals"] == [] == show(C)["msgs"]); ok("let go afterwards", until(lambda: st(C, "good hold") == "live" and st(C, "hold me") == "live") and len(show(C)["msgs"]) == 1)
D = app("/tmp/d", 7300, CLOSES=iso(-5)); ok("closed", send(D, enter(D), "m", "late") == 403)
sys.exit(bad)
