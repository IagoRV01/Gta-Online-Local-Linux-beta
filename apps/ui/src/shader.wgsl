// (from Vitrina) one instanced SDF pipeline for every 2D primitive (physical pixels).
struct Globals {
    size: vec2<f32>,
    pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> G: Globals;
@group(0) @binding(1) var atlas_t: texture_2d<f32>;
@group(0) @binding(2) var samp: sampler;
@group(1) @binding(0) var img_t: texture_2d<f32>;

struct VIn {
    @builtin(vertex_index) vi: u32,
    @location(0) rect: vec4<f32>,
    @location(1) col0: vec4<f32>,
    @location(2) col1: vec4<f32>,
    @location(3) uv: vec4<f32>,
    @location(4) clip: vec4<f32>,
    @location(5) p0: vec4<f32>,
    @location(6) p1: vec4<f32>,
    @location(7) p2: vec4<f32>,
};

struct VOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) px: vec2<f32>,
    @location(1) tuv: vec2<f32>,
    @location(2) @interpolate(flat) rect: vec4<f32>,
    @location(3) @interpolate(flat) col0: vec4<f32>,
    @location(4) @interpolate(flat) col1: vec4<f32>,
    @location(5) @interpolate(flat) clip: vec4<f32>,
    @location(6) @interpolate(flat) p0: vec4<f32>,
    @location(7) @interpolate(flat) p1: vec4<f32>,
    @location(8) @interpolate(flat) p2: vec4<f32>,
};

@vertex
fn vs(v: VIn) -> VOut {
    var corners = array<vec2<f32>, 6>(
        vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
        vec2<f32>(0.0, 1.0), vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0)
    );
    let c = corners[v.vi];
    let kind = i32(v.p2.x + 0.5);
    var m = 0.0;
    if (kind == 0) {
        m = v.p0.y + 1.0;
    }
    let lo = v.rect.xy - vec2<f32>(m, m);
    let hi = v.rect.xy + v.rect.zw + vec2<f32>(m, m);
    let p = mix(lo, hi, c);
    var o: VOut;
    o.pos = vec4<f32>(p.x / G.size.x * 2.0 - 1.0, 1.0 - p.y / G.size.y * 2.0, 0.0, 1.0);
    o.px = p;
    o.tuv = mix(v.uv.xy, v.uv.zw, c);
    o.rect = v.rect;
    o.col0 = v.col0;
    o.col1 = v.col1;
    o.clip = v.clip;
    o.p0 = v.p0;
    o.p1 = v.p1;
    o.p2 = v.p2;
    return o;
}

fn sd_rrect(p: vec2<f32>, center: vec2<f32>, half: vec2<f32>, r: f32) -> f32 {
    let q = abs(p - center) - half + vec2<f32>(r, r);
    return length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - r;
}

fn sd_seg(p: vec2<f32>, a: vec2<f32>, b: vec2<f32>) -> f32 {
    let pa = p - a;
    let ba = b - a;
    let h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.000001), 0.0, 1.0);
    return length(pa - ba * h);
}

