//! GodEye.exe on the desktop: the server runs inside this process, the window is Firefox with its own bare profile (no
//! tabs, no address bar), or Edge / Chrome in app mode pinned to one adapter (Firefox cannot be pinned: Windows chooses
//! its card). Closing the window ends everything. Settings: GodEye.ini next to the exe, else %LOCALAPPDATA%\GodEye.
use crate::{jobs, panel::quiet};
use std::{collections::HashMap, net::TcpStream, os::windows::{fs::OpenOptionsExt, process::CommandExt}, path::{Path, PathBuf}, process::{Child, Command, Stdio}, time::{Duration, Instant}};
use windows::{core::{w, HSTRING, PCWSTR, PWSTR}, Win32::{Foundation::*, Graphics::Dxgi::*, System::{Console::*, JobObjects::*, LibraryLoader::*, Threading::*}, UI::WindowsAndMessaging::*}};

// ---- the graphics cards
struct Gpu { index: u32, name: String, gb: i64, high: i32, low: u32 }
fn gpus() -> Vec<Gpu> {
    let mut v = vec![];
    unsafe {
        let Ok(f) = CreateDXGIFactory1::<IDXGIFactory1>() else { return v };
        let mut i = 0;
        while let Ok(a) = f.EnumAdapters1(i) {
            if let Ok(d) = a.GetDesc1() {
                if d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE.0 as u32 == 0 {
                    let n = d.Description.iter().position(|c| *c == 0).unwrap_or(d.Description.len());
                    v.push(Gpu { index: i, name: String::from_utf16_lossy(&d.Description[..n]), gb: (d.DedicatedVideoMemory as f64 / 1073741824.0).round() as i64, high: d.AdapterLuid.HighPart, low: d.AdapterLuid.LowPart });
                }
            }
            i += 1;
        }
    }
    v
}
fn gpu_line(g: &Gpu) -> String { format!("index:{}  {}  {} GB  luid:{},{}", g.index, g.name, g.gb, g.high, g.low) }
/// "RTX 5060 Ti 8GB": every word in the adapter's name, "<n>GB" = its memory; "index:1" or "luid:<high>,<low>" one directly
fn pick<'a>(list: &'a [Gpu], sel: &str) -> Option<&'a Gpu> {
    let s = sel.trim().to_lowercase();
    if let Some(i) = s.strip_prefix("index:") { return list.iter().find(|g| i == g.index.to_string()); }
    if let Some(l) = s.strip_prefix("luid:") { return list.iter().find(|g| l == format!("{},{}", g.high, g.low)); }
    list.iter().find(|g| {
        let name = g.name.to_lowercase();
        s.split_whitespace().all(|w| match w.strip_suffix("gb").and_then(|n| n.parse::<i64>().ok()) { Some(n) => n == g.gb, None => name.contains(w) })
    })
}

// ---- messages
/// a windowed exe started from a console writes to that console
pub fn console() {
    unsafe { let o = GetStdHandle(STD_OUTPUT_HANDLE); if o.map_or(true, |h| h.is_invalid() || h.0.is_null()) { let _ = AttachConsole(ATTACH_PARENT_PROCESS); } }
}
/// errors show the worried Zorua (icon 2 of the exe), else the system's error icon
fn fail(msg: &str) -> ! {
    unsafe {
        let inst: HINSTANCE = GetModuleHandleW(None).unwrap_or_default().into();
        let id = |n: usize| PCWSTR(n as *const u16);
        let text = HSTRING::from(msg);
        let mut m = MSGBOXPARAMSW { cbSize: std::mem::size_of::<MSGBOXPARAMSW>() as u32, hInstance: inst, lpszText: PCWSTR(text.as_ptr()), lpszCaption: w!("GodEye"), dwStyle: MB_OK, ..Default::default() };
        if !FindResourceW(inst, id(2), id(14)).is_invalid() { m.dwStyle |= MB_USERICON; m.lpszIcon = id(2); } else { m.dwStyle |= MB_ICONERROR; }   // 14: RT_GROUP_ICON
        MessageBoxIndirectW(&m);
    }
    std::process::exit(1)
}

