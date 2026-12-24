// GodEye 3D (Phase 11): the real map, streamed in tiles made from the player's own game files by tools/godeye-map
// (map3d). Far tiles hold the game's SLOD1 models; near the camera a tile swaps them for its LOD models. Players are
// drawn from the same telemetry as the 2D map (app.js globals: players, selected, colorOf, sampleAt).
import * as THREE from "./vendor/three/three.module.min.js";

const BASE = "data/map3d/";
let renderer, scene, camera, root, waterGroup, playerGroup, canvas, index = null, running = false;
const sunDir = new THREE.Vector3(-0.45, -0.3, 0.84).normalize();   // towards the sun (updateSky)
let hemi, sun, sky, skyCanvas, skyTex, seaMat, waterMat, maxAniso = 4;   // the light and sky follow the game's clock and weather
const emitMats = new Set();         // window lights: brighter at night, off in a blackout
const tiles = new Map();            // "x,y" -> {info, far, tree: {group, layer1: []} | null, near: group | null, loading}
const materials = new Map();        // tex key + kind -> material
const texCache = new Map();         // tex key -> its texture: a grey pixel until its pack arrives
const texFilled = new Set();        // tex keys whose real texture is in
const texLevel = new Map();         // tex key -> which file is in: 1 its big pack's (512 px), 2 its huge pack's (1024 px)
const hugeOwners = new Map();       // tex key -> the tiles whose huge pack holds it while they are close
const texUsers = new Map();         // tex key -> the materials drawing with it (a filled texture is a new object)
let s3tc = false;                   // the GPU takes BC1 as it is (and its sRGB form): no decoding, a quarter of the memory
const markers = new Map();          // player id -> {group, label}
const ver = () => (index?.built ? "?v=" + index.built : "");   // a new export never mixes with cached old tiles
const orbit = { tx: 0, ty: -900, tz: 30, dist: 5200, yaw: -0.35, pitch: 0.95 };
let lastStream = 0, inflight = 0;
// frames are drawn only when something changed (the camera, a tile, a texture, the sky, a player): a still view
// costs nothing, instead of thousands of draw calls 60 times a second
let dirty = true;
const redraw = () => { dirty = true; };

// ---------------------------------------------------------------- data
const HALF = (() => {   // half float -> float lookup for the UVs
  const t = new Float32Array(65536);
  for (let h = 0; h < 65536; h++) {
    const s = h & 0x8000 ? -1 : 1, e = (h >> 10) & 31, f = h & 1023;
    t[h] = e === 0 ? s * f * 2 ** -24 : e === 31 ? (f ? NaN : s * Infinity) : s * (1 + f / 1024) * 2 ** (e - 15);
  }
  return t;
})();

// one level of a BC1 texture (its blocks start at `at`) to RGBA
function decodeBC1(buf, at = 8, w = 0, h = 0) {
  const dv = new DataView(buf);
  if (!w) { w = dv.getUint16(0, true); h = dv.getUint16(2, true); }
  const out = new Uint8Array(w * h * 4);
  const bw = (w + 3) >> 2, bh = (h + 3) >> 2;
  const pal = new Uint8Array(16);
  for (let by = 0; by < bh; by++)
    for (let bx = 0; bx < bw; bx++) {
      const o = at + (by * bw + bx) * 8;
      const c0 = dv.getUint16(o, true), c1 = dv.getUint16(o + 2, true), bits = dv.getUint32(o + 4, true);
      const r0 = ((c0 >> 11) & 31) * 255 / 31, g0 = ((c0 >> 5) & 63) * 255 / 63, b0 = (c0 & 31) * 255 / 31;
      const r1 = ((c1 >> 11) & 31) * 255 / 31, g1 = ((c1 >> 5) & 63) * 255 / 63, b1 = (c1 & 31) * 255 / 31;
      pal.set([r0, g0, b0, 255, r1, g1, b1, 255]);
      if (c0 > c1) pal.set([(2 * r0 + r1) / 3, (2 * g0 + g1) / 3, (2 * b0 + b1) / 3, 255, (r0 + 2 * r1) / 3, (g0 + 2 * g1) / 3, (b0 + 2 * b1) / 3, 255], 8);
      else pal.set([(r0 + r1) / 2, (g0 + g1) / 2, (b0 + b1) / 2, 255, 0, 0, 0, 0], 8);
      for (let k = 0; k < 16; k++) {
        const x = bx * 4 + (k & 3), y = by * 4 + (k >> 2);
        if (x >= w || y >= h) continue;
        const p = ((bits >>> (k * 2)) & 3) * 4, q = (y * w + x) * 4;
        out[q] = pal[p]; out[q + 1] = pal[p + 1]; out[q + 2] = pal[p + 2]; out[q + 3] = pal[p + 3];
      }
    }
  return { w, h, data: out };
}

// a texture starts as a grey pixel; its tile's pack (or, for older exports, its own file) fills it in
function texture(key) {
  let t = texCache.get(key);
  if (t) return t;
  t = new THREE.DataTexture(new Uint8Array([150, 150, 150, 255]), 1, 1);
  t.needsUpdate = true;
  texCache.set(key, t);
  if (!index?.packs) fetch(BASE + "tex/" + key + ".bc1" + ver()).then((r) => (r.ok ? r.arrayBuffer() : null)).then((buf) => { if (buf) fillTexture(key, buf); }).catch(() => {});
  return t;
}

// A texture file: u16 width, u16 height, u8 has cut-out pixels, u8 levels (0 in exports before 2026-11-13: one level),
// u16 0, then BC1 blocks, each level after the other. With its levels and a GPU that takes S3TC it goes up as it is;
// otherwise the level of at most 256 px is decoded here and the GPU makes the smaller ones.
function fillTexture(key, buf) {
  const t = makeTexture(buf);
  const old = texCache.get(key);
  texCache.set(key, t);
  texFilled.add(key);
  for (const m of texUsers.get(key) ?? []) m.map = t;
  old?.dispose();
  redraw();
}
function makeTexture(buf) {
  const dv = new DataView(buf);
  const w = dv.getUint16(0, true), h = dv.getUint16(2, true), alpha = dv.getUint8(4), levels = dv.getUint8(5) || 1;
  const sizes = [];
  for (let i = 0, at = 8, lw = w, lh = h; i < levels; i++) {
    const len = ((lw + 3) >> 2) * ((lh + 3) >> 2) * 8;
    sizes.push({ at, len, w: lw, h: lh });
    at += len; lw = Math.max(1, lw >> 1); lh = Math.max(1, lh >> 1);
  }
  let t;
  if (s3tc && levels > 1) {
    const mips = sizes.map((l) => ({ data: new Uint8Array(buf, l.at, l.len), width: l.w, height: l.h }));
    t = new THREE.CompressedTexture(mips, w, h, alpha ? THREE.RGBA_S3TC_DXT1_Format : THREE.RGB_S3TC_DXT1_Format);
  } else {
    const l = sizes.find((x) => Math.max(x.w, x.h) <= 256) ?? sizes[0];
    const { data } = decodeBC1(buf, l.at, l.w, l.h);
    t = new THREE.DataTexture(data, l.w, l.h);
    t.generateMipmaps = true;
  }
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.magFilter = THREE.LinearFilter;
  t.minFilter = THREE.LinearMipmapLinearFilter;
  t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = maxAniso;
  t.needsUpdate = true;
  return t;
}

// a tile's texture pack: "GET1", u32 count, (u32 key, u32 length) per texture, then the BC1 files back to back.
// A tile has three: far (with its far file), near (with its near file: the textures the far pack lacks) and big, the
// larger files of everything the tile draws. Those take the place of the small ones when the camera is close, and only
// where the GPU keeps them compressed: decoded, a city of them would not fit a phone's memory (nor its data plan).
// The huge pack (2026-12-02) holds the 1024 px files for the tiles right under a low camera; they go back to the big
// pack's files when the camera leaves (four times the GPU memory each). `level` 0 small, 1 big, 2 huge; `only` limits
// a refill to some keys, and `down` lets a big file replace a huge one.
function fillPack(buf, level, only = null, down = false) {
  const dv = new DataView(buf);
  if (dv.getUint32(0, true) !== 0x31544547) throw new Error("not a GodEye texture pack");
  const n = dv.getUint32(4, true);
  const keys = [];
  let off = 8 + n * 8;
  for (let i = 0; i < n; i++) {
    const key = dv.getUint32(8 + i * 8, true).toString(16).padStart(8, "0"), len = dv.getUint32(12 + i * 8, true);
    const have = texLevel.get(key) ?? 0;
    const want = level === 0 ? !texFilled.has(key) : only ? only.has(key) && (down || have < level) : have < level;
    if (want) {
      fillTexture(key, buf.slice(off, off + len));
      if (level > 0) texLevel.set(key, level);
      keys.push(key);
    }
    off += len;
  }
  return keys;
}