fn sd_tri(p: vec2<f32>, p0: vec2<f32>, p1: vec2<f32>, p2: vec2<f32>) -> f32 {
    let e0 = p1 - p0;
    let e1 = p2 - p1;
    let e2 = p0 - p2;
    let v0 = p - p0;
    let v1 = p - p1;
    let v2 = p - p2;
    let pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    let pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    let pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    let s = sign(e0.x * e2.y - e0.y * e2.x);
    let d = min(min(vec2<f32>(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                    vec2<f32>(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                vec2<f32>(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}

fn cov(d: f32) -> f32 {
    return clamp(0.5 - d, 0.0, 1.0);
}


// ---------- the night skyline: our own drawing, nothing from the game ----------
fn h11(x: f32) -> f32 { return fract(sin(x * 127.1 + 3.7) * 43758.5453); }
fn h21(p: vec2<f32>) -> f32 { return fract(sin(dot(p, vec2<f32>(127.1, 311.7))) * 43758.5453); }
fn noise(p: vec2<f32>) -> f32 {
    let i = floor(p); let f = fract(p); let u = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2<f32>(1.0, 0.0)), u.x), mix(h21(i + vec2<f32>(0.0, 1.0)), h21(i + vec2<f32>(1.0, 1.0)), u.x), u.y);
}
fn fbm(p: vec2<f32>) -> f32 { return noise(p) * 0.5 + noise(p * 2.1 + 7.0) * 0.27 + noise(p * 4.3 + 3.0) * 0.15 + noise(p * 8.7) * 0.08; }
struct Sky { top: vec3<f32>, mid: vec3<f32>, low: vec3<f32>, sun: vec3<f32> };
fn sky_of(t: f32) -> Sky {   // 0 sunset, 1 blue hour, 2 rose, 3 green dawn; in between, a mix. The hours of a day: 10..11 sunset to noon, 20..21 night to sunset
    var a = array<Sky, 5>(
        Sky(vec3<f32>(0.035, 0.025, 0.105), vec3<f32>(0.30, 0.08, 0.32), vec3<f32>(1.0, 0.42, 0.30), vec3<f32>(1.0, 0.74, 0.46)),
        Sky(vec3<f32>(0.012, 0.028, 0.085), vec3<f32>(0.04, 0.16, 0.36), vec3<f32>(0.20, 0.62, 0.82), vec3<f32>(0.80, 0.95, 1.0)),
        Sky(vec3<f32>(0.055, 0.015, 0.085), vec3<f32>(0.42, 0.05, 0.27), vec3<f32>(1.0, 0.34, 0.52), vec3<f32>(1.0, 0.72, 0.72)),
        Sky(vec3<f32>(0.010, 0.045, 0.070), vec3<f32>(0.03, 0.22, 0.26), vec3<f32>(0.42, 0.80, 0.56), vec3<f32>(0.90, 1.0, 0.80)),
        Sky(vec3<f32>(0.10, 0.30, 0.62), vec3<f32>(0.33, 0.60, 0.86), vec3<f32>(0.76, 0.87, 0.93), vec3<f32>(1.0, 0.98, 0.90)));
    if (t >= 10.0) {
        let n = t >= 20.0; let i = select(0, 1, n); let j = select(4, 0, n); let f = t - select(10.0, 20.0, n);
        return Sky(mix(a[i].top, a[j].top, f), mix(a[i].mid, a[j].mid, f), mix(a[i].low, a[j].low, f), mix(a[i].sun, a[j].sun, f));
    }
    let k = clamp(t, 0.0, 3.0); let i = i32(floor(k)); let j = min(i + 1, 3); let f = k - floor(k);
    return Sky(mix(a[i].top, a[j].top, f), mix(a[i].mid, a[j].mid, f), mix(a[i].low, a[j].low, f), mix(a[i].sun, a[j].sun, f));
}
// a row of towers: rgb and cover. y grows upwards from the shore
fn towers(x: f32, y: f32, px: f32, w: f32, base: f32, tall: f32, seed: f32, time: f32, body: vec3<f32>, glow: vec3<f32>, lit: f32) -> vec4<f32> {
    let cell = floor(x / w);
    var out = vec4<f32>(0.0);
    for (var k = -1; k <= 1; k = k + 1) {
        let c = cell + f32(k);
        let r = h11(c * 1.7 + seed); let r2 = h11(c * 3.1 + seed + 9.0); let r3 = h11(c * 5.3 + seed + 4.0);
        let half = w * (0.30 + 0.28 * r2);
        let cx = (c + 0.5) * w + (r3 - 0.5) * w * 0.3;
        let hill = exp(-pow((cx - 0.15) / 0.55, 2.0));   // downtown is tallest in the middle
        let h = base + tall * (0.18 + 0.82 * r * r) * (0.35 + 0.65 * hill);
        let step_y = h * (0.72 + 0.2 * r3);
        let hw = select(half, half * (0.55 + 0.3 * r2), y > step_y && r3 > 0.35);
        let dx = abs(x - cx) - hw;
        var a = clamp(0.5 - dx / px, 0.0, 1.0) * clamp(0.5 - (y - h) / px, 0.0, 1.0);
        if (r > 0.62) { a = max(a, clamp(0.5 - (abs(x - cx) - w * 0.012) / px, 0.0, 1.0) * clamp(0.5 - (y - h - tall * 0.16 * r2) / px, 0.0, 1.0)); }
        if (a <= 0.0) { continue; }
        let side = clamp((x - cx) / hw * 0.5 + 0.5, 0.0, 1.0);
        var col = mix(body * 0.75, body * 1.35 + glow * 0.05, side) + glow * 0.10 * exp(-y * 5.0);
        let g = vec2<f32>(w * 0.085, w * 0.12);
        let q = vec2<f32>(x - cx, y) / g; let id = floor(q); let f = fract(q);
        let on = h21(id + vec2<f32>(c * 17.0, seed)); let tw = h21(id * 1.3 + vec2<f32>(c, seed + 2.0));
        let blink = step(0.985, tw) * step(0.5, fract(time * 0.05 + tw * 40.0));
        let soft = smoothstep(0.0, 0.25, px / g.x);
        let win = mix(step(0.24, f.x) * step(f.x, 0.80) * step(0.28, f.y) * step(f.y, 0.76), 0.30, soft);
        if (y < h - g.y && dx < -g.x * 0.3 && on > 1.0 - lit) {
            let warm = mix(vec3<f32>(1.0, 0.78, 0.46), vec3<f32>(0.62, 0.85, 1.0), step(0.72, tw));
            col = col + warm * win * (0.35 + 0.65 * h11(on * 91.0)) * (1.0 - blink) * 0.85;
        }
        if (r > 0.62) { let b = length(vec2<f32>(x - cx, y - h - tall * 0.16 * r2)); col = col + vec3<f32>(1.0, 0.12, 0.10) * smoothstep(px * 2.5 + 0.002, 0.0, b) * (0.5 + 0.5 * sin(time * 2.0 + r * 20.0)); }
        out = vec4<f32>(mix(out.rgb, col, a), max(out.a, a));
    }
    return out;
}
fn palm(p: vec2<f32>, s: f32, lean: f32, time: f32, px: f32) -> f32 {   // cover of a palm standing at the origin
    let y = p.y / s;
    if (y < -0.02 || y > 1.35 || abs(p.x) > s * 0.75) { return 0.0; }
    let bend = lean * y * y * 0.22;
    var a = clamp(0.5 - (abs(p.x / s - bend) - 0.013 * (1.25 - 0.5 * y)) * s / px, 0.0, 1.0) * step(y, 1.0);
    let q = vec2<f32>(p.x / s - lean * 0.22, y - 1.0);
    for (var i = 0; i < 11; i = i + 1) {
        let fi = f32(i) - 5.0;
        let an = fi * 0.34 + sin(time * 0.6 + f32(i)) * 0.025 + lean * 0.10 + 0.07 * sin(f32(i) * 5.1);
        let d = vec2<f32>(sin(an), cos(an));
        let len = 0.36 + 0.07 * sin(f32(i) * 2.3 + 1.0);
        let hang = 0.34 * (0.4 + 0.12 * abs(fi));
        var u = clamp(dot(q, d) / len, 0.0, 1.0);   // the nearest point of a rib that hangs: a few steps are enough
        for (var k = 0; k < 4; k = k + 1) { u = clamp(dot(q + vec2<f32>(0.0, hang * u * u), d) / len, 0.0, 1.0); }
        let e = q - d * u * len + vec2<f32>(0.0, hang * u * u);
        let l = length(e);
        // a rib with leaflets that lean towards the tip and hang down
        let leaf = abs(fract(u * 21.0 - l * 16.0 + sin(time + f32(i)) * 0.05) - 0.5) * 2.0;
        let reach = 0.062 * pow(sin(3.14159 * clamp(u * 0.93 + 0.07, 0.0, 1.0)), 0.8) * select(1.0, 0.6, e.y > 0.0);
        let th = max(0.0045 * (1.2 - u), reach * smoothstep(0.02, 0.75, leaf));
        a = max(a, clamp(0.5 - (l - th) * s / px, 0.0, 1.0));
    }
    return a;
}
fn city(x: f32, y: f32, px: f32, time: f32, m: vec2<f32>, seed: f32, s: Sky) -> vec3<f32> {   // y: 0 at the shore, up positive
    let v = clamp(y / 0.74, 0.0, 1.0);
    var c = mix(s.low, s.mid, smoothstep(0.0, 0.42, v));
    c = mix(c, s.top, smoothstep(0.28, 0.95, v));
    // the sun, half gone behind the hills
    let sp = vec2<f32>(x - 0.42 + m.x * 0.006, y - 0.155);
    let sd = length(sp);
    c = c + s.sun * exp(-sd * 5.5) * 0.55 + s.low * exp(-sd * 2.2) * 0.22;
    c = mix(c, s.sun * 1.08, smoothstep(0.092 + px, 0.092 - px, sd));
    // thin clouds, lit from below
    let cl = fbm(vec2<f32>(x * 1.6 + time * 0.006, y * 7.5 + seed)) - 0.52;
    c = mix(c, mix(s.mid * 0.8, s.low, 0.55 + 0.45 * exp(-y * 5.0)) * 1.05, clamp(cl * 3.2, 0.0, 0.55) * smoothstep(0.04, 0.2, y) * smoothstep(0.75, 0.3, y));
    let sg = floor(vec2<f32>(x, y) * 95.0); let sr = h21(sg + seed);
    let sf = length(fract(vec2<f32>(x, y) * 95.0) - 0.5 - (vec2<f32>(h11(sr * 9.0), h11(sr * 7.0)) - 0.5) * 0.6);
    let night = 1.0 - smoothstep(0.12, 0.40, s.top.z);
    c = c + night * vec3<f32>(0.9, 0.95, 1.0) * step(0.975, sr) * smoothstep(0.13, 0.02, sf) * smoothstep(0.25, 0.7, y) * (0.55 + 0.45 * sin(time * (0.6 + sr) + sr * 60.0));
    // hills with their streets
    let hx = x + m.x * 0.010;
    let hy = 0.085 + 0.09 * fbm(vec2<f32>(hx * 1.9 + seed, 2.0)) + 0.03 * sin(hx * 2.0 + 1.0);
    let hill = mix(s.mid * 0.42, s.low * 0.40, exp(-y * 9.0));
    let ha = clamp(0.5 - (y - hy) / px, 0.0, 1.0);
    let lg = floor(vec2<f32>(hx, y * 1.6) * 170.0); let lr = h21(lg);
    let hl = step(0.93, lr) * smoothstep(0.5, 0.15, length(fract(vec2<f32>(hx, y * 1.6) * 170.0) - 0.5)) * smoothstep(hy, hy * 0.35, y);
    c = mix(c, hill + vec3<f32>(1.0, 0.72, 0.42) * hl * 0.55 * night, ha);
    // three rows of towers, each darker and closer
    var tw = towers(hx * 1.0 + m.x * 0.014, y, px, 0.052, 0.045, 0.30, seed + 11.0, time, mix(s.mid, s.low, 0.35) * 0.42, s.low, 0.30 * night);
    c = mix(c, tw.rgb, tw.a);
    c = mix(c, s.low * 0.75 + s.mid * 0.2, 0.20 * exp(-y * 14.0));
    tw = towers(x + m.x * 0.024 + 3.0, y, px, 0.075, 0.035, 0.27, seed + 47.0, time, s.mid * 0.24 + vec3<f32>(0.012, 0.012, 0.03), s.low, 0.36 * night);
    c = mix(c, tw.rgb, tw.a);
    tw = towers(x + m.x * 0.040 + 7.0, y, px, 0.105, 0.030, 0.105, seed + 83.0, time, s.top * 0.55 + vec3<f32>(0.006, 0.006, 0.016), s.low, 0.30 * night);
    c = mix(c, tw.rgb, tw.a);
    return c;
}
fn scene(uv: vec2<f32>, size: vec2<f32>, time: f32, m: vec2<f32>, tint: f32, seed: f32) -> vec3<f32> {
    let s = sky_of(tint);
    let asp = size.x / size.y;
    let px = 1.0 / size.y;
    let x = (uv.x - 0.5) * asp;
    let shore = 0.24 + m.y * 0.004;
    let y = 1.0 - uv.y - shore;
    var c: vec3<f32>;
    if (y >= 0.0) { c = city(x, y, px, time, m, seed, s); }
    else {   // the bay
        let d = -y / shore;
        let wob = (noise(vec2<f32>(x * 26.0 / (0.25 + d), d * 46.0 - time * 0.9)) - 0.5) * (0.004 + 0.030 * d);
        let ry = -y * (1.0 + 0.4 * d) + (noise(vec2<f32>(x * 9.0, d * 60.0 - time * 1.4)) - 0.5) * 0.05 * d;
        c = city(x + wob, max(ry, 0.001), px * 2.5, time, m, seed, s) * mix(0.62, 0.30, d);
        c = mix(c, s.top * 0.65, 0.25 + 0.42 * d);
        let gl = noise(vec2<f32>(x * 60.0, d * 90.0 - time * 1.2));
        c = c + s.sun * smoothstep(0.74, 0.95, gl) * exp(-abs(x - 0.42) * 7.0) * 0.40 * (1.0 - d * 0.6);
    }
    // the promenade and its palms
    let fx = x + m.x * 0.085; let fy = 1.0 - uv.y + m.y * 0.010;
    let ground = 0.050 + 0.004 * sin(fx * 3.0);
    let dark = s.top * 0.35;
    var pa = 0.0;
    let edge = asp * 0.5;
    pa = max(pa, palm(vec2<f32>(fx + edge - 0.13, fy - ground), 0.60, 0.7, time, px));
    pa = max(pa, palm(vec2<f32>(fx + edge - 0.31, fy - ground), 0.42, -0.5, time + 3.0, px));
    pa = max(pa, palm(vec2<f32>(fx - edge + 0.12, fy - ground), 0.66, -0.8, time + 5.0, px));
    pa = max(pa, palm(vec2<f32>(fx - edge + 0.36, fy - ground), 0.40, 0.4, time + 8.0, px));
    pa = max(pa, clamp(0.5 - (fy - ground) / px, 0.0, 1.0));
    c = mix(c, dark, pa);
    // grain hides the bands of the gradients
    return c + (h21(uv * size + fract(time)) - 0.5) / 160.0;
}

const TAU: f32 = 6.28318530718;

// ---- a character without a photo: head and shoulders in flat colours, lit from one side by the city
fn smin(a: f32, b: f32, k: f32) -> f32 { let h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
fn sd_ell(p: vec2<f32>, r: vec2<f32>) -> f32 { let k0 = length(p / r); let k1 = length(p / (r * r)); return k0 * (k0 - 1.0) / max(k1, 0.0001); }
fn bust_part(q: vec2<f32>, part: i32, fem: f32, style: i32) -> f32 {
    let m = vec2<f32>(abs(q.x), q.y);
    if (part == 0) {   // the jacket
        let w = mix(0.335, 0.265, fem);
        let body = sd_rrect(m, vec2<f32>(0.0, -0.02), vec2<f32>(w, 0.27), 0.15);
        let neck = sd_seg(m, vec2<f32>(0.0, 0.1), vec2<f32>(0.0, 0.29)) - mix(0.085, 0.066, fem);
        return smin(body, neck, 0.13);
    }
    if (part == 1) { return sd_seg(q, vec2<f32>(0.0, 0.16), vec2<f32>(0.0, 0.45)) - mix(0.066, 0.050, fem); }
    if (part == 2) {   // the face
        let head = sd_ell(q - vec2<f32>(0.0, 0.615), vec2<f32>(mix(0.118, 0.110, fem), 0.140));
        let jaw = sd_ell(q - vec2<f32>(0.0, 0.535), vec2<f32>(mix(0.092, 0.076, fem), 0.098));
        let ear = sd_ell(m - vec2<f32>(mix(0.121, 0.112, fem), 0.585), vec2<f32>(0.019, 0.032));
        return min(smin(head, jaw, 0.05), ear);
    }
    if (part == 3) {   // hair in front
        let cap = sd_ell(q - vec2<f32>(0.0, 0.650), vec2<f32>(mix(0.133, 0.130, fem), 0.128));
        if (style == 3) { let brim = sd_rrect(q, vec2<f32>(0.055, 0.655), vec2<f32>(0.125, 0.014), 0.014); return min(max(cap - 0.006, 0.648 - q.y), brim); }
        let part_x = select(0.03, -0.045, style == 1);
        let face = sd_ell(q - vec2<f32>(part_x, 0.555), vec2<f32>(0.112, mix(0.142, 0.150, fem)));
        var h = max(cap, -face);
        if (style == 2) { h = min(h, sd_ell(q - vec2<f32>(0.02, 0.800), vec2<f32>(0.058, 0.050))); }
        if (fem < 0.5) { h = max(h, 0.585 - q.y); }
        return h;
    }
    // long hair behind
    if (fem > 0.5 && style != 2) { let l = select(0.17, 0.25, style == 1); return smin(sd_ell(q - vec2<f32>(0.0, 0.640), vec2<f32>(0.142, 0.140)), sd_rrect(m, vec2<f32>(0.0, 0.62 - l), vec2<f32>(0.142, l), 0.075), 0.03); }
    return 1.0;
}
fn bust(uv: vec2<f32>, size: vec2<f32>, fem: f32, style: i32, skin: f32, hair: vec3<f32>, hue: vec3<f32>, cloth: vec3<f32>) -> vec4<f32> {
    let q = vec2<f32>((uv.x - 0.5) * size.x / size.y, 1.0 - uv.y) * 1.02;
    let px = 1.02 / size.y;
    let tone = mix(vec3<f32>(0.33, 0.20, 0.14), vec3<f32>(0.83, 0.60, 0.48), skin);
    var out = vec4<f32>(0.0);
    var order = array<i32, 5>(4, 1, 0, 2, 3);
    for (var i = 0; i < 5; i = i + 1) {
        let part = order[i];
        let d = bust_part(q, part, fem, style);
        let c = clamp(0.5 - d / px, 0.0, 1.0);
        if (c <= 0.0) { continue; }
        let e = 0.004;
        let g = vec2<f32>(bust_part(q + vec2<f32>(e, 0.0), part, fem, style) - d, bust_part(q + vec2<f32>(0.0, e), part, fem, style) - d) / e;
        let n = g / max(length(g), 0.001);
        var base = tone;
        if (part == 0) { base = cloth; }
        if (part >= 3) { base = hair; }
        if (part == 4) { base = hair * 0.6; }
        // a hard shadow down one side, as on a loading screen's drawing
        let split = smoothstep(-px, px, q.x - 0.012 + 0.05 * sin((q.y - 0.52) * 9.0) * select(0.35, 1.0, part == 0));
        var col = base * mix(0.34, 0.66, split) * mix(vec3<f32>(0.78, 0.74, 1.0), vec3<f32>(1.0), split);
        if (part == 1) { col = col * mix(0.42, 0.85, smoothstep(0.47, 0.34, q.y)); }   // under the chin
        if (part == 0) {   // the shirt in the opening, the lapels
            let v = abs(q.x) - (q.y - 0.02) * 0.34;
            let open = smoothstep(px, -px, v);
            col = mix(col, mix(vec3<f32>(0.26, 0.25, 0.31), vec3<f32>(0.60, 0.58, 0.64), split), open);
            let neck = smoothstep(-px, px, q.y - 0.265 - abs(q.x) * abs(q.x) * 6.0) * open;
            col = mix(col, tone * mix(0.24, 0.5, split), neck);
            col = col * (1.0 - 0.35 * smoothstep(0.012, 0.004, abs(v - 0.012)) * (1.0 - open));
        }
        if (part == 3 && style != 3) { col = col + hair * 0.25 * smoothstep(0.4, 1.0, sin(q.x * 150.0 + q.y * 38.0)) * split; }
        let rim = smoothstep(-0.020, -0.002, d) * smoothstep(0.15, 0.95, dot(n, normalize(vec2<f32>(0.85, 0.42))));
        col = col + hue * rim * 0.95;
        let back = smoothstep(-0.012, -0.001, d) * smoothstep(0.2, 1.0, dot(n, normalize(vec2<f32>(-0.95, 0.25))));
        col = col + vec3<f32>(0.32, 0.30, 0.62) * back * 0.55;
        out = vec4<f32>(mix(out.rgb, col, c), max(out.a, c));
    }
    return out;
}
@fragment
fn fs(i: VOut) -> @location(0) vec4<f32> {
    let kind = i32(i.p2.x + 0.5);
    let p = i.px;
    var col = i.col0;
    var a = 1.0;
    if (kind == 0) {
        let half = i.rect.zw * 0.5;
        let ctr = i.rect.xy + half;
        let r = min(i.p0.x, min(half.x, half.y));
        let d = sd_rrect(p, ctr, half, r);
        if (i.p0.z > 0.0) {
            a = cov(abs(d + i.p0.z * 0.5) - i.p0.z * 0.5);
        } else if (i.p0.y > 0.0) {
            a = 1.0 - smoothstep(-i.p0.y, i.p0.y, d);
        } else {
            a = cov(d);
        }
        let gm = i32(i.p2.z + 0.5);
        if (gm == 1) {
            col = mix(i.col0, i.col1, clamp((p.y - i.rect.y) / max(i.rect.w, 1.0), 0.0, 1.0));
        } else if (gm == 2) {
            col = mix(i.col0, i.col1, clamp((p.x - i.rect.x) / max(i.rect.z, 1.0), 0.0, 1.0));
        }
    } else if (kind == 1) {
        let c = i.p0.xy;
        let R = i.p0.z;
        let t = i.p0.w;
        let st = i.p1.x;
        let sw = i.p1.y;
        let q = p - c;
        var ang = atan2(q.x, -q.y);
        if (ang < 0.0) { ang = ang + TAU; }
        var rel = ang - st;
        rel = rel - floor(rel / TAU) * TAU;
        var d = 0.0;
        if (sw >= TAU - 0.0001 || rel <= sw) {
            d = abs(length(q) - R) - t * 0.5;
        } else {
            let e0 = c + R * vec2<f32>(sin(st), -cos(st));
            let e1 = c + R * vec2<f32>(sin(st + sw), -cos(st + sw));
            d = min(length(p - e0), length(p - e1)) - t * 0.5;
        }
        a = cov(d);
    } else if (kind == 2) {
        a = cov(sd_seg(p, i.p0.xy, i.p0.zw) - i.p1.x * 0.5);
    } else if (kind == 3) {
        a = cov(sd_tri(p, i.p0.xy, i.p0.zw, i.p1.xy) - i.p1.z);
    } else if (kind == 4) {
        let cv = textureSampleLevel(atlas_t, samp, i.tuv, 0.0).r;
        // slight gamma boost so light text on dark backgrounds is not too thin
        a = pow(cv, 0.85);
    } else if (kind == 5) {
        let half = i.rect.zw * 0.5;
        let ctr = i.rect.xy + half;
        let t = textureSampleLevel(img_t, samp, i.tuv, 0.0);
        col = vec4<f32>(t.rgb, t.a * i.col0.a);
        a = cov(sd_rrect(p, ctr, half, min(i.p0.x, min(half.x, half.y))));
    } else if (kind == 6) {
        let d1 = length(p - i.p0.xy) - i.p0.z;
        let d2 = length(p - (i.p0.xy + i.p1.xy)) - i.p0.w;
        a = cov(max(d1, -d2));
    } else if (kind == 7) {
        let half = i.rect.zw * 0.5;
        col = vec4<f32>(scene((p - i.rect.xy) / i.rect.zw, i.rect.zw, i.p0.y, i.p0.zw, i.p1.x, i.p1.y), i.col0.a);
        a = cov(sd_rrect(p, i.rect.xy + half, half, min(i.p0.x, min(half.x, half.y))));
    }
    if (kind == 8) {
        let b = bust((p - i.rect.xy) / i.rect.zw, i.rect.zw, i.p0.x, i32(i.p0.y + 0.5), i.p0.z, i.col1.rgb, i.col0.rgb, i.p1.xyz);
        col = vec4<f32>(b.rgb, i.col0.a);
        a = b.a;
    }
    if (i.clip.z > 0.0) {
        let h = i.clip.zw * 0.5;
        a = a * cov(sd_rrect(p, i.clip.xy + h, h, min(i.p2.y, min(h.x, h.y))));
    }
    let fa = col.a * a;
    return vec4<f32>(col.rgb * fa, fa);
}
