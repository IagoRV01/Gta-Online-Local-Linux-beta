//! GodEye hacking minigames. A fictional puzzle stands between some actions and the game: the server makes it, keeps the
//! answer and checks what the browser sends back. Each is single-use, timed, and bound to one user and one exact action.
use crate::util::*;
use serde::Deserialize;
use serde_json::{json, Value};
use std::collections::{BTreeSet, HashMap, HashSet, VecDeque};

#[derive(Clone, Deserialize)]
pub struct Rule { pub kind: String, pub level: u8 }

enum Answer { Number(i64), Route(Route), Cells(Vec<i64>) }
struct Route { w: i64, h: i64, links: BTreeSet<(i64, i64)>, order: Vec<(i64, i64)>, locked: Vec<i64>, start: i64, end: i64 }
struct Pending { user: String, key: String, expires: i64, answer: Answer }

fn sequence(level: u8) -> (Vec<i64>, usize, Vec<i64>) {   // the terms, which one is hidden, the options
    const N: usize = 5;
    let r = |a, b| rand_range(a, b);
    let mut s: Vec<i64>;
    match (level, r(0, 3)) {
        (1, _) => { let (a, k) = (r(1, 20), r(2, 10)); s = (0..N as i64).map(|i| a + k * i).collect(); }
        (2, 0) => { let (p, q) = (r(2, 8), r(2, 8)); s = vec![r(1, 15)]; for i in 1..N { s.push(s[i - 1] + if i % 2 == 1 { p } else { q }); } }
        (2, 1) => { let m = r(2, 4); s = vec![r(1, 6)]; for i in 1..N { s.push(s[i - 1] * m); } }
        (2, _) => { let d = r(1, 5); s = vec![r(1, 10)]; for i in 1..N { s.push(s[i - 1] + d * i as i64); } }
        (_, 0) => { s = vec![r(1, 6), r(2, 9)]; for i in 2..N { s.push(s[i - 1] + s[i - 2]); } }
        (_, 1) => { let (m, c) = (r(2, 4), r(-3, 4)); s = vec![r(2, 6)]; for i in 1..N { s.push(s[i - 1] * m + c); } }
        _ => { let o = r(0, 9); s = (0..N as i64).map(|i| (i + 2) * (i + 2) + o).collect(); }
    }
    let hole = if level == 3 { r(1, N as i64) as usize } else { N - 1 };
    let answer = s[hole];
    let mut opts = BTreeSet::from([answer]);
    for d in [1, -1, 2, -2, 3, 5, -5, 10, -4, 4] {
        if opts.len() >= 4 { break; }
        let v = answer + d * if r(0, 2) == 1 { 1 } else { r(1, 4) };
        if v >= 0 { opts.insert(v); }
    }
    let mut v = answer + 7;
    while opts.len() < 4 { opts.insert(v); v += 1; }
    (s, hole, opts.into_iter().collect())
}

fn neighbours(c: i64, w: i64, h: i64) -> Vec<i64> {
    let (x, y) = (c % w, c / w);
    let mut o = Vec::with_capacity(4);
    if x > 0 { o.push(c - 1); }
    if x < w - 1 { o.push(c + 1); }
    if y > 0 { o.push(c - w); }
    if y < h - 1 { o.push(c + w); }
    o
}
fn link(a: i64, b: i64) -> (i64, i64) { (a.min(b), a.max(b)) }
fn shortest(p: &Route) -> i64 {
    let mut dist = HashMap::from([(p.start, 0)]);
    let mut q = VecDeque::from([p.start]);
    while let Some(c) = q.pop_front() {
        if c == p.end { return dist[&c]; }
        for x in neighbours(c, p.w, p.h) {
            if dist.contains_key(&x) || p.locked.contains(&x) || !p.links.contains(&link(c, x)) { continue; }
            dist.insert(x, dist[&c] + 1); q.push_back(x);
        }
    }
    -1
}
fn route(level: u8) -> Route {   // click a path of linked nodes from IN (left) to OUT (right), around the locked ones
    let (w, h) = (if level == 1 { 4 } else { 5 }, if level == 3 { 5 } else { 4 });
    loop {
        let mut p = Route { w, h, links: BTreeSet::new(), order: vec![], locked: vec![], start: rand_range(0, h) * w, end: rand_range(0, h) * w + w - 1 };
        let mut add = |a, b| { let k = link(a, b); if p.links.insert(k) { p.order.push(k); } };
        // a random spanning tree (every node reachable), then a few extra links
        let (mut seen, mut stack) = (HashSet::from([0]), vec![0]);
        while let Some(&c) = stack.last() {
            let nb: Vec<i64> = neighbours(c, w, h).into_iter().filter(|x| !seen.contains(x)).collect();
            if nb.is_empty() { stack.pop(); continue; }
            let x = nb[rand_range(0, nb.len() as i64) as usize];
            add(c, x); seen.insert(x); stack.push(x);
        }
        for _ in 0..(w * h + 2) / 3 { let a = rand_range(0, w * h); let nb = neighbours(a, w, h); add(a, nb[rand_range(0, nb.len() as i64) as usize]); }
        for _ in 0..=level { let c = rand_range(0, w * h); if c != p.start && c != p.end && !p.locked.contains(&c) { p.locked.push(c); } }
        if shortest(&p) >= w { return p; }   // there is a way through, and not a trivial one
    }
}
fn route_ok(path: &Value, p: &Route) -> bool {
    let Some(path) = path.as_array().filter(|a| (2..=64).contains(&a.len())) else { return false };
    let Some(path) = path.iter().map(Value::as_i64).collect::<Option<Vec<i64>>>() else { return false };
    let mut used = HashSet::new();
    path[0] == p.start && path[path.len() - 1] == p.end && path.iter().all(|c| !p.locked.contains(c) && used.insert(*c)) && path.windows(2).all(|w| p.links.contains(&link(w[0], w[1])))
}

