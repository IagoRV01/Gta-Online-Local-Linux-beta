//! Local Online, the players' launcher: the servers of your friends, your characters on each, and one button to play.
#![cfg_attr(all(windows, not(test)), windows_subsystem = "windows")]
mod game;
mod model;
mod net;
use game::{Check, Mod};
use glo_ui::*;
use model::*;
use net::{How, Net, Status};
use std::{path::PathBuf, sync::{Arc, Mutex}, time::{Duration, Instant}};

#[derive(PartialEq, Clone)]
enum Box_ { None, Add, Edit, Char, Settings, Delete }
struct Launcher {
    dir: PathBuf, saved: Saved, net: Net, check: Arc<Mutex<Check>>, look_again: Arc<std::sync::atomic::AtomicBool>,
    sheets: Vec<Option<Sheet>>, sheets_of: (usize, Instant, String), over: Box_, lan: bool, code: String, label: String, name: String, shown: String, folder: String,
    starting: Option<Instant>, tried: Option<(String, Server)>, now: i64, shot: bool,
}
const PROTOCOL: &str = env!("PROTOCOL");
fn unix() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_secs() as i64) }
fn ago(s: i64) -> String {
    let d = (unix() - s).max(0);
    if s == 0 { return t("never", "nunca").into(); }
    match d { 0..=119 => t("just now", "ahora mismo").into(), 120..=7199 => format!("{} min", d / 60), 7200..=172_799 => format!("{} h", d / 3600), _ => format!("{} {}", d / 86400, t("days", "días")) }
}
fn weather(w: &str) -> (&'static str, &'static str) {
    match w { "RAIN" | "THUNDER" | "CLEARING" => ("rain", t("Rain", "Lluvia")), "CLOUDS" | "OVERCAST" => ("cloud", t("Cloudy", "Nublado")), "FOGGY" | "SMOG" => ("cloud", t("Haze", "Bruma")), "SNOW" | "XMAS" | "SNOWLIGHT" | "BLIZZARD" => ("cloud", t("Snow", "Nieve")), "" => ("", ""), _ => ("sun", t("Clear", "Despejado")) }
}

impl Launcher {
    fn new() -> Launcher {
        let dir = data_dir("Launcher");
        let mut saved = Saved::load(&dir);
        set_spanish(match saved.lang.as_str() { "es" => true, "en" => false, _ => system_is_spanish() });
        if saved.game_dir.is_empty() { if let Some(d) = game::find() { saved.game_dir = d.to_string_lossy().into_owned(); } }
        let check: Arc<Mutex<Check>> = Default::default();
        let look_again = Arc::new(std::sync::atomic::AtomicBool::new(true));
        let mut l = Launcher { net: Net::new(dir.clone()), dir, saved, check, look_again, sheets: vec![], sheets_of: (99, Instant::now(), String::new()), over: Box_::None, lan: false, code: String::new(), label: String::new(), name: String::new(), shown: String::new(), folder: String::new(), starting: None, tried: None, now: unix(), shot: std::env::var_os("GLO_SHOT").is_some() };
        l.import();
        l.keep();
        l.watch_game();
        l
    }
    /// the game's folder is looked at away from the picture: files are compared, processes listed
    fn watch_game(&self) {
        let (c, again, dir) = (self.check.clone(), self.look_again.clone(), Arc::new(Mutex::new(PathBuf::new())));
        let d2 = dir.clone();
        DIR.get_or_init(|| d2);
        *dir.lock().unwrap() = self.saved.game_dir.clone().into();
        std::thread::spawn(move || {
            let mut full = Instant::now() - Duration::from_secs(99);
            loop {
                if again.swap(false, std::sync::atomic::Ordering::Relaxed) || full.elapsed() > Duration::from_secs(60) {
                    full = Instant::now();
                    let d = dir.lock().unwrap().clone();
                    let mut n = if d.as_os_str().is_empty() { Check::default() } else { Check::of(&d) };
                    n.running = game::running();
                    *c.lock().unwrap() = n;
                } else { let r = game::running(); c.lock().unwrap().running = r; }
                for _ in 0..16 { std::thread::sleep(Duration::from_millis(250)); if again.load(std::sync::atomic::Ordering::Relaxed) { break; } }
            }
        });
    }
    fn recheck(&self) { if let Some(d) = DIR.get() { *d.lock().unwrap() = self.saved.game_dir.clone().into(); } self.look_again.store(true, std::sync::atomic::Ordering::Relaxed); }
    fn keep(&mut self) { self.saved.save(&self.dir); self.net.watch(&self.saved.servers); self.sheets_of.0 = 99; }
    /// who already played finds the servers the mod knew, with the characters on them
    fn import(&mut self) {
        if self.saved.imported || self.saved.game_dir.is_empty() { return; }
        let lo = PathBuf::from(&self.saved.game_dir).join("LocalOnline");
        let Ok(c) = std::fs::read_to_string(lo.join("client.toml")) else { return };
        self.saved.imported = true;
        let val = |k: &str| c.lines().find_map(|l| l.trim().strip_prefix(k).and_then(|l| l.trim_start().strip_prefix('=')).map(|v| v.split('#').next().unwrap().trim().trim_matches('"').to_string())).unwrap_or_default();
        let name = val("name");
        if name_ok(&name) && name != "Player" { self.saved.player = name.clone(); }
        if lo.join("cache/character.json").is_file() && !self.saved.servers.iter().any(|s| !s.invite()) {
            self.saved.servers.push(Server { address: format!("{}:{}", val("address"), val("port")), chars: vec![Char { name: name.clone(), cache: "cache".into() }], tint: 0.0, ..Default::default() });
        }
        if let Some(i) = std::fs::read_to_string(lo.join("invite.txt")).ok().and_then(|t| find_code(&t)) {
            if !self.saved.servers.iter().any(|s| s.code == i) {
                let mut s = Server { code: i, tint: 1.0, ..Default::default() };
                let cache = s.new_cache(&name);
                if lo.join(&cache).join("character.json").is_file() { s.chars.push(Char { name, cache }); }
                self.saved.servers.push(s);
            }
        }
    }
    fn lo(&self) -> PathBuf { PathBuf::from(&self.saved.game_dir).join("LocalOnline") }
    fn refresh(&mut self) {
        let sel = self.saved.selected;
        let Some(s) = self.saved.servers.get(sel) else { self.sheets.clear(); return };
        if self.sheets_of.0 == sel && self.sheets_of.1.elapsed() < Duration::from_secs(4) && self.sheets_of.2 == net::key(s) { return; }
        self.sheets = s.chars.iter().map(|c| Sheet::read(&self.lo().join(&c.cache))).collect();
        self.sheets_of = (sel, Instant::now(), net::key(s));
    }
    fn open(&mut self, b: Box_) {
        self.over = b;
        if let Some(s) = self.saved.servers.get(self.saved.selected) { self.label = s.label.clone(); self.shown = if s.invite() { s.code.clone() } else { s.address.clone() }; }
    }

