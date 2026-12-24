//! Rectangles, colours, the two languages and small system helpers.
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering::Relaxed};

pub type Col = [f32; 4];

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Rect { pub x: f32, pub y: f32, pub w: f32, pub h: f32 }

impl Rect {
    pub const fn new(x: f32, y: f32, w: f32, h: f32) -> Self { Rect { x, y, w, h } }
    pub fn contains(&self, px: f32, py: f32) -> bool { px >= self.x && py >= self.y && px < self.x + self.w && py < self.y + self.h }
    pub fn inset(&self, d: f32) -> Rect { Rect::new(self.x + d, self.y + d, self.w - 2.0 * d, self.h - 2.0 * d) }
    pub fn grow(&self, d: f32) -> Rect { self.inset(-d) }
    pub fn right(&self) -> f32 { self.x + self.w }
    pub fn bottom(&self) -> f32 { self.y + self.h }
    pub fn cx(&self) -> f32 { self.x + self.w * 0.5 }
    pub fn cy(&self) -> f32 { self.y + self.h * 0.5 }
    pub fn dy(&self, d: f32) -> Rect { Rect::new(self.x, self.y + d, self.w, self.h) }
    /// takes `d` off that side and gives it back
    pub fn cut_top(&mut self, d: f32) -> Rect { let r = Rect::new(self.x, self.y, self.w, d); self.y += d; self.h -= d; r }
    pub fn cut_bottom(&mut self, d: f32) -> Rect { self.h -= d; Rect::new(self.x, self.y + self.h, self.w, d) }
    pub fn cut_left(&mut self, d: f32) -> Rect { let r = Rect::new(self.x, self.y, d, self.h); self.x += d; self.w -= d; r }
    pub fn cut_right(&mut self, d: f32) -> Rect { self.w -= d; Rect::new(self.x + self.w, self.y, d, self.h) }
    pub fn and(&self, o: &Rect) -> Rect {
        let (x, y) = (self.x.max(o.x), self.y.max(o.y));
        Rect::new(x, y, (self.right().min(o.right()) - x).max(0.0), (self.bottom().min(o.bottom()) - y).max(0.0))
    }
}

pub const fn rgb(hex: u32) -> Col { rgba(hex, 1.0) }
pub const fn rgba(hex: u32, a: f32) -> Col { [((hex >> 16) & 0xff) as f32 / 255.0, ((hex >> 8) & 0xff) as f32 / 255.0, (hex & 0xff) as f32 / 255.0, a] }
pub fn alpha(c: Col, a: f32) -> Col { [c[0], c[1], c[2], c[3] * a] }
pub fn mix(a: Col, b: Col, t: f32) -> Col { std::array::from_fn(|i| a[i] + (b[i] - a[i]) * t) }
/// the skyline's sky (`scene`'s tint) at an hour of the day
pub fn sky_at(h: f32) -> f32 {
    let f = |a: f32, b: f32| ((h - a) / (b - a)).clamp(0.0, 1.0);
    if h < 5.0 || h >= 21.5 { 20.0 } else if h < 6.5 { 20.0 + f(5.0, 6.5) * 0.999 } else if h < 9.0 { 10.0 + f(6.5, 9.0) } else if h < 17.0 { 11.0 } else if h < 19.8 { 11.0 - f(17.0, 19.8) } else { 20.999 - f(19.8, 21.5) * 0.999 }
}
pub const WHITE: Col = [1.0; 4];
pub const BLACK: Col = [0.0, 0.0, 0.0, 1.0];

// ---- English and Spanish, side by side in the code
static SPANISH: AtomicBool = AtomicBool::new(false);
pub fn set_spanish(on: bool) { SPANISH.store(on, Relaxed); }
pub fn spanish() -> bool { SPANISH.load(Relaxed) }
pub fn t(en: &'static str, es: &'static str) -> &'static str { if spanish() { es } else { en } }
pub fn system_is_spanish() -> bool {
    #[cfg(windows)]
    { (unsafe { windows_sys::Win32::Globalization::GetUserDefaultUILanguage() } & 0x3ff) == 0x0a }
    #[cfg(not(windows))]
    { ["LC_ALL", "LC_MESSAGES", "LANG"].iter().find_map(|k| std::env::var(k).ok().filter(|v| !v.is_empty())).map_or(false, |v| v.starts_with("es")) }
}

