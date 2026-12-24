# Renders our build outside the game (Blender 4.5, no window, Cycles on the 8 GB card):
#   sh pv.sh <shots.json> [w] [h] [samples]        -> frames/<name>.jpg
# shots.json: [{"name","eye":[x,y,z],"at":[x,y,z],"fov":60,"r":400,"night":false}, ...] world coordinates (exteriors), or
#             [{"name","mlo":"islaneon_...","eye","at","fov","sets":["..."]}] in the interior's own frame.
# Models come from out_prev (build ... preview), the game's props from pd_props and its map from pd_hawick / pd_mhc (propdump).
import bpy, sys, json, os, re, math, time
import numpy as np
from mathutils import Vector, Quaternion, Matrix
R = os.path.dirname(os.path.abspath(__file__)); a = sys.argv[sys.argv.index('--') + 1:]
shots = json.load(open(a[0])); W = int(a[1]) if len(a) > 1 else 1280; H = int(a[2]) if len(a) > 2 else 720; SPP = int(a[3]) if len(a) > 3 else 48
OUT = os.path.join(R, 'frames'); os.makedirs(OUT, exist_ok=True); t0 = time.time()
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene; sc.render.engine = 'CYCLES'
pr = bpy.context.preferences.addons['cycles'].preferences
pr.compute_device_type = 'OPTIX'; pr.get_devices()
for d in pr.devices: d.use = d.type == 'OPTIX'
sc.cycles.device = 'GPU'; sc.cycles.samples = SPP; sc.cycles.use_denoising = True; sc.cycles.denoiser = 'OPTIX'
sc.cycles.max_bounces = 6; sc.cycles.transparent_max_bounces = 16; sc.render.use_persistent_data = False
sc.cycles.caustics_reflective = sc.cycles.caustics_refractive = False
sc.render.resolution_x, sc.render.resolution_y = W, H; sc.render.image_settings.file_format = 'JPEG'; sc.render.image_settings.quality = 90
sc.view_settings.view_transform = 'AgX'
sj = json.load(open(R + '/out_prev/scene.json')); sb = np.memmap(R + '/out_prev/scene.bin', np.uint8, 'r')
packs = {}
for p in ('pd_props', 'pd_hawick', 'pd_mhc', 'pd_extra'):
    if os.path.exists(f'{R}/{p}/meshes.json'): packs[p] = (json.load(open(f'{R}/{p}/meshes.json')), np.memmap(f'{R}/{p}/meshes.bin', np.uint8, 'r'))
texfiles = {f.lower()[:-4]: f'{R}/textures/{f}' for f in os.listdir(R + '/textures') if f.lower().endswith('.dds')}
imgs, mats, meshes, missing = {}, {}, {}, set()
def image(path, data=False):
    k = (path, data)
    if k not in imgs:
        try: im = bpy.data.images.load(path, check_existing=False)
        except Exception: im = None
        if im and data: im.colorspace_settings.name = 'Non-Color'
        imgs[k] = im
    return imgs[k]
tplc = {}
def tpl(name):
    if name not in tplc:
        x = open(f'{R}/templates/{name}.shader.xml', encoding='utf8').read()
        tx = dict((m[0], m[1]) for m in re.findall(r'<Item name="(\w+)" type="Texture">\s*<Name>([^<]*)</Name>', x))
        ve = dict((m[0], [float(v) for v in m[1:]]) for m in re.findall(r'<Item name="(\w+)" type="Vector" x="([^"]*)" y="([^"]*)" z="([^"]*)" w="([^"]*)"', x))
        tplc[name] = (re.search('<Name>([^<]*)</Name>', x)[1], tx, ve)
    return tplc[name]
