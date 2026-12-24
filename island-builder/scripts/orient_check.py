"""orient_check.py [plan] [<interior regex>] : does every piece of furniture stand the right way round, and in a place that makes sense?

Reads out_prev (sh b.sh preview). FRONT holds the true front of each model, taken from its mesh and its picture (scripts/prop_catalog.py,
scripts/meshview.py): most face their own -y, the exceptions are written down. Every room is cut at a few heights into wall lines and the furniture
into footprints; the rules are in check_room(). Outdoors: benches, loungers and tables, and anything standing in a pool, a road or a doorway.
`plan` also draws every interior from above with an arrow out of each front: debug/plan_<interior>.png. Findings: out_prev/orient.txt
"""
import sys, re, collections; sys.path.insert(0, __file__.replace('\\', '/').rsplit('/', 1)[0])
from meshlib import *
from PIL import Image, ImageDraw
M = Meshes(sys.argv[-1] if sys.argv[-1].startswith('out_') else 'out_prev'); sj = M.sj; OURS = sj['models']; args = [a for a in sys.argv[1:] if not a.startswith('out_')]
PLAN = 'plan' in args; only = next((a for a in args if a != 'plan'), None); OUT = []

# the front of a model in degrees counter-clockwise from its -y axis; None = it has no front
FRONT = {'m25_2_int_01_main_bed_01': -90, 'm25_2_int_01_c_gr_bed': -90, 'm25_2_int_01_basin_003': 90, 'm25_2_int_01_basin_01': 90, 'm25_2_int_01_shower_001': 180, 'm25_2_int_01_shower_002': 180,
         'apa_mp_h_bathtub_01': None, 'dnxprops_furniture_bathtub02_a': 45, 'apa_p_apdlc_treadmill_s': 180}
VIEW = [('ocean', 'yacht_armchair'), ('mansion', 'cine_sofas')]      # they look at the sea; at the cinema's screen, which is not a prop
def base(n): return n[6:] if n.startswith('isnrk_') else n
KIND = [('seat', r'din_chair|diningchair|offchair|prop_chair|table_03_chr'), ('stool', r'barstool|bar_stool'), ('sofa', r'chairarm|armchair|sofa(?!_daybed)|cine_sofas'), ('daybed', r'daybed'), ('bench', r'benchshort|c_bench|prop_bench_0'), ('lounger', r'patio_lounger|islaneon_cabana'),
        ('screen', r'prop_monitor|monitor_b|laptop'), ('deskset', r'desk_comp|officedesk'), ('desk', r'furniture_desk|m52_desk'), ('keyboard', r'keyboard'), ('tv', r'tv_flat|_fx_tv|mansiontv'), ('table', r'din_table|para_comb|table_03(?!_chr)|table_03b'), ('low', r'tab_coffee|coffee_table|liv_table|side_table|table_round|table_square'),
        ('back', r'toilet01|prop_toilet|_fx_(vanity|ward|books|kcold|kdish|kdraw|koven|ksink|kwall)|basin_0|_fx_bed|main_bed|gr_bed|sideboard|console|chestdrawer|wardrobedrawer|fridge|vend_water|weight_rack'), ('shower', r'_fx_show|int_01_shower'),
        ('onwall', r'artwall|mirror0|towel_rail|coathook'), ('counter', r'coffeemachine|juicer|micro_02|kettle'), ('server', r'cia_server|reh_serversml'), ('bath', r'bathtub'), ('gym', r'treadmill|gymbench|muscle_bench|exer_bike')]
KIND = [(k, re.compile(r)) for k, r in KIND]
def kind(n): return next((k for k, r in KIND if r.search(n)), None)
def turn(p, a): c, s = np.cos(np.radians(a)), np.sin(np.radians(a)); return np.stack([p[..., 0] * c - p[..., 1] * s, p[..., 0] * s + p[..., 1] * c], -1)
FOOT = {}
def foot(n):   # the box of a model (x0, y0, x1, y1, z0, z1)
    if n not in FOOT:
        t = M(n); FOOT[n] = None if t is None else (*t.reshape(-1, 3).min(0)[:2], *t.reshape(-1, 3).max(0)[:2], t[..., 2].min(), t[..., 2].max())
    return FOOT[n]
