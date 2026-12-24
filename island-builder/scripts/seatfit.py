"""seatfit.py [preview dir] [only=<regex>] [draw] : nobody goes through what they sit on.

debug/bones.txt (the plugin's `gabones`, run as Michael and as the two Online bodies) holds every bone of every seated pose of the game, all along its clips.
Each seat of acts_data.h is put together again with everything that stands round it (chair, table, desk, walls: the preview's meshes), turned into a field of
distances, and the poses are tried in it, moved a few centimetres each way, until no arm goes through an armrest, no leg through a table and no back through a
cushion. Writes seatfit.h: for every act the poses that fit, for men and for women, and where the scene's origin goes.
Report: out_prev/seatfit.txt (what does not fit anywhere needs its furniture moved)."""
import sys, re, os, collections; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
for v in ('OMP_NUM_THREADS', 'OPENBLAS_NUM_THREADS'): os.environ.setdefault(v, '1')      # many processes: one thread each
import numpy as np
from concurrent.futures import ProcessPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = next((a for a in sys.argv[1:] if a.startswith('out_')), 'out_prev'); ONLY = next((a[5:] for a in sys.argv[1:] if a.startswith('only=')), None)
WX, WY = -4650, -1250; B = dict(pelvis=0, sp1=1, sp3=2, neck=3, head=4, lu=5, lf=6, lh=7, lt=8, ru=9, rf=10, rh=11, rt=12, lth=13, lca=14, lft=15, lto=16, rth=17, rca=18, rft=19, rto=20)
# kind of pose: its clips in bones.txt (first the still one), which way the body looks over the scene's own +y, what it is for
CH = 'amb@prop_human_seat_chair@'; POSES = []
def pose(name, male, female, clips, use, turn, tilt=0): POSES.append(dict(name=name, d=(male, female), clips=clips, use=use, turn=turn, tilt=tilt))      # tilt: the whole scene leant back
for k, v in zip('abcd', ('office',) * 4): pose('office_' + k, f'anim@amb@office@seating@male@var_{k}@base@', f'anim@amb@office@seating@female@var_{k}@base@', ('BASE', 'IDLE_A', 'IDLE_B', 'IDLE_C'), 'sit', 180)
for k in 'ab': pose('club_' + k, f'anim@amb@clubhouse@seating@male@var_{k}@base@', f'anim@amb@clubhouse@seating@female@var_{k}@base@', ('BASE', 'IDLE_A', 'IDLE_B', 'IDLE_C'), 'sit', 180)
for m, f in (('generic', 'proper'), ('right_foot_out', 'legs_crossed'), ('left_elbow_on_knee', 'arms_folded'), ('elbows_on_knees', 'proper')): pose('chair_' + m, f'{CH}male@{m}@base', f'{CH}female@{f}@base', ('base', 'idle_a', 'idle_b', 'idle_c'), 'sit', 0)
pose('computer', 'anim@amb@office@boss@male@', 'anim@amb@office@boss@female@', ('computer_idle',), 'desk', 180); pose('computer2', 'anim@amb@clubhouse@boss@male@', 'anim@amb@clubhouse@boss@female@', ('computer_idle',), 'desk', 180)
for k in 'abc': pose('laptop_' + k, f'anim@amb@office@laptops@male@var_{k}@base@', f'anim@amb@office@laptops@female@var_{k}@base@', ('base',), 'desk', 180)
pose('bar_hands', 'amb@prop_human_seat_bar@male@hands_on_bar@base', 'amb@prop_human_seat_bar@female@left_elbow_on_bar@base', ('base',), 'bar', 0); pose('bar_elbows', 'amb@prop_human_seat_bar@male@elbows_on_bar@base', 'amb@prop_human_seat_bar@female@elbows_on_bar@base', ('base',), 'bar', 0)

for t in (0, 7, 14): pose(f'lounger{t}', 'amb@prop_human_seat_sunlounger@male@base', 'amb@prop_human_seat_sunlounger@female@base', ('base',), 'lounge', 0, t)

def bones():
    d = {}
    for l in open(R + '/debug/bones.txt'):
        p = l.split()
        if p[1] == 'done': continue
        d.setdefault((p[1], p[2], p[3].lower(), p[4].lower()), []).append(np.array([[float(v) for v in q.split(',')] for q in p[7:]]))
    return d
