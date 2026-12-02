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
