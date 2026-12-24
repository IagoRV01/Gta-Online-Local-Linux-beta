"""fireplace.py : GTA Online's own fireplace, out of the Eclipse Towers penthouses (apa_mpa7), as a piece we can stand in our rooms.

Its hood, hearth and base are part of the apartment's shell; the grate, the glowing logs and the pane (which carries the fire's flickering lights) are
models of their own. First: IslandBuilder toxml debug/fire rockstar/assets/apa_mpa7{__shell,__fire_glass,_fireplace_grid,_living_burnlogs}.ydr rockstar/assets/apa_mp_h_07_int_txd.ytd
Writes rockstar/fireplace/ (not committed: Rockstar's geometry): islaneon_fireplace.ydr.xml with its textures and the three raw models.
Origin: the middle of its back on the floor; it looks along +x as in the apartment (Fireplace.cs turns it). The purple plaster of that style becomes black marble.
"""
import re, os, shutil, glob, sys, numpy as np
if len(sys.argv) == 1:   # the mansion's ceiling and the cottage's
    import subprocess; [subprocess.run([sys.executable, __file__, *a], check=True) for a in (('islaneon_fireplace', '3.5'), ('islaneon_fireplace_low', '2.9'))]; sys.exit()
NAME = sys.argv[1]
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = R + '/debug/fire'; O = R + '/rockstar/fireplace'; OY = -2.55; OX = -.95; TOP = float(sys.argv[2])
os.makedirs(O + '/' + NAME, exist_ok=True); s = open(D + '/apa_mpa7__shell.ydr.xml').read()
def rows(t): return [[float(v) for v in l.split()] for l in t.strip().split('\n')]
out = []; lo, hi_ = np.full(3, 9e9), np.full(3, -9e9); n = 0
i0, i1 = s.index('<DrawableModelsHigh>'), s.index('</DrawableModelsHigh>'); W = dict(Position=3, Normal=3, Tangent=4, Colour0=4, Colour1=4, TexCoord0=2, TexCoord1=2)
for g in re.findall(r'    <Item>\s*<ShaderIndex.*?</IndexBuffer>\s*</Item>', s[i0:i1], re.S):
    k = int(re.search(r'ShaderIndex value="(\d+)"', g).group(1))
    if k not in (13, 20, 21): continue
    lay = re.findall(r'<(\w+) ?/>', re.search(r'<Layout.*?</Layout>', g, re.S).group(0)); off = {}; c = 0
    for q in lay: off[q] = c; c += W[q]
    data = re.search(r'<Data(2?)>(.*?)</Data2?>', g, re.S); v = np.array(rows(data.group(2))); ix = np.array(re.search(r'<IndexBuffer>\s*<Data>(.*?)</Data>', g, re.S).group(1).split(), int).reshape(-1, 3); t = v[ix][..., :3]
    keep = (t[..., 0].min(1) > -1) & (t[..., 0].max(1) < .4) & (t[..., 1].min(1) > -3.9) & (t[..., 1].max(1) < -1.1) & (t[..., 2].max(1) < 4.3)
    if k == 13: keep &= t[..., 2].max(1) < .6                                    # the shelves of the next wall
    if k == 21: keep &= t[..., 1].max(1) < -1.2                                  # a bit of skirting
    if k == 21: keep &= ~((t[..., 2].min(1) > 2.5) & (t[..., 0].min(1) > .16))   # the relief over the hood: higher than our ceiling
    ix = ix[keep]; use, inv = np.unique(ix, return_inverse=True); v = v[use]; ix = inv.reshape(-1, 3); v[:, 2] = np.minimum(v[:, 2], TOP); v[:, 0] -= OX; v[:, 1] -= OY; n += len(ix)
    if k == 20:   # marble: three metres to the tile, straight on every face
        u = off['TexCoord0']; a = np.abs(v[:, 3:6]).argmax(1); p = v[:, :3] / 3; v[:, u] = np.where(a == 0, p[:, 1], p[:, 0]); v[:, u + 1] = np.where(a == 2, p[:, 1], -p[:, 2])
    lo = np.minimum(lo, v[:, :3].min(0)); hi_ = np.maximum(hi_, v[:, :3].max(0)); ints = [q for q in ('Colour0', 'Colour1') if q in off]
    def line(r): return '   '.join(' '.join(('%d' if q in ints else '%.6g') % x for x in r[off[q]:off[q] + W[q]]) for q in lay)
    b0, b1 = v[:, :3].min(0), v[:, :3].max(0); g = g.replace(data.group(0), f'<Data{data.group(1)}>\n' + '\n'.join(map(line, v)) + f'\n</Data{data.group(1)}>')
    g = re.sub(r'(<IndexBuffer>\s*<Data>).*?(</Data>)', lambda m: m.group(1) + ' '.join(map(str, ix.reshape(-1))) + m.group(2), g, flags=re.S)
    for tag, b in (('BoundingBoxMin', b0), ('BoundingBoxMax', b1)): g = re.sub(rf'<{tag} [^/]*/>', f'<{tag} x="{b[0]:.6g}" y="{b[1]:.6g}" z="{b[2]:.6g}" w="{b[0]:.6g}" />', g)
    out.append((k, g)); print('shader', k, len(ix), 'triangles', b0.round(2), b1.round(2))
