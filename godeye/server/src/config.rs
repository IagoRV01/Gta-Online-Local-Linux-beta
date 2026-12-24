//! godeye.json (and settings.json, what the ADMIN changes on the control panel).
use crate::{auth::Role, game, util::write_whole};
use serde::Deserialize;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};

#[derive(Clone, Deserialize)]
pub struct Http { pub bind: String, pub port: u16 }
#[derive(Clone, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct AdminCfg { pub host: String, pub port: u16, pub secret_file: String }
#[derive(Clone, Deserialize)]
pub struct Stream { pub path: String, pub name: String, pub window: String }
#[derive(Clone, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct VideoCfg { pub enabled: bool, pub mediamtx: String, pub mediamtx_config: String, pub ffmpeg: String, pub gpu: String, pub streams: Vec<Stream>, pub fps: u32, pub bitrate: String, pub whep: String, pub hls: String }
#[derive(Clone, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Config {
    pub http: Http,
    pub admin: AdminCfg,
    pub map_file: String,
    pub map3d_dir: String,
    pub models_dir: String,
    pub sat_dir: String,           // the 2D satellite tiles (tools/godeye-sat), made like the 3D map from the game files
    pub front_dir: String,
    pub log_file: String,
    pub users_file: String,
    pub settings_file: String,
    pub server_log_file: String,   // the game server's log, shown on the control panel
    pub registration: String,      // the first value of the sign-up setting: open | closed
    pub public_map3d: String,      // the 3D map on the public address: login | open
    pub video: VideoCfg,
    pub game: game::GameConfig,
    pub allow_networks: Vec<String>,
    pub game_server: String,       // the game server, for friends who come in over the internet (link/)
    pub internet_dir: String,      // this PC's key and the invite's secret: never share it
    pub python: String,            // for the camera client's script
    pub godeye_exe: String,        // what "Start with Windows" opens ("" = this exe)
    pub server_bat: String,        // what "Start with Windows" starts first
    #[serde(skip)]
    pub base: PathBuf,
}
fn defaults() -> Value {
    json!({
        "http": {"bind": "0.0.0.0", "port": 9999},
        "admin": {"host": "127.0.0.1", "port": 4500, "secretFile": "D:/GTALocalOnline/data/admin.secret"},
        "mapFile": "../data/map.json", "map3dDir": "../data/map3d", "modelsDir": "../data/models", "satDir": "../data/sat", "frontDir": "../frontend",
        "logFile": "D:/GTALocalOnline/logs/godeye.log", "usersFile": "users.json", "settingsFile": "settings.json", "serverLogFile": "D:/GTALocalOnline/logs/game-server.log",
        "registration": "open", "publicMap3d": "login",
        "video": {"enabled": false, "mediamtx": "", "mediamtxConfig": "../video/mediamtx.yml", "ffmpeg": "", "gpu": "auto", "streams": [{"path": "cam1", "name": "Camera 1", "window": "^Grand Theft Auto V$"}],
            "fps": 30, "bitrate": "4M", "whep": "http://127.0.0.1:8889", "hls": "http://127.0.0.1:8888"},
        "game": game::defaults(),
        "allowNetworks": ["127.0.0.0/8", "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"],
        "gameServer": "127.0.0.1:4499", "internetDir": "internet",
        "serverBat": "../../build/server-run/start-server.bat", "python": "python", "godeyeExe": ""
    })
}
/// objects merge key by key, anything else replaces
fn merge(into: &mut Value, from: Value) {
    match (into, from) {
        (Value::Object(a), Value::Object(b)) => for (k, v) in b { match a.get_mut(&k) { Some(x) => merge(x, v), None => { a.insert(k, v); } } },
        (a, b) => *a = b,
    }
}
impl Config {
    pub fn load(path: &Path) -> Result<Config, String> {
        let mut v = defaults();
        match std::fs::read_to_string(path) {
            Ok(t) => merge(&mut v, serde_json::from_str(t.trim_start_matches('\u{feff}')).map_err(|e| format!("{}: {e}", path.display()))?),
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => {}
            Err(e) => return Err(format!("{}: {e}", path.display())),
        }
        let mut c: Config = serde_json::from_value(v).map_err(|e| format!("{}: {e}", path.display()))?;
        c.base = std::path::absolute(path).unwrap_or_else(|_| path.into()).parent().map(Path::to_path_buf).unwrap_or_default();
        Ok(c)
    }
    /// a path of the settings file, seen from its folder
    pub fn rel(&self, p: &str) -> PathBuf { let j = self.base.join(p); std::path::absolute(&j).unwrap_or(j) }
}

