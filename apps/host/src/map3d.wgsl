// GodEye's 3D map (map3d.rs). The look is the page's (godeye/frontend/map3d.js): Lambert + sky light dimmed by the game's
// baked occlusion, a sun with shadows up close, the neutral tone curve, and colours written ready for the screen.
struct U {
    vp: mat4x4f, svp: mat4x4f,
    eye: vec4f,      // w: exposure
    sun_dir: vec4f,  // w: shadows on
    sun: vec4f,      // w: how far a surface looks for its shadow along its normal
    hemi: vec4f,     // w: the windows' glow
    ground: vec4f,   // w: there is a coast map
    fog: vec4f,      // near, far, HD cells in, shine of the water
    hor: vec4f, top: vec4f,
    skycol: vec4f,   // w: light on the sea
    water: vec4f, coast: vec4f,
    right: vec4f, up: vec4f, fwd: vec4f,
    hd: array<vec4f, 4>,
}
@group(0) @binding(0) var<uniform> u: U;
@group(0) @binding(1) var smp: sampler;
@group(1) @binding(0) var tex: texture_2d<f32>;
@group(2) @binding(0) var shadow_map: texture_depth_2d;
@group(2) @binding(1) var shadow_smp: sampler_comparison;
@group(2) @binding(2) var coast_map: texture_2d<f32>;
@group(2) @binding(3) var clamp_smp: sampler;