async function loadPack(t, kind) {
  const flag = kind + "Tex";
  if (t[flag]) return;
  t[flag] = "loading";
  try {
    const r = await fetch(`${BASE}t_${t.info.x}_${t.info.y}.${kind}.tex${ver()}`);
    if (!r.ok) { t[flag] = r.status === 404 ? "none" : null; return; }   // not there: not asked for again
    const keys = fillPack(await r.arrayBuffer(), kind === "huge" ? 2 : kind === "big" ? 1 : 0);
    if (kind === "huge") {
      t.hugeKeys = keys;
      for (const k of keys) { if (!hugeOwners.has(k)) hugeOwners.set(k, new Set()); hugeOwners.get(k).add(t); }
      if (!t.hugeWanted) dropHuge(t);   // the camera left while it came
    }
    t[flag] = "done";
  } catch (e) { console.warn("pack", t.info.x, t.info.y, kind, e); t[flag] = null; }
}

// a tile left the close look: its 1024 px textures that no other close tile holds go back to the 512 px ones
async function dropHuge(t) {
  const keys = t.hugeKeys ?? [];
  t.hugeKeys = null; t.hugeTex = null;
  const back = new Set();
  for (const k of keys) {
    const o = hugeOwners.get(k);
    o?.delete(t);
    if (!o || o.size === 0) { hugeOwners.delete(k); back.add(k); }
  }
  if (!back.size) return;
  try {
    const r = await fetch(`${BASE}t_${t.info.x}_${t.info.y}.big.tex${ver()}`);
    if (r.ok) fillPack(await r.arrayBuffer(), 1, new Set([...back].filter((k) => !hugeOwners.has(k))), true);
  } catch (e) { console.warn("pack", t.info.x, t.info.y, "big again", e); }
}

// how a batch is drawn comes from its shader family (tools/godeye-map): solid, cut-out, decal, tree, glass, light
// panel or water. Older exports only say alpha or not.
function material(key, kind, scope = "map") {
  const hd = typeof scope === "object" ? scope : null;
  const cache = hd ? hd.materials : materials;
  const k = key + "|" + kind + (scope === "model" ? "|model" : "");
  let m = cache.get(k);
  if (m) return m;
  // where the clip applies: the map's LOD models give way inside the HD cells (not their trees: the cells leave out
  // the vegetation), an HD cell draws only inside its own square, the players' models are never cut
  const clip = hd ? "hd" : scope === "model" || kind === "tree" || kind === "water" || key === "@water" ? null : "lod";
  if (key === "@water" || kind === "water") m = waterMat;   // the game's own water surfaces (rivers, ponds, pools)
  else if (kind === "emit") {   // light panels laid over the walls: their black adds nothing, their windows glow
    m = new THREE.MeshBasicMaterial({ color: 0xffe2b0, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false, opacity: 0.1, side: THREE.DoubleSide });
    emitMats.add(m);
    withClip(m, clip, hd);
  } else if (kind === "light") {   // a vehicle's lamps: their own colours, never shaded
    m = new THREE.MeshBasicMaterial({ color: 0xffffff, side: THREE.DoubleSide });
  } else if (kind === "glass") {
    m = new THREE.MeshPhongMaterial({ color: 0x9fbccc, specular: 0x8899aa, shininess: 80, transparent: true, opacity: 0.45, depthWrite: false, side: THREE.DoubleSide });
    withClip(m, clip, hd);
  } else {
    m = new THREE.MeshLambertMaterial({ color: key ? 0xffffff : 0x9a9a92, side: THREE.DoubleSide });
    withSkyOcclusion(m, clip, hd);
    // shadows from the back faces only: with both sides in the shadow map every surface shaded itself and almost all
    // the ground came out in shadow (2026-12-03; the mean brightness of a sunny Little Seoul went from 22 to 45 of 255)
    m.shadowSide = THREE.BackSide;
    if (kind === "cut" || kind === "tree" || kind === "decal" || kind === "hair") { m.alphaTest = 0.5; m.alphaToCoverage = true; }
    // decals pulled towards the camera by the slope factor only: three.js flips its sign for a reversed depth buffer,
    // not the units'
    if (kind === "decal") { m.polygonOffset = true; m.polygonOffsetFactor = -2; m.polygonOffsetUnits = 0; }
  }
  if (hd) { if (key && key !== "@water" && kind !== "water") m.map = hd.tex.get(key) ?? null; }
  else if (key && key !== "@water" && kind !== "water") {
    m.map = texture(key);
    (texUsers.get(key) ?? texUsers.set(key, new Set()).get(key)).add(m);
  }
  cache.set(k, m);
  return m;
}

// The game's sky occlusion (2026-12-02): Rockstar bakes how much sky each vertex sees into the map's vertex colour,
// and the game dims its ambient light with it. Tiles carry it per vertex (attribute "ao", 1 where a file has none);
// here it scales the ambient (sky) light only, so street canyons, corners and the foot of walls darken while sunlit
// faces stay as they are. AO_MIN keeps fully occluded spots from going black (they still get light bounced around).
const AO_MIN = 0.28;
function withSkyOcclusion(m, clip = null, hd = null) {
  m.onBeforeCompile = (sh) => {
    sh.vertexShader = sh.vertexShader
      .replace("#include <common>", "#include <common>\nattribute float ao;\nvarying float vSkyAo;")
      .replace("#include <begin_vertex>", "#include <begin_vertex>\nvSkyAo = ao;");
    sh.fragmentShader = sh.fragmentShader
      .replace("#include <common>", "#include <common>\nvarying float vSkyAo;")
      .replace("#include <aomap_fragment>", `#include <aomap_fragment>\nreflectedLight.indirectDiffuse *= mix(${AO_MIN.toFixed(2)}, 1.0, vSkyAo);`);
    clipShader(sh, clip, hd);
  };
  m.customProgramCacheKey = () => "skyao|" + (clip ?? "");
}

