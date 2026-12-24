# Removes the Mile High Club construction-site collision (frame, cranes, scaffolds) from the dt1_21 ybn XMLs,
# keeping the ground, so the finished tower (MHC.cs) has a clean inside.  usage: tools_strip_mhc_ybn.py in.xml out.xml
import math, sys, collections
import xml.etree.ElementTree as ET

MHC_X, MHC_Y, MHC_H = -158.5, -982.0, -18.0
c, s = math.cos(math.radians(MHC_H)), math.sin(math.radians(MHC_H))

def uv(x, y):
    dx, dy = x - MHC_X, y - MHC_Y
    return dx * c + dy * s, -dx * s + dy * c

def in_podium(x, y):
    u, v = uv(x, y)
    return -28.5 <= u <= 85 and -48 <= v <= 48
def near(x, y):
    u, v = uv(x, y)
    return -31 <= u <= 88 and -60 <= v <= 54
def inside(pts, z, zmin):
    # every corner inside the podium/tower (our own collision there): big street triangles that reach under it stay
    if all(in_podium(x, y) for x, y, _ in pts): return z > 29.5
    return all(near(x, y) for x, y, _ in pts) and zmin > 40       # around it only what is high up (cranes)

src, dst = sys.argv[1], sys.argv[2]
tree = ET.parse(src)
removed, kept = collections.Counter(), 0
for item in tree.getroot().iter('Item'):
    if not item.get('type', '').startswith('Geometry'): continue
    gc = item.find('GeometryCenter'); cx, cy, cz = (float(gc.get(k)) for k in 'xyz')
    verts = [tuple(float(t) for t in l.split(',')) for l in item.find('Vertices').text.strip().splitlines()]
    polys = item.find('Polygons')
    for p in list(polys):
        idx = [int(p.get(k)) for k in ('v1', 'v2', 'v3', 'v4', 'v') if p.get(k) is not None]
        px = sum(verts[i][0] for i in idx) / len(idx) + cx
        py = sum(verts[i][1] for i in idx) / len(idx) + cy
        pz = sum(verts[i][2] for i in idx) / len(idx) + cz
        zmin = min(verts[i][2] for i in idx) + cz
        pts = [(verts[i][0] + cx, verts[i][1] + cy, verts[i][2] + cz) for i in idx]
        if inside(pts, pz, zmin):
            polys.remove(p); removed[int(pz // 25) * 25] += 1
        else: kept += 1
# a child left with no polygons (an empty BVH) crashes the game when it streams in: drop it
dropped = 0
for children in tree.getroot().iter('Children'):
    for item in list(children):
        if item.get('type', '').startswith('Geometry') and len(item.find('Polygons')) == 0:
            children.remove(item); dropped += 1
print('dropped', dropped, 'empty children')
tree.write(dst, encoding='UTF-8', xml_declaration=True)
print(src, 'kept', kept, 'removed', sum(removed.values()), dict(sorted(removed.items())))
