//! The host's side: lets in who has the invite, and gives each friend its own UDP socket towards the game server.
use crate::{code::Invite, *};
use iroh::{endpoint::{Connection, RecvStream, SendStream, VarInt}, Endpoint, EndpointId};
use std::{collections::HashMap, net::SocketAddr, path::PathBuf, sync::{atomic::{AtomicU64, Ordering::Relaxed}, Arc, Mutex}, time::{Duration, Instant}};
use tokio::net::UdpSocket;

/// a friend's TCP connection to GodEye, and whose it is
pub type Web = tokio::io::Join<RecvStream, SendStream>;
pub type WebHandler = Arc<dyn Fn(Web, Who) + Send + Sync>;
pub type Log = Arc<dyn Fn(&str) + Send + Sync>;
/// what a launcher is told about the server (JSON); the text is the asker's name
pub type InfoHandler = Arc<dyn Fn(&str) -> String + Send + Sync>;
#[derive(Clone, Debug)]
pub struct Who { pub name: String, pub id: String }
/// a line of the friends list
#[derive(Clone, Debug)]
pub struct Peer { pub name: String, pub id: String, pub rtt: u32, pub direct: bool, pub seconds: u64, pub up: u64, pub down: u64, pub game_port: u16 }

struct Live { who: Who, conn: Connection, since: Instant, port: u16, up: AtomicU64, down: AtomicU64 }
struct Inner { file: PathBuf, ep: Endpoint, game: SocketAddr, web: WebHandler, info: InfoHandler, log: Log, state: Mutex<State> }
#[derive(Default)]
struct State { secret: [u8; 10], banned: Vec<(String, String)>, live: HashMap<usize, Arc<Live>>, fails: Vec<Instant> }
#[derive(Clone)]
pub struct Host(Arc<Inner>);

const MAX_PEERS: usize = 32;
const MAX_WEB: u32 = 64;

/// a name fit for a list and a log
fn clean(n: &[u8]) -> String {
    let s: String = String::from_utf8_lossy(n).chars().filter(|c| c.is_alphanumeric() || " _.-".contains(*c)).take(24).collect();
    if s.trim().is_empty() { "friend".into() } else { s.trim().into() }
}

