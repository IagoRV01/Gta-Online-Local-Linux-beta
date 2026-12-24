//! A window without the system's frame (our own title bar), or no window at all: `GLO_SHOT="<steps>"` plays a script against
//! the app off-screen and writes pictures, so it can be tested without disturbing anybody.
use crate::{gpu::{Canvas, Gpu}, text::TextSys, ui::*};
use std::{sync::Arc, time::{Duration, Instant}};
use winit::{application::ApplicationHandler, dpi::{LogicalSize, PhysicalPosition}, event::{ElementState, MouseButton, MouseScrollDelta, WindowEvent}, event_loop::{ActiveEventLoop, ControlFlow, EventLoop}, keyboard::{Key as WKey, ModifiersState, NamedKey, PhysicalKey}, window::{CursorIcon, ResizeDirection, Window, WindowId}};

pub trait App {
    fn theme(&self) -> Theme;
    fn frame(&mut self, ui: &mut Ui);
    /// after `frame`, before it is drawn: the app's own pictures (gpu.rs Gfx)
    fn paint(&mut self, _g: &mut crate::gpu::Gfx) {}
    /// how long the picture may stay still when nothing on it moves (s)
    fn idle(&self, focused: bool) -> f32 { if focused { 0.25 } else { 0.6 } }
    /// the window's X: false keeps it open (the app shows its own question)
    fn close(&mut self) -> bool { true }
    /// the app wants to end
    fn done(&self) -> bool { false }
}
pub struct Options { pub title: &'static str, pub app_id: &'static str, pub size: (f32, f32), pub min: (f32, f32), pub icon: Option<(u32, u32, Vec<u8>)> }

struct Win { window: Arc<Window>, canvas: Canvas }
struct Shell<A: App> {
    app: A, o: Options, text: TextSys, mem: Mem, gpu: Option<Gpu>, win: Option<Win>,
    input: Input, mods: ModifiersState, clip: Option<arboard::Clipboard>, clicked: (Instant, f32, f32),
    start: Instant, last: Instant, next: Instant, hidden: bool, error: Option<String>,
}

/// the window's icon from a PNG
pub fn icon(png: &[u8]) -> Option<(u32, u32, Vec<u8>)> { let i = image::load_from_memory(png).ok()?.into_rgba8(); Some((i.width(), i.height(), i.into_raw())) }
pub fn run<A: App>(o: Options, app: A) -> Result<(), String> {
    if let Ok(steps) = std::env::var("GLO_SHOT") { return shots(o, app, &steps); }
    let el = EventLoop::new().map_err(|e| e.to_string())?;
    let now = Instant::now();
    let mut s = Shell { app, o, text: TextSys::new(), mem: Mem::default(), gpu: None, win: None, input: Input { focused: true, mx: -1.0, my: -1.0, ..Default::default() }, mods: ModifiersState::empty(), clip: None, clicked: (now, -9.0, -9.0), start: now, last: now, next: now, hidden: false, error: None };
    el.run_app(&mut s).map_err(|e| e.to_string())?;
    s.error.map_or(Ok(()), Err)
}

