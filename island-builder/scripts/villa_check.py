"""The mansion's checker (Villa.cs, the island's "my house"), in the house's own frame.

  python scripts/villa_check.py boxes   writes the props' real boxes into Villa.cs (between <boxes> and </boxes>); run it after using a new prop
  python scripts/villa_check.py         reads out_prev (sh b.sh preview) and checks: every prop exists, rests on something (or hangs from the
                                        ceiling, or on a wall), and does not cut walls or other furniture; every room can be reached on foot
                                        from the front door, the stairs too; the points the plugin uses are free. Writes debug/villa_walk.png
"""
import json, os, re, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOUSE = (-4038.0, -1260.0, 7.2)                      # world = (hx + y, hy - x, hz + z)
GARAGE = (650.0, 1150.0, -50.0)
F2 = 3.9


def boxes():
    out = {}
    for p in ('pd_extra', 'pd_props'):
        for name, m in json.load(open(f'{ROOT}/{p}/meshes.json'))['models'].items():
            if m.get('mn') and m.get('parts'):
                out[name] = [*m['mn'], *m['mx']]
    return out


def write_boxes():
    path = f'{ROOT}/Villa.cs'
    src = open(path, encoding='utf8').read()
    bb = boxes()
    code, tail = src.split('// <boxes>', 1)
    names = sorted(set(n for n in re.findall(r'"([a-z0-9_]{8,})"', code) if re.match(r'(m2\d_|apa_|ex_|prop_|h4_|hei_|sf_)', n)))
    lost = [n for n in names if n not in bb]
    rows = ['        ["%s"] = new[] { %s },' % (n, ', '.join('%.3f' % v for v in bb[n])) for n in names if n in bb]
    head, rest = tail.split('    {\n', 1)
    rest = rest[rest.index('    };\n    // </boxes>'):]
    open(path, 'w', encoding='utf8', newline='\n').write(code + '// <boxes>' + head + '    {\n' + '\n'.join(rows) + '\n' + rest)
    print(len(rows), 'boxes; unknown props:', lost or 'none')


if sys.argv[1:] == ['boxes']:
    write_boxes()
    sys.exit()

# ---------------------------------------------------------------- reading the preview
scene = json.load(open(f'{ROOT}/out_prev/scene.json'))
blob = np.memmap(f'{ROOT}/out_prev/scene.bin', dtype=np.uint8, mode='r')
BB = boxes()


def to_local(p, garage):
    p = np.asarray(p, dtype=float)
    if garage:
        return p - np.array(GARAGE)
    hx, hy, hz = HOUSE
    return np.stack([hy - p[..., 1], p[..., 0] - hx, p[..., 2] - hz], -1)


def mesh(names, garage):
    """triangles of the models (n, 3, 3) in the local frame and their materials"""
    tris, mats = [], []
    place = {e[0]: e for e in scene['ents'] if e[0] in names}
    for n in names:
        if n not in scene['models'] or n not in place:
            continue
        e = place[n]
        c, s = np.cos(np.radians(e[4])), np.sin(np.radians(e[4]))
        for part in scene['models'][n]['parts']:
            v = np.frombuffer(blob[part['v']:part['v'] + part['nv'] * 72].tobytes(), dtype=np.float32).reshape(-1, 18)[:, :3].astype(float)
            i = np.frombuffer(blob[part['i']:part['i'] + part['ni'] * 4].tobytes(), dtype=np.uint32).reshape(-1, 3)
            w = np.stack([v[:, 0] * c - v[:, 1] * s + e[1], v[:, 0] * s + v[:, 1] * c + e[2], v[:, 2] + e[3]], -1)
            tris.append(to_local(w, garage)[i])
            mats += [f"{n.replace('islaneon_', '')}:{(part['tex'] or {}).get('DiffuseSampler') if isinstance(part['tex'], dict) else part['tex']}"] * len(i)
    return np.concatenate(tris), np.array(mats)


# ---------------------------------------------------------------- props
FLAT = re.compile(r'rug|speaker')
TOGETHER = [('diningchair', 'l_din_table'), ('offchair', 'desk_01a'), ('c_gb_wardrobe', 'mb_wad_table'), ('off_books', 'l_liv_table'),
             ('jewelwatch', 'c_gb_wardrobe')]


