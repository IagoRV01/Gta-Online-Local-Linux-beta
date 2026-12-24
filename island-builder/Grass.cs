using CodeWalker.GameFiles;
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
using SharpDX;

// Grass as the game's own instance lists (rage__fwGrassInstanceListDef), in maps of their own (islaneon_grass_x_y).
// Models with the grass_batch shader MUST go in such a list: placed as entities, their vertex shader reads an instance buffer
// nobody made and the game stops in D3D11.DLL a few seconds after getting near them (that was the crash of 2026-12-22).
static partial class Build
{
    // model -> scale range, lod distance, fade start (Cayo Perico's own values)
    static readonly Dictionary<string, (Vector3 scale, uint lod, float fade)> GrassKinds = new()
    {
        ["h4_prop_grass_med_01"] = (new(.6f, 1f, .3f), 100, 25), ["h4_prop_grass_wiregrass_01"] = (new(.6f, 1f, .3f), 100, 25), ["h4_prop_grass_tropical_lush_01"] = (new(.5f, 1f, .3f), 100, 25),
        ["h4_prop_bush_fern_low_01"] = (new(.6f, 1.1f, .2f), 100, 30), ["h4_prop_bush_seagrape_low_01"] = (new(.6f, 1.1f, .2f), 100, 30),
        ["h4_prop_bush_ear_aa"] = (new(.6f, 1.1f, .2f), 100, 30), ["h4_prop_bush_mang_ad"] = (new(.7f, 1.1f, .2f), 100, 30)   // every grass_batch model in use: check new plants with propshaders (docs)
    };
    static readonly List<(string arch, double x, double y, double z, double nx, double ny)> Grass = new();   // world coordinates
    static void GrassAt(string a, double x, double y) { double z = SampleH(x, y), sx = (SampleH(x + 1, y) - SampleH(x - 1, y)) / 2, sy = (SampleH(x, y + 1) - SampleH(x, y - 1)) / 2, l = Math.Sqrt(sx * sx + sy * sy + 1); Grass.Add((a, WX + x, WY + y, z - .04, -sx / l, -sy / l)); }

    // the meadows, the jungle floor and the back of the beaches: thick in patches, thin between them, nothing on what is built
    static void ScatterGrass()
    {
        var rnd = new Random(909); var st = new List<(double, double)>(); int[] why = new int[4]; var near = PreparedGeometryFactory.Prepare(Built.Buffer(.9)); int[] cnt = new int[3];
        for (double gy = -670; gy < 660; gy += 2.6) for (double gx = -670; gx < 730; gx += 2.6)
            {
                double x = gx + rnd.NextDouble() * 2.6, y = gy + rnd.NextDouble() * 2.6, r = rnd.NextDouble(); int i = Math.Clamp((int)Math.Round((x - G0) / GS), 0, CELLS), j = Math.Clamp((int)Math.Round((y - G0) / GS), 0, CELLS); double h = H[i, j], e = CoastE[i, j]; if (h < .9 || e < 8) { why[0]++; continue; }
                int cls = Classify(i, j); if (cls == 2) { why[1]++; continue; } double patch = FbmC(x * .035 + 9, y * .035 + 2), n = FbmC(x * .011 + 4, y * .011 - 3), want = cls == 1 ? (e > 20 ? .05 + .3 * Math.Max(0, patch) : 0) : .2 + 1.1 * Math.Max(0, patch); st.Add((patch, n)); if (r > want) { why[2]++; continue; } if (near.Intersects(Pt(x, y))) { why[3]++; continue; }
                double q = rnd.NextDouble(); string a = cls == 1 ? (q < .85 ? "h4_prop_grass_wiregrass_01" : "h4_prop_bush_seagrape_low_01") : n > -.06 ? (q < .55 ? "h4_prop_grass_tropical_lush_01" : q < .7 ? "h4_prop_bush_fern_low_01" : q < .76 ? "h4_prop_bush_ear_aa" : "h4_prop_grass_med_01") : q < .72 ? "h4_prop_grass_med_01" : q < .93 ? "h4_prop_grass_wiregrass_01" : "h4_prop_grass_tropical_lush_01";
                GrassAt(a, x, y); cnt[cls == 1 ? 1 : n > -.06 ? 2 : 0]++;
            }
        Console.WriteLine($"grass: {cnt[0]} meadow, {cnt[2]} jungle, {cnt[1]} beach; skipped sea {why[0]} rock {why[1]} thin {why[2]} built {why[3]}; patch {string.Join(" ", new[] { .05, .25, .5, .75, .95 }.Select(q => st.Select(v => v.Item1).OrderBy(v => v).ElementAt((int)(q * (st.Count - 1))).ToString("0.00")))} n {st.Min(v => v.Item2):0.00}..{st.Max(v => v.Item2):0.00}");
    }

