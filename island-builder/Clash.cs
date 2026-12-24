// aptclash: the real map around each of our tower apartments (out_apt/apts_audit.json) against the apartment - map
// triangles inside its rooms (buildings going through the flat) and what stands outside each window (walls right
// behind the glass). Uses the HD drawables of the map entities near each placement, in the apartment frame.
using CodeWalker.GameFiles;
using SharpDX;
using System.Text.Json;

static class AptClash
{
    static readonly System.Globalization.CultureInfo IC = System.Globalization.CultureInfo.InvariantCulture;

    public static List<string> GameRpfs(string gta)
    {
        string Pick(string rel) => File.Exists(Path.Combine(gta, "mods", rel)) ? Path.Combine("mods", rel) : rel;
        var rels = Directory.GetFiles(gta, "x64*.rpf").Select(Path.GetFileName).OrderBy(n => n).Select(Pick).ToList();
        rels.Add(Pick("update/update.rpf"));
        var seen = new HashSet<string>();
        foreach (var root in new[] { Path.Combine(gta, "update", "x64", "dlcpacks"), Path.Combine(gta, "mods", "update", "x64", "dlcpacks") })
            if (Directory.Exists(root))
                foreach (var f in Directory.GetFiles(root, "*.rpf", SearchOption.AllDirectories).OrderBy(f => f))
                {
                    var rel = Path.GetRelativePath(gta, f).Replace('\\', '/');
                    if (rel.StartsWith("mods/")) rel = rel.Substring(5);
                    if (seen.Add(rel)) rels.Add(Pick(rel));
                }
        return rels;
    }

