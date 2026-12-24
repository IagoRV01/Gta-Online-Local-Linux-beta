# Height + material grid of the Mile High Club block (dt1_21) from Rockstar's original collision XML, in the tower frame
# (u, v), 1 m cells: the ground the plaza is built on. usage: tools_plaza_grid.py hei_dt1_21_0.ybn.xml out.json [preview.png]
import json, math, sys
import xml.etree.ElementTree as ET

MHC_X, MHC_Y, MHC_H = -158.5, -982.0, -18.0
c, s = math.cos(math.radians(MHC_H)), math.sin(math.radians(MHC_H))
def uv(x, y): dx, dy = x - MHC_X, y - MHC_Y; return dx * c + dy * s, -dx * s + dy * c
U0, U1, V0, V1, ZMAX = -45, 100, -175, 62, 34.0

tris = []   # (u,v,z) x3, material type
for item in ET.parse(sys.argv[1]).getroot().iter('Item'):
    if not item.get('type', '').startswith('Geometry'): continue
    gc = item.find('GeometryCenter'); cx, cy, cz = (float(gc.get(k)) for k in 'xyz')
    mats = [int(m.find('Type').get('value')) for m in item.find('Materials')]
    V = [tuple(float(t) for t in l.split(',')) for l in item.find('Vertices').text.strip().splitlines()]
    for p in item.find('Polygons'):
        if p.tag != 'Triangle': continue
        pts = []
        for k in ('v1', 'v2', 'v3'):
            x, y, z = V[int(p.get(k))]; u, v = uv(x + cx, y + cy); pts.append((u, v, z + cz))
        if min(q[2] for q in pts) > ZMAX: continue
        tris.append((pts, mats[int(p.get('m'))]))

W, H = U1 - U0, V1 - V0
zg = [[None] * W for _ in range(H)]; mg = [[-1] * W for _ in range(H)]
for pts, mat in tris:
    (u1, v1, z1), (u2, v2, z2), (u3, v3, z3) = pts
    d = (v2 - v3) * (u1 - u3) + (u3 - u2) * (v1 - v3)
    if abs(d) < 1e-9: continue
    nz = abs((u2 - u1) * (v3 - v1) - (v2 - v1) * (u3 - u1))   # skip walls (vertical polygons)
    if nz < 1e-6: continue
    for j in range(max(0, int(min(v1, v2, v3) - V0)), min(H, int(max(v1, v2, v3) - V0) + 1)):
        for i in range(max(0, int(min(u1, u2, u3) - U0)), min(W, int(max(u1, u2, u3) - U0) + 1)):
            u, v = U0 + i + 0.5, V0 + j + 0.5
            a = ((v2 - v3) * (u - u3) + (u3 - u2) * (v - v3)) / d; b = ((v3 - v1) * (u - u3) + (u1 - u3) * (v - v3)) / d
            if a < -1e-4 or b < -1e-4 or a + b > 1 + 1e-4: continue
            z = a * z1 + b * z2 + (1 - a - b) * z3
            if z > ZMAX: continue
            if zg[j][i] is None or z > zg[j][i]: zg[j][i] = round(z, 3); mg[j][i] = mat
# the ground triangles themselves (upward, inside the area): the plaza's outline follows them exactly
gt = []
for pts, mat in tris:
    (u1, v1, z1), (u2, v2, z2), (u3, v3, z3) = pts
    cz = (u2 - u1) * (v3 - v1) - (v2 - v1) * (u3 - u1)
    if abs(cz) < 1e-6 or max(z1, z2, z3) - min(z1, z2, z3) > 2.5: continue          # walls, steep bits
    if max(u1, u2, u3) < U0 or min(u1, u2, u3) > U1 or max(v1, v2, v3) < V0 or min(v1, v2, v3) > V1: continue
    gt.append([round(x, 3) for q in pts for x in q])
json.dump({'u0': U0, 'v0': V0, 'w': W, 'h': H, 'z': zg, 'mat': mg, 'tris': gt}, open(sys.argv[2], 'w'))
print('ground triangles', len(gt))
from collections import Counter
print(Counter(m for row in mg for m in row).most_common(20))
if len(sys.argv) > 3:
    from PIL import Image
    im = Image.new('RGB', (W, H)); px = im.load()
    pal = {}
    for j in range(H):
        for i in range(W):
            m = mg[j][i]
            if m < 0: px[i, H - 1 - j] = (0, 0, 0); continue
            if m not in pal: pal[m] = ((m * 97) % 200 + 55, (m * 57) % 200 + 55, (m * 37) % 200 + 55)
            z = zg[j][i]; k = max(0.4, min(1.2, (z - 18) / 12))
            px[i, H - 1 - j] = tuple(int(min(255, ch * k)) for ch in pal[m])
    im.resize((W * 3, H * 3), Image.NEAREST).save(sys.argv[3])
    print('palette', pal)
