// siteclean list|apply <rpf under the game folder>... : Rockstar's two building sites (dt1_21 downtown, hw1_27 in Hawick) out of EVERY archive that holds
// a copy of them, in one go. Until 2026-12-25 this was a string of commands run by hand on one archive after the other (mhcymaps, roadsink, hwymaps, ybnneutral, hwybn,
// lodlights, farcut): the downtown maps of patchday1ng/2ng/27ng were never done, and the last of those is the one the game takes until it switches to the
// Online map set, so the whole site stood there again for the first half minute (and always with that set turned off).
//  1 maps       the sites' entities sink 1000 m (they are never deleted: a parent counts its children), then every far copy whose children are all gone;
//               a far copy that also stands for something that stays (the station) comes back up, for 5 takes the site out of its mesh
//  2 collision  the sites' polygons collapse in place
//  3 occluders  the invisible boxes and sheets that told the game "nothing behind this can be seen": those of the removed buildings hid ours
//  4 far lights the lamps' copies in distlodlights_*
//  5 far models FarCut
// Give it all archives together (docs/README.md, "City blocks"). It can be run again on archives already done: nothing is done twice.
using CodeWalker.GameFiles;
using SharpDX;
using System.Text.RegularExpressions;

static class SiteClean
{
    static (double u, double v) M(Vector3 p) => MhcStrip.UV(p.X, p.Y);
    static (double u, double v) H(Vector3 p) => HawickStrip.UV(p.X, p.Y);
    // seven of the street's palms stood where the tower's and the podium's west face are now
    static bool PalmIn(string n, Vector3 p) { if (!n.StartsWith("prop_palm_")) return false; var (u, v) = M(p); return u > -28.6 && u < 85 && v > -48 && v < 48; }
    static string Bare(string n) { n = n.Contains('@') ? n[(n.IndexOf('@') + 1)..] : n; return n.StartsWith("hei_") ? n[4..] : n; }
    static string Dir(RpfEntry e) { string rel = e.Path[(e.Path.IndexOf(".rpf", StringComparison.OrdinalIgnoreCase) + 5)..].Replace((char)92, '/'); return rel[..rel.LastIndexOf('/')]; }

    static readonly string[] Kinds = { "dt1_21", "dt1_rd1", "hw1_27", "hw1_rd", "fwy_01" };
    static bool Sink(string kind, string n, uint h, Vector3 p)
    {
        if (kind == "dt1_21") return MhcStrip.Sink(n, h, p);
        if (n == "prop_sign_sec_01" && kind == "hw1_27") return true;   // the fence's "private security" sign
        if (kind == "dt1_rd1") { var (u, v) = M(p); if ((n is "prop_boxpile_06b" or "prop_crate_02a" or "prop_crate_09a") && u > 75 && u < 90 && v > -112 && v < -90) return true; return u > -60 && u < 110 && v > -190 && v < 80 && MhcStrip.RoadProp(n) || PalmIn(n, p); }
        return HawickStrip.Sink(n, h, p, kind == "hw1_rd", kind == "fwy_01");
    }
    sealed class Map { public string Rel, Kind; public RpfFileEntry E; public YmapFile Y; public bool Changed; public uint Hash; }