const EDGE: f32 = 6.0;
impl<A: App> Shell<A> {
    fn edge(&self, w: &Window) -> Option<ResizeDirection> {
        if w.is_maximized() { return None; }
        let k = w.scale_factor() as f32;
        let s = w.inner_size();
        let (sw, sh, x, y) = (s.width as f32 / k, s.height as f32 / k, self.input.mx, self.input.my);
        let (l, r, t, b) = (x < EDGE, x > sw - EDGE, y < EDGE, y > sh - EDGE);
        Some(match (l, r, t, b) {
            (true, _, true, _) => ResizeDirection::NorthWest, (_, true, true, _) => ResizeDirection::NorthEast,
            (true, _, _, true) => ResizeDirection::SouthWest, (_, true, _, true) => ResizeDirection::SouthEast,
            (true, ..) => ResizeDirection::West, (_, true, ..) => ResizeDirection::East, (_, _, true, _) => ResizeDirection::North, (_, _, _, true) => ResizeDirection::South,
            _ => return None,
        })
    }
    fn draw(&mut self, el: &ActiveEventLoop) {
        let (Some(gpu), Some(win)) = (&mut self.gpu, &mut self.win) else { return };
        let size = win.window.inner_size();
        if size.width == 0 || size.height == 0 { return; }
        let scale = win.window.scale_factor() as f32;
        let dt = self.last.elapsed().as_secs_f32().min(0.05);
        self.last = Instant::now();
        gpu.resize(&mut win.canvas, size.width, size.height);
        let input = self.input.clone();
        self.input.text.clear(); self.input.keys.clear(); self.input.dropped.clear();
        (self.input.pressed, self.input.released, self.input.right, self.input.double, self.input.wheel) = (false, false, false, false, 0.0);
        let mut ui = Ui::new(&mut self.text, &mut self.mem, input, self.app.theme(), (size.width as f32 / scale, size.height as f32 / scale), scale, self.start.elapsed().as_secs_f32(), dt);
        ui.maximized = win.window.is_maximized();
        self.app.frame(&mut ui);
        ui.end();
        let p = ui.p.finish();
        gpu.sync_images(&self.mem.images);
        self.app.paint(&mut gpu.gfx());
        gpu.render(&mut win.canvas, &p);
        let m = &mut self.mem;
        if let Some(t) = m.copy.take() { if self.clip.is_none() { self.clip = arboard::Clipboard::new().ok(); } if let Some(c) = &mut self.clip { let _ = c.set_text(t); } }
        if std::mem::take(&mut m.want_paste) { if self.clip.is_none() { self.clip = arboard::Clipboard::new().ok(); } m.paste = self.clip.as_mut().and_then(|c| c.get_text().ok()); m.moving = true; }
        let mut icon = match m.cursor { Cursor::Arrow => CursorIcon::Default, Cursor::Hand => CursorIcon::Pointer, Cursor::Text => CursorIcon::Text, Cursor::Grab => CursorIcon::Grab, Cursor::Grabbing => CursorIcon::Grabbing };
        let drag = std::mem::take(&mut m.drag_window);
        let op = m.window_op.take();
        let moving = m.moving;
        let win = self.win.as_ref().expect("window");
        if let Some(e) = self.edge(&win.window) { icon = CursorIcon::from(e); }
        win.window.set_cursor(icon);
        if drag && self.edge(&win.window).is_none() { let _ = win.window.drag_window(); self.input.down = false; }
        match op {
            Some(WindowOp::Minimize) => win.window.set_minimized(true),
            Some(WindowOp::Maximize) => win.window.set_maximized(!win.window.is_maximized()),
            Some(WindowOp::Close) => if self.app.close() { el.exit(); },
            None => {}
        }
        if self.app.done() { el.exit(); }
        self.next = Instant::now() + if moving && !self.hidden { Duration::ZERO } else { Duration::from_secs_f32(self.app.idle(self.input.focused && !self.hidden)) };
    }
    fn wake(&mut self) { self.next = Instant::now(); }
}

