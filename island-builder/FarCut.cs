// farcut list|apply <rpf under the game folder>... : takes the two building sites out of the game's far models.
// A district's buildings are merged into a few models for the distance (SLOD2 from 1.5 km, SLOD3, and the reflections' own copies). Sinking the site's
// entities (Strip.cs, HawickStrip.cs) does not touch those: the unfinished tower, its cranes and Hawick's concrete frames were still in them, and because a
// merged model goes away only while its (now sunk) children are near, it could show at any distance. Here the triangles standing on the two blocks collapse
// onto one vertex inside the original file: nothing else in it changes, neither its size nor its layout.
// Every archive that holds a copy of the model has to be given (base, update, mpheist, patchdays). Run it again on archives a game update replaced.
using CodeWalker.GameFiles;
using SharpDX;
static class FarCut
{
    static (double u, double v) UV(Vector3 p, double x, double y, double h) { double r = h * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r), dx = p.X - x, dy = p.Y - y; return (dx * c + dy * s, -dx * s + dy * c); }
    // is this triangle part of a site? the ground stays (flat and no higher than what we built on), so that the far terrain has no hole
    static Vector3[] Palms = [];
    static bool Site(Vector3 a, Vector3 b, Vector3 c, bool near)
    {
        var t = new[] { a, b, c }; double zmax = t.Max(p => p.Z); var n = Vector3.Cross(b - a, c - a); double area = n.Length() / 2; bool flat = area > 12 && Math.Abs(n.Z) / 2 > area * 0.85;
        var m = t.Select(p => UV(p, Build.MHC_X, Build.MHC_Y, Build.MHC_H)).ToArray();
        if (near && (m.All(p => p.u >= -30 && p.u <= -24 && p.v >= -156 && p.v <= -144) && zmax > 22.6 || Palms.Any(q => t.All(p => Math.Abs(p.X - q.X) < 5.5 && Math.Abs(p.Y - q.Y) < 5.5 && p.Z > 28.6)))) return true;   // (the streets' own far copies: a cabin on the strip, the tower's palms)
        if (m.All(p => p.u >= -29 && p.u <= 90 && p.v >= -150 && p.v <= 55)) return !(flat && zmax < 29);
        if (m.All(p => p.u >= -40 && p.u <= 95 && p.v >= -170 && p.v <= 62)) return zmax > (m.All(p => p.u >= -27.5) ? 30.5 : 36.5);   // the sidewalk canopies; to the west stands the metro station
        var h = t.Select(p => UV(p, Build.HG_X, Build.HG_Y, Build.HG_H)).ToArray();
        if (h.All(p => Math.Abs(p.u) <= 63 && Math.Abs(p.v) <= 77 && !Build.HgOverRamp(p.u, p.v))) return !(flat && t.All(p => { var (u, v) = UV(p, Build.HG_X, Build.HG_Y, Build.HG_H); return p.Z < 39.5 + 0.05 * v + 1.5; }));
        return false;
    }
    static string Dir(RpfFileEntry e) { string rel = e.Path.Substring(e.Path.IndexOf(".rpf", StringComparison.OrdinalIgnoreCase) + 5).Replace((char)92, '/'); return rel.Substring(0, rel.LastIndexOf('/')); }
    // partly: archetypes of nearer far copies (LOD, SLOD1) that stand for something of the site and something that stays (SiteClean.cs)
    public static void Run(string gta, bool apply, string[] rpfs, HashSet<uint> partly = null, Vector3[] palms = null)
    {
        partly ??= new(); Palms = palms ?? [];
        var all = rpfs.Select(r => (r, rpf: Explore.OpenRpf(Path.Combine(gta, r), r))).ToList(); var ents = new Dictionary<uint, (Vector3 p, Quaternion q, Vector3 s, string map)>(); var near = new HashSet<uint>();
        // (dt1_lod_f*, 2328745526: the freeway, whose ramp really crosses Hawick's corner)
        foreach (var (_, rpf) in all) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>())
        {
            bool merged = e.NameLower.EndsWith("_lod.ymap"), street = partly.Count > 0 && System.Text.RegularExpressions.Regex.IsMatch(e.NameLower, "^(hei_)?(dt1_rd1|dt1_21|hw1_rd|hw1_27|fwy_01)\\.ymap"); if (!merged && !street || !(e.NameLower.Contains("dt1_") || e.NameLower.Contains("hw1_") || street)) continue;
            foreach (var en in RpfFile.GetFile<YmapFile>(e)?.AllEntities ?? []) { var d = en._CEntityDef; if (street && !partly.Contains(d.archetypeName.Hash)) continue; if (street) near.Add(d.archetypeName.Hash); if (d.position.Z > -500 && !JenkIndex.GetString(d.archetypeName.Hash).StartsWith("dt1_lod_f") && d.archetypeName.Hash != 2328745526) ents[d.archetypeName.Hash] = (d.position, en.Orientation, en.Scale, e.NameLower); }
        }
        Console.WriteLine($"{ents.Count} far models placed"); int total = 0;
        foreach (var (rel, rpf) in all)
        {
            var edits = new List<(string dir, string name, byte[] data)>();
            foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
            {
                string n = e.NameLower; bool ydd = n.EndsWith(".ydd"); if (!ydd && !n.EndsWith(".ydr") || !(n.Contains("dt1_") || n.Contains("hw1_") || n.Contains("fwy_01") || ents.ContainsKey(JenkHash.GenHash(Path.GetFileNameWithoutExtension(n))))) continue;
                uint h0 = JenkHash.GenHash(Path.GetFileNameWithoutExtension(n)); if (!ydd && !ents.ContainsKey(h0)) continue; if (ydd && !n.Contains("lod")) continue;
                var data = e.File.ExtractFile(e); var ds = new List<(uint h, DrawableBase d)>();
                if (ydd) { var y = new YddFile(); y.Load(data, e); foreach (var k in y.Dict ?? []) ds.Add((k.Key, k.Value)); } else { var y = new YdrFile(); y.Load(data, e); ds.Add((h0, y.Drawable)); }
                int cut = 0;
                foreach (var (h, d) in ds)
                {
                    if (d == null || !ents.TryGetValue(h, out var en)) continue; int here = 0;
                    foreach (var g in new[] { d.DrawableModels?.High, d.DrawableModels?.Med, d.DrawableModels?.Low, d.DrawableModels?.VLow }.Where(x => x != null).SelectMany(x => x).SelectMany(x => x.Geometries))
                    {
                        var ix = g.IndexBuffer?.Indices; var vd = g.VertexData; if (ix == null || vd?.VertexBytes == null) continue; ulong ptr = g.IndexBuffer.IndicesPointer;
                        long off = (long)(ptr & 0x0FFFFFFF) + ((ptr >> 28) == 6 ? e.SystemSize : 0);
                        Vector3 P(int i) { int o = i * vd.VertexStride; return Vector3.Transform(new Vector3(BitConverter.ToSingle(vd.VertexBytes, o), BitConverter.ToSingle(vd.VertexBytes, o + 4), BitConverter.ToSingle(vd.VertexBytes, o + 8)) * en.s, en.q) + en.p; }
                        for (int i = 0; i + 2 < ix.Length; i += 3)
                        {
                            if (ix[i] == ix[i + 1] && ix[i] == ix[i + 2] || !Site(P(ix[i]), P(ix[i + 1]), P(ix[i + 2]), near.Contains(h))) continue;
                            if (BitConverter.ToUInt16(data, (int)(off + 2 * i)) != ix[i] || BitConverter.ToUInt16(data, (int)(off + 2 * i + 4)) != ix[i + 2]) throw new Exception($"{e.Path}: the indices are not where expected");
                            for (int k = 1; k < 3; k++) BitConverter.GetBytes(ix[i]).CopyTo(data, off + 2 * (i + k)); here++;
                        }
                    }
                    if (here > 0) Console.WriteLine($"{rel} {n} {JenkIndex.GetString(h)} ({en.map}): {here} triangles"); cut += here;
                }
                if (cut == 0) continue; total += cut; edits.Add((Dir(e), n, ResourceBuilder.AddResourceHeader(e, ResourceBuilder.Compress(data))));
            }
            if (apply) foreach (var (dir, name, d) in edits) { string tmp = Path.Combine(Path.GetTempPath(), name); File.WriteAllBytes(tmp, d); Explore.PutFile(Path.Combine(gta, rel), dir, name, tmp); File.Delete(tmp); }
        }
        Console.WriteLine($"{total} triangles {(apply ? "cut" : "to cut")}");
    }
}
