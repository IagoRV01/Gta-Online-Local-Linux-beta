# python tools_gen_rooms.py [home] [office] [shops] [keep] (keep: only put the atlases together again) : what is seen through the island's windows. Small rooms are built from plain shapes in
# Blender and rendered twice from the street, by day (dim, lit from outside) and at night (their own lamps, or dark):
#   textures/kit_win_home.dds  kit_win_office.dds  kit_shops.dds   and the same with _e (night, emissive)
# An atlas is 8 x 4 cells. The cells of a row belong together in groups (one room each): GROUPS below, also in Kit.cs (RoomGroups), so a wide
# window shows one whole room and a narrow one a part of it.
import sys, os, math, subprocess, tempfile, json
R = os.path.dirname(os.path.abspath(__file__))
GROUPS = {'home': [[2, 2, 4], [4, 1, 1, 2], [2, 4, 2], [1, 3, 1, 3]], 'office': [[4, 4], [2, 6], [3, 2, 3], [8]], 'shops': [[2, 2, 2, 2]] * 4}
PX = {'home': 512, 'office': 256, 'shops': 512}
CELL = {'home': 2.4, 'office': 3.0, 'shops': 3.0}; HIGH = CELL

def main():
    sys.path.insert(0, R); import numpy as np; from PIL import Image, ImageFilter; import tools_gen_kit as K
    want = [a for a in sys.argv[1:] if a in GROUPS] or list(GROUPS); env = {**os.environ, 'CUDA_DEVICE_ORDER': 'PCI_BUS_ID', 'CUDA_VISIBLE_DEVICES': '0'}
    ps = [(k, subprocess.Popen([R + '/../../ludora/tools/blender/blender.exe', '-b', '--factory-startup', '-t', '4', '-P', os.path.abspath(__file__), '--', k], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)) for k in want if 'keep' not in sys.argv]
    for k, p in ps or [(k, None) for k in want]:
        out = p.communicate()[0] if p else ''
        for l in out.splitlines():
            if 'Error' in l or 'line ' in l or l.startswith('ROOMS'): print(l[:300])
        d = f'{R}/debug/rooms/{k}'; px = PX[k]; W, H = 8 * px, 4 * px; day = np.zeros((H, W, 3), np.float32); ngt = day.copy(); yy = np.linspace(0, 1, px)[:, None, None]
        for r, row in enumerate(GROUPS[k]):
            c = 0
            for i, n in enumerate(row):
                a = np.asarray(Image.open(f'{d}/{r}_{i}_d.png').convert('RGB')).astype(np.float32); a = 255 * (a / 255) ** {'home': 1.55, 'office': 1.7, 'shops': 1.35}[k]; b = np.asarray(Image.open(f'{d}/{r}_{i}_n.png').convert('RGB')).astype(np.float32)
                day[r * px:(r + 1) * px, c * px:(c + n) * px] = a; ngt[r * px:(r + 1) * px, c * px:(c + n) * px] = b * {'home': 1, 'office': .66 + .14 * ((r + i) % 3), 'shops': .85}[k]; c += n
            # the glass itself: a pale sky reflected in its upper part, dust, dried runs of rain (by day only)
            S = 2048 if W <= 2048 else 4096; ns = K.noise(1024, 2.2, 1, 60, 50 + r); runs = K.noise(1024, 1.0, 8, 400, 60 + r, 1, .04).T; ns = np.asarray(Image.fromarray(ns).resize((W, px))); runs = np.asarray(Image.fromarray(runs).resize((W, px)))
            tone = np.array({'home': (150, 172, 186), 'office': (120, 158, 172), 'shops': (150, 165, 172)}[k], np.float32); am = {'home': .13, 'office': .20, 'shops': .05}[k]
            q = np.clip(am * (1.25 - .8 * yy[..., 0]) * (1 + .55 * ns) + .012 * np.clip(runs, 0, 3), 0, .5)[..., None]; day[r * px:(r + 1) * px] = day[r * px:(r + 1) * px] * (1 - q) + tone * q
        K.save('kit_win_' + k if k != 'shops' else 'kit_shops', day); K.save(('kit_win_' + k if k != 'shops' else 'kit_shops') + '_e', ngt)
        Image.fromarray(np.vstack([np.clip(day, 0, 255), np.clip(ngt, 0, 255)]).astype(np.uint8)).resize((2048, 2048)).save(f'{R}/debug/rooms_{k}.jpg', quality=88)
        print(k, 'day', round(float(day.mean())), 'night', round(float(ngt.mean())))

