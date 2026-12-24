//! The apps' icons, drawn by our own engine: `cargo run -p glo-ui --example icon launcher|host` with GLO_SHOT (scripts/apps_icons.py does it all).
use glo_ui::*;
struct Icon(bool);
impl App for Icon {
    fn frame(&mut self, u: &mut Ui) {
        let r = Rect::new(0.0, 0.0, 256.0, 256.0);
        let c = 128.0;
        if self.0 {   // the host: the city at night in GodEye's blue, a beacon that sends
            u.p.scene(r, 0.0, 3.0, 0.0, 0.0, 1.0, 5.0, 1.0);
            u.p.rrect_v(r, 0.0, rgba(0x04101c, 0.62), rgba(0x04101c, 0.30));
            let a = rgb(0x4cc2ff);
            u.p.glow(c, 118.0, 92.0, alpha(a, 0.55));
            for (rad, k) in [(50.0, 1.0), (82.0, 0.62)] {
                for s in [std::f32::consts::FRAC_PI_2 - 0.72, std::f32::consts::PI * 1.5 - 0.72] { u.p.arc(c, 112.0, rad, 15.0, s, 1.44, alpha(WHITE, k)); }
            }
            u.p.circle(c, 112.0, 22.0, WHITE);
            u.p.line(c, 118.0, c, 214.0, 15.0, WHITE);
            u.p.line(c - 34.0, 214.0, c + 34.0, 214.0, 15.0, WHITE);
        } else {   // the launcher: Isla Neón's sunset and the button to play
            u.p.scene(r, 0.0, 3.0, 0.0, 0.0, 0.0, 2.0, 1.0);
            u.p.glow(c, c, 104.0, rgba(0xff2e88, 0.60));
            u.p.circle(c, c, 74.0, rgba(0x14060f, 0.55));
            u.p.circle_stroke(c, c, 74.0, 13.0, WHITE);
            u.p.tri([(c - 21.0, c - 35.0), (c - 21.0, c + 35.0), (c + 39.0, c)], 7.0, WHITE);
        }
    }
    fn theme(&self) -> Theme { NIGHT }
}
fn main() {
    let host = std::env::args().nth(1).as_deref() == Some("host");
    run(Options { title: "icon", app_id: "icon", size: (256.0, 256.0), min: (256.0, 256.0), icon: None }, Icon(host)).unwrap();
}
