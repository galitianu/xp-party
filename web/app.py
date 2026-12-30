"""Party requests. Guests come in through the QR code on the TV; a request becomes a
visual (a sandboxed Lua script written by a model and tried out by vtest) or a message.
Port 8080 is public behind Caddy, 8081 is the host's dashboard and must stay on the tailnet."""
import asyncio, datetime as dt, hmac, io, json, logging, os, pathlib, re, resource, secrets, sqlite3, tempfile, time
import aiohttp, segno
from aiohttp import web
from PIL import Image

HERE = pathlib.Path(__file__).parent
DATA = pathlib.Path(os.environ.get("DATA", "/data")); (DATA / "p").mkdir(parents=True, exist_ok=True)
URL = os.environ["URL"].rstrip("/")
API, KEY = os.environ["LLM_URL"].rstrip("/"), os.environ["LLM_KEY"]
SHOW_TOKEN = os.environ["SHOW_TOKEN"]
CHEAP, BETTER = os.environ.get("CHEAP", "gpt-6-luna"), os.environ.get("BETTER", "gpt-6.2-sol")
VTEST = os.environ.get("VTEST", "/app/vtest")
stamp = lambda s: dt.datetime.fromisoformat(s).timestamp()
HOLD = (stamp(os.environ.get("HOLD_FROM", "2026-12-31T23:55:00+02:00")), stamp(os.environ.get("HOLD_TO", "2027-01-01T00:05:00+02:00")))
CLOSES = stamp(os.environ.get("CLOSES", "2027-01-03T08:00:00+02:00"))
LIFE, SLOTS = int(os.environ.get("LIFE", 45 * 60)), 22
WAIT = {"v": int(os.environ.get("WAIT_V", 300)), "m": int(os.environ.get("WAIT_M", 60))}
MAXLEN, QUEUE = {"v": 200, "m": 140}, 30
BUSY = ("queued", "writing", "fixing", "stepup")
PROMPT = (HERE / "prompt.txt").read_text()
log = logging.getLogger("party")

db = sqlite3.connect(DATA / "party.db", isolation_level=None); db.row_factory = sqlite3.Row
db.executescript("""pragma journal_mode=wal;
create table if not exists kv(k text primary key, v text);
create table if not exists sess(id text primary key, tag integer, gen integer, made real, blocked integer default 0, last_v real default 0, last_m real default 0);
create table if not exists req(id integer primary key autoincrement, sid text, kind text, name text, text text, state text, title text, lua text,
  made real, live_at real, ends_at real, shown_at real, plays integer default 0, model text, err text);""")
def one(q, *a): return db.execute(q, a).fetchone()
def rows(q, *a): return db.execute(q, a).fetchall()
def kv(k, d=None): r = one("select v from kv where k=?", k); return r["v"] if r else d
def setkv(k, v): db.execute("insert into kv values(?,?) on conflict(k) do update set v=excluded.v", (k, str(v)))
def setreq(i, **f): db.execute(f"update req set {','.join(k + '=?' for k in f)} where id=?", (*f.values(), i))
if not kv("secret"): setkv("secret", secrets.token_urlsafe(6)); setkv("gen", 1)
db.execute("update req set state='queued' where state in ('writing','fixing','stepup')")   # a restart lost these halfway
tv = {"seen": 0, "now": 0}
wake = asyncio.Event()
def held(): return HOLD[0] <= time.time() < HOLD[1]
def link(): return f"{URL}/?k={kv('secret')}"

# ---- making a visual ----
def limits():
    resource.setrlimit(resource.RLIMIT_CPU, (20, 20)); resource.setrlimit(resource.RLIMIT_FSIZE, (8 << 20, 8 << 20)); os.nice(10)
async def ask(model, msgs):
    async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=150)) as s:
        async with s.post(API + "/chat/completions", headers={"Authorization": "Bearer " + KEY}, json={"model": model, "reasoning_effort": "medium", "messages": msgs}) as r:
            if r.status != 200: raise RuntimeError(f"model answered {r.status}: {(await r.text())[:200]}")
            return (await r.json())["choices"][0]["message"]["content"] or ""