class Thing:
    def __init__(s, e):
        s.n = e[0]; s.k = kind(e[0]); s.x, s.y, s.z, s.yaw = map(float, e[1:5]); b = foot(e[0]); s.b = b; f = FRONT.get(base(e[0]), 0); s.f = f
        c = np.array([(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])]); s.c = turn(c, s.yaw) + (s.x, s.y); s.m = s.c.mean(0); s.z0, s.z1 = s.z + b[4], s.z + b[5]
        s.d = turn(np.array([0., -1.]), s.yaw + (f or 0)); s.side = np.array([-s.d[1], s.d[0]]); q = (s.c - s.m) @ s.d; s.half = q.max(); s.w = ((s.c - s.m) @ s.side).max()
    def __str__(s): return f'{s.n} at ({s.x:.2f}, {s.y:.2f}, {s.z:.2f}) yaw {s.yaw % 360:.0f}'
def cut(T, z):   # triangles cut at height z -> segments (k, 2, 2)
    T = T[(T[..., 2].min(1) < z) & (T[..., 2].max(1) > z)]
    if not len(T): return np.zeros((0, 2, 2))
    up = T[..., 2] > z; flip = up.sum(1) == 2; one = np.where(flip, np.argmin(up, 1), np.argmax(up, 1)); i = np.arange(len(T)); A, B, C = T[i, one], T[i, (one + 1) % 3], T[i, (one + 2) % 3]
    f = lambda P, Q: P[:, :2] + ((z - P[:, 2]) / (Q[:, 2] - P[:, 2]))[:, None] * (Q[:, :2] - P[:, :2]); return np.stack([f(A, B), f(A, C)], 1)
def ray(S, o, d, far=9.):   # distance to the first wall line
    if not len(S): return far
    a, e = S[:, 0] - o, S[:, 1] - S[:, 0]; den = d[0] * e[:, 1] - d[1] * e[:, 0]; ok = abs(den) > 1e-9; den = np.where(ok, den, 1); t = (a[:, 0] * e[:, 1] - a[:, 1] * e[:, 0]) / den; u = (a[:, 0] * d[1] - a[:, 1] * d[0]) / den
    t = t[ok & (t > 1e-4) & (u >= 0) & (u <= 1)]; return min(far, t.min()) if len(t) else far
def near(p, c):   # nearest point of a convex footprint to p
    best, bp = 1e9, None; inside = True
    for i in range(4):
        a, b = c[i], c[(i + 1) % 4]; e = b - a; t = np.clip((p - a) @ e / (e @ e + 1e-12), 0, 1); q = a + t * e; d = np.hypot(*(p - q)); inside &= e[0] * (p - a)[1] - e[1] * (p - a)[0] >= 0
        if d < best: best, bp = d, q
    return (0., p) if inside else (best, bp)
def angle(d, v): return np.degrees(np.arccos(np.clip(d @ v / (np.hypot(*v) + 1e-9), -1, 1)))
def q0(t, o): return ray(np.array([[o.c[i], o.c[(i + 1) % 4]] for i in range(4)]), t.m + t.d * t.half, t.d)
def box(S, z0, z1): return [t for t in S if t.z0 < z1 and t.z1 > z0]

