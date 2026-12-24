//! Font loading (Inter and Hack, embedded), glyph atlas packing and text measuring.
use fontdue::{Font, FontSettings};
use std::collections::HashMap;

#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug)]
pub enum W {
    Regular,
    Medium,
    Semibold,
    Bold,
    Black,
    Mono,
}

static FONT_DATA: [&[u8]; 9] = [
    include_bytes!("../fonts/Inter-Regular.ttf"),
    include_bytes!("../fonts/Inter-Medium.ttf"),
    include_bytes!("../fonts/Inter-SemiBold.ttf"),
    include_bytes!("../fonts/Inter-Bold.ttf"),
    include_bytes!("../fonts/InterDisplay-Black.ttf"),
    include_bytes!("../fonts/InterDisplay-Regular.ttf"),
    include_bytes!("../fonts/InterDisplay-Medium.ttf"),
    include_bytes!("../fonts/InterDisplay-SemiBold.ttf"),
    include_bytes!("../fonts/Hack-Regular.ttf"),
];

pub const ATLAS: u32 = 2048;

#[derive(Clone, Copy, Debug)]
pub struct Glyph {
    pub uv: [f32; 4],
    pub w: f32,
    pub h: f32,
    pub xmin: f32,
    pub ymin: f32,
}

pub struct Upload {
    pub x: u32,
    pub y: u32,
    pub w: u32,
    pub h: u32,
    pub data: Vec<u8>,
}

pub struct TextSys {
    pub fonts: std::rc::Rc<Vec<Font>>,
    cache: HashMap<(u8, u16, u32), Option<Glyph>>,
    sx: u32,
    sy: u32,
    sh: u32,
    pub uploads: Vec<Upload>,
    pub overflow: bool,
}

impl TextSys {
    pub fn new() -> Self {
        let fonts: Vec<Font> = FONT_DATA
            .iter()
            .map(|d| {
                Font::from_bytes(*d, FontSettings { scale: 64.0, ..Default::default() }).expect("embedded font")
            })
            .collect();
        let fonts = std::rc::Rc::new(fonts);
        TextSys { fonts, cache: HashMap::new(), sx: 1, sy: 1, sh: 0, uploads: Vec::new(), overflow: false }
    }

    /// Font index for a weight at a logical size (Display cut for big text, like SF Pro Display).
    pub fn pick(w: W, size: f32) -> usize {
        let display = size >= 20.0;
        match (w, display) {
            (W::Black, _) => 4,
            (W::Mono, _) => 8,
            (W::Regular, true) => 5,
            (W::Medium, true) => 6,
            (W::Semibold, true) | (W::Bold, true) => 7,
            (W::Regular, false) => 0,
            (W::Medium, false) => 1,
            (W::Semibold, false) => 2,
            (W::Bold, false) => 3,
        }
    }

    pub fn reset_if_needed(&mut self) {
        if self.overflow {
            self.cache.clear();
            self.sx = 1;
            self.sy = 1;
            self.sh = 0;
            self.overflow = false;
        }
    }

    /// Rasterizes (or fetches) a glyph at physical pixel size `px`.
    pub fn glyph(&mut self, font: usize, gi: u16, px: f32) -> Option<Glyph> {
        let key = (font as u8, gi, (px * 4.0).round() as u32);
        if let Some(g) = self.cache.get(&key) {
            return *g;
        }
        let size = key.2 as f32 / 4.0;
        let (m, bmp) = self.fonts[font].rasterize_indexed(gi, size);
        if m.width == 0 || m.height == 0 {
            self.cache.insert(key, None);
            return None;
        }
        let (w, h) = (m.width as u32, m.height as u32);
        if self.sx + w + 1 >= ATLAS {
            self.sx = 1;
            self.sy += self.sh + 1;
            self.sh = 0;
        }
        if self.sy + h + 1 >= ATLAS {
            self.overflow = true;
            return None;
        }
        let (x, y) = (self.sx, self.sy);
        self.sx += w + 1;
        self.sh = self.sh.max(h);
        self.uploads.push(Upload { x, y, w, h, data: bmp });
        let a = ATLAS as f32;
        let g = Glyph {
            uv: [x as f32 / a, y as f32 / a, (x + w) as f32 / a, (y + h) as f32 / a],
            w: w as f32,
            h: h as f32,
            xmin: m.xmin as f32,
            ymin: m.ymin as f32,
        };
        self.cache.insert(key, Some(g));
        Some(g)
    }

    /// Width of a string in logical units at logical `size`.
    pub fn measure(&self, s: &str, size: f32, w: W) -> f32 {
        self.measure_t(s, size, w, 0.0)
    }

    pub fn measure_t(&self, s: &str, size: f32, w: W, tracking: f32) -> f32 {
        let f = &self.fonts[Self::pick(w, size)];
        let mut x = 0.0;
        let mut prev: Option<u16> = None;
        for ch in s.chars() {
            let gi = f.lookup_glyph_index(ch);
            if let Some(p) = prev {
                x += f.horizontal_kern_indexed(p, gi, size).unwrap_or(0.0);
            }
            x += f.metrics_indexed(gi, size).advance_width + tracking;
            prev = Some(gi);
        }
        if !s.is_empty() {
            x -= tracking;
        }
        x
    }

    /// Ascent (positive) of a font at a logical size.
    pub fn ascent(&self, size: f32, w: W) -> f32 {
        let f = &self.fonts[Self::pick(w, size)];
        f.horizontal_line_metrics(size).map(|m| m.ascent).unwrap_or(size * 0.9)
    }

    /// Height of capital letters at a size (Inter cap height = 0.727 em).
    pub fn cap_height(size: f32) -> f32 {
        size * 0.727
    }

    /// Truncates with an ellipsis so the text fits in `max_w`.
    pub fn fit(&self, s: &str, size: f32, w: W, max_w: f32) -> String {
        if self.measure(s, size, w) <= max_w {
            return s.to_string();
        }
        let chars: Vec<char> = s.chars().collect();
        let mut n = chars.len();
        while n > 0 {
            n -= 1;
            let cand: String = chars[..n].iter().collect::<String>().trim_end().to_string() + "…";
            if self.measure(&cand, size, w) <= max_w {
                return cand;
            }
        }
        "…".to_string()
    }

    /// Word-wraps text into at most `max_lines` lines (an ellipsis marks cut text).
    pub fn wrap(&self, s: &str, size: f32, w: W, max_w: f32, max_lines: usize) -> Vec<String> {
        let mut lines: Vec<String> = Vec::new();
        let mut cut = false;
        'outer: for para in s.split('\n') {
            if lines.len() >= max_lines {
                cut = true;
                break;
            }
            let mut cur = String::new();
            for word in para.split_whitespace() {
                let cand = if cur.is_empty() { word.to_string() } else { format!("{cur} {word}") };
                if cur.is_empty() || self.measure(&cand, size, w) <= max_w {
                    cur = cand;
                } else {
                    lines.push(std::mem::take(&mut cur));
                    cur = word.to_string();
                    if lines.len() >= max_lines {
                        cut = true;
                        break 'outer;
                    }
                }
            }
            lines.push(cur);
        }
        if cut {
            if let Some(last) = lines.last_mut() {
                let l = format!("{last}…");
                *last = l;
            }
        }
        for l in lines.iter_mut() {
            if self.measure(l, size, w) > max_w {
                *l = self.fit(l.trim_end_matches('…'), size, w, max_w);
            }
        }
        lines
    }
}
