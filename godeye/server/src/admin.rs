//! The game server's admin API (127.0.0.1 only): newline-delimited JSON over TCP, authenticated with the shared secret
//! that LocalOnlineServer.exe keeps in its admin_secret_file. Reconnects on its own: GodEye can start before the server.
use serde_json::{json, Value};
use std::{collections::HashMap, path::PathBuf, sync::{atomic::{AtomicBool, AtomicU64, Ordering::Relaxed}, Arc, Mutex}, time::Duration};
use tokio::{io::{AsyncBufReadExt, AsyncWriteExt, BufReader}, net::TcpStream, sync::{mpsc, oneshot}};

pub enum Note { Up(Value), Down, Message(Value), Log(String) }

#[derive(Default)]
struct Link { out: Option<mpsc::UnboundedSender<String>>, pending: HashMap<u64, oneshot::Sender<bool>>, asked: HashMap<u64, oneshot::Sender<Value>> }
#[derive(Clone, Default)]
pub struct Admin { link: Arc<Mutex<Link>>, up: Arc<AtomicBool>, next: Arc<AtomicU64> }

const MAX_LINE: usize = 4 << 20;

impl Admin {
    pub fn connected(&self) -> bool { self.up.load(Relaxed) }

    /// one of the server.cmd admin commands; the server's verdict (false when it is away or takes 5 s)
    pub async fn command(&self, line: &str) -> bool {
        if !self.connected() { return false; }
        let id = self.next.fetch_add(1, Relaxed) + 1;
        let (tx, rx) = oneshot::channel();
        {
            let mut l = self.link.lock().unwrap();
            let Some(out) = &l.out else { return false };
            if out.send(json!({"t": "cmd", "id": id, "line": line}).to_string() + "\n").is_err() { return false; }
            l.pending.insert(id, tx);
        }
        let r = tokio::time::timeout(Duration::from_secs(5), rx).await;
        self.link.lock().unwrap().pending.remove(&id);
        matches!(r, Ok(Ok(true)))
    }

    /// a question the server answers with data (accounts, backup)
    pub async fn ask(&self, mut q: Value) -> Option<Value> {
        if !self.connected() { return None; }
        let id = self.next.fetch_add(1, Relaxed) + 1;
        q["id"] = json!(id);
        let (tx, rx) = oneshot::channel();
        { let mut l = self.link.lock().unwrap(); l.out.as_ref()?.send(q.to_string() + "\n").ok()?; l.asked.insert(id, tx); }
        let r = tokio::time::timeout(Duration::from_secs(20), rx).await;
        self.link.lock().unwrap().asked.remove(&id);
        r.ok()?.ok()
    }

    pub fn say(&self, q: Value) { if let Some(out) = &self.link.lock().unwrap().out { let _ = out.send(q.to_string() + "\n"); } }

    /// sent and forgotten (the stick, 25 times a second)
    pub fn send(&self, line: &str) {
        let id = self.next.fetch_add(1, Relaxed) + 1;
        if let Some(out) = &self.link.lock().unwrap().out { let _ = out.send(json!({"t": "cmd", "id": id, "line": line}).to_string() + "\n"); }
    }

    pub async fn run(self, host: String, port: u16, secret_file: PathBuf, note: impl Fn(Note) + Send + Sync + 'static) {
        let mut asked = false;
        loop {
            let secret = std::fs::read_to_string(&secret_file).ok().and_then(|t| t.lines().next().map(|l| l.trim().to_string())).unwrap_or_default();
            if secret.is_empty() {
                if !asked { note(Note::Log(format!("no admin secret in {} yet (the server creates it on its first start)", secret_file.display()))); }
                asked = true;
            } else {
                asked = false;
                let _ = self.session(&host, port, &secret, &note).await;
                let mut l = self.link.lock().unwrap();
                l.out = None;
                l.asked.clear();
                l.pending.clear();   // every waiting command hears "no"
                drop(l);
                if self.up.swap(false, Relaxed) { note(Note::Down); }
            }
            tokio::time::sleep(Duration::from_secs(2)).await;
        }
    }

    async fn session(&self, host: &str, port: u16, secret: &str, note: &(impl Fn(Note) + Send + Sync)) -> std::io::Result<()> {
        let s = TcpStream::connect((host, port)).await?;
        s.set_nodelay(true)?;
        let (r, mut w) = s.into_split();
        w.write_all((json!({"t": "auth", "secret": secret}).to_string() + "\n").as_bytes()).await?;
        let (tx, mut rx) = mpsc::unbounded_channel::<String>();
        self.link.lock().unwrap().out = Some(tx);
        let writer = tokio::spawn(async move { while let Some(l) = rx.recv().await { if w.write_all(l.as_bytes()).await.is_err() { break; } } });
        let mut r = BufReader::with_capacity(64 * 1024, r);
        let mut line = Vec::with_capacity(16 * 1024);
        let res = loop {
            line.clear();
            // one line, never longer than MAX_LINE
            let ended = loop {
                let b = match r.fill_buf().await { Ok(b) => b, Err(e) => break Err(e) };
                if b.is_empty() { break Err(std::io::ErrorKind::UnexpectedEof.into()); }
                let (n, done) = match b.iter().position(|c| *c == b'\n') { Some(i) => (i + 1, true), None => (b.len(), false) };
                line.extend_from_slice(&b[..n]);
                r.consume(n);
                if done { break Ok(()); }
                if line.len() > MAX_LINE { break Err(std::io::ErrorKind::InvalidData.into()); }
            };
            if let Err(e) = ended { break Err(e); }
            if line.iter().all(u8::is_ascii_whitespace) { continue; }
            let Ok(m) = serde_json::from_slice::<Value>(&line) else { note(Note::Log("bad line from the server".into())); continue };
            match m["t"].as_str() {
                Some("hello") => { self.up.store(true, Relaxed); note(Note::Up(m)); }
                Some("cmdr") => { let tx = m["id"].as_u64().and_then(|id| self.link.lock().unwrap().pending.remove(&id)); if let Some(tx) = tx { let _ = tx.send(m["ok"].as_bool().unwrap_or(false)); } }
                Some("reply") => { let tx = m["id"].as_u64().and_then(|id| self.link.lock().unwrap().asked.remove(&id)); if let Some(tx) = tx { let _ = tx.send(m); } }
                _ => note(Note::Message(m)),
            }
        };
        writer.abort();
        res
    }
}