impl Host {
    /// `dir`: where link.key (this PC's identity) and link.txt (the secret and the bans) are kept. Never share link.key.
    pub async fn start(dir: PathBuf, game: SocketAddr, web: WebHandler, info: InfoHandler, log: Log) -> Result<Host, String> {
        let key = key_file(&dir.join("link.key")).map_err(|e| format!("link.key: {e}"))?;
        let mut st = State { secret: random(), ..Default::default() };
        let file = dir.join("link.txt");
        let mut known = false;
        for l in std::fs::read_to_string(&file).unwrap_or_default().lines() {
            match l.split_once('=') {
                Some(("secret", v)) => if let Some(s) = unhex(v) { st.secret = s; known = true; },
                Some(("ban", v)) => { let (id, n) = v.split_once(' ').unwrap_or((v, "")); st.banned.push((id.into(), n.into())); }
                _ => {}
            }
        }
        let ep = endpoint(key, MAX_WEB).alpns(vec![ALPN.to_vec(), ALPN_INFO.to_vec()]).bind().await.map_err(|e| format!("link: {e}"))?;
        let h = Host(Arc::new(Inner { file, ep, game, web, info, log, state: Mutex::new(st) }));
        if !known { h.save(); }
        let me = h.clone();
        tokio::spawn(async move { me.accept().await });
        Ok(h)
    }
    fn state(&self) -> std::sync::MutexGuard<'_, State> { self.0.state.lock().unwrap_or_else(|e| e.into_inner()) }
    fn save(&self) {
        let st = self.state();
        let mut t = format!("secret={}\n", hex(&st.secret));
        for (id, n) in &st.banned { t += &format!("ban={id} {n}\n"); }
        drop(st);
        if let Err(e) = std::fs::write(&self.0.file, t) { (self.0.log)(&format!("link.txt: {e}")); }
    }
    pub fn code(&self) -> String { Invite { host: self.0.ep.id(), secret: self.state().secret }.to_string() }
    /// connected to a relay: friends can find this PC
    pub async fn online(&self, wait: Duration) -> bool { tokio::time::timeout(wait, self.0.ep.online()).await.is_ok() }
    /// a new code; the old one stops working and everybody has to come in again
    pub fn renew(&self) -> String {
        let old: Vec<_> = { let mut st = self.state(); st.secret = random(); st.live.drain().map(|x| x.1).collect() };
        for l in old { l.conn.close(VarInt::from_u32(CLOSE_BAD_CODE), b"the invite was renewed"); }
        self.save();
        self.code()
    }
    pub fn peers(&self) -> Vec<Peer> {
        let mut v: Vec<Peer> = self.state().live.values().map(|l| {
            let (rtt, direct) = path_of(&l.conn);
            Peer { name: l.who.name.clone(), id: l.who.id.clone(), rtt, direct, seconds: l.since.elapsed().as_secs(), up: l.up.load(Relaxed), down: l.down.load(Relaxed), game_port: l.port }
        }).collect();
        v.sort_by(|a, b| (&a.name, a.game_port).cmp(&(&b.name, b.game_port)));
        v
    }
    pub fn bans(&self) -> Vec<(String, String)> { self.state().banned.clone() }
    pub fn unban(&self, id: &str) { self.state().banned.retain(|b| b.0 != id); self.save(); }
    /// out now; with `ban`, that PC never gets in again, whatever its code
    pub fn kick(&self, id: &str, ban: bool) -> bool {
        let mut st = self.state();
        let out: Vec<_> = st.live.values().filter(|l| l.who.id == id).cloned().collect();
        if ban && !st.banned.iter().any(|b| b.0 == id) { st.banned.push((id.into(), out.first().map(|l| l.who.name.clone()).unwrap_or_default())); }
        drop(st);
        for l in &out { l.conn.close(VarInt::from_u32(if ban { CLOSE_BANNED } else { CLOSE_KICKED }), if ban { b"banned" } else { b"kicked" }); }
        if ban { self.save(); }
        !out.is_empty() || ban
    }
    pub async fn stop(&self) { self.0.ep.close().await; }

    async fn accept(self) {
        while let Some(inc) = self.0.ep.accept().await {
            let me = self.clone();
            tokio::spawn(async move {
                let Ok(acc) = inc.accept() else { return };
                let Ok(Ok(conn)) = tokio::time::timeout(Duration::from_secs(15), acc).await else { return };
                if let Err(e) = me.serve(conn).await { (me.0.log)(&format!("link: {e}")); }
            });
        }
    }
    fn refuse(&self, c: &Connection, why: u32, text: &str) -> Result<(), String> { c.close(VarInt::from_u32(why), text.as_bytes()); Err(format!("refused {}: {text}", short(c.remote_id()))) }

