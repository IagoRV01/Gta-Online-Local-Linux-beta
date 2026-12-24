//! The widgets: drawn and answered in the same call, every frame. State that outlives a frame is in `Mem`, by id.
pub use crate::gpu::ImgData;
use crate::{draw::{Align, Painter}, icons, text::{TextSys, W}, util::*};
use std::collections::HashMap;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Key { Enter, Esc, Tab, Back, Del, Left, Right, Up, Down, Home, End, PageUp, PageDown, SelectAll, Copy, Cut, Paste, F5 }

#[derive(Clone, Default, Debug)]
pub struct Input {
    pub mx: f32, pub my: f32,
    pub down: bool, pub pressed: bool, pub released: bool, pub right: bool, pub rdown: bool, pub double: bool,
    pub wheel: f32,
    pub text: String,
    pub keys: Vec<Key>,
    pub shift: bool, pub ctrl: bool,
    /// the keys being held down, by their place on the keyboard
    pub held: std::collections::HashSet<winit::keyboard::KeyCode>,
    pub dropped: Vec<std::path::PathBuf>,
    pub focused: bool,
}
impl Input { pub fn key(&self, k: Key) -> bool { self.keys.contains(&k) } }

#[derive(Clone, Copy, PartialEq, Debug, Default)]
pub enum Cursor { #[default] Arrow, Hand, Text, Grab, Grabbing }

#[derive(Clone, Copy)]
pub struct Theme { pub bg: Col, pub panel: Col, pub panel2: Col, pub line: Col, pub text: Col, pub muted: Col, pub accent: Col, pub on_accent: Col, pub ok: Col, pub warn: Col, pub bad: Col }
/// GodEye's colours
pub const GODEYE: Theme = Theme { bg: rgb(0x070b10), panel: rgb(0x0d141c), panel2: rgb(0x121c26), line: rgb(0x1e2c3a), text: rgb(0xd6e2ee), muted: rgb(0x7d8fa3), accent: rgb(0x39d0ff), on_accent: rgb(0x04141c), ok: rgb(0x3ddc84), warn: rgb(0xffb020), bad: rgb(0xff4d5e) };
/// the launcher's: glass over the skyline
pub const NIGHT: Theme = Theme { bg: rgb(0x0b0713), panel: rgba(0x0c0814, 0.80), panel2: rgba(0xffffff, 0.065), line: rgba(0xffffff, 0.11), text: rgb(0xf6f1fa), muted: rgb(0xb3a7c2), accent: rgb(0xff5a8a), on_accent: rgb(0xffffff), ok: rgb(0x4fe39a), warn: rgb(0xffc04d), bad: rgb(0xff5566) };

#[derive(Default, Clone)]
struct Edit { caret: usize, anchor: usize, scroll: f32, blink: f32 }
#[derive(Default, Clone, Copy)]
struct Scroll { at: f32, to: f32, drag: Option<f32> }
pub struct Toast { pub text: String, pub kind: Kind, pub born: f32, pub face: Option<u64> }
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Kind { Primary, Normal, Ghost, Danger }

#[derive(Default)]
pub struct Mem {
    anims: HashMap<u64, f32>,
    edits: HashMap<u64, Edit>,
    scrolls: HashMap<u64, Scroll>,
    pub focus: Option<u64>,
    tab_order: Vec<u64>,
    active: Option<u64>,
    layer_seen: u32,
    layer_top: u32,
    tip: Option<(String, Rect, f32)>,
    tip_at: Option<(u64, f32)>,
    pub toasts: Vec<Toast>,
    pub images: HashMap<u64, ImgData>,
    pub cursor: Cursor,
    pub moving: bool,
    pub copy: Option<String>,
    pub paste: Option<String>,
    pub want_paste: bool,
    pub drag_window: bool,
    pub window_op: Option<WindowOp>,
}
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum WindowOp { Minimize, Maximize, Close }

pub struct Ui<'a> {
    pub p: Painter<'a>,
    pub i: Input,
    pub m: &'a mut Mem,
    pub th: Theme,
    pub w: f32, pub h: f32,
    pub t: f32, pub dt: f32,
    pub maximized: bool,
    layer: u32,
    off: Vec<(f32, f32)>,
}

pub fn id(s: &str) -> u64 { hash(s) }
pub fn sub(id: u64, n: u64) -> u64 { (id ^ n.wrapping_mul(0x9E3779B97F4A7C15)).wrapping_mul(0x100000001b3) }

