# rpf_tree.py <pack.rpf>... : the nested archives of a pack with their offsets, sizes, header sizes and alignment (unencrypted "OPEN" packs)
import struct, sys
def walk(f, base, name, size, depth=0):
    f.seek(base); h = f.read(16); mg, n, nl, enc = struct.unpack('<4sIII', h); toc = f.read(16 * n); names = f.read(nl); sub = []; end = 0; kinds = {}; hdr = 16 + 16 * n + nl; lo = 1 << 60; bad = 0
    if enc not in (0, 0x4E45504F): print('  ' * depth, name, 'encrypted', hex(enc), size); return
    spans = []
    for i in range(n):
        a, b = struct.unpack('<QQ', toc[16 * i:16 * i + 16])
        if (a >> 32) & 0xFFFFFFFF == 0x7FFFFF00: continue
        no = a & 0xFFFF; fs = (a >> 16) & 0xFFFFFF; off = (a >> 40) & 0x7FFFFF; res = a >> 63; nm = names[no:names.index(b'\0', no)].decode('latin1'); us = b & 0xFFFFFFFF; ln = fs or us
        if res and fs == 0xFFFFFF: f.seek(base + off * 512); q = f.read(16); ln = q[7] << 0 | q[14] << 8 | q[5] << 16 | q[2] << 24
        spans.append((off * 512, ln, nm)); kinds[nm.rsplit('.', 1)[-1]] = kinds.get(nm.rsplit('.', 1)[-1], 0) + 1
        if nm.endswith('.rpf'): sub.append((off * 512, us, nm))
    spans.sort(); ov = sum(1 for x, y in zip(spans, spans[1:]) if x[0] + x[1] > y[0]); end = max(o + l for o, l, _ in spans) if spans else 0
    print('  ' * depth + f'{name}: at {base} size {size} (toc end {hdr}, first data {spans[0][0] if spans else 0}, data end {end}{" BEYOND SIZE" if end > size else ""}) entries {n} names {nl} enc {enc:x} overlaps {ov} align {base % 2048} {kinds}')
    for o, s, nm in sorted(sub): walk(f, base + o, nm, s, depth + 1)
import os
for p in sys.argv[1:]:
    with open(p, 'rb') as f: walk(f, 0, os.path.basename(p), os.path.getsize(p))
