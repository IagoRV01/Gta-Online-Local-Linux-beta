// Reads back a built dlc.rpf and loads every file in it, to catch broken resources before the game does.
using CodeWalker.GameFiles;

static class Verify
{
    // pad <in.rpf> <out.rpf> <MB>: the same pack with dummy data added to its map archive (does the size matter?)
    public static int Pad(string a, string b, int mb)
    {
        File.Copy(a, b, true); var f = new RpfFile(Path.GetFullPath(b), Path.GetFileName(b)); f.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var dir = Explore.AllEntriesDeep(f).OfType<RpfFileEntry>().First(e => e.NameLower == "islaneon_types.ytyp").Parent; var rnd = new Random(1);
        for (int k = 0; k < mb; k += 8) { var d = new byte[8 << 20]; rnd.NextBytes(d); RpfFile.CreateFile(dir, $"isnpad_{k}.dat", d); } Console.WriteLine($"{b}: {new FileInfo(b).Length >> 20} MB"); return 0;
    }
    // texrefs <dlc.rpf>: textures a model asks for that are not in its own texture dictionary, dictionary formats and odd sizes
    public static int TexRefs(string path)
    {
        var rpf = new RpfFile(Path.GetFullPath(path), Path.GetFileName(path)); rpf.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var all = Explore.AllEntriesDeep(rpf).ToList(); var txd = new Dictionary<uint, HashSet<uint>>(); var arch = new Dictionary<uint, uint>();
        foreach (var e in all.Where(e => e.NameLower.EndsWith(".ytd")))
        {
            var td = RpfFile.GetFile<YtdFile>(e).TextureDict; var t = td.Textures.data_items; txd[JenkHash.GenHash(e.NameLower[..^4])] = t.Select(q => JenkHash.GenHash(q.Name.ToLowerInvariant())).ToHashSet(); var h = td.TextureNameHashes.data_items; bool sorted = true; for (int i = 1; i < h.Length; i++) if (h[i] <= h[i - 1]) sorted = false;
            Console.WriteLine($"{e.NameLower}: {t.Length} textures, hashes {(sorted ? "sorted" : "NOT SORTED")} {string.Join(" ", t.GroupBy(q => q.Format).Select(g => g.Key + "x" + g.Count()))}");
            foreach (var q in t) { int mx = 1 + (int)Math.Log2(Math.Min(q.Width, q.Height)); if (q.Width % 4 != 0 || q.Height % 4 != 0 || q.Levels > mx || (q.Width & (q.Width - 1)) != 0 || (q.Height & (q.Height - 1)) != 0 || q.Levels == 0) Console.WriteLine($"  odd {q.Name} {q.Width}x{q.Height} levels {q.Levels} {q.Format}"); }
        }
        foreach (var e in all.Where(e => e.NameLower.EndsWith(".ytyp"))) foreach (var a in RpfFile.GetFile<YtypFile>(e).AllArchetypes) arch[a.Hash] = a._BaseArchetypeDef.textureDictionary.Hash; var miss = new Dictionary<string, List<string>>();
        foreach (var e in all.Where(e => e.NameLower.EndsWith(".ydr")))
        {
            var d = RpfFile.GetFile<YdrFile>(e).Drawable; arch.TryGetValue(JenkHash.GenHash(e.NameLower[..^4]), out uint t); txd.TryGetValue(t, out var set); var own = d.ShaderGroup.TextureDictionary?.Textures?.data_items?.Select(q => JenkHash.GenHash(q.Name.ToLowerInvariant())).ToHashSet() ?? new();
            foreach (var sh in d.ShaderGroup.Shaders.data_items) foreach (var p in sh.ParametersList.Parameters) if (p.DataType == 0) { string nm = (p.Data as TextureBase)?.Name; string k = nm == null ? "(null)" : nm.ToLowerInvariant(); if (nm != null && (own.Contains(JenkHash.GenHash(k)) || set != null && set.Contains(JenkHash.GenHash(k)))) continue; k += set == null ? " [no dictionary " + JenkIndex.GetString(t) + "]" : ""; if (!miss.TryGetValue(k, out var l)) miss[k] = l = new(); l.Add(e.NameLower[..^4]); }
        }
        foreach (var m in miss.OrderByDescending(m => m.Value.Count)) Console.WriteLine($"missing {m.Key}: {m.Value.Count} {string.Join(" ", m.Value.Distinct().Take(5))}"); return 0;
    }
    // entlist <dlc.rpf>: every map entity (archetype hash, position, lod) and parked car, for comparisons
    public static int EntList(string a)
    {
        var f = new RpfFile(Path.GetFullPath(a), Path.GetFileName(a)); f.ScanStructure(null, e => Console.WriteLine("ERROR " + e));
        foreach (var e in Explore.AllEntriesDeep(f).OfType<RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ymap")))
        { var y = RpfFile.GetFile<YmapFile>(e); foreach (var q in y.AllEntities ?? new YmapEntityDef[0]) Console.WriteLine($"E {q._CEntityDef.archetypeName.Hash} {q._CEntityDef.position.X:0.0} {q._CEntityDef.position.Y:0.0} {q._CEntityDef.position.Z:0.0} {q._CEntityDef.lodDist} {q._CEntityDef.flags} {e.NameLower}"); foreach (var c in y.CCarGens ?? new CCarGen[0]) Console.WriteLine($"C {c.carModel.Hash} {c.position.X:0.0} {c.position.Y:0.0} {c.position.Z:0.0} 0 {c.flags} {e.NameLower}"); }
        return 0;
    }
    // maps <dlc.rpf> [regex]: the header of every map in a pack
    public static int Maps(string a, string rx)
    {
        var f = new RpfFile(Path.GetFullPath(a), Path.GetFileName(a)); f.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var re = new System.Text.RegularExpressions.Regex(rx);
        foreach (var e in Explore.AllEntriesDeep(f).OfType<RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ymap") && re.IsMatch(e.NameLower)))
        { var y = RpfFile.GetFile<YmapFile>(e); var c = y._CMapData; Console.WriteLine($"{e.NameLower} name {c.name.Hash:x} ({JenkHash.GenHash(e.NameLower.Replace(".ymap", "")):x}) parent {c.parent.Hash:x} flags {c.flags} content {c.contentFlags} stream {c.streamingExtentsMin} .. {c.streamingExtentsMax} ents {c.entitiesExtentsMin} .. {c.entitiesExtentsMax} n {y.AllEntities?.Length} mlo {y.MloEntities?.Length} phys {c.physicsDictionaries.Count1} size {e.FileSize}"); }
        return 0;
    }
    // sanity <dlc.rpf>: archetypes with impossible bounds or repeated names, archetypes without a file, textures dictionaries nobody ships, map entities out of range, odd drawables
    public static int Sanity(string path)
    {
        var rpf = new RpfFile(Path.GetFullPath(path), Path.GetFileName(path)); rpf.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var all = Explore.AllEntriesDeep(rpf).ToList(); var hashes = all.GroupBy(e => JenkHash.GenHash(Path.GetFileNameWithoutExtension(e.NameLower)) + Path.GetExtension(e.NameLower)).ToDictionary(g => g.Key, g => g.First().NameLower); var seen = new Dictionary<uint, string>(); int n = 0;
        foreach (var e in all.Where(e => e.NameLower.EndsWith(".ytyp"))) foreach (var a in RpfFile.GetFile<YtypFile>(e).AllArchetypes)
            {
                n++; float r = a.BSRadius; var ext = a.BBMax - a.BBMin; if (!float.IsFinite(r) || r > 1500 || r <= 0 || !float.IsFinite(ext.Length()) || ext.X < 0 || ext.Y < 0 || ext.Z < 0) Console.WriteLine($"bounds {a.Name}: r {r} {a.BBMin} {a.BBMax}"); uint h = a.Hash; if (seen.TryGetValue(h, out var o)) Console.WriteLine($"twice {a.Name}: {o} and {e.NameLower}"); seen[h] = e.NameLower;
                if (!hashes.ContainsKey(h + ".ydr") && !hashes.ContainsKey(h + ".yft") && a.Type.ToString() != "CMloArchetypeDef") Console.WriteLine($"no file {a.Name} in {e.NameLower}"); uint t = a._BaseArchetypeDef.textureDictionary.Hash; if (t != 0 && !hashes.ContainsKey(t + ".ytd")) Console.WriteLine($"no txd {a._BaseArchetypeDef.textureDictionary} for {a.Name}");
            }
        foreach (var e in all.Where(e => e.NameLower.EndsWith(".ydr")))
        {
            var d = RpfFile.GetFile<YdrFile>(e).Drawable; int gi = 0; foreach (var g in d.DrawableModels.High.SelectMany(m => m.Geometries)) if (Environment.GetEnvironmentVariable("ISLA_IDX") is string q && e.NameLower.Contains(q) || g.IndicesCount > 65535 || g.IndicesCount == 0) Console.WriteLine($"INDICES {e.NameLower}: {g.IndicesCount}, vertices {g.VerticesCount}"); foreach (var m in d.DrawableModels.High) { if (m.Geometries.Length == 0) Console.WriteLine($"empty model {e.NameLower}"); foreach (var g in m.Geometries) { gi++; if (g.VerticesCount == 0 || g.IndicesCount == 0 || g.VerticesCount > 65535 || g.IndicesCount % 3 != 0) Console.WriteLine($"odd geometry {e.NameLower}: {g.VerticesCount} vertices {g.IndicesCount} indices"); } } if (gi == 0) Console.WriteLine($"no geometry {e.NameLower}"); if (gi > 200) Console.WriteLine($"many geometries {e.NameLower}: {gi}");
            if (d.LightAttributes?.data_items?.Length > 100) Console.WriteLine($"lights {e.NameLower}: {d.LightAttributes.data_items.Length}");
        }
        Console.WriteLine($"{n} archetypes checked"); return 0;
    }
    // without <in.rpf> <out.rpf> <regex> [old.rpf]: a copy of the pack minus the entries whose name matches (with old.rpf: only entries that pack did not have), to find a bad file in game
    public static int Without(string a, string b, string rx, string old)
    {
        File.Copy(a, b, true); RpfFile Open(string p) { var f = new RpfFile(Path.GetFullPath(p), Path.GetFileName(p)); f.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); return f; }
        var had = old == null ? new HashSet<string>() : Explore.AllEntriesDeep(Open(old)).Select(e => e.NameLower).ToHashSet(); var kill = Explore.AllEntriesDeep(Open(b)).Where(e => e is RpfFileEntry && System.Text.RegularExpressions.Regex.IsMatch(e.NameLower, rx) && !had.Contains(e.NameLower)).ToList();
        foreach (var e in kill) RpfFile.DeleteEntry(e); Console.WriteLine($"{b}: {kill.Count} entries removed, {Explore.AllEntriesDeep(Open(b)).Count()} left"); return 0;
    }
    // diff <a.rpf> <b.rpf>: entries whose content differs (decompressed), missing or added
    static int Lim = int.TryParse(Environment.GetEnvironmentVariable("ISLA_DIFFALL"), out int dl) ? dl : 8;
    public static int Diff(string a, string b)
    {
        Dictionary<string, byte[]> Load(string p) { var r = new RpfFile(Path.GetFullPath(p), Path.GetFileName(p)); r.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var d = new Dictionary<string, byte[]>(); foreach (var e in Explore.AllEntriesDeep(r)) if (e is RpfFileEntry fe && !e.NameLower.EndsWith(".rpf")) d[e.Path[(e.Path.IndexOf('\\') + 1)..]] = fe.File.ExtractFile(fe); return d; }
        var A = Load(a); var B = Load(b); int same = 0; var ext = new Dictionary<string, int>();
        foreach (var k in A.Keys.Union(B.Keys).OrderBy(k => k)) { A.TryGetValue(k, out var x); B.TryGetValue(k, out var y); if (x != null && y != null && x.AsSpan().SequenceEqual(y)) { same++; continue; } string t = Path.GetExtension(k); int n = ext[t] = ext.GetValueOrDefault(t) + 1; int at = 0, cnt = 0; if (x != null && y != null) { for (int q = 0; q < Math.Min(x.Length, y.Length); q++) if (x[q] != y[q]) { if (cnt++ == 0) at = q; } } if (n <= Lim) Console.WriteLine($"differs {k}: {x?.Length} / {y?.Length}, {cnt} bytes, first at {at}"); }
        Console.WriteLine($"{same} equal; different: {string.Join(" ", ext.Select(e => e.Key + " " + e.Value))}"); return 0;
    }
    // sizes <dlc.rpf>: every resource with its packed size, memory pages and biggest page (what the game's streamer has to accept)
    public static int Sizes(string path)
    {
        var rpf = new RpfFile(Path.GetFullPath(path), Path.GetFileName(path)); rpf.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var rows = new List<(string n, long packed, long real, long v, long g, uint vf, uint gf, int ver)>(); var names = new Dictionary<string, int>();
        foreach (var e in Explore.AllEntriesDeep(rpf))
            if (e is RpfResourceFileEntry r) { rows.Add((e.NameLower, r.FileSize, r.GetFileSize(), r.SystemFlags.Size, r.GraphicsFlags.Size, r.SystemFlags.Value, r.GraphicsFlags.Value, r.Version)); names[e.NameLower] = names.GetValueOrDefault(e.NameLower) + 1; }
        Console.WriteLine($"{rows.Count} resources, repeated names: {string.Join(" ", names.Where(k => k.Value > 1).Select(k => k.Key + "x" + k.Value).Take(12))}");
        foreach (var g in rows.GroupBy(r => Path.GetExtension(r.n))) Console.WriteLine($"{g.Key}: {g.Count()}, max packed {g.Max(r => r.real) >> 10} KB, max virtual {g.Max(r => r.v) >> 10} KB, max graphics {g.Max(r => r.g) >> 10} KB, versions {string.Join("/", g.Select(r => r.ver).Distinct())}");
        foreach (var r in rows.OrderByDescending(r => r.v + r.g).Take(14)) Console.WriteLine($"  {r.n,-34} field {r.packed,9} real {r.real,9} virtual {r.v >> 10,6} KB graphics {r.g >> 10,6} KB flags {r.vf:X8} {r.gf:X8}");
        return 0;
    }
    public static int Run(string path)
    {
        var rpf = new RpfFile(Path.GetFullPath(path), Path.GetFileName(path));
        rpf.ScanStructure(null, e => Console.WriteLine("ERROR " + e));
        int ok = 0, bad = 0, verts = 0;
        foreach (var e in Explore.AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe) continue;
            try
            {
                var n = e.NameLower;
                if (n.EndsWith(".ydr")) { var y = RpfFile.GetFile<YdrFile>(e); var d = y.Drawable; if (d == null) throw new Exception("no drawable"); foreach (var m in d.DrawableModels.High) foreach (var g in m.Geometries) verts += g.VerticesCount; }
                else if (n.EndsWith(".ybn")) { var y = RpfFile.GetFile<YbnFile>(e); if (y.Bounds == null) throw new Exception("no bounds"); }
                else if (n.EndsWith(".ytyp")) { var y = RpfFile.GetFile<YtypFile>(e); Console.WriteLine($"ytyp {y.AllArchetypes?.Length} archetypes"); }
                else if (n.EndsWith(".ymap")) { var y = RpfFile.GetFile<YmapFile>(e); Console.WriteLine($"ymap {y.AllEntities?.Length} entities, extents {y._CMapData.streamingExtentsMin} {y._CMapData.streamingExtentsMax}"); }
                else if (n.EndsWith(".ymf")) { var data = fe.File.ExtractFile(fe); Console.WriteLine("ymf " + data.Length + " bytes:"); Console.WriteLine(MetaXml.GetXml(fe, data, out string fn, "")); }
                else if (n.EndsWith(".xml") && Environment.GetEnvironmentVariable("ISLA_SHOWXML") == "1") Console.WriteLine(System.Text.Encoding.UTF8.GetString(fe.File.ExtractFile(fe)));
                else Console.WriteLine("file " + e.Path + " " + fe.FileSize);
                ok++;
            }
            catch (Exception ex) { bad++; Console.WriteLine("BAD " + e.Path + ": " + ex.Message); }
        }
        Console.WriteLine($"{ok} ok, {bad} bad, {verts} vertices");
        return bad == 0 ? 0 : 1;
    }
}
