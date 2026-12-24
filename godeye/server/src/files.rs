//! Files as HTTP bodies: big ones streamed, gzip made once and kept (the 3D map's tiles are asked for again and again).
use bytes::Bytes;
use futures_util::stream;
use http_body_util::{combinators::BoxBody, BodyExt, Full, StreamBody};
use hyper::body::Frame;
use std::{collections::HashMap, io::Write, path::{Path, PathBuf}, sync::{Arc, Mutex}, time::UNIX_EPOCH};
use tokio::{io::AsyncReadExt, sync::mpsc};

pub type Body = BoxBody<Bytes, std::io::Error>;
pub fn full(b: impl Into<Bytes>) -> Body { Full::new(b.into()).map_err(|e| match e {}).boxed() }

const CHUNK: usize = 512 * 1024;
const KEEP: usize = 256 << 20;       // gzip copies kept in memory
const KEEP_ONE: usize = 32 << 20;

#[derive(Default)]
struct Kept { map: HashMap<(PathBuf, String), (Bytes, u64)>, size: usize, tick: u64 }
#[derive(Default, Clone)]
pub struct Files { gz: Arc<Mutex<Kept>> }

/// size and time of a file as an ETag; None when it is not there
pub fn tag(p: &Path) -> Option<(u64, String)> {   // (a local disk: quicker than a trip to another thread)
    let m = std::fs::metadata(p).ok().filter(|m| m.is_file())?;
    let t = m.modified().ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map_or(0, |d| d.as_millis());
    Some((m.len(), format!("\"{:x}-{t:x}\"", m.len())))
}

impl Files {
    pub async fn plain(&self, p: &Path, size: u64) -> std::io::Result<Body> {
        if size as usize <= CHUNK * 4 { return Ok(full(std::fs::read(p)?)); }
        let f = tokio::fs::File::open(p).await?;
        let s = stream::unfold(Some(f), |f| async move {
            let mut f = f?;
            let mut b = bytes::BytesMut::with_capacity(CHUNK);
            match f.read_buf(&mut b).await { Ok(0) => None, Ok(_) => Some((Ok(Frame::data(b.freeze())), Some(f))), Err(e) => Some((Err(e), None)) }
        });
        Ok(BodyExt::boxed(StreamBody::new(s)))
    }
    pub async fn gzip(&self, p: &Path, tag: &str) -> std::io::Result<Body> {
        let key = (p.to_path_buf(), tag.to_string());
        {
            let mut k = self.gz.lock().unwrap();
            k.tick += 1;
            let t = k.tick;
            if let Some(e) = k.map.get_mut(&key) { e.1 = t; return Ok(full(e.0.clone())); }
        }
        let src = std::fs::File::open(p)?;
        let (tx, rx) = mpsc::channel::<std::io::Result<Bytes>>(8);
        let me = self.gz.clone();
        tokio::task::spawn_blocking(move || {
            let mut out = Out { tx, all: Some(Vec::new()), buf: Vec::with_capacity(CHUNK) };
            let mut enc = flate2::write::GzEncoder::new(&mut out, flate2::Compression::new(1));
            let mut src = std::io::BufReader::with_capacity(CHUNK, src);
            let r = std::io::copy(&mut src, &mut enc).and_then(|_| enc.finish().map(|_| ()));
            match r.and_then(|_| out.push()) {
                Err(e) => { let _ = out.tx.blocking_send(Err(e)); }
                Ok(()) => if let Some(all) = out.all.take() { me.lock().unwrap().keep(key, all.into()); }
            }
        });
        let s = stream::unfold(rx, |mut rx| async move { rx.recv().await.map(|b| (b.map(Frame::data), rx)) });
        Ok(BodyExt::boxed(StreamBody::new(s)))
    }
}
impl Kept {
    fn keep(&mut self, key: (PathBuf, String), b: Bytes) {
        self.tick += 1;
        self.size += b.len();
        if let Some(old) = self.map.insert(key, (b, self.tick)) { self.size -= old.0.len(); }
        while self.size > KEEP {   // the one unused for longest goes
            let Some(k) = self.map.iter().min_by_key(|e| e.1 .1).map(|e| e.0.clone()) else { break };
            if let Some(o) = self.map.remove(&k) { self.size -= o.0.len(); }
        }
    }
}
struct Out { tx: mpsc::Sender<std::io::Result<Bytes>>, all: Option<Vec<u8>>, buf: Vec<u8> }
impl Out {
    fn push(&mut self) -> std::io::Result<()> {
        if self.buf.is_empty() { return Ok(()); }
        if let Some(a) = &mut self.all { if a.len() + self.buf.len() > KEEP_ONE { self.all = None; } else { a.extend_from_slice(&self.buf); } }
        let b = Bytes::from(std::mem::replace(&mut self.buf, Vec::with_capacity(CHUNK)));
        self.tx.blocking_send(Ok(b)).map_err(|_| std::io::ErrorKind::BrokenPipe.into())   // the browser went away
    }
}
impl Write for Out {
    fn write(&mut self, b: &[u8]) -> std::io::Result<usize> { self.buf.extend_from_slice(b); if self.buf.len() >= CHUNK { self.push()?; } Ok(b.len()) }
    fn flush(&mut self) -> std::io::Result<()> { Ok(()) }
}