struct VI {
    @location(0) p: vec4f, @location(1) uv: vec2f, @location(2) n: vec4f,
    @location(3) q: vec4f, @location(4) t: vec4f, @location(5) o: vec4f, @location(6) s: vec4f, @location(7) c: vec4f,
}
struct VO { @builtin(position) pos: vec4f, @location(0) uv: vec2f, @location(1) n: vec3f, @location(2) w: vec4f, @location(3) @interpolate(flat) c: vec4f, @location(4) @interpolate(flat) flag: f32 }
fn rot(q: vec4f, v: vec3f) -> vec3f { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
@vertex fn vs(i: VI) -> VO {
    var o: VO;
    let w = i.t.xyz + rot(i.q, i.o.xyz + i.p.xyz * i.s.xyz);
    o.pos = u.vp * vec4f(w, 1.0);
    o.uv = i.uv; o.n = rot(i.q, i.n.xyz); o.w = vec4f(w, i.p.w); o.c = i.c; o.flag = i.t.w;
    return o;
}
@vertex fn vs_shadow(i: VI) -> VO {
    var o: VO;
    let w = i.t.xyz + rot(i.q, i.o.xyz + i.p.xyz * i.s.xyz);
    o.pos = u.svp * vec4f(w, 1.0);
    o.uv = i.uv; o.n = vec3f(0.0, 0.0, 1.0); o.w = vec4f(w, 1.0); o.c = i.c; o.flag = i.t.w;
    return o;
}
// a far model gives way inside a loaded HD cell; an HD cell draws only inside its own square
fn cut(i: VO) {
    if (i.flag == 1.0) {
        for (var k = 0; k < i32(u.fog.z); k++) { let r = u.hd[k]; if (i.w.x >= r.x && i.w.x < r.z && i.w.y >= r.y && i.w.y < r.w) { discard; } }
    } else if (i.flag == 2.0) { if (i.w.x < i.c.x || i.w.x >= i.c.z || i.w.y < i.c.y || i.w.y >= i.c.w) { discard; } }
}
@fragment fn fs_shadow(i: VO) { let a = textureSample(tex, smp, i.uv).a; cut(i); if (a < 0.5) { discard; } }
@fragment fn fs_shadow_clip(i: VO) { cut(i); }

fn srgb(c: vec3f) -> vec3f { let x = clamp(c, vec3f(0.0), vec3f(1.0)); return select(1.055 * pow(x, vec3f(1.0 / 2.4)) - 0.055, x * 12.92, x < vec3f(0.0031308)); }
fn linear(c: vec3f) -> vec3f { return select(pow((c + 0.055) / 1.055, vec3f(2.4)), c / 12.92, c < vec3f(0.04045)); }
fn neutral(c0: vec3f) -> vec3f {
    var c = c0 * u.eye.w;
    let x = min(c.r, min(c.g, c.b));
    c -= select(0.04, x - 6.25 * x * x, x < 0.08);
    let peak = max(c.r, max(c.g, c.b));
    if (peak < 0.76) { return c; }
    let np = 1.0 - 0.24 * 0.24 / (peak + 0.24 - 0.76);
    c *= np / peak;
    return mix(c, vec3f(np), 1.0 - 1.0 / (0.15 * (peak - np) + 1.0));
}
fn show(c: vec3f) -> vec3f { return srgb(neutral(c)); }
fn haze(w: vec3f) -> f32 { return smoothstep(u.fog.x, u.fog.y, dot(w - u.eye.xyz, u.fwd.xyz)); }
fn done(c: vec3f, w: vec3f) -> vec3f { return mix(show(c), show(linear(u.hor.rgb)), haze(w)); }
fn lit_by_sun(w: vec3f, n: vec3f) -> f32 {
    if (u.sun_dir.w < 0.5) { return 1.0; }
    let p = u.svp * vec4f(w + n * u.sun.w, 1.0);
    let q = vec2f(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    let e = max(abs(p.x), abs(p.y));
    var s = 0.0;
    for (var y = -2; y <= 2; y++) { for (var x = -2; x <= 2; x++) { s += textureSampleCompareLevel(shadow_map, shadow_smp, q + vec2f(f32(x), f32(y)) / 4096.0, p.z - 0.00006); } }
    return mix(s / 25.0, 1.0, smoothstep(0.88, 0.98, e));
}
fn light(c: vec3f, n: vec3f, w: vec3f, ao: f32) -> vec3f {
    let d = max(dot(n, u.sun_dir.xyz), 0.0);
    var sh = 1.0;
    if (d > 0.0) { sh = lit_by_sun(w, n); }
    return c * (u.sun.rgb * d * sh + mix(u.ground.rgb, u.hemi.rgb, 0.5 * n.z + 0.5) * mix(0.28, 1.0, ao)) * 0.31831;
}
fn shine(n: vec3f, w: vec3f, spec: vec3f, power: f32) -> vec3f {
    let v = normalize(u.eye.xyz - w); let h = normalize(v + u.sun_dir.xyz);
    let f = spec + (1.0 - spec) * pow(1.0 - clamp(dot(v, h), 0.0, 1.0), 5.0);
    return u.sun.rgb * max(dot(n, u.sun_dir.xyz), 0.0) * f * 0.25 * 0.31831 * (power * 0.5 + 1.0) * pow(max(dot(n, h), 0.0), power);
}
fn face(i: VO, front: bool) -> vec3f { let n = normalize(i.n); return select(-n, n, front); }
fn tint(i: VO) -> vec3f { return select(i.c.rgb, vec3f(1.0), i.flag == 2.0); }

@fragment fn fs(i: VO, @builtin(front_facing) f: bool) -> @location(0) vec4f { let t = textureSample(tex, smp, i.uv); return vec4f(done(light(t.rgb * tint(i), face(i, f), i.w.xyz, i.w.w), i.w.xyz), 1.0); }
@fragment fn fs_clip(i: VO, @builtin(front_facing) f: bool) -> @location(0) vec4f { let t = textureSample(tex, smp, i.uv); cut(i); return vec4f(done(light(t.rgb * tint(i), face(i, f), i.w.xyz, i.w.w), i.w.xyz), 1.0); }
@fragment fn fs_cut(i: VO, @builtin(front_facing) f: bool) -> @location(0) vec4f {
    let t = textureSample(tex, smp, i.uv);
    let a = smoothstep(0.5, 0.5 + max(fwidth(t.a), 0.001), t.a);
    cut(i);
    if (a <= 0.0) { discard; }
    return vec4f(done(light(t.rgb * tint(i), face(i, f), i.w.xyz, i.w.w), i.w.xyz), a);
}
@fragment fn fs_paint(i: VO, @builtin(front_facing) f: bool) -> @location(0) vec4f {   // a car's paint: its colour, the sun on it and the sky at its edges
    let t = textureSample(tex, smp, i.uv); let n = face(i, f); let v = normalize(u.eye.xyz - i.w.xyz);
    let fr = 0.04 + 0.5 * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 4.0);
    let c = light(t.rgb * i.c.rgb, n, i.w.xyz, i.w.w) + shine(n, i.w.xyz, vec3f(0.12), 90.0);
    return vec4f(done(mix(c, u.skycol.rgb * (0.35 + 0.65 * clamp(n.z, 0.0, 1.0)), fr), i.w.xyz), 1.0);
}
@fragment fn fs_light(i: VO) -> @location(0) vec4f { return vec4f(done(textureSample(tex, smp, i.uv).rgb, i.w.xyz), 1.0); }
@fragment fn fs_emit(i: VO) -> @location(0) vec4f { let t = textureSample(tex, smp, i.uv); cut(i); return vec4f(show(t.rgb * vec3f(1.0, 0.7605, 0.4342)), u.hemi.w * (1.0 - haze(i.w.xyz))); }
@fragment fn fs_glass(i: VO, @builtin(front_facing) f: bool) -> @location(0) vec4f {
    let t = textureSample(tex, smp, i.uv); cut(i);
    let n = face(i, f);
    return vec4f(done(light(t.rgb * vec3f(0.3467, 0.5029, 0.6038), n, i.w.xyz, i.w.w) + shine(n, i.w.xyz, vec3f(0.246, 0.319, 0.402), 80.0), i.w.xyz), 0.45);
}

// ---- the sky
struct SO { @builtin(position) pos: vec4f, @location(0) xy: vec2f }
@vertex fn vs_sky(@builtin(vertex_index) k: u32) -> SO { var o: SO; let p = vec2f(f32((k << 1u) & 2u), f32(k & 2u)) * 2.0 - 1.0; o.pos = vec4f(p, 0.0, 1.0); o.xy = p; return o; }
@fragment fn fs_sky(i: SO) -> @location(0) vec4f {
    let d = normalize(u.fwd.xyz + u.right.xyz * i.xy.x + u.up.xyz * i.xy.y);
    let y = 0.5 - asin(clamp(d.z, -1.0, 1.0)) * 0.31831;
    var c = u.hor.rgb;
    let m = mix(u.top.rgb, u.hor.rgb, 0.45);
    if (y < 0.3) { c = mix(u.top.rgb, m, y / 0.3); } else if (y < 0.47) { c = mix(m, u.hor.rgb, (y - 0.3) / 0.17); }
    let a = max(dot(d, u.sun_dir.xyz), 0.0);
    let sun = u.sun.rgb * (pow(a, 24.0) * 0.05 + pow(a, 400.0) * 0.18 + smoothstep(0.99985, 0.99993, a) * 1.6) * u.top.w * smoothstep(-0.02, 0.05, d.z);
    return vec4f(show(linear(c) + sun), 1.0);
}

// ---- the water: shallows and depths from the coast map, small waves that catch the sun, the sky mirrored at a low angle, foam on the shore
fn wh(p: vec2f) -> f32 { var q = fract(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
fn wn(p: vec2f) -> f32 { let i = floor(p); var f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(wh(i), wh(i + vec2f(1.0, 0.0)), f.x), mix(wh(i + vec2f(0.0, 1.0)), wh(i + vec2f(1.0, 1.0)), f.x), f.y); }
fn wave(p: vec2f, w: f32) -> f32 {
    return wn(p * 0.012 + 7.0) * 9.0 * (1.0 - smoothstep(20.0, 80.0, w)) + wn(vec2f(p.x * 0.05 + p.y * 0.02, p.y * 0.07) + 3.0) * 1.6 * (1.0 - smoothstep(4.0, 12.0, w)) + wn(vec2f(p.x * 0.24 - p.y * 0.1, p.y * 0.3)) * 0.34 * (1.0 - smoothstep(0.8, 3.0, w));
}
fn water(base: vec3f, w: vec3f, px: f32, foam: f32, shiny: vec3f) -> vec3f {
    let s = max(0.35, px);
    let h = wave(w.xy, px);
    let n = normalize(vec3f(-(wave(w.xy + vec2f(s, 0.0), px) - h) / s * 0.55, -(wave(w.xy + vec2f(0.0, s), px) - h) / s * 0.55, 1.0));
    let v = normalize(u.eye.xyz - w);
    let d = max(dot(n, u.sun_dir.xyz), 0.0);
    var c = base * (u.sun.rgb * d + mix(u.ground.rgb, u.hemi.rgb, 0.5 * n.z + 0.5)) * 0.31831 + shine(n, w, shiny * u.fog.w, 60.0);
    c = mix(c, u.skycol.rgb, (0.02 + 0.98 * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 5.0)) * 0.75);
    return mix(c, vec3f(0.75, 0.82, 0.84) * u.skycol.w, foam);
}
@fragment fn fs_water(i: VO) -> @location(0) vec4f {
    let px = max(length(dpdx(i.w.xy)), length(dpdy(i.w.xy)));
    return vec4f(done(water(u.water.rgb * (0.9 + 0.2 * wn(i.w.xy * 0.02)), i.w.xyz, px, 0.0, vec3f(0.159, 0.275, 0.392)), i.w.xyz), 0.85);
}
struct EO { @builtin(position) pos: vec4f, @location(0) w: vec2f }
@vertex fn vs_sea(@builtin(vertex_index) k: u32) -> EO {
    var c = array(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(-1.0, 1.0), vec2f(-1.0, 1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0));
    var o: EO; o.w = c[k] * 60000.0; o.pos = u.vp * vec4f(o.w, -0.3, 1.0); return o;
}
@fragment fn fs_sea(i: EO) -> @location(0) vec4f {
    let px = max(length(dpdx(i.w)), length(dpdy(i.w)));
    var d = 2000.0;
    let q = vec2f((i.w.x - u.coast.x) / u.coast.z, 1.0 - (i.w.y - u.coast.y) / u.coast.w);
    if (u.ground.w > 0.5 && all(q > vec2f(0.0)) && all(q < vec2f(1.0))) { let v = textureSampleLevel(coast_map, clamp_smp, q, 0.0).r; d = v * v * 2000.0; }
    d *= 0.75 + 0.5 * wn(i.w * 0.006);
    var c = mix(vec3f(0.06, 0.2, 0.2), vec3f(0.018, 0.105, 0.145), smoothstep(0.0, 80.0, d));
    c = mix(c, vec3f(0.008, 0.055, 0.1), smoothstep(60.0, 380.0, d));
    c = mix(c, vec3f(0.005, 0.034, 0.072), smoothstep(350.0, 1700.0, d));
    c = mix(c, c * (0.82 + 0.36 * wn(i.w * 0.0013 + 20.0)), smoothstep(100.0, 900.0, d)) * u.skycol.w;
    let foam = (1.0 - smoothstep(3.0, 15.0, d)) * smoothstep(0.35, 0.75, wn(i.w * 0.11) * 0.6 + wn(i.w * 0.4) * 0.4) * (1.0 - smoothstep(2.0, 14.0, px)) * 0.55;
    let w = vec3f(i.w, -0.3);
    return vec4f(done(water(c, w, px, foam, vec3f(0.159, 0.275, 0.392)), w), 1.0);
}