def frames(d, P, sex, clips=None):   # (n, 21, 3): person looking along +y; both male bodies
    o = []
    for (s, m, k, c), v in d.items():
        if s == ('male', 'female')[sex] and k == (P['d'][sex].lower() if not c.startswith('idle') or 'amb@prop' not in k else P['d'][sex].lower().replace('@base', '@idle_a')) and c in [q.lower() for q in (clips or P['clips'])]: o += v if len(v) <= 3 else v[::2]
    if not o: return None
    a = np.stack(o); a = a * [-1, -1, 1] if P['turn'] else a; c, s = np.cos(np.radians(P['tilt'])), np.sin(np.radians(P['tilt'])); return a @ np.array([[1, 0, 0], [0, c, s], [0, -s, c]])
# the body as balls along its bones: (group, bone a, bone b, radius at a, radius at b, how many, sideways)
BODY = [('hip', 'pelvis', 'pelvis', .115, .115, 1, .075), ('thigh', 'lth', 'lca', .085, .06, 7, 0), ('thigh', 'rth', 'rca', .085, .06, 7, 0), ('leg', 'lca', 'lft', .058, .045, 7, 0), ('leg', 'rca', 'rft', .058, .045, 7, 0), ('foot', 'lft', 'lto', .05, .035, 4, 0), ('foot', 'rft', 'rto', .05, .035, 4, 0),
        ('back', 'pelvis', 'sp1', .11, .11, 2, .07), ('back', 'sp1', 'sp3', .11, .115, 4, .08), ('back', 'sp3', 'neck', .11, .06, 3, .04), ('head', 'head', 'head', .1, .1, 1, 0),
        ('arm', 'lu', 'lf', .05, .042, 5, 0), ('arm', 'ru', 'rf', .05, .042, 5, 0), ('arm', 'lf', 'lh', .042, .03, 6, 0), ('arm', 'rf', 'rh', .042, .03, 6, 0), ('hand', 'lh', 'lt', .03, .015, 3, 0), ('hand', 'rh', 'rt', .03, .015, 3, 0)]
GROUPS = ['hip', 'thigh', 'leg', 'foot', 'back', 'head', 'arm', 'hand']
def balls(fr):   # (n, k, 3), radii, group index
    P, r, g = [], [], []
    for q, a, b, ra, rb, n, side in BODY:
        for i in range(n):
            t = i / max(1, n - 1); c = fr[:, B[a]] * (1 - t) + fr[:, B[b]] * t
            for s in ((-1, 1) if side else (0,)):
                w = fr[:, B['ru']] - fr[:, B['lu']] if q != 'hip' else fr[:, B['rth']] - fr[:, B['lth']]; w = w * [1, 1, 0]; w = w / (np.linalg.norm(w, axis=1)[:, None] + 1e-9)
                P.append(c + w * side * s); r.append(ra * (1 - t) + rb * t); g.append(GROUPS.index(q))
    return np.stack(P, 1), np.array(r), np.array(g)

# ------------------------------------------------------------------ the world
def jh(n):
    h = 0
    for c in n.lower().encode(): h = (h + c) & 0xffffffff; h = (h + (h << 10)) & 0xffffffff; h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff; h ^= h >> 11; return (h + (h << 15)) & 0xffffffff
def acts(f):
    s = open(f).read(); return [(k, *map(float, (x, y, z, h, fl)), int(m, 16), int(sc)) for k, x, y, z, h, fl, m, sc in re.findall(r"\{'(.)',([-\d.]+)f,([-\d.]+)f,([-\d.]+)f,([-\d.]+)f,([-\d.]+)f,0x([0-9A-F]+),(-?\d+)\}", s)]