async def trial(rid, lua):
    """Plays the script without a TV. Returns what is wrong with it, or None; keeps a preview."""
    with tempfile.TemporaryDirectory() as d:
        src, raw = pathlib.Path(d, "s.lua"), pathlib.Path(d, "f.raw"); src.write_text(lua)
        p = await asyncio.create_subprocess_exec(VTEST, src, raw, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.DEVNULL, preexec_fn=limits, env={})
        try: out, _ = await asyncio.wait_for(p.communicate(), 30)
        except asyncio.TimeoutError: p.kill(); await p.wait(); return "it is far too slow"
        try: r = json.loads(out)
        except ValueError: return "it is far too slow"
        if not r["ok"]: return r["error"]
        if r["ms"] > 12 or r["worst"] > 45 or r["over"] > 20: return "it is too slow; draw fewer or smaller shapes, or use a larger step in shade()"
        if r["lit"] < 0.03: return "the picture is almost completely black"
        if r["move"] < 0.08: return "the picture hardly moves"
        if r["react"] < 0.08: return "the picture does not react to the music; use pulse, bass, treb or band"
        b = raw.read_bytes(); n = 320 * 180 * 3
        ims = [Image.frombytes("RGB", (320, 180), b[i:i + n]) for i in range(0, len(b) - n + 1, n)]
        ims[0].save(DATA / "p" / f"{rid}.webp", save_all=True, append_images=ims[1:], duration=250, loop=0, quality=70)
def split(answer):
    m = re.search(r"```(?:lua)?[ \t]*\n(.*?)(?:```|\Z)", answer, re.S); lua = (m.group(1) if m else answer).strip()
    t = re.search(r"^\s*--\s*title:\s*(.+)$", lua, re.M | re.I); return lua[:60000], (re.sub(r"[^\x20-\x7e]", "", t.group(1)).strip()[:30] if t else "")
async def make(r):
    base = [{"role": "system", "content": PROMPT}, {"role": "user", "content": "The guest's wish for the picture: " + r["text"]}]
    first = BETTER if kv("better") == "1" else CHEAP; why = lua = ""
    for n, (state, model) in enumerate((("writing", first), ("fixing", first), ("stepup", BETTER))):
        if one("select state from req where id=?", r["id"])["state"] not in BUSY: return
        setreq(r["id"], state=state, model=model)
        msgs = base + ([{"role": "assistant", "content": f"```lua\n{lua}\n```"}, {"role": "user", "content": f"Trying it out failed: {why}\nSend the whole corrected script."}] if lua and why else [])
        try:
            lua, title = split(await ask(model, msgs)); why = await trial(r["id"], lua)
        except Exception as e: why, lua = f"{type(e).__name__}: {e}"[:300], ""
        if not why:
            if one("select state from req where id=?", r["id"])["state"] in BUSY: setreq(r["id"], lua=lua, title=title or r["text"][:30], state="held", err=None)
            return
        log.info("request %s, try %d with %s: %s", r["id"], n + 1, model, why); setreq(r["id"], err=why)
    setreq(r["id"], state="failed"); db.execute("update sess set last_v=0 where id=?", (r["sid"],))
async def worker():
    while True:
        r = one("select * from req where kind='v' and state='queued' order by id limit 1")
        if not r: wake.clear(); await wake.wait(); continue
        setreq(r["id"], state="writing")
        try: await make(r)
        except Exception: log.exception("request %s", r["id"]); setreq(r["id"], state="failed")
async def ticker():
    """Moves finished work into the circle, and old work out of it."""
    while True:
        try:
            now = time.time()
            db.execute("update req set state='gone' where kind='v' and state='live' and ends_at<?", (now,))
            db.execute("update req set state='gone' where kind='m' and state='live' and shown_at is null and live_at<?", (now - 1200,))
            if not held():
                for r in rows("select id from req where state='held' order by id"): setreq(r["id"], state="live", live_at=now, ends_at=now + LIFE)
                for r in rows("select id from req where kind='v' and state='live' order by live_at desc, id desc limit -1 offset ?", SLOTS): setreq(r["id"], state="pushed")
        except Exception: log.exception("ticker")
        await asyncio.sleep(1)

# ---- guests ----
def who(q):
    s = one("select * from sess where id=?", q.cookies.get("party", "")); return s if s and s["gen"] == int(kv("gen")) else None
def page(name, status=200): return web.Response(text=(HERE / "static" / name).read_text(), content_type="text/html", status=status)
made = []
async def index(q):
    k = q.query.get("k")
    if k is not None:
        if not hmac.compare_digest(k.encode(), kv("secret").encode()): return page("denied.html", 403)
        res = web.HTTPFound("/")
        if not who(q):
            now = time.time(); made[:] = [t for t in made if t > now - 60]
            if len(made) >= 120: return web.Response(text="Too many people at once. Try again in a minute.", status=429)
            made.append(now); i = secrets.token_urlsafe(24)
            db.execute("insert into sess(id,tag,gen,made) values(?,(select coalesce(max(tag),0)+1 from sess),?,?)", (i, int(kv("gen")), now))
            res.set_cookie("party", i, max_age=4 * 86400, httponly=True, secure=URL.startswith("https"), samesite="Lax")
        return res
    return page("form.html") if who(q) else page("denied.html", 403)