// ---- GodEye.ini
struct Ini { path: PathBuf, v: HashMap<String, String> }
impl Ini {
    fn parse(path: PathBuf, raw: &[u8]) -> Ini {
        let t = String::from_utf8(raw.to_vec()).unwrap_or_else(|_| raw.iter().map(|b| *b as char).collect());   // saved as UTF-8 or as ANSI
        let (mut v, mut mine) = (HashMap::new(), false);
        for l in t.trim_start_matches('\u{feff}').lines().map(str::trim).filter(|l| !l.is_empty() && !l.starts_with([';', '#'])) {
            if let Some(s) = l.strip_prefix('[') { mine = s.trim_end_matches(']').eq_ignore_ascii_case("godeye"); continue; }
            if let (true, Some((k, x))) = (mine, l.split_once('=')) { v.entry(k.trim().to_lowercase()).or_insert_with(|| x.trim().trim_matches('"').to_string()); }
        }
        Ini { path, v }
    }
    /// Windows can refuse a file for a moment right after logon or while it is scanned: each place is tried a few times
    fn find() -> Ini {
        let mut places = vec![exe_dir().join("GodEye.ini"), app_data().join("GodEye.ini")];
        if let Some(u) = std::env::var_os("USERPROFILE") { places.push(PathBuf::from(u).join("AppData/Local/GodEye/GodEye.ini")); }
        places.dedup();
        let mut why = String::new();
        for _ in 0..8 {
            why.clear();
            for p in &places { match std::fs::read(p) { Ok(b) => return Ini::parse(p.clone(), &b), Err(e) => why += &format!("{}\n    {e}\n", p.display()) } }
            std::thread::sleep(Duration::from_millis(400));
        }
        fail(&format!("Settings not found. Looked for GodEye.ini in:\n{why}\nCopy godeye\\launcher\\GodEye.example.ini to one of them and edit it."))
    }
    fn get<'a>(&'a self, k: &str, def: &'a str) -> &'a str { self.v.get(k).map(String::as_str).filter(|s| !s.is_empty()).unwrap_or(def) }
}
fn exe_dir() -> PathBuf { std::env::current_exe().ok().and_then(|p| p.parent().map(Path::to_path_buf)).unwrap_or_default() }
fn app_data() -> PathBuf { std::env::var_os("LOCALAPPDATA").map_or_else(exe_dir, |p| PathBuf::from(p).join("GodEye")) }
fn first_line(p: &Path) -> String { std::fs::read_to_string(p).ok().and_then(|t| t.lines().next().map(|l| l.trim().to_string())).unwrap_or_default() }
fn port_open(port: u16) -> bool { TcpStream::connect_timeout(&([127, 0, 0, 1], port).into(), Duration::from_millis(500)).is_ok() }

