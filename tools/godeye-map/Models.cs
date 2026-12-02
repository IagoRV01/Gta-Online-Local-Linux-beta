using System.Text;
using System.Text.Json;
using System.Xml.Linq;
using CodeWalker.GameFiles;
using SharpDX;

// GodEye's players as they are (2026-12-02): the game's own vehicle models and the players' freemode characters, for
// the 3D map. Written into godeye/data/models/ on the player's own PC, never shipped.
//   veh/<model hash>.bin    a vehicle in the tile format (Map3DExport.cs: "GEM1"), in the model's own space (metres,
//                           y forward, z up); paint batches are kind "paint1" (primary colour) / "paint2" (secondary)
//   veh/<model hash>.tex    its textures (a "GET1" pack, at most 256 px)
//   veh/index.json          model hash -> name, size
static partial class Map3D
{
    const int TexModel = 256;

    // ---- the vehicles the game knows: every vehicles.meta (base, DLC packs, add-ons in mods/) and their texture parents
    static List<(string model, string txd)> VehicleList(Index ix, string gta, out Dictionary<string, string> txdParents)
    {
        var list = new Dictionary<string, string>();
        txdParents = new();
        foreach (var rel in GameRpfs(gta))
        {
            RpfFile rpf;
            try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry fe || fe.NameLower != "vehicles.meta") continue;
                try
                {
                    var xml = XDocument.Parse(Encoding.UTF8.GetString(fe.File.ExtractFile(fe)).TrimStart('﻿'));
                    foreach (var it in xml.Descendants("InitDatas").Elements("Item"))
                    {
                        string m = it.Element("modelName")?.Value?.Trim().ToLowerInvariant(), t = it.Element("txdName")?.Value?.Trim().ToLowerInvariant();
                        if (!string.IsNullOrEmpty(m)) list[m] = string.IsNullOrEmpty(t) ? m : t;
                    }
                    foreach (var it in xml.Descendants("txdRelationships").Elements("Item"))
                    {
                        string p = it.Element("parent")?.Value?.Trim().ToLowerInvariant(), c = it.Element("child")?.Value?.Trim().ToLowerInvariant();
                        if (!string.IsNullOrEmpty(p) && !string.IsNullOrEmpty(c)) txdParents[c] = p;
                    }
                }
                catch (Exception ex) { Console.Error.WriteLine(fe.Path + ": " + ex.Message); }
            }
        }
        return list.Select(kv => (kv.Key, kv.Value)).OrderBy(x => x.Key).ToList();
    }

    // ---- one fragment (a vehicle) as meshes in its own space: the body (each part at its bone), the physics children
    // (doors, bonnet...) at their frag transforms, the wheels on every wheel bone (right ones turned round)
    static readonly ushort[] FrontWheels = { 27922, 26418 }, RearWheels = { 29921, 29922, 29923, 27902, 5857, 5858, 5859, 26398 };
    static readonly ushort[] RightWheels = { 26418, 5857, 5858, 5859, 26398 };

    static List<Mesh> FragmentMeshes(FragType f, uint txd, Dictionary<string, (uint, uint, DrawableBase)> textures)
    {
        var outList = new List<Mesh>();
        if (f?.Drawable == null) return outList;
        AddDrawable(f.Drawable, Matrix.Identity, txd, textures, outList, f);
        var pl1 = f.PhysicsLODGroup?.PhysicsLOD1;
        var kids = pl1?.Children?.data_items;
        if (kids == null) return outList;
        var fragX = pl1.FragTransforms?.Matrices;
        var offset = pl1.PositionOffset;
        FragDrawable wheelF = null, wheelR = null;
        foreach (var k in kids)
        {
            if (k.Drawable1?.AllModels?.Length > 0)
            {
                if (FrontWheels.Contains(k.BoneTag)) wheelF ??= k.Drawable1;
                else if (RearWheels.Contains(k.BoneTag)) wheelR ??= k.Drawable1;
            }
        }
        for (int i = 0; i < kids.Length; i++)
        {
            var k = kids[i];
            Matrix m = fragX != null && i < fragX.Length ? fragX[i] : Matrix.Identity;
            m.Row4 += new Vector4(offset, 0);
            bool wheel = FrontWheels.Contains(k.BoneTag) || RearWheels.Contains(k.BoneTag);
            if (wheel && RightWheels.Contains(k.BoneTag))
            {   // the right side shows the left wheel turned round
                m.M11 = -1; m.M12 = 0; m.M13 = 0; m.M21 = 0; m.M22 = 1; m.M23 = 0; m.M31 = 0; m.M32 = 0; m.M33 = -1;
            }
            var d = k.Drawable1;
            if (wheel && (d == null || (d.AllModels?.Length ?? 0) == 0)) d = FrontWheels.Contains(k.BoneTag) ? (wheelF ?? wheelR) : (wheelR ?? wheelF);
            if (d != null && (d.AllModels?.Length ?? 0) > 0) AddDrawable(d, m, txd, textures, outList, null, true);
        }
        return outList;
    }

    // a drawable's high models into the list, each moved by its bone (the frag's default pose) and then `parent`
    static void AddDrawable(DrawableBase d, Matrix parent, uint txd, Dictionary<string, (uint, uint, DrawableBase)> textures, List<Mesh> outList, FragType owner, bool child = false)
    {
        var models = d.DrawableModels?.High;
        if (models == null) return;
        Matrix[] pose = null;
        var skel = d.Skeleton;
        var bt = owner?.BoneTransforms?.Items;
        if (bt != null && !child)
        {
            pose = new Matrix[bt.Length];
            for (int i = 0; i < bt.Length; i++)
            {
                var p = bt[i];
                pose[i] = new Matrix(p.Row1.X, p.Row2.X, p.Row3.X, 0, p.Row1.Y, p.Row2.Y, p.Row3.Y, 0, p.Row1.Z, p.Row2.Z, p.Row3.Z, 0, p.Row1.W, p.Row2.W, p.Row3.W, 1);
            }
        }
        foreach (var model in models)
        {
            int bone = (int)((model.SkeletonBinding >> 24) & 0xFF);
            bool skin = ((model.SkeletonBinding >> 8) & 0xFF) > 0;
            Matrix xf = Matrix.Identity;
            if (!skin && !child && pose != null && bone < pose.Length) xf = pose[bone];
            else if (!skin && !child && skel?.Transformations != null && bone < skel.Transformations.Length)
            {   // no default pose: the bone's local matrices up its parents
                xf = skel.Transformations[bone]; xf.Column4 = Vector4.UnitW;
                var pi = skel.ParentIndices;
                for (int p = pi != null && bone < pi.Length ? pi[bone] : -1; p >= 0 && p < skel.Transformations.Length; p = pi[p])
                {
                    var pm = skel.Transformations[p]; pm.Column4 = Vector4.UnitW;
                    xf = Matrix.Multiply(xf, pm);
                }
            }
            var full = Matrix.Multiply(xf, parent);
            foreach (var g in model.Geometries ?? Array.Empty<DrawableGeometry>())
            {
                var m = GeometryMesh(g, d, txd, textures);
                if (m == null) continue;
                for (int i = 0; i < m.P.Length; i++)
                {
                    m.P[i] = Affine(m.P[i], full);   // the game's matrices are affine (their w column is not always 0 0 0 1)
                    var n = Vector3.TransformNormal(m.N[i], full);
                    m.N[i] = n.LengthSquared() > 1e-8f ? Vector3.Normalize(n) : Vector3.UnitZ;
                }
                outList.Add(m);
            }
        }
    }

    static Vector3 Affine(Vector3 p, Matrix m) => new(p.X * m.M11 + p.Y * m.M21 + p.Z * m.M31 + m.M41, p.X * m.M12 + p.Y * m.M22 + p.Z * m.M32 + m.M42, p.X * m.M13 + p.Y * m.M23 + p.Z * m.M33 + m.M43);

    // one geometry: positions, normals, uvs; the texture and how it is drawn from its shader (vehicle paint is tinted)
    static Mesh GeometryMesh(DrawableGeometry g, DrawableBase d, uint txd, Dictionary<string, (uint, uint, DrawableBase)> textures)
    {
        var vd = g.VertexData; var ixs = g.IndexBuffer?.Indices;
        if (vd?.VertexBytes == null || ixs == null || vd.Info == null) return null;
        string shader = ShaderName(g.Shader);
        if (shader.Contains("shadow") || shader.Contains("mirror") || shader.Contains("blurredrotor")) return null;
        string kind = shader.StartsWith("vehicle_paint") ? (PaintSlot(shader) == 2 ? "paint2" : "paint1")
                    : shader.StartsWith("vehicle_tire") ? ""
                    : shader.Contains("glass") || shader == "vehicle_vehglass" ? "glass"
                    : shader.Contains("lightsemissive") || shader.Contains("emissive") ? "light"
                    : shader.Contains("decal") || shader.Contains("badges") || shader.Contains("licenseplate") ? "decal"
                    : shader.Contains("cutout") || shader.Contains("alpha") || shader.Contains("hair") ? "cut"
                    : "";
        string texKey = "";
        var pl = g.Shader?.ParametersList;
        if (pl?.Parameters != null)
            foreach (var want in DiffuseNames)
            {
                for (int i = 0; i < pl.Parameters.Length && i < pl.Hashes.Length; i++)
                    if ((uint)pl.Hashes[i] == want && pl.Parameters[i].Data is TextureBase tb && tb.NameHash != 0)
                    {
                        texKey = tb.NameHash.ToString("x8");
                        if (!textures.ContainsKey(texKey)) textures[texKey] = (tb.NameHash, txd, d);
                        break;
                    }
                if (texKey != "") break;
            }
        ulong flags = vd.Info.Flags, types = (ulong)vd.Info.Types;
        int stride = vd.VertexStride, off = 0;
        var compOff = new int[16]; var compType = new int[16];
        for (int c = 0; c < 16; c++)
        {
            compOff[c] = -1;
            if (((flags >> c) & 1) == 0) continue;
            var ct = (VertexComponentType)((types >> (c * 4)) & 0xF);
            compOff[c] = off; compType[c] = (int)ct;
            off += VertexComponentTypes.GetSizeInBytes(ct);
        }
        int offN = compOff[3], typeN = compType[3], offT = compOff[6], typeT = compType[6];
        int nv = vd.VertexCount;
        var m = new Mesh { Tex = texKey, Kind = kind, P = new Vector3[nv], U = new Vector2[nv], N = new Vector3[nv], I = new int[ixs.Length] };
        var vb = vd.VertexBytes;
        for (int i = 0; i < nv; i++)
        {
            int o = i * stride;
            m.P[i] = new Vector3(BitConverter.ToSingle(vb, o), BitConverter.ToSingle(vb, o + 4), BitConverter.ToSingle(vb, o + 8));
            m.N[i] = offN >= 0 ? ReadVec3(vb, o + offN, typeN) : Vector3.UnitZ;
            m.U[i] = offT >= 0 ? ReadVec2(vb, o + offT, typeT) : Vector2.Zero;
        }
        for (int i = 0; i < ixs.Length; i++) m.I[i] = ixs[i] < nv ? ixs[i] : 0;
        return m;
    }

    // vehicle_paint1/3/5/7/9 take the primary colour, 2/4/6/8 the secondary (the game's own split: 2 is "secondary")
    static int PaintSlot(string shader)
    {
        foreach (char c in shader.Substring("vehicle_paint".Length)) if (char.IsDigit(c)) return (c - '0') % 2 == 0 ? 2 : 1;
        return 1;
    }

    // a model file (meshes batched by texture and kind) and its texture pack; returns bytes written
    static long WriteModel(string dir, string name, List<Mesh> meshes, Index ix, Dictionary<string, (uint tex, uint txd, DrawableBase d)> textures, string texDir)
    {
        var batches = new Dictionary<(string, string), List<Batch>>();
        var t = new TileData();
        foreach (var m in meshes)
        {
            var key = (m.Tex, m.Kind);
            if (!batches.TryGetValue(key, out var list)) batches[key] = list = new List<Batch> { new Batch { Tex = m.Tex, Kind = m.Kind } };
            var b = list[^1];
            if (b.P.Count + m.P.Length > 65535) list.Add(b = new Batch { Tex = m.Tex, Kind = m.Kind });
            int baseV = b.P.Count;
            for (int i = 0; i < m.P.Length; i++) { b.P.Add(m.P[i]); b.U.Add(m.U[i]); b.N.Add(m.N[i]); t.Z0 = Math.Min(t.Z0, m.P[i].Z); t.Z1 = Math.Max(t.Z1, m.P[i].Z); }
            foreach (int i in m.I) b.I.Add(baseV + i);
        }
        // the textures: each written once (shared by many models), then packed per model
        var have = new HashSet<string>();
        var files = new List<(string key, string file)>();
        foreach (var b in batches.Values.SelectMany(l => l))
        {
            if (b.Tex == "" || !have.Add(b.Tex)) continue;
            string file = b.Tex + ".m.bc1", path = Path.Combine(texDir, file);
            if (!File.Exists(path))
            {
                if (!textures.TryGetValue(b.Tex, out var src)) continue;
                var tx = FindTexture(ix, src.tex, src.txd, src.d);
                if (tx == null) continue;
                try { File.WriteAllBytes(path, EncodeTexture(tx, TexModel)); } catch { continue; }
            }
            files.Add((b.Tex, file));
        }
        var texNames = files.Select(f => f.key).ToHashSet();
        long n = WriteTile(Path.Combine(dir, name + ".bin"), 0, 0, t, batches.Values.SelectMany(l => l), texNames);
        n += WritePackFrom(Path.Combine(dir, name + ".tex"), texDir, files);
        return n;
    }

    static long WritePackFrom(string path, string texDir, List<(string key, string file)> files)
    {
        var list = files.OrderBy(f => f.key).Select(f => (k: f.key, data: File.ReadAllBytes(Path.Combine(texDir, f.file)))).ToList();
        using var f = File.Create(path);
        using var w = new BinaryWriter(f);
        w.Write(Encoding.ASCII.GetBytes("GET1")); w.Write(list.Count);
        foreach (var (k, data) in list) { w.Write(Convert.ToUInt32(k, 16)); w.Write(data.Length); }
        foreach (var (_, data) in list) w.Write(data);
        return f.Length;
    }

    // ---- vehicles3d <out dir> [model...]: every vehicle (or the ones named)
    public static int Vehicles(string gta, string outDir, string[] only)
    {
        var ix = Scan(gta, Array.Empty<string>());
        var list = VehicleList(ix, gta, out var parents);
        foreach (var (c, p) in parents) ix.TxdParents[JenkHash.GenHash(c)] = JenkHash.GenHash(p);
        string dir = Path.Combine(outDir, "veh"), texDir = Path.Combine(outDir, "tex");
        Directory.CreateDirectory(dir); Directory.CreateDirectory(texDir);
        var want = only.Select(s => s.ToLowerInvariant()).ToHashSet();
        var index = new Dictionary<string, object>();
        string idxPath = Path.Combine(dir, "index.json");
        if (want.Count > 0 && File.Exists(idxPath))
            foreach (var kv in JsonSerializer.Deserialize<Dictionary<string, JsonElement>>(File.ReadAllText(idxPath))!) index[kv.Key] = kv.Value;
        long bytes = 0; int done = 0, missing = 0;
        foreach (var (model, txdName) in list)
        {
            if (want.Count > 0 && !want.Contains(model)) continue;
            uint h = JenkHash.GenHash(model);
            if (!ix.Yfts.TryGetValue(h, out var fe)) { missing++; continue; }
            try
            {
                var yft = RpfFile.GetFile<YftFile>(fe);
                var textures = new Dictionary<string, (uint, uint, DrawableBase)>();
                var meshes = FragmentMeshes(yft?.Fragment, JenkHash.GenHash(txdName), textures);
                if (meshes.Count == 0) { missing++; continue; }
                Vector3 mn = new(float.MaxValue), mx = new(float.MinValue);
                foreach (var m in meshes) foreach (var p in m.P) { mn = Vector3.Min(mn, p); mx = Vector3.Max(mx, p); }
                string name = h.ToString("x8");
                bytes += WriteModel(dir, name, meshes, ix, textures, texDir);
                index[name] = new { name = model, min = new[] { mn.X, mn.Y, mn.Z }, max = new[] { mx.X, mx.Y, mx.Z } };
                if (++done % 50 == 0) Console.WriteLine($"{done} vehicles, {bytes / 1048576} MB");
            }
            catch (Exception ex) { missing++; Console.Error.WriteLine(model + ": " + ex.Message); }
        }
        File.WriteAllText(idxPath, JsonSerializer.Serialize(index));
        Console.WriteLine($"vehicles: {done} written ({bytes / 1048576} MB), {missing} without a model");
        return 0;
    }

    // colors.json: the game's paint palette (index -> "#rrggbb"), from the Colors list of the base carcols.ymt
    // (CVehicleModelInfoVarGlobal); the newest file with the longest list wins (update.rpf's over x64a.rpf's)
    public static int Colors(string gta, string outDir, bool dump)
    {
        List<string> best = null; string from = null;
        foreach (var rel in GameRpfs(gta))
        {
            RpfFile rpf;
            try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry fe || fe.NameLower != "carcols.ymt") continue;
                try
                {
                    var ymt = new YmtFile();
                    ymt.Load(fe.File.ExtractFile(fe), fe);
                    string xml = MetaXml.GetXml(ymt, out _);
                    if (dump && fe.Path.Contains("x64a")) File.WriteAllText(Path.Combine(outDir, "carcols-dump.xml"), xml);
                    var doc = XDocument.Parse(xml);
                    var cols = doc.Root?.Element("Colors");
                    if (cols == null) continue;
                    var list = new List<string>();
                    foreach (var it in cols.Elements("Item"))
                    {
                        string v = it.Element("color")?.Attribute("value")?.Value ?? "0";
                        uint argb = Convert.ToUInt32(v.StartsWith("0x") ? v[2..] : v, 16);
                        list.Add("#" + (argb & 0xFFFFFF).ToString("x6"));
                    }
                    Console.WriteLine($"{fe.Path}: {list.Count} colours");
                    if (best == null || list.Count >= best.Count) { best = list; from = fe.Path; }
                }
                catch (Exception ex) { Console.Error.WriteLine(fe.Path + ": " + ex.Message); }
            }
        }
        if (best == null) { Console.Error.WriteLine("no carcols.ymt with colours"); return 1; }
        Directory.CreateDirectory(outDir);
        File.WriteAllText(Path.Combine(outDir, "colors.json"), JsonSerializer.Serialize(best));
        Console.WriteLine($"colors.json: {best.Count} colours from {from}");
        return 0;
    }
}