/// cells of a 4 x 4 board that light up one after another; the answer is the same cells in the same order
fn memory(level: u8) -> Vec<i64> {
    let mut v: Vec<i64> = vec![];
    while v.len() < 3 + level.min(4) as usize { let c = rand_range(0, 16); if v.last() != Some(&c) { v.push(c); } }
    v
}
/// a board of hex pairs with a short code hidden once in a row: (width, board, code, where it starts)
fn scan(level: u8) -> (i64, Vec<String>, Vec<String>, i64) {
    let (w, h, n) = (if level == 1 { 7 } else { 9 }, 5 + level.min(3) as i64, 3usize);
    let pool: Vec<String> = (0..if level == 1 { 14 } else { 9 }).map(|_| format!("{:02X}", rand_range(16, 256))).collect();   // few different pairs: look-alikes everywhere
    let pick = || pool[rand_range(0, pool.len() as i64) as usize].clone();
    loop {
        let g: Vec<String> = (0..w * h).map(|_| pick()).collect();
        let at = rand_range(0, h) * w + rand_range(0, w - n as i64 + 1);
        let code = g[at as usize..at as usize + n].to_vec();
        let same = (0..w * h).filter(|i| i % w + n as i64 <= w && g[*i as usize..*i as usize + n] == code[..]).count();
        if same == 1 { return (w, g, code, at); }
    }
}

