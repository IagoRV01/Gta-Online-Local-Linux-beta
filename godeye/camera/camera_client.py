"""The GodEye camera client (Phase 12) on the Windows server PC: GTA V with LocalOnline.asi in camera mode.

  python camera_client.py start [--desk N]     start GTA through Steam and keep its windows on virtual desktop N (2)
  python camera_client.py stop                 close the camera GTA
  python camera_client.py status
  python camera_client.py installed            exit code 3: this PC has no GTA V; 4: somebody is playing it now;
                                               5: ScriptHookV is older than the game

The camera is GTA V Legacy when it is installed, else GTA V Enhanced (story mode, without BattlEye, mods in only while it runs).
The game is launched with `steam.exe -applaunch 271590|3240220 -nobattleye -noBE -scOffline` (no BattlEye, which blocks
ScriptHookV; no Rockstar sign-in; Steam's own settings stay as they are). Its windows (Rockstar Launcher, then the game) are moved to another virtual desktop as soon as they appear,
never activated, so whoever uses the PC is not interrupted. Rockstar's landing page needs a click on STORY MODE: it is
done (a real click, GTA ignores window messages) only when nobody has used the PC for a minute. Needs Windows 10/11 and `pip install pyvda`.
The graphics card is GTA's own setting (AdapterIndex in Documents\\Rockstar Games\\GTA V\\settings.xml); see README.
"""
import ctypes, ctypes.wintypes as wt, os, subprocess, sys, time, winreg

u32, k32 = ctypes.windll.user32, ctypes.windll.kernel32
try: ctypes.windll.shcore.SetProcessDpiAwareness(2)
except OSError: pass
GAME_EXES = {"gta5.exe", "gta5_enhanced.exe", "playgtav.exe", "launcher.exe", "launcherpatcher.exe", "rockstarerrorhandler.exe", "socialclubhelper.exe"}



# started from GodEye (node, detached) this script has no console, so every tasklist / taskkill opened a console window of
# its own: a stream of terminals for as long as the start waited for the game (2026-11-17). They run windowless now.
NO_WINDOW = 0x08000000   # CREATE_NO_WINDOW

def steam_exe():
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as k:
        return winreg.QueryValueEx(k, "SteamExe")[0]


def exe_of(pid):
    h = k32.OpenProcess(0x1000, False, pid)   # PROCESS_QUERY_LIMITED_INFORMATION
    if not h: return ""
    buf = ctypes.create_unicode_buffer(520); n = wt.DWORD(520)
    ok = k32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n))
    k32.CloseHandle(h)
    return buf.value if ok else ""


def _pid_of(h):
    pid = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
    return pid.value


def game_windows():
    out = []
    def cb(h, _):
        if not u32.IsWindowVisible(h): return True
        pid = wt.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if os.path.basename(exe_of(pid.value)).lower() in GAME_EXES: out.append(h)
        return True
    u32.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)(cb), 0)
    return out


def idle_seconds():
    class LII(ctypes.Structure): _fields_ = [("cbSize", wt.UINT), ("dwTime", wt.DWORD)]
    l = LII(); l.cbSize = 8
    u32.GetLastInputInfo(ctypes.byref(l))
    return (k32.GetTickCount() - l.dwTime) // 1000


def gta_memory_mb(pid):
    class PMC(ctypes.Structure):
        _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD)] + [(n, ctypes.c_size_t) for n in
                    ("PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage",
                     "QuotaPeakNonPagedPoolUsage", "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage")]
    h = k32.OpenProcess(0x1000 | 0x0010, False, pid)
    if not h: return 0
    m = PMC(); m.cb = ctypes.sizeof(PMC)
    ctypes.windll.psapi.GetProcessMemoryInfo(h, ctypes.byref(m), m.cb)
    k32.CloseHandle(h)
    return m.WorkingSetSize // 1048576