def check_room(name, things, tris, floors):
    bad = lambda t, why: OUT.append(f'{name:22s} {why:42s} {t}')
    walls = {}
    def W(z):
        k = round(z, 1)
        if k not in walls: walls[k] = cut(tris, k + .013)
        return walls[k]
    seats = [t for t in things if t.k in ('seat', 'stool', 'sofa', 'daybed')]; tops = [t for t in things if t.k in ('table', 'desk', 'deskset')]; islands = [t for t in things if re.search(r'_fx_k|sideboards_02|din_table', t.n)]; tvs = [t for t in things if t.k == 'tv']; screens = [t for t in things if t.k in ('screen', 'deskset') or 'security_monitor' in t.n]
    for t in things:
        fl = max([f for f in floors if f <= t.z0 + .35] or [t.z0]); S = W(fl + .9); front = ray(S, t.m, t.d) - t.half; back = min(ray(S, t.m + q * t.w * .6 * t.side, -t.d) for q in (-1, 1)) - t.half; same = [o for o in things if o is not t and abs(o.z - t.z) < 2.2]
        if t.k == 'seat':
            l = sorted(((near(t.m, o.c)[0], o) for o in tops if abs(o.z0 - t.z0) < 1.2), key=lambda q: q[0])
            if l and l[0][0] < 1.1:
                q = near(t.m, l[0][1].c)[1] - t.m if l[0][0] > .05 else l[0][1].m - t.m; a = angle(t.d, q); a = min(a, angle(t.d, l[0][1].m - t.m))
                if a > 40: bad(t, f'chair looks {a:.0f} deg away from its table')
            elif front < .7: bad(t, f'chair faces a wall at {front:.2f} m')
        if t.k in ('sofa', 'daybed') and front < 1.: bad(t, f'sofa faces a wall at {front:.2f} m')
        if t.k == 'sofa':
            aim = [o for o in same if o.k == 'low' and np.hypot(*(o.m - t.m)) < (3.2 if (o.b[2] - o.b[0]) > .85 else 1.6) or o.k == 'desk' and np.hypot(*(o.m - t.m)) < 3 or 'pooltable' in o.n and np.hypot(*(o.m - t.m)) < 6 or o.k == 'sofa' and np.hypot(*(o.m - t.m)) < 3 and angle(o.d, t.m - o.m) < 60 and 'pooltable' not in o.n] + [o for o in tvs if np.hypot(*(o.m - t.m)) < 9]
            if aim and not any(re.search(a, name) and re.search(b, t.n) for a, b in VIEW) and min(angle(t.d, o.m - t.m) for o in aim) > 62: bad(t, 'sofa turned away from table and TV')
        if t.k == 'stool':
            def reach(d): return min([ray(W(fl + .8), t.m, d)] + [near(t.m, o.c)[0] for o in same if angle(d, o.m - t.m) < 50 and o.z1 > fl + .7 and o.k != 'stool'])
            f, k = reach(t.d), reach(-t.d); STOOLS.append((name, t.n, f, k))      # the sitter looks along t.d (plugin: yaw + 180 + H, H = 0)
            if f > 1. or f > k: bad(t, f'stool: counter {f:.2f} m ahead, {k:.2f} m behind')
        if t.k == 'screen':
            l = [(np.hypot(*(o.m - t.m)), o) for o in seats if angle(t.d, o.m - t.m) < 45 and np.hypot(*(o.m - t.m)) < 1.9]
            if not l: bad(t, 'screen with nobody in front of it')
            elif angle(min(l, key=lambda q: q[0])[1].d, t.m - min(l, key=lambda q: q[0])[1].m) > 60: bad(t, 'the chair turns its back to the screen')
        if t.k == 'keyboard' and not any(angle(t.d, o.m - t.m) < 45 and np.hypot(*(o.m - t.m)) < 1.7 for o in seats): bad(t, 'keyboard with nobody in front')
        if t.k == 'deskset' and not any(angle(t.d, o.m - t.m) < 50 and np.hypot(*(o.m - t.m)) < 2. for o in seats): bad(t, 'desk without a chair on its side')
        if t.k == 'tv':
            l = [o for o in same if o.k in ('sofa', 'seat', 'stool', 'daybed', 'back') and angle(t.d, o.m - t.m) < 65 and np.hypot(*(o.m - t.m)) < 11 and (o.k != 'back' or 'bed' in o.n)]
            if not l and ray(S, t.m, t.d) < 9: bad(t, 'TV that no seat can see')
            if back > .3: bad(t, f'TV {back:.2f} m from the wall behind')
        if t.k == 'onwall' and t.z < 40:
            b = ray(W(t.z), t.m + t.d * .05, -t.d); f = ray(W(t.z), t.m + t.d * .05, t.d)
            if b > .22: bad(t, f'hangs {b:.2f} m off the wall' if b < 9 else 'hangs on nothing')
            if f < .6: bad(t, f'picture faces a wall at {f:.2f} m')
        if t.k == 'server' and front < .8: bad(t, f'the front of the rack has {front:.2f} m')
        if t.k == 'server' and (q := min([ray(np.array([[o.c[i], o.c[(i + 1) % 4]] for i in range(4)]), t.m + t.d * t.half, t.d) for o in same if np.hypot(*(o.m - t.m)) < 5] or [9])) < .8: bad(t, f'the front of the rack is {q:.2f} m from the next thing')
        if t.k == 'back' and 'kwall' not in t.n:
            o2 = min([ray(np.array([[o.c[i], o.c[(i + 1) % 4]] for i in range(4)]), t.m, -t.d) - t.half for o in same if o.z1 - o.z0 > .5 and np.hypot(*(o.m - t.m)) < 3] or [9])   # back to back with another piece
            if min(back, o2) > .46: bad(t, f'back {back:.2f} m from any wall')
            need = .6
            if front < need: bad(t, f'only {front:.2f} m free in front')
            for o in same:
                if o.k in ('low', 'stool', 'onwall', 'counter') or o.z0 > fl + 1.2 or o.z1 - o.z0 < .35 or 'rug' in o.n or o.k is None and max(o.w, o.half) < .4 or 'bench' in o.n and 'bed' in t.n or 'vase' in o.n or t.z0 > o.z1 - .1 or o.k == 'sofa' and 'sideboard' in t.n or 'gymbench' in o.n and q0(t, o) > .3: continue
                q = ray(np.array([[o.c[i], o.c[(i + 1) % 4]] for i in range(4)]), t.m + t.d * t.half, t.d)
                if q < .45 and not (o.k == 'seat' and re.search('sideboards_02|console|fx_k', t.n)): bad(t, f'{q:.2f} m to {o.n} in front')
        if t.k == 'shower':
            if back > .3: bad(t, f'shower head side {back:.2f} m from the wall')
            if front < .55: bad(t, f'shower opens to a wall at {front:.2f} m')
        if t.k == 'counter':
            S2 = W(t.z0 + .1); b, f = ray(S2, t.m, -t.d), ray(S2, t.m, t.d)
            if f < b and f < .8: bad(t, f'faces the wall at {f:.2f} m')
            elif b > .75: bad(t, f'on the counter with its back {b:.2f} m from the wall')
    # what stands in front of a door is found by InteriorCheck (blocked); rows along a wall must look the same way
    for a in things:
        if a.k in ('back', 'server', 'counter', 'gym') or a.k == 'onwall':
            for b in things:
                if b is not a and b.n == a.n and abs(b.z - a.z) < .1 and abs((b.m - a.m) @ a.d) < .12 and np.hypot(*(b.m - a.m)) < 2 * a.w + .5 and a.d @ b.d < .9 and id(a) < id(b): bad(a, f'its neighbour looks the other way')

