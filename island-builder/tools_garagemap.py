# Top-down maps of interior collisions (study/gb/*.ybn.xml) to place parking slots by eye.
# Per floor level: floor in grey, walls/obstacles 0.4-2.0 m above the floor in black, a 1 m grid, labels every 5 m.
import re, sys, glob, os, math
from PIL import Image, ImageDraw

def load(path):
    s = open(path, encoding='utf-8').read()
    tris = []
    for ch in re.finditer(r'<Item type="Geometry(?:BVH)?">(.*?)</Polygons>', s, re.S):
        g = ch.group(1)
        c = re.search(r'<GeometryCenter x="([^"]*)" y="([^"]*)" z="([^"]*)"', g)
        cx, cy, cz = (float(c.group(i)) for i in (1, 2, 3)) if c else (0, 0, 0)
        vb = re.search(r'<Vertices>(.*?)</Vertices>', g, re.S)
        if not vb: continue
        vs = [tuple(float(t) for t in l.split(',')) for l in vb.group(1).strip().split('\n') if l.strip()]
        rel = os.environ.get('REL') == '1'
        vs = [(x + cx, y + cy, z + cz) if rel else (x, y, z) for x, y, z in vs]
        for m in re.finditer(r'<Triangle m="\d+" v1="(\d+)" v2="(\d+)" v3="(\d+)"', g):
            tris.append(tuple(vs[int(m.group(i))] for i in (1, 2, 3)))
        for m in re.finditer(r'<Box m="\d+" v1="(\d+)" v2="(\d+)" v3="(\d+)" v4="(\d+)"', g):
            p = [vs[int(m.group(i))] for i in (1, 2, 3, 4)]
            xs, ys, zs = [q[0] for q in p], [q[1] for q in p], [q[2] for q in p]
            x0, x1, y0, y1, z0, z1 = min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)
            for (a, b) in [((x0, y0, z0), (x1, y1, z1))]:
                tris.append(((x0, y0, z0), (x1, y0, z1), (x1, y1, z1)))
                tris.append(((x0, y0, z1), (x0, y1, z0), (x1, y1, z0)))
    return tris

def normal(t):
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
    ux, uy, uz, vx, vy, vz = bx - ax, by - ay, bz - az, cx - ax, cy - ay, cz - az
    nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
    l = math.sqrt(nx * nx + ny * ny + nz * nz) + 1e-9
    return nx / l, ny / l, nz / l, l / 2

def floors(tris):
    hist = {}
    for t in tris:
        nx, ny, nz, area = normal(t)
        if abs(nz) > 0.95:
            z = round(sum(p[2] for p in t) / 3 * 2) / 2
            hist[z] = hist.get(z, 0) + area
    tot = sum(hist.values())
    lv = sorted([z for z, a in hist.items() if a > 0.06 * tot])
    out = []
    for z in lv:
        if not out or z - out[-1] > 2.2: out.append(z)
    return out, hist

def render(name, tris, level, out, S=12):
    sel = [t for t in tris if min(p[2] for p in t) < level + 2.5 and max(p[2] for p in t) > level - 0.6]
    xs = [p[0] for t in sel for p in t]; ys = [p[1] for t in sel for p in t]
    x0, x1, y0, y1 = math.floor(min(xs)) - 1, math.ceil(max(xs)) + 1, math.floor(min(ys)) - 1, math.ceil(max(ys)) + 1
    W, H = int((x1 - x0) * S), int((y1 - y0) * S)
    im = Image.new('RGB', (W, H), (255, 255, 255)); d = ImageDraw.Draw(im)
    P = lambda x, y: ((x - x0) * S, (y1 - y) * S)
    for t in sel:
        nx, ny, nz, a = normal(t)
        zz = [p[2] for p in t]
        if abs(nz) > 0.9 and abs(sum(zz) / 3 - level) < 0.45: d.polygon([P(p[0], p[1]) for p in t], fill=(200, 200, 200))
    for t in sel:
        nx, ny, nz, a = normal(t)
        zz = [p[2] for p in t]
        if abs(nz) < 0.7 and max(zz) > level + 0.4 and min(zz) < level + 2.0: d.polygon([P(p[0], p[1]) for p in t], fill=(0, 0, 0), outline=(0, 0, 0))
        elif abs(nz) > 0.9 and level + 0.3 < sum(zz) / 3 < level + 2.0: d.polygon([P(p[0], p[1]) for p in t], fill=(90, 90, 160))
    for x in range(x0, x1 + 1):
        d.line([P(x, y0), P(x, y1)], fill=(255, 120, 120) if x % 5 == 0 else (235, 215, 215), width=1)
        if x % 5 == 0: d.text((P(x, y1)[0] + 2, 2), str(x), fill=(200, 0, 0))
    for y in range(y0, y1 + 1):
        d.line([P(x0, y), P(x1, y)], fill=(120, 120, 255) if y % 5 == 0 else (215, 215, 235), width=1)
        if y % 5 == 0: d.text((2, P(x0, y)[1] + 2), str(y), fill=(0, 0, 200))
    d.text((W - 160, H - 14), f'{name} z={level}', fill=(0, 120, 0))
    im.save(out)
    return out

if __name__ == '__main__':
    os.makedirs('study/gmaps', exist_ok=True)
    for f in sorted(glob.glob('study/gb/*.ybn.xml')):
        name = os.path.basename(f).replace('.ybn.xml', '')
        tris = load(f)
        lv, hist = floors(tris)
        print(name, len(tris), 'tris, floors', lv)
        for z in lv: render(name, tris, z, f'study/gmaps/{name}_{z:+.1f}.png')
