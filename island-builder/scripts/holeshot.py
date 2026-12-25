"""holeshot.py: pictures of a city block from its zone dump, one colour per model, MAGENTA where nothing is drawn below the horizon, backs of faces left out as in the game.
  python scripts/holeshot.py mhc|hg <zone dir> <out.jpg> [A|B] "name;u,v,z;u,v,z[;fov]" ...      (eye; target; the block's own axes)"""
import sys, os, hashlib; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import numpy as np, holes, zone; from PIL import Image, ImageDraw
site, d, out = sys.argv[1:4]; a = sys.argv[4:]; want = a.pop(0) if a[0] in 'AB' else 'B'; z = zone.load(d); ids = dict(holes.sets(z))[want]
k = np.isin(z.vsrc, list(ids)); T, S = z.vis[k], z.vsrc[k]; rt = holes.RT(T, np.isin(S, [i for i in ids if holes.SEE.search(z.by[i]['archetype'])]))
col = {i: np.array([95 + b % 130 for b in hashlib.md5(z.by[i]['archetype'].encode()).digest()[:3]], float) for i in ids}; X = lambda p: np.r_[zone.xy(np.array([p[:2]]), site)[0], p[2]]
W, H = 960, 540; ims = []
for s in a:
    n, e, t, *f = s.split(';'); e, t = (X(list(map(float, q.split(',')))) for q in (e, t)); f = float(f[0]) if f else 65; w = t - e; w /= np.linalg.norm(w); r = np.cross(w, [0, 0, 1.]); r /= np.linalg.norm(r); u = np.cross(r, w); q = np.tan(np.radians(f / 2))
    x, y = np.meshgrid(np.linspace(-1, 1, W) * q, np.linspace(1, -1, H) * q * H / W); D = (w + x[..., None] * r + y[..., None] * u).reshape(-1, 3); D /= np.linalg.norm(D, axis=1)[:, None]; tt, i, _ = rt.cast(e, D, 2000); m = np.isfinite(tt); tr = rt.tri[i]
    nn = np.cross(tr[:, 1] - tr[:, 0], tr[:, 2] - tr[:, 0]); nn /= np.linalg.norm(nn, axis=1)[:, None] + 1e-9; C = np.stack([col[j] for j in S[i]]) * (.4 + .6 * abs(nn @ [.35, .5, .79]))[:, None]; g = np.exp(-tt / 400)[:, None]; C = np.where(m[:, None], C * g + 200 * (1 - g), np.where(D[:, 2:] < -.03, [[255, 0, 255]], [[150, 200, 255]]))
    im = Image.fromarray(C.reshape(H, W, 3).clip(0, 255).astype(np.uint8)); ImageDraw.Draw(im).text((8, 6), n, fill=(255, 255, 0), stroke_width=2, stroke_fill=(0, 0, 0)); ims.append(im); print(n, 'void', int((~m & (D[:, 2] < -.03)).sum()), 'px')
o = Image.new('RGB', (W * 2, H * ((len(ims) + 1) // 2))); [o.paste(im, (W * (j % 2), H * (j // 2))) for j, im in enumerate(ims)]; o.save(out, quality=88)
