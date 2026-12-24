//! GodEye video. The camera client's window becomes live video in the browser:
//!   GTA window --FFmpeg gfxcapture--> NVENC H.264 on the chosen GPU --RTSP--> mediamtx (127.0.0.1)
//!   mediamtx --WHEP (WebRTC, ~0.2 s)--> browsers on the LAN      mediamtx --LL-HLS (~2-4 s)--> everyone else
//! Browsers only ever talk to GodEye: this module relays WHEP signalling and HLS on GodEye's origin.
use crate::{config::{Stream, VideoCfg}, jobs, panel::quiet, Log};
use bytes::Bytes;
use http_body_util::{BodyExt, Full};
use hyper::{header::*, Method, Request, StatusCode};
use hyper_util::rt::TokioIo;
use regex::Regex;
use serde_json::{json, Value};
use std::{path::PathBuf, process::Stdio, sync::{atomic::{AtomicBool, Ordering::Relaxed}, Arc, OnceLock}, time::{Duration, Instant}};
use tokio::{io::{AsyncBufReadExt, AsyncReadExt, BufReader}, process::Command};

struct Cam { s: Stream, live: AtomicBool }
pub struct Video { cfg: VideoCfg, mediamtx: PathBuf, config: PathBuf, ffmpeg: PathBuf, on: AtomicBool, cams: Vec<Cam>, log: Log }

/// the NVIDIA card for NVENC, as a UUID for CUDA_VISIBLE_DEVICES: "RTX 5060 Ti 8GB" = words of the name + memory.
/// Ok(None): the default card. Err: the chosen card is not there.
fn pick_gpu(sel: &str) -> Result<Option<String>, String> {
    if sel.is_empty() || sel == "auto" { return Ok(None); }
    if let Some(u) = sel.strip_prefix("uuid:") { return Ok(Some(u.into())); }
    let out = quiet(std::process::Command::new("nvidia-smi").args(["--query-gpu=name,memory.total,uuid", "--format=csv,noheader,nounits"])).output();
    let Ok(o) = out else { return Err("nvidia-smi not found".into()) };
    let rows = String::from_utf8_lossy(&o.stdout).into_owned();
    match_gpu(sel, &rows).map(Some).ok_or_else(|| format!("no NVIDIA card matches \"{sel}\" ({})", rows.trim().replace(['\r', '\n'], " | ")))
}
fn match_gpu(sel: &str, rows: &str) -> Option<String> {
    let words: Vec<String> = sel.to_lowercase().split_whitespace().map(String::from).collect();
    rows.lines().find_map(|r| {
        let f: Vec<&str> = r.split(',').map(str::trim).collect();
        if f.len() < 3 { return None; }
        let (name, gb) = (f[0].to_lowercase(), (f[1].parse::<f64>().unwrap_or(0.0) / 1024.0).round() as i64);
        words.iter().all(|w| match w.strip_suffix("gb").and_then(|n| n.parse::<i64>().ok()) { Some(n) => n == gb, None => name.contains(w.as_str()) }).then(|| f[2].to_string())
    })
}
fn command(exe: &PathBuf) -> Command {
    let mut c = Command::new(exe);
    c.kill_on_drop(true).stdin(Stdio::null());
    #[cfg(windows)] c.creation_flags(0x0800_0000);
    c
}