    // ---- the list
    fn list(&mut self, ui: &mut Ui, mut r: Rect) {
        let head = r.cut_top(34.0);
        ui.label(head.x + 4.0, head.y + 16.0, t("Servers", "Servidores"));
        let add = r.cut_bottom(58.0);
        if ui.button("add", Rect::new(add.x, add.y + 10.0, add.w, 48.0), "plus", t("Add a server", "Añadir servidor"), Kind::Normal) { self.start_add(ui); }
        let y0 = ui.scroll_begin("list", r);
        let mut y = r.y + y0;
        let (mut pick, n) = (None, self.saved.servers.len());
        for i in 0..n {
            let s = &self.saved.servers[i];
            let st = self.net.of(s);
            let c = Rect::new(r.x, y, r.w, 82.0);
            let k = ui.enter(sub(id("card"), i as u64), i as f32 * 0.05, 5.0);
            let bid = sub(id("server"), i as u64);
            let (over, _, click) = ui.press(bid, c);
            let on = i == self.saved.selected;
            let h = ui.anim(bid, if on { 1.0 } else if over { 0.45 } else { 0.0 }, 14.0);
            let c = Rect::new(c.x - (1.0 - k) * 30.0, c.y, c.w, c.h);
            let hue = hue_of(s.tint);
            ui.p.rrect(c, 14.0, alpha(mix(ui.th.panel, alpha(hue, 0.30), h * 0.8), k));
            ui.p.stroke(c, 14.0, 1.0, alpha(mix(ui.th.line, alpha(hue, 0.9), h), k));
            let av = Rect::new(c.x + 12.0, c.y + 14.0, 54.0, 54.0);
            ui.p.push_clip(av, 12.0);
            ui.p.scene(Rect::new(av.x - 6.0, av.y - 4.0, 74.0, 62.0), 0.0, ui.t * 0.5, 0.0, 0.0, s.tint, i as f32 * 3.7 + 1.0, k);
            ui.p.pop_clip();
            ui.p.stroke(av, 12.0, 1.0, rgba(0xffffff, 0.18 * k));
            let x = av.right() + 13.0;
            let name = s.name();
            let star = s.star;
            let end = c.right() - if star { 34.0 } else { 14.0 };
            ui.fit(x, c.y + 31.0, &name, 15.5, W::Bold, alpha(WHITE, k), end - x);
            if star { ui.icon("starfull", c.right() - 20.0, c.y + 26.0, 13.0, alpha(hue, k)); }
            let (dot, text) = state_line(&st, ui.th);
            ui.dot(x + 5.0, c.y + 53.0, alpha(dot, k), st.how == How::On);
            let mut e = x + 17.0;
            e += ui.fit(e, c.y + 57.5, &text, 12.5, W::Medium, alpha(ui.th.muted, k), end - e - 4.0) + 10.0;
            if st.how == How::On { let (p, m) = (st.info["players"].as_array().map_or(0, Vec::len), st.info["max"].as_i64().unwrap_or(0)); if p > 0 { ui.icon("users", e + 6.0, c.y + 53.0, 13.0, alpha(hue, k)); ui.text(e + 17.0, c.y + 57.5, &if m > 0 { format!("{p}/{m}") } else { p.to_string() }, 12.5, W::Bold, alpha(hue, k)); } }
            if click { pick = Some(i); }
            y += 92.0;
        }
        ui.scroll_end("list", r, n as f32 * 92.0);
        if let Some(i) = pick { if i != self.saved.selected { self.saved.selected = i; self.keep(); ui.forget(id("page")); } }
    }

