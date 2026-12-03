using CodeWalker.GameFiles;
using SharpDX;

// map3dhd: the game's full-detail models (HD and ORPHANHD entities) for GodEye's closest look. Work in progress:
// `hdcount` only measures them (entities, models, vertices per km²) to size the layer before writing it.
static partial class Map3D
{
    public static int HdCount(string gta, string[] extra)
    {
        var ix = Scan(gta, extra);
        var perTile = new Dictionary<(int, int), (int ents, long verts)>();
        var vertsOf = new Dictionary<uint, long>();
        int ents = 0, noModel = 0, ymapsN = 0;
        foreach (var (name, fe) in ix.Ymaps)
        {
            if (name.StartsWith("prologue") || name.StartsWith("plg_") || name.StartsWith("des_protree") || ix.Ours.Contains(name)) continue;
            YmapFile y;
            try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
            if (y?.AllEntities == null || !DrawYmap(y, name, false)) continue;
            ymapsN++;
            foreach (var en in y.AllEntities)
            {
                var lod = en._CEntityDef.lodLevel;
                if (lod != rage__eLodType.LODTYPES_DEPTH_HD && lod != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                uint arch = en._CEntityDef.archetypeName;
                if (!vertsOf.TryGetValue(arch, out long v))
                {
                    v = 0;
                    try
                    {
                        var d = LoadDrawable(ix, arch);
                        foreach (var m in d?.DrawableModels?.High ?? Array.Empty<DrawableModel>())
                            foreach (var g in m.Geometries ?? Array.Empty<DrawableGeometry>()) v += g.VertexData?.VertexCount ?? 0;
                    }
                    catch { }
                    vertsOf[arch] = v;
                    if (vertsOf.Count % 5000 == 0) Console.WriteLine($"  {vertsOf.Count} models read");
                }
                if (v == 0) { noModel++; continue; }
                ents++;
                var key = ((int)MathF.Floor(en.Position.X / 256), (int)MathF.Floor(en.Position.Y / 256));
                perTile.TryGetValue(key, out var pt);
                perTile[key] = (pt.ents + 1, pt.verts + v);
            }
        }
        long total = perTile.Values.Sum(p => p.verts);
        Console.WriteLine($"{ymapsN} ymaps: {ents} HD entities ({noModel} without a model), {vertsOf.Count} models, {total / 1_000_000} M vertices placed, {perTile.Count} cells of 256 m");
        foreach (var (k, p) in perTile.OrderByDescending(kv => kv.Value.verts).Take(8)) Console.WriteLine($"  cell {k}: {p.ents} entities, {p.verts / 1000} k vertices");
        Console.WriteLine($"  unique model vertices {vertsOf.Values.Sum() / 1_000_000} M (14 bytes each in a tile file)");
        return 0;
    }
}

static partial class Map3D
{
    // hdcell <cx,cy>...: the full-detail layer for single 256 m cells (cell = floor(pos / 256)), by how small a model
    // may be and still be drawn (its archetype's bounding radius): vertices, models, textures and their size at 1024 px
    public static int HdCell(string gta, string[] args)
    {
        var cells = args.Where(a => a.Contains(',') && !a.EndsWith(".rpf")).Select(a => { var p = a.Split(','); return (int.Parse(p[0]), int.Parse(p[1])); }).ToHashSet();
        var extra = args.Where(a => !a.Contains(',') || a.EndsWith(".rpf")).ToArray();
        var ix = Scan(gta, extra);
        float[] radii = { 0f, 3f, 6f, 12f };
        foreach (var cell in cells)
        {
            var ents = new List<(uint arch, float r)>();
            foreach (var (name, fe) in ix.Ymaps)
            {
                if (name.StartsWith("prologue") || name.StartsWith("plg_")) continue;
                YmapFile y;
                try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
                if (y?.AllEntities == null || !DrawYmap(y, name, ix.Ours.Contains(name))) continue;
                foreach (var en in y.AllEntities)
                {
                    var lod = en._CEntityDef.lodLevel;
                    if (lod != rage__eLodType.LODTYPES_DEPTH_HD && lod != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                    if ((int)MathF.Floor(en.Position.X / 256) != cell.Item1 || (int)MathF.Floor(en.Position.Y / 256) != cell.Item2) continue;
                    uint arch = en._CEntityDef.archetypeName;
                    float r = ix.Archetypes.TryGetValue(arch, out var a) ? a.BSRadius : 0f;
                    ents.Add((arch, r));
                }
            }
            var meshCache = new Dictionary<uint, (long verts, long tris, HashSet<string> tex)>();
            var textures = new Dictionary<string, (uint, uint, DrawableBase)>();
            foreach (var arch in ents.Select(e => e.arch).Distinct())
            {
                var before = textures.Keys.ToHashSet();
                List<Mesh> ms = null;
                try { ms = LoadMeshes(ix, arch, textures); } catch { }
                long v = 0, t = 0; var tx = new HashSet<string>();
                foreach (var m in ms ?? new()) { v += m.P.Length; t += m.I.Length / 3; if (m.Tex != "" && m.Tex != "@water") tx.Add(m.Tex); }
                meshCache[arch] = (v, t, tx);
            }
            var texBytes = new Dictionary<string, long>();
            foreach (var (key, (tex, txd, d)) in textures)
            {
                Texture tt = null;
                try { tt = FindTexture(ix, tex, txd, d); } catch { }
                if (tt == null) continue;
                int w = tt.Width, h = tt.Height;
                while (Math.Max(w, h) > 1024) { w /= 2; h /= 2; }
                texBytes[key] = (long)(w * h / 2 * 1.34);
            }
            Console.WriteLine($"cell {cell}: {ents.Count} HD entities, {ents.Select(e => e.arch).Distinct().Count()} models");
            foreach (var r in radii)
            {
                var sel = ents.Where(e => e.r >= r).ToList();
                var models = sel.Select(e => e.arch).Distinct().ToList();
                long placed = sel.Sum(e => meshCache.TryGetValue(e.arch, out var m) ? m.tris : 0);
                long uniqV = models.Sum(a => meshCache.TryGetValue(a, out var m) ? m.verts : 0);
                var tex = models.SelectMany(a => meshCache.TryGetValue(a, out var m) ? m.tex : new HashSet<string>()).ToHashSet();
                long tb = tex.Sum(k => texBytes.GetValueOrDefault(k));
                Console.WriteLine($"  radius >= {r,2} m: {sel.Count} entities, {models.Count} models, {placed / 1000} k triangles placed, {uniqV / 1000} k unique vertices (~{uniqV * 14 * 3 / 1048576} MB with indices), {tex.Count} textures ({tb / 1048576} MB at up to 1024 px)");
            }
        }
        return 0;
    }
}