// ---- the closest look: the game's full-detail models in 256 m cells (tools/godeye-map map3dhd, data/map3d/hd)
// Inside a loaded cell the LOD tiles give way (their fragments are dropped), and the cell's own models are drawn only
// inside its square: the two meet exactly at the cell's edge, whatever spans it.
const HD_MAX = 4;
const hdUniforms = { hdRects: { value: Array.from({ length: HD_MAX }, () => new THREE.Vector4()) }, hdCount: { value: 0 } };
function clipShader(sh, clip, hd) {
  if (!clip) return;
  sh.vertexShader = sh.vertexShader
    .replace("#include <common>", "#include <common>\nvarying vec2 vHdW;")
    .replace("#include <project_vertex>", "#include <project_vertex>\nvHdW = (modelMatrix * vec4(transformed, 1.0)).xy;");
  if (clip === "lod") {
    sh.uniforms.hdRects = hdUniforms.hdRects;
    sh.uniforms.hdCount = hdUniforms.hdCount;
    sh.fragmentShader = sh.fragmentShader
      .replace("#include <common>", `#include <common>\nvarying vec2 vHdW;\nuniform vec4 hdRects[${HD_MAX}];\nuniform int hdCount;`)
      .replace("void main() {", `void main() {\n  for (int i = 0; i < ${HD_MAX}; i++) { if (i >= hdCount) break; vec4 r = hdRects[i]; if (vHdW.x >= r.x && vHdW.x < r.z && vHdW.y >= r.y && vHdW.y < r.w) discard; }`);
  } else {
    sh.uniforms.hdOwn = { value: hd.rect };
    sh.fragmentShader = sh.fragmentShader
      .replace("#include <common>", "#include <common>\nvarying vec2 vHdW;\nuniform vec4 hdOwn;")
      .replace("void main() {", "void main() {\n  if (vHdW.x < hdOwn.x || vHdW.x >= hdOwn.z || vHdW.y < hdOwn.y || vHdW.y >= hdOwn.w) discard;");
  }
}
let hdIndex = null;              // "x,y" -> cell info, from hd/index.json (none: no HD layer exported)
const hdCells = new Map();         // "x,y" -> {info, rect, group, materials, tex, keys, state: "loading" | "ready"}
const hdTexShared = new Map();     // tex key -> {t, refs}: an HD texture, shared by the cells that use it
// the cells right round the point looked at, with the camera low: up to HD_MAX, the nearest first
function hdStream() {
  if (!hdIndex) return;
  const cx = orbit.tx, cy = orbit.ty, size = hdIndex.cell;
  const want = [];
  if (orbit.dist < 380) {
    const r = 170, x0 = Math.floor((cx - r) / size), x1 = Math.floor((cx + r) / size), y0 = Math.floor((cy - r) / size), y1 = Math.floor((cy + r) / size);
    for (let x = x0; x <= x1; x++)
      for (let y = y0; y <= y1; y++) {
        const info = hdIndex.cells.get(x + "," + y);
        if (!info) continue;
        const ex = Math.max(0, x * size - cx, cx - (x + 1) * size), ey = Math.max(0, y * size - cy, cy - (y + 1) * size);
        want.push([Math.hypot(ex, ey), x + "," + y, info]);
      }
    want.sort((a, b) => a[0] - b[0]);
    want.length = Math.min(want.length, HD_MAX);
  }
  const keep = new Set(want.map((w) => w[1]));
  // leaving: only past a margin (no flicker at a cell's edge), or for a nearer one when all slots are taken
  for (const [k, c] of hdCells) {
    const ex = Math.max(0, c.rect.x - cx, cx - c.rect.z), ey = Math.max(0, c.rect.y - cy, cy - c.rect.w);
    if (!keep.has(k) && (orbit.dist > 480 || Math.hypot(ex, ey) > 320 || hdCells.size > HD_MAX)) dropHdCell(k);
  }
  for (const [, k, info] of want) if (!hdCells.has(k) && hdCells.size < HD_MAX) loadHdCell(k, info);
}
function hdTexture(key) {
  const e = hdTexShared.get(key);
  if (e) { e.refs++; return e.p; }
  const entry = { refs: 1, t: null, p: null };
  entry.p = fetch(`${BASE}hd/tex/${key}.bc1${hdVer()}`).then((r) => (r.ok ? r.arrayBuffer() : null)).then((buf) => {
    if (buf) entry.t = makeTexture(buf);
    return entry.t;
  }).catch(() => null);
  hdTexShared.set(key, entry);
  return entry.p;
}
function hdTexRelease(key) {
  const e = hdTexShared.get(key);
  if (!e || --e.refs > 0) return;
  e.p.then((t) => t?.dispose());
  hdTexShared.delete(key);
}
const hdVer = () => (hdIndex?.built ? "?v=" + hdIndex.built : "");
async function loadHdCell(k, info) {
  const size = hdIndex.cell;
  const c = { info, rect: new THREE.Vector4(info.x * size, info.y * size, (info.x + 1) * size, (info.y + 1) * size), group: null, materials: new Map(), tex: new Map(), keys: [], state: "loading" };
  hdCells.set(k, c);
  try {
    const r = await fetch(`${BASE}hd/c_${info.x}_${info.y}.bin${hdVer()}`);
    if (!r.ok) throw new Error(r.status);
    const buf = await r.arrayBuffer();
    if (hdCells.get(k) !== c) return;   // dropped while it came
    // its textures first, so the cell swaps in whole instead of grey
    const head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 8, new DataView(buf).getUint32(4, true))));
    c.keys = [...new Set(head.batches.map((b) => b.tex).filter((t) => t && t !== "@water"))];
    const texs = [];
    for (let i = 0; i < c.keys.length; i += 12) texs.push(...(await Promise.all(c.keys.slice(i, i + 12).map(hdTexture))));
    c.keys.forEach((key, i) => { if (texs[i]) c.tex.set(key, texs[i]); });
    if (hdCells.get(k) !== c) { c.keys.forEach(hdTexRelease); return; }
    const parsed = parseTile(buf, c);
    c.group = parsed.group;
    c.group.traverse((o) => { if (o.isMesh) { o.castShadow = true; o.receiveShadow = true; } });
    root.add(c.group);
    c.state = "ready";
    hdRectsUpdate();
  } catch (e) {
    console.warn("hd cell", k, e);
    hdCells.delete(k);
    c.keys.forEach(hdTexRelease);
  }
}
function dropHdCell(k) {
  const c = hdCells.get(k);
  if (!c) return;
  hdCells.delete(k);
  if (c.group) { c.group.removeFromParent(); c.group.traverse((o) => o.geometry?.dispose()); }
  for (const m of c.materials.values()) m.dispose();
  if (c.state === "ready") c.keys.forEach(hdTexRelease);
  hdRectsUpdate();
}
function hdRectsUpdate() {
  let n = 0;
  for (const c of hdCells.values()) if (c.state === "ready" && n < HD_MAX) hdUniforms.hdRects.value[n++].copy(c.rect);
  hdUniforms.hdCount.value = n;
  redraw();
}

function withClip(m, clip, hd) {
  if (!clip) return;
  m.onBeforeCompile = (sh) => clipShader(sh, clip, hd);
  m.customProgramCacheKey = () => "clip|" + clip;
}

// one tile file -> a group of meshes (one per batch); `layer1` collects the meshes the near file replaces
function parseTile(buf, scope = "map") {
  const dv = new DataView(buf);
  if (dv.getUint32(0, true) !== 0x314d4547) throw new Error("not a GodEye tile");
  const hlen = dv.getUint32(4, true);
  const head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 8, hlen)));
  const vOff = 8 + hlen;
  const nv = head.batches.reduce((a, b) => Math.max(a, b.v0 + b.vn), 0);
  const ni = head.batches.reduce((a, b) => Math.max(a, b.i0 + b.in), 0);
  const raw16 = new Uint16Array(buf, vOff, nv * 7);
  const raw8 = new Int8Array(buf, vOff, nv * 14);
  const pos = new Uint16Array(nv * 3), uv = new Float32Array(nv * 2), nrm = new Float32Array(nv * 3);
  const ao = new Uint8Array(nv).fill(255), rawU8 = head.ao ? new Uint8Array(buf, vOff, nv * 14) : null;
  // the tile is scaled unevenly (xy by the tile span, z by its height range); normals are stored in world space, so
  // they are pre-scaled here for the normal matrix (the inverse scale) to bring them back
  const kz = head.scale[2] / head.scale[0];
  for (let i = 0; i < nv; i++) {
    const o = i * 7;
    pos[i * 3] = raw16[o]; pos[i * 3 + 1] = raw16[o + 1]; pos[i * 3 + 2] = raw16[o + 2];
    uv[i * 2] = HALF[raw16[o + 3]]; uv[i * 2 + 1] = HALF[raw16[o + 4]];
    const nx = raw8[i * 14 + 10], ny = raw8[i * 14 + 11], nz = raw8[i * 14 + 12] * kz, l = Math.hypot(nx, ny, nz) || 1;
    nrm[i * 3] = nx / l; nrm[i * 3 + 1] = ny / l; nrm[i * 3 + 2] = nz / l;
    if (rawU8) ao[i] = rawU8[i * 14 + 13];
  }
  let iOff = vOff + nv * 14;
  if (iOff % 4) iOff += 4 - (iOff % 4);
  const idx = new Uint16Array(buf, iOff, ni);
  const group = new THREE.Group();
  group.position.set(head.origin[0], head.origin[1], head.origin[2]);
  group.scale.set(head.scale[0], head.scale[1], head.scale[2]);
  group.matrixAutoUpdate = false;
  group.updateMatrix();
  const layer1 = [];
  for (const b of head.batches) {
    // a tree card or cut-out whose texture the export did not find has nothing to cut it out with: it showed as grey
    // boxes floating over the trees (2026-12-03)
    if (!b.tex && (b.kind === "tree" || b.kind === "cut" || b.kind === "decal")) continue;
    const g = new THREE.BufferGeometry();
    g.setAttribute("position", new THREE.BufferAttribute(pos.subarray(b.v0 * 3, (b.v0 + b.vn) * 3), 3, true));
    g.setAttribute("uv", new THREE.BufferAttribute(uv.subarray(b.v0 * 2, (b.v0 + b.vn) * 2), 2));
    g.setAttribute("normal", new THREE.BufferAttribute(nrm.subarray(b.v0 * 3, (b.v0 + b.vn) * 3), 3));
    g.setAttribute("ao", new THREE.BufferAttribute(ao.subarray(b.v0, b.v0 + b.vn), 1, true));
    g.setIndex(new THREE.BufferAttribute(idx.slice(b.i0, b.i0 + b.in), 1));
    g.computeBoundingSphere();
    const mesh = new THREE.Mesh(g, material(b.tex, b.kind ?? (b.alpha ? "cut" : ""), scope));
    mesh.userData.kind = b.kind;
    mesh.userData.tex = b.tex;
    mesh.receiveShadow = b.kind !== "emit";
    mesh.castShadow = !["glass", "emit", "water", "decal", "light"].includes(b.kind);
    if (b.kind === "emit" || b.kind === "glass") mesh.renderOrder = 2;   // after the walls they lie on
    mesh.matrixAutoUpdate = false;
    group.add(mesh);
    if (b.layer === 1) layer1.push(mesh);
  }
  return { group, layer1 };
}

async function loadTile(t, kind) {
  t.loading = (t.loading || 0) + 1;
  inflight++;
  try {
    const r = await fetch(`${BASE}t_${t.info.x}_${t.info.y}.${kind}.bin${ver()}`);
    if (!r.ok) return;
    const parsed = parseTile(await r.arrayBuffer());
    if (kind === "far") t.far = parsed;
    else if (kind === "tree") t.tree = parsed;
    else t.near = parsed.group;
    root.add(parsed.group);
    if (index.packs) loadPack(t, kind === "near" ? "near" : "far");
    applyNear(t);
    redraw();
  } catch (e) { console.warn("tile", t.info.x, t.info.y, kind, e); }
  finally { t.loading--; inflight--; }
}

