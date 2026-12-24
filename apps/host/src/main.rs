//! Local Online Host: this PC as the server. It runs the game server, keeps GodEye inside (its live map drawn here, its page
//! still served for browsers and friends), and gives the owner everything: people, world, invitations, copies, settings.
#![cfg_attr(all(windows, not(test)), windows_subsystem = "windows")]
mod core;
mod eye;
mod map;
mod map3d;
mod setup;
mod video;
mod zorua;
use crate::core::{Core, Live, Power};
use glo_ui::*;
use map::{color_of, Map};
use serde_json::{json, Value};
use setup::{Conf, Rules};
use std::{path::PathBuf, time::Instant};

#[derive(Clone, Copy, PartialEq, Debug)]
enum Page { Home, People, Map, World, Friends, Web, Log, Settings }
const PAGES: [(Page, &str, &str, &str); 8] = [
    (Page::Home, "home", "Overview", "Inicio"), (Page::Map, "eye", "GodEye", "GodEye"), (Page::People, "users", "People", "Jugadores"), (Page::World, "globe", "World", "Mundo"),
    (Page::Friends, "link", "Invitations", "Invitaciones"), (Page::Web, "shield", "GodEye's users", "Usuarios de GodEye"), (Page::Log, "terminal", "Console", "Consola"), (Page::Settings, "gear", "Settings", "Ajustes"),
];
#[derive(Clone, PartialEq)]
enum Ask { Quit, Stop, Ban(String, String), Restore(PathBuf), Renew, DropUser(String) }
struct Host {
    root: PathBuf, conf: Conf, core: Core, map: Map, live: Live, page: Page, sel: Option<String>, find: String, amount: String, bank: bool, message: String, mark: String, all: String, line: String,
    rules: Rules, saved: Rules, motd: String, new_user: (String, String, usize), pass_for: Option<String>, pass: String, ask: Option<Ask>, fed: usize, gen: u64, done: bool, hour: Option<f32>, credits: String, eye: eye::Eye,
}
const WEATHER: [(&str, &str, &str, &str); 10] = [("EXTRASUNNY", "sun", "Sunny", "Soleado"), ("CLEAR", "sun", "Clear", "Despejado"), ("CLOUDS", "cloud", "Clouds", "Nubes"), ("OVERCAST", "cloud", "Overcast", "Cubierto"), ("SMOG", "cloud", "Smog", "Bruma"),
    ("FOGGY", "layers", "Fog", "Niebla"), ("CLEARING", "rain", "Clearing", "Aclarando"), ("RAIN", "rain", "Rain", "Lluvia"), ("THUNDER", "bolt", "Thunder", "Tormenta"), ("XMAS", "cloud", "Snow", "Nieve")];
/// what GodEye can do to one player: the police, the hacks, and help
const ON_PLAYER: [(&str, &str, &str, &str); 12] = [("alert", "siren", "Police alert", "Alerta"), ("roadblock", "barrier", "Roadblock", "Barricada"), ("spikes", "warn", "Spikes", "Pinchos"), ("heli", "heli", "Helicopter", "Helicóptero"),
    ("drone", "zap", "Taser drone", "Dron táser"), ("rcbomb", "car", "RC bomb", "Coche bomba"), ("taxis", "traffic", "Hacked cars", "Coches locos"), ("emp", "bolt", "EMP", "PEM"),
    ("brakes", "stop", "Cut brakes", "Sin frenos"), ("jam", "wifi", "Jam radar", "Sin radar"), ("swarm", "users", "Traffic attack", "Tráfico loco"), ("heal", "plus", "Heal", "Curar")];
const EVENTS: [(&str, &str, &str, &str, &str, &str); 9] = [("storm", "bolt", "Storm", "Tormenta", "Thunder and a blackout", "Truenos y apagón"), ("gridlock", "traffic", "Gridlock", "Atasco total", "Every light red", "Todos los semáforos en rojo"),
    ("manhunt", "siren", "Manhunt", "Caza al hombre", "One player, wanted by everybody", "Un jugador, buscado por todos"), ("happyhour", "zap", "Happy hour", "Hora feliz", "GodEye's hacks at half price", "Los hackeos a mitad de precio"),
    ("supply", "crate", "Supply drop", "Suministros", "Four crates across the map", "Cuatro cajas por el mapa"), ("lockdown", "lock", "Lockdown", "Ciudad cerrada", "All the police after one player", "Toda la policía a por uno"),
    ("uprising", "car", "Machine uprising", "Rebelión", "The traffic attacks everybody", "El tráfico ataca a todos"), ("blizzard", "cloud", "Blizzard", "Ventisca", "Snow over San Andreas", "Nieve en todo San Andreas"),
    ("amnesty", "shield", "Amnesty", "Amnistía", "No stars, and everybody healed", "Sin estrellas y todos curados")];
const ROLES: [&str; 4] = ["HACKER", "DISPATCH", "OPERATOR", "ADMIN"];

fn s<'a>(v: &'a Value, k: &str) -> &'a str { v[k].as_str().unwrap_or("") }
fn n(v: &Value, k: &str) -> i64 { v[k].as_i64().or(v[k].as_f64().map(|f| f as i64)).unwrap_or(0) }
fn list<'a>(v: &'a Value) -> &'a [Value] { v.as_array().map_or(&[], Vec::as_slice) }
fn clock(iso: &str) -> String { chrono_local(iso).unwrap_or_default() }
fn chrono_local(iso: &str) -> Option<String> { godeye::util::local_time(iso) }
fn since(iso: &str) -> String { match godeye::util::seconds_since(iso) { None => t("never", "nunca").into(), Some(d) if d < 120 => t("now", "ahora").into(), Some(d) => if d < 7200 { format!("{} min", d / 60) } else if d < 172_800 { format!("{} h", d / 3600) } else { format!("{} {}", d / 86400, t("days", "días")) } } }
fn bytes(b: u64) -> String { if b > 1 << 20 { format!("{:.1} MB", b as f64 / 1048576.0) } else { format!("{} KB", b / 1024) } }
fn rank_of(rp: i64) -> i64 { godeye::util::rank_of(rp) }
fn mod_line<'a>(v: &'a Value, k: &str) -> &'a str { s(&v["char"], "mods").lines().find_map(|l| l.strip_prefix(k).and_then(|l| l.strip_prefix('='))).unwrap_or("") }

impl Host {
    fn new() -> Result<Host, String> {
        let root = data_dir("Host");
        let conf = Conf::load(&root);
        set_spanish(match conf.lang.as_str() { "es" => true, "en" => false, _ => system_is_spanish() });
        let core = Core::new(root.clone(), &conf)?;
        let zones: Value = serde_json::from_slice(&core.app.zone_labels).unwrap_or_default();
        let rules = Rules::read(&core.paths.toml);
        let world: Value = std::fs::read(core.app.map_file()).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        let ground = map3d::Ground::read(&world).map(std::sync::Arc::new);
        let map = Map::new(core.app.sat_dir(), &zones, ground.clone(), map::Net::read(&world));
        let eye = eye::Eye::new(map3d::Map3d::new(core.app.map3d_dir(), core.app.models_dir(), ground), conf.view3d, conf.minigames);
        if conf.ready && conf.start_on_open && !port_taken(core.app.admin_port()) { core.start(); }
        let motd = core.app.motd();
        let page = match std::env::var("GLO_PAGE").as_deref() { Ok("map") => Page::Map, Ok("people") => Page::People, Ok("world") => Page::World, Ok("friends") => Page::Friends, Ok("web") => Page::Web, Ok("log") => Page::Log, Ok("settings") => Page::Settings, _ => Page::Home };
        Ok(Host { root, conf, core, map, live: Live::default(), page, sel: None, find: String::new(), amount: String::new(), bank: true, message: String::new(), mark: String::new(), all: String::new(), line: String::new(), saved: rules.clone(), rules, motd, new_user: Default::default(), pass_for: None, pass: String::new(), ask: None, fed: 0, gen: 0, done: false, hour: None, credits: String::new(), eye })
    }
    fn on(&self) -> bool { self.live.power == Power::On }
    fn players(&self) -> Vec<Value> { list(&self.live.state["players"]).to_vec() }
    fn invite_text(&self) -> String {
        let c = s(&self.live.net, "code");
        if spanish() { format!("¡Entra a mi servidor de GTA V! Abre Local Online, pulsa «Añadir servidor» y pega este código:\n{c}") } else { format!("Join my GTA V server! Open Local Online, press \"Add a server\" and paste this code:\n{c}") }
    }

