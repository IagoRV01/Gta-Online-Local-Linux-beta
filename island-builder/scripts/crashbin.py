# crashbin.py <GoriCrash.bin> [names.txt]: what the game was drawing when it stopped (written by Gori Online's crash recorder, CrashTrace.inc).
# Prints every text the recorded pointers lead to, nearest to the top of the stack first, and every hash of a known shader or model.
import bisect, glob, os, re, struct, sys
b = open(sys.argv[1], 'rb').read(); H = struct.unpack_from('<20Q', b, 0); exe, d3d = H[0], H[1]; R = 'rip rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15'.split(); reg = dict(zip(R, H[2:19]))
print('d3d11+0x%X' % (reg['rip'] - d3d), ' '.join(f'{k}={v:X}' for k, v in reg.items()))
M = []; o = 160
while o + 16 <= len(b): a, n = struct.unpack_from('<QQ', b, o); M.append((a, n, o + 16)); o += 16 + n
S = sorted(M); K = [m[0] for m in S]; print(len(M), 'blocks', len(b) >> 20, 'MB')
def at(a, n):
    i = bisect.bisect_right(K, a)
    for j in range(i - 1, max(-1, i - 40), -1):
        s, l, q = S[j]
        if s <= a and a + n <= s + l: return b[q + a - s:q + a - s + n]
def q8(a): r = at(a, 8); return struct.unpack('<Q', r)[0] if r else None
def text(a):
    for n in (96, 64, 32, 16):
        r = at(a, n)
        if r: break
    else: return None
    m = re.match(rb'[ -~]{4,}', r); return m[0].decode() if m and (len(m[0]) == len(r) or r[len(m[0])] == 0) else None
def jh(s):
    h = 0
    for c in s.lower().encode(): h = (h + c) & 0xffffffff; h = (h + (h << 10)) & 0xffffffff; h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff; h ^= h >> 11; return (h + (h << 15)) & 0xffffffff
names = {}
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for f in glob.glob(here + '/*.cs') + glob.glob(here + '/../../gta-local-online/tools/godeye-map/ShaderNames.cs') + sys.argv[2:]:
    for m in re.findall(r'[A-Za-z0-9_]{4,}', open(f, encoding='utf8', errors='ignore').read()): names[jh(m)] = m
seen = set(); sp = reg['rsp']; n = 0
for off in range(0, 0x2000, 8):
    p = q8(sp + off)
    if p is None or p in seen or p < 0x10000: continue
    seen.add(p); out = []
    t = text(p)
    if t: out.append(repr(t))
    for i in range(0, 0x200, 8):
        v = q8(p + i)
        if not v: continue
        t = text(v) if v > 0x10000 else None
        if t: out.append(f'+{i:X}:{t!r}')
        for k, w in ((0, v & 0xffffffff), (4, v >> 32)):
            if w in names: out.append(f'+{i + k:X}#{names[w]}')
        for i2 in range(0, 0x140, 8):
            v2 = q8(v + i2) if v > 0x10000 else None
            if v2 and v2 > 0x10000:
                t = text(v2)
                if t: out.append(f'+{i:X}>+{i2:X}:{t!r}')
            if v2:
                for k, w in ((0, v2 & 0xffffffff), (4, v2 >> 32)):
                    if w in names: out.append(f'+{i:X}>+{i2 + k:X}#{names[w]}')
    if out and not (exe <= p < exe + 0x5000000 and len(out) > 60): print(f'rsp+{off:X} {p:X}', ' '.join(out[:24])[:900]); n += 1
    if n > 60: break