    public static void Run(string gta, bool apply, string dir, string[] rels)
    {
        var names = Path.Combine(dir, "all.txt"); if (!File.Exists(names)) throw new Exception("all.txt is missing (allnames): without the names, the rules by name miss in silence"); foreach (var l in File.ReadLines(names)) JenkIndex.Ensure(l.Trim());
        if (!Build.HgOutline(dir)) throw new Exception("hawick_outline.json"); Build.HgLoadGround(Path.Combine(dir, "hawick_ground.json"));
        var rpfs = rels.Select(r => (rel: r, rpf: Explore.OpenRpf(Path.Combine(gta, r), r))).ToList(); var edits = rels.ToDictionary(r => r, _ => new List<(string dir, string name, byte[] data)>());
        string Short(string rel) => rel.EndsWith("dlc.rpf") ? Path.GetFileName(Path.GetDirectoryName(rel)) : Path.GetFileName(rel);

        // ---- 1. maps
        var maps = new List<Map>();
        foreach (var (rel, rpf) in rpfs) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>())
        {
            string b = Bare(e.NameLower); if (!b.EndsWith(".ymap") || b.Contains("consite") || b.Contains("occl") || Kinds.FirstOrDefault(b.StartsWith) is not string kind) continue;
            var y = RpfFile.GetFile<YmapFile>(e); if (y?.AllEntities != null) maps.Add(new Map { Rel = rel, Kind = kind, E = e, Y = y, Hash = JenkHash.GenHash(Path.GetFileNameWithoutExtension(e.NameLower)) });
        }
        void Move(Map m, YmapEntityDef en, float dz) { var p = en._CEntityDef.position; en._CEntityDef.position = new Vector3(p.X, p.Y, p.Z + dz); m.Changed = true; }
        foreach (var m in maps)
        {
            int n = 0; foreach (var en in m.Y.AllEntities) { var d = en._CEntityDef; if (d.position.Z < -500 || m.Kind == "dt1_21" && d.numChildren > 0) continue; if (Sink(m.Kind, JenkIndex.GetString(d.archetypeName.Hash), d.archetypeName.Hash, d.position)) { Move(m, en, -1000); n++; } }
            int c = 0; foreach (var g in m.Y.CarGenerators ?? []) { var p = g._CCarGen.position; if (p.Z < -500) continue; var (u, v) = M(p); if (!(u > -28 && u < 85 && v > -47 && v < 47)) continue; g._CCarGen.position = new Vector3(p.X, p.Y, p.Z - 1000); c++; m.Changed = true; }
            if (n + c > 0) Console.WriteLine($"{Short(m.Rel)} {m.E.NameLower}: sinks {n} of {m.Y.AllEntities.Length}{(c > 0 ? $", {c} car generators" : "")}");
        }
        var partly = new HashSet<uint>();   // far copies that stand for things gone and things that stay: their mesh is cut (5)
        for (int pass = 0; pass < 4; pass++) foreach (var m in maps)
        {
            var kids = new Dictionary<int, (int all, int live)>();
            foreach (var k in maps) if (k.Rel == m.Rel && (k.Y._CMapData.parent == m.Hash || k == m)) foreach (var en in k.Y.AllEntities)
            {
                int pi = en._CEntityDef.parentIndex; if (pi < 0 || k == m && en._CEntityDef.lodLevel == rage__eLodType.LODTYPES_DEPTH_HD && k.Y._CMapData.parent != 0) continue; var c = kids.GetValueOrDefault(pi); kids[pi] = (c.all + 1, c.live + (en._CEntityDef.position.Z < -500 ? 0 : 1));
            }
            for (int i = 0; i < m.Y.AllEntities.Length; i++)
            {
                var en = m.Y.AllEntities[i]; var d = en._CEntityDef; if (!kids.TryGetValue(i, out var c)) continue; bool down = d.position.Z < -500; string nm = JenkIndex.GetString(d.archetypeName.Hash);
                if (c.all < d.numChildren) { if (pass == 0 && c.live < c.all) Console.WriteLine($"   {Short(m.Rel)} {m.E.NameLower} {i} {nm}: only {c.all} of its {d.numChildren} children are in this archive, {c.live} live"); if (c.live < c.all && !down) partly.Add(d.archetypeName.Hash); continue; }
                if (c.live == 0 && !down) { Move(m, en, -1000); Console.WriteLine($"{Short(m.Rel)} {m.E.NameLower}: far copy {i} {nm} sinks, all its {c.all} children are gone"); }
                else if (c.live > 0 && down) { Move(m, en, 1000); partly.Add(d.archetypeName.Hash); Console.WriteLine($"{Short(m.Rel)} {m.E.NameLower}: far copy {i} {nm} comes back, {c.live} of {c.all} children live"); }
                else if (c.live > 0 && c.live < c.all) partly.Add(d.archetypeName.Hash);
            }
        }
        foreach (var m in maps) if (m.Changed) edits[m.Rel].Add((Dir(m.E), m.E.NameLower, m.Y.Save()));
        Console.WriteLine($"maps: {maps.Count} looked at, {maps.Count(m => m.Changed)} changed; {partly.Count} far copies to cut");