    // ---- the chosen server
    fn page(&mut self, ui: &mut Ui, mut r: Rect, c: &Check) {
        let s = self.saved.servers[self.saved.selected].clone();
        let st = self.net.of(&s);
        let k = ui.enter(id("page"), 0.0, 4.5);
        let hue = hue_of(s.tint);
        let th = ui.th;
        let slide = (1.0 - k) * 18.0;
        // its name and how it is
        let (dot, text) = state_line(&st, th);
        let mut x = r.x;
        let y = r.y + 14.0;
        let mut chip = |ui: &mut Ui, ic: &str, text: &str, col: Col| {
            if text.is_empty() { return; }
            let w = ui.p.measure(text, 12.5, W::Semibold) + 40.0;
            let b = Rect::new(x, y - 14.0, w, 28.0);
            ui.p.rrect(b, 14.0, rgba(0x0a0612, 0.55 * k));
            ui.p.stroke(b, 14.0, 1.0, alpha(th.line, k));
            if ic == "dot" { ui.dot(b.x + 16.0, b.cy(), alpha(col, k), st.how == How::On); } else { ui.icon(ic, b.x + 17.0, b.cy(), 14.0, alpha(col, k)); }
            ui.text(b.x + 28.0, b.cy() + 4.5, text, 12.5, W::Semibold, alpha(WHITE, k * 0.95));
            x += w + 8.0;
        };
        chip(ui, "dot", &text, dot);
        if st.how == How::On {
            if s.invite() { chip(ui, if st.direct { "direct" } else { "relay" }, &format!("{} · {} ms", if st.direct { t("Direct", "Directo") } else { t("Relayed", "Por repetidor") }, st.ms), hue); } else { chip(ui, "home", t("Your network", "Tu red"), hue); }
            if let Some(h) = st.info["hour"].as_i64() { let (ic, w) = weather(st.info["weather"].as_str().unwrap_or("")); chip(ui, if ic.is_empty() { "clock" } else { ic }, &format!("{h:02}:{:02}{}{w}", st.info["minute"].as_i64().unwrap_or(0), if w.is_empty() { "" } else { " · " }), hue); }
        }
        let mut bx = r.right();
        let mut tool = |ui: &mut Ui, key: &str, ic: &str, tip: &str| { bx -= 40.0; let hit = ui.icon_button(key, Rect::new(bx, r.y - 2.0, 34.0, 34.0), ic, tip); hit };
        if tool(ui, "del", "trash", t("Remove", "Quitar")) { self.open(Box_::Delete); }
        if tool(ui, "edit", "edit", t("Edit", "Editar")) { self.open(Box_::Edit); }
        if tool(ui, "star", if s.star { "starfull" } else { "star" }, t("Favourite", "Favorito")) { self.saved.servers[self.saved.selected].star ^= true; self.sort(); self.keep(); }
        let mut size = 60.0;
        let name = s.name();
        while size > 30.0 && ui.p.measure(&name, size, W::Black) > r.w - 10.0 { size -= 4.0; }
        ui.p.text_t(r.x - 2.0 + slide, r.y + 96.0, &name, size, W::Black, alpha(WHITE, k), Align::Left, -size * 0.022);
        let motd = st.info["motd"].as_str().unwrap_or("");
        let sub_line = if !motd.is_empty() { motd.to_string() } else if s.played > 0 { format!("{} {}", t("Last played", "Última partida"), if spanish() { format!("hace {}", ago(s.played)).replace("hace ahora", "ahora") } else { ago(s.played) + if ago(s.played) == "just now" { "" } else { " ago" } }) } else if s.invite() { t("A private server over the internet", "Un servidor privado por internet").into() } else { t("A server on your network", "Un servidor de tu red").into() };
        ui.fit(r.x + slide, r.y + 126.0, &sub_line, 16.0, W::Medium, rgba(0xffffff, 0.78 * k), r.w);
        r.cut_top(150.0);
        let foot = r.cut_bottom(96.0);
        r.h -= 6.0;
        // who is in
        let people: Vec<serde_json::Value> = st.info["players"].as_array().cloned().unwrap_or_default();
        let side_w = if r.w > 760.0 { 250.0 } else { 0.0 };
        if side_w > 0.0 {
            let p = r.cut_right(side_w);
            r.cut_right(16.0);
            ui.panel(p, 16.0);
            ui.label(p.x + 18.0, p.y + 28.0, t("Playing now", "Jugando ahora"));
            if people.is_empty() {
                ui.icon("users", p.cx(), p.cy() - 8.0, 30.0, alpha(th.muted, 0.45));
                let m = match st.how { How::On if st.info["mute"] == true => t("On. It does not say who is in", "Encendido. No dice quién está"), How::On => t("Nobody yet", "Nadie todavía"), How::Asking => t("Looking…", "Buscando…"), _ => t("The server is off", "El servidor está apagado") };
                ui.text_c(p.cx(), p.cy() + 32.0, m, 13.0, W::Medium, th.muted);
            }
            let list = Rect::new(p.x + 8.0, p.y + 42.0, p.w - 12.0, p.h - 50.0);
            let y0 = ui.scroll_begin("people", list);
            for (i, q) in people.iter().enumerate() {
                let e = Rect::new(list.x, list.y + y0 + i as f32 * 52.0, list.w - 10.0, 48.0);
                let n = q["name"].as_str().unwrap_or("?");
                badge(ui, e.x + 24.0, e.cy(), 17.0, q["rank"].as_i64().unwrap_or(1), hue);
                ui.fit(e.x + 50.0, e.y + 21.0, n, 14.0, W::Semibold, WHITE, e.w - 54.0);
                let z = if q["playing"] == true { q["zone"].as_str().unwrap_or("") } else { t("Coming in", "Entrando") };
                ui.fit(e.x + 50.0, e.y + 38.0, z, 12.0, W::Regular, th.muted, e.w - 54.0);
            }
            ui.scroll_end("people", list, people.len() as f32 * 52.0);
        }
        self.characters(ui, r, &s, hue, k);
        self.footer(ui, foot, &s, &st, c, hue);
    }
    fn characters(&mut self, ui: &mut Ui, r: Rect, s: &Server, hue: Col, k: f32) {
        let th = ui.th;
        let (cw, gap) = (212.0f32, 14.0);
        let ch = r.h.min(if (s.chars.len() + 1) as f32 * 226.0 <= r.w + 100.0 { 410.0 } else { 330.0 });
        let per = ((r.w + gap) / (cw + gap)).floor().max(1.0) as usize;
        let n = s.chars.len() + 1;
        let cw = ((r.w + gap) / per.min(n.max(per)) as f32 - gap).min(236.0);
        let area = Rect::new(r.x - 4.0, r.y - 4.0, r.w + 8.0, r.h + 8.0);
        let y0 = ui.scroll_begin("chars", area);
        let (mut pick, mut drop, mut new) = (None, None, false);
        for i in 0..n {
            let c = Rect::new(r.x + (i % per) as f32 * (cw + gap), r.y + y0 + (i / per) as f32 * (ch + gap), cw, ch);
            let e = ui.enter(sub(id("page-char"), (self.saved.selected * 50 + i) as u64), 0.08 + i as f32 * 0.06, 5.0);
            let c = c.dy((1.0 - e) * 26.0);
            let bid = sub(id("char"), i as u64);
            if i == s.chars.len() {   // a new one
                let c = Rect::new(c.x, c.y, if i % per == 0 { cw } else { cw.min(150.0) }, c.h);
                let (over, _, click) = ui.press(bid, c);
                let h = ui.anim(bid, if over { 1.0 } else { 0.0 }, 14.0);
                ui.p.rrect(c, 16.0, rgba(0x0a0612, (0.38 + 0.2 * h) * e));
                ui.p.stroke(c, 16.0, 1.2, alpha(mix(th.line, hue, h), e));
                ui.p.circle(c.cx(), c.cy() - 14.0, 25.0, alpha(hue, (0.14 + 0.2 * h) * e));
                ui.icon("plus", c.cx(), c.cy() - 14.0, 22.0, alpha(WHITE, e));
                ui.text_c(c.cx(), c.cy() + 34.0, t("New character", "Nuevo personaje"), 13.5, W::Semibold, alpha(WHITE, 0.9 * e));
                if click { new = true; }
                continue;
            }
            let (over, _, click) = ui.press(bid, c);
            let on = i == s.at.min(s.chars.len() - 1);
            let h = ui.anim(bid, if on { 1.0 } else if over { 0.4 } else { 0.0 }, 14.0);
            let sheet = self.sheets.get(i).cloned().flatten();
            if on { ui.p.shadow(c, 16.0, 26.0, alpha(hue, 0.35 * e)); }
            ui.p.rrect(c, 16.0, rgba(0x0c0814, 0.86 * e));
            // the picture the game took of it, else its shape against the city
            let pic = Rect::new(c.x, c.y, c.w, c.h - 118.0);
            ui.p.push_clip(Rect::new(pic.x, pic.y, pic.w, pic.h + 16.0), 16.0);   // the card's round corners at the top, a straight cut under it
            ui.p.scene(Rect::new(pic.x - 90.0, pic.y - 60.0, pic.w + 180.0, pic.h + 90.0), 0.0, ui.t * 0.6 + i as f32 * 40.0, 0.0, 0.0, s.tint, 5.0 + i as f32 * 2.0, 0.85 * e);
            let key = sub(id("portrait"), hash(&s.chars[i].cache));
            let has = match sheet.as_ref().and_then(|s| s.portrait.clone()) { Some((p, stamp)) => ui.image_data(key, stamp, || bmp(&p)), None => false };
            if has {   // it fills the card without stretching: the head stays, the waist may go
                let k = 0.775 * pic.h / pic.w;
                ui.p.image(key, pic, 0.0, if k < 1.0 { [0.0, 0.0, 1.0, k] } else { [0.5 - 0.5 / k, 0.0, 0.5 + 0.5 / k, 1.0] }, e);
            } else { bust(ui, pic, sheet.as_ref(), &s.chars[i].name, hue, e); }
            ui.p.rrect_v(Rect::new(pic.x, pic.bottom() - 70.0, pic.w, 70.0), 0.0, rgba(0x0c0814, 0.0), rgba(0x0c0814, 0.95 * e));
            ui.p.rrect(Rect::new(pic.x, pic.bottom(), pic.w, 17.0), 0.0, rgba(0x0c0814, 0.95 * e));
            ui.p.pop_clip();
            ui.p.stroke(c, 16.0, if on { 2.0 } else { 1.0 }, alpha(mix(th.line, hue, h), e));
            let (x, w) = (c.x + 16.0, c.w - 32.0);
            let y = pic.bottom();
            let name = if let Some(s) = &sheet { if s.name.is_empty() { self.saved.servers[self.saved.selected].chars[i].name.clone() } else { s.name.clone() } } else { s.chars[i].name.clone() };
            ui.fit(x, y + 6.0, &name, 20.0, W::Bold, alpha(WHITE, e), w - 44.0);
            match &sheet {
                Some(d) => {
                    badge(ui, c.right() - 30.0, y - 2.0, 18.0, d.rank(), hue);
                    ui.meter(Rect::new(x, y + 18.0, w, 4.0), d.progress(), hue);
                    ui.icon("money", x + 7.0, y + 41.0, 15.0, alpha(th.ok, e));
                    ui.fit(x + 22.0, y + 46.0, &format!("${}", thousands(d.wallet + d.bank)), 14.5, W::Bold, alpha(th.ok, e), w - 22.0);
                    let row = [("clock", if d.seconds >= 3600 { format!("{} h", d.seconds / 3600) } else { format!("{} min", d.seconds / 60) }), ("home", d.homes.to_string()), ("car", d.cars.to_string())];
                    let mut rx = x;
                    for (ic, v) in row { ui.icon(ic, rx + 7.0, y + 70.0, 14.0, alpha(th.muted, e)); rx += 19.0 + ui.text(rx + 19.0, y + 74.5, &v, 13.0, W::Semibold, alpha(WHITE, 0.85 * e)) + 13.0; }
                    ui.fit(x, y + 99.0, &if !d.place.is_empty() { format!("{} · {}", d.place, ago(d.saved)) } else { format!("{} {}", t("Saved", "Guardado"), if spanish() { format!("hace {}", ago(d.saved)).replace("hace ahora", "ahora") } else { ago(d.saved) }) }, 11.5, W::Medium, alpha(th.muted, 0.8 * e), w);
                }
                None => { ui.para(x, y + 34.0, t("Not made yet: you create it the first time you go in.", "Aún sin crear: lo haces la primera vez que entres."), 12.5, alpha(th.muted, e), w, 3); }
            }
            if over && s.chars.len() > 1 { if ui.icon_button("drop", Rect::new(c.right() - 38.0, c.y + 8.0, 30.0, 30.0), "x", t("Take off the list", "Quitar de la lista")) { drop = Some(i); } else if click { pick = Some(i); } } else if click { pick = Some(i); }
        }
        ui.scroll_end("chars", area, ((n + per - 1) / per) as f32 * (ch + gap) - gap + 8.0);
        let _ = k;
        let sel = self.saved.selected;
        if let Some(i) = drop { let s = &mut self.saved.servers[sel]; s.chars.remove(i); s.at = 0; self.keep(); ui.toast(Kind::Normal, t("Off the list. The character stays saved on the server.", "Fuera de la lista. El personaje sigue guardado en el servidor.")); }
        else if let Some(i) = pick { self.saved.servers[sel].at = i; self.keep(); }
        if new { self.name = if s.chars.is_empty() { self.saved.player.clone() } else { String::new() }; self.over = Box_::Char; ui.focus("char-name"); }
    }
    fn footer(&mut self, ui: &mut Ui, r: Rect, s: &Server, st: &Status, c: &Check, hue: Col) {
        let th = ui.th;
        ui.panel(r, 18.0);
        let play = Rect::new(r.right() - 254.0, r.y + 14.0, 240.0, r.h - 28.0);
        let old = st.info["protocol"].as_i64().filter(|p| st.how == How::On && p.to_string() != PROTOCOL);
        // what is missing, in the order it is put right
        let launching = self.starting.map_or(false, |t| t.elapsed() < Duration::from_secs(90)) && !c.running;
        #[derive(PartialEq)] enum Do { Find, Hook, Install, Play, Wait, Create }
        let (doit, ic, label, line, sub_): (Do, &str, &str, String, String) =
            if !c.found { (Do::Find, "folder", t("FIND GTA V", "BUSCAR GTA V"), t("Where is GTA V?", "¿Dónde está GTA V?").into(), if c.enhanced { t("That is the Enhanced edition: the mod needs GTA V Legacy.", "Esa es la edición Enhanced: el mod necesita GTA V Legacy.").into() } else { t("Choose the folder of GTA V Legacy, once.", "Elige la carpeta de GTA V Legacy, solo una vez.").into() }) }
            else if c.running { (Do::Wait, "game", t("PLAYING", "JUGANDO"), t("GTA V is open", "GTA V está abierto").into(), t("Have fun. The launcher rests meanwhile.", "Pásalo bien. El lanzador descansa mientras.").into()) }
            else if launching { (Do::Wait, "game", t("OPENING…", "ABRIENDO…"), t("GTA V is on its way", "GTA V está arrancando").into(), t("It takes a minute, then you go straight in.", "Tarda un minuto y entras directamente.").into()) }
            else if !c.hook || !(c.loader || c.off) { (Do::Hook, "download", "SCRIPT HOOK V", t("One piece is missing: Script Hook V", "Falta una pieza: Script Hook V").into(), t("Its author does not let others hand it out: get it from its page and drop the zip's bin files here.", "Su autor no deja repartirlo: bájalo de su página y copia ScriptHookV.dll y dinput8.dll junto a GTA5.exe.").into()) }
            else if c.state != Mod::Ready { (Do::Install, "download", if c.state == Mod::Old { t("UPDATE", "ACTUALIZAR") } else { t("INSTALL", "INSTALAR") }, if c.state == Mod::Old { t("There is a newer mod in this launcher", "Este lanzador trae un mod más nuevo").into() } else { t("The mod is not in GTA V yet", "El mod aún no está en GTA V").into() }, t("One click. Your settings and characters stay.", "Un clic. Tus ajustes y personajes se quedan.").into()) }
            else if s.chars.is_empty() { (Do::Create, "user", t("CREATE", "CREAR"), t("Choose your name here", "Elige tu nombre aquí").into(), t("Each server keeps its own characters.", "Cada servidor guarda sus propios personajes.").into()) }
            else { (Do::Play, "play", t("PLAY", "JUGAR"), format!("{} {}", t("Ready to go in as", "Listo para entrar como"), s.char().map_or("", |c| &c.name)), match (st.how, old) {
                (_, Some(p)) => format!("{} (v{p} / v{PROTOCOL})", t("Careful: the server has another version of the mod", "Ojo: el servidor lleva otra versión del mod")),
                (How::On, _) => t("GTA V opens and you go straight into the server.", "Se abre GTA V y entras directamente al servidor.").into(),
                (How::Refused, _) => why(&st.why).to_string(),
                (How::Asking, _) => t("Looking for the server…", "Buscando el servidor…").into(),
                _ => t("The server looks off: ask its host to turn it on.", "El servidor parece apagado: pide a quien lo tiene que lo encienda.").into() }) };
        let warn = matches!(doit, Do::Play) && (old.is_some() || matches!(st.how, How::Off | How::Refused));
        ui.p.circle(r.x + 45.0, r.cy(), 25.0, alpha(if warn { th.warn } else { hue }, 0.16));
        ui.icon(if warn { "warn" } else if doit == Do::Play { "check" } else { ic }, r.x + 45.0, r.cy(), 22.0, if warn { th.warn } else { hue });
        let gx = if s.invite() || st.how == How::On { 156.0 } else { 0.0 };
        let w = play.x - r.x - 100.0 - gx;
        ui.fit(r.x + 86.0, r.cy() - 5.0, &line, 17.0, W::Bold, WHITE, w);
        ui.para(r.x + 86.0, r.cy() + 17.0, &sub_, 13.0, if warn { th.warn } else { th.muted }, w, 2);
        if gx > 0.0 && ui.button_on("godeye", Rect::new(play.x - 146.0, r.cy() - 22.0, 132.0, 44.0), "eye", "GodEye", Kind::Normal, st.how == How::On) {
            self.net.godeye(s, s.char().map_or(self.saved.player.as_str(), |c| &c.name));
            ui.toast(Kind::Normal, t("Opening the server's live map…", "Abriendo el mapa en vivo del servidor…"));
        }
        if ui.button_on("play", play, ic, label, Kind::Primary, doit != Do::Wait) || (doit == Do::Play && self.over == Box_::None && ui.m.focus.is_none() && ui.i.key(Key::Enter)) {
            match doit {
                Do::Find => { self.folder = self.saved.game_dir.clone(); self.over = Box_::Settings; }
                Do::Hook => open("http://www.dev-c.com/gtav/scripthookv/"),
                Do::Install => self.install(ui),
                Do::Create => { self.name = self.saved.player.clone(); self.over = Box_::Char; ui.focus("char-name"); }
                Do::Play => match game::play(c, s, &self.saved, unix()) {
                    Ok(()) => { self.starting = Some(Instant::now()); self.saved.servers[self.saved.selected].played = unix(); self.keep(); self.recheck(); }
                    Err(e) => ui.toast(Kind::Danger, e),
                },
                Do::Wait => {}
            }
        }
    }
    fn install(&mut self, ui: &mut Ui) {
        match game::install(&PathBuf::from(&self.saved.game_dir)) { Ok(_) => ui.toast(Kind::Primary, t("The mod is in. You can play.", "El mod está puesto. Ya puedes jugar.")), Err(e) => ui.toast(Kind::Danger, e) }
        self.recheck();
    }
    fn sort(&mut self) {
        let cur = self.saved.servers.get(self.saved.selected).map(net::key);
        self.saved.servers.sort_by_key(|s| !s.star);
        if let Some(k) = cur { self.saved.selected = self.saved.servers.iter().position(|s| net::key(s) == k).unwrap_or(0); }
    }