#[derive(Default)]
pub struct Puzzles { pending: HashMap<String, Pending> }
impl Puzzles {
    /// a new puzzle for `user` to unlock `key` (the exact action); it replaces any open one of theirs
    pub fn make(&mut self, user: &str, key: &str, rule: &Rule) -> Value {
        let now = now_ms();
        self.pending.retain(|_, p| p.expires >= now && p.user != user);
        let id = random_hex(12);
        let seconds = match rule.level { 1 => 20, 3 => 30, _ => 25 };
        let pick = |t: [&str; 3]| t[rand_range(0, 3) as usize].to_string();
        let kind = if rule.kind == "any" { ["sequence", "route", "memory", "scan"][rand_range(0, 4) as usize] } else { rule.kind.as_str() };
        let (view, answer) = if kind == "memory" {
            let c = memory(rule.level);
            (json!({"id": id, "seconds": seconds, "kind": "memory", "title": pick(["IGNITION KEY", "SIGNAL PATTERN", "RADIO HANDSHAKE"]), "w": 4, "h": 4, "cells": c}), Answer::Cells(c))
        } else if kind == "scan" {
            let (w, g, code, at) = scan(rule.level);
            (json!({"id": id, "seconds": seconds, "kind": "scan", "title": pick(["MEMORY DUMP", "ECU FIRMWARE", "DISPATCH LOG"]), "w": w, "cells": g, "code": code}), Answer::Number(at))
        } else if kind == "route" {
            let r = route(rule.level);
            (json!({"id": id, "seconds": seconds, "kind": "route", "title": pick(["TRAFFIC GRID", "POWER GRID", "SIGNAL ROUTER"]), "w": r.w, "h": r.h, "links": r.order, "locked": r.locked, "start": r.start, "end": r.end}), Answer::Route(r))
        } else {
            let (s, hole, options) = sequence(rule.level);
            let terms: Vec<Option<i64>> = s.iter().enumerate().map(|(i, v)| (i != hole).then_some(*v)).collect();
            (json!({"id": id, "seconds": seconds, "kind": "sequence", "title": pick(["POLICE NETWORK", "DISPATCH RELAY", "CCTV UPLINK"]), "terms": terms, "options": options}), Answer::Number(s[hole]))
        };
        // a little slack for the round trip; the browser shows `seconds`
        self.pending.insert(id, Pending { user: user.into(), key: key.into(), expires: now + (seconds + 3) * 1000, answer });
        view
    }
    /// "ok" | "wrong" | "expired" | "unknown": a puzzle is used up by any answer
    pub fn solve(&mut self, user: &str, key: &str, id: &str, answer: &Value) -> &'static str {
        if !self.pending.get(id).map_or(false, |p| p.user == user && p.key == key) { return "unknown"; }
        let p = self.pending.remove(id).unwrap();
        if p.expires < now_ms() { return "expired"; }
        let ok = match &p.answer {
            Answer::Number(n) => number(&json!({"a": answer}), "a") == Some(*n as f64),
            Answer::Route(r) => route_ok(answer, r),
            Answer::Cells(c) => answer.as_array().map_or(false, |a| a.len() == c.len() && a.iter().zip(c).all(|(x, y)| x.as_i64() == Some(*y))),
        };
        if ok { "ok" } else { "wrong" }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn sequences() {
        let mut p = Puzzles::default();
        for i in 0..300 {
            let v = p.make("Gu", "traffic red 120", &Rule { kind: "sequence".into(), level: (i % 3 + 1) as u8 });
            assert_eq!(v["terms"].as_array().unwrap().iter().filter(|t| t.is_null()).count(), 1);
            let o = v["options"].as_array().unwrap();
            assert_eq!(o.len(), 4);
            let id = v["id"].as_str().unwrap();
            let r: Vec<_> = o.iter().map(|x| p.solve("Gu", "traffic red 120", id, x)).collect();
            assert!(r[1..].iter().all(|x| *x == "unknown"), "the first answer uses it up");
        }
        let v = p.make("Ha", "x", &Rule { kind: "sequence".into(), level: 1 });
        let t: Vec<i64> = v["terms"].as_array().unwrap().iter().filter_map(Value::as_i64).collect();
        let a = t[3] + t[1] - t[0];
        let id = v["id"].as_str().unwrap();
        assert_eq!(p.solve("Other", "x", id, &json!(a)), "unknown");
        assert_eq!(p.solve("Ha", "y", id, &json!(a)), "unknown");
        assert_eq!(p.solve("Ha", "x", id, &json!(a)), "ok");
    }
    #[test]
    fn memory_and_scan() {
        let mut p = Puzzles::default();
        for i in 0..200 {
            let r = |k: &str| Rule { kind: k.into(), level: (i % 3 + 1) as u8 };
            let v = p.make("Gu", "k", &r("memory"));
            let id = v["id"].as_str().unwrap().to_string();
            let mut wrong = v["cells"].as_array().unwrap().clone(); wrong.pop();
            if i % 2 == 0 { assert_eq!(p.solve("Gu", "k", &id, &v["cells"]), "ok"); } else { assert_eq!(p.solve("Gu", "k", &id, &json!(wrong)), "wrong"); }
            let v = p.make("Gu", "k", &r("scan"));
            let (w, g, c) = (v["w"].as_i64().unwrap() as usize, v["cells"].as_array().unwrap(), v["code"].as_array().unwrap());
            let at: Vec<usize> = (0..g.len()).filter(|i| i % w + c.len() <= w && g[*i..*i + c.len()] == c[..]).collect();
            assert_eq!(at.len(), 1);
            assert_eq!(p.solve("Gu", "k", v["id"].as_str().unwrap(), &json!(at[0])), "ok");
            assert!(p.make("Gu", "k", &r("any"))["id"].is_string());
        }
    }
    #[test]
    fn routes_have_a_way_and_only_real_paths_count() {
        for i in 0..200 {
            let p = route(i % 3 + 1);
            let mut prev = HashMap::from([(p.start, -1)]);
            let mut q = VecDeque::from([p.start]);
            while let Some(c) = q.pop_front() { for &(a, b) in &p.links { let x = if a == c { b } else if b == c { a } else { continue }; if !prev.contains_key(&x) && !p.locked.contains(&x) { prev.insert(x, c); q.push_back(x); } } }
            let mut path = vec![]; let mut c = p.end;
            while c != -1 { path.insert(0, c); c = prev[&c]; }
            assert!(route_ok(&json!(path), &p));
            assert!(!route_ok(&json!([p.start, p.end]), &p));
            let mut back = path.clone(); back.push(path[path.len() - 2]);
            assert!(!route_ok(&json!(back), &p) && !route_ok(&json!("x"), &p));
        }
    }
}
