// zonedump <outDir> <x0,y0,x1,y1> <rpf>... : everything the game loads in a piece of the map, to look at offline (scripts/zone.py reads it).
// The archives may be the game's (under the game folder) or our own pack (absolute path); each line says which one it comes from.
//  ents.tsv      every entity (the sunk ones too): archive, map, archetype, position, rotation (z, degrees), scale, lodDist, lodLevel, parent, children, flags, the map's flags, model found, box
//  lods.tsv      the far models whose box reaches into the piece though their origin is elsewhere (the district's merged ones): same columns
//  occl.tsv      occluders: they hide what stands behind them, whether or not the building they were made for is still there
//  vis.bin       triangles of the entities whose model is in the archives; coll.bin: triangles of every collision; *.src: what each index is
using System.Globalization;
using CodeWalker.GameFiles;
using SharpDX;
static class ZoneDump
{
    static string S(double v) => v.ToString("0.###", CultureInfo.InvariantCulture);
    sealed class Tris { public BinaryWriter W; public List<string> Src = new(); public int N;
        public void Add(Vector3 a, Vector3 b, Vector3 c, int src, int tag) { foreach (var p in new[] { a, b, c }) { W.Write(p.X); W.Write(p.Y); W.Write(p.Z); } W.Write(src); W.Write(tag); N++; } }
    public static void Run(string gta, string outDir, double[] box, string[] rpfs)
    {
        Directory.CreateDirectory(outDir); var all = new List<(string rel, RpfFile rpf)>();
        foreach (var rel in rpfs) try { all.Add((Path.GetFileName(rel) == "dlc.rpf" ? Path.GetFileName(Path.GetDirectoryName(rel)) : rel, Explore.OpenRpf(Path.Combine(gta, rel), Path.IsPathRooted(rel) ? Path.GetFileName(rel) : rel))); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); }
        var arch = new Dictionary<uint, Archetype>(); var model = new Dictionary<uint, RpfFileEntry>(); var dicts = new Dictionary<uint, RpfFileEntry>(); var maps = new List<(string, RpfFileEntry)>(); var cols = new List<(string, RpfFileEntry)>();
        foreach (var (rel, rpf) in all) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>())
        {
            string n = e.NameLower; uint h = JenkHash.GenHash(Path.GetFileNameWithoutExtension(n));
            if (n.EndsWith(".ydr") || n.EndsWith(".yft")) model[h] = e; else if (n.EndsWith(".ydd")) dicts[h] = e; else if (n.EndsWith(".ymap")) maps.Add((rel, e)); else if (n.EndsWith(".ybn")) cols.Add((rel, e));
            else if (n.EndsWith(".ytyp")) try { foreach (var a in RpfFile.GetFile<YtypFile>(e)?.AllArchetypes ?? []) arch[a.Hash] = a; } catch { }
        }
        Console.WriteLine($"{arch.Count} archetypes, {model.Count} models, {maps.Count} maps, {cols.Count} collisions");
        bool Hit(Vector3 a, Vector3 b) => b.X >= box[0] && a.X <= box[2] && b.Y >= box[1] && a.Y <= box[3];
        using var ents = new StreamWriter(Path.Combine(outDir, "ents.tsv")); using var lods = new StreamWriter(Path.Combine(outDir, "lods.tsv")); using var occ = new StreamWriter(Path.Combine(outDir, "occl.tsv"));
        foreach (var w in new[] { ents, lods }) w.WriteLine("id\tarchive\tmap\tarchetype\thash\tx\ty\tz\tyaw\tscale\tlodDist\tlodLevel\tindex\tparent\tchildren\tflags\tmapFlags\tmapContent\tmodel\tminx\tminy\tminz\tmaxx\tmaxy\tmaxz");
        using var vf = new BinaryWriter(File.Create(Path.Combine(outDir, "vis.bin"))); using var cf = new BinaryWriter(File.Create(Path.Combine(outDir, "coll.bin")));
        var vis = new Tris { W = vf }; var col = new Tris { W = cf }; var cache = new Dictionary<uint, List<Vector3>>(); var dcache = new Dictionary<uint, YddFile>(); int id = 0;
        List<Vector3> Mesh(uint h)
        {
            if (cache.TryGetValue(h, out var l)) return l; DrawableBase d = null;
            try
            {
                if (model.TryGetValue(h, out var fe)) d = fe.NameLower.EndsWith(".yft") ? RpfFile.GetFile<YftFile>(fe)?.Fragment?.Drawable : RpfFile.GetFile<YdrFile>(fe)?.Drawable;
                else if (arch.TryGetValue(h, out var a) && a.DrawableDict.Hash != 0 && dicts.TryGetValue(a.DrawableDict.Hash, out var de)) { if (!dcache.TryGetValue(a.DrawableDict.Hash, out var yd)) dcache[a.DrawableDict.Hash] = yd = RpfFile.GetFile<YddFile>(de); if (yd?.Dict != null && yd.Dict.TryGetValue(h, out var dd)) d = dd; }
            }
            catch (Exception ex) { Console.WriteLine($"{h}: {ex.Message}"); }
            var ms = d?.DrawableModels?.High ?? d?.DrawableModels?.Med ?? d?.DrawableModels?.Low ?? d?.DrawableModels?.VLow; if (ms == null) return cache[h] = null; l = new();
            foreach (var m in ms) foreach (var g in m.Geometries) { var vd = g.VertexData; var ix = g.IndexBuffer?.Indices; if (vd?.VertexBytes == null || ix == null) continue; foreach (var i in ix.Take(ix.Length / 3 * 3)) { int o = i * vd.VertexStride; l.Add(new Vector3(BitConverter.ToSingle(vd.VertexBytes, o), BitConverter.ToSingle(vd.VertexBytes, o + 4), BitConverter.ToSingle(vd.VertexBytes, o + 8))); } }
            return cache[h] = l;
        }
        foreach (var (rel, e) in maps)
        {
            YmapFile y; try { y = RpfFile.GetFile<YmapFile>(e); } catch { continue; } if (y == null) continue; var md = y._CMapData;
            foreach (var en in y.AllEntities ?? [])
            {
                var d = en._CEntityDef; arch.TryGetValue(d.archetypeName.Hash, out var a); var q = en.Orientation; var sc = en.Scale; Vector3 mn = d.position, mx = d.position;
                if (a != null) { mn = new Vector3(float.MaxValue); mx = new Vector3(float.MinValue); for (int k = 0; k < 8; k++) { var p = new Vector3((k & 1) == 0 ? a.BBMin.X : a.BBMax.X, (k & 2) == 0 ? a.BBMin.Y : a.BBMax.Y, (k & 4) == 0 ? a.BBMin.Z : a.BBMax.Z); p = Vector3.Transform(p * sc, q) + d.position; mn = Vector3.Min(mn, p); mx = Vector3.Max(mx, p); } }
                bool inside = d.position.X >= box[0] && d.position.X <= box[2] && d.position.Y >= box[1] && d.position.Y <= box[3]; if (!inside && !Hit(mn, mx)) continue;
                double yaw = 2 * Math.Atan2(q.Z, q.W) * 180 / Math.PI; string nm = JenkIndex.GetString(d.archetypeName.Hash); if (string.IsNullOrEmpty(nm)) nm = "hash_" + d.archetypeName.Hash.ToString("x8"); var t = d.position.Z > -500 ? Mesh(d.archetypeName.Hash) : null;
                bool near = mx.X - mn.X < 900 && mx.Y - mn.Y < 900;
                (inside || near ? ents : lods).WriteLine(string.Join('\t', id, rel, e.NameLower, nm, d.archetypeName.Hash.ToString("x8"), S(d.position.X), S(d.position.Y), S(d.position.Z), S(yaw), S(d.scaleXY) + "," + S(d.scaleZ), S(d.lodDist), d.lodLevel.ToString().Replace("LODTYPES_DEPTH_", ""), en.Index, d.parentIndex, d.numChildren, d.flags, md.flags, md.contentFlags, t == null ? 0 : t.Count / 3, S(mn.X), S(mn.Y), S(mn.Z), S(mx.X), S(mx.Y), S(mx.Z)));
                if (t != null) for (int i = 0; i + 2 < t.Count; i += 3) { var p0 = Vector3.Transform(t[i] * sc, q) + d.position; var p1 = Vector3.Transform(t[i + 1] * sc, q) + d.position; var p2 = Vector3.Transform(t[i + 2] * sc, q) + d.position; if (Hit(Vector3.Min(p0, Vector3.Min(p1, p2)), Vector3.Max(p0, Vector3.Max(p1, p2)))) vis.Add(p0, p1, p2, id, 0); }
                id++;
            }
            foreach (var b in y.BoxOccluders ?? []) { var h = b.Size / 2; float r = Math.Max(b.Size.X, b.Size.Y); if (Hit(b.Position - new Vector3(r), b.Position + new Vector3(r))) occ.WriteLine($"box\t{rel}\t{e.NameLower}\t{S(b.Position.X)}\t{S(b.Position.Y)}\t{S(b.Position.Z)}\t{S(b.Size.X)}\t{S(b.Size.Y)}\t{S(b.Size.Z)}\t{S(2 * Math.Atan2(b.Orientation.Z, b.Orientation.W) * 180 / Math.PI)}"); }
            int oi = 0; foreach (var m in y.OccludeModels ?? []) { oi++; foreach (var tr in m.Triangles ?? []) { var a = tr.Corner1; var b = tr.Corner2; var c = tr.Corner3; if (Hit(Vector3.Min(a, Vector3.Min(b, c)), Vector3.Max(a, Vector3.Max(b, c)))) occ.WriteLine($"tri\t{rel}\t{e.NameLower}\t{oi}\t{S(a.X)}\t{S(a.Y)}\t{S(a.Z)}\t{S(b.X)}\t{S(b.Y)}\t{S(b.Z)}\t{S(c.X)}\t{S(c.Y)}\t{S(c.Z)}"); } }
        }
        foreach (var (rel, e) in cols)
        {
            YbnFile y; try { y = RpfFile.GetFile<YbnFile>(e); } catch { continue; } if (y?.Bounds == null || !Hit(y.Bounds.BoxMin, y.Bounds.BoxMax)) continue; int src = col.Src.Count; col.Src.Add($"{rel}\t{e.NameLower}"); int n0 = col.N;
            var kids = y.Bounds is BoundComposite c ? c.Children?.data_items ?? [] : new[] { y.Bounds };
            foreach (var g in kids.OfType<BoundGeometry>())
            {
                if (g.Polygons == null) continue; Vector3 P(int k) => g.GetVertex(k) + g.CenterGeom;
                for (int i = 0; i < g.Polygons.Length; i++)
                {
                    int mat = g.PolygonMaterialIndices != null && g.Materials != null && g.PolygonMaterialIndices[i] < g.Materials.Length ? g.Materials[g.PolygonMaterialIndices[i]].Type.Index : -1;
                    void T(Vector3 p, Vector3 q, Vector3 r) { if ((p - q).LengthSquared() > 1e-8f && Hit(Vector3.Min(p, Vector3.Min(q, r)), Vector3.Max(p, Vector3.Max(q, r)))) col.Add(p, q, r, src, mat); }
                    void Box(Vector3 ctr, Vector3 x, Vector3 yy, Vector3 z) { Vector3 C(int k) => ctr + x * ((k & 1) == 0 ? -1 : 1) + yy * ((k & 2) == 0 ? -1 : 1) + z * ((k & 4) == 0 ? -1 : 1); foreach (var f in new[] { (0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3) }) { T(C(f.Item1), C(f.Item2), C(f.Item3)); T(C(f.Item1), C(f.Item3), C(f.Item4)); } }
                    switch (g.Polygons[i])
                    {
                        case BoundPolygonTriangle t: T(P(t.vertIndex1), P(t.vertIndex2), P(t.vertIndex3)); break;
                        case BoundPolygonBox b: { var v1 = P((int)b.boxIndex1); var v2 = P(b.boxIndex2); var v3 = P(b.boxIndex3); var v4 = P(b.boxIndex4); Box((v1 + v2 + v3 + v4) / 4, (v1 + v2 - v3 - v4) / 4, (v1 - v2 + v3 - v4) / 4, (v1 - v2 - v3 + v4) / 4); break; }
                        case BoundPolygonCapsule k: { var p = P(k.capsuleIndex1); var q = P(k.capsuleIndex2); float r = k.capsuleRadius; if (r > .001f) Box((p + q) / 2, new Vector3(r, 0, 0), new Vector3(0, r, 0), (q - p) / 2); break; }
                        case BoundPolygonCylinder k: { var p = P(k.cylinderIndex1); var q = P(k.cylinderIndex2); float r = k.cylinderRadius; if (r > .001f) Box((p + q) / 2, new Vector3(r, 0, 0), new Vector3(0, r, 0), (q - p) / 2); break; }
                    }
                }
            }
            Console.WriteLine($"{rel} {e.NameLower}: {col.N - n0} triangles");
        }
        File.WriteAllLines(Path.Combine(outDir, "coll.src"), col.Src); Console.WriteLine($"{id} entities, {vis.N} drawn triangles, {col.N} solid ones");
    }
}
