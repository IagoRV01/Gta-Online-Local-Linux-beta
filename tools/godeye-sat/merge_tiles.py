# merge_tiles.py <map3d dir> <part dir> <x0,y0,x1,y1 tiles> <bx0,by0,bx1,by1 metres> [backup dir]
# Puts a partial export (GodEyeMap map3d tiles=... and map3dhd box=..., scripts/export_map3d_bc250.sh) into a whole map: every tile and
# HD cell of that area is replaced (the ones the new export no longer has go), the rest stays. Replaced files go to the backup dir.
import json, os, shutil, sys, time
dst, part, T, B = sys.argv[1], sys.argv[2], [int(v) for v in sys.argv[3].split(',')], [int(v) for v in sys.argv[4].split(',')]
bak = sys.argv[5] if len(sys.argv) > 5 else dst.rstrip('/\\') + '.replaced'; stamp = time.strftime('%Y%m%d%H%M%S', time.gmtime())
load = lambda p: json.load(open(p, encoding='utf8'))
def save(p, j):
    open(p + '.tmp', 'w', encoding='utf8').write(json.dumps(j, separators=(',', ':'))); os.replace(p + '.tmp', p)
def keep(rel):   # to the backup, once
    s, b = f'{dst}/{rel}', f'{bak}/{rel}'
    if os.path.exists(s):
        os.makedirs(os.path.dirname(b), exist_ok=True)
        if os.path.exists(b): os.remove(s)
        else: shutil.move(s, b)
def swap(inside, key, pattern, sub):
    old, new = load(f'{dst}/{sub}index.json'), load(f'{part}/{sub}index.json')
    fresh = [t for t in new[key] if inside(t['x'], t['y'])]
    if not fresh: sys.exit(f'nothing of {sub or "map3d"} in that area')
    if not os.path.exists(f'{bak}/{sub}index.json'): os.makedirs(f'{bak}/{sub}', exist_ok=True); shutil.copy(f'{dst}/{sub}index.json', f'{bak}/{sub}index.json')
    names = os.listdir(f'{dst}/{sub}'); gone = [t for t in old[key] if inside(t['x'], t['y'])]
    for t in gone:
        for f in names:
            if f.startswith(pattern.format(**t)): keep(sub + f)
    pn = os.listdir(f'{part}/{sub}')
    for t in fresh:
        for f in pn:
            if f.startswith(pattern.format(**t)): shutil.copy(f'{part}/{sub}{f}', f'{dst}/{sub}{f}')
    old[key] = sorted([t for t in old[key] if not inside(t['x'], t['y'])] + fresh, key=lambda t: (t['x'], t['y']) if not sub else (t['y'], t['x'])); old['built'] = stamp
    if 'box' in old: old['box'] = [min(old['box'][0], B[0]), min(old['box'][1], B[1]), max(old['box'][2], B[2]), max(old['box'][3], B[3])]
    print(f'{sub or "map3d"}: {len(gone)} out, {len(fresh)} in, {len(old[key])} in all'); return old
hd = swap(lambda x, y: B[0] <= x * 256 < B[2] and B[1] <= y * 256 < B[3], 'cells', 'c_{x}_{y}.', 'hd/')
n = 0
for f in os.listdir(f'{part}/hd/tex'):
    if os.path.exists(f'{dst}/hd/tex/{f}'):
        if open(f'{dst}/hd/tex/{f}', 'rb').read() == open(f'{part}/hd/tex/{f}', 'rb').read(): continue
        keep('hd/tex/' + f)
    shutil.copy(f'{part}/hd/tex/{f}', f'{dst}/hd/tex/{f}'); n += 1
print(n, 'textures new or changed'); save(f'{dst}/hd/index.json', hd)
save(f'{dst}/index.json', swap(lambda x, y: T[0] <= x <= T[2] and T[1] <= y <= T[3], 'tiles', 't_{x}_{y}.', ''))