impl<'a> Ui<'a> {
    pub fn new(text: &'a mut TextSys, m: &'a mut Mem, i: Input, th: Theme, size: (f32, f32), scale: f32, t: f32, dt: f32) -> Ui<'a> {
        m.layer_top = m.layer_seen;
        m.layer_seen = 0;
        m.cursor = Cursor::Arrow;
        m.moving = false;
        m.tip = None;
        m.tab_order.clear();
        if i.pressed { m.active = None; }
        Ui { p: Painter::new(text, scale), i, m, th, w: size.0, h: size.1, t, dt, maximized: false, layer: 0, off: vec![] }
    }
    /// call last: tooltips, toasts, Tab
    pub fn end(&mut self) {
        if let Some((text, r, a)) = self.m.tip.take() {
            let tw = self.p.measure(&text, 12.5, W::Medium) + 20.0;
            let x = (r.cx() - tw / 2.0).clamp(8.0, (self.w - tw - 8.0).max(8.0));
            let y = if r.bottom() + 40.0 < self.h { r.bottom() + 8.0 } else { r.y - 36.0 };
            let b = Rect::new(x, y, tw, 28.0);
            self.p.shadow(b.dy(3.0), 8.0, 12.0, rgba(0, 0.5 * a));
            self.p.rrect(b, 8.0, alpha(mix(self.th.bg, WHITE, 0.10), a));
            self.p.text(b.cx(), b.cy() + 4.5, &text, 12.5, W::Medium, alpha(self.th.text, a), Align::Center);
        }
        let (now, w) = (self.t, self.w);
        self.m.toasts.retain(|t| now - t.born < 4.6);
        let mut y = 14.0;
        for n in (0..self.m.toasts.len()).rev() {
            let (text, kind, age, face) = { let t = &self.m.toasts[n]; (t.text.clone(), t.kind, now - t.born, t.face) };
            let left = if face.is_some() { 64.0 } else { 44.0 };
            let a = (age * 6.0).min(1.0) * ((4.6 - age) * 3.0).clamp(0.0, 1.0);
            let lines = self.p.text.wrap(&text, 13.5, W::Medium, 420.0, 3);
            let tw = lines.iter().map(|l| self.p.measure(l, 13.5, W::Medium)).fold(0.0, f32::max) + left + 14.0;
            let bh = (24.0 + 18.0 * lines.len() as f32).max(if face.is_some() { 56.0 } else { 0.0 });
            let r = Rect::new((w - tw) / 2.0, y - (1.0 - (age * 6.0).min(1.0)) * 24.0, tw, bh);
            let c = match kind { Kind::Danger => self.th.bad, Kind::Primary => self.th.ok, _ => self.th.accent };
            self.p.shadow(r.dy(6.0), 12.0, 22.0, rgba(0, 0.5 * a));
            self.p.rrect(r, 12.0, alpha(mix(alpha(self.th.bg, 1.0), WHITE, 0.09), a));
            self.p.stroke(r, 12.0, 1.0, alpha(c, 0.45 * a));
            if let Some(f) = face { self.p.image(f, Rect::new(r.x + 9.0, r.cy() - 20.0, 40.0, 40.0), 8.0, [0.0, 0.0, 1.0, 1.0], a); }
            else { icons::draw(&mut self.p, if kind == Kind::Danger { "warn" } else if kind == Kind::Primary { "check" } else { "info" }, r.x + 26.0, r.cy(), 18.0, alpha(c, a)); }
            for (k, l) in lines.iter().enumerate() { self.p.text(r.x + left, r.cy() + 4.5 + 18.0 * (k as f32 - (lines.len() as f32 - 1.0) / 2.0), l, 13.5, W::Medium, alpha(self.th.text, a), Align::Left); }
            y += (bh + 10.0) * (age * 6.0).min(1.0);
            self.m.moving = true;
        }
        if self.i.key(Key::Tab) && !self.m.tab_order.is_empty() {
            let o = &self.m.tab_order;
            let n = self.m.focus.and_then(|f| o.iter().position(|x| *x == f));
            let k = match n { None => 0, Some(n) => if self.i.shift { (n + o.len() - 1) % o.len() } else { (n + 1) % o.len() } };
            self.m.focus = Some(o[k]);
            let f = o[k];
            if let Some(e) = self.m.edits.get_mut(&f) { e.anchor = 0; e.caret = usize::MAX; }
        }
        if self.m.edits.keys().any(|k| self.m.focus == Some(*k)) { self.m.moving = true; }
    }

    // ---- time
    /// `now` goes to `to` smoothly; remembered by id
    pub fn anim(&mut self, id: u64, to: f32, speed: f32) -> f32 {
        let v = self.m.anims.entry(id).or_insert(to);
        let k = 1.0 - (-speed * self.dt).exp();
        *v += (to - *v) * k;
        if (*v - to).abs() < 0.002 { *v = to; } else { self.m.moving = true; }
        *v
    }
    /// from `from` to 1 since this id first showed (page and card entrances)
    pub fn enter(&mut self, id: u64, delay: f32, speed: f32) -> f32 {
        let v = self.m.anims.entry(id).or_insert(-delay * speed);
        if *v < 1.0 { *v = (*v + self.dt * speed).min(1.0); self.m.moving = true; }
        let x = v.clamp(0.0, 1.0);
        1.0 - (1.0 - x).powi(3)
    }
    pub fn forget(&mut self, id: u64) { self.m.anims.remove(&id); }

    // ---- where the mouse is
    /// everything drawn after this is on top: what is under it does not answer until it is gone
    pub fn push_layer(&mut self) { self.layer += 1; self.m.layer_seen = self.m.layer_seen.max(self.layer); }
    pub fn pop_layer(&mut self) { self.layer -= 1; }
    pub fn live(&self) -> bool { self.layer >= self.m.layer_top }
    pub fn mouse(&self) -> (f32, f32) { let o = self.off.last().copied().unwrap_or((0.0, 0.0)); (self.i.mx - o.0, self.i.my - o.1) }
    pub fn over(&self, r: Rect) -> bool {
        let (x, y) = self.mouse();
        self.live() && r.contains(x, y) && self.p.clip_rect().map_or(true, |c| c.contains(x, y))
    }
    /// (hovered, held, clicked)
    pub fn press(&mut self, id: u64, r: Rect) -> (bool, bool, bool) {
        let over = self.over(r);
        if over && self.i.pressed { self.m.active = Some(id); if self.m.focus.is_some() && !self.m.edits.contains_key(&id) { self.m.focus = None; } }
        let mine = self.m.active == Some(id);
        let click = mine && self.i.released && over;
        if mine && self.i.released { self.m.active = None; }
        if over && (self.m.active.is_none() || mine) { self.m.cursor = Cursor::Hand; }
        (over && (self.m.active.is_none() || mine), mine && self.i.down, click)
    }
    pub fn held(&self, id: u64) -> bool { self.m.active == Some(id) }
    pub fn tip(&mut self, id: u64, over: bool, r: Rect, text: &str) {
        if !over { if self.m.tip_at.map_or(false, |t| t.0 == id) { self.m.tip_at = None; } return; }
        let since = match self.m.tip_at { Some((i, s)) if i == id => s, _ => { self.m.tip_at = Some((id, self.t)); self.t } };
        let a = ((self.t - since - 0.35) * 8.0).clamp(0.0, 1.0);
        if a < 1.0 { self.m.moving = true; }
        if a > 0.0 { let o = self.off.last().copied().unwrap_or((0.0, 0.0)); self.m.tip = Some((text.into(), Rect::new(r.x + o.0, r.y + o.1, r.w, r.h), a)); }
    }
    pub fn toast(&mut self, kind: Kind, text: impl Into<String>) { self.toast_with(kind, text, None); }
    /// with a picture (an image id) instead of the icon
    pub fn toast_with(&mut self, kind: Kind, text: impl Into<String>, face: Option<u64>) { let born = self.t; self.m.toasts.push(Toast { text: text.into(), kind, born, face }); if self.m.toasts.len() > 4 { self.m.toasts.remove(0); } }
    pub fn copy(&mut self, text: impl Into<String>) { self.m.copy = Some(text.into()); }

    // ---- text
    pub fn text(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col) -> f32 { self.p.text(x, y, s, size, w, c, Align::Left) }
    pub fn text_c(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col) -> f32 { self.p.text(x, y, s, size, w, c, Align::Center) }
    pub fn text_r(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col) -> f32 { self.p.text(x, y, s, size, w, c, Align::Right) }
    pub fn fit(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col, max: f32) -> f32 { self.p.text_fit(x, y, s, size, w, c, Align::Left, max) }
    pub fn fit_c(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col, max: f32) -> f32 { self.p.text_fit(x, y, s, size, w, c, Align::Center, max) }
    /// a paragraph; gives the y after it
    pub fn para(&mut self, x: f32, y: f32, s: &str, size: f32, c: Col, max: f32, lines: usize) -> f32 {
        let l = self.p.text.wrap(s, size, W::Regular, max, lines);
        let mut y = y;
        for t in &l { self.p.text(x, y, t, size, W::Regular, c, Align::Left); y += size * 1.45; }
        y
    }
    /// small capitals over a group, as GodEye's
    pub fn label(&mut self, x: f32, y: f32, s: &str) { let c = self.th.muted; self.p.text_t(x, y, &s.to_uppercase(), 11.0, W::Bold, c, Align::Left, 1.1); }
    pub fn icon(&mut self, name: &str, cx: f32, cy: f32, size: f32, c: Col) { icons::draw(&mut self.p, name, cx, cy, size, c); }

    // ---- shapes
    pub fn card(&mut self, r: Rect, radius: f32) { let (a, b) = (self.th.panel2, self.th.line); self.p.rrect(r, radius, a); self.p.stroke(r, radius, 1.0, b); }
    pub fn panel(&mut self, r: Rect, radius: f32) { let (a, b) = (self.th.panel, self.th.line); self.p.rrect(r, radius, a); self.p.stroke(r, radius, 1.0, b); }
    pub fn dot(&mut self, x: f32, y: f32, c: Col, pulse: bool) {
        if pulse { let k = (self.t * 0.6).fract(); self.p.circle(x, y, 4.5 + 6.0 * k, alpha(c, 0.35 * (1.0 - k))); }
        self.p.circle(x, y, 4.5, c);
    }
    pub fn meter(&mut self, r: Rect, v: f32, c: Col) {
        let l = alpha(mix(self.th.line, WHITE, 0.05), 1.0);
        self.p.rrect(r, r.h / 2.0, alpha(l, 0.6));
        let v = v.clamp(0.0, 1.0);
        if v > 0.0 { self.p.rrect(Rect::new(r.x, r.y, (r.w * v).max(r.h), r.h), r.h / 2.0, c); }
    }

    // ---- controls
    pub fn button(&mut self, key: &str, r: Rect, icon: &str, text: &str, kind: Kind) -> bool { self.button_on(key, r, icon, text, kind, true) }
    pub fn button_on(&mut self, key: &str, r: Rect, icon: &str, text: &str, kind: Kind, enabled: bool) -> bool {
        let bid = id(key);
        let (over, held, click) = if enabled { self.press(bid, r) } else { (false, false, false) };
        let h = self.anim(bid, if over { 1.0 } else { 0.0 }, 16.0);
        let k = if held { 0.98 } else { 1.0 };
        let r = Rect::new(r.cx() - r.w * k / 2.0, r.cy() - r.h * k / 2.0, r.w * k, r.h * k);
        let rad = (r.h * 0.28).min(12.0);
        let th = self.th;
        let fade = if enabled { 1.0 } else { 0.38 };
        let fg = match kind {
            Kind::Primary => {
                if enabled { self.p.shadow(r.dy(4.0), rad, 16.0, alpha(th.accent, 0.20 + 0.20 * h)); }
                self.p.rrect_v(r, rad, alpha(mix(th.accent, WHITE, 0.10 + 0.12 * h), fade), alpha(mix(th.accent, BLACK, 0.10 - 0.08 * h), fade));
                th.on_accent
            }
            Kind::Normal => { self.p.rrect(r, rad, alpha(mix(th.panel2, WHITE, 0.03), th.panel2[3].max(0.06) + 0.06 * h)); self.p.rrect(r, rad, rgba(0xffffff, 0.05 * h)); self.p.stroke(r, rad, 1.0, mix(th.line, th.accent, 0.55 * h)); th.text }
            Kind::Ghost => { self.p.rrect(r, rad, rgba(0xffffff, 0.08 * h)); mix(th.muted, th.text, h) }
            Kind::Danger => { self.p.rrect(r, rad, alpha(th.bad, 0.12 + 0.16 * h)); self.p.stroke(r, rad, 1.0, alpha(th.bad, 0.5 + 0.3 * h)); mix(th.bad, WHITE, 0.25 + 0.3 * h) }
        };
        let fg = alpha(fg, fade);
        let mut size = (r.h * 0.36).clamp(12.5, 17.0);
        let wt = if kind == Kind::Primary { W::Bold } else { W::Semibold };
        let wide = |s: f32| if text.is_empty() { 0.0 } else { self.p.measure(text, s, wt) + if icon.is_empty() { 0.0 } else { s * 1.9 } };
        while size > 10.5 && wide(size) > r.w - 14.0 { size -= 0.5; }
        let is = size * 1.35;
        let tw = if text.is_empty() { 0.0 } else { self.p.measure(text, size, wt) };
        let gap = if icon.is_empty() || text.is_empty() { 0.0 } else { size * 0.55 };
        let iw = if icon.is_empty() { 0.0 } else { is };
        let mut x = r.cx() - (tw + gap + iw) / 2.0;
        if !icon.is_empty() { self.icon(icon, x + is / 2.0, r.cy(), is, fg); x += iw + gap; }
        if !text.is_empty() { self.p.text(x, r.cy() + size * 0.36, text, size, wt, fg, Align::Left); }
        click
    }
    /// how wide a button for this text wants to be
    pub fn button_w(&self, text: &str, h: f32, icon: bool) -> f32 { let s = (h * 0.36).clamp(12.5, 17.0); self.p.measure(text, s, W::Bold) + if icon { s * 1.9 } else { 0.0 } + h * 0.9 }
    pub fn icon_button(&mut self, key: &str, r: Rect, icon: &str, tip: &str) -> bool { let c = self.th.muted; self.icon_button_c(key, r, icon, tip, c) }
    pub fn icon_button_c(&mut self, key: &str, r: Rect, icon: &str, tip: &str, c: Col) -> bool {
        let bid = id(key);
        let (over, held, click) = self.press(bid, r);
        let h = self.anim(bid, if over { 1.0 } else { 0.0 }, 16.0);
        self.p.rrect(r, r.h * 0.28, rgba(0xffffff, 0.09 * h));
        let c = mix(c, if icon == "trash" || icon == "ban" || icon == "kick" { self.th.bad } else { self.th.text }, h);
        self.icon(icon, r.cx(), r.cy(), r.h * if held { 0.50 } else { 0.54 }, c);
        if !tip.is_empty() { self.tip(bid, over, r, tip); }
        click
    }
    pub fn toggle(&mut self, key: &str, x: f32, cy: f32, on: bool) -> bool {
        let r = Rect::new(x, cy - 12.0, 42.0, 24.0);
        let bid = id(key);
        let (over, _, click) = self.press(bid, r);
        let k = self.anim(bid, if on { 1.0 } else { 0.0 }, 16.0);
        let off = alpha(mix(self.th.line, WHITE, if over { 0.25 } else { 0.12 }), 1.0);
        self.p.rrect(r, 12.0, mix(alpha(off, 0.45), self.th.accent, k));
        self.p.circle(r.x + 12.0 + 18.0 * k, cy, 8.5, WHITE);
        click
    }
    /// pills side by side; gives the one clicked
    pub fn segments(&mut self, key: &str, r: Rect, items: &[&str], at: usize) -> Option<usize> {
        let base = id(key);
        let n = items.len().max(1) as f32;
        let w = r.w / n;
        self.p.rrect(r, r.h * 0.3, rgba(0, 0.28));
        self.p.stroke(r, r.h * 0.3, 1.0, self.th.line);
        let k = self.anim(base, at as f32, 18.0);
        let s = Rect::new(r.x + k * w + 3.0, r.y + 3.0, w - 6.0, r.h - 6.0);
        self.p.rrect(s, s.h * 0.3, alpha(self.th.accent, 0.20));
        self.p.stroke(s, s.h * 0.3, 1.0, alpha(self.th.accent, 0.55));
        let mut hit = None;
        for (n, t) in items.iter().enumerate() {
            let b = Rect::new(r.x + n as f32 * w, r.y, w, r.h);
            let (over, _, click) = self.press(sub(base, n as u64 + 1), b);
            let c = if n == at || over { self.th.text } else { self.th.muted };
            let size = (r.h * 0.37).clamp(11.5, 14.0);
            let mut t2 = (*t).to_string();
            if self.p.measure(&t2, size, W::Semibold) > w - 10.0 { t2 = self.p.text.fit(t, size, W::Semibold, w - 10.0); }
            self.p.text(b.cx(), b.cy() + size * 0.36, &t2, size, W::Semibold, c, Align::Center);
            if click { hit = Some(n); }
        }
        hit
    }
    pub fn slider(&mut self, key: &str, r: Rect, v: f32) -> Option<f32> {
        let bid = id(key);
        let (over, held, _) = self.press(bid, r);
        let mx = self.mouse().0;
        let new = if held { Some(((mx - r.x - 9.0) / (r.w - 18.0)).clamp(0.0, 1.0)) } else { None };
        let v = new.unwrap_or(v).clamp(0.0, 1.0);
        let h = self.anim(bid, if over || held { 1.0 } else { 0.0 }, 16.0);
        let y = r.cy();
        self.meter(Rect::new(r.x, y - 3.0, r.w, 6.0), (9.0 + v * (r.w - 18.0)) / r.w, self.th.accent);
        self.p.circle(r.x + 9.0 + v * (r.w - 18.0), y, 8.0 + 1.5 * h, WHITE);
        new
    }

    /// true when Enter is pressed in it
    pub fn field(&mut self, key: &str, r: Rect, value: &mut String, hint: &str, icon: &str) -> bool { self.field_x(key, r, value, hint, icon, false, 400, W::Medium) }
    pub fn field_x(&mut self, key: &str, r: Rect, value: &mut String, hint: &str, icon: &str, secret: bool, max: usize, wt: W) -> bool {
        let fid = id(key);
        if self.live() { self.m.tab_order.push(fid); }
        let mut e = self.m.edits.remove(&fid).unwrap_or_default();
        let over = self.over(r);
        if over { self.m.cursor = Cursor::Text; }
        let shown: String = if secret { "•".repeat(value.chars().count()) } else { value.clone() };
        let chars: Vec<char> = value.chars().collect();
        let n = chars.len();
        e.caret = e.caret.min(n); e.anchor = e.anchor.min(n);
        let size = (r.h * 0.37).clamp(13.0, 16.0);
        let left = if icon.is_empty() { 14.0 } else { 40.0 };
        let inner = Rect::new(r.x + left, r.y, r.w - left - 12.0, r.h);
        let width = |ui: &Ui, s: &str| ui.p.measure(s, size, wt);
        let upto = |k: usize| shown.chars().take(k).collect::<String>();
        if self.i.pressed && self.live() { if over { self.m.focus = Some(fid); self.m.active = Some(fid); } else if self.m.focus == Some(fid) { self.m.focus = None; } }
        let focused = self.m.focus == Some(fid) && self.live();
        if focused && self.m.active == Some(fid) && self.i.down {
            let x = self.mouse().0 - inner.x + e.scroll;
            let mut at = n;
            let mut before = 0.0;
            for k in 1..=n { let wk = width(self, &upto(k)); if x < (before + wk) / 2.0 { at = k - 1; break; } before = wk; }
            if at != e.caret { e.blink = self.t; }
            e.caret = at;
            if self.i.pressed && !self.i.shift { e.anchor = at; }
            if self.i.double { e.anchor = 0; e.caret = n; self.m.active = None; }
        }
        if self.i.released && self.m.active == Some(fid) { self.m.active = None; }
        let mut enter = false;
        if focused {
            let mut c = chars;
            let sel = |e: &Edit| (e.caret.min(e.anchor), e.caret.max(e.anchor));
            let put = |c: &mut Vec<char>, e: &mut Edit, s: &str| {
                let (a, b) = sel(e);
                c.drain(a..b);
                let mut at = a;
                for ch in s.chars().filter(|x| !x.is_control()) { if c.len() >= max { break; } c.insert(at, ch); at += 1; }
                e.caret = at; e.anchor = at;
            };
            let keys = self.i.keys.clone();
            for k in keys {
                e.blink = self.t;
                let (a, b) = sel(&e);
                match k {
                    Key::Left => { e.caret = if a != b && !self.i.shift { a } else { e.caret.saturating_sub(1) }; if !self.i.shift { e.anchor = e.caret; } }
                    Key::Right => { e.caret = if a != b && !self.i.shift { b } else { (e.caret + 1).min(c.len()) }; if !self.i.shift { e.anchor = e.caret; } }
                    Key::Home => { e.caret = 0; if !self.i.shift { e.anchor = 0; } }
                    Key::End => { e.caret = c.len(); if !self.i.shift { e.anchor = e.caret; } }
                    Key::Back => { if a == b && a > 0 { e.anchor = a - 1; e.caret = a; } put(&mut c, &mut e, ""); }
                    Key::Del => { if a == b && a < c.len() { e.anchor = a; e.caret = a + 1; } put(&mut c, &mut e, ""); }
                    Key::SelectAll => { e.anchor = 0; e.caret = c.len(); }
                    Key::Copy | Key::Cut if !secret && a != b => { self.m.copy = Some(c[a..b].iter().collect()); if k == Key::Cut { put(&mut c, &mut e, ""); } }
                    Key::Paste => self.m.want_paste = true,
                    Key::Enter => enter = true,
                    Key::Esc => self.m.focus = None,
                    _ => {}
                }
            }
            if let Some(t) = self.m.paste.take() { put(&mut c, &mut e, &t.replace(['\n', '\r'], " ")); }
            if !self.i.text.is_empty() { let t = self.i.text.clone(); put(&mut c, &mut e, &t); e.blink = self.t; }
            *value = c.into_iter().collect();
        }
        // draw
        let f = self.anim(sub(fid, 1), if focused { 1.0 } else if over { 0.4 } else { 0.0 }, 16.0);
        let rad = (r.h * 0.26).min(11.0);
        self.p.rrect(r, rad, rgba(0, 0.30));
        self.p.stroke(r, rad, 1.0 + 0.5 * f, mix(self.th.line, self.th.accent, f));
        if !icon.is_empty() { let c = mix(self.th.muted, self.th.accent, f); self.icon(icon, r.x + 22.0, r.cy(), 17.0, c); }
        let shown: String = if secret { "•".repeat(value.chars().count()) } else { value.clone() };
        let upto = |k: usize| shown.chars().take(k).collect::<String>();
        let (cx, ax) = (width(self, &upto(e.caret)), width(self, &upto(e.anchor)));
        e.scroll = if !focused { 0.0 } else { e.scroll.clamp((cx - inner.w + 4.0).max(0.0), cx.max(0.0)) };
        let base = r.cy() + size * 0.36;
        self.p.push_clip(inner.grow(2.0), 0.0);
        if focused && cx != ax { self.p.rrect(Rect::new(inner.x - e.scroll + cx.min(ax), r.cy() - size * 0.75, (cx - ax).abs(), size * 1.5), 3.0, alpha(self.th.accent, 0.35)); }
        if shown.is_empty() { let c = alpha(self.th.muted, 0.75); self.p.text_fit(inner.x, base, hint, size, W::Regular, c, Align::Left, inner.w); }
        else if focused { let c = self.th.text; self.p.text(inner.x - e.scroll, base, &shown, size, wt, c, Align::Left); }
        else { let c = self.th.text; self.p.text_fit(inner.x, base, &shown, size, wt, c, Align::Left, inner.w); }
        if focused && ((self.t - e.blink) * 1.6).fract() < 0.55 { self.p.rrect(Rect::new(inner.x - e.scroll + cx - 0.5, r.cy() - size * 0.68, 1.6, size * 1.36), 0.8, self.th.accent); }
        self.p.pop_clip();
        self.m.edits.insert(fid, e);
        enter
    }
    pub fn focus(&mut self, key: &str) { let f = id(key); self.m.focus = Some(f); self.m.edits.entry(f).or_default(); }

    // ---- scrolling: begin gives the y offset to add; end needs the content's height
    pub fn scroll_begin(&mut self, key: &str, r: Rect) -> f32 {
        let sid = id(key);
        let mut s = self.m.scrolls.get(&sid).copied().unwrap_or_default();
        if self.over(r) && self.i.wheel != 0.0 { s.to -= self.i.wheel * 90.0; }
        let k = 1.0 - (-18.0 * self.dt).exp();
        s.at += (s.to - s.at) * k;
        if (s.at - s.to).abs() < 0.3 { s.at = s.to; } else { self.m.moving = true; }
        self.m.scrolls.insert(sid, s);
        self.p.push_clip(r, 0.0);
        -s.at
    }
    pub fn scroll_end(&mut self, key: &str, r: Rect, content: f32) {
        self.p.pop_clip();
        let sid = id(key);
        let mut s = self.m.scrolls.get(&sid).copied().unwrap_or_default();
        let max = (content - r.h).max(0.0);
        if s.to > max { s.to = max; if s.at > max + 60.0 { s.at = max; } }
        if s.to < 0.0 { s.to = 0.0; }
        if max > 0.5 {
            let len = (r.h * r.h / content).max(36.0);
            let y = r.y + (r.h - len) * (s.at / max).clamp(0.0, 1.0);
            let bar = Rect::new(r.right() - 9.0, y, 6.0, len);
            let (over, held, _) = self.press(sub(sid, 7), Rect::new(r.right() - 12.0, r.y, 12.0, r.h));
            if held {
                let my = self.mouse().1;
                let g = *s.drag.get_or_insert_with(|| if bar.contains(bar.x + 1.0, my) { my - bar.y } else { len / 2.0 });
                s.to = ((my - g - r.y) / (r.h - len).max(1.0)).clamp(0.0, 1.0) * max;
                s.at = s.to;
            } else { s.drag = None; }
            let a = self.anim(sub(sid, 8), if over || held { 0.45 } else if self.over(r) { 0.2 } else { 0.1 }, 12.0);
            self.p.rrect(bar, 3.0, rgba(0xffffff, a));
        }
        self.m.scrolls.insert(sid, s);
    }
    /// after scroll_end: keep its last line in view
    pub fn scroll_to_end(&mut self, key: &str, r: Rect, content: f32) { let s = self.m.scrolls.entry(id(key)).or_default(); s.to = (content - r.h).max(0.0); }
    pub fn scroll_reset(&mut self, key: &str) { self.m.scrolls.remove(&id(key)); }
    pub fn at_end(&self, key: &str, r: Rect, content: f32) -> bool { self.m.scrolls.get(&id(key)).map_or(true, |s| s.to >= content - r.h - 30.0) }

    /// a dimmed screen and a box in its middle; gives the box, on a new layer (pop_layer after). `open` 0..1
    pub fn modal(&mut self, key: &str, w: f32, h: f32) -> (Rect, bool) {
        self.push_layer();
        let k = self.enter(id(key), 0.0, 5.5);
        let all = Rect::new(0.0, 0.0, self.w, self.h);
        self.p.rrect(all, 0.0, rgba(0x000000, 0.62 * k));
        let r = Rect::new((self.w - w) / 2.0, (self.h - h) / 2.0 + (1.0 - k) * 24.0, w, h);
        let out = self.live() && self.i.pressed && !r.contains(self.i.mx, self.i.my);
        self.p.shadow(r.dy(14.0), 18.0, 46.0, rgba(0, 0.55 * k));
        self.p.rrect(r, 18.0, alpha(mix(alpha(self.th.bg, 1.0), WHITE, 0.045), k));
        self.p.stroke(r, 18.0, 1.0, alpha(self.th.line, k));
        (r, (out && k >= 1.0) || (self.live() && self.i.key(Key::Esc)))
    }

    /// the window's own buttons and the strip to move it by; gives the strip left for the app
    pub fn title_bar(&mut self, h: f32) -> Rect {
        let mut bar = Rect::new(0.0, 0.0, self.w, h);
        let mut ops = [("close", WindowOp::Close), (if self.maximized { "restore" } else { "max" }, WindowOp::Maximize), ("min", WindowOp::Minimize)].into_iter();
        for (ic, op) in &mut ops {
            let r = bar.cut_right(46.0);
            let bid = id(ic);
            let (over, _, click) = self.press(bid, r);
            let k = self.anim(bid, if over { 1.0 } else { 0.0 }, 18.0);
            self.p.rrect(r, 0.0, if ic == "close" { alpha(rgb(0xe0344a), k) } else { rgba(0xffffff, 0.10 * k) });
            let c = mix(self.th.muted, WHITE, k);
            self.icon(ic, r.cx(), r.cy(), 15.0, c);
            if over { self.m.cursor = Cursor::Arrow; }
            if click { self.m.window_op = Some(op); }
        }
        bar
    }
    /// call after the bar's own controls: the rest of it moves the window
    pub fn drag_area(&mut self, r: Rect) {
        if self.over(r) && self.m.active.is_none() && self.m.cursor == Cursor::Arrow {
            if self.i.double { self.m.window_op = Some(WindowOp::Maximize); } else if self.i.pressed { self.m.drag_window = true; }
        }
    }
    pub fn image_data(&mut self, key: u64, gen: u64, make: impl FnOnce() -> Option<(u32, u32, Vec<u8>)>) -> bool {
        if self.m.images.get(&key).map_or(false, |i| i.gen == gen) { return self.m.images[&key].w > 0; }
        let (w, h, rgba) = make().unwrap_or((0, 0, vec![]));
        self.m.images.insert(key, ImgData { w, h, rgba, gen });
        w > 0
    }
}
