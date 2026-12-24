# python tools_gen_kit.py [name filter] : our own material library -> textures/kit_*.dds (DXT1/DXT5 with mips). Everything is drawn
# here (tileable FFT noise + drawn joints), nothing comes from the game. kit_X = colour, kit_X_n = normal, kit_X_s = specular.
import numpy as np, struct, sys, os, math
from concurrent.futures import ProcessPoolExecutor
from PIL import Image, ImageDraw, ImageFont, ImageFilter
R = os.path.dirname(os.path.abspath(__file__)); OUT = R + '/textures/'
# ---------------------------------------------------------------- DDS
def bc1(im):
    h, w = im.shape[:2]; b = im[:, :, :3].astype(np.float32).reshape(h // 4, 4, w // 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3)
    m = b.mean(1, keepdims=True); d = b - m; c = np.einsum('nij,nik->njk', d, d); v = np.ones((len(b), 3), np.float32)
    for _ in range(6): v = np.einsum('njk,nk->nj', c, v); v /= np.abs(v).max(1, keepdims=True) + 1e-9
    v /= np.linalg.norm(v, axis=1, keepdims=True) + 1e-9; p = np.einsum('nij,nj->ni', d, v)
    lo, hi = p.min(1), p.max(1); ins = (hi - lo) / 24; e0 = m[:, 0] + v * (hi - ins)[:, None]; e1 = m[:, 0] + v * (lo + ins)[:, None]
    def q(e): e = np.clip(e, 0, 255); return (np.round(e[:, 0] * 31 / 255).astype(np.uint16) << 11) | (np.round(e[:, 1] * 63 / 255).astype(np.uint16) << 5) | np.round(e[:, 2] * 31 / 255).astype(np.uint16)
    a, z = q(e0), q(e1); s = a < z; a, z = np.where(s, z, a), np.where(s, a, z)
    def dq(x): return np.stack([(x >> 11) * 255 / 31, ((x >> 5) & 63) * 255 / 63, (x & 31) * 255 / 31], 1).astype(np.float32)
    A, Z = dq(a), dq(z); pal = np.stack([A, Z, (2 * A + Z) / 3, (A + 2 * Z) / 3], 1)
    i = ((b[:, :, None] - pal[:, None]) ** 2).sum(3).argmin(2).astype(np.uint32); i[a == z] = 0
    bits = (i << (2 * np.arange(16, dtype=np.uint32))).sum(1).astype(np.uint32)
    o = np.zeros(len(b), np.dtype([('a', '<u2'), ('z', '<u2'), ('i', '<u4')])); o['a'], o['z'], o['i'] = a, z, bits; return o
def bc4(a):
    h, w = a.shape; b = a.astype(np.float32).reshape(h // 4, 4, w // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16)
    hi, lo = np.ceil(b.max(1)), np.floor(b.min(1)); t = np.round((hi[:, None] - b) / np.maximum(hi - lo, 1)[:, None] * 7).astype(np.uint64)
    i = np.where(t == 0, 0, np.where(t == 7, 1, t + 1)).astype(np.uint64); i[hi == lo] = 0
    bits = (i << (3 * np.arange(16, dtype=np.uint64))).sum(1); v = hi.astype(np.uint64) | (lo.astype(np.uint64) << np.uint64(8)) | (bits << np.uint64(16)); return v.astype('<u8')
def save(name, im, alpha=False):
    im = np.asarray(im); im = np.clip(im, 0, 255).astype(np.uint8)
    if im.ndim == 2: im = np.repeat(im[:, :, None], 3, 2)
    h, w = im.shape[:2]; data = b''; n = 0; cur = Image.fromarray(im)
    while True:
        a = np.asarray(cur)
        if alpha:
            o = np.zeros(cur.width * cur.height // 16, np.dtype([('a', '<u8'), ('c', bc1(np.zeros((4, 4, 3))).dtype)])); o['a'] = bc4(a[:, :, 3]); o['c'] = bc1(a); data += o.tobytes()
        else: data += bc1(a).tobytes()
        n += 1
        if min(cur.size) <= 4: break
        cur = cur.resize((cur.width // 2, cur.height // 2), Image.BOX)
    hdr = struct.pack('<4sIIIIIII', b'DDS ', 124, 0xA1007, h, w, w * h // (1 if alpha else 2), 0, n) + b'\0' * 44
    hdr += struct.pack('<II4sIIIII', 32, 4, b'DXT5' if alpha else b'DXT1', 0, 0, 0, 0, 0) + struct.pack('<IIIII', 0x401008, 0, 0, 0, 0)
    open(OUT + name + '.dds', 'wb').write(hdr + data)
# ---------------------------------------------------------------- noise (tileable by construction)
def rng(s): return np.random.default_rng(abs(hash(s)) % 2**32 if not isinstance(s, int) else s)
def noise(S, beta=2.0, lo=1, hi=1e9, seed=0, ax=1, ay=1):
    r = np.random.default_rng(seed); f = np.fft.rfft2(r.standard_normal((S, S))); fy = np.fft.fftfreq(S) * S; fx = np.fft.rfftfreq(S) * S
    k = np.sqrt((fx[None] * ax) ** 2 + (fy[:, None] * ay) ** 2); g = np.where((k >= lo) & (k <= hi), 1 / np.maximum(k, 1e-3) ** (beta / 2 + .5), 0)
    n = np.fft.irfft2(f * g, (S, S)); return (n / n.std()).astype(np.float32)
def grid(S): y, x = np.mgrid[0:S, 0:S].astype(np.float32); return x / S, y / S
def smooth(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def blur(a, r):
    S = a.shape; fy = np.fft.fftfreq(S[0]); fx = np.fft.rfftfreq(S[1]); g = np.exp(-2 * (math.pi * r) ** 2 * (fx[None] ** 2 + fy[:, None] ** 2)); return np.fft.irfft2(np.fft.rfft2(a) * g, S).astype(np.float32)
def col(c): return np.array(tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)), np.float32)
def nrm(h, k, size=512):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k; l = np.sqrt(dx * dx + dy * dy + 1)
    n = np.stack([-dx / l, -dy / l, 1 / l], 2) * 127.5 + 127.5; im = Image.fromarray(np.clip(n, 0, 255).astype(np.uint8)); return np.asarray(im.resize((size, size), Image.BOX))
def mat(name, rgb, h=None, bump=1.0, spec=60, size=512):
    """rgb: S x S x 3 0..255; h: height 0..1 (scaled by bump, in texels); spec: number or map"""
    save('kit_' + name, rgb)
    if h is not None: save(f'kit_{name}_n', nrm(h, bump * 4, size))
    s = np.full((size, size), spec, np.float32) if np.isscalar(spec) else np.asarray(Image.fromarray(np.clip(spec, 0, 255).astype(np.uint8)).resize((size, size), Image.BOX))
    save(f'kit_{name}_s', s)
def tint(base, v): return base[None, None] * v[..., None]
def bricks(S, nx, ny, joint, off=.5, seed=1, round_=0):
    """running bond: per-brick random id 0..1, distance to the joint (in texels), local u, v"""
    x, y = grid(S); r = np.floor(y * ny); u = x * nx + (r % 2) * off; c = np.floor(u); fu, fv = u - c, y * ny - r
    d = np.minimum(np.minimum(fu, 1 - fu) * S / nx, np.minimum(fv, 1 - fv) * S / ny); q = np.random.default_rng(seed).random((ny, nx)).astype(np.float32); return q[r.astype(int) % ny, c.astype(int) % nx], d - joint / 2, fu, fv
T = {}
def gen(f): T[f.__name__] = f; return f
# ---------------------------------------------------------------- walls
PL = dict(white='#eeebe4', cream='#efe3c8', sand='#d9c4a0', coral='#e8937c', mint='#a9d8c4', sky='#a7cbe0', lemon='#f0dc92', lilac='#c6b2dc', terra='#c06f4e', rose='#ecb9bd', char='#3c3e43', grey='#a9aaa8', teal='#3f8488', navy='#2b3a55')
@gen
def plaster():
    S = 512; big, fine, st = noise(S, 2.4, 1, 24, 3), noise(S, 1, 20, 200, 4), noise(S, 2, 1, 60, 5, 6, .4)
    v = 1 + big * .018 + fine * .014 - np.clip(st - .6, 0, 9) * .035
    for k, c in PL.items(): save('kit_plaster_' + k, tint(col(c), v))
    h = fine * .07 + noise(S, 1.4, 6, 60, 8) * .02; save('kit_plaster_n', nrm(h, 2)); save('kit_plaster_s', 34 + fine * 5)
@gen
def concrete():
    S = 1024; b, f = noise(S, 2.6, 1, 30, 11), noise(S, .8, 30, 500, 12); x, y = grid(S)
    v = .62 + b * .028 + f * .016; ju = np.minimum((x * 2) % 1, 1 - (x * 2) % 1) * S / 2; jv = np.minimum((y * 4) % 1, 1 - (y * 4) % 1) * S / 4; j = np.minimum(ju, jv)
    q = np.random.default_rng(5).random((4, 2)).astype(np.float32); v += (q[(y * 4).astype(int) % 4, (x * 2).astype(int) % 2] - .5) * .05; h = smooth(0, 5, j)
    for u0 in (.06, .44):
        for v0 in (.2, .8):
            r = np.hypot(((x * 2) % 1 - u0 * 1 - (.0)) * S / 2, ((y * 4) % 1 - v0) * S / 4); h = np.minimum(h, smooth(5, 8, r)); 
    v = v * (.62 + .38 * h); mat('concrete', tint(np.array([255, 252, 245], np.float32), v), h * .8 + f * .03, 1.4, 40 + b * 8)
    v = .56 + b * .05 + f * .03; pit = np.clip(noise(S, 1, 60, 300, 13) - 2, 0, 1); mat('concraw', tint(np.array([255, 251, 243], np.float32), v - pit * .15), f * .08 - pit * .6 + b * .1, 1.5, 26)
@gen
def travertine():
    S = 1024; q, d, fu, fv = bricks(S, 2, 4, 3, .5, 7); L = noise(S, 2.2, 1, 200, 21, .35, 3.2); f = noise(S, 1, 30, 400, 22)
    pit = np.clip(noise(S, 1, 20, 200, 23, .5, 2.4) - 1.7, 0, 1.2); v = 1 + L * .045 + f * .012 + (q - .5) * .09 - pit * .22; h = smooth(0, 3, d) - pit * .5; v *= .7 + .3 * smooth(-1, 3, d)
    mat('travertine', tint(col('#ddcdb0'), v), h, 1.0, 70 - pit * 50 + f * 4)
    mat('limestone', tint(col('#e6e1d6'), 1 + L * .02 + f * .014 + (q - .5) * .05) * (.72 + .28 * smooth(-1, 3, d))[..., None], h, .8, 55)
@gen
def brick():
    S = 1024; f = noise(S, 1.2, 10, 400, 31); b = noise(S, 2, 1, 20, 32)
    for nm, c0, c1, m in (('brick', '#8d4a36', '#b0694c', '#b7ad9d'), ('brickw', '#dcd8cf', '#efece4', '#cfcac0'), ('brickd', '#3b3432', '#57504c', '#2a2726')):
        q, d, fu, fv = bricks(S, 8, 24, 5, .5, 33); w = smooth(0, 3.5, d + f * .6)[..., None]; k = np.clip(q + b * .12, 0, 1)[..., None]
        bc = (col(c0) * (1 - k) + col(c1) * k) * (1 + f * .05)[..., None]; mc = tint(col(m), 1 + f * .05); mat(nm, mc * (1 - w) + bc * w, w[..., 0] * .8 + f * .05, 1.6, 22 + w[..., 0] * 14)
@gen
def metal():
    S = 512; x, y = grid(S); f = noise(S, 1.2, 4, 200, 41, .15, 3); g = noise(S, 2, 1, 20, 42)
    j = np.minimum(np.minimum(x, 1 - x), np.minimum(y * 2 % 1, 1 - y * 2 % 1) / 2) * S; h = smooth(0, 3, j)
    for nm, c, sp in (('metalw', '#e9eaea', 120), ('metald', '#2b2d31', 130), ('metalg', '#9b9fa3', 150)): mat(nm, tint(col(c), (1 + f * .012 + g * .012) * (.45 + .55 * h)), h, 1.0, sp + f * 6)
    b = noise(S, .6, 2, 250, 43, .05, 1)
    for nm, c, sp in (('brass', '#b98a45', 200), ('steel', '#b9bcc0', 215), ('black', '#17181b', 120), ('bronze', '#5a4633', 170)): mat(nm, tint(col(c), 1 + b * .035), b * .012, .5, sp + b * 8, 256)
    for nm, c in (('seam', '#5b6b6e'), ('seamr', '#8c4a3a'), ('seamg', '#3f5a4d')):
        u = (x * 5) % 1; h = smooth(.0, .02, u) * (1 - smooth(.05, .07, u)); mat('roof' + nm, tint(col(c), 1 + g * .03 + f * .012 - h * .06), h, 2.2, 110)
@gen
def wood():
    S = 1024; x, y = grid(S)
    def grain(seed, along, ax=.12, bx=2.4): return noise(S, 1.7, 1, 400, seed, *((bx, ax) if along == 'x' else (ax, bx)))   # along the board (it ran across)
    def boards(nm, c0, c1, n, joint, along, bump, sp, seed, len_=0, bevel=4, dark=.28):
        t = (y if along == 'x' else x) * n; i = np.floor(t); fr = t - i; rr = np.random.default_rng(seed); g = grain(seed, along); g2 = noise(S, 1.2, 8, 500, seed + 1, *((1, .06) if along == 'x' else (.06, 1)))
        sh = (rr.random(n) * S).astype(int); ii = i.astype(int) % n; yy, xx = np.mgrid[0:S, 0:S]
        g = g[yy, (xx + sh[ii]) % S] if along == 'x' else g[(yy + sh[ii]) % S, xx]; q = rr.random(n)[ii].astype(np.float32); d = np.minimum(fr, 1 - fr) * S / n - joint / 2
        if len_:
            u = ((x if along == 'x' else y) * len_ + rr.random(n)[ii]); k = np.floor(u).astype(int) % len_; fu = u - np.floor(u); d = np.minimum(d, np.minimum(fu, 1 - fu) * S / len_ - joint / 2); q = rr.random((n, len_))[ii, k].astype(np.float32)
        w = np.clip(.5 + g * .17 + (q - .5) * .55, 0, 1)[..., None]; h = smooth(0, bevel, d); rgb = (col(c0) * (1 - w) + col(c1) * w) * ((1 + g2 * .03) * (dark + (1 - dark) * h))[..., None]; mat(nm, rgb, h * bump + g2 * .006, 1.4, sp + g2 * 6)
    boards('deck', '#7d5a3c', '#a67d55', 8, 9, 'x', 1, 40, 51, 2); boards('slat', '#8a5a36', '#b98350', 16, 16, 'y', 2.2, 55, 52, 0, 7); boards('slatd', '#2c211b', '#49382c', 16, 16, 'y', 2.2, 60, 53, 0, 7)
    boards('oak', '#b48e62', '#d2b083', 6, 1.6, 'x', .5, 95, 54, 2, 2, .62); boards('oakd', '#5b4030', '#7e5a42', 6, 1.6, 'x', .5, 100, 55, 2, 2, .55); boards('panel', '#7a5238', '#94684a', 2, 3, 'y', .5, 85, 56, 0, 2); boards('fence', '#e4e0d6', '#f2efe8', 8, 14, 'y', 1.4, 40, 57, 0, 5)
    # chevron oak
    n = 8; u = x * n; c = np.floor(u); fu = u - c; sl = np.where(c % 2 == 0, fu, 1 - fu) * .5; t = (y * 16 + sl * 2) ; i = np.floor(t); fr = t - i; q = np.random.default_rng(58).random((n, 16)).astype(np.float32)[c.astype(int) % n, i.astype(int) % 16]
    d = np.minimum(np.minimum(fr, 1 - fr) * S / 16, np.minimum(fu, 1 - fu) * S / n) - .9; g = noise(S, 1.5, 4, 400, 59, 1, .5); h = smooth(0, 2, d); w = np.clip(.5 + g * .10 + (q - .5) * .7, 0, 1)[..., None]
    mat('chevron', (col('#a98257') * (1 - w) + col('#cfae80') * w) * (.66 + .34 * h)[..., None], h * .5, 1.2, 100)
@gen
def roofs():
    S = 1024; x, y = grid(S); f = noise(S, 1.2, 8, 400, 61); b = noise(S, 2.2, 1, 16, 62)
    n, m = 10, 8; r = np.floor(y * m); u = x * n; c = np.floor(u); fu = u - c; fv = y * m - r; q = np.random.default_rng(63).random((m, n)).astype(np.float32)[r.astype(int) % m, c.astype(int) % n]
    hump = np.sin(np.pi * np.clip((fu - .08) / .62, 0, 1)); pan = np.where(fu > .7, .15 * np.cos((fu - .85) / .15 * np.pi / 2), 0); h = np.maximum(hump, pan) * (.72 + .28 * fv); sh = (.34 + .66 * np.clip(hump * 1.3 + pan, 0, 1)) * (.55 + .45 * smooth(0, .12, fv))
    k = np.clip(q + b * .15, 0, 1)[..., None]; mat('tile', (col('#a04f30') * (1 - k) + col('#cf8456') * k) * (sh * (1 + f * .05))[..., None], h, 3.2, 26)
    g = noise(S, .3, 40, 500, 64); st = np.clip(noise(S, 2.4, 1, 12, 65) - .5, 0, 9); mat('roofg', tint(np.array([196, 192, 184], np.float32), .72 + g * .09 - st * .07), g * .25, 1.2, 18)
    j = np.minimum(x * 4 % 1, 1 - x * 4 % 1) * S / 4; mat('roofw', tint(np.array([226, 226, 222], np.float32), (.93 + b * .02 + f * .01 - st * .05) * (.86 + .14 * smooth(0, 4, j))), smooth(0, 5, j) * .4, 1, 40)
# ---------------------------------------------------------------- grounds
@gen
def g_grass():
    S = 1024
    def blades(name, pal, n, L0, L1, base, seed, bump=1.4, spec=10, flowers=()):
        r = np.random.default_rng(seed); im = Image.new('RGB', (S * 2, S * 2)); g = noise(S, 1.5, 2, 40, seed + 1); g2 = noise(S, .8, 20, 500, seed + 2)
        b = col(base) * np.clip(1 + g * .1 + g2 * .16, .4, 1.6)[..., None]; im = Image.fromarray(np.clip(b, 0, 255).astype(np.uint8)); hi = Image.new('L', (S, S), 40); d = ImageDraw.Draw(im); dh = ImageDraw.Draw(hi)
        X = r.random((n, 2)) * S; A = r.random(n) * 6.283; Ln = L0 + r.random(n) * (L1 - L0); P = np.array([col(c) for c in pal]); C = P[r.integers(0, len(P), n)]; T = np.arange(n) / n; W = np.where(r.random(n) < .3, 3, 2)
        clump = g[X[:, 1].astype(int) % S, X[:, 0].astype(int) % S]; K = np.clip((.55 + .6 * T) * (1 + clump * .12), .3, 1.35); C = np.clip(C * K[:, None], 0, 255).astype(int); H = (60 + 190 * T).astype(int)
        for q in range(n):
            x, y = X[q]; dx, dy = math.cos(A[q]) * Ln[q], math.sin(A[q]) * Ln[q]; c = tuple(C[q])
            for ox in (0, S) if x + dx < 0 else (0, -S) if x + dx > S else (0,):
                for oy in (0, S) if y + dy < 0 else (0, -S) if y + dy > S else (0,): d.line((x + ox, y + oy, x + dx + ox, y + dy + oy), fill=c, width=int(W[q])); dh.line((x + ox, y + oy, x + dx + ox, y + dy + oy), fill=int(H[q]), width=int(W[q]))
        for f in flowers:
            for x, y in r.random((26, 2)) * S: d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=f)
        mat(name, np.asarray(im, np.float32), np.asarray(hi, np.float32) / 255, bump, spec)
    blades('meadow', ['#6f8a3a', '#86a04a', '#5d7a30', '#9aa85a', '#7d8f44'], 26000, 8, 26, '#5a5f30', 301, flowers=('#e8e0b0',)); blades('lush', ['#3f6b28', '#4f7f30', '#35602a', '#5d8f3a', '#48752c'], 30000, 9, 28, '#2f4a20', 302)
    blades('jungle', ['#4a5a2c', '#5d6a34', '#3b5228', '#6a5a38', '#53703a', '#7a6a44'], 14000, 10, 34, '#4a3e28', 303)
@gen
def grounds():
    S = 1024; x, y = grid(S); f = noise(S, .5, 60, 512, 71); b = noise(S, 2.2, 1, 20, 72); f2 = noise(S, 1.2, 10, 200, 73)
    cr = np.abs(noise(S, 2.6, 2, 60, 74)); crack = np.clip(1 - cr * 26, 0, 1) * (noise(S, 2, 1, 5, 75) > .7); mat('asphalt', tint(np.array([255, 253, 250], np.float32), .235 + f * .026 + b * .014 - crack * .09), f * .18 - crack * .5, 1.2, 30 + f * 9)
    mat('apron', tint(np.array([255, 250, 240], np.float32), (.56 + b * .025 + f * .012) * (.7 + .3 * smooth(0, 4, np.minimum(np.minimum(x * 2 % 1, 1 - x * 2 % 1), np.minimum(y * 2 % 1, 1 - y * 2 % 1)) * S / 2))), smooth(0, 5, np.minimum(np.minimum(x * 2 % 1, 1 - x * 2 % 1), np.minimum(y * 2 % 1, 1 - y * 2 % 1)) * S / 2) * .6 + f * .04, 1, 28)
    def slabs(nm, nx, ny, off, c0, c1, joint, sp, seed, jc=.62, sprk=.03):
        q, d, fu, fv = bricks(S, nx, ny, joint, off, seed); k = np.clip(q * .85 + b * .06 + .08, 0, 1)[..., None]; h = smooth(0, 3, d); st = np.clip(noise(S, 1.6, 2, 60, seed + 1) - 1.2, 0, 2) * .05
        mat(nm, (col(c0) * (1 - k) + col(c1) * k) * ((1 + f * sprk - st) * (jc + (1 - jc) * h))[..., None], h * .8 + f * .03, 1.2, sp + (q - .5) * 20)
    slabs('pave', 4, 8, .5, '#918e88', '#a8a49c', 4, 34, 76); slabs('paved', 4, 8, .5, '#565658', '#77767a', 4, 50, 77); slabs('pavew', 2, 4, .5, '#958266', '#a69377', 4, 38, 78); slabs('pavel', 3, 3, 0, '#908b81', '#9f9a90', 3, 60, 79)
    slabs('walk', 2, 2, 0, '#87837b', '#918d84', 6, 24, 80, .55); slabs('cobble', 16, 24, .5, '#7a7571', '#9f9890', 7, 40, 81, .4, .05)
    # seafront: wave mosaic of little stones
    w = np.sin((y * 2 + .16 * np.sin(x * 2 * np.pi * 2)) * 2 * np.pi); q, d, *_ = bricks(S, 40, 40, 3, .5, 82); k = smooth(-.04, .04, w + (q - .5) * .05)[..., None]; h = smooth(0, 2, d)
    mat('wave', (col('#e9e3d5') * k + col('#3b4a54') * (1 - k)) * ((.9 + q * .16) * (.7 + .3 * h))[..., None], h * .4, 1.1, 60)
    g = noise(S, .7, 20, 512, 83); g2 = noise(S, 1.8, 2, 60, 84); k = np.clip(.5 + g * .16 + g2 * .16, 0, 1)[..., None]; mat('lawn', col('#3d5a26') * (1 - k) + col('#7c9446') * k, g * .3, 1.6, 12)
    k = np.clip(.5 + noise(S, .4, 30, 400, 85) * .2, 0, 1)[..., None]; mat('gravel', col('#6f685c') * (1 - k) + col('#a39a8a') * k, k[..., 0], 2.4, 16); mat('soil', tint(col('#5a432f'), 1 + g * .12 + g2 * .1), g * .4, 1.8, 10)
    r = noise(S, 1, 6, 300, 86, 1, .5); mat('kerb', tint(col('#c9c5bc'), .92 + f * .03 + b * .03), f * .05, 1, 30, 256)
    wr = np.clip(noise(256, .9, 6, 120, 87) - 1.1, 0, 1); 
    for nm, c in (('paintw', '#e6e4dc'), ('painty', '#e2ab2c'), ('paintr', '#b5402f'), ('paintb', '#2b5f94'), ('paintg', '#3c7a58')): mat(nm, tint(col(c), .93 + noise(256, .6, 10, 120, 88) * .04 - wr * .45), noise(256, .5, 20, 128, 89) * .1, 1, 40, 128)
    q, d, *_ = bricks(512, 16, 16, 2, 0, 90); k = q[..., None]; h = smooth(0, 1.6, d); mat('pool', (col('#1f7f9b') * (1 - k) + col('#63c3cf') * k) * (.8 + .2 * h)[..., None], h * .5, 1, 170); q, d, *_ = bricks(512, 8, 8, 2, 0, 91); mat('zellige', (col('#0f5a52') * (1 - q[..., None]) + col('#2f8d7c') * q[..., None]) * (.7 + .3 * smooth(0, 2, d))[..., None], smooth(0, 3, d) * .6 + noise(512, 2, 4, 40, 92) * .1, 1.2, 190)
    q, d, *_ = bricks(512, 8, 16, 2, .5, 93); mat('subway', tint(np.array([238, 238, 234], np.float32), (.97 + q * .04) * (.72 + .28 * smooth(0, 2, d))), smooth(0, 4, d) * .7, 1.2, 190)
# ---------------------------------------------------------------- stone and interior finishes
@gen
def marble():
    S = 1024; w1, w2 = noise(S, 2.6, 1, 60, 101), noise(S, 2.4, 1, 60, 102); x, y = grid(S)
    # veins that run across the slab in a few directions, bent by slow noise, thinning out and coming back; a finer web crosses them
    bend, edge = noise(S, 3.2, 1, 24, 103), noise(S, 2.2, 4, 160, 104)
    def veins(a, b, warp, thin, seed):
        t = a * x + b * y + bend * warp + w2 * warp * .5 + edge * .012 + seed * .37; d = np.abs(t - np.floor(t) - .5) / math.hypot(a, b) * S
        body = smooth(-.9, 1.5, noise(S, 2.2, 1, 14, seed)); wide = thin * (.35 + 1.5 * body)
        return np.clip(1 - d / wide, 0, 1) ** .8 * (.15 + .85 * body), np.clip(1 - d / (wide * 14), 0, 1) ** 2 * body
    p, pc = veins(1, 1, .22, 3.4, 120); q, qc = veins(2, -1, .20, 1.7, 121); r, _ = veins(-1, 3, .26, 1.2, 122); f, _ = veins(3, 2, .30, .9, 123)
    vn = np.clip(np.maximum(np.maximum(p, q * .6), np.maximum(r * .4, f * .3)) + (pc + qc * .6) * .20, 0, 1); v2 = np.clip(veins(1, 2, .24, 1.6, 124)[0] * .8 + pc * .25, 0, 1)
    m = lambda a, c, k: a * (1 - k[..., None]) + col(c) * k[..., None]
    base = tint(col('#f0eeea'), 1 + w1 * .012); mat('marblew', m(m(base, '#8f8d8c', vn * .55), '#b9a27c', v2 * .28), w1 * 0, 1, 205)
    base = tint(col('#17181a'), 1 + w1 * .06); mat('marbled', m(m(base, '#d8d3c8', vn * .62), '#a5813f', v2 * .45), w1 * 0, 1, 215)
    base = tint(col('#23483d'), 1 + w1 * .06); mat('marbleg', m(m(base, '#cfd8c8', vn * .42), '#0f2822', v2 * .5), w1 * 0, 1, 210)
    chips = noise(S, .4, 60, 300, 106); c2 = noise(S, .4, 60, 300, 107); b = tint(col('#e3ded4'), 1 + w1 * .01); b = m(b, '#8e8578', smooth(1.1, 1.3, chips)); b = m(b, '#c08a64', smooth(1.4, 1.6, c2)); mat('terrazzo', m(b, '#4d5350', smooth(1.5, 1.7, -chips)), chips * .002, 1, 165)
    f = noise(S, 2.2, 2, 90, 108); f2 = noise(S, 1, 40, 500, 109)
    for nm, c in (('micro', '#b8b1a6'), ('microd', '#4c4a48'), ('microg', '#8c9284')): mat(nm, tint(col(c), 1 + f * .035 + f2 * .008), f * .03, 1, 62 + f * 9)
@gen
def fabric():
    S = 512; x, y = grid(S); wv = (np.sin(x * 2 * np.pi * 96) * np.sin(y * 2 * np.pi * 96)); n = noise(S, 1.4, 2, 90, 111); th = noise(S, .8, 10, 256, 112, .1, 2) + noise(S, .8, 10, 256, 113, 2, .1)
    for nm, c in (('linen', '#d8cfbf'), ('linend', '#5a5f66'), ('lineng', '#7d8a72'), ('linenb', '#36506a'), ('linenr', '#a7604a')): mat(nm, tint(col(c), 1 + wv * .035 + n * .02 + th * .025), wv * .3 + th * .06, 1, 14)
    for nm, c in (('carpet', '#a89c8c'), ('carpetd', '#3d3f45'), ('carpetb', '#27405c')): mat(nm, tint(col(c), 1 + noise(S, .4, 40, 256, 114) * .07 + n * .03), noise(S, .4, 40, 256, 115) * .4, 1.4, 8)
    # ribbed wall panels, acoustic slats, woven cane
    u = x * 24 % 1; r = np.sin(np.pi * u)
    for nm, c, sp in (('rib', '#e6e0d5', 40), ('ribd', '#2e3034', 70), ('ribg', '#4f6a5c', 45)): mat(nm, tint(col(c), .62 + .38 * r), r, 2.4, sp)
    cane = np.maximum(np.abs(np.sin((x + y) * 2 * np.pi * 16)), np.abs(np.sin((x - y) * 2 * np.pi * 16))); mat('cane', tint(col('#c9a573'), .45 + .6 * smooth(.5, 1, cane)), cane, 2, 40)
    for nm, c in (('leaf', '#1f4a3a'), ('leafb', '#1f3550')):   # big tropical leaves wallpaper
        im = Image.new('RGB', (1024, 1024), tuple(int(v * .55) for v in col(c))); d = ImageDraw.Draw(im); rr = np.random.default_rng(7)
        for k in range(150):
            cx, cy, a, L = rr.random() * 1024, rr.random() * 1024, rr.random() * 6.28, 90 + rr.random() * 120; sh = .7 + .7 * k / 150 * rr.random() + .15; cc = tuple(int(min(255, v * sh * f)) for v, f in zip(col(c), (1, 1.05, 1)))
            for ox in (-1024, 0, 1024):
                for oy in (-1024, 0, 1024):
                    if not (-250 < cx + ox < 1274 and -250 < cy + oy < 1274): continue
                    P = []; Q = []
                    for t in np.linspace(0, 1, 14): ww = math.sin(math.pi * t ** .8) * L * .26; px, py = cx + ox + math.cos(a) * L * (t - .5) * 2, cy + oy + math.sin(a) * L * (t - .5) * 2; P.append((px - math.sin(a) * ww, py + math.cos(a) * ww)); Q.append((px + math.sin(a) * ww, py - math.cos(a) * ww))
                    d.polygon(P + Q[::-1], fill=cc); d.line((cx + ox - math.cos(a) * L, cy + oy - math.sin(a) * L, cx + ox + math.cos(a) * L, cy + oy + math.sin(a) * L), fill=tuple(int(min(255, v * 1.35)) for v in cc), width=3)
        mat(nm, np.asarray(im), noise(1024, 1, 40, 300, 116) * .02, 1, 26)
# ---------------------------------------------------------------- windows: what is seen behind the glass, by day and by night (same cells)
# (rooms behind windows and shops: tools_gen_rooms.py)
def font(names, size):
    for n in names.split(','):
        if os.path.exists(F + n): return ImageFont.truetype(F + n, size)
    return ImageFont.truetype(F + 'arialbd.ttf', size)
def neon(d, im, xy, text, fnt, c, w=3, fill=True):
    g = Image.new('RGB', im.size); q = ImageDraw.Draw(g); q.text(xy, text, font=fnt, fill=c, anchor='mm', stroke_width=w, stroke_fill=c); a = np.asarray(g).astype(np.float32); b = np.asarray(g.filter(ImageFilter.GaussianBlur(10))).astype(np.float32); e = np.asarray(g.filter(ImageFilter.GaussianBlur(3))).astype(np.float32)
    core = Image.new('L', im.size); ImageDraw.Draw(core).text(xy, text, font=fnt, fill=255, anchor='mm'); k = np.asarray(core.filter(ImageFilter.GaussianBlur(1))).astype(np.float32)[..., None] / 255; return np.asarray(im).astype(np.float32) + b * .8 + e * .5 + a * .5 + k * 170
SIGNS = ['MAREA', 'Coralina', 'BAHIA', 'Luna Rosa', 'EL FLAMENCO', 'Oasis', 'TROPICO', 'CLUB 88', 'NEON PALACE', 'Mercado', 'SURF BAR', 'Miramar', 'CINE SOL', 'Salsa', 'HOTEL', 'Volcan', 'CAFE', 'Heladeria', 'MARINA', 'Casa Lola', 'RADIO 97', 'Arcade', 'FARMACIA', 'Tacos', 'ISLA NEON', 'Playa Sur', 'DISCO', 'Sushi', 'GARAGE', 'Lavanda', 'TERMINAL', 'Aloha']
@gen
def signs():   # 4 x 8 cells of 512 x 128, black = nothing (emissive)
    cs = ['#ff3fae', '#35e6ff', '#ffb52e', '#a45cff', '#ff5a3c', '#3dffa8', '#ff6fd8', '#6fd0ff']; im = Image.new('RGB', (2048, 1024)); a = np.asarray(im).astype(np.float32); fs = ['BROADW.TTF,bahnschrift.ttf', 'BRUSHSCI.TTF,segoescb.ttf', 'impact.ttf', 'Gabriola.ttf,segoesc.ttf']
    for i, s in enumerate(SIGNS):
        script = s != s.upper(); f = font('BRUSHSCI.TTF,segoescb.ttf' if script else ('BROADW.TTF,bahnschrift.ttf' if i % 3 else 'impact.ttf,arialbd.ttf'), 92); b = f.getbbox(s, stroke_width=3)
        if b[2] - b[0] > 470: f = f.font_variant(size=int(92 * 470 / (b[2] - b[0])))
        cell = Image.new('RGB', (512, 128)); a[i // 4 * 128:i // 4 * 128 + 128, i % 4 * 512:i % 4 * 512 + 512] = neon(None, cell, (256, 64), s, f, tuple(int(v) for v in col(cs[i % 8])))
    save('kit_signs', a)
    for nm, c in (('pink', '#ff3fae'), ('cyan', '#35e6ff'), ('amber', '#ffae3a'), ('violet', '#9a55ff'), ('green', '#3dffa8'), ('white', '#fff1dc'), ('cool', '#e4f1ff'), ('red', '#ff3b2f'), ('warm', '#ffcf94')):
        y = np.abs(np.linspace(-1, 1, 32))[:, None, None]; save('kit_neon_' + nm, (np.ones((32, 32, 1)) * (col(c) * (.75 + .25 * (1 - y)) + 90 * (1 - y) ** 2)))
@gen
def lava():
    S = 512; w = noise(S, 2.4, 1, 40, 131); c = np.abs(noise(S, 2.6, 2, 60, 132) + w * .2); h = np.clip(1 - c * 2.0, 0, 1) ** 1.6; mat('lavarock', tint(col('#2c2724'), 1 + w * .12 + noise(S, 1, 10, 256, 133) * .12), noise(S, 1.4, 6, 200, 134) * .3, 2, 30)
@gen
def lava_():
    # moving lava: plates of black crust with glowing seams (kit_lava, the crater's lake)
    def heat(t, crust, n):   # 0 cold .. 1 white hot
        t = np.clip(t, 0, 1); k = [0, .12, .3, .5, .72, .9, 1]; c = np.array([(16, 10, 9), (46, 12, 6), (150, 26, 4), (236, 72, 6), (255, 132, 16), (255, 196, 60), (255, 236, 150)], np.float32)
        return np.stack([np.interp(t, k, c[:, i]) for i in range(3)], 2) + (crust * n)[..., None] * np.array([26, 20, 18])
    S = 1024; wx, wy = noise(S, 2.6, 1, 24, 701) * .020, noise(S, 2.6, 1, 24, 702) * .020; fine = noise(S, 1.6, 8, 400, 703)
    e = cells(S, 34, 704, warp=(wx, wy))[-1]; e2 = cells(S, 150, 705, warp=(wx, wy))[-1]; pool = smooth(.55, 1.5, noise(S, 2.6, 1, 7, 706)); seam = np.exp(-(e / .0085) ** 1.1); small = np.exp(-(e2 / .0045) ** 1.2) * .5
    t = seam * .95 + small * .62 * (1 - seam) + pool * (.62 + fine * .06) + np.exp(-e / .03) * .22; save('kit_lava', heat(t, 1 - np.clip(t * 2.5, 0, 1), fine))
@gen
def misc():
    save('kit_flat_n', np.full((16, 16, 3), (128, 128, 255))); save('kit_flat_s', np.full((16, 16), 200))
    im = Image.new('RGB', (512, 512), (52, 56, 60)); d = ImageDraw.Draw(im); d.ellipse((40, 40, 472, 472), outline=(235, 225, 190), width=16); f = font('arialbd.ttf', 300); d.text((256, 262), 'H', font=f, fill=(235, 225, 190), anchor='mm'); mat('helipad', np.asarray(im), None, 1, 30)
    im = Image.new('RGB', (1024, 512), (180, 96, 58)); d = ImageDraw.Draw(im); L = lambda *a: d.line(a, fill=(240, 238, 230), width=6)   # basketball court 28 x 14
    d.rectangle((6, 6, 1018, 506), outline=(240, 238, 230), width=6); L(512, 0, 512, 512); d.ellipse((446, 190, 578, 322), outline=(240, 238, 230), width=6)
    for s in (0, 1): x0 = 6 if not s else 1018 - 212; d.rectangle((x0, 166, x0 + 212, 346), outline=(240, 238, 230), width=6, fill=(47, 92, 122)); cx = 60 if not s else 964; d.arc((cx - 246, 10, cx + 246, 502), -90 if not s else 90, 90 if not s else 270, fill=(240, 238, 230), width=6)
    mat('court', np.asarray(im).astype(np.float32) * (1 + np.random.default_rng(3).normal(0, .02, (512, 1024, 1))), np.random.default_rng(4).random((512, 1024)).astype(np.float32) * .25, 1, 30)
    # crosswalk-like stripes, awnings and parasols (stripes across u)
    x, y = grid(256)
    for nm, a, b in (('awnr', '#c8443a', '#f2ece0'), ('awnb', '#2d6f8e', '#f2ece0'), ('awng', '#3f7a58', '#f2ece0'), ('awny', '#e0a63a', '#f7f1e4')): k = (np.floor(x * 8) % 2)[..., None]; mat(nm, (col(a) * k + col(b) * (1 - k)) * (1 + noise(256, 1.5, 2, 60, 141) * .02)[..., None], noise(256, 1, 10, 100, 142) * .1, 1, 14, 128)
    h = np.zeros((256, 256), np.float32); m = (np.minimum(np.abs((x * 8 + y * 8) % 1 - .5), np.abs((x * 8 - y * 8) % 1 - .5)) < .07); im = np.zeros((256, 256, 4), np.float32); im[..., :3] = 150; im[..., 3] = m * 255; save('kit_mesh', im, True)
def g_veneer():
    S = 1024; x, y = grid(S)   # book-matched veneer, grain up the wall, no joints
    for name, a, b, c, seed in (('veneer', '#b98d5c', '#d9b483', '#8f6a42', 401), ('veneerd', '#4a2f1f', '#6f4a31', '#2e1c12', 402)):
        w = noise(S, 2.4, 1, 14, seed, 1, 5) * .035; f = noise(S, 1.2, 6, 500, seed + 1, 1, 26); p = noise(S, .6, 60, 500, seed + 2, 1, 14); ring = .5 + .5 * np.sin(2 * math.pi * (9 * (x + w) + .6 * noise(S, 2.2, 1, 6, seed + 3, 1, 3)))
        k = np.clip(.5 + .22 * (ring - .5) + .13 * f, 0, 1)[..., None]; im = col(a) * (1 - k) + col(b) * k; d = smooth(1.2, 2.6, p)[..., None] * .35; mat(name, im * (1 - d) + col(c) * d, np.clip(.5 + f * .1 - d[..., 0] * .5, 0, 1), .35, 70)
def cells(S, n, seed, sx=1.0, sy=1.0, warp=None):
    """tiling Voronoi blocks: id, offset to the block's centre (x, y), distance to the edge between blocks (all in 0..1 of the tile)"""
    from scipy.spatial import cKDTree
    r = np.random.default_rng(seed); p = r.random((n, 2)); P = np.concatenate([p + (i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)]); x, y = grid(S)
    if warp is not None: x = x + warp[0]; y = y + warp[1]
    q = np.stack([x % 1, y % 1], -1).reshape(-1, 2); d, k = cKDTree(P * (sx, sy)).query(q * (sx, sy), 2, workers=4); o = q - P[k[:, 0]]
    return (k[:, 0] % n).reshape(S, S), o[:, 0].reshape(S, S), o[:, 1].reshape(S, S), (d[:, 1] - d[:, 0]).reshape(S, S)
def g_terrain():
    S = 1024
    def rock(name, c0, c1, c2, seed, sx, sy, strat, spec=26, moss=None):
        w = (noise(S, 2.6, 1, 40, seed) * .018, noise(S, 2.6, 1, 40, seed + 1) * .018); h = np.zeros((S, S), np.float32); id0 = None
        for n, amp, sl, e in ((26, 1.0, 2.6, .05), (120, .42, 4.5, .035), (620, .16, 8, .02)):
            r = np.random.default_rng(seed + n); i, ox, oy, d = cells(S, n, seed + n, sx, sy, w); g = r.normal(0, sl, (n, 2)); h += amp * (r.random(n)[i] + g[i, 0] * ox + g[i, 1] * oy) - amp * .5 * (1 - smooth(0, e, d)); id0 = i if id0 is None else id0
        h += noise(S, 1.6, 6, 500, seed + 5) * .07 + noise(S, 1.4, 2, 300, seed + 6, 1, strat) * .1 * (strat > 1); h = (h - h.min()) / (h.max() - h.min()); lo = blur(h, 14); n3 = nrm(h, 26, S).astype(np.float32) / 127.5 - 1; lam = np.clip(.62 + .55 * (-.35 * n3[..., 0] - .62 * n3[..., 1] + .45 * n3[..., 2]), .3, 1.5); ao = np.clip(.8 + (h - lo) * 2.2, .3, 1.2) * lam
        k = np.clip(.5 + .2 * noise(S, 2.2, 1, 60, seed + 7) + .12 * (np.random.default_rng(seed + 8).random(26)[id0] - .5) * 2, 0, 1)[..., None]; im = col(c0) * (1 - k) + col(c1) * k
        v = smooth(1.1, 2.2, noise(S, 2.0, 2, 80, seed + 9, 1, strat))[..., None]; im = im * (1 - v * .7) + col(c2) * v * .7; im = im * ao[..., None] * (1 + noise(S, .6, 60, 512, seed + 10)[..., None] * .06)
        if moss: m = (smooth(.55, .8, h) * smooth(.2, 1.2, noise(S, 1.8, 2, 90, seed + 11)))[..., None] * .55; im = im * (1 - m) + col(moss) * m * (.8 + .3 * noise(S, .5, 40, 500, seed + 12)[..., None].clip(-1, 1))
        mat(name, im, h, 9, spec)
    rock('cliff', '#978b7b', '#c0b29c', '#7d6650', 601, 1, 1.5, 5, moss='#7a7f4c'); rock('cliffd', '#55565a', '#7b7a7a', '#7a553f', 641, 1.2, 1, 1); rock('seacliff', '#9a8a74', '#c4b295', '#77624c', 681, 1, 2.6, 8); rock('searock', '#74746c', '#98968a', '#4c5242', 721, 1, 1, 1, 40, moss='#4d5a34')
    S = 512; x, y = grid(S)
    def sand(name, c0, c1, seed, ripple, grit, spec, damp=0):
        w = noise(S, 2.6, 1, 10, seed) * .035; r = .5 + .5 * np.sin(2 * math.pi * (14 * (y + w) + 2 * x)); r = r ** 1.6 * ripple; b = noise(S, 2.4, 1, 14, seed + 1); f = noise(S, .3, 80, 400, seed + 2); h = r * .6 + b * .06 + f * .035
        k = np.clip(.5 + .16 * b + .1 * f + .25 * (r - ripple / 2), 0, 1)[..., None]; im = col(c0) * (1 - k) + col(c1) * k; st = np.random.default_rng(seed + 3); g = Image.new('L', (S * 2, S * 2)); d = ImageDraw.Draw(g); cg = Image.fromarray(np.clip(np.repeat(np.repeat(im, 2, 0), 2, 1), 0, 255).astype(np.uint8)); dc = ImageDraw.Draw(cg)
        for _ in range(grit): px, py = st.random(2) * (S * 2 - 24) + 12; q = 1.5 + st.random() ** 3 * 8; e = (px - q, py - q * .7, px + q, py + q * .7); d.ellipse(e, fill=int(120 + 135 * st.random())); t = .55 + .6 * st.random(); dc.ellipse(e, fill=tuple(int(min(255, v * t)) for v in (170, 156, 138))); dc.arc(e, 20, 160, fill=(70, 60, 48))
        im = np.asarray(cg.resize((S, S), Image.LANCZOS), np.float32); h = h + np.asarray(g.resize((S, S), Image.LANCZOS), np.float32) / 255 * .5; mat(name, im * (1 - damp), h, 2.2, spec); save(f'kit_{name}_h', np.clip(h / 1.2, 0, 1) * 255)
    sand('sandd', '#d3bd92', '#e6d5b0', 801, .5, 60, 18); sand('sandg', '#b9a582', '#cdbb98', 811, .1, 1500, 24); sand('sandw', '#a28a63', '#b8a078', 821, .35, 30, 90, .08); sand('dune', '#cdb98f', '#dccba4', 831, .15, 260, 16)
    for nm, fb, fc, fg, sd in (('lookr', .57, .2, .22, 841), ('lookg', .45, .29, .08, 851), ('looks', .13, .26, .39, 861)):   # which layer shows where: blue 1, green 2, cyan 3, black 0
        n = noise(S, 1.7, 2, 200, sd, 1, 2.2); m = noise(S, 1.9, 2, 200, sd + 1, 1, 2.2); im = np.zeros((S, S, 3), np.float32); B = n > np.quantile(n, 1 - fb - fc); G = (~B) & (m > np.quantile(m[~B], 1 - fg / (1 - fb - fc))); C = B & (m > np.quantile(m[B], 1 - fc / (fb + fc))); im[..., 2] = B * 255; im[..., 1] = (G | C) * 255; save('kit_' + nm, im)
    n = noise(S, .5, 40, 256, 851); n2 = noise(S, 2, 2, 30, 852); k = np.clip(.5 + .16 * n + .2 * n2, 0, 1)[..., None]; i, ox, oy, d = cells(S, 260, 853, 1, 1, (n2 * .006, n * .002)); st = (smooth(.02, .05, d) * (np.random.default_rng(5).random(260)[i] > .8))[..., None]; im = col('#6d573c') * (1 - k) + col('#9b8159') * k; mat('dirt', im * (1 - .25 * st) + col('#8f8573') * .25 * st, k[..., 0] * .4 + st[..., 0] * .4, 2, 14)
T['terrain'] = g_terrain
T['veneer'] = g_veneer
T['grass'] = g_grass
if __name__ == '__main__':
    fl = sys.argv[1:]; todo = [k for k in T if not fl or k in fl]
    with ProcessPoolExecutor(min(8, len(todo))) as ex:
        for k, r in [(k, ex.submit(T[k])) for k in todo]: r.result(); print(k, end=' ', flush=True)
    print(sum(os.path.getsize(OUT + f) for f in os.listdir(OUT) if f.startswith('kit_')) >> 20, 'MB', sum(f.startswith('kit_') for f in os.listdir(OUT)), 'files')
