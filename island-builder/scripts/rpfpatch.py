"""rpfpatch.py: an edited game archive to the BC-250 as only the blocks that changed (the archives are gigabytes, siteclean touches a few MB).
  make <old tree> <new tree> <out.pat>     here: every .rpf under <new tree> that also is in <old tree>; prints what changed
  apply <game folder> <in.pat> <tag>       there: keeps <file>.bak-<tag> (a reflink: no space), patches, checks the sha256; a file that is not the expected old one is left alone"""
import sys, os, hashlib, pickle, shutil, subprocess, concurrent.futures as cf
B = 1 << 16
def sha(p):
    h = hashlib.sha256(); f = open(p, 'rb', 0); b = bytearray(1 << 22); v = memoryview(b)
    while n := f.readinto(b): h.update(v[:n])
    return h.hexdigest()
def diff(a):
    rel, o, n = a; out = []; fo, fn = open(o, 'rb'), open(n, 'rb'); k = 0
    while True:
        x, y = fo.read(B << 6), fn.read(B << 6)
        if not y: break
        if x != y: out += [(k + i, y[i:i + B]) for i in range(0, len(y), B) if x[i:i + B] != y[i:i + B]]
        k += len(y)
    return rel, os.path.getsize(n), sha(o), sha(n), out
if sys.argv[1] == 'make':
    old, new, res = sys.argv[2:5]; l = [(os.path.relpath(os.path.join(d, f), new).replace('\\', '/'), os.path.join(d, f)) for d, _, fs in os.walk(new) for f in fs if f.endswith('.rpf')]
    with cf.ThreadPoolExecutor(4) as ex: r = [x for x in ex.map(diff, [(rel, os.path.join(old, rel), p) for rel, p in l]) if x[4]]
    pickle.dump(r, open(res, 'wb')); [print(x[0], len(x[4]), 'blocks') for x in r]; print(os.path.getsize(res) >> 20, 'MB')
else:
    game, src, tag = sys.argv[2:5]; r = pickle.load(open(src, 'rb'))
    def one(x):
        rel, size, so, sn, blocks = x; p = os.path.join(game, rel); s = sha(p)
        if s == sn: return f'{rel}: done already'
        bak = f'{p}.bak-{tag}'; tmp = p + '.new'; src = p
        if s != so:      # patched before in this round: start again from the original kept then
            if not os.path.exists(bak) or sha(bak) != so: return f'{rel}: NOT the expected file, left alone'
            src = bak
        subprocess.run(['cp', '--reflink=auto', '-p', src, tmp], check=True)
        with open(tmp, 'r+b') as f:
            for k, b in blocks: f.seek(k); f.write(b)
            f.truncate(size); f.flush(); os.fsync(f.fileno())
        if sha(tmp) != sn: os.remove(tmp); return f'{rel}: WRONG after the patch, left alone'
        if not os.path.exists(bak): os.rename(p, bak)
        os.replace(tmp, p); return f'{rel}: patched, {len(blocks)} blocks, {os.path.basename(bak)} kept'
    for x in r: print(one(x), flush=True)
