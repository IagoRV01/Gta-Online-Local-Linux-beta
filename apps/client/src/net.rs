//! How each server is, asked from time to time without coming in: over the invite's link, or GodEye's page on this network.
use crate::{game, model::Server};
use gta_link::join::{Link, Peek};
use serde_json::Value;
use std::{collections::HashMap, path::PathBuf, sync::{Arc, Mutex}, time::{Duration, Instant}};
use tokio::io::{AsyncReadExt, AsyncWriteExt};

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum How { Asking, On, Off, Refused }
#[derive(Clone, Debug)]
pub struct Status { pub how: How, pub info: Value, pub ms: u32, pub direct: bool, pub why: String }
#[derive(Default)]
struct Shared { seen: HashMap<String, Status>, want: Vec<(String, Server)>, web: Option<(String, u16)>, web_error: String, opening: bool }
#[derive(Clone)]
pub struct Net { rt: Arc<tokio::runtime::Runtime>, s: Arc<Mutex<Shared>>, poke: Arc<tokio::sync::Notify>, dir: PathBuf, link: Arc<tokio::sync::Mutex<Option<Link>>> }

/// the servers' key in here: the code changes when the host renews it, so the whole of it counts
pub fn key(s: &Server) -> String { if s.invite() { s.code.clone() } else { s.address.clone() } }
impl Net {
    pub fn new(dir: PathBuf) -> Net {
        let rt = Arc::new(tokio::runtime::Builder::new_multi_thread().worker_threads(2).enable_all().build().expect("a runtime"));
        let n = Net { rt, s: Default::default(), poke: Default::default(), dir, link: Default::default() };
        let me = n.clone();
        n.rt.spawn(async move {
            let mut peek: Option<Peek> = None;
            loop {
                let list = me.s.lock().unwrap().want.clone();
                if peek.is_none() && list.iter().any(|s| s.1.invite()) { peek = Peek::new(me.dir.join("launcher.key")).await.ok(); }
                let jobs: Vec<_> = list.into_iter().map(|(k, s)| { let (me, peek) = (me.clone(), peek.clone()); tokio::spawn(async move { let r = ask(&s, peek).await; me.s.lock().unwrap().seen.insert(k, r); }) }).collect();
                for j in jobs { let _ = j.await; }
                tokio::select! { _ = tokio::time::sleep(Duration::from_secs(10)) => {}, _ = me.poke.notified() => {} }
            }
        });
        n
    }
    pub fn watch(&self, l: &[Server]) {
        let want: Vec<_> = l.iter().map(|s| (key(s), s.clone())).collect();
        let mut g = self.s.lock().unwrap();
        let new = want.iter().any(|w| g.want.iter().all(|o| o.0 != w.0));
        g.want = want;
        drop(g);
        if new { self.poke.notify_one(); }
    }
    pub fn of(&self, s: &Server) -> Status { self.s.lock().unwrap().seen.get(&key(s)).cloned().unwrap_or(Status { how: How::Asking, info: Value::Null, ms: 0, direct: false, why: String::new() }) }
    /// a server's GodEye in the browser: on this network its own page; over the internet the link brings it to this PC
    pub fn godeye(&self, s: &Server, name: &str) {
        if !s.invite() { if let Some((h, _)) = game::split_address(&s.address) { glo_ui::open(&format!("http://{h}:9999/")); } return; }
        let (me, code, name) = (self.clone(), s.code.clone(), name.to_string());
        { let mut g = self.s.lock().unwrap(); if g.opening { return; } g.opening = true; }
        self.rt.spawn(async move {
            let mut l = me.link.lock().await;
            let have = me.s.lock().unwrap().web.clone().filter(|w| w.0 == code);
            let r = match have {
                Some((_, p)) => Ok(p),
                None => {
                    if let Some(old) = l.take() { old.stop().await; }
                    match Link::start(&code, &name, me.dir.join("launcher-map.key"), 9999).await { Ok(k) => { let p = k.status().web_port; *l = Some(k); Ok(p) } Err(e) => Err(e) }
                }
            };
            let mut g = me.s.lock().unwrap();
            g.opening = false;
            match r { Ok(p) => { g.web = Some((code, p)); g.web_error.clear(); if std::env::var_os("GLO_HOME").is_none() { glo_ui::open(&format!("http://127.0.0.1:{p}/")); } } Err(e) => g.web_error = e }
        });
    }
    pub fn web_error(&self) -> Option<String> { let mut g = self.s.lock().unwrap(); (!g.web_error.is_empty()).then(|| std::mem::take(&mut g.web_error)) }
}
async fn ask(s: &Server, peek: Option<Peek>) -> Status {
    let mut r = Status { how: How::Off, info: Value::Null, ms: 0, direct: false, why: String::new() };
    if s.invite() {
        let Some(p) = peek else { return r };
        match p.ask(&s.code, "launcher").await {
            Ok(x) => { r.info = serde_json::from_str(&x.info).unwrap_or(Value::Null); r.how = How::On; r.ms = x.rtt; r.direct = x.direct; }
            Err((no, why)) => { if no { r.how = How::Refused; } r.why = why; }
        }
    } else if let Some((h, _)) = game::split_address(&s.address) {
        let t = Instant::now();
        let get = async {
            let mut c = tokio::net::TcpStream::connect((h.as_str(), web_port())).await.ok()?;
            r.ms = t.elapsed().as_millis() as u32;
            c.write_all(format!("GET /api/info HTTP/1.0\r\nHost: {h}:{}\r\nConnection: close\r\n\r\n", web_port()).as_bytes()).await.ok()?;
            let mut b = vec![];
            c.take(256 * 1024).read_to_end(&mut b).await.ok()?;
            let b = String::from_utf8_lossy(&b).into_owned();
            let (head, body) = b.split_once("\r\n\r\n")?;
            Some(if head.contains(" 200") { serde_json::from_str(body).unwrap_or(Value::Null) } else { Value::Null })
        };
        if let Ok(Some(v)) = tokio::time::timeout(Duration::from_secs(4), get).await { r.how = How::On; r.info = v; r.direct = true; }
    }
    if r.how == How::Off && !s.invite() {   // no page there: a host may run the game server alone
        if let Some((h, p)) = game::split_address(&s.address) { let t = Instant::now(); if knock(&h, p).await { r.how = How::On; r.direct = true; r.ms = t.elapsed().as_millis() as u32; r.info = serde_json::json!({"mute": true}); } }
    }
    // the machine answers but the game server on it is off
    if r.how == How::On && r.info["online"] == false { r.how = How::Off; r.why = glo_ui::t("The PC is on, the game server is not.", "El PC está encendido, pero el servidor del juego no.").into(); }
    r
}
fn web_port() -> u16 { std::env::var("GLO_WEB").ok().and_then(|p| p.parse().ok()).unwrap_or(9999) }

