# Automatic parking slots for interior garages, from their collision (study/gb/*.ybn.xml, see tools_garagemap.py).
# A slot is a 2.8 x 5.4 m box with its back against a wall and a free aisle in front. Writes study/gmaps/<name>_slots_<z>.png
# (numbered overlay to check by eye) and prints C++ rows {x, y, z, heading} in the interior's local frame.
import sys, math, json, numpy as np
from PIL import Image, ImageDraw
import tools_garagemap as gm

R = 4                       # raster cells per metre
CW, CL = 2.7, 5.2           # car footprint (with margin)

def masks(tris, level, box):
    x0, y0, x1, y1 = box
    W, H = int((x1 - x0) * R), int((y1 - y0) * R)
    fl = Image.new('L', (W, H), 0); ob = Image.new('L', (W, H), 0)
    df, do = ImageDraw.Draw(fl), ImageDraw.Draw(ob)
    P = lambda x, y: ((x - x0) * R, (y1 - y) * R)
    for t in tris:
        zz = [p[2] for p in t]
        if max(zz) < level - 0.6 or min(zz) > level + 2.6: continue
        nx, ny, nz, a = gm.normal(t)
        if abs(nz) > 0.9 and abs(sum(zz) / 3 - level) < 0.45: df.polygon([P(p[0], p[1]) for p in t], fill=255)
    for t in tris:
        zz = [p[2] for p in t]
        if max(zz) < level - 0.6 or min(zz) > level + 2.6: continue
        nx, ny, nz, a = gm.normal(t)
        if (abs(nz) < 0.7 and max(zz) > level + 0.3 and min(zz) < level + 1.8) or (abs(nz) > 0.9 and level + 0.25 < sum(zz) / 3 < level + 1.8):
            do.polygon([P(p[0], p[1]) for p in t], fill=255, outline=255)
    F = np.array(fl) > 0; O = np.array(ob) > 0
    return F & ~O, (x0, y0, x1, y1)

def sampler(box):
    x0, y0, x1, y1 = box
    def at(mask, x, y):
        i, j = int((y1 - y) * R), int((x - x0) * R)
        return 0 <= i < mask.shape[0] and 0 <= j < mask.shape[1] and mask[i, j]
    return at

def rect_pts(cx, cy, h, w, l, off=0.0, step=0.45):
    fx, fy = -math.sin(math.radians(h)), math.cos(math.radians(h))
    rx, ry = fy, -fx
    pts = []
    n_w, n_l = max(2, int(w / step) + 1), max(2, int(l / step) + 1)
    for a in range(n_w):
        for b in range(n_l):
            u = -w / 2 + w * a / (n_w - 1); v = -l / 2 + l * b / (n_l - 1) + off
            pts.append((cx + rx * u + fx * v, cy + ry * u + fy * v))
    return pts

def find(name, level, box, maxn, aisle=5.0, step=0.5, angles=range(0, 360, 15), avoid=(), center=None, cw=None, cl=None):
    global CW, CL
    if cw: CW = cw
    if cl: CL = cl
    tris = gm.load(f'study/gb/{name}.ybn.xml')
    free, box = masks(tris, level, box)
    at = sampler(box)
    x0, y0, x1, y1 = box
    def ok(x, y): return at(free, x, y) and not any((x - ax) ** 2 + (y - ay) ** 2 < ar ** 2 for ax, ay, ar in avoid)
    cands = []
    for cx in np.arange(x0 + 1, x1 - 1, step):
        for cy in np.arange(y0 + 1, y1 - 1, step):
            if not ok(cx, cy): continue
            for h in angles:
                if not all(ok(px, py) for px, py in rect_pts(cx, cy, h, CW, CL)): continue
                # back against a wall: just behind the car is not free
                back = rect_pts(cx, cy, h, CW * 0.6, 0.5, off=-(CL / 2 + 0.55), step=0.3)
                blocked = sum(1 for px, py in back if not at(free, px, py)) / len(back)
                if blocked < 0.5: continue
                front = rect_pts(cx, cy, h, CW, aisle, off=CL / 2 + aisle / 2 + 0.1)
                if sum(1 for px, py in front if ok(px, py)) / len(front) < 0.92: continue
                cands.append((cx, cy, h, blocked))
    # pack greedily: sweep along the walls
    if center: cands.sort(key=lambda c: (round(-c[3], 1), math.atan2(c[1] - center[1], c[0] - center[0])))
    else: cands.sort(key=lambda c: (-c[3], c[0] * 0.37 + c[1] * 0.61))
    chosen = []
    def poly(c, w, l, off=0.0):
        return rect_pts(c[0], c[1], c[2], w, l, off, step=0.35)
    def inside(pt, c, w, l, off=0.0):
        fx, fy = -math.sin(math.radians(c[2])), math.cos(math.radians(c[2])); rx, ry = fy, -fx
        dx, dy = pt[0] - c[0], pt[1] - c[1]
        u, v = dx * rx + dy * ry, dx * fx + dy * fy - off
        return abs(u) <= w / 2 and abs(v) <= l / 2
    for c in cands:
        if len(chosen) >= maxn: break
        bad = False
        for d in chosen:
            if any(inside(p, d, CW + 0.15, CL + 0.15) for p in poly(c, CW, CL)) or \
               any(inside(p, d, CW, aisle, CL / 2 + aisle / 2) for p in poly(c, CW, CL)) or \
               any(inside(p, c, CW, aisle, CL / 2 + aisle / 2) for p in poly(d, CW, CL)):
                bad = True; break
        if not bad: chosen.append(c)
    # overlay
    im = Image.open(gm.render(name, tris, level, f'study/gmaps/{name}_{level:+.1f}.png')).convert('RGB')
    S = 12
    xs = [p[0] for t in tris for p in t if level - 0.6 < p[2] < level + 2.5]; ys = [p[1] for t in tris for p in t if level - 0.6 < p[2] < level + 2.5]
    gx0, gy1 = math.floor(min(xs)) - 1, math.ceil(max(ys)) + 1
    d = ImageDraw.Draw(im)
    P = lambda x, y: ((x - gx0) * S, (gy1 - y) * S)
    for k, c in enumerate(chosen):
        fx, fy = -math.sin(math.radians(c[2])), math.cos(math.radians(c[2])); rx, ry = fy, -fx
        cs = [(c[0] + rx * u + fx * v, c[1] + ry * u + fy * v) for u, v in ((-1.2, -2.4), (1.2, -2.4), (1.2, 2.4), (-1.2, 2.4))]
        d.polygon([P(*p) for p in cs], outline=(0, 160, 0))
        d.line([P(c[0], c[1]), P(c[0] + fx * 2.4, c[1] + fy * 2.4)], fill=(0, 160, 0), width=2)
        d.text(P(c[0] - 0.4, c[1] + 0.4), str(k), fill=(200, 0, 120))
    out = f'study/gmaps/{name}_slots_{level:+.1f}.png'
    im.save(out)
    print(f'// {name} z={level}: {len(chosen)} slots ({len(cands)} candidates) -> {out}')
    print(', '.join(f'{{{c[0]:.1f}f, {c[1]:.1f}f, {level + 0.6:.1f}f, {c[2] % 360:.0f}.f}}' for c in chosen))
    return chosen

if __name__ == '__main__':
    cfg = json.loads(sys.argv[1])
    find(cfg['name'], cfg['z'], tuple(cfg['box']), cfg.get('n', 20), cfg.get('aisle', 5.0), avoid=[tuple(a) for a in cfg.get('avoid', [])], center=cfg.get('center'), cw=cfg.get('cw'), cl=cfg.get('cl'))