function applyNear(t) {
  const swap = !!(t.near && t.nearWanted);
  if (t.near && t.near.visible !== swap) redraw();
  if (t.near) t.near.visible = swap;
  if (t.far) for (const m of t.far.layer1) m.visible = !swap;
  if (t.tree) for (const m of t.tree.layer1) m.visible = !swap;
}

function dispose(group) {
  if (!group) return;
  redraw();
  group.removeFromParent();
  group.traverse((o) => o.geometry?.dispose());
}

// which tiles are wanted: far ones round the point looked at, near ones when the camera is low and close
function stream() {
  if (!index) return;
  hdStream();
  const cx = orbit.tx, cy = orbit.ty;
  const farR = Math.max(4000, orbit.dist * 2.2), nearR = orbit.dist < 2200 ? 1500 : 0;
  // trees: a fifth of the far data, and specks from far away, so they come only when the camera is closer
  const treeR = orbit.dist < 3500 ? Math.max(2500, orbit.dist * 1.4) : 0;
  const order = [];
  for (const t of tiles.values()) {
    const mx = (t.info.x + 0.5) * index.tile, my = (t.info.y + 0.5) * index.tile;
    const d = Math.hypot(mx - cx, my - cy);
    t.nearWanted = d < nearR && t.info.near > 0;
    if (s3tc && d < nearR && t.info.btex > 0 && t.far && !t.bigTex) loadPack(t, "big");   // its larger textures
    // the closest look: the 1024 px files, for the tiles within reach of a camera under 600 m (the nearest edge of the
    // tile within 350 m of the point looked at); dropped again 300 m further out
    const edge = Math.hypot(Math.max(0, Math.abs(mx - cx) - index.tile / 2), Math.max(0, Math.abs(my - cy) - index.tile / 2));
    const hugeIn = s3tc && orbit.dist < 600 && edge < 350, hugeOut = !s3tc || orbit.dist > 800 || edge > 650;
    if (hugeIn && t.info.htex > 0 && t.bigTex === "done" && !t.hugeTex) { t.hugeWanted = true; loadPack(t, "huge"); }
    else if (hugeOut && t.hugeWanted) { t.hugeWanted = false; if (t.hugeTex === "done") dropHuge(t); }
    if (d < farR && !t.far && !t.loading) order.push([d, t, "far"]);
    if (t.nearWanted && !t.near && !t.loading) order.push([d * 0.5, t, "near"]);
    if (d < treeR && t.far && !t.tree && t.info.tree > 0 && !t.loading) order.push([d * 0.8, t, "tree"]);
    if (t.tree && d > treeR + 1500) { dispose(t.tree.group); t.tree = null; }
    if (t.near && d > nearR + 1200) { dispose(t.near); t.near = null; }
    if (t.far && d > farR + 3000) { dispose(t.far.group); t.far = null; if (t.tree) { dispose(t.tree.group); t.tree = null; } }
    applyNear(t);
  }
  order.sort((a, b) => a[0] - b[0]);
  for (const [, t, kind] of order) { if (inflight >= 6) break; loadTile(t, kind); }
}

// ---------------------------------------------------------------- scene
function build() {
  canvas = document.getElementById("map3d");
  // a reversed depth buffer keeps far hills from flickering without writing depth per pixel (the logarithmic buffer
  // does, which turns off the GPU's early depth test); where EXT_clip_control is missing, the logarithmic one
  renderer = new THREE.WebGLRenderer({ canvas, antialias: true, reversedDepthBuffer: true });
  if (!renderer.capabilities.reversedDepthBuffer) {
    renderer.dispose();
    renderer = new THREE.WebGLRenderer({ canvas, antialias: true, logarithmicDepthBuffer: true });
  }
  renderer.setPixelRatio(Math.min(2, window.devicePixelRatio || 1));   // every pixel of a 1440p screen; a 4K one is drawn at half
  s3tc = renderer.extensions.has("WEBGL_compressed_texture_s3tc") && renderer.extensions.has("WEBGL_compressed_texture_s3tc_srgb");
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.NeutralToneMapping;   // keeps the colours; ACES washed the map out
  renderer.toneMappingExposure = 1.05;
  maxAniso = Math.min(16, renderer.capabilities.getMaxAnisotropy());
  // sun shadows up close (placeShadows): one 4096 map over the part of the city in view
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  scene = new THREE.Scene();
  scene.background = new THREE.Color(0x9ec4e8);
  scene.fog = new THREE.Fog(0x9ec4e8, 6000, 16000);
  camera = new THREE.PerspectiveCamera(55, 1, 1, 42000);
  camera.up.set(0, 0, 1);
  hemi = new THREE.HemisphereLight(0xdfefff, 0x7d6c55, 1.6);
  scene.add(hemi);
  sun = new THREE.DirectionalLight(0xfff2dd, 1.8);
  sun.position.set(-3000, -2000, 5000);
  sun.shadow.mapSize.set(4096, 4096);
  sun.shadow.camera.near = 1;
  sun.shadow.camera.far = 6000;
  scene.add(sun, sun.target);
  // the sky: a dome with a smooth gradient texture from the horizon to the zenith, following the camera
  const dome = new THREE.SphereGeometry(20000, 48, 24);
  dome.rotateX(Math.PI / 2);   // poles on z; the texture's v still runs from the bottom pole to the top one
  skyCanvas = document.createElement("canvas");
  skyCanvas.width = 4; skyCanvas.height = 256;
  skyTex = new THREE.CanvasTexture(skyCanvas);
  skyTex.colorSpace = THREE.SRGBColorSpace;
  sky = new THREE.Mesh(dome, new THREE.MeshBasicMaterial({ map: skyTex, side: THREE.BackSide, fog: false, depthWrite: false }));
  sky.renderOrder = -1;
  scene.add(sky);
  // the sea is opaque: through a see-through sea the earth backdrop below showed as dark wedges over open water
  seaMat = new THREE.MeshPhongMaterial({ color: 0x1f6d9c, specular: 0x6f8fa8, shininess: 60 });
  waterMat = new THREE.MeshPhongMaterial({ color: 0x24596f, specular: 0x6f8fa8, shininess: 60, transparent: true, opacity: 0.85, side: THREE.DoubleSide });
  waterShader(seaMat, true);
  waterShader(waterMat, false);
  root = new THREE.Group();
  scene.add(root);
  waterGroup = new THREE.Group();
  scene.add(waterGroup);
  const sea = new THREE.Mesh(new THREE.PlaneGeometry(40000, 40000), seaMat);
  sea.position.set(0, 0, -0.3);
  waterGroup.add(sea);
  playerGroup = new THREE.Group();
  scene.add(playerGroup);
}