def props(garage):
    out = []
    for arch, x, y, z, yaw in scene['ents']:
        if arch.startswith('islaneon') or arch not in BB:
            continue
        p = to_local((x, y, z), garage)
        inside = (abs(p[0]) < 15 and abs(p[1]) < 11 and -.5 < p[2] < 6) if garage else (-16.8 < p[0] < 16.8 and .2 < p[1] < 15.9 and -.5 < p[2] < 7.6)
        if not inside:
            continue
        b = BB[arch]
        a = np.radians(yaw + (0 if garage else 90))
        c, s = np.cos(a), np.sin(a)
        mx, my = (b[0] + b[3]) / 2, (b[1] + b[4]) / 2
        out.append(dict(n=arch, c=(p[0] + mx * c - my * s, p[1] + mx * s + my * c), u=(c, s), h=((b[3] - b[0]) / 2, (b[4] - b[1]) / 2), z0=p[2] + b[2], z1=p[2] + b[5]))
    return out


def corners(p, shrink=0.0):
    (cx, cy), (c, s) = p['c'], p['u']
    hw, hd = max(p['h'][0] - shrink, .005), max(p['h'][1] - shrink, .005)
    return np.array([(cx + u * hw * c - v * hd * s, cy + u * hw * s + v * hd * c) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))])


def sat(P, Q):
    """convex polygons (n, 2), (m, 2): do they overlap, touching not counted"""
    for A in (P, Q):
        for i in range(len(A)):
            e = A[(i + 1) % len(A)] - A[i]
            n = np.array([-e[1], e[0]])
            l = np.hypot(*n)
            if l < 1e-9:
                continue
            a, b = P @ n / l, Q @ n / l
            if a.max() <= b.min() + 1e-6 or b.max() <= a.min() + 1e-6:
                return False
    return True


def clip_z(t, z0, z1):
    poly = list(t)
    for z, keep in ((z0, 1), (z1, -1)):
        new = []
        for i, a in enumerate(poly):
            b = poly[(i + 1) % len(poly)]
            da, db = (a[2] - z) * keep, (b[2] - z) * keep
            if da >= 0:
                new.append(a)
            if da * db < 0:
                new.append(a + (b - a) * da / (da - db))
        poly = new
        if len(poly) < 2:
            return None
    return np.array(poly)[:, :2]


def name(p):
    return '%s (%.2f, %.2f, %.2f)' % (re.sub(r'm2\d_\d_(prop_)?(int_01_|m\d\d_)', '', p['n']), *p['c'], p['z0'])


