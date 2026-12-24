//! Where the server lives on this PC (host.json), and laying it out the first time from what the app carries inside.
use glo_ui::{set_toml, write_whole};
use serde::{Deserialize, Serialize};
use std::{collections::BTreeMap, io::Read, path::{Path, PathBuf}};

/// tunnel_*: the owner's own Cloudflare tunnel to GodEye's page, if there is one (docs/apps.md).
/// empty paths = the app's own server, in its own folder; filled in = a server that was already on this PC
#[derive(Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct Conf { pub lang: String, pub ready: bool, pub start_on_open: bool, pub view3d: bool, pub minigames: bool, pub server_exe: String, pub server_toml: String, pub godeye_json: String, pub backups: String, pub tunnel_exe: String, pub tunnel_token_file: String }
#[derive(Clone)]
pub struct Paths { pub root: PathBuf, pub exe: PathBuf, pub toml: PathBuf, pub godeye: PathBuf, pub backups: PathBuf, pub own: bool }
impl Conf {
    pub fn load(root: &Path) -> Conf { std::fs::read(root.join("host.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or(Conf { start_on_open: true, ..Default::default() }) }
    pub fn save(&self, root: &Path) { let _ = std::fs::create_dir_all(root); let _ = write_whole(&root.join("host.json"), serde_json::to_string_pretty(self).unwrap_or_default().as_bytes()); }
    pub fn paths(&self, root: &Path) -> Paths {
        let or = |s: &str, d: &str| if s.is_empty() { root.join(d) } else { root.join(s) };
        Paths { root: root.into(), exe: or(&self.server_exe, "server/LocalOnlineServer.exe"), toml: or(&self.server_toml, "server/server.toml"), godeye: or(&self.godeye_json, "godeye/godeye.json"), backups: or(&self.backups, "backups"), own: self.server_exe.is_empty() }
    }
}
fn pack() -> Vec<(String, Vec<u8>)> {
    let (mut b, mut v, mut i) = (vec![], vec![], 0);
    let _ = flate2::read::DeflateDecoder::new(&include_bytes!(concat!(env!("OUT_DIR"), "/host.pack"))[..]).read_to_end(&mut b);
    let mut take = |n: usize| { let s = b.get(i..i + n); i += n; s };
    while let Some(n) = take(4) {
        let Some(name) = take(u32::from_le_bytes(n.try_into().unwrap()) as usize) else { break };
        let name = String::from_utf8_lossy(name).into_owned();
        let Some(d) = take(4).map(|n| u32::from_le_bytes(n.try_into().unwrap()) as usize).and_then(&mut take) else { break };
        v.push((name, d.to_vec()));
    }
    v
}
/// everything in its place; a newer app renews the server and the page, never the settings or the data
pub fn lay_out(p: &Paths) -> Result<(), String> {
    for (name, data) in pack() {
        if name.starts_with("server/") && !p.own { continue; }
        let f = p.root.join(&name);
        if name.ends_with(".toml") && f.exists() { continue; }
        if std::fs::metadata(&f).map_or(false, |m| m.len() == data.len() as u64) && std::fs::read(&f).map_or(false, |b| b == data) { continue; }
        if let Some(d) = f.parent() { std::fs::create_dir_all(d).map_err(|e| format!("{}: {e}", d.display()))?; }
        // a server that is running keeps its file: it is renewed the next time
        if let Err(e) = write_whole(&f, &data) { if !f.exists() { return Err(format!("{}: {e}", f.display())); } }
    }
    if !p.godeye.exists() {
        let j = serde_json::json!({"http": {"bind": "0.0.0.0", "port": 9999}, "admin": {"host": "127.0.0.1", "port": 4500, "secretFile": "../server/data/admin.secret"}, "gameServer": "127.0.0.1:4499",
            "frontDir": "frontend", "mapFile": "map/map.json", "map3dDir": "map/map3d", "modelsDir": "map/models", "satDir": "map/sat", "logFile": "../logs/godeye.log", "serverLogFile": "../server/logs/game-server.log",
            "registration": "open", "publicMap3d": "login"});
        std::fs::create_dir_all(p.godeye.parent().unwrap_or(Path::new("."))).map_err(|e| e.to_string())?;
        write_whole(&p.godeye, serde_json::to_string_pretty(&j).unwrap_or_default().as_bytes()).map_err(|e| e.to_string())?;
    }
    Ok(())
}
/// what the settings page shows and changes of server.toml
#[derive(Clone, PartialEq, Default, Debug)]
pub struct Rules { pub name: String, pub max: i64, pub pvp: bool, pub open: bool, pub weather: bool }
impl Rules {
    pub fn read(toml: &Path) -> Rules {
        let t = std::fs::read_to_string(toml).unwrap_or_default();
        let (mut sec, mut m) = (String::new(), BTreeMap::new());
        for l in t.lines().map(str::trim) {
            if let Some(s) = l.strip_prefix('[') { sec = s.split(']').next().unwrap_or("").to_string(); }
            else if let Some((k, v)) = l.split_once('=').filter(|_| !l.starts_with('#')) {
                let v = v.trim();
                let v = if let Some(q) = v.strip_prefix('"') { q.split('"').next().unwrap_or("") } else { v.split('#').next().unwrap_or("").trim() };
                m.insert(format!("{sec}.{}", k.trim()), v.to_string());
            }
        }
        let on = |k: &str, d: bool| m.get(k).map_or(d, |v| v == "true");
        Rules { name: m.get("server.name").cloned().unwrap_or_default(), max: m.get("network.max_players").and_then(|v| v.parse().ok()).unwrap_or(8), pvp: on("combat.pvp", true), open: on("accounts.allow_registration", true), weather: on("world.weather_automatic", true) }
    }
    pub fn write(&self, toml: &Path) -> std::io::Result<()> {
        let t = std::fs::read_to_string(toml).unwrap_or_default();
        let name: String = self.name.chars().filter(|c| !c.is_control() && !matches!(c, '"' | '\\')).take(40).collect();
        let w = BTreeMap::from([(("server", "name"), format!("\"{name}\"")), (("network", "max_players"), self.max.to_string()), (("combat", "pvp"), self.pvp.to_string()), (("accounts", "allow_registration"), self.open.to_string()), (("world", "weather_automatic"), self.weather.to_string())]);
        write_whole(toml, set_toml(&t, &w).as_bytes())
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn rules_round_trip() {
        let d = std::env::temp_dir().join("glo-rules.toml");
        std::fs::write(&d, "[server]\nname = \"A # b\"  # hey\n[network]\nmax_players = 8 # n\n[combat]\npvp = true # x\n").unwrap();
        let mut r = Rules::read(&d);
        assert_eq!((r.name.as_str(), r.max, r.pvp, r.open), ("A # b", 8, true, true));
        r.pvp = false; r.max = 16; r.name = "Ne\"w".into();
        r.write(&d).unwrap();
        r.name = "New".into();
        assert_eq!(Rules::read(&d), r);
        let _ = std::fs::remove_file(d);
    }
}
