use glo_ui::*;
struct D { tint: f32, v: String }
impl App for D {
    fn theme(&self) -> Theme { NIGHT }
    fn frame(&mut self, ui: &mut Ui) {
        ui.p.scene(Rect::new(0.0, 0.0, ui.w, ui.h), 0.0, ui.t, 0.0, 0.0, self.tint, 3.0, 1.0);
        let bar = ui.title_bar(40.0);
        ui.drag_area(bar);
        ui.p.text_t(60.0, 130.0, "LOCAL ONLINE", 54.0, W::Black, WHITE, Align::Left, -1.0);
        ui.panel(Rect::new(60.0, 170.0, 640.0, 330.0), 18.0);
        ui.button("a", Rect::new(84.0, 200.0, 180.0, 52.0), "play", "Jugar", Kind::Primary);
        ui.button("b", Rect::new(280.0, 200.0, 170.0, 52.0), "plus", "Añadir", Kind::Normal);
        ui.button("c", Rect::new(466.0, 200.0, 170.0, 52.0), "trash", "Borrar", Kind::Danger);
        let mut v = std::mem::take(&mut self.v); ui.field("f", Rect::new(84.0, 270.0, 380.0, 44.0), &mut v, "Pega el código", "link"); self.v = v;
        ui.toggle("t", 490.0, 292.0, true);
        ui.segments("s", Rect::new(84.0, 330.0, 380.0, 38.0), &["Uno", "Dos", "Tres"], 1);
        let mut x = 96.0;
        for (k, n) in ["server","home","users","map","gear","copy","paste","trash","edit","kick","ban","crown","link","globe","wifi","relay","terminal","backup","refresh","sun","moon","cloud","rain","bolt","traffic","lock","star","search","power","folder","download","eye","car","pin","game","money","message","send","siren","drone","barrier","target","key","shield","skull","layers","camera","warn","info","check"].iter().enumerate() {
            ui.icon(n, x, 400.0 + 34.0 * (k / 18) as f32, 22.0, WHITE); x += 33.0; if k % 18 == 17 { x = 96.0; }
        }
    }
}
fn main() { let tint = std::env::args().nth(1).and_then(|v| v.parse().ok()).unwrap_or(0.0); run(Options { title: "demo", app_id: "demo", size: (1280.0, 760.0), min: (900.0, 600.0), icon: None }, D { tint, v: String::new() }).unwrap(); }