def click_story_mode(hwnd):
    """Rockstar's landing page waits for STORY MODE (bottom right). GTA reads the mouse as raw input, and only while it
    has the focus, so this needs a real click on a focused window: only when nobody has touched the PC for a minute;
    the window goes back to its desktop and the focus back where it was."""
    from pyvda import AppView, VirtualDesktop
    view = AppView(hwnd)
    desk = view.desktop.number
    if desk != VirtualDesktop.current().number:
        view.move(VirtualDesktop.current())
        time.sleep(1.5)   # let the desktop take it before asking for the focus
    prev = u32.GetForegroundWindow()
    for _ in range(5):   # an Alt tap lets SetForegroundWindow through; check that GTA really has the focus
        u32.keybd_event(0x12, 0, 0, 0); u32.keybd_event(0x12, 0, 2, 0)
        u32.SetForegroundWindow(hwnd)
        time.sleep(0.5)
        if u32.GetForegroundWindow() == hwnd: break
    r = wt.RECT(); u32.GetClientRect(hwnd, ctypes.byref(r))
    pt = wt.POINT(int(r.right * 1167 / 1280), int(r.bottom * 684 / 720))   # "STORY MODE" on a 16:9 landing page
    u32.ClientToScreen(hwnd, ctypes.byref(pt))
    u32.SetCursorPos(pt.x - 4, pt.y); time.sleep(0.2)
    u32.SetCursorPos(pt.x, pt.y); time.sleep(0.4)   # GTA needs to see the cursor arrive (hover) before the click
    # never click blind: a Windows prompt (e.g. the firewall's "allow this app?" with its dimmed screen) can cover GTA
    under = u32.GetAncestor(u32.WindowFromPoint(pt), 2)
    if under == hwnd:
        u32.mouse_event(0x0002, 0, 0, 0, 0); time.sleep(0.12); u32.mouse_event(0x0004, 0, 0, 0, 0)
        time.sleep(1.5)
    if prev and prev != hwnd: u32.SetForegroundWindow(prev)
    view.move(VirtualDesktop(desk))
    if under == hwnd:
        print("clicked STORY MODE on the landing page", flush=True)
    else:
        cls = ctypes.create_unicode_buffer(256); u32.GetClassNameW(under, cls, 256)
        print(f"not clicking: another window covers GTA ({cls.value}); a pending Windows prompt needs an answer", flush=True)


def answer_scripthook_prompt():
    """ScriptHookV asks "CHECK FOR SCRIPT HOOK V UPDATES ?" at start (a yes opens its download page): No, by a message to
    the button (the dialog sits on the other virtual desktop; nothing is clicked on screen)."""
    h = u32.FindWindowW(None, "SCRIPT HOOK V")
    if not h: return False
    found = []
    def cb(c, _):
        cls = ctypes.create_unicode_buffer(64); u32.GetClassNameW(c, cls, 64)
        t = ctypes.create_unicode_buffer(64); u32.GetWindowTextW(c, t, 64)
        if cls.value == "Button" and t.value.replace("&", "").strip().lower() == "no": found.append(c)
        return True
    u32.EnumChildWindows(h, ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)(cb), 0)
    for c in found: u32.SendMessageW(c, 0x00F5, 0, 0)   # BM_CLICK
    if found: print("answered No to ScriptHookV's update prompt", flush=True)
    return bool(found)


# The camera's mods live outside the game folder (2026-11-16) and are put in only while the camera runs, so this PC's
# own GTA is the plain game the rest of the time: the ASI loader, ScriptHookV, RageOpenV (the mods folder, a junction to
# D:\GTACamera\mods), LocalOnline in camera mode and Gori Online (the world only, in camera mode)
CAMERA_BIN = os.environ.get("CAMERA_BIN", "D:/GTACamera/bin")
CAMERA_FILES = ["dinput8.dll", "ScriptHookV.dll", "RageOpenV.asi", "LocalOnline.asi", "GoriOnline.asi"]


GAMES = [   # the first one installed is the camera; CAMERA_GAME=legacy|enhanced chooses
    {"name": "GTA V Legacy", "enhanced": False, "app": "271590", "dir": "Grand Theft Auto V", "exe": "GTA5.exe"},
    {"name": "GTA V Enhanced", "enhanced": True, "app": "3240220", "dir": "Grand Theft Auto V Enhanced", "exe": "GTA5_Enhanced.exe"}]
