# python scripts/villa_shots.py <out.json> [night] name:x,y,z>x,y,z[@fov] ... : shots given in the mansion's own frame (front door at 0,0; x right,
# y towards the sea, z from the ground floor) turned into pv.py's world coordinates. "garage/" before the name = the garage room's frame.
import sys, json, re
out = []; night = 'night' in sys.argv[2:]
for a in sys.argv[2:]:
    if a == 'night': continue
    n, e, t, f = re.match(r'([^:]+):([^>]+)>([^@]+)@?(.*)', a).groups(); g = n.startswith('garage/'); n = n.split('/')[-1]
    def w(s):
        x, y, z = map(float, s.split(','))
        return [650 + x, 1150 + y, -50 + z] if g else [-4038 + y, -1260 - x, 7.2 + z]
    out.append({'name': 'villa_' + n + ('_n' if night else ''), 'eye': w(e), 'at': w(t), 'fov': float(f or 75), 'r': 45, 'group': 'garage' if g else 'villa', 'night': night})
json.dump(out, open(sys.argv[1], 'w'))