// ---- the window
fn write_if_different(p: PathBuf, text: &str) { if std::fs::read_to_string(&p).map_or(true, |old| old != text) { let _ = std::fs::write(p, text); } }
/// Firefox has no app mode: its own profile, with the tabs and the address bar hidden and the first-run pages off, gives
/// the same bare window. The login and the page's settings stay in that profile.
fn prepare_firefox(profile: &Path) {
    let _ = std::fs::create_dir_all(profile.join("chrome"));
    const PREFS: [(&str, &str); 18] = [
        ("toolkit.legacyUserProfileCustomizations.stylesheets", "true"), ("browser.tabs.inTitlebar", "0"), ("browser.toolbars.bookmarks.visibility", "\"never\""), ("sidebar.revamp", "false"),
        ("browser.shell.checkDefaultBrowser", "false"), ("browser.aboutwelcome.enabled", "false"), ("browser.startup.page", "0"), ("browser.startup.homepage_override.mstone", "\"ignore\""),
        ("startup.homepage_welcome_url", "\"\""), ("startup.homepage_welcome_url.additional", "\"\""), ("browser.sessionstore.resume_from_crash", "false"), ("browser.tabs.warnOnClose", "false"),
        ("browser.warnOnQuit", "false"), ("browser.uitour.enabled", "false"), ("datareporting.policy.firstRunURL", "\"\""), ("datareporting.policy.dataSubmissionPolicyBypassNotification", "true"),
        ("media.autoplay.default", "0"), ("gfx.webrender.all", "true"),
    ];
    let js = PREFS.iter().fold("// GodEye's window (written by GodEye.exe at every start)\n".to_string(), |s, (k, v)| s + &format!("user_pref(\"{k}\", {v});\n"));
    write_if_different(profile.join("user.js"), &js);
    write_if_different(profile.join("chrome").join("userChrome.css"), "/* GodEye's window: no tabs, no address bar (written by GodEye.exe at every start) */\n\
        #TabsToolbar, #nav-bar, #PersonalToolbar, #sidebar-main, #sidebar-launcher-splitter { visibility: collapse !important; }\n#navigator-toolbox { border: 0 !important; }\n");
}
/// Firefox keeps parent.lock of its profile open for itself alone: while that is so, GodEye's window is still there
fn profile_in_use(profile: &Path) -> bool {
    std::fs::OpenOptions::new().read(true).share_mode(0).open(profile.join("parent.lock")).err().and_then(|e| e.raw_os_error()) == Some(ERROR_SHARING_VIOLATION.0 as i32)
}
/// a visible top-level window titled "GodEye" of the browser: it can move the window to a process we did not start
fn window_open(browser: &Path) -> bool {
    struct Look { exe: String, found: bool }
    unsafe extern "system" fn each(h: HWND, p: LPARAM) -> BOOL {
        let look = &mut *(p.0 as *mut Look);
        let mut t = [0u16; 64];
        let n = GetWindowTextW(h, &mut t) as usize;
        if !IsWindowVisible(h).as_bool() || String::from_utf16_lossy(&t[..n]) != "GodEye" { return TRUE; }
        let (mut pid, mut path, mut len) = (0, [0u16; 1024], 1024);
        GetWindowThreadProcessId(h, Some(&mut pid));
        if let Ok(ph) = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid) {
            if QueryFullProcessImageNameW(ph, PROCESS_NAME_WIN32, PWSTR(path.as_mut_ptr()), &mut len).is_ok() { look.found |= String::from_utf16_lossy(&path[..len as usize]).to_lowercase() == look.exe; }
            let _ = CloseHandle(ph);
        }
        BOOL::from(!look.found)
    }
    let mut look = Look { exe: browser.to_string_lossy().to_lowercase().replace('/', "\\"), found: false };
    unsafe { let _ = EnumWindows(Some(each), LPARAM(&mut look as *mut _ as isize)); }
    look.found
}
/// every process of the window, followed but not ended with us
struct Followed(HANDLE);
impl Followed {
    fn new(p: &Child) -> Followed {
        use std::os::windows::io::AsRawHandle;
        unsafe { let j = CreateJobObjectW(None, None).unwrap_or_default(); if !j.is_invalid() { let _ = AssignProcessToJobObject(j, HANDLE(p.as_raw_handle())); } Followed(j) }
    }
    fn running(&self) -> bool {
        let mut i = JOBOBJECT_BASIC_ACCOUNTING_INFORMATION::default();
        unsafe { !self.0.is_invalid() && QueryInformationJobObject(self.0, JobObjectBasicAccountingInformation, &mut i as *mut _ as *mut _, std::mem::size_of_val(&i) as u32, None).is_ok() && i.ActiveProcesses > 0 }
    }
}

