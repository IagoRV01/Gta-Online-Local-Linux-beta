//! The web side: the page and its data over HTTP, the live telemetry over WebSocket, the actions and the control panel.
//! Phase 9 to 14 of docs/godeye.md. GodEye never talks to GTA, and browsers never talk to the game server.
use crate::{actions::*, admin::{Admin, Note}, auth::*, config::*, files::{full, tag, Body, Files}, game::*, names::Names, panel::{self, quiet, Panel}, puzzles::{Puzzles, Rule}, util::*, video::Video, zones::Zones, Log};
use base64::Engine;
use bytes::Bytes;
use futures_util::{SinkExt, StreamExt};
use http_body_util::{BodyExt, Limited};
use hyper::{body::Incoming, header::*, service::service_fn, Method, Request, Response, StatusCode};
use hyper_util::rt::{TokioIo, TokioTimer};
use regex::Regex;
use serde_json::{json, Map, Value};
use sha1::{Digest, Sha1};
use std::{collections::{BTreeMap, HashMap, HashSet, VecDeque}, net::{IpAddr, SocketAddr}, path::PathBuf, sync::{atomic::{AtomicBool, AtomicI64, Ordering::Relaxed}, Arc, Mutex, OnceLock}, time::{Duration, Instant}};
use tokio::sync::mpsc;
use tokio_tungstenite::{tungstenite::{protocol::{Role as WsRole, WebSocketConfig}, Message}, WebSocketStream};

pub(crate) type Res = Response<Body>;
const CSP: &str = "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; connect-src 'self'; media-src 'self' blob:; worker-src 'self' blob:; frame-ancestors 'none'";

/// everything that changes; the lock is only ever held for a moment, never across an await
pub(crate) struct State {
    players: BTreeMap<i64, Value>,
    looks: BTreeMap<i64, Value>,      // each player's look: only what the 3D map draws them with, never their name or id
    world: Value,
    server: Value,
    cameras: Vec<Value>,              // the camera clients and what each shows
    cctv: Value,
    pub(crate) drives: HashMap<String, Drive>,   // hacks driven from the web: one per user (lower case), the newest one bought
    browsers: HashMap<u64, mpsc::Sender<Message>>,
    next_browser: u64,
    pub(crate) users: Users,
    sessions: Sessions,
    logins: Window,
    signups: Window,
    pub(crate) limits: Limits,
    pub(crate) settings: Settings,
    pub(crate) game: Option<Game>,
    places: Vec<Value>,               // marks and supply crates on the map: {id, kind, x, y, name, by, target, until}
    undo: Vec<(i64, String, String)>, // a blackout for a while: when, what the feed says, the command that ends it
    pub(crate) history: VecDeque<(i64, Vec<Value>)>,   // where everyone was, every 2 s for half an hour: the page's rewind
    pub(crate) puzzles: Puzzles,
    pub(crate) audit: VecDeque<Value>,
    acting: HashSet<String>,          // users whose action is on its way to the game server
}
pub struct App {
    pub(crate) cfg: Config,
    nets: Nets,
    log: Log,
    names: Names,
    zones: Zones,
    pub zone_labels: Bytes,
    map: Option<(Bytes, Bytes, String)>,   // map.json, its gzip, its tag
    state: Mutex<State>,
    pub admin: Admin,
    pub(crate) video: Arc<Video>,
    panel: Panel,
    files: Files,
    started: Instant,
    last_public: AtomicI64, link: tokio::sync::Mutex<Option<gta_link::host::Host>>,
    /// counts every change of what the page shows, for the host app
    pub(crate) changes: std::sync::atomic::AtomicU64,
    camera_op: Mutex<Option<String>>,
    ending: AtomicBool,
}

fn look_of(a: &Value) -> Option<Value> {
    let o = a.as_object()?;
    let b = &a["headBlend"];
    let mut blend = Map::new();
    for k in ["shapeMother", "shapeFather", "shapeMix", "skinMother", "skinFather", "skinMix"] { if let Some(v) = b.get(k) { blend.insert(k.into(), v.clone()); } }
    let list = |k: &str| o.get(k).filter(|v| v.is_array()).cloned().unwrap_or(json!([]));
    Some(json!({"female": a["model"] == "mp_f_freemode_01", "blend": blend, "hair": o.get("hair").filter(|v| !v.is_null()).cloned().unwrap_or(json!({})), "components": list("components"), "props": list("props")}))
}
fn playing(p: &Value) -> bool { p["playing"].as_bool().unwrap_or(false) }
fn hash_of(v: &Value) -> u32 { v.as_i64().map(|n| n as u32).or_else(|| v.as_f64().map(|n| n as i64 as u32)).unwrap_or(0) }

impl State {
    fn is_playing(&self, id: i64) -> bool { self.players.get(&id).map_or(false, playing) }
    fn camera(&self, id: i64) -> Option<&Value> { self.cameras.iter().find(|c| c["id"].as_i64() == Some(id)) }
    fn has_gadgets(c: &Value) -> bool { c["gadgets"].as_array().map_or(false, |g| !g.is_empty()) }
    pub(crate) fn drive_of(&mut self, user: &str) -> Option<Drive> {
        let k = user.to_lowercase();
        let d = self.drives.get(&k)?;
        let there = if d.free { self.camera(d.target).is_some() } else { self.is_playing(d.target) };
        if d.until < now_ms() || !there { self.drives.remove(&k); return None; }
        self.drives.get(&k).cloned()
    }
    /// free driving: each camera carries who drives its free car, for the page's list and the camera labels
    fn with_drivers(&self, cams: &Value) -> Vec<Value> {
        let now = now_ms();
        cams.as_array().map(|a| a.iter().map(|c| {
            let mut c = c.clone();
            if State::has_gadgets(&c) { if let Some(d) = self.drives.values().find(|d| d.free && Some(d.target) == c["id"].as_i64() && d.until > now) { c["driver"] = json!(d.user); c["driveAction"] = json!(d.action); } }
            c
        }).collect()).unwrap_or_default()
    }
    fn broadcast(&mut self, m: &Value) { self.broadcast_text(m.to_string()); }
    fn broadcast_text(&mut self, t: String) {
        if self.browsers.is_empty() { return; }
        let m = Message::Text(t);
        self.browsers.retain(|_, tx| tx.try_send(m.clone()).is_ok());   // a stalled browser is let go; it connects again
    }
    pub(crate) fn full(&self, online: bool) -> Value {
        json!({"t": "full", "online": online, "server": self.server, "world": self.world, "players": self.players.values().collect::<Vec<_>>(),
            "looks": self.looks.iter().map(|(k, v)| (k.to_string(), v.clone())).collect::<Map<_, _>>(), "cameras": self.cameras, "cctv": self.cctv,
            "places": self.places_now(), "gameEvent": self.game.as_ref().map_or(Value::Null, Game::public_event)})
    }
    fn places_now(&self) -> Value { let now = now_ms(); json!(self.places.iter().filter(|p| p["until"].as_i64().unwrap_or(0) > now).collect::<Vec<_>>()) }
    /// what a mark or a crate that went through leaves on everyone's map
    fn place(&mut self, action: &str, line: &str, by: &str) {
        let now = now_ms();
        self.places.retain(|p| p["until"].as_i64().unwrap_or(0) > now);
        let mut w = line.splitn(5, ' ').skip(1);
        let who = w.next().unwrap_or("").to_string();
        let (x, y, name) = (w.next().unwrap_or(""), w.next().unwrap_or(""), w.next().unwrap_or(""));
        if x == "clear" { self.places.retain(|p| p["kind"] != "mark" || (who != "all" && p["target"] != who.as_str())); }
        else if let (Ok(x), Ok(y)) = (x.parse::<f64>(), y.parse::<f64>()) {
            let (kind, n, ms) = if action == "drop" { ("drop", "SUPPLY CRATE", 500_000) } else { ("mark", name, 600_000) };
            self.places.push(json!({"id": random_hex(4), "kind": kind, "x": x, "y": y, "name": n, "by": by, "target": who, "until": now + ms}));
            if self.places.len() > 24 { self.places.remove(0); }
        }
        let v = self.places_now();
        self.broadcast(&json!({"t": "places", "places": v}));
    }
    fn remember(&mut self) {
        let who: Vec<Value> = self.players.values().filter(|p| playing(p)).map(|p| json!([p["id"], p["name"], p["x"], p["y"], p["h"], p["wanted"], p["veh"].is_object()])).collect();
        if who.is_empty() && self.history.back().map_or(true, |h| h.1.is_empty()) { return; }
        self.history.push_back((now_ms(), who));
        if self.history.len() > 900 { self.history.pop_front(); }
    }
    pub(crate) fn record(&mut self, user: &str, role: &str, action: &str, line: &str, ok: bool) {
        let e = json!({"at": iso_now(), "user": user, "role": role, "action": action, "line": line, "ok": ok});
        if ok {
            let mut shown = e.clone();
            if action != "bounty" { shown["label"] = json!(label(action)); }
            self.broadcast(&json!({"t": "event", "entry": shown}));
        }
        self.audit.push_back(e);
        if self.audit.len() > 200 { self.audit.pop_front(); }
    }
}