// ---- the water (2026-12-22): shallows and depths from app.js's coast map, small waves that catch the sun, the sky
// mirrored at a low angle, a thin line of foam on the shore. Nothing moves: a still view must cost nothing.
const seaU = { coastMap: { value: null }, coastRect: { value: new THREE.Vector4(0, 0, 1, 1) }, coastOn: { value: 0 }, skyCol: { value: new THREE.Color(0xbcd8f0) }, seaLight: { value: 1 } };
function waterShader(m, sea) {
  m.onBeforeCompile = (sh) => {
    Object.assign(sh.uniforms, seaU);
    sh.vertexShader = sh.vertexShader.replace("#include <common>", "#include <common>\nvarying vec2 vSea;")
      .replace("#include <project_vertex>", "#include <project_vertex>\nvSea = (modelMatrix * vec4(transformed, 1.0)).xy;");
    sh.fragmentShader = sh.fragmentShader.replace("#include <common>", `#include <common>
varying vec2 vSea;
uniform sampler2D coastMap; uniform vec4 coastRect; uniform float coastOn, seaLight; uniform vec3 skyCol;
float wHash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float wNoise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(wHash(i), wHash(i + vec2(1, 0)), f.x), mix(wHash(i + vec2(0, 1)), wHash(i + vec2(1, 1)), f.x), f.y); }
// waves of three sizes, each fading out before it is smaller than a pixel
float wave(vec2 p) {
  float w = max(length(dFdx(p)), length(dFdy(p))), h = 0.0;
  h += wNoise(p * 0.012 + 7.0) * 9.0 * smoothstep(80.0, 20.0, w);
  h += wNoise(vec2(p.x * 0.05 + p.y * 0.02, p.y * 0.07) + 3.0) * 1.6 * smoothstep(12.0, 4.0, w);
  h += wNoise(vec2(p.x * 0.24 - p.y * 0.1, p.y * 0.3)) * 0.34 * smoothstep(3.0, 0.8, w);
  return h;
}
float seaFoam = 0.0;`)
      .replace("#include <color_fragment>", `#include <color_fragment>
${sea ? `{
  float d = 2000.0;
  if (coastOn > 0.5) { vec2 u = (vSea - coastRect.xy) / coastRect.zw; if (all(greaterThan(u, vec2(0.0))) && all(lessThan(u, vec2(1.0)))) { float v = texture2D(coastMap, u).r; d = v * v * 2000.0; } }
  d *= 0.75 + 0.5 * wNoise(vSea * 0.006);
  vec3 c = mix(vec3(0.06, 0.2, 0.2), vec3(0.018, 0.105, 0.145), smoothstep(0.0, 80.0, d));
  c = mix(c, vec3(0.008, 0.055, 0.1), smoothstep(60.0, 380.0, d));
  c = mix(c, vec3(0.005, 0.034, 0.072), smoothstep(350.0, 1700.0, d));
  diffuseColor.rgb = mix(c, c * (0.82 + 0.36 * wNoise(vSea * 0.0013 + 20.0)), smoothstep(100.0, 900.0, d)) * seaLight;
  float w = max(length(dFdx(vSea)), length(dFdy(vSea)));
  seaFoam = smoothstep(15.0, 3.0, d) * smoothstep(0.35, 0.75, wNoise(vSea * 0.11) * 0.6 + wNoise(vSea * 0.4) * 0.4) * smoothstep(14.0, 2.0, w) * 0.55;
}` : "diffuseColor.rgb *= 0.9 + 0.2 * wNoise(vSea * 0.02);"}`)
      .replace("#include <normal_fragment_maps>", `#include <normal_fragment_maps>
{
  float w = max(0.35, max(length(dFdx(vSea)), length(dFdy(vSea))));
  float h0 = wave(vSea), hx = wave(vSea + vec2(w, 0.0)), hy = wave(vSea + vec2(0.0, w));
  normal = normalize((viewMatrix * vec4(normalize(vec3(-(hx - h0) / w * 0.55, -(hy - h0) / w * 0.55, 1.0)), 0.0)).xyz);
}`)
      .replace("#include <opaque_fragment>", `{
  float fres = 0.02 + 0.98 * pow(1.0 - clamp(dot(normal, normalize(vViewPosition)), 0.0, 1.0), 5.0);
  outgoingLight = mix(outgoingLight, skyCol, fres * 0.75);
  outgoingLight = mix(outgoingLight, vec3(0.75, 0.82, 0.84) * seaLight, seaFoam);
}
#include <opaque_fragment>`);
  };
  m.customProgramCacheKey = () => "water|" + sea;
}
export function coastReady() {
  if (typeof coast === "undefined" || !coast || !scene) return;
  const t = new THREE.DataTexture(coast.dist, coast.w, coast.h, THREE.RedFormat);
  t.unpackAlignment = 1; t.magFilter = t.minFilter = THREE.LinearFilter; t.needsUpdate = true;
  seaU.coastMap.value = t;
  seaU.coastRect.value.set(coast.x0, coast.y0, coast.w * coast.px, coast.h * coast.px);
  seaU.coastOn.value = 1;
  redraw();
}

// a backdrop under the models: the lowest ground of each 25 m cell (map.json's zmin), 3 m lower still, so the few spots
// the game's far models leave open show earth instead of the sea below; it never rises above real ground
async function addBackdrop() {
  let g;
  try { g = (await (await fetch("data/map.json", { cache: "no-cache" })).json()).grid; } catch { return; }
  if (!g?.zmin) return;
  const W = g.w, H = g.h;
  const geo = new THREE.PlaneGeometry((W - 1) * g.cell, (H - 1) * g.cell, W - 1, H - 1);
  const p = geo.attributes.position;
  for (let j = 0; j < H; j++)
    for (let i = 0; i < W; i++) {
      const k = j * W + i;
      // under the sea it goes 200 m down: 6 m under the sea plane, the two fought for the depth buffer from far away
      // and the whole backdrop showed as stripes across the sea (2026-12-03)
      p.setZ((H - 1 - j) * W + i, g.z[k] < 0 ? -200 : g.zmin[k] - 3);   // PlaneGeometry rows run from +y to -y
    }
  geo.computeVertexNormals();
  const m = new THREE.Mesh(geo, new THREE.MeshLambertMaterial({ color: 0x7a6e52 }));
  m.position.set(g.x0 + g.cell / 2 + ((W - 1) * g.cell) / 2, g.y0 + g.cell / 2 + ((H - 1) * g.cell) / 2, 0);
  scene.add(m);
}

function addWater() {
  const mat = waterMat;
  for (const [x0, y0, x1, y1, z] of index.water) {
    const m = new THREE.Mesh(new THREE.PlaneGeometry(x1 - x0, y1 - y0), mat);
    m.position.set((x0 + x1) / 2, (y0 + y1) / 2, z);
    waterGroup.add(m);
  }
}

// ---------------------------------------------------------------- the game's clock and weather
// keyframes over the day: hour, zenith, horizon, sun, ambient, night (window lights)
const DAY = [
  [0, 0x0b1430, 0x2a3866, 0.45, 0.95, 1], [5, 0x0b1430, 0x2a3866, 0.45, 0.95, 1],
  [6.2, 0x3b5d92, 0xf2a36e, 0.9, 0.95, 0.6], [7.6, 0x4f93dc, 0xbcd8f0, 2.0, 1.5, 0],
  [17.4, 0x4f93dc, 0xbcd8f0, 2.0, 1.5, 0], [19, 0x3d4f86, 0xf0905c, 0.9, 0.95, 0.5],
  [20.4, 0x0b1430, 0x2a3866, 0.45, 0.95, 1], [24, 0x0b1430, 0x2a3866, 0.45, 0.95, 1],   // a map stays readable at night
];
const GREY = { CLOUDS: 0.25, OVERCAST: 0.55, RAIN: 0.7, THUNDER: 0.8, CLEARING: 0.35, SMOG: 0.4, FOGGY: 0.6, SNOW: 0.5, SNOWLIGHT: 0.4, BLIZZARD: 0.85, XMAS: 0.45, HALLOWEEN: 0.5 };
const FOG = { FOGGY: [600, 3500], SMOG: [2500, 9000], RAIN: [3500, 11000], THUNDER: [3000, 10000], BLIZZARD: [800, 4000], SNOW: [3000, 10000], OVERCAST: [5000, 14000] };
const c1 = new THREE.Color(), c2 = new THREE.Color(), cg = new THREE.Color(0x9aa3ad), cTop = new THREE.Color(), cHor = new THREE.Color();
let skyKey = "";

function updateSky() {
  const w = typeof worldNow !== "undefined" ? worldNow : null;
  const h = w ? (w.hour + w.minute / 60) % 24 : 13;
  const weather = w?.weather ?? "CLEAR";
  const key = `${Math.round(h * 12)}|${weather}|${!!w?.blackout}|${Math.round(orbit.dist / 200)}`;   // five game minutes, 200 m of zoom
  if (key === skyKey) return;
  skyKey = key;
  let a = DAY[0], b = DAY[1];
  for (let i = 0; i < DAY.length - 1; i++) if (h >= DAY[i][0] && h <= DAY[i + 1][0]) { a = DAY[i]; b = DAY[i + 1]; break; }
  const f = b[0] > a[0] ? (h - a[0]) / (b[0] - a[0]) : 0;
  const mix = (x, y) => x + (y - x) * f;
  const grey = GREY[weather] ?? 0, night = mix(a[5], b[5]);
  cTop.copy(c1.setHex(a[1])).lerp(c2.setHex(b[1]), f).lerp(cg, grey * (1 - night) * 0.8);
  cHor.copy(c1.setHex(a[2])).lerp(c2.setHex(b[2]), f).lerp(cg, grey * (1 - night));
  if (night > 0.5) cHor.multiplyScalar(1 - grey * 0.4);   // a cloudy night has no glow on the horizon
  // the dome: the horizon colour up to the horizon (the canvas's middle), then a smooth blend to the zenith
  const g = skyCanvas.getContext("2d"), grad = g.createLinearGradient(0, 0, 0, 256);
  const css = (c) => "#" + c.getHexString(THREE.SRGBColorSpace);
  grad.addColorStop(0, css(cTop));
  grad.addColorStop(0.3, css(c1.copy(cTop).lerp(cHor, 0.45)));
  grad.addColorStop(0.47, css(cHor));
  grad.addColorStop(1, css(cHor));
  g.fillStyle = grad; g.fillRect(0, 0, 4, 256);
  skyTex.needsUpdate = true;
  redraw();
  scene.background.copy(cHor);
  const [fn, ff] = FOG[weather] ?? [9000, 22000];
  scene.fog.color.copy(cHor);
  // the game's fog lies beyond the point looked at: a haze for the mood, never a wall over the map (FOGGY would
  // otherwise hide the whole city from an overview)
  scene.fog.near = fn + orbit.dist * 0.9; scene.fog.far = ff + orbit.dist * 2;
  // the sun: rises in the east (+x) at six, sets in the west at six; a dim moon light at night
  const ang = ((h - 6) / 12) * Math.PI;
  const up = Math.sin(ang);
  if (up > 0) sunDir.set(Math.cos(ang) * 5000, -2500, Math.max(400, up * 6000)).normalize();
  else sunDir.set(-2000, 1500, 5000).normalize();
  sunUp = up;
  sun.intensity = mix(a[3], b[3]) * 1.15 * (1 - grey * 0.6);
  sun.color.set(up > 0 && up < 0.35 ? 0xffc890 : up > 0 ? 0xfff2dd : 0x9fb4ff);
  hemi.intensity = mix(a[4], b[4]) * (1 - grey * 0.25);
  hemi.color.copy(cTop).lerp(c1.setHex(0xffffff), 0.6);
  // the game's textures are dark on their own: by day the picture is exposed for them (2026-12-22), at night less
  renderer.toneMappingExposure = 2.05 - night * 0.75 + grey * 0.25;
  seaU.seaLight.value = 1 - night * 0.55;
  seaU.skyCol.value.copy(cHor).multiplyScalar(0.55 - night * 0.2);
  waterMat.color.setHex(0x24596f).lerp(cHor, 0.2).multiplyScalar(1 - night * 0.6);
  for (const m of [seaMat, waterMat]) m.specular.setHex(0x6f8fa8).multiplyScalar(1 - night * 0.8);   // no sun glare at night
  // window lights: faint by day, full at night, gone in a blackout
  const glow = w?.blackout ? 0 : 0.12 + night * 0.88;
  for (const m of emitMats) { m.opacity = glow; m.visible = glow > 0; }
}