pub fn run(only_gpus: bool) {
    let cards = gpus();
    if only_gpus {
        let t = format!("Graphics adapters (put one of these in GodEye.ini as gpu=...):\n\n{}\n\nExamples: gpu=RTX 5060 Ti 8GB    gpu=index:0    gpu=luid:0,123456    gpu=auto\n", cards.iter().map(gpu_line).collect::<Vec<_>>().join("\n"));
        console();
        return println!("{t}");
    }
    let ini = Ini::find();
    let port: u16 = ini.get("port", "9999").parse().unwrap_or(9999);
    let url = ini.get("url", "http://127.0.0.1:9999/").to_string();
    let browser = PathBuf::from(ini.get("browser", [r"C:\Program Files\Mozilla Firefox\firefox.exe", r"C:\Program Files (x86)\Mozilla Firefox\firefox.exe", r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe", r"C:\Program Files\Google\Chrome\Application\chrome.exe"].into_iter().find(|p| Path::new(p).exists()).unwrap_or("")));
    if !browser.is_file() { fail(&format!("No Firefox, Edge or Chrome found: set browser= in {}", ini.path.display())); }
    // the GPU: only the configured one (or Windows' choice with gpu=auto)
    let sel = ini.get("gpu", "auto");
    let card = if sel.eq_ignore_ascii_case("auto") { None } else {
        Some(pick(&cards, sel).unwrap_or_else(|| fail(&format!("The graphics card \"{sel}\" in GodEye.ini was not found. GodEye only runs on the card you chose.\n\nAdapters on this PC:\n{}", cards.iter().map(|g| format!("  {}", gpu_line(g))).collect::<Vec<_>>().join("\n")))))
    };

    // a second GodEye.exe while one runs: just another window on the running one
    let first = unsafe { let m = CreateMutexW(None, true, w!("Local\\GodEyeLauncher")); m.is_ok() && GetLastError() != ERROR_ALREADY_EXISTS };
    let near = |p: &str| if p.is_empty() { PathBuf::new() } else { ini.path.parent().unwrap_or(Path::new("")).join(p) };   // from GodEye.ini's folder
    let backend = near(ini.get("backend", ""));
    // the game server too, when game_server= names it and it is not running: minimised, in a window of its own, and it
    // stays on when GodEye closes (people may be playing)
    let game = near(ini.get("game_server", ""));
    if first && game.is_file() {
        let port = crate::config::Config::load(&backend.join("godeye.json")).map_or(4500, |c| c.admin.port);
        if !port_open(port) {
            let mut c = Command::new("cmd");
            c.raw_arg(format!("/c start \"GTA Local Online server\" /min /d \"{}\" \"{}\" {}", game.parent().unwrap_or(Path::new(".")).display(), game.display(), ini.get("game_server_args", "server.toml")));
            let _ = quiet(&mut c).spawn();
        }
    }
    if first && !port_open(port) {   // the server, unless one already runs
        let cfg = backend.join("godeye.json");
        if !cfg.is_file() { fail(&format!("backend= in {} does not point at godeye\\backend (no godeye.json there)", ini.path.display())); }
        let (tx, rx) = std::sync::mpsc::channel();
        std::thread::spawn(move || { let e = crate::serve(&cfg).err().unwrap_or_default(); let _ = tx.send(e); });
        let t = Instant::now();
        while !port_open(port) {
            if let Ok(e) = rx.try_recv() { fail(&format!("GodEye's server could not start:\n{e}")); }
            if t.elapsed() > Duration::from_secs(20) { fail("GodEye's server did not start (see its log, godeye.log)."); }
            std::thread::sleep(Duration::from_millis(50));
        }
    }
    let tunnel = ini.get("cloudflared", "");
    if first && !tunnel.is_empty() {   // the public address, while GodEye is open
        let token = first_line(Path::new(ini.get("tunnel_token_file", "")));
        if !Path::new(tunnel).is_file() || token.is_empty() { fail("cloudflared= or tunnel_token_file= in GodEye.ini is wrong."); }
        // the token stays off the command line
        match quiet(Command::new(tunnel).args(["tunnel", "--no-autoupdate", "run"]).env("TUNNEL_TOKEN", token)).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).spawn() {
            Ok(p) => jobs::tie(p.id()),
            Err(e) => fail(&format!("Could not start cloudflared: {e}")),
        }
    }
    // the camera client (a second GTA) opens and closes with GodEye when camera=on
    let camera = |op: &str| quiet(Command::new(ini.get("python", "pythonw.exe")).arg(backend.join("../camera/camera_client.py")).arg(op)).spawn().ok();
    let with_camera = first && ini.get("camera", "off").eq_ignore_ascii_case("on") && camera("start").is_some();

    let firefox = browser.file_name().map_or(false, |f| f.eq_ignore_ascii_case("firefox.exe"));
    let profile = app_data().join(if firefox { "window-firefox" } else { "window" });
    let mut cmd = Command::new(&browser);
    if firefox {
        prepare_firefox(&profile);
        cmd.arg("-profile").arg(&profile).args(["-new-window", &url, "-width", "1500", "-height", "920"]);
    } else {
        let _ = std::fs::create_dir_all(&profile);
        cmd.arg(format!("--app={url}")).raw_arg(format!("--user-data-dir=\"{}\"", profile.display())).args(["--no-first-run", "--no-default-browser-check", "--window-size=1500,920"]);
        if let Some(g) = card { cmd.args(["--use-angle=d3d11", &format!("--use-adapter-luid={},{}", g.high, g.low)]); }
    }
    let mut win = match cmd.spawn() { Ok(p) => p, Err(e) => fail(&format!("Could not open the GodEye window with {}: {e}", browser.display())) };
    if !first { return; }
    // GodEye goes off only after 2 s with neither a process of the window's job nor a "GodEye" window of the browser (for
    // Firefox: nothing running on GodEye's profile): the browser may hand the window to a new process of its own
    let job = Followed::new(&win);
    let _ = win.wait();
    let mut gone = 0;
    while gone < 4 {
        gone = if job.running() || if firefox { profile_in_use(&profile) } else { window_open(&browser) } { 0 } else { gone + 1 };
        std::thread::sleep(Duration::from_millis(500));
    }
    if with_camera {   // close the camera GTA first (Steam started it, not us)
        if let Some(mut p) = camera("stop") { let t = Instant::now(); while t.elapsed() < Duration::from_secs(20) && matches!(p.try_wait(), Ok(None)) { std::thread::sleep(Duration::from_millis(100)); } }
    }
    std::process::exit(0)   // the job object ends the tunnel, mediamtx and ffmpeg with us
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn the_settings_file() {
        let i = Ini::parse("x".into(), b"\xef\xbb\xbf; a comment\n[other]\nport=1\n[GodEye]\r\nPort = 9999\r\nbackend=C:\\a b\\c\r\nbrowser=\r\nport=2\r\n");
        assert_eq!((i.get("port", "0"), i.get("backend", ""), i.get("browser", "def"), i.get("none", "d")), ("9999", "C:\\a b\\c", "def", "d"));
    }
    #[test]
    fn the_chosen_card() {
        let g = |index, name: &str, gb, low| Gpu { index, name: name.into(), gb, high: 0, low };
        let l = [g(0, "NVIDIA GeForce RTX 5060 Ti", 16, 11), g(1, "NVIDIA GeForce RTX 5060 Ti", 8, 22)];
        for (s, want) in [("RTX 5060 Ti 8GB", Some(1)), ("rtx 5060 ti 16gb", Some(0)), ("index:1", Some(1)), ("luid:0,22", Some(1)), ("RTX 4090", None), ("index:7", None)] { assert_eq!(pick(&l, s).map(|g| g.index), want, "{s}"); }
    }
}