/// where a request comes from: a socket on this PC's networks, or a friend over the internet (link/)
#[derive(Clone)]
enum Origin { Net(IpAddr), Friend(gta_link::host::Who) }
struct Ctx { addr: String, public: bool, secure: bool, local: bool, host: String, cookie: Option<String> }

fn respond(code: u16, ctype: &str, body: Body) -> Res {
    Response::builder().status(code).header(CONTENT_TYPE, ctype).header("Content-Security-Policy", CSP).header("X-Content-Type-Options", "nosniff")
        .header("Referrer-Policy", "no-referrer").header(CACHE_CONTROL, "no-store").body(body).expect("a response")
}
fn json_res(code: u16, v: &Value) -> Res { respond(code, "application/json", full(v.to_string())) }
fn err(code: u16, m: &str) -> Res { json_res(code, &json!({"error": m})) }
fn plain(code: u16, m: &'static str) -> Res { respond(code, "text/plain", full(m)) }
fn with(mut r: Res, k: HeaderName, v: &str) -> Res { if let Ok(v) = HeaderValue::from_str(v) { r.headers_mut().insert(k, v); } r }
fn head<'a>(r: &'a HeaderMap, k: impl AsHeaderName) -> &'a str { r.get(k).and_then(|v| v.to_str().ok()).unwrap_or("") }
/// the Origin's host as a browser writes it, against the Host the request came for
fn same_origin(origin: &str, host: &str) -> bool {
    let Some((scheme, rest)) = origin.split_once("://") else { return false };
    let o = rest.split('/').next().unwrap_or("");
    let bare = |h: &str| { let h = h.to_ascii_lowercase(); h.strip_suffix(if scheme == "https" { ":443" } else { ":80" }).map(String::from).unwrap_or(h) };
    !o.is_empty() && bare(o) == bare(host)
}

impl App {
    pub async fn new(cfg: Config, log: Log) -> Arc<App> {
        let info = |m: String| log("INFO", &m);
        let map_file = cfg.rel(&cfg.map_file);
        let (mut zones, mut map) = (Zones::default(), None);
        match std::fs::read(&map_file) {
            Ok(raw) => {
                match serde_json::from_slice::<Value>(&raw) { Ok(v) => zones = Zones::load(&v["zones"]), Err(e) => log("WARN", &format!("map.json: {e}")) }
                let mut e = flate2::write::GzEncoder::new(Vec::new(), flate2::Compression::new(6));
                let gz = std::io::Write::write_all(&mut e, &raw).and_then(|_| e.finish()).unwrap_or_default();
                info(format!("map {}: {} KB ({} KB gzipped), {} zone boxes", map_file.display(), raw.len() / 1024, gz.len() / 1024, zones.count()));
                let t = tag(&map_file).map(|t| t.1).unwrap_or_default();
                map = Some((Bytes::from(raw), Bytes::from(gz), t));
            }
            Err(_) => log("WARN", &format!("no {}: run tools/godeye-map to make it (see godeye/README.md)", map_file.display())),
        }
        let names = Names::new(include_str!("../../backend/data/vehicles.txt"));
        info(format!("{} vehicle names", names.vehicle_count()));
        let users = Users::load(cfg.rel(&cfg.users_file));
        let settings = Settings::load(cfg.rel(&cfg.settings_file), &cfg);
        let game = cfg.game.enabled.then(|| Game::load(cfg.game.clone(), cfg.rel(&cfg.game.ledger_file)));
        if let Some(g) = &game {
            if g.damaged > 0 { log("WARN", &format!("game: {} damaged ledger lines skipped", g.damaged)); }
            info(format!("game: {} ledger entries, {} players{}", g.entries, g.players(), g.event.as_ref().map(|e| format!(", event \"{}\" running", e.label)).unwrap_or_default()));
        }
        info(format!("{} GodEye users in {}{}; sign-up {}", users.count(), cfg.rel(&cfg.users_file).display(),
            if users.count() > 0 { "" } else { " (none yet: the first account made on this PC or its LAN becomes the ADMIN)" }, if settings.open { "open" } else { "closed" }));
        let video = Video::new(cfg.video.clone(), |p| cfg.rel(p), log.clone());
        Arc::new(App {
            link: Default::default(), nets: Nets::new(&cfg.allow_networks), names, zone_labels: Bytes::from(zones.labels().to_string()), zones, map, admin: Admin::default(), video, panel: Panel::new(), files: Files::default(),
            started: Instant::now(), last_public: AtomicI64::new(0), changes: Default::default(), camera_op: Mutex::new(None), ending: AtomicBool::new(false), log, cfg,
            state: Mutex::new(State {
                players: BTreeMap::new(), looks: BTreeMap::new(), world: Value::Null, server: Value::Null, cameras: vec![], cctv: json!([]), drives: HashMap::new(), browsers: HashMap::new(), next_browser: 0,
                users, sessions: Sessions::default(), logins: Window::new(300_000, 5), signups: Window::new(3_600_000, 3), limits: Limits::default(), settings, game, puzzles: Puzzles::default(), audit: VecDeque::new(), acting: HashSet::new(), places: vec![], undo: vec![], history: VecDeque::new(),
            }),
        })
    }
    pub(crate) fn st(&self) -> std::sync::MutexGuard<'_, State> { self.state.lock().unwrap_or_else(|e| e.into_inner()) }
    pub(crate) fn info(&self, m: String) { (self.log)("INFO", &m) }
    fn warn(&self, m: String) { (self.log)("WARN", &m) }

