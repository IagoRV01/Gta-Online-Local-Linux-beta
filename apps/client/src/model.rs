//! What the launcher remembers: the servers, who plays on each, and a few settings (launcher.json).
use glo_ui::write_whole;
use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::path::{Path, PathBuf};

/// one character on one server: the account's name there and the game's folder with its key and its last save
#[derive(Clone, Serialize, Deserialize, PartialEq, Debug)]
pub struct Char { pub name: String, pub cache: String }
#[derive(Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct Server {
    pub label: String,       // "" = the server's own name
    pub code: String,        // an invite, or "" for a server of this network
    pub address: String,     // "192.168.1.10:4499"
    pub known: String,       // its own name, as it last said it
    pub tint: f32,
    pub star: bool,
    pub played: i64,         // when it was last played (unix s)
    pub chars: Vec<Char>,
    pub at: usize,           // the chosen one
}
impl Server {
    pub fn invite(&self) -> bool { !self.code.is_empty() }
    /// short and stable: the host's key, or the address
    pub fn id(&self) -> String { if self.invite() { self.code.parse::<gta_link::code::Invite>().map(|i| i.id()).unwrap_or_default() } else { slug(&self.address) } }
    pub fn name(&self) -> String {
        for n in [&self.label, &self.known] { if !n.is_empty() { return n.clone(); } }
        if self.invite() { glo_ui::t("A friend's server", "Servidor de un amigo").into() } else { self.address.clone() }
    }
    pub fn char(&self) -> Option<&Char> { self.chars.get(self.at).or(self.chars.first()) }
    /// a folder for a new character of this server that no other one uses
    pub fn new_cache(&self, name: &str) -> String {
        let base = if self.invite() { format!("cache-{}", self.id()) } else { format!("cache-lan-{}", self.id()) };
        if self.chars.iter().all(|c| c.cache != base) { base } else { format!("{base}-{}", slug(name)) }
    }
}
pub fn slug(s: &str) -> String { let t: String = s.chars().map(|c| if c.is_ascii_alphanumeric() { c.to_ascii_lowercase() } else { '-' }).collect(); t.trim_matches('-').to_string() }
/// as the game server wants it: 2..24 of A-Z a-z 0-9 _ . - and spaces
pub fn name_ok(n: &str) -> bool { (2..=24).contains(&n.len()) && n.trim() == n && n.bytes().all(|c| c.is_ascii_alphanumeric() || b"_.- ".contains(&c)) }

#[derive(Clone, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct Saved { pub servers: Vec<Server>, pub selected: usize, pub player: String, pub game_dir: String, pub lang: String, pub imported: bool }
impl Saved {
    pub fn file(dir: &Path) -> PathBuf { dir.join("launcher.json") }
    pub fn load(dir: &Path) -> Saved {
        let mut s: Saved = std::fs::read(Saved::file(dir)).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        if s.selected >= s.servers.len() { s.selected = 0; }
        s
    }
    pub fn save(&self, dir: &Path) { let _ = std::fs::create_dir_all(dir); let _ = write_whole(&Saved::file(dir), serde_json::to_string_pretty(self).unwrap_or_default().as_bytes()); }
}

/// what the game last saved of a character (its cache folder), for the cards
#[derive(Clone, Default, Debug)]
pub struct Sheet { pub name: String, pub female: bool, pub wallet: i64, pub bank: i64, pub rp: i64, pub seconds: u64, pub cars: usize, pub homes: usize, pub place: String, pub saved: i64, pub portrait: Option<(PathBuf, u64)>, pub skin: f32, pub hair: u32 }
impl Sheet {
    pub fn read(dir: &Path) -> Option<Sheet> {
        let f = dir.join("character.json");
        let v: Value = serde_json::from_slice(&std::fs::read(&f).ok()?).ok()?;
        let n = |v: &Value| v.as_f64().unwrap_or(0.0) as i64;
        let mods = v["mods"]["gorionline"].as_str().unwrap_or("");
        let of = |k: &str| mods.lines().find_map(|l| l.strip_prefix(k).and_then(|l| l.strip_prefix('='))).unwrap_or("");
        let count = |k: &str| mods.lines().filter(|l| l.starts_with(k)).count();   // "prop=...", "veh=...": one line each
        let minutes: u64 = of("playmin").parse().unwrap_or(0);
        let stamp = |p: &Path| std::fs::metadata(p).and_then(|m| m.modified()).ok().and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map_or(0, |d| d.as_secs());
        let pic = dir.join("portrait.bmp");
        Some(Sheet {
            name: v["name"].as_str().unwrap_or("").into(), female: v["model"] == "mp_f_freemode_01", wallet: n(&v["state"]["money"]), bank: n(&v["state"]["bank"]), rp: of("rp").parse().unwrap_or(0),
            seconds: if minutes > 0 { minutes * 60 } else { n(&v["state"]["playSeconds"]).max(0) as u64 }, cars: count("veh="), homes: count("prop="),
            place: of("spawn").to_string(), saved: stamp(&f) as i64, portrait: pic.is_file().then(|| (pic.clone(), stamp(&pic))),
            skin: v["headBlend"]["skinMix"].as_f64().unwrap_or(0.5) as f32, hair: n(&v["hair"]["color"]) as u32,
        })
    }
    pub fn rank(&self) -> i64 { (1..=8000).find(|l| rp_for(l + 1) > self.rp).unwrap_or(8000) }
    /// how far into the rank, 0..1
    pub fn progress(&self) -> f32 { let l = self.rank(); let (a, b) = (rp_for(l), rp_for(l + 1)); ((self.rp - a) as f32 / (b - a).max(1) as f32).clamp(0.0, 1.0) }
}
const RP: [i64; 100] = [0,0,800,2100,3800,6100,9500,12500,16000,19800,24000,28500,33400,38700,44200,50200,56400,63000,69900,77100,84700,92500,100700,109200,118000,127100,136500,146200,156200,166500,177100,188000,199200,210700,222400,234500,246800,259400,272300,285500,299000,312700,326800,341000,355600,370500,385600,401000,416600,432600,448800,465200,482000,499000,516300,533800,551600,569600,588000,606500,625400,644500,683400,683400,703300,723400,743800,764500,785400,806500,827900,849600,871500,893600,916000,938700,961600,984700,1008100,1031800,1055700,1079800,1104200,1128800,1153700,1178800,1204200,1229800,1255600,1281700,1308100,1334600,1361400,1388500,1415800,1443300,1471100,1499100,1527300,1555800];
/// the mod's own table (startup.cpp)
pub fn rp_for(l: i64) -> i64 { if l <= 1 { 0 } else if l <= 99 { RP[l as usize] } else { let n = l - 99; 1555800 + n * 28500 + n * (n + 1) / 2 * 50 } }

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn ranks_and_folders() {
        let r = |rp| Sheet { rp, ..Default::default() }.rank();
        assert_eq!((r(0), r(799), r(800), r(74990), r(1555800), r(1555800 + 28550)), (1, 1, 2, 18, 99, 100));
        let mut s = Server { address: "192.168.1.10:4499".into(), ..Default::default() };
        assert_eq!(s.new_cache("Alex"), "cache-lan-192-168-1-10-4499");
        s.chars.push(Char { name: "Alex".into(), cache: s.new_cache("Alex") });
        assert_eq!(s.new_cache("El Otro"), "cache-lan-192-168-1-10-4499-el-otro");
        assert!(name_ok("Alex RV") && !name_ok("x") && !name_ok("a\"b") && !name_ok(" ab"));
    }
}