order = sorted({k for k, _ in out}); sh = re.findall(r'   <Item>\s*<Name>.*?</Parameters>\s*</Item>', s[s.index('<Shaders>'):s.index('</Shaders>')], re.S); new = []
for k in order:
    q = sh[k]
    if k == 20: q = q.replace('xj_vdlc_wall_plaster_purple', 'kit_marbled').replace('xj_mpa03_plaster_cream_n', 'kit_marbled_n').replace('xj_mpa03_plaster_cream_s', 'kit_marbled_s')
    new.append(q)
s = re.sub(r'<Name>[^<]*</Name>', f'<Name>{NAME}.#dr</Name>', s, count=1) if s.index('<Name>') < s.index('<ShaderGroup>') else s
s2 = s[:s.index('<Shaders>')] + '<Shaders>\n' + '\n'.join(new) + '\n' + s[s.index('</Shaders>'):]
i0, i1 = s2.index('<DrawableModelsHigh>'), s2.index('</DrawableModelsHigh>'); head = re.match(r'<DrawableModelsHigh>\s*<Item>.*?<Geometries>', s2[i0:i1], re.S).group(0)
s2 = s2[:i0] + head + '\n' + '\n'.join(re.sub(r'<ShaderIndex value="\d+"', f'<ShaderIndex value="{order.index(k)}"', g, count=1) for k, g in out) + '\n   </Geometries>\n  </Item>\n ' + s2[i1:]
for tag in ('DrawableModelsMedium', 'DrawableModelsLow', 'DrawableModelsVeryLow'): s2 = re.sub(rf'<{tag}>.*?</{tag}>', '', s2, flags=re.S)
s2 = re.sub(r'<Lights>.*?</Lights>', '', s2, flags=re.S); c = (lo + hi_) / 2; r = float(np.linalg.norm(hi_ - c))
s2 = re.sub(r'<BoundingSphereCenter [^/]*/>', '<BoundingSphereCenter x="%.6g" y="%.6g" z="%.6g" />' % tuple(c), s2, count=1); s2 = re.sub(r'<BoundingSphereRadius [^/]*/>', f'<BoundingSphereRadius value="{r:.6g}" />', s2, count=1)
for tag, b in (('BoundingBoxMin', lo), ('BoundingBoxMax', hi_)): s2 = re.sub(rf'<{tag} x="[^"]*" y="[^"]*" z="[^"]*" />', '<%s x="%.6g" y="%.6g" z="%.6g" />' % (tag, *b), s2, count=1)
# the textures, all inside the model
want = sorted({x for q in new for x in re.findall(r'type="Texture">\s*<Name>(.*?)</Name>', q)} - {'ENV_STUCCO'}); src = {}
for f in glob.glob(D + '/*_files/*.dds') + glob.glob(R + '/textures/kit_marbled*.dds'): src.setdefault(os.path.basename(f)[:-4].lower(), f)
items = {}
for f in glob.glob(D + '/apa_mpa7__shell.ydr.xml') + glob.glob(D + '/apa_mp_h_07_int_txd.ytd.xml'):
    for it in re.findall(r'<Item>\s*<Name>[^<]*</Name>\s*<Unk32.*?</Item>', open(f).read(), re.S): items.setdefault(re.search('<Name>(.*?)<', it).group(1).lower(), it)
def item(x):
    f = src[x.lower()]; shutil.copy(f, f'{O}/{NAME}/{x.lower()}.dds'); h = np.frombuffer(open(f, 'rb').read(128), '<u4'); four = open(f, 'rb').read(128)[84:88].decode()
    it = items.get(x.lower()) or next(iter(items.values())); fmt = {'DXT1': 'D3DFMT_DXT1', 'DXT5': 'D3DFMT_DXT5', 'DXT3': 'D3DFMT_DXT3', 'ATI2': 'D3DFMT_ATI2'}[four]
    for a, b in (('Name', x), ('FileName', x.lower() + '.dds'), ('Format', fmt)): it = re.sub(rf'<{a}>.*?</{a}>', f'<{a}>{b}</{a}>', it, count=1)
    for a, b in (('Width', h[4]), ('Height', h[3]), ('MipLevels', max(1, h[7]))): it = re.sub(rf'<{a} value="\d+"', f'<{a} value="{b}"', it, count=1)
    return re.sub(r'<Usage>.*?</Usage>', '<Usage>%s</Usage>' % ('NORMAL' if x.lower().endswith('_n') else 'SPECULAR' if x.lower().endswith('_s') else 'DIFFUSE'), it, count=1)
td = '<TextureDictionary>\n' + '\n'.join(item(x) for x in want) + '\n  </TextureDictionary>'; s2 = re.sub(r'<TextureDictionary>.*?</TextureDictionary>', lambda m: td, s2, count=1, flags=re.S)
open(O + '/' + NAME + '.ydr.xml', 'w').write(s2)
for m in ('apa_mpa7__fire_glass', 'apa_mpa7_fireplace_grid', 'apa_mpa7_living_burnlogs'): shutil.copy(f'{R}/rockstar/assets/{m}.ydr', O)
print(n, 'triangles, box', lo.round(3), hi_.round(3), 'textures', want)
