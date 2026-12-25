"""holes.py: is anything wrong at one of our two city blocks? Everything from the archives, nothing from the running game.

  1 zonedump (docs/README.md, "City blocks") of the block with all the archives AND out_apt/dlc.rpf
  2 python scripts/holes.py mhc|hg <that dir> [step in m, 4]
It checks both map sets the game switches between (A: the plain maps, the first half minute; B: hei_*, Online):
  VOID   rays from everywhere one can stand, 1.7 m up: those below the horizon that meet no drawn face at all, by the place where they pass through the ground
  SLIT   the same looking straight down, every 7 cm
  BACK   rays that first meet the back of one of our faces (they are drawn from one side only: one looks into or through something)
  FALL   drawn ground with nothing solid there    WALL  solid faces with nothing drawn near them, in a walker's way
  HIDE   occluders standing before something of ours that is in sight: it vanishes
  SITE   live entities of Rockstar's building site
rt.c is a small ray caster; it is compiled to debug/rt.dll the first time (tools/w64devkit)."""
import sys, os, re, ctypes, subprocess, collections, json, numpy as np
R = os.path.abspath(os.path.dirname(__file__) + '/..'); sys.path.insert(0, R + '/scripts'); import zone
dll = R + '/debug/rt.dll'
if not os.path.exists(dll): W = os.path.abspath(R + '/../tools/w64devkit/bin'); subprocess.run([W + '/gcc.exe', '-O3', '-march=native', '-shared', '-fopenmp', '-static', '-o', dll, R + '/scripts/rt.c'], check=True, env={**os.environ, 'PATH': W + ';' + os.environ['PATH']})
L = ctypes.CDLL(dll); P = ctypes.c_void_p; L.rt_build.restype = P; L.rt_build.argtypes = [ctypes.c_int, P, P]; L.rt_cast.argtypes = [P, ctypes.c_int, P, P, ctypes.c_float, ctypes.c_int, P, P, P, ctypes.c_int]
class RT:
    def __init__(s, tri, two=None): s.tri = np.ascontiguousarray(tri, np.float32).reshape(-1, 3, 3); s.two = np.zeros(len(s.tri), np.uint8) if two is None else np.ascontiguousarray(two, np.uint8); s.h = L.rt_build(len(s.tri), s.tri.ctypes.data, s.two.ctypes.data)
    def cast(s, o, d, tmax=1000., cull=1):      # distance (inf: nothing), triangle, front?
        d = np.ascontiguousarray(d, np.float32).reshape(-1, 3); o = np.ascontiguousarray(np.broadcast_to(np.asarray(o, np.float32), d.shape), np.float32); n = len(d); t = np.empty(n, np.float32); i = np.empty(n, np.int32); f = np.empty(n, np.uint8)
        L.rt_cast(s.h, n, o.ctypes.data, d.ctypes.data, tmax, cull, t.ctypes.data, i.ctypes.data, f.ctypes.data, max(1, os.cpu_count() - 4)); return t, i, f.astype(bool)
BOX = {'mhc': (-45, -165, 95, 62), 'hg': (-68, -90, 70, 82)}; ZTOP = {'mhc': 30.7, 'hg': 49}      # over the ground, under the canopies
HOUSE = {'mhc': [(-28, -47.5, 84.5, 47.5), (-20, -118, 64, -62)], 'hg': [(-44, 34, -15.6, 66), (10, -60, 35.4, -26), (-6, -14, 56, 24)]}
SEE = re.compile(r'^prop_|tree|palm|bush|_ov$|_ovl?y|decal|glass|cable|wire|detail|_d$|_d_|weed|grass|fence|rail|emissive|night|skin|_shadow')   # seen through, thin or two-sided
def sets(z):
    last = {}
    for e in z.ents: last[e['map']] = e['archive']
    ours = lambda e: 'dlc.rpf' in e['archive'] and 'dlcpacks' not in e['archive'] and e['map'].startswith('islaneon')
    for name in 'AB':
        heis = {m[4:] for m in last if m.startswith('hei_')}
        def use(e): m = e['map']; return ours(e) or last[m] == e['archive'] and not (name == 'A' and m.startswith('hei_')) and not (name == 'B' and m in heis) and 'consite' not in m and not m.startswith(('lr_', 'fakeint', 'shr_int'))
        yield name, {e['id'] for e in z.ents if e['z'] > -500 and e['lodLevel'] in ('HD', 'ORPHANHD') and use(e)}
