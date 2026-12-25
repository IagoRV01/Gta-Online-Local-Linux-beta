"""site_outline.py: the exact pieces of ground our two city blocks have to fill -> plaza_site.json (Mile High Club, PlazaGround.cs), hawick_outline.json
(Hawick Gardens, HawickGround.cs).

What the streets round a block really draw is laid over the block's frame (u, v); what stays uncovered is ours. Per point of the outline (counter-clockwise,
half a metre apart at most): u, v, the height of the street right behind it, and the height of the lowest thing there (a road passing underneath).
Needs `zonedump` first (docs/README.md, "City blocks"), with rockstar/hw27 for Hawick.   usage: python scripts/site_outline.py mhc|hg [zone dir]"""
import sys, json, re, os, numpy as np, shapely, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(__file__)); import zone
from shapely.geometry import box, Point, Polygon
from shapely.ops import unary_union
site = sys.argv[1]; z = zone.load(sys.argv[2] if len(sys.argv) > 2 else {'mhc': 'debug/zone3/mhc', 'hg': 'debug/zone/hg'}[site])
names = {'mhc': r'dt1_rd1_r1_\d+$|islaneon_g21_ground\d$|dt1_21_station$', 'hg': r'hw1_rd_04_0\d$|dt1_rd1_r1_\d+(_s)?$|fwy_01_rd_01$|hw1_28_ground_ft$|fwy_01_split_013$|fwy_01_02_sd_slod1$'}[site]
ids = [i for i, e in z.by.items() if e['lodLevel'] in ('HD', 'ORPHANHD') and e['z'] > -500 and not e['map'].startswith('hei_') and re.match(names, e['archetype'])]
t = z.vis[np.isin(z.vsrc, ids)]
def cover(t, slope=.5):
    q = zone.uv(t, site); n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); k = (n[:, 2] / (np.linalg.norm(n, axis=1) + 1e-9) > slope) & (abs(q[..., 0]).min(1) < 120) & (abs(q[..., 1]).min(1) < 200) & (t[:, :, 2].min(1) > 12) & (t[:, :, 2].max(1) < (34 if site == 'mhc' else 50))
    return np.concatenate([q[k], t[k][:, :, 2:]], 2)
def union(tri): return unary_union(list(shapely.buffer(shapely.make_valid(shapely.polygons(np.round(tri[:, :, :2], 3))), .004)))
tri = cover(t)
if site == 'mhc': region = box(-28, -175, 100, 65).difference(union(tri)); lo, hi = 20500, 21500
else:
    # Rockstar's grass slope down to the freeway stays, and the painted wall west of it (HW27.cs keeps the same two materials); all else inside is the site's
    slope = []
    for nm, o, keep in (('hw1_27_ground', (71.5, -391.05, 31.7), (10,)), ('hw1_27_ground_noshadow', (48.54, -394.66, 37.67), (2, 4))):
        for g in ET.parse(f'rockstar/hw27/{nm}.ydr.xml').getroot().find('DrawableModelsHigh').iter('Item'):
            if g.find('ShaderIndex') is None or int(g.find('ShaderIndex').get('value')) not in keep: continue
            d = g.find('VertexBuffer/Data'); d = d if d is not None else g.find('VertexBuffer/Data1')
            slope.append((np.array([[float(v) for v in l.strip().split('   ')[0].split()] for l in d.text.strip().split('\n')]) + o)[np.array(g.find('IndexBuffer/Data').text.split(), int).reshape(-1, 3)])
    slope = cover(np.concatenate(slope), .3); street = union(tri); hole = box(-75, -100, 75, 90).difference(street)
    # over that slope the park goes on to v -76.35, and to the freeway ramp's kerb (Hawick.cs HG_RAMP), as Tower B needs it
    ramp = [(4, -82), (8, -79.5), (12, -77), (16, -74.3), (20, -71.5), (24, -68.6), (28, -66), (32, -63.7), (40, -60.2), (48, -57.3), (56, -54.4), (64, -51.1), (70, -48.9)]
    park = Polygon([(-75, -76.35), (4, -76.35), *[(u, max(v - .6, -76.35)) for u, v in ramp], (75, 90), (-75, 90)])
    region = hole.difference(union(slope)).union(hole.intersection(shapely.make_valid(park))); region = region.buffer(-.02).buffer(.02).union(hole.intersection(shapely.make_valid(park))); tri = np.concatenate([tri, slope]); lo, hi = 17000, 21000
region = max(getattr(region, 'geoms', [region]), key=lambda g: g.area); print(region.area, len(region.interiors), np.round(region.bounds, 1)); region = Polygon(region.exterior)
assert lo < region.area < hi
tree = shapely.STRtree(shapely.polygons(tri[:, :, :2]))
def layers(p):
    o = []
    for i in tree.query(Point(p), 'intersects'):
        a = tri[i]; M = np.c_[a[:, :2], np.ones(3)]
        if abs(np.linalg.det(M)) > 1e-9: o.append(float(np.linalg.solve(M, a[:, 2]) @ [p[0], p[1], 1]))
    return o
c = list(region.simplify(.005 if site == 'mhc' else .02).exterior.coords)[:-1]; out = []
if not Polygon(c).exterior.is_ccw: c.reverse()
for a, b in zip(c, c[1:] + c[:1]):          # counter-clockwise: the outside is on the right
    a, b = np.array(a), np.array(b); l = np.linalg.norm(b - a); m = max(1, int(np.ceil(l / .5)))
    if l < 1e-6: continue
    nn = np.array([(b - a)[1], -(b - a)[0]]) / l
    for j in range(m):
        p = a + (b - a) * j / m
        for s in (.03, .1, .3, .6):
            zs = layers(p + nn * s + (b - a) / l * .01)
            if zs: break
        if site == 'mhc' and p[0] < -27.99: zs = [22.02 if p[1] < -140.99 else min(max(max(zs or [28.29]), 28.2), 28.42)]      # the strip: its trench and stair cheeks are not ours to follow
        out.append([round(float(p[0]), 3), round(float(p[1]), 3), round(max(zs), 3), round(min(zs), 3)] if zs else [round(float(p[0]), 3), round(float(p[1]), 3), None, None])
bad = [i for i, o in enumerate(out) if o[2] is None]; good = [i for i in range(len(out)) if out[i][2] is not None]
for i in bad: k = min(good, key=lambda g: min((g - i) % len(out), (i - g) % len(out))); out[i][2:] = out[k][2:]
json.dump({'outline': out}, open({'mhc': 'plaza_site.json', 'hg': 'hawick_outline.json'}[site], 'w')); zz = np.array([o[2] for o in out]); zl = np.array([o[3] for o in out]); print(f'{region.area:.0f} m2, {len(out)} points, z {zz.min()}..{zz.max()}, {len(bad)} filled in, biggest step {np.abs(np.diff(zz)).max():.2f} m, something under it at {(zz - zl > .5).sum()} points')
if site == 'hg':
    from PIL import Image, ImageDraw
    S = 7; im = Image.open('debug/far/hg_street.png') if os.path.exists('debug/far/hg_street.png') else Image.new('RGB', (1400, 1400), 'white'); d = ImageDraw.Draw(im)
    for q in slope: d.polygon([((a + 100) * S, (100 - b) * S) for a, b, _ in q], outline=(150, 190, 90))
    d.line([((o[0] + 100) * S, (100 - o[1]) * S) for o in out + out[:1]], fill='red', width=2)
    for o in out[::20]: d.text(((o[0] + 100) * S, (100 - o[1]) * S), f'{o[2]:.1f}', fill='black')
    im.save('debug/far/hg_outline.png')
