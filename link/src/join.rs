//! A friend's side: a UDP port on this PC that is the host's game server, and a TCP port that is the host's GodEye.
use crate::{code::Invite, *};
use iroh::{endpoint::{Connection, ConnectionError, VarInt}, Endpoint};
use std::{net::SocketAddr, path::PathBuf, sync::{Arc, Mutex}, time::Duration};
use tokio::net::{TcpListener, UdpSocket};

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Phase { Connecting, Up, Refused, Stopped }
#[derive(Clone, Debug)]
pub struct Status { pub phase: Phase, pub rtt: u32, pub direct: bool, pub game_port: u16, pub web_port: u16, pub error: String }
struct Inner { status: Mutex<Status>, conn: Mutex<Option<Connection>>, ep: Endpoint }
#[derive(Clone)]
pub struct Link(Arc<Inner>);

/// Asks servers how they are, without coming in. One for the whole launcher; its key is its own, not the game's.
#[derive(Clone)]
pub struct Peek { ep: Endpoint }
#[derive(Clone, Debug)]
pub struct Seen { pub info: String, pub rtt: u32, pub direct: bool }
impl Peek {
    pub async fn new(key: PathBuf) -> Result<Peek, String> {
        let key = key_file(&key).map_err(|e| format!("{}: {e}", key.display()))?;
        Ok(Peek { ep: endpoint(key, 0).bind().await.map_err(|e| format!("link: {e}"))? })
    }
    /// Err((true, why)): it answered, and said no; Err((false, why)): it is off, or could not be found
    pub async fn ask(&self, code: &str, name: &str) -> Result<Seen, (bool, String)> {
        let i: Invite = code.parse().map_err(|e| (true, e))?;
        let c = tokio::time::timeout(Duration::from_secs(12), self.ep.connect(i.host, ALPN_INFO)).await.map_err(|_| (false, "no answer".to_string()))?.map_err(|e| (false, e.to_string()))?;
        let talk = async {
            let (mut tx, mut rx) = c.open_bi().await.map_err(|e| e.to_string())?;
            tx.write_all(&hello(&i, name)).await.map_err(|e| e.to_string())?;
            tx.finish().map_err(|e| e.to_string())?;
            rx.read_to_end(MAX_INFO).await.map_err(|e| e.to_string())
        };
        let r = tokio::time::timeout(Duration::from_secs(8), talk).await.map_err(|_| (false, "no answer".to_string()))?;
        let (rtt, direct) = path_of(&c);
        match r {
            Ok(b) => { c.close(VarInt::from_u32(CLOSE_BYE), b"bye"); Ok(Seen { info: String::from_utf8_lossy(&b).into_owned(), rtt, direct }) }
            Err(e) => Err(match c.close_reason() { Some(ConnectionError::ApplicationClosed(a)) => (true, why(a.error_code.into_inner() as u32).unwrap_or("The server said no.").into()), _ => (false, e) }),
        }
    }
    pub async fn stop(&self) { self.ep.close().await; }
}
fn hello(i: &Invite, name: &str) -> Vec<u8> {
    let mut n = name.len().min(64);
    while !name.is_char_boundary(n) { n -= 1; }
    let mut b = HELLO.to_vec();
    b.extend_from_slice(&i.secret);
    b.push(n as u8);
    b.extend_from_slice(&name.as_bytes()[..n]);
    b
}
/// a no that trying again would not change
fn why(code: u32) -> Option<&'static str> {
    Some(match code {
        CLOSE_BAD_CODE => "This invite code no longer works: ask the host for a new one.",
        CLOSE_BANNED => "The host does not let you in.",
        CLOSE_KICKED => "The host took you out of the session.",
        _ => return None,   // full, or the host closed: it may be back
    })
}

impl Link {
    /// Ready at once: the ports are open and the link comes up behind them, and comes back by itself after a cut.
    /// `web_port` 0, or taken: any free one.
    pub async fn start(code: &str, name: &str, key: PathBuf, web_port: u16) -> Result<Link, String> {
        let invite: Invite = code.parse()?;
        let key = key_file(&key).map_err(|e| format!("{}: {e}", key.display()))?;
        let udp = UdpSocket::bind(("127.0.0.1", 0)).await.map_err(|e| format!("UDP: {e}"))?;
        let web = match TcpListener::bind(("127.0.0.1", web_port)).await { Ok(l) => l, Err(_) => TcpListener::bind(("127.0.0.1", 0)).await.map_err(|e| format!("TCP: {e}"))? };
        let ep = endpoint(key, 0).bind().await.map_err(|e| format!("link: {e}"))?;
        let port = |a: std::io::Result<SocketAddr>| a.map(|a| a.port()).unwrap_or(0);
        let l = Link(Arc::new(Inner {
            status: Mutex::new(Status { phase: Phase::Connecting, rtt: 0, direct: false, game_port: port(udp.local_addr()), web_port: port(web.local_addr()), error: String::new() }),
            conn: Mutex::new(None), ep,
        }));
        let (a, b, name) = (l.clone(), l.clone(), name.to_string());
        tokio::spawn(async move { a.run(invite, name, udp).await });
        tokio::spawn(async move { b.web(web).await });
        Ok(l)
    }
    pub fn status(&self) -> Status {
        let mut s = self.0.status.lock().unwrap_or_else(|e| e.into_inner()).clone();
        if let Some(c) = self.conn() { (s.rtt, s.direct) = path_of(&c); }
        s
    }
    pub async fn stop(&self) { self.set(Phase::Stopped, ""); if let Some(c) = self.conn() { c.close(VarInt::from_u32(CLOSE_BYE), b"bye"); } self.0.ep.close().await; }
    fn conn(&self) -> Option<Connection> { self.0.conn.lock().unwrap_or_else(|e| e.into_inner()).clone() }
    fn set(&self, p: Phase, e: &str) { let mut s = self.0.status.lock().unwrap_or_else(|e| e.into_inner()); if s.phase != Phase::Stopped { s.phase = p; s.error = e.into(); } }

