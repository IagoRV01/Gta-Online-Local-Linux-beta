"""GodEye in Rust against the old Node backend: the same requests to both, the answers compared.
   python scripts/godeye_ab.py <GodEye.exe> <admin port> <admin secret file>      (needs Node 24 and godeye/backend/src; use the TEST game server)"""
import base64, hashlib, http.client, json, os, re, socket, struct, subprocess, sys, tempfile, time
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "godeye")
exe, aport, secret = os.path.abspath(sys.argv[1]), int(sys.argv[2]), os.path.abspath(sys.argv[3])
tmp = tempfile.mkdtemp(prefix="godeye-ab-")
rel = lambda p: os.path.abspath(os.path.join(ROOT, p)).replace("\\", "/")
def config(name, port):
    d = os.path.join(tmp, name); os.makedirs(d)
    c = {"http": {"bind": "127.0.0.1", "port": port}, "admin": {"host": "127.0.0.1", "port": aport, "secretFile": secret}, "mapFile": rel("data/map.json"), "map3dDir": rel("data/map3d"),
         "modelsDir": rel("data/models"), "satDir": rel("data/sat"), "frontDir": rel("frontend"), "logFile": d + "/log.txt", "usersFile": d + "/users.json", "settingsFile": d + "/settings.json", "game": {"ledgerFile": d + "/credits.jsonl"}}
    p = d + "/godeye.json"; json.dump(c, open(p, "w")); return p
P = {"node": 9997, "rust": 9996}
cfg = {k: config(k, p) for k, p in P.items()}
quiet = dict(stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL, creationflags=0x08000000)
procs = {"node": subprocess.Popen(["node", "src/main.ts", cfg["node"]], cwd=rel("backend"), **quiet), "rust": subprocess.Popen([exe, "--server", cfg["rust"]], **quiet)}
jar = {k: {} for k in P}
def ask(side, method, path, body=None, who=None, headers=None, raw=False):
    c = http.client.HTTPConnection("127.0.0.1", P[side], timeout=20)
    h = {"Accept-Encoding": "identity"}
    s = jar[side].get(who)
    if s: h["Cookie"] = s["cookie"]; h["X-CSRF-Token"] = s["csrf"]
    data = None
    if body is not None: data = json.dumps(body); h["Content-Type"] = "application/json"; h["Origin"] = f"http://127.0.0.1:{P[side]}"
    h.update(headers or {})
    c.request(method, path, data, h); r = c.getresponse(); b = r.read()
    if who and r.getheader("Set-Cookie"):
        try: jar[side][who] = {"cookie": r.getheader("Set-Cookie").split(";")[0], "csrf": json.loads(b).get("csrf", "")}
        except ValueError: pass
    return r, b
VOLATILE = {"csrf", "at", "ms", "until", "cooldownUntil", "cooldowns", "created", "lastLogin", "uptime", "rss",  "system", "id", "started", "time", "clock", "endsAt", "size"}
def norm(v):
    if isinstance(v, dict): return {k: ("*" if k in VOLATILE else sorted(x) if k == "puzzles" else norm(x)) for k, x in v.items() if k not in ("node", "engine")}
    if isinstance(v, list): return [norm(x) for x in v]
    return round(v, 6) if isinstance(v, float) else v
def shown(r, b):
    t = (r.getheader("Content-Type") or "").split(";")[0]
    try: body = norm(json.loads(b)) if t == "application/json" and len(b) < 200000 else hashlib.sha1(b).hexdigest()
    except ValueError: body = b[:80]
    keep = {k: r.getheader(k) for k in ("Content-Type", "Content-Security-Policy", "X-Content-Type-Options", "Referrer-Policy", "Content-Encoding", "Cache-Control")}
    if keep["Cache-Control"] in ("no-cache", "no-store"): keep["Cache-Control"] = "fresh"   # Rust lets the browser ask "changed?"
    c = r.getheader("Set-Cookie"); keep["cookie"] = re.sub(r"=[0-9a-f]{20,}", "=*", c) if c else None
    return r.status, keep, body