    // ---- the game server's telemetry, with the names the page shows
    fn enrich(&self, p: &Value) -> Value {
        let mut o = p.clone();
        if playing(p) {
            let n = |k: &str| p[k].as_f64().unwrap_or(0.0);
            let (code, name) = self.zones.name_at(n("x"), n("y"), n("z"));
            o["zone"] = json!(name); o["zoneCode"] = json!(code);
            o["weaponName"] = json!(self.names.weapon(hash_of(&p["weapon"])));
            if p["veh"].is_object() { let (n, c) = self.names.vehicle(hash_of(&p["veh"]["model"])); o["veh"]["name"] = json!(n); o["veh"]["cls"] = json!(c); }
        }
        o
    }
    fn note(&self, n: Note) {
        self.changes.fetch_add(1, Relaxed);
        match n {
            Note::Log(m) => self.warn(m),
            Note::Up(h) => {
                let mut s = self.st();
                s.server = json!({"name": h["server"], "max": h["max"], "protocol": h["protocol"], "telemetry": h["telemetry"]});
                s.cctv = if h["cctv"].is_array() { h["cctv"].clone() } else { json!([]) };
                drop(s);
                self.info(format!("connected to the game server {} (protocol v{}, telemetry {} Hz)", h["server"], h["protocol"], h["telemetry"]));
            }
            Note::Down => {
                self.warn("lost the game server; retrying".into());
                let mut s = self.st();
                s.players.clear(); s.looks.clear(); s.cameras.clear();
                let m = json!({"t": "full", "online": false, "server": s.server, "world": s.world, "players": []});
                s.broadcast(&m);
            }
            Note::Message(m) => if m["t"] == "tel" { self.telemetry(&m) },
        }
    }
    fn telemetry(&self, m: &Value) {
        let changed: Vec<Value> = m["players"].as_array().map(|a| a.iter().map(|p| self.enrich(p)).collect()).unwrap_or_default();
        let mut g = self.st();
        let s = &mut *g;
        let is_full = m["full"].as_bool().unwrap_or(false);
        if is_full { s.players.clear(); s.looks.clear(); }
        let mut looks = Map::new();
        if let Some(o) = m["looks"].as_object() { for (id, a) in o { if let (Ok(n), Some(l)) = (id.parse::<i64>(), look_of(a)) { s.looks.insert(n, l.clone()); looks.insert(id.clone(), l); } } }
        if m["world"].is_object() { s.world = m["world"].clone(); }
        let cams = m["cameras"].is_array();
        if cams { s.cameras = s.with_drivers(&m["cameras"]); }
        for p in &changed { if let Some(id) = p["id"].as_i64() { s.players.insert(id, p.clone()); } }
        let gone = m.get("gone").filter(|g| g.is_array()).cloned().unwrap_or(json!([]));
        for id in gone.as_array().into_iter().flatten().filter_map(Value::as_i64) { s.players.remove(&id); s.looks.remove(&id); }
        let players = &s.players;
        let paid = s.game.as_mut().map(|g| g.check_bounties(|id| players.get(&id).and_then(|p| p["deaths"].as_i64()))).unwrap_or_default();
        for b in paid {   // the police got them
            self.info(format!("bounty: {} earns {} credits (player {} died)", b.user, b.reward, b.target));
            s.record(&b.user, "", "bounty", &format!("bounty {} {}", b.target, b.reward), true);
        }
        if s.browsers.is_empty() { return; }
        if is_full { let t = s.full(true); s.broadcast(&t); return; }
        let mut o = Map::new();
        o.insert("t".into(), json!("tel")); o.insert("ms".into(), m["ms"].clone());
        if m["world"].is_object() { o.insert("world".into(), m["world"].clone()); }
        if cams { o.insert("cameras".into(), json!(s.cameras)); }
        if !looks.is_empty() { o.insert("looks".into(), Value::Object(looks)); }
        o.insert("players".into(), Value::Array(changed)); o.insert("gone".into(), gone);
        s.broadcast_text(Value::Object(o).to_string());
    }

    // ---- requests
    fn ctx(&self, h: &HeaderMap, from: &Origin) -> Ctx {
        let cookie = h.get(COOKIE).and_then(|c| c.to_str().ok()).map(String::from);
        let peer = match from {
            // a friend is a visitor from outside, whatever its headers say: never "this PC", never the first ADMIN
            Origin::Friend(w) => return Ctx { addr: format!("friend {} ({})", w.name, w.id.get(..10).unwrap_or(&w.id)), public: true, secure: false, local: false, host: head(h, "host").to_string(), cookie },
            Origin::Net(ip) => ip.to_canonical(),
        };
        // the public address (godeye/cloudflare): the Worker marks every request it forwards through the tunnel
        let public = head(h, "x-godeye-public") == "1";
        let or = |a: &str, b: &str| if a.is_empty() { b.to_string() } else { a.to_string() };
        Ctx { addr: if public { or(head(h, "cf-connecting-ip"), "public") } else { peer.to_string() }, public, secure: public, local: !public && peer.is_loopback(),
            host: head(h, if public { "x-forwarded-host" } else { "host" }).to_string(), cookie }
    }
    fn session(&self, c: &Ctx) -> Option<Session> { self.st().sessions.get(c.cookie.as_deref()) }
    fn me(&self, s: Option<&Session>, public: bool) -> Value {
        let mut st = self.st();
        let map3d = !public || st.settings.public_map3d_open || s.is_some();
        let Some(s) = s else {   // setup: no account yet, so this visitor (on the server's network) can make the ADMIN one
            let n = st.users.count();
            return json!({"user": null, "control": n > 0, "signup": if n > 0 && st.settings.open { json!(st.settings.signup_roles) } else { json!([]) }, "setup": n == 0 && !public, "public": public, "map3d": map3d});
        };
        let game = st.game.is_some();
        let can: Vec<&str> = ACTIONS.iter().map(|a| a.key).filter(|a| allowed(s.role, a) && (*a != "event" || game)).collect();
        json!({"user": s.user, "role": s.role, "csrf": s.csrf, "can": can, "cooldowns": st.limits.cooldowns(&s.user), "public": public, "map3d": map3d, "game": game, "panel": s.role == Role::ADMIN,
            "drive": st.drive_of(&s.user).map(|d| d.json())})
    }
    fn logged_in(&self, name: &str, c: &Ctx) -> Res {
        let s = { let mut st = self.st(); st.users.touch_login(name); let Some(u) = st.users.get(name).cloned() else { return err(500, "that account is gone") }; st.sessions.create(&u) };
        with(json_res(200, &self.me(Some(&s), c.public)), SET_COOKIE, &cookie(Some(&s), c.secure))
    }

    async fn post(self: &Arc<Self>, path: &str, h: &HeaderMap, c: &Ctx, body: Bytes) -> Res {
        if !same_origin(head(h, ORIGIN), &c.host) { return err(403, "cross-site request refused"); }
        let Some(b) = serde_json::from_slice::<Value>(&body).ok().filter(Value::is_object) else { return err(400, "bad request") };
        match path {
            "/api/login" => return self.login(&b, c).await,
            "/api/register" => return self.register(&b, c).await,
            _ => {}
        }
        let Some(s) = self.session(c).filter(|s| same_bytes(s.csrf.as_bytes(), head(h, "x-csrf-token").as_bytes())) else { return err(401, "log in first") };
        if path == "/api/logout" { self.st().sessions.end(&s.id); return with(json_res(200, &json!({"user": null})), SET_COOKIE, &cookie(None, c.secure)); }
        if path == "/api/action" {
            let k = s.user.to_lowercase();
            if !self.st().acting.insert(k.clone()) { return err(429, "one at a time"); }
            let r = self.action(&s, b).await;
            self.st().acting.remove(&k);
            return r;
        }
        if (path.starts_with("/api/panel/") || path == "/api/game/grant") && s.role != Role::ADMIN { return err(403, "ADMIN only"); }
        match path {
            "/api/panel/camera" => self.camera_power(&s, &text(&b, "op")).await,
            "/api/panel/autostart" => {
                let op = text(&b, "op");
                let exe = if self.cfg.godeye_exe.is_empty() { std::env::current_exe().unwrap_or_default() } else { PathBuf::from(&self.cfg.godeye_exe) };
                let r = panel::autostart(&op, Some(&self.cfg.rel(&self.cfg.server_bat)), &exe);
                if op == "on" || op == "off" { self.info(format!("{}: start with Windows {op}{}", s.user, r["error"].as_str().map(|e| format!(" failed: {e}")).unwrap_or_default())); }
                json_res(if r["error"].is_null() { 200 } else { 500 }, &r)
            }
            "/api/panel/internet" => self.internet_post(&s, &b).await,
            "/api/panel/user" => self.panel_user(&s, &b).await,
            "/api/panel/settings" => {
                let v = self.st().settings.update(&b);
                self.info(format!("{} changed the settings: {v}", s.user));
                json_res(200, &v)
            }
            "/api/game/grant" => {   // give (or take) credits
                let mut st = self.st();
                let who = st.users.get(&text(&b, "user")).map(|u| u.name.clone());
                let (Some(who), Some(n), Some(g)) = (who, whole(&b, "amount").filter(|n| *n != 0 && n.abs() <= 100_000), st.game.as_mut()) else { return err(400, "a GodEye user and a whole amount up to 100000") };
                g.grant(&who, n, &s.user);
                let credits = g.balance(&who);
                drop(st);
                self.info(format!("{} granted {n} credits to {who}", s.user));
                json_res(200, &json!({"ok": true, "user": who, "credits": credits}))
            }
            _ => err(404, "not found"),
        }
    }
    async fn login(&self, b: &Value, c: &Ctx) -> Res {
        let (name, pass) = (cut(&text(b, "name"), 32), cut(&text(b, "password"), 200));
        let known = {
            let mut st = self.st();
            if st.logins.full(&c.addr) { return err(429, "too many failed logins: wait 5 minutes"); }
            st.users.get(&name).map(|u| (u.name.clone(), u.salt.clone(), u.hash.clone()))
        };
        // the same work is done for unknown names (no timing hint)
        let salt = known.as_ref().map_or("0000000000000000".to_string(), |k| k.1.clone());
        let hash = tokio::task::spawn_blocking(move || hash_password(&pass, &salt)).await.unwrap_or_default();
        match known.filter(|k| same_bytes(k.2.as_bytes(), hash.as_bytes())) {
            None => { self.st().logins.add(&c.addr); self.warn(format!("failed login for {:?} from {}", name, c.addr)); err(401, "wrong name or password") }
            Some((user, ..)) => { self.st().logins.clear(&c.addr); self.info(format!("{user} logged in from {}", c.addr)); self.logged_in(&user, c) }
        }
    }
    /// a new account: the ADMIN one on a fresh install, then the roles the ADMIN allows
    async fn register(&self, b: &Value, c: &Ctx) -> Res {
        let (name, pass) = (text(b, "name"), text(b, "password"));
        let role;
        {
            let mut st = self.st();
            let first = st.users.count() == 0;
            if first && c.public { return err(403, "make the first (ADMIN) account on the server PC or its network"); }
            if !first && !st.settings.open { return err(403, "sign-up is closed on this GodEye"); }
            role = if first { Role::ADMIN } else { match Role::parse(&text(b, "role")).filter(|r| st.settings.signup_roles.contains(r)) { Some(r) => r, None => return err(400, "pick one of the roles offered") } };
            if st.signups.full(&c.addr) { return err(429, "too many new accounts from here: try again in an hour"); }
            if st.users.count() >= 1000 { return err(403, "this GodEye is full"); }
            if let Err(e) = check_new(&name, &pass) { return err(400, &e); }
            if st.users.get(&name).is_some() { return err(400, "that name is taken"); }
        }
        let hash = tokio::task::spawn_blocking(move || new_hash(&pass)).await.unwrap_or_default();
        {
            let mut st = self.st();
            if role == Role::ADMIN && st.users.count() > 0 { return err(403, "someone else just made the first account"); }
            if let Err(e) = st.users.create(&name, role, hash) { return err(400, &e); }
            st.signups.add(&c.addr);
        }
        self.info(format!("new account {name} ({}) from {}", role.name(), c.addr));
        self.logged_in(&name, c)
    }

