//! GodEye's control actions: who may use them, how often, and the game server command each becomes.
//! Every input is checked here and again by the game server; the browser only picks from these.
use crate::{auth::Role, util::*};
use serde_json::{json, Map, Value};
use std::collections::HashMap;
use Role::*;

pub struct Action { pub key: &'static str, pub roles: &'static [Role], pub cooldown_s: i64, pub label: &'static str, pub player: bool }
const fn a(key: &'static str, roles: &'static [Role], cooldown_s: i64, label: &'static str, player: bool) -> Action { Action { key, roles, cooldown_s, label, player } }
pub const ACTIONS: [Action; 25] = [
    a("wanted", &[DISPATCH], 10, "Wanted level", true), a("alert", &[DISPATCH], 30, "Police alert", true), a("roadblock", &[DISPATCH], 60, "Roadblock", true),
    a("traffic", &[HACKER], 30, "Traffic lights", false), a("blackout", &[HACKER, OPERATOR], 30, "Blackout", false), a("weather", &[OPERATOR], 15, "Weather", false),
    a("time", &[OPERATOR], 10, "Time of day", false), a("notify", &[OPERATOR], 5, "Message", false), a("camera", &[OPERATOR, HACKER], 2, "Camera", false),
    a("event", &[OPERATOR], 120, "Event", false),
    // GodEye's hacks on a player, on the player's own game (LocalOnline godeye.cpp)
    a("drone", &[HACKER], 60, "Taser drone", true), a("rcbomb", &[HACKER], 90, "RC Bandito with C4", true), a("taxis", &[HACKER], 60, "Hacked Knoway cars", true),
    // free driving: an RC Bandito / a Knoway in the camera client's own GTA, nobody online needed
    a("freerc", &[HACKER], 30, "Drive an RC Bandito", false), a("freeknoway", &[HACKER], 30, "Drive a Knoway", false),
    // GodEye 2 (LocalOnline godeye_more.cpp)
    a("heli", &[DISPATCH], 90, "Police helicopter", true), a("spikes", &[DISPATCH], 45, "Spike strips", true),
    a("emp", &[HACKER], 45, "EMP", true), a("brakes", &[HACKER], 45, "Cut the brakes", true), a("jam", &[HACKER], 40, "Jam the radar", true), a("swarm", &[HACKER], 75, "Traffic attack", true),
    a("drop", &[OPERATOR], 60, "Supply crate", false), a("mark", &[OPERATOR, DISPATCH, HACKER], 8, "Map mark", false), a("heal", &[OPERATOR], 30, "Heal", true),
    a("move", &[], 3, "Move a player", true),   // ADMIN only
];
/// how long the timed ones last, in seconds
pub fn seconds_of(key: &str) -> i64 { match key { "heli" => 90, "emp" => 8, "brakes" => 12, "jam" => 30, "swarm" => 20, _ => 0 } }
pub const WEATHERS: [&str; 16] = ["CLEAR", "EXTRASUNNY", "CLOUDS", "OVERCAST", "RAIN", "CLEARING", "THUNDER", "SMOG", "FOGGY", "XMAS", "SNOW", "SNOWLIGHT", "BLIZZARD", "HALLOWEEN", "NEUTRAL", "auto"];
const CAMERA_MODES: [&str; 8] = ["cctv", "follow", "heli", "drone", "cinematic", "third", "chase", "gadget"];

pub fn find(key: &str) -> Option<&'static Action> { ACTIONS.iter().find(|x| x.key == key) }
pub fn allowed(role: Role, key: &str) -> bool { find(key).map_or(false, |x| role == ADMIN || x.roles.contains(&role)) }
pub fn label(key: &str) -> &str { find(key).map_or(key, |x| x.label) }

// ---- driving a hack: the buyer drives it from the web for up to two minutes; the stick becomes "steer <player> <kind> <x> <y> <z> <buttons>"
pub const DRIVE_SECONDS: i64 = 120;
pub fn drive_kind(key: &str) -> Option<i64> { Some(match key { "drone" => 6, "rcbomb" | "freerc" => 7, "taxis" | "freeknoway" => 8, _ => return None }) }   // protocol.h GodEyeKind
pub fn is_free(key: &str) -> bool { matches!(key, "freerc" | "freeknoway") }
/// free: the car is in the camera client `target`'s GTA, not on a player
#[derive(Clone)]
pub struct Drive { pub user: String, pub action: String, pub kind: i64, pub target: i64, pub target_name: String, pub until: i64, pub free: bool }
impl Drive {
    pub fn json(&self) -> Value {
        let mut o = json!({"user": self.user, "action": self.action, "kind": self.kind, "target": self.target, "targetName": self.target_name, "until": self.until});
        if self.free { o["free"] = json!(true); }
        o
    }
}
pub fn steer_line(d: &Drive, m: &Value) -> Option<String> {
    let v = |k: &str| number(m, k).map_or(0, |n| n.round().clamp(-100.0, 100.0) as i64);
    let b = number(m, "b").map_or(0, |n| n.round() as i64);
    if !(0..=3).contains(&b) { return None; }
    Some(format!("steer {} {} {} {} {} {b}", d.target, d.kind, v("x"), v("y"), v("z")))
}

/// printable text only (no line breaks: one command per line on the admin API), at most 100 characters
pub fn clean_text(s: &str) -> String {
    let t: String = s.chars().map(|c| if c.is_control() { ' ' } else { c }).collect();
    cut(&t.split_whitespace().collect::<Vec<_>>().join(" "), 100).trim_end().to_string()
}

/// what the checks need to know about the world
pub struct View<'a> {
    pub playing: &'a dyn Fn(i64) -> bool,
    pub camera: &'a dyn Fn(i64) -> bool,
    /// a free-driving car in that camera client's GTA: its driver's name ("" unknown), else None
    pub free_car: &'a dyn Fn(i64) -> Option<String>,
}

/// a spot picked on the map, inside the world
fn place(r: &Value) -> Result<(f64, f64), String> {
    match (number(r, "x"), number(r, "y")) { (Some(x), Some(y)) if (-6000.0..=8000.0).contains(&x) && (-6000.0..=8500.0).contains(&y) => Ok((x, y)), _ => Err("pick a place on the map".into()) }
}

/// the server command for a request, or why not
pub fn to_command(r: &Value, w: &View) -> Result<String, String> {
    let action = text(r, "action");
    let def = find(&action).ok_or("unknown action")?;
    let value = text(r, "value");
    let not_in = || "that player is not in the world".to_string();
    let all = r.get("target").and_then(Value::as_str) == Some("all");
    let mut target = String::new();
    if def.player || (action == "notify" && !all) {
        let id = whole(r, "target").filter(|id| (1..=65535).contains(id) && (w.playing)(*id)).ok_or_else(not_in)?;
        target = id.to_string();
    }
    Ok(match action.as_str() {
        "wanted" => {
            let b = value.as_bytes();
            let ok = match b { [c] => (b'0'..=b'5').contains(c), [s, c] => (*s == b'+' || *s == b'-') && (b'1'..=b'5').contains(c), _ => false };
            if !ok { return Err("wanted: 0-5, +1..+5 or -1..-5".into()); }
            format!("wanted {target} {value}")
        }
        "alert" => { let t = clean_text(&text(r, "text")); format!("alert {target} {}", if t.is_empty() { "Dispatch has your description." } else { &t }) }
        "roadblock" => format!("roadblock {target}"),
        "heli" | "emp" | "brakes" | "jam" | "swarm" => format!("{action} {target} {}", seconds_of(&action)),
        "spikes" | "heal" => format!("{action} {target}"),
        "move" => { let (x, y) = place(r)?; format!("move {target} {x:.1} {y:.1}") }   // on the ground there
        "drop" | "mark" => {   // for one player, else for everybody
            let who = if r.get("target").map_or(true, Value::is_null) || all { "all".to_string() }
                else { whole(r, "target").filter(|id| (w.playing)(*id)).ok_or_else(not_in)?.to_string() };
            if action == "mark" && value == "clear" { return Ok(format!("mark {who} clear")); }
            let (x, y) = place(r)?;
            let name: String = clean_text(&text(r, "text")).chars().filter(|c| !"~<>".contains(*c)).take(24).collect();   // (~ and < are the game's own codes)
            if action == "drop" { format!("drop {who} {x:.1} {y:.1}") } else { format!("mark {who} {x:.1} {y:.1} {}", if name.trim().is_empty() { "GodEye Mark" } else { name.trim() }) }
        }
        "drone" | "rcbomb" | "taxis" => format!("{action} {target} {DRIVE_SECONDS}"),
        "freerc" | "freeknoway" => {
            let cam = whole(r, "camera").filter(|c| (w.camera)(*c)).ok_or("no camera client is connected: free driving needs the camera GTA")?;
            format!("{} {cam} {DRIVE_SECONDS}", if action == "freerc" { "rcbomb" } else { "taxis" })
        }
        "traffic" => {
            if !["red", "green", "random", "normal"].contains(&value.as_str()) { return Err("traffic: red, green, random or normal".into()); }
            let secs = if value == "normal" { 0.0 } else if r.get("seconds").map_or(true, Value::is_null) { 120.0 } else { number(r, "seconds").unwrap_or(-1.0).round() };
            if !(0.0..=600.0).contains(&secs) { return Err("traffic: 0-600 seconds".into()); }
            format!("traffic {value} {}", secs as i64)
        }
        "blackout" => if value == "on" || value == "off" { format!("blackout {value}") } else { return Err("blackout: on or off".into()) },
        "weather" => if WEATHERS.contains(&value.as_str()) { format!("weather {value}") } else { return Err("unknown weather".into()) },
        "time" => format!("time {}", match value.as_str() { "dawn" => "6 30", "day" => "12 0", "dusk" => "19 30", "night" => "0 0", 
            "freeze" => return Ok("freeze on".into()), "run" => return Ok("freeze off".into()),
            v => match v.split_once(':').and_then(|(h, m)| Some((h.parse::<u8>().ok()?, m.parse::<u8>().ok()?))) {   // any time of day
                Some((h, m)) if h < 24 && m < 60 => return Ok(format!("time {h} {m}")),
                _ => return Err("time: dawn, day, dusk, night, hh:mm, freeze or run".into()),
            } }),
        "camera" => {   // value = mode; cctv: text = the CCTV id; the others: target = the player
            let cam = if r.get("camera").and_then(Value::as_str) == Some("all") { "all".to_string() }
                else { whole(r, "camera").filter(|c| (1..=65535).contains(c)).ok_or("camera: a camera client or all")?.to_string() };
            if !CAMERA_MODES.contains(&value.as_str()) { return Err("camera: unknown mode".into()); }
            if value == "cctv" {
                let id = text(r, "text");
                if id.is_empty() || id.len() > 15 || !id.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_') { return Err("camera: unknown CCTV camera".into()); }
                return Ok(format!("camera {cam} cctv {id}"));
            }
            let id = whole(r, "target").ok_or_else(not_in)?;
            if let Some(car) = (w.free_car)(id) {   // the cameras follow free drivers too
                let n: String = car.chars().filter(|c| c.is_ascii_alphanumeric() || "_-".contains(*c)).take(24).collect();
                return Ok(format!("camera {cam} {value} {id}{}{n}", if n.is_empty() { "" } else { " " }));
            }
            if !(w.playing)(id) { return Err(not_in()); }
            format!("camera {cam} {value} {id}")
        }
        "event" => {   // not a server command itself: the event's own commands run (game.rs)
            if value.is_empty() || value.len() > 16 || !value.bytes().all(|c| c.is_ascii_lowercase()) { return Err("unknown event".into()); }
            if r.get("target").map_or(true, Value::is_null) { return Ok(format!("event {value}")); }
            let id = whole(r, "target").filter(|id| (w.playing)(*id)).ok_or_else(not_in)?;
            format!("event {value} {id}")
        }
        "notify" => {
            let t = clean_text(&text(r, "text"));
            if t.is_empty() { return Err("the message is empty".into()); }
            format!("notify {} {t}", if all { "all" } else { &target })
        }
        _ => return Err("unknown action".into()),
    })
}

/// per user: the cooldown of each action, and at most 20 actions a minute
#[derive(Default)]
pub struct Limits { next: HashMap<(String, String), i64>, recent: HashMap<String, Vec<i64>> }
impl Limits {
    /// Err: the seconds to wait
    pub fn check(&mut self, user: &str, action: &str) -> Result<(), i64> {
        let now = now_ms();
        let until = self.next.get(&(user.into(), action.into())).copied().unwrap_or(0);
        if until > now { return Err((until - now + 999) / 1000); }
        let r = self.recent.entry(user.into()).or_default();
        r.retain(|t| now - t < 60000);
        if r.len() >= 20 { return Err((60000 - (now - r[0]) + 999) / 1000); }
        Ok(())
    }
    pub fn used(&mut self, user: &str, role: Role, action: &str) -> i64 {
        let now = now_ms();
        let until = now + find(action).map_or(0, |x| x.cooldown_s) * if role == ADMIN { 200 } else { 1000 };
        self.next.insert((user.into(), action.into()), until);
        self.recent.entry(user.into()).or_default().push(now);
        until
    }
    /// a failed hacking minigame locks that action for a while
    pub fn block(&mut self, user: &str, action: &str, seconds: i64) -> i64 {
        let e = self.next.entry((user.into(), action.into())).or_insert(0);
        *e = (*e).max(now_ms() + seconds * 1000);
        *e
    }
    pub fn cooldowns(&self, user: &str) -> Value {
        let now = now_ms();
        let mut o = Map::new();
        for x in &ACTIONS { if let Some(u) = self.next.get(&(user.into(), x.key.into())).filter(|u| **u > now) { o.insert(x.key.into(), json!(u)); } }
        Value::Object(o)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn cmd(r: Value) -> Result<String, String> { to_command(&r, &View { playing: &|id| id == 1, camera: &|id| id == 9, free_car: &|id| (id == 9).then(|| "ne o;".to_string()) }) }
    #[test]
    fn roles() {
        assert!(allowed(DISPATCH, "wanted") && !allowed(DISPATCH, "traffic") && allowed(HACKER, "traffic") && allowed(HACKER, "blackout") && !allowed(HACKER, "roadblock"));
        assert!(allowed(OPERATOR, "weather") && !allowed(OPERATOR, "wanted") && allowed(OPERATOR, "camera") && allowed(HACKER, "camera") && !allowed(DISPATCH, "camera"));
        assert!(allowed(ADMIN, "roadblock") && allowed(ADMIN, "traffic") && !allowed(ADMIN, "shutdown") && allowed(HACKER, "freerc") && !allowed(DISPATCH, "freeknoway"));
    }
    #[test]
    fn commands_only_from_checked_values() {
        assert_eq!(cmd(json!({"action": "wanted", "target": 1, "value": "+2"})).unwrap(), "wanted 1 +2");
        assert_eq!(cmd(json!({"action": "wanted", "target": "1", "value": 0})).unwrap(), "wanted 1 0");
        for bad in [json!({"action": "wanted", "target": 1, "value": "6"}), json!({"action": "wanted", "target": 2, "value": "+1"}), json!({"action": "wanted", "target": "1; time 0 0", "value": "+1"}),
            json!({"action": "traffic", "value": "purple"}), json!({"action": "traffic", "value": "red", "seconds": 9999}), json!({"action": "weather", "value": "RAIN\ntime 0 0"}),
            json!({"action": "camera", "camera": "all", "value": "cctv", "text": "CAM 1; time 0 0"}), json!({"action": "camera", "camera": "all", "value": "orbit", "target": 1}),
            json!({"action": "camera", "camera": "all", "value": "follow", "target": 2}), json!({"action": "freerc", "camera": 4}), json!({"action": "freeknoway"}), json!({"action": "notify", "target": "all", "text": " \n "}), json!({}), json!({"action": 5})] {
            assert!(cmd(bad.clone()).is_err(), "{bad}");
        }
        assert_eq!(cmd(json!({"action": "traffic", "value": "red", "seconds": 60})).unwrap(), "traffic red 60");
        assert_eq!(cmd(json!({"action": "traffic", "value": "green"})).unwrap(), "traffic green 120");
        assert_eq!(cmd(json!({"action": "traffic", "value": "normal", "seconds": 60})).unwrap(), "traffic normal 0");
        assert_eq!(cmd(json!({"action": "weather", "value": "RAIN"})).unwrap(), "weather RAIN");
        assert_eq!(cmd(json!({"action": "time", "value": "night"})).unwrap(), "time 0 0");
        assert_eq!(cmd(json!({"action": "notify", "target": "all", "text": "hello\nwanted 1 5"})).unwrap(), "notify all hello wanted 1 5");
        assert_eq!(cmd(json!({"action": "alert", "target": 1})).unwrap(), "alert 1 Dispatch has your description.");
        assert_eq!(cmd(json!({"action": "camera", "camera": "all", "value": "cctv", "text": "CAM_002"})).unwrap(), "camera all cctv CAM_002");
        assert_eq!(cmd(json!({"action": "camera", "camera": 5, "value": "heli", "target": 1})).unwrap(), "camera 5 heli 1");
        assert_eq!(cmd(json!({"action": "camera", "camera": 5, "value": "chase", "target": 9})).unwrap(), "camera 5 chase 9 neo");
        assert_eq!(cmd(json!({"action": "freerc", "camera": 9})).unwrap(), "rcbomb 9 120");
        assert_eq!(cmd(json!({"action": "freeknoway", "camera": 9})).unwrap(), "taxis 9 120");
        assert_eq!(cmd(json!({"action": "rcbomb", "target": 1})).unwrap(), "rcbomb 1 120");
        assert_eq!(clean_text("a\0b\r\nc"), "a b c");
        // GodEye 2
        for (r, l) in [(json!({"action": "heli", "target": 1}), "heli 1 90"), (json!({"action": "emp", "target": 1}), "emp 1 8"), (json!({"action": "spikes", "target": 1}), "spikes 1"),
            (json!({"action": "drop", "x": 10.25, "y": -20}), "drop all 10.2 -20.0"), (json!({"action": "mark", "x": 1, "y": 2, "target": 1, "text": "~r~Meet\nhere"}), "mark 1 1.0 2.0 rMeet here"),
            (json!({"action": "mark", "x": 1, "y": 2}), "mark all 1.0 2.0 GodEye Mark"), (json!({"action": "mark", "value": "clear"}), "mark all clear"),
            (json!({"action": "move", "target": 1, "x": 5, "y": 6}), "move 1 5.0 6.0"), (json!({"action": "time", "value": "23:59"}), "time 23 59"), (json!({"action": "time", "value": "freeze"}), "freeze on")] { assert_eq!(cmd(r).unwrap(), l); }
        for bad in [json!({"action": "drop"}), json!({"action": "drop", "x": 1e9, "y": 0}), json!({"action": "mark", "x": 1, "y": 2, "target": 5}), json!({"action": "move", "target": 1}), json!({"action": "time", "value": "24:00"}), json!({"action": "time", "value": "1:2; x"}), json!({"action": "emp", "target": 7})] { assert!(cmd(bad.clone()).is_err(), "{bad}"); }
        assert!(!allowed(DISPATCH, "move") && !allowed(OPERATOR, "move") && allowed(ADMIN, "move") && allowed(DISPATCH, "heli") && !allowed(HACKER, "heli") && allowed(HACKER, "mark"));
    }
    #[test]
    fn cooldowns_and_the_minute_cap() {
        let mut l = Limits::default();
        assert!(l.check("ana", "roadblock").is_ok());
        l.used("ana", DISPATCH, "roadblock");
        assert!(l.check("ana", "roadblock").unwrap_err() > 50);
        assert!(l.check("ana", "wanted").is_ok() && l.check("bob", "roadblock").is_ok());
        for _ in 0..20 { l.used("cid", ADMIN, "notify"); }
        assert!(l.check("cid", "weather").is_err());
    }
    #[test]
    fn steering() {
        let d = Drive { user: "neo".into(), action: "drone".into(), kind: 6, target: 2, target_name: "x".into(), until: 0, free: false };
        assert_eq!(steer_line(&d, &json!({"x": 30.4, "y": -250, "z": "7", "b": 1})).unwrap(), "steer 2 6 30 -100 7 1");
        assert_eq!(steer_line(&d, &json!({"x": "nope"})).unwrap(), "steer 2 6 0 0 0 0");
        assert!(steer_line(&d, &json!({"b": 9})).is_none());
    }
}
