// A real web browser for the computers in the game: Chromium (CEF) drawing off-screen. The game's plugin starts it, reads the
// picture from shared memory and writes mouse and keys into a ring there. No window is ever opened. See docs/README.md.
#![windows_subsystem = "windows"]
use cef::*;
use std::sync::{atomic::{AtomicU32, Ordering::*}, Mutex};
use windows_sys::Win32::{Foundation::*, System::{Memory::*, Threading::*}};

const W: i32 = 1280;
const H: i32 = 720;
const BAR: i32 = 76;            // tabs + address
const OSK: i32 = 270;           // the on-screen keyboard for the controller
const BUFS: usize = 3;
const HEAD: usize = 8192;       // bytes before the pictures
const RING: usize = 256;
#[repr(C)]
struct Event { kind: u32, a: i32, b: i32, c: i32, d: i32 }
/// The same struct is in GoriOnlineNative/Computer.inc: change both.
#[repr(C)]
struct Shared {
    magic: u32, w: u32, h: u32, frame: AtomicU32, front: AtomicU32, beat: AtomicU32, ready: AtomicU32, loading: AtomicU32, cursor: AtomicU32, off: AtomicU32,
    head: AtomicU32, tail: AtomicU32, goto_seq: AtomicU32, full: AtomicU32, editable: AtomicU32, pad: u32, events: [Event; RING], goto_url: [u8; 1024], title: [u8; 256],
}
static mut SHM: *mut Shared = std::ptr::null_mut();
fn shm() -> &'static mut Shared { unsafe { &mut *SHM } }

#[derive(Default)]
struct Tab { id: i32, browser: Option<Browser>, px: Vec<u8>, w: i32, h: i32, url: String, title: String, load: bool, back: bool, fwd: bool, popup: Option<(Rect, Vec<u8>)> }
#[derive(Default)]
struct State { tabs: Vec<Tab>, bar: Tab, osk: Tab, osk_on: bool, pad: bool, cur: i32, next: i32, full: bool, dirty: bool, ui: bool, cmds: Vec<String>, focus_bar: bool, quit: bool }
static ST: Mutex<Option<State>> = Mutex::new(None);
/// Never call into CEF from inside: its callbacks come back here.
fn st<R>(f: impl FnOnce(&mut State) -> R) -> R { let mut g = ST.lock().unwrap_or_else(|e| e.into_inner()); f(g.get_or_insert_with(State::default)) }
impl State {
    fn tab(&mut self, id: i32) -> Option<&mut Tab> { if id == 0 { Some(&mut self.bar) } else if id < 0 { Some(&mut self.osk) } else { self.tabs.iter_mut().find(|t| t.id == id) } }
}
fn data_url(html: &str) -> String { let mut s = String::from("data:text/html;charset=utf-8,"); for b in html.bytes() { if b.is_ascii_alphanumeric() { s.push(b as char) } else { s += &format!("%{b:02X}") } } s }
fn js(s: &str) -> String { let mut o = String::from("\""); for c in s.chars() { match c { '"' | '\\' | '<' | '\n' | '\r' | '\u{2028}' | '\u{2029}' => o += &format!("\\u{:04x}", c as u32), c if (c as u32) < 32 => {} c => o.push(c) } } o.push('"'); o }