STOOLS = []
COL = {'seat': 'blue', 'stool': 'blue', 'sofa': 'navy', 'daybed': 'navy', 'bench': 'blue', 'screen': 'red', 'deskset': 'red', 'tv': 'red', 'keyboard': 'orange', 'back': 'green', 'shower': 'teal', 'bath': 'teal', 'onwall': 'gray', 'counter': 'purple', 'table': 'brown', 'desk': 'brown', 'low': 'tan', 'gym': 'magenta', 'lounger': 'blue', 'server': 'darkgreen'}
def plan(name, things, tris, z, x0, y0, x1, y1, px=70, names=True):
    im = Image.new('RGB', (int((x1 - x0) * px), int((y1 - y0) * px)), 'white'); D = ImageDraw.Draw(im); P = lambda p: ((p[0] - x0) * px, (y1 - p[1]) * px)
    for a, b in cut(tris, z + 1.1): D.line([P(a), P(b)], fill=(60, 60, 60), width=2)
    for a, b in cut(tris, z + .5): D.line([P(a), P(b)], fill=(190, 190, 190))
    for t in sorted(things, key=lambda t: t.z0):
        if not (z - .5 < t.z0 < z + 2.6) or 'rug' in t.n or t.z0 > z + 2.1: continue
        c = COL.get(t.k, (170, 170, 170)); D.polygon([P(p) for p in t.c], outline=c)
        if t.k:
            if t.f is not None: a, b = P(t.m), P(t.m + t.d * (t.half + .16)); D.line([a, b], fill=c, width=2); D.ellipse([b[0] - 4, b[1] - 4, b[0] + 4, b[1] + 4], fill=c)
        if names and t.k not in ('onwall', 'keyboard') and (t.k or max(t.w, t.half) > .3): D.text((P(t.m)[0] - 26, P(t.m)[1] - 5), re.sub(r'^(isnrk_)?(apa_mp_h_|islaneon_.*_fx_|ex_prop_|ex_mp_h_|hei_heist_|m25_2_(int_01|prop_m52)_|prop_|dnxprops_(furniture|home)_)', '', t.n)[:16], fill=c)
    D.text((4, 4), name, fill='red'); im.save(f'{R}/debug/plan_{name}.png')