    // ---- the frame of the window
    fn rail(&mut self, ui: &mut Ui, r: Rect) {
        let th = ui.th;
        ui.p.rrect(r, 0.0, th.panel);
        ui.p.rrect(Rect::new(r.right() - 1.0, r.y, 1.0, r.h), 0.0, th.line);
        // Zorua, up and about while the server is on and asleep while it is not
        if !self.eye.zor.alive(ui, r.x + 36.0, 56.0, 2.0, self.on(), 1.0) { ui.icon("eye", r.x + 32.0, 32.0, 24.0, th.accent); }
        ui.text(r.x + 66.0, 31.0, "Local Online", 15.0, W::Black, WHITE);
        ui.text(r.x + 66.0, 47.0, "HOST", 10.5, W::Bold, th.accent);
        let mut y = r.y + 70.0;
        let sel = PAGES.iter().position(|p| p.0 == self.page).unwrap_or(0) as f32;
        let sy = ui.anim(id("rail-at"), sel, 16.0) * 46.0 + y;
        ui.p.rrect(Rect::new(r.x + 10.0, sy, r.w - 20.0, 40.0), 11.0, alpha(th.accent, 0.13));
        ui.p.rrect(Rect::new(r.x + 10.0, sy + 9.0, 3.0, 22.0), 1.5, th.accent);
        for (p, ic, en, es) in PAGES {
            let b = Rect::new(r.x + 10.0, y, r.w - 20.0, 40.0);
            let bid = sub(id("rail"), hash(en));
            let (over, _, click) = ui.press(bid, b);
            let on = self.page == p;
            let k = ui.anim(bid, if on { 1.0 } else if over { 0.7 } else { 0.0 }, 16.0);
            if over && !on { ui.p.rrect(b, 11.0, rgba(0xffffff, 0.035)); }
            ui.icon(ic, b.x + 24.0, b.cy(), 18.0, mix(th.muted, if on { th.accent } else { WHITE }, k));
            ui.text(b.x + 44.0, b.cy() + 5.0, t(en, es), 13.5, W::Semibold, mix(th.muted, WHITE, k));
            let badge = match p { Page::People => list(&self.live.state["players"]).len(), Page::Friends => list(&self.live.net["friends"]).len(), _ => 0 };
            if badge > 0 { let c = (b.right() - 20.0, b.cy()); ui.p.circle(c.0, c.1, 10.0, alpha(th.accent, 0.22)); ui.text_c(c.0, c.1 + 4.0, &badge.to_string(), 11.5, W::Bold, th.accent); }
            if click { self.page = p; }
            y += 46.0;
        }
        // the switch, always in reach
        let b = Rect::new(r.x + 12.0, r.bottom() - 74.0, r.w - 24.0, 62.0);
        ui.card(b, 13.0);
        let (c, tx) = self.power_text(th);
        ui.dot(b.x + 18.0, b.y + 22.0, c, self.on());
        ui.text(b.x + 32.0, b.y + 26.5, tx, 13.0, W::Bold, WHITE);
        let up = self.live.since.map(|s| span(s.elapsed().as_secs())).unwrap_or_else(|| t("The server", "El servidor").into());
        ui.text(b.x + 32.0, b.y + 44.0, &up, 11.5, W::Medium, th.muted);
        let on = matches!(self.live.power, Power::On | Power::Starting);
        if ui.toggle("power", b.right() - 54.0, b.cy(), on) { self.flip(); }
    }
    fn power_text(&self, th: Theme) -> (Col, &'static str) { match self.live.power { Power::On => (th.ok, t("On", "Encendido")), Power::Off => (th.muted, t("Off", "Apagado")), Power::Starting => (th.warn, t("Starting…", "Arrancando…")), Power::Stopping => (th.warn, t("Stopping…", "Apagando…")) } }
    fn flip(&mut self) { match self.live.power { Power::Off => self.core.start(), Power::On => if list(&self.live.state["players"]).is_empty() { self.core.stop() } else { self.ask = Some(Ask::Stop) }, _ => {} } }
    fn title(&self, ui: &mut Ui, r: &mut Rect, a: &str, b: &str) {
        let h = r.cut_top(66.0);
        ui.text(h.x, h.y + 28.0, a, 27.0, W::Black, WHITE);
        ui.text(h.x, h.y + 49.0, b, 13.5, W::Medium, ui.th.muted);
    }

    // ---- pages
    fn home(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        let st = self.live.state.clone();
        let (name, players) = (if self.saved.name.is_empty() { "GTA Local Online".into() } else { self.saved.name.clone() }, self.players());
        // the server's card, with its city behind
        let hero = r.cut_top(214.0);
        let hour = st["world"]["hour"].as_f64().unwrap_or(21.0) as f32;
        let tint = if self.on() { sky_at(hour + st["world"]["minute"].as_f64().unwrap_or(0.0) as f32 / 60.0) } else { 20.0 };
        let lit = ui.anim(id("hero-on"), if self.on() { 1.0 } else { 0.25 }, 2.0);
        ui.p.scene(hero, 18.0, ui.t, 0.0, 0.0, tint, 7.0, 1.0);
        ui.p.rrect_h(hero, 18.0, rgba(0x070b10, 0.92 - 0.12 * lit), rgba(0x070b10, 0.72 - 0.60 * lit));
        ui.p.stroke(hero, 18.0, 1.0, th.line);
        let (c, tx) = self.power_text(th);
        ui.dot(hero.x + 34.0, hero.y + 38.0, c, self.on());
        ui.text(hero.x + 48.0, hero.y + 43.0, &format!("{tx}{}", self.live.since.map(|s| format!(" · {}", span(s.elapsed().as_secs()))).unwrap_or_default()), 13.5, W::Bold, c);
        let mut size = 44.0;
        while size > 24.0 && ui.p.measure(&name, size, W::Black) > hero.w - 330.0 { size -= 2.0; }
        ui.p.text_t(hero.x + 27.0, hero.y + 96.0, &name, size, W::Black, WHITE, Align::Left, -0.8);
        let line = if self.on() { if players.is_empty() { t("Ready. Nobody is in yet.", "Listo. Todavía no hay nadie dentro.").to_string() } else { players.iter().map(|p| s(p, "name").to_string()).collect::<Vec<_>>().join(", ") } } else { t("Turn it on and your friends can come in.", "Enciéndelo y tus amigos podrán entrar.").into() };
        ui.fit(hero.x + 29.0, hero.y + 124.0, &line, 15.0, W::Medium, rgba(0xffffff, 0.82), hero.w - 330.0);
        let mut x = hero.x + 28.0;
        for (ic, text) in [("home", if self.live.lan.is_empty() { t("no network", "sin red").to_string() } else { self.live.lan.split(':').next().unwrap_or("").to_string() }), ("clock", format!("{:02}:{:02}", n(&st["world"], "hour"), n(&st["world"], "minute"))), ("cloud", WEATHER.iter().find(|w| w.0 == s(&st["world"], "weather")).map_or(String::new(), |w| t(w.2, w.3).to_string())), ("users", format!("{}/{}", players.len(), self.saved.max))] {
            if text.is_empty() || (!self.on() && ic != "home") { continue; }
            let w = ui.p.measure(&text, 12.5, W::Semibold) + 40.0;
            let b = Rect::new(x, hero.bottom() - 50.0, w, 28.0);
            ui.p.rrect(b, 14.0, rgba(0x070b10, 0.66));
            ui.p.stroke(b, 14.0, 1.0, rgba(0xffffff, 0.12));
            ui.icon(ic, b.x + 17.0, b.cy(), 14.0, th.accent);
            ui.text(b.x + 28.0, b.cy() + 4.5, &text, 12.5, W::Semibold, WHITE);
            x += w + 8.0;
        }
        let b = Rect::new(hero.right() - 236.0, hero.cy() - 34.0, 208.0, 68.0);
        ui.p.rrect(b, 14.0, rgba(0x070b10, 0.62));
        let busy = matches!(self.live.power, Power::Starting | Power::Stopping);
        let on = matches!(self.live.power, Power::On | Power::Stopping);
        if ui.button_on("big-power", b, "power", if on { t("TURN OFF", "APAGAR") } else { t("TURN ON", "ENCENDER") }, if on { Kind::Danger } else { Kind::Primary }, !busy) { self.flip(); }
        if self.on() && ui.button("restart", Rect::new(b.x, b.bottom() + 10.0, b.w, 36.0), "refresh", t("Restart", "Reiniciar"), Kind::Ghost) { self.core.restart(); }
        r.cut_top(16.0);
        if self.live.other {
            let w = r.cut_top(52.0);
            ui.p.rrect(w, 13.0, alpha(th.warn, 0.12)); ui.p.stroke(w, 13.0, 1.0, alpha(th.warn, 0.45));
            ui.icon("warn", w.x + 27.0, w.cy(), 19.0, th.warn);
            ui.fit(w.x + 50.0, w.cy() + 5.0, t("GodEye.exe is open on this PC and keeps the page and the invitations. Close its window and open this app again to have it all here.", "GodEye.exe está abierto en este PC y se queda con la página y las invitaciones. Cierra su ventana y vuelve a abrir esta app para tenerlo todo aquí."), 13.5, W::Medium, WHITE, w.w - 64.0);
            r.cut_top(16.0);
        }
        // the invitation, what happened, who is in
        let left = r.cut_left(r.w * 0.52 - 8.0);
        r.cut_left(16.0);
        let mut left = left;
        let inv = left.cut_top(188.0);
        self.invite_card(ui, inv);
        left.cut_top(16.0);
        let mut now = left;
        let left = now.cut_top(158.0);
        now.cut_top(16.0);
        if now.h > 90.0 { self.inside(ui, now); }
        ui.card(left, 16.0);
        ui.label(left.x + 20.0, left.y + 28.0, t("Shout to everybody", "Avisar a todos"));
        let mut v = std::mem::take(&mut self.all);
        let go = ui.field_x("all", Rect::new(left.x + 18.0, left.y + 42.0, left.w - 36.0 - 116.0, 44.0), &mut v, t("A message on everybody's screen", "Un mensaje en la pantalla de todos"), "message", false, 100, W::Medium);
        let ok = self.on() && !v.trim().is_empty();
        if ui.button_on("all-go", Rect::new(left.right() - 126.0, left.y + 42.0, 108.0, 44.0), "send", t("Send", "Enviar"), Kind::Primary, ok) || (go && ok) { self.core.act("action", json!({"action": "notify", "target": "all", "text": v.trim()}), t("Sent.", "Enviado.")); v.clear(); }
        self.all = v;
        if left.h > 150.0 {
            let b = Rect::new(left.x + 18.0, left.y + 100.0, (left.w - 36.0 - 12.0) / 2.0, 42.0);
            if ui.button("copy-now", b, "backup", t("Make a copy now", "Hacer una copia"), Kind::Normal) { self.core.backup(); }
            if ui.button_on("open-web", Rect::new(b.right() + 12.0, b.y, b.w, b.h), "globe", t("GodEye in the browser", "GodEye en el navegador"), Kind::Normal, self.live.web || self.live.other) { open(&format!("http://127.0.0.1:{}/", self.core.app.web_port())); }
        }
        ui.card(r, 16.0);
        ui.label(r.x + 20.0, r.y + 28.0, t("What is going on", "Qué está pasando"));
        let l = Rect::new(r.x + 8.0, r.y + 40.0, r.w - 14.0, r.h - 50.0);
        self.happenings(ui, l);
    }
    /// who is in, on the first page
    fn inside(&mut self, ui: &mut Ui, r: Rect) {
        let th = ui.th;
        ui.card(r, 16.0);
        ui.label(r.x + 20.0, r.y + 28.0, t("In the city", "En la ciudad"));
        let ps = self.players();
        let l = Rect::new(r.x + 8.0, r.y + 38.0, r.w - 14.0, r.h - 46.0);
        if ps.is_empty() { ui.text_c(l.cx(), l.cy(), t("Nobody yet", "Nadie todavía"), 13.0, W::Medium, th.muted); return; }
        let y0 = ui.scroll_begin("inside", l);
        for (i, p) in ps.iter().enumerate() {
            let pid = n(p, "id");
            let b = Rect::new(l.x + 4.0, l.y + y0 + i as f32 * 48.0, l.w - 18.0, 44.0);
            let (over, _, click) = ui.press(sub(id("inside"), pid as u64), b);
            if over { ui.p.rrect(b, 10.0, rgba(0xffffff, 0.04)); }
            let c = color_of(pid);
            ui.p.circle(b.x + 22.0, b.cy(), 15.0, alpha(c, 0.18)); ui.icon(if p["veh"].is_object() { "car" } else { "user" }, b.x + 22.0, b.cy(), 15.0, c);
            ui.fit(b.x + 48.0, b.y + 19.0, s(p, "name"), 14.0, W::Bold, WHITE, b.w - 200.0);
            ui.fit(b.x + 48.0, b.y + 36.0, &if p["playing"] != true { t("Coming in", "Entrando").to_string() } else if p["veh"].is_object() { format!("{} · {}", s(&p["veh"], "name"), s(p, "zone")) } else { s(p, "zone").into() }, 12.0, W::Medium, th.muted, b.w - 140.0);
            if ui.icon_button(&format!("im{pid}"), Rect::new(b.right() - 38.0, b.y + 6.0, 32.0, 32.0), "eye", t("On the map", "Ver en el mapa")) { self.map.sel = Some(pid); self.map.follow = true; self.map.to_player(pid); self.page = Page::Map; }
            else if click { self.sel = list(&self.live.accounts["accounts"]).iter().find(|a| n(a, "online") == pid).map(|a| s(a, "uuid").to_string()); self.page = Page::People; }
        }
        ui.scroll_end("inside", l, ps.len() as f32 * 48.0);
    }
    fn invite_card(&mut self, ui: &mut Ui, r: Rect) {
        let th = ui.th;
        ui.card(r, 16.0);
        let on = self.live.net["on"] == true;
        let code = s(&self.live.net, "code").to_string();
        ui.p.circle(r.x + 40.0, r.y + 38.0, 20.0, alpha(th.accent, 0.15));
        ui.icon("link", r.x + 40.0, r.y + 38.0, 19.0, th.accent);
        ui.text(r.x + 72.0, r.y + 35.0, t("Friends over the internet", "Amigos por internet"), 16.5, W::Bold, WHITE);
        let ready = self.live.net["ready"] == true;
        ui.fit(r.x + 72.0, r.y + 54.0, if !on { t("Off: only your own network gets in", "Apagado: solo entra tu red de casa") } else if ready { t("Open. No ports, no IP addresses", "Abierto. Sin puertos ni direcciones IP") } else { t("Connecting…", "Conectando…") }, 12.5, W::Medium, if ready { th.ok } else { th.muted }, r.w - 150.0);
        if ui.toggle("net", r.right() - 62.0, r.y + 38.0, on) && !self.live.other { self.core.act("internet", json!({"op": if on { "off" } else { "on" }}), if on { t("Nobody gets in from the internet now.", "Ya no entra nadie desde internet.") } else { t("Ready: send the invitation.", "Listo: manda la invitación.") }); }
        let f = Rect::new(r.x + 18.0, r.y + 78.0, r.w - 36.0, 40.0);
        ui.p.rrect(f, 10.0, rgba(0x000000, 0.28));
        ui.p.stroke(f, 10.0, 1.0, th.line);
        ui.fit(f.x + 14.0, f.cy() + 4.5, if code.is_empty() { "GTAO-······-······-······" } else { &code }, 12.5, W::Mono, if code.is_empty() { alpha(th.muted, 0.6) } else { WHITE }, f.w - 28.0);
        let b = Rect::new(r.x + 18.0, r.y + 130.0, r.w - 36.0, 44.0);
        if ui.button_on("copy-inv", b, "copy", t("Copy the invitation", "Copiar la invitación"), Kind::Primary, !code.is_empty()) { let m = self.invite_text(); ui.copy(m); ui.toast(Kind::Primary, t("Copied: paste it in your friends' chat.", "Copiada: pégala en el chat de tus amigos.")); }
    }
    fn happenings(&mut self, ui: &mut Ui, l: Rect) {
        let th = ui.th;
        let a = self.live.audit.clone();
        if a.is_empty() { if !self.eye.zor.alive(ui, l.cx(), l.cy() + 2.0, 3.0, true, 1.0) { ui.icon("clock", l.cx(), l.cy() - 14.0, 28.0, alpha(th.muted, 0.4)); } ui.text_c(l.cx(), l.cy() + 26.0, t("Nothing yet", "Nada todavía"), 13.0, W::Medium, th.muted); return; }
        let y0 = ui.scroll_begin("audit", l);
        for (i, e) in a.iter().enumerate() {
            let y = l.y + y0 + i as f32 * 44.0;
            if y > l.bottom() || y < l.y - 50.0 { continue; }
            let ok = e["ok"] == true;
            let role = s(e, "role");
            let c = if ok { eye::role_color(role) } else { th.bad };
            if !self.eye.zor.round(ui, if role.is_empty() { "ok" } else { role }, l.x + 26.0, y + 20.0, 15.0, c) { ui.icon("crown", l.x + 26.0, y + 20.0, 15.0, c); }
            ui.fit(l.x + 50.0, y + 18.0, &format!("{}{}", s(e, "user"), if ok { "" } else { t(" · refused", " · rechazado") }), 12.5, W::Bold, c, l.w - 130.0);
            ui.fit(l.x + 50.0, y + 34.0, &eye::sentence(e, &self.live.state), 12.5, W::Medium, th.text, l.w - 74.0);
            ui.text_r(l.right() - 18.0, y + 18.0, &clock(s(e, "at")), 11.0, W::Medium, th.muted);
        }
        ui.scroll_end("audit", l, a.len() as f32 * 44.0);
    }

    /// a right click on the map: what can be put there
    fn map_spot(&mut self, ui: &mut Ui, r: Rect) {
        let Some((wx, wy, mx, my)) = self.map.spot else { return };
        let th = ui.th;
        let who = self.map.sel.and_then(|i| self.players().into_iter().find(|p| n(p, "id") == i && p["playing"] == true));
        let marks = list(&self.live.state["places"]).iter().any(|p| p["kind"] == "mark");
        let mut rows = vec![("mark", "pin", t("Mark it for everybody", "Marcar para todos").to_string())];
        if let Some(q) = &who { rows.push(("one", "pin", format!("{} {}", t("Mark it only for", "Marcar solo para"), s(q, "name")))); }
        rows.push(("drop", "crate", t("Supply crate here", "Caja de suministros aquí").to_string()));
        if let Some(q) = &who { rows.push(("move", "send", format!("{} {}", t("Bring here:", "Traer aquí a"), s(q, "name")))); }
        if marks { rows.push(("clear", "trash", t("Remove every mark", "Quitar todas las marcas").to_string())); }
        rows.push(("copy", "copy", format!("{} {wx:.0}, {wy:.0}", t("Copy", "Copiar"))));
        let p = Rect::new((mx + 12.0).min(r.right() - 262.0), (my + 12.0).min(r.bottom() - 72.0 - rows.len() as f32 * 40.0), 250.0, 60.0 + rows.len() as f32 * 40.0);
        ui.p.shadow(p.dy(6.0), 14.0, 22.0, rgba(0, 0.5)); ui.p.rrect(p, 14.0, rgba(0x0b121a, 0.97)); ui.p.stroke(p, 14.0, 1.0, th.line);
        self.map.cover.push(p);
        ui.press(id("spot-panel"), p);
        let mut v = std::mem::take(&mut self.mark);
        ui.field_x("mark-name", Rect::new(p.x + 8.0, p.y + 8.0, p.w - 16.0, 38.0), &mut v, t("Name of the mark", "Nombre de la marca"), "edit", false, 24, W::Medium);
        self.mark = v;
        for (i, (a, ic, tx)) in rows.into_iter().enumerate() {
            let b = Rect::new(p.x + 6.0, p.y + 52.0 + i as f32 * 40.0, p.w - 12.0, 38.0);
            let (over, _, click) = ui.press(sub(id("spot"), i as u64), b);
            if over { ui.p.rrect(b, 9.0, alpha(th.accent, 0.14)); }
            ui.icon(ic, b.x + 18.0, b.cy(), 16.0, if over { th.accent } else { th.muted });
            ui.fit(b.x + 36.0, b.cy() + 5.0, &tx, 13.5, W::Semibold, WHITE, b.w - 44.0);
            if !click { continue; }
            if a == "copy" { ui.copy(format!("{wx:.1}, {wy:.1}")); ui.toast(Kind::Primary, t("Copied.", "Copiado.")); self.map.spot = None; continue; }
            let body = match a {
                "one" => json!({"action": "mark", "x": wx, "y": wy, "text": self.mark.trim(), "target": who.as_ref().map(|q| n(q, "id"))}),
                "mark" => json!({"action": "mark", "x": wx, "y": wy, "text": self.mark.trim(), "target": "all"}), "drop" => json!({"action": "drop", "x": wx, "y": wy, "target": "all"}),
                "move" => json!({"action": "move", "x": wx, "y": wy, "target": who.as_ref().map(|q| n(q, "id"))}), _ => json!({"action": "mark", "value": "clear", "target": "all"}),
            };
            self.core.act("action", body, match a { "one" => t("Marked on their map.", "Marcado en su mapa."), "mark" => t("Marked on everybody's map.", "Marcado en el mapa de todos."), "drop" => t("A crate is on its way down.", "La caja ya está bajando."), "move" => t("On the way.", "En camino."), _ => t("Removed.", "Quitadas.") });
            self.map.spot = None;
        }
    }
    fn kick(&self, uuid: &str, name: &str) { self.core.command(format!("kick {uuid} 60"), format!("{} {name}", t("Kick out", "Expulsar a")), format!("{name}: {}", t("out for a minute at least.", "fuera, y no puede volver en un minuto."))); }

    fn people(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        let acc = self.live.accounts.clone();
        let mut l: Vec<Value> = list(&acc["accounts"]).iter().filter(|a| a["camera"] != true).cloned().collect();
        l.sort_by_key(|a| (n(a, "online") == 0, a["banned"] == true));
        self.title(ui, &mut r, t("People", "Jugadores"), &format!("{} {} · {} {}", l.iter().filter(|a| n(a, "online") > 0).count(), t("in the city", "dentro ahora"), l.len(), t("have played here", "han jugado aquí")));
        let mut v = std::mem::take(&mut self.find);
        ui.field("find", Rect::new(r.right() - 260.0, r.y - 58.0, 260.0, 42.0), &mut v, t("Find somebody", "Buscar a alguien"), "search");
        self.find = v;
        if !self.on() && l.is_empty() { return self.empty(ui, r, "users", t("Turn the server on to see its people", "Enciende el servidor para ver a su gente")); }
        if self.live.old && l.is_empty() { return self.empty(ui, r, "refresh", t("The server that is running is from an older version: turn it off and on here", "El servidor encendido es de una versión anterior: apágalo y enciéndelo desde aquí")); }
        let f = self.find.to_lowercase();
        l.retain(|a| f.is_empty() || s(a, "name").to_lowercase().contains(&f));
        let chosen = self.sel.clone().and_then(|u| l.iter().find(|a| s(a, "uuid") == u).cloned());
        let side = ui.anim(id("side"), if chosen.is_some() { 1.0 } else { 0.0 }, 12.0);
        let panel = r.cut_right(336.0 * side);
        if side > 0.01 { r.cut_right(16.0 * side); }
        ui.card(r, 16.0);
        let head = r.cut_top(38.0);
        let cols = [0.0, 0.40, 0.56, 0.74, 0.88];
        for (c, x) in [t("Name", "Nombre"), t("Rank", "Rango"), t("Money", "Dinero"), t("Hours", "Horas"), t("Seen", "Visto")].iter().zip(cols) { ui.label(head.x + 24.0 + x * (head.w - 48.0), head.y + 25.0, c); }
        let b = Rect::new(r.x + 4.0, r.y, r.w - 8.0, r.h - 8.0);
        let y0 = ui.scroll_begin("accounts", b);
        for (i, a) in l.iter().enumerate() {
            let e = Rect::new(b.x + 4.0, b.y + y0 + i as f32 * 58.0, b.w - 16.0, 54.0);
            if e.y > b.bottom() || e.bottom() < b.y { continue; }
            let on = n(a, "online");
            let uuid = s(a, "uuid").to_string();
            let bid = sub(id("acc"), hash(&uuid));
            let (over, _, click) = ui.press(bid, e);
            let sel = self.sel.as_deref() == Some(&uuid);
            if sel || over { ui.p.rrect(e, 11.0, if sel { alpha(th.accent, 0.12) } else { rgba(0xffffff, 0.03) }); }
            let banned = a["banned"] == true;
            let c = if banned { th.bad } else if on > 0 { color_of(on) } else { th.muted };
            let x = |k: usize| e.x + 16.0 + cols[k] * (head.w - 48.0);
            let nm = s(a, "name");
            ui.p.circle(x(0) + 17.0, e.cy(), 18.0, alpha(c, 0.18));
            ui.text_c(x(0) + 17.0, e.cy() + 5.5, &nm.chars().next().unwrap_or('?').to_uppercase().to_string(), 15.0, W::Black, c);
            if on > 0 { ui.p.circle(x(0) + 30.0, e.cy() + 12.0, 6.0, th.panel2); ui.p.circle(x(0) + 30.0, e.cy() + 12.0, 4.2, th.ok); }
            ui.fit(x(0) + 46.0, e.cy() - 1.0, nm, 14.5, W::Bold, WHITE, x(1) - x(0) - 56.0);
            ui.fit(x(0) + 46.0, e.cy() + 15.0, &if banned { t("Not let in", "Vetado").to_string() } else if on > 0 { t("In the city", "Dentro").into() } else if a["char"].is_object() { format!("{} {}", n(a, "visits"), t("visits", "visitas")) } else { t("No character yet", "Aún sin personaje").into() }, 11.5, W::Medium, if banned { th.bad } else if on > 0 { th.ok } else { th.muted }, x(1) - x(0) - 56.0);
            if a["char"].is_object() {
                let ch = &a["char"];
                ui.text(x(1), e.cy() + 5.0, &rank_of(mod_line(a, "rp").parse().unwrap_or(0)).to_string(), 14.0, W::Bold, WHITE);
                ui.fit(x(2), e.cy() + 5.0, &format!("${}", thousands(n(ch, "money") + n(ch, "bank"))), 14.0, W::Semibold, th.ok, x(3) - x(2) - 8.0);
                ui.text(x(3), e.cy() + 5.0, &format!("{:.0} h", n(ch, "playSeconds") as f32 / 3600.0), 13.5, W::Medium, WHITE);
            }
            ui.fit(x(4), e.cy() + 5.0, &if on > 0 { t("now", "ahora").to_string() } else { since(s(a, "seen")) }, 13.0, W::Medium, th.muted, e.right() - x(4) - 6.0);
            if click { self.sel = if sel { None } else { Some(uuid) }; self.amount.clear(); self.message.clear(); }
        }
        ui.scroll_end("accounts", b, l.len() as f32 * 58.0);
        if let Some(a) = chosen { self.person(ui, panel, &a, side); }
    }
    fn person(&mut self, ui: &mut Ui, p: Rect, a: &Value, k: f32) {
        let th = ui.th;
        ui.p.push_clip(p, 16.0);
        ui.card(p, 16.0);
        let p = Rect::new(p.x, p.y, 336.0, p.h);
        let (on, banned, uuid, nm) = (n(a, "online"), a["banned"] == true, s(a, "uuid").to_string(), s(a, "name").to_string());
        let c = if on > 0 { color_of(on) } else { th.accent };
        ui.p.scene(Rect::new(p.x, p.y, p.w, 118.0), 0.0, ui.t, 0.0, 0.0, 1.0 + (hash(&nm) % 3) as f32 * 0.5, (hash(&nm) % 40) as f32, 0.75 * k);
        ui.p.rrect_v(Rect::new(p.x, p.y + 20.0, p.w, 99.0), 0.0, alpha(th.panel2, 0.0), th.panel2);
        let (x, w) = (p.x + 20.0, p.w - 40.0);
        if ui.icon_button("p-x", Rect::new(p.right() - 42.0, p.y + 10.0, 32.0, 32.0), "x", "") { self.sel = None; }
        ui.p.circle(x + 28.0, p.y + 92.0, 30.0, th.panel2); ui.p.circle(x + 28.0, p.y + 92.0, 27.0, alpha(c, 0.25)); ui.p.circle_stroke(x + 28.0, p.y + 92.0, 27.0, 2.4, c);
        ui.text_c(x + 28.0, p.y + 100.0, &nm.chars().next().unwrap_or('?').to_uppercase().to_string(), 23.0, W::Black, WHITE);
        ui.fit(x + 70.0, p.y + 92.0, &nm, 21.0, W::Black, WHITE, w - 74.0);
        ui.fit(x + 70.0, p.y + 111.0, &if banned { t("Not let in", "Vetado").to_string() } else if on > 0 { format!("{} · {}", t("In the city", "Dentro"), { let from = s(a, "address").rsplit_once(':').map_or("", |x| x.0); if from != "127.0.0.1" { from } else if list(&self.live.net["friends"]).iter().any(|f| s(f, "name") == nm) { t("over the internet", "por internet") } else { t("on this PC", "en este PC") } }) } else { format!("{} {}", t("Last seen:", "Visto:"), since(s(a, "seen"))) }, 12.5, W::Medium, if banned { th.bad } else if on > 0 { th.ok } else { th.muted }, w - 74.0);
        let ch = &a["char"];
        let cells = [(t("Rank", "Rango"), rank_of(mod_line(a, "rp").parse().unwrap_or(0)).to_string()), (t("Cash", "Efectivo"), format!("${}", thousands(n(ch, "money")))), (t("Bank", "Banco"), format!("${}", thousands(n(ch, "bank")))), (t("Cars", "Coches"), s(ch, "mods").lines().filter(|l| l.starts_with("veh=")).count().max(n(ch, "vehicles") as usize).to_string()), (t("Homes", "Casas"), s(ch, "mods").lines().filter(|l| l.starts_with("prop=")).count().to_string()), (t("Deaths", "Muertes"), n(ch, "deaths").to_string())];
        let cw = (w - 16.0) / 3.0;
        for (i, (l, v)) in cells.iter().enumerate() {
            let b = Rect::new(x + (i % 3) as f32 * (cw + 8.0), p.y + 136.0 + (i / 3) as f32 * 58.0, cw, 50.0);
            ui.p.rrect(b, 10.0, rgba(0xffffff, 0.035));
            ui.fit(b.x + 10.0, b.y + 20.0, l, 11.0, W::Semibold, th.muted, b.w - 16.0);
            ui.fit(b.x + 10.0, b.y + 39.0, v, 14.5, W::Bold, WHITE, b.w - 16.0);
        }
        let mut y = p.y + 270.0;
        ui.label(x, y, t("Give or take money", "Dar o quitar dinero"));
        if let Some(i) = ui.segments("acct", Rect::new(x, y + 10.0, w, 34.0), &[t("Bank", "Banco"), t("Cash", "Efectivo")], !self.bank as usize) { self.bank = i == 0; }
        let mut v = std::mem::take(&mut self.amount);
        ui.field_x("amount", Rect::new(x, y + 52.0, w - 158.0, 42.0), &mut v, "100000", "money", false, 10, W::Bold);
        v.retain(|c| c.is_ascii_digit());
        let sum: i64 = v.parse().unwrap_or(0);
        self.amount = v;
        for (key, ic, sign, kind) in [("give", "plus", 1i64, Kind::Primary), ("take", "minus", -1, Kind::Normal)] {
            let b = Rect::new(x + w - if sign > 0 { 150.0 } else { 71.0 }, y + 52.0, 71.0, 42.0);
            if ui.button_on(key, b, ic, "", kind, sum > 0 && ch.is_object() && self.on()) {
                let m = format!("${}", thousands(sum));
                self.core.command(format!("give {uuid} {} {}", if self.bank { "bank" } else { "wallet" }, sum * sign), format!("{} {m} {} {nm}", if sign > 0 { t("Give", "Dar") } else { t("Take", "Quitar") }, if sign > 0 { t("to", "a") } else { t("from", "a") }), format!("{nm}: {}{m}", if sign > 0 { "+" } else { "−" }));
            }
        }
        y += 116.0;
        if on > 0 {
            let mut v = std::mem::take(&mut self.message);
            let go = ui.field_x("p-msg", Rect::new(x, y, w - 50.0, 42.0), &mut v, t("Message to this person", "Mensaje para esta persona"), "message", false, 100, W::Medium);
            let ok = !v.trim().is_empty();
            if ui.button_on("p-msg-go", Rect::new(x + w - 42.0, y, 42.0, 42.0), "send", "", Kind::Primary, ok) || (go && ok) { self.core.act("action", json!({"action": "notify", "target": on, "text": v.trim()}), t("Sent.", "Enviado.")); v.clear(); }
            self.message = v;
            y += 52.0;
            let bw = (w - 10.0) / 2.0;
            if ui.button("p-map", Rect::new(x, y, bw, 40.0), "eye", t("On the map", "Ver en el mapa"), Kind::Normal) { self.map.sel = Some(on); self.map.follow = true; self.map.to_player(on); self.page = Page::Map; }
            if ui.button("p-kick", Rect::new(x + bw + 10.0, y, bw, 40.0), "kick", t("Kick out", "Expulsar"), Kind::Danger) { self.kick(&uuid, &nm); }
            y += 48.0;
        }
        if banned { if ui.button_on("p-unban", Rect::new(x, y, w, 40.0), "check", t("Let them in again", "Volver a dejar entrar"), Kind::Primary, self.on()) { self.core.command(format!("unban {uuid}"), format!("{} {nm}", t("Let in again:", "Volver a dejar entrar a")), format!("{nm}: {}", t("may come back.", "ya puede volver."))); } }
        else if ui.button_on("p-ban", Rect::new(x, y, w, 40.0), "ban", t("Do not let them in", "Vetar"), Kind::Danger, self.on()) { self.ask = Some(Ask::Ban(uuid.clone(), nm.clone())); }
        y += 48.0;
        if on == 0 && !banned && y + 40.0 < p.bottom() && ui.button_on("p-pc", Rect::new(x, y, w, 40.0), "key", t("They changed PC: renew their key", "Ha cambiado de PC: renovar su llave"), Kind::Ghost, self.on()) { self.core.command(format!("newpc {uuid}"), format!("{} {nm}", t("New key for", "Llave nueva para")), t("Done: the next PC that comes in with that name keeps the character.", "Hecho: el próximo PC que entre con ese nombre se queda el personaje.")); }
        ui.p.pop_clip();
    }
    fn empty(&self, ui: &mut Ui, r: Rect, ic: &str, m: &str) { let th = ui.th; ui.card(r, 16.0); if !self.eye.zor.alive(ui, r.cx(), r.cy() + 2.0, 4.0, false, 1.0) { ui.icon(ic, r.cx(), r.cy() - 16.0, 38.0, alpha(th.muted, 0.4)); } ui.text_c(r.cx(), r.cy() + 30.0, m, 14.5, W::Medium, th.muted); }

    fn world(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        self.title(ui, &mut r, t("World", "Mundo"), t("The city's clock, sky and lights, the same for everybody", "La hora, el cielo y las luces de la ciudad, iguales para todos"));
        let w = self.live.state["world"].clone();
        let on = self.on();
        let tight = r.h < 660.0;   // the smallest window
        let top = r.cut_top(if tight { 150.0 } else { 196.0 });
        ui.p.push_clip(top, 16.0);
        let now = self.hour.unwrap_or(n(&w, "hour") as f32 + n(&w, "minute") as f32 / 60.0);
        ui.card(top, 16.0);
        ui.p.scene(top, 0.0, ui.t, 0.0, 0.0, sky_at(now), 11.0, 1.0);
        ui.p.rrect_v(top, 0.0, rgba(0x070b10, 0.22), rgba(0x070b10, 0.72));
        ui.p.pop_clip();
        ui.p.stroke(top, 16.0, 1.0, th.line);
        ui.p.text_t(top.x + 26.0, top.y + if tight { 64.0 } else { 72.0 }, &format!("{:02}:{:02}", now as i64 % 24, (now.fract() * 60.0) as i64), 56.0, W::Black, WHITE, Align::Left, -1.6);
        ui.text(top.x + if tight { 196.0 } else { 30.0 }, top.y + if tight { 60.0 } else { 98.0 }, WEATHER.iter().find(|x| x.0 == s(&w, "weather")).map_or("", |x| t(x.2, x.3)), 15.0, W::Semibold, rgba(0xffffff, 0.85));
        let sl = Rect::new(top.x + 28.0, top.bottom() - 54.0, top.w - 56.0, 34.0);
        for h in (0..=24).step_by(6) { ui.text_c(sl.x + sl.w * h as f32 / 24.0, top.bottom() - 62.0, &format!("{h}"), 11.0, W::Bold, rgba(0xffffff, 0.55)); }
        match ui.slider("hour", sl, now / 24.0) {
            Some(v) if on => { self.hour = Some((v * 24.0).min(23.98)); }
            _ => if let Some(h) = self.hour.take() { let (hh, mm) = (h as i64, (h.fract() * 60.0) as i64); self.core.command(format!("time {hh} {mm}"), format!("{} {hh:02}:{mm:02}", t("Clock to", "Hora a las")), ""); }
        }
        let frozen = w["frozen"] == true;
        ui.text_r(top.right() - 90.0, top.y + 42.0, t("Stop the clock", "Parar el reloj"), 13.5, W::Semibold, WHITE);
        if ui.toggle("freeze", top.right() - 72.0, top.y + 37.0, frozen) && on { self.core.command(if frozen { "freeze off" } else { "freeze on" }, t("The clock, stopped or not", "Parar o soltar el reloj"), ""); }
        r.cut_top(16.0);
        let sh = if tight { 54.0 } else { 66.0 };
        let sky = r.cut_top(80.0 + sh * 2.0);
        ui.card(sky, 16.0);
        ui.label(sky.x + 20.0, sky.y + 28.0, t("Sky", "Cielo"));
        let auto = w["auto"] == true;
        ui.text_r(sky.right() - 86.0, sky.y + 29.0, t("It changes by itself", "Cambia solo"), 13.0, W::Semibold, if auto { WHITE } else { th.muted });
        if ui.toggle("auto", sky.right() - 70.0, sky.y + 24.0, auto) && on { let v = if auto { s(&w, "weather").to_string() } else { "auto".into() }; self.core.act("action", json!({"action": "weather", "value": v}), ""); }
        let cw = (sky.w - 40.0 - 4.0 * 10.0) / 5.0;
        for (i, (key, ic, en, es)) in WEATHER.into_iter().enumerate() {
            let b = Rect::new(sky.x + 20.0 + (i % 5) as f32 * (cw + 10.0), sky.y + 48.0 + (i / 5) as f32 * (sh + 10.0), cw, sh);
            let bid = sub(id("sky"), i as u64);
            let (over, _, click) = ui.press(bid, b);
            let sel = s(&w, "weather") == key;
            let k = ui.anim(bid, if sel { 1.0 } else if over { 0.4 } else { 0.0 }, 14.0);
            ui.p.rrect(b, 12.0, mix(rgba(0xffffff, 0.035), alpha(th.accent, 0.2), k)); ui.p.stroke(b, 12.0, 1.0, mix(th.line, th.accent, k));
            ui.icon(ic, b.cx(), b.y + sh * 0.38, 22.0, mix(th.muted, WHITE, k.max(0.3)));
            ui.text_c(b.cx(), b.y + sh * 0.81, t(en, es), 12.5, W::Semibold, mix(th.muted, WHITE, k.max(0.3)));
            if click && on { self.core.act("action", json!({"action": "weather", "value": key}), ""); }
        }
        r.cut_top(16.0);
        let a = r.cut_left(r.w * 0.38 - 8.0);
        r.cut_left(16.0);
        ui.card(a, 16.0);
        ui.label(a.x + 20.0, a.y + 28.0, t("The city", "La ciudad"));
        let dark = w["blackout"] == true;
        ui.icon("bolt", a.x + 32.0, a.y + 58.0, 18.0, if dark { th.warn } else { th.muted });
        ui.text(a.x + 52.0, a.y + 63.0, t("Blackout", "Apagón"), 14.5, W::Semibold, WHITE);
        if ui.toggle("dark", a.right() - 66.0, a.y + 58.0, dark) && on { self.core.act("action", json!({"action": "blackout", "value": if dark { "off" } else { "on" }}), ""); }
        ui.icon("traffic", a.x + 32.0, a.y + 98.0, 18.0, th.muted);
        ui.text(a.x + 52.0, a.y + 103.0, t("Traffic lights for 2 minutes", "Semáforos durante 2 minutos"), 14.5, W::Semibold, WHITE);
        let bw = (a.w - 40.0 - 24.0) / 4.0;
        for (i, (v, en, es, c)) in [("normal", "Normal", "Normal", th.muted), ("red", "Red", "Rojo", th.bad), ("green", "Green", "Verde", th.ok), ("random", "Chaos", "Caos", th.warn)].into_iter().enumerate() {
            let b = Rect::new(a.x + 20.0 + i as f32 * (bw + 8.0), a.y + 122.0, bw, 40.0);
            if ui.button_on(v, b, "", t(en, es), Kind::Normal, on) { self.core.act("action", json!({"action": "traffic", "value": v, "seconds": 120}), t("Done.", "Hecho.")); }
            ui.p.rrect(Rect::new(b.x + b.w * 0.3, b.bottom() - 6.0, b.w * 0.4, 2.5), 1.2, c);
        }
        ui.card(r, 16.0);
        ui.label(r.x + 20.0, r.y + 28.0, t("Events", "Eventos"));
        let run = self.live.state["gameEvent"].clone();
        let ew = (r.w - 40.0 - 20.0) / 3.0;
        let eh = ((r.h - 44.0 - 20.0 - 16.0) / 3.0).clamp(46.0, 68.0);
        for (i, (key, ic, en, es, d)) in EVENTS.map(|e| (e.0, e.1, e.2, e.3, t(e.4, e.5))).into_iter().enumerate() {
            let b = Rect::new(r.x + 20.0 + (i % 3) as f32 * (ew + 10.0), r.y + 44.0 + (i / 3) as f32 * (eh + 8.0), ew, eh);
            let bid = sub(id("event"), i as u64);
            let (over, _, click) = ui.press(bid, b);
            let live = s(&run, "key") == key;
            ui.p.rrect(b, 12.0, if live { alpha(th.accent, 0.2) } else { rgba(0xffffff, if over { 0.07 } else { 0.035 }) }); ui.p.stroke(b, 12.0, 1.0, if live { th.accent } else { th.line });
            let fs = (eh - 14.0).min(44.0);
            if !self.eye.zor.port(ui, key, Rect::new(b.x + 8.0, b.cy() - fs / 2.0, fs, fs), 1.0) { ui.icon(ic, b.x + 8.0 + fs / 2.0, b.cy(), 19.0, th.accent); }
            ui.fit(b.x + 18.0 + fs, b.cy() - 2.0, t(en, es), 13.5, W::Bold, WHITE, b.w - fs - 24.0);
            ui.fit(b.x + 18.0 + fs, b.cy() + 14.0, d, 11.0, W::Medium, th.muted, b.w - fs - 24.0);
            if click && on {
                let who = self.players().iter().filter(|p| p["playing"] == true).map(|p| n(p, "id")).nth((ui.t * 997.0) as usize % self.players().len().max(1));   // the hunted one, by chance
                if matches!(key, "manhunt" | "lockdown") && who.is_none() && !live { ui.toast(Kind::Danger, t("Somebody has to be playing.", "Tiene que haber alguien jugando.")); }
                else { self.core.act("action", json!({"action": "event", "value": if live { "stop" } else { key }, "target": who}), if live { t("Over.", "Terminado.") } else { t("It begins.", "Empieza.") }); }
            }
        }
        if run.is_object() { ui.text_r(r.right() - 20.0, r.y + 28.0, &format!("{} · {}", EVENTS.iter().find(|e| e.0 == s(&run, "key")).map_or("", |e| t(e.2, e.3)), t("press it to stop it", "púlsalo para pararlo")), 12.5, W::Semibold, th.accent); }
    }

    fn friends(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        self.title(ui, &mut r, t("Invitations", "Invitaciones"), t("Your friends get in with a code: nothing to open on your router, nothing to type", "Tus amigos entran con un código: sin tocar el router y sin escribir direcciones"));
        let net = self.live.net.clone();
        let mut top = r.cut_top(188.0);
        let how = top.cut_right((top.w * 0.44).min(430.0));
        top.cut_right(16.0);
        self.invite_card(ui, top);
        ui.card(how, 16.0);
        ui.label(how.x + 20.0, how.y + 28.0, t("What your friend does", "Lo que hace tu amigo"));
        for (i, m) in [t("Opens Local Online, the launcher", "Abre Local Online, el lanzador"), t("Copies your message and presses Add a server", "Copia tu mensaje y pulsa Añadir servidor"), t("Presses Install once, and Play", "Pulsa Instalar una vez, y Jugar")].into_iter().enumerate() {
            let y = how.y + 56.0 + i as f32 * 38.0;
            ui.p.circle(how.x + 33.0, y, 13.0, alpha(th.accent, 0.16)); ui.text_c(how.x + 33.0, y + 4.5, &(i + 1).to_string(), 13.0, W::Black, th.accent);
            ui.fit(how.x + 56.0, y + 5.0, m, 13.5, W::Medium, WHITE, how.w - 70.0);
        }
        r.cut_top(16.0);
        let bans = list(&net["bans"]).to_vec();
        let foot = r.cut_bottom(if bans.is_empty() { 56.0 } else { 118.0 });
        r.h -= 16.0;
        ui.card(r, 16.0);
        ui.label(r.x + 20.0, r.y + 28.0, t("Connected over the internet", "Conectados por internet"));
        let f = list(&net["friends"]).to_vec();
        if f.is_empty() { ui.icon("globe", r.cx(), r.cy() - 6.0, 32.0, alpha(th.muted, 0.4)); ui.text_c(r.cx(), r.cy() + 34.0, t("Nobody yet. Send the invitation.", "Nadie todavía. Manda la invitación."), 13.5, W::Medium, th.muted); }
        let l = Rect::new(r.x + 8.0, r.y + 42.0, r.w - 16.0, r.h - 50.0);
        let y0 = ui.scroll_begin("friends", l);
        for (i, p) in f.iter().enumerate() {
            let b = Rect::new(l.x + 6.0, l.y + y0 + i as f32 * 60.0, l.w - 22.0, 54.0);
            ui.p.rrect(b, 12.0, rgba(0xffffff, 0.035));
            let direct = p["direct"] == true;
            ui.icon(if direct { "direct" } else { "relay" }, b.x + 26.0, b.cy(), 19.0, if direct { th.ok } else { th.warn });
            ui.fit(b.x + 50.0, b.cy() - 2.0, s(p, "name"), 14.5, W::Bold, WHITE, 200.0);
            ui.text(b.x + 50.0, b.cy() + 15.0, if direct { t("Direct", "Directo") } else { t("Through a relay (slower)", "Por un repetidor (más lento)") }, 11.5, W::Medium, th.muted);
            let ms = n(p, "rtt");
            ui.text_r(b.right() - 330.0, b.cy() + 5.0, &format!("{ms} ms"), 14.0, W::Bold, if ms < 60 { th.ok } else if ms < 130 { th.warn } else { th.bad });
            ui.text_r(b.right() - 210.0, b.cy() + 5.0, &format!("↑ {}  ↓ {}", bytes(n(p, "up") as u64), bytes(n(p, "down") as u64)), 12.5, W::Medium, th.muted);
            let pid = s(p, "id").to_string();
            if ui.button(&format!("fk{pid}"), Rect::new(b.right() - 192.0, b.y + 9.0, 90.0, 36.0), "", t("Kick out", "Expulsar"), Kind::Normal) { self.core.act("internet", json!({"op": "kick", "id": pid}), t("Out.", "Fuera.")); }
            if ui.button(&format!("fb{pid}"), Rect::new(b.right() - 94.0, b.y + 9.0, 84.0, 36.0), "", t("Ban", "Vetar"), Kind::Danger) { self.core.act("internet", json!({"op": "ban", "id": pid}), t("That PC cannot come back.", "Ese PC ya no puede volver.")); }
        }
        ui.scroll_end("friends", l, f.len() as f32 * 60.0);
        ui.card(foot, 16.0);
        ui.icon("refresh", foot.x + 28.0, foot.y + 28.0, 17.0, th.muted);
        ui.fit(foot.x + 50.0, foot.y + 33.0, t("Did the code end up where it should not? Make a new one: the old one stops working.", "¿El código ha llegado a quien no debía? Haz uno nuevo: el anterior deja de valer."), 13.5, W::Medium, th.muted, foot.w - 220.0);
        if ui.button_on("renew", Rect::new(foot.right() - 156.0, foot.y + 9.0, 142.0, 38.0), "", t("New code", "Código nuevo"), Kind::Normal, net["on"] == true && !self.live.other) { self.ask = Some(Ask::Renew); }
        let mut x = foot.x + 20.0;
        for b in &bans {
            let nm = s(b, "name");
            let w = ui.p.measure(nm, 12.5, W::Semibold) + 60.0;
            let c = Rect::new(x, foot.y + 68.0, w, 34.0);
            if c.right() > foot.right() - 14.0 { break; }
            ui.p.rrect(c, 17.0, alpha(th.bad, 0.13));
            ui.icon("ban", c.x + 17.0, c.cy(), 13.0, th.bad);
            ui.text(c.x + 30.0, c.cy() + 4.5, nm, 12.5, W::Semibold, WHITE);
            if ui.icon_button(&format!("ub{}", s(b, "id")), Rect::new(c.right() - 28.0, c.y + 5.0, 24.0, 24.0), "x", t("Let that PC in again", "Volver a dejar entrar a ese PC")) { self.core.act("internet", json!({"op": "unban", "id": s(b, "id")}), t("May come back.", "Ya puede volver.")); }
            x += w + 8.0;
        }
    }

    fn web(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        let p = self.live.panel.clone();
        let users = list(&p["users"]).to_vec();
        self.title(ui, &mut r, t("GodEye's users", "Usuarios de GodEye"), t("Who may use GodEye's page, and what each one can do", "Quién puede usar la página de GodEye y qué puede hacer cada uno"));
        if ui.button_on("w-open", Rect::new(r.right() - 190.0, r.y - 58.0, 190.0, 42.0), "globe", t("Open the page", "Abrir la página"), Kind::Primary, self.live.web || self.live.other) { open(&format!("http://127.0.0.1:{}/", self.core.app.web_port())); }
        let side = r.cut_right(320.0);
        r.cut_right(16.0);
        ui.card(r, 16.0);
        if users.is_empty() { ui.icon("shield", r.cx(), r.cy() - 16.0, 36.0, alpha(th.muted, 0.4)); ui.text_c(r.cx(), r.cy() + 28.0, t("Nobody has an account yet", "Nadie tiene cuenta todavía"), 14.0, W::Medium, th.muted); }
        let board = list(&p["game"]["board"]).to_vec();
        let l = Rect::new(r.x + 8.0, r.y + 10.0, r.w - 14.0, r.h - 18.0);
        let y0 = ui.scroll_begin("users", l);
        let mut y = l.y + y0;
        for u in &users {
            let nm = s(u, "name").to_string();
            let open_ = self.pass_for.as_deref() == Some(&nm);
            let h = 58.0 + if open_ { 104.0 } else { 0.0 };
            let b = Rect::new(l.x + 6.0, y, l.w - 18.0, h - 6.0);
            y += h;
            if b.y > l.bottom() || b.bottom() < l.y { continue; }
            ui.p.rrect(b, 12.0, rgba(0xffffff, 0.035));
            let role = s(u, "role");
            let c = eye::role_color(role);
            if !self.eye.zor.round(ui, role, b.x + 28.0, b.y + 26.0, 18.0, c) { ui.p.circle(b.x + 28.0, b.y + 26.0, 17.0, alpha(c, 0.18)); ui.icon(if role == "ADMIN" { "crown" } else { "user" }, b.x + 28.0, b.y + 26.0, 16.0, c); }
            ui.fit(b.x + 56.0, b.y + 24.0, &nm, 14.5, W::Bold, WHITE, b.w - 330.0);
            let cr = board.iter().find(|x| s(x, "user").eq_ignore_ascii_case(&nm) || s(x, "name").eq_ignore_ascii_case(&nm)).map(|x| format!(" · {} {}", thousands(n(x, "credits")), t("credits", "créditos"))).unwrap_or_default();
            ui.fit(b.x + 56.0, b.y + 41.0, &format!("{} {}{cr}", t("Last in:", "Última vez:"), u["lastLogin"].as_str().map_or(t("never", "nunca").to_string(), since)), 11.5, W::Medium, th.muted, b.w - 402.0);
            let at = ROLES.iter().position(|x| *x == role).unwrap_or(0);
            if let Some(i) = ui.segments(&format!("role{nm}"), Rect::new(b.right() - 330.0, b.y + 10.0, 240.0, 32.0), &["Hacker", "Police", "Operator", "Admin"].map(|x| match x { "Police" => t("Police", "Policía"), "Operator" => t("Oper.", "Oper."), x => x }), at) { if i != at { self.core.act("user", json!({"op": "role", "name": nm, "role": ROLES[i]}), t("Changed.", "Cambiado.")); } }
            if ui.icon_button(&format!("pw{nm}"), Rect::new(b.right() - 80.0, b.y + 10.0, 32.0, 32.0), "key", t("Password and credits", "Contraseña y créditos")) { self.pass_for = if open_ { None } else { Some(nm.clone()) }; self.pass.clear(); self.credits.clear(); }
            if ui.icon_button(&format!("rm{nm}"), Rect::new(b.right() - 42.0, b.y + 10.0, 32.0, 32.0), "trash", t("Delete the account", "Borrar la cuenta")) { self.ask = Some(Ask::DropUser(nm.clone())); }
            if open_ {
                let mut v = std::mem::take(&mut self.pass);
                ui.field_x("pw", Rect::new(b.x + 14.0, b.y + 56.0, b.w * 0.5 - 20.0, 40.0), &mut v, t("New password (8 or more)", "Contraseña nueva (8 o más)"), "lock", true, 200, W::Medium);
                if ui.button_on("pw-go", Rect::new(b.x + 14.0, b.y + 102.0, b.w * 0.5 - 20.0, 36.0), "", t("Change the password", "Cambiar la contraseña"), Kind::Normal, v.chars().count() >= 8) { self.core.act("user", json!({"op": "password", "name": nm, "password": v}), t("Password changed.", "Contraseña cambiada.")); v.clear(); }
                self.pass = v;
                let x = b.x + b.w * 0.5 + 6.0;
                let mut v = std::mem::take(&mut self.credits);
                ui.field_x("cr", Rect::new(x, b.y + 56.0, b.w * 0.5 - 20.0, 40.0), &mut v, t("Credits to give (or -500)", "Créditos para dar (o -500)"), "money", false, 7, W::Medium);
                let k: i64 = v.trim().parse().unwrap_or(0);
                if ui.button_on("cr-go", Rect::new(x, b.y + 102.0, b.w * 0.5 - 20.0, 36.0), "", t("Give credits", "Dar créditos"), Kind::Normal, k != 0) { self.core.act("grant", json!({"user": nm, "amount": k}), t("Done.", "Hecho.")); v.clear(); }
                self.credits = v;
            }
        }
        ui.scroll_end("users", l, users.len() as f32 * 58.0 + if self.pass_for.is_some() { 104.0 } else { 0.0 } + 8.0);
        ui.card(side, 16.0);
        let (x, w) = (side.x + 20.0, side.w - 40.0);
        ui.label(x, side.y + 28.0, t("New account", "Cuenta nueva"));
        let (mut a, mut b_, mut role) = std::mem::take(&mut self.new_user);
        ui.field_x("nu", Rect::new(x, side.y + 40.0, w, 42.0), &mut a, t("Name", "Nombre"), "user", false, 24, W::Medium);
        ui.field_x("np", Rect::new(x, side.y + 90.0, w, 42.0), &mut b_, t("Password (8 or more)", "Contraseña (8 o más)"), "lock", true, 200, W::Medium);
        if let Some(i) = ui.segments("nr", Rect::new(x, side.y + 142.0, w, 36.0), &["Hacker", t("Police", "Policía"), t("Oper.", "Oper."), "Admin"], role) { role = i; }
        if ui.button_on("nu-go", Rect::new(x, side.y + 190.0, w, 42.0), "plus", t("Make it", "Crear"), Kind::Primary, a.trim().len() >= 2 && b_.chars().count() >= 8) { self.core.act("user", json!({"op": "create", "name": a.trim(), "password": b_, "role": ROLES[role]}), t("Account made.", "Cuenta creada.")); a.clear(); b_.clear(); }
        self.new_user = (a, b_, role);
        ui.p.rrect(Rect::new(x, side.y + 252.0, w, 1.0), 0.0, th.line);
        let open_ = s(&p["settings"], "registration") == "open";
        ui.fit(x, side.y + 284.0, t("Friends may sign up", "Tus amigos se registran solos"), 13.5, W::Semibold, WHITE, w - 60.0);
        if ui.toggle("signup", x + w - 46.0, side.y + 279.0, open_) { self.core.act("settings", json!({"registration": if open_ { "closed" } else { "open" }}), ""); }
        ui.para(x, side.y + 310.0, t("Hackers use traffic and blackouts, the police send stars and roadblocks, operators change the sky and send messages.", "Los hackers usan semáforos y apagones, la policía manda estrellas y controles, los operadores cambian el cielo y mandan mensajes."), 12.5, th.muted, w, 5);
        if side.h > 420.0 { let g = &p["godeye"]; ui.label(x, side.y + 408.0, t("Now", "Ahora")); ui.text(x, side.y + 432.0, &format!("{} {}", n(g, "browsers"), t("pages open", "páginas abiertas")), 13.5, W::Semibold, WHITE); }
    }

    fn console(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        self.title(ui, &mut r, t("Console", "Consola"), t("What the server and GodEye write down", "Lo que van anotando el servidor y GodEye"));
        let server = self.core.log_of.load(std::sync::atomic::Ordering::Relaxed);
        if let Some(i) = ui.segments("which", Rect::new(r.right() - 260.0, r.y - 56.0, 260.0, 38.0), &[t("Server", "Servidor"), "GodEye"], !server as usize) { self.core.log_of.store(i == 0, std::sync::atomic::Ordering::Relaxed); ui.scroll_reset("log"); }
        let foot = r.cut_bottom(48.0);
        r.h -= 12.0;
        ui.p.rrect(r, 14.0, rgb(0x05080c)); ui.p.stroke(r, 14.0, 1.0, th.line);
        let l = Rect::new(r.x + 6.0, r.y + 8.0, r.w - 10.0, r.h - 16.0);
        let log = self.live.log.clone();
        let h = log.len() as f32 * 18.0;
        let stick = ui.at_end("log", l, h);
        let y0 = ui.scroll_begin("log", l);
        for (i, e) in log.iter().enumerate() {
            let y = l.y + y0 + i as f32 * 18.0;
            if y > l.bottom() || y < l.y - 18.0 { continue; }
            let c = if e.contains("ERROR") { th.bad } else if e.contains("WARN") { th.warn } else { rgb(0xa9b9c8) };
            let (time, rest) = e.split_once(' ').unwrap_or(("", e));
            let tm = clock(time);
            let x = if tm.is_empty() { l.x + 12.0 } else { ui.text(l.x + 12.0, y + 13.0, &tm, 12.0, W::Mono, alpha(th.muted, 0.7)); l.x + 84.0 };
            ui.fit(x, y + 13.0, if tm.is_empty() { e } else { rest }, 12.0, W::Mono, c, l.right() - x - 14.0);
        }
        ui.scroll_end("log", l, h);
        if stick { ui.scroll_to_end("log", l, h); }
        let mut v = std::mem::take(&mut self.line);
        let go = ui.field_x("line", Rect::new(foot.x, foot.y, foot.w - 124.0, 46.0), &mut v, t("A command for the server: time 21 30, weather RAIN, freeze on…", "Una orden para el servidor: time 21 30, weather RAIN, freeze on…"), "terminal", false, 110, W::Mono);
        let ok = self.on() && !v.trim().is_empty();
        if ui.button_on("line-go", Rect::new(foot.right() - 114.0, foot.y, 114.0, 46.0), "send", t("Run", "Mandar"), Kind::Primary, ok) || (go && ok) { let c = v.trim().to_string(); self.core.command(c.clone(), c, t("Done.", "Hecho.")); v.clear(); }
        self.line = v;
    }

    fn settings(&mut self, ui: &mut Ui, mut r: Rect) {
        let th = ui.th;
        self.title(ui, &mut r, t("Settings", "Ajustes"), t("They are kept on this PC; the ones of the game change at once", "Se guardan en este PC; los del juego cambian al momento"));
        let old = self.rules.clone();
        let mut left = r.cut_left(r.w * 0.5 - 8.0);
        r.cut_left(16.0);
        let c = left.cut_top(330.0);
        ui.card(c, 16.0);
        let (x, w) = (c.x + 20.0, c.w - 40.0);
        ui.label(x, c.y + 28.0, t("The server's name", "Nombre del servidor"));
        let mut v = std::mem::take(&mut self.rules.name);
        ui.field_x("sname", Rect::new(x, c.y + 38.0, w, 42.0), &mut v, "GTA Local Online", "server", false, 40, W::Semibold);
        self.rules.name = v;
        ui.label(x, c.y + 106.0, t("Welcome line in the launcher", "Frase de bienvenida en el lanzador"));
        let mut v = std::mem::take(&mut self.motd);
        ui.field_x("motd", Rect::new(x, c.y + 116.0, w, 42.0), &mut v, t("Tonight, races at 22:00", "Esta noche, carreras a las 22:00"), "message", false, 100, W::Medium);
        self.motd = v;
        ui.text(x, c.y + 190.0, t("People at once", "Gente a la vez"), 14.0, W::Semibold, WHITE);
        ui.text_r(x + w, c.y + 190.0, &self.rules.max.to_string(), 16.0, W::Black, th.accent);
        if let Some(f) = ui.slider("max", Rect::new(x, c.y + 198.0, w, 30.0), (self.rules.max - 2) as f32 / 30.0) { self.rules.max = 2 + (f * 30.0).round() as i64; }
        ui.text(x, c.y + 258.0, t("Players can hurt each other", "Los jugadores se pueden hacer daño"), 14.0, W::Semibold, WHITE);
        if ui.toggle("pvp", x + w - 46.0, c.y + 253.0, self.rules.pvp) { self.rules.pvp ^= true; }
        ui.text(x, c.y + 296.0, t("New people may come in", "Puede entrar gente nueva"), 14.0, W::Semibold, WHITE);
        if ui.toggle("reg", x + w - 46.0, c.y + 291.0, self.rules.open) { self.rules.open ^= true; }
        left.cut_top(16.0);
        ui.card(left, 16.0);
        ui.text(x, left.y + 38.0, t("Turn the server on when this app opens", "Encender el servidor al abrir esta app"), 14.0, W::Semibold, WHITE);
        if ui.toggle("auto-on", x + w - 46.0, left.y + 33.0, self.conf.start_on_open) { self.conf.start_on_open ^= true; self.conf.save(&self.root); }
        ui.text(x, left.y + 80.0, t("Language", "Idioma"), 14.0, W::Semibold, WHITE);
        if let Some(i) = ui.segments("lang", Rect::new(x + w - 220.0, left.y + 58.0, 220.0, 36.0), &["Español", "English"], !spanish() as usize) { set_spanish(i == 0); self.conf.lang = if i == 0 { "es" } else { "en" }.into(); self.conf.save(&self.root); }
        if left.h > 150.0 && ui.button("folder", Rect::new(x, left.y + 108.0, w, 40.0), "folder", t("The server's folder", "Carpeta del servidor"), Kind::Ghost) { open_path(self.core.paths.toml.parent().unwrap_or(&self.root)); }
        let dirty = self.rules != self.saved || self.motd != self.core.app.motd();
        let _ = old;
        // the copies
        ui.card(r, 16.0);
        ui.label(r.x + 20.0, r.y + 28.0, t("Copies of everything", "Copias de todo"));
        ui.para(r.x + 20.0, r.y + 50.0, t("Characters, money and cars. One a day by itself, and whenever you want.", "Personajes, dinero y coches. Una al día sola, y cuando quieras."), 12.5, th.muted, r.w - 190.0, 2);
        if ui.button("bk", Rect::new(r.right() - 156.0, r.y + 18.0, 138.0, 40.0), "backup", t("Copy now", "Copiar ahora"), Kind::Primary) { self.core.backup(); }
        let l = Rect::new(r.x + 8.0, r.y + 84.0, r.w - 14.0, r.h - 92.0);
        let b = self.live.backups.clone();
        if b.is_empty() { ui.text_c(l.cx(), l.cy(), t("No copies yet", "Aún no hay copias"), 13.5, W::Medium, th.muted); }
        let y0 = ui.scroll_begin("copies", l);
        for (i, (p, size, at)) in b.iter().enumerate() {
            let e = Rect::new(l.x + 6.0, l.y + y0 + i as f32 * 54.0, l.w - 18.0, 48.0);
            ui.p.rrect(e, 11.0, rgba(0xffffff, 0.035));
            let nm = p.file_stem().unwrap_or_default().to_string_lossy().into_owned();
            let kind = if nm.ends_with("-daily") { t("Daily", "Diaria") } else if nm.ends_with("-before-restore") { t("Before going back", "Antes de recuperar") } else { t("Yours", "Tuya") };
            ui.icon("backup", e.x + 24.0, e.cy(), 17.0, th.accent);
            ui.fit(e.x + 46.0, e.cy() - 2.0, &godeye::util::local_date(*at), 13.5, W::Bold, WHITE, e.w - 170.0);
            ui.text(e.x + 46.0, e.cy() + 14.0, &format!("{kind} · {}", bytes(*size)), 11.5, W::Medium, th.muted);
            if ui.button_on(&format!("rs{i}"), Rect::new(e.right() - 112.0, e.y + 7.0, 102.0, 34.0), "", t("Go back", "Recuperar"), Kind::Normal, self.live.power == Power::Off) { self.ask = Some(Ask::Restore(p.clone())); }
        }
        ui.scroll_end("copies", l, b.len() as f32 * 54.0);
        if dirty {
            let k = ui.enter(id("dirty"), 0.0, 6.0);
            let b = Rect::new(ui.w / 2.0 - 110.0, ui.h - 76.0 + (1.0 - k) * 40.0, 430.0, 58.0);
            ui.p.shadow(b.dy(8.0), 16.0, 30.0, rgba(0, 0.6)); ui.p.rrect(b, 16.0, rgb(0x15212d)); ui.p.stroke(b, 16.0, 1.0, th.accent);
            ui.text(b.x + 20.0, b.cy() + 5.0, t("Unsaved changes", "Cambios sin guardar"), 14.0, W::Semibold, WHITE);
            if ui.button("undo", Rect::new(b.right() - 226.0, b.y + 9.0, 96.0, 40.0), "", t("Undo", "Deshacer"), Kind::Ghost) { self.rules = self.saved.clone(); self.motd = self.core.app.motd(); }
            if ui.button("save", Rect::new(b.right() - 122.0, b.y + 9.0, 112.0, 40.0), "check", t("Save", "Guardar"), Kind::Primary) {
                let named = self.rules.name != self.saved.name;
                match self.core.rules(&self.rules, &self.saved) { Ok(()) => { self.saved = self.rules.clone(); self.core.act("settings", json!({"motd": self.motd}), if named && self.on() { t("Saved. The new name shows after a restart.", "Guardado. El nombre nuevo sale al reiniciar.") } else { t("Saved.", "Guardado.") }); } Err(e) => ui.toast(Kind::Danger, e) }
            }
        } else { ui.forget(id("dirty")); }
    }

    /// the first time: the server's name, and on
    fn first(&mut self, ui: &mut Ui) {
        let all = Rect::new(0.0, 0.0, ui.w, ui.h);
        let th = ui.th;
        ui.p.scene(all, 0.0, ui.t, 0.0, 0.0, 1.0, 3.0, 1.0);
        ui.p.rrect_v(all, 0.0, rgba(0x070b10, 0.45), rgba(0x070b10, 0.55));
        let bar = ui.title_bar(44.0);
        ui.drag_area(bar);
        let k = ui.enter(id("first"), 0.1, 2.8);
        let (cx, y) = (ui.w / 2.0, ui.h / 2.0 - 150.0 + (1.0 - k) * 24.0);
        ui.p.text_t(cx, y, t("YOUR OWN CITY", "TU PROPIA CIUDAD"), 58.0, W::Black, alpha(WHITE, k), Align::Center, -1.6);
        ui.text_c(cx, y + 34.0, t("This PC will be the server. Your friends come in with a code.", "Este PC será el servidor. Tus amigos entran con un código."), 17.0, W::Medium, rgba(0xffffff, 0.85 * k));
        let b = Rect::new(cx - 230.0, y + 70.0, 460.0, 190.0);
        ui.p.rrect(b, 18.0, rgba(0x0b121a, 0.90 * k)); ui.p.stroke(b, 18.0, 1.0, th.line);
        ui.label(b.x + 28.0, b.y + 34.0, t("What is it called?", "¿Cómo se llama?"));
        let mut v = std::mem::take(&mut self.rules.name);
        let go = ui.field_x("first-name", Rect::new(b.x + 26.0, b.y + 46.0, b.w - 52.0, 50.0), &mut v, "GTA Local Online", "server", false, 40, W::Bold);
        self.rules.name = v;
        if ui.button("first-go", Rect::new(b.x + 26.0, b.y + 112.0, b.w - 52.0, 54.0), "power", t("Turn my server on", "Encender mi servidor"), Kind::Primary) || go {
            if self.rules.name.trim().is_empty() { self.rules.name = "GTA Local Online".into(); }
            let _ = self.rules.write(&self.core.paths.toml);
            self.saved = self.rules.clone();
            self.conf.ready = true; self.conf.start_on_open = true; self.conf.save(&self.root);
            self.core.start();
            if !self.live.other { self.core.act("internet", json!({"op": "on"}), ""); }
        }
    }
    fn questions(&mut self, ui: &mut Ui) {
        let Some(a) = self.ask.clone() else { return };
        let th = ui.th;
        let people = list(&self.live.state["players"]).len();
        let (head, body, no, yes, ic): (String, String, &str, &str, &str) = match &a {
            Ask::Quit => (t("Turn the server off too?", "¿Apagar también el servidor?").into(), if people > 0 { format!("{} {}", people, t("playing now. If it stays on, your own network keeps playing, but friends over the internet are cut: their way in is this app.", "jugando ahora. Si se queda encendido, tu red sigue jugando, pero los amigos por internet se cortan: entran a través de esta app.")) } else { t("If it stays on, your own network can still come in. Friends over the internet need this app open.", "Si se queda encendido, tu red puede seguir entrando. Los amigos por internet necesitan esta app abierta.").into() }, t("Leave it on", "Dejarlo encendido"), t("Turn it off", "Apagarlo"), "power"),
            Ask::Stop => (t("Turn it off with people inside?", "¿Apagar con gente dentro?").into(), format!("{people} {}", t("playing. Everything is saved, and they go back to their start screen.", "jugando. Todo se guarda y vuelven a su pantalla de inicio.")), t("Not now", "Ahora no"), t("Turn it off", "Apagarlo"), "power"),
            Ask::Ban(_, nm) => (format!("{} {nm}?", t("Do not let in", "¿Vetar a")), t("That account cannot come back until you let it in again, here.", "Esa cuenta no puede volver hasta que tú la dejes entrar otra vez, aquí mismo.").into(), t("Cancel", "Cancelar"), t("Do not let in", "Vetar"), "ban"),
            Ask::Restore(p) => (t("Go back to this copy?", "¿Volver a esta copia?").into(), format!("{} {}", self.live.backups.iter().find(|b| b.0 == *p).map(|b| godeye::util::local_date(b.2)).unwrap_or_default(), t("— what is there now is kept as one more copy.", "— lo que hay ahora se guarda como otra copia.")), t("Cancel", "Cancelar"), t("Go back", "Recuperar"), "backup"),
            Ask::Renew => (t("Make a new code?", "¿Hacer un código nuevo?").into(), t("The one you sent stops working, and whoever is in over the internet goes out. Their characters stay.", "El que mandaste deja de valer y quien esté dentro por internet sale. Sus personajes se quedan.").into(), t("Cancel", "Cancelar"), t("New code", "Código nuevo"), "refresh"),
            Ask::DropUser(nm) => (format!("{} {nm}?", t("Delete the account", "¿Borrar la cuenta")), t("Only GodEye's: the character in the game stays.", "Solo la de GodEye: su personaje del juego se queda.").into(), t("Cancel", "Cancelar"), t("Delete", "Borrar"), "trash"),
        };
        let (r, out) = ui.modal("ask", 500.0, 246.0);
        let (x, w) = (r.x + 32.0, r.w - 64.0);
        ui.fit(x, r.y + 50.0, &head, 22.0, W::Black, WHITE, w - 30.0);
        ui.para(x, r.y + 82.0, &body, 14.0, th.muted, w, 4);
        if ui.icon_button("ask-x", Rect::new(r.right() - 46.0, r.y + 14.0, 32.0, 32.0), "x", "") || out { self.ask = None; }
        let bw = w / 2.0 - 6.0;
        if ui.button("ask-no", Rect::new(x, r.bottom() - 74.0, bw, 48.0), "", no, Kind::Normal) { self.ask = None; if a == Ask::Quit { self.core.end(false); self.done = true; } }
        if ui.button("ask-yes", Rect::new(x + bw + 12.0, r.bottom() - 74.0, bw, 48.0), ic, yes, Kind::Danger) {
            self.ask = None;
            match a {
                Ask::Quit => { self.core.end(true); self.done = true; }
                Ask::Stop => self.core.stop(),
                Ask::Ban(u, nm) => self.core.command(format!("ban {u}"), format!("{} {nm}", t("Do not let in:", "Vetar a")), format!("{nm}: {}", t("cannot come back.", "ya no puede volver."))),
                Ask::Restore(p) => self.core.restore(p),
                Ask::Renew => self.core.act("internet", json!({"op": "renew"}), t("New code: send the invitation again.", "Código nuevo: manda la invitación otra vez.")),
                Ask::DropUser(nm) => self.core.act("user", json!({"op": "delete", "name": nm}), t("Deleted.", "Borrada.")),
            }
        }
        ui.pop_layer();
        if self.ask.is_none() { ui.forget(id("ask")); }
    }
}
/// a server is on already
fn port_taken(port: u16) -> bool { std::net::TcpStream::connect_timeout(&([127, 0, 0, 1], port).into(), std::time::Duration::from_millis(300)).is_ok() }

impl App for Host {
    fn theme(&self) -> Theme { GODEYE }
    fn idle(&self, focused: bool) -> f32 { if focused { if matches!(self.page, Page::Home | Page::World) || !self.conf.ready { 1.0 / 24.0 } else { 0.2 } } else { 0.7 } }
    fn done(&self) -> bool { self.done }
    fn close(&mut self) -> bool { if matches!(self.live.power, Power::On | Power::Starting) && !self.live.other { self.ask = Some(Ask::Quit); return false; } self.core.end(false); true }
    fn paint(&mut self, g: &mut Gfx) { if self.page == Page::Map && self.eye.three && self.conf.ready { self.eye.m3.paint(g); } }
    fn frame(&mut self, ui: &mut Ui) {
        self.live = self.core.live.lock().unwrap().clone();
        let front = self.core.app.front_dir().join("zorua");
        self.eye.zor.load(ui, &front);
        for (k, m, f) in std::mem::take(&mut *self.core.toasts.lock().unwrap()) { let f = self.eye.zor.on().then(|| zorua::face(f)); ui.toast_with(k, m, f); }
        if !self.conf.ready { return self.first(ui); }
        let th = ui.th;
        let all = Rect::new(0.0, 0.0, ui.w, ui.h);
        ui.p.rrect(all, 0.0, th.bg);
        let mut body = all;
        let rail = body.cut_left(222.0);
        if self.page == Page::Map { self.eye_page(ui, body); }
        let bar = ui.title_bar(40.0);
        self.rail(ui, rail);
        let k = ui.enter(sub(id("pg"), self.page as u64), 0.0, 6.0);
        for p in PAGES { if p.0 != self.page { ui.forget(sub(id("pg"), p.0 as u64)); } }
        let r = Rect::new(body.x + 26.0, 52.0 + (1.0 - k) * 14.0, body.w - 52.0, body.h - 52.0 - 24.0);
        match self.page { Page::Home => self.home(ui, r), Page::People => self.people(ui, r), Page::World => self.world(ui, r), Page::Friends => self.friends(ui, r), Page::Web => self.web(ui, r), Page::Log => self.console(ui, r), Page::Settings => self.settings(ui, r), Page::Map => {} }
        self.eye_rest(ui.t);
        self.questions(ui);
        ui.drag_area(bar);
    }
}

fn main() {
    let _t = Instant::now();
    let r = Host::new().and_then(|h| run(Options { title: "Local Online Host", app_id: "local-online-host", size: (1360.0, 860.0), min: (1120.0, 720.0), icon: icon(include_bytes!("../../icons/host.png")) }, h));
    if let Err(e) = r { let _ = std::fs::write(data_dir("Host").join("error.txt"), &e); eprintln!("{e}"); std::process::exit(1); }
}
