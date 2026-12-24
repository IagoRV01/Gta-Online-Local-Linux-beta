//! The control panel's data (ADMIN): how the PC, the game server and GodEye are doing, and the tails of the logs.
use serde_json::{json, Value};
use std::{io::{Read, Seek, SeekFrom}, path::Path, sync::Mutex, time::{Duration, Instant}};
use sysinfo::{Disks, Pid, ProcessesToUpdate, System};

pub fn quiet(cmd: &mut std::process::Command) -> &mut std::process::Command {   // no console window
    #[cfg(windows)] { use std::os::windows::process::CommandExt; cmd.creation_flags(0x0800_0000); }
    cmd
}
struct Probe { sys: System, cpu_at: Instant, gpus: Value, gpu_at: Option<Instant> }
pub struct Panel(Mutex<Probe>);

impl Panel {
    pub fn new() -> Panel {
        let mut sys = System::new();
        sys.refresh_cpu_all();
        Panel(Mutex::new(Probe { sys, cpu_at: Instant::now(), gpus: json!([]), gpu_at: None }))
    }
    /// slow (nvidia-smi): on a blocking thread
    pub fn system(&self, paths: &[std::path::PathBuf]) -> (Value, u64) {
        let mut p = self.0.lock().unwrap();
        if p.cpu_at.elapsed() > Duration::from_millis(900) { p.sys.refresh_cpu_usage(); p.cpu_at = Instant::now(); }
        p.sys.refresh_memory();
        let pid = Pid::from_u32(std::process::id());
        p.sys.refresh_processes(ProcessesToUpdate::Some(&[pid]), true);
        if p.gpu_at.map_or(true, |t| t.elapsed() > Duration::from_secs(3)) { p.gpus = gpus(); p.gpu_at = Some(Instant::now()); }
        let disks = Disks::new_with_refreshed_list();
        let mut seen: Vec<&Path> = vec![];
        let list: Vec<Value> = paths.iter().filter_map(|x| {
            let d = disks.iter().filter(|d| x.starts_with(d.mount_point())).max_by_key(|d| d.mount_point().as_os_str().len())?;
            if seen.contains(&d.mount_point()) { return None; }
            seen.push(d.mount_point());
            Some(json!({"path": d.mount_point().to_string_lossy(), "free": d.available_space(), "total": d.total_space()}))
        }).collect();
        let rss = p.sys.process(pid).map_or(0, |x| x.memory());
        (json!({
            "host": System::host_name().unwrap_or_default(), "cores": p.sys.cpus().len(), "cpu": p.sys.global_cpu_usage().round() as i64,
            "cpuName": p.sys.cpus().first().map(|c| c.brand().trim().to_string()).unwrap_or_default(),
            "mem": {"total": p.sys.total_memory(), "free": p.sys.available_memory()}, "gpus": p.gpus, "uptime": System::uptime(), "disks": list
        }), rss)
    }
}
fn gpus() -> Value {
    let out = quiet(std::process::Command::new("nvidia-smi").args(["--query-gpu=name,utilization.gpu,memory.used,memory.total,temperature.gpu", "--format=csv,noheader,nounits"])).output();
    let Ok(o) = out else { return json!([]) };
    Value::Array(String::from_utf8_lossy(&o.stdout).lines().filter(|l| !l.trim().is_empty()).map(|l| {
        let f: Vec<&str> = l.split(',').map(str::trim).collect();
        let n = |i: usize| f.get(i).and_then(|x| x.parse::<i64>().ok()).unwrap_or(0);
        json!({"name": f[0], "util": n(1), "memUsed": n(2), "memTotal": n(3), "temp": n(4)})
    }).collect())
}

/// the last lines of a log, read from its end
pub fn tail(file: &Path, lines: usize) -> Vec<String> {
    let read = || -> std::io::Result<Vec<String>> {
        let mut f = std::fs::File::open(file)?;
        let size = f.metadata()?.len();
        let from = size.saturating_sub(96 * 1024);
        f.seek(SeekFrom::Start(from))?;
        let mut b = Vec::new();
        f.take(96 * 1024).read_to_end(&mut b)?;
        let t = String::from_utf8_lossy(&b).into_owned();
        let mut all: Vec<String> = t.lines().skip(usize::from(from > 0)).filter(|l| !l.is_empty()).map(String::from).collect();
        Ok(all.split_off(all.len().saturating_sub(lines)))
    };
    read().unwrap_or_else(|_| vec![format!("(no file {})", file.display())])
}

/// Start with Windows: a .cmd in the user's Startup folder that starts the game server, then GodEye. `server_bat`: None for the
/// host app, which turns its own server on
pub fn autostart(op: &str, server_bat: Option<&Path>, exe: &Path) -> Value {
    let Some(app) = std::env::var_os("APPDATA") else { return json!({"on": false, "error": "only on Windows"}) };
    let cmd = Path::new(&app).join("Microsoft/Windows/Start Menu/Programs/Startup/GTA Local Online.cmd");
    let mut err = None;
    if op == "on" {
        if server_bat.map_or(false, |b| !b.exists()) || !exe.exists() { err = Some("start-server.bat or GodEye.exe not found".to_string()); }
        else {
            let win = |p: &Path| p.to_string_lossy().replace('/', "\\");
            let mut l = vec!["@echo off".to_string(), "rem GTA Local Online at logon (GodEye's control panel, \"Start with Windows\"): the game server, then GodEye.".into()];
            if let Some(b) = server_bat { l.push(format!("start \"GTA Local Online server\" /min \"{}\"", win(b))); l.push("timeout /t 5 /nobreak >nul".into()); }
            l.push(format!("start \"\" \"{}\"", win(exe)));
            l.push(String::new());
            let t = l.join("\r\n");
            err = std::fs::write(&cmd, t).err().map(|e| e.to_string());
        }
    } else if op == "off" { err = std::fs::remove_file(&cmd).err().filter(|e| e.kind() != std::io::ErrorKind::NotFound).map(|e| e.to_string()); }
    let mut o = json!({"on": cmd.exists()});
    if let Some(e) = err { o["error"] = json!(e); }
    o
}