wrap_render_handler! {
    struct Render { id: i32 }
    impl RenderHandler {
        fn view_rect(&self, _b: Option<&mut Browser>, rect: Option<&mut Rect>) { let full = st(|s| s.full); if let Some(r) = rect { *r = Rect { x: 0, y: 0, width: W, height: if self.id < 0 { OSK } else if self.id == 0 { BAR } else if full { H } else { H - BAR } } } }
        fn screen_info(&self, _b: Option<&mut Browser>, i: Option<&mut ScreenInfo>) -> i32 { if let Some(i) = i { i.device_scale_factor = 1.0; i.depth = 24; i.depth_per_component = 8; i.rect = Rect { x: 0, y: 0, width: W, height: H }; i.available_rect = i.rect.clone(); } 1 }
        fn on_popup_show(&self, _b: Option<&mut Browser>, show: i32) { st(|s| { s.dirty = true; if let Some(t) = s.tab(self.id) { t.popup = if show != 0 { Some((Rect::default(), vec![])) } else { None } } }) }
        fn on_popup_size(&self, _b: Option<&mut Browser>, rect: Option<&Rect>) { st(|s| if let (Some(t), Some(r)) = (s.tab(self.id), rect) { if let Some(p) = &mut t.popup { p.0 = r.clone(); p.1.clear() } }) }
        fn on_virtual_keyboard_requested(&self, _b: Option<&mut Browser>, mode: TextInputMode) { let e = mode != TextInputMode::NONE; shm().editable.store(e as u32, Relaxed); st(|s| if s.pad || !e { s.osk_on = e; s.dirty = true }) }
        fn on_paint(&self, _b: Option<&mut Browser>, kind: PaintElementType, _d: Option<&[Rect]>, buffer: *const u8, w: i32, h: i32) {
            if buffer.is_null() || w <= 0 || h <= 0 { return } let src = unsafe { std::slice::from_raw_parts(buffer, (w * h * 4) as usize) };
            st(|s| { let cur = s.cur; if let Some(t) = s.tab(self.id) { if kind == PaintElementType::POPUP { if let Some(p) = &mut t.popup { p.0.width = w; p.0.height = h; p.1.clear(); p.1.extend_from_slice(src) } } else { t.px.clear(); t.px.extend_from_slice(src); t.w = w; t.h = h; } } if self.id <= 0 || self.id == cur { s.dirty = true } })
        }
    }
}
wrap_life_span_handler! {
    struct Life { id: i32 }
    impl LifeSpanHandler {
        fn on_before_popup(&self, _b: Option<&mut Browser>, _f: Option<&mut Frame>, _i: i32, url: Option<&CefString>, _n: Option<&CefString>, _d: WindowOpenDisposition, _g: i32, _p: Option<&PopupFeatures>, _w: Option<&mut WindowInfo>, _c: Option<&mut Option<Client>>, _s: Option<&mut BrowserSettings>, _e: Option<&mut Option<DictionaryValue>>, _j: Option<&mut i32>) -> i32 {
            if let Some(u) = url { let u = u.to_string(); st(|s| s.cmds.push(format!("new {u}"))) } 1      // a tab of its own, never a window
        }
        fn on_after_created(&self, b: Option<&mut Browser>) { let b = b.cloned(); st(|s| if let Some(t) = s.tab(self.id) { t.browser = b; s.ui = true }) }
        fn on_before_close(&self, _b: Option<&mut Browser>) { st(|s| { if self.id == 0 { s.bar.browser = None } else if self.id < 0 { s.osk.browser = None } else { s.tabs.retain(|t| t.id != self.id) } s.ui = true }) }
    }
}
wrap_load_handler! {
    struct Load { id: i32 }
    impl LoadHandler {
        fn on_loading_state_change(&self, _b: Option<&mut Browser>, l: i32, back: i32, fwd: i32) { st(|s| { if let Some(t) = s.tab(self.id) { t.load = l != 0; t.back = back != 0; t.fwd = fwd != 0 } s.ui = true }); if self.id == 0 && l == 0 { shm().ready.store(1, Release) } }
        fn on_load_error(&self, _b: Option<&mut Browser>, f: Option<&mut Frame>, code: Errorcode, text: Option<&CefString>, url: Option<&CefString>) {
            if code == Errorcode::from(sys::cef_errorcode_t::ERR_ABORTED) { return } let Some(f) = f else { return }; if f.is_main() == 0 { return }
            let esc = |s: Option<&CefString>| s.map(|s| s.to_string()).unwrap_or_default().replace('&', "&amp;").replace('<', "&lt;");
            f.load_url(Some(&CefString::from(data_url(&format!("<title>Problem loading page</title><body style='background:#10131c;color:#dfe6f2;font:18px Segoe UI,Tahoma,Arial;padding:120px 180px'><h1 style='font-weight:300'>This page can't be reached</h1><p>{}</p><p style='color:#93a0b8'>{}</p>", esc(url), esc(text))).as_str())));
        }
    }
}
wrap_display_handler! {
    struct Display { id: i32 }
    impl DisplayHandler {
        fn on_address_change(&self, _b: Option<&mut Browser>, f: Option<&mut Frame>, url: Option<&CefString>) { if f.map(|f| f.is_main()) == Some(0) { return } let u = url.map(|u| u.to_string()).unwrap_or_default(); st(|s| { if let Some(t) = s.tab(self.id) { t.url = if u.starts_with("data:") { String::new() } else { u } } s.ui = true }) }
        fn on_title_change(&self, _b: Option<&mut Browser>, title: Option<&CefString>) { let x = title.map(|u| u.to_string()).unwrap_or_default(); st(|s| { if let Some(t) = s.tab(self.id) { t.title = if x.starts_with("data:") { "New tab".into() } else { x } } s.ui = true }) }
        fn on_fullscreen_mode_change(&self, _b: Option<&mut Browser>, full: i32) { st(|s| if s.cur == self.id { s.cmds.push(format!("full {full}")) }) }
        fn on_console_message(&self, _b: Option<&mut Browser>, _l: LogSeverity, m: Option<&CefString>, _s: Option<&CefString>, _n: i32) -> i32 { if self.id <= 0 { if let Some(c) = m.map(|m| m.to_string()).as_deref().and_then(|m| m.strip_prefix("gb:")) { let c = c.to_string(); st(|s| s.cmds.push(c)) } } 1 }
        fn on_cursor_change(&self, _b: Option<&mut Browser>, _c: sys::HCURSOR, kind: CursorType, _i: Option<&CursorInfo>) -> i32 { shm().cursor.store(kind.get_raw() as u32, Relaxed); 1 }
    }
}
// no files are saved to the player's disk
wrap_download_handler! { struct Download; impl DownloadHandler { fn can_download(&self, _b: Option<&mut Browser>, _u: Option<&CefString>, _m: Option<&CefString>) -> i32 { 0 } } }
wrap_context_menu_handler! { struct Menu; impl ContextMenuHandler { fn on_before_context_menu(&self, _b: Option<&mut Browser>, _f: Option<&mut Frame>, _p: Option<&mut ContextMenuParams>, m: Option<&mut MenuModel>) { if let Some(m) = m { m.clear(); } } } }
wrap_client! {
    struct Page { id: i32 }
    impl Client {
        fn render_handler(&self) -> Option<RenderHandler> { Some(Render::new(self.id)) }
        fn life_span_handler(&self) -> Option<LifeSpanHandler> { Some(Life::new(self.id)) }
        fn load_handler(&self) -> Option<LoadHandler> { Some(Load::new(self.id)) }
        fn display_handler(&self) -> Option<DisplayHandler> { Some(Display::new(self.id)) }
        fn download_handler(&self) -> Option<DownloadHandler> { Some(Download::new()) }
        fn context_menu_handler(&self) -> Option<ContextMenuHandler> { Some(Menu::new()) }
    }
}
wrap_app! {
    struct Gori;
    impl App {
        fn on_before_command_line_processing(&self, _t: Option<&CefString>, c: Option<&mut CommandLine>) {
            let Some(c) = c else { return };      // drawn by the processor: the graphics card belongs to the game
            for s in ["disable-gpu", "disable-gpu-compositing", "in-process-gpu", "disable-extensions", "disable-component-update", "disable-background-networking", "disable-sync", "no-first-run", "disable-breakpad", "disable-spell-checking"] { c.append_switch(Some(&CefString::from(s))) }
            c.append_switch_with_value(Some(&CefString::from("autoplay-policy")), Some(&CefString::from("no-user-gesture-required"))); c.append_switch_with_value(Some(&CefString::from("renderer-process-limit")), Some(&CefString::from("3")));
        }
    }
}

