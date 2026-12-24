# python sheet.py <mlo>[,<mlo>] [n=2] : headless pictures of every room of those interiors, one contact sheet each -> debug/<mlo>.jpg
import json, os, subprocess, sys
from PIL import Image
R = os.path.dirname(os.path.abspath(__file__)); mlos = sys.argv[1].split(','); n = int(sys.argv[2][2:]) if len(sys.argv) > 2 else 2
out = subprocess.run([sys.executable, R + '/pv.py', 'auto:' + ','.join('islaneon_' + x for x in mlos), '640', '360', '10', f'n={n}'], capture_output=True, text=True).stdout
print('\n'.join(l for l in out.splitlines() if not l.startswith('SHOT')))
scene = json.load(open(R + '/out_prev/scene.json'))
for x in mlos:
    shots = [f"{R}/frames/{x}_{r[0][:-3]}{k}.jpg" for r in scene['mlos']['islaneon_' + x]['rooms'][1:] for k in range(n)]
    sheet = Image.new('RGB', (1920, 270 * ((len(shots) + 3) // 4)))
    for i, f in enumerate(shots): sheet.paste(Image.open(f).resize((480, 270)), (480 * (i % 4), 270 * (i // 4)))
    sheet.save(f'{R}/debug/{x}.jpg', quality=88)
