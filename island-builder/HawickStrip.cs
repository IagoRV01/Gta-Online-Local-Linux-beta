// Clears GTA's hw1_27 construction site (Hawick) for Hawick Gardens (Hawick.cs), in our modded copies of the archives:
//  - hwymaps: in hw1_27*.ymap / hei_hw1_27*.ymap every entity on the site is sunk 1000 m (moving keeps the LOD indices
//    valid): the frames, scaffolds, cloths, cranes and site props, and their LODs; the ground, the sidewalks' pieces and the
//    ground LOD stay (the new ground lies on top of them);
//  - hwybn: in hw1_27_0.ybn (and its hi@ / ma@ variants) every polygon on the site that rises above the new ground (the
//    site's fences, cabins and hoarding also sat in the streets' and the freeway's collision, hw1_rd*_N / fwy_01_N: there
//    only what lies wholly inside the block goes; hwyscan lists what is still solid on the block;
//    frames' slabs, columns, stairs, the cranes' bases) is collapsed in place, the dirt below the new ground stays.
// Both work on an archive under the game folder (mods/x64j.rpf, mods/update/update.rpf) and write the files back into it.
using CodeWalker.GameFiles;
using SharpDX;
using System.Text.Json;

static class HawickStrip
{
    internal static (double u, double v) UV(double x, double y)
    {
        double r = Build.HG_H * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r), dx = x - Build.HG_X, dy = y - Build.HG_Y;
        return (dx * c + dy * s, -dx * s + dy * c);
    }
    const double U = 63.7, V = 76.4;
    static bool In(double x, double y, double m) { var (u, v) = UV(x, y); return Math.Abs(u) <= U + m && Math.Abs(v) <= V + m; }
    // nothing of the block stays: its ground comes back as trimmed copies (HW27.cs), without the site and its hoarding
    static readonly string[] KeepNames = { };
    static readonly string[] KeepPrefix = { };
    static readonly HashSet<uint> KeepHash = new() { };
    static readonly string[] SiteProps = { "prop_towercrane", "prop_cons_", "prop_skip_", "prop_diggerbkt", "prop_oil_wellhead", "prop_tunnel_liner", "prop_pile_dirt",
        "prop_woodpile", "prop_weeddry", "prop_weeds_", "prop_ind_light", "prop_fnclink", "prop_barier_conc", "prop_wall_light", "prop_cablespool", "prop_generator",
        "prop_portaloo", "prop_roadcone", "prop_barrier_work", "prop_worklight", "prop_cementmixer", "prop_conc_blocks", "prop_portacabin", "prop_sandbag", "prop_rub_",
        "prop_conslift", "prop_shuttering", "prop_metal_plates", "prop_pipes", "prop_fnc_omesh", "prop_oiltub", "prop_wheelbarrow", "prop_tool_", "prop_paint_",
        "prop_container", "prop_plywoodpile", "prop_const_fence", "prop_storagetank", "prop_barrier_wat" };

    static bool street, freeway;   // a street ymap (hw1_rd*): construction props round the block, loose props inside it; the freeway's: loose props inside it
    internal static bool Sink(string name, uint hash, Vector3 p, bool st, bool fw) { street = st; freeway = fw; return Sink(name, hash, p); }
    static bool Sink(string name, uint hash, Vector3 p)
    {
        if (name == "hw1_27_det_a_06") return true;   // comes back trimmed (HW27.cs)
        if (KeepHash.Contains(hash) || KeepNames.Contains(name) || KeepPrefix.Any(name.StartsWith)) return false;
        if (freeway) return name.StartsWith("prop_") && In(p.X, p.Y, -1);
        if (street) return (SiteProps.Any(name.StartsWith) && In(p.X, p.Y, 10))      // the streets' ymaps: the site's leftovers,
                || ((name.StartsWith("prop_") || name.StartsWith("hw1_props_")) && In(p.X, p.Y, -1));   // and the palms, bushes, lamps and
                                                                                         // overhead cables standing in the block
        if (SiteProps.Any(name.StartsWith)) return In(p.X, p.Y, 12);   // construction leftovers round the block too
        if (name.StartsWith("hw1_27") || string.IsNullOrEmpty(name) || name == hash.ToString()) return In(p.X, p.Y, 6);   // the block's own pieces and LODs
        return In(p.X, p.Y, 1.5);                                       // anything else standing on the block (bushes on the dirt, at its edge...)
    }

    static List<(string dir, string name, byte[] data)> Edits = new();
    static void Put(string gtaDir, string rpfRel)
    {
        foreach (var (dir, name, data) in Edits)
        {
            string tmp = Path.Combine(Path.GetTempPath(), name.Replace('@', '_')); File.WriteAllBytes(tmp, data);
            Explore.PutFile(Path.Combine(gtaDir, rpfRel), dir, name, tmp);
        }
        Edits.Clear();
    }
    static string InnerDir(RpfEntry e)
    {
        string rel = e.Path.Substring(e.Path.IndexOf(".rpf", StringComparison.OrdinalIgnoreCase) + 5).Replace((char)92, '/');
        return rel.Substring(0, rel.LastIndexOf('/'));
    }

    public static void Ymaps(string gtaDir, string rpfRel)
    {
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        var loaded = new List<(RpfFileEntry e, YmapFile y, bool changed)>();
        foreach (var e in Explore.AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe || !e.NameLower.EndsWith(".ymap")) continue;
            bool site = e.NameLower.StartsWith("hw1_27") || e.NameLower.StartsWith("hei_hw1_27");
            street = e.NameLower.StartsWith("hw1_rd") || e.NameLower.StartsWith("hei_hw1_rd");
            freeway = e.NameLower.StartsWith("fwy_01") || e.NameLower.StartsWith("hei_fwy_01");   // only what stands inside the block
            if (freeway) street = false;
            if (!site && !street && !freeway) continue;
            var y = RpfFile.GetFile<YmapFile>(fe);
            if (y?.AllEntities == null) continue;
            int n = 0;
            foreach (var en in y.AllEntities)
            {
                var d = en._CEntityDef;
                if (d.position.Z < -500) continue;   // already sunk
                if (!Sink(JenkIndex.GetString(d.archetypeName), d.archetypeName.Hash, d.position)) continue;
                en._CEntityDef.position = new Vector3(d.position.X, d.position.Y, d.position.Z - 1000);
                n++;
            }
            Console.WriteLine($"{e.Path}: sank {n} of {y.AllEntities.Length}");
            loaded.Add((fe, y, n > 0));
        }
        // the LODs left drawing what is gone: a LOD (the streets' combined prop LODs, hw1_props_combo*_slod) whose children
        // were all sunk would still show the site's palms and lamps from afar and vanish as you come near
        for (int k = 0; k < loaded.Count; k++)
        {
            var (pe, py, pch) = loaded[k];
            uint ph = JenkHash.GenHash(Path.GetFileNameWithoutExtension(pe.NameLower));
            var kids = new Dictionary<int, (int all, int alive)>();
            foreach (var (_, ky, _) in loaded)
            {
                if (ky._CMapData.parent != ph || ky.AllEntities == null) continue;
                foreach (var en in ky.AllEntities)
                {
                    int pi = en._CEntityDef.parentIndex;
                    if (pi < 0) continue;
                    var c = kids.GetValueOrDefault(pi);
                    kids[pi] = (c.all + 1, c.alive + (en._CEntityDef.position.Z < -500 ? 0 : 1));
                }
            }
            int m = 0;
            for (int i = 0; i < py.AllEntities.Length; i++)
            {
                var d = py.AllEntities[i]._CEntityDef;
                if (d.position.Z < -500 || !kids.TryGetValue(i, out var c) || c.alive > 0) continue;
                py.AllEntities[i]._CEntityDef.position = new Vector3(d.position.X, d.position.Y, d.position.Z - 1000);
                m++;
            }
            if (m > 0) { Console.WriteLine($"{pe.Path}: sank {m} LODs whose children are all gone"); loaded[k] = (pe, py, true); }
        }
        foreach (var (fe, y, changed) in loaded) if (changed) Edits.Add((InnerDir(fe), fe.NameLower, y.Save()));
        Put(gtaDir, rpfRel);
    }

    // the new ground (Hawick.cs hawick_ground.json), to tell the frames from the dirt
    static double[] G; static double Gu0, Gv0, Gst; static int Gnu, Gnv;
    static double GroundAt(double u, double v)
    {
        double i = Math.Clamp((u - Gu0) / Gst, 0, Gnu - 1.001), j = Math.Clamp((v - Gv0) / Gst, 0, Gnv - 1.001);
        int a = (int)i, b = (int)j; double fa = i - a, fb = j - b;
        double Z(int x, int y) => G[y * Gnu + x];
        return (Z(a, b) * (1 - fa) + Z(a + 1, b) * fa) * (1 - fb) + (Z(a, b + 1) * (1 - fa) + Z(a + 1, b + 1) * fa) * fb;
    }
    // hwyroad <rpf> <hawick_ground.json>: the upward-facing collision triangles on the block lying well below the new ground
    // (roads in their trenches, the old dirt), one per line: file, material type, then u v z of the three corners
    public static void YbnRoad(string gtaDir, string rpfRel, string groundJson)
    {
        var jg = JsonDocument.Parse(File.ReadAllText(groundJson)).RootElement;
        Gu0 = jg.GetProperty("u0").GetDouble(); Gv0 = jg.GetProperty("v0").GetDouble(); Gst = jg.GetProperty("step").GetDouble();
        Gnu = jg.GetProperty("nu").GetInt32(); Gnv = jg.GetProperty("nv").GetInt32();
        G = jg.GetProperty("z").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        var ci = System.Globalization.CultureInfo.InvariantCulture;
        foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            if (!fe.NameLower.EndsWith(".ybn") || fe.NameLower.StartsWith("islaneon")) continue;
            YbnFile y;
            try { var data = fe.File.ExtractFile(fe); y = new YbnFile(); y.Load(data, fe); } catch { continue; }
            if (y.Bounds == null) continue;
            var bb0 = y.Bounds.BoxMin; var bb1 = y.Bounds.BoxMax;
            if (!(In(bb0.X, bb0.Y, 200) || In(bb1.X, bb1.Y, 200) || In((bb0.X + bb1.X) / 2, (bb0.Y + bb1.Y) / 2, 200))) continue;
            var kids = y.Bounds is BoundComposite c ? c.Children.data_items : new[] { y.Bounds };
            foreach (var b in kids)
            {
                if (b is not BoundGeometry g || g.Polygons == null) continue;
                for (int i = 0; i < g.Polygons.Length; i++)
                {
                    if (g.Polygons[i] is not BoundPolygonTriangle t) continue;
                    var idx = new[] { t.vertIndex1, t.vertIndex2, t.vertIndex3 };
                    if (idx.Distinct().Count() < 3) continue;
                    var p = idx.Select(k => g.GetVertex(k) + g.CenterGeom).ToArray();
                    double cx = p.Average(q => q.X), cy = p.Average(q => q.Y);
                    if (!In(cx, cy, 4)) continue;
                    var n = Vector3.Normalize(Vector3.Cross(p[1] - p[0], p[2] - p[0]));
                    if (Math.Abs(n.Z) < 0.6) continue;
                    var (cu, cv) = UV(cx, cy);
                    if (p.Max(q => q.Z) > GroundAt(cu, cv) - 0.8) continue;
                    var uvz = p.Select(q => { var (u, v) = UV(q.X, q.Y); return string.Format(ci, "{0:0.00} {1:0.00} {2:0.00}", u, v, q.Z); });
                    Console.WriteLine($"{fe.NameLower}	{g.GetMaterial(i).Type.Index}	{string.Join(" ", uvz)}");
                }
            }
        }
    }

    // hwymat <rpf> <margin>: the upward-facing collision triangles on the block and this far round it, with their material
    // (what is road, kerb, pavement, grass where the block meets its streets), one per line: file, material, u v z x3
    public static void YbnMat(string gtaDir, string rpfRel, double margin)
    {
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        var ci = System.Globalization.CultureInfo.InvariantCulture;
        foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            if (!fe.NameLower.EndsWith(".ybn") || fe.NameLower.StartsWith("islaneon")) continue;
            YbnFile y;
            try { var data = fe.File.ExtractFile(fe); y = new YbnFile(); y.Load(data, fe); } catch { continue; }
            if (y.Bounds == null) continue;
            var bb0 = y.Bounds.BoxMin; var bb1 = y.Bounds.BoxMax;
            if (!(In(bb0.X, bb0.Y, 200) || In(bb1.X, bb1.Y, 200) || In((bb0.X + bb1.X) / 2, (bb0.Y + bb1.Y) / 2, 200))) continue;
            var kids = y.Bounds is BoundComposite c ? c.Children.data_items : new[] { y.Bounds };
            foreach (var b in kids)
            {
                if (b is not BoundGeometry g || g.Polygons == null) continue;
                for (int i = 0; i < g.Polygons.Length; i++)
                {
                    if (g.Polygons[i] is not BoundPolygonTriangle t) continue;
                    var idx = new[] { t.vertIndex1, t.vertIndex2, t.vertIndex3 };
                    if (idx.Distinct().Count() < 3) continue;
                    var p = idx.Select(k => g.GetVertex(k) + g.CenterGeom).ToArray();
                    double cx = p.Average(q => q.X), cy = p.Average(q => q.Y);
                    if (!In(cx, cy, margin)) continue;
                    var n = Vector3.Normalize(Vector3.Cross(p[1] - p[0], p[2] - p[0]));
                    if (Math.Abs(n.Z) < 0.6) continue;
                    var uvz = p.Select(q => { var (u, v) = UV(q.X, q.Y); return string.Format(ci, "{0:0.00} {1:0.00} {2:0.00}", u, v, q.Z); });
                    var mt = g.GetMaterial(i).Type;
                    Console.WriteLine($"{fe.NameLower}	{mt.Index}:{mt}	{string.Join(" ", uvz)}");
                }
            }
        }
    }

    // hwyscan <rpf> <hawick_ground.json>: every collision file (any name) with polygons on the block that stick up through the
    // new ground: what is still solid there that you can't see (the hw1_27 ones are collapsed by hwybn)
    public static void YbnScan(string gtaDir, string rpfRel, string groundJson)
    {
        var jg = JsonDocument.Parse(File.ReadAllText(groundJson)).RootElement;
        Gu0 = jg.GetProperty("u0").GetDouble(); Gv0 = jg.GetProperty("v0").GetDouble(); Gst = jg.GetProperty("step").GetDouble();
        Gnu = jg.GetProperty("nu").GetInt32(); Gnv = jg.GetProperty("nv").GetInt32();
        G = jg.GetProperty("z").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            if (!fe.NameLower.EndsWith(".ybn") || fe.NameLower.StartsWith("islaneon")) continue;
            YbnFile y;
            try { var data = fe.File.ExtractFile(fe); y = new YbnFile(); y.Load(data, fe); } catch { continue; }
            if (y.Bounds == null) continue;
            var bb0 = y.Bounds.BoxMin; var bb1 = y.Bounds.BoxMax;
            if (!(In(bb0.X, bb0.Y, 200) || In(bb1.X, bb1.Y, 200) || In((bb0.X + bb1.X) / 2, (bb0.Y + bb1.Y) / 2, 200))) continue;
            var kids = y.Bounds is BoundComposite c ? c.Children.data_items : new[] { y.Bounds };
            var hits = new Dictionary<string, (int n, double hmax, double u, double v)>();
            foreach (var b in kids)
            {
                if (b is not BoundGeometry g || g.Polygons == null) continue;
                for (int i = 0; i < g.Polygons.Length; i++)
                {
                    var poly = g.Polygons[i];
                    var idx = poly switch
                    {
                        BoundPolygonTriangle t => new[] { t.vertIndex1, t.vertIndex2, t.vertIndex3 },
                        BoundPolygonBox x => new[] { (int)x.boxIndex1, x.boxIndex2, x.boxIndex3, x.boxIndex4 },
                        BoundPolygonSphere sp => new[] { (int)sp.sphereIndex },
                        BoundPolygonCapsule ca => new[] { (int)ca.capsuleIndex1, ca.capsuleIndex2 },
                        BoundPolygonCylinder cy => new[] { (int)cy.cylinderIndex1, cy.cylinderIndex2 },
                        _ => null
                    };
                    if (idx == null) continue;
                    if (idx.Distinct().Count() < idx.Length && !(poly is BoundPolygonSphere)) continue;   // collapsed already (hwybn)
                    if (poly is BoundPolygonSphere ps && ps.sphereRadius < 0.01f) continue;
                    var pts = idx.Select(k => g.GetVertex(k) + g.CenterGeom).ToArray();
                    double cx = pts.Average(p => p.X), cy2 = pts.Average(p => p.Y);
                    if (!In(cx, cy2, -0.5)) continue;
                    var (cu, cv) = UV(cx, cy2);
                    double h = pts.Max(p => p.Z) - GroundAt(cu, cv);
                    if (h < 0.15 || h > 60) continue;
                    int mi = poly.MaterialIndex; string key = $"{poly.GetType().Name.Replace("BoundPolygon", "")} mat{mi}";
                    var cur = hits.TryGetValue(key, out var q) ? q : (0, 0, cu, cv);
                    hits[key] = (cur.n + 1, Math.Max(cur.hmax, h), cur.u, cur.v);
                }
            }
            foreach (var kv in hits) Console.WriteLine($"{fe.Path}	{kv.Key}	{kv.Value.n} polys up to {kv.Value.hmax:0.00} m, e.g. u {kv.Value.u:0} v {kv.Value.v:0}");
        }
    }

    public static void Ybns(string gtaDir, string rpfRel, string groundJson)
    {
        var jg = JsonDocument.Parse(File.ReadAllText(groundJson)).RootElement;
        Gu0 = jg.GetProperty("u0").GetDouble(); Gv0 = jg.GetProperty("v0").GetDouble(); Gst = jg.GetProperty("step").GetDouble();
        Gnu = jg.GetProperty("nu").GetInt32(); Gnv = jg.GetProperty("nv").GetInt32();
        G = jg.GetProperty("z").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            string nm = fe.NameLower;
            if (!nm.EndsWith(".ybn")) continue;
            string bare = nm.Contains('@') ? nm.Substring(nm.IndexOf('@') + 1) : nm;
            bool siteYbn = bare.StartsWith("hw1_27");
            // the streets' and the freeway's collision carried the site's fences, cabins and hoarding (and a barrier) on the
            // block too: only what lies wholly inside it goes
            bool streetYbn = bare.StartsWith("hw1_rd") || bare.StartsWith("hei_hw1_rd") || bare.StartsWith("fwy_01") || bare.StartsWith("hei_fwy_01");
            if (!siteYbn && !streetYbn) continue;
            var data = fe.File.ExtractFile(fe);
            var y = new YbnFile(); y.Load(data, fe);
            var kids = y.Bounds is BoundComposite c ? c.Children.data_items : new[] { y.Bounds };
            int done = 0, total = 0;
            foreach (var b in kids)
            {
                if (b is not BoundGeometry g || g.Polygons == null) continue;
                long baseOff = (long)(g.PolygonsPointer & 0x0FFFFFFF);
                for (int i = 0; i < g.Polygons.Length; i++)
                {
                    var poly = g.Polygons[i]; total++;
                    var idx = poly switch
                    {
                        BoundPolygonTriangle t => new[] { t.vertIndex1, t.vertIndex2, t.vertIndex3 },
                        BoundPolygonBox x => new[] { (int)x.boxIndex1, x.boxIndex2, x.boxIndex3, x.boxIndex4 },
                        BoundPolygonSphere sp => new[] { (int)sp.sphereIndex },
                        BoundPolygonCapsule ca => new[] { (int)ca.capsuleIndex1, ca.capsuleIndex2 },
                        BoundPolygonCylinder cy => new[] { (int)cy.cylinderIndex1, cy.cylinderIndex2 },
                        _ => null
                    };
                    if (idx == null) continue;
                    var pts = idx.Select(k => g.GetVertex(k) + g.CenterGeom).ToArray();
                    double cx = pts.Average(p => p.X), cy2 = pts.Average(p => p.Y);
                    var (cu, cv) = UV(cx, cy2);
                    if (idx.Distinct().Count() < idx.Length && !(poly is BoundPolygonSphere)) continue;   // collapsed already
                    if (pts.All(p => In(p.X, p.Y, -0.3)))
                    {
                        if (pts.Max(p => p.Z) <= GroundAt(cu, cv) + 0.1) continue;   // the dirt under the new ground
                    }
                    else if (streetYbn)
                    {   // a solid (box, cylinder...) standing on the block's edge: a hoarding post; the kerbs (triangles) stay
                        if (poly is BoundPolygonTriangle || !In(cx, cy2, -0.3) || pts.Max(p => p.Z) <= GroundAt(cu, cv) + 0.3) continue;
                    }
                    else if (!(In(cx, cy2, 4) && pts.Max(p => p.Z) > GroundAt(Math.Clamp(cu, -U, U), Math.Clamp(cv, -V, V)) + 0.7)) continue;   // the hoarding along the edges
                    long o = baseOff + i * 16;
                    switch (poly)
                    {
                        case BoundPolygonTriangle:
                            ushort i1 = BitConverter.ToUInt16(data, (int)o + 4);
                            for (int k = 6; k <= 8; k += 2) { ushort cur = BitConverter.ToUInt16(data, (int)o + k); BitConverter.GetBytes((ushort)((cur & 0x8000) | (i1 & 0x7FFF))).CopyTo(data, o + k); }
                            break;
                        case BoundPolygonBox:
                            for (int k = 6; k <= 10; k += 2) Array.Copy(data, o + 4, data, o + k, 2);
                            break;
                        default:
                            BitConverter.GetBytes(0.0001f).CopyTo(data, o + 4);
                            if (poly is not BoundPolygonSphere) Array.Copy(data, o + 2, data, o + 8, 2);
                            break;
                    }
                    done++;
                }
            }
            Console.WriteLine($"{fe.Path}: collapsed {done} of {total} polygons");
            if (done > 0) Edits.Add((InnerDir(fe), nm, ResourceBuilder.AddResourceHeader(fe, ResourceBuilder.Compress(data))));
        }
        Put(gtaDir, rpfRel);
    }
}
