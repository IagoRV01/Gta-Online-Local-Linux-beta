//! GodEye's mascot: Zorua, community sprites from PMDCollab SpriteCollab (CC BY-NC 4.0; the artists are in godeye/frontend/zorua/CREDITS.md).
//! Each moment has the expression that fits it, as on the page (zorua.js). Without the files the app keeps its plain icons.
use glo_ui::{ui::ImgData, *};
use std::path::Path;

/// the face for a moment, a role or an event
pub fn mood(m: &str) -> &str {
    match m {
        "welcome" | "ok" => "Happy", "hack" => "Determined", "hackLow" => "Worried", "granted" => "Joyous", "denied" => "Pain", "slow" => "Dizzy", "credits" => "Sad", "cooldown" | "aborted" => "Sigh", "offline" => "Crying", "error" => "Stunned",
        "HACKER" => "Hisui-Determined", "DISPATCH" => "Shouting", "OPERATOR" => "Inspired", "ADMIN" => "Shiny-Normal",
        "storm" => "Surprised", "gridlock" => "Stunned", "manhunt" => "Shouting", "happyhour" => "Joyous", "supply" => "Inspired", "lockdown" => "Angry", "uprising" => "Dizzy", "blizzard" => "Sigh", "amnesty" => "Happy",
        m => m,
    }
}
pub fn face(m: &str) -> u64 { sub(id("zorua"), hash(mood(m))) }
const FACES: [&str; 18] = ["Normal", "Happy", "Joyous", "Inspired", "Determined", "Worried", "Surprised", "Shouting", "Sigh", "Sad", "Pain", "Dizzy", "Stunned", "Angry", "Crying", "Hisui-Determined", "Hisui-Normal", "Shiny-Normal"];
// width, height and lengths of the frames in sixtieths of a second (AnimData.xml); Zorua stands in the top 24 px of each
const IDLE: (&str, u32, u32, [u32; 4]) = ("Idle-Anim.png", 24, 32, [40, 12, 20, 12]);
const SLEEP: (&str, u32, u32, [u32; 4]) = ("Sleep-Anim.png", 24, 24, [30, 35, 0, 0]);
/// pixel art is never smoothed: each pixel becomes a square of k
fn grow(i: &image::RgbaImage, x0: u32, y0: u32, w: u32, h: u32, k: u32) -> ImgData {
    let mut rgba = Vec::with_capacity((w * h * k * k * 4) as usize);
    for y in 0..h * k { for x in 0..w * k { let p = if x0 + x / k < i.width() && y0 + y / k < i.height() { i.get_pixel(x0 + x / k, y0 + y / k).0 } else { [0; 4] }; rgba.extend(p); } }
    // see-through pixels take their neighbours' colour as they are mixed: none of it shows
    for p in rgba.chunks_exact_mut(4) { if p[3] == 0 { p[..3].copy_from_slice(&[0x2a, 0x2c, 0x34]); } }
    ImgData { w: w * k, h: h * k, rgba, gen: 1 }
}
#[derive(Default)]
pub struct Zorua { read: bool, on: bool }
impl Zorua {
    pub fn load(&mut self, ui: &mut Ui, dir: &Path) {
        if self.read { return; }
        self.read = true;
        let open = |n: &str| std::fs::read(dir.join(n)).ok().and_then(|b| image::load_from_memory(&b).ok()).map(|i| i.to_rgba8());
        for f in FACES { if let Some(i) = open(&format!("{f}.png")) { ui.m.images.insert(face(f), grow(&i, 0, 0, i.width(), i.height(), 4)); self.on = true; } }
        for (f, w, h, d) in [IDLE, SLEEP] { if let Some(i) = open(f) { for k in 0..d.iter().filter(|d| **d > 0).count() as u32 { ui.m.images.insert(sub(id(f), k as u64), grow(&i, k * w, 0, w, h.min(24), 6)); } } }
    }
    pub fn on(&self) -> bool { self.on }
    /// a portrait in a rounded square; false without the files
    pub fn port(&self, ui: &mut Ui, m: &str, r: Rect, a: f32) -> bool { if self.on { ui.p.image(face(m), r, r.w * 0.2, [0.0, 0.0, 1.0, 1.0], a); } self.on }
    /// a round one with a rim: a role's badge
    pub fn round(&self, ui: &mut Ui, m: &str, cx: f32, cy: f32, rad: f32, rim: Col) -> bool {
        if !self.on { return false; }
        ui.p.image(face(m), Rect::new(cx - rad, cy - rad, rad * 2.0, rad * 2.0), rad, [0.0, 0.0, 1.0, 1.0], 1.0);
        ui.p.circle_stroke(cx, cy, rad, 1.5, rim);
        true
    }
    /// Zorua itself: up and about, or asleep. `px`: how big each of its pixels is
    pub fn alive(&self, ui: &mut Ui, cx: f32, bottom: f32, px: f32, awake: bool, a: f32) -> bool {
        if !self.on { return false; }
        let (f, w, h, d) = if awake { IDLE } else { SLEEP };
        let mut at = (ui.t * 60.0) as u32 % d.iter().sum::<u32>();
        let k = d.iter().position(|n| if at < *n { true } else { at -= n; false }).unwrap_or(0);
        let (w, h) = (w as f32 * px, h.min(24) as f32 * px);
        ui.p.image(sub(id(f), k as u64), Rect::new((cx - w / 2.0).round(), (bottom - h).round(), w, h), 0.0, [0.0, 0.0, 1.0, 1.0], a);
        ui.m.moving = true;
        true
    }
}