/// thousands apart: 1.234.567 or 1,234,567
pub fn thousands(n: i64) -> String {
    let d = n.unsigned_abs().to_string();
    let mut o = String::new();
    for (i, c) in d.chars().enumerate() { if i > 0 && (d.len() - i) % 3 == 0 { o.push(if spanish() { '.' } else { ',' }); } o.push(c); }
    if n < 0 { format!("-{o}") } else { o }
}
pub fn span(secs: u64) -> String {
    let (d, h, m) = (secs / 86400, secs / 3600 % 24, secs / 60 % 60);
    if d > 0 { format!("{d} d {h} h") } else if h > 0 { format!("{h} h {m} min") } else if m > 0 { format!("{m} min") } else { format!("{secs} s") }
}

/// opens a page, a folder or a file with the system's own program
pub fn open(target: &str) {
    #[cfg(windows)]
    unsafe {
        let w = |s: &str| s.encode_utf16().chain([0]).collect::<Vec<u16>>();
        windows_sys::Win32::UI::Shell::ShellExecuteW(std::ptr::null_mut(), w("open").as_ptr(), w(target).as_ptr(), std::ptr::null(), std::ptr::null(), windows_sys::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL);
    }
    #[cfg(not(windows))]
    { if let Ok(mut c) = std::process::Command::new("xdg-open").arg(target).stdin(std::process::Stdio::null()).stdout(std::process::Stdio::null()).stderr(std::process::Stdio::null()).spawn() { std::thread::spawn(move || { let _ = c.wait(); }); } }
}
pub fn open_path(p: &Path) { open(&p.to_string_lossy()) }

/// where an app keeps its data: beside the exe when there is a `portable.txt`, else the user's own data folder.
/// GLO_HOME moves it (tests).
pub fn data_dir(app: &str) -> PathBuf {
    if let Some(h) = std::env::var_os("GLO_HOME") { return PathBuf::from(h).join(app); }
    if let Some(d) = std::env::current_exe().ok().and_then(|p| p.parent().map(Path::to_path_buf)) { if d.join("portable.txt").exists() { return d.join("data"); } }
    #[cfg(windows)]
    let base = std::env::var_os("LOCALAPPDATA").map(PathBuf::from);
    #[cfg(not(windows))]
    let base = std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).filter(|p| p.is_absolute()).or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".local/share")));
    base.unwrap_or_else(std::env::temp_dir).join("LocalOnline").join(app)
}
/// all of the file or none of it
pub fn write_whole(path: &Path, data: &[u8]) -> std::io::Result<()> {
    if let Some(d) = path.parent() { std::fs::create_dir_all(d)?; }
    let tmp = path.with_extension("new~");
    std::fs::write(&tmp, data)?;
    std::fs::rename(&tmp, path)
}

pub fn hash(s: &str) -> u64 { s.bytes().fold(0xcbf29ce484222325, |h, c| (h ^ c as u64).wrapping_mul(0x100000001b3)) }

/// a TOML file with some of its values changed (or added), everything else and the comments as they are
pub fn set_toml(text: &str, want: &std::collections::BTreeMap<(&str, &str), String>) -> String {
    let (mut out, mut sec, mut left) = (vec![], String::new(), want.clone());
    let flush = |sec: &str, left: &mut std::collections::BTreeMap<(&str, &str), String>, out: &mut Vec<String>| {
        let mine: Vec<_> = left.keys().filter(|k| k.0 == sec).copied().collect();
        let at = out.iter().rposition(|l: &String| !l.trim().is_empty()).map_or(0, |i| i + 1);
        for (n, k) in mine.into_iter().enumerate() { let v = left.remove(&k).unwrap(); out.insert(at + n, format!("{} = {v}", k.1)); }
    };
    for l in text.lines() {
        let s = l.trim();
        if s.starts_with('[') && s.contains(']') { flush(&sec, &mut left, &mut out); sec = s[1..s.find(']').unwrap()].trim().to_string(); }
        else if let Some((k, _)) = s.split_once('=') {
            let k = k.trim();
            if let Some(key) = left.keys().find(|x| x.0 == sec && x.1 == k).copied() { let v = left.remove(&key).unwrap(); out.push(format!("{k} = {v}")); continue; }
        }
        out.push(l.to_string());
    }
    flush(&sec, &mut left, &mut out);
    let mut secs: Vec<&str> = left.keys().map(|k| k.0).collect();
    secs.dedup();
    for s in secs { out.push(String::new()); out.push(format!("[{s}]")); for (k, v) in left.iter().filter(|k| k.0 .0 == s) { out.push(format!("{} = {v}", k.1)); } }
    out.join("\r\n") + "\r\n"
}
