//! Painter: builds a list of SDF primitive instances (in physical pixels) for the GPU.
use crate::text::{TextSys, W};
use crate::util::{Col, Rect};
use bytemuck::{Pod, Zeroable};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, Pod, Zeroable)]
pub struct Inst {
    pub rect: [f32; 4],
    pub col0: [f32; 4],
    pub col1: [f32; 4],
    pub uv: [f32; 4],
    pub clip: [f32; 4],
    pub p0: [f32; 4],
    pub p1: [f32; 4],
    /// x = kind, y = clip radius, z = gradient mode, w = unused
    pub p2: [f32; 4],
}

pub const K_RRECT: f32 = 0.0;
pub const K_ARC: f32 = 1.0;
pub const K_SEG: f32 = 2.0;
pub const K_TRI: f32 = 3.0;
pub const K_GLYPH: f32 = 4.0;
pub const K_IMAGE: f32 = 5.0;
pub const K_CRESCENT: f32 = 6.0;
pub const K_SCENE: f32 = 7.0;
pub const K_BUST: f32 = 8.0;

#[derive(Clone, Copy, Debug)]
pub struct Batch {
    pub image: Option<u64>,
    pub start: u32,
    pub end: u32,
}

#[derive(Clone, Copy, PartialEq)]
pub enum Align {
    Left,
    Center,
    Right,
}

#[derive(Clone, Copy)]
struct Xf {
    ox: f32,
    oy: f32,
    s: f32,
}

pub struct Painter<'a> {
    pub insts: Vec<Inst>,
    pub batches: Vec<Batch>,
    pub text: &'a mut TextSys,
    xf: Xf,
    xf_stack: Vec<Xf>,
    clip: Option<([f32; 4], f32)>,
    clip_stack: Vec<Option<([f32; 4], f32)>>,
}

/// a finished frame, ready for the card
pub struct Picture { pub insts: Vec<Inst>, pub batches: Vec<Batch>, pub uploads: Vec<crate::text::Upload> }

impl<'a> Painter<'a> {
    pub fn finish(self) -> Picture { Picture { insts: self.insts, batches: self.batches, uploads: std::mem::take(&mut self.text.uploads) } }
    pub fn new(text: &'a mut TextSys, scale: f32) -> Self {
        text.reset_if_needed();
        Painter {
            insts: Vec::with_capacity(4096),
            batches: Vec::new(),
            text,
            xf: Xf { ox: 0.0, oy: 0.0, s: scale },
            xf_stack: Vec::new(),
            clip: None,
            clip_stack: Vec::new(),
        }
    }

    // ---------- transform & clip ----------
    /// Pushes a transform: logical point p maps to (p * s + (ox, oy)) in the current space.
    pub fn push_xf(&mut self, ox: f32, oy: f32, s: f32) {
        self.xf_stack.push(self.xf);
        let (nx, ny) = self.tp(ox, oy);
        self.xf = Xf { ox: nx, oy: ny, s: self.xf.s * s };
    }
    pub fn pop_xf(&mut self) {
        if let Some(x) = self.xf_stack.pop() {
            self.xf = x;
        }
    }
    /// The clip in the current logical space.
    pub fn clip_rect(&self) -> Option<Rect> {
        self.clip.map(|(c, _)| Rect::new((c[0] - self.xf.ox) / self.xf.s, (c[1] - self.xf.oy) / self.xf.s, c[2] / self.xf.s, c[3] / self.xf.s))
    }
    pub fn scale(&self) -> f32 {
        self.xf.s
    }
    fn tp(&self, x: f32, y: f32) -> (f32, f32) {
        (x * self.xf.s + self.xf.ox, y * self.xf.s + self.xf.oy)
    }
    fn tr(&self, r: Rect) -> [f32; 4] {
        let (x, y) = self.tp(r.x, r.y);
        [x, y, r.w * self.xf.s, r.h * self.xf.s]
    }
    pub fn push_clip(&mut self, r: Rect, radius: f32) {
        self.clip_stack.push(self.clip);
        let mut c = self.tr(r);
        let rad = radius * self.xf.s;
        if let Some((o, _)) = self.clip {
            // intersect rects (keep the new radius; good enough for nested clips)
            let x0 = c[0].max(o[0]);
            let y0 = c[1].max(o[1]);
            let x1 = (c[0] + c[2]).min(o[0] + o[2]);
            let y1 = (c[1] + c[3]).min(o[1] + o[3]);
            c = [x0, y0, (x1 - x0).max(0.01), (y1 - y0).max(0.01)];
        }
        self.clip = Some((c, rad));
    }
    pub fn pop_clip(&mut self) {
        if let Some(c) = self.clip_stack.pop() {
            self.clip = c;
        }
    }

