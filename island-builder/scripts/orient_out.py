"""The outdoor half of orient_check.py: benches, loungers, cabanas, chairs, stools, telescopes, stalls and boxes; anything in a pool, on a road, in a wall."""
import re, glob, os, collections
import numpy as np
from PIL import Image, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACE = re.compile(r'^(prop_bench_0|prop_patio_lounger|islaneon_cabana|prop_table_03_chr|prop_chair_0|(isnrk_)?apa_mp_h_yacht_sofa|prop_vend|prop_telescope|prop_phonebox|prop_postbox|prop_hotdog|prop_burger|prop_fruitstand|prop_bar_stool|m25_2_prop_m52_sofa|prop_vend|prop_news)')
def pools(): t = open(f'{ROOT}/out_prev/island_data.h', encoding='utf8').read().split('ISLAND_POOLS[][7] = {', 1)[1].split('};')[0]; return [[float(v.strip(' f')) for v in p.split(',')] for p in re.findall(r'\{([^}]*)\}', t)]
def inside(P, x, y):
    P = np.asarray(P); a, b = P, np.roll(P, -1, 0); c = (a[:, 1] > y) != (b[:, 1] > y); return bool((c & (x < (b[:, 0] - a[:, 0]) * (y - a[:, 1]) / np.where(c, b[:, 1] - a[:, 1], 1) + a[:, 0])).sum() % 2)
