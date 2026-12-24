#!/usr/bin/env python3
"""Friends over the internet, end to end on this PC with throwaway keys and accounts (about 40 s, no windows):
GodEye (--server) on port 9990 with the link on, a friend (gta-link join) through the real relays, a bot that plays through
the friend's port, the friend's view of GodEye, and renew / kick / ban. Needs a TEST game server (UDP 4498, admin 4501).
  python scripts/test_internet.py [admin.secret of the test server]"""
import base64, http.client, json, os, re, secrets, shutil, socket, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
D = ROOT / "debug" / "nettest" / time.strftime("%H%M%S")
GODEYE, LINK, BOT = ROOT / "godeye/server/target/release/GodEye.exe", ROOT / "link/target/release/gta-link.exe", ROOT / "build/gobot.exe"
SECRET = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "build/server-test/data/admin.secret")
HOST, FRIEND = 9990, 9991
NOWIN = getattr(subprocess, "CREATE_NO_WINDOW", 0)
bad, procs = [], []
BOTNAME = "Net" + secrets.token_hex(3)   # a new account each time: the server keeps the old ones

def check(what, ok, more=""):
    print(("ok   " if ok else "FAIL ") + what + (f"  [{more}]" if more != "" else ""), flush=True)
    if not ok: bad.append(what)

def start(args, name):
    f = open(D / f"{name}.log", "wb")
    p = subprocess.Popen([str(a) for a in args], stdout=f, stderr=subprocess.STDOUT, cwd=D, creationflags=NOWIN)
    procs.append(p)
    return p

def log(name): return (D / f"{name}.log").read_text("utf-8", "replace")

def until(f, secs, step=.2):
    end = time.time() + secs
    while time.time() < end:
        try:
            r = f()
            if r: return r
        except (OSError, http.client.HTTPException, ValueError): pass
        time.sleep(step)
    return None

class Web:
    def __init__(self, port): self.port, self.cookie, self.csrf = port, "", ""
    def __call__(self, path, body=None, **headers):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=8)
        h = {"Cookie": self.cookie, "X-CSRF-Token": self.csrf, "Origin": f"http://127.0.0.1:{self.port}", "Content-Type": "application/json", **headers}
        c.request("POST" if body is not None else "GET", path, json.dumps(body) if body is not None else None, h)
        r = c.getresponse()
        raw = r.read()
        if r.getheader("Set-Cookie"): self.cookie, self.flags = r.getheader("Set-Cookie").split(";")[0], r.getheader("Set-Cookie")
        try: d = json.loads(raw)
        except ValueError: d = {"raw": raw}
        if isinstance(d, dict) and d.get("csrf"): self.csrf = d["csrf"]
        return r.status, d

def join(code, name, key): return start([LINK, "join", code, name, D / key, FRIEND], name)