if __name__ == '__main__':
    def shell(ents, inv=None):
        o = []
        for e in ents:
            t = M(e[0])
            if t is not None: q = t.copy(); q[..., :2] = turn(t[..., :2], e[4]) + (e[1], e[2]); q[..., 2] += e[3]; o.append(q)
        return np.concatenate(o) if o else np.zeros((0, 3, 3))
    seen = set()
    for n, m in sj['mlos'].items():
        s = n[9:]; code = re.sub(r'_[a-z]\d+$', '', s)
        if only and not re.search(only, s) or not only and code in seen and code != 'x': continue
        seen.add(code); own = [e for e in m['ents'] if e[0] in OURS and '_fx_' not in e[0]]; rest = [Thing(e) for e in m['ents'] if not (e[0] in OURS and '_fx_' not in e[0]) and foot(e[0])]
        T = shell(own); fl = sorted({round(r[1][2], 2) for r in m['rooms'][1:]}); check_room(s, rest, T, fl)
        if PLAN: a = [r[1] for r in m['rooms'][1:]]; b = [r[2] for r in m['rooms'][1:]]; plan(s, rest, T, fl[0], min(q[0] for q in a) - .6, min(q[1] for q in a) - .6, max(q[0] for q in b) + .6, max(q[1] for q in b) + .6)
    # the mansion (world: x = -4038 + y, y = -1260 - x) and its garage
    if not only or re.search(only, 'mansion'):
        HX, HY, HZ = -4038., -1260., 7.2
        inn = [e for e in sj['ents'] if -4041 < e[1] < -4000 and abs(e[2] - HY) < 26 and e[3] > 4]; own = [e for e in inn if e[0] in OURS and '_fx_' not in e[0] and 'night' not in e[0]]; big = [e for e in sj['ents'] if e[0] in OURS and re.search('villa', e[0]) and 'night' not in e[0] and e not in own]
        T = shell(own + big); T = T[(T[..., 0].min(1) < -3995) & (T[..., 0].max(1) > -4045) & (T[..., 1].min(1) < HY + 30) & (T[..., 1].max(1) > HY - 30)]; things = [Thing(e) for e in inn if e[0] not in OURS and foot(e[0])]; check_room('mansion', things, T, [HZ, HZ + 3.9])
        if PLAN:
            for i, z in enumerate((HZ, HZ + 3.9)): plan(f'mansion_{i}', [t for t in things if z - .5 < t.z0 < z + 3.2], T, z, -4041, HY - 20, -4001, HY + 20, 50)
    if not only or re.search(only, 'outdoor'): __import__('orient_out').run(M, sj, Thing, foot, kind, turn, cut, ray, angle, OUT, PLAN)
    print(f'stools indoors: {len(STOOLS)}, counter ahead at most {max([q[2] for q in STOOLS] or [0]):.2f} m, nearest thing behind {min([q[3] for q in STOOLS] or [0]):.2f} m', dict(collections.Counter(q[0] for q in STOOLS)))
    OUT[:] = list(dict.fromkeys(OUT)); c = collections.Counter(re.sub(r'[-\d.]+', '#', l[23:65]).strip() for l in OUT); open(f'{R}/out_prev/orient.txt', 'w').write('\n'.join(OUT) + '\n'); print('\n'.join(OUT) if len(OUT) < 260 else len(OUT)); print(len(OUT), 'findings:', dict(c))
