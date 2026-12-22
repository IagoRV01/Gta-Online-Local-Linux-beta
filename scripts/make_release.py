# make_release.py <old version> <new version> <dir with the old zips> : builds target/GTALocalOnline-{Client,Server}-v<new>.zip from the old zips' text files and the new binaries
# (build/*.exe + LocalOnline.asi, the public tree's GoriOnline.asi) and prints their SHA-256.
import hashlib, os, sys, zipfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); PUB = os.path.join(os.path.dirname(R), 'gta-local-online-public')
old, new, src = sys.argv[1:4]
for kind in ('Client', 'Server'):
    out = f'{R}/target/GTALocalOnline-{kind}-v{new}.zip'
    with zipfile.ZipFile(f'{src}/GTALocalOnline-{kind}-v{old}.zip') as z, zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as o:
        for n in z.namelist():
            b = os.path.basename(n)
            if not b: continue
            if b.endswith(('.asi', '.exe')): data = open(f'{PUB}/build/{b}', 'rb').read()   # the published source's own build
            else:
                data = z.read(n)
                if b == 'LEEME.txt': data = data.replace(old.encode(), new.encode()).replace(b': los clientes deben ser v', b'; usa los clientes v')
            o.writestr(n, data)
    print(hashlib.sha256(open(out, 'rb').read()).hexdigest(), os.path.basename(out), os.path.getsize(out))
