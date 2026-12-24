//! GodEye as an asymmetric web game: Hack Credits, daily limits, bounties and timed events, for people who play without GTA.
//! Credits live in an append-only ledger (one JSON line per change, flushed to disk each time): balances, today's uses and
//! a running event are rebuilt from it at start, so a crash or a power cut loses nothing.
use crate::{actions::clean_text, auth::Role, puzzles::Rule, util::*};
use serde::Deserialize;
use serde_json::{json, Map, Value};
use std::{collections::{HashMap, VecDeque}, io::Write, path::PathBuf};

#[derive(Clone, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct GameConfig {
    pub enabled: bool,
    pub ledger_file: String,
    pub start_credits: i64,
    pub daily_bonus: i64,              // the first visit of each day
    pub income_per_minute: i64,        // while the page is open and someone is in the world
    pub prices: HashMap<String, f64>,  // wanted: per star added
    pub daily: HashMap<String, i64>,   // uses a day per action (restoring things is never limited)
    pub puzzles: HashMap<String, Rule>,
    pub bounty_minutes: i64,           // a DISPATCH "+n wanted" pays back price x bountyRate when the target dies in time
    pub bounty_rate: f64,
    pub admin_plays: bool,             // false: ADMIN acts free, without puzzles or daily limits
}
pub fn defaults() -> Value {
    json!({
        "enabled": true, "ledgerFile": "credits.jsonl", "startCredits": 500, "dailyBonus": 250, "incomePerMinute": 10,
        "prices": {"traffic": 50, "alert": 100, "wanted": 150, "roadblock": 250, "blackout": 500, "weather": 25, "time": 25, "notify": 10, "camera": 0, "drone": 400, "rcbomb": 600, "taxis": 350, "freerc": 150, "freeknoway": 100,
            "heli": 300, "spikes": 200, "emp": 250, "brakes": 200, "jam": 120, "swarm": 350, "drop": 200, "mark": 0, "heal": 50, "move": 0},
        "daily": {"blackout": 3, "roadblock": 5, "wanted": 10, "traffic": 10, "alert": 10, "event": 5, "drone": 5, "rcbomb": 3, "taxis": 5, "freerc": 10, "freeknoway": 10,
            "heli": 5, "spikes": 8, "emp": 6, "brakes": 6, "jam": 8, "swarm": 4, "drop": 6, "heal": 10},
        "puzzles": {"traffic": {"kind": "sequence", "level": 1}, "wanted": {"kind": "sequence", "level": 2}, "roadblock": {"kind": "route", "level": 1}, "blackout": {"kind": "route", "level": 2},
            "heli": {"kind": "scan", "level": 2}, "spikes": {"kind": "scan", "level": 1}, "emp": {"kind": "memory", "level": 2}, "brakes": {"kind": "scan", "level": 2}, "jam": {"kind": "memory", "level": 1}, "swarm": {"kind": "any", "level": 2},
            "drone": {"kind": "sequence", "level": 2}, "rcbomb": {"kind": "route", "level": 2}, "taxis": {"kind": "route", "level": 1}},
        "bountyMinutes": 3, "bountyRate": 1.5, "adminPlays": true
    })
}