fn open(id: i32, url: &str) {
    let info = WindowInfo::default().set_as_windowless(sys::HWND::default());
    let set = BrowserSettings { windowless_frame_rate: 30, background_color: 0xFFFFFFFF, ..Default::default() };
    browser_host_create_browser(Some(&info), Some(&mut Page::new(id)), Some(&CefString::from(url)), Some(&set), None, None);
}
fn new_tab(url: &str) {
    let r = st(|s| { if s.tabs.len() >= 8 { return None } s.next += 1; let id = s.next; s.tabs.push(Tab { id, title: "New tab".into(), ..Default::default() }); Some(id) });
    if let Some(id) = r { select(id); open(id, url) }
}
fn select(id: i32) {
    let was_full = st(|s| { s.cur = id; s.dirty = true; s.ui = true; s.focus_bar = false; std::mem::take(&mut s.full) });
    let all: Vec<_> = st(|s| s.tabs.iter().filter_map(|t| t.browser.clone().map(|b| (t.id, b))).collect());
    for (i, b) in all { if let Some(h) = b.host() { h.was_hidden((i != id) as i32); h.set_focus((i == id) as i32); if was_full { h.was_resized() } if i == id { h.invalidate(PaintElementType::VIEW) } } }
}
fn current() -> Option<Browser> { st(|s| { let c = s.cur; s.tab(c).and_then(|t| t.browser.clone()) }) }
fn address(q: &str) -> String {
    let q = q.trim(); if q.contains("://") || q.starts_with("about:") { return q.into() }
    if !q.contains(' ') && q.contains('.') && !q.ends_with('.') { return format!("https://{q}") }
    let mut s = String::from("https://duckduckgo.com/?q="); for b in q.bytes() { if b.is_ascii_alphanumeric() { s.push(b as char) } else if b == b' ' { s.push('+') } else { s += &format!("%{b:02X}") } } s
}
fn go(url: &str) { match current().and_then(|b| b.main_frame()) { Some(f) => f.load_url(Some(&CefString::from(url))), None => new_tab(url) } }
fn command(c: &str) {
    let (k, v) = c.split_once(' ').unwrap_or((c, "")); let id = v.parse().unwrap_or(0);
    match k {
        "back" => if let Some(b) = current() { b.go_back() }, "fwd" => if let Some(b) = current() { b.go_forward() },
        "reload" => if let Some(b) = current() { if b.is_loading() != 0 { b.stop_load() } else { b.reload() } }
        "home" => go(&data_url(include_str!("home.html"))), "go" => if !v.trim().is_empty() { focus(false); go(&address(v)) },
        "new" => new_tab(&if v.is_empty() { data_url(include_str!("home.html")) } else { v.to_string() }), "tab" => select(id),
        "close" => {
            let (b, next) = st(|s| { let i = s.tabs.iter().position(|t| t.id == id); let b = i.and_then(|i| s.tabs[i].browser.clone()); let n = if s.cur == id { s.tabs.iter().filter(|t| t.id != id).last().map(|t| t.id).unwrap_or(0) } else { s.cur }; (b, n) });
            if let Some(h) = b.and_then(|b| b.host()) { h.close_browser(1) } if next == 0 { shm().off.fetch_add(1, AcqRel); new_tab(&data_url(include_str!("home.html"))) } else { select(next) }
        }
        "off" => { shm().off.fetch_add(1, AcqRel); }
        "osk" => st(|s| { s.osk_on = id != 0; s.dirty = true }),
        "chr" => key(id, true), "vk" => key(id, false), "txt" => for c in v.chars() { key(c as i32, true) },
        "full" => { shm().full.store((id != 0) as u32, Relaxed); st(|s| { s.full = id != 0; s.dirty = true }); if let Some(h) = current().and_then(|b| b.host()) { h.was_resized() } }
        _ => {}
    }
}
fn focus(bar: bool) {
    if st(|s| std::mem::replace(&mut s.focus_bar, bar)) == bar { return }
    let b = st(|s| s.bar.browser.clone()); for (b, on) in [(b, bar), (current(), !bar)] { if let Some(h) = b.and_then(|b| b.host()) { h.set_focus(on as i32) } }
}
/// Where the keys go: the address bar or the page.
fn typing() -> Option<BrowserHost> { let b = if st(|s| s.focus_bar) { st(|s| s.bar.browser.clone()) } else { current() }; b.and_then(|b| b.host()) }
/// A key of the on-screen keyboard: a character, or a virtual key.
fn key(c: i32, text: bool) {
    let Some(h) = typing() else { return }; let ev = |type_, code: i32, ch: u16| h.send_key_event(Some(&KeyEvent { type_, windows_key_code: code, character: ch, unmodified_character: ch, ..Default::default() }));
    if text { ev(KeyEventType::CHAR, c, c as u16) } else { ev(KeyEventType::RAWKEYDOWN, c, 0); if c == 13 || c == 8 { ev(KeyEventType::CHAR, c, c as u16) } ev(KeyEventType::KEYUP, c, 0) }
}
fn event(e: &Event, m: &mut (i32, i32)) {
    let over = |y: i32| st(|s| if s.osk_on && y >= H - OSK { (s.osk.browser.clone(), y - H + OSK, None) } else if !s.full && y < BAR { (s.bar.browser.clone(), y, Some(true)) } else { let f = s.full; let c = s.cur; (s.tab(c).and_then(|t| t.browser.clone()), if f { y } else { y - BAR }, Some(false)) });
    match e.kind {
        1 => { *m = (e.a, e.b); let (b, y, _) = over(e.b); if let Some(h) = b.and_then(|b| b.host()) { h.send_mouse_move_event(Some(&MouseEvent { x: e.a, y, modifiers: e.c as u32 }), 0) } }
        2 => { let (b, y, bar) = over(m.1); if let (true, Some(bar)) = (e.b != 0, bar) { focus(bar) } let k = match e.a { 0 => MouseButtonType::LEFT, 1 => MouseButtonType::RIGHT, _ => MouseButtonType::MIDDLE }; if let Some(h) = b.and_then(|b| b.host()) { h.send_mouse_click_event(Some(&MouseEvent { x: m.0, y, modifiers: e.d as u32 }), k, (e.b == 0) as i32, e.c.max(1)) } }
        3 => { let (b, y, _) = over(m.1); if let Some(h) = b.and_then(|b| b.host()) { h.send_mouse_wheel_event(Some(&MouseEvent { x: m.0, y, modifiers: 0 }), e.a, e.b) } }
        4 | 5 => {      // key: a = 0 down, 1 up; b = virtual key; c = lparam; d = modifiers. char: b = utf-16 unit
            let ch = if e.kind == 5 { e.b as u16 } else { 0 };
            let k = KeyEvent { type_: if e.kind == 5 { KeyEventType::CHAR } else if e.a == 0 { KeyEventType::RAWKEYDOWN } else { KeyEventType::KEYUP }, windows_key_code: e.b, native_key_code: e.c, modifiers: e.d as u32, character: ch, unmodified_character: ch, ..Default::default() };
            if let Some(h) = typing() { h.send_key_event(Some(&k)) }
        }
        6 => { let show = e.a != 0; let v = st(|s| [s.bar.browser.clone(), { let c = s.cur; s.tab(c).and_then(|t| t.browser.clone()) }]); for h in v.into_iter().flatten().filter_map(|b| b.host()) { h.was_hidden(!show as i32); h.set_audio_muted(!show as i32); if show { h.invalidate(PaintElementType::VIEW) } } }
        7 => command(["home", "back", "fwd", "reload", "new"][(e.a as usize).min(4)]),
        8 => { focus(true); if let Some(f) = st(|s| s.bar.browser.clone()).and_then(|b| b.main_frame()) { f.execute_java_script(Some(&CefString::from("addr()")), None, 0) } }
        9 => st(|s| s.quit = true),
        10 => st(|s| { s.osk_on = !s.osk_on; s.dirty = true }),
        11 => st(|s| { s.pad = e.a != 0; if !s.pad { s.osk_on = false } s.dirty = true }),
        _ => {}
    }
}
/// The tab's picture under the bar, into the next of the three buffers.
fn present(base: *mut u8) {
    let i = (shm().front.load(Relaxed) as usize + 1) % BUFS; let size = (W * H * 4) as usize; let out = unsafe { std::slice::from_raw_parts_mut(base.add(HEAD + i * size), size) };
    st(|s| {
        s.dirty = false; let full = s.full; let cur = s.cur; let top = if full { 0 } else { BAR };
        fn blit(out: &mut [u8], px: &[u8], w: i32, h: i32, x0: i32, y0: i32) { for y in 0..h { let ty = y + y0; if ty < 0 || ty >= H { continue } let (a, n) = ((-x0).max(0), (w.min(W - x0))); if n <= a { continue } let (s, d) = (((y * w + a) * 4) as usize, ((ty * W + x0 + a) * 4) as usize); let l = ((n - a) * 4) as usize; if s + l <= px.len() { out[d..d + l].copy_from_slice(&px[s..s + l]) } } }
        if !full { blit(out, &s.bar.px, s.bar.w, s.bar.h, 0, 0) } let y1 = (top * W * 4) as usize;
        match s.tab(cur) { Some(t) if !t.px.is_empty() => { if t.h < H - top { out[y1..].fill(255) } blit(out, &t.px, t.w, t.h, 0, top); if let Some((r, p)) = &t.popup { blit(out, p, r.width, r.height, r.x, r.y + top) } } _ => out[y1..].fill(24) }
        if s.osk_on { blit(out, &s.osk.px, s.osk.w, s.osk.h, 0, H - OSK) }
    });
    shm().front.store(i as u32, Release); shm().frame.fetch_add(1, AcqRel);
}
fn arg(k: &str) -> Option<String> { std::env::args().find_map(|a| a.strip_prefix(k).map(|s| s.to_string())) }