#[derive(Clone)]
pub struct Settings { file: PathBuf, pub open: bool, pub signup_roles: Vec<Role>, pub public_map3d_open: bool, pub internet: bool, pub motd: String }
impl Settings {
    pub fn load(file: PathBuf, c: &Config) -> Settings {
        let mut s = Settings { file, open: c.registration == "open", signup_roles: vec![Role::HACKER, Role::DISPATCH, Role::OPERATOR], public_map3d_open: c.public_map3d == "open", internet: false, motd: String::new() };
        if let Some(v) = std::fs::read_to_string(&s.file).ok().and_then(|t| serde_json::from_str::<Value>(&t).ok()) { s.patch(&v); }
        s
    }
    fn patch(&mut self, v: &Value) {
        match v["registration"].as_str() { Some("open") => self.open = true, Some("closed") => self.open = false, _ => {} }
        match v["publicMap3d"].as_str() { Some("open") => self.public_map3d_open = true, Some("login") => self.public_map3d_open = false, _ => {} }
        if let Some(t) = v["motd"].as_str() { self.motd = crate::actions::clean_text(t).chars().take(160).collect(); }
        if let Some(on) = v["internet"].as_bool() { self.internet = on; }
        if let Some(a) = v["signupRoles"].as_array() {
            self.signup_roles.clear();
            for r in a.iter().filter_map(|r| r.as_str().and_then(Role::parse)) { if r != Role::ADMIN && !self.signup_roles.contains(&r) { self.signup_roles.push(r); } }
        }
    }
    pub fn update(&mut self, v: &Value) -> Value { self.patch(v); let j = self.json(); let _ = write_whole(&self.file, &(serde_json::to_string_pretty(&j).unwrap_or_default() + "\n")); j }
    pub fn json(&self) -> Value { json!({"registration": if self.open { "open" } else { "closed" }, "signupRoles": self.signup_roles, "internet": self.internet, "motd": self.motd, "publicMap3d": if self.public_map3d_open { "open" } else { "login" }}) }
}

/// private networks only: "192.168.0.0/16"
pub struct Nets(Vec<(u32, u32)>);
impl Nets {
    pub fn new(list: &[String]) -> Nets {
        Nets(list.iter().filter_map(|n| {
            let (a, bits) = n.split_once('/').unwrap_or((n, "32"));
            let (a, bits): (std::net::Ipv4Addr, u32) = (a.parse().ok()?, bits.parse().ok().filter(|b| *b <= 32)?);
            let mask = if bits == 0 { 0 } else { u32::MAX << (32 - bits) };
            Some((u32::from(a) & mask, mask))
        }).collect())
    }
    pub fn allows(&self, ip: std::net::IpAddr) -> bool {
        match ip.to_canonical() { std::net::IpAddr::V4(v) => self.0.iter().any(|(b, m)| u32::from(v) & m == *b), std::net::IpAddr::V6(v) => v.is_loopback() }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn networks() {
        let n = Nets::new(&["127.0.0.0/8".into(), "192.168.0.0/16".into(), "nonsense".into()]);
        for (a, ok) in [("127.0.0.1", true), ("192.168.1.20", true), ("::1", true), ("::ffff:192.168.1.2", true), ("8.8.8.8", false), ("10.0.0.1", false), ("2001:db8::1", false)] { assert_eq!(n.allows(a.parse().unwrap()), ok, "{a}"); }
    }
    #[test]
    fn the_example_config_loads_and_merges() {
        let c = Config::load(Path::new("../backend/godeye.example.json")).unwrap();
        assert_eq!((c.http.port, c.video.fps, c.game.daily["drone"], c.game.prices["traffic"]), (9999, 30, 5, 50.0));
        assert!(c.rel("../data/map.json").ends_with("godeye/data/map.json") && !c.rel("../data/map.json").to_string_lossy().contains(".."));
    }
    #[test]
    fn settings_ignore_nonsense() {
        let c = Config::load(Path::new("no-such-file.json")).unwrap();
        let f = std::env::temp_dir().join(format!("godeye-settings-{}.json", crate::util::random_hex(6)));
        let mut s = Settings::load(f.clone(), &c);
        s.update(&json!({"registration": "maybe", "signupRoles": ["ADMIN", "HACKER", "HACKER", 4], "publicMap3d": "open"}));
        let s = Settings::load(f.clone(), &c);
        assert_eq!(s.json(), json!({"registration": "open", "signupRoles": ["HACKER"], "internet": false, "motd": "", "publicMap3d": "open"}));
        let _ = std::fs::remove_file(f);
    }
}
