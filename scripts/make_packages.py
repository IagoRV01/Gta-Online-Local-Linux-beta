#!/usr/bin/env python3
"""make_packages.py: what is given to people and what the owner opens, from apps/target/release (scripts/apps_build.sh release):
  target/Launcher    the players' app: one file, the mod is inside
  target/Host        the app that turns a PC into the server: one file, the server and GodEye are inside
  target/MyServer    the Host app pointed at the server that already lives on THIS PC (its accounts, its code, its tunnel); not to be shared
Nothing a server has made (data, accounts, codes) is ever deleted here. Never publish MyServer."""
import json, os, shutil, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
T, REL = R / "target", R / "apps/target/release"

def put(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    try: shutil.copy2(src, dst)
    except OSError: sys.exit(f"{dst} is open: close it and run this again")

put(REL / "LocalOnline.exe", T / "Launcher/LocalOnline.exe")
if (R / "apps/target/linux/LocalOnline").exists(): put(R / "apps/target/linux/LocalOnline", T / "Launcher/Linux/LocalOnline")   # scripts/apps_build_linux.sh
(T / "Launcher/LEEME.txt").write_text("""LOCAL ONLINE: PARA JUGAR
========================
1. Abre LocalOnline.exe. (Si Windows avisa de un editor desconocido: Más información > Ejecutar de todas formas.)
2. Añadir servidor: copia el mensaje que te mandó tu amigo y el código se encuentra solo.
3. INSTALAR pone el mod en tu GTA V. Después, JUGAR.

En Linux o Steam Deck: el archivo de la carpeta Linux (chmod +x LocalOnline).

Hace falta GTA V Legacy (Steam, Epic o Rockstar) y Script Hook V: el lanzador te lleva a su página si falta.
Con el mod puesto no entres nunca en el GTA Online oficial: el lanzador puede quitarlo y ponerlo con un botón.
""", "utf-8-sig")
put(REL / "LocalOnlineHost.exe", T / "Host/LocalOnlineHost.exe")
(T / "Host/LEEME.txt").write_text("""LOCAL ONLINE HOST: TU PC ES EL SERVIDOR
=======================================
1. Abre LocalOnlineHost.exe en el PC que se quede encendido. No necesita GTA.
2. Enciende el servidor y copia la invitación. Mándasela a tus amigos junto con el lanzador (LocalOnline.exe).
   No hay que abrir puertos ni dar direcciones IP.
3. Desde aquí ves el mapa en vivo, expulsas, vetas, cambias el tiempo y haces copias.

Si Windows pregunta por el cortafuegos, solo hace falta permitirlo para jugar también en tu red de casa.
""", "utf-8-sig")
mine = R / "build/server-run"
if (mine / "server.toml").exists():
    m, g = T / "MyServer", Path("D:/GTALocalOnline/GodEye")
    put(REL / "LocalOnlineHost.exe", m / "LocalOnlineHost.exe")
    (m / "portable.txt").write_text("This app keeps its settings in data/, beside it.\n")
    f = m / "data/host.json"
    if not f.exists():   # the owner's choices since then stay
        f.parent.mkdir(parents=True, exist_ok=True)
        p = lambda x: str(x).replace("\\", "/")
        f.write_text(json.dumps({"lang": "es", "ready": True, "start_on_open": True, "server_exe": p(mine / "LocalOnlineServer.exe"), "server_toml": p(mine / "server.toml"),
            "godeye_json": p(R / "godeye/backend/godeye.json"), "backups": "D:/GTALocalOnline/backups/host", "tunnel_exe": p(g / "cloudflared/cloudflared.exe"), "tunnel_token_file": p(g / "tunnel.token")}, indent=1), "utf-8")
for n in ("Launcher", "Host", "MyServer"):
    fs = [q for q in (T / n).rglob("*") if q.is_file()]
    print(f"target/{n}: {len(fs)} files, {sum(q.stat().st_size for q in fs) / 1e6:.0f} MB")
