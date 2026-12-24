//! GodEye from inside the host app: the PC's owner uses the same functions as an ADMIN on the page, with no login.
use crate::{actions::{steer_line, ACTIONS}, auth::{Role, Session}, panel, puzzles::Rule, server::{App, Res}, util::*};
use http_body_util::BodyExt;
use serde_json::{json, Value};
use std::sync::{atomic::Ordering::Relaxed, Arc};

fn owner() -> Session { Session { id: String::new(), user: "HOST".into(), role: Role::ADMIN, csrf: String::new(), expires: i64::MAX } }
async fn answer(r: Res) -> Result<Value, String> {
    let ok = r.status().is_success();
    let b = r.into_body().collect().await.map(|b| b.to_bytes()).unwrap_or_default();
    let v: Value = serde_json::from_slice(&b).unwrap_or_else(|_| json!({"error": String::from_utf8_lossy(&b)}));
    if ok { Ok(v) } else { Err(text(&v, "error")) }
}
impl App {
    /// goes up when anything on the page changed
    pub fn changes(&self) -> u64 { self.changes.load(Relaxed) }
    /// the players, the world and the cameras, as the page gets them
    pub fn state_now(&self) -> Value { self.st().full(self.admin.connected()) }
    pub fn audit_now(&self, n: usize) -> Vec<Value> { self.st().audit.iter().rev().take(n).cloned().collect() }
    /// a command of the game server itself (kick, ban, give, time, freeze...), written down like the page's actions
    pub async fn owner_command(&self, line: &str, label: &str) -> bool {
        let ok = self.admin.command(line).await;
        self.info(format!("HOST: {label} -> {}", if ok { "ok" } else { "refused by the game server" }));
        self.st().record("HOST", "", label, label, ok);
        ok
    }
    pub fn action_list() -> Vec<(&'static str, &'static str, bool)> { ACTIONS.iter().map(|a| (a.key, a.label, a.player)).collect() }
    /// "action", "camera", "user", "settings", "internet", "grant": what POST /api/... does for an ADMIN
    pub async fn owner_do(self: &Arc<Self>, what: &str, b: Value) -> Result<Value, String> {
        let s = owner();
        let r = match what {
            "action" => self.action(&s, b).await,
            "camera" => self.camera_power(&s, &text(&b, "op")).await,
            "user" => self.panel_user(&s, &b).await,
            "internet" => self.internet_post(&s, &b).await,
            "settings" => { let v = self.st().settings.update(&b); self.info(format!("HOST changed the settings: {v}")); return Ok(v); }
            "grant" => {
                let mut st = self.st();
                let who = st.users.get(&text(&b, "user")).map(|u| u.name.clone());
                let (Some(who), Some(n), Some(g)) = (who, whole(&b, "amount").filter(|n| *n != 0 && n.abs() <= 100_000), st.game.as_mut()) else { return Err("a GodEye user and a whole amount up to 100000".into()) };
                g.grant(&who, n, "HOST");
                return Ok(json!({"credits": g.balance(&who)}));
            }
            _ => return Err("unknown".into()),
        };
        answer(r).await
    }
    pub async fn owner_panel(self: &Arc<Self>) -> Value {
        let me = self.clone();
        let net = self.internet_data().await;
        let mut v = tokio::task::spawn_blocking(move || me.panel_data()).await.unwrap_or(json!({}));
        v["internet"] = net;
        v
    }
    /// the hack the owner drives now, if any (what the page's drive pad shows)
    pub fn owner_drive(&self) -> Option<Value> { self.st().drive_of("host").map(|d| d.json()) }
    /// its stick, about ten times a second: {x, y, z: -100..100, b: 1 action, 2 boost}; without it the hack's own AI drives
    pub fn owner_steer(&self, m: &Value) { let d = self.st().drive_of("host"); if let Some(l) = d.and_then(|d| steer_line(&d, m)) { self.admin.send(&l); } }
    /// where everybody was in the last half hour: [[ms ago, [[id, name, x, y, h, wanted, in a car], ...]], ...]
    pub fn owner_history(&self) -> Vec<(i64, Vec<Value>)> { let now = now_ms(); self.st().history.iter().map(|(t, p)| (now - t, p.clone())).collect() }
    /// the minigames, for an owner who wants to play them too. `action`: a hack ("any": one by chance); None when that one needs none
    pub fn owner_puzzle(&self, action: &str) -> Option<Value> {
        let any = Rule { kind: "any".into(), level: 1 };
        let rule = if action == "any" { any } else if let Some(k) = action.strip_prefix("play:") { Rule { kind: k.into(), level: 2 } } else { self.cfg.game.puzzles.get(action)?.clone() };
        Some(self.st().puzzles.make("HOST", action, &rule))
    }
    /// "ok", "wrong", "expired" or "unknown"
    pub fn owner_solve(&self, action: &str, id: &str, answer: &Value) -> &'static str { self.st().puzzles.solve("HOST", action, id, answer) }
    /// the cameras' live pictures: [{path, name, live}], and the ffmpeg that can read them
    pub fn owner_streams(&self) -> Value { self.video.streams() }
    pub fn ffmpeg(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.video.ffmpeg) }
    pub fn map_file(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.map_file) }
    pub fn map3d_dir(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.map3d_dir) }
    pub fn models_dir(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.models_dir) }
    pub fn front_dir(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.front_dir) }
    pub fn owner_autostart(&self, op: &str) -> Value { panel::autostart(op, None, &std::env::current_exe().unwrap_or_default()) }
    pub fn admin_port(&self) -> u16 { self.cfg.admin.port }
    pub fn web_port(&self) -> u16 { self.cfg.http.port }
    pub fn web_at(&self) -> String { format!("{}:{}", self.cfg.http.bind, self.cfg.http.port) }
    /// the maps' folder, for drawing them natively
    pub fn sat_dir(&self) -> std::path::PathBuf { self.cfg.rel(&self.cfg.sat_dir) }
    pub fn owner_wants_friends(&self) -> bool { self.st().settings.internet }
    pub fn motd(&self) -> String { self.st().settings.motd.clone() }
    pub async fn friends_off(self: &Arc<Self>) { let _ = self.internet(false).await; }
    pub async fn owner_internet(&self) -> Value { self.internet_data().await }
    pub fn tail(&self, server: bool, lines: usize) -> Vec<String> { panel::tail(&self.cfg.rel(if server { &self.cfg.server_log_file } else { &self.cfg.log_file }), lines) }
}