def main():
    D.mkdir(parents=True)
    data = ROOT / "godeye/data"
    (D / "godeye.json").write_text(json.dumps({
        "http": {"bind": "127.0.0.1", "port": HOST}, "admin": {"host": "127.0.0.1", "port": 4501, "secretFile": SECRET}, "gameServer": "127.0.0.1:4498",
        "mapFile": str(data / "map.json"), "map3dDir": str(data / "map3d"), "modelsDir": str(data / "models"), "satDir": str(data / "sat"), "frontDir": str(ROOT / "godeye/frontend"),
        "logFile": str(D / "godeye.log"), "usersFile": "users.json", "settingsFile": "settings.json", "game": {"ledgerFile": "credits.jsonl"}}))
    start([GODEYE, "--server", D / "godeye.json"], "host")
    host = Web(HOST)
    if not until(lambda: host("/api/health")[0] == 200, 15): check("GodEye starts", False, log("host")[-400:]); return
    pw = secrets.token_hex(12)
    s, me = host("/api/register", {"name": "Boss", "password": pw})
    check("the first account on the host is the ADMIN", s == 200 and me.get("role") == "ADMIN", s)
    s, net = host("/api/panel/internet", {"op": "on"})
    check("turning the link on gives an invite code", s == 200 and re.fullmatch(r"GTAO(-[0-9A-Z]{6}){12}", net.get("code", "")) is not None, s)
    code = net["code"]
    check("the host reaches a relay", until(lambda: host("/api/panel")[1]["internet"]["ready"], 15) is not None)
    check("the code is not in the log", code[5:20] not in log("host"))

    t = time.time()
    ana = join(code, "Ana", "ana.key")
    up = until(lambda: re.search(r"^Up .*game 127\.0\.0\.1:(\d+)", log("Ana"), re.M), 20)
    check("a friend joins with the code", up is not None, f"{time.time() - t:.1f} s")
    if not up: print(log("Ana")); return
    port = up.group(1)
    bot = start([BOT, "127.0.0.1", port, BOTNAME, "25"], "bot")
    friend = Web(FRIEND)
    s, me = friend("/api/me")
    check("the friend sees GodEye as a visitor from outside", s == 200 and me["public"] and not me.get("setup") and me["user"] is None, s)
    check("a faked header changes nothing", friend("/api/me", **{"X-GodEye-Public": "0", "X-Forwarded-Host": "x"})[1]["public"])
    check("another host name is refused (DNS rebinding)", friend("/api/me", Host="evil.example")[0] == 403)
    check("the page itself arrives whole", friend("/")[0] == 200 and len(friend("/app.js")[1]["raw"]) == (ROOT / "godeye/frontend/app.js").stat().st_size)
    check("the panel needs the ADMIN", friend("/api/panel")[0] == 401)
    s, me = friend("/api/register", {"name": "Ana", "password": secrets.token_hex(12), "role": "HACKER"})
    check("the friend makes an account and stays logged in", s == 200 and friend("/api/me")[1]["user"] == "Ana" and "Secure" not in friend.flags, s)
    check("the friend cannot touch the link", friend("/api/panel/internet", {"op": "renew"})[0] == 403)
    ws = socket.create_connection(("127.0.0.1", FRIEND), 5)
    ws.sendall((f"GET /ws HTTP/1.1\r\nHost: 127.0.0.1:{FRIEND}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                f"Sec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nOrigin: http://127.0.0.1:{FRIEND}\r\n\r\n").encode())
    ws.settimeout(6)
    got = b""
    try:
        while b'"t"' not in got: got += ws.recv(65536)
    except OSError: pass
    check("the live map's connection works", b"101" in got[:20] and b'"full"' in got)
    ws.close()
    seen = until(lambda: BOTNAME in host("/api/panel")[1]["server"]["names"], 12)
    check("the bot plays on the server through the friend's port", seen is not None, "" if seen else log("bot")[-300:])
    time.sleep(3)
    f = host("/api/panel")[1]["internet"]["friends"]
    check("the panel shows the friend and its traffic", len(f) == 1 and f[0]["name"] == "Ana" and f[0]["up"] > 2000 and f[0]["down"] > 2000, f and {k: f[0][k] for k in ("rtt", "direct", "up", "down")})

    s, net = host("/api/panel/internet", {"op": "renew"})
    check("a new code sends everybody out", s == 200 and net["code"] != code and until(lambda: ana.poll() is not None, 8) is not None, log("Ana").strip().splitlines()[-1])
    old = join(code, "Old", "old.key")
    check("the old code no longer works", until(lambda: old.poll() is not None, 15) is not None and "no longer works" in log("Old"))
    eve = join(net["code"], "Eve", "eve.key")
    fr = until(lambda: host("/api/panel")[1]["internet"]["friends"], 15)
    check("the new code works", bool(fr) and fr[0]["name"] == "Eve")
    if fr:
        host("/api/panel/internet", {"op": "ban", "id": fr[0]["id"]})
        check("a banned friend goes out", until(lambda: eve.poll() is not None, 8) is not None)
        again = join(net["code"], "Eve2", "eve.key")
        check("and does not come back", until(lambda: again.poll() is not None, 15) is not None and "does not let you in" in log("Eve2"))
        host("/api/panel/internet", {"op": "unban", "id": fr[0]["id"]})
        join(net["code"], "Eve3", "eve.key")
        check("unless the host lets it in again", until(lambda: host("/api/panel")[1]["internet"]["friends"], 15) is not None)
    s, net = host("/api/panel/internet", {"op": "off"})
    check("off: no code, nobody in", s == 200 and not net["on"] and "code" not in net)

try: main()
finally:
    for p in procs:
        if p.poll() is None: p.kill()
print(f"{len(bad)} failed" if bad else "all good", "-", D)
sys.exit(bool(bad))
