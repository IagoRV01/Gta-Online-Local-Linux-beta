# Audit of our apartment interiors (out_apt/apts_audit.json, written by Apartments.cs WriteAptAudit): every entity as its
# real bounding box (study/arch_dims.tsv), rotated and placed, checked against
#  - the walls (collision boxes that stand floor to ceiling): pieces pushed into a wall;
#  - counters and built pieces (collision boxes and visual blocks): pieces sunk into them;
#  - the doorways (portals between rooms): anything standing in a door;
#  - each other: furniture inside furniture (not counting rugs, things standing on others, chairs under their table);
#  - its room: pieces whose centre is outside the room they are attached to.
# usage: python tools_apt_audit.py [mlo-name-prefix]
import json, math, sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
d = json.load(open(os.path.join(HERE, 'out_apt', 'apts_audit.json')))
dims = {}
for l in open(os.path.join(HERE, 'study', 'arch_dims.tsv'), encoding='utf-8'):
    p = l.rstrip('\n').split('\t')
    if len(p) >= 7:
        try: dims[p[0]] = tuple(map(float, p[1:7]))
        except ValueError: pass
only = sys.argv[1] if len(sys.argv) > 1 else ''

def obb(name, x, y, z, yaw):
    mn = dims.get(name)
    if mn is None: return None
    x0, y0, z0, x1, y1, z1 = mn
    r = math.radians(yaw); c, s = math.cos(r), math.sin(r)
    pts = [(x + px * c - py * s, y + px * s + py * c) for px, py in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    return pts, z + z0, z + z1

def box_poly(b):
    return [(b[0], b[1]), (b[3], b[1]), (b[3], b[4]), (b[0], b[4])]

def sat_depth(a, b):
    # penetration depth of two convex polygons (0 if apart)
    best = 1e9
    for poly in (a, b):
        n = len(poly)
        for i in range(n):
            x1, y1 = poly[i]; x2, y2 = poly[(i + 1) % n]
            ax, ay = y2 - y1, x1 - x2
            l = math.hypot(ax, ay)
            if l < 1e-9: continue
            ax, ay = ax / l, ay / l
            pa = [px * ax + py * ay for px, py in a]; pb = [px * ax + py * ay for px, py in b]
            o = min(max(pa), max(pb)) - max(min(pa), min(pb))
            if o <= 0: return 0.0
            best = min(best, o)
    return best

def area(poly):
    return abs(sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))) / 2

