//! GodEye: the web view of GTA Local Online and everything behind it. GodEye.exe (main.rs) runs it with a browser window;
//! the host app (apps/host) runs the same server inside itself and uses it as the owner (host.rs).
pub mod actions;
pub mod admin;
pub mod auth;
pub mod config;
pub mod files;
pub mod game;
pub mod host;
pub mod jobs;
#[cfg(windows)]
pub mod launcher;
pub mod names;
pub mod panel;
pub mod puzzles;
pub mod server;
pub mod util;
pub mod video;
pub mod zones;

use std::{io::Write, path::{Path, PathBuf}, sync::{Arc, Mutex}};

pub type Log = Arc<dyn Fn(&str, &str) + Send + Sync>;

/// one line per entry, in the file and on the console (when there is one)
pub fn log_to(file: PathBuf) -> Log {
    if let Some(d) = file.parent() { let _ = std::fs::create_dir_all(d); }
    let f = Mutex::new(std::fs::OpenOptions::new().create(true).append(true).open(&file).ok());
    Arc::new(move |level, msg| {
        let line = format!("{} {level} godeye {}\n", util::iso_now(), msg.replace(['\r', '\n'], " "));
        let _ = std::io::stdout().write_all(line.as_bytes());
        if let Some(f) = f.lock().unwrap_or_else(|e| e.into_inner()).as_mut() { let _ = f.write_all(line.as_bytes()); }
    })
}

/// runs the server until it fails
pub fn serve(config: &Path) -> Result<(), String> {
    let cfg = config::Config::load(config)?;
    let log = log_to(cfg.rel(&cfg.log_file));
    let rt = tokio::runtime::Builder::new_multi_thread().worker_threads(4).thread_name("godeye").enable_all().build().map_err(|e| e.to_string())?;
    let r = rt.block_on(async { server::App::new(cfg, log.clone()).await.run().await });
    if let Err(e) = &r { log("ERROR", e); }
    r
}