impl Video {
    pub fn new(cfg: VideoCfg, rel: impl Fn(&str) -> PathBuf, log: Log) -> Arc<Video> {
        let cams = cfg.streams.iter().map(|s| Cam { s: s.clone(), live: AtomicBool::new(false) }).collect();
        Arc::new(Video { mediamtx: rel(&cfg.mediamtx), config: rel(&cfg.mediamtx_config), ffmpeg: rel(&cfg.ffmpeg), on: AtomicBool::new(cfg.enabled), cams, cfg, log })
    }
    pub fn streams(&self) -> Value {
        if !self.on.load(Relaxed) { return json!([]); }
        Value::Array(self.cams.iter().map(|c| json!({"path": c.s.path, "name": c.s.name, "live": c.live.load(Relaxed)})).collect())
    }
    pub async fn start(self: Arc<Self>) {
        if !self.cfg.enabled { return; }
        let off = |why: String| { (self.log)("WARN", &format!("video: {why}: video off")); self.on.store(false, Relaxed); };
        if !self.mediamtx.is_file() || !self.ffmpeg.is_file() { return off("mediamtx or ffmpeg not found".into()); }
        let sel = self.cfg.gpu.clone();
        let gpu = match tokio::task::spawn_blocking(move || pick_gpu(&sel)).await { Ok(Ok(g)) => g, Ok(Err(e)) => return off(e), Err(_) => return off("nvidia-smi failed".into()) };
        tokio::spawn(self.clone().run_mediamtx());
        for i in 0..self.cams.len() { tokio::spawn(self.clone().run_capture(i, gpu.clone())); }
    }
    async fn run_mediamtx(self: Arc<Self>) {
        loop {
            match command(&self.mediamtx).arg(&self.config).stdout(Stdio::piped()).stderr(Stdio::null()).spawn() {
                Ok(mut p) => {
                    if let Some(id) = p.id() { jobs::tie(id); }
                    (self.log)("INFO", &format!("video: mediamtx started (WebRTC {}, HLS {})", self.cfg.whep, self.cfg.hls));
                    if let Some(o) = p.stdout.take() {
                        let mut l = BufReader::new(o).lines();
                        while let Ok(Some(t)) = l.next_line().await { if t.contains(" ERR ") || t.contains(" WAR ") { (self.log)("WARN", &format!("mediamtx: {}", t.get(20..).unwrap_or(&t))); } }
                    }
                    let code = p.wait().await.ok().and_then(|s| s.code());
                    (self.log)("WARN", &format!("video: mediamtx exited ({code:?}); restarting in 5 s"));
                }
                Err(e) => (self.log)("WARN", &format!("video: mediamtx: {e}")),
            }
            tokio::time::sleep(Duration::from_secs(5)).await;
        }
    }
    /// FFmpeg captures the camera window (Windows Graphics Capture: works while the window is on another virtual desktop)
    /// and encodes it with NVENC on the chosen card. The window may not exist yet (GTA loading): tried again every 10 s.
    async fn run_capture(self: Arc<Self>, i: usize, gpu: Option<String>) {
        let (cam, c) = (&self.cams[i], &self.cfg);
        let src = format!("gfxcapture=window_title='{}':capture_cursor=0:max_framerate={}:width=1280:height=720:resize_mode=scale_aspect", cam.s.window.replace('\'', ""), c.fps);
        loop {
            let mut cmd = command(&self.ffmpeg);
            cmd.args(["-hide_banner", "-loglevel", "warning", "-progress", "pipe:1", "-stats_period", "2", "-f", "lavfi", "-i", &src, "-vf", "hwdownload,format=bgra",
                "-c:v", "h264_nvenc", "-preset", "p4", "-tune", "ll", "-zerolatency", "1", "-bf", "0", "-g", &c.fps.to_string(), "-profile:v", "baseline",
                "-b:v", &c.bitrate, "-maxrate", &c.bitrate, "-bufsize", &c.bitrate, "-f", "rtsp", "-rtsp_transport", "tcp", &format!("rtsp://127.0.0.1:8554/{}", cam.s.path)])
                .stdout(Stdio::piped()).stderr(Stdio::piped());
            if let Some(g) = &gpu { cmd.env("CUDA_VISIBLE_DEVICES", g); }   // only this FFmpeg: NVENC sees just the chosen card
            let mut was_live = false;
            if let Ok(mut p) = cmd.spawn() {
                if let Some(id) = p.id() { jobs::tie(id); }
                let mut err = p.stderr.take().unwrap();
                let errs = tokio::spawn(async move { let (mut all, mut b) = (Vec::new(), [0u8; 1024]); while let Ok(n) = err.read(&mut b).await { if n == 0 { break; } all.extend_from_slice(&b[..n]); let l = all.len(); if l > 600 { all.drain(..l - 600); } } String::from_utf8_lossy(&all).into_owned() });
                let mut out = BufReader::new(p.stdout.take().unwrap()).lines();
                let (mut frames, mut last) = (0u64, Instant::now());
                loop {   // live once frames flow; a capture that stops delivering them is restarted
                    match tokio::time::timeout(Duration::from_secs(4), out.next_line()).await {
                        Ok(Ok(Some(l))) => if let Some(n) = l.strip_prefix("frame=").and_then(|n| n.trim().parse::<u64>().ok()) {
                            if n != frames {
                                frames = n; last = Instant::now();
                                if !was_live { was_live = true; cam.live.store(true, Relaxed); (self.log)("INFO", &format!("video: {} is live ({})", cam.s.name, cam.s.path)); }
                            }
                        },
                        Ok(_) => break,
                        Err(_) => {}
                    }
                    if last.elapsed() > Duration::from_secs(12) { if was_live { (self.log)("WARN", &format!("video: {} delivers no frames: restarting the capture", cam.s.name)); } let _ = p.start_kill(); break; }
                }
                let code = p.wait().await.ok().and_then(|s| s.code());
                cam.live.store(false, Relaxed);
                if was_live { let e = errs.await.unwrap_or_default(); (self.log)("WARN", &format!("video: {} stopped ({code:?}): {}", cam.s.name, e.trim().lines().last().unwrap_or(""))); }
            }
            tokio::time::sleep(Duration::from_secs(if was_live { 2 } else { 10 })).await;
        }
    }

