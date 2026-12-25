"""zone.py: reads what `zonedump` wrote (debug/zone/<name>) and answers questions about it.

  python scripts/zone.py <dir> live <u0,v0,u1,v1> <site>   what still stands on a piece of a block (site = mhc | hg: its own axes u, v)
  python scripts/zone.py <dir> occl <site>                 occluders reaching into the block
As a module: load(dir) -> Zone with ents (list of dicts), vis / coll (n,3,3 float32), vsrc / csrc (n), cmat (n), csrcs (names)."""
import sys, csv, numpy as np
SITE = {'mhc': (-158.5, -982.0, -18.0), 'hg': (73.1, -400.3, -19.5)}      # Build.MHC_X/Y/H, HG_X/Y/H
def uv(p, site):      # world (n, 2+) -> the block's own axes
    x, y, h = SITE[site]; r = np.radians(h); c, s = np.cos(r), np.sin(r); d = np.asarray(p, float); a, b = d[..., 0] - x, d[..., 1] - y; return np.stack([a * c + b * s, -a * s + b * c], -1)
def xy(q, site):
    x, y, h = SITE[site]; r = np.radians(h); c, s = np.cos(r), np.sin(r); q = np.asarray(q, float); return np.stack([x + q[..., 0] * c - q[..., 1] * s, y + q[..., 0] * s + q[..., 1] * c], -1)
class Zone: pass
def load(d):
    z = Zone(); f = lambda n: list(csv.DictReader(open(f'{d}/{n}', encoding='utf-8'), delimiter='\t', quoting=csv.QUOTE_NONE)); z.ents, z.lods = f('ents.tsv'), f('lods.tsv')
    for e in z.ents + z.lods:
        for k in ('id', 'index', 'parent', 'children', 'flags', 'mapFlags', 'mapContent', 'model'): e[k] = int(e[k])
        for k in ('x', 'y', 'z', 'yaw', 'lodDist', 'minx', 'miny', 'minz', 'maxx', 'maxy', 'maxz'): e[k] = float(e[k])
    z.by = {e['id']: e for e in z.ents + z.lods}; T = np.dtype([('t', '<f4', (3, 3)), ('s', '<i4'), ('m', '<i4')])
    a = np.fromfile(f'{d}/vis.bin', T); z.vis, z.vsrc = a['t'], a['s']; a = np.fromfile(f'{d}/coll.bin', T); z.coll, z.csrc, z.cmat = a['t'], a['s'], a['m']; z.csrcs = open(f'{d}/coll.src').read().split('\n')
    z.occl = [l.split('\t') for l in open(f'{d}/occl.tsv').read().split('\n') if l]; return z
if __name__ == '__main__':
    z = load(sys.argv[1])
    if sys.argv[2] == 'live':
        u0, v0, u1, v1 = map(float, sys.argv[3].split(',')); s = sys.argv[4]
        for l, n in ((z.ents, 'ent'), (z.lods, 'far')):
            for e in l:
                if e['z'] < -500: continue
                if n == 'ent':
                    q = uv([(e['minx'] + e['maxx']) / 2, (e['miny'] + e['maxy']) / 2], s)
                    if not (u0 <= q[0] <= u1 and v0 <= q[1] <= v1): continue
                    p = f'u {q[0]:.0f} v {q[1]:.0f}'
                else: p = ''
                print(n, e['archive'], e['map'], e['archetype'], p, f"z {e['minz']:.0f}..{e['maxz']:.0f}", 'lod', int(e['lodDist']), e['lodLevel'], 'tris', e['model'])
    if sys.argv[2] == 'occl':
        import collections; c = collections.Counter(); mn = {}
        for o in z.occl:
            if o[0] == 'box': P = np.array([[float(o[3]), float(o[4]), float(o[5])]]); k = ('box', *o[1:3], ' '.join(o[3:]))
            else: P = np.array(o[4:], float).reshape(3, 3); k = ('tri', *o[1:4])
            q = uv(P, sys.argv[3]); c[k] += 1; a = np.c_[q, P[:, 2:]]; m = mn.get(k, (a.min(0), a.max(0))); mn[k] = (np.minimum(m[0], a.min(0)), np.maximum(m[1], a.max(0)))
        for k, n in c.most_common(): print(n, *k, 'u,v,z', mn[k][0].round(0).tolist(), mn[k][1].round(0).tolist())
