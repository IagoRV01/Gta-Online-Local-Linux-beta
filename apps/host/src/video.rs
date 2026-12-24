//! A camera's live picture inside the app: the server's own ffmpeg reads the stream that the camera sends to mediamtx, and hands
//! over plain pictures. Nothing is asked of a browser.
use glo_ui::{ui::ImgData, *};
use std::{io::Read, path::Path, process::{Child, Command, Stdio}, sync::{atomic::{AtomicU64, Ordering::Relaxed}, Arc, Mutex}, time::Instant};

pub const PICTURE: u64 = 0x3D3D_0002;
const SIZE: (u32, u32) = (1280, 720);
pub struct Video { pub path: String, child: Child, last: Arc<Mutex<Option<Vec<u8>>>>, count: Arc<AtomicU64>, shown: u64, pub since: Instant }
impl Video {
    pub fn open(ffmpeg: &Path, path: &str) -> Result<Video, String> {
        let host = std::env::var("GLO_RTSP").unwrap_or_else(|_| "rtsp://127.0.0.1:8554".into());
        let mut c = Command::new(ffmpeg);
        c.args(["-hide_banner", "-loglevel", "error", "-rtsp_transport", "tcp", "-fflags", "nobuffer", "-flags", "low_delay", "-probesize", "200000", "-analyzeduration", "200000", "-i", &format!("{host}/{path}"), "-an",
            "-vf", &format!("scale={}:{}", SIZE.0, SIZE.1), "-f", "rawvideo", "-pix_fmt", "rgba", "-"]).stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::null());
        #[cfg(windows)]
        { use std::os::windows::process::CommandExt; c.creation_flags(0x0800_0000); }
        let mut child = c.spawn().map_err(|e| format!("ffmpeg: {e}"))?;
        #[cfg(windows)]
        godeye::jobs::tie(child.id());
        let (last, count) = (Arc::new(Mutex::new(None)), Arc::new(AtomicU64::new(0)));
        let (l, n, mut out) = (last.clone(), count.clone(), child.stdout.take().ok_or("ffmpeg")?);
        std::thread::spawn(move || loop {
            let mut b = vec![0; (SIZE.0 * SIZE.1 * 4) as usize];
            if out.read_exact(&mut b).is_err() { return; }
            *l.lock().unwrap() = Some(b);
            n.fetch_add(1, Relaxed);
        });
        Ok(Video { path: path.into(), child, last, count, shown: 0, since: Instant::now() })
    }
    /// the newest picture, ready to draw; false until the first one came
    pub fn frame(&mut self, ui: &mut Ui) -> bool {
        if let Some(rgba) = self.last.lock().unwrap().take() { self.shown = self.count.load(Relaxed); ui.m.images.insert(PICTURE, ImgData { w: SIZE.0, h: SIZE.1, rgba, gen: self.shown }); }
        ui.m.moving = true;
        self.shown > 0
    }
    pub fn over(&mut self) -> bool { !matches!(self.child.try_wait(), Ok(None)) }
}
impl Drop for Video { fn drop(&mut self) { let _ = self.child.kill(); let _ = self.child.wait(); } }
