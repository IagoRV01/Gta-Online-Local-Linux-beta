//! GodEye's live map, drawn by the app itself: the satellite tiles or the shaded terrain, the sea, roads, traffic lights, districts,
//! everybody on it with their trails, the hacked cars and drones, the marks, and the rewind of the last half hour.
use crate::map3d::Ground;
use glo_ui::{ui::ImgData, *};
use serde_json::Value;
use std::{collections::{HashMap, HashSet}, path::PathBuf, sync::{mpsc, Arc, Condvar, Mutex}, time::Instant};

pub const COLORS: [u32; 8] = [0x39d0ff, 0xff6b9a, 0xffd23f, 0x7cfc8a, 0xc792ff, 0xff9f43, 0x4dd8c0, 0xf2f2f2];
pub fn color_of(id: i64) -> Col { rgb(COLORS[(id.max(1) - 1) as usize % COLORS.len()]) }
type Key = (usize, i32, i32);
struct Sat { base: f64, levels: usize, sets: Vec<HashSet<(i32, i32)>> }
struct Coast { x0: f64, y0: f64, w: f64, h: f64, px: f64 }
#[derive(Default)]
struct Track { at: Vec<(f64, [f64; 3], f32)>, trail: Vec<(f64, f64, f64)>, seen: u64 }
/// a drone, an RC car or a Knoway that GodEye has: whose it is (a player, or a camera for the free ones), which
#[derive(Clone, Copy, PartialEq, Debug)]
pub struct Gadget { pub owner: i64, pub kind: i64, pub track: i64, pub driven: bool, pub left: i64 }
/// where everybody was: [ms ago, players]
pub struct Rewind { pub list: Vec<(i64, Vec<Value>)>, pub span: f64, pub at: f64, pub playing: bool, pub speed: f64 }
/// what map.json has besides the ground: the road network by squares of 512 m, and the traffic lights
#[derive(Default)]
pub struct Net { roads: HashMap<(i32, i32), [Vec<[f32; 4]>; 4]>, lights: Vec<[f32; 2]> }
impl Net {
    pub fn read(m: &Value) -> Net {
        let f = |v: &Value| v.as_f64().unwrap_or(0.0) as f32;
        let mut n = Net::default();
        for q in m["roads"].as_array().map_or(&[][..], |v| v).chunks_exact(5) {
            let a = [f(&q[0]), f(&q[1]), f(&q[2]), f(&q[3])];
            n.roads.entry((((a[0] + a[2]) / 1024.0).floor() as i32, ((a[1] + a[3]) / 1024.0).floor() as i32)).or_default()[(q[4].as_u64().unwrap_or(0) as usize).min(3)].push(a);
        }
        n.lights = m["lights"].as_array().map_or(&[][..], |v| v).chunks_exact(2).map(|q| [f(&q[0]), f(&q[1])]).collect();
        n
    }
}
/// dirt, street, main road, motorway: colour, width at one pixel a metre, least width, from which zoom
const ROADS: [(u32, f32, f32, f64); 4] = [(0x5a4b3a, 4.0, 0.6, 0.18), (0x3c4d5e, 6.0, 0.6, 0.07), (0x6c7f92, 7.0, 1.0, 0.0), (0xc98a45, 8.0, 1.3, 0.0)];
const TERRAIN: u64 = 0x7E88A1;
pub struct Map {
    dir: PathBuf, sat: Option<Sat>, ask: Arc<(Mutex<Vec<Key>>, Condvar)>, got: mpsc::Receiver<(Key, Option<(u32, u32, Vec<u8>)>)>, have: HashMap<Key, (bool, u64)>, asked: HashSet<Key>,
    coast_rx: Option<mpsc::Receiver<(Coast, u32, u32, Vec<u8>, Vec<u8>)>>, pub shore: Option<(u32, u32, Vec<u8>, [f32; 4])>, ground: Option<Arc<Ground>>, net: Net, coast: Option<Coast>, zones: Vec<(String, f64, f64, f64)>,
    pub cx: f64, pub cy: f64, pub s: f64, to: (f64, f64, f64), grab: Option<(f32, f32, f64, f64)>, moved: bool,
    tracks: HashMap<i64, Track>, pub sel: Option<i64>, pub follow: bool, pub names: bool, pub trails: bool, pub labels: bool, pub sat_on: bool, pub terrain: bool, pub roads: bool, pub lights: bool, pub gadgets: Vec<Gadget>, pub drive: Option<(i64, i64)>, pub rewind: Option<Rewind>, pub armed: bool, pub placed: Option<(f64, f64)>, pub under: Option<(f64, f64)>, pub cover: Vec<Rect>, pub spot: Option<(f64, f64, f32, f32)>, n: u64, start: Instant,
}
const COAST: u64 = 0xC0A57;
fn tile_id(k: Key) -> u64 { 0x5A7_0000_0000_0000 | (k.0 as u64) << 40 | ((k.1 + 5000) as u64) << 20 | (k.2 + 5000) as u64 }
fn decode(p: PathBuf) -> Option<(u32, u32, Vec<u8>)> { let i = image::load_from_memory(&std::fs::read(p).ok()?).ok()?.to_rgba8(); Some((i.width(), i.height(), i.into_raw())) }
/// straight alpha is what the sampler mixes: a see-through pixel takes its neighbours' colour, or the coast gets a dark rim
fn ease(a: f64, b: f64, k: f64) -> f64 { a + (b - a) * k }

