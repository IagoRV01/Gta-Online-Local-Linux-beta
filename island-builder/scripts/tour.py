# tour.py <shots.json>[,...] <out.txt> [first wait] [next wait]: preview shot lists (eye/at/fov/night) -> a list for bc250_tour.sh
import json, math, sys
out = []; last = None
for f in sys.argv[1].split(','):
    for s in json.load(open(f)):
        if 'mlo' in s: continue
        (x, y, z), a = s['eye'], s['at']; dx, dy, dz = a[0] - x, a[1] - y, a[2] - z; far = last is None or math.dist(last, (x, y)) > 250; last = (x, y)
        out.append(f"{s['name']} {x:.2f} {y:.2f} {z:.2f} {math.degrees(math.atan2(dz, math.hypot(dx, dy))):.1f} {math.degrees(math.atan2(-dx, dy)) % 360:.1f} {s.get('fov', 60)} {23 if s.get('night') else 14} {(sys.argv[3] if len(sys.argv) > 3 else 9) if far else (sys.argv[4] if len(sys.argv) > 4 else 4)}")
open(sys.argv[2], 'w', newline='\n').write('\n'.join(out) + '\n'); print(len(out), 'shots')