    async fn serve(&self, conn: Connection) -> Result<(), String> {
        let id = conn.remote_id().to_string();
        if self.state().banned.iter().any(|b| b.0 == id) { return self.refuse(&conn, CLOSE_BANNED, "banned"); }
        // the hello, within 8 s: GLINK1, the secret, the friend's name
        let hello = async {
            let (tx, mut rx) = conn.accept_bi().await.map_err(|e| e.to_string())?;
            let mut b = [0u8; 17];
            rx.read_exact(&mut b).await.map_err(|e| e.to_string())?;
            let mut n = vec![0u8; b[16].min(64) as usize];
            rx.read_exact(&mut n).await.map_err(|e| e.to_string())?;
            Ok::<_, String>((tx, b, n))
        };
        let (mut tx, b, name) = tokio::time::timeout(Duration::from_secs(8), hello).await.map_err(|_| format!("{}: no hello", short(conn.remote_id())))??;
        let bad = { let st = self.state(); b[6..16].iter().zip(st.secret).fold(b[..6] != HELLO[..], |bad, (x, y)| bad | (*x != y)) };   // (every byte is looked at: no timing hints)
        if bad {
            let many = { let mut st = self.state(); st.fails.retain(|t| t.elapsed() < Duration::from_secs(60)); st.fails.push(Instant::now()); st.fails.len() };
            tokio::time::sleep(Duration::from_millis(if many > 20 { 5000 } else { 500 })).await;
            return self.refuse(&conn, CLOSE_BAD_CODE, "the invite code is not valid any more");
        }
        if conn.alpn() == ALPN_INFO {
            let t = (self.0.info)(&clean(&name));
            let t = if t.len() > MAX_INFO { "{}" } else { t.as_str() };
            if tx.write_all(t.as_bytes()).await.is_ok() && tx.finish().is_ok() { let _ = tokio::time::timeout(Duration::from_secs(5), conn.closed()).await; }
            return Ok(());
        }
        let udp = UdpSocket::bind(("127.0.0.1", 0)).await.map_err(|e| e.to_string())?;
        udp.connect(self.0.game).await.map_err(|e| e.to_string())?;
        let who = Who { name: clean(&name), id };
        let live = Arc::new(Live { who: who.clone(), conn: conn.clone(), since: Instant::now(), port: udp.local_addr().map(|a| a.port()).unwrap_or(0), up: 0.into(), down: 0.into() });
        let slot = Arc::as_ptr(&live) as usize;
        let full = { let mut st = self.state(); if st.live.len() >= MAX_PEERS { true } else { st.live.insert(slot, live.clone()); false } };
        if full { return self.refuse(&conn, CLOSE_FULL, "the server is full"); }
        let r = async { tx.write_all(b"OK").await.map_err(|e| e.to_string())?; tx.finish().map_err(|e| e.to_string()) }.await;
        (self.0.log)(&format!("link: {} is in ({})", who.name, short(conn.remote_id())));
        let end = match r { Ok(()) => self.carry(&conn, &udp, &live).await, Err(e) => e };
        self.state().live.remove(&slot);
        (self.0.log)(&format!("link: {} left ({end})", who.name));
        Ok(())
    }
    /// until the link closes
    async fn carry(&self, conn: &Connection, udp: &UdpSocket, live: &Live) -> String {
        let mut buf = vec![0u8; 2048];
        loop {
            tokio::select! {
                d = conn.read_datagram() => match d {
                    Ok(d) => { live.up.fetch_add(d.len() as u64, Relaxed); let _ = udp.send(&d).await; }
                    Err(e) => return e.to_string(),
                },
                r = udp.recv(&mut buf) => match r {
                    Ok(n) => { live.down.fetch_add(n as u64, Relaxed); let _ = conn.send_datagram(bytes::Bytes::copy_from_slice(&buf[..n])); }
                    Err(_) => tokio::time::sleep(Duration::from_millis(50)).await,   // the game server is closed: Windows says so on the next read
                },
                s = conn.accept_bi() => match s {
                    Ok((tx, rx)) => (self.0.web)(tokio::io::join(rx, tx), live.who.clone()),
                    Err(e) => return e.to_string(),
                },
            }
        }
    }
}
fn short(id: EndpointId) -> String { id.fmt_short().to_string() }
fn hex(b: &[u8]) -> String { b.iter().map(|x| format!("{x:02x}")).collect() }
fn unhex(s: &str) -> Option<[u8; 10]> {
    let s = s.trim();
    if s.len() != 20 || !s.is_ascii() { return None; }
    let mut o = [0u8; 10];
    for (i, x) in o.iter_mut().enumerate() { *x = u8::from_str_radix(&s[i * 2..i * 2 + 2], 16).ok()?; }
    Some(o)
}
