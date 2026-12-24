//! LocalOnlineLink.dll, for the game's plugin (C ABI). One link at a time; nothing here blocks the game.
use crate::join::{Link, Phase};
use std::{ffi::{c_char, c_int, CStr}, sync::Mutex};

struct Run { rt: tokio::runtime::Runtime, link: Result<Link, String> }
static RUN: Mutex<Option<Run>> = Mutex::new(None);

unsafe fn text(p: *const c_char) -> String { if p.is_null() { String::new() } else { CStr::from_ptr(p).to_string_lossy().into_owned() } }

/// Starts the link of an invite code. Returns the local UDP port of the host's game server, or 0 (gta_link_status says why).
/// # Safety
/// The three texts are null-terminated or null.
#[no_mangle]
pub unsafe extern "C" fn gta_link_join(code: *const c_char, name: *const c_char, key_file: *const c_char, web_port: c_int) -> c_int {
    let (code, name, key) = (text(code), text(name), text(key_file));
    std::panic::catch_unwind(move || {
        gta_link_stop();
        let Ok(rt) = tokio::runtime::Builder::new_multi_thread().worker_threads(2).thread_name("gta-link").enable_all().build() else { return 0 };
        let link = rt.block_on(Link::start(&code, &name, key.into(), web_port.clamp(0, 65535) as u16));
        let port = link.as_ref().map(|l| l.status().game_port as c_int).unwrap_or(0);
        *RUN.lock().unwrap_or_else(|e| e.into_inner()) = Some(Run { rt, link });
        port
    }).unwrap_or(0)
}
/// Any text with an invite code in it: 1 and the code written cleanly, or 0 and what is wrong with it.
/// # Safety
/// `s` is null-terminated or null; `buf` holds `cap` bytes.
#[no_mangle]
pub unsafe extern "C" fn gta_link_check(s: *const c_char, buf: *mut c_char, cap: c_int) -> c_int {
    let r = text(s).parse::<crate::code::Invite>();
    put(&match &r { Ok(i) => i.to_string(), Err(e) => e.clone() }, buf, cap);
    r.is_ok() as c_int
}
unsafe fn put(s: &str, buf: *mut c_char, cap: c_int) {
    if buf.is_null() || cap <= 0 { return; }
    let n = s.len().min(cap as usize - 1);
    std::ptr::copy_nonoverlapping(s.as_ptr(), buf as *mut u8, n);
    *buf.add(n) = 0;
}
/// "phase<TAB>rtt ms<TAB>direct 0/1<TAB>GodEye's local port<TAB>message"; phase: 0 off, 1 connecting, 2 up, 3 refused. Returns its length.
/// # Safety
/// `buf` holds `cap` bytes.
#[no_mangle]
pub unsafe extern "C" fn gta_link_status(buf: *mut c_char, cap: c_int) -> c_int {
    let s = std::panic::catch_unwind(|| match RUN.lock().unwrap_or_else(|e| e.into_inner()).as_ref() {
        None => "0\t0\t0\t0\t".to_string(),
        Some(Run { link: Err(e), .. }) => format!("3\t0\t0\t0\t{e}"),
        Some(Run { link: Ok(l), .. }) => {
            let s = l.status();
            let p = match s.phase { Phase::Connecting => 1, Phase::Up => 2, Phase::Refused => 3, Phase::Stopped => 0 };
            format!("{p}\t{}\t{}\t{}\t{}", s.rtt, s.direct as u8, s.web_port, s.error)
        }
    }).unwrap_or_default();
    put(&s, buf, cap);
    s.len() as c_int
}
#[no_mangle]
pub extern "C" fn gta_link_mtu() -> c_int { crate::GAME_MTU as c_int }
#[no_mangle]
pub extern "C" fn gta_link_stop() {
    let _ = std::panic::catch_unwind(|| {
        if let Some(r) = RUN.lock().unwrap_or_else(|e| e.into_inner()).take() {
            if let Ok(l) = &r.link { let l = l.clone(); let _ = r.rt.block_on(async move { tokio::time::timeout(std::time::Duration::from_millis(800), l.stop()).await }); }
            r.rt.shutdown_background();
        }
    });
}