/// OPERATOR events: a few server commands now, a few when the time is up. {t} = the target's id, {name} = their name;
/// a line with {p} runs once for every player in the world.
pub struct EventDef { pub key: &'static str, pub label: &'static str, pub blurb: &'static str, pub cost: i64, pub minutes: i64, pub target: bool, pub start: &'static [&'static str], pub end: &'static [&'static str], pub price_x: f64, pub bounty_x: f64 }
pub const EVENTS: [EventDef; 9] = [
    EventDef { key: "storm", label: "Electrical storm", blurb: "Thunder and a citywide blackout", cost: 600, minutes: 5, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["weather THUNDER", "blackout on", "notify all An electrical storm has knocked out the city's power."], end: &["blackout off", "weather auto", "notify all The power is back on."] },
    EventDef { key: "gridlock", label: "Gridlock", blurb: "Every traffic light red", cost: 400, minutes: 3, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["traffic red 180", "notify all Hackers have taken over the traffic lights."], end: &["traffic normal 0"] },
    EventDef { key: "manhunt", label: "Manhunt", blurb: "3 stars on a player; bounties pay double", cost: 500, minutes: 5, target: true, price_x: 1.0, bounty_x: 2.0,
        start: &["wanted {t} +3", "alert {t} Citywide manhunt: every unit is looking for you.", "notify all Manhunt: {name} is wanted citywide."], end: &["notify all The manhunt is over."] },
    EventDef { key: "happyhour", label: "Happy hour", blurb: "Every hack costs half", cost: 300, minutes: 10, target: false, price_x: 0.5, bounty_x: 1.0, start: &[], end: &[] },
    EventDef { key: "supply", label: "Supply drop", blurb: "Four crates of armour and ammo come down across the map", cost: 400, minutes: 8, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["drop all 195 -934", "drop all -1600 -1050", "drop all 1700 3250", "drop all -275 6230", "notify all Supply crates are coming down: Legion Square, Del Perro Pier, Sandy Shores and Paleto Bay."], end: &[] },
    EventDef { key: "lockdown", label: "Lockdown", blurb: "The whole police force after one player: helicopter, roadblock and red lights", cost: 900, minutes: 4, target: true, price_x: 1.0, bounty_x: 1.5,
        start: &["wanted {t} +2", "traffic red 240", "heli {t} 240", "alert {t} The city is locked down. Every unit is on you.", "roadblock {t}", "notify all Lockdown: the police have closed the city to catch {name}."], end: &["traffic normal 0", "notify all The lockdown is over."] },
    EventDef { key: "uprising", label: "Machine uprising", blurb: "Every car in the city turns on the players", cost: 700, minutes: 2, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["traffic random 120", "swarm {p} 110", "notify all Every self-driving car in Los Santos has been hacked. Get off the road!"], end: &["traffic normal 0", "notify all The cars are themselves again."] },
    EventDef { key: "blizzard", label: "Blizzard", blurb: "Snow over all of San Andreas", cost: 300, minutes: 10, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["weather BLIZZARD", "notify all A blizzard has reached Los Santos."], end: &["weather auto"] },
    EventDef { key: "amnesty", label: "Amnesty", blurb: "Everybody's stars are cleared and everybody is healed", cost: 350, minutes: 1, target: false, price_x: 1.0, bounty_x: 1.0,
        start: &["wanted {p} 0", "heal {p}", "notify all Amnesty: the LSPD has wiped every record."], end: &[] },
];
pub fn event_def(key: &str) -> Option<&'static EventDef> { EVENTS.iter().find(|e| e.key == key) }
/// the server commands of an event with the target filled in; None when the target is missing
pub fn event_lines(e: &EventDef, target: Option<i64>, name: &str, everyone: &[i64]) -> Option<(Vec<String>, Vec<String>)> {
    if e.target && target.is_none() { return None; }
    let (t, n) = (target.map(|t| t.to_string()).unwrap_or_default(), cut(&clean_text(name), 24));
    let fill = |l: &[&str]| l.iter().flat_map(|l| {
        let l = l.replace("{t}", &t).replace("{name}", &n);
        if l.contains("{p}") { everyone.iter().map(|p| l.replace("{p}", &p.to_string())).collect() } else { vec![l] }
    }).collect();
    Some((fill(e.start), fill(e.end)))
}

/// putting things back costs nothing, needs no puzzle and has no daily limit
pub fn restoring(action: &str, value: &str) -> bool {
    matches!((action, value), ("traffic", "normal") | ("blackout", "off") | ("event", "stop") | ("mark", "clear") | ("time", "run")) || (action == "wanted" && !value.starts_with('+'))
}
pub fn base_price(action: &str, value: &str, prices: &HashMap<String, f64>) -> f64 {
    if action == "event" { return event_def(value).map_or(0.0, |e| e.cost as f64); }
    if restoring(action, value) { return 0.0; }
    let p = prices.get(action).copied().unwrap_or(0.0);
    if action == "wanted" { p * value.strip_prefix('+').and_then(|v| v.parse::<f64>().ok()).filter(|v| (1.0..=5.0).contains(v)).unwrap_or(0.0) } else { p }
}

#[derive(Clone)]
pub struct ActiveEvent { pub id: String, pub key: String, pub label: String, pub by: String, pub target_name: String, pub ends_at: i64, pub end: Vec<String>, pub price_x: f64, pub bounty_x: f64 }
struct Bounty { user: String, target: i64, deaths: i64, until: i64, reward: i64 }
pub struct Paid { pub user: String, pub target: i64, pub reward: i64 }
#[derive(Debug)]
pub struct Quote { pub price: i64, pub puzzle: Option<(String, u8)>, pub error: Option<String> }

pub struct Game {
    pub cfg: GameConfig,
    file: PathBuf,
    balances: Vec<(String, String, i64)>,    // lower-case name, name, credits (in the order they came)
    used: HashMap<(String, String, String), i64>,   // day, user, action -> uses
    bonus_day: HashMap<String, String>,
    seen: HashMap<String, i64>,
    bounties: Vec<Bounty>,
    recent: VecDeque<Value>,                 // the latest balance changes, for the control panel
    pub event: Option<ActiveEvent>,
    pub entries: usize,
    pub damaged: usize,
}

impl Game {
    pub fn load(cfg: GameConfig, file: PathBuf) -> Game {
        let mut g = Game { cfg, file, balances: vec![], used: HashMap::new(), bonus_day: HashMap::new(), seen: HashMap::new(), bounties: vec![], recent: VecDeque::new(), event: None, entries: 0, damaged: 0 };
        let mut whole = true;
        if let Ok(b) = std::fs::read(&g.file) {
            whole = b.last().map_or(true, |c| *c == b'\n');
            for l in String::from_utf8_lossy(&b).lines().filter(|l| !l.trim().is_empty()) {
                match serde_json::from_str::<Value>(l) { Ok(e) => { g.apply(&e); g.entries += 1; } Err(_) => g.damaged += 1 }
            }
        }
        if !whole { if let Ok(mut f) = std::fs::OpenOptions::new().append(true).open(&g.file) { let _ = f.write_all(b"\n"); } }   // a cut last line must not swallow the next one
        g
    }
    pub fn players(&self) -> usize { self.balances.len() }
    fn apply(&mut self, e: &Value) {
        match e.get("t").and_then(Value::as_str) {
            Some("event") => {
                self.event = Some(ActiveEvent { id: text(e, "id"), key: text(e, "key"), label: text(e, "label"), by: text(e, "by"), target_name: text(e, "targetName"), ends_at: whole(e, "endsAt").unwrap_or(0),
                    end: e["end"].as_array().map(|a| a.iter().filter_map(|x| x.as_str().map(String::from)).collect()).unwrap_or_default(), price_x: number(e, "priceX").unwrap_or(1.0), bounty_x: number(e, "bountyX").unwrap_or(1.0) });
                return;
            }
            Some("eventEnd") => { if self.event.as_ref().map_or(false, |v| v.id == text(e, "id")) { self.event = None; } return; }
            _ => {}
        }
        let user = text(e, "user");
        if user.is_empty() { return; }
        self.recent.push_back(e.clone());
        if self.recent.len() > 60 { self.recent.pop_front(); }
        let (k, delta, day) = (user.to_lowercase(), number(e, "delta").unwrap_or(0.0) as i64, text(e, "day"));
        match self.balances.iter_mut().find(|b| b.0 == k) { Some(b) => { b.1 = user; b.2 += delta; } None => self.balances.push((k.clone(), user, delta)) }
        if text(e, "why") == "daily" && !day.is_empty() { self.bonus_day.insert(k.clone(), day.clone()); }
        let action = text(e, "action");
        if !action.is_empty() && !day.is_empty() { *self.used.entry((day, k, action)).or_insert(0) += 1; }
    }
    /// one line, on disk before the change counts
    fn write(&mut self, e: Value) {
        let r = (|| -> std::io::Result<()> {
            if let Some(d) = self.file.parent() { std::fs::create_dir_all(d)?; }
            let mut f = std::fs::OpenOptions::new().create(true).append(true).open(&self.file)?;
            f.write_all((e.to_string() + "\n").as_bytes())?;
            f.sync_data()
        })();
        if let Err(x) = r { eprintln!("game: ledger {}: {x}", self.file.display()); }
        self.apply(&e);
    }
    fn credit(&mut self, user: &str, delta: i64, why: &str, extra: &[(&str, Value)]) {
        if why != "start" { self.ensure(user); }
        let mut e = json!({"at": iso_now(), "user": user, "delta": delta, "why": why});
        for (k, v) in extra { e[*k] = v.clone(); }
        self.write(e);
    }
    fn ensure(&mut self, user: &str) { let k = user.to_lowercase(); if !self.balances.iter().any(|b| b.0 == k) { self.credit(user, self.cfg.start_credits, "start", &[]); } }
    pub fn balance(&mut self, user: &str) -> i64 { self.ensure(user); let k = user.to_lowercase(); self.balances.iter().find(|b| b.0 == k).map_or(0, |b| b.2) }
    pub fn free(&self, role: Role) -> bool { role == Role::ADMIN && !self.cfg.admin_plays }
    /// a visit: counts for the income, and the first one of the day pays the daily bonus
    pub fn touch(&mut self, user: &str) {
        self.ensure(user);
        let (k, d) = (user.to_lowercase(), today());
        self.seen.insert(k.clone(), now_ms());
        if self.cfg.daily_bonus > 0 && self.bonus_day.get(&k) != Some(&d) { self.credit(user, self.cfg.daily_bonus, "daily", &[("day", json!(d))]); }
    }
    fn price_x(&self) -> f64 { self.event.as_ref().map_or(1.0, |e| e.price_x) }
    fn price(&self, action: &str, value: &str, role: Role) -> i64 {
        if self.free(role) { return 0; }
        let p = base_price(action, value, &self.cfg.prices);
        (if action == "event" { p } else { p * self.price_x() }).round() as i64
    }
    pub fn used_today(&self, user: &str, action: &str) -> i64 { self.used.get(&(today(), user.to_lowercase(), action.into())).copied().unwrap_or(0) }
    /// what an action needs before it may run: its price, maybe a puzzle; or why it cannot
    pub fn quote(&mut self, user: &str, role: Role, action: &str, value: &str) -> Quote {
        let price = self.price(action, value, role);
        let mut q = Quote { price, puzzle: None, error: None };
        if self.free(role) || restoring(action, value) { return q; }
        let have = self.balance(user);
        match self.cfg.daily.get(action) {
            Some(&l) if self.used_today(user, action) >= l => q.error = Some(format!("daily limit reached: {l} a day")),
            _ if price > have => q.error = Some(format!("not enough credits: {price} needed, {have} left")),
            _ => q.puzzle = self.cfg.puzzles.get(action).map(|r| (r.kind.clone(), r.level)),
        }
        q
    }
    /// the action ran: pay for it and count it
    pub fn charge(&mut self, user: &str, role: Role, action: &str, value: &str, price: i64) {
        if self.free(role) { return; }
        let counted = !restoring(action, value) && self.cfg.daily.contains_key(action);
        if price == 0 && !counted { return; }
        let extra = if counted { vec![("action", json!(action)), ("day", json!(today()))] } else { vec![] };
        self.credit(user, -price, action, &extra);
    }
    pub fn grant(&mut self, user: &str, amount: i64, by: &str) { self.credit(user, amount, &format!("grant by {by}"), &[]); }
    /// every minute: everyone with the page open (seen in the last 2 minutes) earns, while someone is in the world
    pub fn income(&mut self, someone_playing: bool) {
        if !someone_playing || self.cfg.income_per_minute <= 0 { return; }
        let now = now_ms();
        let who: Vec<String> = self.balances.iter().filter(|b| self.seen.get(&b.0).map_or(false, |t| now - t < 120000)).map(|b| b.1.clone()).collect();
        for w in who { self.credit(&w, self.cfg.income_per_minute, "income", &[]); }
    }
    /// DISPATCH bets that the police get their target
    pub fn add_bounty(&mut self, user: &str, target: i64, deaths: i64, price: i64) {
        if price <= 0 { return; }
        let reward = (price as f64 * self.cfg.bounty_rate * self.event.as_ref().map_or(1.0, |e| e.bounty_x)).round() as i64;
        self.bounties.push(Bounty { user: user.into(), target, deaths, until: now_ms() + self.cfg.bounty_minutes * 60000, reward });
    }
    /// with each telemetry update: a target who died pays; old bounties lapse. Returns the paid ones.
    pub fn check_bounties(&mut self, deaths_of: impl Fn(i64) -> Option<i64>) -> Vec<Paid> {
        if self.bounties.is_empty() { return vec![]; }
        let now = now_ms();
        let mut paid = vec![];
        self.bounties.retain(|b| {
            if deaths_of(b.target).map_or(false, |d| d > b.deaths) { paid.push(Paid { user: b.user.clone(), target: b.target, reward: b.reward }); return false; }
            b.until > now
        });
        for p in &paid { self.credit(&p.user, p.reward, "bounty", &[("target", json!(p.target))]); }
        paid
    }
    pub fn start_event(&mut self, e: &EventDef, by: &str, target: Option<i64>, target_name: &str, end: &[String]) -> ActiveEvent {
        let now = now_ms();
        self.write(json!({"at": iso_now(), "t": "event", "id": format!("{now:x}{}", e.key), "key": e.key, "label": e.label, "by": by, "target": target, "targetName": target_name,
            "startsAt": now, "endsAt": now + e.minutes * 60000, "end": end, "priceX": e.price_x, "bountyX": e.bounty_x}));
        self.event.clone().expect("the event just written")
    }
    pub fn end_event(&mut self) { if let Some(e) = &self.event { let id = e.id.clone(); self.write(json!({"at": iso_now(), "t": "eventEnd", "id": id})); } }
    pub fn recent(&self, n: usize) -> Vec<Value> { self.recent.iter().rev().take(n).cloned().collect() }
    pub fn public_event(&self) -> Value {
        self.event.as_ref().map_or(Value::Null, |e| json!({"key": e.key, "label": e.label, "by": e.by, "targetName": e.target_name, "endsAt": e.ends_at, "priceX": e.price_x, "bountyX": e.bounty_x}))
    }
    pub fn board(&self, role_of: impl Fn(&str) -> Option<Role>) -> Value {
        let mut v: Vec<_> = self.balances.iter().filter_map(|(k, n, c)| role_of(k).map(|r| (n, r, *c))).collect();
        v.sort_by_key(|x| -x.2);
        Value::Array(v.iter().take(10).map(|(n, r, c)| json!({"user": n, "role": r, "credits": c})).collect())
    }
    /// what the page shows the logged-in user
    pub fn status(&mut self, user: &str, role: Role, can: &[&str]) -> Map<String, Value> {
        let (mut prices, mut left) = (Map::new(), Map::new());
        let free = self.free(role);
        for a in can {
            let p = base_price(a, if *a == "wanted" { "+1" } else { "" }, &self.cfg.prices) * if *a == "event" { 1.0 } else { self.price_x() };
            prices.insert((*a).into(), json!(if free { 0 } else { p.round() as i64 }));
            if let Some(l) = self.cfg.daily.get(*a).filter(|_| !free) { left.insert((*a).into(), json!((l - self.used_today(user, a)).max(0))); }
        }
        let events: Vec<Value> = if can.contains(&"event") { EVENTS.iter().map(|e| json!({"key": e.key, "label": e.label, "blurb": e.blurb, "cost": if free { 0 } else { e.cost }, "minutes": e.minutes, "target": e.target})).collect() } else { vec![] };
        let puzzles: Vec<&&str> = can.iter().filter(|a| !free && self.cfg.puzzles.contains_key(**a)).collect();
        match json!({"credits": self.balance(user), "prices": prices, "left": left, "free": free, "puzzles": puzzles, "income": self.cfg.income_per_minute, "events": events}) { Value::Object(o) => o, _ => Map::new() }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use Role::*;
    fn fresh(over: Value) -> Game {
        let mut d = defaults();
        for (k, v) in over.as_object().unwrap() { d[k] = v.clone(); }
        Game::load(serde_json::from_value(d).unwrap(), std::env::temp_dir().join(format!("godeye-credits-{}.jsonl", random_hex(6))))
    }
    fn again(g: &Game) -> Game { Game::load(g.cfg.clone(), g.file.clone()) }
    #[test]
    fn prices() {
        let p = fresh(json!({})).cfg.prices;
        for (a, v, n) in [("traffic", "red", 50.0), ("alert", "", 100.0), ("wanted", "+1", 150.0), ("wanted", "+2", 300.0), ("roadblock", "", 250.0), ("blackout", "on", 500.0), ("event", "storm", 600.0)] { assert_eq!(base_price(a, v, &p), n, "{a} {v}"); }
        for (a, v) in [("traffic", "normal"), ("blackout", "off"), ("wanted", "0"), ("wanted", "-2")] { assert!(restoring(a, v)); assert_eq!(base_price(a, v, &p), 0.0); }
    }
    #[test]
    fn credits_and_limits() {
        let mut g = fresh(json!({}));
        assert_eq!(g.balance("Ana"), 500);
        g.touch("Ana"); g.touch("ana");
        assert_eq!(g.balance("Ana"), 750);
        let q = g.quote("Ana", HACKER, "blackout", "on");
        assert_eq!((q.price, q.puzzle.unwrap().0.as_str(), q.error.is_none()), (500, "route", true));
        g.charge("Ana", HACKER, "blackout", "on", 500);
        assert_eq!(g.balance("Ana"), 250);
        assert!(g.quote("Ana", HACKER, "blackout", "on").error.unwrap().contains("not enough credits"));
        assert!(g.quote("Ana", HACKER, "blackout", "off").error.is_none());
        let mut g = fresh(json!({"startCredits": 100000}));
        for _ in 0..3 { assert!(g.quote("Bo", HACKER, "blackout", "on").error.is_none()); g.charge("Bo", HACKER, "blackout", "on", 500); }
        assert!(g.quote("Bo", HACKER, "blackout", "on").error.unwrap().contains("daily limit"));
        g.charge("Bo", HACKER, "blackout", "off", 0);
        assert_eq!((g.used_today("Bo", "blackout"), g.used_today("Other", "blackout")), (3, 0));
        assert_eq!(fresh(json!({})).quote("Root", ADMIN, "roadblock", "").price, 250);
        let q = fresh(json!({"adminPlays": false})).quote("Root", ADMIN, "roadblock", "");
        assert!(q.price == 0 && q.puzzle.is_none());
    }
    #[test]
    fn the_ledger_survives_a_restart_and_a_cut_line() {
        let mut g = fresh(json!({}));
        g.touch("Cy"); g.charge("Cy", DISPATCH, "alert", "", 100); g.grant("Cy", 40, "Root");
        std::fs::OpenOptions::new().append(true).open(&g.file).unwrap().write_all(br#"{"at":"2026-10-23T14:02:18Z","user":"Cy","del"#).unwrap();
        let mut g2 = again(&g);
        assert_eq!((g2.balance("Cy"), g2.used_today("Cy", "alert"), g2.damaged), (690, 1, 1));
        g2.touch("Cy"); g2.grant("Cy", 10, "Root");
        assert_eq!(again(&g2).balance("Cy"), 700);
    }
    #[test]
    fn income_bounties_events() {
        let mut g = fresh(json!({"dailyBonus": 0}));
        g.touch("Di"); g.income(false); assert_eq!(g.balance("Di"), 500);
        g.income(true); assert_eq!(g.balance("Di"), 510);
        g.add_bounty("Ed", 7, 2, 300);
        assert!(g.check_bounties(|_| Some(2)).is_empty());
        assert_eq!(g.check_bounties(|id| (id == 7).then_some(3))[0].reward, 450);
        assert_eq!(g.balance("Ed"), 950);
        assert!(g.check_bounties(|_| Some(9)).is_empty());
        let m = event_def("manhunt").unwrap();
        assert!(event_lines(m, None, "", &[]).is_none());
        assert_eq!(event_lines(event_def("amnesty").unwrap(), None, "", &[2, 5]).unwrap().0[..4], ["wanted 2 0", "wanted 5 0", "heal 2", "heal 5"]);
        for e in &EVENTS { assert!(e.key.len() <= 16 && EVENTS.iter().filter(|x| x.key == e.key).count() == 1); }
        let l = event_lines(m, Some(3), "Alex\nweather SNOW", &[]).unwrap().0;
        assert!(l[0] == "wanted 3 +3" && l.iter().all(|x| !x.contains('\n')));
        g.start_event(event_def("happyhour").unwrap(), "Op", None, "", &[]);
        assert_eq!(g.quote("Fa", HACKER, "blackout", "on").price, 250);
        let mut g2 = again(&g);
        assert_eq!(g2.event.as_ref().unwrap().key, "happyhour");
        g2.end_event();
        assert!(again(&g2).event.is_none());
    }
}
