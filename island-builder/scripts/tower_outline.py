# tower_outline.py <id>=<model>:<cut z in the model>... : the cut outlines of rockstar/towers drawn from above (debug/outline.png), for Towers.cs
import re, sys, numpy as np
from PIL import Image, ImageDraw
W = 900; im = Image.new('RGB', (W * len(sys.argv[1:]), W), 'white'); dr = ImageDraw.Draw(im)
for n, a in enumerate(sys.argv[1:]):
    name, r = a.split('='); mdl, cut = r.split(':'); cut = float(cut); s = open(f'rockstar/towers/{mdl}.ydr.xml', encoding='utf-8').read(); segs = []; low = []
    for g in re.findall(r'<VertexBuffer>.*?<Data>(.*?)</Data>.*?<IndexBuffer>.*?<Data>(.*?)</Data>', s, re.S):
        v = np.array([[float(q) for q in l.strip().split('   ')[0].split()] for l in g[0].strip().split('\n')]); t = np.array(g[1].split(), int).reshape(-1, 3)
        for p in v[t]:
            d = p[:, 2] - cut
            if (d <= 0).all(): low.append(p); continue
            if (d > 0).all(): continue
            q = [p[i] + (p[(i + 1) % 3] - p[i]) * d[i] / (d[i] - d[(i + 1) % 3]) for i in range(3) if (d[i] <= 0) != (d[(i + 1) % 3] <= 0)]; segs.append(q)
    P = np.array(segs)[:, :, :2]; lo = P.reshape(-1, 2).min(0) - 5; k = (W - 20) / (P.reshape(-1, 2).max(0) + 5 - lo).max(); f = lambda c: (W * n + 10 + (c[0] - lo[0]) * k, W - 10 - (c[1] - lo[1]) * k)
    top = sorted(low, key=lambda p: p[:, 2].max())
    for p in top:
        z = p[:, 2].max(); nz = np.cross(p[1] - p[0], p[2] - p[0])[2]
        if nz > .5 * np.linalg.norm(np.cross(p[1] - p[0], p[2] - p[0])): c = int(255 - 170 * np.clip(1 + (z - cut) / 40, 0, 1)); dr.polygon([f(c0) for c0 in p], fill=(c, 235, c))
    for a, b in P: dr.line([f(a), f(b)], fill='red', width=3)
    print('  pixel to model: x =', round(lo[0], 2), '+ (px -', W * n + 10, ') /', round(k, 4), ', y =', round(lo[1], 2), '+ (', W - 10, '- py) /', round(k, 4))
    print(name, len(segs), 'lowest roof parts up to', round(max(p[:, 2].max() for p in low) - cut, 2))
im.save('debug/outline.png')