// a cheap fingerprint of what the players look like this frame: any change redraws
let playerKey = "", playersMoved = false, lastRender = 0;

// ---------------------------------------------------------------- players
function label(text, color) {
  const c = document.createElement("canvas");
  c.width = 256; c.height = 64;
  const g = c.getContext("2d");
  g.font = "600 30px system-ui, sans-serif";
  g.textAlign = "center"; g.textBaseline = "middle";
  g.lineWidth = 6; g.strokeStyle = "rgba(4,8,12,.85)"; g.strokeText(text, 128, 32);
  g.fillStyle = color; g.fillText(text, 128, 32);
  const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(c), depthTest: false, transparent: true }));
  s.renderOrder = 10;
  return s;
}

// ---------------------------------------------------------------- the players' own vehicles (tools/godeye-map vehicles3d)
const MODELS = "data/models/";
let vehIndex = null, palette = null;
const vehModels = new Map();   // model hash (hex) -> {group, info} | "loading" | "none"
fetch(MODELS + "veh/index.json", { cache: "no-cache" }).then((r) => (r.ok ? r.json() : {})).then((j) => { vehIndex = j; }).catch(() => { vehIndex = {}; });
fetch(MODELS + "colors.json", { cache: "no-cache" }).then((r) => (r.ok ? r.json() : null)).then((j) => { palette = j; redraw(); }).catch(() => {});

function vehModel(hash) {
  const key = (hash >>> 0).toString(16).padStart(8, "0");
  const have = vehModels.get(key);
  if (have) return have === "loading" || have === "none" ? null : have;
  if (!vehIndex || !vehIndex[key]) return null;
  vehModels.set(key, "loading");
  Promise.all([fetch(MODELS + "veh/" + key + ".bin"), fetch(MODELS + "veh/" + key + ".tex")]).then(async ([b, t]) => {
    if (!b.ok) { vehModels.set(key, "none"); return; }
    const parsed = parseTile(await b.arrayBuffer(), "model");
    if (t.ok) fillPack(await t.arrayBuffer(), 0);
    vehModels.set(key, { group: parsed.group, info: vehIndex[key] });
    redraw();
  }).catch(() => vehModels.set(key, "none"));
  return null;
}

// the game's paint colours (colors.json: index -> "#rrggbb", read from the game itself by LocalOnline's dumpcolors)
function paintColor(i, fallback) { return (i != null && palette?.[i]) || fallback; }

// a copy of the model for one player: its own paint materials
function vehicleFor(model, c1, c2) {
  const g = model.group.clone();
  const p1 = paintColor(c1, "#8a8f96"), p2 = paintColor(c2, p1);
  g.traverse((o) => {
    if (!o.isMesh) return;
    const kind = o.userData.kind;
    if (kind === "paint1" || kind === "paint2") {
      const m = o.material.clone();
      m.color = new THREE.Color(kind === "paint2" ? p2 : p1);
      o.material = m;
    }
  });
  const holder = new THREE.Group();   // turned to the heading; the model inside keeps its own origin and scale
  holder.add(g);
  return holder;
}

// ---------------------------------------------------------------- the players' characters (tools/godeye-map peds3d)
// Each piece of clothing is a file of its own (ped/<m|f>_<component>_<drawable>.bin, the game's own numbering), posed
// standing; index.json gives each one's texture variations. A player's look comes from app.js (looks, by player id).
let pedIndex = null;
const pedParts = new Map();   // file name -> {group} | "loading" | "none"
fetch(MODELS + "ped/index.json", { cache: "no-cache" }).then((r) => (r.ok ? r.json() : {})).then((j) => { pedIndex = j; redraw(); }).catch(() => { pedIndex = {}; });

function pedPart(name) {
  const have = pedParts.get(name);
  if (have) return have === "loading" || have === "none" ? have : have;
  pedParts.set(name, "loading");
  Promise.all([fetch(MODELS + "ped/" + name + ".bin"), fetch(MODELS + "ped/" + name + ".tex")]).then(async ([b, t]) => {
    if (!b.ok) { pedParts.set(name, "none"); return; }
    const parsed = parseTile(await b.arrayBuffer(), "model");
    if (t.ok) fillPack(await t.arrayBuffer(), 0);
    pedParts.set(name, { group: parsed.group });
    redraw();
  }).catch(() => pedParts.set(name, "none"));
  return "loading";
}

// the hair colours of the character creator: the game's own tint palette (checked against GET_PED_HAIR_TINT_COLOR, dumpclothes)
const HAIR = ["#1c1f21", "#272a2c", "#312e2c", "#35261c", "#4b321f", "#5c3b24", "#6d4c35", "#6b503b", "#765c45", "#7f684e",
  "#99815d", "#a79369", "#af9c70", "#bba063", "#d6b97b", "#dac38e", "#9f7f59", "#845039", "#682b1f", "#61120c", "#640f0a",
  "#7c140f", "#a02e19", "#b64b28", "#a2502f", "#aa4e2b", "#626262", "#808080", "#aaaaaa", "#c5c5c5", "#463955", "#5a3f6b",
  "#763c76", "#ed74e3", "#eb4b93", "#f299bc", "#04959e", "#025f86", "#023974", "#3fa16a", "#217c61", "#185c55", "#b6c034",
  "#70a90b", "#439d13", "#dcb857", "#e5b103", "#e69102", "#f28831", "#fb8057", "#e28b58", "#d1593c", "#ce3120", "#ad0903",
  "#880302", "#1f1814", "#291f19", "#2e221b", "#37291e", "#2e2218", "#231b15", "#020202", "#706c66", "#9d7a50"];

// the pieces a look is made of: [file name, texture keys, the variation worn]
function lookPieces(look) {
  if (!pedIndex || !look) return null;
  const g = look.female ? "f" : "m", comps = pedIndex[g], props = pedIndex["p" + g];
  if (!comps) return null;
  const out = [];
  for (let c = 0; c < 12; c++) {
    let [d, t] = look.components?.[c] ?? [0, 0];
    if (c === 0) {   // the face: the parent it takes most after, with the skin of the one it takes its skin from
      const b = look.blend ?? {};
      d = (b.shapeMix ?? 0.5) >= 0.5 ? b.shapeFather ?? 0 : b.shapeMother ?? 0;
      const skin = (b.skinMix ?? 0.5) >= 0.5 ? b.skinFather ?? d : b.skinMother ?? d;
      const keys = comps[0]?.[d], skinKeys = comps[0]?.[skin];
      if (keys) out.push([`${g}_0_${d}`, keys, 0, skinKeys?.[0]]);
      continue;
    }
    const keys = comps[c]?.[d];
    if (keys) out.push([`${g}_${c}_${d}`, keys, t]);
  }
  for (const a of [0, 1, 2, 6, 7]) {
    const [d, t] = look.props?.[a] ?? [-1, 0];
    const keys = d >= 0 ? props?.[a]?.[d] : null;
    if (keys) out.push([`p${g}_${a}_${d}`, keys, t]);
  }
  return out;
}

// a copy of a look, once every piece of it is loaded (null until then)
function pedFor(look) {
  const pieces = lookPieces(look);
  if (!pieces?.length) return null;
  const loaded = pieces.map(([name]) => pedPart(name));
  if (loaded.some((x) => x === "loading")) return null;
  const holder = new THREE.Group(), hair = new THREE.Color(HAIR[look.hair?.color ?? 0] ?? HAIR[0]);
  pieces.forEach(([, keys, t, swap], i) => {
    const part = loaded[i];
    if (part === "none") return;
    const g = part.group.clone();
    const want = swap ?? keys[t] ?? keys[0];
    g.traverse((o) => {
      if (!o.isMesh) return;
      const kind = o.userData.kind ?? "";
      if (o.userData.tex && o.userData.tex === keys[0] && want && want !== keys[0]) o.material = material(want, kind, "model");
      if (kind === "hair") { o.material = o.material.clone(); o.material.color = hair; o.userData.own = true; }
    });
    holder.add(g);
  });
  return holder;
}