impl<A: App> ApplicationHandler for Shell<A> {
    fn resumed(&mut self, el: &ActiveEventLoop) {
        if self.win.is_some() { return; }
        let mut a = Window::default_attributes().with_title(self.o.title).with_inner_size(LogicalSize::new(self.o.size.0, self.o.size.1)).with_min_inner_size(LogicalSize::new(self.o.min.0, self.o.min.1)).with_decorations(false).with_visible(false);
        if let Some((w, h, px)) = &self.o.icon { a = a.with_window_icon(winit::window::Icon::from_rgba(px.clone(), *w, *h).ok()); }
        #[cfg(windows)]
        { use winit::platform::windows::WindowAttributesExtWindows; a = a.with_undecorated_shadow(true); }
        #[cfg(target_os = "linux")]
        { use winit::platform::wayland::WindowAttributesExtWayland; a = a.with_name(self.o.app_id, self.o.app_id); }
        let made = (|| -> Result<(), String> {
            let window = Arc::new(el.create_window(a).map_err(|e| e.to_string())?);
            if let Some(m) = window.current_monitor() {   // in the middle, and never larger than the screen
                let (s, k) = (m.size(), window.scale_factor());
                let want = window.inner_size();
                let (w, h) = (want.width.min((s.width as f64 * 0.94) as u32), want.height.min((s.height as f64 * 0.90) as u32));
                if (w, h) != (want.width, want.height) { let _ = window.request_inner_size(winit::dpi::PhysicalSize::new(w, h)); }
                window.set_outer_position(PhysicalPosition::new(m.position().x + (s.width as i32 - w as i32) / 2, m.position().y + ((s.height as i32 - h as i32) / 2 - (12.0 * k) as i32).max(0)));
            }
            #[cfg(windows)]
            {   // Windows 11's round corners
                use winit::raw_window_handle::{HasWindowHandle, RawWindowHandle};
                if let Ok(RawWindowHandle::Win32(h)) = window.window_handle().map(|h| h.as_raw()) {
                    let round: u32 = 2;
                    unsafe { windows_sys::Win32::Graphics::Dwm::DwmSetWindowAttribute(h.hwnd.get() as _, 33, (&round as *const u32).cast(), 4); }
                }
            }
            let mut gpu = Gpu::new(Some(&window))?;
            let s = window.inner_size();
            let canvas = gpu.window_canvas(&window, s.width, s.height)?;
            self.gpu = Some(gpu);
            self.win = Some(Win { window, canvas });
            Ok(())
        })();
        if let Err(e) = made { self.error = Some(e); el.exit(); return; }
        self.draw(el);
        if let Some(w) = &self.win { w.window.set_visible(true); w.window.focus_window(); }
    }
    fn window_event(&mut self, el: &ActiveEventLoop, _: WindowId, e: WindowEvent) {
        let k = self.win.as_ref().map_or(1.0, |w| w.window.scale_factor() as f32);
        match e {
            WindowEvent::RedrawRequested => { self.draw(el); return; }
            WindowEvent::CloseRequested => { if self.app.close() { el.exit(); } }
            WindowEvent::CursorMoved { position, .. } => { self.input.mx = position.x as f32 / k; self.input.my = position.y as f32 / k; }
            WindowEvent::CursorLeft { .. } => { if !self.input.down { self.input.mx = -1.0; self.input.my = -1.0; } }
            WindowEvent::MouseInput { state, button, .. } => match (button, state) {
                (MouseButton::Left, ElementState::Pressed) => {
                    if let Some(w) = &self.win { if let Some(d) = self.edge(&w.window) { let _ = w.window.drag_resize_window(d); return; } }
                    let (at, x, y) = self.clicked;
                    self.input.double = at.elapsed() < Duration::from_millis(380) && (x - self.input.mx).abs() + (y - self.input.my).abs() < 6.0;
                    self.clicked = (Instant::now(), self.input.mx, self.input.my);
                    self.input.down = true; self.input.pressed = true;
                }
                (MouseButton::Left, ElementState::Released) => { self.input.down = false; self.input.released = true; }
                (MouseButton::Right, ElementState::Pressed) => { self.input.right = true; self.input.rdown = true; }
                (MouseButton::Right, ElementState::Released) => self.input.rdown = false,
                _ => {}
            },
            WindowEvent::MouseWheel { delta, .. } => self.input.wheel += match delta { MouseScrollDelta::LineDelta(_, y) => y, MouseScrollDelta::PixelDelta(p) => p.y as f32 / 60.0 / k },
            WindowEvent::ModifiersChanged(m) => { self.mods = m.state(); self.input.shift = self.mods.shift_key(); self.input.ctrl = self.mods.control_key(); }
            WindowEvent::Focused(f) => { self.input.focused = f; if !f { self.input.down = false; self.input.rdown = false; self.input.held.clear(); } }
            WindowEvent::Occluded(h) => self.hidden = h,
            WindowEvent::DroppedFile(p) => self.input.dropped.push(p),
            WindowEvent::Resized(_) => { self.draw(el); return; }
            WindowEvent::KeyboardInput { event, .. } if event.state == ElementState::Released => { if let PhysicalKey::Code(c) = event.physical_key { self.input.held.remove(&c); } }
            WindowEvent::KeyboardInput { event, .. } => {
                if let PhysicalKey::Code(c) = event.physical_key { self.input.held.insert(c); }
                let ctrl = self.mods.control_key() && !self.mods.alt_key();
                let key = match &event.logical_key {
                    WKey::Named(n) => match n {
                        NamedKey::Enter => Some(Key::Enter), NamedKey::Escape => Some(Key::Esc), NamedKey::Tab => Some(Key::Tab), NamedKey::Backspace => Some(Key::Back), NamedKey::Delete => Some(Key::Del),
                        NamedKey::ArrowLeft => Some(Key::Left), NamedKey::ArrowRight => Some(Key::Right), NamedKey::ArrowUp => Some(Key::Up), NamedKey::ArrowDown => Some(Key::Down),
                        NamedKey::Home => Some(Key::Home), NamedKey::End => Some(Key::End), NamedKey::PageUp => Some(Key::PageUp), NamedKey::PageDown => Some(Key::PageDown), NamedKey::F5 => Some(Key::F5), _ => None,
                    },
                    WKey::Character(c) if ctrl => match c.to_lowercase().as_str() { "a" => Some(Key::SelectAll), "c" => Some(Key::Copy), "x" => Some(Key::Cut), "v" => Some(Key::Paste), _ => None },
                    _ => None,
                };
                if let Some(k) = key { self.input.keys.push(k); }
                else if !ctrl { if let Some(t) = &event.text { self.input.text.extend(t.chars().filter(|c| !c.is_control())); } }
            }
            _ => return,
        }
        self.wake();
    }
    fn about_to_wait(&mut self, el: &ActiveEventLoop) {
        if Instant::now() >= self.next { if let Some(w) = &self.win { w.window.request_redraw(); } self.next = Instant::now() + Duration::from_millis(250); }
        el.set_control_flow(ControlFlow::WaitUntil(self.next));
    }
}