def newmat(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree.nodes; n.clear()
    o = n.new('ShaderNodeOutputMaterial'); return m, n, m.node_tree.links, o
def texnode(n, l, path, uvname, data=False):
    t = n.new('ShaderNodeTexImage'); t.image = image(path, data); u = n.new('ShaderNodeUVMap'); u.uv_map = uvname; l.new(u.outputs[0], t.inputs[0]); return t
def tex(nm):
    p = texfiles.get(nm.lower())
    if not p: missing.add(nm)
    return p
def material(p):
    key = p['tpl'] + str(sorted(p['tex'].items()))
    if key in mats: return mats[key]
    sh, tx, ve = tpl(p['tpl']); tx = {**tx, **p['tex']}
    m, n, l, o = newmat(key[:60]); mats[key] = m
    b = n.new('ShaderNodeBsdfPrincipled'); b.inputs['Roughness'].default_value = .75
    if 'water' in sh:
        b.inputs['Base Color'].default_value = (.02, .35, .38, 1); b.inputs['Roughness'].default_value = .05; b.inputs['Alpha'].default_value = .75; l.new(b.outputs[0], o.inputs[0]); return m
    if 'terrain' in sh:
        at = n.new('ShaderNodeVertexColor'); at.layer_name = 'c1'; s = n.new('ShaderNodeSeparateColor'); l.new(at.outputs[0], s.inputs[0])
        cols = []
        for i in range(4):
            q = tex(tx.get(f'TextureSampler_layer{i}', '')); cols.append(texnode(n, l, q, 'uv0').outputs[0] if q else None)
        def mix(f, x, y):
            k = n.new('ShaderNodeMix'); k.data_type = 'RGBA'; l.new(f, k.inputs['Factor'])
            if x: l.new(x, k.inputs[6])
            if y: l.new(y, k.inputs[7])
            return k.outputs[2]
        l.new(mix(s.outputs[1], mix(s.outputs[2], cols[0], cols[1]), mix(s.outputs[2], cols[2], cols[3])), b.inputs['Base Color'])
        b.inputs['Roughness'].default_value = .95; l.new(b.outputs[0], o.inputs[0]); return m
    q = tex(tx.get('DiffuseSampler', '')); t = texnode(n, l, q, 'uv0') if q else None
    if 'emissive' in sh:
        e = n.new('ShaderNodeEmission'); e.inputs[1].default_value = min(8, ve.get('emissiveMultiplier', [2])[0]) if 'night' not in sh or NIGHT else .15
        if t: l.new(t.outputs[0], e.inputs[0])
        if sh == 'emissive' and t:
            at = n.new('ShaderNodeVertexColor'); at.layer_name = 'c0'; se = n.new('ShaderNodeSeparateColor'); mu = n.new('ShaderNodeMath'); mu.operation = 'MULTIPLY'; mu.inputs[1].default_value = e.inputs[1].default_value; ad = n.new('ShaderNodeAddShader')
            l.new(at.outputs[0], se.inputs[0]); l.new(se.outputs[2], mu.inputs[0]); l.new(mu.outputs[0], e.inputs[1]); l.new(t.outputs[0], b.inputs['Base Color']); l.new(b.outputs[0], ad.inputs[0]); l.new(e.outputs[0], ad.inputs[1]); l.new(ad.outputs[0], o.inputs[0]); return m
        if 'decal' in sh and t:
            tr = n.new('ShaderNodeBsdfTransparent'); mx = n.new('ShaderNodeMixShader'); l.new(t.outputs[1], mx.inputs[0]); l.new(tr.outputs[0], mx.inputs[1]); l.new(e.outputs[0], mx.inputs[2]); l.new(mx.outputs[0], o.inputs[0])
        else: l.new(e.outputs[0], o.inputs[0])
        return m
    if t: l.new(t.outputs[0], b.inputs['Base Color'])
    if sh.startswith('glass'):
        at = n.new('ShaderNodeVertexColor'); at.layer_name = 'c0'; l.new(at.outputs[1], b.inputs['Alpha']); b.inputs['Roughness'].default_value = .03
    else:
        si, sf = ve.get('specularIntensityMult', [0])[0], ve.get('specularFalloffMult', [30])[0]
        b.inputs['Roughness'].default_value = max(.08, .85 - si * .25 - min(1, sf / 300) * .55 * min(1, si * 1.5))
        if t and re.search('alpha|cutout|decal', sh): l.new(t.outputs[1], b.inputs['Alpha'])
        nq = tex(tx['BumpSampler']) if 'BumpSampler' in tx else None
        if nq:
            nt = texnode(n, l, nq, 'uv0', True); nm = n.new('ShaderNodeNormalMap'); nm.uv_map = 'uv0'; nm.inputs[0].default_value = min(1.5, ve.get('bumpiness', [1])[0])
            s = n.new('ShaderNodeSeparateColor'); c = n.new('ShaderNodeCombineColor'); inv = n.new('ShaderNodeMath'); inv.operation = 'SUBTRACT'; inv.inputs[0].default_value = 1
            l.new(nt.outputs[0], s.inputs[0]); l.new(s.outputs[0], c.inputs[0]); l.new(s.outputs[1], inv.inputs[1]); l.new(inv.outputs[0], c.inputs[1]); c.inputs[2].default_value = 1
            l.new(c.outputs[0], nm.inputs[1]); l.new(nm.outputs[0], b.inputs['Normal'])
    l.new(b.outputs[0], o.inputs[0]); return m
def propmat(pack, tx, kind):
    key = pack + tx + kind
    if key in mats: return mats[key]
    m, n, l, o = newmat(key); mats[key] = m; b = n.new('ShaderNodeBsdfPrincipled'); b.inputs['Roughness'].default_value = .6
    p = f'{R}/{pack}/tex/{tx}.dds'; t = texnode(n, l, p, 'uv0') if tx and os.path.exists(p) else None
    if kind == 'water': b.inputs['Base Color'].default_value = (.02, .3, .35, 1); b.inputs['Roughness'].default_value = .05
    elif kind == 'emit' and t:
        e = n.new('ShaderNodeEmission'); e.inputs[1].default_value = 3 if NIGHT else .3; l.new(t.outputs[0], e.inputs[0]); l.new(e.outputs[0], o.inputs[0]); return m
    elif t:
        l.new(t.outputs[0], b.inputs['Base Color'])
        if kind in ('tree', 'cut', 'decal'): l.new(t.outputs[1], b.inputs['Alpha'])
    if kind == 'glass': b.inputs['Alpha'].default_value = .25; b.inputs['Roughness'].default_value = .03
    l.new(b.outputs[0], o.inputs[0]); return m
def build(name, parts, get, mat):
    P, N, U, C0, C1, I, MI, ms = [], [], [], [], [], [], [], []; off = 0
    for k, p in enumerate(parts):
        v, ix = get(p); P.append(v[:, :3]); N.append(v[:, 3:6]); U.append(v[:, 6:8])
        C0.append(v[:, 10:14] if v.shape[1] > 8 else np.ones((len(v), 4), np.float32)); C1.append(v[:, 14:18] if v.shape[1] > 8 else np.zeros((len(v), 4), np.float32))
        I.append(ix.astype(np.int64) + off); MI.append(np.full(len(ix) // 3, k, np.int32)); off += len(v); ms.append(mat(p))
    P = np.concatenate(P); I = np.concatenate(I); I = I[:len(I) // 3 * 3]; U = np.nan_to_num(np.concatenate(U), nan=0, posinf=0, neginf=0); N = np.nan_to_num(np.concatenate(N), nan=0, posinf=0, neginf=0); MI = np.concatenate(MI)
    T = I.reshape(-1, 3); ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2]) & (T.max(1) < len(P)); I = T[ok].ravel(); MI = MI[:len(T)][ok]
    me = bpy.data.meshes.new(name); nt = len(I) // 3
    me.vertices.add(len(P)); me.vertices.foreach_set('co', P.ravel()); me.loops.add(len(I)); me.loops.foreach_set('vertex_index', I.astype(np.int32))
    me.polygons.add(nt); me.polygons.foreach_set('loop_start', np.arange(0, nt * 3, 3, dtype=np.int32)); me.polygons.foreach_set('loop_total', np.full(nt, 3, np.int32))
    for m in ms: me.materials.append(m)
    me.polygons.foreach_set('material_index', MI)
    uv = me.uv_layers.new(name='uv0'); u = U[I].copy(); u[:, 1] = 1 - u[:, 1]; uv.data.foreach_set('uv', u.astype(np.float32).ravel())
    for nm, C in (('c0', C0), ('c1', C1)):
        c = me.color_attributes.new(nm, 'FLOAT_COLOR', 'POINT'); c.data.foreach_set('color', np.concatenate(C).astype(np.float32).ravel())
    me.validate(clean_customdata=False) if False else me.update(calc_edges=True); me.polygons.foreach_set('use_smooth', np.ones(nt, bool)); ln = np.linalg.norm(N, axis=1, keepdims=True); N = np.where(ln > 1e-4, N / np.maximum(ln, 1e-4), [0, 0, 1])
    me.normals_split_custom_set(N[I].astype(np.float32)); return me
def mesh(name):
    if name in meshes: return meshes[name]
    r = None
    if name in sj['models']:
        r = build(name, sj['models'][name]['parts'], lambda p: (np.frombuffer(sb, np.float32, p['nv'] * 18, p['v']).reshape(-1, 18), np.frombuffer(sb, np.uint32, p['ni'], p['i'])), material) if sj['models'][name]['parts'] else None
    else:
        for pk, (j, b) in packs.items():
            if name in j['models']:
                r = build(name, j['models'][name]['parts'], lambda p: (np.frombuffer(b, np.float32, p['nv'] * 8, p['v']).reshape(-1, 8), np.frombuffer(b, np.uint32, p['ni'], p['i'])), lambda p: propmat(pk, p['tex'], p['kind'])); break
        else: missing.add(name)
    meshes[name] = r; return r
def place(name, m):
    me = mesh(name)
    if me is None: return
    ob = bpy.data.objects.new(name, me); ob.matrix_world = m; sc.collection.objects.link(ob)
    if name in sj['models']:
        for L in sj['models'][name]['lights']:
            if (L[13] != 0xFFFFFF and not NIGHT): continue
            d = bpy.data.lights.new('l', 'POINT' if L[12] else 'SPOT'); d.energy = L[9] * L[10] * 1.2; d.color = [c / 255 for c in L[6:9]]; d.shadow_soft_size = .08
            if not L[12]: d.spot_size = math.radians(min(170, L[11] * 2)); d.spot_blend = .6
            lo = bpy.data.objects.new('l', d); lo.matrix_world = m @ Matrix.Translation(L[:3]) @ Vector(L[3:6]).to_track_quat('-Z', 'Y').to_matrix().to_4x4(); sc.collection.objects.link(lo)
def yaw(x, y, z, h): return Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(h), 4, 'Z')
def world(night, inside):
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; n = w.node_tree.nodes; bg = n['Background']
    if inside: bg.inputs[0].default_value = (.75, .85, 1, 1); bg.inputs[1].default_value = 1.2; sc.view_settings.exposure = .3; return
    if night: bg.inputs[0].default_value = (.03, .05, .1, 1); bg.inputs[1].default_value = .6; sc.view_settings.exposure = 1; return
    s = n.new('ShaderNodeTexSky'); s.sky_type = 'NISHITA'; s.sun_elevation = math.radians(42); s.sun_rotation = math.radians(150); s.sun_disc = False; w.node_tree.links.new(s.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = .28
    d = bpy.data.lights.new('sun', 'SUN'); d.energy = 4.2; d.angle = .01; d.color = (1, .95, .87); o = bpy.data.objects.new('sun', d); o.rotation_euler = (math.radians(48), 0, math.radians(30)); sc.collection.objects.link(o); sc.view_settings.exposure = -.2
cam = bpy.data.cameras.new('c'); co = bpy.data.objects.new('c', cam); cam.clip_start = .05; cam.clip_end = 6000
NIGHT = False; state = None
for s in shots:
    key = (s.get('mlo'), s.get('night', False), s.get('group', s['name'] if 'mlo' not in s else ''), tuple(s.get('sets', [])))
    if key != state:
        state = key; NIGHT = s.get('night', False)
        for o in list(sc.collection.objects):
            if o != co: bpy.data.objects.remove(o)
        pass
        if NIGHT != globals().get('_n', NIGHT): mats.clear(); meshes.clear()
        _n = NIGHT; sc.collection.objects.link(co) if co.name not in sc.collection.objects else None; sc.camera = co; world(NIGHT, 'mlo' in s)
        if 'mlo' in s:
            O = Vector((0, 0, 0))
            for e in sj['mlos'][s['mlo']]['ents']:
                if e[6] and e[6] not in s.get('sets', []): continue
                place(e[0], yaw(*e[1:5]))
        else:
            grp = [q for q in shots if q.get('group', q['name']) == key[2]] if 'group' in s else [s]
            O = Vector((round(s['at'][0]), round(s['at'][1]), 0)); r = s.get('r', 400)
            near = lambda x, y, big: any((x - q[k][0]) ** 2 + (y - q[k][1]) ** 2 < (r * (3 if big else 1)) ** 2 for q in grp for k in ('at', 'eye'))
            for e in sj['ents']:
                if near(e[1], e[2], e[0].startswith('islaneon_')) and (NIGHT or not (e[0].endswith('_night') or e[0].startswith('islaneon_night_'))): place(e[0], yaw(e[1] - O.x, e[2] - O.y, e[3], e[4]))
            for pk, (j, b) in packs.items():
                for e in j['ents']:
                    if 'islaneon' in e[10] or not near(e[1], e[2], True): continue
                    place(e[0], Matrix.LocRotScale(Vector((e[1] - O.x, e[2] - O.y, e[3])), Quaternion((e[7], e[4], e[5], e[6])), Vector((e[8], e[8], e[9]))))
            if s['at'][0] < -3000:
                bpy.ops.mesh.primitive_plane_add(size=9000, location=(0, 0, 0)); w = bpy.context.object; m, n, l, o = newmat('sea'); b = n.new('ShaderNodeBsdfPrincipled'); b.inputs['Base Color'].default_value = (.01, .16, .22, 1); b.inputs['Roughness'].default_value = .12; b.inputs['Alpha'].default_value = .8; l.new(b.outputs[0], o.inputs[0]); w.data.materials.append(m)
    e, t = Vector(s['eye']) - O, Vector(s['at']) - O
    co.matrix_world = Matrix.Translation(e) @ (t - e).to_track_quat('-Z', 'Y').to_matrix().to_4x4(); cam.angle = math.radians(s.get('fov', 60))
    if s.get('ray'):   # what is at these pixels (0..1, 0..1 from the top left)?
        bpy.context.view_layer.update(); cm = sc.camera; fr = cm.data.view_frame(scene=sc)
        for px, py in s['ray']:
            d = fr[3] + (fr[0] - fr[3]) * px + (fr[2] - fr[3]) * py; o = cm.matrix_world.translation; h = sc.ray_cast(bpy.context.evaluated_depsgraph_get(), o, (cm.matrix_world.to_3x3() @ d).normalized()); print('SHOT ray', px, py, h[4].name if h[0] else None, [round(q, 1) for q in h[1]], h[4].data.materials[h[4].data.polygons[h[3]].material_index].name if h[0] and h[4].data.materials else '')
    sc.render.filepath = f"{OUT}/{s['name']}.jpg"; t1 = time.time(); bpy.ops.render.render(write_still=True); print(f"SHOT {s['name']} {len(sc.collection.objects)} objects {time.time() - t1:.1f} s")
print('MISSING', sorted(missing)[:60]); print(f'TOTAL {time.time() - t0:.0f} s')