WALLMOUNT = ('artwall', 'mirror', 'tv_flat', 'monitor', 'wall_light', 'lit_light', 'coathook', 'cabinet07', 'cabinet11')   # hang on or against a wall
FLAT = ('rug', 'decal')
designs_seen = set()
total = 0
for name, m in d['mlos'].items():
    if only and not name.startswith(only): continue
    design = name.rsplit('_', 1)[0]
    if design in designs_seen and not only: continue   # every style of a design has the same layout
    designs_seen.add(design)
    rooms = m['rooms']; issues = []
    H = max(r[6] for r in rooms[1:]) - 0.3
    walls = [b for b in m['boxes'] if b[2] <= 0.05 and b[5] >= H - 0.5 and not (b[5] - b[2] < 0.5)]
    solids = [b for b in m['boxes'] if b not in walls and b[5] > 0.02 and b[2] < H - 0.5 and not (b[2] < -0.2 and b[5] <= 0.02)]
    blocks = [b for b in m.get('blocks', []) if b[5] - b[2] > 0.02]
    ents = []
    for e in m['ents']:
        arch, x, y, z, yaw, room = e
        if arch.startswith(name) or arch == 'limbo': continue   # the shells
        o = obb(arch, x, y, z, yaw)
        if o is None: issues.append(f'  ? no dims for {arch}'); continue
        ents.append((arch, x, y, z, yaw, room, o))
    # doorways: portals between two rooms, as a corridor 0.8 m each side of the opening
    doors = []
    for p in m['portals']:
        fr, to = p[0], p[1]; cs = p[2:]
        if fr <= 0 or to <= 0: continue
        pts = [(cs[i], cs[i + 1], cs[i + 2]) for i in range(0, len(cs), 3)]
        xs = [q[0] for q in pts]; ys = [q[1] for q in pts]
        if max(xs) - min(xs) < 0.05: doors.append([(min(xs) - 0.8, min(ys)), (max(xs) + 0.8, min(ys)), (max(xs) + 0.8, max(ys)), (min(xs) - 0.8, max(ys))])
        else: doors.append([(min(xs), min(ys) - 0.8), (max(xs), min(ys) - 0.8), (max(xs), max(ys) + 0.8), (min(xs), max(ys) + 0.8)])
    for arch, x, y, z, yaw, room, (poly, z0, z1) in ents:
        tag = f'{arch} @({x:.2f},{y:.2f},{z:.2f}) yaw {yaw:.0f} [{rooms[room][0] if room < len(rooms) else room}]'
        wallmount = any(k in arch for k in WALLMOUNT)
        flat = any(k in arch for k in FLAT)
        for b in walls:
            if z1 <= b[2] + 0.02 or z0 >= b[5] - 0.02: continue
            dpt = sat_depth(poly, box_poly(b))
            if dpt > (0.08 if wallmount else 0.03): issues.append(f'  WALL  {tag} into a wall by {dpt:.2f} m')
        for b in solids + blocks:
            if z1 <= b[2] + 0.03 or z0 >= b[5] - 0.03 or flat: continue
            if b in blocks and b[5] - b[2] > H - 0.6 and b[2] < 0.1: pass
            dpt = sat_depth(poly, box_poly(b))
            if dpt > (0.08 if wallmount else 0.05): issues.append(f'  SOLID {tag} into a built block ({b[0]:.1f},{b[1]:.1f})-({b[3]:.1f},{b[4]:.1f}) z {b[2]:.2f}-{b[5]:.2f} by {dpt:.2f} m')
        if z0 < 1.9 and not flat and not wallmount:
            for dp in doors:
                dpt = sat_depth(poly, dp)
                if dpt > 0.05: issues.append(f'  DOOR  {tag} in a doorway by {dpt:.2f} m')
        if room < len(rooms):
            r = rooms[room]
            if not (r[1] - 0.01 <= x <= r[4] + 0.01 and r[2] - 0.01 <= y <= r[5] + 0.01): issues.append(f'  ROOM  {tag} stands outside its room {r[0]}')
    # built blocks in doorways (the feature walls of before)
    for b in blocks + solids:
        if b[2] > 1.9 or b[5] - b[2] < 0.3: continue
        for dp in doors:
            dpt = sat_depth(box_poly(b), dp)
            if dpt > 0.05: issues.append(f'  DOOR  block ({b[0]:.1f},{b[1]:.1f})-({b[3]:.1f},{b[4]:.1f}) z {b[2]:.2f}-{b[5]:.2f} in a doorway by {dpt:.2f} m')
    # furniture inside furniture
    for i in range(len(ents)):
        for j in range(i + 1, len(ents)):
            a, b = ents[i], ents[j]
            if any(k in a[0] for k in FLAT) or any(k in b[0] for k in FLAT): continue
            (pa, za0, za1), (pb, zb0, zb1) = a[6], b[6]
            if za1 <= zb0 + 0.03 or zb1 <= za0 + 0.03: continue   # one on top of the other
            names = a[0] + ' ' + b[0]
            if ('chair' in names or 'stool' in names) and ('table' in names or 'desk' in names or 'island' in names): continue
            if 'lamp' in names and ('table' in names or 'tab_' in names): continue
            dpt = sat_depth(pa, pb)
            if dpt > 0.06: issues.append(f'  CLASH {a[0]} @({a[1]:.2f},{a[2]:.2f}) and {b[0]} @({b[1]:.2f},{b[2]:.2f}) overlap by {dpt:.2f} m')
    print(f'== {design} ({name}): {len(ents)} pieces, {len(issues)} issues')
    for s in issues: print(s)
    total += len(issues)
print('total', total)