/// steps, apart by ';':  size W H scale | wait s | move x y | click x y | rclick x y | drag x y X Y | rdrag x y X Y | hold W Space s | wheel x y n | type text | key name | shot file.png
/// film file.mkv (every frame from here on, 30 a second, through GLO_FFMPEG) | film off; drag and rdrag take the seconds they last as a fifth number
fn shots<A: App>(o: Options, mut app: A, steps: &str) -> Result<(), String> {
    let mut gpu = Gpu::new(None)?;
    eprintln!("{} off-screen on {}", o.title, gpu.name());
    let (mut w, mut h, mut k) = (o.size.0, o.size.1, 1.0f32);
    let mut canvas = gpu.create_offscreen(w as u32, h as u32);
    let (mut text, mut mem) = (TextSys::new(), Mem::default());
    let (mut i, mut t) = (Input { focused: true, mx: -1.0, my: -1.0, ..Default::default() }, 0.0f32);
    const DT: f32 = 1.0 / 30.0;
    let film: std::cell::RefCell<Option<std::process::Child>> = Default::default();
    let mut frame = |i: &mut Input, app: &mut A, w: f32, h: f32, k: f32, canvas: &mut Canvas| {
        let at = Instant::now();
        gpu.resize(canvas, (w * k) as u32, (h * k) as u32);
        let mut ui = Ui::new(&mut text, &mut mem, i.clone(), app.theme(), (w, h), k, t, DT);
        app.frame(&mut ui);
        ui.end();
        let p = ui.p.finish();
        gpu.sync_images(&mem.images);
        app.paint(&mut gpu.gfx());
        gpu.render(canvas, &p);
        if let Some(pipe) = film.borrow_mut().as_mut().and_then(|c| c.stdin.as_mut()) { let _ = std::io::Write::write_all(pipe, &canvas.pixels); }
        if let Some(c) = mem.copy.take() { eprintln!("copied: {} characters", c.len()); if let Some(f) = std::env::var_os("GLO_COPY") { let _ = std::fs::write(f, c); } }
        if let Some(op) = mem.window_op.take() { eprintln!("window: {op:?}"); if op == WindowOp::Close { eprintln!("closes: {}", app.close()); } }
        (i.pressed, i.released, i.right, i.double, i.wheel) = (false, false, false, false, 0.0);
        i.keys.clear(); i.text.clear();
        t += DT;
        if let Some(d) = Duration::from_secs_f32(DT).checked_sub(at.elapsed()) { std::thread::sleep(d); }
    };
    for step in steps.split(';').map(str::trim).filter(|s| !s.is_empty()) {
        let (op, rest) = step.split_once(' ').unwrap_or((step, ""));
        let n: Vec<f32> = rest.split_whitespace().filter_map(|v| v.parse().ok()).collect();
        let g = |k: usize| n.get(k).copied().unwrap_or(0.0);
        match op {
            "size" => { (w, h) = (g(0), g(1)); k = if n.len() > 2 { g(2) } else { 1.0 }; }
            "wait" => for _ in 0..(g(0) / DT).ceil() as usize { frame(&mut i, &mut app, w, h, k, &mut canvas); },
            "move" => { (i.mx, i.my) = (g(0), g(1)); for _ in 0..8 { frame(&mut i, &mut app, w, h, k, &mut canvas); } }
            "click" | "rclick" => {
                (i.mx, i.my) = (g(0), g(1));
                frame(&mut i, &mut app, w, h, k, &mut canvas);
                if op == "rclick" { i.right = true; frame(&mut i, &mut app, w, h, k, &mut canvas); continue; }
                i.pressed = true; i.down = true; frame(&mut i, &mut app, w, h, k, &mut canvas);
                i.released = true; i.down = false; frame(&mut i, &mut app, w, h, k, &mut canvas);
            }
            "drag" => {
                (i.mx, i.my) = (g(0), g(1)); i.pressed = true; i.down = true; frame(&mut i, &mut app, w, h, k, &mut canvas);
                let turns = if n.len() > 4 { (g(4) / DT) as usize } else { 10 };
                for s in 1..=turns { let f = s as f32 / turns as f32; let f = if turns > 10 { f * f * (3.0 - 2.0 * f) } else { f }; (i.mx, i.my) = (g(0) + (g(2) - g(0)) * f, g(1) + (g(3) - g(1)) * f); frame(&mut i, &mut app, w, h, k, &mut canvas); }
                i.released = true; i.down = false; frame(&mut i, &mut app, w, h, k, &mut canvas);
            }
            "rdrag" => {
                (i.mx, i.my) = (g(0), g(1)); i.right = true; i.rdown = true; frame(&mut i, &mut app, w, h, k, &mut canvas);
                let turns = if n.len() > 4 { (g(4) / DT) as usize } else { 10 };
                for s in 1..=turns { let f = s as f32 / turns as f32; let f = if turns > 10 { f * f * (3.0 - 2.0 * f) } else { f }; (i.mx, i.my) = (g(0) + (g(2) - g(0)) * f, g(1) + (g(3) - g(1)) * f); frame(&mut i, &mut app, w, h, k, &mut canvas); }
                i.rdown = false; frame(&mut i, &mut app, w, h, k, &mut canvas);
            }
            "hold" => {   // hold W A Space 1.5
                use winit::keyboard::KeyCode::*;
                i.held = rest.split_whitespace().filter_map(|k| Some(match k { "W" => KeyW, "A" => KeyA, "S" => KeyS, "D" => KeyD, "R" => KeyR, "F" => KeyF, "Space" => Space, "Shift" => ShiftLeft, _ => return None })).collect();
                for _ in 0..(g(0) / DT).ceil() as usize { frame(&mut i, &mut app, w, h, k, &mut canvas); }
                i.held.clear();
            }
            "wheel" => { (i.mx, i.my) = (g(0), g(1)); i.wheel = g(2); for _ in 0..12 { frame(&mut i, &mut app, w, h, k, &mut canvas); } }
            "type" => { i.text = rest.into(); frame(&mut i, &mut app, w, h, k, &mut canvas); }
            "key" => {
                let key = match rest { "enter" => Key::Enter, "esc" => Key::Esc, "tab" => Key::Tab, "back" => Key::Back, "del" => Key::Del, "left" => Key::Left, "right" => Key::Right, "up" => Key::Up, "down" => Key::Down, "home" => Key::Home, "end" => Key::End, "all" => Key::SelectAll, _ => return Err(format!("key {rest}?")) };
                i.keys.push(key); frame(&mut i, &mut app, w, h, k, &mut canvas);
            }
            "film" => {
                if let Some(mut c) = film.borrow_mut().take() { drop(c.stdin.take()); let _ = c.wait(); }
                if rest != "off" {
                    let ff = std::env::var("GLO_FFMPEG").unwrap_or("ffmpeg".into());
                    let size = format!("{}x{}", (w * k) as u32, (h * k) as u32);
                    *film.borrow_mut() = Some(std::process::Command::new(ff).args(["-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgra", "-s", &size, "-r", "30", "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "12", "-pix_fmt", "yuv420p", rest])
                        .stdin(std::process::Stdio::piped()).spawn().map_err(|e| format!("film: {e}"))?);
                }
            }
            "shot" => {
                frame(&mut i, &mut app, w, h, k, &mut canvas);
                let (pw, ph) = ((w * k) as u32, (h * k) as u32);
                let rgb: Vec<u8> = canvas.pixels.chunks_exact(4).flat_map(|p| [p[2], p[1], p[0]]).collect();
                image::save_buffer(rest, &rgb, pw, ph, image::ExtendedColorType::Rgb8).map_err(|e| format!("{rest}: {e}"))?;
                eprintln!("{rest}: {pw}x{ph}");
            }
            _ => return Err(format!("step {step}?")),
        }
    }
    if let Some(mut c) = film.borrow_mut().take() { drop(c.stdin.take()); let _ = c.wait(); }
    Ok(())
}