    // ---- the boxes over the page
    fn start_add(&mut self, ui: &mut Ui) { self.code.clear(); self.label.clear(); self.name = self.saved.player.clone(); self.tried = None; self.lan = false; self.over = Box_::Add; ui.focus("code"); ui.m.want_paste = true; }
    fn boxes(&mut self, ui: &mut Ui, c: &Check) {
        let th = ui.th;
        let was = self.over.clone();
        match was {
            Box_::None => {}
            Box_::Add => {
                if let Some(p) = ui.m.paste.clone() { if self.code.is_empty() { if let Some(c) = find_code(&p) { self.code = c; ui.m.paste = None; } else if ui.m.focus == Some(id("code")) && !ui.i.key(Key::Paste) && !self.pasted(ui) { ui.m.paste = None; } } }
                let (r, out) = ui.modal("add-box", 560.0, 470.0);
                let (x, w) = (r.x + 32.0, r.w - 64.0);
                ui.text(x, r.y + 48.0, t("Add a server", "Añadir un servidor"), 25.0, W::Black, WHITE);
                if ui.icon_button("add-x", Rect::new(r.right() - 48.0, r.y + 16.0, 32.0, 32.0), "x", "") || out { self.over = Box_::None; }
                if let Some(i) = ui.segments("add-how", Rect::new(x, r.y + 68.0, w, 40.0), &[t("Invite code", "Código de invitación"), t("My home network", "Mi red de casa")], self.lan as usize) { self.lan = i == 1; self.code.clear(); ui.focus("code"); }
                let hint = if self.lan { "192.168.1.10" } else { "GTAO-…" };
                let mut code = std::mem::take(&mut self.code);
                let go = ui.field("code", Rect::new(x, r.y + 126.0, w, 50.0), &mut code, hint, if self.lan { "server" } else { "link" });
                if !self.lan { if let Some(c) = find_code(&code) { if c != code { code = c; } } }   // a whole chat message pasted: only its code stays
                self.code = code;
                let given = self.code.trim().to_string();
                let s = if given.is_empty() { None } else if self.lan { game::split_address(&given).map(|(h, p)| Server { address: format!("{h}:{p}"), ..Default::default() }) } else { given.parse::<gta_link::code::Invite>().ok().map(|i| Server { code: i.to_string(), ..Default::default() }) };
                let card = Rect::new(x, r.y + 190.0, w, 92.0);
                ui.p.rrect(card, 14.0, rgba(0xffffff, 0.045));
                match &s {
                    None => {
                        let m = if given.is_empty() { if self.lan { t("The address of the PC that has the server.", "La dirección del PC que tiene el servidor.") } else { t("Copy the message your friend sent you: the code is found by itself.", "Copia el mensaje que te mandó tu amigo: el código se encuentra solo.") } } else { t("That is not a whole code: copy it again.", "Ese código no está completo: cópialo otra vez.") };
                        ui.icon(if given.is_empty() { "paste" } else { "warn" }, card.x + 34.0, card.cy(), 24.0, if given.is_empty() { th.muted } else { th.warn });
                        ui.para(card.x + 66.0, card.cy() - 2.0, m, 14.0, th.muted, card.w - 84.0, 2);
                    }
                    Some(n) => {
                        let mut all = self.saved.servers.clone();
                        all.push(n.clone());
                        self.net.watch(&all);
                        let st = self.net.of(n);
                        let hue = th.accent;
                        ui.p.push_clip(Rect::new(card.x, card.y, 92.0, 92.0), 14.0);
                        ui.p.scene(Rect::new(card.x - 20.0, card.y - 8.0, 140.0, 108.0), 0.0, ui.t, 0.0, 0.0, 0.0, 2.0, 1.0);
                        ui.p.pop_clip();
                        if st.how == How::Asking { let a = ui.t * 5.0; ui.p.arc(card.x + 46.0, card.cy(), 17.0, 3.0, a, 1.9, WHITE); ui.m.moving = true; } else { ui.icon(if st.how == How::On { "check" } else { "server" }, card.x + 46.0, card.cy(), 30.0, WHITE); }
                        let name = st.info["name"].as_str().unwrap_or(if self.lan { given.as_str() } else { t("A friend's server", "Servidor de un amigo") });
                        ui.fit(card.x + 110.0, card.y + 40.0, name, 19.0, W::Bold, WHITE, card.w - 124.0);
                        let (dot, text) = state_line(&st, th);
                        ui.dot(card.x + 115.0, card.y + 62.0, dot, st.how == How::On);
                        let people = st.info["players"].as_array().map_or(0, Vec::len);
                        ui.fit(card.x + 128.0, card.y + 66.5, &if st.how == How::On && people > 0 { format!("{text} · {people} {}", t("playing", "jugando")) } else { text }, 13.0, W::Medium, if st.how == How::On { hue } else { th.muted }, card.w - 140.0);
                    }
                }
                ui.label(x + 2.0, r.y + 308.0, t("Your name there", "Tu nombre allí"));
                let mut v = std::mem::take(&mut self.name);
                let go = ui.field("add-name", Rect::new(x, r.y + 318.0, w, 46.0), &mut v, t("2 to 24 letters or numbers", "De 2 a 24 letras o números"), "user") || go;
                self.name = v;
                let ok = s.is_some() && name_ok(self.name.trim());
                if ui.button_on("add-ok", Rect::new(x, r.bottom() - 82.0, w, 52.0), "plus", t("Add", "Añadir"), Kind::Primary, ok) || (go && ok) {
                    let mut s = s.unwrap();
                    let name = self.name.trim().to_string();
                    let same = self.saved.servers.iter().position(|o| if s.invite() { o.invite() && o.id() == s.id() } else { o.address == s.address });
                    let at = match same {
                        Some(i) => { if s.invite() { self.saved.servers[i].code = s.code; } i }   // the host renewed the code: the same server, its characters stay
                        None => { let st = self.net.of(&s); s.known = st.info["name"].as_str().unwrap_or("").into(); s.tint = (self.saved.servers.len() % 4) as f32; self.saved.servers.push(s); self.saved.servers.len() - 1 }
                    };
                    self.add_char(at, &name);
                    self.saved.selected = at;
                    self.sort();
                    self.over = Box_::None;
                    ui.forget(id("page"));
                }
            }
            Box_::Char => {
                let (r, out) = ui.modal("char-box", 480.0, 286.0);
                let (x, w) = (r.x + 32.0, r.w - 64.0);
                ui.text(x, r.y + 48.0, t("A new character", "Un personaje nuevo"), 24.0, W::Black, WHITE);
                ui.para(x, r.y + 76.0, t("Its name on this server. You choose its face and clothes in the game.", "Su nombre en este servidor. La cara y la ropa las eliges en el juego."), 13.5, th.muted, w, 2);
                let mut v = std::mem::take(&mut self.name);
                let go = ui.field("char-name", Rect::new(x, r.y + 122.0, w, 48.0), &mut v, t("2 to 24 letters or numbers", "De 2 a 24 letras o números"), "user");
                self.name = v;
                let n = self.name.trim().to_string();
                let ok = name_ok(&n);
                if ui.button("char-no", Rect::new(x, r.bottom() - 74.0, 130.0, 46.0), "", t("Cancel", "Cancelar"), Kind::Normal) || out { self.over = Box_::None; }
                if ui.button_on("char-ok", Rect::new(x + 142.0, r.bottom() - 74.0, w - 142.0, 46.0), "check", t("Create", "Crear"), Kind::Primary, ok) || (go && ok) { let at = self.saved.selected; self.add_char(at, &n); self.over = Box_::None; }
            }
            Box_::Edit => {
                let sel = self.saved.selected;
                let invite = self.saved.servers[sel].invite();
                let (r, out) = ui.modal("edit-box", 540.0, 420.0);
                let (x, w) = (r.x + 32.0, r.w - 64.0);
                ui.text(x, r.y + 48.0, t("Edit the server", "Editar el servidor"), 24.0, W::Black, WHITE);
                ui.label(x + 2.0, r.y + 84.0, t("Name on your list", "Nombre en tu lista"));
                let known = self.saved.servers[sel].known.clone();
                let mut v = std::mem::take(&mut self.label);
                ui.field_x("edit-label", Rect::new(x, r.y + 94.0, w, 46.0), &mut v, if known.is_empty() { t("Its own name", "Su propio nombre") } else { &known }, "edit", false, 40, W::Medium);
                self.label = v;
                ui.label(x + 2.0, r.y + 170.0, if invite { t("Invite code", "Código de invitación") } else { t("Address", "Dirección") });
                let mut v = std::mem::take(&mut self.shown);
                ui.field("edit-code", Rect::new(x, r.y + 180.0, w, 46.0), &mut v, "", if invite { "link" } else { "server" });
                self.shown = v;
                ui.label(x + 2.0, r.y + 256.0, t("Sky", "Cielo"));
                for i in 0..4 {
                    let b = Rect::new(x + i as f32 * (w / 4.0), r.y + 266.0, w / 4.0 - 10.0, 56.0);
                    let bid = sub(id("sky"), i);
                    let (over, _, click) = ui.press(bid, b);
                    ui.p.push_clip(b, 12.0);
                    ui.p.scene(Rect::new(b.x - 10.0, b.y - 14.0, b.w + 20.0, 84.0), 0.0, ui.t, 0.0, 0.0, i as f32, i as f32 * 3.0, 1.0);
                    ui.p.pop_clip();
                    let on = self.saved.servers[sel].tint == i as f32;
                    ui.p.stroke(b, 12.0, if on { 2.5 } else { 1.0 }, if on { WHITE } else if over { rgba(0xffffff, 0.6) } else { th.line });
                    if click { self.saved.servers[sel].tint = i as f32; }
                }
                let fixed = if invite { find_code(&self.shown).filter(|c| c.parse::<gta_link::code::Invite>().is_ok()) } else { game::split_address(&self.shown).map(|(h, p)| format!("{h}:{p}")) };
                if ui.button_on("edit-ok", Rect::new(x, r.bottom() - 74.0, w, 48.0), "check", t("Done", "Hecho"), Kind::Primary, fixed.is_some()) || out {
                    let s = &mut self.saved.servers[sel];
                    s.label = self.label.trim().into();
                    if let Some(f) = fixed { if invite { s.code = f } else { s.address = f } }
                    self.keep();
                    self.over = Box_::None;
                }
            }
            Box_::Delete => {
                let s = self.saved.servers[self.saved.selected].clone();
                let (r, out) = ui.modal("delete-box", 460.0, 236.0);
                let (x, w) = (r.x + 32.0, r.w - 64.0);
                ui.fit(x, r.y + 48.0, &format!("{} {}?", t("Remove", "¿Quitar"), s.name()), 22.0, W::Black, WHITE, w);
                ui.para(x, r.y + 80.0, t("It leaves your list. Your characters stay on the server and in the game's folder: add its code again and they come back.", "Sale de tu lista. Tus personajes siguen en el servidor y en la carpeta del juego: si vuelves a añadir su código, vuelven."), 13.5, th.muted, w, 3);
                if ui.button("del-no", Rect::new(x, r.bottom() - 72.0, w / 2.0 - 6.0, 46.0), "", t("Keep it", "Dejarlo"), Kind::Normal) || out { self.over = Box_::None; }
                if ui.button("del-ok", Rect::new(x + w / 2.0 + 6.0, r.bottom() - 72.0, w / 2.0 - 6.0, 46.0), "trash", t("Remove", "Quitar"), Kind::Danger) { self.saved.servers.remove(self.saved.selected); self.saved.selected = 0; self.keep(); self.over = Box_::None; }
            }
            Box_::Settings => self.settings(ui, c),
        }
        if was != Box_::None { ui.pop_layer(); }
        if self.over != was { for k in ["add-box", "char-box", "edit-box", "delete-box", "settings-box"] { ui.forget(id(k)); } self.net.watch(&self.saved.servers); if self.over == Box_::None { ui.m.focus = None; } }
    }
    fn pasted(&self, _ui: &Ui) -> bool { false }
    fn add_char(&mut self, at: usize, name: &str) {
        if self.saved.player.is_empty() { self.saved.player = name.into(); }
        let s = &mut self.saved.servers[at];
        s.at = match s.chars.iter().position(|c| c.name.eq_ignore_ascii_case(name)) { Some(i) => i, None => { let cache = s.new_cache(name); s.chars.push(Char { name: name.into(), cache }); s.chars.len() - 1 } };
        self.keep();
    }
    fn settings(&mut self, ui: &mut Ui, c: &Check) {
        let th = ui.th;
        let (r, out) = ui.modal("settings-box", 640.0, 560.0);
        let (x, w) = (r.x + 32.0, r.w - 64.0);
        ui.text(x, r.y + 48.0, t("Settings", "Ajustes"), 25.0, W::Black, WHITE);
        if ui.icon_button("set-x", Rect::new(r.right() - 48.0, r.y + 16.0, 32.0, 32.0), "x", "") || out { self.over = Box_::None; }
        ui.label(x + 2.0, r.y + 84.0, t("GTA V Legacy's folder", "Carpeta de GTA V Legacy"));
        if self.folder.is_empty() { self.folder = self.saved.game_dir.clone(); }
        for f in ui.i.dropped.clone() { self.folder = if f.is_dir() { f } else { f.parent().map(|p| p.to_path_buf()).unwrap_or_default() }.to_string_lossy().into_owned(); }
        let mut v = std::mem::take(&mut self.folder);
        ui.field("folder", Rect::new(x, r.y + 94.0, w - 128.0, 46.0), &mut v, t("Write it, or drop GTA5.exe here", "Escríbela, o suelta aquí GTA5.exe"), "folder");
        self.folder = v.trim().trim_matches('"').to_string();
        if self.folder != self.saved.game_dir && std::path::Path::new(&self.folder).join("GTA5.exe").is_file() { self.saved.game_dir = self.folder.clone(); self.import(); self.keep(); self.recheck(); ui.toast(Kind::Primary, t("GTA V found.", "GTA V encontrado.")); }
        if ui.button("find", Rect::new(x + w - 118.0, r.y + 94.0, 118.0, 46.0), "search", t("Search", "Buscar"), Kind::Normal) { match game::find() { Some(d) => { self.folder = d.to_string_lossy().into_owned(); } None => ui.toast(Kind::Danger, t("GTA V Legacy was not found on this PC.", "No se encontró GTA V Legacy en este PC.")) } }
        // the pieces, one per line
        let rows = [
            (c.found, "GTA V Legacy", if c.found { match c.store { Some(game::Store::Steam) => "Steam".to_string(), Some(game::Store::Epic) => "Epic Games".into(), _ => "Rockstar".into() } } else { t("not found", "no encontrado").into() }),
            (c.hook && (c.loader || c.off), "Script Hook V", if c.hook { t("in place", "puesto").to_string() } else { t("missing: dev-c.com/gtav/scripthookv", "falta: dev-c.com/gtav/scripthookv").into() }),
            (c.state == Mod::Ready, t("The mod", "El mod"), match c.state { Mod::Ready => format!("{} (v{PROTOCOL})", t("up to date", "al día")), Mod::Old => t("another version", "otra versión").into(), Mod::Missing => t("not installed", "sin instalar").into() }),
        ];
        let mut y = r.y + 158.0;
        for (ok, a, b) in &rows {
            let l = Rect::new(x, y, w, 44.0);
            ui.p.rrect(l, 11.0, rgba(0xffffff, 0.04));
            ui.icon(if *ok { "check" } else { "warn" }, l.x + 22.0, l.cy(), 18.0, if *ok { th.ok } else { th.warn });
            ui.text(l.x + 44.0, l.cy() + 5.0, a, 14.5, W::Semibold, WHITE);
            ui.text_r(l.right() - if *a == t("The mod", "El mod") && c.found { 128.0 } else { 16.0 }, l.cy() + 5.0, b, 13.5, W::Medium, th.muted);
            if *a == t("The mod", "El mod") && c.found && ui.button("repair", Rect::new(l.right() - 116.0, l.y + 6.0, 110.0, 32.0), "", if c.state == Mod::Missing { t("Install", "Instalar") } else { t("Repair", "Reparar") }, Kind::Normal) { self.install(ui); }
            y += 50.0;
        }
        y += 12.0;
        let l = Rect::new(x, y, w, 62.0);
        ui.p.rrect(l, 11.0, rgba(0xffffff, 0.04));
        ui.text(l.x + 16.0, l.y + 27.0, t("Mods in GTA V", "Mods en GTA V"), 14.5, W::Semibold, WHITE);
        ui.fit(l.x + 16.0, l.y + 47.0, t("Off: GTA V as it came (never go into the official Online with mods on).", "Apagado: GTA V tal cual (no entres nunca en el Online oficial con mods)."), 12.5, W::Regular, th.muted, l.w - 100.0);
        if c.found && ui.toggle("mods", l.right() - 62.0, l.cy(), !c.off) { if let Err(e) = game::mods(&PathBuf::from(&self.saved.game_dir), c.off) { ui.toast(Kind::Danger, e); } self.recheck(); }
        y += 76.0;
        ui.label(x + 2.0, y + 14.0, t("Language", "Idioma"));
        if let Some(i) = ui.segments("lang", Rect::new(x, y + 24.0, 260.0, 40.0), &["Español", "English"], !spanish() as usize) { set_spanish(i == 0); self.saved.lang = if i == 0 { "es" } else { "en" }.into(); self.keep(); }
        if ui.button("data", Rect::new(x + w - 190.0, y + 24.0, 190.0, 40.0), "folder", t("Launcher's folder", "Carpeta del lanzador"), Kind::Ghost) { open_path(&self.dir); }
    }
    fn welcome(&mut self, ui: &mut Ui, r: Rect) {
        let k = ui.enter(id("welcome"), 0.1, 2.6);
        let y = r.cy() - 60.0 + (1.0 - k) * 26.0;
        ui.p.text_t(r.cx(), y - 40.0, t("YOUR FRIENDS' CITY", "LA CIUDAD DE TUS AMIGOS"), 54.0, W::Black, alpha(WHITE, k), Align::Center, -1.4);
        ui.text_c(r.cx(), y - 4.0, t("Copy the message with the code they sent you and add it here.", "Copia el mensaje con el código que te mandaron y añádelo aquí."), 17.0, W::Medium, rgba(0xffffff, 0.8 * k));
        if ui.button("first", Rect::new(r.cx() - 150.0, y + 34.0, 300.0, 62.0), "plus", t("Add my first server", "Añadir mi primer servidor"), Kind::Primary) { self.start_add(ui); }
    }
}
static DIR: std::sync::OnceLock<Arc<Mutex<PathBuf>>> = std::sync::OnceLock::new();

