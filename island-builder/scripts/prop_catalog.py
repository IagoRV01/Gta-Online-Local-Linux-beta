# python scripts/prop_catalog.py <sheet> <prop>... : what the game's props look like and which way they face. Each is seen from its own -y side
# (camera a little to the right and above) with its box size, in debug/<sheet>.jpg. Needs out_prev (sh b.sh preview).
import sys, json, os, subprocess
from PIL import Image, ImageDraw
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sheet, names = sys.argv[1], sys.argv[2:]
bb = {}
for p in ('pd_extra', 'pd_props'):
    for k, v in json.load(open(f'{R}/{p}/meshes.json'))['models'].items():
        if v['mn']: bb[k] = (v['mn'], v['mx'])
names = [n for n in names if n in bb or print('unknown', n)]
sp = f'{R}/out_prev/scene.json'; sj = json.load(open(sp)); ents, shots = [], []
for i, n in enumerate(names):
    a, b = bb[n]; ox = i * 60; c = [(a[k] + b[k]) / 2 for k in range(3)]; r = max(b[0] - a[0], b[1] - a[1], (b[2] - a[2]) * 1.2, .3)
    ents.append([n, ox, 0, 0, 0, 1, None]); shots.append({'name': 'cat_' + n, 'mlo': 'cat_' + sheet, 'eye': [ox + c[0] + r * .55, c[1] - r * 1.35, c[2] + r * .75], 'at': [ox + c[0], c[1], c[2]], 'fov': 48})
sj['mlos']['cat_' + sheet] = {'rooms': [], 'ents': ents, 'portals': []}; json.dump(sj, open(sp, 'w'))
json.dump(shots, open(f'{R}/debug/cat_{sheet}.json', 'w'))
print(subprocess.run([sys.executable, R + '/pv.py', f'{R}/debug/cat_{sheet}.json', '300', '220', '12'], capture_output=True, text=True).stdout[-400:])
W, H, C = 300, 220, 6; m = Image.new('RGB', (W * C, (H + 24) * ((len(names) + C - 1) // C)), 'white'); d = ImageDraw.Draw(m)
for i, n in enumerate(names):
    x, y = W * (i % C), (H + 24) * (i // C); f = f'{R}/frames/cat_{n}.jpg'
    if os.path.exists(f): m.paste(Image.open(f), (x, y)); os.remove(f)
    a, b = bb[n]; d.text((x + 2, y + H), n[:48], fill='black'); d.text((x + 2, y + H + 11), '%.2f x %.2f x %.2f  z %.2f' % (b[0] - a[0], b[1] - a[1], b[2] - a[2], a[2]), fill='blue')
m.save(f'{R}/debug/{sheet}.jpg', quality=85)