same = diff = 0
def cmp(label, *a, **k):
    global same, diff
    x, y = (shown(*ask(s, *a, **k)) for s in ("node", "rust"))
    if x == y: same += 1; print(f"  same {x[0]}  {label}")
    else:
        diff += 1; print(f"  DIFF {x[0]}/{y[0]}  {label}")
        for m, n in zip(x, y):
            if m != n:
                if isinstance(m, dict) and isinstance(n, dict): m, n = {q: m.get(q) for q in {**m, **n} if m.get(q) != n.get(q)}, {q: n.get(q) for q in {**m, **n} if m.get(q) != n.get(q)}
                print("      node:", str(m)[:300]); print("      rust:", str(n)[:300])
def ws(side):
    s = socket.create_connection(("127.0.0.1", P[side]), 5)
    s.sendall(f"GET /ws HTTP/1.1\r\nHost: 127.0.0.1:{P[side]}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: {base64.b64encode(b'0'*16).decode()}\r\n\r\n".encode())
    f = s.makefile("rb"); head = b""
    while not head.endswith(b"\r\n\r\n"): head += f.read(1)
    a, n = f.read(2); n &= 127
    if n == 126: n = struct.unpack(">H", f.read(2))[0]
    elif n == 127: n = struct.unpack(">Q", f.read(8))[0]
    m = json.loads(f.read(n)); s.close(); return head.split(b"\r\n")[0], norm(m)