# Enhanced (2026-12-24): our own xinput1_4.dll brings the plugin in (client/enhanced-loader); no Gori Online and no added
# maps (they are Legacy files). Everything goes in at start and out when the game closes: the same folder is the user's
# GTA Online, which must stay as Steam left it. The camera's config, token and logs live in ENHANCED/LocalOnline.
ENHANCED = os.environ.get("CAMERA_ENHANCED", "D:/GTACamera/enhanced")
ENHANCED_FILES = ["xinput1_4.dll", "ScriptHookV.dll", "LocalOnline.asi"]
_game = []


def game():
    """The camera's GTA in whichever Steam library has it, with its folder in "path"; None when there is none."""
    import re
    if _game: return _game[0]
    try: steam = os.path.dirname(steam_exe())
    except OSError: return None
    libs = [steam]
    try:
        with open(os.path.join(steam, "steamapps", "libraryfolders.vdf"), encoding="utf-8", errors="replace") as f:
            libs += [p.replace("\\\\", "\\") for p in re.findall(r'"path"\s+"([^"]+)"', f.read())]
    except OSError: pass
    want = os.environ.get("CAMERA_GAME", "")
    for g in GAMES:
        if want and want != ("enhanced" if g["enhanced"] else "legacy"): continue
        for lib in libs:
            d = os.path.join(lib, "steamapps", "common", g["dir"])
            # uninstalling leaves the folder behind with our own files in it (2026-12-24)
            if os.path.exists(os.path.join(d, g["exe"])) and os.path.exists(os.path.join(lib, "steamapps", f"appmanifest_{g['app']}.acf")):
                _game.append({**g, "path": d})
                return _game[0]
    return None


def mods_in(g):
    return os.path.exists(os.path.join(g["path"], "LocalOnline.asi"))


def file_version(path):
    """(a, b, c, d) of a Windows file, or None."""
    v = ctypes.windll.version
    n = v.GetFileVersionInfoSizeW(path, None)
    if not n: return None
    buf, p, l = ctypes.create_string_buffer(n), ctypes.c_void_p(), wt.UINT()
    if not v.GetFileVersionInfoW(path, 0, n, buf) or not v.VerQueryValueW(buf, "\\", ctypes.byref(p), ctypes.byref(l)): return None
    x = ctypes.cast(p, ctypes.POINTER(wt.DWORD * 4)).contents
    return (x[2] >> 16, x[2] & 0xffff, x[3] >> 16, x[3] & 0xffff)


def too_new(g):
    """ScriptHookV knows each game build by itself and stops the game at an unknown one: Rockstar's updates come first, his
    some days or weeks later. Its own file version says the newest builds it knows: Legacy a.b, Enhanced c.d."""
    hook, exe = file_version(os.path.join(CAMERA_BIN, "ScriptHookV.dll")), file_version(os.path.join(g["path"], g["exe"]))
    return bool(hook and exe and exe[2:] > (hook[2:] if g["enhanced"] else hook[:2]))


def settings_file():
    import ctypes.wintypes
    b = ctypes.create_unicode_buffer(260)
    ctypes.windll.shell32.SHGetFolderPathW(None, 5, None, 0, b)   # Documents, wherever the user has it
    return os.path.join(b.value, "Rockstar Games", "GTAV Enhanced", "settings.xml")


def install_mods():
    import shutil
    g = game()
    if g["enhanced"]:
        for f in ENHANCED_FILES:
            src = os.path.join(ENHANCED if f == "xinput1_4.dll" else CAMERA_BIN, f)
            shutil.copy2(src, os.path.join(g["path"], f))
        shutil.copytree(os.path.join(ENHANCED, "LocalOnline"), os.path.join(g["path"], "LocalOnline"), dirs_exist_ok=True)
        if os.path.exists(settings_file()): shutil.copy2(settings_file(), os.path.join(ENHANCED, "settings.user.xml"))
    else:
        for f in CAMERA_FILES:
            src = os.path.join(CAMERA_BIN, f)
            if os.path.exists(src): shutil.copy2(src, os.path.join(g["path"], f))
    print(f"camera mods put in {g['path']}", flush=True)