def clean(s, n): return re.sub(r"\s+", " ", re.sub(r"[\x00-\x1f\x7f\u200b-\u200f\u202a-\u202e\u2060-\u206f]", " ", s if isinstance(s, str) else "")).strip()[:n]
def stop(why, code=400): return web.json_response({"error": why}, status=code)
async def send(q):
    s = who(q)
    if not s: return stop("Scan the QR code on the TV again.", 403)
    if q.content_type != "application/json": return stop("?")
    try: b = await q.json(); kind = b["kind"]; assert kind in WAIT
    except Exception: return stop("?")
    text, name, now = clean(b.get("text"), MAXLEN[kind]), clean(b.get("name"), 24), time.time()
    if s["blocked"]: return stop("The host has blocked this phone.", 403)
    if now > CLOSES: return stop("The party is over. See you next year!", 403)
    if kv("pause_" + kind) == "1": return stop("The host has paused this for now. Try again later.", 403)
    if len(text) < 2: return stop("Type something first.")
    left = s["last_" + kind] + WAIT[kind] - now
    if left > 0: return stop(f"Give the others a chance. You can send again in {int(left) + 1} seconds.", 429)
    if kind == "v":
        if one("select count(*) c from req where kind='v' and state in ('queued','writing','fixing','stepup')")["c"] >= QUEUE: return stop("Too many requests are waiting. Try again in a few minutes.", 429)
    elif one("select count(*) c from req where kind='m' and state in ('held','live') and shown_at is null")["c"] >= 60: return stop("Too many messages are waiting. Try again in a few minutes.", 429)
    db.execute(f"update sess set last_{kind}=? where id=?", (now, s["id"]))
    db.execute("insert into req(sid,kind,name,text,state,made) values(?,?,?,?,?,?)", (s["id"], kind, name, text, "queued" if kind == "v" else "held", now)); wake.set()
    return web.json_response({"ok": True})
def view(r, full=False):
    now = time.time(); d = {k: r[k] for k in ("id", "kind", "name", "text", "state", "title")}
    if r["state"] == "live" and r["kind"] == "v": d["left"] = max(0, int(r["ends_at"] - now)); d["playing"] = tv["now"] == r["id"] and now - tv["seen"] < 20
    if r["kind"] == "m" and r["shown_at"]: d["state"] = "shown"
    if r["state"] == "queued": d["ahead"] = one("select count(*) c from req where kind='v' and state in ('queued','writing','fixing','stepup') and id<?", r["id"])["c"]
    d["pic"] = (DATA / "p" / f"{r['id']}.webp").exists() and r["lua"] is not None
    if full: d |= {"made": r["made"], "sid": one("select tag from sess where id=?", r["sid"])["tag"], "model": r["model"], "err": r["err"], "plays": r["plays"]}
    return d
async def mine(q):
    s = who(q)
    if not s: return stop("Scan the QR code on the TV again.", 403)
    now = time.time(); wait = {k: max(0, int(s["last_" + k] + WAIT[k] - now)) for k in WAIT}
    return web.json_response({"wait": wait, "paused": {k: kv("pause_" + k) == "1" for k in WAIT}, "held": held(), "closed": now > CLOSES, "tv": now - tv["seen"] < 20,
        "circle": one("select count(*) c from req where kind='v' and state='live'")["c"], "reqs": [view(r) for r in rows("select * from req where sid=? order by id desc limit 12", s["id"])]})
async def pic(q):
    f = DATA / "p" / f"{int(q.match_info['id'])}.webp"
    if q.app["public"]:
        s = who(q)
        if not s or not one("select 1 from req where id=? and sid=?", int(q.match_info["id"]), s["id"]): raise web.HTTPNotFound()
    if not f.exists(): raise web.HTTPNotFound()
    return web.FileResponse(f, headers={"Cache-Control": "private, max-age=3600"})