def run(M, sj, Thing, foot, kind, turn, cut, ray, angle, OUT, PLAN):
    import json; T = np.fromfile(f'{ROOT}/out_prev/colls.bin', np.float32).reshape(-1, 3, 3).astype(float); lo, hi = T.min(1), T.max(1); C = 20.; grid = collections.defaultdict(list)
    ok = (hi - lo)[:, :2].max(1) < 400
    for i in np.nonzero(ok)[0]:
        for gx in range(int(lo[i, 0] // C), int(hi[i, 0] // C) + 1):
            for gy in range(int(lo[i, 1] // C), int(hi[i, 1] // C) + 1): grid[gx, gy].append(i)
    def tris(x, y, r=12):
        s = set()
        for gx in range(int((x - r) // C), int((x + r) // C) + 1):
            for gy in range(int((y - r) // C), int((y + r) // C) + 1): s.update(grid.get((gx, gy), ()))
        return T[sorted(s)]
    def under(x, y):   # the heights of the collision at a point
        q = np.array(sorted(grid.get((int(x // C), int(y // C)), ())), int); t = T[q] if len(q) else T[:0]; t = t[(t[..., 0].min(1) <= x) & (t[..., 0].max(1) >= x) & (t[..., 1].min(1) <= y) & (t[..., 1].max(1) >= y)]
        if not len(t): return np.zeros(0)
        a, b, c = t[:, 0], t[:, 1], t[:, 2]; d = (b[:, 1] - c[:, 1]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 1] - c[:, 1]); k = abs(d) > 1e-6; a, b, c, d = a[k], b[k], c[k], d[k]
        u = ((b[:, 1] - c[:, 1]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (y - c[:, 1])) / d; v = ((c[:, 1] - a[:, 1]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (y - c[:, 1])) / d; k = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6); return (u * a[:, 2] + v * b[:, 2] + (1 - u - v) * c[:, 2])[k]
    def dry(x, y, z0, wz): h = under(x, y); return any(wz - .1 < q < z0 + .5 for q in h)      # an island, a ledge or the ground beside the water
    bad = lambda t, why: OUT.append(f'{"outdoor":22s} {why:42s} {t}'); PO = pools(); shp = json.load(open(f'{ROOT}/out_prev/map_shapes.json')); road = shp['road'] + shp['runway']; way = [(np.min(p[0], 0), np.max(p[0], 0), p) for k in ('road', 'walk', 'pave', 'runway') for p in shp[k]]
    paved = lambda q: any((b[0] <= q).all() and (b[1] >= q).all() and sum(inside(h, q[0], q[1]) for h in b[2]) % 2 for b in way)
    boxes = [(np.min(p[0], 0), np.max(p[0], 0), p) for p in road]; villa = lambda x, y: abs(x + 4030) < 13 and abs(y + 1260) < 17.5
    es = [e for e in sj['ents'] if (e[0] not in sj['models'] or 'cabana' in e[0]) and not (villa(e[1], e[2]) and e[3] > 7)]; L = [Thing(e) for e in es if foot(e[0])]; near = collections.defaultdict(list); byname = collections.Counter()
    for t in L: near[int(t.x // C), int(t.y // C)].append(t)
    around = lambda t, r=6: [o for i in (-1, 0, 1) for j in (-1, 0, 1) for o in near.get((int(t.x // C) + i, int(t.y // C) + j), ()) if o is not t and np.hypot(o.x - t.x, o.y - t.y) < r and abs(o.z0 - t.z0) < 2]
    stools = []; seg = lambda o: np.array([[o.c[i], o.c[(i + 1) % 4]] for i in range(4)])
    # where people walk: nothing may stand on their line
    wp = [(float(m[1]), float(m[2]), float(m[3]), [int(v) for v in m[5].split(',')]) for m in re.finditer(r'\{(-?[\d.]+)f,(-?[\d.]+)f,(-?[\d.]+)f,(-?\d+),\{([^}]*)', open(f'{ROOT}/out_prev/island_life.h', encoding='utf8').read().split('ISL_WALK[] = {')[1].split('};')[0])]
    ways = collections.defaultdict(list)
    for i, a in enumerate(wp):
        for j in a[3]:
            if j > i:
                for s in np.linspace(0, 1, max(2, int(np.hypot(wp[j][0] - a[0], wp[j][1] - a[1]) / .4))): q = tuple(a[k] + s * (wp[j][k] - a[k]) for k in range(3)); ways[int(q[0] // 5), int(q[1] // 5)].append(q)
    for t in L:
        green = re.search(r'tree|bush|palm|grass|fern|agave|plant|jacada|lficus|rock', t.n)
        for px, py, hx, hy, a, wz, dep in PO:
            r = np.radians(-a); dx, dy = t.x - px, t.y - py; u, v = dx * np.cos(r) - dy * np.sin(r), dx * np.sin(r) + dy * np.cos(r)
            if abs(u) < hx - .05 and abs(v) < hy - .05 and not dry(t.x, t.y, t.z0, wz) and abs(u) < hx - .05 and abs(v) < hy - .05 and t.z0 < wz + 1 and t.z1 > wz - dep - 1 and 'lilo' not in t.n and not (hx == hy and np.hypot(u, v) > hx): bad(t, 'stands in a pool')
        if t.z0 < 60 and 'light' not in t.n and 'air_' not in t.n and any((b[0] <= (t.x, t.y)).all() and (b[1] >= (t.x, t.y)).all() and sum(inside(q, t.x, t.y) for q in b[2]) % 2 for b in boxes): bad(t, 'stands on a road')
        if green and (h := under(t.x, t.y)).size and any(t.z + .9 < q < t.z + 2.2 for q in h) and 'rock' not in t.n: bad(t, 'plant grows through something')
        if not green and t.z1 - t.z0 > .3 and not re.search('light|lamp|air_|sign|cable|flag|parasol|towel|ball', t.n) and any(inside(t.c, q[0], q[1]) for i in (-1, 0, 1) for j in (-1, 0, 1) for q in ways[int(t.x // 5) + i, int(t.y // 5) + j] if abs(q[2] - t.z0) < 1.5): bad(t, 'stands on the line people walk')
        if not FACE.match(t.n): continue
        if 'chair' not in t.n and '_chr' not in t.n and 'yacht_sofa' not in t.n and any(not any(t.z0 - (.1 if 'cabana' in t.n else .4 if t.z < 2.5 else .22) < h < t.z0 + (.06 if 'cabana' in t.n else .3) for h in under(*q)) for q in t.m + (t.c - t.m) * .93): bad(t, 'a corner hangs over an edge')
        W = tris(t.x, t.y); S = cut(W, t.z0 + .75); F = lambda q, d, S=S: ray(S, t.m + q * t.w * .7 * t.side + d * (t.half - .1 if d is t.d else 0), d, 12.); fr = min(F(q, t.d) for q in (-1, 0, 1)) + -.1
        things = [o for o in around(t) if not re.search('grass|bush|fern|towel|parasol|lilo|cone|tree|palm', o.n)]; ot = min([ray(seg(o), t.m, t.d, 12.) - t.half for o in things if o.z1 - o.z0 > .3] or [12]); bk = min(ray(S, t.m, -t.d, 12.) - t.half, 12)
        if t.n.startswith('prop_bench') or 'sofa' in t.n:
            if sorted(F(q, t.d) for q in (-1, 0, 1))[1] < 1.: bad(t, f'bench with {fr:.2f} m before a wall or rail')
            elif ot < .9 and 'table' not in t.n and 'sofa' not in t.n: bad(t, f'bench with something {ot:.2f} m in front')
            elif sorted(F(q, t.d) for q in (-1, 0, 1))[1] < 2 and bk > 9 and 'sofa' not in t.n: bad(t, f'bench looks at a wall ({fr:.1f} m), open behind')
            elif abs(t.x + 4650) < 760 and 'sofa' not in t.n and not paved(t.m + t.d * (t.half + .5)) and paved(t.m - t.d * (t.half + .5)): bad(t, 'bench turns its back to the path')
            if 'yacht_sofa' in t.n and (l := [o for o in things if 'coffee' in o.n]) and angle(t.d, l[0].m - t.m) > 60: bad(t, 'sofa turned away from its table')
        elif 'lounger' in t.n or 'cabana' in t.n:
            if fr < .4 or ot < .15: bad(t, f'foot of the lounger blocked at {min(fr, ot):.2f} m')
            P = [p for p in PO if np.hypot(p[0] - t.x, p[1] - t.y) < max(p[2], p[3]) + 7 and abs(p[5] - t.z0) < 2.5]
            if P:
                px, py, hx, hy, a, wz, dep = min(P, key=lambda p: np.hypot(p[0] - t.x, p[1] - t.y)); q = turn(np.array([[t.m[0] - px, t.m[1] - py]]), -a)[0]; n = turn(np.array([np.clip(q, (-hx, -hy), (hx, hy))]), a)[0] + (px, py); g = angle(t.d, n - t.m)
                if g > 100: bad(t, f'raised back towards the pool ({g:.0f} deg)')
        elif re.search('_chr|chair', t.n):
            l = [o for o in things if re.search('table', o.n) and '_chr' not in o.n]; 
            if l:
                o = min(l, key=lambda o: np.hypot(*(o.m - t.m))); g = angle(t.d, o.m - t.m)
                if np.hypot(*(o.m - t.m)) < 2.2 and g > 40: bad(t, f'chair looks {g:.0f} deg away from its table')
                
            elif min(F(q, t.d) for q in (-1, 0, 1)) < 1.6 and ray(cut(W, t.z0 + 1.7), t.m, t.d, 12.) < 2.5: bad(t, 'chair looks at a wall')
        elif 'stool' in t.n:
            f, k = (ray(cut(W, t.z0 + .85), t.m, d, 9.) for d in (t.d, -t.d)); stools.append((f, k))
            if f > 1.2 or f > k: bad(t, f'stool: counter {f:.2f} m ahead, {k:.2f} m behind')
        elif 'telescope' in t.n:
            S2 = cut(W, t.z0 + 1.5); 
            if ray(S2, t.m, t.d, 12.) < 8: bad(t, 'telescope looks at a wall')
            if min(ray(cut(W, t.z0 + .8), t.m, -t.d, 12.), 12) < 1.: bad(t, 'nobody can stand behind the telescope')
        else:
            if fr < 1.2: bad(t, f'front {fr:.2f} m from a wall')
            elif ot < .8: bad(t, f'front blocked at {ot:.2f} m')
    print('outdoor props looked at:', len(L)); print('stools outdoors: %d, counter ahead at %s m' % (len(stools), sorted({round(f, 1) for f, k in stools})))