function updatePlayers(now) {
  const t = now - 150;
  const seen = new Set();
  let key = "";
  for (const [id, e] of players) {
    if (!e.info.playing) continue;
    const p = sampleAt(e, t);
    if (!p) continue;
    seen.add(id);
    let mk = markers.get(id);
    if (!mk) {
      const col = colorOf(id);
      const group = new THREE.Group();
      const arrow = new THREE.Mesh(new THREE.ConeGeometry(1, 3, 12), new THREE.MeshBasicMaterial({ color: col, depthTest: false }));
      arrow.renderOrder = 9;   // the cone points along +y (north, flat with z up); turned to the heading below
      const pin = new THREE.Mesh(new THREE.CylinderGeometry(0.15, 0.15, 1, 6), new THREE.MeshBasicMaterial({ color: col, depthTest: false }));
      pin.rotation.x = Math.PI / 2;
      pin.renderOrder = 9;
      group.add(arrow, pin);
      mk = { group, arrow, pin, name: e.info.name, label: label(e.info.name, col) };
      group.add(mk.label);
      playerGroup.add(group);
      markers.set(id, mk);
    }
    // markers keep a steady size on screen: scaled with the distance to the camera
    const z = e.info.z ?? 0;
    const dist = camera.position.distanceTo(new THREE.Vector3(p.x, p.y, z));
    const k = Math.max(0.6, dist / 130);
    mk.group.position.set(p.x, p.y, z);
    // up close, the player as they are: the vehicle they are in with its own paint (one another player drives is drawn
    // by that one); from further away the arrow and the pin
    const v = e.info.veh, near = dist < 700;
    const drivenByOther = v && v.seat !== -1 && v.driver && v.driver !== id && players.get(v.driver)?.info.playing;
    const vm = near && v && !drivenByOther ? vehModel(v.model) : null;
    const vkey = vm ? `${v.model}|${v.c1 ?? -1}|${v.c2 ?? -1}|${palette ? 1 : 0}` : "";
    if (mk.vkey !== vkey) {
      if (mk.veh) {
        mk.veh.removeFromParent();
        mk.veh.traverse((o) => { if (o.isMesh && (o.userData.kind === "paint1" || o.userData.kind === "paint2")) o.material.dispose(); });
        mk.veh = null;
      }
      if (vm) { mk.veh = vehicleFor(vm, v.c1, v.c2); mk.group.add(mk.veh); }
      mk.vkey = vkey;
    }
    if (mk.veh) {   // the player sits about the vehicle's middle, a little over its floor: its origin, that much lower
      if (Array.isArray(v.q) && v.q.length === 4 && Math.hypot(...v.q) > 0.5) mk.veh.quaternion.set(v.q[0], v.q[1], v.q[2], v.q[3]).normalize();   // as the game has it: slopes, rolls
      else mk.veh.rotation.set(0, 0, p.h * Math.PI / 180);
      mk.veh.position.set(0, 0, Math.min(0, -0.9 - vm.info.min[2]) );
    }
    // on foot (or a passenger whose vehicle is not drawn), up close: their character as they look
    const look = near && !mk.veh ? looks?.get(id) : null;
    const pkey = look && pedIndex ? JSON.stringify([look.female, look.blend, look.hair?.color, look.components, look.props]) : "";
    if (mk.pkey !== pkey || (pkey && !mk.ped)) {
      if (mk.ped) {
        mk.ped.removeFromParent();
        mk.ped.traverse((o) => { if (o.isMesh && o.userData.own) o.material.dispose(); });
        mk.ped = null;
      }
      if (look) { mk.ped = pedFor(look); if (mk.ped) mk.group.add(mk.ped); }
      mk.pkey = mk.ped ? pkey : "";
    }
    if (mk.ped) {   // the telemetry's z is the ped's root, as in the model
      mk.ped.rotation.set(0, 0, p.h * Math.PI / 180);
      mk.ped.position.set(0, 0, 0);
    }
    const model = !!mk.veh || !!mk.ped;
    mk.arrow.visible = !model; mk.pin.visible = !model;
    mk.arrow.position.set(0, 0, 4 * k);
    mk.arrow.scale.setScalar(k * 1.4);
    mk.arrow.rotation.set(0, 0, p.h * Math.PI / 180);   // GTA heading: counter-clockwise from north
    mk.pin.scale.set(k, 4 * k, k);
    mk.pin.position.set(0, 0, 2 * k);
    const kl = model ? Math.max(0.12, dist / 130) : k;   // over a model up close the name stays small, above its head
    mk.label.position.set(0, 0, model ? (mk.ped ? 1.3 : Math.max(0, (mk.veh ? 1 : 0))) + Math.max(1.2, 3 * kl) : 9 * k);
    mk.label.scale.set(16 * kl, 4 * kl, 1);
    mk.group.visible = true;
    key += `${id}:${p.x.toFixed(1)},${p.y.toFixed(1)},${Math.round(p.h)},${k.toFixed(2)},${vkey},${v?.q ?? ""},${mk.ped ? 1 : 0};`;
  }
  for (const [id, mk] of markers) if (!seen.has(id)) { mk.group.removeFromParent(); markers.delete(id); }
  if (key !== playerKey) { playerKey = key; playersMoved = true; }
}

// GodEye's hacks (2026-11-17): a red diamond (drone), a red box (RC car), a yellow box (taxi)
const gadgetMarks = new Map();
let chase = null;   // the driven hack the camera sits behind
function updateGadgets(now) {
  const t = now - 150, seen = new Set(), mine = drivenGadget();
  let key = "";
  chase = null;
  for (const [id, e] of gadgets) {
    const p = sampleAt(e, t);
    if (!p) continue;
    seen.add(id);
    let mk = gadgetMarks.get(id);
    if (!mk) {
      const col = e.kind === 8 ? "#ffd23f" : "#ff4d5e";
      const geo = e.kind === 6 ? new THREE.OctahedronGeometry(1.2) : new THREE.BoxGeometry(e.kind === 7 ? 1.4 : 2, e.kind === 7 ? 2.2 : 4.6, e.kind === 7 ? 1 : 1.5);
      const body = new THREE.Mesh(geo, new THREE.MeshBasicMaterial({ color: col, depthTest: false }));
      body.renderOrder = 9;
      const group = new THREE.Group();
      mk = { group, body, label: label(GADGET_LABEL[e.kind] ?? "", col) };
      group.add(body, mk.label);
      playerGroup.add(group);
      gadgetMarks.set(id, mk);
    }
    const z = e.z ?? 0;
    const k = Math.max(0.5, camera.position.distanceTo(new THREE.Vector3(p.x, p.y, z)) / 160);
    mk.group.position.set(p.x, p.y, z);
    mk.body.scale.setScalar(k);
    mk.body.rotation.set(0, 0, p.h * Math.PI / 180);
    mk.label.position.set(0, 0, 4 * k);
    mk.label.scale.set(12 * k, 3 * k, 1);
    if (e === mine) chase = { x: p.x, y: p.y, z, h: p.h };
    key += `${id}:${p.x.toFixed(1)},${p.y.toFixed(1)},${z.toFixed(1)},${Math.round(p.h)},${k.toFixed(2)};`;
  }
  for (const [id, mk] of gadgetMarks) if (!seen.has(id)) { mk.group.removeFromParent(); gadgetMarks.delete(id); }
  if (key !== gadgetKey) { gadgetKey = key; playersMoved = true; }
}
let gadgetKey = "", chasing = false;

// marks and supply crates (places.js): a post of light on the ground there, with its name
const placeMarks = new Map();
function updatePlaces() {
  const now = livePlaces(), seen = new Set(now.map((p) => p.id));
  for (const p of now) {
    let mk = placeMarks.get(p.id);
    if (!mk) {
      const g = map?.grid, i = g ? Math.floor((p.x - g.x0) / g.cell) : 0, j = g ? Math.floor((p.y - g.y0) / g.cell) : 0;
      const z = g && i >= 0 && j >= 0 && i < g.w && j < g.h ? Math.max(0, g.z[j * g.w + i]) : 0;
      const body = new THREE.Mesh(new THREE.CylinderGeometry(1, 1, 1, 16, 1, true), new THREE.MeshBasicMaterial({ color: placeColor(p), transparent: true, opacity: 0.45, side: THREE.DoubleSide, depthWrite: false }));
      body.rotation.x = Math.PI / 2;
      const group = new THREE.Group();
      mk = { group, body, label: label(placeName(p).slice(0, 26), placeColor(p)), at: new THREE.Vector3(p.x, p.y, z), k: 0 };
      group.position.copy(mk.at);
      group.add(body, mk.label);
      playerGroup.add(group);
      placeMarks.set(p.id, mk);
      playersMoved = true;
    }
    const k = Math.max(0.6, camera.position.distanceTo(mk.at) / 160);
    if (Math.abs(k - mk.k) < 0.01) continue;
    mk.k = k; playersMoved = true;
    mk.body.scale.set(1.2 * k, 26 * k, 1.2 * k); mk.body.position.z = 13 * k;
    mk.label.position.set(0, 0, 29 * k); mk.label.scale.set(16 * k, 4 * k, 1);
  }
  for (const [id, mk] of placeMarks) if (!seen.has(id)) { mk.group.removeFromParent(); placeMarks.delete(id); playersMoved = true; }
}

