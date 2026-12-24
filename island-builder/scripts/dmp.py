# dmp.py <file.dmp>: exception, registers, module and stack return addresses inside GTA5.exe of a minidump
import struct, sys
b = open(sys.argv[1], 'rb').read(); u4 = lambda o: struct.unpack_from('<I', b, o)[0]; u8 = lambda o: struct.unpack_from('<Q', b, o)[0]
n, d = u4(8), u4(12); st = {}
for i in range(n): t, s, r = struct.unpack_from('<III', b, d + i * 12); st[t] = (s, r)
mods = []
if 4 in st:
    r = st[4][1]
    for i in range(u4(r)):
        o = r + 4 + i * 108; base, size, nm = u8(o), u4(o + 8), u4(o + 20); mods.append((base, size, b[nm + 4:nm + 4 + u4(nm)].decode('utf-16le').split('\\')[-1]))
def where(a):
    for x, s, m in mods:
        if x <= a < x + s: return f'{m}+0x{a - x:X}'
r = st[6][1]; tid = u4(r); code, addr = u4(r + 8), u8(r + 24); np = u4(r + 32); par = [u8(r + 40 + 8 * i) for i in range(np)]; ctx = u4(r + 164)
print(f'exception {code:08X} at {where(addr) or hex(addr)} params {[hex(p) for p in par]} thread {tid}')
names = 'rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15 rip'.split(); reg = {q: u8(ctx + 0x78 + 8 * i) for i, q in enumerate(names)}
print(' '.join(f'{k}={v:X}' for k, v in reg.items()))
mem = []
if 5 in st:
    r = st[5][1]
    for i in range(u4(r)): mem.append(struct.unpack_from('<QII', b, r + 4 + 16 * i))
for s, l, o in mem:
    if s <= reg['rsp'] < s + l:
        out = []
        for p in range(o + (reg['rsp'] - s), o + l - 8, 8):
            w = where(u8(p))
            if w and 'GTA5' in w: out.append(w)
        print('stack:', ' '.join(out[:40]))
for k, v in reg.items():
    for s, l, o in mem:
        if s <= v < s + l and k != 'rsp': print(k, b[o + v - s:o + v - s + 96].hex(' ', 8))