    pub(crate) async fn action(&self, s: &Session, mut r: Value) -> Res {
        let (action, value) = (text(&r, "action"), text(&r, "value"));
        let target = r.get("target").filter(|t| !t.is_null() && t.as_str() != Some("all")).and_then(|_| whole(&r, "target"));
        let (line, price, event, target_name);
        {
            let mut g = self.st();
            let st = &mut *g;
            if !allowed(s.role, &action) || (action == "event" && st.game.is_none()) { return err(403, &format!("{} cannot use {}", s.role.name(), if action.is_empty() { "that" } else { &action })); }
            if is_free(&action) {   // free driving: the picked camera, else the first; one driver per camera
                if whole(&r, "camera").map_or(true, |id| st.camera(id).is_none()) { r["camera"] = st.cameras.first().map_or(Value::Null, |c| c["id"].clone()); }
                let (cam, now) = (whole(&r, "camera"), now_ms());
                if let Some(d) = st.drives.values().find(|d| d.free && Some(d.target) == cam && !d.user.eq_ignore_ascii_case(&s.user) && d.until > now) { return err(409, &format!("{} is driving on that camera: {} s left", d.user, (d.until - now + 999) / 1000)); }
            }
            let view = View { playing: &|id| st.is_playing(id), camera: &|id| st.camera(id).is_some(), free_car: &|id| st.camera(id).filter(|c| State::has_gadgets(c)).map(|c| c["driver"].as_str().unwrap_or("").to_string()) };
            line = match to_command(&r, &view) { Ok(l) => l, Err(e) => return err(400, &e) };
            target_name = target.and_then(|t| st.players.get(&t)).and_then(|p| p["name"].as_str()).unwrap_or("").to_string();
            if action == "event" && value == "stop" {   // end the running event now: whoever started it, or ADMIN
                let Some(e) = st.game.as_mut().and_then(|g| g.event.as_mut()) else { return err(409, "no event is running") };
                if s.role != Role::ADMIN && !e.by.eq_ignore_ascii_case(&s.user) { let m = format!("only {} or an ADMIN can stop it", e.by); return err(403, &m); }
                e.ends_at = now_ms();   // the event timer runs its end commands within a second
                let (key, label) = (e.key.clone(), e.label.clone());
                st.record(&s.user, s.role.name(), &action, &format!("eventStop {key}"), true);
                drop(g);
                self.info(format!("event \"{label}\" stopped by {}", s.user));
                return json_res(200, &json!({"ok": true}));
            }
            let owner = s.id.is_empty();   // the host app: no cooldowns, credits or minigames for the PC's owner
            if let Err(w) = if owner { Ok(()) } else { st.limits.check(&s.user, &action) } { return json_res(429, &json!({"error": format!("cooling down: {w} s"), "waitS": w})); }
            if !self.admin.connected() { return err(503, "the game server is offline"); }
            event = if action == "event" {
                let Some(def) = event_def(&value) else { return err(400, "unknown event") };
                if let Some(e) = st.game.as_ref().and_then(|g| g.event.as_ref()) { let m = format!("\"{}\" is still running", e.label); return err(409, &m); }
                match event_lines(def, target.filter(|_| def.target), &target_name, &st.players.iter().filter(|(_, p)| playing(p)).map(|(id, _)| *id).collect::<Vec<_>>()) { Some(l) => Some((def, l)), None => return err(400, "pick a player who is in the world first") }
            } else { None };
            // the game: credits and daily limits, then a hacking minigame for some actions
            let mut cost = 0;
            if let Some(game) = st.game.as_mut().filter(|_| !owner) {
                let q = game.quote(&s.user, s.role, &action, &value);
                if let Some(e) = q.error { return err(402, &e); }
                cost = q.price;
                if let Some((kind, level)) = q.puzzle {
                    let Some(p) = r.get("puzzle").filter(|p| p.is_object()) else { return json_res(202, &json!({"puzzle": st.puzzles.make(&s.user, &line, &Rule { kind, level }), "price": cost})) };
                    let res = st.puzzles.solve(&s.user, &line, &text(p, "id"), &p["answer"]);
                    if res != "ok" {
                        let until = st.limits.block(&s.user, &action, 15);
                        drop(g);
                        self.info(format!("minigame failed by {} ({}) for \"{line}\": {res}", s.user, s.role.name()));
                        return json_res(403, &json!({"error": if res == "expired" { "ACCESS DENIED: too slow" } else { "ACCESS DENIED" }, "denied": true, "cooldownUntil": until}));
                    }
                }
            }
            price = cost;
        }
        let ok = match &event {
            Some((_, (start, _))) => { let mut ok = true; for l in start { ok &= self.admin.command(l).await; } ok }
            None => self.admin.command(&line).await,
        };
        let mut g = self.st();
        let st = &mut *g;
        let owner = s.id.is_empty();
        let until = if ok && !owner { st.limits.used(&s.user, s.role, &action) } else { 0 };
        if ok {
            if let Some(game) = st.game.as_mut() {
                if !owner { game.charge(&s.user, s.role, &action, &value, price); }
                if let (true, Some(t)) = (action == "wanted" && !owner, target) { let d = st.players.get(&t).and_then(|p| p["deaths"].as_i64()).unwrap_or(0); game.add_bounty(&s.user, t, d, price); }
                if let Some((def, (_, end))) = &event {
                    game.start_event(def, &s.user, target.filter(|_| def.target), &target_name, end);
                    let e = game.public_event();
                    st.broadcast(&json!({"t": "game", "event": e}));
                }
            }
        }
        if ok && matches!(action.as_str(), "drop" | "mark") { st.place(&action, &line, &s.user); }
        if let (true, Some((_, (start, _)))) = (ok, &event) { for l in start.iter().filter(|l| l.starts_with("drop ")) { st.place("drop", l, &s.user); } }
        if ok && action == "blackout" {   // "on" for a while comes back by itself
            st.undo.retain(|u| u.2 != "blackout off");
            if let Some(n) = whole(&r, "seconds").filter(|n| value == "on" && (10..=1800).contains(n)) { st.undo.push((now_ms() + n * 1000, "blackout".into(), "blackout off".into())); }
        }
        st.record(&s.user, s.role.name(), &action, &line, ok);
        let mut drive = None;
        if let (true, Some(kind)) = (ok, drive_kind(&action)) {   // the buyer drives it
            let free = is_free(&action);
            if let Some(t) = if free { whole(&r, "camera") } else { target } {
                let name = if free { st.camera(t).and_then(|c| c["name"].as_str()).unwrap_or("camera").to_string() } else { target_name.clone() };
                let d = Drive { user: s.user.clone(), action: action.clone(), kind, target: t, target_name: name, until: now_ms() + DRIVE_SECONDS * 1000, free };
                drive = Some(d.json());
                st.drives.insert(s.user.to_lowercase(), d);
            }
        }
        let credits = st.game.as_mut().filter(|_| !owner).map(|g| g.balance(&s.user));
        drop(g);
        (self.log)(if ok { "INFO" } else { "WARN" }, &format!("action by {} ({}): {line}{} -> {}", s.user, s.role.name(), if price > 0 { format!(" for {price} credits") } else { String::new() }, if ok { "ok" } else { "refused by the game server" }));
        if !ok { return err(409, "the game server refused it"); }
        json_res(200, &json!({"ok": true, "cooldownUntil": until, "credits": credits, "drive": drive}))
    }