def rot(a): a = np.radians(a); c, s = np.cos(a), np.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
LO, HI, H = np.array([-.95, -1.0, -.75]), np.array([.95, 1.25, 1.3]), .025
def field(tris):   # signed distances on a grid round the seat, from the triangles near it
    from scipy.spatial import cKDTree
    a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]; n = np.cross(b - a, c - a); ar = np.linalg.norm(n, axis=1) / 2; ok = ar > 1e-8; a, b, c, n, ar = a[ok], b[ok], c[ok], n[ok], ar[ok]; n = n / (2 * ar[:, None])
    # clip the big ones by cutting them up
    while True:
        e = np.stack([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)], 1); big = e.max(1) > .12
        if not big.any(): break
        k = e[big].argmax(1); A = np.where((k == 0)[:, None], a[big], np.where((k == 1)[:, None], b[big], c[big])); BB = np.where((k == 0)[:, None], b[big], np.where((k == 1)[:, None], c[big], a[big])); C = np.where((k == 0)[:, None], c[big], np.where((k == 1)[:, None], a[big], b[big])); M = (A + BB) / 2; nn = n[big]
        a, b, c, n = np.concatenate([a[~big], A, M]), np.concatenate([b[~big], M, BB]), np.concatenate([c[~big], C, C]), np.concatenate([n[~big], nn, nn]); lo, hi = np.minimum(np.minimum(a, b), c), np.maximum(np.maximum(a, b), c); q = ((hi > LO - .15) & (lo < HI + .15)).all(1); a, b, c, n = a[q], b[q], c[q], n[q]
        if not len(a): return None
    pts, nor = [], []
    for u, v in ((1/3, 1/3), (.08, .08), (.84, .08), (.08, .84), (.46, .46), (.46, .08), (.08, .46), (.6, .2), (.2, .6), (.2, .2)): pts.append(a * (1 - u - v) + b * u + c * v); nor.append(n)
    pts, nor = np.concatenate(pts), np.concatenate(nor); key = np.unique(np.round(pts / .012).astype(int) * 4 + np.round(nor * 1.4).astype(int) % 4, axis=0, return_index=True)[1]; pts, nor = pts[key], nor[key]
    ax = [np.arange(LO[i], HI[i], H) for i in range(3)]; G = np.stack(np.meshgrid(*ax, indexing='ij'), -1).reshape(-1, 3); from scipy.ndimage import distance_transform_edt
    sh = [len(q) for q in ax]; occ = np.ones(sh, bool); c = np.round((pts - LO) / H).astype(int); c = c[((c >= 0) & (c < sh)).all(1)]; occ[c[:, 0], c[:, 1], c[:, 2]] = False; near = np.where(distance_transform_edt(occ).reshape(-1) * H < .17)[0]      # only close to something does it matter how far
    f = np.full(len(G), .3); G = G[near]; T = cKDTree(pts, balanced_tree=False, compact_nodes=False); d, i = T.query(G, k=3, distance_upper_bound=.2, workers=1); ok = np.isfinite(d); i = np.where(ok, i, 0); d = np.where(ok, d, 9.)
    s = (((G[:, None] - pts[i]) * nor[i]).sum(-1) * ok / (d + .004)).sum(1); f[near] = np.where(ok[:, 0], np.where(s < 0, -d[:, 0], d[:, 0]), .3)
    return f.reshape([len(q) for q in ax]).astype(np.float32)
def look(f, p):   # the field at points, between the grid's
    from scipy.ndimage import map_coordinates
    q = (p - LO) / H; return map_coordinates(f, q.reshape(-1, 3).T, order=1, mode='nearest', prefilter=False).reshape(q.shape[:-1])