def remove_mods():
    import shutil
    g = game()
    if not g: return
    n, d = 0, g["path"]
    if g["enhanced"]:
        for f in ENHANCED_FILES:
            p = os.path.join(d, f)
            for _ in range(20):   # Windows holds a DLL for a moment after its game ended
                try:
                    if os.path.exists(p): os.remove(p); n += 1
                    break
                except PermissionError: time.sleep(0.5)
        if os.path.exists(os.path.join(d, "LocalOnline")):
            shutil.copytree(os.path.join(d, "LocalOnline"), os.path.join(ENHANCED, "LocalOnline"), dirs_exist_ok=True)   # its token and logs
            shutil.rmtree(os.path.join(d, "LocalOnline"))
        for f in ("ScriptHookV.log",):
            if os.path.exists(os.path.join(d, f)): shutil.move(os.path.join(d, f), os.path.join(ENHANCED, f))
        keep = os.path.join(ENHANCED, "settings.user.xml")   # the camera's small window never becomes the user's settings
        if n and os.path.exists(keep): shutil.copy2(keep, settings_file())
    else:
        for f in CAMERA_FILES:
            p = os.path.join(d, f)
            if os.path.exists(p) and os.path.exists(os.path.join(CAMERA_BIN, f)):   # only our own copies
                os.remove(p); n += 1
    print(f"camera mods taken out ({n} files): this PC's GTA is the plain game again", flush=True)


def own_desktop(desk):
    """The virtual desktop the game goes to: made when there are fewer (it would open over the user's work), and gone after."""
    from pyvda import VirtualDesktop, get_virtual_desktops
    made = ""
    while len(get_virtual_desktops()) < desk: made = str(VirtualDesktop.create().id)
    return made


def drop_desktop(made):
    from pyvda import VirtualDesktop, get_virtual_desktops
    all_ = get_virtual_desktops()
    for d in all_:
        if made and str(d.id) == made and len(all_) > 1: d.remove(VirtualDesktop.current() if VirtualDesktop.current().id != d.id else all_[0])


def watch(made=""):
    """Beside the game until it closes, however it closes: then the mods come out."""
    t0 = time.time()
    while not gta_pids() and time.time() - t0 < 900: time.sleep(2)
    while gta_pids(): time.sleep(2)
    time.sleep(2)
    if mods_in(game()): remove_mods()
    drop_desktop(made)


def pids_of(exe):
    r = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {exe}", "/FO", "CSV", "/NH"], capture_output=True, text=True, creationflags=NO_WINDOW)
    return [int(line.split('","')[1]) for line in r.stdout.splitlines() if line.lower().startswith(f'"{exe.lower()}"')]


def gta_pids():
    """The camera's game. Enhanced is also the user's own GTA (Online included): it is the camera only while our mods are in it."""
    g = game()
    if not g or (g["enhanced"] and not mods_in(g)): return []
    return pids_of(g["exe"])


