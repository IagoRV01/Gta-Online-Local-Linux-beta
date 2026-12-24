//! GTA V on this PC: where it is, whether the mod and Script Hook V are in, putting them in, and starting it.
use crate::model::{Saved, Server};
use glo_ui::{hash, set_toml, t, write_whole};
use std::{collections::BTreeMap, io::Read, path::{Path, PathBuf}, sync::OnceLock};

pub struct Item { pub name: String, pub data: Vec<u8> }
/// the mod, as this launcher carries it
pub fn pack() -> &'static [Item] {
    static P: OnceLock<Vec<Item>> = OnceLock::new();
    P.get_or_init(|| {
        let mut b = vec![];
        let _ = flate2::read::DeflateDecoder::new(&include_bytes!(concat!(env!("OUT_DIR"), "/mod.pack"))[..]).read_to_end(&mut b);
        let (mut v, mut i) = (vec![], 0);
        let mut take = |n: usize| { let s = b.get(i..i + n); i += n; s };
        while let Some(n) = take(4) {
            let n = u32::from_le_bytes(n.try_into().unwrap()) as usize;
            let Some(name) = take(n) else { break };
            let name = String::from_utf8_lossy(name).into_owned();
            let Some(n) = take(4) else { break };
            let Some(d) = take(u32::from_le_bytes(n.try_into().unwrap()) as usize) else { break };
            v.push(Item { name, data: d.to_vec() });
        }
        v
    })
}
#[derive(Clone, Copy, PartialEq, Debug, Default)]
pub enum Mod { #[default] Missing, Old, Ready }
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Store { Steam, Epic, Rockstar }
#[derive(Clone, Default, Debug)]
pub struct Check { pub dir: Option<PathBuf>, pub found: bool, pub enhanced: bool, pub hook: bool, pub loader: bool, pub off: bool, pub state: Mod, pub running: bool, pub store: Option<Store> }
impl Check {
    pub fn of(dir: &Path) -> Check {
        let has = |f: &str| dir.join(f).is_file();
        let found = has("GTA5.exe");
        let same = |i: &Item| std::fs::metadata(dir.join(&i.name)).map_or(false, |m| m.len() == i.data.len() as u64) && std::fs::read(dir.join(&i.name)).map_or(false, |b| b == i.data);
        let mine: Vec<&Item> = pack().iter().filter(|i| !settings_file(&i.name)).collect();
        let state = if !mine.iter().any(|i| has(&i.name)) { Mod::Missing } else if mine.iter().all(|i| same(i)) { Mod::Ready } else { Mod::Old };
        let p = dir.to_string_lossy().to_lowercase().replace('\\', "/");
        let store = Some(if p.contains("steamapps") { Store::Steam } else if dir.join(".egstore").is_dir() { Store::Epic } else { Store::Rockstar });
        Check { dir: Some(dir.into()), found, enhanced: !found && has("GTA5_Enhanced.exe"), hook: has("ScriptHookV.dll"), loader: has("dinput8.dll"), off: has(OFF), state, running: false, store }
    }
}
const OFF: &str = "dinput8.dll.off";   // the mods' loader, put aside to play the game as it came
fn settings_file(n: &str) -> bool { n.ends_with(".toml") || n.ends_with(".txt") || n.ends_with(".ini") }

/// every place GTA V may be in: Steam's libraries, Epic's and Rockstar's records
pub fn find() -> Option<PathBuf> {
    let mut v: Vec<PathBuf> = vec![];
    let mut steam: Vec<PathBuf> = vec![];
    #[cfg(windows)]
    {
        use windows_sys::Win32::System::Registry::*;
        if let Some(p) = registry(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath") { steam.push(p.into()); }
        for k in ["SOFTWARE\\WOW6432Node\\Rockstar Games\\Grand Theft Auto V", "SOFTWARE\\Rockstar Games\\Grand Theft Auto V"] { if let Some(p) = registry(HKEY_LOCAL_MACHINE, k, "InstallFolder") { v.push(p.into()); } }
        for e in std::fs::read_dir("C:\\ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests").into_iter().flatten().flatten() {
            if let Some(j) = std::fs::read(e.path()).ok().and_then(|b| serde_json::from_slice::<serde_json::Value>(&b).ok()) { if j["DisplayName"].as_str().map_or(false, |n| n.starts_with("Grand Theft Auto V")) { if let Some(d) = j["InstallLocation"].as_str() { v.push(d.into()); } } }
        }
        for d in ["C:\\Program Files\\Rockstar Games\\Grand Theft Auto V", "C:\\Program Files\\Epic Games\\GTAV"] { v.push(d.into()); }
    }
    #[cfg(not(windows))]
    if let Some(h) = std::env::var_os("HOME") { for d in [".local/share/Steam", ".steam/steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam"] { steam.push(Path::new(&h).join(d)); } }
    for s in steam {
        let t = std::fs::read_to_string(s.join("steamapps/libraryfolders.vdf")).unwrap_or_default();
        let mut libs = vec![s];
        libs.extend(t.lines().filter_map(|l| l.trim().strip_prefix("\"path\"")).map(|p| PathBuf::from(p.trim().trim_matches('"').replace("\\\\", "\\"))));
        v.extend(libs.iter().map(|l| l.join("steamapps/common/Grand Theft Auto V")));
    }
    v.into_iter().find(|d| d.join("GTA5.exe").is_file())
}
#[cfg(windows)]
fn registry(root: windows_sys::Win32::System::Registry::HKEY, key: &str, value: &str) -> Option<String> {
    use windows_sys::Win32::System::Registry::*;
    let w = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<u16>>();
    let (mut b, mut n) = ([0u16; 1024], 2048u32);
    let r = unsafe { RegGetValueW(root, w(key).as_ptr(), w(value).as_ptr(), RRF_RT_REG_SZ, std::ptr::null_mut(), b.as_mut_ptr().cast(), &mut n) };
    (r == 0).then(|| String::from_utf16_lossy(&b[..(n as usize / 2).saturating_sub(1)])).filter(|s| !s.is_empty())
}
pub fn running() -> bool {
    use sysinfo::*;
    let mut s = System::new();
    s.refresh_processes_specifics(ProcessesToUpdate::All, true, ProcessRefreshKind::new());
    let on = s.processes().values().any(|p| p.name().eq_ignore_ascii_case("GTA5.exe"));
    on
}

/// puts the mod in; files it replaces are kept in LocalOnline\backups\before-launcher
pub fn install(dir: &Path) -> Result<usize, String> {
    if pack().is_empty() { return Err(t("This launcher was built without the mod's files.", "Este lanzador se compiló sin los archivos del mod.").into()); }
    if running() { return Err(t("Close GTA V first.", "Cierra GTA V primero.").into()); }
    let keep = dir.join("LocalOnline/backups/before-launcher");
    let mut n = 0;
    for i in pack() {
        let p = dir.join(&i.name);
        if let Ok(old) = std::fs::read(&p) {
            if old == i.data || settings_file(&i.name) { continue; }   // the player's settings are never touched
            let b = keep.join(format!("{}.{:08x}", i.name.replace('/', "_"), hash(&String::from_utf8_lossy(&old[..old.len().min(1 << 16)])) as u32));
            let _ = std::fs::create_dir_all(&keep);
            if !b.exists() { let _ = std::fs::copy(&p, b); }
        }
        if let Some(d) = p.parent() { std::fs::create_dir_all(d).map_err(|e| format!("{}: {e}", d.display()))?; }
        write_whole(&p, &i.data).map_err(|e| format!("{}: {e}", p.display()))?;
        n += 1;
    }
    Ok(n)
}
/// the mods' loader in or out; the mods' own files stay where they are
pub fn mods(dir: &Path, on: bool) -> Result<(), String> {
    let (a, b) = (dir.join("dinput8.dll"), dir.join(OFF));
    let (from, to) = if on { (b, a) } else { (a, b) };
    if !from.exists() { return Ok(()); }
    if running() { return Err(t("Close GTA V first.", "Cierra GTA V primero.").into()); }
    std::fs::rename(&from, &to).map_err(|e| format!("{}: {e}", from.display()))
}

/// tells the mod which server, which character and that it should go straight in, then starts the game
pub fn play(c: &Check, s: &Server, saved: &Saved, now: i64) -> Result<(), String> {
    let dir = c.dir.as_deref().ok_or("no game")?;
    let ch = s.char().ok_or("no character")?;
    let lo = dir.join("LocalOnline");
    prepare(&lo, s, &ch.name, &ch.cache, now)?;
    mods(dir, true)?;
    let args = dir.join("args.txt");   // the mods do not load with BattlEye on; the player's own arguments stay
    let old = std::fs::read_to_string(&args).unwrap_or_default();
    if !old.contains("-nobattleye") { let _ = std::fs::write(&args, format!("{}{}-nobattleye", old.trim_end(), if old.trim().is_empty() { "" } else { " " })); }
    let _ = saved;
    start(c)
}
pub fn prepare(lo: &Path, s: &Server, name: &str, cache: &str, now: i64) -> Result<(), String> {
    std::fs::create_dir_all(lo).map_err(|e| e.to_string())?;
    let put = |f: &str, t: String| write_whole(&lo.join(f), t.as_bytes()).map_err(|e| format!("{f}: {e}"));
    let file = std::fs::read_to_string(lo.join("client.toml")).ok().or_else(|| pack().iter().find(|i| i.name.ends_with("client.toml")).map(|i| String::from_utf8_lossy(&i.data).into_owned())).unwrap_or_default();
    let mut w = BTreeMap::from([(("player", "name"), format!("\"{name}\"")), (("server", "cache"), format!("\"{cache}\"")), (("server", "enabled"), "true".to_string())]);
    if !s.invite() { let (h, p) = split_address(&s.address).ok_or("address")?; w.insert(("server", "address"), format!("\"{h}\"")); w.insert(("server", "port"), p.to_string()); }
    put("client.toml", set_toml(&file, &w))?;
    if s.invite() { put("invite.txt", format!("{}\r\nuse=1\r\n", s.code))?; }
    else if let Ok(t) = std::fs::read_to_string(lo.join("invite.txt")) { put("invite.txt", format!("{}\r\nuse=0\r\n", t.lines().next().unwrap_or("")))?; }
    put("play.txt", format!("enter=1\r\nat={now}\r\n"))
}
pub fn split_address(a: &str) -> Option<(String, u16)> {
    let (h, p) = match a.trim().rsplit_once(':') { Some((h, p)) => (h, p.parse().ok()?), None => (a.trim(), 4499) };
    (!h.is_empty() && h.len() < 100 && h.bytes().all(|c| c.is_ascii_alphanumeric() || b".-".contains(&c))).then(|| (h.to_string(), p))
}
pub fn start(c: &Check) -> Result<(), String> {
    if std::env::var_os("GLO_HOME").is_some() { eprintln!("would start GTA V ({:?})", c.store); return Ok(()); }   // a test
    match c.store {
        Some(Store::Steam) => glo_ui::open("steam://rungameid/271590"),
        Some(Store::Epic) => glo_ui::open("com.epicgames.launcher://apps/9d2d0eb64d5c44529cece33fe2a46482?action=launch&silent=true"),
        _ => { let d = c.dir.as_deref().ok_or("no game")?; std::process::Command::new(d.join("PlayGTAV.exe")).current_dir(d).spawn().map_err(|e| format!("PlayGTAV.exe: {e}"))?; }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn the_settings_of_the_game() {
        let t = "# a\n[server]\naddress = \"1.2.3.4\"   # LAN\nport = 4499\n\n[player]\nname = \"Player\"\n";
        let w = BTreeMap::from([(("server", "address"), "\"5.6.7.8\"".to_string()), (("server", "cache"), "\"c\"".into()), (("player", "name"), "\"Alex\"".into()), (("new", "x"), "1".into())]);
        let r = set_toml(t, &w);
        assert_eq!(r.replace("\r\n", "\n"), "# a\n[server]\naddress = \"5.6.7.8\"\nport = 4499\ncache = \"c\"\n\n[player]\nname = \"Alex\"\n\n[new]\nx = 1\n");
        assert_eq!(set_toml(&r, &w), r);
        assert_eq!(split_address("192.168.1.10"), Some(("192.168.1.10".into(), 4499)));
        assert_eq!((split_address("a b"), split_address("h:99999"), split_address("pc.local:5")), (None, None, Some(("pc.local".into(), 5))));
    }
}