/// the server's sky, as a colour for its details
fn hue_of(t: f32) -> Col { let c = [rgb(0xff8a5c), rgb(0x4cc4f2), rgb(0xff5a8a), rgb(0x67d9a0)]; let i = (t.max(0.0) as usize).min(3); mix(c[i], c[(i + 1).min(3)], t.fract()) }
fn why(w: &str) -> &str {
    if !spanish() { return w; }
    match w { "This invite code no longer works: ask the host for a new one." => "Este código ya no vale: pide uno nuevo a quien tiene el servidor.", "The host does not let you in." => "Quien tiene el servidor no te deja entrar.", "The host took you out of the session." => "Te han sacado de la sesión.", _ => w }
}
fn state_line(s: &Status, th: Theme) -> (Col, String) {
    match s.how { How::Asking => (th.muted, t("Looking…", "Buscando…").into()), How::On => (th.ok, t("Online", "Encendido").into()), How::Off => (th.muted, t("Off", "Apagado").into()), How::Refused => (th.bad, t("Closed to you", "No te deja entrar").into()) }
}
/// Online's rank globe
fn badge(ui: &mut Ui, x: f32, y: f32, r: f32, rank: i64, hue: Col) {
    ui.p.circle(x, y, r, rgba(0x0a0612, 0.85));
    ui.p.circle_stroke(x, y, r, 2.0, hue);
    let s = rank.max(1).to_string();
    let size = r * match s.len() { 1 | 2 => 0.95, 3 => 0.78, _ => 0.6 };
    ui.text_c(x, y + size * 0.36, &s, size, W::Bold, WHITE);
}
/// a character with no picture yet: drawn, with its own sex, skin and hair as far as the save tells
fn bust(ui: &mut Ui, r: Rect, s: Option<&Sheet>, name: &str, hue: Col, a: f32) {
    let h = hash(name);
    let (fem, skin, hair) = s.map_or((false, 0.6, h as u32), |s| (s.female, s.skin, s.hair ^ (h as u32)));
    let color = [0x15110f, 0x2b1a12, 0x4d2c18, 0x8a5a2c, 0x1b1b22, 0x6b2318][(hair >> 3) as usize % 6];
    let cloth = [0x1d2a44, 0x3a1420, 0x24242c, 0x143a34, 0x4a3318, 0x5a1f3f][(h >> 8) as usize % 6];
    ui.p.bust(Rect::new(r.x, r.y + r.h * 0.02, r.w, r.h * 0.98), fem, (h >> 4) as u32 % 4, skin, rgb(color), rgb(cloth), hue, a);
}
/// a 24 or 32 bit BMP, as the mod writes it
fn bmp(p: &std::path::Path) -> Option<(u32, u32, Vec<u8>)> {
    let b = std::fs::read(p).ok()?;
    let g = |i: usize| b.get(i..i + 4).map(|x| i32::from_le_bytes(x.try_into().unwrap()));
    if b.get(..2)? != b"BM" { return None; }
    let (off, w, h, bits) = (g(10)? as usize, g(18)?, g(22)?, *b.get(28)? as usize / 8);
    if w <= 0 || w > 4096 || h == 0 || h.abs() > 4096 || !(3..=4).contains(&bits) { return None; }
    let (w, up, h) = (w as usize, h > 0, h.unsigned_abs() as usize);
    let row = (w * bits + 3) & !3;
    let mut out = Vec::with_capacity(w * h * 4);
    for y in 0..h { let r = b.get(off + if up { h - 1 - y } else { y } * row..)?.get(..w * bits)?; for p in r.chunks_exact(bits) { out.extend([p[2], p[1], p[0], 255]); } }
    Some((w as u32, h as u32, out))
}
/// the code inside whatever was copied
fn find_code(t: &str) -> Option<String> {
    let up = t.to_uppercase();
    let at = up.find("GTAO-")?;
    let c: String = up[at..].chars().take_while(|c| c.is_ascii_alphanumeric() || *c == '-').collect();
    c.parse::<gta_link::code::Invite>().ok().map(|i| i.to_string())
}

