"""apps_testhome.py: makes debug/apps/ for trying the host app and the launcher off-screen, on ports that never touch the
real server (game 4498, admin 4501, GodEye 9995): host/ (GLO_HOME of the host), Launcher/ (the launcher's), gta/ (a pretend game)."""
import json, os, shutil, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
D = R + '/debug/apps'
def put(p, t):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, 'w', encoding='utf-8', newline='\n').write(t)
t = open(R + '/apps/payload/host/server.toml', encoding='utf-8').read()
t = t.replace('bind = "0.0.0.0"', 'bind = "127.0.0.1"').replace('game_port = 4499', 'game_port = 4498').replace('admin_port = 4500', 'admin_port = 4501').replace('http_port = 9999', 'http_port = 9995').replace('"GTA Local Online"', '"Los Santos Nights"')
if not os.path.exists(D + '/Host/server/server.toml'): put(D + '/Host/server/server.toml', t)
put(D + '/Host/godeye/godeye.json', json.dumps({"http": {"bind": "127.0.0.1", "port": 9995}, "admin": {"host": "127.0.0.1", "port": 4501, "secretFile": "../server/data/admin.secret"}, "gameServer": "127.0.0.1:4498",
    "frontDir": "frontend", "mapFile": R + "/godeye/data/map.json", "map3dDir": R + "/godeye/data/map3d", "modelsDir": R + "/godeye/data/models", "satDir": R + "/godeye/data/sat", "logFile": "../logs/godeye.log", "serverLogFile": "../server/logs/game-server.log", "registration": "open", "publicMap3d": "login"}, indent=1))
if not os.path.exists(D + '/Host/host.json') or '--fresh' in sys.argv: put(D + '/Host/host.json', json.dumps({"ready": '--fresh' not in sys.argv, "start_on_open": True, "lang": "es"}))
# a pretend GTA V, with two characters played before
G = D + '/gta/steamapps/common/Grand Theft Auto V'
for f in ('GTA5.exe', 'ScriptHookV.dll', 'dinput8.dll'): put(G + '/' + f, 'pretend')
def char(cache, name, female, rp, money, bank, cars, homes, spawn, minutes):
    mods = f'rp={rp}\nchips=12500\nplaymin={minutes}\nspawn={spawn}\n' + ''.join(f'prop={i};x\n' for i in range(homes)) + ''.join(f'veh={i};x\n' for i in range(cars))
    put(f'{G}/LocalOnline/{cache}/character.json', json.dumps({"name": name, "model": "mp_f_freemode_01" if female else "mp_m_freemode_01", "headBlend": {"skinMix": 0.4}, "state": {"money": money, "bank": bank, "playSeconds": minutes * 60, "deaths": 14}, "mods": {"gorionline": mods}}))
char('cache-lan-127-0-0-1-4498', 'Ana', True, 184300, 12400, 2350000, 6, 2, 'Eclipse Towers', 1840)
char('cache-lan-127-0-0-1-4498-hugo', 'Hugo', False, 45150, 890, 410000, 3, 1, 'Paleto Bay', 610)
put(D + '/Launcher/launcher.json', json.dumps({"lang": "es", "player": "Ana", "imported": True, "game_dir": G, "selected": 0, "servers": [
    {"label": "", "code": "", "address": "127.0.0.1:4498", "known": "Los Santos Nights", "tint": 0.0, "star": True, "played": 1798000000, "chars": [{"name": "Ana", "cache": "cache-lan-127-0-0-1-4498"}, {"name": "Hugo", "cache": "cache-lan-127-0-0-1-4498-hugo"}], "at": 0},
    {"label": "La crew de Marta", "code": "", "address": "10.255.255.1:4499", "known": "", "tint": 2.0, "star": False, "played": 1797000000, "chars": [{"name": "AnaMC", "cache": "cache-lan-x"}], "at": 0}]}, indent=1))
print(D)
