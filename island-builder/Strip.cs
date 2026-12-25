// Finishes the Mile High Club site in the base map: the construction entities of the dt1_21 ymaps are sunk 1000 m
// underground (moving instead of deleting keeps the LOD parent/child indices valid), the ground stays.
using CodeWalker.GameFiles;
using SharpDX;

static class MhcStrip
{
    // the block's ground, by hash: the heist patch (hei_dt1_21*.ymap) uses the same archetypes, but their names are unknown
    // to JenkIndex when only update.rpf is open, so a name check silently sank the ground there
    // what stays of the block: the metro station and its sidewalk strip, the street rails, the bridge
    static readonly HashSet<uint> Keep = new[] { "dt1_21_station", "dt1_21_station_f1", "dt1_21_station_f2", "dt1_21_gd1_rl1", "dt1_21_gd1_rl1_b", "dt1_21_gd1_rl2",
        "dt1_21_gd1_rl2_b", "dt1_21_gd1_rl3", "dt1_21_gd1_rl3_b", "dt1_21_bridge_d", "dt1_21_sd" }.Select(n => JenkHash.GenHash(n)).ToHashSet();
    // the block's old ground (dirt, decals, site details): the plaza (Plaza.cs) replaces it, wherever its origin is
    static readonly HashSet<uint> OldGround = new[] { "dt1_21_ground1", "dt1_21_ground1_decals", "dt1_21_ground2", "dt1_21_ground2_decals", "dt1_21_detail21",
        "dt1_21_detail" /* the site's torn netting, right in front of the lobby */, "dt1_21_gd1_d002", "dt1_21_gd1_d002_d", "dt1_21_gd1_dz1", "dt1_21_gd1_dz2", "dt1_21_gd1_dz3", "dt1_21_gd1_dz4", "dt1_21_gd1_dz5", "dt1_21_dz4_b",
        "dt1_21_glue2a", "dt1_21_gren_decal", "dt1_21_parkinghut", "dt1_21_b1_dx10", "dt1_21_b1_dx11", "dt1_21_build1_mesh1", "dt1_21_detail_b", "dt1_21_detail_c" }
        .Select(n => JenkHash.GenHash(n)).Concat(new uint[] { 2565211432u, 1147611394u, 4001077453u }).ToHashSet();   // + the ground and site LODs
    static readonly string[] SiteProps = { "prop_barier_conc", "prop_fnclink", "prop_fnc_omesh", "prop_roadcone", "prop_barrier_work", "prop_metal_plates", "prop_pipes",
        "prop_cementmixer", "prop_woodpile", "prop_cons_", "prop_cablespool", "prop_worklight", "prop_towercrane", "prop_ind_light_03", "prop_weeddry", "prop_weeddead",
        "prop_conc_blocks", "prop_portacabin", "prop_skip_", "prop_generator", "prop_sandbag", "prop_rub_", "prop_conslift", "prop_shuttering", "prop_ind_light",
        "prop_wall_light_01a", "prop_wall_light_02a", "dt1_21_b1_dx", "dt1_21_cloth", "dt1_21_scaf" };