def group(p, size=2.5):
    c = collections.defaultdict(list)
    for i, k in enumerate(map(tuple, np.floor(p / size).astype(int))): c[k].append(i)
    return sorted(c.values(), key=len, reverse=True)
def main():
    site, d = sys.argv[1:3]; step = float(sys.argv[3]) if len(sys.argv) > 3 else 4; z = zone.load(d); b = BOX[site]; W = lambda q: np.c_[zone.xy(q[:, :2], site), q[:, 2]]; UV = lambda p: zone.uv(p, site); out = {}
    for name, ids in sets(z):
        print(f'======== {site}, map set {name}: {len(ids)} entities near')
        k = np.isin(z.vsrc, list(ids)); T, S = z.vis[k], z.vsrc[k]; nm = {i: z.by[i]['archetype'] for i in ids}; thin = np.isin(S, [i for i in ids if SEE.search(nm[i])]); mine = np.isin(S, [i for i in ids if nm[i].startswith('islaneon')])
        ln = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1); ok = ln > 1e-7; T, S, thin, mine = T[ok], S[ok], thin[ok], mine[ok]; rt = RT(T, thin)
        hc = {c.split('\t')[1].split('@')[-1][4:] for c in z.csrcs if '\t' in c and c.split('\t')[1].split('@')[-1].startswith('hei_')}; cl = {}
        for i, c in enumerate(z.csrcs):
            if '\t' in c: cl[c.split('\t')[1]] = i
        cu = [i for n, i in cl.items() if not n.startswith(('hi@', 'ma@')) and not (name == 'A' and n.startswith('hei_')) and not (name == 'B' and n in hc)]
        C = z.coll[np.isin(z.csrc, cu)]; CS = z.csrc[np.isin(z.csrc, cu)]; ok = np.linalg.norm(np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0]), axis=1) > 1e-4; C, CS = C[ok], CS[ok]; rc = RT(C)
        # SLIT: straight down every 7 cm, faces that let nothing through only
        step7 = .07; su, sv = np.meshgrid(np.arange(b[0], b[2], step7), np.arange(b[1], b[3], step7)); r7 = RT(T[~thin]); miss7 = []
        for s in range(0, su.size, 1 << 20): q7 = np.c_[su.ravel()[s:s + (1 << 20)], sv.ravel()[s:s + (1 << 20)], np.full(len(su.ravel()[s:s + (1 << 20)]), 300.)]; t7, _, _ = r7.cast(W(q7), np.tile([0, 0, -1.], (len(q7), 1)), 1000); miss7.append(q7[~np.isfinite(t7)])
        q7 = np.concatenate(miss7); print(f'SLIT nothing straight below: {len(q7) * step7 ** 2:.2f} m2'); [print('   u %.1f v %.1f  %.3f m2' % (*q7[a][:, :2].mean(0), len(a) * step7 ** 2)) for a in group(q7[:, :2], 5)[:14]]
        # where one can stand: the drawn ground under the open sky and under the canopies
        gu, gv = np.meshgrid(np.arange(b[0], b[2], .5), np.arange(b[1], b[3], .5)); q = np.c_[gu.ravel(), gv.ravel(), np.full(gu.size, ZTOP[site])]; w = W(q); down = np.tile([0, 0, -1.], (len(q), 1)); solidT = ~thin
        rg = RT(T[solidT]); t, i, _ = rg.cast(w, down, 60); tc, ic, _ = rc.cast(w, down, 60, 0); gz = ZTOP[site] - t; cz = ZTOP[site] - tc
        # inside a building (the first wall in most directions is seen from its back): not a place to stand
        ang = np.arange(8) * np.pi / 4 + .2; H8 = np.stack([np.cos(ang), np.sin(ang), np.zeros(8)], 1)
        def shut(p): t, i, f = rg.cast(np.repeat(p, 8, 0), np.tile(H8, (len(p), 1)), 150, 0); return (np.isfinite(t) & ~f).reshape(-1, 8).sum(1) >= 4
        ins = shut(np.c_[w[:, :2], np.where(np.isfinite(t), gz, ZTOP[site] - 5) + 1.2])
        for u0, v0, u1, v1 in HOUSE[site]: ins |= (q[:, 0] > u0) & (q[:, 0] < u1) & (q[:, 1] > v0) & (q[:, 1] < v1)
        t = np.where(ins, np.inf, t); gz = np.where(ins, -np.inf, gz)
        # FALL: ground drawn, nothing solid within 0.6 m under it; or nothing drawn at all though it is solid
        near = np.isfinite(t); t2, _, _ = rc.cast(np.c_[w[:, :2], np.where(near, gz, 0) + .4], down, 60, 0); fall = near & (t2 > 1.0)
        nod = ~near & ~ins
        for lab, m in (('FALL drawn, not solid', fall), ('VOID nothing drawn from above', nod)):
            g = group(q[m][:, :2]); print(f'{lab}: {m.sum() * .25:.1f} m2'); [print('   u %.1f v %.1f (%.1f %.1f) %.1f m2' % (*q[m][a][:, :2].mean(0), *w[m][a][:, :2].mean(0), len(a) * .25), 'z %.1f' % np.nanmean(np.where(np.isfinite(gz[m][a]), gz[m][a], np.nan)) if near[m][a].any() else '') for a in g[:12]]
        n = int(step / .5); G = gz.reshape(gu.shape); E = []
        for a in range(0, G.shape[0], n):
            for c in range(0, G.shape[1], n):
                if np.isfinite(G[a, c]): E.append((gu[a, c], gv[a, c], G[a, c] + 1.7))
        E = np.array(E); ew = W(E); up = np.tile([0, 0, 1.], (len(E), 1)); tu, iu, fu = rt.cast(ew, up, 300, 0); k = ~(np.isfinite(tu) & ~fu & ~thin[iu]) & ~shut(ew); E, ew = E[k], ew[k]      # (not under the map, nor inside a building)
        N = 2500; a = np.arange(N) + .5; dz = -1 + 1.75 * a / N; ph = a * np.pi * (1 + 5 ** .5); r = np.sqrt(1 - dz ** 2); D = np.stack([r * np.cos(ph), r * np.sin(ph), dz], 1)
        # occluders of this set
        occ = []; occf = {}
        for o in z.occl: occf[o[2]] = o[1]
        heio = {m[4:] for m in occf if m.startswith('hei_')}
        for o in z.occl:
            m = o[2]
            if occf[m] != o[1] or name == 'A' and m.startswith('hei_') or name == 'B' and m in heio or m.startswith('lr_'): continue
            if o[0] == 'box':
                x, y, zz, *r3 = map(float, o[3:]); occ.append(box(x, y, zz, r3)); 
            else: occ.append(np.array(o[4:13], float).reshape(1, 3, 3))
        occ = np.concatenate(occ) if occ else np.zeros((0, 3, 3)); occ = occ[np.linalg.norm(np.cross(occ[:, 1] - occ[:, 0], occ[:, 2] - occ[:, 0]), axis=1) > 1e-3]; ro = RT(occ) if len(occ) else None
        lost, back, hide = [], [], []
        for s in range(0, len(E), 100):
            e = np.repeat(ew[s:s + 100], N, 0); dd = np.tile(D, (len(e) // N, 1)); t, i, f = rt.cast(e, dd, 1500); t0, i0, f0 = rt.cast(e, dd, 1500, 0); miss = ~np.isfinite(t)
            m = miss & (dd[:, 2] < -.03) & ~np.isfinite(t0); zz = np.maximum((np.repeat(E[s:s + 100, 2], N) - 1.7 - 0) * 0 + 1.7, 0) / np.maximum(-dd[:, 2], .03); lost.append(np.c_[e[m] + dd[m] * zz[m][:, None], np.repeat(np.arange(s, min(s + 100, len(E))), N)[m]])
            m = np.isfinite(t0) & ~f0 & ~thin[i0] & mine[i0]; back.append(np.c_[e[m] + dd[m] * t0[m][:, None], np.repeat(np.arange(s, min(s + 100, len(E))), N)[m], i0[m], miss[m]])
            if ro is not None:
                to, io, _ = ro.cast(e, dd, 1500, 0); m = np.isfinite(t) & mine[i] & (to < t - .5) & (to > .3); eid = np.repeat(np.arange(s, min(s + 100, len(E))), N); hide.append(np.c_[eid[m], i[m], io[m]])
        lost = np.concatenate(lost); back = np.concatenate(back); hide = np.concatenate(hide) if hide else np.zeros((0, 3))
        print(f'{len(E)} eyes, {len(E) * N / 1e6:.1f} M rays'); near = UV(lost[:, :2]) if len(lost) else np.zeros((0, 2)); inb = (near[:, 0] > b[0] - 5) & (near[:, 0] < b[2] + 5) & (near[:, 1] > b[1] - 5) & (near[:, 1] < b[3] + 5)
        print(f'VOID below the horizon: {len(lost)} rays, {inb.sum()} through the block')
        for a in group(np.c_[near[inb], lost[inb][:, 2]], 4)[:14]: p = lost[inb][a]; print('   %5d rays %3d eyes  u %.1f v %.1f z %.1f  (%.1f %.1f)' % (len(a), len(set(p[:, 3])), *near[inb][a].mean(0), p[:, 2].mean(), *p[:, :2].mean(0)))
        print(f'BACK of our faces: {len(back)} rays'); q2 = UV(back[:, :2]) if len(back) else np.zeros((0, 2))
        m = back[:, 5] > 0; print(f'   ({m.sum()} of them with nothing behind; the others only by model:', collections.Counter(nm[S[int(x)]] for x in back[~m][:, 4]).most_common(12), ')'); back, q2 = back[m], q2[m]
        for a in group(np.c_[q2, back[:, 2]], 4)[:18]: p = back[a]; c = collections.Counter(nm[S[int(x)]] for x in p[:, 4]).most_common(1)[0][0]; print('   %5d rays %3d eyes  u %.1f v %.1f z %.1f  %s' % (len(a), len(set(p[:, 3])), *q2[a].mean(0), p[:, 2].mean(), c))
        print(f'HIDE: {len(hide)} rays'); [print('   ', nm[S[int(x)]], n) for x, n in collections.Counter(hide[:, 1]).most_common(6)]
        if len(hide): [print('    occluder at', occ[int(x)].mean(0).round(1), UV(occ[int(x)].mean(0)[None, :2]).round(1), n) for x, n in collections.Counter(hide[:, 2]).most_common(8)]
        # WALL: solid faces a walker meets (0.4..1.8 m over the ground) with nothing drawn within 0.6 m
        c = C.mean(1); cq = UV(c[:, :2]); nn = np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0]); nn /= np.linalg.norm(nn, axis=1)[:, None]; m = (cq[:, 0] > b[0]) & (cq[:, 0] < b[2]) & (cq[:, 1] > b[1]) & (cq[:, 1] < b[3]) & (abs(nn[:, 2]) < .5)
        wal = []
        for lam in ((1/3, 1/3), (.6, .2), (.2, .6), (.2, .2)):
            p = C[m] @ np.eye(3) if False else C[m][:, 0] * (1 - lam[0] - lam[1]) + C[m][:, 1] * lam[0] + C[m][:, 2] * lam[1]; j = ((UV(p[:, :2]) - [b[0], b[1]]) / .5).astype(int).clip(0, [gu.shape[1] - 1, gu.shape[0] - 1]); g = G[j[:, 1], j[:, 0]]; h = p[:, 2] - g; kk = (h > .3) & (h < 2.2); d1 = np.full(len(p), 9.)
            for sg in (1, -1):
              for up in (0, .25, -.25, .5, -.5): tt, _, _ = rt.cast(p - nn[m] * sg * .7 + [0, 0, up], nn[m] * sg, 1.4, 0); d1 = np.minimum(d1, np.where(np.isfinite(tt), 0, 9))
            wal.append(np.c_[p, CS[m]][kk & (d1 > 1)])
        wal = np.concatenate(wal); print(f'WALL solid, nothing drawn: {len(wal)} samples')
        for a in group(np.c_[UV(wal[:, :2]), wal[:, 2]], 4)[:14]: p = wal[a]; print('   %4d  u %.1f v %.1f z %.1f..%.1f  (%.1f %.1f)  %s' % (len(a), *UV(p[:, :2]).mean(0), p[:, 2].min(), p[:, 2].max(), *p[:, :2].mean(0), z.csrcs[int(p[0, 3])].replace('\t', ' ')))
        kind = re.compile(r'^(hei_)?(dt1_21|hw1_27)'); lf = [e for e in z.ents if e['z'] > -500 and e['id'] in ids and kind.match(e['map'])]; c = collections.Counter(e['archetype'] for e in lf if (lambda p: b[0] < p[0] < b[2] and b[1] < p[1] < b[3])(UV(np.array([[(e['minx'] + e['maxx']) / 2, (e['miny'] + e['maxy']) / 2]]))[0])); print('SITE live:', dict(c.most_common(60)))
def box(x, y, z, r):      # zonedump: size x y z, yaw in degrees
    sx, sy, sz = r[0] / 2, r[1] / 2, r[2] / 2; a = np.radians(r[3]); c, s = np.cos(a), np.sin(a); v = np.array([(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)], float) * [sx, sy, sz]; v = np.c_[x + v[:, 0] * c - v[:, 1] * s, y + v[:, 0] * s + v[:, 1] * c, z + v[:, 2]]
    f = [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)]; return np.array([v[[a, b, c]] for q in f for a, b, c in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))])
if __name__ == '__main__': main()