// ---------------------------------------------------------------- camera
// the sun's shadows: on when looking at the streets from up close (by day), a box round the point looked at
let sunUp = 1, shadowKey = "";
function placeShadows() {
  const on = orbit.dist < 900 && sunUp > 0.05;
  const half = Math.min(700, Math.max(70, orbit.dist * 1.3));
  // the box moves in steps of its own texels, so the shadows' edges do not crawl as the camera moves
  const step = (half * 2) / 4096;
  const tx = Math.round(orbit.tx / step) * step, ty = Math.round(orbit.ty / step) * step, tz = Math.round(orbit.tz);
  sun.target.position.set(tx, ty, tz);
  sun.position.set(tx + sunDir.x * 3000, ty + sunDir.y * 3000, tz + sunDir.z * 3000);
  sun.target.updateMatrixWorld();
  const key = `${on}|${half.toFixed(0)}|${tx}|${ty}|${tz}|${sunDir.x.toFixed(3)}|${sunDir.z.toFixed(3)}`;
  if (key === shadowKey) return;
  shadowKey = key;
  sun.castShadow = on;
  const c = sun.shadow.camera;
  c.left = -half; c.right = half; c.top = half; c.bottom = -half;
  c.updateProjectionMatrix();
  sun.shadow.bias = -0.0004;
  sun.shadow.normalBias = half / 700;   // about a texel and a half: no acne on walls, no gap under feet
  sun.shadow.needsUpdate = true;
  redraw();
}

function placeCamera() {
  const cp = Math.cos(orbit.pitch), sp = Math.sin(orbit.pitch);
  camera.position.set(orbit.tx - Math.sin(orbit.yaw) * cp * orbit.dist, orbit.ty - Math.cos(orbit.yaw) * cp * orbit.dist, orbit.tz + sp * orbit.dist);
  camera.lookAt(orbit.tx, orbit.ty, orbit.tz);
}

function bindInput() {
  const pts = new Map();
  let pinch = null;
  canvas.addEventListener("contextmenu", (e) => e.preventDefault());
  canvas.addEventListener("pointerdown", (e) => { canvas.setPointerCapture(e.pointerId); pts.set(e.pointerId, { x: e.clientX, y: e.clientY, b: e.button, shift: e.shiftKey }); });
  const up = (e) => { pts.delete(e.pointerId); pinch = null; };
  canvas.addEventListener("pointerup", up);
  canvas.addEventListener("pointercancel", up);
  canvas.addEventListener("pointermove", (e) => {
    const p = pts.get(e.pointerId);
    if (!p) return;
    const dx = e.clientX - p.x, dy = e.clientY - p.y;
    p.x = e.clientX; p.y = e.clientY;
    redraw();
    if (pts.size === 2) {
      const [a, b] = [...pts.values()];
      const d = Math.hypot(a.x - b.x, a.y - b.y);
      if (pinch) orbit.dist = Math.min(14000, Math.max(30, orbit.dist * pinch / d));
      pinch = d;
      return;
    }
    if (p.b === 2 || p.shift) {   // pan along the ground
      const k = orbit.dist / 900;
      const s = Math.sin(orbit.yaw), c = Math.cos(orbit.yaw);
      orbit.tx -= (dx * c - dy * s) * k;
      orbit.ty -= (-dx * s - dy * c) * k;
      follow = null;
    } else {
      orbit.yaw += dx * 0.005;
      orbit.pitch = Math.min(1.5, Math.max(0.08, orbit.pitch + dy * 0.004));
    }
  });
  canvas.addEventListener("wheel", (e) => { e.preventDefault(); redraw(); orbit.dist = Math.min(14000, Math.max(30, orbit.dist * Math.exp(e.deltaY * 0.0012))); }, { passive: false });
}

function resize3d() {
  const r = canvas.getBoundingClientRect();
  if (r.width < 1 || r.height < 1) return;
  renderer.setSize(r.width, r.height, false);
  camera.aspect = r.width / r.height;
  camera.updateProjectionMatrix();
  redraw();
}

function frame(now) {
  if (!running) return;
  updateGadgets(now);
  updatePlaces();
  if (chase) {   // driving a hack: the camera sits behind it, turning with it (the wheel still zooms)
    if (!chasing) { chasing = true; orbit.dist = 45; orbit.pitch = 0.42; }
    const want = -chase.h * Math.PI / 180;
    orbit.yaw += ((((want - orbit.yaw) % (2 * Math.PI)) + 3 * Math.PI) % (2 * Math.PI) - Math.PI) * 0.12;
    orbit.tx += (chase.x - orbit.tx) * 0.3; orbit.ty += (chase.y - orbit.ty) * 0.3; orbit.tz += (chase.z - orbit.tz) * 0.3;
  } else {
    chasing = false;
    if (follow != null) {
      const e = players.get(follow);
      const p = e && sampleAt(e, now - 150);
      if (p) { orbit.tx += (p.x - orbit.tx) * 0.15; orbit.ty += (p.y - orbit.ty) * 0.15; orbit.tz += ((e.info.z ?? orbit.tz) - orbit.tz) * 0.15; }
    }
  }
  placeCamera();
  placeShadows();
  sky.position.copy(camera.position);
  updateSky();
  updatePlayers(now);
  const cam = `${orbit.tx.toFixed(1)},${orbit.ty.toFixed(1)},${orbit.tz.toFixed(1)},${orbit.dist.toFixed(1)},${orbit.yaw.toFixed(4)},${orbit.pitch.toFixed(4)}`;
  if (cam !== camKey) { camKey = cam; dirty = true; }   // following a player moves the camera too
  // players alone redraw at most 20 times a second: the whole map is drawn again for a moving marker
  if (dirty || (playersMoved && now - lastRender > 50)) { dirty = playersMoved = false; lastRender = now; renderer.render(scene, camera); renders++; }
  requestAnimationFrame(frame);
}

// ---------------------------------------------------------------- entry points used by app.js
let camKey = "", renders = 0;

export async function start() {
  if (!renderer) {
    build();
    bindInput();
    new ResizeObserver(resize3d).observe(canvas);
  }
  if (!index) {   // again after a refusal: the visitor may have logged in since
    document.getElementById("nomap3d").hidden = true;
    try {
      const r = await fetch(BASE + "index.json", { cache: "no-cache" });
      if (r.status === 401) { document.getElementById("nomap3d").textContent = "Log in to see the 3D map."; throw new Error("login"); }
      index = await r.json();
      for (const info of index.tiles) tiles.set(info.x + "," + info.y, { info, far: null, near: null, loading: 0, nearWanted: false });
      addWater();
      coastReady();
      addBackdrop();
      fetch(BASE + "hd/index.json", { cache: "no-cache" }).then((r) => (r.ok ? r.json() : null)).then((j) => {
        if (!j?.cells) return;
        hdIndex = { ...j, cells: new Map(j.cells.map((c) => [c.x + "," + c.y, c])) };
      }).catch(() => {});
    } catch {
      document.getElementById("nomap3d").hidden = false;
    }
  }
  running = true;
  redraw();
  // tiles stream on a timer, not per frame: frames stop in a background tab, loading should not
  if (!lastStream) lastStream = setInterval(() => { if (running) { placeCamera(); stream(); } }, 300);
  resize3d();
  requestAnimationFrame(frame);
}

export function stop() { running = false; }

export function focus(x, y, z, dist = 400, yaw, pitch) {
  orbit.tx = x; orbit.ty = y; orbit.tz = z; orbit.dist = dist;
  if (yaw !== undefined) orbit.yaw = yaw;
  if (pitch !== undefined) orbit.pitch = pitch;
  redraw();
}

export function stats() {
  let far = 0, near = 0, meshes = 0;
  for (const t of tiles.values()) { if (t.far) { far++; meshes += t.far.group.children.length; } if (t.near) { near++; meshes += t.near.children.length; } }
  return { far, near, meshes, renders, textures: texCache.size, depth: renderer?.capabilities.reversedDepthBuffer ? "reversed" : "logarithmic", calls: renderer?.info.render.calls, tris: renderer?.info.render.triangles, orbit: { ...orbit } };
}

// for debugging from the console: the scene, the water and the tiles
export function debug() { return { hdCells, hdIndex, hdUniforms, THREE, scene, waterGroup, tiles, camera, markers, pedParts, pedIndex, vehModels, lookPieces, pedFor }; }