/// Is a game server on that port? The first step of ENet's hello, taken back at once so it holds no place there.
async fn knock(host: &str, port: u16) -> bool {
    let go = async {
        let u = tokio::net::UdpSocket::bind("0.0.0.0:0").await.ok()?;
        u.connect((host, port)).await.ok()?;
        let mut m = vec![0x8F, 0xFF, 0, 0, 0x82, 0xFF, 0, 1, 0, 0, 0xFF, 0xFF];   // to nobody yet, with a time; connect, reliable, number 1; our place 0, no session
        for v in [1400u32, 65536, 3, 0, 0, 5000, 2, 2, std::process::id() ^ 0x5EED, 0] { m.extend(v.to_be_bytes()); }
        u.send(&m).await.ok()?;
        let mut b = [0u8; 1500];
        loop {
            let n = u.recv(&mut b).await.ok()?;
            let mut at = if b[0] & 0x80 != 0 { 4 } else { 2 };
            while at + 8 <= n {
                match b[at] & 15 {
                    1 => at += 8,
                    3 => {   // it says yes: which place it gave us, given back
                        let peer = u16::from_be_bytes([b[at + 4], b[at + 5]]) & 0xFFF | (b[at + 7] as u16 & 3) << 12 | 0x8000;
                        let p = peer.to_be_bytes();
                        let _ = u.send(&[p[0], p[1], 0, 0, 0x84, 0xFF, 0, 2, 0, 0, 0, 0]).await;
                        return Some(());
                    }
                    _ => break,
                }
            }
        }
    };
    tokio::time::timeout(Duration::from_millis(1500), go).await.ok().flatten().is_some()
}
#[cfg(test)]
mod tests {
    /// with a server at hand: KNOCK=127.0.0.1:4494 cargo test -- knock; many times over, as its places are few
    #[test]
    fn knock() {
        let Ok(a) = std::env::var("KNOCK") else { return };
        let (h, p) = a.split_once(':').unwrap();
        tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap().block_on(async {
            for i in 0..80 { assert!(super::knock(h, p.parse().unwrap()).await, "try {i}"); }
            assert!(!super::knock(h, 9).await);
        });
    }
}
