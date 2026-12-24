//! GodEye inside the app: the same page the browser has (godeye/frontend), drawn here. The header, the map in 2D or 3D with its
//! rewind, the live camera, the controls at the side (police, hacks, driving them, lights, power, world, cameras, events), the
//! message box, the players' cards, the feed, the Hack Credits with their minigames, and the panel over the map.
use crate::{map::{color_of, gadget, marker, place_name, tag, Rewind}, map3d::{Body, Look, Map3d, Sky}, video::Video, zorua::Zorua, *};
use std::{collections::HashMap, sync::Arc};

pub struct Eye {
    pub three: bool, pub m3: Map3d, pub zor: Zorua, away: f32, tab: usize, looks: HashMap<i64, (u64, Option<Arc<Look>>)>, layers: bool,
    video: Option<Video>, big: bool, streams: Value, streams_at: f32, cam: i64, lights: usize, power: usize, clock: String, placing: Option<&'static str>, rpress: Option<(f32, f32)>,
    to_all: bool, drive: Option<Value>, drive_at: f32, seen: f32, let_go: i64, steer_at: f32, pads: [bool; 8], play: bool, hack: Option<Hack>, flash: Option<(bool, &'static str, f32)>, panel: bool, auto: Option<bool>, grant: (usize, String), shore: bool,
}
/// a minigame being played: for a hack that waits for it, or only for the fun of it
struct Hack { p: Value, action: String, body: Option<Value>, t0: f32, said: Vec<i64>, lit: Option<(usize, f32)>, end: Option<(Value, f32)> }
impl Eye {
    pub fn new(m3: Map3d, three: bool, play: bool) -> Eye {
        Eye { three: three && m3.has(), m3, zor: Zorua::default(), away: 0.0, tab: 0, looks: HashMap::new(), layers: false, video: None, big: false, streams: json!([]), streams_at: -9.0, cam: 0, lights: 1, power: 1, clock: String::new(), placing: None, rpress: None,
            to_all: false, drive: None, drive_at: -9.0, seen: 0.0, let_go: 0, steer_at: 0.0, pads: [false; 8], play, hack: None, flash: None, panel: false, auto: None, grant: Default::default(), shore: false }
    }
}
type Btn = (&'static str, &'static str, &'static str, &'static str, &'static str);   // action, value, icon, English, Spanish
const POLICE: [Btn; 7] = [("wanted", "+1", "star", "+1 star", "+1 estrella"), ("wanted", "+2", "star", "+2 stars", "+2 estrellas"), ("wanted", "0", "x", "Clear stars", "Sin estrellas"), ("alert", "", "siren", "Police alert", "Alerta policial"), ("roadblock", "", "barrier", "Roadblock", "Control policial"),
    ("spikes", "", "warn", "Spike strips", "Pinchos"), ("heli", "", "heli", "Helicopter", "Helicóptero")];
const HACKS: [Btn; 7] = [("drone", "", "drone", "Taser drone", "Dron táser"), ("rcbomb", "", "car", "RC Bandito C4", "RC Bandito C4"), ("taxis", "", "car", "Hack Knoway", "Hackear Knoway"), ("emp", "", "bolt", "EMP", "PEM"), ("brakes", "", "stop", "Cut brakes", "Cortar frenos"), ("jam", "", "wifi", "Jam radar", "Anular radar"), ("swarm", "", "users", "Traffic attack", "Tráfico loco")];
const FREE: [Btn; 2] = [("freerc", "", "car", "Drive an RC Bandito", "Conducir RC Bandito"), ("freeknoway", "", "car", "Drive a Knoway", "Conducir Knoway")];
const LIGHTS: [Btn; 4] = [("traffic", "red", "traffic", "All red", "Todos en rojo"), ("traffic", "green", "traffic", "All green", "Todos en verde"), ("traffic", "random", "dice", "Random", "Al azar"), ("traffic", "normal", "check", "Normal", "Normal")];
const POWER: [Btn; 2] = [("blackout", "on", "bolt", "Blackout", "Apagón"), ("blackout", "off", "sun", "Lights on", "Volver la luz")];
const TIMES: [Btn; 6] = [("time", "dawn", "sun", "Dawn", "Amanecer"), ("time", "day", "sun", "Day", "Día"), ("time", "dusk", "moon", "Dusk", "Atardecer"), ("time", "night", "moon", "Night", "Noche"), ("time", "freeze", "pause", "Stop the clock", "Parar el reloj"), ("time", "run", "play", "Run the clock", "Soltar el reloj")];
const VIEWS: [(&str, &str, &str, &str); 7] = [("follow", "eye", "Follow", "Seguir"), ("third", "user", "Third person", "Tercera persona"), ("chase", "car", "Chase", "Persecución"), ("heli", "heli", "Helicopter", "Helicóptero"), ("drone", "drone", "Drone", "Dron"), ("cinematic", "camera", "Cinematic", "Cinemática"), ("gadget", "target", "Hack cam", "Cámara del hackeo")];
const SECONDS: [i64; 4] = [60, 120, 300, 0];
pub const RED: Col = rgb(0xff4d5e);
const BLUE: Col = rgb(0x5b8cff);
const STAR: Col = rgb(0xffd23f);
pub fn role_color(role: &str) -> Col { match role { "ADMIN" => STAR, "HACKER" => rgb(0xc792ff), "DISPATCH" => BLUE, _ => rgb(0x7cfc8a) } }
fn needs_player(a: &str) -> bool { ON_PLAYER.iter().any(|x| x.0 == a) || matches!(a, "wanted" | "move") }
fn name_of(st: &Value, id: i64) -> Option<String> { list(&st["players"]).iter().find(|p| n(p, "id") == id).map(|p| s(p, "name").to_string()) }
fn driver_of(c: &Value) -> String { let d = s(c, "driver"); if d.is_empty() { t("Free drive", "Conducción libre").into() } else { d.into() } }
fn age(d: i64) -> String { if d < 60 { format!("{d} s") } else if d < 3600 { format!("{} min", d / 60) } else if d < 86400 { format!("{} h {} min", d / 3600, d % 3600 / 60) } else { format!("{} d", d / 86400) } }
fn gb(b: f64) -> String { if b >= 1073741824.0 { format!("{:.1} GB", b / 1073741824.0) } else { format!("{:.0} MB", b / 1048576.0) } }
fn min_sec(s: i64) -> String { format!("{}:{:02}", s.max(0) / 60, s.max(0) % 60) }

/// one line of the feed, as a sentence
pub fn sentence(e: &Value, st: &Value) -> String {
    let line = s(e, "line");
    let w: Vec<&str> = line.split(' ').collect();
    let g = |i: usize| w.get(i).copied().unwrap_or("");
    let at = |v: &str| if v == "all" { t("everybody", "todos").to_string() } else {
        let k: i64 = v.parse().unwrap_or(-1);
        name_of(st, k).or_else(|| Some(s(e, "targetName").to_string()).filter(|x| !x.is_empty())).or_else(|| list(&st["cameras"]).iter().find(|c| n(c, "id") == k).map(|c| if s(c, "driver").is_empty() { s(c, "name").to_string() } else { format!("{} {}", t("the car of", "el coche de"), s(c, "driver")) })).unwrap_or(format!("{} {v}", t("player", "jugador")))
    };
    let a = at(g(1));
    let cam = |v: &str| list(&st["cameras"]).iter().any(|c| n(c, "id").to_string() == v);
    let ev = |k: &str| EVENTS.iter().find(|x| x.0 == k).map_or(k.to_string(), |x| t(x.2, x.3).to_string());
    match g(0) {
        "wanted" => if g(2) == "0" { format!("{} {a}", t("cleared the stars of", "le quitó las estrellas a")) } else if g(2).starts_with('+') { format!("{} {a}: {}★", t("raised the wanted level of", "le subió la búsqueda a"), g(2)) } else { format!("{} {a}: {}★", t("set the wanted level of", "puso el nivel de búsqueda de"), g(2)) },
        "alert" => format!("{} {a}", t("sent a police alert to", "lanzó una alerta policial a")), "roadblock" => format!("{} {a}", t("set up a roadblock ahead of", "montó un control delante de")),
        "heli" => format!("{} {a}", t("sent a police helicopter after", "mandó un helicóptero a por")), "spikes" => format!("{} {a}", t("laid spike strips ahead of", "puso pinchos delante de")),
        "emp" => format!("{} {a}", t("switched off, with an EMP, the car of", "apagó con un PEM el coche de")), "brakes" => format!("{} {a}", t("cut the brakes of", "le cortó los frenos a")), "jam" => format!("{} {a}", t("jammed the radar of", "anuló el radar de")),
        "swarm" => format!("{} {a}", t("turned the traffic against", "puso el tráfico en contra de")), "heal" => format!("{} {a}", t("healed", "curó a")), "move" => format!("{} {a}", t("moved", "trasladó a")),
        "drop" => format!("{} {a}", t("dropped a supply crate for", "soltó una caja de suministros para")),
        "mark" => if g(2) == "clear" { t("cleared the marks on the map", "quitó las marcas del mapa").into() } else { format!("{} «{}» {} {a}", t("marked", "marcó"), w.get(4..).unwrap_or(&[]).join(" "), t("for", "para")) },
        "freeze" => if g(1) == "on" { t("stopped the clock", "paró el reloj").into() } else { t("set the clock running", "volvió a poner en marcha el reloj").into() },
        "drone" => format!("{} {a}", t("sent a taser drone after", "mandó un dron táser a por")),
        "rcbomb" => if cam(g(1)) { t("took an RC Bandito for a drive", "sacó a pasear un RC Bandito").into() } else { format!("{} {a}", t("sent an RC Bandito packed with C4 at", "mandó un RC Bandito con C4 a por")) },
        "taxis" => if cam(g(1)) { t("took a Knoway for a drive", "sacó a pasear un Knoway").into() } else { format!("{} {a}", t("hacked the Knoway cars to ram", "hackeó los Knoway para embestir a")) },
        "traffic" => match g(1) { "normal" => t("put the traffic lights back to normal", "devolvió los semáforos a la normalidad").into(), v => format!("{} {}{}", t("turned every traffic light", "puso todos los semáforos"), match v { "red" => t("red", "en rojo"), "green" => t("green", "en verde"), _ => t("crazy", "al azar") }, if g(2) != "0" && !g(2).is_empty() { format!(", {} s", g(2)) } else { String::new() }) },
        "blackout" => if g(1) == "on" { t("cut the city's power", "dejó la ciudad sin luz").into() } else { t("turned the power back on", "devolvió la luz").into() },
        "weather" => if g(1) == "auto" { t("let the weather run on its own", "dejó que el tiempo cambie solo").into() } else { format!("{} {}", t("changed the weather:", "cambió el tiempo:"), weather(g(1)).to_lowercase()) },
        "time" => format!("{} {:0>2}:{:0>2}", t("set the time to", "puso la hora a las"), g(1), g(2)),
        "notify" => format!("{} {a}: «{}»", t("wrote to", "escribió a"), w.get(2..).unwrap_or(&[]).join(" ")),
        "event" => if g(2).is_empty() { format!("{} {}", t("started the event", "empezó el evento"), ev(g(1))) } else { format!("{} {}: {}", t("started the event", "empezó el evento"), ev(g(1)), at(g(2))) },
        "eventEnd" => format!("{}: {}", t("The event is over", "Terminó el evento"), ev(g(1))), "eventStop" => format!("{} {}", t("stopped the event", "paró el evento"), ev(g(1))),
        "bounty" => format!("{} {a}: ◈ {}", t("collected a bounty on", "cobró una recompensa por"), g(2)),
        "camera" => format!("{} {}", t("put a camera on", "puso una cámara en"), if g(2) == "cctv" { list(&st["cctv"]).iter().find(|c| s(c, "id") == g(3)).map_or(g(3).to_string(), |c| s(c, "name").to_string()) } else { format!("{} ({})", at(g(3)), VIEWS.iter().find(|v| v.0 == g(2)).map_or(g(2), |v| t(v.2, v.3)).to_lowercase()) }),
        _ => line.into(),
    }
}
/// the minigames' names, which the server says in English
fn title(k: &str) -> &str { if !spanish() { return k; } match k { "IGNITION KEY" => "LLAVE DE CONTACTO", "SIGNAL PATTERN" => "PATRÓN DE SEÑAL", "RADIO HANDSHAKE" => "SALUDO DE RADIO", "MEMORY DUMP" => "VOLCADO DE MEMORIA", "ECU FIRMWARE" => "FIRMWARE DE LA ECU", "DISPATCH LOG" => "REGISTRO POLICIAL", "TRAFFIC GRID" => "RED DE TRÁFICO", "POWER GRID" => "RED ELÉCTRICA", "SIGNAL ROUTER" => "ROUTER DE SEÑAL", "POLICE NETWORK" => "RED POLICIAL", "DISPATCH RELAY" => "ENLACE POLICIAL", "CCTV UPLINK" => "ENLACE CCTV", k => k } }
pub fn weather(k: &str) -> &str { match k { "SNOW" => t("Snow", "Nieve"), "SNOWLIGHT" => t("Light snow", "Nieve ligera"), "BLIZZARD" => t("Blizzard", "Ventisca"), "XMAS" => t("Christmas", "Navidad"), "HALLOWEEN" => "Halloween", "NEUTRAL" => t("Neutral", "Neutro"), "auto" => t("By itself", "Automático"), k => WEATHER.iter().find(|w| w.0 == k).map_or(k, |w| t(w.2, w.3)) } }

impl Host {
    fn chosen(&self) -> Option<Value> { let i = self.map.sel?; self.players().into_iter().find(|p| n(p, "id") == i) }
    fn chosen_in(&self) -> Option<Value> { self.chosen().filter(|p| p["playing"] == true) }
    /// what GodEye's buttons do; some need somebody chosen, and the hacks their minigame when the owner wants to play it
    fn order(&mut self, ui: &mut Ui, mut b: Value) {
        let a = s(&b, "action").to_string();
        if needs_player(&a) || (a == "event" && matches!(s(&b, "value"), "manhunt" | "lockdown")) {
            let Some(p) = self.chosen_in() else { let f = self.eye.zor.on().then(|| zorua::face("error")); ui.toast_with(Kind::Danger, t("Pick a player who is in the world first.", "Elige antes a alguien que esté jugando."), f); return };
            b["target"] = p["id"].clone();
        }
        if matches!(a.as_str(), "freerc" | "freeknoway") && self.eye.cam > 0 { b["camera"] = json!(self.eye.cam); }
        if self.eye.play && !matches!((a.as_str(), s(&b, "value")), ("traffic", "normal") | ("blackout", "off") | ("wanted", "0")) {
            if let Some(p) = self.core.app.owner_puzzle(&a) { self.eye.hack = Some(Hack { p, action: a, body: Some(b), t0: ui.t, said: vec![], lit: None, end: None }); return; }
        }
        self.send(ui, b);
    }
    fn send(&mut self, ui: &mut Ui, b: Value) {
        let a = s(&b, "action").to_string();
        if matches!(a.as_str(), "camera" | "freerc" | "freeknoway") && self.eye.video.is_none() { self.watch_first(ui, true); }   // what the camera shows now, at once
        let v = s(&b, "value");
        let done = match a.as_str() {
            "notify" => t("Message sent.", "Mensaje enviado.").to_string(), "mark" if v == "clear" => t("Marks removed.", "Marcas quitadas.").into(), "mark" => t("Marked on the map.", "Marcado en el mapa.").into(), "drop" => t("A crate is on its way down.", "La caja ya está bajando.").into(), "move" => t("On the way.", "En camino.").into(),
            "event" => if v == "stop" { t("Over.", "Terminado.").into() } else { t("It begins.", "Empieza.").into() },
            _ => POLICE.iter().chain(&HACKS).chain(&FREE).chain(&LIGHTS).chain(&POWER).chain(&TIMES).find(|x| x.0 == a && (x.1 == v || x.1.is_empty())).map(|x| format!("{}{}", t(x.3, x.4), b["target"].as_i64().and_then(|i| name_of(&self.live.state, i)).map_or(String::new(), |w| format!(": {w}")))).unwrap_or_else(|| t("Done.", "Hecho.").into()),
        };
        self.eye.drive_at = -9.0;
        self.core.act("action", b, done);
    }

    pub fn eye_page(&mut self, ui: &mut Ui, r: Rect) {
        let st = self.live.state.clone();
        self.eye.away = ui.t;
        if ui.i.key(Key::Esc) && self.eye.hack.is_none() { if self.map.spot.is_some() || self.eye.placing.is_some() { self.map.spot = None; self.eye.placing = None; self.map.armed = false; } else { self.eye.panel = false; } }
        if ui.i.pressed && self.map.spot.is_some() && ui.i.mx > ui.w - 366.0 { self.map.spot = None; }
        if Arc::as_ptr(&st) as usize != self.fed { self.fed = Arc::as_ptr(&st) as usize; self.gen += 1; self.map.feed(&st, self.gen); self.new_looks(&st); }
        self.driving(ui);
        let mut r = r;
        let head = r.cut_top(58.0);
        let side = r.cut_right(366.0);
        if self.eye.three { self.map_3d(ui, r, &st); } else {
            self.map.drive = self.eye.drive.as_ref().map(|d| (n(d, "target"), n(d, "kind")));
            self.map.draw(ui, r, &st);
            if let (Some((x, y)), Some(a)) = (self.map.placed.take(), self.eye.placing) { self.put(ui, a, x, y); }
            if !self.map.armed && self.map.placed.is_none() { self.eye.placing = None; }
        }
        if self.eye.panel { self.panel_page(ui, Rect::new(r.x, r.y, r.w + side.w, r.h), &st); }
        else {
            self.over_map(ui, r, &st);
            self.map_spot(ui, r);
            self.side(ui, side, &st);
        }
        self.header(ui, head, &st);
        self.minigame(ui);
        self.flash(ui, r);
    }
    /// each player's clothes, read again only when they changed
    fn new_looks(&mut self, st: &Value) {
        let Some(l) = st["looks"].as_object() else { return };
        for (k, v) in l {
            let Ok(i) = k.parse::<i64>() else { continue };
            let h = hash(&v.to_string());
            if self.eye.looks.get(&i).map_or(true, |x| x.0 != h) { let look = self.eye.m3.look(v).map(Arc::new); self.eye.looks.insert(i, (h, look)); }
        }
    }

    // ---- the header
    fn header(&mut self, ui: &mut Ui, r: Rect, st: &Value) {
        let th = ui.th;
        ui.p.rrect(r, 0.0, th.panel);
        ui.p.rrect(Rect::new(r.x, r.bottom() - 1.0, r.w, 1.0), 0.0, th.line);
        let online = self.on();
        let cy = r.cy();
        ui.p.text_t(r.x + 22.0, cy - 2.0, "GOD EYE", 15.0, W::Black, th.accent, Align::Left, 3.2);
        ui.dot(r.x + 27.0, cy + 13.0, if online { th.ok } else { th.bad }, online);
        ui.fit(r.x + 38.0, cy + 17.0, &if online { s(&st["server"], "name").to_string() } else { t("Server off", "Servidor apagado").into() }, 11.5, W::Medium, th.muted, 118.0);
        let mut x = r.x + 176.0;
        if let Some(i) = ui.segments("v23", Rect::new(x, cy - 16.0, 92.0, 32.0), &["2D", "3D"], self.eye.three as usize) { self.to_view(ui, i == 1); }
        x += 102.0;
        let on = self.eye.video.is_some();
        let live = list(&self.eye.streams).iter().any(|v| v["live"] == true);
        let b = Rect::new(x, cy - 16.0, 74.0, 32.0);
        if ui.button("live", b, "", t("   LIVE", "   VIVO"), if on { Kind::Danger } else { Kind::Normal }) { if on { self.eye.video = None; } else { self.watch_first(ui, false); } }
        ui.p.circle(b.x + 15.0, b.cy(), 4.0, if live { alpha(RED, 0.65 + 0.35 * (ui.t * 4.0).sin()) } else { th.muted });
        x += 90.0;
        // who acts here, and the panel
        let pb = Rect::new(r.right() - 138.0 - 116.0, cy - 17.0, 104.0, 34.0);
        if ui.button("panel", pb, "gear", t("Panel", "Panel"), if self.eye.panel { Kind::Primary } else { Kind::Normal }) { self.eye.panel ^= true; ui.scroll_reset("panel"); if self.eye.panel { let me = self.core.app.owner_autostart("status"); self.eye.auto = Some(me["on"] == true); } }
        let wx = pb.x - 118.0;
        if !self.eye.zor.round(ui, "ADMIN", wx + 17.0, cy, 17.0, STAR) { ui.icon("crown", wx + 17.0, cy, 18.0, STAR); }
        ui.text(wx + 42.0, cy - 1.0, "HOST", 13.0, W::Bold, WHITE); ui.text(wx + 42.0, cy + 13.0, "ADMIN", 10.5, W::Bold, STAR);
        // the game's clock and sky
        let w = &st["world"];
        if !w.is_object() || !online { return; }
        let mut put = |ui: &mut Ui, ic: &str, text: &str, c: Col| { let tw = ui.p.measure(text, 13.0, W::Bold) + 26.0; if x + tw < wx - 8.0 { ui.icon(ic, x + 9.0, cy, 15.0, th.muted); ui.text(x + 22.0, cy + 4.5, text, 13.0, W::Bold, c); x += tw + 12.0; } };
        put(ui, "clock", &format!("{:02}:{:02}{}", n(w, "hour"), n(w, "minute"), if w["frozen"] == true { t(" (stopped)", " (parado)") } else { "" }), WHITE);
        let (a, b) = (s(w, "weather"), s(w, "next"));
        put(ui, "cloud", &format!("{}{}{}", weather(a), if b.is_empty() || a == b { String::new() } else { format!(" → {}", weather(b)) }, if w["auto"] == true { "" } else { t(" (fixed)", " (fijo)") }), WHITE);
        if w["blackout"] == true { put(ui, "bolt", t("BLACKOUT", "APAGÓN"), th.bad); }
    }
    fn to_view(&mut self, ui: &mut Ui, three: bool) {
        if three == self.eye.three { return; }
        if three && !self.eye.m3.has() { ui.toast(Kind::Danger, t("This PC does not have the 3D map (docs/godeye.md says how to make it).", "Este PC no tiene el mapa 3D (docs/godeye.md dice cómo hacerlo).")); return; }
        let h = ui.h as f64 - 98.0;
        if three {
            self.map.rewind = None;
            match self.map.sel.filter(|_| self.map.follow).and_then(|i| self.map.now3(i)) { Some((p, _)) => self.eye.m3.focus(p[0] as f32, p[1] as f32, p[2] as f32, 350.0), None => { let (x, y) = (self.map.cx as f32, self.map.cy as f32); let z = self.eye.m3.ground(x, y); self.eye.m3.focus(x, y, z, (h / self.map.s) as f32 * 0.9); } }
        } else { let m = &self.eye.m3; self.map.go(m.tx as f64, m.ty as f64, (h / m.dist as f64 * 0.9).clamp(0.03, 4.0)); }
        self.eye.three = three;
        self.map.spot = None;
        self.conf.view3d = three;
        self.conf.save(&self.root);
    }

    // ---- the 3D map: the picture, and everybody's names over it
    fn map_3d(&mut self, ui: &mut Ui, r: Rect, st: &Value) {
        if !self.eye.shore { if let Some((w, h, d, at)) = self.map.take_shore(ui) { self.eye.m3.coast(w, h, d, at); self.eye.shore = true; } }
        let cover = std::mem::take(&mut self.map.cover);
        let (over, held, click) = ui.press(id("map3d"), r);
        let (mx, my) = ui.mouse();
        let over = over && !cover.iter().any(|c| c.contains(mx, my));
        if self.eye.m3.control(ui, r, over, held && self.eye.placing.is_none(), click) { self.map.follow = false; }
        let was_drag = self.eye.m3.dragged;
        let v = |p: [f64; 3]| [p[0] as f32, p[1] as f32, p[2] as f32];
        // where it looks: behind the hack that is driven, or with who is followed
        self.map.drive = self.eye.drive.as_ref().map(|d| (n(d, "target"), n(d, "kind")));
        let mine = self.map.driven();
        if let Some((p, h)) = mine.and_then(|g| self.map.now3(g.track)) { self.eye.m3.chase(v(p), h, ui.dt); ui.m.moving = true; }
        else {
            self.eye.m3.chase_over();
            if let Some((p, _)) = self.map.sel.filter(|_| self.map.follow).and_then(|i| self.map.now3(i)) { self.eye.m3.follow(v(p), ui.dt); ui.m.moving = true; }
        }
        let w = &st["world"];
        self.eye.m3.sky = Sky { hour: if w.is_object() { n(w, "hour") as f32 + n(w, "minute") as f32 / 60.0 } else { 13.0 }, weather: s(w, "weather").to_string(), blackout: w["blackout"] == true };
        // who is there, as they are
        let players: Vec<Value> = list(&st["players"]).iter().filter(|p| p["playing"] == true).cloned().collect();
        let mut bodies = vec![];
        for p in &players {
            let i = n(p, "id");
            let Some((at, h)) = self.map.now3(i) else { continue };
            let c = &p["veh"];
            let by_other = c.is_object() && n(c, "seat") != -1 && n(c, "driver") != 0 && n(c, "driver") != i && players.iter().any(|q| n(q, "id") == n(c, "driver"));
            let car = (c.is_object() && !by_other).then(|| (n(c, "model") as u32, c["c1"].as_i64().unwrap_or(-1), c["c2"].as_i64().unwrap_or(-1)));
            let q = c["q"].as_array().filter(|q| q.len() == 4).map(|q| [0, 1, 2, 3].map(|k| q[k].as_f64().unwrap_or(0.0) as f32));
            bodies.push(Body { id: i, at: v(at), h, q, car, look: self.eye.looks.get(&i).and_then(|l| l.1.clone()) });
        }
        for g in self.map.gadgets.clone() {
            let m = match g.kind { 7 => 0xeef345ec, 8 => 0x1e41b223, _ => 0 };   // rcbandito, vivanite2 (the Knoway): GTA's own
            if let Some((at, h)) = self.map.now3(g.track) { bodies.push(Body { id: g.track, at: v(at), h, q: None, car: Some((m, -1, -1)), look: None }); }
        }
        if !bodies.is_empty() { ui.m.moving = true; }
        self.eye.m3.people = bodies;
        ui.p.rrect(r, 0.0, rgb(0x0b1430));
        self.eye.m3.show(ui, r);
        ui.p.push_clip(r, 0.0);
        // marks and crates: a post of light on the ground, with its name
        for p in list(&st["places"]) {
            let (x, y) = (p["x"].as_f64().unwrap_or(0.0) as f32, p["y"].as_f64().unwrap_or(0.0) as f32);
            let z = self.eye.m3.ground(x, y);
            let Some(a) = self.eye.m3.project([x, y, z]) else { continue };
            let hgt = (a.2 / 160.0).max(0.6) * 26.0;
            let Some(b) = self.eye.m3.project([x, y, z + hgt]) else { continue };
            let c = if p["kind"] == "drop" { rgb(0x3ddc84) } else { rgb(0xc792ff) };
            ui.p.line(a.0, a.1, b.0, b.1, 13.0, alpha(c, 0.20)); ui.p.line(a.0, a.1, b.0, b.1, 6.0, alpha(c, 0.45)); ui.p.line(a.0, a.1, b.0, b.1, 2.0, alpha(WHITE, 0.75));
            ui.p.glow(a.0, a.1, 20.0, alpha(c, 0.6));
            let nm = place_name(p, st);
            ui.p.text(b.0 + 1.0, b.1 - 7.0, &nm, 12.5, W::Bold, rgba(0x04080c, 0.9), Align::Center); ui.p.text(b.0, b.1 - 8.0, &nm, 12.5, W::Bold, c, Align::Center);
        }
        // the names: over the model up close, an arrow from farther away
        let turn = self.eye.m3.yaw.to_degrees();
        let mut hit = None;
        for p in &players {
            let i = n(p, "id");
            let Some(b) = self.eye.m3.people.iter().find(|b| b.id == i).cloned() else { continue };
            let model = self.eye.m3.drawn(&b);
            let top = b.at[2] + if model { b.car.map_or(1.15, |c| self.eye.m3.top(c.0) + 0.6) } else { 1.0 };
            let Some((x, y, d)) = self.eye.m3.project([b.at[0], b.at[1], top]) else { continue };
            let on = self.map.sel == Some(i);
            let near = over && (mx - x).hypot(my - y) < 26.0;
            if near { hit = Some(i); ui.m.cursor = Cursor::Hand; }
            if model && d < 420.0 { tag(ui, x, y - 28.0, p, on || near, self.map.names); }
            else { marker(ui, x, y, b.h + turn, i, b.car.is_some(), on, near); tag(ui, x, y + 26.0, p, on || near, self.map.names); }
        }
        for g in self.map.gadgets.clone() {
            let Some(b) = self.eye.m3.people.iter().find(|b| b.id == g.track).cloned() else { continue };
            let model = self.eye.m3.drawn(&b);
            let Some((x, y, d)) = self.eye.m3.project([b.at[0], b.at[1], b.at[2] + if model { 1.6 } else { 0.0 }]) else { continue };
            if over && (mx - x).hypot(my - y) < 20.0 && !players.iter().any(|p| n(p, "id") == g.owner) { hit = Some(g.owner); ui.m.cursor = Cursor::Hand; }
            if model && d < 260.0 { let c = rgb(if g.kind == 8 { 0xffd23f } else { 0xff4d5e }); if let Some((gx, gy, _)) = self.eye.m3.project([b.at[0], b.at[1], b.at[2] - 0.3]) { ui.p.glow(gx, gy, (900.0 / d).clamp(14.0, 70.0), alpha(c, 0.30)); } ui.p.text(x, y, if g.kind == 7 { "RC C4" } else { "KNOWAY" }, 11.0, W::Mono, c, Align::Center); }
            else { gadget(ui, x, y, b.h + turn, g, mine.map(|m| m.track) == Some(g.track)); }
        }
        ui.p.pop_clip();
        // the mouse: choose, put something, or the menu of that spot
        self.map.under = if over { self.eye.m3.pick(mx, my).map(|p| (p[0] as f64, p[1] as f64)) } else { None };
        if let (Some(a), true) = (self.eye.placing, over) {
            ui.m.cursor = Cursor::Hand; ui.p.circle_stroke(mx, my, 13.0, 2.0, WHITE); ui.p.circle(mx, my, 2.5, WHITE); ui.m.moving = true;
            if click { if let Some((x, y)) = self.map.under { self.put(ui, a, x, y); } self.eye.placing = None; }
        } else if click && over {
            if !was_drag && self.map.spot.is_none() { self.map.sel = hit; self.map.follow = hit.is_some(); if let Some((p, _)) = hit.and_then(|h| self.map.now3(h)) { if self.eye.m3.dist > 700.0 { self.eye.m3.focus(p[0] as f32, p[1] as f32, p[2] as f32, 350.0); } } }
            self.map.spot = None;
        }
        if click { self.eye.m3.let_go(); }
        if over && ui.i.right { self.eye.rpress = Some((mx, my)); if self.eye.placing.take().is_some() { self.eye.rpress = None; } }
        if !ui.i.rdown { if let Some((x, y)) = self.eye.rpress.take() { if (mx - x).hypot(my - y) < 5.0 { if let Some(p) = self.eye.m3.pick(x, y) { self.map.spot = Some((p[0] as f64, p[1] as f64, x, y)); } } } }
        if was_drag || (over && ui.i.wheel != 0.0) { self.map.spot = None; }
    }
    fn put(&mut self, ui: &mut Ui, a: &str, x: f64, y: f64) {
        let (x, y) = ((x * 10.0).round() / 10.0, (y * 10.0).round() / 10.0);
        let text = self.mark.trim().to_string();
        self.order(ui, match a { "move" => json!({"action": a, "x": x, "y": y}), "mark" => json!({"action": a, "x": x, "y": y, "target": "all", "text": text}), _ => json!({"action": a, "x": x, "y": y, "target": "all"}) });
        self.eye.placing = None;
    }
    fn glass(&mut self, ui: &mut Ui, p: Rect) { let l = ui.th.line; ui.p.shadow(p.dy(6.0), 13.0, 20.0, rgba(0, 0.45)); ui.p.rrect(p, 13.0, rgba(0x0b121a, 0.94)); ui.p.stroke(p, 13.0, 1.0, l); self.map.cover.push(p); ui.press(sub(id("glass"), (p.x * 7.0 + p.y * 1013.0) as u64), p); }

    // ---- over the map: its tools, the event, the live camera, the pad
    fn over_map(&mut self, ui: &mut Ui, r: Rect, st: &Value) {
        let th = ui.th;
        let three = self.eye.three;
        // the running event, for everybody
        let ev = &st["gameEvent"];
        if ev.is_object() {
            let key = s(ev, "key");
            let nm = EVENTS.iter().find(|e| e.0 == key).map_or(s(ev, "label"), |e| t(e.2, e.3)).to_uppercase();
            let left = (n(ev, "endsAt") - godeye::util::now_ms()) / 1000;
            let extra = if ev["priceX"].as_f64().unwrap_or(1.0) < 1.0 { t(" · hacks half price", " · hackeos a mitad de precio").to_string() } else if ev["bountyX"].as_f64().unwrap_or(1.0) > 1.0 { format!(" · {} ×{}", t("bounties", "recompensas"), ev["bountyX"].as_f64().unwrap_or(1.0)) } else { String::new() };
            let text = format!("{nm}{}{extra}", if s(ev, "targetName").is_empty() { String::new() } else { format!(" · {}", s(ev, "targetName")) });
            let w = (ui.p.measure(&text, 14.0, W::Black) + 130.0).min(r.w - 24.0);
            let b = Rect::new(r.cx() - w / 2.0, r.y + 14.0, w, 48.0);
            self.glass(ui, b);
            ui.p.stroke(b, 13.0, 1.5, alpha(th.warn, 0.7 + 0.3 * (ui.t * 3.0).sin()));
            if !self.eye.zor.port(ui, key, Rect::new(b.x + 5.0, b.y + 5.0, 38.0, 38.0), 1.0) { ui.icon("bolt", b.x + 24.0, b.cy(), 20.0, th.warn); }
            ui.fit(b.x + 54.0, b.cy() + 5.0, &text, 14.0, W::Black, th.warn, b.w - 126.0);
            ui.text_r(b.right() - 16.0, b.cy() + 5.5, &min_sec(left), 15.0, W::Mono, WHITE);
            ui.m.moving = true;
        }
        // the tools of the map
        let mut x = r.x + 14.0;
        let y = r.bottom() - 54.0;
        let mut tools: Vec<(&str, &str, &str, bool)> = vec![("m-in", "plus", t("Closer", "Acercar"), false), ("m-out", "minus", t("Farther", "Alejar"), false), ("m-all", "users", t("See everybody", "Ver a todos"), false), ("m-names", "user", t("Names", "Nombres"), self.map.names)];
        if !three { tools.push(("m-trail", "pin", t("Trails", "Rastros"), self.map.trails)); tools.push(("m-rw", "clock", t("Rewind the last half hour", "Rebobinar la última media hora"), self.map.rewind.is_some())); tools.push(("m-lay", "layers", t("Layers of the map", "Capas del mapa"), self.eye.layers)); }
        else { tools.push(("m-rw", "clock", t("Rewind the last half hour", "Rebobinar la última media hora"), false)); }
        let all = Rect::new(x, y, 40.0 * tools.len() as f32 + 8.0, 40.0);
        self.glass(ui, all);
        x += 4.0;
        for (key, ic, tip, on) in tools {
            let c = if on { th.accent } else { th.muted };
            if ui.icon_button_c(key, Rect::new(x + 2.0, y + 4.0, 36.0, 32.0), ic, tip, c) { match key {
                "m-in" => if three { self.eye.m3.zoom(0.6) } else { self.map.zoom(1.6) }, "m-out" => if three { self.eye.m3.zoom(1.7) } else { self.map.zoom(1.0 / 1.6) },
                "m-all" => { self.map.fit(r, st); if three { self.map.follow = false; let (x, y, s) = self.map.aim(); let z = self.eye.m3.ground(x as f32, y as f32); self.eye.m3.focus(x as f32, y as f32, z, (r.h as f64 / s) as f32 * 0.8); } }
                "m-names" => self.map.names ^= true, "m-trail" => self.map.trails ^= true, "m-lay" => self.eye.layers ^= true, _ => self.rewind(ui),
            } }
            x += 40.0;
        }
        if self.eye.layers && !three {
            let rows: [(&str, &str, bool); 6] = [("sat", t("Satellite", "Satélite"), self.map.sat_on), ("ter", t("Terrain", "Relieve"), self.map.terrain), ("roads", t("Roads", "Carreteras"), self.map.roads), ("zones", t("Zones", "Zonas"), self.map.labels), ("tl", t("Traffic lights", "Semáforos"), self.map.lights), ("names", t("Names", "Nombres"), self.map.names)];
            let p = Rect::new(r.x + 14.0, y - 12.0 - 214.0, 212.0, 214.0);
            self.glass(ui, p);
            for (i, (k, tx, on)) in rows.into_iter().enumerate() {
                let cy = p.y + 24.0 + i as f32 * 33.0;
                ui.text(p.x + 16.0, cy + 4.5, tx, 13.0, W::Semibold, if on { WHITE } else { th.muted });
                if ui.toggle(&format!("lay-{k}"), p.right() - 56.0, cy, on) { let m = &mut self.map; match k { "sat" => m.sat_on ^= true, "ter" => m.terrain ^= true, "roads" => m.roads ^= true, "zones" => m.labels ^= true, "tl" => m.lights ^= true, _ => m.names ^= true } }
            }
        }
        if let Some((x, y)) = self.map.under { let c = format!("{x:.0}, {y:.0}"); let w = ui.p.measure(&c, 11.5, W::Mono) + 16.0; let b = Rect::new(r.right() - w - 12.0, r.bottom() - 64.0, w, 20.0); ui.p.rrect(b, 6.0, rgba(0x070b10, 0.72)); ui.text(b.x + 8.0, b.cy() + 4.0, &c, 11.5, W::Mono, rgba(0xffffff, 0.85)); }
        if three {
            let m = t("Drag: turn · right button: move · wheel: closer", "Arrastrar: girar · botón derecho: mover · rueda: acercar");
            let left = self.eye.m3.loading();
            let text = if r.w < 640.0 && left == 0 { String::new() } else if left > 0 { format!("{} {left}", t("Loading the map…", "Cargando el mapa…")) } else { m.into() };
            ui.p.text(r.right() - 13.0, r.bottom() - 17.0, &text, 11.5, W::Semibold, rgba(0, 0.8), Align::Right); ui.p.text(r.right() - 14.0, r.bottom() - 18.0, &text, 11.5, W::Semibold, rgba(0xffffff, 0.8), Align::Right);
        } else if !self.map.has_picture() && self.map.sat_on { ui.text_r(r.right() - 14.0, r.y + 24.0, t("No satellite picture on this PC", "Sin imagen de satélite en este PC"), 11.5, W::Medium, th.muted); }
        if let Some(a) = self.eye.placing {
            let m = match a { "drop" => t("Click where the crate goes. Right button: leave it.", "Pulsa dónde cae la caja. Botón derecho: dejarlo."), "mark" => t("Click the place to mark. Right button: leave it.", "Pulsa el sitio que quieres marcar. Botón derecho: dejarlo."), _ => t("Click where they go. Right button: leave it.", "Pulsa a dónde lo llevas. Botón derecho: dejarlo.") };
            let w = ui.p.measure(m, 13.5, W::Bold) + 40.0;
            let b = Rect::new(r.cx() - w / 2.0, r.bottom() - 110.0, w, 38.0);
            self.glass(ui, b);
            ui.text_c(b.cx(), b.cy() + 5.0, m, 13.5, W::Bold, th.accent);
        }
        self.rewind_bar(ui, r);
        let mut low = y - 12.0;
        if self.map.rewind.is_some() { low -= 60.0; }
        self.live_box(ui, r, low);
        self.drive_pad(ui, r);
    }
    fn rewind(&mut self, ui: &mut Ui) {
        if self.map.rewind.is_some() { self.map.rewind = None; return; }
        let l = self.core.app.owner_history();
        if l.len() < 2 { let f = self.eye.zor.on().then(|| zorua::face("cooldown")); ui.toast_with(Kind::Normal, t("Nobody has been in the world in the last half hour.", "No ha jugado nadie en la última media hora."), f); return; }
        if self.eye.three { self.to_view(ui, false); }
        self.map.follow = false;
        let span = l[0].0 as f64;
        self.map.rewind = Some(Rewind { list: l, span, at: span, playing: true, speed: 15.0 });
    }
    fn rewind_bar(&mut self, ui: &mut Ui, r: Rect) {
        let Some(mut w) = self.map.rewind.take() else { return };
        let b = Rect::new(r.x + 14.0, r.bottom() - 116.0, r.w - 28.0, 52.0);
        self.glass(ui, b);
        if ui.icon_button_c("rw-play", Rect::new(b.x + 8.0, b.y + 8.0, 36.0, 36.0), if w.playing { "pause" } else { "play" }, "", ui.th.accent) { if !w.playing && w.at <= 0.0 { w.at = w.span; } w.playing ^= true; }
        if let Some(f) = ui.slider("rw-at", Rect::new(b.x + 52.0, b.y + 10.0, b.w - 52.0 - 266.0, 32.0), (1.0 - w.at / w.span.max(1.0)) as f32) { w.at = w.span * (1.0 - f as f64); w.playing = false; }
        ui.text_c(b.right() - 236.0, b.cy() + 5.0, &format!("−{}", min_sec((w.at / 1000.0) as i64)), 13.5, W::Mono, WHITE);
        let sp = [5.0, 15.0, 60.0];
        if let Some(i) = ui.segments("rw-x", Rect::new(b.right() - 206.0, b.y + 10.0, 118.0, 32.0), &["×5", "×15", "×60"], sp.iter().position(|v| *v == w.speed).unwrap_or(1)) { w.speed = sp[i]; }
        if ui.button("rw-live", Rect::new(b.right() - 80.0, b.y + 10.0, 70.0, 32.0), "", t("Live", "Ahora"), Kind::Primary) { return; }
        self.map.rewind = Some(w);
    }

    // ---- the cameras' live picture
    fn watch_first(&mut self, ui: &mut Ui, quiet: bool) {
        self.eye.streams = self.core.app.owner_streams();
        let l = self.eye.streams.clone();
        let Some(v) = list(&l).iter().find(|v| v["live"] == true).or(list(&l).first()) else {
            if !quiet { let f = self.eye.zor.on().then(|| zorua::face("Sad")); ui.toast_with(Kind::Normal, t("No camera sends its picture: turn the camera GTA on in Cameras.", "Ninguna cámara manda imagen: enciende el GTA de cámara en Cámaras."), f); }
            return;
        };
        self.watch(ui, s(v, "path"));
    }
    fn watch(&mut self, ui: &mut Ui, path: &str) { self.eye.video = None; ui.m.images.remove(&video::PICTURE); match Video::open(&self.core.app.ffmpeg(), path) { Ok(v) => self.eye.video = Some(v), Err(e) => ui.toast(Kind::Danger, e) } }
    fn live_box(&mut self, ui: &mut Ui, r: Rect, low: f32) {
        if ui.t - self.eye.streams_at > 2.0 { self.eye.streams_at = ui.t; self.eye.streams = self.core.app.owner_streams(); }
        let Some(mut v) = self.eye.video.take() else { return };
        let th = ui.th;
        let w = if self.eye.big { (r.w - 28.0).min((low - r.y - 60.0) * 16.0 / 9.0) } else { 430.0f32.min(r.w - 28.0 - if self.eye.drive.is_some() { 340.0 } else { 0.0 }) };
        let b = Rect::new(r.x + 14.0, low - w * 9.0 / 16.0 - 40.0, w, w * 9.0 / 16.0 + 40.0);
        self.glass(ui, b);
        let l = self.eye.streams.clone();
        let nm = list(&l).iter().find(|x| s(x, "path") == v.path).map_or(v.path.clone(), |x| s(x, "name").to_string());
        let label = list(&self.live.state["cameras"]).first().map_or(String::new(), |c| format!(" · {}", s(c, "label")));
        ui.p.circle(b.x + 16.0, b.y + 20.0, 4.5, alpha(RED, 0.65 + 0.35 * (ui.t * 4.0).sin()));
        ui.fit(b.x + 28.0, b.y + 24.5, &format!("{nm}{label}"), 12.5, W::Bold, WHITE, b.w - 130.0);
        let mut keep = true;
        if ui.icon_button("v-x", Rect::new(b.right() - 36.0, b.y + 5.0, 30.0, 30.0), "x", "") { keep = false; }
        if ui.icon_button("v-big", Rect::new(b.right() - 68.0, b.y + 5.0, 30.0, 30.0), if self.eye.big { "restore" } else { "max" }, t("Size", "Tamaño")) { self.eye.big ^= true; }
        let mut other = None;
        if list(&l).len() > 1 && ui.icon_button("v-next", Rect::new(b.right() - 100.0, b.y + 5.0, 30.0, 30.0), "right", t("The next camera", "Siguiente cámara")) { let at = list(&l).iter().position(|x| s(x, "path") == v.path).unwrap_or(0); other = Some(s(&l[(at + 1) % list(&l).len()], "path").to_string()); }
        let p = Rect::new(b.x + 4.0, b.y + 36.0, b.w - 8.0, (b.w - 8.0) * 9.0 / 16.0);
        ui.p.rrect(p, 9.0, rgb(0x04070b));
        if v.frame(ui) { ui.p.image(video::PICTURE, p, 9.0, [0.0, 0.0, 1.0, 1.0], 1.0); }
        else {
            self.eye.zor.alive(ui, p.cx(), p.cy() + 8.0, 3.0, false, 1.0);
            ui.text_c(p.cx(), p.cy() + 34.0, if v.over() { t("That camera is not sending anything now.", "Esa cámara no está mandando nada ahora.") } else { t("Waiting for the picture…", "Esperando la imagen…") }, 13.0, W::Medium, th.muted);
            if v.over() && v.since.elapsed().as_secs() > 4 { other = Some(v.path.clone()); }   // it may come: asked again
        }
        if let Some(o) = other { drop(v); self.watch(ui, &o); } else if keep { self.eye.video = Some(v); }
    }

    // ---- driving a hack: two minutes, with the keys or the pad; ten times a second to the game
    fn driving(&mut self, ui: &mut Ui) {
        if ui.t - self.eye.drive_at > 0.25 {
            self.eye.drive_at = ui.t;
            let d = self.core.app.owner_drive().filter(|d| n(d, "until") != self.eye.let_go);
            if self.eye.drive.is_some() && d.is_none() && self.eye.let_go == 0 { ui.toast(Kind::Normal, t("Your two minutes are up.", "Se acabaron tus dos minutos.")); }
            if d.is_some() { self.eye.let_go = 0; }
            self.eye.drive = d;
        }
        let Some(d) = &self.eye.drive else { self.eye.seen = 0.0; return };
        ui.m.moving = true;
        // blown up, shot down or wrecked before its time: the pad goes with it
        self.map.drive = Some((n(d, "target"), n(d, "kind")));
        if self.map.driven().is_some() { self.eye.seen = ui.t; }
        else if self.eye.seen > 0.0 && ui.t - self.eye.seen > 1.5 {
            self.eye.let_go = n(d, "until"); self.eye.drive = None; self.map.drive = None; self.eye.seen = 0.0;
            let f = self.eye.zor.on().then(|| zorua::face("Surprised"));
            ui.toast_with(Kind::Normal, t("That hack is gone: it blew up or was destroyed.", "Ese hackeo ya no está: explotó o lo destruyeron."), f);
            return;
        }
        if ui.t - self.eye.steer_at < 0.1 { return; }
        self.eye.steer_at = ui.t;
        let h = self.pressed(ui);
        let v = |a: bool, b: bool| if a { 100 } else { 0 } - if b { 100 } else { 0 };
        self.core.app.owner_steer(&json!({"x": v(h[3], h[2]), "y": v(h[0], h[1]), "z": v(h[4], h[5]), "b": h[6] as i32 | (h[7] as i32) << 1}));
    }
    /// up, down, left, right, rise, sink, action, boost
    fn pressed(&self, ui: &Ui) -> [bool; 8] {
        use KeyCode::*;
        let k = |c: &[KeyCode]| ui.m.focus.is_none() && c.iter().any(|c| ui.i.held.contains(c));
        let h = [k(&[KeyW, ArrowUp]), k(&[KeyS, ArrowDown]), k(&[KeyA, ArrowLeft]), k(&[KeyD, ArrowRight]), k(&[KeyR, PageUp]), k(&[KeyF, PageDown]), k(&[Space, KeyE]), k(&[ShiftLeft, ShiftRight])];
        std::array::from_fn(|i| h[i] || self.eye.pads[i])
    }
    fn drive_pad(&mut self, ui: &mut Ui, r: Rect) {
        let Some(d) = self.eye.drive.clone() else { self.eye.pads = [false; 8]; return };
        let th = ui.th;
        let free = d["free"] == true;
        let (nm, act, alt, boost) = match n(&d, "kind") { 6 => (t("TASER DRONE", "DRON TÁSER"), t("ZAP", "DESCARGA"), true, false), 7 => (if free { "RC BANDITO" } else { "RC BANDITO C4" }, "BOOM", false, false), _ => (if free { "KNOWAY" } else { t("HACKED KNOWAY", "KNOWAY HACKEADO") }, t("HORN", "CLAXON"), false, true) };
        let b = Rect::new(r.right() - 340.0, r.bottom() - 276.0, 326.0, 206.0);
        self.glass(ui, b);
        ui.p.stroke(b, 13.0, 1.5, alpha(RED, 0.6 + 0.3 * (ui.t * 5.0).sin()));
        if !self.eye.zor.port(ui, "hack", Rect::new(b.x + 10.0, b.y + 10.0, 36.0, 36.0), 1.0) { ui.icon("target", b.x + 28.0, b.y + 28.0, 20.0, RED); }
        ui.text(b.x + 56.0, b.y + 25.0, nm, 14.0, W::Black, RED);
        ui.fit(b.x + 56.0, b.y + 42.0, &if free { format!("{} · {}", t("Free drive", "Conducción libre"), s(&d, "targetName")) } else { format!("{} {}", t("after", "a por"), s(&d, "targetName")) }, 12.0, W::Medium, th.muted, b.w - 130.0);
        ui.text_r(b.right() - 14.0, b.y + 34.0, &min_sec((n(&d, "until") - godeye::util::now_ms() + 999) / 1000), 20.0, W::Mono, WHITE);
        let on = self.pressed(ui);
        let (x, y) = (b.x + 12.0, b.y + 58.0);
        let mut keys: Vec<(usize, &str, Rect)> = vec![(0, "up", Rect::new(x + 42.0, y, 38.0, 38.0)), (2, "left", Rect::new(x, y + 42.0, 38.0, 38.0)), (1, "down", Rect::new(x + 42.0, y + 42.0, 38.0, 38.0)), (3, "right", Rect::new(x + 84.0, y + 42.0, 38.0, 38.0)), (6, act, Rect::new(b.right() - 116.0, y, 104.0, 80.0))];
        if alt { keys.push((4, "R", Rect::new(x + 138.0, y, 38.0, 38.0))); keys.push((5, "F", Rect::new(x + 138.0, y + 42.0, 38.0, 38.0))); }
        if boost { keys.push((7, t("BOOST", "TURBO"), Rect::new(x + 130.0, y + 42.0, 62.0, 38.0))); }
        self.eye.pads = [false; 8];
        for (i, l, k) in keys {
            let (_, held, _) = ui.press(sub(id("pad"), i as u64), k);
            self.eye.pads[i] = held;
            let hot = on[i] || held;
            let c = if i == 6 { RED } else { th.accent };
            ui.p.rrect(k, 9.0, alpha(c, if hot { 0.42 } else { 0.10 })); ui.p.stroke(k, 9.0, 1.0, alpha(c, if hot { 1.0 } else { 0.4 }));
            if i < 4 { ui.icon(l, k.cx(), k.cy(), 17.0, WHITE); } else { ui.fit_c(k.cx(), k.cy() + 5.0, l, if i == 6 { 15.0 } else { 12.0 }, W::Black, WHITE, k.w - 6.0); }
        }
        ui.fit(b.x + 14.0, b.y + 154.0, if alt { t("WASD fly · R/F up and down · Space zap", "WASD volar · R/F subir y bajar · Espacio descarga") } else if boost { t("WASD drive · Shift boost · Space horn", "WASD conducir · Mayús turbo · Espacio claxon") } else { t("WASD drive · Space detonate", "WASD conducir · Espacio detonar") }, 11.0, W::Medium, th.muted, b.w - 28.0);
        let bw = (b.w - 32.0) / 2.0;
        if !free && ui.button("d-cam", Rect::new(b.x + 12.0, b.bottom() - 42.0, bw, 32.0), "camera", t("Camera on it", "Cámara encima"), Kind::Normal) { let c = self.cam_target(); self.send(ui, json!({"action": "camera", "camera": c, "value": "gadget", "target": d["target"]})); }
        if ui.button("d-stop", Rect::new(b.right() - 12.0 - bw, b.bottom() - 42.0, bw, 32.0), "x", if free { t("Get out", "Dejarlo") } else { t("Let the AI drive", "Que siga solo") }, Kind::Normal) { self.eye.let_go = n(&d, "until"); self.eye.drive = None; ui.toast(Kind::Normal, if free { t("It waits there until its time is up.", "Se queda ahí hasta que acabe su tiempo.") } else { t("The hack's own AI drives it now.", "Ahora lo conduce su propia IA.") }); }
    }
    fn cam_target(&self) -> Value { if self.eye.cam > 0 { json!(self.eye.cam) } else { json!("all") } }

    // ---- the side: who, the controls, the people, the feed, the credits; and always the message box
    fn side(&mut self, ui: &mut Ui, mut r: Rect, st: &Value) {
        let th = ui.th;
        ui.p.rrect(r, 0.0, th.panel);
        ui.p.rrect(Rect::new(r.x, r.y, 1.0, r.h), 0.0, th.line);
        let foot = r.cut_bottom(134.0);
        let top = r.cut_top(104.0);
        // who the buttons act on
        let b = Rect::new(top.x + 14.0, top.y + 10.0, top.w - 28.0, 44.0);
        let who = self.chosen();
        let car = if who.is_none() { self.map.sel.and_then(|i| list(&st["cameras"]).iter().find(|c| n(c, "id") == i).cloned()) } else { None };
        let c = who.as_ref().map_or(th.line, |p| color_of(n(p, "id")));
        ui.p.rrect(b, 11.0, if who.is_some() { alpha(c, 0.13) } else { rgba(0xffffff, 0.03) }); ui.p.stroke(b, 11.0, 1.0, if who.is_some() { alpha(c, 0.7) } else { th.line });
        match (&who, &car) {
            (Some(p), _) => {
                ui.p.circle(b.x + 22.0, b.cy(), 6.0, c);
                ui.fit(b.x + 38.0, b.y + 19.0, s(p, "name"), 14.0, W::Bold, WHITE, b.w - 150.0);
                ui.fit(b.x + 38.0, b.y + 35.0, if p["playing"] == true { s(p, "zone") } else { t("In story mode", "En modo historia") }, 11.5, W::Medium, th.muted, b.w - 150.0);
                if ui.icon_button_c("s-follow", Rect::new(b.right() - 74.0, b.y + 7.0, 30.0, 30.0), "eye", if self.map.follow { t("Following", "Siguiendo") } else { t("Follow", "Seguir") }, if self.map.follow { th.accent } else { th.muted }) { self.map.follow ^= true; }
                if ui.icon_button("s-x", Rect::new(b.right() - 40.0, b.y + 7.0, 30.0, 30.0), "x", t("Nobody", "A nadie")) { self.map.sel = None; self.map.follow = false; }
            }
            (_, Some(c)) => { ui.icon("car", b.x + 22.0, b.cy(), 16.0, STAR); ui.fit(b.x + 38.0, b.cy() + 5.0, &driver_of(c), 14.0, W::Bold, WHITE, b.w - 60.0); }
            _ => { ui.icon("target", b.x + 22.0, b.cy(), 16.0, th.muted); ui.fit(b.x + 40.0, b.cy() + 5.0, t("Pick a player on the map or the list", "Elige a alguien en el mapa o en la lista"), 13.0, W::Medium, th.muted, b.w - 50.0); }
        }
        let np = list(&st["players"]).len();
        let people = if np > 0 { format!("{} {np}", t("Players", "Gente")) } else { t("Players", "Gente").to_string() };
        if let Some(i) = ui.segments("side-tab", Rect::new(top.x + 14.0, top.y + 62.0, top.w - 28.0, 34.0), &[t("Control", "Control"), &people, t("Feed", "Actividad"), t("Credits", "Créditos")], self.eye.tab) { self.eye.tab = i; }
        let l = Rect::new(r.x + 2.0, r.y, r.w - 4.0, r.h);
        match self.eye.tab { 0 => self.controls(ui, l, st), 1 => self.cards(ui, l, st), 2 => self.feed(ui, l, st), _ => self.credits_tab(ui, l) }
        self.message_box(ui, foot);
    }
    /// a message on the screens of everybody, or of who is chosen
    fn message_box(&mut self, ui: &mut Ui, f: Rect) {
        let th = ui.th;
        ui.p.rrect(Rect::new(f.x, f.y, f.w, 1.0), 0.0, th.line);
        ui.p.rrect(f.dy(1.0), 0.0, rgba(0xffffff, 0.022));
        ui.icon("message", f.x + 26.0, f.y + 24.0, 16.0, th.accent);
        ui.label(f.x + 42.0, f.y + 28.0, t("Message", "Mensaje"));
        let who = self.chosen_in();
        let one = who.as_ref().map(|p| s(p, "name").to_string()).unwrap_or_default();
        let to_one = who.is_some() && !self.eye.to_all;
        if who.is_some() { if let Some(i) = ui.segments("msg-to", Rect::new(f.right() - 14.0 - 206.0, f.y + 10.0, 206.0, 28.0), &[&one, t("Everybody", "A todos")], !to_one as usize) { self.eye.to_all = i == 1; } }
        else { ui.text_r(f.right() - 16.0, f.y + 28.0, t("to everybody", "para todos"), 12.5, W::Semibold, th.muted); }
        let mut v = std::mem::take(&mut self.message);
        let hint = if to_one { format!("{} {one}", t("Write to", "Escribe a")) } else { t("It shows on everybody's screen", "Sale en la pantalla de todos").into() };
        let go = ui.field_x("eye-msg", Rect::new(f.x + 14.0, f.y + 46.0, f.w - 28.0, 38.0), &mut v, &hint, "edit", false, 100, W::Medium);
        let ok = self.on() && !v.trim().is_empty();
        ui.text(f.x + 18.0, f.bottom() - 18.0, &format!("{}/100", v.chars().count()), 11.5, W::Medium, th.muted);
        if ui.button_on("eye-msg-go", Rect::new(f.right() - 14.0 - 150.0, f.bottom() - 42.0, 150.0, 34.0), "send", t("Send", "Enviar"), Kind::Primary, ok) || (go && ok) {
            let target = if to_one { who.map(|p| p["id"].clone()).unwrap_or(json!("all")) } else { json!("all") };
            self.send(ui, json!({"action": "notify", "target": target, "text": v.trim()}));
            v.clear();
        }
        self.message = v;
    }
    /// a grid of buttons; gives the one pressed
    fn grid(&self, ui: &mut Ui, x: f32, y: &mut f32, w: f32, cols: usize, key: &str, items: &[(&str, &str, Col, bool)], enabled: bool) -> Option<usize> {
        let th = ui.th;
        let bw = (w - 6.0 * (cols as f32 - 1.0)) / cols as f32;
        let mut hit = None;
        for (i, (ic, tx, c, on)) in items.iter().enumerate() {
            let b = Rect::new(x + (i % cols) as f32 * (bw + 6.0), *y + (i / cols) as f32 * 40.0, bw, 34.0);
            let bid = sub(id(key), i as u64);
            let (over, held, click) = ui.press(bid, b);
            let k = ui.anim(bid, if !enabled { 0.0 } else if held { 1.0 } else if over { 0.6 } else { 0.0 }, 16.0);
            let f = if enabled { 1.0 } else { 0.4 };
            ui.p.rrect(b, 9.0, if *on { alpha(*c, 0.24) } else { mix(alpha(th.panel2, 1.0), alpha(*c, 0.30), k) }); ui.p.stroke(b, 9.0, 1.0, if *on { *c } else { mix(th.line, *c, 0.15 + 0.85 * k) });
            let mut left = b.x + 10.0;
            if !ic.is_empty() { ui.icon(ic, b.x + 17.0, b.cy(), 15.0, alpha(mix(*c, WHITE, k * 0.6), f)); left = b.x + 30.0; }
            let size = if ui.p.measure(tx, 12.5, W::Semibold) > b.right() - left - 6.0 { 11.5 } else { 12.5 };
            ui.fit(left, b.cy() + 4.5, tx, size, W::Semibold, alpha(th.text, f), b.right() - left - 5.0);
            if click && enabled { hit = Some(i); }
        }
        *y += ((items.len() + cols - 1) / cols) as f32 * 40.0;
        hit
    }
    fn heading(&self, ui: &mut Ui, x: f32, y: &mut f32, ic: &str, tx: &str) { let c = ui.th.muted; *y += 12.0; ui.icon(ic, x + 7.0, *y + 5.0, 13.0, c); ui.label(x + 20.0, *y + 9.0, tx); *y += 20.0; }
    fn buttons(&mut self, ui: &mut Ui, x: f32, y: &mut f32, w: f32, cols: usize, b: &[Btn], c: &dyn Fn(&Btn) -> Col, seconds: Option<i64>) {
        let l: Vec<_> = b.iter().map(|b| (b.2, t(b.3, b.4), c(b), false)).collect();
        let on = self.on();
        if let Some(i) = self.grid(ui, x, y, w, cols, b[0].0, &l, on) {
            let mut o = json!({"action": b[i].0});
            if !b[i].1.is_empty() { o["value"] = json!(b[i].1); }
            if let Some(s) = seconds { if !matches!(b[i].1, "normal" | "off") { o["seconds"] = json!(s); } }
            self.order(ui, o);
        }
    }
    fn controls(&mut self, ui: &mut Ui, l: Rect, st: &Value) {
        let th = ui.th;
        let y0 = ui.scroll_begin("ctl", l);
        let (x, w) = (l.x + 14.0, l.w - 34.0);
        let top = l.y + y0;
        let mut y = top - 4.0;
        self.heading(ui, x, &mut y, "siren", t("Police", "Policía"));
        self.buttons(ui, x, &mut y, w, 3, &POLICE[..3], &|b| if b.1 == "0" { th.ok } else { STAR }, None);
        self.buttons(ui, x, &mut y, w, 2, &POLICE[3..], &|_| BLUE, None);
        self.heading(ui, x, &mut y, "zap", t("Hacks", "Hackeos"));
        ui.text_r(x + w - 50.0, y - 11.0, t("play the minigame", "jugar el minijuego"), 11.0, W::Medium, if self.eye.play { th.accent } else { th.muted });
        if ui.toggle("play-it", x + w - 42.0, y - 15.0, self.eye.play) { self.eye.play ^= true; self.conf.minigames = self.eye.play; self.conf.save(&self.root); }
        self.buttons(ui, x, &mut y, w, 2, &HACKS, &|_| RED, None);
        self.heading(ui, x, &mut y, "car", t("Drive freely", "Conducción libre"));
        self.buttons(ui, x, &mut y, w, 2, &FREE, &|_| STAR, None);
        self.heading(ui, x, &mut y, "traffic", t("Traffic lights", "Semáforos"));
        if let Some(i) = ui.segments("t-secs", Rect::new(x + w - 150.0, y - 24.0, 150.0, 24.0), &["1 min", "2 min", "5 min"], self.eye.lights) { self.eye.lights = i; }
        y += 6.0;
        self.buttons(ui, x, &mut y, w, 2, &LIGHTS, &|b| match b.1 { "red" => RED, "green" => th.ok, "random" => th.warn, _ => th.muted }, Some(SECONDS[self.eye.lights]));
        self.heading(ui, x, &mut y, "bolt", t("Power", "Luz"));
        if let Some(i) = ui.segments("b-secs", Rect::new(x + w - 190.0, y - 24.0, 190.0, 24.0), &["1 min", "2 min", "5 min", "∞"], self.eye.power) { self.eye.power = i; }
        y += 6.0;
        self.buttons(ui, x, &mut y, w, 2, &POWER, &|b| if b.1 == "on" { th.warn } else { th.ok }, Some(SECONDS[self.eye.power]));
        // the world
        self.heading(ui, x, &mut y, "globe", t("World", "Mundo"));
        let now = s(&st["world"], "weather").to_string();
        let auto = st["world"]["auto"] == true;
        let all = ["EXTRASUNNY", "CLEAR", "CLOUDS", "OVERCAST", "RAIN", "THUNDER", "CLEARING", "SMOG", "FOGGY", "SNOWLIGHT", "SNOW", "BLIZZARD", "XMAS", "HALLOWEEN", "NEUTRAL", "auto"];
        let li: Vec<_> = all.iter().map(|k| (match *k { "EXTRASUNNY" | "CLEAR" => "sun", "RAIN" | "CLEARING" => "rain", "THUNDER" => "bolt", "FOGGY" => "layers", "HALLOWEEN" => "skull", "XMAS" => "star", "auto" => "refresh", _ => "cloud" }, weather(k), th.accent, if *k == "auto" { auto } else { now == *k })).collect();
        let on = self.on();
        if let Some(i) = self.grid(ui, x, &mut y, w, 3, "sky16", &li, on) { self.order(ui, json!({"action": "weather", "value": all[i]})); }
        y += 4.0;
        self.buttons(ui, x, &mut y, w, 3, &TIMES, &|b| if matches!(b.1, "freeze" | "run") { th.muted } else { th.warn }, None);
        let mut v = std::mem::take(&mut self.eye.clock);
        let go = ui.field_x("hhmm", Rect::new(x, y, w - 96.0, 34.0), &mut v, t("Exact time: 21:30", "Hora exacta: 21:30"), "clock", false, 5, W::Medium);
        let ok = v.split_once(':').map_or(false, |(h, m)| h.parse::<u8>().map_or(false, |h| h < 24) && m.len() == 2 && m.parse::<u8>().map_or(false, |m| m < 60));
        if ui.button_on("hhmm-go", Rect::new(x + w - 90.0, y, 90.0, 34.0), "", t("Set", "Poner"), Kind::Normal, ok && on) || (go && ok && on) { self.order(ui, json!({"action": "time", "value": v.trim()})); v.clear(); }
        self.eye.clock = v;
        y += 40.0;
        // on the map
        self.heading(ui, x, &mut y, "pin", t("On the map", "En el mapa"));
        let mut v = std::mem::take(&mut self.mark);
        ui.field_x("mark-nm", Rect::new(x, y, w, 34.0), &mut v, t("Name of the mark", "Nombre de la marca"), "edit", false, 24, W::Medium);
        self.mark = v;
        y += 40.0;
        let pl = self.eye.placing;
        let li = [("crate", t("Supply crate", "Caja de suministros"), th.ok, pl == Some("drop")), ("pin", t("Mark a place", "Marcar un sitio"), rgb(0xc792ff), pl == Some("mark")), ("send", t("Move player", "Trasladar jugador"), th.accent, pl == Some("move")), ("plus", t("Heal player", "Curar jugador"), th.ok, false), ("trash", t("Clear marks", "Quitar marcas"), th.muted, false)];
        if let Some(i) = self.grid(ui, x, &mut y, w, 2, "onmap", &li, on) { match i {
            0..=2 => { let a = ["drop", "mark", "move"][i]; if pl == Some(a) { self.eye.placing = None; self.map.armed = false; } else if a == "move" && self.chosen_in().is_none() { ui.toast(Kind::Danger, t("Pick a player who is in the world first.", "Elige antes a alguien que esté jugando.")); } else { self.eye.placing = Some(a); self.map.armed = !self.eye.three; self.map.placed = None; } }
            3 => self.order(ui, json!({"action": "heal"})), _ => self.order(ui, json!({"action": "mark", "value": "clear", "target": "all"})),
        } }
        // the cameras
        self.heading(ui, x, &mut y, "camera", t("Cameras", "Cámaras"));
        let cams = list(&st["cameras"]).to_vec();
        if !cams.iter().any(|c| n(c, "id") == self.eye.cam) { self.eye.cam = 0; }
        if cams.len() > 1 {
            let mut nm = vec![t("All", "Todas").to_string()]; nm.extend(cams.iter().map(|c| s(c, "name").to_string()));
            let r: Vec<&str> = nm.iter().map(String::as_str).collect();
            if let Some(i) = ui.segments("cam-pick", Rect::new(x, y, w, 32.0), &r, cams.iter().position(|c| n(c, "id") == self.eye.cam).map_or(0, |i| i + 1)) { self.eye.cam = if i == 0 { 0 } else { n(&cams[i - 1], "id") }; }
            y += 38.0;
        }
        if cams.is_empty() { ui.text(x, y + 13.0, t("No camera GTA is connected.", "No hay ningún GTA de cámara conectado."), 12.5, W::Medium, th.muted); y += 24.0; }
        for c in &cams { ui.p.circle(x + 6.0, y + 9.0, 4.0, th.ok); ui.fit(x + 18.0, y + 13.0, &format!("{} · {}", s(c, "name"), s(c, "label")), 12.5, W::Semibold, WHITE, w - 20.0); y += 22.0; }
        let bw = (w - 6.0) / 2.0;
        if ui.button_on("cam-on", Rect::new(x, y, bw, 34.0), "power", t("Turn cameras on", "Encender cámaras"), Kind::Normal, cams.is_empty()) { self.core.act("camera", json!({"op": "start"}), t("Starting the camera GTA: it takes a few minutes.", "Arrancando el GTA de cámara: tarda unos minutos.")); }
        if ui.button_on("cam-off", Rect::new(x + bw + 6.0, y, bw, 34.0), "stop", t("Turn cameras off", "Apagar cámaras"), Kind::Normal, !cams.is_empty()) { self.core.act("camera", json!({"op": "stop"}), t("Stopping the camera GTA.", "Apagando el GTA de cámara.")); }
        y += 42.0;
        let li: Vec<_> = VIEWS.iter().map(|v| (v.1, t(v.2, v.3), th.accent, false)).collect();
        if let Some(i) = self.grid(ui, x, &mut y, w, 2, "cam-view", &li, on && !cams.is_empty()) {
            let car = self.map.sel.filter(|i| cams.iter().any(|c| n(c, "id") == *i && !list(&c["gadgets"]).is_empty()));
            match self.chosen_in().map(|p| n(&p, "id")).or(car) { Some(p) => { let c = self.cam_target(); self.order(ui, json!({"action": "camera", "camera": c, "value": VIEWS[i].0, "target": p})); } None => ui.toast(Kind::Danger, t("Pick a player (or a free driver) first.", "Elige antes a un jugador (o a quien conduce libre).")) }
        }
        let cctv = list(&st["cctv"]).to_vec();
        if !cctv.is_empty() {
            ui.text(x, y + 10.0, "CCTV", 11.0, W::Bold, th.muted); y += 18.0;
            let li: Vec<_> = cctv.iter().map(|c| ("eye", s(c, "name"), th.muted, false)).collect();
            if let Some(i) = self.grid(ui, x, &mut y, w, 2, "cctv", &li, on && !cams.is_empty()) { let c = self.cam_target(); self.order(ui, json!({"action": "camera", "camera": c, "value": "cctv", "text": cctv[i]["id"]})); }
        }
        // the events, each with its Zorua
        self.heading(ui, x, &mut y, "star", t("Events", "Eventos"));
        let run = s(&st["gameEvent"], "key").to_string();
        for (i, e) in EVENTS.iter().enumerate() {
            let b = Rect::new(x, y, w, 50.0);
            let bid = sub(id("ev"), i as u64);
            let (over, _, click) = ui.press(bid, b);
            let live = run == e.0;
            let k = ui.anim(bid, if live { 1.0 } else if over { 0.5 } else { 0.0 }, 14.0);
            ui.p.rrect(b, 11.0, mix(alpha(th.panel2, 1.0), alpha(th.warn, 0.22), k)); ui.p.stroke(b, 11.0, 1.0, mix(th.line, th.warn, k));
            if !self.eye.zor.port(ui, e.0, Rect::new(b.x + 6.0, b.y + 6.0, 38.0, 38.0), if on { 1.0 } else { 0.5 }) { ui.icon(e.1, b.x + 25.0, b.cy(), 18.0, th.warn); }
            ui.fit(b.x + 54.0, b.y + 21.0, t(e.2, e.3), 13.5, W::Bold, WHITE, b.w - 120.0);
            ui.fit(b.x + 54.0, b.y + 38.0, t(e.4, e.5), 11.5, W::Medium, th.muted, b.w - 64.0);
            let mins = godeye::game::event_def(e.0).map_or(0, |d| d.minutes);
            ui.text_r(b.right() - 12.0, b.y + 21.0, &if live { t("Stop", "Parar").to_string() } else { format!("{mins} min") }, 12.0, W::Bold, if live { th.bad } else { th.muted });
            if click && on { self.order(ui, json!({"action": "event", "value": if live { "stop" } else { e.0 }})); }
            y += 56.0;
        }
        y += 8.0;
        ui.scroll_end("ctl", l, y - top);
    }

    /// everybody, with all there is to know
    fn cards(&mut self, ui: &mut Ui, l: Rect, st: &Value) {
        let th = ui.th;
        let ps = list(&st["players"]).to_vec();
        let cars: Vec<Value> = list(&st["cameras"]).iter().filter(|c| !list(&c["gadgets"]).is_empty()).cloned().collect();
        if ps.is_empty() && cars.is_empty() {
            self.eye.zor.alive(ui, l.cx(), l.cy() - 4.0, 4.0, false, 1.0);
            ui.text_c(l.cx(), l.cy() + 30.0, if self.on() { t("Nobody is connected.", "No hay nadie conectado.") } else { t("The server is off.", "El servidor está apagado.") }, 13.5, W::Medium, th.muted);
            return;
        }
        let y0 = ui.scroll_begin("cards", l);
        let (x, w) = (l.x + 12.0, l.w - 30.0);
        let top = l.y + y0;
        let mut y = top + 4.0;
        for p in &ps {
            let i = n(p, "id");
            let c = color_of(i);
            let (play, sel) = (p["playing"] == true, self.map.sel == Some(i));
            let h = if play { 262.0 + if sel { 44.0 } else { 0.0 } } else { 62.0 };
            let b = Rect::new(x, y, w, h);
            y += h + 10.0;
            if b.y > l.bottom() || b.bottom() < l.y { continue; }
            ui.p.rrect(b, 12.0, alpha(th.panel2, 1.0));
            if sel { ui.p.rrect(b, 12.0, alpha(c, 0.10)); }
            let mut used = false;
            if play && sel {
                let bw = (w - 28.0 - 6.0) / 2.0;
                let acc = list(&self.live.accounts["accounts"]).iter().find(|a| n(a, "online") == i).map(|a| s(a, "uuid").to_string());
                if let Some(u) = acc {
                    let by = b.bottom() - 46.0;
                    if ui.button(&format!("ck{i}"), Rect::new(x + 14.0, by, bw, 34.0), "kick", t("Kick out", "Expulsar"), Kind::Danger) { self.kick(&u, s(p, "name")); used = true; }
                    if ui.button(&format!("cp{i}"), Rect::new(x + 20.0 + bw, by, bw, 34.0), "user", t("Their page", "Su ficha"), Kind::Normal) { self.sel = Some(u); self.page = Page::People; used = true; }
                }
            }
            let hot = Rect::new(b.x, b.y, b.w, if play && sel { h - 50.0 } else { h });
            let (over, _, click) = ui.press(sub(id("card"), i as u64), hot);
            ui.p.stroke(b, 12.0, 1.0, if sel { c } else if over { alpha(c, 0.6) } else { th.line });
            ui.p.rrect(Rect::new(b.x + 14.0, b.y + 13.0, 12.0, 12.0), 3.5, c);
            ui.fit(b.x + 34.0, b.y + 24.0, s(p, "name"), 15.0, W::Bold, WHITE, w - 120.0);
            ui.text_r(b.right() - 14.0, b.y + 23.5, &format!("{} {}", t("RANK", "RANGO"), n(p, "rank").max(1)), 11.0, W::Mono, th.muted);
            let mut say = if !play { t("Connected · in story mode", "Conectado · en modo historia").to_string() } else if p["dead"] == true { t("Dead", "Muerto").into() } else { t("Playing", "Jugando").into() };
            if play && p["dead"] != true {
                if p["activity"].as_bool().unwrap_or(n(p, "activity") != 0) { say += t(" · in an activity", " · en una actividad"); }
                if p["passive"] == true { say += t(" · passive", " · modo pasivo"); }
                let ss = n(p, "session"); if ss != 0 { say += &format!(" · {}", if ss >= 0x8000_0000 { t("private session", "sesión privada").to_string() } else { format!("{} #{ss}", t("session", "sesión")) }); }
            }
            ui.fit(b.x + 14.0, b.y + 44.0, &say, 12.0, W::Semibold, if p["dead"] == true { th.bad } else if play { th.ok } else { th.muted }, w - 28.0);
            if play {
                let f = |k: &str| p[k].as_f64().unwrap_or(0.0);
                let hd = f("h");
                let v = &p["veh"];
                let compass = if spanish() { ["N", "NO", "O", "SO", "S", "SE", "E", "NE"] } else { ["N", "NW", "W", "SW", "S", "SE", "E", "NE"] }[(hd / 45.0).round() as usize % 8];
                let rows = [(t("Zone", "Zona"), s(p, "zone").to_string()), (t("Position", "Posición"), format!("{:.0}, {:.0}, {:.0}", f("x"), f("y"), f("z"))), (t("Heading", "Rumbo"), format!("{hd:.0}° {compass}")), (t("Speed", "Velocidad"), format!("{:.0} km/h", f("spd") * 3.6)),
                    (t("Vehicle", "Vehículo"), if v.is_object() { format!("{}{}, {}", s(v, "name"), if s(v, "cls").is_empty() { String::new() } else { format!(" ({})", s(v, "cls")) }, if n(v, "seat") == -1 { t("driver", "conduce").to_string() } else { format!("{} {}", t("passenger", "pasajero"), n(v, "seat") + 1) }) } else { t("on foot", "a pie").into() }),
                    (t("Weapon", "Arma"), if s(p, "weaponName").is_empty() { "—".into() } else { s(p, "weaponName").to_string() }), (t("Wanted", "Búsqueda"), String::new()), ("K / D", format!("{} / {}", n(p, "kills"), n(p, "deaths")))];
                for (k, (a, z)) in rows.iter().enumerate() {
                    let ry = b.y + 66.0 + k as f32 * 18.5;
                    ui.text(b.x + 14.0, ry, a, 12.0, W::Medium, th.muted);
                    if z.is_empty() && k == 6 { for q in 0..5 { ui.icon("starfull", b.x + 102.0 + q as f32 * 15.0, ry - 4.0, 12.5, if q < n(p, "wanted") { STAR } else { rgb(0x34404c) }); } }
                    else { ui.fit(b.x + 94.0, ry, z, 12.0, W::Mono, th.text, w - 108.0); }
                }
                for (k, (a, z, c)) in [(t("Health", "Vida"), n(p, "hp"), if n(p, "hp") > 35 { th.ok } else { th.bad }), (t("Armour", "Blindaje"), n(p, "ar"), th.accent)].into_iter().enumerate() {
                    let ry = b.y + 220.0 + k as f32 * 18.0;
                    ui.text(b.x + 14.0, ry, a, 11.5, W::Medium, th.muted);
                    ui.meter(Rect::new(b.x + 94.0, ry - 7.0, w - 150.0, 6.0), z as f32 / 100.0, c);
                    ui.text_r(b.right() - 14.0, ry, &z.to_string(), 11.5, W::Mono, th.text);
                }
            }
            if click && !used { self.go_to(i, sel); }
        }
        for c in &cars {
            let i = n(c, "id");
            let g = &c["gadgets"][0];
            let b = Rect::new(x, y, w, 96.0);
            y += 106.0;
            let (over, _, click) = ui.press(sub(id("card"), i as u64), b);
            let sel = self.map.sel == Some(i);
            let col = if n(g, "kind") == 7 { RED } else { STAR };
            ui.p.rrect(b, 12.0, if sel { alpha(col, 0.12) } else { alpha(th.panel2, 1.0) }); ui.p.stroke(b, 12.0, 1.0, if sel || over { col } else { th.line });
            ui.p.rrect(Rect::new(b.x + 14.0, b.y + 13.0, 12.0, 12.0), 3.5, col);
            ui.fit(b.x + 34.0, b.y + 24.0, &driver_of(c), 15.0, W::Bold, WHITE, w - 140.0);
            ui.text_r(b.right() - 14.0, b.y + 23.5, if n(g, "kind") == 7 { "RC BANDITO" } else { "KNOWAY" }, 11.0, W::Mono, col);
            ui.fit(b.x + 14.0, b.y + 44.0, &format!("{} · {} · {} s", t("Free drive", "Conducción libre"), s(c, "name"), n(g, "left")), 12.0, W::Semibold, th.ok, w - 28.0);
            ui.text(b.x + 14.0, b.y + 66.0, t("Position", "Posición"), 12.0, W::Medium, th.muted); ui.text(b.x + 94.0, b.y + 66.0, &format!("{:.0}, {:.0}, {:.0}", g["x"].as_f64().unwrap_or(0.0), g["y"].as_f64().unwrap_or(0.0), g["z"].as_f64().unwrap_or(0.0)), 12.0, W::Mono, th.text);
            ui.text(b.x + 14.0, b.y + 84.0, t("Heading", "Rumbo"), 12.0, W::Medium, th.muted); ui.text(b.x + 94.0, b.y + 84.0, &format!("{}°", n(g, "h")), 12.0, W::Mono, th.text);
            if click { self.go_to(i, sel); }
        }
        ui.scroll_end("cards", l, y - top);
    }
    /// choose somebody: the map goes with them; again, and it lets them go
    fn go_to(&mut self, i: i64, was: bool) {
        if was { self.map.sel = None; self.map.follow = false; return; }
        self.map.sel = Some(i); self.map.follow = true;
        if let Some((p, _)) = self.map.now3(i) { if self.eye.three { self.eye.m3.focus(p[0] as f32, p[1] as f32, p[2] as f32, 350.0); } else { let s = self.map.s.max(0.8); self.map.go(p[0], p[1], s); } }
    }
    fn feed(&mut self, ui: &mut Ui, l: Rect, st: &Value) {
        let th = ui.th;
        let a = self.live.audit.clone();
        if a.is_empty() { self.eye.zor.alive(ui, l.cx(), l.cy() - 4.0, 4.0, true, 1.0); ui.text_c(l.cx(), l.cy() + 30.0, t("Nothing yet.", "Nada todavía."), 13.5, W::Medium, th.muted); return; }
        let y0 = ui.scroll_begin("feed", l);
        let (x, w) = (l.x + 16.0, l.w - 38.0);
        let mut y = l.y + y0 + 6.0;
        let top = y;
        for e in a.iter() {
            let ok = e["ok"] == true;
            let role = s(e, "role");
            let text = format!("{}{}", sentence(e, st), if ok { "" } else { t(" (refused)", " (rechazado)") });
            let lines = ui.p.text.wrap(&text, 12.5, W::Regular, w - 44.0, 3);
            let h = 25.0 + lines.len() as f32 * 17.0;
            if y < l.bottom() && y + h > l.y {
                if !self.eye.zor.round(ui, if role.is_empty() { "ok" } else { role }, x + 15.0, y + 17.0, 15.0, role_color(role)) { ui.icon("user", x + 15.0, y + 17.0, 15.0, role_color(role)); }
                ui.fit(x + 40.0, y + 14.0, s(e, "user"), 13.0, W::Bold, role_color(role), w - 110.0);
                ui.text_r(x + w, y + 14.0, clock(s(e, "at")).get(..5).unwrap_or(""), 11.0, W::Mono, th.muted);
                for (k, t2) in lines.iter().enumerate() { ui.text(x + 40.0, y + 31.0 + k as f32 * 17.0, t2, 12.5, W::Regular, if ok { th.text } else { th.bad }); }
            }
            y += h + 8.0;
        }
        ui.scroll_end("feed", l, y - top + 10.0);
    }

    // ---- the Hack Credits: what the friends on the page play for
    fn credits_tab(&mut self, ui: &mut Ui, l: Rect) {
        let th = ui.th;
        let g = self.live.panel["game"].clone();
        let y0 = ui.scroll_begin("cred", l);
        let (x, w) = (l.x + 14.0, l.w - 34.0);
        let top = l.y + y0;
        let mut y = top + 4.0;
        let b = Rect::new(x, y, w, 84.0);
        ui.p.rrect_h(b, 13.0, alpha(th.accent, 0.20), alpha(rgb(0xc792ff), 0.14)); ui.p.stroke(b, 13.0, 1.0, alpha(th.accent, 0.4));
        let faced = self.eye.zor.port(ui, "Joyous", Rect::new(b.x + 12.0, b.y + 14.0, 56.0, 56.0), 1.0);
        let tx = b.x + if faced { 82.0 } else { 18.0 };
        ui.text(tx, b.y + 32.0, t("Hack Credits", "Créditos de hackeo"), 16.0, W::Black, WHITE);
        ui.para(tx, b.y + 50.0, t("Your friends earn and spend them on GodEye's page. You act free.", "Tus amigos los ganan y gastan en la página de GodEye. Tú actúas gratis."), 11.5, th.text, b.right() - tx - 12.0, 2);
        y += 94.0;
        self.heading(ui, x, &mut y, "dice", t("The hacking minigames", "Los minijuegos de hackeo"));
        let li = [("server", t("Connect", "Conectar"), th.accent, false), ("star", t("Memorise", "Memorizar"), rgb(0xc792ff), false), ("search", t("Scan", "Escanear"), th.ok, false), ("relay", t("Route", "Ruta"), th.warn, false)];
        if let Some(i) = self.grid(ui, x, &mut y, w, 2, "mini", &li, true) {
            let k = format!("play:{}", ["sequence", "memory", "scan", "route"][i]);
            if let Some(p) = self.core.app.owner_puzzle(&k) { self.eye.hack = Some(Hack { p, action: k, body: None, t0: ui.t, said: vec![], lit: None, end: None }); }
        }
        self.heading(ui, x, &mut y, "crown", t("Leaderboard", "Clasificación"));
        let board = list(&g["board"]).to_vec();
        if board.is_empty() { ui.para(x, y + 12.0, t("Nobody has played yet. Accounts are made in GodEye's users.", "Todavía no ha jugado nadie. Las cuentas se crean en Usuarios de GodEye."), 12.5, th.muted, w, 2); y += 40.0; }
        for (i, u) in board.iter().enumerate() {
            let role = s(u, "role");
            let b = Rect::new(x, y, w, 40.0);
            ui.p.rrect(b, 10.0, rgba(0xffffff, if i % 2 == 0 { 0.035 } else { 0.015 }));
            ui.text_c(b.x + 16.0, b.cy() + 5.0, &(i + 1).to_string(), 13.0, W::Black, if i == 0 { STAR } else { th.muted });
            if !self.eye.zor.round(ui, role, b.x + 46.0, b.cy(), 15.0, role_color(role)) { ui.icon("user", b.x + 46.0, b.cy(), 14.0, role_color(role)); }
            ui.fit(b.x + 70.0, b.cy() - 1.0, s(u, "user"), 13.0, W::Bold, WHITE, w - 170.0); ui.text(b.x + 70.0, b.cy() + 13.0, role, 10.0, W::Bold, role_color(role));
            ui.text_r(b.right() - 12.0, b.cy() + 5.0, &format!("◈ {}", thousands(n(u, "credits"))), 13.0, W::Mono, th.accent);
            y += 44.0;
        }
        if !board.is_empty() {
            y += 4.0;
            let at = self.eye.grant.0.min(board.len() - 1);
            let nm = s(&board[at], "user").to_string();
            if ui.button("gr-who", Rect::new(x, y, w * 0.4, 36.0), "user", &nm, Kind::Normal) { self.eye.grant.0 = (at + 1) % board.len(); }
            let mut v = std::mem::take(&mut self.eye.grant.1);
            ui.field_x("gr-n", Rect::new(x + w * 0.4 + 6.0, y, w * 0.32 - 6.0, 36.0), &mut v, "500", "", false, 7, W::Mono);
            let k: i64 = v.trim().parse().unwrap_or(0);
            if ui.button_on("gr-go", Rect::new(x + w * 0.72 + 6.0, y, w * 0.28 - 6.0, 36.0), "", t("Give", "Dar"), Kind::Primary, k != 0) { self.core.act("grant", json!({"user": nm, "amount": k}), format!("{nm}: ◈ {k:+}")); v.clear(); }
            self.eye.grant.1 = v;
            y += 46.0;
        }
        let rec = list(&g["recent"]).to_vec();
        if !rec.is_empty() { self.heading(ui, x, &mut y, "clock", t("Movements", "Movimientos")); y += 4.0; self.ledger(ui, x, &mut y, w, &rec); }
        ui.scroll_end("cred", l, y - top + 10.0);
    }
    fn ledger(&self, ui: &mut Ui, x: f32, y: &mut f32, w: f32, rec: &[Value]) {
        let th = ui.th;
        for e in rec {
            let d = n(e, "delta");
            ui.fit(x, *y + 12.0, s(e, "user"), 12.0, W::Bold, WHITE, w * 0.3);
            ui.fit(x + w * 0.32, *y + 12.0, s(e, "why"), 11.5, W::Medium, th.muted, w * 0.42);
            ui.text_r(x + w, *y + 12.0, &format!("{d:+}"), 12.0, W::Mono, if d < 0 { th.bad } else { th.ok });
            *y += 21.0;
        }
    }

    // ---- the hacking minigames
    fn minigame(&mut self, ui: &mut Ui) {
        let Some(mut h) = self.eye.hack.take() else { return };
        let th = ui.th;
        let p = h.p.clone();
        let kind = s(&p, "kind").to_string();
        let (r, _) = ui.modal("hack", 520.0, if kind == "scan" || kind == "route" { 500.0 } else { 440.0 });
        let now = ui.t - h.t0;
        let left = (p["seconds"].as_f64().unwrap_or(20.0) as f32 - now).max(0.0);
        ui.m.moving = true;
        let faced = self.eye.zor.port(ui, if left < 6.0 { "hackLow" } else { "hack" }, Rect::new(r.x + 24.0, r.y + 22.0, 56.0, 56.0), 1.0);
        let tx = r.x + if faced { 94.0 } else { 28.0 };
        ui.p.text_t(tx, r.y + 46.0, title(s(&p, "title")), 18.0, W::Black, th.accent, Align::Left, 1.6);
        ui.fit(tx, r.y + 68.0, match kind.as_str() { "sequence" => t("CONNECT: find the missing node", "CONECTA: encuentra el nodo que falta"), "memory" => t("MEMORISE: repeat the signal in the same order", "MEMORIZA: repite la señal en el mismo orden"), "scan" => t("SCAN: find the code in the dump", "ESCANEA: encuentra el código en el volcado"), _ => t("ROUTE: link IN to OUT around the firewalls", "RUTA: une IN con OUT esquivando los cortafuegos") }, 12.5, W::Semibold, th.text, r.right() - tx - 90.0);
        ui.text_r(r.right() - 26.0, r.y + 52.0, &format!("00:{:02}", left.ceil() as i64), 24.0, W::Mono, if left < 6.0 { th.bad } else { WHITE });
        ui.meter(Rect::new(r.x + 24.0, r.y + 92.0, r.w - 48.0, 4.0), left / p["seconds"].as_f64().unwrap_or(20.0) as f32, if left < 6.0 { th.bad } else { th.accent });
        let area = Rect::new(r.x + 24.0, r.y + 112.0, r.w - 48.0, r.h - 112.0 - 66.0);
        let nums = |v: &Value| list(v).iter().map(|x| x.as_i64().unwrap_or(-1)).collect::<Vec<_>>();
        let live = h.end.is_none();
        let mut answer = None;
        let cell = |ui: &mut Ui, key: u64, b: Rect, text: &str, c: Col, lit: bool, on: bool| -> (bool, bool) {
            let (over, held, click) = ui.press(sub(id("hk"), key), b);
            let k = if lit { 1.0 } else if on && held { 0.7 } else if on && over { 0.35 } else { 0.0 };
            ui.p.rrect(b, 9.0, mix(rgb(0x0f1a24), c, k * 0.75)); ui.p.stroke(b, 9.0, 1.0, mix(th.line, c, 0.25 + 0.75 * k));
            if lit { ui.p.glow(b.cx(), b.cy(), b.w * 0.8, alpha(c, 0.35)); }
            if !text.is_empty() { ui.text_c(b.cx(), b.cy() + 6.0, text, 16.0, W::Mono, WHITE); }
            (over, click && on)
        };
        match kind.as_str() {
            "sequence" => {
                let terms = list(&p["terms"]);
                let cw = (area.w - 14.0 * (terms.len() as f32 - 1.0)) / terms.len().max(1) as f32;
                for (i, v) in terms.iter().enumerate() {
                    let b = Rect::new(area.x + i as f32 * (cw + 14.0), area.y + 14.0, cw, 62.0);
                    if v.is_null() { let k = 0.5 + 0.5 * (ui.t * 5.0).sin(); ui.p.rrect(b, 10.0, alpha(th.accent, 0.10 + 0.16 * k)); ui.p.stroke(b, 10.0, 2.0, th.accent); ui.text_c(b.cx(), b.cy() + 8.0, "?", 24.0, W::Black, th.accent); }
                    else { ui.p.rrect(b, 10.0, rgb(0x0f1a24)); ui.p.stroke(b, 10.0, 1.0, th.line); ui.fit_c(b.cx(), b.cy() + 7.0, &v.to_string(), 19.0, W::Mono, WHITE, cw - 4.0); }
                    if i + 1 < terms.len() { ui.p.line(b.right() + 2.0, b.cy(), b.right() + 12.0, b.cy(), 2.0, th.muted); }
                }
                let o = nums(&p["options"]);
                let cw = (area.w - 10.0 * (o.len() as f32 - 1.0)) / o.len().max(1) as f32;
                for (i, v) in o.iter().enumerate() { if cell(ui, i as u64, Rect::new(area.x + i as f32 * (cw + 10.0), area.y + 122.0, cw, 64.0), &v.to_string(), th.accent, false, live).1 { answer = Some(json!(v)); } }
            }
            "memory" => {
                let (w, hh, cells) = (n(&p, "w"), n(&p, "h"), nums(&p["cells"]));
                let show = 0.5 + cells.len() as f32 * 0.62;
                let sz = ((area.h - 26.0 - 8.0 * (hh as f32 - 1.0)) / hh as f32).min(58.0);
                let x0 = area.cx() - (sz * w as f32 + 8.0 * (w as f32 - 1.0)) / 2.0;
                let lit = if now < show { let k = ((now - 0.5) / 0.62).floor(); if k >= 0.0 && (now - 0.5) - k * 0.62 < 0.42 { cells.get(k as usize).copied() } else { None } } else { None };
                for i in 0..w * hh {
                    let b = Rect::new(x0 + (i % w) as f32 * (sz + 8.0), area.y + (i / w) as f32 * (sz + 8.0), sz, sz);
                    let mine = h.lit.map_or(false, |l| l.0 as i64 == i && ui.t - l.1 < 0.2);
                    if cell(ui, i as u64, b, "", rgb(0xc792ff), lit == Some(i) || mine, live && now > show && h.said.len() < cells.len()).1 { h.said.push(i); h.lit = Some((i as usize, ui.t)); if h.said.len() == cells.len() { answer = Some(json!(h.said)); } }
                }
                let m = if now < show { t("Watch…", "Mira…").to_string() } else if h.said.is_empty() { format!("{} {}", t("Your turn. Cells:", "Te toca. Celdas:"), cells.len()) } else { format!("{} / {}", h.said.len(), cells.len()) };
                ui.text_c(area.cx(), area.bottom() - 4.0, &m, 13.5, W::Semibold, th.muted);
            }
            "scan" => {
                let code = list(&p["code"]);
                let cells = list(&p["cells"]);
                let w = n(&p, "w").max(1) as usize;
                let rows = (cells.len() + w - 1) / w;
                for (i, c) in code.iter().enumerate() { let b = Rect::new(area.cx() - code.len() as f32 * 29.0 + i as f32 * 58.0, area.y, 52.0, 38.0); ui.p.rrect(b, 8.0, alpha(th.ok, 0.14)); ui.p.stroke(b, 8.0, 1.0, th.ok); ui.text_c(b.cx(), b.cy() + 6.0, c.as_str().unwrap_or(""), 17.0, W::Mono, th.ok); }
                let (cw, ch) = ((area.w - 5.0 * (w as f32 - 1.0)) / w as f32, ((area.h - 52.0 - 5.0 * (rows as f32 - 1.0)) / rows as f32).min(40.0));
                let at = |i: usize| Rect::new(area.x + (i % w) as f32 * (cw + 5.0), area.y + 52.0 + (i / w) as f32 * (ch + 5.0), cw, ch);
                let under = (0..cells.len()).find(|i| ui.over(at(*i)) && i % w + code.len() <= w);
                for (i, c) in cells.iter().enumerate() {
                    let lit = under.map_or(false, |u| i >= u && i < u + code.len()) && live;
                    if cell(ui, i as u64, at(i), c.as_str().unwrap_or(""), th.ok, lit, live && i % w + code.len() <= w).1 { answer = Some(json!(i)); }
                }
            }
            _ => {
                let (w, hh) = (n(&p, "w").max(1), n(&p, "h").max(1));
                let (start, end, locked) = (n(&p, "start"), n(&p, "end"), nums(&p["locked"]));
                let links: Vec<(i64, i64)> = list(&p["links"]).iter().map(|l| (l[0].as_i64().unwrap_or(-1), l[1].as_i64().unwrap_or(-1))).collect();
                if h.said.is_empty() { h.said.push(start); }
                let sp = ((area.w - 60.0) / (w as f32 - 1.0).max(1.0)).min((area.h - 66.0) / (hh as f32 - 1.0).max(1.0)).min(78.0);
                let at = |i: i64| (area.cx() + ((i % w) as f32 - (w as f32 - 1.0) / 2.0) * sp, area.y + 24.0 + (i / w) as f32 * sp);
                for (a, b) in &links {
                    let used = h.said.windows(2).any(|v| (v[0], v[1]) == (*a, *b) || (v[1], v[0]) == (*a, *b));
                    let (p, q) = (at(*a), at(*b));
                    ui.p.line(p.0, p.1, q.0, q.1, if used { 5.0 } else { 2.0 }, if used { th.accent } else { th.line });
                }
                let last = *h.said.last().unwrap_or(&start);
                let mut pick = None;
                for i in 0..w * hh {
                    let (x, y) = at(i);
                    let (lock, on) = (locked.contains(&i), h.said.contains(&i));
                    let can = !on && !lock && links.iter().any(|l| *l == (i, last) || *l == (last, i));
                    let (over, _, click) = ui.press(sub(id("node"), i as u64), Rect::new(x - 18.0, y - 18.0, 36.0, 36.0));
                    let c = if lock { th.bad } else if i == start { th.ok } else if i == end { th.warn } else if on || can { th.accent } else { th.muted };
                    ui.p.circle(x, y, 17.0, mix(rgb(0x0f1a24), c, if on { 0.55 } else if over && can { 0.35 } else { 0.10 })); ui.p.circle_stroke(x, y, 17.0, 2.0, alpha(c, if can || on || lock || i == end { 1.0 } else { 0.5 }));
                    if lock { ui.icon("x", x, y, 15.0, th.bad); }
                    ui.text_c(x, y + 4.5, &if lock { String::new() } else if i == start { "IN".into() } else if i == end { "OUT".into() } else { (i + 1).to_string() }, 12.0, W::Black, WHITE);
                    if click && live { pick = Some((i, can)); }
                }
                if let Some((i, can)) = pick { if i == last && h.said.len() > 1 { h.said.pop(); } else if can { h.said.push(i); if i == end { answer = Some(json!(h.said)); } } }
                ui.text_c(area.cx(), area.bottom() + 2.0, t("Click linked nodes one by one. The last one again: a step back.", "Pulsa nodos unidos uno a uno. El último otra vez: un paso atrás."), 12.0, W::Medium, th.muted);
            }
        }
        let quit = ui.button("hk-quit", Rect::new(r.x + 24.0, r.bottom() - 54.0, 150.0, 38.0), "x", t("Give up", "Abandonar"), Kind::Normal) || ui.i.key(Key::Esc);
        ui.pop_layer();
        if let Some(a) = answer { h.end = Some((a, ui.t + 0.25)); }
        let mut over = quit;
        if quit { let f = self.eye.zor.on().then(|| zorua::face("aborted")); ui.toast_with(Kind::Normal, t("Hack aborted.", "Hackeo abandonado."), f); }
        else if left <= 0.0 && h.end.is_none() { over = true; self.eye.flash = Some((false, "slow", ui.t)); }
        else if let Some((a, _)) = h.end.as_ref().filter(|e| ui.t >= e.1) {
            over = true;
            let how = self.core.app.owner_solve(&h.action, s(&p, "id"), a);
            self.eye.flash = Some(match how { "ok" => (true, "granted", ui.t), "expired" => (false, "slow", ui.t), _ => (false, "denied", ui.t) });
            if let (true, Some(b)) = (how == "ok", h.body.take()) { self.send(ui, b); }
        }
        if over { ui.forget(id("hack")); } else { self.eye.hack = Some(h); }
    }
    fn flash(&mut self, ui: &mut Ui, r: Rect) {
        let Some((ok, face, t0)) = self.eye.flash else { return };
        let a = ui.t - t0;
        if a > 1.5 { self.eye.flash = None; return; }
        ui.m.moving = true;
        let k = (a * 9.0).min(1.0) * ((1.5 - a) * 4.0).clamp(0.0, 1.0);
        let c = if ok { ui.th.ok } else { ui.th.bad };
        let b = Rect::new(r.cx() - 220.0, r.cy() - 60.0, 440.0, 120.0);
        ui.p.rrect(r, 0.0, alpha(c, 0.10 * k));
        ui.p.shadow(b, 18.0, 50.0, alpha(c, 0.35 * k)); ui.p.rrect(b, 18.0, rgba(0x070b10, 0.95 * k)); ui.p.stroke(b, 18.0, 2.0, alpha(c, k));
        self.eye.zor.port(ui, face, Rect::new(b.x + 20.0, b.y + 20.0, 80.0, 80.0), k);
        ui.p.text_t(b.x + 120.0, b.cy() + 9.0, if ok { t("ACCESS GRANTED", "ACCESO CONCEDIDO") } else { t("ACCESS DENIED", "ACCESO DENEGADO") }, 25.0, W::Black, alpha(c, k), Align::Left, 0.8);
    }

    // ---- the panel, over the map: the PC, the server, GodEye, its settings and accounts
    fn panel_page(&mut self, ui: &mut Ui, r: Rect, st: &Value) {
        let th = ui.th;
        self.map.cover.push(r);
        ui.press(id("panel-back"), r);
        ui.p.rrect(r, 0.0, th.bg);
        let p = self.live.panel.clone();
        let l = Rect::new(r.x + 4.0, r.y, r.w - 8.0, r.h);
        let y0 = ui.scroll_begin("panel", l);
        let (x, w, top) = (l.x + 20.0, l.w - 46.0, l.y + y0);
        let mut y = top + 16.0;
        let faced = self.eye.zor.port(ui, "Inspired", Rect::new(x, y, 46.0, 46.0), 1.0);
        ui.p.text_t(x + if faced { 60.0 } else { 0.0 }, y + 31.0, t("CONTROL PANEL", "PANEL DE CONTROL"), 19.0, W::Black, th.accent, Align::Left, 3.0);
        let auto = self.eye.auto == Some(true);
        ui.text_r(x + w - 56.0, y + 29.0, t("Start with Windows", "Arrancar con Windows"), 13.5, W::Semibold, if auto { WHITE } else { th.muted });
        if ui.toggle("autostart", x + w - 44.0, y + 24.0, auto) {
            let v = self.core.app.owner_autostart(if auto { "off" } else { "on" });
            self.eye.auto = Some(v["on"] == true);
            if let Some(e) = v["error"].as_str() { ui.toast(Kind::Danger, e); } else { ui.toast(Kind::Primary, if v["on"] == true { t("This app will open with Windows.", "Esta app se abrirá con Windows.") } else { t("It no longer opens with Windows.", "Ya no se abre con Windows.") }); }
        }
        y += 62.0;
        let cw = (w - 28.0) / 3.0;
        let col = |i: usize| x + i as f32 * (cw + 14.0);
        let card = |ui: &mut Ui, x: f32, y: f32, w: f32, h: f32, tx: &str| { ui.card(Rect::new(x, y, w, h), 14.0); ui.label(x + 18.0, y + 27.0, tx); };
        // this PC
        let sy = &p["system"];
        card(ui, col(0), y, cw, 330.0, t("This PC", "Este PC"));
        let mut my = y + 48.0;
        ui.fit(col(0) + 18.0, my, &format!("{} · {}", s(sy, "cpuName"), if sy.is_object() { format!("{} {}", t("up", "encendido"), age(n(sy, "uptime"))) } else { t("asking…", "preguntando…").into() }), 11.5, W::Medium, th.muted, cw - 36.0);
        my += 12.0;
        let mut bars: Vec<(String, f64, String)> = vec![];
        if sy.is_object() {
            let f = |v: &Value| v.as_f64().unwrap_or(0.0);
            let (tot, fr) = (f(&sy["mem"]["total"]).max(1.0), f(&sy["mem"]["free"]));
            bars.push(("CPU".into(), f(&sy["cpu"]) / 100.0, format!("{}%", n(sy, "cpu"))));
            bars.push((t("Memory", "Memoria").into(), (tot - fr) / tot, format!("{} / {}", gb(tot - fr), gb(tot))));
            for g in list(&sy["gpus"]) { let nm = s(g, "name").replace("NVIDIA GeForce ", ""); bars.push((nm.clone(), f(&g["util"]) / 100.0, format!("{}% · {} °C", n(g, "util"), n(g, "temp")))); bars.push((format!("  {}", t("its memory", "su memoria")), f(&g["memUsed"]) / f(&g["memTotal"]).max(1.0), format!("{:.1} / {:.0} GB", f(&g["memUsed"]) / 1024.0, f(&g["memTotal"]) / 1024.0))); }
            for d in list(&sy["disks"]) { let (a, b) = (f(&d["total"]).max(1.0), f(&d["free"])); bars.push((format!("{} {}", t("Disk", "Disco"), s(d, "path")), (a - b) / a, format!("{} {}", gb(b), t("free", "libres")))); }
        }
        for (a, v, z) in bars.iter().take(9) {
            my += 27.0;
            ui.fit(col(0) + 18.0, my, a, 12.0, W::Medium, th.muted, cw * 0.32); ui.text_r(col(0) + cw - 18.0, my, z, 11.5, W::Mono, WHITE);
            ui.meter(Rect::new(col(0) + 18.0, my + 5.0, cw - 36.0, 5.0), *v as f32, if *v > 0.9 { th.bad } else { th.accent });
        }
        // the game server and GodEye
        let pairs = |ui: &mut Ui, x: f32, y: f32, w: f32, l: &[(&str, String)]| for (i, (a, b)) in l.iter().enumerate() { ui.text(x, y + i as f32 * 21.0, a, 12.0, W::Medium, th.muted); ui.fit(x + 92.0, y + i as f32 * 21.0, b, 12.0, W::Semibold, WHITE, w - 92.0); };
        let ps = list(&st["players"]);
        card(ui, col(1), y, cw, 158.0, t("Game server", "Servidor del juego"));
        ui.dot(col(1) + 24.0, y + 48.0, if self.on() { th.ok } else { th.bad }, self.on());
        ui.fit(col(1) + 38.0, y + 53.0, &if self.on() { format!("{} · {} v{}", s(&st["server"], "name"), t("protocol", "protocolo"), n(&st["server"], "protocol")) } else { t("Not connected", "No conectado").into() }, 13.0, W::Bold, if self.on() { th.ok } else { th.bad }, cw - 56.0);
        let wd = &st["world"];
        pairs(ui, col(1) + 18.0, y + 80.0, cw - 36.0, &[(t("Players", "Jugadores"), format!("{} {}, {} {}", ps.len(), t("connected", "conectados"), ps.iter().filter(|p| p["playing"] == true).count(), t("playing", "jugando"))), (t("Who", "Quién"), if ps.is_empty() { "—".into() } else { ps.iter().map(|p| s(p, "name")).collect::<Vec<_>>().join(", ") }), (t("World", "Mundo"), format!("{:02}:{:02} · {}{}", n(wd, "hour"), n(wd, "minute"), weather(s(wd, "weather")), if wd["blackout"] == true { t(" · BLACKOUT", " · APAGÓN") } else { "" }))]);
        let g = &p["godeye"];
        card(ui, col(1), y + 172.0, cw, 158.0, "GodEye");
        let built = s(g, "map3d");
        let vids = list(&g["video"]);
        pairs(ui, col(1) + 18.0, y + 172.0 + 52.0, cw - 36.0, &[(t("Running", "En marcha"), format!("{} · {} · {}", age(n(g, "uptime")), s(g, "engine"), gb(g["rss"].as_f64().unwrap_or(0.0)))), (t("Pages open", "Páginas"), format!("{} · {}", n(g, "browsers"), g["lastPublic"].as_i64().map_or(t("no public visit", "sin visitas públicas").to_string(), |d| format!("{} {}", t("public visit", "visita pública hace"), age(d))))),
            (t("Maps", "Mapas"), format!("2D {} · 3D {}", if g["map2d"] == true { "✓" } else { "—" }, if built.is_empty() { "—".to_string() } else { "✓".into() })), (t("Cameras", "Cámaras"), format!("{}{}", n(g, "cameras"), vids.iter().map(|v| format!(" · {} {}", s(v, "name"), if v["live"] == true { t("live", "en vivo") } else { t("waiting", "en espera") })).collect::<String>())),
            (t("Page", "Página"), format!("{}:{}", self.live.lan.split(':').next().unwrap_or("127.0.0.1"), self.core.app.web_port()))]);
        // its settings
        let se = &p["settings"];
        card(ui, col(2), y, cw, 330.0, t("GodEye's page", "La página de GodEye"));
        let (sx, sw) = (col(2) + 18.0, cw - 36.0);
        let open_ = s(se, "registration") == "open";
        ui.fit(sx, y + 58.0, t("Anyone may sign up", "Cualquiera puede registrarse"), 13.0, W::Semibold, WHITE, sw - 54.0);
        if ui.toggle("p-reg", sx + sw - 42.0, y + 53.0, open_) { self.core.act("settings", json!({"registration": if open_ { "closed" } else { "open" }}), ""); }
        ui.text(sx, y + 90.0, t("They may choose to be", "Pueden elegir ser"), 12.0, W::Medium, th.muted);
        let have: Vec<String> = list(&se["signupRoles"]).iter().filter_map(|r| r.as_str().map(String::from)).collect();
        for (i, ro) in ROLES[..3].iter().enumerate() {
            let b = Rect::new(sx + i as f32 * (sw + 8.0) / 3.0, y + 100.0, (sw - 16.0) / 3.0, 84.0);
            let on = have.iter().any(|h| h == ro);
            let (over, _, click) = ui.press(sub(id("srole"), i as u64), b);
            let c = role_color(ro);
            ui.p.rrect(b, 11.0, if on { alpha(c, 0.16) } else { rgba(0xffffff, if over { 0.05 } else { 0.02 }) }); ui.p.stroke(b, 11.0, 1.0, if on { c } else { th.line });
            self.eye.zor.port(ui, ro, Rect::new(b.cx() - 22.0, b.y + 8.0, 44.0, 44.0), if on { 1.0 } else { 0.4 });
            ui.fit_c(b.cx(), b.y + 71.0, ro, 11.0, W::Bold, if on { WHITE } else { th.muted }, b.w - 6.0);
            if click { let mut v = have.clone(); if on { v.retain(|h| h != ro); } else { v.push(ro.to_string()); } self.core.act("settings", json!({"signupRoles": v}), ""); }
        }
        let pub3 = s(se, "publicMap3d") == "open";
        ui.fit(sx, y + 214.0, t("3D map without an account", "Mapa 3D sin cuenta"), 13.0, W::Semibold, WHITE, sw - 54.0);
        if ui.toggle("p-3d", sx + sw - 42.0, y + 209.0, pub3) { self.core.act("settings", json!({"publicMap3d": if pub3 { "login" } else { "open" }}), ""); }
        let bw = (sw - 8.0) / 2.0;
        if ui.button("p-users", Rect::new(sx, y + 238.0, bw, 36.0), "shield", t("Accounts", "Cuentas"), Kind::Normal) { self.page = Page::Web; }
        if ui.button("p-logs", Rect::new(sx + bw + 8.0, y + 238.0, bw, 36.0), "terminal", t("Logs", "Registros"), Kind::Normal) { self.page = Page::Log; }
        if ui.button_on("p-open", Rect::new(sx, y + 282.0, sw, 36.0), "globe", t("Open the page in the browser", "Abrir la página en el navegador"), Kind::Normal, self.live.web || self.live.other) { open(&format!("http://127.0.0.1:{}/", self.core.app.web_port())); }
        y += 344.0;
        // the credits, and what was done
        let gm = &p["game"];
        let (board, rec) = (list(&gm["board"]).to_vec(), list(&gm["recent"]).to_vec());
        let aud = list(&p["audit"]).to_vec();
        let hw = (w - 14.0) / 2.0;
        let h = 96.0 + (board.len().min(6) as f32 * 26.0 + rec.len().min(8) as f32 * 21.0).max(aud.len().min(10) as f32 * 26.0);
        card(ui, x, y, hw, h, t("Hack Credits", "Créditos de hackeo"));
        let e = &gm["event"];
        let mut cy = y + 52.0;
        if e.is_object() {
            ui.icon("bolt", x + 25.0, cy - 4.0, 14.0, th.warn);
            ui.fit(x + 40.0, cy, &format!("{} · {} · {}", EVENTS.iter().find(|v| v.0 == s(e, "key")).map_or(s(e, "label"), |v| t(v.2, v.3)), s(e, "by"), min_sec((n(e, "endsAt") - godeye::util::now_ms()) / 1000)), 13.0, W::Bold, th.warn, hw - 150.0);
            if ui.button("p-stop", Rect::new(x + hw - 98.0, cy - 18.0, 80.0, 28.0), "", t("Stop", "Parar"), Kind::Danger) { self.order(ui, json!({"action": "event", "value": "stop"})); }
        } else { ui.text(x + 18.0, cy, t("No event running", "Ningún evento en marcha"), 12.5, W::Medium, th.muted); }
        for (i, u) in board.iter().take(6).enumerate() { cy += 26.0; self.eye.zor.round(ui, s(u, "role"), x + 30.0, cy - 4.0, 11.0, role_color(s(u, "role"))); ui.fit(x + 50.0, cy, &format!("{}. {}", i + 1, s(u, "user")), 13.0, W::Bold, WHITE, hw * 0.5); ui.text_r(x + hw - 18.0, cy, &format!("◈ {}", thousands(n(u, "credits"))), 12.5, W::Mono, th.accent); }
        cy += 14.0;
        self.ledger(ui, x + 18.0, &mut cy, hw - 36.0, &rec[..rec.len().min(8)]);
        let ax = x + hw + 14.0;
        card(ui, ax, y, hw, h, t("Latest actions", "Últimas acciones"));
        if aud.is_empty() { ui.text(ax + 18.0, y + 52.0, t("No actions yet", "Nada todavía"), 12.5, W::Medium, th.muted); }
        for (i, e) in aud.iter().take(10).enumerate() {
            let ay = y + 52.0 + i as f32 * 26.0;
            ui.text(ax + 18.0, ay, clock(s(e, "at")).get(..5).unwrap_or(""), 11.0, W::Mono, th.muted);
            let nw = ui.fit(ax + 60.0, ay, s(e, "user"), 12.5, W::Bold, role_color(s(e, "role")), hw * 0.3);
            ui.fit(ax + 66.0 + nw, ay, &format!("{}{}", sentence(e, st), if e["ok"] == true { "" } else { t(" (refused)", " (rechazado)") }), 12.5, W::Regular, if e["ok"] == true { th.text } else { th.bad }, hw - 84.0 - nw);
        }
        y += h + 22.0;
        ui.text(x, y, t("Zorua art: community sprites from PMDCollab, CC BY-NC 4.0 (artists in zorua/CREDITS.md). GodEye is inspired by the God's Eye of the Fast & Furious films.", "Arte de Zorua: sprites de la comunidad PMDCollab, CC BY-NC 4.0 (artistas en zorua/CREDITS.md). GodEye se inspira en el Ojo de Dios de las películas Fast & Furious."), 11.0, W::Medium, th.muted);
        y += 20.0;
        ui.scroll_end("panel", l, y - top);
    }
    /// nobody looks at the 3D map for a while: the graphics card gets its memory back
    pub fn eye_rest(&mut self, t: f32) { if self.page == Page::Map { return; } if t - self.eye.away > 20.0 && self.eye.away > 0.0 { self.eye.m3.rest(); self.eye.away = 0.0; } if self.eye.video.is_some() { self.eye.video = None; } }
}