    public static void Run(string gta, string auditPath, string only, bool search = false)
    {
        var doc = JsonDocument.Parse(File.ReadAllText(auditPath)).RootElement;
        var mlos = doc.GetProperty("mlos");
        var places = doc.GetProperty("places").EnumerateArray()
            .Select(p => (id: p[0].GetString(), mlo: p[1].GetString(), x: p[2].GetDouble(), y: p[3].GetDouble(), z: p[4].GetDouble(), yaw: p[5].GetDouble(), bldg: p[6].GetString()))
            .Where(p => p.z > -50 && (only == null || only.Split(',').Contains(p.id))).ToList();
        if (places.Count == 0) { Console.WriteLine("no places"); return; }
        var ymaps = new Dictionary<string, RpfFileEntry>(); var ydrs = new Dictionary<uint, RpfFileEntry>(); var yfts = new Dictionary<uint, RpfFileEntry>();
        foreach (var rel in GameRpfs(gta))
        {
            RpfFile rpf;
            try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch (Exception ex) { Console.Error.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var e in Explore.AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry fe) continue;
                if (fe.NameLower.EndsWith(".ymap"))
                {   // update.rpf's dlc_patch\<pack> copies replace the packs' own (as in the game)
                    if (ymaps.TryGetValue(fe.NameLower, out var had) && had.Path.Contains("dlc_patch") && !fe.Path.Contains("dlc_patch")) continue;
                    ymaps[fe.NameLower] = fe;
                }
                else if (fe.NameLower.EndsWith(".ydr")) ydrs[JenkHash.GenHash(Path.GetFileNameWithoutExtension(fe.NameLower))] = fe;
                else if (fe.NameLower.EndsWith(".yft") && !fe.NameLower.EndsWith("_hi.yft")) yfts[JenkHash.GenHash(Path.GetFileNameWithoutExtension(fe.NameLower))] = fe;
            }
        }
        foreach (var k in ymaps.Keys.Where(k => ymaps.ContainsKey("hei_" + k)).ToList()) ymaps.Remove(k);   // the heist pack's copies replace these
        Console.Error.WriteLine($"{ymaps.Count} ymaps, {ydrs.Count} ydrs");
        double region = double.TryParse(Environment.GetEnvironmentVariable("CLASH_REGION"), out var rg) ? rg : 0;   // CLASH_REGION=300: roofs of any building that far
        double R = Math.Max(90, region);
        // the map entities near any of the places
        var near = new List<(YmapEntityDef en, string ymap)>();
        foreach (var (name, fe) in ymaps)
        {
            YmapFile y;
            try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
            if (y?.AllEntities == null) continue;
            var mn = y._CMapData.entitiesExtentsMin; var mx = y._CMapData.entitiesExtentsMax;
            if (!places.Any(p => p.x > mn.X - R && p.x < mx.X + R && p.y > mn.Y - R && p.y < mx.Y + R)) continue;
            foreach (var en in y.AllEntities)
            {
                var lod = en._CEntityDef.lodLevel;
                if (lod != rage__eLodType.LODTYPES_DEPTH_HD && lod != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                if (!places.Any(p => Math.Abs(en.Position.X - p.x) < R + 60 && Math.Abs(en.Position.Y - p.y) < R + 60)) continue;
                near.Add((en, name));
            }
        }
        Console.Error.WriteLine($"{near.Count} entities near");
        if (Environment.GetEnvironmentVariable("CLASH_LIST") == "1")
        {   // every entity (any LOD level) whose archetype box overlaps the flats' box: what the triangle check can't see
            var bbs = new Dictionary<uint, (Vector3 mn, Vector3 mx, string asset)>();
            foreach (var rel in GameRpfs(gta))
            {
                RpfFile rpf;
                try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
                foreach (var e in Explore.AllEntriesDeep(rpf))
                    if (e is RpfFileEntry fe && fe.NameLower.EndsWith(".ytyp"))
                        try { var yt = RpfFile.GetFile<YtypFile>(fe); if (yt?.AllArchetypes != null) foreach (var a in yt.AllArchetypes) bbs[a.Hash] = (a.BBMin, a.BBMax, a._BaseArchetypeDef.assetType.ToString()); } catch { }
            }
            foreach (var (name, fe) in ymaps)
            {
                YmapFile y; try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
                if (y?.AllEntities == null) continue;
                foreach (var en in y.AllEntities)
                    foreach (var p in places)
                    {
                        if (Math.Abs(en.Position.X - p.x) > 150 || Math.Abs(en.Position.Y - p.y) > 150) continue;
                        if (!bbs.TryGetValue(en._CEntityDef.archetypeName, out var bb)) continue;
                        var mlo = mlos.GetProperty(p.mlo).GetProperty("rooms").EnumerateArray().Skip(1).ToList();
                        float rx0 = mlo.Min(r => (float)r[1].GetDouble()), ry0 = mlo.Min(r => (float)r[2].GetDouble()), rz0 = mlo.Min(r => (float)r[3].GetDouble());
                        float rx1 = mlo.Max(r => (float)r[4].GetDouble()), ry1 = mlo.Max(r => (float)r[5].GetDouble()), rz1 = mlo.Max(r => (float)r[6].GetDouble());
                        double cy0 = Math.Cos(-p.yaw * Math.PI / 180), sy0 = Math.Sin(-p.yaw * Math.PI / 180);
                        var lmn = new Vector3(float.MaxValue); var lmx = new Vector3(float.MinValue);
                        foreach (var cx in new[] { bb.mn.X, bb.mx.X }) foreach (var cyy in new[] { bb.mn.Y, bb.mx.Y }) foreach (var cz in new[] { bb.mn.Z, bb.mx.Z })
                        {
                            var w = en.Position + Vector3.Transform(new Vector3(cx, cyy, cz) * en.Scale, en.Orientation);
                            double dx = w.X - p.x, dy = w.Y - p.y;
                            var l = new Vector3((float)(dx * cy0 - dy * sy0), (float)(dx * sy0 + dy * cy0), (float)(w.Z - p.z));
                            lmn = Vector3.Min(lmn, l); lmx = Vector3.Max(lmx, l);
                        }
                        if (lmx.X < rx0 || lmn.X > rx1 || lmx.Y < ry0 || lmn.Y > ry1 || lmx.Z < rz0 || lmn.Z > rz1) continue;
                        Console.WriteLine($"  {p.id}: {JenkIndex.GetString(en._CEntityDef.archetypeName)} ({name}) lod {en._CEntityDef.lodLevel} {bb.asset} ydr {ydrs.ContainsKey(en._CEntityDef.archetypeName)} local box {lmn} - {lmx}");
                    }
            }
            return;
        }
        var geo = new Dictionary<uint, List<Vector3[]>>();
        List<Vector3[]> Tris(uint arch)
        {
            if (geo.TryGetValue(arch, out var l)) return l;
            l = null;
            RpfFileEntry fe = null; bool frag = false;
            if (ydrs.TryGetValue(arch, out fe) || (frag = yfts.TryGetValue(arch, out fe)))
                try
                {
                    DrawableBase d = frag ? RpfFile.GetFile<YftFile>(fe)?.Fragment?.Drawable : RpfFile.GetFile<YdrFile>(fe)?.Drawable;
                    if (d?.DrawableModels?.High != null)
                    {
                        l = new List<Vector3[]>();
                        foreach (var m in d.DrawableModels.High)
                            foreach (var g in m.Geometries)
                            {
                                var vd = g.VertexData; var ix = g.IndexBuffer?.Indices;
                                if (vd?.VertexBytes == null || ix == null) continue;
                                Vector3 V(int i) => new Vector3(BitConverter.ToSingle(vd.VertexBytes, i * vd.VertexStride), BitConverter.ToSingle(vd.VertexBytes, i * vd.VertexStride + 4), BitConverter.ToSingle(vd.VertexBytes, i * vd.VertexStride + 8));
                                for (int i = 0; i + 2 < ix.Length; i += 3) l.Add(new[] { V(ix[i]), V(ix[i + 1]), V(ix[i + 2]) });
                            }
                    }
                }
                catch { l = null; }
            geo[arch] = l;
            return l;
        }
        foreach (var p in places)
        {
            var m = mlos.GetProperty(p.mlo);
            var rooms = m.GetProperty("rooms").EnumerateArray().Select(r => (name: r[0].GetString(), mn: new Vector3((float)r[1].GetDouble(), (float)r[2].GetDouble(), (float)r[3].GetDouble()), mx: new Vector3((float)r[4].GetDouble(), (float)r[5].GetDouble(), (float)r[6].GetDouble()))).ToList();
            // outside windows: portals to room 0, as slabs out from the glass at 0.3-3, 3-10 and 10-30 m
            var wins = new List<(string tag, Vector3 mn, Vector3 mx)[]>();
            foreach (var po in m.GetProperty("portals").EnumerateArray())
            {
                int fr = po[0].GetInt32(), to = po[1].GetInt32();
                if (fr != 0 && to != 0) continue;
                int rm = fr != 0 ? fr : to;
                var cs = po.EnumerateArray().Skip(2).Select(v => (float)v.GetDouble()).ToArray();
                var pts = Enumerable.Range(0, cs.Length / 3).Select(i => new Vector3(cs[i * 3], cs[i * 3 + 1], cs[i * 3 + 2])).ToList();
                float x0 = pts.Min(q => q.X), x1 = pts.Max(q => q.X), y0 = pts.Min(q => q.Y), y1 = pts.Max(q => q.Y), z0 = pts.Min(q => q.Z), z1 = pts.Max(q => q.Z);
                var rc = (rooms[rm].mn + rooms[rm].mx) / 2;
                var slabs = new List<(string, Vector3, Vector3)>();
                foreach (var (a, b) in new[] { (0.3f, 3f), (3f, 10f), (10f, 30f) })
                {
                    if (x1 - x0 < 0.05f) { float o = Math.Sign(x0 - rc.X); float u = x0 + o * a, v = x0 + o * b; slabs.Add(($"{(o > 0 ? "+x" : "-x")} x={x0:0.0} y {y0:0.0}..{y1:0.0} [{a}-{b}m]", new Vector3(Math.Min(u, v), y0, z0), new Vector3(Math.Max(u, v), y1, z1))); }
                    else if (y1 - y0 < 0.05f) { float o = Math.Sign(y0 - rc.Y); float u = y0 + o * a, v = y0 + o * b; slabs.Add(($"{(o > 0 ? "+y" : "-y")} y={y0:0.0} x {x0:0.0}..{x1:0.0} [{a}-{b}m]", new Vector3(x0, Math.Min(u, v), z0), new Vector3(x1, Math.Max(u, v), z1))); }
                }
                if (slabs.Count > 0) wins.Add(slabs.ToArray());
            }
            double cy = Math.Cos(-p.yaw * Math.PI / 180), sy = Math.Sin(-p.yaw * Math.PI / 180);
            Vector3 Local(Vector3 w) { double dx = w.X - p.x, dy = w.Y - p.y; return new Vector3((float)(dx * cy - dy * sy), (float)(dx * sy + dy * cy), (float)(w.Z - p.z)); }
            var inside = new Dictionary<string, int>(); var winHits = new Dictionary<string, Dictionary<string, int>>();
            var amn = new Vector3(rooms.Skip(1).Min(r => r.mn.X), rooms.Skip(1).Min(r => r.mn.Y), rooms.Skip(1).Min(r => r.mn.Z)) - new Vector3(32, 32, 4);
            var amx = new Vector3(rooms.Skip(1).Max(r => r.mx.X), rooms.Skip(1).Max(r => r.mx.Y), rooms.Skip(1).Max(r => r.mx.Z)) + new Vector3(32, 32, 4);
            int ents = 0;
            foreach (var (en, ymap) in near)
            {
                if (Math.Abs(en.Position.X - p.x) > R + 60 || Math.Abs(en.Position.Y - p.y) > R + 60) continue;
                var arch = (uint)en._CEntityDef.archetypeName;
                var tl = Tris(arch);
                if (tl == null) continue;
                var aname = JenkIndex.GetString(en._CEntityDef.archetypeName);
                if (aname.StartsWith("islaneon_") && !aname.StartsWith("islaneon_hg_")) continue;   // the apartment's own facade pieces
                ents++;
                bool two = TwoSided(aname);
                foreach (var t in tl)
                {
                    var w = t.Select(v => Local(en.Position + Vector3.Transform(v * en.Scale, en.Orientation))).ToArray();
                    var tmn = Vector3.Min(w[0], Vector3.Min(w[1], w[2])); var tmx = Vector3.Max(w[0], Vector3.Max(w[1], w[2]));
                    if (tmx.X < amn.X || tmn.X > amx.X || tmx.Y < amn.Y || tmn.Y > amx.Y || tmx.Z < amn.Z || tmn.Z > amx.Z) continue;
                    foreach (var r in rooms.Skip(1))
                        if (TriBox(w, r.mn + new Vector3(0.15f), r.mx - new Vector3(0.15f)))
                        { var k = $"{r.name}: {aname} ({ymap})"; inside[k] = inside.GetValueOrDefault(k) + 1; break; }
                    var nrm = Vector3.Cross(w[1] - w[0], w[2] - w[0]);
                    foreach (var slabs in wins)
                        foreach (var (tag, smn, smx) in slabs)
                            if ((two || Facing(tag, nrm)) && TriBox(w, smn, smx))
                            {
                                if (!winHits.TryGetValue(tag, out var d)) winHits[tag] = d = new();
                                d[aname + " (" + ymap + ")"] = d.GetValueOrDefault(aname + " (" + ymap + ")") + 1; break;
                            }
                }
            }
            var localTris = new List<Vector3[]>();
            foreach (var (en, ymap) in near)
            {
                if (Math.Abs(en.Position.X - p.x) > 150 || Math.Abs(en.Position.Y - p.y) > 150) continue;
                var an = JenkIndex.GetString(en._CEntityDef.archetypeName);
                if (an.StartsWith("islaneon_") && !an.StartsWith("islaneon_hg_")) continue;
                var tl2 = Tris((uint)en._CEntityDef.archetypeName); if (tl2 == null) continue;
                foreach (var t in tl2) localTris.Add(t.Select(v => Local(en.Position + Vector3.Transform(v * en.Scale, en.Orientation))).ToArray());
            }
            if (Environment.GetEnvironmentVariable("CLASH_DBG") == "1")
            {
                var zs = new List<(float z, string)>();
                foreach (var t in localTris)
                {
                    float x = 0, y = -2;
                    float d = (t[1].Y - t[2].Y) * (t[0].X - t[2].X) + (t[2].X - t[1].X) * (t[0].Y - t[2].Y);
                    if (Math.Abs(d) < 1e-6f) continue;
                    float a = ((t[1].Y - t[2].Y) * (x - t[2].X) + (t[2].X - t[1].X) * (y - t[2].Y)) / d;
                    float b = ((t[2].Y - t[0].Y) * (x - t[2].X) + (t[0].X - t[2].X) * (y - t[2].Y)) / d;
                    if (a < 0 || b < 0 || a + b > 1) continue;
                    zs.Add((a * t[0].Z + b * t[1].Z + (1 - a - b) * t[2].Z, ""));
                }
                Console.WriteLine($"  dbg {localTris.Count} tris; over (0,-2): " + string.Join(" ", zs.Select(q => q.z).OrderBy(z => z).Select(z => z.ToString("0.0"))));
            }
            var encl = Enclosure(localTris, null, rooms.Skip(1).Select(r => (r.mn, r.mx)).ToList(), Vector3.Zero);
            {   // what is under the flat: the highest surface below its floor at the inset corners and on a 3 m grid
                float ux0 = rooms.Skip(1).Min(r => r.mn.X), uy0 = rooms.Skip(1).Min(r => r.mn.Y), ux1 = rooms.Skip(1).Max(r => r.mx.X), uy1 = rooms.Skip(1).Max(r => r.mx.Y);
                float ulo = float.MaxValue, uhi = float.MinValue; int none = 0, n = 0;
                for (float x = ux0 + 0.4f; x <= ux1; x += 3) for (float y = uy0 + 0.4f; y <= uy1; y += 3)
                {
                    n++; float best = float.NegativeInfinity;
                    foreach (var t in localTris)
                    {
                        if (Math.Min(t[0].X, Math.Min(t[1].X, t[2].X)) > x || Math.Max(t[0].X, Math.Max(t[1].X, t[2].X)) < x || Math.Min(t[0].Y, Math.Min(t[1].Y, t[2].Y)) > y || Math.Max(t[0].Y, Math.Max(t[1].Y, t[2].Y)) < y) continue;
                        float d = (t[1].Y - t[2].Y) * (t[0].X - t[2].X) + (t[2].X - t[1].X) * (t[0].Y - t[2].Y); if (Math.Abs(d) < 1e-6f) continue;
                        float a = ((t[1].Y - t[2].Y) * (x - t[2].X) + (t[2].X - t[1].X) * (y - t[2].Y)) / d, b = ((t[2].Y - t[0].Y) * (x - t[2].X) + (t[0].X - t[2].X) * (y - t[2].Y)) / d;
                        if (a < 0 || b < 0 || a + b > 1) continue;
                        float z = a * t[0].Z + b * t[1].Z + (1 - a - b) * t[2].Z;
                        if (z < 0.05f && z > best) best = z;
                    }
                    if (float.IsNegativeInfinity(best)) none++; else { ulo = Math.Min(ulo, best); uhi = Math.Max(uhi, best); }
                }
                Console.WriteLine($"  UNDER floor-to-surface below: {-uhi:0.0}..{-ulo:0.0} m ({none} of {n} points over nothing)");
            }
            Console.WriteLine($"== {p.id} {p.mlo} at ({p.x:0.0},{p.y:0.0},{p.z:0.0}) yaw {p.yaw} in {p.bldg}: {ents} entities checked; {(encl == null ? "inside the tower's shell" : "NOT ENCLOSED: " + encl)}");
            foreach (var kv in inside.Where(k => Environment.GetEnvironmentVariable("CLASH_NOOURS") != "1" || !k.Key.Contains("(islaneon")).OrderByDescending(k => k.Value).Take(30)) Console.WriteLine($"  INSIDE {kv.Value,6} tris  {kv.Key}");
            foreach (var kv in winHits.OrderBy(k => k.Key)) Console.WriteLine($"  WINDOW {kv.Key}: " + string.Join(", ", kv.Value.OrderByDescending(q => q.Value).Take(4).Select(q => $"{q.Key} {q.Value}")));
            if (search && Environment.GetEnvironmentVariable("CLASH_MODE") == "roof") RoofSearch(p, rooms.Skip(1).Select(r => (r.mn, r.mx)).ToList(), wins.Select(w => w.Take(2).ToArray()).ToList(), near, Tris);
            else if (search) Search(p, rooms.Skip(1).Select(r => (r.mn, r.mx)).ToList(), wins.Select(w => w.Take(2).ToArray()).ToList(), near, Tris);
        }
    }

    // a better spot for the flat inside its tower: the same footprint turned by 0/90/180/270, moved in 1 m steps, scored by the
    // map's triangles in its rooms (x5) and the faces turned to its windows within 10 m; the flat stays inside the tower's
    // own bounding box (the shell hides it from outside, its back faces are culled from inside)
    static void Search((string id, string mlo, double x, double y, double z, double yaw, string bldg) p, List<(Vector3 mn, Vector3 mx)> rooms,
        List<(string tag, Vector3 mn, Vector3 mx)[]> wins, List<(YmapEntityDef en, string ymap)> near, Func<uint, List<Vector3[]>> tris)
    {
        var world = new List<Vector3[]>(); var host = new List<Vector3[]>(); var two = new List<bool>();
        foreach (var (en, ymap) in near)
        {
            if (Math.Abs(en.Position.X - p.x) > 140 || Math.Abs(en.Position.Y - p.y) > 140) continue;
            var aname = JenkIndex.GetString(en._CEntityDef.archetypeName);
            if (aname.StartsWith("islaneon_") && !aname.StartsWith("islaneon_hg_")) continue;
            var tl = tris((uint)en._CEntityDef.archetypeName); if (tl == null) continue;
            bool ts = TwoSided(aname);
            foreach (var t in tl)
            {
                var w = t.Select(v => en.Position + Vector3.Transform(v * en.Scale, en.Orientation)).ToArray();
                world.Add(w); two.Add(ts); if (aname == p.bldg) host.Add(w);
            }
        }
        if (host.Count == 0) { Console.WriteLine("  (host not found)"); return; }
        var rmn = new Vector3(rooms.Min(r => r.mn.X), rooms.Min(r => r.mn.Y), rooms.Min(r => r.mn.Z));
        var rmx = new Vector3(rooms.Max(r => r.mx.X), rooms.Max(r => r.mx.Y), rooms.Max(r => r.mx.Z));
        double zMin = double.TryParse(Environment.GetEnvironmentVariable("CLASH_ZMIN"), System.Globalization.NumberStyles.Float, IC, out var zm0) ? zm0 : -1e9;
        double zMax = double.TryParse(Environment.GetEnvironmentVariable("CLASH_ZMAX"), System.Globalization.NumberStyles.Float, IC, out var zm1) ? zm1 : 1e9;
        var results = new System.Collections.Concurrent.ConcurrentBag<(double score, double dist, double yaw, double wx, double wy, double wz, int ins, int fac)>();
        foreach (double dyaw in new[] { 0.0, 90, 180, 270 })
        {
            double yaw = p.yaw + dyaw, c = Math.Cos(-yaw * Math.PI / 180), s = Math.Sin(-yaw * Math.PI / 180);
            Vector3 L(Vector3 w) { double dx = w.X - p.x, dy = w.Y - p.y; return new Vector3((float)(dx * c - dy * s), (float)(dx * s + dy * c), (float)(w.Z - p.z)); }
            var lt = world.Select(t => t.Select(L).ToArray()).ToList();
            var hmn = new Vector3(float.MaxValue); var hmx = new Vector3(float.MinValue);
            foreach (var t in host) foreach (var v in t) { var q = L(v); hmn = Vector3.Min(hmn, q); hmx = Vector3.Max(hmx, q); }
            // 2 m buckets of the triangles by their xy extent
            var grid = new Dictionary<(int, int), List<int>>();
            for (int i = 0; i < lt.Count; i++)
            {
                var t = lt[i]; var a = Vector3.Min(t[0], Vector3.Min(t[1], t[2])); var b = Vector3.Max(t[0], Vector3.Max(t[1], t[2]));
                if (b.X - a.X > 400 || b.Y - a.Y > 400) continue;
                for (int gx = (int)Math.Floor(a.X / 2); gx <= (int)Math.Floor(b.X / 2); gx++)
                    for (int gy = (int)Math.Floor(a.Y / 2); gy <= (int)Math.Floor(b.Y / 2); gy++)
                    { if (!grid.TryGetValue((gx, gy), out var l)) grid[(gx, gy)] = l = new(); l.Add(i); }
            }
            var marks = new ThreadLocal<(int[] m, int[] stamp)>(() => (new int[lt.Count], new int[1]));
            int Count(Vector3 mn, Vector3 mx, string tag, int cap)
            {
                var (mk, st) = marks.Value; int stamp = ++st[0]; int n = 0;
                for (int gx = (int)Math.Floor(mn.X / 2); gx <= (int)Math.Floor(mx.X / 2); gx++)
                    for (int gy = (int)Math.Floor(mn.Y / 2); gy <= (int)Math.Floor(mx.Y / 2); gy++)
                        if (grid.TryGetValue((gx, gy), out var l))
                            foreach (var i in l)
                            {
                                if (mk[i] == stamp) continue; mk[i] = stamp;
                                var t = lt[i];
                                if (tag != null && !two[i] && !Facing(tag, Vector3.Cross(t[1] - t[0], t[2] - t[0]))) continue;
                                if (TriBox(t, mn, mx) && ++n >= cap) return n;
                            }
                return n;
            }
            // within 24 m of where it is now (2 m steps across, 1 m up and down)
            int x0 = Math.Max(-40, (int)Math.Ceiling(hmn.X + 1 - rmn.X)), x1 = Math.Min(40, (int)Math.Floor(hmx.X - 1 - rmx.X));
            int y0 = Math.Max(-40, (int)Math.Ceiling(hmn.Y + 1 - rmn.Y)), y1 = Math.Min(40, (int)Math.Floor(hmx.Y - 1 - rmx.Y));
            int z0 = Math.Max(-60, (int)Math.Ceiling(Math.Max(hmn.Z + 15, 25 - p.z) - rmn.Z)), z1 = Math.Min(60, (int)Math.Floor(hmx.Z - 1.5 - rmx.Z));
            x0 += ((x0 % 2) + 2) % 2; y0 += ((y0 % 2) + 2) % 2;
            if (x0 > x1 || y0 > y1 || z0 > z1) { Console.WriteLine($"  yaw {yaw}: does not fit in the tower ({hmn} - {hmx})"); continue; }
            Parallel.For(0, (z1 - z0) / 2 + 1, iz =>
            {
                int dz = z0 + iz * 2;
                for (int dx = x0; dx <= x1; dx += 2)
                    for (int dy = y0; dy <= y1; dy += 2)
                    {
                        var off = new Vector3(dx, dy, dz);
                        int ins = 0, fac = 0;
                        foreach (var (mn, mx) in rooms) { ins += Count(mn + off + new Vector3(0.15f), mx + off - new Vector3(0.15f), null, 50); if (ins >= 50) break; }
                        if (ins < 50) foreach (var sl in wins) foreach (var (tag, mn, mx) in sl) { fac += Count(mn + off, mx + off, tag, 200); if (fac >= 200) break; }
                        double score = ins * 5 + fac;
                        double wx = p.x + dx * Math.Cos(yaw * Math.PI / 180) - dy * Math.Sin(yaw * Math.PI / 180), wy = p.y + dx * Math.Sin(yaw * Math.PI / 180) + dy * Math.Cos(yaw * Math.PI / 180);
                        if (p.z + dz < zMin || p.z + dz > zMax) continue;   // CLASH_ZMIN/CLASH_ZMAX: keep clear of another interior's floors
                        results.Add((score, Math.Sqrt(dx * dx + dy * dy + dz * dz), yaw, wx, wy, p.z + dz, ins, fac));
                    }
            });
            Console.Error.WriteLine($"  {p.id} yaw {yaw}: x {x0}..{x1} y {y0}..{y1} z {z0}..{z1}");
            // the clean spots, nearest first, until three are inside the tower's shell (not on a roof or beside the tower)
            int good = 0, tried = 0;
            foreach (var r in results.Where(r => r.yaw == yaw && r.score == 0).OrderBy(r => r.dist).ToList())
            {
                if (good >= 3 || ++tried > 3000) break;
                double c2 = Math.Cos(-yaw * Math.PI / 180), s2 = Math.Sin(-yaw * Math.PI / 180), ddx = r.wx - p.x, ddy = r.wy - p.y;
                var off = new Vector3((float)(ddx * c2 - ddy * s2), (float)(ddx * s2 + ddy * c2), (float)(r.wz - p.z));
                var why = Enclosure(lt, grid, rooms, off);
                if (why == null) { good++; Console.WriteLine($"  ENCL ({r.wx:0.00}, {r.wy:0.00}, {r.wz:0.0}) yaw {r.yaw}  moved {r.dist:0.0} m"); }
                else if (tried <= 2) Console.WriteLine($"  open ({r.wx:0.00}, {r.wy:0.00}, {r.wz:0.0}) yaw {r.yaw}: {why}");
            }
            if (good == 0)
            {   // the least bad spots inside the shell
                Console.WriteLine($"  yaw {yaw}: no clean spot inside the shell ({tried} tried)");
                int shown = 0, t2 = 0;
                foreach (var r in results.Where(r => r.yaw == yaw && r.score > 0 && r.ins == 0).OrderBy(r => r.score).ThenBy(r => r.dist).ToList())
                {
                    if (shown >= 3 || ++t2 > 3000) break;
                    double c2 = Math.Cos(-yaw * Math.PI / 180), s2 = Math.Sin(-yaw * Math.PI / 180), ddx = r.wx - p.x, ddy = r.wy - p.y;
                    var off = new Vector3((float)(ddx * c2 - ddy * s2), (float)(ddx * s2 + ddy * c2), (float)(r.wz - p.z));
                    if (Enclosure(lt, grid, rooms, off) == null) { shown++; Console.WriteLine($"  ENCL~ score {r.score} (faces {r.fac}) ({r.wx:0.00}, {r.wy:0.00}, {r.wz:0.0}) yaw {r.yaw}  moved {r.dist:0.0} m"); }
                }
            }
        }
    }

    // a rooftop spot for the flat (a penthouse on the tower's roof, our own facade round it): turned by 0/90/180/270, moved in
    // 2 m steps over the tower; the floor goes on the highest roof under it, which must carry the whole footprint (no part more
    // than 1.5 m above the roof), with open sky over it, nothing of the map in its rooms and no face turned to its glass within 3 m
    static void RoofSearch((string id, string mlo, double x, double y, double z, double yaw, string bldg) p, List<(Vector3 mn, Vector3 mx)> rooms,
        List<(string tag, Vector3 mn, Vector3 mx)[]> wins, List<(YmapEntityDef en, string ymap)> near, Func<uint, List<Vector3[]>> tris)
    {
        double region = double.TryParse(Environment.GetEnvironmentVariable("CLASH_REGION"), out var rg) ? rg : 0;
        var world = new List<Vector3[]>(); var host = new List<Vector3[]>(); var owner = new List<int>(); var two = new List<bool>();
        var ents = new List<(string name, Vector3 pos, float z0, float z1)>();
        foreach (var (en, ymap) in near)
        {
            double lim = Math.Max(140, region + 40);
            if (Math.Abs(en.Position.X - p.x) > lim || Math.Abs(en.Position.Y - p.y) > lim) continue;
            var aname = JenkIndex.GetString(en._CEntityDef.archetypeName);
            if (aname.StartsWith("islaneon_") && !aname.StartsWith("islaneon_hg_")) continue;
            var tl = tris((uint)en._CEntityDef.archetypeName); if (tl == null) continue;
            float ez0 = float.MaxValue, ez1 = float.MinValue;
            foreach (var t in tl)
            {
                var w = t.Select(v => en.Position + Vector3.Transform(v * en.Scale, en.Orientation)).ToArray();
                world.Add(w); two.Add(TwoSided(aname)); owner.Add(ents.Count); if (aname == p.bldg) host.Add(w);
                foreach (var v in w) { ez0 = Math.Min(ez0, v.Z); ez1 = Math.Max(ez1, v.Z); }
            }
            ents.Add((aname, en.Position, ez0, ez1));
        }
        if (host.Count == 0 && region == 0) { Console.WriteLine("  (host not found)"); return; }
        var rmn = new Vector3(rooms.Min(r => r.mn.X), rooms.Min(r => r.mn.Y), rooms.Min(r => r.mn.Z));
        var rmx = new Vector3(rooms.Max(r => r.mx.X), rooms.Max(r => r.mx.Y), rooms.Max(r => r.mx.Z));
        // where the roof is read: the room middles, inset corners and edge middles, and a 3 m grid over the footprint
        var pts = new List<(float x, float y)>();
        foreach (var (mn, mx) in rooms)
            foreach (var (x, y) in new[] { ((mn.X + mx.X) / 2, (mn.Y + mx.Y) / 2), (mn.X + 0.4f, mn.Y + 0.4f), (mx.X - 0.4f, mn.Y + 0.4f), (mn.X + 0.4f, mx.Y - 0.4f), (mx.X - 0.4f, mx.Y - 0.4f),
                                           ((mn.X + mx.X) / 2, mn.Y + 0.4f), ((mn.X + mx.X) / 2, mx.Y - 0.4f), (mn.X + 0.4f, (mn.Y + mx.Y) / 2), (mx.X - 0.4f, (mn.Y + mx.Y) / 2) })
                pts.Add((x, y));
        for (float x = rmn.X + 1.5f; x < rmx.X; x += 3) for (float y = rmn.Y + 1.5f; y < rmx.Y; y += 3) pts.Add((x, y));
        var found = new System.Collections.Concurrent.ConcurrentBag<(double yaw, double wx, double wy, double wz, double drop, int fac, double dist, int on)>();
        foreach (double dyaw in new[] { 0.0, 90, 180, 270 })
        {
            double yaw = p.yaw + dyaw, c = Math.Cos(-yaw * Math.PI / 180), s = Math.Sin(-yaw * Math.PI / 180);
            Vector3 L(Vector3 w) { double dx = w.X - p.x, dy = w.Y - p.y; return new Vector3((float)(dx * c - dy * s), (float)(dx * s + dy * c), (float)(w.Z - p.z)); }
            var lt = world.Select(t => t.Select(L).ToArray()).ToList();
            var hmn = new Vector3(float.MaxValue); var hmx = new Vector3(float.MinValue);
            foreach (var t in host) foreach (var v in t) { var q = L(v); hmn = Vector3.Min(hmn, q); hmx = Vector3.Max(hmx, q); }
            if (region > 0) { hmn = new Vector3((float)-region, (float)-region, -300); hmx = new Vector3((float)region, (float)region, 400); }
            var grid = new Dictionary<(int, int), List<int>>();
            for (int i = 0; i < lt.Count; i++)
            {
                var t = lt[i]; var a = Vector3.Min(t[0], Vector3.Min(t[1], t[2])); var b = Vector3.Max(t[0], Vector3.Max(t[1], t[2]));
                if (b.X - a.X > 400 || b.Y - a.Y > 400) continue;
                for (int gx = (int)Math.Floor(a.X / 2); gx <= (int)Math.Floor(b.X / 2); gx++)
                    for (int gy = (int)Math.Floor(a.Y / 2); gy <= (int)Math.Floor(b.Y / 2); gy++)
                    { if (!grid.TryGetValue((gx, gy), out var l)) grid[(gx, gy)] = l = new(); l.Add(i); }
            }
            // the highest surface at (x, y) below zTop (-inf if none), and whether anything is above z0
            float Top(float x, float y, float zTop, out bool above, float z0) => Top2(x, y, zTop, out above, z0, out _);
            float Top2(float x, float y, float zTop, out bool above, float z0, out int who)
            {
                float best = float.NegativeInfinity; above = false; who = -1;
                if (!grid.TryGetValue(((int)Math.Floor(x / 2), (int)Math.Floor(y / 2)), out var l)) return best;
                foreach (var i in l)
                {
                    var t = lt[i];
                    float d = (t[1].Y - t[2].Y) * (t[0].X - t[2].X) + (t[2].X - t[1].X) * (t[0].Y - t[2].Y);
                    if (Math.Abs(d) < 1e-6f) continue;
                    float a = ((t[1].Y - t[2].Y) * (x - t[2].X) + (t[2].X - t[1].X) * (y - t[2].Y)) / d;
                    float b = ((t[2].Y - t[0].Y) * (x - t[2].X) + (t[0].X - t[2].X) * (y - t[2].Y)) / d;
                    if (a < -1e-4f || b < -1e-4f || a + b > 1.0001f) continue;
                    float z = a * t[0].Z + b * t[1].Z + (1 - a - b) * t[2].Z;
                    if (z > z0) above = true;
                    if (z < zTop && z > best) { best = z; who = owner[i]; }
                }
                return best;
            }
            var marks = new ThreadLocal<(int[] m, int[] stamp)>(() => (new int[lt.Count], new int[1]));
            int Count(Vector3 mn, Vector3 mx, string tag, int cap)
            {
                var (mk, st) = marks.Value; int stamp = ++st[0]; int n = 0;
                for (int gx = (int)Math.Floor(mn.X / 2); gx <= (int)Math.Floor(mx.X / 2); gx++)
                    for (int gy = (int)Math.Floor(mn.Y / 2); gy <= (int)Math.Floor(mx.Y / 2); gy++)
                        if (grid.TryGetValue((gx, gy), out var l))
                            foreach (var i in l)
                            {
                                if (mk[i] == stamp) continue; mk[i] = stamp;
                                var t = lt[i];
                                if (tag != null && !two[i] && !Facing(tag, Vector3.Cross(t[1] - t[0], t[2] - t[0]))) continue;
                                if (TriBox(t, mn, mx) && ++n >= cap) return n;
                            }
                return n;
            }
            float MaxIn(Vector3 mn, Vector3 mx)
            {
                var (mk, st) = marks.Value; int stamp = ++st[0]; float best = float.NegativeInfinity;
                for (int gx = (int)Math.Floor(mn.X / 2); gx <= (int)Math.Floor(mx.X / 2); gx++)
                    for (int gy = (int)Math.Floor(mn.Y / 2); gy <= (int)Math.Floor(mx.Y / 2); gy++)
                        if (grid.TryGetValue((gx, gy), out var l))
                            foreach (var i in l)
                            {
                                if (mk[i] == stamp) continue; mk[i] = stamp;
                                var t = lt[i];
                                if (TriBox(t, mn, mx)) best = Math.Max(best, Math.Min(mx.Z, Math.Max(t[0].Z, Math.Max(t[1].Z, t[2].Z))));
                            }
                return best;
            }
            float zTop = hmx.Z + 2;
            int x0 = (int)Math.Ceiling(hmn.X - rmn.X), x1 = (int)Math.Floor(hmx.X - rmx.X), y0 = (int)Math.Ceiling(hmn.Y - rmn.Y), y1 = (int)Math.Floor(hmx.Y - rmx.Y);
            x0 += ((x0 % 2) + 2) % 2; y0 += ((y0 % 2) + 2) % 2;
            if (x0 > x1 || y0 > y1) { Console.WriteLine($"  yaw {yaw}: the roof is smaller than the flat"); continue; }
            var rej = new int[6]; float minSpread = float.MaxValue; string minAt = ""; object lk = new();
            Parallel.For(0, (x1 - x0) / 2 + 1, ix =>
            {
                int dx = x0 + ix * 2;
                for (int dy = y0; dy <= y1; dy += 2)
                {
                    Interlocked.Increment(ref rej[0]);
                    float hi = float.NegativeInfinity, lo = float.PositiveInfinity; bool sky = true;
                    var zs = new float[pts.Count];
                    for (int k = 0; k < pts.Count; k++) { zs[k] = Top(pts[k].x + dx, pts[k].y + dy, zTop, out _, float.MaxValue); hi = Math.Max(hi, zs[k]); lo = Math.Min(lo, zs[k]); }
                    if (float.IsNegativeInfinity(lo)) { Interlocked.Increment(ref rej[1]); continue; }
                    lock (lk) if (hi - lo < minSpread) { minSpread = hi - lo; minAt = $"({dx},{dy}) roof {lo + p.z:0.0}..{hi + p.z:0.0}"; }
                    if (hi - lo > (region > 0 ? 5f : 16f)) { Interlocked.Increment(ref rej[2]); continue; }   // a plinth over the roof's steps and units, our walls down to the lowest of them
                    int on = -1;
                    if (region > 0)
                    {   // on a building's roof (a model at least 12 m tall), not a street, a car park deck or the ground
                        for (int k = 0; k < pts.Count && on < 0; k++) if (zs[k] < lo + 0.3f) Top2(pts[k].x + dx, pts[k].y + dy, lo + 0.3f, out _, float.MaxValue, out on);
                        if (on < 0 || ents[on].z1 - ents[on].z0 < 12 || lo + p.z < ents[on].z1 - 6) { Interlocked.Increment(ref rej[1]); continue; }
                    }
                    float fz = hi + 0.05f;
                    for (int k = 0; k < pts.Count && sky; k++) { Top(pts[k].x + dx, pts[k].y + dy, float.MaxValue, out bool ab, fz + rmx.Z + 0.1f); if (ab) sky = false; }
                    if (!sky) { Interlocked.Increment(ref rej[3]); continue; }
                    // stair housings, units and the like between the sample points: the floor goes over them (a taller plinth)
                    float plinth = region > 0 ? 10f : 16f; bool clear = false;
                    for (int it = 0; it < 4 && !clear; it++)
                    {
                        float top = float.NegativeInfinity;
                        foreach (var (mn, mx) in rooms) top = Math.Max(top, MaxIn(mn + new Vector3(dx + 0.15f, dy + 0.15f, fz + 0.05f), mx + new Vector3(dx - 0.15f, dy - 0.15f, fz - 0.15f)));
                        if (float.IsNegativeInfinity(top)) clear = true; else fz = top + 0.05f;
                        if (fz - lo > plinth) break;
                    }
                    if (!clear || fz - lo > plinth) { Interlocked.Increment(ref rej[4]); continue; }
                    sky = true;
                    for (int k = 0; k < pts.Count && sky; k++) { Top(pts[k].x + dx, pts[k].y + dy, float.MaxValue, out bool ab, fz + rmx.Z + 0.1f); if (ab) sky = false; }
                    if (!sky) { Interlocked.Increment(ref rej[3]); continue; }
                    hi = fz - 0.05f;
                    var off = new Vector3(dx, dy, fz);
                    int near3 = 0, fac = 0;
                    foreach (var sl in wins) { near3 += Count(sl[0].mn + off, sl[0].mx + off, sl[0].tag, 1); if (near3 > 0) break; }
                    if (near3 > 0) { Interlocked.Increment(ref rej[5]); continue; }
                    foreach (var sl in wins) if (sl.Length > 1) fac += Count(sl[1].mn + off, sl[1].mx + off, sl[1].tag, 100);
                    double wx = p.x + dx * Math.Cos(yaw * Math.PI / 180) - dy * Math.Sin(yaw * Math.PI / 180), wy = p.y + dx * Math.Sin(yaw * Math.PI / 180) + dy * Math.Cos(yaw * Math.PI / 180);
                    found.Add((yaw, wx, wy, p.z + fz, hi - lo + 0.05, fac, Math.Sqrt(dx * dx + dy * dy), on));
                }
            });
            Console.Error.WriteLine($"  {p.id} yaw {yaw}: {rej[0]} spots, no roof {rej[1]}, uneven {rej[2]}, covered {rej[3]}, map in rooms {rej[4]}, faces at the glass {rej[5]}; least uneven {minSpread:0.0} m at {minAt}");
        }
        if (found.IsEmpty) { Console.WriteLine("  ROOF none"); return; }
        if (region > 0)
        {   // one spot per building, the highest roofs first
            foreach (var r in found.GroupBy(r => r.on).Select(g => g.OrderBy(r => r.fac).ThenBy(r => r.drop).ThenBy(r => r.dist).First()).OrderByDescending(r => r.wz).Take(12))
                Console.WriteLine($"  ROOF ({r.wx:0.00}, {r.wy:0.00}, {r.wz:0.00}) yaw {r.yaw}  on {ents[r.on].name} at ({ents[r.on].pos.X:0.0},{ents[r.on].pos.Y:0.0}) z {ents[r.on].z0:0}..{ents[r.on].z1:0}  drop {r.drop:0.00}  faces 3-10 m {r.fac}  {r.dist:0} m away");
            return;
        }
        foreach (var g in found.GroupBy(r => r.yaw))
            foreach (var r in g.OrderBy(r => r.drop).ThenBy(r => r.fac).ThenBy(r => r.dist).Take(3))
                Console.WriteLine($"  ROOF ({r.wx:0.00}, {r.wy:0.00}, {r.wz:0.00}) yaw {r.yaw}  roof drop {r.drop:0.00}  faces 3-10 m {r.fac}  moved {r.dist:0.0} m");
    }

    // is the flat (rooms + off, in the frame of the triangles) inside a building's shell: map geometry above every part of it
    // (a roof or the floors above) and below (the floor it stands on), and looking out level from its middle the first surface
    // in each of the four directions is seen from behind (the inside of the tower's walls, culled) - not a roof under the
    // open sky, nor the outside of another wall. null if so, else why not.
    static string Enclosure(List<Vector3[]> lt, Dictionary<(int, int), List<int>> grid, List<(Vector3 mn, Vector3 mx)> rooms, Vector3 off)
    {
        IEnumerable<int> At(float x, float y)
        {
            if (grid == null) return Enumerable.Range(0, lt.Count);
            return grid.TryGetValue(((int)Math.Floor(x / 2), (int)Math.Floor(y / 2)), out var l) ? l : Enumerable.Empty<int>();
        }
        bool Vertical(float x, float y, float z0, bool up)
        {
            foreach (var i in At(x, y))
            {
                var t = lt[i];
                float d = (t[1].Y - t[2].Y) * (t[0].X - t[2].X) + (t[2].X - t[1].X) * (t[0].Y - t[2].Y);
                if (Math.Abs(d) < 1e-6f) continue;
                float a = ((t[1].Y - t[2].Y) * (x - t[2].X) + (t[2].X - t[1].X) * (y - t[2].Y)) / d;
                float b = ((t[2].Y - t[0].Y) * (x - t[2].X) + (t[0].X - t[2].X) * (y - t[2].Y)) / d;
                if (a < 0 || b < 0 || a + b > 1) continue;
                float z = a * t[0].Z + b * t[1].Z + (1 - a - b) * t[2].Z;
                if (up ? z > z0 && z < z0 + 250 : z < z0 && z > z0 - 250) return true;
            }
            return false;
        }
        foreach (var (mn0, mx0) in rooms)
        {
            var mn = mn0 + off; var mx = mx0 + off;
            foreach (var (x, y) in new[] { ((mn.X + mx.X) / 2, (mn.Y + mx.Y) / 2), (mn.X + 0.6f, mn.Y + 0.6f), (mx.X - 0.6f, mn.Y + 0.6f), (mn.X + 0.6f, mx.Y - 0.6f), (mx.X - 0.6f, mx.Y - 0.6f) })
            {
                if (!Vertical(x, y, mx.Z + 0.05f, true)) return $"open sky over ({x - off.X:0.0},{y - off.Y:0.0})";   // (under it the tower may be hollow down to the street)
            }
        }
        var amn = new Vector3(rooms.Min(r => r.mn.X), rooms.Min(r => r.mn.Y), rooms.Min(r => r.mn.Z)) + off;
        var amx = new Vector3(rooms.Max(r => r.mx.X), rooms.Max(r => r.mx.Y), rooms.Max(r => r.mx.Z)) + off;
        var o = (amn + amx) / 2; o.Z = amn.Z + 1.6f;
        foreach (var (dir, nm) in new[] { (Vector3.UnitX, "+x"), (-Vector3.UnitX, "-x"), (Vector3.UnitY, "+y"), (-Vector3.UnitY, "-y") })
        {
            float best = 150; bool back = false;
            IEnumerable<int> along = Enumerable.Range(0, lt.Count);
            if (grid != null)
            {   // the 2 m cells along the (axis-aligned) ray
                int gx = (int)Math.Floor(o.X / 2), gy = (int)Math.Floor(o.Y / 2), sx = Math.Sign(dir.X), sy = Math.Sign(dir.Y);
                var ids = new List<int>(); var seen = new HashSet<int>();
                for (int k = 0; k <= 76; k++)
                    if (grid.TryGetValue((gx + sx * k, gy + sy * k), out var l)) foreach (var i in l) if (seen.Add(i)) ids.Add(i);
                along = ids;
            }
            foreach (var i in along)
            {
                var t = lt[i];
                var e1 = t[1] - t[0]; var e2 = t[2] - t[0]; var pv = Vector3.Cross(dir, e2); float det = Vector3.Dot(e1, pv);
                if (Math.Abs(det) < 1e-7f) continue;
                var tv = o - t[0]; float u = Vector3.Dot(tv, pv) / det; if (u < 0 || u > 1) continue;
                var qv = Vector3.Cross(tv, e1); float v = Vector3.Dot(dir, qv) / det; if (v < 0 || u + v > 1) continue;
                float dist = Vector3.Dot(e2, qv) / det;
                if (dist > 0.05f && dist < best) { best = dist; back = Vector3.Dot(Vector3.Cross(e1, e2), dir) > 0; }
            }
            if (best >= 150) return $"nothing to {nm}";
            if (!back) return $"the outside of a wall {best:0} m to {nm}";
        }
        return null;
    }

    // window decals, signs, ad banners and glass are seen from both sides (lit window panels and the FLOW banner on hw1_02 show
    // through a flat's glass from behind)
    static bool TwoSided(string n) => new[] { "emissive", "emmisive", "decal", "sign", "banner", "billboard", "flow", "advert", "poster", "glass", "window" }.Any(n.Contains);

    // a face turned towards the window it is outside of (one you see from the flat; the backs of the host tower's shell are culled)
    static bool Facing(string tag, Vector3 n)
    {
        float l = n.Length(); if (l < 1e-6f) return false;
        n /= l;
        return tag[0] == '+' ? (tag[1] == 'x' ? n.X < -0.2f : n.Y < -0.2f) : (tag[1] == 'x' ? n.X > 0.2f : n.Y > 0.2f);
    }

    // triangle against axis-aligned box (separating axes)
    static bool TriBox(Vector3[] t, Vector3 mn, Vector3 mx)
    {
        var c = (mn + mx) / 2; var h = (mx - mn) / 2;
        if (h.X <= 0 || h.Y <= 0 || h.Z <= 0) return false;
        var v0 = t[0] - c; var v1 = t[1] - c; var v2 = t[2] - c;
        if (Math.Max(v0.X, Math.Max(v1.X, v2.X)) < -h.X || Math.Min(v0.X, Math.Min(v1.X, v2.X)) > h.X) return false;
        if (Math.Max(v0.Y, Math.Max(v1.Y, v2.Y)) < -h.Y || Math.Min(v0.Y, Math.Min(v1.Y, v2.Y)) > h.Y) return false;
        if (Math.Max(v0.Z, Math.Max(v1.Z, v2.Z)) < -h.Z || Math.Min(v0.Z, Math.Min(v1.Z, v2.Z)) > h.Z) return false;
        var e0 = v1 - v0; var e1 = v2 - v1; var e2 = v0 - v2;
        var n = Vector3.Cross(e0, e1);
        float rN = h.X * Math.Abs(n.X) + h.Y * Math.Abs(n.Y) + h.Z * Math.Abs(n.Z);
        if (Math.Abs(Vector3.Dot(n, v0)) > rN) return false;
        foreach (var e in new[] { e0, e1, e2 })
            foreach (var a in new[] { new Vector3(0, -e.Z, e.Y), new Vector3(e.Z, 0, -e.X), new Vector3(-e.Y, e.X, 0) })
            {
                float p0 = Vector3.Dot(a, v0), p1 = Vector3.Dot(a, v1), p2 = Vector3.Dot(a, v2);
                float r = h.X * Math.Abs(a.X) + h.Y * Math.Abs(a.Y) + h.Z * Math.Abs(a.Z);
                if (Math.Min(p0, Math.Min(p1, p2)) > r || Math.Max(p0, Math.Max(p1, p2)) < -r) return false;
            }
        return true;
    }
}