try:
    for s in P:
        for _ in range(100):
            try:
                if json.loads(ask(s, "GET", "/api/health")[1])["server"]: break
            except OSError: pass
            time.sleep(.1)
        else: print(s, "is not up or has no game server")
    for p in ["/", "/index.html", "/app.js", "/map3d.js", "/style.css", "/panel.js", "/vendor/three/three.module.min.js", "/data/map.json", "/data/map3d/index.json", "/data/models/veh/index.json", "/data/sat/index.json", "/zorua/manifest.json",
              "/api/me", "/api/zones", "/api/state", "/api/health", "/api/video", "/api/game", "/api/audit", "/api/panel", "/nope", "/data/map3d/../../backend/users.json", "/data/map3d/..%2findex.json", "/api/panel/logs"]: cmp("GET " + p, "GET", p)
    f = next(x for x in sorted(os.listdir(rel("data/map3d"))) if x.endswith(".far.bin")); cmp("GET a tile", "GET", f"/data/map3d/{f}"); cmp("GET a stamped tile", "GET", f"/data/map3d/{f}?v=1")
    P1, P2 = "a-test-password", "another-password"
    cmp("cross-site login", "POST", "/api/login", {"name": "x", "password": "y"}, headers={"Origin": "http://evil.example"})
    cmp("public setup", "POST", "/api/register", {"name": "Root", "password": P1}, headers={"X-GodEye-Public": "1", "X-Forwarded-Host": "g.example", "Origin": "https://g.example", "CF-Connecting-IP": "1.2.3.4"})
    cmp("short password", "POST", "/api/register", {"name": "Root", "password": "short"})
    cmp("first account", "POST", "/api/register", {"name": "Root", "password": P1}, who="Root")
    cmp("same name", "POST", "/api/register", {"name": "root", "password": P1, "role": "HACKER"})
    cmp("ask for ADMIN", "POST", "/api/register", {"name": "Eve", "password": P1, "role": "ADMIN"})
    cmp("a hacker", "POST", "/api/register", {"name": "Hal", "password": P2, "role": "HACKER"}, who="Hal")
    cmp("wrong login", "POST", "/api/login", {"name": "Hal", "password": "nope-nope"}); cmp("login", "POST", "/api/login", {"name": "hal", "password": P2}, who="Hal")
    cmp("not json", "POST", "/api/login", [1]); cmp("no csrf", "POST", "/api/action", {"action": "notify"})
    for w in ("Root", "Hal"): cmp("me " + w, "GET", "/api/me", who=w); cmp("game " + w, "GET", "/api/game", who=w)
    for w, b in [("Hal", {"action": "weather", "value": "RAIN"}), ("Hal", {"action": "nothing"}), ("Hal", {"action": "traffic", "value": "purple"}), ("Hal", {"action": "traffic", "value": "red"}), ("Root", {"action": "weather", "value": "RAIN"}),
                 ("Root", {"action": "weather", "value": "RAIN"}), ("Root", {"action": "time", "value": "12:30"}), ("Root", {"action": "time", "value": "25:30"}), ("Root", {"action": "notify", "value": "hello\nweather SNOW", "target": "all"}),
                 ("Root", {"action": "wanted", "value": "+2", "target": 999}), ("Root", {"action": "alert", "value": "hi", "target": "1"}), ("Root", {"action": "event", "value": "storm", "text": ""}), ("Root", {"action": "event", "value": "none"}),
                 ("Root", {"action": "event", "value": "manhunt"}), ("Root", {"action": "event", "value": "stop"}), ("Root", {"action": "traffic", "value": "normal"}), ("Root", {"action": "freerc"}), ("Root", {"action": "drone", "target": 3})]:
        x = {k: json.loads(ask(k, "POST", "/api/action", b, who=w)[1]) for k in ()}
        r = {}
        for side in P:
            q, t = ask(side, "POST", "/api/action", b, who=w); t = json.loads(t)
            if "puzzle" in t: t["puzzle"] = sorted(t["puzzle"])
            r[side] = (q.status, norm(t))
        if r["node"] == r["rust"]: same += 1; print("  same", r["node"][0], "action", b, str(r["node"][1])[:70])
        else: diff += 1; print("  DIFF action", b, r)
    for w, p, b in [("Hal", "/api/game/grant", {"user": "Hal", "amount": 5}), ("Root", "/api/game/grant", {"user": "hal", "amount": 75}), ("Root", "/api/game/grant", {"user": "hal", "amount": 1.5}), ("Root", "/api/game/grant", {"user": "none", "amount": 5}),
                    ("Root", "/api/panel/user", {"op": "create", "name": "Dee", "password": P2, "role": "DISPATCH"}), ("Root", "/api/panel/user", {"op": "role", "name": "dee", "role": "OPERATOR"}), ("Root", "/api/panel/user", {"op": "role", "name": "Root", "role": "HACKER"}),
                    ("Root", "/api/panel/user", {"op": "delete", "name": "Root"}), ("Root", "/api/panel/user", {"op": "password", "name": "Hal", "password": "x"}), ("Root", "/api/panel/user", {"op": "password", "name": "Hal", "password": P1}),
                    ("Root", "/api/panel/user", {"op": "delete", "name": "Dee"}), ("Root", "/api/panel/settings", {"registration": "closed", "signupRoles": ["ADMIN", "HACKER"]}), ("Root", "/api/panel/autostart", {"op": "status"}), ("Root", "/api/none", {})]: cmp(f"{p} {b.get('op', '')}", "POST", p, b, who=w)
    cmp("Hal is out", "GET", "/api/game", who="Hal"); cmp("closed", "POST", "/api/register", {"name": "New", "password": P1, "role": "HACKER"})
    cmp("audit", "GET", "/api/audit", who="Root"); cmp("panel", "GET", "/api/panel", who="Root"); cmp("game", "GET", "/api/game", who="Root")
    a, b = ws("node"), ws("rust"); print("  same  ws" if a == b else f"  DIFF ws\n   {str(a)[:500]}\n   {str(b)[:500]}"); same += a == b; diff += a != b
    cmp("logout", "POST", "/api/logout", {}, who="Root")
    print(f"{same} the same, {diff} different")
    def rate(side, path, n):
        c = http.client.HTTPConnection("127.0.0.1", P[side]); t = time.perf_counter()
        for _ in range(n): c.request("GET", path, headers={"Accept-Encoding": "identity"}); c.getresponse().read()
        return n / (time.perf_counter() - t)
    big = max((x for x in os.listdir(rel("data/map3d")) if x.endswith(".bin")), key=lambda x: os.path.getsize(rel("data/map3d/" + x)))
    for p, n in [("/api/state", 1500), ("/app.js", 1500), ("/data/map.json", 60), ("/data/map3d/" + big, 12)]: print(f"  {p[:40]:42}", "  ".join(f"{s} {rate(s, p, n):8.0f}/s" for s in P))
    import ctypes
    for s, p in procs.items():
        r = subprocess.run(["powershell", "-NoProfile", "-c", f"(Get-Process -Id {p.pid}).WorkingSet64/1MB"], capture_output=True, text=True, creationflags=0x08000000); print(f"  memory {s}: {r.stdout.strip()[:6]} MB")
finally:
    for p in procs.values(): p.kill()