# ================================================================ inside Blender
def blender(kind):
    import bpy, random
    from mathutils import Vector
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type = 'OPTIX'; pr.get_devices()
    for d in pr.devices: d.use = d.type == 'OPTIX'
    sc.cycles.device = 'GPU'; sc.cycles.samples = 64; sc.cycles.use_denoising = True; sc.cycles.denoiser = 'OPTIX'; sc.cycles.max_bounces = 5; sc.cycles.transparent_max_bounces = 12
    sc.view_settings.view_transform = 'Filmic' if 'Filmic' in [t.name for t in bpy.types.ColorManagedViewSettings.bl_rna.properties['view_transform'].enum_items] else 'Standard'; sc.render.image_settings.file_format = 'PNG'
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; bg = w.node_tree.nodes['Background'] if 'Background' in w.node_tree.nodes else w.node_tree.nodes.new('ShaderNodeBackground')
    rnd = random.Random(); mats = {}; cw, ch = CELL[kind], HIGH[kind]; out = f'{R}/debug/rooms/{kind}'; os.makedirs(out, exist_ok=True)
    def lin(c): return tuple((v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4) for v in (int(c[i:i + 2], 16) / 255 for i in (1, 3, 5))) + (1,)
    def mat(c, rough=.7, noise=.0, emit=0, trans=0, scale=8, metal=0, stripes=None):
        k = (c, rough, noise, emit, trans, scale, metal, stripes)
        if k in mats: return mats[k]
        m = bpy.data.materials.new('m'); m.use_nodes = True; n = m.node_tree.nodes; l = m.node_tree.links; b = n.get('Principled BSDF'); b.inputs['Base Color'].default_value = lin(c); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
        if noise:
            t = n.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value = scale; t.inputs['Detail'].default_value = 6; g = n.new('ShaderNodeTexCoord'); l.new(g.outputs['Object'], t.inputs['Vector']); x = n.new('ShaderNodeMix'); x.data_type = 'RGBA'; a = lin(c); x.inputs[6].default_value = tuple(v * (1 - noise) for v in a[:3]) + (1,); x.inputs[7].default_value = tuple(min(1, v * (1 + noise)) for v in a[:3]) + (1,); l.new(t.outputs[0], x.inputs['Factor']); l.new(x.outputs[2], b.inputs['Base Color'])
        if emit: b.inputs['Emission Color'].default_value = lin(c); b.inputs['Emission Strength'].default_value = emit
        if trans:   # thin cloth: part of the light goes through
            o = n.get('Material Output'); tl = n.new('ShaderNodeBsdfTranslucent'); tl.inputs[0].default_value = lin(c); tp = n.new('ShaderNodeBsdfTransparent'); m1 = n.new('ShaderNodeMixShader'); m1.inputs[0].default_value = .5; l.new(b.outputs[0], m1.inputs[1]); l.new(tl.outputs[0], m1.inputs[2]); m2 = n.new('ShaderNodeMixShader'); m2.inputs[0].default_value = trans; l.new(m1.outputs[0], m2.inputs[1]); l.new(tp.outputs[0], m2.inputs[2]); l.new(m2.outputs[0], o.inputs[0])
        mats[k] = m; return m
    def add(me, m, name='o'):
        o = bpy.data.objects.new(name, me); me.materials.append(m); sc.collection.objects.link(o); return o
    def box(x0, y0, z0, x1, y1, z1, m, bev=.0):
        me = bpy.data.meshes.new('b'); v = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]; me.from_pydata(v, [], [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]); o = add(me, m)
        if bev: q = o.modifiers.new('b', 'BEVEL'); q.width = min(bev, abs(x1 - x0) * .45, abs(y1 - y0) * .45, abs(z1 - z0) * .45); q.segments = 4; [setattr(p, 'use_smooth', True) for p in me.polygons]
        return o
    def cyl(x, y, z0, z1, r0, r1, m, n=20):
        me = bpy.data.meshes.new('c'); v = [(x + r * math.cos(a * 2 * math.pi / n), y + r * math.sin(a * 2 * math.pi / n), z) for r, z in ((r0, z0), (r1, z1)) for a in range(n)]; f = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n))[::-1], tuple(range(n, 2 * n))]; me.from_pydata(v, [], f); o = add(me, m); [setattr(p, 'use_smooth', len(p.vertices) == 4) for p in me.polygons]; return o
    unit = []
    def ball(x, y, z, r, m, sz=1):   # one sphere, many copies
        if not unit:
            v = [(math.sin(p) * math.cos(a), math.sin(p) * math.sin(a), math.cos(p)) for p in (math.pi * i / 12 for i in range(13)) for a in (2 * math.pi * j / 18 for j in range(18))]; me = bpy.data.meshes.new('s'); me.from_pydata(v, [], [(i * 18 + j, (i + 1) * 18 + j, (i + 1) * 18 + (j + 1) % 18, i * 18 + (j + 1) % 18) for i in range(12) for j in range(18)]); [setattr(p, 'use_smooth', True) for p in me.polygons]; me.materials.append(m); me.use_fake_user = True; unit.append(me)
        o = bpy.data.objects.new('s', unit[0]); o.location = (x, y, z); o.scale = (r, r, r * sz); sc.collection.objects.link(o); o.material_slots[0].link = 'OBJECT'; o.material_slots[0].material = m; return o
    def light(x, y, z, p, c, size=.25):
        L = bpy.data.lights.new('l', 'POINT'); L.energy = p; L.color = c[:3]; L.shadow_soft_size = size; o = bpy.data.objects.new('l', L); o.location = (x, y, z); sc.collection.objects.link(o)
    def cloth(x0, x1, z0, z1, y, m, folds=9, amp=.045):   # a hanging curtain, folds as a wave, gathered a little at random
        n = max(8, int(folds * 10)); ph = rnd.random() * 6; v = []; f = []
        for k, z in enumerate((z0, z0 + (z1 - z0) * .5, z1)):
            for i in range(n + 1): t = i / n; s = t + .02 * math.sin(t * 17 + ph) * (1 - k * .4); v.append((x0 + (x1 - x0) * s, y + amp * (1 - .25 * k) * (math.sin(t * folds * 2 * math.pi + ph) + .35 * math.sin(t * folds * 3.7 * math.pi + ph * 2)), z))
        for k in range(2): f += [(k * (n + 1) + i, k * (n + 1) + i + 1, (k + 1) * (n + 1) + i + 1, (k + 1) * (n + 1) + i) for i in range(n)]
        me = bpy.data.meshes.new('t'); me.from_pydata(v, [], f); [setattr(p, 'use_smooth', True) for p in me.polygons]; return add(me, m)
    def venetian(x0, x1, z0, z1, y, m, tilt=.6):
        z = z1; box(x0, y - .03, z1 - .06, x1, y + .03, z1, m)
        v = []; f = []
        while z > z0: n = len(v); a, b = .022 * math.cos(tilt), .022 * math.sin(tilt); v += [(x0, y - a, z - b), (x1, y - a, z - b), (x1, y + a, z + b), (x0, y + a, z + b)]; f.append((n, n + 1, n + 2, n + 3)); z -= .042
        me = bpy.data.meshes.new('v'); me.from_pydata(v, [], f); add(me, m)
        for q in (.15, .85): box(x0 + (x1 - x0) * q - .012, y - .026, z0, x0 + (x1 - x0) * q + .012, y - .024, z1, m)
    def plant(x, y, h=1.4, s=1):
        cyl(x, y, 0, .34 * s, .13 * s, .18 * s, mat(rnd.choice(['#b9aa95', '#5a5550', '#d8d4cc', '#a5674a']), .6)); m = mat(rnd.choice(['#2f4a26', '#3a5a2c', '#28402a']), .5, .3)
        v = []; f = []
        for k in range(26):
            a = rnd.random() * 6.28; l = rnd.uniform(.3, .62) * s; up = rnd.uniform(.35, 1) * h; wd = rnd.uniform(.04, .09) * s; n = len(v); c, q = math.cos(a), math.sin(a)
            pts = [(0, .3 * s, .01), (l * .35, up * .75, wd), (l * .75, up, wd * .8), (l * 1.1, up * .82, .004)]
            for d, z, ww in pts: v += [(x + c * d - q * ww, y + q * d + c * ww, z), (x + c * d + q * ww, y + q * d - c * ww, z)]
            f += [(n + i * 2, n + i * 2 + 1, n + i * 2 + 3, n + i * 2 + 2) for i in range(3)]
        me = bpy.data.meshes.new('p'); me.from_pydata(v, [], f); add(me, m)
    def picture(x, y, z, w, h):
        box(x - w / 2, y - .04, z - h / 2, x + w / 2, y, z + h / 2, mat(rnd.choice(['#2a2624', '#c9b48e', '#e6e2da', '#6d5136']), .5), .008); box(x - w / 2 + .05, y - .045, z - h / 2 + .05, x + w / 2 - .05, y - .04, z + h / 2 - .05, mat('#e9e6de', .8)); box(x - w / 2 + .12, y - .05, z - h / 2 + .12, x + w / 2 - .12, y - .045, z + h / 2 - .12, mat(rnd.choice(['#6f8792', '#a5765a', '#8b8f6e', '#54606e', '#b99a6a', '#7d5a58']), .8, .5, scale=3))
    def sofa(x, y, w, m, back=1):   # its back to the far wall
        box(x - w / 2, y, .12, x + w / 2, y + .9, .42, m, .06); box(x - w / 2, y + .62, .3, x + w / 2, y + .95, .84, m, .1); n = 2 if w < 2 else 3
        for s in (-1, 1): box(x + s * w / 2 - .11, y - .02, .12, x + s * w / 2 + .11, y + .92, .62, m, .08)
        for i in range(n): a = x - w / 2 + .12 + (w - .24) * i / n; box(a + .01, y - .03, .4, a + (w - .24) / n - .01, y + .66, .56, m, .06); box(a + .03, y + .48, .5, a + (w - .24) / n - .03, y + .7, .9, m, .08)
        for i in range(rnd.randint(1, 3)): a = x + rnd.uniform(-.4, .4) * w; o = box(-.21, -.07, -.2, .21, .07, .2, mat(rnd.choice(['#b58a4e', '#8a3f35', '#46636a', '#d9d1c0', '#7b7f5b']), .9, .1), .06); o.location = (a, y + .42, .74); o.rotation_euler = (-.35, 0, rnd.uniform(-.4, .4))
    def shelf(x, y, w, h, m, books=True):
        box(x - w / 2, y - .32, 0, x - w / 2 + .03, y, h, m); box(x + w / 2 - .03, y - .32, 0, x + w / 2, y, h, m); box(x - w / 2, y - .02, 0, x + w / 2, y, h, m); n = int(h / .38)
        for k in range(n + 1):
            z = min(h - .03, k * h / n); box(x - w / 2, y - .32, z, x + w / 2, y, z + .03, m)
            if k < n and books:
                a = x - w / 2 + .05
                while a < x + w / 2 - .1:
                    t = rnd.uniform(.02, .05)
                    if rnd.random() < .12: a += rnd.uniform(.1, .3); continue
                    box(a, y - .26, z + .03, min(a + t, x + w / 2 - .04), y - .04, z + .03 + rnd.uniform(.18, .29), mat(rnd.choice(['#6b2d2a', '#2f4354', '#d5c8aa', '#3c4a36', '#8a6a3c', '#1f2226', '#a09a90', '#7a4a58', '#c4b9a5']), .8)); a += t + .003
    def lampstand(x, y, on, wm):
        cyl(x, y, 0, .03, .14, .14, mat('#2b2927', .4)); cyl(x, y, 0, 1.45, .012, .012, mat('#2b2927', .4)); cyl(x, y, 1.38, 1.68, .2, .14, mat('#ead9b8', .9, emit=2.2 * on, trans=.0))
        if on: light(x, y - .05, 1.8, 26, wm); light(x, y - .3, 1.2, 16, wm)
    def tablelamp(x, y, z, on, wm):
        cyl(x, y, z, z + .26, .07, .03, mat(rnd.choice(['#8f6f4a', '#d7d2c8', '#3d5058']), .4)); cyl(x, y, z + .24, z + .46, .15, .1, mat('#ecdcbc', .9, emit=2.2 * on))
        if on: light(x, y - .22, z + .4, 13, wm)
    def chair(x, y, yaw, m):
        c, s = math.cos(yaw), math.sin(yaw)
        def b(x0, y0, z0, x1, y1, z1, bv=.01): o = box(x0, y0, z0, x1, y1, z1, m, bv); o.location = (x, y, 0); o.rotation_euler = (0, 0, yaw)
        b(-.22, -.22, .43, .22, .22, .48, .02); b(-.22, .18, .48, .22, .22, .9, .02); [b(a - .02, e - .02, 0, a + .02, e + .02, .44) for a in (-.19, .19) for e in (-.19, .19)]
    def person(x, y, m1, m2):
        return   # (they look like dolls)
        cyl(x - .09, y, 0, .85, .075, .1, m2, 12); cyl(x + .09, y, 0, .85, .075, .1, m2, 12); cyl(x, y, .82, 1.42, .17, .2, m1, 16); ball(x, y, 1.44, .19, m1, .5); ball(x, y, 1.66, .105, mat('#a87858', .6), 1.25); [cyl(x + s * .24, y - .02, .86, 1.42, .045, .06, m1, 10) for s in (-1, 1)]; ball(x, y + .02, 1.71, .112, mat(rnd.choice(['#2a1c14', '#1b1714', '#6a4a2c']), .8), 1.1)
    WARM = [(1, .72, .42), (1, .80, .55), (1, .66, .34), (1, .86, .66)]; COOL = (.80, .90, 1)
    def shell(W, D, H, wall, floor, side=.0, ceil='#e9e6df'):
        mw = mat(wall, .85, .06, scale=2); box(-W / 2, D, -.1, W / 2, D + .1, H, mw); box(-W / 2 - .1, 0, -.1, -W / 2 + side, D, H, mw); box(W / 2 - side, 0, -.1, W / 2 + .1, D, H, mw); box(-W / 2, 0, H, W / 2, D, H + .1, mat(ceil, .9)); box(-W / 2, 0, -.1, W / 2, D, 0, floor); box(-W / 2, D - .02, 0, W / 2, D, .1, mat('#efece6', .6))

    def home(n, on):
        W = n * cw; D = rnd.uniform(3.6, 4.8); H = 2.75; wall = rnd.choice(['#cfc6b6', '#b9bdb8', '#d9d3c6', '#a7b0ae', '#c4ae96', '#9aa28f', '#c9b9ac', '#8c98a0', '#ded9cf']); wood = rnd.choice(['#6e4c30', '#8a6540', '#4a3324', '#a58560', '#5b5048'])
        shell(W, D, H, wall, mat(wood, .45, .25, scale=5)); warm = COOL if rnd.random() < .1 else rnd.choice(WARM); use = rnd.choice(['living', 'living', 'bed', 'dining', 'kitchen', 'study']) if n > 1 else rnd.choice(['bed', 'bath', 'study', 'living', 'kitchen'])
        cm = mat(rnd.choice(['#6f675c', '#4d5a60', '#8d5f45', '#a49a8a', '#3f4a42', '#7c6a70', '#b5aa98', '#59473c']), .95, .08, scale=30); wd = mat(rnd.choice(['#5b3d28', '#7a5838', '#35261c', '#9a7a56', '#d8d3ca']), .5, .2, scale=6)
        if use == 'living':
            w = min(W - .7, rnd.uniform(1.8, 2.4)); x = rnd.uniform(-1, 1) * (W - w - .7) / 2; box(x - w * .75, D - 2.6, 0, x + w * .75, D - .9, .015, mat(rnd.choice(['#a08d78', '#7b3f36', '#c9c0b0', '#46525a']), .95, .25, scale=14)); sofa(x, D - 1.15, w, cm); box(x - .5, D - 2.1, .3, x + .5, D - 1.6, .36, wd, .01); [box(x + s * .45 - .02, D - 1.87, 0, x + s * .45 + .02, D - 1.83, .3, wd) for s in (-1, 1)]; [cyl(x + rnd.uniform(-.3, .3), D - 1.85, .36, .36 + rnd.uniform(.05, .2), .04, .05, mat(rnd.choice(['#d8d2c6', '#7a8f96', '#a5583c']), .4)) for _ in range(2)]
            picture(x + rnd.uniform(-.2, .2), D, 1.55, rnd.uniform(.7, 1.2), rnd.uniform(.55, .8)); lampstand(x + (w / 2 + .25) * rnd.choice([-1, 1]), D - .6, on, warm); 
            if W > 4: s = rnd.choice([-1, 1]); shelf(s * (W / 2 - .62), D, 1.0, 2.1, wd); plant(-s * (W / 2 - .45), D - .6, 1.5)
            if rnd.random() < .5: plant(rnd.choice([-1, 1]) * (W / 2 - .4), .7, 1.2, .9)
        elif use == 'bed':
            w = min(1.7, W - .6); x = rnd.uniform(-1, 1) * (W - w - 1.1) / 2 if W > 3 else 0; box(x - w / 2 - .05, D - .1, 0, x + w / 2 + .05, D, 1.25, cm, .04); box(x - w / 2, D - 2.1, .12, x + w / 2, D - .1, .42, wd, .03); box(x - w / 2 - .02, D - 2.12, .35, x + w / 2 + .02, D - .6, .62, mat(rnd.choice(['#e3ddd0', '#8d9ba0', '#b9a58c', '#6b7566']), .95, .06), .1); [box(x + s * w / 4 - w * .2, D - .62, .5, x + s * w / 4 + w * .2, D - .2, .74, mat('#efebe2', .95), .1) for s in (-1, 1)]
            for s in (-1, 1):
                if abs(x + s * (w / 2 + .3)) < W / 2 - .2: box(x + s * (w / 2 + .3) - .22, D - .45, 0, x + s * (w / 2 + .3) + .22, D - .03, .5, wd, .01); tablelamp(x + s * (w / 2 + .3), D - .25, .5, on, warm)
            picture(x, D, 1.75, .9, .6)
            if W > 4: s = 1 if x < 0 else -1; box(s * (W / 2) - s * .02, D - 2.4, 0, s * (W / 2 - .6), D - .2, 2.3, mat('#d8d3c8', .6), .01)
        elif use == 'dining':
            x = rnd.uniform(-.2, .2) * W; w = min(1.8, W - 1.2); box(x - w / 2, D - 2.4, .71, x + w / 2, D - 1.4, .76, wd, .01); [box(x + a * (w / 2 - .08) - .03, D - 1.9 + e * .4 - .03, 0, x + a * (w / 2 - .08) + .03, D - 1.9 + e * .4 + .03, .72, wd) for a in (-1, 1) for e in (-1, 1)]; [chair(x + (i - .5) * w * .5, D - 1.2, 0, cm) for i in (0, 1)]; [chair(x + (i - .5) * w * .5, D - 2.6, math.pi, cm) for i in (0, 1)]
            cyl(x, D - 1.9, 1.55, 1.75, .24, .08, mat(rnd.choice(['#2a2a2a', '#b98a4a', '#e8e2d4']), .4, emit=.4 * on)); cyl(x, D - 1.9, 1.7, H, .006, .006, mat('#222222'))
            if on: light(x, D - 1.9, 1.48, 42, warm, .12)
            cyl(x, D - 1.9, .76, 1.0, .06, .08, mat('#c9d0cc', .2)); picture(x + rnd.uniform(-.5, .5), D, 1.6, 1.1, .7)
            if W > 3: s = rnd.choice([-1, 1]); box(s * (W / 2 - .02), D - .45, 0, s * (W / 2 - 1.3), D, .85, wd, .01); tablelamp(s * (W / 2 - .5), D - .25, .85, on * .5, warm); plant(-s * (W / 2 - .4), D - .5, 1.4)
        elif use == 'kitchen':
            c = mat(rnd.choice(['#e6e3dc', '#5d6b66', '#33404a', '#b9a88c', '#8a9a90']), .4); box(-W / 2, D - .62, .1, W / 2, D, .88, c); box(-W / 2, D - .65, .88, W / 2, D, .92, mat(rnd.choice(['#d8d4cc', '#2c2c2e', '#8a6a48']), .25)); box(-W / 2, D - .35, 1.45, W / 2 - .9 if W > 3 else -.1, D, 2.2, c); box(-W / 2, D - .012, .92, W / 2, D, 1.45, mat(rnd.choice(['#e9e7e0', '#7d9a98', '#c7bba4']), .2, .1, scale=40)); n_ = int(W / .6); [box(-W / 2 + i * W / n_ - .004, D - .625, .12, -W / 2 + i * W / n_ + .004, D - .6, .86, mat('#222222')) for i in range(1, n_)]
            box(W / 2 - .85, D - .68, 0, W / 2 - .1, D, 1.85, mat('#b8bcbe', .3, metal=.7), .01); box(-W / 2, D - .33, 1.43, W / 2 - .9 if W > 3 else -.1, D - .1, 1.45, mat('#fff1d8', emit=9 * on))
            if on: light(0, D - 1.5, 2.45, 45, warm, .3)
            [cyl(rnd.uniform(-W / 2 + .3, W / 2 - 1), D - .3, .92, .92 + rnd.uniform(.12, .3), .05, .05, mat(rnd.choice(['#c4583c', '#d9b04a', '#e8e4da', '#48605a']), .3)) for _ in range(4)]
            if W > 4: box(-W * .25, 1.5, 0, W * .2, 2.2, .9, c, .01); box(-W * .27, 1.45, .9, W * .22, 2.25, .94, wd, .01)
        elif use == 'bath':
            box(-W / 2, D - .012, 0, W / 2, D, 2.0, mat('#cfdcdc', .15, .06, scale=60)); box(-.5, D - .5, .6, .5, D, .85, mat('#f0eeea', .2), .04); cyl(0, D - .02, 1.3, 1.31, .01, .01, mat('#ffffff')); box(-.4, D - .03, 1.15, .4, D - .012, 1.95, mat('#c8d2d6', .05, metal=.9))
            if on: light(0, D - .8, 2.2, 32, warm)
        else:
            x = rnd.uniform(-.2, .2) * W; w = min(1.5, W - .6); box(x - w / 2, D - .75, .7, x + w / 2, D - .1, .74, wd, .01); [box(x + s * (w / 2 - .05) - .02, D - .7, 0, x + s * (w / 2 - .05) + .02, D - .15, .7, wd) for s in (-1, 1)]; box(x - .3, D - .4, .85, x + .3, D - .37, 1.22, mat('#101214', .2, emit=0)); 
            if on: box(x - .28, D - .403, .87, x + .28, D - .4, 1.2, mat('#7fb0e8', emit=1.6))
            tablelamp(x + w / 2 - .2, D - .35, .74, on, warm); chair(x, D - 1.1, math.pi, cm); [box(x - w / 2 + (w * i / 2) , D - .22, 1.6, x - w / 2 + w * i / 2 + w / 2 - .06, D, 1.63, wd) for i in range(2)]; [box(x - w / 2 + .05 + i * .05, D - .2, 1.63, x - w / 2 + .09 + i * .05, D - .03, 1.63 + rnd.uniform(.18, .27), mat(rnd.choice(['#6b2d2a', '#2f4354', '#d5c8aa', '#3c4a36', '#8a6a3c']), .8)) for i in range(int(w / .055))]
            if W > 4: shelf(-W / 2 + .7 if x > 0 else W / 2 - .7, D, 1.1, 2.2, wd)
        if rnd.random() < .5 and on: box(-.2, D / 2 - .2, H - .07, .2, D / 2 + .2, H - .01, mat('#fff0d8', emit=4), .02); light(0, D / 2, H - .25, 30, warm, .2)
        # curtains and blinds, per room
        linen = rnd.choice(['#ece6da', '#e2dccf', '#d6cdbb', '#c9cfce', '#b79f84', '#8b8f8a', '#a7685a', '#6f8085']); k = rnd.random(); y = .14
        if k < .34:   # sheer all over, drapes at the ends
            if rnd.random() < .6: cloth(-W / 2, W / 2, .02, 2.6, y + .06, mat('#f1eee6', .95, trans=.45), 7 * n * 1.3, .03)
            a = rnd.uniform(.25, .5); m = mat(linen, .95, .05, scale=60, trans=.02); cloth(-W / 2, -W / 2 + a, .02, 2.62, y, m, 5); cloth(W / 2 - a, W / 2, .02, 2.62, y, m, 5)
        elif k < .56:   # half drawn
            a = rnd.uniform(.35, .7) * W; m = mat(linen, .95, .05, scale=60, trans=.03); s = rnd.random() < .5; cloth(-W / 2 if s else W / 2 - a, -W / 2 + a if s else W / 2, .02, 2.62, y, m, 9 * a / 1.6); cloth(W / 2 - .3 if s else -W / 2, W / 2 if s else -W / 2 + .3, .02, 2.62, y, m, 5)
        elif k < .74:   # roller blinds, each at its own height
            m = mat(rnd.choice(['#e4ded0', '#cfc6b2', '#9aa3a2', '#d9d6cf', '#b7a27f']), .95, .04, scale=80, trans=.04)
            for i in range(n):
                z = rnd.choice([.0, .7, 1.1, 1.4, 1.9, 2.2]); box(-W / 2 + i * cw + .05, y, z, -W / 2 + (i + 1) * cw - .05, y + .006, 2.6, m); box(-W / 2 + i * cw + .05, y - .01, z, -W / 2 + (i + 1) * cw - .05, y + .016, z + .025, mat('#8a857a', .5))
        elif k < .92:   # venetian blinds
            m = mat(rnd.choice(['#e8e5dd', '#d6cfbf', '#8a6b4a', '#b9bdbd']), .5)
            for i in range(n):
                z = rnd.choice([.0, .02, .5, 1.0, 1.5, 1.9]); venetian(-W / 2 + i * cw + .05, -W / 2 + (i + 1) * cw - .05, z, 2.6, y, m, rnd.uniform(.2, 1.15))
        for i in range(1, n): box(-W / 2 + i * cw - .03, .02, 0, -W / 2 + i * cw + .03, .05, 2.6, mat('#6a6862', .6)) if rnd.random() < .0 else None

    def office(n, on):
        W = n * cw; D = 7.5; H = 3.1; shell(W, D, H, rnd.choice(['#b7bcbd', '#c9c6bf', '#a5adb0', '#8f9aa2']), mat(rnd.choice(['#4c535a', '#5b5550', '#6a6f6c']), .95, .1, scale=20), .0, '#d9dbda'); wd = mat(rnd.choice(['#8c6f50', '#cfcac0', '#4a3c30']), .45, .15); L = COOL if rnd.random() < .7 else (1, .86, .66)
        for y in (1.6, 4.0, 6.2):
            for i in range(max(1, n)):
                x = -W / 2 + (i + .5) * cw; box(x - .6, y - .15, H - .03, x + .6, y + .15, H - .005, mat('#eef4ff', .5, emit=7 * on))
                if on: light(x, y, H - .35, 26, L, .4)
        if rnd.random() < .7:
            for y in (1.7, 4.2):
                for i in range(int(W / 1.7)):
                    x = -W / 2 + .95 + i * 1.7; box(x - .75, y - .35, .7, x + .75, y + .35, .74, wd, .008); box(x - .74, y + .34, .5, x + .74, y + .37, 1.15, mat('#7c878c', .95)); box(x - .28, y + .1, .86, x + .28, y + .13, 1.2, mat('#0e1012', .25)); chair(x + rnd.uniform(-.2, .2), y - .55, rnd.uniform(2.4, 3.8), mat('#23272b', .8))
                    if rnd.random() < .5 and on: box(x - .26, y + .097, .88, x + .26, y + .1, 1.18, mat('#9cc4ee', emit=1.3))
                    if rnd.random() < .12: person(x, y - .7, mat(rnd.choice(['#d5d8dc', '#39465a', '#7b8790']), .9), mat('#262a33', .9))
        else:
            box(-W * .32, 2.2, .72, W * .32, 3.4, .77, wd, .02); [chair(-W * .28 + i * .75, y, a, mat('#23272b', .8)) for i in range(int(W * .56 / .75)) for y, a in ((1.95, math.pi), (3.65, 0))]; box(-1, D - .06, 1.0, 1, D - .02, 2.1, mat('#0e1116', .2, emit=.0)); box(-W / 2 + .3, D - .5, 0, -W / 2 + 1.8, D, 1.1, wd)
        for i in range(n):
            if rnd.random() < .35: box(-W / 2 + i * cw + .2, D - .02, 0, -W / 2 + i * cw + 1.2, D - .01, 2.1, mat('#5a4a3a', .5))
        if rnd.random() < .6: plant(rnd.uniform(-.45, .45) * W, .8, 1.5)
        m = mat(rnd.choice(['#cfd1ce', '#b4b8b8', '#dcd8cc']), .6)
        for i in range(n * 2):
            if rnd.random() < .5: z = rnd.choice([.05, .9, 1.4, 1.9, 2.3]); venetian(-W / 2 + i * cw / 2 + .03, -W / 2 + (i + 1) * cw / 2 - .03, z, 2.8, .14, m, rnd.uniform(.2, 1.2))

    def shop(i, on):
        W = 2 * cw; D = 5; H = 3.3; use = ['clothes', 'books', 'bar', 'deco', 'pharmacy', 'bakery', 'surf', 'cafe', 'jewel', 'records', 'flowers', 'clothes2', 'grocer', 'barber', 'gallery', 'shoes'][i]; warm = COOL if use in ('pharmacy', 'jewel', 'barber') else (1, .82, .58)
        wall = {'clothes': '#d8cdbd', 'books': '#8c7358', 'bar': '#4a3a30', 'deco': '#b9c0b8', 'pharmacy': '#e4eae8', 'bakery': '#d9bf94', 'surf': '#7fb0ae', 'cafe': '#a88f72', 'jewel': '#3a4250', 'records': '#8b4a3c', 'flowers': '#c7d0bd', 'clothes2': '#e6dfd6', 'grocer': '#d2cba8', 'barber': '#dfe3e0', 'gallery': '#efece6', 'shoes': '#c2a489'}[use]
        shell(W, D, H, wall, mat(rnd.choice(['#8a6a48', '#a39a8c', '#5b4a3c', '#c9c2b5']), .35, .2, scale=5), .0, '#d9d5cc'); wd = mat(rnd.choice(['#6b4a30', '#9a7850', '#3c2c22', '#d5cfc4']), .45, .2, scale=6); blk = mat('#1d1d1f', .4)
        for x in (-2, -.7, .7, 2):
            for y in (.9, 2.6, 4.2):
                cyl(x, y, H - .12, H - .02, .06, .06, mat('#fff0d6', emit=14 * on), 12)
                if on: light(x, y, H - .3, 24, warm, .1)
        P = ['#8a3f3a', '#3b5468', '#d9cdb8', '#5c6b4c', '#c49a4e', '#26282c', '#a87868', '#e9e5dc', '#6d4b63', '#4f7f82']
        def rack(x, y, w):
            box(x - w / 2, y - .012, 1.55, x + w / 2, y + .012, 1.575, blk); [box(x + s * w / 2 - .012, y - .012, 0, x + s * w / 2 + .012, y + .012, 1.57, blk) for s in (-1, 1)]; a = x - w / 2 + .06
            while a < x + w / 2 - .06: c = mat(rnd.choice(P), .95, .1); box(a, y - .22, 1.5 - rnd.uniform(.65, 1.0), a + .03, y + .22, 1.5, c, .012); a += rnd.uniform(.045, .09)
        def dummy(x, y, c1, c2): cyl(x, y, 0, .03, .16, .16, blk); cyl(x, y, 0, .8, .012, .012, blk); cyl(x, y, .55, 1.0, .24, .15, mat(c2, .95, .1)); cyl(x, y, 1.0, 1.42, .14, .19, mat(c1, .95, .1)); ball(x, y, 1.43, .18, mat(c1, .95, .1), .45); cyl(x, y, 1.45, 1.58, .05, .045, mat('#e6ddd0', .5)); ball(x, y, 1.68, .1, mat('#e6ddd0', .5), 1.3)
        def wares(x, y, w, h, fill, step=.42, depth=.3):   # shelves with something on them
            box(x - w / 2, y - depth, 0, x + w / 2, y, .3, wd); n = int((h - .3) / step)
            for k in range(n + 1): box(x - w / 2, y - depth, .3 + k * step, x + w / 2, y, .325 + k * step, wd)
            for s in (-1, 1): box(x + s * w / 2 - .015, y - depth, 0, x + s * w / 2 + .015, y, h, wd)
            for k in range(n): fill(x - w / 2 + .05, x + w / 2 - .05, y - depth + .04, .325 + k * step, step)
        def bottles(x0, x1, y, z, h):
            a = x0
            while a < x1: c = mat(rnd.choice(['#4a6b3a', '#7a4a20', '#c9d4d2', '#a03a2c', '#2f4a5e', '#d0a040']), .15); q = rnd.uniform(.2, .3); cyl(a, y + .06, z, z + q * .65, .035, .035, c, 10); cyl(a, y + .06, z + q * .65, z + q, .033, .012, c, 10); a += rnd.uniform(.08, .13)
        def boxes(x0, x1, y, z, h):
            a = x0
            while a < x1 - .05: w = rnd.uniform(.06, .2); q = rnd.uniform(.1, h - .1); c = mat(rnd.choice(P + ['#f1efe9', '#f1efe9']), .5); m_ = rnd.randint(1, 3); [box(a, y + .02 + j * .002, z, min(a + w, x1), y + .2, z + q, c) for j in (0,)]; box(a + w * .15, y + .017, z + q * .3, min(a + w * .85, x1), y + .02, z + q * .7, mat(rnd.choice(P), .5)); a += w + .012
        def books(x0, x1, y, z, h):
            a = x0
            while a < x1: t = rnd.uniform(.02, .055); box(a, y, z, a + t, y + .2, z + rnd.uniform(.2, .32), mat(rnd.choice(P), .8)); a += t + .003
        def breads(x0, x1, y, z, h):
            a = x0
            while a < x1: o = ball(a, y + .1, z + .06, .075, mat(rnd.choice(['#b9772f', '#8f5522', '#d2a05a']), .8, .3, scale=30), .7); o.scale.x *= rnd.uniform(.9, 1.6); a += .2
        def shoes(x0, x1, y, z, h):
            a = x0 + .08
            while a < x1 - .05:
                c = mat(rnd.choice(P), .5)
                for q in (0, .1): box(a + q - .035, y, z, a + q + .035, y + .24, z + .07, c, .03); box(a + q - .035, y + .12, z + .03, a + q + .035, y + .24, z + .13, c, .03)
                a += .33
        def pots(x0, x1, y, z, h):
            a = x0 + .08
            while a < x1 - .05: c = mat(rnd.choice(['#d8d2c4', '#7f9a98', '#b8704a', '#3c4a52', '#c8a860']), .35); r = rnd.uniform(.05, .09); q = rnd.uniform(.1, .28); cyl(a, y + .1, z, z + q * .5, r * .6, r, c); cyl(a, y + .1, z + q * .5, z + q, r, r * .5, c); a += rnd.uniform(.2, .34)
        def counter(x, y, w, top='#d8d0c2'): box(x - w / 2, y - .3, 0, x + w / 2, y + .3, 1.0, wd, .01); box(x - w / 2 - .04, y - .34, 1.0, x + w / 2 + .04, y + .34, 1.05, mat(top, .25), .01)
        def show(y0=.25, y1=.8, h=.35): box(-W / 2 + .1, y0, 0, W / 2 - 1.5, y1, h, wd, .01)      # the platform behind the glass (the door is on the right)
        if use.startswith('clothes'): show(); [dummy(x, .55, rnd.choice(P), rnd.choice(P)) for x in (-2.3, -1.4, -.5)]; [rack(x, 2.4 + .8 * q, 1.7) for q, x in enumerate((-1.6, .6))]; wares(0, D, 4.6, 2.3, books if False else boxes); picture(2.2, D, 1.9, .9, 1.2)
        elif use == 'books': show(); wares(0, D, W - .4, 2.6, books, .38); [wares(x, 3.4, 1.6, 1.4, books, .36) for x in (-1.6, .7)]; [box(-2.5 + i * .4, .35, .35, -2.22 + i * .4, .4, .35 + rnd.uniform(.3, .42), mat(rnd.choice(P), .6)) for i in range(8)]
        elif use == 'bar': counter(-.6, 3.6, 4.2, '#6b4226'); wares(-.6, D, 4.2, 2.6, bottles, .42); [(cyl(-2.3 + i * .7, 2.9, 0, .72, .02, .02, blk), cyl(-2.3 + i * .7, 2.9, .72, .78, .17, .17, mat('#7a3228', .6))) for i in range(6)]; [(cyl(-2 + i * 1.2, 3.4, 2.2, 2.42, .13, .04, mat('#d08a3a', .4, emit=1.2 * on)), light(-2 + i * 1.2, 3.4, 2.1, 9, warm) if on else None) for i in range(4)]; [person(-1.6 + i * 1.9, 2.75, mat(rnd.choice(P), .9), mat('#2a2f3a', .9)) for i in range(2)]
        elif use == 'deco': show(.3, 1.4, .12); sofa(-1.6, 1.0, 1.9, mat('#5f7a78', .95, .08)); plant(-2.7, .8, 1.5); lampstand(-.35, 1.2, on, warm); [picture(-2 + i * 1.2, D, 1.8, .9, 1.1) for i in range(4)]; wares(1.9, D, 1.4, 2.2, pots); chair(.4, 1.6, 2.6, mat('#a5673f', .8))
        elif use == 'pharmacy': wares(0, D, W - .4, 2.6, boxes, .36); counter(-.4, 3.7, 3, '#eef0ee'); [wares(x, 2.2, 1.5, 1.3, boxes, .32) for x in (-1.9, .2)]; show(.25, .6, .5); [box(-2.5 + i * .5, .3, .5, -2.2 + i * .5, .42, .5 + rnd.uniform(.2, .5), mat(rnd.choice(['#3f8f6a', '#e9eeec', '#5a9ab8', '#e2c04a']), .5)) for i in range(7)]; person(-.3, 4.1, mat('#eef0f0', .9), mat('#2a2f3a', .9)); box(1.9, D - .06, 2.0, 2.5, D - .02, 2.6, mat('#2fae6a', emit=2 * on + .1)); 
        elif use == 'bakery': wares(-.6, D, 4.4, 2.2, breads, .42); counter(-.6, 3.5, 4.2, '#c9a878'); show(.25, .75, .6); [breads(-2.5, .8, .3 + q * .2, .62, .3) for q in (0, 1)]; person(-.6, 4.1, mat('#f0ece2', .9), mat('#2a2f3a', .9)); picture(2.2, D, 1.9, .9, 1.1)
        elif use == 'surf':
            show(.3, .8, .15)
            for i in range(6): o = ball(0, 0, 0, 1, mat(rnd.choice(['#f0ede4', '#e0a040', '#4a98a8', '#d0604a', '#f0ede4', '#80a860']), .25)); o.scale = (.26, .035, 1.0); o.location = (-2.5 + i * .55, .6, 1.17); o.rotation_euler = (.08, rnd.uniform(-.05, .05), 0)
            rack(-1.4, 2.6, 2); rack(.9, 3.2, 1.6); wares(0, D, 4.8, 2.3, boxes)
        elif use == 'cafe': counter(-.6, 3.8, 4, '#3c2c22'); wares(-.6, D, 4.0, 2.3, pots); [(cyl(x, y, 0, .72, .03, .03, blk), cyl(x, y, .72, .75, .34, .34, wd), chair(x - .55, y, math.pi / 2, mat('#7a4f34', .7)), chair(x + .55, y, -math.pi / 2, mat('#7a4f34', .7))) for x, y in ((-2, 1.1), (-.2, 1.2), (-1.1, 2.4))]; [person(x, y, mat(rnd.choice(P), .9), mat('#2a2f3a', .9)) for x, y in ((-.6, 4.2), (.9, 2.9))]; [(cyl(-2 + i * 1.3, 1.6, 2.3, 2.5, .2, .06, mat('#c9a05a', .4, emit=1.0 * on)), light(-2 + i * 1.3, 1.6, 2.2, 10, warm) if on else None) for i in range(3)]
        elif use == 'jewel': show(.25, .8, .8); [(box(-2.4 + i * .55, .4, .8, -2.1 + i * .55, .65, .8 + .1 + .1 * (i % 3), mat('#1c2230', .9), .01), ball(-2.25 + i * .55, .5, .96 + .1 * (i % 3), .035, mat('#e6c25a', .1, metal=1))) for i in range(7)]; [wares(x, D, 1.6, 2.2, pots, .5) for x in (-1.8, .2)]; counter(-.5, 3.4, 3.4, '#aebccb'); person(0, 4, mat('#23262e', .9), mat('#23262e', .9))
        elif use == 'records': [box(-2.6 + i * .42, D - .03, 1.2 + r * .42, -2.24 + i * .42, D - .005, 1.56 + r * .42, mat(rnd.choice(P), .5, .4, scale=5)) for i in range(12) for r in range(3)]; [(box(x - .8, 2.3 + q, .5, x + .8, 2.9 + q, .85, wd), [box(x - .75 + j * .05, 2.35 + q, .7, x - .74 + j * .05, 2.85 + q, 1.02, mat(rnd.choice(P), .5)) for j in range(30)]) for x, q in ((-1.6, 0), (.4, .3))]; show(); [box(-2.5 + i * .5, .45, .35, -2.15 + i * .5, .47, .7, mat(rnd.choice(P), .5, .4, scale=5)) for i in range(7)]
        elif use == 'flowers':
            show(.25, .9, .3); [plant(-2.4 + i * .5, .55 + .25 * (i % 2), rnd.uniform(.6, 1.1), .7) for i in range(7)]; wares(0, D, 4.6, 2.0, pots)
            for i in range(90): ball(rnd.uniform(-2.6, .9), rnd.uniform(.3, .9), rnd.uniform(.75, 1.35), rnd.uniform(.03, .06), mat(rnd.choice(['#d06a80', '#e6c050', '#f0ece4', '#b04a40', '#a080b8', '#e08a4a']), .8))
            [plant(x, 2.6, 1.7) for x in (-2, 0, 1.8)]; counter(.8, 3.8, 1.8)
        elif use == 'grocer':
            wares(0, D, W - .4, 2.4, boxes, .4)
            for r_ in range(3):
                for c in range(5): x, y, z = -2.5 + c * .68, .35 + r_ * .45, .45 + r_ * .22; box(x, y, z - .2, x + .62, y + .42, z, wd); col = rnd.choice(['#c8502c', '#d9a02e', '#5f8a34', '#a83030', '#d8c860', '#7a4a78']); [ball(x + .08 + .115 * a, y + .08 + .12 * b, z + .03, .058, mat(col, .4)) for a in range(5) for b in range(3)]
            wares(1.2, 3.3, 1.4, 1.4, boxes, .32)
        elif use == 'barber': [(box(-2.2 + i * 1.5, D - .03, 1.1, -1.3 + i * 1.5, D - .01, 2.1, mat('#c8d2d6', .05, metal=.9)), box(-2.3 + i * 1.5, D - .3, .85, -1.2 + i * 1.5, D, .9, wd), box(-2.0 + i * 1.5, D - 1.3, .45, -1.5 + i * 1.5, D - .8, .6, mat('#7a2a24', .4), .04), box(-2.0 + i * 1.5, D - 1.35, .6, -1.5 + i * 1.5, D - 1.25, 1.25, mat('#7a2a24', .4), .04), cyl(-1.75 + i * 1.5, D - 1.05, 0, .45, .12, .06, mat('#b8bcbe', .2, metal=1))) for i in range(3)]; [chair(-2.4 + i * .6, .7, math.pi, mat('#2c2c2e', .6)) for i in range(5)]; person(-1.1, D - 1.2, mat('#eef0f0', .9), mat('#2a2f3a', .9))
        elif use == 'gallery': [picture(-2.1 + i * 1.5, D, 1.7, 1.1, 1.3) for i in range(3)]; [(box(x - .2, y - .2, 0, x + .2, y + .2, 1.0, mat('#f0eee9', .7)), ball(x, y, 1.2, .2, mat(c, .3), 1.2)) for x, y, c in ((-2.1, .9, '#8a5a3a'), (-.8, 1.6, '#30343a'), (.6, 1.0, '#b8a888'))]; person(-.2, 3.4, mat('#26282c', .9), mat('#26282c', .9))
        else: show(); shoes(-2.6, .9, .35, .36, .3); wares(0, D, W - .4, 2.4, shoes, .36); box(-1.5, 2.4, 0, .5, 2.9, .45, mat('#8a5a40', .8), .05); wares(-2.2, 3.4, 1.2, 1.4, shoes, .34)

    n_ = 0
    for r, row in enumerate(GROUPS[kind]):
        for i, n in enumerate(row):
            seed = {'home': 100, 'office': 200, 'shops': 300}[kind] + r * 10 + i; rnd.seed(seed); lit = rnd.random() < {'home': .62, 'office': .5, 'shops': 1}[kind]
            if kind == 'home': lit = (r * 3 + i) % 5 not in (1, 3)
            if kind == 'office': lit = (r + i) % 2 == 0
            for night in (0, 1):
                for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
                rnd.seed(seed * 7); on = 1 if night and lit else 0
                if kind == 'home': home(n, on)
                elif kind == 'office': office(n, on)
                else: shop(r * 4 + i, on)
                bg.inputs[0].default_value = (.80, .88, 1, 1) if not night else (.10, .16, .30, 1); bg.inputs[1].default_value = .85 if not night else (.6 if kind == 'shops' else .11)
                if night and kind == 'shops': [light(x, -.25, 2.9, 34, (1, .85, .66), .1) for x in (-2, 0, 2)]   # spots over the display
                if not night:   # a little light deeper in, as real rooms have from their other windows
                    light(0, 2.4, 1.5, {'home': 8, 'office': 22, 'shops': 50}[kind] * max(1, n * .6), (1, .93, .84), .9)
                Dc = 9; W, H = n * cw, ch; ey = {'home': 1.0, 'office': .9, 'shops': 1.55}[kind]; cam = bpy.data.cameras.new('c'); co = bpy.data.objects.new('c', cam); sc.collection.objects.link(co); sc.camera = co; co.location = (0, -Dc, ey); co.rotation_euler = (math.pi / 2, 0, 0); cam.sensor_fit = 'HORIZONTAL'; cam.sensor_width = 36; cam.lens = 36 * Dc / W; cam.shift_y = (H / 2 - ey) / W
                px = PX[kind]; sc.render.resolution_x, sc.render.resolution_y = n * px, px; sc.render.pixel_aspect_x = 1; sc.render.pixel_aspect_y = (H / W) * n; sc.view_settings.exposure = ({'home': .35, 'office': .3, 'shops': .9}[kind] if not night else {'home': .2, 'office': -.4, 'shops': -.3}[kind]); sc.render.filepath = f'{out}/{r}_{i}_{"n" if night else "d"}.png'; bpy.ops.render.render(write_still=True); n_ += 1
    print('ROOMS', kind, n_)
if '--' in sys.argv: blender(sys.argv[sys.argv.index('--') + 1])
elif __name__ == '__main__': main()