# ---- the TV, through link/server.py at home ----
async def show(q):
    if not hmac.compare_digest(q.headers.get("Authorization", "").encode(), b"Bearer " + SHOW_TOKEN.encode()): return stop("no", 403)
    b = await q.json(); now = time.time(); tv["seen"] = now if b.get("tv") else tv["seen"]; have = set(b.get("have", []))
    n = int(b.get("now") or 0)
    if n and n != tv["now"]: db.execute("update req set plays=plays+1 where id=?", (n,))
    tv["now"] = n
    if b.get("shown"): db.execute("update req set shown_at=? where kind='m' and state='live' and shown_at is null and id<=?", (now, int(b["shown"])))
    for i in b.get("bad", []): db.execute("update req set state='failed',err='it stopped working on the TV' where id=? and state='live'", (int(i),))
    qr = segno.make(link(), error="m", micro=False)
    return web.json_response({"qr": ["".join("1" if c else "0" for c in row) for row in qr.matrix],
        "visuals": [{"id": r["id"], "title": r["title"], "by": r["name"], "left": int(r["ends_at"] - now), **({} if r["id"] in have else {"lua": r["lua"]})} for r in rows("select * from req where kind='v' and state='live' order by live_at,id")],
        "msgs": [] if held() else [{"id": r["id"], "by": r["name"], "text": r["text"]} for r in rows("select * from req where kind='m' and state='live' and (shown_at is null or shown_at>?) order by id limit 40", now - 60)]})

# ---- the host ----
async def host(q): return page("host.html")
async def state(q):
    qr = segno.make(link(), error="m", micro=False); o = io.BytesIO(); qr.save(o, kind="svg", scale=5, border=2, xmldecl=False)
    return web.json_response({"tv": int(time.time() - tv["seen"]) if tv["seen"] else -1, "held": held(), "closed": time.time() > CLOSES, "link": link(), "qr": o.getvalue().decode(),
        "pause": {k: kv("pause_" + k) == "1" for k in WAIT}, "better": kv("better") == "1", "models": [CHEAP, BETTER], "phones": one("select count(*) c from sess where gen=?", int(kv("gen")))["c"],
        "blocked": [r["tag"] for r in rows("select tag from sess where blocked=1")], "reqs": [view(r, True) for r in rows("select * from req order by id desc limit 80")]})
async def act(q):
    if q.content_type != "application/json" or q.headers.get("X-Party") != "1": return stop("?")
    b = await q.json(); a, i = b.get("do"), int(b.get("id") or 0)
    if a == "remove": db.execute("update req set state='removed' where id=? and state in ('queued','writing','fixing','stepup','held','live')", (i,))
    elif a in ("block", "unblock"):
        db.execute("update sess set blocked=? where tag=?", (a == "block", i))
        if a == "block": db.execute("update req set state='removed' where sid=(select id from sess where tag=?) and state in ('queued','writing','fixing','stepup','held','live')", (i,))
    elif a == "pause" and b.get("kind") in WAIT: setkv("pause_" + b["kind"], "1" if b.get("on") else "0")
    elif a == "better": setkv("better", "1" if b.get("on") else "0")
    elif a == "newqr": setkv("secret", secrets.token_urlsafe(6)); setkv("gen", int(kv("gen")) + 1)
    elif a == "clear": db.execute("update req set state='removed' where state in ('queued','writing','fixing','stepup','held','live')")
    else: return stop("?")
    return web.json_response({"ok": True})

@web.middleware
async def safe(request, handler):
    try: r = await handler(request)
    except web.HTTPException as e: r = e
    r.headers["Content-Security-Policy"] = "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'"
    r.headers.setdefault("Cache-Control", "no-store"); r.headers["X-Robots-Tag"] = "noindex, nofollow"; r.headers["Referrer-Policy"] = "no-referrer"
    if isinstance(r, web.HTTPException): raise r
    return r
async def ok(q): return web.Response(text="ok")
async def main():
    logging.basicConfig(level=logging.INFO, format="%(message)s"); logging.getLogger("aiohttp.access").setLevel(logging.WARNING)   # the secret is in the query string: keep it out of logs
    pub = web.Application(middlewares=[safe], client_max_size=16384); pub["public"] = True
    pub.add_routes([web.get("/", index), web.post("/send", send), web.get("/mine", mine), web.get(r"/p/{id:\d{1,9}}.webp", pic), web.post("/api/show", show), web.get("/healthz", ok)])
    adm = web.Application(middlewares=[safe], client_max_size=16384); adm["public"] = False
    adm.add_routes([web.get("/", host), web.get("/state", state), web.post("/do", act), web.get(r"/p/{id:\d{1,9}}.webp", pic)])
    for a, p in ((pub, 8080), (adm, 8081)): r = web.AppRunner(a, access_log=None); await r.setup(); await web.TCPSite(r, "0.0.0.0", int(os.environ.get(f"PORT_{p}", p))).start()
    await asyncio.gather(ticker(), worker(), worker(), worker())
if __name__ == "__main__": asyncio.run(main())