impl Map {
    pub fn new(dir: PathBuf, zones: &Value, ground: Option<Arc<Ground>>, net: Net) -> Map {
        let sat = std::fs::read(dir.join("index.json")).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).map(|v| Sat {
            base: v["base"].as_f64().unwrap_or(1.0), levels: v["levels"].as_u64().unwrap_or(1) as usize,
            sets: v["tiles"].as_array().into_iter().flatten().map(|l| l.as_array().into_iter().flatten().filter_map(|t| t.as_str()?.split_once('_').and_then(|(a, b)| Some((a.parse().ok()?, b.parse().ok()?)))).collect()).collect() });
        let ask: Arc<(Mutex<Vec<Key>>, Condvar)> = Default::default();
        let (tx, got) = mpsc::channel();
        for _ in 0..if sat.is_some() { 3 } else { 0 } {
            let (ask, tx, dir) = (ask.clone(), tx.clone(), dir.clone());
            std::thread::spawn(move || loop {
                let k = { let mut q = ask.0.lock().unwrap(); loop { if let Some(k) = q.pop() { break k; } q = ask.1.wait(q).unwrap(); } };   // the newest first: what is on screen now
                if tx.send((k, decode(dir.join(format!("{}/{}_{}.webp", k.0, k.1, k.2))))).is_err() { return; }
            });
        }
        let coast_rx = sat.as_ref().map(|s| { let (tx, rx) = mpsc::channel(); let (lv, d) = (s.levels.saturating_sub(2), dir.clone()); let (keys, base) = (s.sets.get(lv).cloned().unwrap_or_default(), s.base); std::thread::spawn(move || { if let Some(c) = coast(&d, lv, base, keys) { let _ = tx.send(c); } }); rx });
        let zones = zones.as_array().into_iter().flatten().map(|z| (z["name"].as_str().unwrap_or("").to_uppercase(), z["x"].as_f64().unwrap_or(0.0), z["y"].as_f64().unwrap_or(0.0), z["area"].as_f64().unwrap_or(0.0))).collect();
        let pic = sat.is_some();
        Map { shore: None, ground, net, sat_on: true, terrain: true, roads: !pic, lights: false, gadgets: vec![], drive: None, rewind: None, armed: false, placed: None, under: None, dir, sat, ask, got, have: HashMap::new(), asked: HashSet::new(), coast_rx, coast: None, zones, cx: 100.0, cy: -400.0, s: 0.11, to: (100.0, -400.0, 0.11), grab: None, moved: false, tracks: HashMap::new(), sel: None, follow: false, names: true, trails: true, labels: true, cover: vec![], spot: None, n: 0, start: Instant::now() }
    }
    /// how far every spot of the sea is from land, for the 3D map; once
    pub fn take_shore(&mut self, ui: &mut Ui) -> Option<(u32, u32, Vec<u8>, [f32; 4])> { self.sea(ui); self.shore.take() }
    pub fn aim(&self) -> (f64, f64, f64) { self.to }
    pub fn has_picture(&self) -> bool { self.sat.is_some() }
    pub fn go(&mut self, x: f64, y: f64, s: f64) { self.to = (x, y, s); }
    pub fn to_player(&mut self, id: i64) { if let Some(p) = self.now(id) { self.cx = p.0; self.cy = p.1; self.s = 0.5; self.to = (p.0, p.1, 0.9); } }
    pub fn zoom(&mut self, k: f64) { self.to.2 = (self.to.2 * k).clamp(0.02, 6.0); }
    pub fn now(&self, id: i64) -> Option<(f64, f64, f32)> { self.now3(id).map(|p| (p.0[0], p.0[1], p.1)) }
    /// a player, or the car of somebody who drives free (its camera's number), or a gadget's own track
    pub fn now3(&self, id: i64) -> Option<([f64; 3], f32)> {
        let id = if self.tracks.contains_key(&id) { id } else { self.gadgets.iter().find(|g| g.owner == id).map_or(id, |g| g.track) };
        self.tracks.get(&id).and_then(|t| t.sample(self.start.elapsed().as_secs_f64() - 0.18))
    }
    /// the hack that is being driven from here
    pub fn driven(&self) -> Option<Gadget> { let d = self.drive?; let mine = || self.gadgets.iter().filter(|g| (g.owner, g.kind) == d); mine().find(|g| g.driven).or_else(|| mine().next()).copied() }
    fn sea(&mut self, ui: &mut Ui) {
        let Some(c) = self.coast_rx.as_ref().and_then(|r| r.try_recv().ok()) else { return };
        ui.m.images.insert(COAST, ImgData { w: c.1, h: c.2, rgba: c.3, gen: 1 });
        self.shore = Some((c.1, c.2, c.4, [c.0.x0 as f32, c.0.y0 as f32, (c.0.w * c.0.px) as f32, (c.0.h * c.0.px) as f32]));
        self.coast = Some(c.0);
        self.coast_rx = None;
    }
    /// everybody in one look, or the whole island
    pub fn fit(&mut self, r: Rect, state: &Value) {
        self.follow = false;
        let p: Vec<(f64, f64)> = state["players"].as_array().into_iter().flatten().filter(|p| p["playing"] == true).filter_map(|p| Some((p["x"].as_f64()?, p["y"].as_f64()?))).collect();
        if p.is_empty() { return self.go(300.0, 1700.0, (r.h as f64 / 13000.0).min(r.w as f64 / 9000.0).max(0.03)); }
        let of = |f: fn(f64, f64) -> f64, a: f64, k: usize| p.iter().map(|p| if k == 0 { p.0 } else { p.1 }).fold(a, f);
        let (x0, x1, y0, y1) = (of(f64::min, 1e9, 0) - 300.0, of(f64::max, -1e9, 0) + 300.0, of(f64::min, 1e9, 1) - 300.0, of(f64::max, -1e9, 1) + 300.0);
        self.go((x0 + x1) / 2.0, (y0 + y1) / 2.0, (r.w as f64 / (x1 - x0)).min(r.h as f64 / (y1 - y0)).clamp(0.03, 0.6));
    }
    fn track(&mut self, id: i64, at: [f64; 3], h: f32, now: f64, gen: u64, trail: bool) {
        let t = self.tracks.entry(id).or_default();
        t.seen = gen;
        if let Some(l) = t.at.last().copied() {
            if (l.1, l.2) == (at, h) { return; }
            if now - l.0 > 0.3 { t.at.push((now - 0.1, l.1, l.2)); }   // it stood still: glide only from now
            if (l.1[0] - at[0]).hypot(l.1[1] - at[1]) > 300.0 { t.at.clear(); t.trail.clear(); }
        }
        t.at.push((now, at, h));
        if t.at.len() > 30 { t.at.remove(0); }
        if trail && t.trail.last().map_or(true, |l| (l.0 - at[0]).hypot(l.1 - at[1]) > 5.0) { t.trail.push((at[0], at[1], now)); if t.trail.len() > 400 { t.trail.remove(0); } }
    }
    /// the players' last telemetry
    pub fn feed(&mut self, state: &Value, gen: u64) {
        let now = self.start.elapsed().as_secs_f64();
        let f = |v: &Value, k: &str| v[k].as_f64().unwrap_or(0.0);
        let mut gadgets = vec![];
        let all = |k: &str| state[k].as_array().into_iter().flatten();
        for (p, camera) in all("players").map(|p| (p, false)).chain(all("cameras").map(|p| (p, true))) {
            let Some(id) = p["id"].as_i64().filter(|_| camera || p["playing"] == true) else { continue };
            if !camera { self.track(id, [f(p, "x"), f(p, "y"), f(p, "z")], f(p, "h") as f32, now, gen, true); }
            for (i, g) in p["gadgets"].as_array().into_iter().flatten().enumerate() {
                let track = -(id * 64 + i as i64 + 1);
                self.track(track, [f(g, "x"), f(g, "y"), f(g, "z")], f(g, "h") as f32, now, gen, false);
                gadgets.push(Gadget { owner: id, kind: g["kind"].as_i64().unwrap_or(0), track, driven: g["driven"] == true || g["driven"] == 1, left: g["left"].as_i64().unwrap_or(0) });
            }
        }
        self.gadgets = gadgets;
        self.tracks.retain(|_, t| t.seen == gen);
        if self.sel.map_or(false, |s| !all("players").any(|p| p["id"].as_i64() == Some(s)) && !self.gadgets.iter().any(|g| g.owner == s)) { self.sel = None; self.follow = false; }
    }
    fn tile(&mut self, ui: &Ui, k: Key) -> bool {
        if let Some(h) = self.have.get_mut(&k) { h.1 = self.n; return h.0 && ui.m.images.contains_key(&tile_id(k)); }
        if self.asked.insert(k) { self.ask.0.lock().unwrap().push(k); self.ask.1.notify_one(); }
        false
    }
    /// draws it all in `r`; the player somebody clicked is in `sel`
    pub fn draw(&mut self, ui: &mut Ui, r: Rect, state: &Value) {
        self.n += 1;
        for (k, img) in self.got.try_iter().take(24) {
            self.asked.remove(&k);
            self.have.insert(k, (img.is_some(), self.n));
            if let Some((w, h, rgba)) = img { ui.m.images.insert(tile_id(k), ImgData { w, h, rgba, gen: 1 }); }
            ui.m.moving = true;
        }
        if self.have.len() > 420 {   // the ones unseen for longest go
            let mut v: Vec<(u64, Key)> = self.have.iter().map(|(k, h)| (h.1, *k)).collect();
            v.sort_unstable();
            for (_, k) in v.into_iter().take(120) { self.have.remove(&k); ui.m.images.remove(&tile_id(k)); }
        }
        self.sea(ui);
        if !self.asked.is_empty() || self.coast_rx.is_some() { ui.m.moving = true; }
        // the view: drag, wheel about the mouse, follow
        let (mx, my) = ui.mouse();
        let mid = (r.cx(), r.cy());
        let (over, held, click) = ui.press(id("map"), r);
        let over = over && !self.cover.iter().any(|c| c.contains(mx, my));   // the panels on it (last frame's)
        self.cover.clear();
        if over && ui.i.wheel != 0.0 {
            let k = 1.22f64.powf(ui.i.wheel as f64);
            let (wx, wy) = (self.to.0 + (mx - mid.0) as f64 / self.to.2, self.to.1 - (my - mid.1) as f64 / self.to.2);
            let s = (self.to.2 * k).clamp(0.02, 4.0);
            if !self.follow { self.to.0 = wx - (mx - mid.0) as f64 / s; self.to.1 = wy + (my - mid.1) as f64 / s; }
            self.to.2 = s;
        }
        if held {
            let g = *self.grab.get_or_insert((mx, my, self.to.0, self.to.1));
            if (mx - g.0).abs() + (my - g.1).abs() > 4.0 { self.moved = true; self.follow = false; }
            if self.moved { self.to.0 = g.2 - (mx - g.0) as f64 / self.s; self.to.1 = g.3 + (my - g.1) as f64 / self.s; self.cx = self.to.0; self.cy = self.to.1; ui.m.cursor = Cursor::Grabbing; }
        } else if self.grab.is_some() && !click { self.grab = None; self.moved = false; }
        if let Some(p) = self.driven().and_then(|g| self.now(g.track)).or_else(|| self.sel.filter(|_| self.follow).and_then(|s| self.now(s))) { self.to.0 = p.0; self.to.1 = p.1; }
        let k = 1.0 - (-9.0 * ui.dt as f64).exp();
        let far = (self.to.0 - self.cx).abs() + (self.to.1 - self.cy).abs() > 0.05 / self.s || (self.to.2 / self.s - 1.0).abs() > 0.002;
        // zoom about the same point: the middle moves with 1/s
        let s2 = (self.s.ln() + (self.to.2.ln() - self.s.ln()) * k).exp();
        self.cx = ease(self.cx, self.to.0, k); self.cy = ease(self.cy, self.to.1, k); self.s = s2;
        if far { ui.m.moving = true; }
        let s = self.s;
        let (cx, cy) = (self.cx, self.cy);
        let at = move |x: f64, y: f64| (mid.0 + ((x - cx) * s) as f32, mid.1 - ((y - cy) * s) as f32);
        ui.p.push_clip(r, 0.0);
        let sat_on = self.sat.is_some() && self.sat_on;
        self.under = over.then(|| (cx + (mx - mid.0) as f64 / s, cy - (my - mid.1) as f64 / s));
        ui.p.rrect(r, 0.0, if sat_on { rgb(0x0d3e66) } else { rgb(0x0a1a28) });
        let (hw, hh) = (r.w as f64 / 2.0 / s, r.h as f64 / 2.0 / s);
        let (x0, x1, y0, y1) = (cx - hw, cx + hw, cy - hh, cy + hh);
        if let Some(c) = self.coast.as_ref().filter(|_| sat_on) { let (x, y) = at(c.x0, c.y0 + c.h * c.px); ui.p.image(COAST, Rect::new(x, y, (c.w * c.px * s) as f32, (c.h * c.px * s) as f32), 0.0, [0.0, 0.0, 1.0, 1.0], 1.0); }
        if let Some((base, levels)) = self.sat.as_ref().filter(|_| sat_on).map(|s| (s.base, s.levels)) {
            let want = (1.0 / (s * ui.p.scale() as f64 * base)).log2().floor().clamp(0.0, levels as f64 - 1.0) as usize;
            let coarse = (want + 2).min(levels - 1);
            for lv in if coarse == want { vec![want] } else { vec![coarse, want] } {   // a coarse one first, the sharp one over it
                let t = 256.0 * base * (1u64 << lv) as f64;
                for tx in (x0 / t).floor() as i32..=(x1 / t).floor() as i32 {
                    for ty in (y0 / t).floor() as i32..=(y1 / t).floor() as i32 {
                        if !self.sat.as_ref().map_or(false, |s| s.sets[lv].contains(&(tx, ty))) { continue; }
                        if !self.tile(ui, (lv, tx, ty)) { continue; }
                        let (x, y) = at(tx as f64 * t, (ty + 1) as f64 * t);
                        let w = (t * s) as f32;
                        ui.p.image(tile_id((lv, tx, ty)), Rect::new(x, y, w + 0.6, w + 0.6), 0.0, [0.0, 0.0, 1.0, 1.0], 1.0);
                    }
                }
            }
        } else if let Some(g) = self.ground.clone().filter(|_| self.terrain) {
            let (gx, gy, cell, w, h, z) = g.raw();
            ui.image_data(TERRAIN, 1, || Some((w as u32, h as u32, terrain(cell, w, h, z))));
            let (x, y) = at(gx as f64, gy as f64 + h as f64 * cell as f64);
            ui.p.image(TERRAIN, Rect::new(x, y, (w as f64 * cell as f64 * s) as f32, (h as f64 * cell as f64 * s) as f32), 0.0, [0.0, 0.0, 1.0, 1.0], 1.0);
        } else {
            let step = if s > 0.3 { 250.0 } else { 1000.0 };
            let mut x = (x0 / step).floor() * step;
            while x <= x1 { let p = at(x, 0.0).0; ui.p.rrect(Rect::new(p, r.y, 1.0, r.h), 0.0, rgb(0x13283a)); x += step; }
            let mut y = (y0 / step).floor() * step;
            while y <= y1 { let p = at(0.0, y).1; ui.p.rrect(Rect::new(r.x, p, r.w, 1.0), 0.0, rgb(0x13283a)); y += step; }
        }
        if self.roads {
            let b = |v: f64| (v / 512.0).floor() as i32;
            for (k, (col, wide, least, from)) in ROADS.into_iter().enumerate() {
                if s < from { continue; }
                let w = (wide * s as f32 * 0.6).clamp(least, wide * 0.6).max(1.0 / ui.p.scale());
                for bx in b(x0) - 1..=b(x1) + 1 { for by in b(y0) - 1..=b(y1) + 1 { if let Some(l) = self.net.roads.get(&(bx, by)) { for q in &l[k] { let (a, z) = (at(q[0] as f64, q[1] as f64), at(q[2] as f64, q[3] as f64)); ui.p.line(a.0, a.1, z.0, z.1, w, rgb(col)); } } } }
            }
        }
        if self.lights && s > 0.25 { let k = (s as f32 * 3.0).clamp(1.5, 4.0); for l in &self.net.lights { let (x, y) = at(l[0] as f64, l[1] as f64); if r.contains(x, y) { ui.p.circle(x, y, k, rgb(0xff5a5a)); } } }
        if self.labels {
            let min = if s < 0.06 { 4e6 } else if s < 0.12 { 1.2e6 } else if s < 0.3 { 2e5 } else { 0.0 };
            let mut put: Vec<Rect> = vec![];
            for (n, x, y, a) in &self.zones {
                if *a < min { continue; }
                let (x, y) = at(*x, *y);
                let b = Rect::new(x - 60.0, y - 10.0, 120.0, 20.0);
                if b.and(&r).w <= 0.0 || put.iter().any(|p| { let i = p.and(&b); i.w > 0.0 && i.h > 0.0 }) { continue; }
                put.push(b);
                ui.p.text(x + 1.0, y + 5.0, n, 11.0, W::Bold, rgba(0x04101a, 0.75), Align::Center);
                ui.p.text(x, y + 4.0, n, 11.0, W::Bold, rgba(0xdcebfa, 0.80), Align::Center);
            }
        }
        // marks and supply crates
        for p in state["places"].as_array().into_iter().flatten() {
            let (x, y) = at(p["x"].as_f64().unwrap_or(0.0), p["y"].as_f64().unwrap_or(0.0));
            if !r.contains(x, y) { continue; }
            let drop = p["kind"] == "drop";
            let c = if drop { rgb(0x3ddc84) } else { rgb(0xc792ff) };
            let f = (ui.t * 0.6 + x * 0.01).fract();
            ui.p.circle_stroke(x, y, 9.0 + 20.0 * f, 1.6, alpha(c, 0.8 * (1.0 - f)));
            ui.m.moving = true;
            if drop { ui.p.rrect(Rect::new(x - 11.0, y - 11.0, 22.0, 22.0), 6.0, c); ui.icon("crate", x, y, 15.0, rgb(0x0b1219)); } else { ui.p.circle(x, y, 11.0, c); ui.icon("pin", x, y, 14.0, rgb(0x0b1219)); }
            let n = &place_name(p, state);
            let w = ui.p.measure(n, 11.5, W::Bold) + 14.0;
            ui.p.rrect(Rect::new(x - w / 2.0, y + 15.0, w, 19.0), 6.0, rgba(0x070b10, 0.86));
            ui.text_c(x, y + 28.5, n, 11.5, W::Bold, c);
        }
        if let Some(q) = self.spot { let (x, y) = at(q.0, q.1); ui.p.circle_stroke(x, y, 8.0, 2.0, WHITE); ui.p.circle(x, y, 2.5, WHITE); }
        // everybody, now or then
        let mut hit = None;
        if self.rewind.is_some() { self.draw_then(ui, &at); }
        else {
            let ps: Vec<&Value> = state["players"].as_array().into_iter().flatten().filter(|p| p["playing"] == true).collect();
            let clock = self.start.elapsed().as_secs_f64();
            for p in &ps {
                let pid = p["id"].as_i64().unwrap_or(0);
                let c = color_of(pid);
                if self.trails { if let Some(t) = self.tracks.get(&pid) { for w in t.trail.windows(2) {   // the last minute
                    let age = ((clock - w[1].2) / 60.0) as f32;
                    if age > 1.0 { continue; }
                    let (a, b) = (at(w[0].0, w[0].1), at(w[1].0, w[1].1));
                    if (a.0 - b.0).abs() + (a.1 - b.1).abs() > 0.5 { ui.p.line(a.0, a.1, b.0, b.1, 2.6, alpha(c, 0.7 * (1.0 - age))); }
                } } }
            }
            for p in &ps {
                let pid = p["id"].as_i64().unwrap_or(0);
                let Some((x, y, h)) = self.now(pid) else { continue };
                let (x, y) = at(x, y);
                let near = over && !self.armed && (mx - x).hypot(my - y) < 20.0;
                if near { hit = Some(pid); ui.m.cursor = Cursor::Hand; }
                marker(ui, x, y, h, pid, p["veh"].is_object(), self.sel == Some(pid), near);
                tag(ui, x, y + 26.0, p, self.sel == Some(pid) || near, self.names);
            }
            let mine = self.driven().map(|g| g.track);
            for g in self.gadgets.clone() {
                let Some((x, y, h)) = self.now(g.track) else { continue };
                let (x, y) = at(x, y);
                let near = over && !self.armed && (mx - x).hypot(my - y) < 16.0;
                if near && !ps.iter().any(|p| p["id"].as_i64() == Some(g.owner)) { hit = Some(g.owner); ui.m.cursor = Cursor::Hand; }
                gadget(ui, x, y, h, g, mine == Some(g.track));
            }
            if !ps.is_empty() || !self.gadgets.is_empty() { ui.m.moving = true; }
        }
        ui.p.pop_clip();
        if self.armed && over { ui.m.cursor = Cursor::Hand; ui.p.circle_stroke(mx, my, 13.0, 2.0, WHITE); ui.p.line(mx - 20.0, my, mx - 7.0, my, 2.0, WHITE); ui.p.line(mx + 7.0, my, mx + 20.0, my, 2.0, WHITE); ui.p.line(mx, my - 20.0, mx, my - 7.0, 2.0, WHITE); ui.p.line(mx, my + 7.0, mx, my + 20.0, 2.0, WHITE); ui.m.moving = true; }
        if over && ui.i.right && self.armed { self.armed = false; }
        else if over && ui.i.right { self.spot = Some((cx + (mx - mid.0) as f64 / s, cy - (my - mid.1) as f64 / s, mx, my)); }
        else if ui.i.wheel != 0.0 || (click && over) || self.moved { self.spot = None; }
        if click { if !self.moved && self.armed { self.placed = self.under; self.armed = false; } else if !self.moved { self.sel = hit; self.follow = hit.is_some(); if let (Some(h), true) = (hit.and_then(|h| self.now(h)), self.to.2 < 0.45) { self.to = (h.0, h.1, 0.8); } } self.grab = None; self.moved = false; }
        let _ = &self.dir;
        // how long a hundred metres are
        let m = [10.0, 25.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0].into_iter().find(|m| m * s > 60.0).unwrap_or(5000.0);
        let w = (m * s) as f32;
        let (x, y) = (r.right() - 24.0 - w, r.bottom() - 22.0);
        ui.p.rrect(Rect::new(x, y, w, 2.0), 1.0, rgba(0xffffff, 0.8));
        ui.p.text(x + w / 2.0, y - 6.0, &if m >= 1000.0 { format!("{} km", m / 1000.0) } else { format!("{m} m") }, 11.0, W::Bold, rgba(0xffffff, 0.85), Align::Center);
    }
}
impl Track {
    fn sample(&self, t: f64) -> Option<([f64; 3], f32)> {
        let a = &self.at;
        let l = a.last()?;
        if t >= l.0 { return Some((l.1, l.2)); }
        for w in a.windows(2).rev() { if t >= w[0].0 { let f = ((t - w[0].0) / (w[1].0 - w[0].0).max(1e-6)).clamp(0.0, 1.0); let d = (w[1].2 - w[0].2 + 540.0) % 360.0 - 180.0; return Some(([0, 1, 2].map(|k| ease(w[0].1[k], w[1].1[k], f)), w[0].2 + d * f as f32)); } }
        a.first().map(|p| (p.1, p.2))
    }
}
/// a mark's or a crate's name, and who it is for when it is for one
pub fn place_name(p: &Value, state: &Value) -> String {
    let n = if p["kind"] == "drop" { t("Supply crate", "Suministros") } else { p["name"].as_str().unwrap_or("") };
    let who = p["target"].as_i64().or(p["target"].as_str().and_then(|v| v.parse().ok()));
    match who.and_then(|w| state["players"].as_array()?.iter().find(|q| q["id"].as_i64() == Some(w))) { Some(q) => format!("{n} → {}", q["name"].as_str().unwrap_or("")), None => n.into() }
}
/// GodEye's marks for people: an arrow on foot, a car's shape in one, turned to where they look
pub fn marker(ui: &mut Ui, x: f32, y: f32, h: f32, pid: i64, car: bool, on: bool, near: bool) {
    let c = color_of(pid);
    let k = ui.anim(sub(id("mark"), pid as u64), if on { 1.0 } else if near { 0.6 } else { 0.0 }, 14.0);
    if on { ui.p.circle_stroke(x, y, 21.0, 2.0, alpha(c, 0.5 + 0.3 * (ui.t * 5.0).sin())); ui.m.moving = true; }
    shape(ui, x, y, h, c, if car { 1 } else { 0 }, 1.25 + 0.2 * k);
}
fn shape(ui: &mut Ui, x: f32, y: f32, h: f32, c: Col, kind: u8, k: f32) {
    let a = -h.to_radians();
    let (sn, cs) = (a.sin(), a.cos());
    let at = |dx: f32, dy: f32, k: f32| (x + (dx * cs - dy * sn) * k, y + (dx * sn + dy * cs) * k);
    let ink = rgb(0x071018);
    ui.p.glow(x, y, 26.0, rgba(0, 0.5));
    for (col, g) in [(ink, 2.0), (c, 0.0)] {
        match kind {
            0 => { let (n, l, r, m) = (at(0.0, -11.0 - g * 1.4, k), at(-8.0 - g, 8.0 + g, k), at(8.0 + g, 8.0 + g, k), at(0.0, 4.0 + g, k)); ui.p.tri([n, m, l], 0.6, col); ui.p.tri([n, r, m], 0.6, col); }
            1 => { let (f, b) = (at(0.0, -4.0, k), at(0.0, 5.0, k)); ui.p.line(f.0, f.1, b.0, b.1, (12.0 + g * 2.0) * k, col); ui.p.tri([at(0.0, -15.0 - g, k), at(-4.5 - g, -9.0, k), at(4.5 + g, -9.0, k)], 0.6, col); }
            _ => { let q = 8.0 + g; let v = [at(0.0, -q, k), at(q, 0.0, k), at(0.0, q, k), at(-q, 0.0, k)]; ui.p.tri([v[0], v[1], v[2]], 0.4, col); ui.p.tri([v[0], v[2], v[3]], 0.4, col); }
        }
    }
}
/// a drone (a diamond), an RC car or a Knoway, with its name; the one that is driven pulses
pub fn gadget(ui: &mut Ui, x: f32, y: f32, h: f32, g: Gadget, mine: bool) {
    let c = rgb(if g.kind == 8 { 0xffd23f } else { 0xff4d5e });
    shape(ui, x, y, h, c, if g.kind == 6 { 2 } else { 1 }, 0.95);
    if mine || g.driven { ui.p.circle_stroke(x, y, 18.0, 2.0, alpha(c, 0.5 + 0.4 * (ui.t * 6.6).sin())); }
    let n = match g.kind { 6 => t("DRONE", "DRON"), 7 => "RC C4", _ => "KNOWAY" };
    ui.p.text(x + 1.0, y + 28.0, n, 11.0, W::Mono, rgba(0x04080c, 0.9), Align::Center);
    ui.p.text(x, y + 27.0, n, 11.0, W::Mono, c, Align::Center);
}
/// somebody's name under them, with their stars
pub fn tag(ui: &mut Ui, x: f32, y: f32, p: &Value, on: bool, always: bool) {
    let c = color_of(p["id"].as_i64().unwrap_or(0));
    let wanted = p["wanted"].as_i64().unwrap_or(0);
    if !(always || on) { return; }
    let n = format!("{}{}", p["name"].as_str().unwrap_or("?"), if p["dead"] == true { " ✕" } else { "" });
    let w = ui.p.measure(&n, 12.5, W::Bold) + 18.0 + if wanted > 0 { 8.0 + wanted as f32 * 10.0 } else { 0.0 };
    let b = Rect::new(x - w / 2.0, y - 2.0, w, 22.0);
    ui.p.rrect(b, 7.0, rgba(0x070b10, 0.86));
    ui.p.stroke(b, 7.0, 1.0, alpha(c, if on { 0.95 } else { 0.35 }));
    let e = ui.text(b.x + 9.0, b.cy() + 4.5, &n, 12.5, W::Bold, WHITE);
    for i in 0..wanted { ui.icon("starfull", b.x + 9.0 + e + 10.0 + i as f32 * 10.0, b.cy(), 9.0, rgb(0xffd23f)); }
}
impl Map {
    /// the rewind: everybody where they were, with their two minutes before
    fn draw_then(&mut self, ui: &mut Ui, at: &impl Fn(f64, f64) -> (f32, f32)) {
        let dt = ui.dt as f64;
        let Some(w) = &mut self.rewind else { return };
        if w.playing { w.at = (w.at - dt * 1000.0 * w.speed).max(0.0); if w.at == 0.0 { w.playing = false; } ui.m.moving = true; }
        let l = &w.list;
        if l.len() < 2 { return; }
        let i = l.iter().take(l.len() - 1).rposition(|q| q.0 as f64 >= w.at).unwrap_or(0);
        let (a, b) = (&l[i], &l[i + 1]);
        let f = ((a.0 as f64 - w.at) / (a.0 - b.0).max(1) as f64).clamp(0.0, 1.0);
        let n = |p: &Value, k: usize| p[k].as_f64().unwrap_or(0.0);
        for p in &a.1 {
            let pid = p[0].as_i64().unwrap_or(0);
            let c = color_of(pid);
            let q = b.1.iter().find(|q| q[0] == p[0]).unwrap_or(p);
            let near = (n(q, 2) - n(p, 2)).hypot(n(q, 3) - n(p, 3)) < 400.0;   // farther: they were moved, not driving
            let (x, y) = if near { (ease(n(p, 2), n(q, 2), f), ease(n(p, 3), n(q, 3), f)) } else { (n(p, 2), n(p, 3)) };
            let h = n(p, 4) + ((n(q, 4) - n(p, 4) + 540.0) % 360.0 - 180.0) * f;
            let mut last: Option<(f64, f64)> = None;
            for o in &l[i.saturating_sub(60)..=i] {
                let Some(o) = o.1.iter().find(|z| z[0] == p[0]) else { last = None; continue };
                let v = (n(o, 2), n(o, 3));
                if let Some(z) = last.filter(|z| (z.0 - v.0).hypot(z.1 - v.1) < 400.0) { let (s, e) = (at(z.0, z.1), at(v.0, v.1)); ui.p.line(s.0, s.1, e.0, e.1, 2.4, alpha(c, 0.5)); }
                last = Some(v);
            }
            let (sx, sy) = at(x, y);
            if let Some(z) = last { let s = at(z.0, z.1); ui.p.line(s.0, s.1, sx, sy, 2.4, alpha(c, 0.5)); }
            shape(ui, sx, sy, h as f32, c, if p[6] == true || p[6] == 1 { 1 } else { 0 }, 1.25);
            tag(ui, sx, sy + 26.0, &serde_json::json!({"id": pid, "name": p[1], "wanted": p[5]}), true, true);
        }
    }
}
/// the ground's shape, shaded by height with light from the north-west
fn terrain(cell: f32, w: usize, h: usize, z: &[f32]) -> Vec<u8> {
    let at = |i: i64, j: i64| z[j.clamp(0, h as i64 - 1) as usize * w + i.clamp(0, w as i64 - 1) as usize].max(0.0);
    let mut out = vec![255u8; w * h * 4];
    for j in 0..h as i64 { for i in 0..w as i64 {
        let (v, o) = (z[j as usize * w + i as usize], ((h as i64 - 1 - j) as usize * w + i as usize) * 4);
        let c = if v < 0.0 { [10.0, 26.0, 40.0] } else {
            let (dx, dy) = ((at(i + 1, j) - at(i - 1, j)) / (2.0 * cell), (at(i, j + 1) - at(i, j - 1)) / (2.0 * cell));
            let (e, k) = ((v / 700.0).min(1.0), 1.0 + ((dy - dx) * 1.6).clamp(-1.0, 1.0) * 0.55);
            [(30.0 + e * 34.0) * k, (38.0 + e * 30.0) * k, (36.0 + e * 22.0) * k]
        };
        for k in 0..3 { out[o + k] = c[k] as u8; }
    } }
    out
}
/// the sea, as the page makes it (app.js buildCoast): how far each spot lies from land, turquoise by the shore, blue out at sea
fn coast(dir: &std::path::Path, lv: usize, base: f64, keys: HashSet<(i32, i32)>) -> Option<(Coast, u32, u32, Vec<u8>, Vec<u8>)> {
    let half = 2usize;   // half the page's detail: the sea is soft
    let n = 256 / half;
    let (x0, x1) = (keys.iter().map(|k| k.0).min()? - 1, keys.iter().map(|k| k.0).max()? + 2);
    let (y0, y1) = (keys.iter().map(|k| k.1).min()? - 1, keys.iter().map(|k| k.1).max()? + 2);
    let (w, h) = ((x1 - x0) as usize * n, (y1 - y0) as usize * n);
    if w * h > 64_000_000 || w > 8192 || h > 8192 { return None; }
    let tile = 256.0 * base * (1u64 << lv) as f64;
    let px = tile / n as f64;
    let mut land = vec![false; w * h];
    for (tx, ty) in &keys {
        let Some((iw, _, b)) = decode(dir.join(format!("{lv}/{tx}_{ty}.webp"))) else { continue };
        let (ox, oy) = ((tx - x0) as usize * n, (y1 - 1 - ty) as usize * n);
        for y in 0..n { for x in 0..n { if b.get((y * half * iw as usize + x * half) * 4 + 3).map_or(false, |a| *a > 100) { land[(oy + y) * w + ox + x] = true; } } }
    }
    let mut d: Vec<f32> = land.iter().map(|l| if *l { 0.0 } else { 1e6 }).collect();
    let small = (40000.0 / (px * px)) as usize;
    let mut seen = vec![false; w * h];
    let mut stack = vec![];
    for i in 0..w * h {   // a rock out at sea has no beach round it
        if !land[i] || seen[i] { continue; }
        let mut part = vec![];
        stack.push(i); seen[i] = true;
        while let Some(j) = stack.pop() {
            if part.len() < small { part.push(j); }
            for k in [j.wrapping_sub(1), j + 1, j.wrapping_sub(w), j + w] { if k < w * h && land[k] && !seen[k] { seen[k] = true; stack.push(k); } }
        }
        if part.len() < small { for j in part { d[j] = 100.0; } }
    }
    let (a, b) = (px as f32, px as f32 * 1.41421);
    for y in 1..h { for x in 1..w - 1 { let i = y * w + x; if d[i] > 0.0 { d[i] = d[i].min(d[i - 1] + a).min(d[i - w] + a).min(d[i - w - 1] + b).min(d[i - w + 1] + b); } } }
    for y in (0..h - 1).rev() { for x in (1..w - 1).rev() { let i = y * w + x; if d[i] > 0.0 { d[i] = d[i].min(d[i + 1] + a).min(d[i + w] + a).min(d[i + w + 1] + b).min(d[i + w - 1] + b); } } }
    const STOPS: [[f32; 4]; 6] = [[0.0, 86.0, 168.0, 172.0], [30.0, 56.0, 144.0, 160.0], [110.0, 32.0, 114.0, 144.0], [380.0, 21.0, 88.0, 126.0], [1200.0, 15.0, 68.0, 110.0], [2000.0, 13.0, 62.0, 102.0]];
    let mut out = Vec::with_capacity(w * h * 4);
    let mut dist = Vec::with_capacity(w * h);   // for the 3D map's sea: the root of the distance over 2 km
    for v in d {
        let v = v.min(2000.0);
        dist.push(((v / 2000.0).sqrt() * 255.0) as u8);
        let k = STOPS.iter().position(|s| s[0] >= v).unwrap_or(5).max(1);
        let (p, q) = (STOPS[k - 1], STOPS[k]);
        let f = ((v - p[0]) / (q[0] - p[0])).clamp(0.0, 1.0);
        for j in 1..4 { out.push((p[j] + (q[j] - p[j]) * f) as u8); }
        out.push(255);
    }
    Some((Coast { x0: x0 as f64 * tile, y0: y0 as f64 * tile, w: w as f64, h: h as f64, px }, w as u32, h as u32, out, dist))
}
