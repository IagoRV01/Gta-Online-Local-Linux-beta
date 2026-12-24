# blender -b -P tools_catalog.py -- <names.txt> <out prefix> : contact sheets of the game's props (10 x 7 a sheet) with names and sizes in <prefix>N.json
import sys, os; sys.argv = sys.argv[:sys.argv.index('--') + 1] + ['debug/none.json', '1920', '1500', '20'] + sys.argv[sys.argv.index('--') + 1:]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tools_preview.py'), encoding='utf8').read().split("cam = bpy.data.cameras.new('c')")[0]
A = sys.argv[-2:]; open('debug/none.json', 'w').write('[]')
exec(compile(src, os.path.abspath(__file__), 'exec')); NIGHT = False
names = [l.strip() for l in open(A[0]) if l.strip()]; names = [n for n in names if any(n in p[0]['models'] for p in packs.values())]
bpy.context.preferences; w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.8, .85, .95, 1); w.node_tree.nodes['Background'].inputs[1].default_value = 1
d = bpy.data.lights.new('s', 'SUN'); d.energy = 3; o = bpy.data.objects.new('s', d); o.rotation_euler = (.7, .2, .5); sc.collection.objects.link(o)
cam = bpy.data.cameras.new('c'); cam.type = 'ORTHO'; cam.ortho_scale = 10; co = bpy.data.objects.new('c', cam); co.location = (5, -50, 3.905); co.rotation_euler = (math.pi / 2, 0, 0); cam.clip_end = 200; sc.collection.objects.link(co); sc.camera = co; sc.cycles.max_bounces = 3; sc.view_settings.view_transform = 'Standard'
for s in range(0, len(names), 70):
    obs, info = [], []
    for k, n in enumerate(names[s:s + 70]):
        me = mesh(n)
        if me is None: info.append([n, 0, 0, 0]); continue
        c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', c); c = c.reshape(-1, 3); mn, mx = c.min(0), c.max(0); q = (mx + mn) / 2; sz = mx - mn
        R3 = Matrix.Rotation(math.radians(22), 4, 'X') @ Matrix.Rotation(math.radians(35), 4, 'Z'); m3 = np.array(R3.to_3x3()); p = (c - q) @ m3.T; e = max(np.ptp(p[:, 0]) / .94, np.ptp(p[:, 2]) / .9, 1e-3); f = 1 / e
        ob = bpy.data.objects.new(n, me); ob.matrix_world = Matrix.Translation((k % 10 + .5, 0, 7.3 - k // 10 * 1.116)) @ Matrix.Scale(f, 4) @ R3 @ Matrix.Translation(-Vector(q)); sc.collection.objects.link(ob); obs.append(ob); info.append([n] + [round(float(v), 2) for v in sz])
    sc.render.filepath = f'{R}/{A[1]}{s // 70}.jpg'; bpy.ops.render.render(write_still=True); json.dump(info, open(f'{R}/{A[1]}{s // 70}.json', 'w'))
    for ob in obs: bpy.data.objects.remove(ob)
