// The whole build as plain meshes for looking at it outside the game (tools_preview.py renders it in Blender):
//   build <island.json> <outDir> preview   writes <outDir>/scene.bin + scene.json and stops before the conversion
// scene.bin: per part 18 float32 per vertex (position, normal, uv0, uv1, colour0, colour1; colours 0..1) then uint32 indices.
using System.Text.Json;
static partial class Build
{
    static void WritePreview(string outDir)
    {
        Directory.CreateDirectory(outDir);
        var models = new Dictionary<string, object>(); long at = 0;
        using (var fs = new BufferedStream(File.Create(Path.Combine(outDir, "scene.bin")), 1 << 20))
        using (var w = new BinaryWriter(fs))
            foreach (var md in Models)
            {
                var parts = new List<object>();
                foreach (var p in md.Parts)
                {
                    if (p.Idx.Count == 0) continue;
                    long v = at;
                    foreach (var q in p.Verts)
                    {
                        foreach (double d in new[] { q.X, q.Y, q.Z, q.NX, q.NY, q.NZ, q.U0, q.V0, q.U1, q.V1 }) w.Write((float)d);
                        foreach (int c in p.Tpl == "kem" && q.C0[2] != 70 ? new[] { 255, 255, 255, 255 } : q.C0) w.Write(c / 255f);   // (as the build: glowing things glow in full unless they say 70)
                        foreach (int c in q.C1) w.Write(c / 255f);
                    }
                    at += p.Verts.Count * 72L; long i = at;
                    foreach (int k in p.Idx) w.Write((uint)k);
                    at += p.Idx.Count * 4L;
                    parts.Add(new { tpl = p.Tpl, tex = p.Tex, v, nv = p.Verts.Count, i, ni = p.Idx.Count });
                }
                models[md.Name] = new { parts, time = md.TimeFlags, lights = md.Lights.Select(l => new object[] { l.X, l.Y, l.Z, l.DX, l.DY, l.DZ, l.R, l.G, l.B, l.Intensity, l.Falloff, l.Outer, l.Point, l.Hours }) };
            }
        var o = new
        {
            models,
            ents = Ents.Select(e => new object[] { e.arch, e.x, e.y, e.z, e.yaw }),
            lods = Ents.Select(e => e.lod),          // same order as ents (zfight: from how far a thing is seen)
            mlos = Mlos.ToDictionary(m => m.Name, m => new
            {
                rooms = m.Rooms.Select(r => new object[] { r.Name, r.Min, r.Max, r.Tc }),
                ents = m.Ents.Select(e => new object[] { e.Arch, e.X, e.Y, e.Z, e.Yaw, e.Room, e.Set }),
                portals = m.Portals.Select(p => new object[] { p.From, p.To, p.C.Select(c => new[] { c.x, c.y, c.z }) }),
            }),
            places = Placements.Select(p => new object[] { p.Ipl, p.Arch, p.X, p.Y, p.Z, p.Yaw }),
        };
        File.WriteAllText(Path.Combine(outDir, "scene.json"), JsonSerializer.Serialize(o));
        Console.WriteLine($"preview: {models.Count} models, {at >> 20} MB");
        // colls.bin: what stops you, as triangles in the world (9 float32 each), for scripts/villa_check.py
        using var ct = new BinaryWriter(new BufferedStream(File.Create(Path.Combine(outDir, "colls.bin")), 1 << 20));
        foreach (var c in Colls.Values)
            foreach (var t in c.Tris)
                foreach (int k in new[] { t.Item1, t.Item2, t.Item3 })
                    foreach (double d in new[] { c.Vs[k].Item1, c.Vs[k].Item2, c.Vs[k].Item3 }) ct.Write((float)d);
    }
}
