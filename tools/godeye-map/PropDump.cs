
using System.Text.Json;
using CodeWalker.GameFiles;
using CodeWalker.Utils;
using Vector3 = SharpDX.Vector3;

// propdump <gta> propdump <names.txt> <out dir> [box=x0,y0,x1,y1[,z0,z1]] [packs / overlay dirs]
// The game models named in the list (and, with a box, every full-detail model placed in it) as plain meshes with their
// diffuse textures, for looking at a map project outside the game (IslandBuilder's Blender previews).
//   meshes.bin   float32 position(3) normal(3) uv(2), then uint32 indices, per part
//   meshes.json  name -> parts { tex, kind, v (first float), nv, i (first index byte), ni }, ents = placed models of the box
//   tex/<hash>.dds
static partial class Map3D
{
    // grassinfo <map name part> : the grass instance lists of the game's maps
    public static int GrassInfo(string gta, string part)
    {
        var ix = Scan(gta, new string[0]); int n = 0;
        foreach (var (name, fe) in ix.Ymaps.Where(k => k.Key.Contains(part)))
        {
            YmapFile y; try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
            if (y?.GrassInstanceBatches == null || y.GrassInstanceBatches.Length == 0) continue;
            var c = y._CMapData; Console.WriteLine($"{name} flags {c.flags} content {c.contentFlags} ents {y.AllEntities?.Length ?? 0} physdict {y.physicsDictionaries?.Length ?? 0} ext {c.entitiesExtentsMin} {c.entitiesExtentsMax} str {c.streamingExtentsMin} {c.streamingExtentsMax} batches {y.GrassInstanceBatches.Length}");
            foreach (var b in y.GrassInstanceBatches.Take(12)) { var q = b.Batch; var i = b.Instances?.FirstOrDefault() ?? default; ix.Archetypes.TryGetValue(q.archetypeName, out var at); Console.WriteLine($"  {at?.Name ?? q.archetypeName.Hash.ToString()} scale {q.ScaleRange} lod {q.lodDist} fade {q.LodFadeStartDist} inst {q.LodInstFadeRange} orient {q.OrientToTerrain} n {b.Instances?.Length} box {b.AABBMin} {b.AABBMax} | nx {i.NormalX} ny {i.NormalY} col {i.Color.b0},{i.Color.b1},{i.Color.b2} s {i.Scale} ao {i.Ao}"); }
            if (++n > 14) break;
        }
        return 0;
    }
    // propshaders <hashes or names.txt> : the shaders of each model, T = samples a tint palette (in the vertex shader), F = fragment, C = cloth
    public static int PropShaders(string gta, string namesFile)
    {
        var ix = Scan(gta, new string[0]); foreach (var p in new[] { "TintPaletteSampler" }) JenkIndex.Ensure(p.ToLowerInvariant());
        foreach (var l in File.ReadAllLines(namesFile).Select(l => l.Trim()).Where(l => l != "").Distinct())
        {
            uint h = uint.TryParse(l, out uint q) ? q : JenkHash.GenHash(l.ToLowerInvariant()); var ds = new List<DrawableBase>(); string fl = "";
            try
            {
                if (ix.Ydrs.TryGetValue(h, out var fe)) ds.Add(RpfFile.GetFile<YdrFile>(fe).Drawable);
                else if (ix.Yfts.TryGetValue(h, out fe)) { var f = RpfFile.GetFile<YftFile>(fe).Fragment; fl += "F"; if (f.Drawable != null) ds.Add(f.Drawable); if (f.DrawableCloth != null) { ds.Add(f.DrawableCloth); fl += "C"; } }
                else if (ix.Archetypes.TryGetValue(h, out var at)) { var dd = at.DrawableDict; YddFile y = null; if (dd != 0 && ix.Ydds.TryGetValue(dd, out fe)) y = RpfFile.GetFile<YddFile>(fe); if (y?.Dict != null && y.Dict.TryGetValue(h, out var dr)) { ds.Add(dr); fl += "D"; } else { Console.WriteLine($"{l} NOT FOUND in dictionary {dd}"); continue; } } else { Console.WriteLine($"{l} MISSING"); continue; }
            }
            catch (Exception e) { Console.WriteLine($"{l} error {e.Message}"); continue; }
            var sh = ds.Where(d => d.ShaderGroup?.Shaders?.data_items != null).SelectMany(d => d.ShaderGroup.Shaders.data_items).ToList(); if (sh.Any(s => s.ParametersList?.Hashes?.Any(p => (uint)p == (uint)ShaderParamNames.TintPaletteSampler) == true)) fl += "T";
            Console.WriteLine($"{l} [{fl}] {string.Join(",", sh.Select(s => ShaderNames.TryGetValue(s.Name.Hash, out var nm) ? nm : s.Name.ToString()).Distinct())}");
        }
        return 0;
    }
    public static int PropDump(string gta, string namesFile, string outDir, string[] args)
    {
        var I = System.Globalization.CultureInfo.InvariantCulture;
        float[] box = null; var extra = new List<string>();
        foreach (var a in args) if (a.StartsWith("box=")) box = a[4..].Split(',').Select(v => float.Parse(v, I)).ToArray(); else extra.Add(a);
        var ix = Scan(gta, extra.ToArray());
        Directory.CreateDirectory(Path.Combine(outDir, "tex"));
        var names = File.ReadAllLines(namesFile).Select(l => l.Trim().ToLowerInvariant()).Where(l => l != "").Distinct().ToDictionary(n => (uint)JenkHash.GenHash(n), n => n);
        var ents = new List<object>();
        if (box != null)
        {
            foreach (var (name, fe) in ix.Ymaps)
            {
                try
                {
                    if (name.StartsWith("prologue") || name.StartsWith("plg_")) continue;
                    YmapFile y;
                    if (ix.Loose.TryGetValue(name, out var loose)) { y = new YmapFile(); y.Load(File.ReadAllBytes(loose)); }
                    else y = RpfFile.GetFile<YmapFile>(fe);
                    if (y?.AllEntities == null || !DrawYmap(y, name, ix.Ours.Contains(name))) continue;
                    foreach (var en in y.AllEntities)
                    {
                        var lod = en._CEntityDef.lodLevel;
                        if (lod != rage__eLodType.LODTYPES_DEPTH_HD && lod != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                        uint arch = en._CEntityDef.archetypeName;
                        if (!ix.Archetypes.TryGetValue(arch, out var at)) continue;
                        var c = en.Position + Vector3.Transform(at.BSCenter * en.Scale, en.Orientation); float r = at.BSRadius * Math.Max(en.Scale.X, en.Scale.Z);
                        if (c.X + r < box[0] || c.X - r > box[2] || c.Y + r < box[1] || c.Y - r > box[3]) continue;
                        if (box.Length > 5 && (c.Z + r < box[4] || c.Z - r > box[5])) continue;
                        if (en.Position.Z < Clearing.Sunk) continue;
                        if (!names.ContainsKey(arch)) names[arch] = at.Name?.ToLowerInvariant() ?? arch.ToString("x8");
                        var p = en.Position; var q = en.Orientation; var s = en.Scale;
                        ents.Add(new object[] { names[arch], p.X, p.Y, p.Z, q.X, q.Y, q.Z, q.W, s.X, s.Z, name });
                    }
                }
                catch { }
            }
            Console.WriteLine($"{ents.Count} placed models in the box, {names.Count} archetypes");
        }
        var textures = new Dictionary<string, (uint tex, uint txd, DrawableBase d)>();
        var outp = new Dictionary<string, object>(); var missing = new List<string>();
        long at0 = 0;
        using (var f = new BinaryWriter(File.Create(Path.Combine(outDir, "meshes.bin"))))
            foreach (var (h, n) in names)
            {
                List<Mesh> ms = null;
                try { ms = LoadMeshes(ix, h, textures); } catch { }
                if (ms == null || ms.Count == 0)
                {
                    try { if (ix.Yfts.TryGetValue(h, out var fe)) { var yf = RpfFile.GetFile<YftFile>(fe); ix.Archetypes.TryGetValue(h, out var ar); if (yf?.Fragment != null) ms = FragmentMeshes(yf.Fragment, ar?.TextureDict ?? h, textures); } } catch { }
                }
                if (ms == null || ms.Count == 0) { missing.Add(n); continue; }
                var parts = new List<object>();
                foreach (var m in ms)
                {
                    long v = at0;
                    for (int i = 0; i < m.P.Length; i++) { f.Write(m.P[i].X); f.Write(m.P[i].Y); f.Write(m.P[i].Z); f.Write(m.N[i].X); f.Write(m.N[i].Y); f.Write(m.N[i].Z); f.Write(m.U[i].X); f.Write(m.U[i].Y); }
                    at0 += m.P.Length * 32L; long io = at0;
                    foreach (int i in m.I) f.Write((uint)i);
                    at0 += m.I.Length * 4L;
                    parts.Add(new { tex = m.Tex, kind = m.Kind, v, nv = m.P.Length, i = io, ni = m.I.Length });
                }
                ix.Archetypes.TryGetValue(h, out var arc);
                outp[n] = new { parts, mn = arc == null ? null : new[] { arc.BBMin.X, arc.BBMin.Y, arc.BBMin.Z }, mx = arc == null ? null : new[] { arc.BBMax.X, arc.BBMax.Y, arc.BBMax.Z } };
            }
        int nt = 0;
        foreach (var (key, (tex, txd, d)) in textures)
        {
            string path = Path.Combine(outDir, "tex", key + ".dds");
            if (File.Exists(path)) { nt++; continue; }
            try { var t = FindTexture(ix, tex, txd, d); if (t != null) { File.WriteAllBytes(path, DDSIO.GetDDSFile(t)); nt++; } } catch { }
        }
        File.WriteAllText(Path.Combine(outDir, "meshes.json"), JsonSerializer.Serialize(new { models = outp, ents, missing }));
        Console.WriteLine($"{outp.Count} models ({at0 >> 20} MB), {nt}/{textures.Count} textures, missing: {string.Join(" ", missing)}");
        return 0;
    }

    // texdump <gta> texdump <ytd name regex> <out dir|-> [min px] : the textures of the dictionaries whose name matches ("-" only lists them)
    public static int TexDump(string gta, string rx, string outDir, int min)
    {
        var re = new System.Text.RegularExpressions.Regex(rx); int n = 0; var seen = new HashSet<string>();
        if (outDir != "-") Directory.CreateDirectory(outDir);
        foreach (var rel in GameRpfs(gta))
        {
            RpfFile rpf; try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry fe || !fe.NameLower.EndsWith(".ytd") || !re.IsMatch(fe.NameLower)) continue;
                YtdFile y; try { y = RpfFile.GetFile<YtdFile>(fe); } catch { continue; }
                var list = y?.TextureDict?.Textures?.data_items; if (list == null) continue;
                var line = new List<string>();
                foreach (var t in list)
                {
                    if (t == null || Math.Max(t.Width, t.Height) < min) continue;
                    line.Add($"{t.Name}:{t.Width}x{t.Height}");
                    if (outDir != "-" && seen.Add(t.Name.ToLowerInvariant())) try { File.WriteAllBytes(Path.Combine(outDir, t.Name.ToLowerInvariant() + ".dds"), DDSIO.GetDDSFile(t)); n++; } catch { }
                }
                if (line.Count > 0) Console.WriteLine(fe.NameLower + " | " + string.Join(" ", line));
            }
        }
        Console.WriteLine($"{n} textures"); return 0;
    }
}