    /// the camera client's power: godeye/camera/camera_client.py puts the camera's mods into this PC's GTA on start and takes them out on stop
    pub(crate) async fn camera_power(self: &Arc<Self>, s: &Session, op: &str) -> Res {
        let script = self.cfg.rel("../camera/camera_client.py");
        if op == "start" {   // said at once (2026-12-24: without the game it answered "starting" and waited half an hour)
            if !script.exists() { return err(409, "the camera client is not part of this copy of GodEye"); }
            let mut c = std::process::Command::new(&self.cfg.python);
            c.arg(&script).arg("installed").stdin(std::process::Stdio::null());
            match tokio::task::spawn_blocking(move || quiet(&mut c).output()).await {
                Ok(Ok(o)) if o.status.code() == Some(3) => return err(409, "GTA V is not installed on this PC"),
                Ok(Ok(o)) if o.status.code() == Some(4) => return err(409, "somebody is playing GTA V on this PC"),
                Ok(Ok(o)) if o.status.code() == Some(5) => return err(409, "ScriptHookV does not support this PC's GTA V version yet"),
                Ok(Ok(_)) => {}
                _ => return err(409, "the camera client needs Python on this PC"),
            }
        }
        if op == "start" || op == "stop" {
            let mut busy = self.camera_op.lock().unwrap();
            if busy.is_none() {
                let log = std::fs::OpenOptions::new().create(true).append(true).open(self.cfg.rel("../../build/camera-client.log")).ok();
                let mut c = std::process::Command::new(&self.cfg.python);
                c.arg("-u").arg(&script).arg(op).stdin(std::process::Stdio::null());
                if let Some((a, b)) = log.and_then(|l| l.try_clone().ok().map(|x| (l, x))) { c.stdout(a).stderr(b); }
                match quiet(&mut c).spawn() {
                    Ok(mut p) => {
                        *busy = Some(op.to_string());
                        let me = self.clone();
                        std::thread::spawn(move || { let _ = p.wait(); *me.camera_op.lock().unwrap() = None; });
                        self.info(format!("{}: camera client {op}", s.user));
                    }
                    Err(e) => self.warn(format!("camera client {op}: {e}")),
                }
            }
        }
        let python = self.cfg.python.clone();
        let running = tokio::task::spawn_blocking(move || {
            let open = |exe: &str| quiet(std::process::Command::new("tasklist").args(["/FI", &format!("IMAGENAME eq {exe}"), "/FO", "CSV", "/NH"])).output().map_or(false, |o| String::from_utf8_lossy(&o.stdout).to_lowercase().contains(&exe.to_lowercase()));
            // Enhanced is also the user's own GTA: the script knows whether the one that is open is the camera
            open("GTA5.exe") || open("GTA5_Enhanced.exe") && quiet(std::process::Command::new(&python).arg(&script).arg("status").stdin(std::process::Stdio::null())).output().map_or(false, |o| o.stdout.starts_with(b"running"))
        }).await.unwrap_or(false);
        let busy = self.camera_op.lock().unwrap().clone();
        json_res(200, &json!({"running": running, "busy": busy.is_some(), "op": busy.unwrap_or_default()}))
    }

    pub(crate) async fn panel_user(&self, s: &Session, b: &Value) -> Res {
        let (op, name, role) = (text(b, "op"), text(b, "name"), Role::parse(&text(b, "role")));
        let ok = |m: String| { self.info(m); json_res(200, &json!({"ok": true})) };
        let hash = |p: String| async move { tokio::task::spawn_blocking(move || new_hash(&p)).await.unwrap_or_default() };
        if op == "create" {
            let Some(role) = role else { return err(400, "unknown role") };
            let p = text(b, "password");
            if let Err(e) = check_new(&name, &p) { return err(400, &e); }
            let h = hash(p).await;
            if let Err(e) = self.st().users.create(&name, role, h) { return err(400, &e); }
            return ok(format!("{} made the account {name} ({})", s.user, role.name()));
        }
        let (name, last_admin) = {
            let st = self.st();
            let Some(u) = st.users.get(&name) else { return err(404, "no such user") };
            (u.name.clone(), u.role == Role::ADMIN && st.users.admins() <= 1)
        };
        match op.as_str() {
            "role" => {
                let Some(role) = role else { return err(400, "unknown role") };
                if last_admin && role != Role::ADMIN { return err(409, "that is the last ADMIN"); }
                { let mut st = self.st(); st.users.set_role(&name, role); st.sessions.update_user(&name, Some(role)); }
                ok(format!("{} set {name}'s role to {}", s.user, role.name()))
            }
            "password" => {
                let p = text(b, "password");
                if !password_ok(&p) { return err(400, "passwords are 8-200 characters"); }
                let h = hash(p).await;
                { let mut st = self.st(); st.users.set_password(&name, h); if !name.eq_ignore_ascii_case(&s.user) { st.sessions.update_user(&name, None); } }   // logged out everywhere
                ok(format!("{} set a new password for {name}", s.user))
            }
            "delete" => {
                if last_admin { return err(409, "that is the last ADMIN"); }
                { let mut st = self.st(); st.users.remove(&name); st.sessions.update_user(&name, None); }
                ok(format!("{} deleted the account {name}", s.user))
            }
            _ => err(400, "unknown operation"),
        }
    }

    /// a file of the page or the map: 304 when the browser has it, the exporter's Brotli copy or gzip when that helps
    async fn file(&self, p: PathBuf, h: &HeaderMap, c: &Ctx, ctype: &str, cache: &str, squeeze: bool) -> Res {
        let Some((size, t)) = tag(&p) else { return plain(404, "not found\n") };
        let finish = |r: Res| with(with(with(r, CACHE_CONTROL, cache), ETAG, &t), VARY, "Accept-Encoding");
        if head(h, IF_NONE_MATCH).split(',').any(|x| x.trim().trim_start_matches("W/") == t) { return finish(respond(304, ctype, full(Bytes::new()))); }
        let ae = head(h, ACCEPT_ENCODING);
        if squeeze && ae.split(',').any(|e| e.trim().starts_with("br")) {
            let mut b = p.clone().into_os_string(); b.push(".br");
            let b = PathBuf::from(b);
            if let Some((n, _)) = tag(&b) { if let Ok(x) = self.files.plain(&b, n).await { return finish(with(respond(200, ctype, x), CONTENT_ENCODING, "br")); } }
        }
        // nothing for this PC's own window, where compressing only costs time
        let r = if squeeze && !c.local && ae.contains("gzip") { self.files.gzip(&p, &t).await.map(|b| with(respond(200, ctype, b), CONTENT_ENCODING, "gzip")) }
            else { self.files.plain(&p, size).await.map(|b| with(respond(200, ctype, b), CONTENT_LENGTH, &size.to_string())) };
        r.map(finish).unwrap_or_else(|_| plain(500, "unreadable file\n"))
    }

