# python pv.py <shots.json> [w h samples] [sheet=<name>] [cols=2] : headless previews on the 8 GB card (PCI 04:00.0) -> frames/, one
# Blender per scene (three at a time); sheet: all the shots in one contact sheet debug/<name>.jpg
import sys, json, os, subprocess, re, tempfile
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.abspath(__file__)); opt = dict(a.split('=') for a in sys.argv[1:] if '=' in a); a = [x for x in sys.argv[1:] if '=' not in x]
if a[0].startswith('auto:'):   # auto:<mlo>[,<mlo>] : every room from two opposite corners
    sj = json.load(open(R + '/out_prev/scene.json')); shots = []
    for mlo in a[0][5:].split(','):
        for r in sj['mlos'][mlo]['rooms'][1:]:
            (x0, y0, _), (x1, y1, _) = r[1], r[2]
            for k, (ex, ey, tx, ty) in enumerate(((x0 + (x1-x0)*.16+.3, y0 + (y1-y0)*.16+.3, x1, y1), (x1 - (x1-x0)*.16-.3, y1 - (y1-y0)*.16-.3, x0, y0), (x1 - 1, y0 + 1, x0, y1))[:int(opt.get('n', 2))]):
                shots.append({'name': f'{mlo[9:]}_{r[0][:-3]}{k}', 'mlo': mlo, 'eye': [ex, ey, 1.75], 'at': [tx, ty, 1.1], 'fov': 78})
else: shots = json.load(open(a[0]))
groups = {}
for s in shots: groups.setdefault((s.get('mlo'), s.get('night', False), s.get('group', s['name'] if 'mlo' not in s else ''), str(s.get('sets'))), []).append(s)
env = {**os.environ, 'CUDA_DEVICE_ORDER': 'PCI_BUS_ID', 'CUDA_VISIBLE_DEVICES': '0'}
def slot():   # at most three Blenders on the card, whoever starts them (several copies of the builder may work at once)
    import msvcrt, time
    while True:
        for i in range(3):
            h = open(os.path.join(tempfile.gettempdir(), f'isla_blender_{i}.lock'), 'a')
            try: msvcrt.locking(h.fileno(), msvcrt.LK_NBLCK, 1); return h
            except OSError: h.close()
        time.sleep(.3)
def run(g):
    with slot(): return render(g)
def render(g):
    f = tempfile.NamedTemporaryFile('w', suffix='.json', delete=False, dir=R + '/debug'); json.dump(g, f); f.close()
    p = subprocess.run([R + '/../../ludora/tools/blender/blender.exe', '-b', '--factory-startup', '-t', '4', '-P', R + '/tools_preview.py', '--', f.name] + a[1:], env=env, capture_output=True, text=True, errors='replace', timeout=170, creationflags=0x08000000)
    os.unlink(f.name); return '\n'.join(l[:900] for l in (p.stdout + p.stderr).splitlines() if re.match(r'(SHOT|MISSING|TOTAL|\w*Error|Traceback)|.*line \d+|.*EXCEPTION', l))
with ThreadPoolExecutor(3) as ex:
    for o in ex.map(run, groups.values()): print(o)
if 'sheet' in opt:
    from PIL import Image
    c = int(opt.get('cols', 2)); ims = [Image.open(f"{R}/frames/{s['name']}.jpg") for s in shots if os.path.exists(f"{R}/frames/{s['name']}.jpg")]
    w = 1920 // c; h = w * ims[0].height // ims[0].width; m = Image.new('RGB', (w * c, h * ((len(ims) + c - 1) // c)))
    for i, im in enumerate(ims): m.paste(im.resize((w, h)), (w * (i % c), h * (i // c)))
    m.save(f"{R}/debug/{opt['sheet']}.jpg", quality=88)