def start(desk):
    from pyvda import AppView, VirtualDesktop
    if gta_pids():
        print("GTA is already running"); return
    g = game()
    if not g:
        print("GTA V (Steam) is not installed on this PC", flush=True); sys.exit(3)
    if pids_of("GTA5.exe") or pids_of("GTA5_Enhanced.exe"):
        print("somebody is playing GTA on this PC: the camera does not start", flush=True); sys.exit(4)
    if too_new(g):
        print(f"{g['name']} was updated and ScriptHookV does not know that build yet: a newer ScriptHookV.dll goes in {CAMERA_BIN}", flush=True); sys.exit(5)
    install_mods()
    subprocess.Popen([sys.executable, "-u", os.path.abspath(__file__), "watch", own_desktop(desk)], creationflags=NO_WINDOW, stdin=subprocess.DEVNULL)
    # no BattlEye (it blocks ScriptHookV, so the game never shows a window) and no Rockstar sign-in
    # the camera's window and card by command line (2026-11-16), so the PC's own GTA settings (settings.xml: the
    # user's 4K borderless on card 0) stay as they are: a 1280x720 window on DXGI adapter 1, the RTX 5060 Ti 8 GB
    subprocess.Popen(creationflags=NO_WINDOW, args=[steam_exe(), "-applaunch", g["app"], "-nobattleye", "-noBE", "-scOffline",
                      "-windowed", "-width", "1280", "-height", "720", "-adapter", os.environ.get("CAMERA_ADAPTER", "1")])
    moved, t0, landed, low_since = set(), time.time(), False, None
    while time.time() - t0 < 1800:   # the launcher, then the game window (loading takes minutes)
        for h in game_windows():
            if h in moved: continue
            try:
                AppView(h).move(VirtualDesktop(desk))
                moved.add(h)
                print(f"window {h} -> desktop {desk}", flush=True)
            except Exception as e:
                print("move failed", e, flush=True)
        answer_scripthook_prompt()
        pids = gta_pids()
        win = [h for h in game_windows() if os.path.basename(exe_of(_pid_of(h))).lower() == g["exe"].lower()]
        if pids and win and not landed:
            # story mode has loaded once LocalOnline writes its log (2026-11-16: memory told it no more, build 3889's
            # landing page already takes 1.9 GB); until then the landing page waits for STORY MODE
            lo = os.path.join(os.path.dirname(exe_of(pids[0])), "LocalOnline", "LocalOnline.log")
            if os.path.exists(lo) and os.path.getmtime(lo) > t0: landed = True; print("story mode loaded (LocalOnline is up)", flush=True)
            elif low_since is None: low_since = time.time()
            elif time.time() - low_since > 40 and idle_seconds() >= 60 and not os.environ.get("CAMERA_NOCLICK"):
                click_story_mode(win[0])
                low_since = time.time()
        if landed and time.time() - t0 > 60: break
        time.sleep(0.25)
    print("camera client started" if gta_pids() else "GTA did not start")


def launcher_pids():
    """PlayGTAV.exe and the Rockstar Launcher stay after the game closes; while they run Steam takes GTA for running and
    a new start does nothing (2026-11-16). Only those of this GTA's install and of Rockstar Games."""
    r = subprocess.run(["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True, creationflags=NO_WINDOW)
    out = []
    for line in r.stdout.splitlines():
        f = line.strip('"').split('","')
        if len(f) > 1 and f[0].lower() in ("playgtav.exe", "launcher.exe", "socialclubhelper.exe", "rockstarservice.exe"):
            path = exe_of(int(f[1])).lower()
            if "grand theft auto v" in path or "rockstar games" in path: out.append(int(f[1]))
    return out


def stop():
    pids = gta_pids()
    if not pids and (pids_of("GTA5.exe") or pids_of("GTA5_Enhanced.exe")):
        print("the GTA that is open is not the camera: left alone"); return
    for pid in pids:
        subprocess.run(["taskkill", "/PID", str(pid)], capture_output=True, creationflags=NO_WINDOW)
    time.sleep(5)
    for pid in gta_pids():
        subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True, creationflags=NO_WINDOW)
    lp = launcher_pids()
    for pid in lp:
        subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True, creationflags=NO_WINDOW)
    print(f"stopped {len(pids)} GTA process(es) and {len(lp)} launcher process(es)")
    time.sleep(2)
    remove_mods()


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "status"
    desk = int(sys.argv[sys.argv.index("--desk") + 1]) if "--desk" in sys.argv else 2
    if cmd == "start": start(desk)
    elif cmd == "stop": stop()
    elif cmd == "installed": sys.exit(3 if not game() else 4 if not gta_pids() and (pids_of("GTA5.exe") or pids_of("GTA5_Enhanced.exe")) else 5 if too_new(game()) else 0)   # GodEye asks before it says "starting"
    elif cmd == "watch": watch(sys.argv[2] if len(sys.argv) > 2 else "")
    else: print("running" if gta_pids() else "not running")