    static IEnumerable<(string name, byte[] data)> GrassMaps()
    {
        foreach (var e in Ents.Where(e => GrassKinds.ContainsKey(e.arch))) Grass.Add((e.arch, e.x, e.y, e.z, 0, 0));   // set down one by one elsewhere (gardens, courts)
        Ents.RemoveAll(e => GrassKinds.ContainsKey(e.arch)); int total = 0, maps = 0, lists = 0;
        foreach (var c in Grass.GroupBy(g => ((int)Math.Floor(g.x / 240), (int)Math.Floor(g.y / 240))).OrderBy(g => g.Key))
        {
            var rnd = new Random(c.Key.Item1 * 1000 + c.Key.Item2); string name = $"islaneon_grass_{c.Key.Item1 + 60}_{c.Key.Item2 + 60}"; var bl = new List<YmapGrassInstanceBatch>();
            foreach (var g in c.GroupBy(g => (g.arch, (int)Math.Floor(g.x / 60), (int)Math.Floor(g.y / 60))).OrderBy(g => g.Key))   // small lists: each fades and is culled as a whole
            {
                var k = GrassKinds[g.Key.arch]; var l = g.ToList(); double x0 = l.Min(p => p.x) - .01, y0 = l.Min(p => p.y) - .01, z0 = l.Min(p => p.z) - .01, x1 = l.Max(p => p.x) + .01, y1 = l.Max(p => p.y) + .01, z1 = l.Max(p => p.z) + .01;
                ushort U(double v, double a, double b) => (ushort)Math.Clamp((v - a) / (b - a) * 65535, 0, 65535); byte B(double v) => (byte)Math.Clamp(v, 0, 255);
                bool sand = g.Key.arch.Contains("wiregrass"); var ins = l.Select(p =>
                {
                    double t = .85 + rnd.NextDouble() * .3, d = rnd.NextDouble() * 14;
                    return new rage__fwGrassInstanceListDef__InstanceData { Position = new ArrayOfUshorts3 { u0 = U(p.x, x0, x1), u1 = U(p.y, y0, y1), u2 = U(p.z, z0, z1) }, NormalX = B(127.5 + p.nx * 127.5), NormalY = B(127.5 + p.ny * 127.5), Color = sand ? new ArrayOfBytes3 { b0 = B(128 * t + d), b1 = B(124 * t), b2 = B(78 * t) } : new ArrayOfBytes3 { b0 = B(98 * t + d), b1 = B(116 * t), b2 = B(60 * t) }, Scale = (byte)rnd.Next(256), Ao = 255 };
                }).ToArray();
                bl.Add(new YmapGrassInstanceBatch { AABBMin = new((float)x0, (float)y0, (float)z0), AABBMax = new((float)x1, (float)y1, (float)z1), Instances = ins, Batch = new rage__fwGrassInstanceListDef { archetypeName = JenkHash.GenHash(g.Key.arch), ScaleRange = k.scale, lodDist = k.lod, LodFadeStartDist = k.fade, LodInstFadeRange = .75f, OrientToTerrain = 1 } });
                total += ins.Length; lists++;
            }
            var mn = bl.Select(b => b.AABBMin).Aggregate(Vector3.Min); var mx = bl.Select(b => b.AABBMax).Aggregate(Vector3.Max); var far = new Vector3(100);
            var y = new YmapFile { Name = name + ".ymap", GrassInstanceBatches = bl.ToArray() };
            y._CMapData = new CMapData { name = JenkHash.GenHash(name), flags = 0, contentFlags = 1088, entitiesExtentsMin = mn, entitiesExtentsMax = mx, streamingExtentsMin = mn - far, streamingExtentsMax = mx + far };
            maps++; yield return (name + ".ymap", y.Save());
        }
        foreach (var g in Grass.GroupBy(g => ((int)Math.Floor(g.x / 12), (int)Math.Floor(g.y / 12))).OrderByDescending(g => g.Count()).Take(3)) Console.WriteLine($"thickest: {g.Count()} at {g.Average(p => p.x):0.0} {g.Average(p => p.y):0.0} {g.Average(p => p.z):0.0}: {string.Join(" ", g.GroupBy(p => p.arch).Select(q => q.Key + "x" + q.Count()))}");
        Console.WriteLine($"grass maps: {maps} maps, {lists} lists, {total} plants");
    }
    // grass <dlc.rpf>: reads the instance lists back, and says which entities use a model that must be in one
    public static int GrassCheck(string a)
    {
        var f = new RpfFile(Path.GetFullPath(a), Path.GetFileName(a)); f.ScanStructure(null, e => Console.WriteLine("ERROR " + e)); var kinds = GrassKinds.Keys.ToDictionary(k => JenkHash.GenHash(k), k => k); int bad = 0, n = 0, m = 0;
        foreach (var e in Explore.AllEntriesDeep(f).OfType<RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ymap")))
        {
            var y = RpfFile.GetFile<YmapFile>(e); bad += y.AllEntities?.Count(q => kinds.ContainsKey(q._CEntityDef.archetypeName.Hash)) ?? 0; if (y.GrassInstanceBatches == null) continue; m++; var c = y._CMapData;
            foreach (var b in y.GrassInstanceBatches) { n += b.Instances.Length; if (b.Instances.Length == 0 || !kinds.ContainsKey(b.Batch.archetypeName) || float.IsNaN(b.AABBMin.X)) bad++; }
            if (m <= 3) { var b = y.GrassInstanceBatches[0]; var i = b.Instances[0]; Console.WriteLine($"{e.NameLower} flags {c.flags} content {c.contentFlags} ext {c.entitiesExtentsMin} {c.entitiesExtentsMax} lists {y.GrassInstanceBatches.Length} | {kinds[b.Batch.archetypeName]} n {b.Instances.Length} box {b.AABBMin} {b.AABBMax} lod {b.Batch.lodDist} col {i.Color.b0},{i.Color.b1},{i.Color.b2} n {i.NormalX},{i.NormalY}"); }
        }
        Console.WriteLine($"grass: {m} maps, {n} plants, {bad} BAD"); return bad == 0 ? 0 : 1;
    }
}