impl App for Launcher {
    fn theme(&self) -> Theme { let mut th = NIGHT; if let Some(s) = self.saved.servers.get(self.saved.selected) { th.accent = hue_of(s.tint); if s.tint != 2.0 { th.on_accent = rgb(0x120a12); } } th }
    fn idle(&self, focused: bool) -> f32 { let playing = self.check.lock().unwrap().running; if playing { 1.0 } else if focused { 1.0 / 30.0 } else { 0.5 } }
    fn frame(&mut self, ui: &mut Ui) {
        self.now = unix();
        let c = self.check.lock().unwrap().clone();
        for i in 0..self.saved.servers.len() {   // a server tells its name
            let n = self.net.of(&self.saved.servers[i]).info["name"].as_str().unwrap_or("").to_string();
            if !n.is_empty() && n != self.saved.servers[i].known { self.saved.servers[i].known = n; self.saved.save(&self.dir); }
        }
        if let Some(e) = self.net.web_error() { ui.toast(Kind::Danger, e); }
        self.refresh();
        let tint = self.saved.servers.get(self.saved.selected).map_or(2.0, |s| s.tint);
        let tint = ui.anim(id("tint"), tint, 3.0);
        let (mx, my) = if ui.i.mx < 0.0 { (0.0, 0.0) } else { (ui.i.mx / ui.w - 0.5, ui.i.my / ui.h - 0.5) };
        let (mx, my) = (ui.anim(id("mx"), mx, 4.0), ui.anim(id("my"), my, 4.0));
        let all = Rect::new(0.0, 0.0, ui.w, ui.h);
        ui.p.scene(all, 0.0, ui.t, mx, my, tint, 3.0, 1.0);
        ui.p.rrect_v(all, 0.0, rgba(0x05030a, 0.30), rgba(0x05030a, 0.10));
        let mut bar = ui.title_bar(44.0);
        ui.p.text_t(26.0, 29.0, "LOCAL", 15.0, W::Black, WHITE, Align::Left, 1.2);
        let w = ui.p.measure("LOCAL", 15.0, W::Black) + 1.2 * 5.0 + 6.0;
        ui.p.text_t(26.0 + w, 29.0, "ONLINE", 15.0, W::Black, ui.th.accent, Align::Left, 1.2);
        let g = bar.cut_right(44.0);
        if ui.icon_button("gear", Rect::new(g.x + 5.0, 6.0, 32.0, 32.0), "gear", t("Settings", "Ajustes")) { self.folder = self.saved.game_dir.clone(); self.over = Box_::Settings; }
        ui.drag_area(bar);
        let mut r = Rect::new(26.0, 56.0, ui.w - 52.0, ui.h - 56.0 - 26.0);
        if self.saved.servers.is_empty() { self.welcome(ui, r); }
        else {
            let l = r.cut_left(if ui.w < 1120.0 { 270.0 } else { 306.0 });
            r.cut_left(30.0);
            self.list(ui, l);
            self.page(ui, r, &c);
        }
        self.boxes(ui, &c);
        let _ = self.shot;
    }
}

fn main() {
    let r = run(Options { title: "Local Online", app_id: "local-online", size: (1280.0, 780.0), min: (980.0, 640.0), icon: icon(include_bytes!("../../icons/launcher.png")) }, Launcher::new());
    if let Err(e) = r { let _ = std::fs::write(data_dir("Launcher").join("error.txt"), &e); eprintln!("{e}"); std::process::exit(1); }
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_code_in_a_message() {
        assert!(super::find_code("hola GTAO-corto").is_none());
    }
}