def check_props(P, T, M, floors, ceils):
    bad = 0
    lo, hi = T.min(1), T.max(1)
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    up = n[:, 2] > 1e-9
    U = T[up]
    for p in P:
        q = corners(p, .02)
        # what is under it: faces of the house or the tops of other props, seen from the middle and four inner points
        pts = [np.array(p['c'])] + [np.array(p['c']) * .4 + k * .6 for k in q]
        best = -99.0
        for x, y in pts:
            a, b, c = U[:, 0], U[:, 1], U[:, 2]
            d = (b[:, 1] - c[:, 1]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 1] - c[:, 1])
            with np.errstate(all='ignore'):
                l1 = ((b[:, 1] - c[:, 1]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (y - c[:, 1])) / d
                l2 = ((c[:, 1] - a[:, 1]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (y - c[:, 1])) / d
            ok = (l1 >= -1e-6) & (l2 >= -1e-6) & (l1 + l2 <= 1 + 1e-6)
            z = (l1 * a[:, 2] + l2 * b[:, 2] + (1 - l1 - l2) * c[:, 2])[ok]
            z = z[z <= p['z0'] + .045]
            if len(z):
                best = max(best, z.max())
            for o in P:
                if o is not p and o['z1'] <= p['z0'] + .045 and o['z1'] > best and not FLAT.search(o['n']) and sat(np.array([(x, y), (x + .01, y), (x, y + .01)]), corners(o)):
                    best = o['z1']
        hung = min(abs(p['z1'] - c) for c in ceils) < .03 or 'pendant' in p['n'] or 'ceil_lamp' in p['n']
        wall = False
        box = (lo[:, 0] < q[:, 0].max() + .08) & (hi[:, 0] > q[:, 0].min() - .08) & (lo[:, 1] < q[:, 1].max() + .08) & (hi[:, 1] > q[:, 1].min() - .08) & (hi[:, 2] > p['z0'] + .03) & (lo[:, 2] < p['z1'] - .03)
        near, cut = corners(p, -.06), corners(p, .03)
        hits = set()
        for i in np.nonzero(box)[0] if 'cine_sofas' not in p['n'] else ():               # (its second row stands on the step)
            f = clip_z(T[i], p['z0'] + .04, p['z1'] - .03)
            if f is None:
                continue
            if not wall and abs(n[i][2]) < 1e-6 and sat(f, near):
                wall = True
            if sat(f, cut):
                hits.add(str(M[i]))
        gap = p['z0'] - best
        if gap > .03 and not hung and not wall:
            print('  FLOATS  %-60s %.2f m over what is below' % (name(p), gap)); bad += 1
        if 'basin' in p['n']:                                    # their mirror hangs on the prop's own panel
            hits = {q for q in hits if 'black' not in q and 'glass' not in q}
        if hits:
            print('  IN WALL %-60s %s' % (name(p), sorted(hits)[:4])); bad += 1
    for i, a in enumerate(P):
        for b in P[:i]:
            if min(a['z1'], b['z1']) - max(a['z0'], b['z0']) < .05 or FLAT.search(a['n']) or FLAT.search(b['n']):
                continue
            if any((s in a['n'] and t in b['n']) or (s in b['n'] and t in a['n']) for s, t in TOGETHER):
                continue
            if sat(corners(a, .02), corners(b, .02)):
                print('  OVERLAP %s  x  %s' % (name(a), name(b))); bad += 1
    return bad


def check_flicker(T, M):
    """faces on the same plane, looking the same way and overlapping: they flicker"""
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    l = np.linalg.norm(n, axis=1)
    keep = l > 1e-3
    T, M, n = T[keep], M[keep], n[keep] / l[keep][:, None]
    ground = T[:, :, 1].min(1) < 16.4                          # the pool and the terrace are not this file's business
    T, M, n = T[ground], M[ground], n[ground]
    d = np.einsum('ij,ij->i', n, T[:, 0])
    groups = {}
    for i, k in enumerate(zip(*np.round(n * 50).astype(int).T, np.round(d / .0025).astype(int))):
        groups.setdefault(k, []).append(i)
    found = {}
    for k, g in groups.items():
        g = g + groups.get(k[:3] + (k[3] + 1,), [])
        if len(g) < 2:
            continue
        ax = [q for q in range(3) if q != int(np.argmax(np.abs(k[:3])))]
        P = T[g][:, :, ax]
        lo, hi = P.min(1), P.max(1)
        for a in range(len(g)):
            m = (lo[:, 0] < hi[a, 0] - .01) & (hi[:, 0] > lo[a, 0] + .01) & (lo[:, 1] < hi[a, 1] - .01) & (hi[:, 1] > lo[a, 1] + .01)
            for b in np.nonzero(m)[0]:
                if g[b] <= g[a] or M[g[a]].split(':')[1] == M[g[b]].split(':')[1]:
                    continue
                A, B = P[a], P[b]
                A, B = A + (A.mean(0) - A) * .04, B + (B.mean(0) - B) * .04
                if sat(A, B):
                    key = tuple(sorted((M[g[a]], M[g[b]])))
                    c = (T[g[a]].mean(0) + T[g[b]].mean(0)) / 2
                    found.setdefault(key, []).append(c)
    for (a, b), c in sorted(found.items(), key=lambda q: -len(q[1])):
        print('  SAME PLANE %-52s %-52s x%d at %s' % (a, b, len(c), ' '.join('(%.2f,%.2f,%.2f)' % tuple(q) for q in c[:3])))
    return len(found)


# ---------------------------------------------------------------- walking
class Walk:
    """a grid of standing heights over the collision triangles; a person is a column of radius r that needs 1.8 m of air and climbs 25 cm"""

    def __init__(self, tris, x0, y0, x1, y1, z0, z1, step=.1):
        self.o, self.s = np.array([x0, y0, z0]), step
        self.n = np.ceil((np.array([x1, y1, z1]) - self.o) / step).astype(int)
        lo, hi = tris.min(1), tris.max(1)
        near = ((hi > self.o) & (lo < np.array([x1, y1, z1]))).all(1)
        tris = tris[near]
        self.solid = np.zeros(self.n, bool)
        nrm = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
        area = np.linalg.norm(nrm, axis=1) / 2
        self.floors = {}
        for t, m, ar in zip(tris, nrm, area):
            if ar < 1e-7:
                continue
            t = np.clip(t, self.o - 3, np.array([x1, y1, z1]) + 3)
            e = max(np.linalg.norm(t[1] - t[0]), np.linalg.norm(t[2] - t[0]), np.linalg.norm(t[2] - t[1]))
            k = max(1, int(np.ceil(e / (step * .6))))
            a, b = np.meshgrid(np.arange(k + 1) / k, np.arange(k + 1) / k)
            ok = a + b <= 1 + 1e-9
            pts = t[0] + a[ok][:, None] * (t[1] - t[0]) + b[ok][:, None] * (t[2] - t[0])
            i = np.floor((pts - self.o) / step).astype(int)
            g = ((i >= 0) & (i < self.n)).all(1)
            i, pts = i[g], pts[g]
            self.solid[i[:, 0], i[:, 1], i[:, 2]] = True
            if m[2] / (2 * ar) > .6:
                for (cx, cy), z in zip(i[:, :2], pts[:, 2]):
                    self.floors.setdefault((cx, cy), set()).add(round(z / .05))

    def flood(self, start, r):
        k = int(round(r / self.s))
        fat = self.solid.copy()
        for dx in range(-k, k + 1):
            for dy in range(-k, k + 1):
                if (dx or dy) and dx * dx + dy * dy <= k * k + .5:
                    fat[max(dx, 0):self.n[0] + min(dx, 0), max(dy, 0):self.n[1] + min(dy, 0)] |= self.solid[max(-dx, 0):self.n[0] + min(-dx, 0), max(-dy, 0):self.n[1] + min(-dy, 0)]

        def free(c, z):
            a, b = int((z + .45 - self.o[2]) / self.s), int((z + 1.8 - self.o[2]) / self.s)
            return not fat[c[0], c[1], a:b].any()
        c = tuple(np.floor((np.array(start[:2]) - self.o[:2]) / self.s).astype(int))
        z = min((q * .05 for q in self.floors.get(c, [])), key=lambda q: abs(q - start[2]), default=None)
        if z is None or abs(z - start[2]) > .3 or not free(c, z):
            return set()
        seen, todo = {(c, round(z / .05))}, [(c, z)]
        while todo:
            c, z = todo.pop()
            for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (c[0] + d[0], c[1] + d[1])
                for f in self.floors.get(q, ()):
                    if abs(f * .05 - z) <= .26 and (q, f) not in seen and free(q, f * .05):
                        seen.add((q, f)); todo.append((q, f * .05))
        return seen

    def share(self, seen, x0, y0, x1, y1, z):
        a, b = np.floor((np.array([x0, y0]) - self.o[:2]) / self.s).astype(int), np.floor((np.array([x1, y1]) - self.o[:2]) / self.s).astype(int)
        cells = {c for c, f in seen if a[0] <= c[0] < b[0] and a[1] <= c[1] < b[1] and abs(f * .05 - z) < .7}
        return len(cells) * self.s ** 2


ROOMS = {'hall': (-3.9, .4, 3.9, 7, 0), 'living room': (-16.6, 6.6, -4, 15.6, 0), 'kitchen, dining': (4.2, 6.6, 16.6, 15.6, 0), 'bar': (-8.8, .4, -4.1, 6.4, 0), 'behind the bar': (-8.3, 1.5, -7.4, 4.9, 0),
         'cinema': (-16.6, .4, -9, 6.4, 0), 'cinema, back row': (-14.6, 3.9, -9, 5.1, .6), 'guest WC': (4.1, .4, 7.4, 3.2, 0), 'pantry': (4.1, 3.4, 7.4, 6.4, 0), 'gym': (7.6, .4, 14, 6.4, 0),
         'garage way': (14.2, .4, 16.6, 6.4, 0), 'lounge': (-3.9, 7.2, 9.5, 15.6, F2), 'office': (4.1, .4, 11, 6.9, F2), 'bathroom 2': (11.2, .4, 16.6, 6.9, F2), 'bedroom 2': (9.7, 7.1, 16.6, 15.6, F2),
         'master bedroom': (-16.6, 7.1, -4.1, 15.6, F2), 'dressing room': (-9.4, .4, -4.1, 6.9, F2), 'master bath': (-16.6, .4, -9.7, 6.9, F2), 'master shower': (-16.6, 4.5, -14.3, 6.9, F2),
         'terrace': (-10, 16.5, 10, 20, 0), 'balcony': (-16, 16.4, 16, 18.4, F2)}


def check_walk(tris, points):
    from PIL import Image
    w = Walk(tris, -19, -3.5, 27, 21, -.6, 7.6)
    bad = 0
    a = w.flood((-.6, 2.4, 0), .3)
    b = w.flood((-.6, 2.4, 0), .45) | w.flood((0, 9, F2), .45)            # the stairs are too steep for the wide column: it starts on both floors
    for n, r in ROOMS.items():
        s, t = w.share(a, *r), w.share(b, *r)
        flag = '' if t > .3 else ' <- only through gaps narrower than 1 m' if s > .3 else ' <- CANNOT BE REACHED'
        bad += s <= .3
        print('  %-18s %5.1f m2 walkable, %5.1f with 1 m of room%s' % (n, s, t, flag))
    im = Image.new('RGB', (w.n[0] * 2 + 10, w.n[1]), 'white')
    for k, z in enumerate((0, F2)):
        i = int((z + 1.0 - w.o[2]) / w.s)
        px = np.full((w.n[1], w.n[0], 3), 235, np.uint8)
        px[w.solid[:, :, i - 6:i + 4].any(2).T] = (60, 60, 70)
        for cells, col in ((a, (150, 215, 160)), (b, (70, 170, 95))):
            for (cx, cy), f in cells:
                if -.3 < f * .05 - z < (3.6 if k == 0 else .3):
                    px[cy, cx] = col if f * .05 - z < .7 else (230, 180, 80)
        im.paste(Image.fromarray(px[::-1]), (k * (w.n[0] + 10), 0))
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(f'{ROOT}/debug/villa_walk.png')
    for n, p in points.items():
        ok = bool(w.flood(p, .4))
        bad += not ok
        print('  point %-12s %s' % (n, 'free, on a floor' if ok else 'BLOCKED or without floor'))
    return bad


if __name__ == '__main__':
    fault = 0
    col = np.fromfile(f'{ROOT}/out_prev/colls.bin', dtype=np.float32).reshape(-1, 3, 3).astype(float)
    src = open(f'{ROOT}/Villa.cs', encoding='utf8').read()
    for garage in (False, True):
        T, M = mesh([f'islaneon_villa{q}' for q in (['_garage', '_garage_d'] if garage else ['', '_d', '_int', '_int_d'])], garage)
        P = props(garage)
        print('GARAGE' if garage else 'HOUSE', len(P), 'props,', len(T), 'triangles')
        fault += check_props(P, T, M, *(((0,), (6,)) if garage else ((0, F2), (3.5, 7.3))))
        fault += check_flicker(T, M)
        c = to_local(col, garage)
        if garage:
            w = Walk(c, -15.5, -11.5, 15.5, 11.5, -.5, 5)
            s = w.flood((-12, 0, 0), .4)
            print('  garage: %.0f m2 walkable from the entrance, %.0f in the lounge' % (w.share(s, -15, -11, 15, 11, 0), w.share(s, -14.6, -10.4, -7.4, -4.5, .12)))
        else:
            fault += check_walk(c, {'VillaDoor': (0, -1.3, 0), 'VillaInside': (-.6, 2.4, 0), 'VillaGarageDoor': (23, -1.6, 0)})
    print('faults:', fault)