    internal static (double u, double v) UV(double x, double y)
    {
        double r = Build.MHC_H * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r), dx = x - Build.MHC_X, dy = y - Build.MHC_Y;
        return (dx * c + dy * s, -dx * s + dy * c);
    }

    internal static bool RoadProp(string n) => RoadSiteProps.Contains(n) || SiteProps.Any(n.StartsWith);
    internal static bool Sink(string name, uint hash, Vector3 p)
    {
        if (Keep.Contains(hash)) return false;
        if (OldGround.Contains(hash)) return true;
        var (u, v) = UV(p.X, p.Y);
        if (u >= -45 && u <= 100 && v >= -180 && v <= 65 && SiteProps.Any(name.StartsWith)) return true;   // construction leftovers anywhere on the block
        if (u >= -28.5 && u <= 85 && v >= -48 && v <= 48) return true;            // inside the podium/tower: all of it
        if (u >= Build.ANX_U0 - 1 && u <= Build.ANX_U1 + 1 && v >= Build.ANX_V0 - 1 && v <= Build.ANX_V1 + 1) return true;   // the annex (the second construction site)
        if (u >= -30 && u <= 75 && v >= -150 && v <= -48 && p.Z > 30) return true;   // around it: the site's crane, scaffolds and LODs
        if (u >= -6 && u <= 4 && v >= -146 && v <= -136) return true;                // the crane's base
        return u >= -31 && u <= 88 && v >= -60 && v <= 54 && p.Z > 40;             // around it: only what stands high (cranes, LODs)
    }

    public static void Ymaps(string gtaDir, string rpfRel, string outDir)
    {
        Directory.CreateDirectory(outDir);
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var e in Explore.AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe || !e.Path.Contains("downtown_01_metadata.rpf") || !(e.NameLower.StartsWith("dt1_21") || e.NameLower.StartsWith("hei_dt1_21")) || !e.NameLower.EndsWith(".ymap")) continue;
            if (e.NameLower.Contains("consite")) continue;
            var y = RpfFile.GetFile<YmapFile>(fe);
            if (y?.AllEntities == null) continue;
            int n = 0;
            foreach (var en in y.AllEntities)
            {
                var d = en._CEntityDef;
                if (!Sink(JenkIndex.GetString(d.archetypeName), d.archetypeName.Hash, d.position)) continue;
                en._CEntityDef.position = new Vector3(d.position.X, d.position.Y, d.position.Z - 1000);
                n++;
            }
            if (n == 0) continue;
            File.WriteAllBytes(Path.Combine(outDir, e.NameLower), y.Save());
            Console.WriteLine($"{e.NameLower}: sank {n} of {y.AllEntities.Length}");
        }
    }

    // the streets around the block (dt1_rd1_*) still hold the site's shipping containers, portacabins and barriers:
    // sunk in place in our modded copy of the archive (rpfRel is under the game folder, e.g. mods/x64i.rpf)
    static readonly string[] RoadSiteProps = { "prop_container_01e", "prop_portacabin01" };
    public static void RoadYmaps(string gtaDir, string rpfRel)
    {
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        var edits = new List<(string dir, string name, byte[] data)>();
        foreach (var e in Explore.AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe || !(e.NameLower.StartsWith("dt1_rd1") || e.NameLower.StartsWith("hei_dt1_rd1")) || !e.NameLower.EndsWith(".ymap")) continue;
            var y = RpfFile.GetFile<YmapFile>(fe);
            if (y?.AllEntities == null) continue;
            int n = 0;
            foreach (var en in y.AllEntities)
            {
                var d = en._CEntityDef; string nm = JenkIndex.GetString(d.archetypeName);
                if (Environment.GetEnvironmentVariable("ROADDBG") == "1" && (nm.Contains("container") || nm.Contains("portacabin"))) { var (du, dv) = UV(d.position.X, d.position.Y); Console.WriteLine($"  {e.NameLower} {nm} u {du:0.0} v {dv:0.0} z {d.position.Z:0.0}"); }
                var (u, v) = UV(d.position.X, d.position.Y);
                if (u < -60 || u > 110 || v < -190 || v > 80 || d.position.Z < -100) continue;
                if (!RoadSiteProps.Contains(nm) && !SiteProps.Any(nm.StartsWith)) continue;
                en._CEntityDef.position = new Vector3(d.position.X, d.position.Y, d.position.Z - 1000);
                n++;
            }
            if (n == 0) continue;
            // inner directory of the entry, relative to the archive, nested rpfs included
            string rel = e.Path.Substring(e.Path.IndexOf(".rpf", StringComparison.OrdinalIgnoreCase) + 5).Replace((char)92, '/');
            edits.Add((rel.Substring(0, rel.LastIndexOf('/')), e.NameLower, y.Save()));
            Console.WriteLine($"{e.Path}: sank {n} site props");
        }
        foreach (var (dir, name, data) in edits)
        {
            string tmp = Path.Combine(Path.GetTempPath(), name); File.WriteAllBytes(tmp, data);
            Explore.PutFile(Path.Combine(gtaDir, rpfRel), dir, name, tmp);
        }
    }

    public static void FromXml(string xmlFile, string outFile)
    {
        var doc = new System.Xml.XmlDocument(); doc.Load(xmlFile);
        var data = XmlMeta.GetData(doc, MetaFormat.Ybn, Path.GetDirectoryName(Path.GetFullPath(xmlFile)));
        File.WriteAllBytes(outFile, data);
        Console.WriteLine($"{outFile}: {data.Length} bytes");
    }

    // print the structure of a ybn (from an rpf, or a file on disk) to compare a rebuilt one with the original
    public static void YbnInfo(string gtaDir, string src, string inner)
    {
        YbnFile y;
        if (inner == null) { var data = File.ReadAllBytes(src); var ent = RpfFile.CreateResourceFileEntry(ref data, 43); data = ResourceBuilder.Decompress(data); y = new YbnFile(); y.Load(data, ent); }
        else { var rpf = Explore.OpenRpf(Path.Combine(gtaDir, src), src); var fe = Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>().First(e => e.Path.EndsWith(inner, StringComparison.OrdinalIgnoreCase)); y = RpfFile.GetFile<YbnFile>(fe); Console.WriteLine($"entry {fe.GetType().Name} sys {(fe as RpfResourceFileEntry)?.SystemFlags:X} gfx {(fe as RpfResourceFileEntry)?.GraphicsFlags:X}"); }
        var b = y.Bounds;
        Console.WriteLine($"{b.GetType().Name} box {b.BoxMin} {b.BoxMax} vft {b.FileVFT}");
        if (b is BoundComposite c)
        {
            Console.WriteLine($"children {c.Children?.data_items?.Length} bvh {(c.BVH == null ? "none" : c.BVH.Nodes?.data_items?.Length.ToString())} flags1 {c.ChildrenFlags1?.Length} flags2 {c.ChildrenFlags2?.Length}");
            for (int i = 0; i < c.Children.data_items.Length; i++)
            {
                var g = c.Children.data_items[i] as BoundGeometry;
                var f1 = c.ChildrenFlags1?[i]; var f2 = c.ChildrenFlags2?[i];
                Console.WriteLine($" [{i}] {c.Children.data_items[i].GetType().Name} polys {g?.Polygons?.Length} verts {g?.Vertices?.Length} shrunk {g?.VerticesShrunk?.Length} mats {g?.Materials?.Length} q {g?.Quantum} cg {g?.CenterGeom} f1 {f1?.Flags1}/{f1?.Flags2} f2 {f2?.Flags1}/{f2?.Flags2} bvh {(g as BoundBVH)?.BVH?.Nodes?.data_items?.Length} octants {g?.Octants?.Items?.Length}");
            }
        }
    }

    // every collision child flagged MAP_RIVER (swimmable water that is not in water.xml: rivers, lakes, pools), with its box
    public static void Rivers(string gtaDir, string[] rpfs, double[] box)
    {
        foreach (var r in rpfs)
        {
            var rpf = Explore.OpenRpf(Path.Combine(gtaDir, r), r);
            foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ybn")))
            {
                YbnFile y;
                try { y = RpfFile.GetFile<YbnFile>(fe); } catch { continue; }
                if (y?.Bounds is not BoundComposite c || c.Children?.data_items == null) continue;
                for (int i = 0; i < c.Children.data_items.Length; i++)
                {
                    var f1 = c.ChildrenFlags1?[i]; var f2 = c.ChildrenFlags2?[i];
                    bool riv = (f1?.Flags1 ?? 0).HasFlag(EBoundCompositeFlags.MAP_RIVER) || (f1?.Flags2 ?? 0).HasFlag(EBoundCompositeFlags.MAP_RIVER)
                            || (f2?.Flags1 ?? 0).HasFlag(EBoundCompositeFlags.MAP_RIVER) || (f2?.Flags2 ?? 0).HasFlag(EBoundCompositeFlags.MAP_RIVER);
                    if (!riv) continue;
                    var ch = c.Children.data_items[i];
                    var mn = ch.BoxMin; var mx = ch.BoxMax;
                    if (box != null && (mx.X < box[0] || mn.X > box[2] || mx.Y < box[1] || mn.Y > box[3])) continue;
                    var g = ch as BoundGeometry;
                    var mats = g?.Materials == null ? "" : string.Join(",", g.Materials.Select(m => m.Type.Index).Distinct());
                    Console.WriteLine($"{fe.Name}	[{i}] {ch.GetType().Name}	{mn.X:F1},{mn.Y:F1},{mn.Z:F1}	{mx.X:F1},{mx.Y:F1},{mx.Z:F1}	polys {g?.Polygons?.Length}	mats {mats}	f1 {f1?.Flags1}/{f1?.Flags2}");
                    if (Environment.GetEnvironmentVariable("RIVER_VERTS") == "1" && g?.Polygons != null)
                    {
                        Console.WriteLine($"  flags2 {f2?.Flags1}/{f2?.Flags2} ctr {g.CenterGeom} q {g.Quantum} type {ch.GetType().Name}");
                        foreach (var poly in g.Polygons.Take(400))
                        {
                            if (poly is BoundPolygonTriangle t)
                                Console.WriteLine($"  tri m{t.MaterialIndex} {t.Vertex1} | {t.Vertex2} | {t.Vertex3}");
                            else Console.WriteLine($"  {poly.GetType().Name}");
                        }
                    }
                }
            }
        }
    }

    // a resource exactly as stored in an rpf, as an RSC7 file (to put the original back)
    public static void RawCopy(string gtaDir, string src, string inner, string outFile)
    {
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, src), src);
        var fe = Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>().First(e => e.Path.EndsWith(inner, StringComparison.OrdinalIgnoreCase));
        var data = fe.File.ExtractFile(fe);
        File.WriteAllBytes(outFile, ResourceBuilder.AddResourceHeader(fe, ResourceBuilder.Compress(data)));
        Console.WriteLine($"{fe.Path} -> {outFile}");
    }

    // raw copies (compressed resource + header) of every file named in a list (ex_office_02b_shell.ydr...), wherever it is
    public static void RawNames(string gtaDir, string namesFile, string outDir, string[] rpfs)
    {
        Directory.CreateDirectory(outDir);
        var want = new HashSet<string>(File.ReadAllLines(namesFile).Select(l => l.Trim().ToLowerInvariant()).Where(l => l.Length > 0));
        foreach (var rel in rpfs)
        {
            RpfFile rpf;
            try { rpf = Explore.OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
            {
                // names the ytyp XML could not resolve come as hash_XXXXXXXX: match the file whose name hashes to it
                string key = want.Contains(fe.NameLower) ? fe.NameLower
                    : $"hash_{JenkHash.GenHash(Path.GetFileNameWithoutExtension(fe.NameLower)):x8}{Path.GetExtension(fe.NameLower)}";
                if (!want.Contains(key)) continue;
                var data = fe.File.ExtractFile(fe);
                byte[] outb;
                if (Environment.GetEnvironmentVariable("RESAVE") == "1" && key.EndsWith(".ydr"))   // re-serialised by CodeWalker, like our own models
                {
                    var y = new YdrFile(); y.Load(data, fe); outb = y.Save();
                }
                else outb = ResourceBuilder.AddResourceHeader(fe, ResourceBuilder.Compress(data));
                File.WriteAllBytes(Path.Combine(outDir, key), outb);
                want.Remove(key);
            }
        }
        File.WriteAllLines(Path.Combine(outDir, "missing.txt"), want.OrderBy(x => x));
        Console.WriteLine($"rawnames: {want.Count} not found: " + string.Join(" ", want.Take(40)));
    }

    // Neutralises the construction site's collision IN PLACE in the original ybn: the file keeps Rockstar's exact layout
    // (a ybn rebuilt by CodeWalker was ignored by the game: no collision at all in the block), only the chosen polygons
    // become degenerate (triangles/boxes collapse onto one vertex, spheres/capsules/cylinders get a zero radius).
    public static void YbnNeutralise(string gtaDir, string src, string inner, string outFile)
    {
        var rpf = Explore.OpenRpf(Path.Combine(gtaDir, src), src);
        var fe = Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>().First(e => e.Path.EndsWith(inner, StringComparison.OrdinalIgnoreCase));
        var data = fe.File.ExtractFile(fe);
        var y = new YbnFile(); y.Load(data, fe);
        var kids = y.Bounds is BoundComposite c ? c.Children.data_items : new[] { y.Bounds };
        double r = Build.MHC_H * Math.PI / 180, cs = Math.Cos(r), sn = Math.Sin(r);
        (double u, double v) UVw(double x, double yy) { double dx = x - Build.MHC_X, dy = yy - Build.MHC_Y; return (dx * cs + dy * sn, -dx * sn + dy * cs); }
        bool Pod(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= -28.5 && u <= 85 && v >= -48 && v <= 48; }
        bool Near(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= -31 && u <= 88 && v >= -60 && v <= 54; }
        bool AnxNear(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= -30 && u <= 75 && v >= -150 && v <= -48; }
        bool Crane(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= -6 && u <= 4 && v >= -146 && v <= -136; }
        bool Block(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= -28.5 && u <= 100 && v >= -180 && v <= 65; }
        bool Anx(Vector3 p) { var (u, v) = UVw(p.X, p.Y); return u >= Build.ANX_U0 - 0.5 && u <= Build.ANX_U1 + 0.5 && v >= Build.ANX_V0 - 0.5 && v <= Build.ANX_V1 + 0.5; }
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
                double zc = pts.Average(q => q.Z), zmin = pts.Min(q => q.Z);
                bool kill = pts.All(Pod) ? zc > 29.5 : pts.All(Anx) || pts.All(Crane) || (pts.All(Near) && zmin > 40) || (pts.All(AnxNear) && zmin > 30)
                            || (pts.All(Block) && pts.Max(q => q.Z) < 36);   // the old ground and site of the block: the plaza has its own collision
                if (!kill) continue;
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
                    default:   // sphere, capsule, cylinder: radius at +4
                        BitConverter.GetBytes(0.0001f).CopyTo(data, o + 4);
                        if (poly is not BoundPolygonSphere) Array.Copy(data, o + 2, data, o + 8, 2);
                        break;
                }
                done++;
            }
        }
        File.WriteAllBytes(outFile, ResourceBuilder.AddResourceHeader(fe, ResourceBuilder.Compress(data)));
        Console.WriteLine($"{fe.Path}: neutralised {done} of {total} polygons -> {outFile}");
    }
}