fn main() {
    let _ = api_hash(sys::CEF_API_VERSION_LAST, 0); let args = args::Args::new(); let mut app = Gori::new();
    if execute_process(Some(args.as_main_args()), Some(&mut app), std::ptr::null_mut()) >= 0 { return }
    let (Some(name), Some(data)) = (arg("--gb-shm="), arg("--gb-data=")) else { return };
    let wide: Vec<u16> = name.encode_utf16().chain([0]).collect(); let total = HEAD + BUFS * (W * H * 4) as usize;
    let base = unsafe { let m = OpenFileMappingW(FILE_MAP_ALL_ACCESS, 0, wide.as_ptr()); if m.is_null() { return } MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, total).Value as *mut u8 };
    if base.is_null() { return } unsafe { SHM = base as *mut Shared } if shm().magic != 0x4252_4731 { return }
    let parent = arg("--gb-parent=").and_then(|p| p.parse().ok()).map(|p: u32| unsafe { OpenProcess(PROCESS_SYNCHRONIZE, 0, p) }).unwrap_or(std::ptr::null_mut());
    let set = Settings { no_sandbox: 1, windowless_rendering_enabled: 1, root_cache_path: CefString::from(data.as_str()), cache_path: CefString::from(format!("{data}\\profile").as_str()), persist_session_cookies: 1, log_file: CefString::from(format!("{data}\\browser.log").as_str()), log_severity: if arg("--gb-verbose").is_some() { LogSeverity::from(sys::cef_log_severity_t::LOGSEVERITY_VERBOSE) } else { LogSeverity::from(sys::cef_log_severity_t::LOGSEVERITY_ERROR) }, background_color: 0xFFFFFFFF, ..Default::default() };
    if initialize(Some(args.as_main_args()), Some(&set), Some(&mut app), std::ptr::null_mut()) == 0 { shm().ready.store(99, Release); return }
    open(0, &data_url(include_str!("bar.html"))); open(-1, &data_url(include_str!("osk.html"))); new_tab(&data_url(include_str!("home.html")));
    let (mut mouse, mut seq, mut left) = ((0, 0), shm().goto_seq.load(Acquire), 0u32);
    loop {
        do_message_loop_work(); shm().beat.fetch_add(1, Relaxed);
        loop { let t = shm().tail.load(Relaxed); if t == shm().head.load(Acquire) { break } let e = unsafe { std::ptr::read_volatile(&shm().events[t as usize % RING]) }; shm().tail.store(t.wrapping_add(1), Release); event(&e, &mut mouse) }
        let g = shm().goto_seq.load(Acquire); if g != seq { seq = g; let u = &shm().goto_url; let n = u.iter().position(|b| *b == 0).unwrap_or(u.len()); go(&address(&String::from_utf8_lossy(&u[..n]))) }
        for c in st(|s| std::mem::take(&mut s.cmds)) { command(&c) }
        let ui = st(|s| if std::mem::take(&mut s.ui) && s.bar.browser.is_some() {
            let cur = s.cur; let tabs: Vec<_> = s.tabs.iter().map(|t| format!("{{id:{},title:{}}}", t.id, js(&t.title))).collect(); let t = s.tab(cur)?; let title = t.title.clone(); let load = t.load;
            Some((format!("window.set&&set({{cur:{cur},url:{},load:{},back:{},fwd:{},tabs:[{}]}})", js(&t.url), load as i32, t.back as i32, t.fwd as i32, tabs.join(",")), title, load, s.bar.browser.clone()))
        } else { None });
        if let Some((code, title, load, bar)) = ui { shm().loading.store(load as u32, Relaxed); let mut n = title.len().min(255); while !title.is_char_boundary(n) { n -= 1 } let t = &mut shm().title; t[..n].copy_from_slice(&title.as_bytes()[..n]); t[n] = 0; if let Some(f) = bar.and_then(|b| b.main_frame()) { f.execute_java_script(Some(&CefString::from(code.as_str())), None, 0) } }
        if st(|s| s.dirty) { present(base) }
        if st(|s| s.quit) || (!parent.is_null() && unsafe { WaitForSingleObject(parent, 0) } == WAIT_OBJECT_0) {      // the game has gone: close the pages, then leave
            if left == 0 { let all: Vec<_> = st(|s| { s.quit = true; s.tabs.iter().chain([&s.bar, &s.osk]).filter_map(|t| t.browser.clone()).collect() }); for b in all { if let Some(h) = b.host() { h.close_browser(1) } } }
            left += 1; if left > 150 || st(|s| s.tabs.is_empty() && s.bar.browser.is_none()) { break }
        }
        std::thread::sleep(std::time::Duration::from_millis(5));
    }
    shutdown();
}