SOFT = r'sofa|chairarm|armchair|cine|yacht'; WEIGHT = np.array([1.2, 1, 1, .8, 1, 2, 1.3, .7]); FWD = np.arange(-.16, .23, .03); UP = np.arange(-.05, .12, .017); SIDE = np.array([0, -.05, .05])
def allow(soft): return np.array([.045, .045, .012, .02, .045, 0, .012, .02]) if soft else np.array([.02, .02, .012, .02, .02, 0, .012, .02])
DATA = None
def work(job):
    global DATA
    if DATA is None: DATA = bones()
    key, tris, fl, soft, uses = job; f = field(tris); res = []
    if f is None: return key, None
    # the keys the hands belong on: the keyboard or the laptop in front
    keys = [np.array([float(e[1]), float(e[2]) - (.1 if 'laptop' in e[0] else 0), float(e[3]) + .07]) for e in key[3:] if re.search('keyboard|laptop', e[0]) and abs(float(e[1])) < .35 and .2 < float(e[2]) < .9]; keys = min(keys, key=lambda t: abs(t[0])) if keys else None
    for i, P in enumerate(POSES):
        if P['use'] not in uses: continue
        for sex in (0, 1):
            fr = frames(DATA, P, sex)
            if fr is None: continue
            p, r, g = balls(fr); base = np.array([-fr[:, 0, 0].mean(), -fr[:, 0, 1].mean() + .02, .122 - fr[:, 0, 2].mean()]); al = allow(soft or P['use'] == 'lounge'); still = p[::max(1, len(p) // 6)].astype(np.float32); r = r.astype(np.float32)
            lean = P['use'] == 'lounge'; hands = (fr[:, B['lh']] + fr[:, B['rh']]).mean(0) / 2 + base if P['use'] == 'desk' and keys is not None else None
            miss = lambda o: np.maximum(0, np.linalg.norm((hands + o - keys) * [1, 1, 1.3], axis=-1) - .03)
            def score(off):
                q = still[None] + (base + off[:, None, None]).astype(np.float32); pen = np.maximum(r - look(f, q), r - (q[..., 2] - fl)).max(1); w = np.stack([pen[:, g == k].max(1) for k in range(len(GROUPS))], 1)
                gap = np.maximum(0, -w[:, 0]) + np.maximum(0, -w[:, 1]) * .3 + (np.maximum(0, -w[:, 4] - .02) * .6 + np.maximum(0, -w[:, 5] - .05) * .3 if lean else 0); over = np.maximum(0, w - al); return (over * WEIGHT).sum(1) + 1.2 * np.maximum(0, gap - .012) + .06 * np.abs(off[:, 0]) + .03 * np.abs(off[:, 1]) + .02 * np.abs(off[:, 2]) + (.35 * miss(off) if hands is not None else 0), over, gap
            # first a coarse net, then finer round the three best
            grid = lambda *a: np.stack(np.meshgrid(*a, indexing='ij'), -1).reshape(-1, 3); off = grid(SIDE[:1], np.arange(-.4, .42, .06) if P['use'] == 'lounge' else FWD[::2], np.arange(-.1, .14, .034) if P['use'] == 'lounge' else UP[::2]); cost, over, gap = score(off); top = off[np.argsort(cost)[:3]]
            off = np.unique(np.concatenate([t + grid(SIDE, [-.03, 0, .03], [-.017, 0, .017]) for t in top]).round(4), axis=0); cost, over, gap = score(off); b = cost.argmin()
            # a forearm that rests on the air (poses made for armrests, on a seat without them)
            hover = float(miss(off[b])) if hands is not None else 0.
            if P['use'] == 'sit':
                q0 = balls(frames(DATA, P, sex, P['clips'][:1])); q = q0[0][::4] + base + off[b]; own = np.isin(g, [GROUPS.index(k) for k in ('hip', 'thigh', 'leg', 'back')]); na = len(g) - 6; L = [*range(na - 12, na - 6), *range(na, na + 3)]; Rr = [*range(na - 6, na), *range(na + 3, na + 6)]
                for a, o in ((L, Rr), (Rr, L)):
                    d = np.full((len(q), len(a)), .3)
                    for n_, i_ in enumerate(a):
                        d[:, n_] = look(f, q[:, i_]) - r[i_]; m_ = own | (np.isin(np.arange(len(g)), o) if n_ > 3 else False); d[:, n_] = np.minimum(d[:, n_], (np.linalg.norm(q[:, m_] - q[:, i_, None], axis=2) - r[m_] - r[i_]).min(1))
                    hover = max(hover, float(d[:, 3:].min(1).mean()))
                cost[b] += .4 * max(0, hover - .03)
            # the way in and out, for the scenes that have one
            way = 9.
            if P['name'][:4] in ('offi', 'club'):
                e = frames(DATA, P, sex, ('ENTER',)); 
                if e is not None: q, rr, gg = balls(e); m = np.isin(gg, (1, 2, 4, 5, 6)); z = look(f, q[:, m] + base + off[b]); inside = ((q[:, m] + base + off[b] > LO) & (q[:, m] + base + off[b] < HI)).all(-1); way = float(np.where(inside, rr[m] - z, 0).max())
            res.append((i, sex, *(base + off[b]).round(3).tolist(), round(float(over[b].max()), 3), GROUPS[int((over[b]).argmax())], round(float(gap[b]), 3), round(way, 3), round(float(cost[b]), 3), round(hover, 3)))
    return key, res

if __name__ == '__main__':
    from meshlib import Meshes
    import time; t0 = time.time(); M = Meshes(OUT); sj = M.sj; A = acts(f'{R}/{OUT}/acts_data.h'); names = {}
    ents = [(e[0], e[1], e[2], e[3], e[4], 0) for e in sj['ents']]
    for ipl, arch, x, y, z, yaw in sj['places']:
        if arch in sj['mlos']:
            r = rot(yaw)
            for e in sj['mlos'][arch]['ents']: q = r @ np.array(e[1:4]); ents.append((e[0], x + q[0], y + q[1], z + q[2], e[4] + yaw, 1))
    for e in ents: names[jh(e[0])] = e[0]
    pos = np.array([e[1:4] for e in ents]); box = {}
    def bx(n):
        if n not in box:
            t = M(n); box[n] = None if t is None else (t.reshape(-1, 3).min(0), t.reshape(-1, 3).max(0))
        return box[n]
    ctr, rad = np.zeros((len(ents), 3)), np.zeros(len(ents))
    for i, e in enumerate(ents):
        b = bx(e[0])
        if b is None: rad[i] = -9; continue
        ctr[i] = rot(e[4]) @ ((b[0] + b[1]) / 2) + pos[i]; rad[i] = np.linalg.norm(b[1] - b[0]) / 2
    jobs, of, small = {}, [], {}
    for n, (k, x, y, z, h, fl, m, sc) in enumerate(A):
        if k not in 'CHINL' or (ONLY and 'merge' not in sys.argv and not re.search(ONLY, names.get(m, '?'))): of.append(None); continue
        c = np.array([x, y, z]); near = np.where((np.linalg.norm(ctr - c, axis=1) < rad + 1.4) & (rad > 0))[0]; inn = [i for i in near]; g = rot(-h); parts, key = [], [names.get(m, '?'), sc >= 0, round(z - fl, 2)]
        for i in inn:
            e = ents[i]; big = e[0].startswith('islaneon') and rad[i] > 40
            if big and not any(ents[j][5] for j in near) and abs(x - WX - 620) > 14: continue      # the island's ground: a flat floor
            if e[0] not in small: t = M(e[0]).astype(np.float32); small[e[0]] = (t, t.min(1), t.max(1))
            t, mn, mx = small[e[0]]; o = rot(-e[4]) @ (c - pos[i])
            if len(t) > 3000: t = t[((mx > o - 1.7) & (mn < o + 1.7)).all(1)]
            if not len(t): continue
            r = g @ rot(e[4]); p = g @ (pos[i] - c); t = t @ r.T + p; q = ((t.max(1) > LO - .1) & (t.min(1) < HI + .1)).all(1); t = t[q]
            if len(t): parts.append(t); key.append((e[0], *np.round(p, 2), round(e[4] - h) % 360, len(t)))
        if not parts: of.append(None); print('nothing round', names.get(m), x, y); continue
        key = tuple([*key[:3], *sorted(key[3:], key=str)]); of.append(key)
        if key not in jobs: nm = names.get(m, '?'); jobs[key] = (key, np.concatenate(parts).astype(np.float32), fl - z, bool(re.search(SOFT, nm)), ('desk',) if sc >= 0 else ('bar', 'sit') if k == 'H' else ('lounge',) if k == 'L' else ('sit',))
    print(f'{len(A)} acts, {len(jobs)} different places, {time.time() - t0:.0f} s'); res = {}
    if 'jobs' in sys.argv: import pickle; pickle.dump(jobs, open(R + '/debug/seatjobs.pkl', 'wb')); sys.exit()
    if 'merge' in sys.argv:      # the places of the last run that have not changed keep their fits (but for only=)
        import pickle; res = {k: r for k, r in pickle.load(open(f'{R}/{OUT}/seatfit.pkl', 'rb'))[2].items() if k in jobs and not (ONLY and re.search(ONLY, k[0]))}; jobs = {k: j for k, j in jobs.items() if k not in res}; ONLY = None; print(f'{len(jobs)} to fit')
    with ProcessPoolExecutor(int(os.environ.get('JOBS', 13))) as ex:
        if 'pick' in sys.argv: jobs = {}
        for k, r in ex.map(work, jobs.values(), chunksize=4): res[k] = r
    print(f'fitted, {time.time() - t0:.0f} s'); import pickle
    if 'draw' in sys.argv: pickle.dump(jobs, open(R + '/debug/seatjobs.pkl', 'wb'))
    if 'pick' in sys.argv: A, of, res, names = pickle.load(open(f'{R}/{OUT}/seatfit.pkl', 'rb'))      # only the choice again
    pickle.dump((A, of, res, names), open(f'{R}/{OUT}/seatfit.pkl', 'wb')); by = collections.defaultdict(list)
    for k, r in res.items(): by[k[0], k[1]].append((k, r))
    # what goes to the plugin: for every act up to six poses that fit, the best first (when none does, the least bad one)
    BD = bones(); level = set()      # the desk poses with both hands on the keys, not one of them far ahead or up
    for i, P in enumerate(POSES):
        for sex in (0, 1) if P['use'] == 'desk' else ():
            fr = frames(BD, P, sex); d = np.abs(fr[:, B['lh']] - fr[:, B['rh']]).mean(0) if fr is not None else np.ones(3)
            if max(d[1], d[2]) < .13: level.add((i, sex))
    def pick(r, sex, bar=False):
        q = sorted((a for a in r or [] if a[1] == sex), key=lambda a: a[9]); good = [a for a in q if a[5] <= .012 and a[7] <= (.045 if POSES[a[0]]['use'] == 'desk' else .03)]; best = [a for a in good if a[10] < .05] or good
        if best and POSES[best[0][0]]['use'] == 'desk': best = [a for a in best if (a[0], sex) in level] or best; m = min(a[10] for a in best); best = sorted((a for a in best if a[10] < m + .04), key=lambda a: a[10])      # the hands nearest to the keys
        if bar: best = [a for a in best if not re.search('elbow.*knee|club_b', POSES[a[0]]['name'])] or best      # nobody hunches at a counter
        return (best or q[:1])[:6], bool(good)
    rows, at, idx, bad = [], [], {}, collections.Counter()
    for n, a in enumerate(A):
        o = []
        for sex in (0, 1):
            l, ok = pick(res.get(of[n]), sex, a[0] == 'H') if of[n] else ([], True); t = tuple((q[0] | (128 if q[8] < .05 else 0), *(int(round(v * 1000)) for v in q[2:5])) for q in l)
            if of[n] and not ok: bad[of[n][0], of[n][1], sex, *( (POSES[l[0][0]]['name'], l[0][5], l[0][6]) if l else ('nothing', 0, ''))] += 1
            if t not in idx: idx[t] = len(rows); rows += t
            o.append((idx[t] if t else 0, len(t)))
        at.append(o)
    L = ['// Generated by IslandBuilder (scripts/seatfit.py): how each seat is sat on so that nobody goes through it. Do not edit.', '#pragma once', '// a pose: its scene for men and for women, the still clip, the turn of the scene over where the person looks, whether it has idles of its own and a way in and out, how far it leans back']
    L += ['struct SeatPose { const char *m, *f, *base; float turn; char idles; bool way; float tilt; };', 'static const SeatPose SEAT_POSES[] = {'] + ['    {"%s", "%s", "%s", %d.f, %s, %s, %d.f},' % (*P['d'], P['clips'][0], P['turn'], "'o'" if P['name'][:4] in ('offi', 'club') else "'c'" if P['name'][:5] == 'chair' else '0', 'true' if P['name'][:4] in ('offi', 'club') else 'false', P['tilt']) for P in POSES] + ['};']
    L += ['// pose (+128: free way in and out), the scene\'s origin from the seat in mm: to the right, ahead, up, seen by who sits', 'static const short SEAT_FITS[][4] = {'] + [''.join('{%d,%d,%d,%d},' % r for r in rows[i:i + 10]) for i in range(0, len(rows), 10)] + ['};', '// for every line of GACTS: first fit and how many, men then women', 'struct SeatFitAt { unsigned short at[2]; unsigned char n[2]; };', f'static const SeatFitAt SEAT_FIT_OF[] = {{']
    L += [''.join('{{%d,%d},{%d,%d}},' % (o[0][0], o[1][0], o[0][1], o[1][1]) for o in at[i:i + 12]) for i in range(0, len(at), 12)] + ['};', '']
    if not ONLY: open(f'{R}/{OUT}/seatfit.h', 'w', newline='\n').write('\n'.join(L))
    print(f'{len(rows)} fits; acts where nothing fits: {sum(bad.values()) / 2:.0f}')
    for k, n in sorted(bad.items(), key=lambda q: -q[1]): print('  ', n, *k)
    for (n, sc), v in sorted(by.items()):
        print(n, 'desk' if sc else '', len(v), 'places')
        for sex in (0, 1):
            t = collections.defaultdict(list)
            for k, r in v:
                for q in r or []:
                    if q[1] == sex: t[POSES[q[0]]['name']].append((q[5], q[6], q[8], q[7]))
            print('   ', 'mf'[sex], ' '.join(f'{p}:{np.median([a[0] for a in l])*100:.0f}/{max(a[0] for a in l)*100:.0f}{max(l)[1][:2]}' for p, l in t.items()))