        // ---- 2. collision
        bool Mhc(string b, Vector3[] p)
        {
            var q = p.Select(M).ToArray(); bool In(double u0, double v0, double u1, double v1) => q.All(t => t.u >= u0 && t.u <= u1 && t.v >= v0 && t.v <= v1);
            if (b.StartsWith("dt1_21")) return In(-28.5, -180, 100, 65) || In(-31, -60, 88, 54) && p.Min(t => t.Z) > 40;
            return In(77.5, -64, 85, -38.8) && p.Max(t => t.Z) > 27.2 || Palms.Any(a => p.All(t => Math.Abs(t.X - a.X) < 1.2 && Math.Abs(t.Y - a.Y) < 1.2)) && p.Max(t => t.Z) > 29;   // the containers on the pavement; the palms' trunks
        }
        bool Hw(string b, Vector3[] p, bool tri)
        {
            var q = p.Select(H).ToArray(); double cu = q.Average(t => t.u), cv = q.Average(t => t.v), top = p.Max(t => t.Z); if (Math.Abs(cu) > 85 || Math.Abs(cv) > 100) return false; bool ours = b.StartsWith("hw1_27");
            if (top > 45 && ours && Math.Abs(cu) < 76 && Math.Abs(cv) < 90 && p.Min(t => t.Z) > 50) return true;                              // the cranes' arms
            var (d, k, _) = Build.HgNear(cu, cv); double street = Build.HgLine[k].z;
            if (q.All(t => Build.HgInside(t.u, t.v, .05))) return top > Build.HgZ(cu, cv) + .1;                                                 // (what lies under the park stays)
            if (cu > 63.2 && cu < 64.8 && cv > -33.2 && cv < -10.5 && q.All(t => t.v < -10 && t.u < 65) && (ours || b.StartsWith("fwy_01"))) return top > street + .2;   // the pit's parapet, across the garage's driveway
            if (ours) return d < 4 && cv > -79.8 && top > street + .22;                                                                          // hoarding and posts along the edges
            return !tri && d < .4 && q.All(t => Build.HgInside(t.u, t.v, .5)) && top > street + .3;                                              // a post of it in the streets' files; the kerbs (triangles) stay
        }
        Palms = maps.Where(m => m.Kind == "dt1_rd1").SelectMany(m => m.Y.AllEntities).Select(e => (n: JenkIndex.GetString(e._CEntityDef.archetypeName.Hash), p: e._CEntityDef.position)).Where(e => e.p.Z < -500 && PalmIn(e.n, e.p)).Select(e => e.p + new Vector3(0, 0, 1000)).Distinct().ToArray();
        Console.WriteLine($"{Palms.Length} palms stood in the tower");
        foreach (var (rel, rpf) in rpfs) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            string b = Bare(e.NameLower); if (!b.EndsWith(".ybn") || !(b.StartsWith("dt1_21") || b.StartsWith("dt1_rd1") || b.StartsWith("hw1_27") || b.StartsWith("hw1_rd") || b.StartsWith("fwy_01"))) continue;
            var data = e.File.ExtractFile(e); int n = Collapse(data, e, (p, tri) => b.StartsWith("dt1_") && Mhc(b, p) || !b.StartsWith("dt1_21") && Hw(b, p, tri)); if (n == 0) continue;
            Console.WriteLine($"{Short(rel)} {e.NameLower}: {n} collision polygons"); edits[rel].Add((Dir(e), e.NameLower, ResourceBuilder.AddResourceHeader(e, ResourceBuilder.Compress(data))));
        }

        // ---- 3. occluders
        foreach (var (rel, rpf) in rpfs) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfResourceFileEntry>())
        {
            if (!e.NameLower.EndsWith(".ymap") || !Regex.IsMatch(e.NameLower, "^(hei_)?(dt1|hw1)_occl_")) continue; var data = e.File.ExtractFile(e); var y = RpfFile.GetFile<YmapFile>(e); int nb = 0, nt = 0;
            if (y.CBoxOccluders is { Length: > 0 } box)
            {   // 16 bytes each: centre and size as shorts in quarter metres. Size 0, far down
                var raw = MetaTypes.ConvertArrayToBytes(box); int at = Find(data, raw); if (at < 0) throw new Exception(e.Path + ": boxes not found");
                for (int i = 0; i < box.Length; i++) { var o = y.BoxOccluders[i]; if (o.Position.Z < -500 || !OccBox(o.Position, o.Size)) continue; int a = at + 16 * i; BitConverter.GetBytes((short)-4000).CopyTo(data, a + 4); for (int k = 8; k < 14; k++) data[a + k] = 0; nb++; }
            }
            foreach (var m in y.OccludeModels ?? [])
            {   // vertices, then three byte indices a triangle: they collapse onto the first
                if (m.Data == null || m.Triangles == null) continue; int off = (int)m._OccludeModel.numVertsInBytes, at = -2;
                for (int i = 0; i < m.Triangles.Length; i++)
                {
                    var t = m.Triangles[i]; if (t.Corner1 == t.Corner2 || !OccTri(t.Corner1, t.Corner2, t.Corner3)) continue; if (at == -2 && (at = Find(data, m.Data)) < 0) throw new Exception(e.Path + ": sheets not found");
                    int a = at + off + 3 * i; if (data[a] != m.Data[off + 3 * i]) throw new Exception("index"); data[a + 1] = data[a + 2] = data[a]; nt++;
                }
            }
            if (nb + nt == 0) continue; Console.WriteLine($"{Short(rel)} {e.NameLower}: {nb} occluder boxes, {nt} sheets"); edits[rel].Add((Dir(e), e.NameLower, ResourceBuilder.AddResourceHeader(e, ResourceBuilder.Compress(data))));
        }

        // ---- 4. far lights: a light goes when a lamp of the site stood there and no lamp that stays does
        var lamp = new Regex("light|lamp|towercrane|dt1_21_b1_dx1|streetl|traffic"); var gone = new List<Vector3>(); var live = new List<Vector3>();
        foreach (var m in maps) foreach (var en in m.Y.AllEntities) { var d = en._CEntityDef; if (d.lodLevel is not (rage__eLodType.LODTYPES_DEPTH_HD or rage__eLodType.LODTYPES_DEPTH_ORPHANHD) || !lamp.IsMatch(JenkIndex.GetString(d.archetypeName.Hash))) continue; if (d.position.Z < -500) gone.Add(d.position + new Vector3(0, 0, 1000)); else live.Add(d.position); }
        gone = gone.Where(p => { var (u, v) = M(p); var (a, b) = H(p); return u > -50 && u < 100 && v > -185 && v < 75 || Math.Abs(a) < 80 && Math.Abs(b) < 92; }).Distinct().ToList();
        bool At(List<Vector3> l, Vector3 p, double r) => l.Any(q => Math.Abs(q.X - p.X) < r && Math.Abs(q.Y - p.Y) < r && p.Z - q.Z > -3 && p.Z - q.Z < 14);
        foreach (var (rel, rpf) in rpfs) foreach (var e in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>())
        {
            if (!e.NameLower.EndsWith(".ymap") || !e.NameLower.Contains("distlodlight")) continue; var y = RpfFile.GetFile<YmapFile>(e); var d = y?.DistantLODLights; if (d?.positions == null) continue; int n = 0;
            for (int i = 0; i < d.positions.Length; i++)
            {
                var q = d.positions[i]; var p = new Vector3(q.x, q.y, q.z); if (p.Z < -500) continue; bool mine = LodStrip.Site(p.X, p.Y, p.Z) != null || At(gone, p, 2.6) || Inside(p); if (!mine || At(live, p, 2.6) && LodStrip.Site(p.X, p.Y, p.Z) == null) continue;
                Console.WriteLine(FormattableString.Invariant($"   light {p.X:0.0} {p.Y:0.0} {p.Z:0.0}")); d.positions[i] = new MetaVECTOR3 { x = q.x, y = q.y, z = q.z - 1000 }; d.colours[i] = 0; n++;
            }
            if (n == 0) continue; Console.WriteLine($"{Short(rel)} {e.NameLower}: {n} far lights"); edits[rel].Add((Dir(e), e.NameLower, y.Save()));
        }

        if (apply) foreach (var (rel, l) in edits) if (l.Count > 0) Explore.PutMany(Path.Combine(gta, rel), l);
        Console.WriteLine(string.Join(", ", edits.Select(k => $"{Short(k.Key)} {k.Value.Count}")) + (apply ? " files written" : " files to write"));

        // ---- 5. far models
        FarCut.Run(gta, apply, rels, partly, Palms);
    }
    static bool Inside(Vector3 p) { var (u, v) = M(p); return u > -28.5 && u < 85.2 && v > -60 && v < 53.5; }
    static Vector3[] Palms = [];

    static int Find(byte[] a, byte[] b) { var s = new ReadOnlySpan<byte>(a); int i = s.IndexOf(b); if (i >= 0 && s[(i + 1)..].IndexOf(b) >= 0 && b.Length > 64) throw new Exception("found twice"); return i; }

    // the occluders of what is gone (debug/review popping.md proves each of them; here as the volumes they stood for)
    static readonly (double u0, double v0, double z0, double u1, double v1, double z1)[] MhcHull = { (4.2, -139.5, 28.3, 30, -121.7, 41.8), (-36, -145, 19.3, -17, -114, 28.3), (55.4, -122.6, 21.1, 68.6, -118.3, 34.1) };
    static bool OccBox(Vector3 p, Vector3 size)
    {
        var (a, b) = H(p); if (Math.Abs(a) < 64 && Math.Abs(b) < 77) return true;
        var (u, v) = M(p); return u > -28.5 && u < 85 && v > -48 && v < 50 && p.Z > 28;
    }
    static bool OccTri(Vector3 a, Vector3 b, Vector3 c) => MhcHull.Any(h => new[] { a, b, c }.All(p => { var (u, v) = M(p); return u > h.u0 - .3 && u < h.u1 + .3 && v > h.v0 - .3 && v < h.v1 + .3 && p.Z > h.z0 - .3 && p.Z < h.z1 + .3; }));

    // every polygon the rule picks becomes a point: triangles and boxes fall onto one corner, round things lose their radius. The file keeps its layout
    static int Collapse(byte[] data, RpfResourceFileEntry e, Func<Vector3[], bool, bool> kill)
    {
        var y = new YbnFile(); y.Load(data, e); int done = 0; if (y.Bounds == null) return 0;
        foreach (var g in (y.Bounds is BoundComposite c ? c.Children?.data_items ?? [] : new[] { y.Bounds }).OfType<BoundGeometry>())
        {
            if (g.Polygons == null) continue; long off = (long)(g.PolygonsPointer & 0x0FFFFFFF);
            for (int i = 0; i < g.Polygons.Length; i++)
            {
                var poly = g.Polygons[i];
                int[] ix = poly switch { BoundPolygonTriangle t => [t.vertIndex1, t.vertIndex2, t.vertIndex3], BoundPolygonBox x => [(int)x.boxIndex1, x.boxIndex2, x.boxIndex3, x.boxIndex4], BoundPolygonSphere s => [(int)s.sphereIndex], BoundPolygonCapsule a => [(int)a.capsuleIndex1, a.capsuleIndex2], BoundPolygonCylinder a => [(int)a.cylinderIndex1, a.cylinderIndex2], _ => null };
                if (ix == null || ix.Length > 1 && ix.Distinct().Count() < ix.Length || poly is BoundPolygonSphere { sphereRadius: < .001f }) continue;   // (done before)
                if (!kill(ix.Select(k => g.GetVertex(k) + g.CenterGeom).ToArray(), poly is BoundPolygonTriangle)) continue; long o = off + i * 16;
                if (poly is BoundPolygonTriangle) { ushort i1 = BitConverter.ToUInt16(data, (int)o + 4); for (int k = 6; k <= 8; k += 2) { ushort cur = BitConverter.ToUInt16(data, (int)o + k); BitConverter.GetBytes((ushort)(cur & 0x8000 | i1 & 0x7FFF)).CopyTo(data, o + k); } }
                else if (poly is BoundPolygonBox) for (int k = 6; k <= 10; k += 2) Array.Copy(data, o + 4, data, o + k, 2);
                else { BitConverter.GetBytes(.0001f).CopyTo(data, o + 4); if (poly is not BoundPolygonSphere) Array.Copy(data, o + 2, data, o + 8, 2); }
                done++;
            }
        }
        return done;
    }
}