    fn push(&mut self, mut i: Inst, image: Option<u64>) {
        if let Some((c, r)) = self.clip {
            i.clip = c;
            i.p2[1] = r;
        }
        let n = self.insts.len() as u32;
        match self.batches.last_mut() {
            Some(b) if b.image == image => b.end = n + 1,
            _ => self.batches.push(Batch { image, start: n, end: n + 1 }),
        }
        self.insts.push(i);
    }

    // ---------- shapes ----------
    pub fn rrect(&mut self, r: Rect, radius: f32, c: Col) {
        let s = self.xf.s;
        self.push(
            Inst { rect: self.tr(r), col0: c, p0: [radius * s, 0.0, 0.0, 0.0], p2: [K_RRECT, 0.0, 0.0, 0.0], ..Default::default() },
            None,
        );
    }
    /// Vertical gradient (top -> bottom).
    pub fn rrect_v(&mut self, r: Rect, radius: f32, top: Col, bottom: Col) {
        let s = self.xf.s;
        self.push(
            Inst {
                rect: self.tr(r),
                col0: top,
                col1: bottom,
                p0: [radius * s, 0.0, 0.0, 0.0],
                p2: [K_RRECT, 0.0, 1.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Horizontal gradient (left -> right).
    pub fn rrect_h(&mut self, r: Rect, radius: f32, left: Col, right: Col) {
        let s = self.xf.s;
        self.push(
            Inst {
                rect: self.tr(r),
                col0: left,
                col1: right,
                p0: [radius * s, 0.0, 0.0, 0.0],
                p2: [K_RRECT, 0.0, 2.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    pub fn stroke(&mut self, r: Rect, radius: f32, width: f32, c: Col) {
        let s = self.xf.s;
        self.push(
            Inst {
                rect: self.tr(r),
                col0: c,
                p0: [radius * s, 0.0, (width * s).max(0.75), 0.0],
                p2: [K_RRECT, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Soft shadow: a blurred rounded rect.
    pub fn shadow(&mut self, r: Rect, radius: f32, blur: f32, c: Col) {
        let s = self.xf.s;
        self.push(
            Inst {
                rect: self.tr(r),
                col0: c,
                p0: [radius * s, blur * s, 0.0, 0.0],
                p2: [K_RRECT, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    pub fn circle(&mut self, cx: f32, cy: f32, rad: f32, c: Col) {
        self.rrect(Rect::new(cx - rad, cy - rad, rad * 2.0, rad * 2.0), rad, c);
    }
    pub fn circle_stroke(&mut self, cx: f32, cy: f32, rad: f32, width: f32, c: Col) {
        self.stroke(Rect::new(cx - rad, cy - rad, rad * 2.0, rad * 2.0), rad, width, c);
    }
    /// Arc centred at (cx, cy) on radius `rad` with thickness `th`; angles in radians,
    /// 0 = 12 o'clock, clockwise. Round caps.
    pub fn arc(&mut self, cx: f32, cy: f32, rad: f32, th: f32, start: f32, sweep: f32, c: Col) {
        let s = self.xf.s;
        let (x, y) = self.tp(cx, cy);
        let e = (rad + th) * s + 2.0;
        self.push(
            Inst {
                rect: [x - e, y - e, e * 2.0, e * 2.0],
                col0: c,
                p0: [x, y, rad * s, th * s],
                p1: [start, sweep, 0.0, 0.0],
                p2: [K_ARC, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Line segment with round caps.
    pub fn line(&mut self, x0: f32, y0: f32, x1: f32, y1: f32, width: f32, c: Col) {
        let s = self.xf.s;
        let (a, b) = self.tp(x0, y0);
        let (cc, d) = self.tp(x1, y1);
        let e = width * s * 0.5 + 2.0;
        let rx = a.min(cc) - e;
        let ry = b.min(d) - e;
        self.push(
            Inst {
                rect: [rx, ry, (a - cc).abs() + 2.0 * e, (b - d).abs() + 2.0 * e],
                col0: c,
                p0: [a, b, cc, d],
                p1: [width * s, 0.0, 0.0, 0.0],
                p2: [K_SEG, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Filled triangle, `round` rounds its corners (logical px).
    pub fn tri(&mut self, p: [(f32, f32); 3], round: f32, c: Col) {
        let s = self.xf.s;
        let q: Vec<(f32, f32)> = p.iter().map(|&(x, y)| self.tp(x, y)).collect();
        let e = round * s + 2.0;
        let x0 = q.iter().map(|v| v.0).fold(f32::MAX, f32::min) - e;
        let y0 = q.iter().map(|v| v.1).fold(f32::MAX, f32::min) - e;
        let x1 = q.iter().map(|v| v.0).fold(f32::MIN, f32::max) + e;
        let y1 = q.iter().map(|v| v.1).fold(f32::MIN, f32::max) + e;
        self.push(
            Inst {
                rect: [x0, y0, x1 - x0, y1 - y0],
                col0: c,
                p0: [q[0].0, q[0].1, q[1].0, q[1].1],
                p1: [q[2].0, q[2].1, round * s, 0.0],
                p2: [K_TRI, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Disc of radius r at (cx,cy) minus a disc of radius r2 at (cx+ox, cy+oy).
    pub fn crescent(&mut self, cx: f32, cy: f32, r: f32, ox: f32, oy: f32, r2: f32, c: Col) {
        let s = self.xf.s;
        let (x, y) = self.tp(cx, cy);
        let e = r * s + 2.0;
        self.push(
            Inst {
                rect: [x - e, y - e, 2.0 * e, 2.0 * e],
                col0: c,
                p0: [x, y, r * s, r2 * s],
                p1: [ox * s, oy * s, 0.0, 0.0],
                p2: [K_CRESCENT, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            None,
        );
    }
    /// Draws an uploaded image into `r` with rounded corners; uv selects the source part.
    pub fn image(&mut self, id: u64, r: Rect, radius: f32, uv: [f32; 4], a: f32) {
        if r.w <= 0.0 || r.h <= 0.0 { return; }
        let s = self.xf.s;
        self.push(
            Inst {
                rect: self.tr(r),
                col0: [1.0, 1.0, 1.0, a],
                uv,
                p0: [radius * s, 0.0, 0.0, 0.0],
                p2: [K_IMAGE, 0.0, 0.0, 0.0],
                ..Default::default()
            },
            Some(id),
        );
    }

    /// The night skyline (shader.wgsl `scene`): `time` moves its lights, (mx, my) in -1..1 its depth, `tint` picks the sky.
    pub fn scene(&mut self, r: Rect, radius: f32, time: f32, mx: f32, my: f32, tint: f32, seed: f32, a: f32) {
        let s = self.xf.s;
        self.push(Inst { rect: self.tr(r), col0: [1.0, 1.0, 1.0, a], p0: [radius * s, time, mx, my], p1: [tint, seed, 0.0, 0.0], p2: [K_SCENE, 0.0, 0.0, 0.0], ..Default::default() }, None);
    }
    /// Somebody's head and shoulders (shader.wgsl `bust`), standing on the bottom of `r`. style: 0 short hair, 1 long or combed, 2 a bun, 3 a cap.
    pub fn bust(&mut self, r: Rect, fem: bool, style: u32, skin: f32, hair: Col, cloth: Col, rim: Col, a: f32) {
        self.push(Inst { rect: self.tr(r), col0: [rim[0], rim[1], rim[2], a], col1: hair, p0: [fem as u32 as f32, style as f32, skin, 0.0], p1: cloth, p2: [K_BUST, 0.0, 0.0, 0.0], ..Default::default() }, None);
    }
    /// Radial glow: full colour in the middle, nothing at the edge.
    pub fn glow(&mut self, cx: f32, cy: f32, rad: f32, c: Col) { self.shadow(Rect::new(cx - 1.0, cy - 1.0, 2.0, 2.0), 1.0, rad, c); }

    // ---------- text ----------
    pub fn measure(&self, s: &str, size: f32, w: W) -> f32 {
        self.text.measure(s, size, w)
    }

    /// Draws text with its baseline at y. Returns the logical width.
    pub fn text(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col, align: Align) -> f32 {
        self.text_t(x, y, s, size, w, c, align, 0.0)
    }

    pub fn text_t(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col, align: Align, tracking: f32) -> f32 {
        let width = self.text.measure_t(s, size, w, tracking);
        let x0 = match align {
            Align::Left => x,
            Align::Center => x - width * 0.5,
            Align::Right => x - width,
        };
        let fi = TextSys::pick(w, size);
        let sc = self.xf.s;
        let px = size * sc;
        let (bx, by) = self.tp(x0, y);
        let by = by.round();
        let mut pen = bx;
        let mut prev: Option<u16> = None;
        for ch in s.chars() {
            let (gi, adv, kern) = {
                let f = &self.text.fonts[fi];
                let gi = f.lookup_glyph_index(ch);
                let kern = prev.and_then(|p| f.horizontal_kern_indexed(p, gi, px)).unwrap_or(0.0);
                (gi, f.metrics_indexed(gi, px).advance_width, kern)
            };
            pen += kern;
            if let Some(g) = self.text.glyph(fi, gi, px) {
                let gx = (pen + g.xmin).round();
                let gy = by - g.ymin - g.h;
                self.push(
                    Inst {
                        rect: [gx, gy, g.w, g.h],
                        col0: c,
                        uv: g.uv,
                        p2: [K_GLYPH, 0.0, 0.0, 0.0],
                        ..Default::default()
                    },
                    None,
                );
            }
            pen += adv + tracking * sc;
            prev = Some(gi);
        }
        width
    }

    /// Text truncated with an ellipsis to fit `max_w`.
    pub fn text_fit(&mut self, x: f32, y: f32, s: &str, size: f32, w: W, c: Col, align: Align, max_w: f32) -> f32 {
        let t = self.text.fit(s, size, w, max_w);
        self.text(x, y, &t, size, w, c, align)
    }
}