    async fn get(self: &Arc<Self>, path: &str, query: &str, h: &HeaderMap, c: &Ctx) -> Res {
        let front = |f: &str| self.cfg.rel(&self.cfg.front_dir).join(f);
        const JS: &str = "text/javascript; charset=utf-8";
        let page = match path {
            "/" | "/index.html" => Some(("index.html", "text/html; charset=utf-8")),
            "/app.js" | "/control.js" | "/map3d.js" | "/video.js" | "/game.js" | "/zorua.js" | "/panel.js" | "/places.js" | "/vendor/three/three.module.min.js" => Some((&path[1..], JS)),
            "/style.css" => Some(("style.css", "text/css; charset=utf-8")),
            _ => None,
        };
        if let Some((f, t)) = page { return self.file(front(f), h, c, t, "no-cache", true).await; }
        static RX: OnceLock<[Regex; 4]> = OnceLock::new();
        let [zorua, map3d, models, sat] = RX.get_or_init(|| [   // only the names the tools write: no path from a request reaches the disk
            r"^/zorua/([A-Za-z]{1,12}(?:-[A-Za-z]{1,12})?\.png|manifest\.json|CREDITS\.md)$",
            r"^/data/map3d/(index\.json|t_-?\d{1,3}_-?\d{1,3}\.(?:far|near|tree)\.bin|t_-?\d{1,3}_-?\d{1,3}\.(?:far|near|big|huge)\.tex|tex/[0-9a-f]{8}\.bc1|hd/(?:index\.json|c_-?\d{1,3}_-?\d{1,3}\.bin|tex/[0-9a-f]{8}\.bc1))$",
            r"^/data/models/((?:veh|ped)/(?:index\.json|[0-9a-f]{8,40}\.(?:bin|tex)|p?[mf]_\d{1,2}_\d{1,4}\.(?:bin|tex))|colors\.json)$",
            r"^/data/sat/(index\.json|[0-9]/-?\d{1,4}_-?\d{1,4}\.webp)$",
        ].map(|r| Regex::new(r).unwrap()));
        let kind = |f: &str| if f.ends_with(".json") { "application/json" } else if f.ends_with(".webp") { "image/webp" } else if f.ends_with(".png") { "image/png" } else if f.ends_with(".md") { "text/plain; charset=utf-8" } else { "application/octet-stream" };
        if let Some(m) = zorua.captures(path) { return self.file(front("zorua").join(&m[1]), h, c, kind(&m[1]), "max-age=86400", false).await; }
        if path.starts_with("/data/") && path != "/data/map.json" {
            let (dir, m) = if let Some(m) = map3d.captures(path) { (&self.cfg.map3d_dir, m) } else if let Some(m) = models.captures(path) { (&self.cfg.models_dir, m) } else if let Some(m) = sat.captures(path) { (&self.cfg.sat_dir, m) } else { return plain(404, "not found\n") };
            if c.public && !self.st().settings.public_map3d_open && self.session(c).is_none() { return err(401, "log in to see the 3D map"); }
            let f = &m[1];
            // files carry the export's stamp (?v=): they never change, so browsers and Cloudflare may keep them for good
            let cache = if f.ends_with(".json") { "no-cache" } else if query.split('&').any(|q| q.starts_with("v=")) { "public, max-age=31536000, immutable" } else { "max-age=3600" };
            return self.file(self.cfg.rel(dir).join(f), h, c, kind(f), cache, !f.ends_with(".webp")).await;
        }
        match path {
            "/data/map.json" => {
                let Some((raw, gz, t)) = &self.map else { return json_res(404, &json!({})) };
                let fin = |r: Res| with(with(with(r, CACHE_CONTROL, "no-cache"), ETAG, t), VARY, "Accept-Encoding");
                if head(h, IF_NONE_MATCH) == t { return fin(respond(304, "application/json", full(Bytes::new()))); }
                if head(h, ACCEPT_ENCODING).contains("gzip") { fin(with(respond(200, "application/json", full(gz.clone())), CONTENT_ENCODING, "gzip")) } else { fin(respond(200, "application/json", full(raw.clone()))) }
            }
            "/api/video" => json_res(200, &self.video.streams()),
            "/api/me" => { let s = self.session(c); json_res(200, &self.me(s.as_ref(), c.public)) }
            "/api/zones" => respond(200, "application/json", full(self.zone_labels.clone())),
            "/api/state" => { let v = self.st().full(self.admin.connected()); json_res(200, &v) }
            "/api/info" => json_res(200, &self.public_info()),
            "/api/health" => { let n = self.st().browsers.len(); json_res(200, &json!({"ok": true, "server": self.admin.connected(), "browsers": n})) }
            "/api/game" => {   // this user's credits, prices, limits; the event; the leaderboard
                let Some(s) = self.session(c) else { return err(401, "log in first") };
                let mut g = self.st();
                let st = &mut *g;
                let Some(game) = st.game.as_mut() else { return json_res(200, &json!({"enabled": false})) };
                game.touch(&s.user);
                let can: Vec<&str> = ACTIONS.iter().map(|a| a.key).filter(|a| allowed(s.role, a)).collect();
                let mut o = Map::from_iter([("enabled".to_string(), json!(true))]);
                o.extend(game.status(&s.user, s.role, &can));
                o.insert("event".into(), game.public_event());
                o.insert("board".into(), game.board(|k| st.users.role_of(k)));
                json_res(200, &Value::Object(o))
            }
            "/api/history" => {   // the page's rewind: [ms ago, players]
                if self.session(c).is_none() { return err(401, "log in first"); }
                let (g, now) = (self.st(), now_ms());
                json_res(200, &json!(g.history.iter().map(|(t, p)| json!([now - t, p])).collect::<Vec<_>>()))
            }
            "/api/audit" => {
                if self.session(c).is_none() { return err(401, "log in first"); }
                let v: Vec<Value> = self.st().audit.iter().rev().take(50).cloned().collect();
                json_res(200, &json!(v))
            }
            "/api/panel" | "/api/panel/logs" => {
                match self.session(c) { None => return err(401, "ADMIN only"), Some(s) if s.role != Role::ADMIN => return err(403, "ADMIN only"), _ => {} }
                if path == "/api/panel/logs" {
                    let f = self.cfg.rel(if query.split('&').any(|q| q == "which=server") { &self.cfg.server_log_file } else { &self.cfg.log_file });
                    return json_res(200, &json!({"file": f.to_string_lossy(), "lines": panel::tail(&f, 250)}));
                }
                let me = self.clone();
                let net = self.internet_data().await;
                tokio::task::spawn_blocking(move || me.panel_data()).await.map(|mut v| { v["internet"] = net; json_res(200, &v) }).unwrap_or_else(|_| err(500, "the panel failed"))
            }
            _ => plain(404, "not found\n"),
        }
    }
    pub(crate) fn panel_data(&self) -> Value {
        let rel = |p: &str| self.cfg.rel(p);
        let real = |p: PathBuf| { let r = std::fs::canonicalize(&p).unwrap_or(p); PathBuf::from(r.to_string_lossy().trim_start_matches(r"\\?\").to_string()) };
        let (system, rss) = self.panel.system(&[&self.cfg.log_file, &self.cfg.users_file, &self.cfg.map3d_dir].map(|p| real(rel(p))));
        let built = std::fs::read_to_string(rel(&self.cfg.map3d_dir).join("index.json")).ok().and_then(|t| serde_json::from_str::<Value>(&t).ok()).map(|v| v["built"].clone()).filter(Value::is_string).unwrap_or(json!(""));
        let last = self.last_public.load(Relaxed);
        let mut g = self.st();
        let st = &mut *g;
        json!({
            "system": system,
            "server": {"online": self.admin.connected(), "info": st.server, "world": st.world, "players": st.players.len(), "playing": st.players.values().filter(|p| playing(p)).count(), "names": st.players.values().map(|p| p["name"].clone()).collect::<Vec<_>>()},
            "godeye": {"uptime": self.started.elapsed().as_secs(), "engine": concat!("Rust ", env!("CARGO_PKG_VERSION")), "rss": rss, "browsers": st.browsers.len(), "lastPublic": if last > 0 { json!((now_ms() - last) / 1000) } else { Value::Null },
                "map2d": self.map.is_some(), "map3d": built, "video": self.video.streams(), "cameras": st.cameras.len()},
            "settings": st.settings.json(),
            "users": st.users.public_list(),
            "game": st.game.as_ref().map(|g| json!({"board": g.board(|k| st.users.role_of(k)), "event": g.public_event(), "recent": g.recent(30)})),
            "audit": st.audit.iter().rev().take(30).collect::<Vec<_>>(),
        })
    }

    /// what a launcher shows about this server before anybody comes in (link/: the invite's holders; the LAN: /api/info)
    pub fn public_info(&self) -> Value {
        let st = self.st();
        json!({"v": 1, "name": st.server["name"], "protocol": st.server["protocol"], "online": self.admin.connected(), "max": st.server["max"],
            "hour": st.world["hour"], "minute": st.world["minute"], "weather": st.world["weather"], "motd": st.settings.motd, "godeye": true,
            "players": st.players.values().map(|p| json!({"name": p["name"], "rank": p["rank"], "zone": p["zone"], "playing": playing(p)})).collect::<Vec<_>>()})
    }

    // ---- the live connection
    fn websocket(self: &Arc<Self>, mut req: Request<Incoming>, c: &Ctx) -> Res {
        let h = req.headers();
        let (key, origin) = (head(h, SEC_WEBSOCKET_KEY).to_string(), head(h, ORIGIN));
        if key.is_empty() || !head(h, UPGRADE).eq_ignore_ascii_case("websocket") { return plain(400, "a WebSocket\n"); }
        // only our own page: another site open in the same browser must not be able to read the telemetry
        if !origin.is_empty() && !same_origin(origin, &c.host) { return plain(403, "cross-site request refused\n"); }
        if self.st().browsers.len() >= 32 { return plain(503, "too many browsers\n"); }
        let accept = base64::engine::general_purpose::STANDARD.encode(Sha1::digest(format!("{key}258EAFA5-E914-47DA-95CA-C5AB0DC85B11")));
        let (me, addr) = (self.clone(), c.addr.clone());
        let up = hyper::upgrade::on(&mut req);
        tokio::spawn(async move {
            let Ok(io) = up.await else { return };
            let limits = WebSocketConfig { max_message_size: Some(64 * 1024), max_frame_size: Some(64 * 1024), ..Default::default() };
            let (mut out, mut inn) = WebSocketStream::from_raw_socket(TokioIo::new(io), WsRole::Server, Some(limits)).await.split();
            let (tx, mut rx) = mpsc::channel::<Message>(300);
            let (id, open) = {   // the full state and every change after it, nothing in between lost
                let mut st = me.st();
                let f = st.full(me.admin.connected()).to_string();
                let _ = tx.try_send(Message::Text(f));
                st.next_browser += 1;
                let id = st.next_browser;
                st.browsers.insert(id, tx.clone());
                (id, st.browsers.len())
            };
            drop(tx);
            me.info(format!("browser {addr} connected ({open} open)"));
            let writer = async {
                while let Some(m) = rx.recv().await {
                    if out.feed(m).await.is_err() { break; }
                    while let Ok(m) = rx.try_recv() { if out.feed(m).await.is_err() { return; } }
                    if !matches!(tokio::time::timeout(Duration::from_secs(20), out.flush()).await, Ok(Ok(()))) { break; }
                }
                let _ = tokio::time::timeout(Duration::from_secs(1), out.close()).await;
            };
            let reader = async {
                let (mut window, mut steers) = (0i64, 0);
                while let Some(Ok(m)) = inn.next().await {
                    let Message::Text(t) = m else { if m.is_close() { break; } continue };
                    let Ok(m) = serde_json::from_str::<Value>(&t) else { continue };
                    let mut st = me.st();
                    let mut answer = None;
                    if m["t"] == "full" { answer = Some(st.full(me.admin.connected()).to_string()); }
                    else if m["t"] == "steer" {   // a driven hack's stick: only its buyer, only while it lasts, at most 25 a second
                        let now = now_ms();
                        if now - window >= 1000 { window = now; steers = 0; }
                        steers += 1;
                        if steers > 25 { continue; }
                        let user = m["csrf"].as_str().and_then(|c| st.sessions.by_csrf(c)).map(|s| s.user.clone());
                        match user.and_then(|u| st.drive_of(&u)) { None => answer = Some(json!({"t": "drive", "drive": null}).to_string()), Some(d) => if let Some(l) = steer_line(&d, &m) { me.admin.send(&l); } }
                    }
                    if let (Some(a), Some(tx)) = (answer, st.browsers.get(&id)) { let _ = tx.try_send(Message::Text(a)); }
                }
            };
            tokio::select! { _ = writer => {}, _ = reader => {} }
            let left = { let mut st = me.st(); st.browsers.remove(&id); st.browsers.len() };
            me.info(format!("browser {addr} left ({left} open)"));
        });
        Response::builder().status(StatusCode::SWITCHING_PROTOCOLS).header(UPGRADE, "websocket").header(CONNECTION, "Upgrade").header(SEC_WEBSOCKET_ACCEPT, accept).body(full(Bytes::new())).expect("a response")
    }

    async fn handle(self: Arc<Self>, req: Request<Incoming>, from: Origin) -> Res {
        if matches!(&from, Origin::Net(ip) if !self.nets.allows(*ip)) { return plain(403, "LAN only\n"); }
        let c = self.ctx(req.headers(), &from);
        // a friend opens 127.0.0.1 on its own PC: another name there would be a web page reaching for it (DNS rebinding)
        if matches!(from, Origin::Friend(_)) && !matches!(c.host.split(':').next(), Some("127.0.0.1" | "localhost")) { return plain(403, "open it as http://127.0.0.1\n"); }
        if c.secure { self.last_public.store(now_ms(), Relaxed); }
        let (path, query) = (req.uri().path().to_string(), req.uri().query().unwrap_or("").to_string());
        if path == "/ws" { return self.websocket(req, &c); }
        let method = req.method().clone();
        let is_video = path.starts_with("/video/");
        if is_video && method != Method::GET && !same_origin(head(req.headers(), ORIGIN), &c.host) { return plain(403, "cross-site request refused\n"); }
        if is_video || (method == Method::POST && path.starts_with("/api/")) {
            let (parts, body) = req.into_parts();
            let Ok(Ok(b)) = tokio::time::timeout(Duration::from_secs(20), Limited::new(body, if is_video { 64 * 1024 } else { 4096 }).collect()).await else { return plain(413, "too much\n") };
            let b = b.to_bytes();
            if !is_video { return self.post(&path, &parts.headers, &c, b).await; }
            return match self.video.relay(method, &path, req_query(&query), parts.headers.get(CONTENT_TYPE).cloned(), b).await {
                None => plain(404, "not found\n"),
                Some(r) => {
                    let (h, b) = r.into_parts();
                    let mut o = respond(h.status.as_u16(), "text/plain", b.map_err(|e| match e {}).boxed());
                    for (k, v) in &h.headers { o.headers_mut().insert(k.clone(), v.clone()); }
                    o
                }
            };
        }
        if method != Method::GET && method != Method::HEAD { return plain(405, "method not allowed\n"); }
        self.get(&path, &query, req.headers(), &c).await
    }

    /// serves until the process ends; Err when the port is taken
    pub async fn run(self: Arc<Self>) -> Result<(), String> {
        let at = format!("{}:{}", self.cfg.http.bind, self.cfg.http.port);
        let listener = tokio::net::TcpListener::bind(&at).await.map_err(|e| format!("http {at}: {e}"))?;
        self.info(format!("GodEye on http://{at} (LAN only), game server admin API {}:{}", self.cfg.admin.host, self.cfg.admin.port));
        self.start();
        self.web(listener).await
    }
    /// everything but the web page: the game server's telemetry, the video, the game's clock, the friends' link
    pub fn start(self: &Arc<Self>) { let on = self.st().settings.internet; self.start_with(on) }
    /// `friends`: false when another GodEye on this PC already keeps the link
    pub fn start_with(self: &Arc<Self>, friends: bool) {
        let me = self.clone();
        tokio::spawn(self.admin.clone().run(self.cfg.admin.host.clone(), self.cfg.admin.port, self.cfg.rel(&self.cfg.admin.secret_file), move |n| me.note(n)));
        tokio::spawn(self.video.clone().start());
        if friends { let me = self.clone(); tokio::spawn(async move { if let Err(e) = me.internet(true).await { me.warn(e); } }); }
        let me = self.clone();
        tokio::spawn(async move { let mut t = tokio::time::interval(Duration::from_secs(60)); t.tick().await; loop { t.tick().await; let mut g = me.st(); let any = g.players.values().any(playing); if let Some(x) = g.game.as_mut() { x.income(any); } } });
        let me = self.clone();
        tokio::spawn(async move { let mut t = tokio::time::interval(Duration::from_secs(1)); loop { t.tick().await; me.end_event().await; me.tick_undo().await; } });
    }
    /// the page, for this PC and its network
    pub async fn web(self: Arc<Self>, listener: tokio::net::TcpListener) -> Result<(), String> {
        loop {
            let (io, peer): (_, SocketAddr) = match listener.accept().await { Ok(x) => x, Err(_) => { tokio::time::sleep(Duration::from_millis(50)).await; continue } };
            let _ = io.set_nodelay(true);
            let me = self.clone();
            tokio::spawn(async move {
                let svc = service_fn(move |r| { let me = me.clone(); async move { Ok::<_, std::convert::Infallible>(me.handle(r, Origin::Net(peer.ip())).await) } });
                let _ = hyper::server::conn::http1::Builder::new().timer(TokioTimer::new()).header_read_timeout(Duration::from_secs(60)).serve_connection(TokioIo::new(io), svc).with_upgrades().await;
            });
        }
    }
    /// a friend's browser on GodEye
    fn friend_page(self: Arc<Self>, io: gta_link::host::Web, who: gta_link::host::Who) {
        tokio::spawn(async move {
            let svc = service_fn(move |r| { let (me, who) = (self.clone(), who.clone()); async move { Ok::<_, std::convert::Infallible>(me.handle(r, Origin::Friend(who)).await) } });
            let _ = hyper::server::conn::http1::Builder::new().timer(TokioTimer::new()).header_read_timeout(Duration::from_secs(60)).serve_connection(TokioIo::new(io), svc).with_upgrades().await;
        });
    }
    /// friends over the internet: on makes (or finds again) this PC's invite code, off sends everybody out
    pub(crate) async fn internet(self: &Arc<Self>, on: bool) -> Result<(), String> {
        let mut l = self.link.lock().await;
        if !on { if let Some(h) = l.take() { h.stop().await; self.info("friends over the internet: off".into()); } return Ok(()); }
        if l.is_some() { return Ok(()); }
        let game = self.cfg.game_server.parse().map_err(|e| format!("gameServer {}: {e}", self.cfg.game_server))?;
        let (me, me2, me3) = (Arc::downgrade(self), Arc::downgrade(self), Arc::downgrade(self));
        let info: gta_link::host::InfoHandler = Arc::new(move |_| me3.upgrade().map_or("{}".into(), |m| m.public_info().to_string()));
        let web: gta_link::host::WebHandler = Arc::new(move |io, who| if let Some(me) = me.upgrade() { me.friend_page(io, who) });
        let h = gta_link::host::Host::start(self.cfg.rel(&self.cfg.internet_dir), game, web, info, Arc::new(move |t| if let Some(me) = me2.upgrade() { me.info(t.to_string()) })).await?;
        self.info(format!("friends over the internet: on, to the game server {game}"));
        #[cfg(windows)]
        {   // the PC does not fall asleep under the friends (its screen may; closing a laptop's lid still can)
            let me = Arc::downgrade(self);
            tokio::spawn(async move {
                let mut t = tokio::time::interval(Duration::from_secs(30));
                loop {
                    t.tick().await;
                    let Some(me) = me.upgrade() else { return };
                    if me.link.lock().await.is_none() { return; }
                    unsafe { windows::Win32::System::Power::SetThreadExecutionState(windows::Win32::System::Power::ES_SYSTEM_REQUIRED); }
                }
            });
        }
        *l = Some(h);
        Ok(())
    }
    pub(crate) async fn internet_data(&self) -> Value {
        let on = self.st().settings.internet;
        let l = self.link.lock().await;
        let Some(h) = l.as_ref() else { return json!({"on": on, "ready": false}) };
        json!({"on": true, "ready": h.online(Duration::ZERO).await, "code": h.code(), "bans": h.bans().into_iter().map(|(id, name)| json!({"id": id, "name": name})).collect::<Vec<_>>(),
            "friends": h.peers().iter().map(|p| json!({"id": p.id, "name": p.name, "rtt": p.rtt, "direct": p.direct, "seconds": p.seconds, "up": p.up, "down": p.down})).collect::<Vec<_>>()})
    }
    pub(crate) async fn internet_post(self: &Arc<Self>, s: &Session, b: &Value) -> Res {
        let (op, id) = (text(b, "op"), text(b, "id"));
        match op.as_str() {
            "on" | "off" => {
                let on = op == "on";
                if let Err(e) = self.internet(on).await { self.warn(e.clone()); return err(500, &e); }
                self.st().settings.update(&json!({"internet": on}));
            }
            "renew" | "kick" | "ban" | "unban" => {
                let l = self.link.lock().await;
                let Some(h) = l.as_ref() else { return err(409, "turn it on first") };
                match op.as_str() { "renew" => { h.renew(); } "unban" => h.unban(&id), _ => if !h.kick(&id, op == "ban") { return err(404, "that friend is not connected") } }
            }
            _ => return err(400, "op: on, off, renew, kick, ban or unban"),
        }
        self.info(format!("{}: friends over the internet: {op}", s.user));   // (the code itself is never logged)
        json_res(200, &self.internet_data().await)
    }
    /// every second: where everyone is, and what ends by itself
    async fn tick_undo(&self) {
        let due: Vec<_> = { let mut s = self.st(); if now_ms() / 1000 % 2 == 0 { s.remember(); } let now = now_ms(); s.undo.iter().filter(|u| u.0 <= now).cloned().collect() };
        for (at, action, line) in due {
            if !self.admin.command(&line).await { continue; }   // offline: tried again next second
            let mut s = self.st();
            s.undo.retain(|u| u.0 != at || u.2 != line);
            s.record("GodEye", "", &action, &line, true);
        }
    }
    /// a finished event is undone
    async fn end_event(&self) {
        let ev = { let g = self.st(); g.game.as_ref().and_then(|x| x.event.clone()) };
        let Some(ev) = ev.filter(|e| now_ms() >= e.ends_at) else { return };
        if !self.admin.connected() || self.ending.swap(true, Relaxed) { return; }
        for l in &ev.end { self.admin.command(l).await; }
        let mut st = self.st();
        if let Some(g) = st.game.as_mut() { g.end_event(); }
        st.record("GodEye", "", "event", &format!("eventEnd {}", ev.key), true);
        st.broadcast(&json!({"t": "game", "event": null}));
        drop(st);
        self.ending.store(false, Relaxed);
        self.info(format!("event \"{}\" ended", ev.label));
    }
}
fn req_query(q: &str) -> Option<&str> { (!q.is_empty()).then_some(q) }

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn origins() {
        assert!(same_origin("http://192.168.1.5:9999", "192.168.1.5:9999") && same_origin("https://god.example", "god.example") && same_origin("https://god.example", "god.example:443"));
        assert!(!same_origin("http://evil.example", "192.168.1.5:9999") && !same_origin("", "x") && !same_origin("null", "null") && !same_origin("http://", ""));
    }
    #[test]
    fn looks_carry_no_names() {
        let l = look_of(&json!({"model": "mp_f_freemode_01", "name": "Secret", "id": "x", "headBlend": {"shapeMother": 3, "other": 1}, "components": [[1, 2]]})).unwrap();
        assert_eq!(l, json!({"female": true, "blend": {"shapeMother": 3}, "hair": {}, "components": [[1, 2]], "props": []}));
        assert!(look_of(&json!(5)).is_none());
    }
}
