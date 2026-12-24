//! GodEye's 3D map, drawn by the app itself: the real map streamed in tiles made from the owner's own game files (tools/godeye-map),
//! with the players as they are. A port of the page's godeye/frontend/map3d.js to wgpu; the look is in map3d.wgsl.
//! Files are read and handed to the graphics card on threads of their own; a picture is drawn only when something changed.
use glo_ui::{wgpu::{self, util::DeviceExt}, *};
use serde_json::Value;
use std::{collections::{BTreeMap, HashMap, HashSet, VecDeque}, path::PathBuf, sync::{mpsc, Arc, Condvar, Mutex}, time::Instant};

pub const PICTURE: u64 = 0x3D3D_0001;
type V3 = [f32; 3];
fn sub3(a: V3, b: V3) -> V3 { [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
fn dot(a: V3, b: V3) -> f32 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
fn cross(a: V3, b: V3) -> V3 { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
fn norm(a: V3) -> V3 { let l = dot(a, a).sqrt().max(1e-9); [a[0] / l, a[1] / l, a[2] / l] }
fn lin(c: u32) -> V3 { [16, 8, 0].map(|s| { let v = (c >> s & 255) as f32 / 255.0; if v < 0.04045 { v / 12.92 } else { ((v + 0.055) / 1.055).powf(2.4) } }) }
fn mix3(a: V3, b: V3, k: f32) -> V3 { [0, 1, 2].map(|i| a[i] + (b[i] - a[i]) * k) }
fn to_srgb(c: V3) -> V3 { c.map(|v| if v < 0.0031308 { v * 12.92 } else { 1.055 * v.powf(1.0 / 2.4) - 0.055 }) }
fn hex(s: &str) -> u32 { u32::from_str_radix(s, 16).unwrap_or(0) }

// ---- the files
#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Debug)]
enum Kind3 { Solid, Paint1, Paint2, Light, Cut, Tree, Hair, Decal, Water, Emit, Glass }
struct Batch { tex: u32, kind: Kind3, layer1: bool, v0: i32, i0: u32, n: u32, c: V3, r: f32 }
struct Group { vb: wgpu::Buffer, ib: wgpu::Buffer, batches: Vec<Batch>, origin: V3, scale: V3 }
/// positions, texture coordinates and normals as they lie in a file, 16 bytes each
struct Mesh { verts: Vec<u8>, idx: Vec<u8>, batches: Vec<Batch>, origin: V3, scale: V3 }
fn u32_at(b: &[u8], i: usize) -> u32 { b.get(i..i + 4).map_or(0, |x| u32::from_le_bytes(x.try_into().unwrap())) }
fn u16_at(b: &[u8], i: usize) -> u16 { b.get(i..i + 2).map_or(0, |x| u16::from_le_bytes(x.try_into().unwrap())) }
fn v3(v: &Value) -> V3 { [0, 1, 2].map(|i| v[i].as_f64().unwrap_or(0.0) as f32) }
fn parse(b: &[u8]) -> Option<Mesh> {
    if u32_at(b, 0) != 0x314d_4547 { return None; }
    let at = 8 + u32_at(b, 4) as usize;
    let head: Value = serde_json::from_slice(b.get(8..at)?).ok()?;
    let (origin, scale, ao) = (v3(&head["origin"]), v3(&head["scale"]), head["ao"].as_bool().unwrap_or(head["ao"].is_number()));
    let num = |v: &Value| v.as_u64().unwrap_or(0) as usize;
    let list = head["batches"].as_array()?;
    let nv = list.iter().map(|b| num(&b["v0"]) + num(&b["vn"])).max().unwrap_or(0);
    let ni = list.iter().map(|b| num(&b["i0"]) + num(&b["in"])).max().unwrap_or(0);
    let raw = b.get(at..at + nv * 14)?;
    let mut verts = Vec::with_capacity(nv * 16);
    for v in raw.chunks_exact(14) { let a = if ao { v[13] } else { 255 }; verts.extend_from_slice(&v[..6]); verts.extend_from_slice(&[a, a]); verts.extend_from_slice(&v[6..13]); verts.push(0); }
    let i0 = (at + nv * 14 + 3) / 4 * 4;
    let mut idx = b.get(i0..i0 + ni * 2)?.to_vec();
    if idx.len() % 4 != 0 { idx.extend([0, 0]); }
    let mut batches = vec![];
    for q in list {
        let tex = q["tex"].as_str().unwrap_or("");
        let kind = match q["kind"].as_str().unwrap_or(if q["alpha"] == true || q["alpha"] == 1 { "cut" } else { "" }) {
            "cut" => Kind3::Cut, "tree" => Kind3::Tree, "decal" => Kind3::Decal, "emit" => Kind3::Emit, "glass" => Kind3::Glass, "water" => Kind3::Water, "light" => Kind3::Light, "hair" => Kind3::Hair, "paint1" => Kind3::Paint1, "paint2" => Kind3::Paint2, _ => Kind3::Solid };
        let kind = if tex == "@water" { Kind3::Water } else { kind };
        if tex.is_empty() && matches!(kind, Kind3::Tree | Kind3::Cut | Kind3::Decal) { continue; }   // nothing to cut it out with
        let (v0, vn) = (num(&q["v0"]), num(&q["vn"]));
        let (mut lo, mut hi) = ([65535u16; 3], [0u16; 3]);
        for v in raw[v0 * 14..(v0 + vn) * 14].chunks_exact(14) { for k in 0..3 { let p = u16_at(v, k * 2); lo[k] = lo[k].min(p); hi[k] = hi[k].max(p); } }
        let w = |p: [u16; 3]| [0, 1, 2].map(|k| origin[k] + p[k] as f32 / 65535.0 * scale[k]);
        let (a, z) = (w(lo), w(hi));
        let d = sub3(z, a);
        batches.push(Batch { tex: if tex == "@water" { 0 } else { hex(tex) }, kind, layer1: q["layer"] == 1, v0: v0 as i32, i0: num(&q["i0"]) as u32, n: num(&q["in"]) as u32, c: mix3(a, z, 0.5), r: dot(d, d).sqrt() * 0.5 });
    }
    Some(Mesh { verts, idx, batches, origin, scale })
}
/// a texture file: u16 width, u16 height, u8 has cut-out pixels, u8 levels, u16 0, then BC1 blocks, each level after the other
fn decode_bc1(b: &[u8], w: usize, h: usize) -> Vec<u8> {
    let mut out = vec![0; w * h * 4];
    let bw = (w + 3) / 4;
    for by in 0..(h + 3) / 4 { for bx in 0..bw {
        let o = (by * bw + bx) * 8;
        let (c0, c1, bits) = (u16_at(b, o), u16_at(b, o + 2), u32_at(b, o + 4));
        let c = |v: u16| [(v >> 11 & 31) as i32 * 255 / 31, (v >> 5 & 63) as i32 * 255 / 63, (v & 31) as i32 * 255 / 31];
        let (a, z) = (c(c0), c(c1));
        let m = |i: i32, j: i32, d: i32| [0, 1, 2].map(|k| (a[k] * i + z[k] * j) / d);
        let p = if c0 > c1 { [(a, 255), (z, 255), (m(2, 1, 3), 255), (m(1, 2, 3), 255)] } else { [(a, 255), (z, 255), (m(1, 1, 2), 255), ([0; 3], 0)] };
        for k in 0..16 { let (x, y) = (bx * 4 + k % 4, by * 4 + k / 4); if x < w && y < h { let (q, al) = p[(bits >> (k * 2) & 3) as usize]; out[(y * w + x) * 4..(y * w + x) * 4 + 4].copy_from_slice(&[q[0] as u8, q[1] as u8, q[2] as u8, al]); } }
    } }
    out
}

// ---- threads that read
#[derive(Clone, Copy, PartialEq, Debug)]
enum Part { Far, Tree, Near }
#[derive(Clone, Copy, PartialEq, Debug)]
enum Pack { Far, Near, Big, Huge }
enum Job { Tile(usize, Part), Pack(usize, Pack), Hd((i32, i32)), Model(String) }
enum Done { Tile(usize, Part, Option<Group>), Pack(usize, Pack), Hd((i32, i32), Option<(Group, Vec<u32>)>), Model(String, Option<Group>) }
type Bg = Arc<wgpu::BindGroup>;
/// a texture in its three sizes: 0 from the small packs (it stays), 1 up to 512 px, 2 up to 1024 px, these two with the tiles that want them
#[derive(Default)]
struct Tex { small: Option<Bg>, more: [Option<(Bg, Vec<usize>)>; 2] }
impl Tex { fn best(&self) -> Option<&Bg> { self.more[1].as_ref().or(self.more[0].as_ref()).map(|x| &x.0).or(self.small.as_ref()) } }
struct Ctx {
    device: wgpu::Device, queue: wgpu::Queue, bgl: wgpu::BindGroupLayout, bc: bool, dir: PathBuf, models: PathBuf, names: Vec<(i32, i32)>,
    tex: Mutex<HashMap<u32, Tex>>, hd: Mutex<HashMap<u32, (Bg, u32)>>, jobs: Mutex<(VecDeque<Job>, bool)>, cv: Condvar,
}
impl Ctx {
    fn ask(&self, j: Job, first: bool) { let mut q = self.jobs.lock().unwrap(); if first { q.0.push_front(j) } else { q.0.push_back(j) } self.cv.notify_one(); }
    fn bind(&self, t: &wgpu::Texture) -> Bg { Arc::new(self.device.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout: &self.bgl, entries: &[wgpu::BindGroupEntry { binding: 0, resource: wgpu::BindingResource::TextureView(&t.create_view(&Default::default())) }] })) }
    fn plain(&self, c: [u8; 4]) -> Bg { self.bind(&self.make(1, 1, 1, wgpu::TextureFormat::Rgba8UnormSrgb, &c)) }
    fn make(&self, w: u32, h: u32, levels: u32, format: wgpu::TextureFormat, data: &[u8]) -> wgpu::Texture {
        self.device.create_texture_with_data(&self.queue, &wgpu::TextureDescriptor { label: None, size: wgpu::Extent3d { width: w, height: h, depth_or_array_layers: 1 }, mip_level_count: levels, sample_count: 1, dimension: wgpu::TextureDimension::D2, format, usage: wgpu::TextureUsages::TEXTURE_BINDING, view_formats: &[] }, wgpu::util::TextureDataOrder::LayerMajor, data)
    }
    fn texture(&self, b: &[u8]) -> Option<Bg> {
        let (w, h, levels) = (u16_at(b, 0) as usize, u16_at(b, 2) as usize, (*b.get(5)?).max(1) as usize);
        if w == 0 || h == 0 || w > 4096 || h > 4096 { return None; }
        let size = |l: usize| ((w >> l).max(1), (h >> l).max(1));
        let bytes = |l: usize| { let (w, h) = size(l); (w + 3) / 4 * ((h + 3) / 4) * 8 };
        let all: usize = (0..levels).map(bytes).sum();
        let data = b.get(8..8 + all)?;
        if self.bc && w % 4 == 0 && h % 4 == 0 { return Some(self.bind(&self.make(w as u32, h as u32, levels as u32, wgpu::TextureFormat::Bc1RgbaUnormSrgb, data))); }
        let first = (0..levels).find(|l| size(*l).0.max(size(*l).1) <= 256).unwrap_or(0);   // no BC1 on this card: the smaller sizes, unpacked
        let (mut at, mut out) = ((0..first).map(bytes).sum::<usize>(), vec![]);
        for l in first..levels { let (w, h) = size(l); out.extend(decode_bc1(&data[at..], w, h)); at += bytes(l); }
        let (w, h) = size(first);
        Some(self.bind(&self.make(w as u32, h as u32, (levels - first) as u32, wgpu::TextureFormat::Rgba8UnormSrgb, &out)))
    }
    /// a pack: "GET1", u32 count, (u32 key, u32 length) for each, then the files back to back
    fn pack(&self, b: &[u8], level: usize, owner: usize) {
        if u32_at(b, 0) != 0x3154_4547 { return; }
        let n = u32_at(b, 4) as usize;
        let mut at = 8 + n * 8;
        for i in 0..n {
            let (key, len) = (u32_at(b, 8 + i * 8), u32_at(b, 12 + i * 8) as usize);
            let file = b.get(at..at + len);
            at += len;
            let mut have = { let mut g = self.tex.lock().unwrap(); let t = g.entry(key).or_default(); if level == 0 { t.small.is_some() } else { t.more[level - 1].as_mut().map(|m| if !m.1.contains(&owner) { m.1.push(owner) }).is_some() } };
            if let (false, Some(bg)) = (have, file.and_then(|f| self.texture(f))) {
                let mut g = self.tex.lock().unwrap();
                let t = g.entry(key).or_default();
                if level == 0 { t.small = Some(bg); } else { match &mut t.more[level - 1] { Some(m) => m.1.push(owner), m => *m = Some((bg, vec![owner])) } }
                have = true;
            }
            let _ = have;
        }
    }
    fn drop_pack(&self, level: usize, owner: usize) { for t in self.tex.lock().unwrap().values_mut() { if let Some(m) = &mut t.more[level - 1] { m.1.retain(|o| *o != owner); if m.1.is_empty() { t.more[level - 1] = None; } } } }
    fn upload(&self, m: Mesh) -> Group {
        let b = |c: &[u8], usage| self.device.create_buffer_init(&wgpu::util::BufferInitDescriptor { label: None, contents: c, usage });
        Group { vb: b(&m.verts, wgpu::BufferUsages::VERTEX), ib: b(&m.idx, wgpu::BufferUsages::INDEX), batches: m.batches, origin: m.origin, scale: m.scale }
    }
    fn file(&self, i: usize, what: &str) -> Option<Vec<u8>> { let (x, y) = self.names[i]; std::fs::read(self.dir.join(format!("t_{x}_{y}.{what}"))).ok() }
    fn hd_let(&self, keys: &[u32]) { let mut g = self.hd.lock().unwrap(); for k in keys { if let Some(e) = g.get_mut(k) { e.1 -= 1; if e.1 == 0 { g.remove(k); } } } }
    fn work(&self, tx: mpsc::Sender<Done>) {
        loop {
            let j = { let mut q = self.jobs.lock().unwrap(); loop { if q.1 { return; } if let Some(j) = q.0.pop_front() { break j; } q = self.cv.wait(q).unwrap(); } };
            let d = match j {
                Job::Tile(i, p) => Done::Tile(i, p, self.file(i, match p { Part::Far => "far.bin", Part::Tree => "tree.bin", Part::Near => "near.bin" }).and_then(|b| parse(&b)).map(|m| self.upload(m))),
                Job::Pack(i, p) => {
                    let (n, l) = match p { Pack::Far => ("far.tex", 0), Pack::Near => ("near.tex", 0), Pack::Big => ("big.tex", 1), Pack::Huge => ("huge.tex", 2) };
                    if let Some(b) = self.file(i, n) { self.pack(&b, l, i); }
                    Done::Pack(i, p)
                }
                Job::Model(n) => {
                    if let Ok(b) = std::fs::read(self.models.join(format!("{n}.tex"))) { self.pack(&b, 0, 0); }
                    let g = std::fs::read(self.models.join(format!("{n}.bin"))).ok().and_then(|b| parse(&b)).map(|m| self.upload(m));
                    Done::Model(n, g)
                }
                Job::Hd((x, y)) => Done::Hd((x, y), std::fs::read(self.dir.join(format!("hd/c_{x}_{y}.bin"))).ok().and_then(|b| parse(&b)).map(|m| {
                    // its textures first, so the cell swaps in whole
                    let keys: Vec<u32> = m.batches.iter().map(|b| b.tex).filter(|t| *t != 0).collect::<HashSet<_>>().into_iter().collect();
                    let need: Vec<u32> = { let mut g = self.hd.lock().unwrap(); keys.iter().copied().filter(|k| g.get_mut(k).map(|e| e.1 += 1).is_none()).collect() };
                    std::thread::scope(|s| for part in need.chunks(need.len() / 3 + 1) { s.spawn(move || for k in part {
                        let bg = std::fs::read(self.dir.join(format!("hd/tex/{k:08x}.bc1"))).ok().and_then(|b| self.texture(&b)).unwrap_or_else(|| self.plain([150, 150, 150, 255]));
                        self.hd.lock().unwrap().entry(*k).and_modify(|e| e.1 += 1).or_insert((bg, 1));
                    }); });
                    (self.upload(m), keys)
                })),
            };
            if tx.send(d).is_err() { return; }
        }
    }
}

// ---- what is on the map
struct Tile { x: i32, y: i32, has: [bool; 4], far: Option<Group>, near: Option<Group>, tree: Option<Group>, busy: bool, near_on: bool, big: u8, huge: u8 }   // has: near, tree, big, huge; packs: 0 no, 1 coming, 2 in
struct Cell { rect: [f32; 4], got: Option<(Group, Vec<u32>)> }
/// somebody, or a hacked car, as the game has them now
#[derive(Clone, PartialEq, Default)]
pub struct Body { pub id: i64, pub at: V3, pub h: f32, pub q: Option<[f32; 4]>, pub car: Option<(u32, i64, i64)>, pub look: Option<Arc<Look>> }
#[derive(Clone, PartialEq, Default, Debug)]
pub struct Look { pieces: Vec<(String, u32, u32)>, hair: V3 }   // file, its first texture, the one worn
struct Pipes { solid: [wgpu::RenderPipeline; 2], cut: wgpu::RenderPipeline, decal: wgpu::RenderPipeline, paint: wgpu::RenderPipeline, light: wgpu::RenderPipeline, sea: wgpu::RenderPipeline, sky: wgpu::RenderPipeline, water: wgpu::RenderPipeline, emit: wgpu::RenderPipeline, glass: wgpu::RenderPipeline, shadow: [wgpu::RenderPipeline; 3] }
struct Target { w: u32, h: u32, msaa: wgpu::TextureView, depth: wgpu::TextureView, out: wgpu::TextureView }
struct Engine {
    ctx: Arc<Ctx>, rx: mpsc::Receiver<Done>, pipes: Pipes, uni: wgpu::Buffer, bg0: wgpu::BindGroup, bg2: wgpu::BindGroup, bgl2: wgpu::BindGroupLayout, shadow: wgpu::TextureView, cmp: wgpu::Sampler, clamp: wgpu::Sampler,
    inst: (wgpu::Buffer, u64), target: Option<Target>, still: Vec<Group>, grey: Bg, bare: Bg, models: HashMap<String, Option<Option<Group>>>, last: Vec<u8>, last_people: Vec<u8>, at: Instant, gen: u64, drawn: u64, shadow_key: Vec<u8>,
}
impl Drop for Engine { fn drop(&mut self) { self.ctx.jobs.lock().unwrap().1 = true; self.ctx.cv.notify_all(); } }
/// the clock and the sky
#[derive(Clone, PartialEq, Default)]
pub struct Sky { pub hour: f32, pub weather: String, pub blackout: bool }
pub struct Map3d {
    dir: PathBuf, models: PathBuf, tiles: Vec<Tile>, size: f32, hd_info: HashSet<(i32, i32)>, cells: BTreeMap<(i32, i32), Cell>, water: Vec<[f32; 5]>, coast: Option<(u32, u32, Vec<u8>, [f32; 4])>, ground: Option<Arc<Ground>>,
    vehs: HashMap<u32, (String, f32, f32)>, colors: Vec<V3>, peds: Value,
    pub tx: f32, pub ty: f32, pub tz: f32, pub dist: f32, pub yaw: f32, pub pitch: f32, to_dist: f32, pub people: Vec<Body>, pub sky: Sky, grab: Option<(f32, f32, bool)>, pub dragged: bool, chasing: bool, before: (f32, f32),
    view: Option<(Rect, f32)>, e: Option<Engine>, streamed: Option<Instant>, pub triangles: u64,
}
/// how high the ground is, every 25 m (map.json)
pub struct Ground { x0: f32, y0: f32, cell: f32, w: usize, h: usize, z: Vec<f32>, low: Vec<f32> }
impl Ground {
    pub fn read(m: &Value) -> Option<Ground> {
        let g = &m["grid"];
        let f = |k: &str| g[k].as_f64().map(|v| v as f32);
        let l = |k: &str| g[k].as_array().map(|a| a.iter().map(|v| v.as_f64().unwrap_or(-999.0) as f32).collect::<Vec<_>>());
        let (w, h) = (f("w")? as usize, f("h")? as usize);
        let z = l("z")?;
        if z.len() < w * h { return None; }
        Some(Ground { x0: f("x0")?, y0: f("y0")?, cell: f("cell")?, w, h, low: l("zmin").filter(|v| v.len() >= w * h).unwrap_or_else(|| z.clone()), z })
    }
    pub fn at(&self, x: f32, y: f32) -> f32 { let (i, j) = ((x - self.x0) / self.cell, (y - self.y0) / self.cell); if i < 0.0 || j < 0.0 || i as usize >= self.w || j as usize >= self.h { return 0.0; } self.z[j as usize * self.w + i as usize].max(0.0) }
    pub fn raw(&self) -> (f32, f32, f32, usize, usize, &[f32]) { (self.x0, self.y0, self.cell, self.w, self.h, &self.z) }
}

const HAIR: [u32; 64] = [0x1c1f21, 0x272a2c, 0x312e2c, 0x35261c, 0x4b321f, 0x5c3b24, 0x6d4c35, 0x6b503b, 0x765c45, 0x7f684e, 0x99815d, 0xa79369, 0xaf9c70, 0xbba063, 0xd6b97b, 0xdac38e, 0x9f7f59, 0x845039, 0x682b1f, 0x61120c, 0x640f0a,
    0x7c140f, 0xa02e19, 0xb64b28, 0xa2502f, 0xaa4e2b, 0x626262, 0x808080, 0xaaaaaa, 0xc5c5c5, 0x463955, 0x5a3f6b, 0x763c76, 0xed74e3, 0xeb4b93, 0xf299bc, 0x04959e, 0x025f86, 0x023974, 0x3fa16a, 0x217c61, 0x185c55, 0xb6c034,
    0x70a90b, 0x439d13, 0xdcb857, 0xe5b103, 0xe69102, 0xf28831, 0xfb8057, 0xe28b58, 0xd1593c, 0xce3120, 0xad0903, 0x880302, 0x1f1814, 0x291f19, 0x2e221b, 0x37291e, 0x2e2218, 0x231b15, 0x020202, 0x706c66, 0x9d7a50];
// over the day: hour, zenith, horizon, sun, sky light, night
const DAY: [(f32, u32, u32, f32, f32, f32); 8] = [(0.0, 0x0b1430, 0x2a3866, 0.45, 0.95, 1.0), (5.0, 0x0b1430, 0x2a3866, 0.45, 0.95, 1.0), (6.2, 0x3b5d92, 0xf2a36e, 0.9, 0.95, 0.6), (7.6, 0x4f93dc, 0xbcd8f0, 2.0, 1.5, 0.0),
    (17.4, 0x4f93dc, 0xbcd8f0, 2.0, 1.5, 0.0), (19.0, 0x3d4f86, 0xf0905c, 0.9, 0.95, 0.5), (20.4, 0x0b1430, 0x2a3866, 0.45, 0.95, 1.0), (24.0, 0x0b1430, 0x2a3866, 0.45, 0.95, 1.0)];
const HD_MAX: usize = 4;
const FOV: f32 = 1.920_982;   // 1 / tan(55 / 2)

struct Cam { eye: V3, r: V3, u: V3, f: V3, a: f32 }
impl Map3d {
    pub fn new(dir: PathBuf, models: PathBuf, ground: Option<Arc<Ground>>) -> Map3d {
        let read = |p: PathBuf| std::fs::read(p).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).unwrap_or(Value::Null);
        let ix = read(dir.join("index.json"));
        let n = |v: &Value| v.as_f64().unwrap_or(0.0) as f32;
        let tiles = ix["tiles"].as_array().into_iter().flatten().map(|t| Tile { x: n(&t["x"]) as i32, y: n(&t["y"]) as i32, has: ["near", "tree", "btex", "htex"].map(|k| n(&t[k]) > 0.0), far: None, near: None, tree: None, busy: false, near_on: false, big: 0, huge: 0 }).collect();
        let hd = read(dir.join("hd/index.json"));
        let vehs = read(models.join("veh/index.json")).as_object().into_iter().flatten().map(|(k, v)| (hex(k), (v["name"].as_str().unwrap_or("").to_string(), n(&v["min"][2]), n(&v["max"][2])))).collect();
        Map3d {
            size: n(&ix["tile"]).max(1.0), tiles, hd_info: hd["cells"].as_array().into_iter().flatten().map(|c| (n(&c["x"]) as i32, n(&c["y"]) as i32)).collect(), cells: BTreeMap::new(),
            water: ix["water"].as_array().into_iter().flatten().map(|w| [0, 1, 2, 3, 4].map(|i| n(&w[i]))).collect(), coast: None, ground, vehs,
            colors: read(models.join("colors.json")).as_array().into_iter().flatten().map(|c| lin(hex(c.as_str().unwrap_or("").trim_start_matches('#')))).collect(), peds: read(models.join("ped/index.json")),
            dir, models, tx: 0.0, ty: -900.0, tz: 30.0, dist: 5200.0, yaw: -0.35, pitch: 0.95, to_dist: 5200.0, people: vec![], sky: Sky { hour: 13.0, ..Default::default() }, grab: None, dragged: false, chasing: false, before: (350.0, 0.95), view: None, e: None, streamed: None, triangles: 0,
        }
    }
    pub fn has(&self) -> bool { !self.tiles.is_empty() }
    pub fn coast(&mut self, w: u32, h: u32, near: Vec<u8>, rect: [f32; 4]) { self.coast = Some((w, h, near, rect)); }
    pub fn focus(&mut self, x: f32, y: f32, z: f32, dist: f32) { self.tx = x; self.ty = y; self.tz = z; self.dist = dist; self.to_dist = dist; }
    pub fn zoom(&mut self, k: f32) { self.to_dist = (self.to_dist * k).clamp(8.0, 14000.0); }
    pub fn ground(&self, x: f32, y: f32) -> f32 { self.ground.as_ref().map_or(0.0, |g| g.at(x, y)) }
    /// the roof of a car's model: a name sits over it
    pub fn top(&self, model: u32) -> f32 { self.vehs.get(&model).map_or(1.5, |v| v.2) }
    /// is there a model on the picture for them now (or only their mark)
    pub fn drawn(&self, b: &Body) -> bool {
        let Some(e) = &self.e else { return false };
        let has = |n: &str| matches!(e.models.get(n), Some(Some(Some(_))));
        match (b.car, &b.look) { (Some(c), _) => has(&format!("veh/{:08x}", c.0)), (_, Some(l)) => l.pieces.iter().all(|p| matches!(e.models.get(&p.0), Some(Some(_)))) && l.pieces.iter().any(|p| has(&p.0)), _ => false }
    }
    /// everything given up: the page is closed, and the graphics card has its memory back
    pub fn rest(&mut self) { self.e = None; for t in &mut self.tiles { t.far = None; t.near = None; t.tree = None; t.busy = false; t.big = 0; t.huge = 0; t.near_on = false; } self.cells.clear(); self.streamed = None; }
    pub fn loading(&self) -> usize { self.e.as_ref().map_or(0, |e| e.ctx.jobs.lock().unwrap().0.len()) + self.tiles.iter().filter(|t| t.busy).count() + self.cells.values().filter(|c| c.got.is_none()).count() }

    /// the pieces somebody's look is made of
    pub fn look(&self, l: &Value) -> Option<Look> {
        let g = if l["female"] == true { "f" } else { "m" };
        let (comps, props) = (&self.peds[g], &self.peds[format!("p{g}").as_str()]);
        if !l.is_object() || !comps.is_object() && !comps.is_array() { return None; }
        let slot = |v: &Value, i: usize| if v.is_array() { v[i].clone() } else { v[i.to_string().as_str()].clone() };
        let keys = |v: &Value, d: i64| -> Vec<u32> { if d < 0 { return vec![]; } v[d as usize].as_array().into_iter().flatten().filter_map(|k| k.as_str()).map(hex).collect() };
        let mut out = vec![];
        for c in 0..12usize {
            let set = slot(comps, c);
            let (mut d, mut t) = (l["components"][c][0].as_i64().unwrap_or(0), l["components"][c][1].as_i64().unwrap_or(0));
            let mut worn = None;
            if c == 0 {   // the face: the parent it takes most after, with the skin of the one it takes its skin from
                let b = &l["blend"];
                let n = |k: &str| b[k].as_i64();
                d = if b["shapeMix"].as_f64().unwrap_or(0.5) >= 0.5 { n("shapeFather") } else { n("shapeMother") }.unwrap_or(0);
                t = 0;
                let skin = if b["skinMix"].as_f64().unwrap_or(0.5) >= 0.5 { n("skinFather") } else { n("skinMother") }.unwrap_or(d);
                worn = keys(&set, skin).first().copied();
            }
            let k = keys(&set, d);
            if let Some(first) = k.first() { out.push((format!("ped/{g}_{c}_{d}"), *first, worn.or(k.get(t.max(0) as usize).copied()).unwrap_or(*first))); }
        }
        for a in [0usize, 1, 2, 6, 7] {
            let (d, t) = (l["props"][a][0].as_i64().unwrap_or(-1), l["props"][a][1].as_i64().unwrap_or(0));
            let k = keys(&slot(props, a), d);
            if let Some(first) = k.first() { out.push((format!("ped/p{g}_{a}_{d}"), *first, k.get(t.max(0) as usize).copied().unwrap_or(*first))); }
        }
        Some(Look { pieces: out, hair: lin(HAIR[l["hair"]["color"].as_u64().unwrap_or(0) as usize % 64]) })
    }

    // ---- the camera
    fn cam(&self) -> Cam {
        let (cp, sp) = (self.pitch.cos(), self.pitch.sin());
        let eye = [self.tx - self.yaw.sin() * cp * self.dist, self.ty - self.yaw.cos() * cp * self.dist, self.tz + sp * self.dist];
        let f = norm(sub3([self.tx, self.ty, self.tz], eye));
        let r = norm(cross(f, [0.0, 0.0, 1.0]));
        Cam { eye, r, u: cross(r, f), f, a: self.view.map_or(1.0, |v| v.0.w / v.0.h.max(1.0)) }
    }
    /// where a spot of the world is on the picture, and how far
    pub fn project(&self, p: V3) -> Option<(f32, f32, f32)> {
        let (c, r) = (self.cam(), self.view?.0);
        let d = sub3(p, c.eye);
        let w = dot(d, c.f);
        if w < 0.5 { return None; }
        Some((r.cx() + dot(d, c.r) * FOV / c.a / w * r.w * 0.5, r.cy() - dot(d, c.u) * FOV / w * r.h * 0.5, dot(d, d).sqrt()))
    }
    /// the spot of the ground under the mouse
    pub fn pick(&self, mx: f32, my: f32) -> Option<V3> {
        let (c, r) = (self.cam(), self.view?.0);
        let (x, y) = ((mx - r.cx()) / (r.w * 0.5) * c.a / FOV, -(my - r.cy()) / (r.h * 0.5) / FOV);
        let d = norm([0, 1, 2].map(|i| c.f[i] + c.r[i] * x + c.u[i] * y));
        let (mut t, mut step) = (1.0, (self.dist * 0.01).max(1.0));
        while t < 40000.0 {
            let p = [0, 1, 2].map(|i| c.eye[i] + d[i] * t);
            let g = self.ground(p[0], p[1]);
            if p[2] <= g { if step < 0.6 { return Some([p[0], p[1], g]); } t -= step; step *= 0.25; }
            t += step;
        }
        None
    }
    /// drag turns, the right button or Shift moves along the ground, the wheel comes closer; true when the ground was moved
    pub fn control(&mut self, ui: &mut Ui, r: Rect, over: bool, held: bool, click: bool) -> bool {
        let mut moved = false;
        if over && ui.i.wheel != 0.0 { self.zoom(0.84f32.powf(ui.i.wheel)); }
        let (mx, my) = ui.mouse();
        let pan = ui.i.rdown && (over || self.grab.is_some());
        if held || pan {
            let g = *self.grab.get_or_insert((mx, my, pan || ui.i.shift));
            let (dx, dy) = (mx - g.0, my - g.1);
            if dx.abs() + dy.abs() > 3.0 { self.dragged = true; }
            if self.dragged {
                self.grab = Some((mx, my, g.2));
                if g.2 {
                    let (k, s, c) = (self.dist / r.h.max(1.0), self.yaw.sin(), self.yaw.cos());
                    self.tx -= (dx * c - dy * s) * k; self.ty -= (-dx * s - dy * c) * k;
                    self.tx = self.tx.clamp(-6000.0, 7000.0); self.ty = self.ty.clamp(-6000.0, 8500.0);
                    moved = true;
                } else { self.yaw += dx * 0.005; self.pitch = (self.pitch + dy * 0.004).clamp(0.05, 1.5); }
                ui.m.cursor = Cursor::Grabbing;
            }
        } else if self.grab.is_some() && !click { self.grab = None; self.dragged = false; }
        let k = 1.0 - (-10.0 * ui.dt).exp();
        if (self.to_dist / self.dist - 1.0).abs() > 0.001 { self.dist *= (self.to_dist / self.dist).powf(k); ui.m.moving = true; }
        // the point looked at stays on the ground as it moves along it
        if moved { let g = self.ground(self.tx, self.ty) + 1.0; self.tz += (g - self.tz) * k; }
        moved
    }
    pub fn let_go(&mut self) { self.grab = None; self.dragged = false; }
    pub fn follow(&mut self, p: V3, dt: f32) { let k = 1.0 - (-9.0 * dt).exp(); self.tx += (p[0] - self.tx) * k; self.ty += (p[1] - self.ty) * k; self.tz += (p[2] - self.tz) * k; }
    /// behind a hack that is being driven, turning with it
    pub fn chase(&mut self, p: V3, h: f32, dt: f32) {
        if !self.chasing { self.before = (self.to_dist, self.pitch); self.chasing = true; self.to_dist = 30.0; self.pitch = 0.42; }
        let pi = std::f32::consts::PI;
        self.yaw += ((-h.to_radians() - self.yaw + pi).rem_euclid(2.0 * pi) - pi) * (1.0 - (-7.0 * dt).exp());
        let k = 1.0 - (-18.0 * dt).exp();
        self.tx += (p[0] - self.tx) * k; self.ty += (p[1] - self.ty) * k; self.tz += (p[2] - self.tz) * k;
    }
    /// the view goes back to how it was before the chase
    pub fn chase_over(&mut self) { if std::mem::take(&mut self.chasing) { (self.to_dist, self.pitch) = self.before; } }
    /// the picture goes here; `paint` makes it before the frame is shown
    pub fn show(&mut self, ui: &mut Ui, r: Rect) { self.view = Some((r, ui.p.scale())); ui.p.image(PICTURE, r, 0.0, [0.0, 0.0, 1.0, 1.0], 1.0); if self.loading() > 0 { ui.m.moving = true; } }

    // ---- what is loaded
    fn stream(&mut self) {
        let Some(e) = &mut self.e else { return };
        let ctx = e.ctx.clone();
        for d in e.rx.try_iter() {
            e.gen += 1;
            match d {
                Done::Tile(i, p, g) => {
                    let t = &mut self.tiles[i];
                    t.busy = false;
                    let ok = g.is_some();
                    match p { Part::Far => t.far = g, Part::Near => t.near = g, Part::Tree => t.tree = g }
                    if !ok { t.has[match p { Part::Near => 0, _ => 1 }] = false; }
                    if ok && p != Part::Tree { ctx.ask(Job::Pack(i, if p == Part::Near { Pack::Near } else { Pack::Far }), true); }
                }
                Done::Pack(i, p) => { let t = &mut self.tiles[i]; match p { Pack::Big if t.big == 3 => { t.big = 0; ctx.drop_pack(1, i); } Pack::Big => t.big = 2, Pack::Huge if t.huge == 3 => { t.huge = 0; ctx.drop_pack(2, i); } Pack::Huge => t.huge = 2, _ => {} } }
                Done::Hd(k, g) => match (self.cells.get_mut(&k), g) { (Some(c), Some(g)) => c.got = Some(g), (None, Some(g)) => ctx.hd_let(&g.1), (Some(_), None) => { self.hd_info.remove(&k); self.cells.remove(&k); } _ => {} },
                Done::Model(n, g) => { e.models.insert(n, Some(g)); }
            }
        }
        if self.streamed.map_or(false, |t| t.elapsed().as_millis() < 200) { return; }
        self.streamed = Some(Instant::now());
        let (cx, cy, dist) = (self.tx, self.ty, self.dist);
        // the closest look: the game's full models in cells of 256 m, up to four round the point looked at
        const C: f32 = 256.0;
        let away = |r: &[f32; 4]| (r[0] - cx).max(cx - r[2]).max(0.0).hypot((r[1] - cy).max(cy - r[3]).max(0.0));
        let mut want = vec![];
        if dist < 380.0 {
            for x in ((cx - 170.0) / C).floor() as i32..=((cx + 170.0) / C).floor() as i32 { for y in ((cy - 170.0) / C).floor() as i32..=((cy + 170.0) / C).floor() as i32 {
                if self.hd_info.contains(&(x, y)) { let r = [x as f32 * C, y as f32 * C, (x + 1) as f32 * C, (y + 1) as f32 * C]; want.push((away(&r), (x, y), r)); }
            } }
            want.sort_by(|a, b| a.0.total_cmp(&b.0));
            want.truncate(HD_MAX);
        }
        let n = self.cells.len();
        let gone: Vec<(i32, i32)> = self.cells.iter().filter(|(k, c)| !want.iter().any(|w| w.1 == **k) && (dist > 480.0 || away(&c.rect) > 320.0 || n > HD_MAX || want.len() == HD_MAX)).map(|(k, _)| *k).collect();
        for k in gone { if let Some(Cell { got: Some(g), .. }) = self.cells.remove(&k) { ctx.hd_let(&g.1); } e.gen += 1; }
        for (_, k, rect) in want { if !self.cells.contains_key(&k) && self.cells.len() < HD_MAX { self.cells.insert(k, Cell { rect, got: None }); ctx.ask(Job::Hd(k), true); } }
        let (far_r, near_r, tree_r) = ((dist * 2.2).max(4000.0), if dist < 2200.0 { 1500.0 } else { 0.0 }, if dist < 3500.0 { (dist * 1.4).max(2500.0) } else { 0.0 });
        let mut order = vec![];
        let mut busy = self.tiles.iter().filter(|t| t.busy).count();
        for (i, t) in self.tiles.iter_mut().enumerate() {
            let (mx, my) = ((t.x as f32 + 0.5) * self.size, (t.y as f32 + 0.5) * self.size);
            let d = (mx - cx).hypot(my - cy);
            let near = d < near_r && t.has[0];
            if near != t.near_on { t.near_on = near; e.gen += 1; }
            if d < near_r && t.has[2] && t.far.is_some() && t.big == 0 { t.big = 1; ctx.ask(Job::Pack(i, Pack::Big), false); }
            if d > near_r + 1200.0 && t.big > 0 && t.big < 3 { if t.big == 2 { t.big = 0; ctx.drop_pack(1, i); } else { t.big = 3; } }
            let edge = ((mx - cx).abs() - self.size / 2.0).max(0.0).hypot(((my - cy).abs() - self.size / 2.0).max(0.0));
            if dist < 600.0 && edge < 350.0 && t.has[3] && t.big == 2 && t.huge == 0 { t.huge = 1; ctx.ask(Job::Pack(i, Pack::Huge), false); }
            if (dist > 800.0 || edge > 650.0) && t.huge > 0 && t.huge < 3 { if t.huge == 2 { t.huge = 0; ctx.drop_pack(2, i); } else { t.huge = 3; } }
            if !t.busy {
                if d < far_r && t.far.is_none() { order.push((d, i, Part::Far)); }
                else if t.near_on && t.near.is_none() { order.push((d * 0.5, i, Part::Near)); }
                else if d < tree_r && t.far.is_some() && t.tree.is_none() && t.has[1] { order.push((d * 0.8, i, Part::Tree)); }
            }
            let before = (t.tree.is_some(), t.near.is_some(), t.far.is_some());
            if d > tree_r + 1500.0 { t.tree = None; }
            if d > near_r + 1200.0 { t.near = None; }
            if d > far_r + 3000.0 { t.far = None; t.tree = None; }
            if before != (t.tree.is_some(), t.near.is_some(), t.far.is_some()) { e.gen += 1; }
        }
        order.sort_by(|a, b| a.0.total_cmp(&b.0));
        for (_, i, p) in order { if busy >= 6 { break; } busy += 1; self.tiles[i].busy = true; ctx.ask(Job::Tile(i, p), false); }
    }

    // ---- the picture
    pub fn paint(&mut self, g: &mut Gfx) {
        let Some((r, scale)) = self.view else { return };
        if !self.has() || r.w < 8.0 || r.h < 8.0 { return; }
        if self.e.is_none() { self.e = Some(Engine::new(g, self)); }
        self.stream();
        let (w, h) = (r.w * scale, r.h * scale);
        let k = (9_000_000.0 / (w * h)).sqrt().min(2.0);   // twice as fine as the screen, and made smaller to it: clean edges and road paint
        let (w, h) = (((w * k) as u32).max(8), ((h * k) as u32).max(8));
        let c = self.cam();
        let e = self.e.as_mut().unwrap();
        if let Some((cw, ch, d, _)) = &self.coast { if e.bg2_coast(*cw, *ch, d) { e.gen += 1; } }
        let fresh = e.target.as_ref().map_or(true, |t| (t.w, t.h) != (w, h));
        if fresh { let t = Target::new(g.device, w, h); g.show(PICTURE, &t.out); e.target = Some(t); }
        // the hour's light
        let s = &self.sky;
        let i = DAY.windows(2).position(|d| s.hour >= d[0].0 && s.hour <= d[1].0).unwrap_or(0);
        let (a, b) = (DAY[i], DAY[i + 1]);
        let f = ((s.hour - a.0) / (b.0 - a.0)).clamp(0.0, 1.0);
        let m = |x: f32, y: f32| x + (y - x) * f;
        let grey = match s.weather.as_str() { "CLOUDS" => 0.25, "OVERCAST" => 0.55, "RAIN" => 0.7, "THUNDER" => 0.8, "CLEARING" => 0.35, "SMOG" => 0.4, "FOGGY" => 0.6, "SNOW" | "HALLOWEEN" => 0.5, "SNOWLIGHT" => 0.4, "BLIZZARD" => 0.85, "XMAS" => 0.45, _ => 0.0 };
        let night = m(a.5, b.5);
        let gr = lin(0x9aa3ad);
        let top = mix3(mix3(lin(a.1), lin(b.1), f), gr, grey * (1.0 - night) * 0.8);
        let mut hor = mix3(mix3(lin(a.2), lin(b.2), f), gr, grey * (1.0 - night));
        if night > 0.5 { hor = hor.map(|v| v * (1.0 - grey * 0.4)); }
        let ang = (s.hour - 6.0) / 12.0 * std::f32::consts::PI;
        let up = ang.sin();
        let sun = if up > 0.0 { norm([ang.cos() * 5000.0, -2500.0, (up * 6000.0).max(400.0)]) } else { norm([-2000.0, 1500.0, 5000.0]) };
        let sc = lin(if up > 0.0 && up < 0.35 { 0xffc890 } else if up > 0.0 { 0xfff2dd } else { 0x9fb4ff }).map(|v| v * m(a.3, b.3) * 1.15 * (1.0 - grey * 0.6));
        let hi = m(a.4, b.4) * (1.0 - grey * 0.25);
        let hemi = mix3(top, [1.0; 3], 0.6).map(|v| v * hi);
        let gl = lin(0x7d6c55).map(|v| v * hi);
        let (fn_, ff) = match s.weather.as_str() { "FOGGY" => (600.0, 3500.0), "SMOG" => (2500.0, 9000.0), "RAIN" => (3500.0, 11000.0), "THUNDER" => (3000.0, 10000.0), "BLIZZARD" => (800.0, 4000.0), "SNOW" => (3000.0, 10000.0), "OVERCAST" => (5000.0, 14000.0), _ => (9000.0, 22000.0) };
        let shadows = self.dist < 900.0 && up > 0.05;
        let half = (self.dist * 1.3).clamp(70.0, 700.0);
        // the box moves in steps of its own texels, so the shadows' edges do not crawl
        let (sr, su) = { let v = sun.map(|k| -k); let r = norm(cross(v, [0.0, 0.0, 1.0])); (r, cross(r, v)) };
        let step = half * 2.0 / 4096.0;
        let ctr = { let p = [self.tx, self.ty, self.tz]; let (x, y, z) = (dot(p, sr), dot(p, su), dot(p, sun)); let (x, y) = ((x / step).round() * step, (y / step).round() * step); [0, 1, 2].map(|i| sr[i] * x + su[i] * y + sun[i] * z) };
        let near = (self.dist * 0.02).clamp(0.15, 1.0);
        let row = |v: V3, k: f32| [v[0] * k, v[1] * k, v[2] * k, -dot(v, c.eye) * k];
        let (rx, ry, rw) = (row(c.r, FOV / c.a), row(c.u, FOV), row(c.f, 1.0));
        let srow = |v: V3, k: f32, o: f32| [v[0] * k, v[1] * k, v[2] * k, -dot(v, ctr) * k + o];
        let (sx, sy, sz) = (srow(sr, 1.0 / half, 0.0), srow(su, 1.0 / half, 0.0), srow(sun, -1.0 / 6000.0, 0.5));
        let mut u: Vec<f32> = vec![];
        for i in 0..4 { u.extend([rx[i], ry[i], if i == 3 { near } else { 0.0 }, rw[i]]); }
        for i in 0..4 { u.extend([sx[i], sy[i], sz[i], if i == 3 { 1.0 } else { 0.0 }]); }
        let v4 = |v: V3, w: f32| [v[0], v[1], v[2], w];
        let live: Vec<[f32; 4]> = self.cells.values().filter(|c| c.got.is_some()).map(|c| c.rect).collect();
        let water = mix3(lin(0x24596f), hor, 0.2).map(|v| v * (1.0 - night * 0.6));
        for v in [v4(c.eye, 2.05 - night * 0.75 + grey * 0.25), v4(sun, shadows as u8 as f32), v4(sc, half / 700.0), v4(hemi, if s.blackout { 0.0 } else { 0.12 + night * 0.88 }), v4(gl, self.coast.is_some() as u8 as f32),
            [fn_ + self.dist * 0.9, ff + self.dist * 2.0, live.len() as f32, 1.0 - night * 0.8], v4(to_srgb(hor), 0.0), v4(to_srgb(top), if up > 0.0 { 1.0 - grey } else { 0.0 }),
            v4(hor.map(|v| v * (0.55 - night * 0.2)), 1.0 - night * 0.55), v4(water, 0.0), self.coast.as_ref().map_or([0.0, 0.0, 1.0, 1.0], |c| c.3), v4(c.r.map(|v| v * c.a / FOV), 0.0), v4(c.u.map(|v| v / FOV), 0.0), v4(c.f, 0.0)] { u.extend(v); }
        for i in 0..4 { u.extend(live.get(i).copied().unwrap_or([0.0; 4])); }
        let bytes: Vec<u8> = u.iter().flat_map(|v| v.to_le_bytes()).collect();

        // who is there, with their models up close
        let mut inst: Vec<[f32; 20]> = vec![];
        let put = |inst: &mut Vec<[f32; 20]>, q: [f32; 4], t: V3, flag: f32, o: V3, s: V3, c: [f32; 4]| { let mut v = [0.0; 20]; v[..4].copy_from_slice(&q); v[4..7].copy_from_slice(&t); v[7] = flag; v[8..11].copy_from_slice(&o); v[12..15].copy_from_slice(&s); v[16..].copy_from_slice(&c); inst.push(v); inst.len() as u32 - 1 };
        let mut wanted = vec![];
        let mut bodies: Vec<(&str, u32, [u32; 2], bool)> = vec![];   // model, its first instance (as it is; then painted: a car's two colours, somebody's hair), a texture for another, a car
        let mut people: Vec<u8> = vec![];
        for b in &self.people {
            let d = sub3(b.at, c.eye);
            if dot(d, d) > 700.0 * 700.0 { continue; }
            let q0 = { let h = b.h.to_radians() * 0.5; [0.0, 0.0, h.sin(), h.cos()] };
            if let Some((m, c1, c2)) = b.car {
                let n = format!("veh/{m:08x}");
                match e.models.get_key_value(&n) {
                    None => { if self.vehs.contains_key(&m) { wanted.push(n); } }
                    Some((n, Some(Some(g)))) => {
                        let q = b.q.filter(|q| q.iter().map(|v| v * v).sum::<f32>() > 0.25).map(|q| { let l = q.iter().map(|v| v * v).sum::<f32>().sqrt(); q.map(|v| v / l) }).unwrap_or(q0);
                        let at = [b.at[0], b.at[1], b.at[2] + if b.id < 0 { 0.0 } else { (-0.9 - self.vehs.get(&m).map_or(0.0, |v| v.1)).min(0.0) }];
                        let paint = |i: i64, or: V3| if i >= 0 { self.colors.get(i as usize).copied().unwrap_or(or) } else { or };
                        let p1 = paint(c1, lin(0x8a8f96));
                        let i = put(&mut inst, q, at, 0.0, g.origin, g.scale, [1.0; 4]);
                        put(&mut inst, q, at, 0.0, g.origin, g.scale, v4(p1, 1.0));
                        put(&mut inst, q, at, 0.0, g.origin, g.scale, v4(paint(c2, p1), 1.0));
                        bodies.push((n.as_str(), i, [0, 0], true));
                    }
                    _ => {}
                }
            } else if let Some(l) = &b.look {
                for p in &l.pieces { if !e.models.contains_key(&p.0) { wanted.push(p.0.clone()); } }
                if l.pieces.iter().all(|p| matches!(e.models.get(&p.0), Some(Some(_)))) {
                    for p in &l.pieces { if let Some((n, Some(Some(g)))) = e.models.get_key_value(&p.0) { let i = put(&mut inst, q0, b.at, 0.0, g.origin, g.scale, [1.0; 4]); put(&mut inst, q0, b.at, 0.0, g.origin, g.scale, v4(l.hair, 1.0)); bodies.push((n.as_str(), i, [p.1, p.2], false)); } }
                }
            }
            for v in b.at.iter().chain([b.h].iter()).chain(b.q.iter().flatten()) { people.extend(((v * 50.0) as i32).to_le_bytes()); }
        }
        people.extend((inst.len() as u32).to_le_bytes());
        for n in &wanted { e.ctx.ask(Job::Model(n.clone()), true); }
        let same = e.last == bytes && e.drawn == e.gen && !fresh;
        let moved = e.last_people != people;
        if same && (!moved || e.at.elapsed().as_millis() < 24) { for n in wanted { e.models.insert(n, None); } return; }

        // everything in view, by how it is drawn
        #[derive(Clone, Copy)]
        struct Item<'a> { pipe: u8, tex: *const wgpu::BindGroup, bg: &'a Bg, g: &'a Group, b: &'a Batch, inst: u32 }
        let tex = e.ctx.tex.lock().unwrap();
        let hdt = e.ctx.hd.lock().unwrap();
        let (fx, fy) = (FOV / c.a, FOV);
        let (lx, ly) = ((fx * fx + 1.0).sqrt(), (fy * fy + 1.0).sqrt());
        let px = h as f32 * 0.5 * FOV;
        let sees = |p: V3, rad: f32| { let d = sub3(p, c.eye); let w = dot(d, c.f); w > -rad && dot(d, c.r).abs() * fx - w < rad * lx && dot(d, c.u).abs() * fy - w < rad * ly && rad * px > 0.8 * w };
        let lights = |p: V3, rad: f32| { let d = sub3(p, ctr); dot(d, sr).abs() < half + rad && dot(d, su).abs() < half + rad && rad > step };
        let (mut items, mut casts): (Vec<Item>, Vec<Item>) = (vec![], vec![]);
        let hd_on = !live.is_empty();
        let pipe = |k: Kind3, clip: bool| match k { Kind3::Solid => if clip { 1 } else { 0 }, Kind3::Paint1 | Kind3::Paint2 => 4, Kind3::Light => 5, Kind3::Cut | Kind3::Tree | Kind3::Hair => 2, Kind3::Decal => 3, Kind3::Water => 8, Kind3::Emit => 9, Kind3::Glass => 10 };
        let cast = |k: Kind3| !matches!(k, Kind3::Glass | Kind3::Emit | Kind3::Water | Kind3::Decal | Kind3::Light);
        const Q: [f32; 4] = [0.0, 0.0, 0.0, 1.0];
        let find = |t: u32| if t == 0 { &e.bare } else { tex.get(&t).and_then(|t| t.best()).unwrap_or(&e.grey) };
        let mut groups: Vec<(&Group, bool)> = e.still.iter().map(|g| (g, false)).collect();
        for t in &self.tiles {
            let near = t.near_on && t.near.is_some();
            groups.extend(t.far.iter().chain(&t.tree).map(|g| (g, near)));   // the near file stands in for a part of these
            if near { groups.extend(t.near.iter().map(|g| (g, false))); }
        }
        for (g, near) in groups {
            let whole = put(&mut inst, Q, [0.0; 3], 0.0, g.origin, g.scale, [1.0; 4]);
            let i = if hd_on { put(&mut inst, Q, [0.0; 3], 1.0, g.origin, g.scale, [1.0; 4]) } else { whole };
            for b in &g.batches {
                if near && b.layer1 { continue; }
                let clip = hd_on && !matches!(b.kind, Kind3::Tree | Kind3::Water);
                let bg = find(b.tex);
                let it = Item { pipe: pipe(b.kind, clip), tex: Arc::as_ptr(bg), bg, g, b, inst: if clip { i } else { whole } };
                if sees(b.c, b.r) { items.push(it); }
                if shadows && cast(b.kind) && lights(b.c, b.r) { casts.push(it); }
            }
        }
        for cell in self.cells.values() {
            let Some((g, _)) = &cell.got else { continue };
            let i = put(&mut inst, Q, [0.0; 3], 2.0, g.origin, g.scale, cell.rect);
            for b in &g.batches {
                let bg = if b.tex == 0 { &e.bare } else { hdt.get(&b.tex).map_or(&e.grey, |t| &t.0) };
                let it = Item { pipe: pipe(b.kind, true), tex: Arc::as_ptr(bg), bg, g, b, inst: i };
                if sees(b.c, b.r) { items.push(it); }
                if shadows && cast(b.kind) && lights(b.c, b.r) { casts.push(it); }
            }
        }
        for (n, i, swap, car) in &bodies {
            let Some(Some(Some(g))) = e.models.get(*n) else { continue };
            for b in &g.batches {
                let k = match b.kind { Kind3::Paint1 | Kind3::Hair => 1, Kind3::Paint2 if *car => 2, _ => 0 };
                let bg = find(if b.tex != 0 && b.tex == swap[0] { swap[1] } else { b.tex });
                let it = Item { pipe: pipe(b.kind, false), tex: Arc::as_ptr(bg), bg, g, b, inst: i + k };
                items.push(it);
                if shadows && cast(b.kind) { casts.push(it); }
            }
        }
        let by = |a: &Item, b: &Item| (a.pipe, a.tex as usize, a.g as *const Group as usize).cmp(&(b.pipe, b.tex as usize, b.g as *const Group as usize));
        items.sort_unstable_by(by);
        casts.sort_unstable_by(|a, b| (matches!(a.b.kind, Kind3::Solid | Kind3::Paint1 | Kind3::Paint2), a.tex as usize, a.g as *const Group as usize).cmp(&(matches!(b.b.kind, Kind3::Solid | Kind3::Paint1 | Kind3::Paint2), b.tex as usize, b.g as *const Group as usize)));

        let need = (inst.len() * 80) as u64;
        if need > e.inst.1 { let cap = need.next_power_of_two(); e.inst = (g.device.create_buffer(&wgpu::BufferDescriptor { label: Some("map3d instances"), size: cap, usage: wgpu::BufferUsages::VERTEX | wgpu::BufferUsages::COPY_DST, mapped_at_creation: false }), cap); }
        let raw: Vec<u8> = inst.iter().flatten().flat_map(|v| v.to_le_bytes()).collect();
        g.queue.write_buffer(&e.inst.0, 0, &raw);
        g.queue.write_buffer(&e.uni, 0, &bytes);
        let mut enc = g.device.create_command_encoder(&Default::default());
        let draw = |rp: &mut wgpu::RenderPass, items: &[Item], pipes: &dyn Fn(&Item) -> u8, set: &dyn Fn(&mut wgpu::RenderPass, u8)| {
            let (mut p, mut t, mut q) = (255u8, std::ptr::null(), std::ptr::null::<Group>());
            let mut tris = 0u64;
            for i in items {
                let k = pipes(i);
                if k != p { p = k; set(rp, k); }
                if i.tex != t { t = i.tex; rp.set_bind_group(1, &**i.bg, &[]); }
                if !std::ptr::eq(i.g, q) { q = i.g; rp.set_vertex_buffer(0, i.g.vb.slice(..)); rp.set_index_buffer(i.g.ib.slice(..), wgpu::IndexFormat::Uint16); }
                rp.draw_indexed(i.b.i0..i.b.i0 + i.b.n, i.b.v0, i.inst..i.inst + 1);
                tris += i.b.n as u64 / 3;
            }
            tris
        };
        if shadows {
            let key: Vec<u8> = bytes[64..128].iter().chain(&e.gen.to_le_bytes()).chain(&people).copied().collect();
            if key != e.shadow_key {
                e.shadow_key = key;
                let mut rp = enc.begin_render_pass(&wgpu::RenderPassDescriptor { label: Some("map3d shadows"), depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment { view: &e.shadow, depth_ops: Some(wgpu::Operations { load: wgpu::LoadOp::Clear(1.0), store: wgpu::StoreOp::Store }), stencil_ops: None }), ..Default::default() });
                rp.set_bind_group(0, &e.bg0, &[]);
                rp.set_vertex_buffer(1, e.inst.0.slice(..));
                draw(&mut rp, &casts, &|i| if !matches!(i.b.kind, Kind3::Solid | Kind3::Paint1 | Kind3::Paint2) { 1 } else if hd_on { 2 } else { 0 }, &|rp, k| rp.set_pipeline(&e.pipes.shadow[k as usize]));
            }
        }
        {
            let t = e.target.as_ref().unwrap();
            let mut rp = enc.begin_render_pass(&wgpu::RenderPassDescriptor { label: Some("map3d"),
                color_attachments: &[Some(wgpu::RenderPassColorAttachment { view: &t.msaa, depth_slice: None, resolve_target: Some(&t.out), ops: wgpu::Operations { load: wgpu::LoadOp::Clear(wgpu::Color::BLACK), store: wgpu::StoreOp::Discard } })],
                depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment { view: &t.depth, depth_ops: Some(wgpu::Operations { load: wgpu::LoadOp::Clear(0.0), store: wgpu::StoreOp::Discard }), stencil_ops: None }), ..Default::default() });
            rp.set_bind_group(0, &e.bg0, &[]);
            rp.set_bind_group(1, &*e.bare, &[]);
            rp.set_bind_group(2, &e.bg2, &[]);
            rp.set_vertex_buffer(1, e.inst.0.slice(..));
            let p = &e.pipes;
            let set = |rp: &mut wgpu::RenderPass, k: u8| rp.set_pipeline(match k { 0 => &p.solid[0], 1 => &p.solid[1], 2 => &p.cut, 3 => &p.decal, 4 => &p.paint, 5 => &p.light, 8 => &p.water, 9 => &p.emit, 10 => &p.glass, _ => &p.solid[0] });
            let after = items.partition_point(|i| i.pipe < 8);
            let mut tris = draw(&mut rp, &items[..after], &|i| i.pipe, &set);
            rp.set_bind_group(1, &*e.bare, &[]);
            rp.set_pipeline(&p.sea); rp.draw(0..6, 0..1);
            rp.set_pipeline(&p.sky); rp.draw(0..3, 0..1);
            tris += draw(&mut rp, &items[after..], &|i| i.pipe, &set);
            self.triangles = tris;
        }
        g.queue.submit(Some(enc.finish()));
        drop(items); drop(casts); drop(tex); drop(hdt); drop(bodies);
        for n in wanted { e.models.insert(n, None); }
        e.last = bytes; e.last_people = people; e.drawn = e.gen; e.at = Instant::now();
    }
}
impl Target {
    fn new(d: &wgpu::Device, w: u32, h: u32) -> Target {
        let t = |format, n, usage| d.create_texture(&wgpu::TextureDescriptor { label: Some("map3d picture"), size: wgpu::Extent3d { width: w, height: h, depth_or_array_layers: 1 }, mip_level_count: 1, sample_count: n, dimension: wgpu::TextureDimension::D2, format, usage, view_formats: &[] }).create_view(&Default::default());
        use wgpu::{TextureFormat as F, TextureUsages as T};
        Target { w, h, msaa: t(F::Rgba8Unorm, 4, T::RENDER_ATTACHMENT), depth: t(F::Depth32Float, 4, T::RENDER_ATTACHMENT), out: t(F::Rgba8Unorm, 1, T::RENDER_ATTACHMENT | T::TEXTURE_BINDING) }
    }
}
impl Engine {
    fn new(g: &mut Gfx, m: &Map3d) -> Engine {
        use wgpu::*;
        let d = g.device;
        let entry = |binding, visibility, ty| BindGroupLayoutEntry { binding, visibility, ty, count: None };
        let picture = |t| BindingType::Texture { sample_type: t, view_dimension: TextureViewDimension::D2, multisampled: false };
        let layout = |e: &[BindGroupLayoutEntry]| d.create_bind_group_layout(&BindGroupLayoutDescriptor { label: None, entries: e });
        let bgl0 = layout(&[entry(0, ShaderStages::VERTEX_FRAGMENT, BindingType::Buffer { ty: BufferBindingType::Uniform, has_dynamic_offset: false, min_binding_size: None }), entry(1, ShaderStages::FRAGMENT, BindingType::Sampler(SamplerBindingType::Filtering))]);
        let bgl1 = layout(&[entry(0, ShaderStages::FRAGMENT, picture(TextureSampleType::Float { filterable: true }))]);
        let bgl2 = layout(&[entry(0, ShaderStages::FRAGMENT, picture(TextureSampleType::Depth)), entry(1, ShaderStages::FRAGMENT, BindingType::Sampler(SamplerBindingType::Comparison)), entry(2, ShaderStages::FRAGMENT, picture(TextureSampleType::Float { filterable: true })), entry(3, ShaderStages::FRAGMENT, BindingType::Sampler(SamplerBindingType::Filtering))]);
        let sh = d.create_shader_module(ShaderModuleDescriptor { label: Some("map3d.wgsl"), source: ShaderSource::Wgsl(include_str!("map3d.wgsl").into()) });
        let full = d.create_pipeline_layout(&PipelineLayoutDescriptor { label: None, bind_group_layouts: &[&bgl0, &bgl1, &bgl2], push_constant_ranges: &[] });
        let dark = d.create_pipeline_layout(&PipelineLayoutDescriptor { label: None, bind_group_layouts: &[&bgl0, &bgl1], push_constant_ranges: &[] });
        let (va, ia) = (vertex_attr_array![0 => Unorm16x4, 1 => Float16x2, 2 => Snorm8x4], vertex_attr_array![3 => Float32x4, 4 => Float32x4, 5 => Float32x4, 6 => Float32x4, 7 => Float32x4]);
        let bufs = [VertexBufferLayout { array_stride: 16, step_mode: VertexStepMode::Vertex, attributes: &va }, VertexBufferLayout { array_stride: 80, step_mode: VertexStepMode::Instance, attributes: &ia }];
        let over = BlendState { color: BlendComponent { src_factor: BlendFactor::SrcAlpha, dst_factor: BlendFactor::OneMinusSrcAlpha, operation: BlendOperation::Add }, alpha: BlendComponent { src_factor: BlendFactor::Zero, dst_factor: BlendFactor::One, operation: BlendOperation::Add } };
        let glow = BlendState { color: BlendComponent { src_factor: BlendFactor::SrcAlpha, dst_factor: BlendFactor::One, operation: BlendOperation::Add }, ..over };
        let make = |vs: &str, fs: &str, bufs: &[VertexBufferLayout], write: bool, blend: Option<BlendState>, a2c: bool, bias: DepthBiasState| d.create_render_pipeline(&RenderPipelineDescriptor {
            label: Some(fs), layout: Some(&full), vertex: VertexState { module: &sh, entry_point: Some(vs), compilation_options: Default::default(), buffers: bufs },
            fragment: Some(FragmentState { module: &sh, entry_point: Some(fs), compilation_options: Default::default(), targets: &[Some(ColorTargetState { format: TextureFormat::Rgba8Unorm, blend, write_mask: ColorWrites::ALL })] }),
            primitive: PrimitiveState::default(), depth_stencil: Some(DepthStencilState { format: TextureFormat::Depth32Float, depth_write_enabled: write, depth_compare: CompareFunction::GreaterEqual, stencil: Default::default(), bias }),   // reversed: 1 at the eye, 0 far away
            multisample: MultisampleState { count: 4, mask: !0, alpha_to_coverage_enabled: a2c }, multiview: None, cache: None });
        let no = DepthBiasState::default();
        let shade = |vs: &str, fs: Option<&str>| d.create_render_pipeline(&RenderPipelineDescriptor {   // from the back faces only: no surface shades itself
            label: Some("shadow"), layout: Some(&dark), vertex: VertexState { module: &sh, entry_point: Some(vs), compilation_options: Default::default(), buffers: &bufs },
            fragment: fs.map(|f| FragmentState { module: &sh, entry_point: Some(f), compilation_options: Default::default(), targets: &[] }), primitive: PrimitiveState { cull_mode: Some(Face::Front), ..Default::default() },
            depth_stencil: Some(DepthStencilState { format: TextureFormat::Depth32Float, depth_write_enabled: true, depth_compare: CompareFunction::Less, stencil: Default::default(), bias: no }), multisample: Default::default(), multiview: None, cache: None });
        let pipes = Pipes {
            solid: [make("vs", "fs", &bufs, true, None, false, no), make("vs", "fs_clip", &bufs, true, None, false, no)], cut: make("vs", "fs_cut", &bufs, true, None, true, no), decal: make("vs", "fs_cut", &bufs, true, None, true, DepthBiasState { constant: 64, slope_scale: 2.0, clamp: 0.0 }),
            paint: make("vs", "fs_paint", &bufs, true, None, false, no), light: make("vs", "fs_light", &bufs, true, None, false, no), sea: make("vs_sea", "fs_sea", &[], true, None, false, no), sky: make("vs_sky", "fs_sky", &[], false, None, false, no),
            water: make("vs", "fs_water", &bufs, true, Some(over), false, no), emit: make("vs", "fs_emit", &bufs, false, Some(glow), false, no), glass: make("vs", "fs_glass", &bufs, false, Some(over), false, no),
            shadow: [shade("vs_shadow", None), shade("vs_shadow", Some("fs_shadow")), shade("vs_shadow", Some("fs_shadow_clip"))],
        };
        let uni = d.create_buffer(&BufferDescriptor { label: Some("map3d"), size: 128 + 18 * 16, usage: BufferUsages::UNIFORM | BufferUsages::COPY_DST, mapped_at_creation: false });
        let smp = d.create_sampler(&SamplerDescriptor { address_mode_u: AddressMode::Repeat, address_mode_v: AddressMode::Repeat, mag_filter: FilterMode::Linear, min_filter: FilterMode::Linear, mipmap_filter: FilterMode::Linear, anisotropy_clamp: 16, ..Default::default() });
        let clamp = d.create_sampler(&SamplerDescriptor { mag_filter: FilterMode::Linear, min_filter: FilterMode::Linear, ..Default::default() });
        let cmp = d.create_sampler(&SamplerDescriptor { mag_filter: FilterMode::Linear, min_filter: FilterMode::Linear, compare: Some(CompareFunction::LessEqual), ..Default::default() });
        let bg0 = d.create_bind_group(&BindGroupDescriptor { label: None, layout: &bgl0, entries: &[BindGroupEntry { binding: 0, resource: uni.as_entire_binding() }, BindGroupEntry { binding: 1, resource: BindingResource::Sampler(&smp) }] });
        let shadow = d.create_texture(&TextureDescriptor { label: Some("map3d shadows"), size: Extent3d { width: 4096, height: 4096, depth_or_array_layers: 1 }, mip_level_count: 1, sample_count: 1, dimension: TextureDimension::D2, format: TextureFormat::Depth32Float, usage: TextureUsages::RENDER_ATTACHMENT | TextureUsages::TEXTURE_BINDING, view_formats: &[] }).create_view(&Default::default());
        let ctx = Arc::new(Ctx { device: d.clone(), queue: g.queue.clone(), bgl: bgl1, bc: d.features().contains(Features::TEXTURE_COMPRESSION_BC), dir: m.dir.clone(), models: m.models.clone(), names: m.tiles.iter().map(|t| (t.x, t.y)).collect(), tex: Default::default(), hd: Default::default(), jobs: Default::default(), cv: Condvar::new() });
        let (tx, rx) = mpsc::channel();
        for _ in 0..4 { let (c, tx) = (ctx.clone(), tx.clone()); std::thread::spawn(move || c.work(tx)); }
        let (grey, bare) = (ctx.plain([150, 150, 150, 255]), ctx.plain([0x9a, 0x9a, 0x92, 255]));
        let mut still = vec![];
        if !m.water.is_empty() { still.push(ctx.upload(quads(&m.water))); }
        if let Some(gr) = &m.ground { still.push(ctx.upload(backdrop(gr))); }
        let mut e = Engine { bg2: bg2(d, &bgl2, &shadow, &cmp, &clamp, &shadow_dummy(d)), ctx, rx, pipes, uni, bg0, bgl2, shadow, cmp, clamp, inst: (d.create_buffer(&BufferDescriptor { label: None, size: 65536, usage: BufferUsages::VERTEX | BufferUsages::COPY_DST, mapped_at_creation: false }), 65536), target: None, still, grey, bare, models: HashMap::new(), last: vec![], last_people: vec![], at: Instant::now(), gen: 1, drawn: 0, shadow_key: vec![] };
        // the map's earth under the models
        let earth = e.ctx.plain([0x7a, 0x6e, 0x52, 255]);
        e.ctx.tex.lock().unwrap().insert(EARTH, Tex { small: Some(earth), more: [None, None] });
        e.gen = 1;
        e
    }
    fn bg2_coast(&mut self, w: u32, h: u32, d: &[u8]) -> bool {
        if self.ctx.tex.lock().unwrap().contains_key(&COAST_IN) { return false; }
        let t = self.ctx.make(w, h, 1, wgpu::TextureFormat::R8Unorm, d);
        self.bg2 = bg2(&self.ctx.device, &self.bgl2, &self.shadow, &self.cmp, &self.clamp, &t.create_view(&Default::default()));
        self.ctx.tex.lock().unwrap().insert(COAST_IN, Tex::default());
        true
    }
}
const EARTH: u32 = 0xEA47_0001;
const COAST_IN: u32 = 0xEA47_0002;
fn shadow_dummy(d: &wgpu::Device) -> wgpu::TextureView { d.create_texture(&wgpu::TextureDescriptor { label: None, size: wgpu::Extent3d { width: 1, height: 1, depth_or_array_layers: 1 }, mip_level_count: 1, sample_count: 1, dimension: wgpu::TextureDimension::D2, format: wgpu::TextureFormat::R8Unorm, usage: wgpu::TextureUsages::TEXTURE_BINDING, view_formats: &[] }).create_view(&Default::default()) }
fn bg2(d: &wgpu::Device, l: &wgpu::BindGroupLayout, shadow: &wgpu::TextureView, cmp: &wgpu::Sampler, clamp: &wgpu::Sampler, coast: &wgpu::TextureView) -> wgpu::BindGroup {
    use wgpu::BindingResource as R;
    d.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout: l, entries: &[wgpu::BindGroupEntry { binding: 0, resource: R::TextureView(shadow) }, wgpu::BindGroupEntry { binding: 1, resource: R::Sampler(cmp) }, wgpu::BindGroupEntry { binding: 2, resource: R::TextureView(coast) }, wgpu::BindGroupEntry { binding: 3, resource: R::Sampler(clamp) }] })
}
fn vert(out: &mut Vec<u8>, p: V3, o: V3, s: V3, n: V3) {
    for k in 0..3 { out.extend((((p[k] - o[k]) / s[k]).clamp(0.0, 1.0) * 65535.0).round().to_le_bytes_u16()); }
    out.extend([255, 255, 0, 0, 0, 0]);
    for k in 0..3 { out.push((n[k] * 127.0) as i8 as u8); }
    out.push(0);
}
trait U16 { fn to_le_bytes_u16(self) -> [u8; 2]; }
impl U16 for f32 { fn to_le_bytes_u16(self) -> [u8; 2] { (self as u16).to_le_bytes() } }
/// the lakes and rivers of the game's water file
fn quads(w: &[[f32; 5]]) -> Mesh {
    let (o, s) = ([-10000.0, -10000.0, -100.0], [20000.0, 20000.0, 1000.0]);
    let (mut verts, mut idx, mut batches) = (vec![], vec![], vec![]);
    for (i, q) in w.iter().enumerate() {
        for (x, y) in [(q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3])] { vert(&mut verts, [x, y, q[4]], o, s, [0.0, 0.0, 1.0]); }
        for k in [0u16, 1, 2, 0, 2, 3] { idx.extend(k.to_le_bytes()); }
        batches.push(Batch { tex: 0, kind: Kind3::Water, layer1: false, v0: i as i32 * 4, i0: i as u32 * 6, n: 6, c: [(q[0] + q[2]) / 2.0, (q[1] + q[3]) / 2.0, q[4]], r: (q[2] - q[0]).hypot(q[3] - q[1]) / 2.0 });
    }
    Mesh { verts, idx, batches, origin: o, scale: s }
}
/// earth under the models: the lowest ground of each 25 m, 3 m lower still, so the few spots the far models leave open show no sea; 200 m down under the sea
fn backdrop(g: &Ground) -> Mesh {
    let (o, s) = ([g.x0, g.y0, -300.0], [g.w as f32 * g.cell, g.h as f32 * g.cell, 1500.0]);
    let z = |i: usize, j: usize| { let k = j * g.w + i; if g.z[k] < 0.0 { -200.0 } else { g.low[k] - 3.0 } };
    let (mut verts, mut idx, mut batches) = (vec![], vec![], vec![]);
    let rows = 65000 / g.w;
    let mut j0 = 0;
    while j0 + 1 < g.h {
        let j1 = (j0 + rows).min(g.h);
        let (v0, i0) = (verts.len() / 16, idx.len() / 2);
        for j in j0..j1 { for i in 0..g.w {
            let (a, b) = (z(i.saturating_sub(1), j) - z((i + 1).min(g.w - 1), j), z(i, j.saturating_sub(1)) - z(i, (j + 1).min(g.h - 1)));
            vert(&mut verts, [g.x0 + (i as f32 + 0.5) * g.cell, g.y0 + (j as f32 + 0.5) * g.cell, z(i, j)], o, s, norm([a, b, 2.0 * g.cell]));
        } }
        for j in 0..j1 - j0 - 1 { for i in 0..g.w - 1 { let k = (j * g.w + i) as u16; let w = g.w as u16; for v in [k, k + 1, k + w, k + w, k + 1, k + w + 1] { idx.extend(v.to_le_bytes()); } } }
        batches.push(Batch { tex: EARTH, kind: Kind3::Solid, layer1: false, v0: v0 as i32, i0: i0 as u32, n: (idx.len() / 2 - i0) as u32, c: [g.x0 + s[0] / 2.0, g.y0 + (j0 + j1) as f32 * g.cell / 2.0, 0.0], r: s[0].hypot((j1 - j0) as f32 * g.cell) / 2.0 + 400.0 });
        j0 = j1 - 1;
    }
    Mesh { verts, idx, batches, origin: o, scale: s }
}
