//! The host's engine, away from the picture: the game server's process, GodEye in this same process, backups, and what the
//! pages show (Live), renewed every second.
use crate::setup::{lay_out, Conf, Paths, Rules};
use glo_ui::{t, Kind};
use godeye::server::App as GodEye;
use serde_json::{json, Value};
use std::{future::Future, path::PathBuf, process::{Child, Command, Stdio}, sync::{atomic::{AtomicBool, Ordering::Relaxed}, Arc, Mutex}, time::{Duration, Instant, SystemTime}};

#[derive(Clone, Copy, PartialEq, Debug, Default)]
pub enum Power { #[default] Off, Starting, On, Stopping }
#[derive(Clone, Default)]
pub struct Live { pub power: Power, pub since: Option<Instant>, pub state: Arc<Value>, pub net: Arc<Value>, pub accounts: Arc<Value>, pub panel: Arc<Value>, pub audit: Arc<Vec<Value>>, pub log: Arc<Vec<String>>, pub web: bool, pub other: bool, pub old: bool, pub lan: String, pub backups: Arc<Vec<(PathBuf, u64, i64)>> }
#[derive(Clone)]
pub struct Core { rt: Arc<tokio::runtime::Runtime>, pub app: Arc<GodEye>, pub live: Arc<Mutex<Live>>, pub toasts: Arc<Mutex<Vec<(Kind, String, &'static str)>>>, pub paths: Paths, child: Arc<Mutex<Option<Child>>>, asked: Arc<Mutex<(Power, Instant)>>, pub log_of: Arc<AtomicBool>, poke: Arc<tokio::sync::Notify> }

impl Core {
    pub fn new(root: PathBuf, conf: &Conf) -> Result<Core, String> {
        let paths = conf.paths(&root);
        lay_out(&paths)?;
        let cfg = godeye::config::Config::load(&paths.godeye)?;
        let log = godeye::log_to(cfg.rel(&cfg.log_file));
        let rt = Arc::new(tokio::runtime::Builder::new_multi_thread().worker_threads(4).enable_all().build().map_err(|e| e.to_string())?);
        let app = rt.block_on(GodEye::new(cfg, log));
        let c = Core { rt, app, live: Default::default(), toasts: Default::default(), paths, child: Default::default(), asked: Arc::new(Mutex::new((Power::Off, Instant::now()))), log_of: Arc::new(AtomicBool::new(true)), poke: Default::default() };
        let me = c.clone();
        let tunnel = (conf.tunnel_exe.clone(), conf.tunnel_token_file.clone());
        c.rt.spawn(async move { me.run(tunnel).await });
        Ok(c)
    }
    async fn run(self, tunnel: (String, String)) {
        // the page: this app's, unless a GodEye.exe is open on this PC (then it keeps the page and the friends' link)
        let port = self.app.web_port();
        let l = tokio::net::TcpListener::bind(self.app.web_at()).await;
        let mine = l.is_ok();
        self.app.start_with(mine && self.app.owner_wants_friends());
        { let mut g = self.live.lock().unwrap(); g.web = mine; g.other = !mine; g.lan = lan_address().map(|a| format!("{a}:{port}")).unwrap_or_default(); }
        let app = self.app.clone();
        match l { Ok(l) => { tokio::spawn(async move { let _ = app.web(l).await; }); } Err(_) => {} }
        if mine && !tunnel.0.is_empty() {   // the public address while this app is open; it ends with it
            let token = std::fs::read_to_string(&tunnel.1).unwrap_or_default().lines().next().unwrap_or("").trim().to_string();
            let mut c = Command::new(&tunnel.0);
            c.args(["tunnel", "--no-autoupdate", "run"]).env("TUNNEL_TOKEN", &token).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null());
            #[cfg(windows)]
            { use std::os::windows::process::CommandExt; c.creation_flags(0x0800_0000); }
            match c.spawn() { Ok(p) if !token.is_empty() => godeye::jobs::tie(p.id()), Ok(mut p) => { let _ = p.kill(); self.say(Kind::Danger, "tunnel_token_file (host.json)"); } Err(e) => self.say(Kind::Danger, format!("cloudflared: {e}")) }
        }
        self.watch();
        let (mut n, mut seen) = (0u32, u64::MAX);
        loop {
            let up = self.app.admin.connected();
            let alive = self.child.lock().unwrap().as_mut().map_or(false, |c| matches!(c.try_wait(), Ok(None)));
            let (want, at) = *self.asked.lock().unwrap();
            let power = match want {
                Power::Stopping if (up || alive) && at.elapsed() < Duration::from_secs(12) => Power::Stopping,
                Power::Starting if !up && at.elapsed() < Duration::from_secs(20) => Power::Starting,
                _ => if up { Power::On } else { Power::Off },
            };
            if power == Power::Off && want == Power::Starting { *self.asked.lock().unwrap() = (Power::Off, Instant::now()); self.say(Kind::Danger, t("The server did not start: see the Console.", "El servidor no arrancó: mira la Consola.")); }
            if want == Power::Stopping && !up && !alive { *self.asked.lock().unwrap() = (Power::Off, Instant::now()); }
            let ch = self.app.changes();
            let state = (ch != seen || n % 20 == 0).then(|| { seen = ch; Arc::new(self.app.state_now()) });
            {
                let mut g = self.live.lock().unwrap();
                if power == Power::On && g.power != Power::On { g.since = Some(Instant::now()); }
                if power == Power::Off { g.since = None; }
                g.power = power;
                if let Some(s) = state { g.state = s; }
            }
            n = n.wrapping_add(1);
            tokio::time::sleep(Duration::from_millis(100)).await;
        }
    }
    /// what is slower to ask for, each at its own pace; an action wakes them all
    fn watch(&self) {
        let wait = |me: Core, s: u64| async move { tokio::select! { _ = tokio::time::sleep(Duration::from_secs(s)) => {}, _ = me.poke.notified() => {} } };
        let me = self.clone();
        tokio::spawn(async move { loop {
            let (net, log, audit) = (me.app.owner_internet().await, me.app.tail(me.log_of.load(Relaxed), 400), me.app.audit_now(40));
            { let mut g = me.live.lock().unwrap(); g.net = Arc::new(net); g.log = Arc::new(log); g.audit = Arc::new(audit); }
            wait(me.clone(), 1).await;
        } });
        let me = self.clone();
        tokio::spawn(async move { loop { me.accounts().await; wait(me.clone(), if me.live.lock().unwrap().accounts.is_null() { 1 } else { 3 }).await; } });
        let me = self.clone();
        tokio::spawn(async move { loop {
            let (p, b) = (me.app.owner_panel().await, me.list_backups());
            { let mut g = me.live.lock().unwrap(); g.panel = Arc::new(p); g.backups = Arc::new(b); }
            wait(me.clone(), 5).await;
        } });
    }
    pub async fn accounts(&self) {
        if !self.app.admin.connected() { return; }
        let r = tokio::time::timeout(Duration::from_secs(3), self.app.admin.ask(json!({"t": "accounts"}))).await;
        let mut g = self.live.lock().unwrap();
        g.old = r.is_err();   // it answers, but not this: a server from before this app
        if let Ok(Some(v)) = r { g.accounts = Arc::new(v); }
    }
    pub fn say(&self, k: Kind, m: impl Into<String>) { self.say_with(k, m, match k { Kind::Danger => "error", Kind::Primary => "ok", _ => "Normal" }); }
    /// with the Zorua that says it (zorua.rs)
    pub fn say_with(&self, k: Kind, m: impl Into<String>, face: &'static str) { self.toasts.lock().unwrap().push((k, m.into(), face)); }
    pub fn go(&self, f: impl Future<Output = ()> + Send + 'static) { let poke = self.poke.clone(); self.rt.spawn(async move { f.await; poke.notify_waiters(); }); }
    /// what the page's ADMIN can do; `done` is said when it worked
    pub fn act(&self, what: &'static str, b: Value, done: impl Into<String>) {
        let (me, done) = (self.clone(), done.into());
        self.go(async move { match me.app.owner_do(what, b).await { Ok(_) => if !done.is_empty() { me.say(Kind::Primary, done) }, Err(e) => me.say_with(Kind::Danger, why(&e), if me.app.admin.connected() { "error" } else { "offline" }) } });
    }
    pub fn command(&self, line: impl Into<String>, label: impl Into<String>, done: impl Into<String>) {
        let (me, line, label, done) = (self.clone(), line.into(), label.into(), done.into());
        self.go(async move { if me.app.owner_command(&line, &label).await { if !done.is_empty() { me.say(Kind::Primary, done); } } else { me.say(Kind::Danger, t("The game server refused it.", "El servidor del juego no lo aceptó.")) } me.accounts().await; });
    }

    // ---- the server's process
    pub fn start(&self) {
        if self.live.lock().unwrap().power != Power::Off { return; }
        *self.asked.lock().unwrap() = (Power::Starting, Instant::now());
        self.live.lock().unwrap().power = Power::Starting;
        self.daily_copy();
        let dir = self.paths.exe.parent().unwrap_or(std::path::Path::new("."));
        let mut c = Command::new(&self.paths.exe);
        c.arg(&self.paths.toml).current_dir(dir).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null());
        #[cfg(windows)]
        { use std::os::windows::process::CommandExt; c.creation_flags(0x0800_0000); }   // no console window: its log is on the Console page
        match c.spawn() { Ok(p) => *self.child.lock().unwrap() = Some(p), Err(e) => { *self.asked.lock().unwrap() = (Power::Off, Instant::now()); self.say(Kind::Danger, format!("{}: {e}", self.paths.exe.display())); } }
    }
    /// in order: everybody's character is saved; its process is only ended when it does not answer, and only if it is ours
    pub fn stop(&self) {
        *self.asked.lock().unwrap() = (Power::Stopping, Instant::now());
        let me = self.clone();
        self.go(async move { me.stop_now().await; });
    }
    async fn stop_now(&self) {
        self.app.admin.say(json!({"t": "shutdown"}));
        for _ in 0..60 {
            tokio::time::sleep(Duration::from_millis(100)).await;
            let gone = self.child.lock().unwrap().as_mut().map_or(true, |c| !matches!(c.try_wait(), Ok(None)));
            if gone && !self.app.admin.connected() { *self.child.lock().unwrap() = None; return; }
        }
        if let Some(mut c) = self.child.lock().unwrap().take() { let _ = c.kill(); return; }
        *self.asked.lock().unwrap() = (Power::Off, Instant::now());
        self.say(Kind::Danger, t("That server was started by another program, an older version: close its window.", "Ese servidor lo abrió otro programa, y es una versión anterior: cierra su ventana."));
    }
    pub fn restart(&self) {
        *self.asked.lock().unwrap() = (Power::Stopping, Instant::now());
        let me = self.clone();
        self.go(async move {
            me.stop_now().await;
            for _ in 0..40 { if !me.app.admin.connected() { break; } tokio::time::sleep(Duration::from_millis(100)).await; }
            me.live.lock().unwrap().power = Power::Off;
            me.start();
        });
    }
    /// the app ends: with the server, or leaving it on
    pub fn end(&self, with_server: bool) {
        let me = self.clone();
        self.rt.block_on(async move { if with_server { me.stop_now().await; } let _ = tokio::time::timeout(Duration::from_secs(3), me.app.friends_off()).await; });
    }
    pub fn rules(&self, r: &Rules, old: &Rules) -> Result<(), String> {
        r.write(&self.paths.toml).map_err(|e| e.to_string())?;
        if self.app.admin.connected() {
            let on = |b: bool| if b { "on" } else { "off" };
            for (new, was, l) in [(r.pvp as i64, old.pvp as i64, format!("set pvp {}", on(r.pvp))), (r.open as i64, old.open as i64, format!("set registration {}", on(r.open))), (r.max, old.max, format!("set max_players {}", r.max))] { if new != was { self.command(l.clone(), l, ""); } }
        }
        Ok(())
    }

    // ---- backups: whole copies of the database (accounts, characters, cars, money)
    fn database(&self) -> PathBuf {
        let t = std::fs::read_to_string(&self.paths.toml).unwrap_or_default();
        let mut in_db = false;
        let p = t.lines().map(str::trim).find_map(|l| { if l.starts_with('[') { in_db = l.starts_with("[database]"); } l.strip_prefix("path").filter(|_| in_db).and_then(|v| v.split('"').nth(1)) }).unwrap_or("data/localonline.db").to_string();
        self.paths.exe.parent().unwrap_or(std::path::Path::new(".")).join(p)
    }
    fn list_backups(&self) -> Vec<(PathBuf, u64, i64)> {
        let mut v: Vec<_> = std::fs::read_dir(&self.paths.backups).into_iter().flatten().flatten().filter(|e| e.path().extension().map_or(false, |x| x == "db")).filter_map(|e| { let m = e.metadata().ok()?; Some((e.path(), m.len(), m.modified().ok()?.duration_since(SystemTime::UNIX_EPOCH).ok()?.as_secs() as i64)) }).collect();
        v.sort_by_key(|b| -b.2);
        v
    }
    fn new_backup(&self, kind: &str) -> PathBuf { let _ = std::fs::create_dir_all(&self.paths.backups); self.paths.backups.join(format!("{}{kind}.db", godeye::util::local_stamp())) }
    /// before the server opens the database: a copy a day, the last 14
    fn daily_copy(&self) {
        let l = self.list_backups();
        let now = godeye::util::now_ms() / 1000;
        if l.first().map_or(false, |b| now - b.2 < 20 * 3600) { return; }
        let _ = copy_db(&self.database(), &self.new_backup("-daily"));
        for b in l.iter().filter(|b| b.0.to_string_lossy().ends_with("-daily.db")).skip(13) { let _ = std::fs::remove_file(&b.0); let _ = std::fs::remove_file(side(&b.0, "-wal")); }
    }
    pub fn backup(&self) {
        let me = self.clone();
        self.go(async move {
            let f = me.new_backup("");
            let ok = if me.app.admin.connected() { me.app.admin.ask(json!({"t": "backup", "file": f.to_string_lossy()})).await.map_or(false, |r| r["ok"] == true) } else { copy_db(&me.database(), &f) };
            if ok { me.say(Kind::Primary, t("Copy made.", "Copia hecha.")) } else { me.say(Kind::Danger, t("The copy could not be made.", "No se pudo hacer la copia.")) }
        });
    }
    /// the server must be off; what there was is kept as one more copy
    pub fn restore(&self, f: PathBuf) {
        let me = self.clone();
        self.go(async move {
            if me.app.admin.connected() || me.live.lock().unwrap().power != Power::Off { return me.say(Kind::Danger, t("Turn the server off first.", "Apaga el servidor primero.")); }
            let db = me.database();
            let kept = !db.exists() || copy_db(&db, &me.new_backup("-before-restore"));
            if kept {
                for x in ["-wal", "-shm", "-journal"] { let _ = std::fs::remove_file(side(&db, x)); }   // they belong to the database that was here (kept above)
            }
            if kept && copy_db(&f, &db) { me.say(Kind::Primary, t("That copy is back. Turn the server on.", "Esa copia ya está puesta. Enciende el servidor.")); }
            else { me.say(Kind::Danger, t("It could not be put back; nothing changed.", "No se pudo recuperar; no ha cambiado nada.")); }
        });
    }
}
fn side(p: &std::path::Path, x: &str) -> PathBuf { let mut s = p.as_os_str().to_owned(); s.push(x); s.into() }
/// a closed SQLite database, with the changes still waiting beside it after a sudden end
fn copy_db(from: &std::path::Path, to: &std::path::Path) -> bool { let w = side(from, "-wal"); (!w.exists() || std::fs::copy(&w, side(to, "-wal")).is_ok()) && std::fs::copy(from, to).is_ok() }
/// this PC's address on its network
fn lan_address() -> Option<std::net::IpAddr> { let s = std::net::UdpSocket::bind("0.0.0.0:0").ok()?; s.connect("192.168.0.1:9").ok()?; s.local_addr().ok().map(|a| a.ip()).filter(|a| !a.is_unspecified() && !a.is_loopback()) }
fn why(e: &str) -> String {
    match e {
        "that player is not in the world" => t(e_(), "Esa persona no está en el mundo ahora mismo."),
        "the game server is offline" => t("The server is off.", "El servidor está apagado."),
        "the game server refused it" => t("The game server refused it.", "El servidor del juego no lo aceptó."),
        "no camera client is connected: free driving needs the camera GTA" => t("That needs a camera client (a second GTA).", "Eso necesita un cliente de cámara (un segundo GTA)."),
        "GTA V is not installed on this PC" => t("GTA V is not installed on this PC, and the camera needs it.", "En este PC no está instalado GTA V, y la cámara lo necesita."),
        "somebody is playing GTA V on this PC" => t("GTA V is open on this PC: close it and the camera can start.", "Hay un GTA V abierto en este PC: ciérralo y la cámara podrá arrancar."),
        "ScriptHookV does not support this PC's GTA V version yet" => t("GTA V was updated and ScriptHookV does not support that version yet: the camera has to wait for its update.", "GTA V se actualizó y ScriptHookV aún no admite esa versión: la cámara tiene que esperar a su actualización."),
        "the camera client is not part of this copy of GodEye" => t("This copy of the app does not include the camera client.", "Esta copia de la app no incluye el cliente de cámara."),
        "the camera client needs Python on this PC" => t("The camera client needs Python on this PC.", "El cliente de cámara necesita Python en este PC."),
        _ => return e.into(),
    }.into()
}
fn e_() -> &'static str { "That player is not in the world now." }
