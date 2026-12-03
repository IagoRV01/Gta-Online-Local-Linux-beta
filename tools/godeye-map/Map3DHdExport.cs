using SharpDX;
using System.Text.Json;
using CodeWalker.GameFiles;

// map3dhd <out dir> [minr=<m>] [box=x0,y0,x1,y1] [tex=<px>] <extra packs / overlay dirs>...
// GodEye's closest look (2026-12-03): the game's full-detail models (HD and ORPHANHD entities) in 256 m cells, for the
// cells right under a low camera. A cell holds every model whose placed box touches it, so each cell stands alone (the
// browser cuts both these and the LOD tiles at the cell's edge). Left out: models smaller than `minr` (bounding radius,
// default 3 m: benches, bins, small props) and vegetation (the LOD trees stay). Textures at up to `tex` px (1024), one
// file each in hd/tex, shared by the cells.
static partial class Map3D
{
    const int HdCellSize = 256;

    public static int ExportHd(string gta, string outDir, string[] args)
    {
        float minR = 3f; int texMax = 1024;
        float bx0 = -2600, by0 = -3600, bx1 = 1700, by1 = 1300;   // Los Santos: the city, the port, the airport, Vinewood
        var extra = new List<string>();
        foreach (var a in args)
        {
            if (a.StartsWith("minr=")) minR = float.Parse(a[5..], System.Globalization.CultureInfo.InvariantCulture);
            else if (a.StartsWith("tex=")) texMax = int.Parse(a[4..]);
            else if (a.StartsWith("box=")) { var p = a[4..].Split(',').Select(v => float.Parse(v, System.Globalization.CultureInfo.InvariantCulture)).ToArray(); bx0 = p[0]; by0 = p[1]; bx1 = p[2]; by1 = p[3]; }
            else extra.Add(a);
        }
        var ix = Scan(gta, extra.ToArray());
        string hdDir = Path.Combine(outDir, "hd"), texDir = Path.Combine(hdDir, "tex");
        Directory.CreateDirectory(texDir);

        // ---- the ymaps, as the main export loads them (patched copies, no prologue, no mission states)
        var ymaps = new Dictionary<uint, (string name, YmapFile y)>();
        foreach (var (name, fe) in ix.Ymaps)
            try
            {
                if (name.StartsWith("prologue") || name.StartsWith("plg_") || name.StartsWith("des_protree")) continue;
                YmapFile y;
                if (ix.Loose.TryGetValue(name, out var loose)) { y = new YmapFile(); y.Load(File.ReadAllBytes(loose)); }
                else y = RpfFile.GetFile<YmapFile>(fe);
                if (y?.AllEntities == null || !DrawYmap(y, name, ix.Ours.Contains(name))) continue;
                ymaps[JenkHash.GenHash(Path.GetFileNameWithoutExtension(name))] = (name, y);
            }
            catch { }
        var meshes = new Dictionary<uint, List<Mesh>>();
        var textures = new Dictionary<string, (uint tex, uint txd, DrawableBase d)>();
        var clearing = LoadClearing(ix, ymaps, meshes, textures);

        // ---- pass 1: which entities touch which cells (by their placed bounding sphere)
        var cellEnts = new Dictionary<(int, int), List<YmapEntityDef>>();
        var oursOf = new Dictionary<YmapEntityDef, string>();   // the ymap each entity came from
        int nEnt = 0, nSmall = 0, nGone = 0;
        foreach (var (_, (name, y)) in ymaps)
        {
            // our own models (islands, the Mile High Club block...) too, whatever their size: inside an HD cell the tiles
            // that hold them give way like the game's LOD models
            bool ours = ix.Ours.Contains(name);
            foreach (var en in y.AllEntities)
            {
                var lod = en._CEntityDef.lodLevel;
                if (lod != rage__eLodType.LODTYPES_DEPTH_HD && lod != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                uint arch = en._CEntityDef.archetypeName;
                if (!ours && (en.Position.Z < Clearing.Sunk || clearing.Hidden(arch, en.Position))) { nGone++; continue; }
                if (!ix.Archetypes.TryGetValue(arch, out var at)) continue;
                float sc = Math.Max(en.Scale.X, Math.Max(en.Scale.Y, en.Scale.Z));
                float r = at.BSRadius * sc;
                if (!ours && r < minR) { nSmall++; continue; }
                var c = en.Position + Vector3.Transform(at.BSCenter * en.Scale, en.Orientation);
                if (c.X + r < bx0 || c.X - r > bx1 || c.Y + r < by0 || c.Y - r > by1) continue;
                int x0 = (int)MathF.Floor((c.X - r) / HdCellSize), x1 = (int)MathF.Floor((c.X + r) / HdCellSize);
                int y0 = (int)MathF.Floor((c.Y - r) / HdCellSize), y1 = (int)MathF.Floor((c.Y + r) / HdCellSize);
                for (int cx = x0; cx <= x1; cx++)
                    for (int cy = y0; cy <= y1; cy++)
                    {
                        if ((cx + 1) * HdCellSize < bx0 || cx * HdCellSize > bx1 || (cy + 1) * HdCellSize < by0 || cy * HdCellSize > by1) continue;
                        (cellEnts.TryGetValue((cx, cy), out var l) ? l : cellEnts[(cx, cy)] = new()).Add(en);
                        oursOf[en] = name;
                    }
                nEnt++;
            }
        }
        Console.WriteLine($"{nEnt} full-detail models in {cellEnts.Count} cells of {HdCellSize} m ({nSmall} under {minR} m left out, {nGone} gone)");

        // ---- pass 2: one file per cell (row by row, so the model cache keeps the neighbours' models)
        var used = new HashSet<string>();
        var index = new List<object>();
        long bytes = 0, bytesBr = 0, tris = 0; int done = 0;
        long cachedVerts = 0;
        foreach (var ((cx, cy), ents) in cellEnts.OrderBy(k => k.Key.Item2).ThenBy(k => k.Key.Item1))
        {
            var t = new TileData();
            float rx0 = cx * HdCellSize, ry0 = cy * HdCellSize, rx1 = rx0 + HdCellSize, ry1 = ry0 + HdCellSize;
            foreach (var en in ents)
            {
                uint arch = en._CEntityDef.archetypeName;
                if (!meshes.TryGetValue(arch, out var ms))
                {
                    try { ms = LoadMeshes(ix, arch, textures); } catch { ms = null; }
                    meshes[arch] = ms;
                    cachedVerts += ms?.Sum(m => m.P.Length) ?? 0;
                }
                if (ms == null) continue;
                var q = en.Orientation; var s = en.Scale; var pos = en.Position;
                foreach (var m in ms)
                {
                    if (m.Kind == "tree") continue;   // vegetation: the LOD trees stay
                    var wv = new Vector3[m.P.Length];
                    Vector3 mn = new(float.MaxValue), mx = new(float.MinValue);
                    for (int i = 0; i < wv.Length; i++) { wv[i] = pos + Vector3.Transform(m.P[i] * s, q); mn = Vector3.Min(mn, wv[i]); mx = Vector3.Max(mx, wv[i]); }
                    if (mx.X < rx0 || mn.X > rx1 || mx.Y < ry0 || mn.Y > ry1) continue;   // this part of the model is in other cells
                    int[] tri = m.I;
                    if (!ix.Ours.Contains(oursOf[en]) && clearing.Any && clearing.Near(mn, mx))
                    {   // over one of our rebuilt sites: without the triangles standing on it
                        var keep = new List<int>(tri.Length);
                        for (int k = 0; k + 2 < tri.Length; k += 3)
                            if (!clearing.Drops(wv[tri[k]], wv[tri[k + 1]], wv[tri[k + 2]], 0)) { keep.Add(tri[k]); keep.Add(tri[k + 1]); keep.Add(tri[k + 2]); }
                        if (keep.Count == 0) continue;
                        tri = keep.ToArray();
                    }
                    var bk = (m.Tex, m.Kind, 0);
                    if (!t.Far.TryGetValue(bk, out var list)) t.Far[bk] = list = new List<Batch> { new Batch { Tex = m.Tex, Kind = m.Kind } };
                    var b = list[^1];
                    if (b.P.Count + m.P.Length > 65535) list.Add(b = new Batch { Tex = m.Tex, Kind = m.Kind });
                    int baseV = b.P.Count;
                    for (int i = 0; i < wv.Length; i++)
                    {
                        b.P.Add(wv[i]); b.U.Add(m.U[i]); b.N.Add(Vector3.Normalize(Vector3.Transform(m.N[i], q)));
                        b.A.Add(m.A.Length > i ? m.A[i] : (byte)255);
                        t.Z0 = Math.Min(t.Z0, wv[i].Z); t.Z1 = Math.Max(t.Z1, wv[i].Z);
                    }
                    foreach (int i in tri) b.I.Add(baseV + i);
                    tris += tri.Length / 3;
                    if (m.Tex != "" && m.Tex != "@water") used.Add(m.Tex);
                }
            }
            var batches = t.Far.Values.SelectMany(v => v).Where(b => b.I.Count > 0).ToList();
            if (batches.Count > 0)
            {
                string file = Path.Combine(hdDir, $"c_{cx}_{cy}.bin");
                var names = batches.Select(b => b.Tex).Where(k => k != "").ToHashSet();
                long n = WriteTile(file, cx, cy, t, batches, names);
                bytes += n; bytesBr += Brotli(file);
                index.Add(new { x = cx, y = cy, bytes = n, z0 = MathF.Round(t.Z0), z1 = MathF.Round(t.Z1) });
            }
            if (++done % 25 == 0) Console.WriteLine($"  {done}/{cellEnts.Count} cells, {bytes / 1048576} MB, {tris / 1000000} M triangles");
            if (cachedVerts > 40_000_000) { meshes.Clear(); cachedVerts = 0; }   // keep the memory in hand
        }

        // ---- the textures, each once
        int texOk = 0, texFail = 0; long texBytes = 0;
        var have = new HashSet<string>();
        foreach (var key in used)
        {
            if (!textures.TryGetValue(key, out var src)) { texFail++; continue; }
            string path = Path.Combine(texDir, key + ".bc1");
            if (File.Exists(path)) { texOk++; have.Add(key); texBytes += new FileInfo(path).Length; continue; }
            try
            {
                var tx = FindTexture(ix, src.tex, src.txd, src.d);
                if (tx == null) { texFail++; continue; }
                var data = EncodeTexture(tx, texMax);
                File.WriteAllBytes(path, data); texOk++; have.Add(key); texBytes += data.Length;
            }
            catch { texFail++; }
            if ((texOk + texFail) % 2000 == 0) Console.WriteLine($"  {texOk + texFail}/{used.Count} textures");
        }
        var idx = new { version = 1, built = DateTime.UtcNow.ToString("yyyyMMddHHmmss"), cell = HdCellSize, tex = texMax, minR, box = new[] { bx0, by0, bx1, by1 }, cells = index };
        File.WriteAllText(Path.Combine(hdDir, "index.json"), JsonSerializer.Serialize(idx));
        Console.WriteLine($"wrote {index.Count} cells: {bytes / 1048576} MB ({bytesBr / 1048576} MB Brotli), {tris / 1000000} M triangles; {texOk} textures at up to {texMax} px ({texBytes / 1048576} MB), {texFail} not found");
        return 0;
    }
}