    /// the browser side, on GodEye's origin. WHEP: POST an SDP offer, get the answer; PATCH/DELETE the session.
    /// HLS: the playlist, its parts and segments. None: not one of ours.
    pub async fn relay(&self, method: Method, path: &str, query: Option<&str>, ctype: Option<HeaderValue>, body: Bytes) -> Option<hyper::Response<Full<Bytes>>> {
        static RX: OnceLock<Regex> = OnceLock::new();
        let rx = RX.get_or_init(|| Regex::new(r"^/video/([a-z0-9]{1,16})/(whep(?:/[0-9a-f-]{8,64})?|hls\.min\.js|[A-Za-z0-9_.-]{1,80}\.(?:m3u8|mp4|m4s))$").unwrap());
        let m = rx.captures(path)?;
        let (cam, rest) = (&m[1], &m[2]);
        if !self.on.load(Relaxed) || !self.cams.iter().any(|c| c.s.path == cam) { return None; }
        let whep = rest.starts_with("whep");
        let plain = |code: StatusCode, t: &'static str| Some(hyper::Response::builder().status(code).header(CONTENT_TYPE, "text/plain").body(Full::new(Bytes::from_static(t.as_bytes()))).unwrap());
        if if whep { ![Method::POST, Method::PATCH, Method::DELETE].contains(&method) } else { method != Method::GET } { return plain(StatusCode::METHOD_NOT_ALLOWED, ""); }
        let base = if whep { &self.cfg.whep } else { &self.cfg.hls };
        let host = base.trim_start_matches("http://").trim_end_matches('/');
        let target = format!("/{cam}/{rest}{}", query.filter(|_| !whep).map(|q| format!("?{q}")).unwrap_or_default());
        let r = async {
            let s = tokio::net::TcpStream::connect(host).await.ok()?;
            let (mut send, conn) = hyper::client::conn::http1::handshake(TokioIo::new(s)).await.ok()?;
            tokio::spawn(conn);
            let mut q = Request::builder().method(method).uri(target).header(HOST, host);
            if let Some(c) = ctype.or_else(|| whep.then(|| HeaderValue::from_static("application/sdp"))) { q = q.header(CONTENT_TYPE, c); }
            let r = send.send_request(q.body(Full::new(body)).ok()?).await.ok()?;
            let (h, b) = r.into_parts();
            Some((h, b.collect().await.ok()?.to_bytes()))
        };
        let Ok(Some((h, b))) = tokio::time::timeout(Duration::from_secs(15), r).await else { return plain(StatusCode::SERVICE_UNAVAILABLE, "video server offline\n") };
        let mut o = hyper::Response::builder().status(h.status).header(CONTENT_TYPE, h.headers.get(CONTENT_TYPE).cloned().unwrap_or(HeaderValue::from_static("application/octet-stream")));
        if let Some(l) = h.headers.get(LOCATION).and_then(|l| l.to_str().ok()) { o = o.header(LOCATION, format!("/video/{cam}/whep/{}", l.rsplit('/').next().unwrap_or(""))); }   // the WHEP session: back through us
        if !whep { o = o.header(CACHE_CONTROL, if rest.ends_with(".m3u8") { "no-cache" } else { "max-age=60" }); }
        o.body(Full::new(b)).ok()
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_named_card() {
        let rows = "NVIDIA GeForce RTX 5060 Ti, 16311, GPU-aaa\r\nNVIDIA GeForce RTX 5060 Ti, 8151, GPU-bbb\r\n";
        assert_eq!(super::match_gpu("RTX 5060 Ti 8GB", rows).as_deref(), Some("GPU-bbb"));
        assert_eq!(super::match_gpu("rtx 5060", rows).as_deref(), Some("GPU-aaa"));
        assert_eq!(super::match_gpu("RTX 4090", rows), None);
    }
}