    async fn run(self, invite: Invite, name: String, udp: UdpSocket) {
        let mut game: Option<SocketAddr> = None;   // where our game's packets come from
        let mut wait = 1;
        while !self.0.ep.is_closed() {
            match self.dial(&invite, &name).await {
                Ok(c) => {
                    *self.0.conn.lock().unwrap_or_else(|e| e.into_inner()) = Some(c.clone());
                    self.set(Phase::Up, "");
                    wait = 1;
                    let end = Self::carry(&c, &udp, &mut game).await;
                    *self.0.conn.lock().unwrap_or_else(|e| e.into_inner()) = None;
                    if self.refused(&end) { return; }
                    self.set(Phase::Connecting, "the connection was cut: coming back");
                }
                Err(Fail::Closed(e)) => { if self.refused(&e) { return; } self.set(Phase::Connecting, &e.to_string()); }
                Err(Fail::Other(e)) => self.set(Phase::Connecting, &e),
            }
            tokio::time::sleep(Duration::from_secs(wait)).await;
            wait = (wait * 2).min(8);
        }
    }
    /// the host said no: trying again would not help
    fn refused(&self, e: &ConnectionError) -> bool {
        let ConnectionError::ApplicationClosed(c) = e else { return false };
        let Some(t) = why(c.error_code.into_inner() as u32) else { return false };
        self.set(Phase::Refused, t);
        true
    }
    async fn dial(&self, i: &Invite, name: &str) -> Result<Connection, Fail> {
        let c = tokio::time::timeout(Duration::from_secs(20), self.0.ep.connect(i.host, ALPN)).await
            .map_err(|_| Fail::Other("the host does not answer: is its server on?".into()))?.map_err(|e| Fail::Other(format!("the host was not found: is its server on? ({e})")))?;
        let hello = async {
            let (mut tx, mut rx) = c.open_bi().await.map_err(|e| e.to_string())?;
            tx.write_all(&hello(i, name)).await.map_err(|e| e.to_string())?;
            tx.finish().map_err(|e| e.to_string())?;
            let mut ok = [0u8; 2];
            rx.read_exact(&mut ok).await.map_err(|e| e.to_string())
        };
        match tokio::time::timeout(Duration::from_secs(10), hello).await {
            Ok(Ok(())) => Ok(c),
            Ok(Err(e)) => Err(match c.close_reason() { Some(r) => Fail::Closed(r), None => Fail::Other(e) }),
            Err(_) => Err(Fail::Other("the host does not answer".into())),
        }
    }
    async fn carry(c: &Connection, udp: &UdpSocket, game: &mut Option<SocketAddr>) -> ConnectionError {
        let mut buf = vec![0u8; 2048];
        loop {
            tokio::select! {
                r = udp.recv_from(&mut buf) => match r {
                    Ok((n, from)) => { *game = Some(from); let _ = c.send_datagram(bytes::Bytes::copy_from_slice(&buf[..n])); }
                    Err(_) => tokio::time::sleep(Duration::from_millis(20)).await,   // the game closed its socket
                },
                d = c.read_datagram() => match d { Ok(d) => if let Some(g) = *game { let _ = udp.send_to(&d, g).await; }, Err(e) => return e },
            }
        }
    }
    async fn web(self, l: TcpListener) {
        while !self.0.ep.is_closed() {
            let Ok((mut s, _)) = l.accept().await else { tokio::time::sleep(Duration::from_millis(100)).await; continue };
            let Some(c) = self.conn() else { continue };
            tokio::spawn(async move {
                let Ok((tx, rx)) = c.open_bi().await else { return };
                let _ = tokio::io::copy_bidirectional(&mut s, &mut tokio::io::join(rx, tx)).await;
            });
        }
    }
}
enum Fail { Closed(ConnectionError), Other(String) }
