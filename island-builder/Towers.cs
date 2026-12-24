// What stands under a tower flat. While somebody is in one of our flats the plugin hides the whole tower (NAPT_HIDE: its cornices
// and rails hang in the air outside the glass), and looking down from the window there was a hole down to nothing in its place.
// Each tower comes back here as a copy cut one storey under the flat, with a roof over the cut: a script map
// (islaneon_tower_<id>) that the plugin turns on together with the hiding. The originals' XML and embedded textures are in
// rockstar/towers (exported with `xml x64i.rpf <dir> dt1_10_build1.ydr`...; never published), the other textures come from the game's
// own dictionaries, named as Rockstar's archetypes name them.
using System.Globalization;
using System.Text;
using System.Xml;
using CodeWalker.GameFiles;

static partial class Build
{
    static readonly (string id, string model, double x, double y, double z, string txd)[] TOWERS =
    {
        ("dt10", "dt1_10_build1", -173.32, -744.31, 124.98, "dt1_10_build"), ("dt12", "dt1_12_build2", 108.13, -855.5, 83.2, "dt1_12_build"), ("dt09", "dt1_09_building_01", -277.47, -717.71, 78.26, "dt1_09_build"),
        ("vw02", "hw1_02_bld3x", 350.33, 214.09, 116.97, "hw1_02_build"), ("mw34", "kt1_02_skyscraper", -798.76, -599.74, 61.8, "kt1_02"), ("sm18", "kt1_05_01", -1015.03, -752.57, 46.87, "kt1_05"),
        ("sm12", "sm_13_bld2", -1521.43, -583.58, 47.64, "sm_13_bld"), ("sm01", "sm_15_bld2", -1375.21, -475.24, 60.96, "sm_15_bld2"),
    };
    const double TOWER_DROP = 3.4;      // the cut: this far under the flat's floor
    static readonly List<(string id, string model, XmlDocument doc, string txd, double x, double y, double z)> TowerDocs = new();

    static void BuildTowers(string srcDir)
    {
        string dir = Path.Combine(srcDir, "rockstar", "towers"); if (!Directory.Exists(dir)) { Console.WriteLine("towers: no rockstar/towers"); return; }
        foreach (var r in TOWERS.AsParallel().AsOrdered().Select(t => CutTower(dir, t)).ToList())
        {
            if (r.doc == null) continue; TowerDocs.Add((r.t.id, r.t.model, r.doc, r.t.txd, r.t.x, r.t.y, r.t.z));
            // the roof over the cut: rows of a 0.25 m raster of the tower's outline, and some plant where there is room
            var k = new Kit("hwt_" + r.t.id, 0, 0, 0, 0, 400).Embed(); double q = r.cell;
            foreach (var (i0, i1, j0, j1) in r.rows) k.Cap(k.M, "roofg", new() { (r.x0 + i0 * q, r.y0 + j0 * q), (r.x0 + i1 * q, r.y0 + j0 * q), (r.x0 + i1 * q, r.y0 + j1 * q), (r.x0 + i0 * q, r.y0 + j1 * q) }, r.cut, true);
            foreach (var (gx, gy, n) in r.plant) if (n % 3 == 0) k.AC(gx, gy, r.cut); else if (n % 3 == 1) k.Vent(gx, gy, r.cut); else k.Duct(gx - 1.5, gy, r.cut, 3);
            if (r.t.id == "dt12") { (double x, double y) a = (2.4, -35.1), b = (-25.2, -24.8); double z0 = r.cut - 1.5, z1 = 84 - r.t.z; k.Quad4("brick", (a.x, a.y, z0), (b.x, b.y, z0), (b.x, b.y, z1), (a.x, a.y, z1), false, k.M, true); }      // the hotel behind has no wall where this tower leans on it
            k.M.Phys = null; foreach (var pt in k.D.Parts) { var to = k.M.Get(pt.Tpl, pt.Tex); int b = to.Verts.Count; to.Verts.AddRange(pt.Verts); to.Idx.AddRange(pt.Idx.Select(i => i + b)); }
            Models.Add(k.M); Console.WriteLine($"tower {r.t.id}: {r.kept} triangles, {r.clipped} cut at z {r.t.z + r.cut:0.0}, roof {r.area:0} m2 in {r.rows.Count} pieces, {r.plant.Count} of plant");
        }
    }

    static ((string id, string model, double x, double y, double z, string txd) t, XmlDocument doc, double cut, int kept, int clipped, double x0, double y0, double cell, List<(int, int, int, int)> rows, List<(double, double, int)> plant, double area)
        CutTower(string dir, (string id, string model, double x, double y, double z, string txd) t)
    {
        var place = APT_PLACES.First(p => p.Id == t.id); double cut = place.Z - TOWER_DROP - t.z; int kept = 0, clipped = 0; var seg = new List<(double ax, double ay, double bx, double by)>();
        var doc = new XmlDocument(); string path = Path.Combine(dir, t.model + ".ydr.xml"); if (!File.Exists(path)) return (t, null, 0, 0, 0, 0, 0, 0, null, null, 0); doc.Load(path);
        string F6(double v) => v.ToString("0.######", CultureInfo.InvariantCulture);
        foreach (XmlNode geo in doc.SelectNodes("//Geometries/Item").Cast<XmlNode>().ToList())
        {
            var vd = geo.SelectSingleNode("VertexBuffer/Data") ?? geo.SelectSingleNode("VertexBuffer/Data1"); var id = geo.SelectSingleNode("IndexBuffer/Data"); if (vd == null || id == null) continue;
            var verts = vd.InnerText.Split('\n').Select(l => l.Trim()).Where(l => l.Length > 0).Select(l => l.Split("   ").Select(g => g.Trim().Split(' ').Select(v => double.Parse(v, CultureInfo.InvariantCulture)).ToArray()).ToArray()).ToList();
            var idx = id.InnerText.Split(new[] { ' ', '\n', '\r', '\t' }, StringSplitOptions.RemoveEmptyEntries).Select(int.Parse).ToList(); var outIdx = new List<int>();
            int Mix(int a, int b, double u)
            {
                var va = verts[a]; var vb = verts[b]; var nv = new double[va.Length][];
                for (int k = 0; k < va.Length; k++) { nv[k] = va[k].Zip(vb[k], (p, q) => p + (q - p) * u).ToArray(); if (k > 0 && va[k].Length == 4 && va[k].Concat(vb[k]).All(v => v == Math.Floor(v) && v >= 0)) for (int q = 0; q < 4; q++) nv[k][q] = Math.Round(nv[k][q]); }
                verts.Add(nv); return verts.Count - 1;
            }
            for (int i = 0; i + 2 < idx.Count; i += 3)
            {
                int[] tri = { idx[i], idx[i + 1], idx[i + 2] }; var d = tri.Select(v => verts[v][0][2] - cut).ToArray(); int nin = d.Count(v => v <= 0);
                if (t.id == "mw34" && tri.All(v => verts[v][0][0] < 9.5)) nin = 3;      // the two towers beside it are in the same model and stay whole: the game goes on hiding what is behind them
                if (nin == 3) { outIdx.AddRange(tri); kept++; continue; } if (nin == 0) continue;
                var poly = new List<int>(); var on = new List<int>();
                for (int k = 0; k < 3; k++) { int a = tri[k], b = tri[(k + 1) % 3]; double da = d[k], db = d[(k + 1) % 3]; if (da <= 0) poly.Add(a); if ((da <= 0) != (db <= 0)) { int m = Mix(a, b, da / (da - db)); poly.Add(m); on.Add(m); } }
                for (int k = 1; k + 1 < poly.Count; k++) outIdx.AddRange(new[] { poly[0], poly[k], poly[k + 1] });
                if (on.Count == 2) seg.Add((verts[on[0]][0][0], verts[on[0]][0][1], verts[on[1]][0][0], verts[on[1]][0][1])); clipped++;
            }
            if (outIdx.Count == 0) { geo.ParentNode.RemoveChild(geo); continue; }
            var map = new Dictionary<int, int>(); var used = new List<double[][]>(); var fin = outIdx.Select(v => { if (!map.TryGetValue(v, out int n)) { map[v] = n = used.Count; used.Add(verts[v]); } return n; }).ToList();
            if (used.Count > 65000) throw new Exception("towers: too many vertices in " + t.model);
            vd.InnerText = "\n" + string.Join("\n", used.Select(v => "       " + string.Join("   ", v.Select(g => string.Join(" ", g.Select(F6)))))) + "\n      ";
            id.InnerText = "\n" + string.Join("\n", fin.Chunk(24).Select(c => "       " + string.Join(" ", c))) + "\n      ";
            void Count(string p, int n) { if (geo.SelectSingleNode(p)?.Attributes?["value"] is XmlAttribute a) a.Value = n.ToString(); }
            Count("VertexBuffer/VertexCount", used.Count); Count("VertexCount", used.Count); Count("IndexBuffer/IndexCount", fin.Count);
        }
        foreach (XmlNode m in doc.SelectNodes("//DrawableModelsHigh/Item|//DrawableModelsMedium/Item|//DrawableModelsLow/Item|//DrawableModelsVeryLow/Item").Cast<XmlNode>().ToList()) if (m.SelectNodes("Geometries/Item").Count == 0) m.ParentNode.RemoveChild(m);
        if (t.id == "dt12") seg.Add((-23.9, -24.9, .9, -34.2)); if (t.id == "vw02") seg.Add((-8.7, 37.7, -35, -34));      // open where the next building leans on it (scripts/tower_outline.py)
        // inside the outline: what a flood from outside does not reach past the cut walls
        const double q = .25; if (seg.Count == 0) return (t, doc, cut, kept, clipped, 0, 0, q, new(), new(), 0);
        double x0 = seg.Min(s => Math.Min(s.ax, s.bx)) - 1, y0 = seg.Min(s => Math.Min(s.ay, s.by)) - 1; int nx = (int)((seg.Max(s => Math.Max(s.ax, s.bx)) + 1 - x0) / q) + 1, ny = (int)((seg.Max(s => Math.Max(s.ay, s.by)) + 1 - y0) / q) + 1; var g0 = new byte[nx, ny];
        foreach (var s in seg) { int n = (int)(Math.Sqrt((s.bx - s.ax) * (s.bx - s.ax) + (s.by - s.ay) * (s.by - s.ay)) / (q * .4)) + 1; for (int i = 0; i <= n; i++) { double u = i / (double)n; g0[Math.Clamp((int)((s.ax + (s.bx - s.ax) * u - x0) / q), 0, nx - 1), Math.Clamp((int)((s.ay + (s.by - s.ay) * u - y0) / q), 0, ny - 1)] = 1; } }
        // some outlines have slits (doors, joints between models): the walls are thickened by w cells until the flood stays out, and it is let back in by as much
        byte[,] best = null;
        foreach (int w in new[] { 0, 1, 2, 4, 8, 14, 22 })
        {
            var f = new int[nx, ny]; for (int a = 0; a < nx; a++) for (int b = 0; b < ny; b++) f[a, b] = g0[a, b] == 1 ? 0 : 1 << 20;      // cells to the nearest wall (chamfer)
            for (int a = 0; a < nx; a++) for (int b = 0; b < ny; b++) { if (a > 0) f[a, b] = Math.Min(f[a, b], f[a - 1, b] + 1); if (b > 0) f[a, b] = Math.Min(f[a, b], f[a, b - 1] + 1); }
            for (int a = nx - 1; a >= 0; a--) for (int b = ny - 1; b >= 0; b--) { if (a < nx - 1) f[a, b] = Math.Min(f[a, b], f[a + 1, b] + 1); if (b < ny - 1) f[a, b] = Math.Min(f[a, b], f[a, b + 1] + 1); }
            var g1 = (byte[,])g0.Clone(); var st = new Queue<(int, int, int)>(); var edge = new List<(int, int)>();
            for (int a = 0; a < nx; a++) for (int b = 0; b < ny; b++) if ((a == 0 || b == 0 || a == nx - 1 || b == ny - 1) && g0[a, b] == 0) { g1[a, b] = 2; st.Enqueue((a, b, 0)); }
            while (st.Count > 0) { var (a0, b0, _) = st.Dequeue(); foreach (var (a, b) in new[] { (a0 + 1, b0), (a0 - 1, b0), (a0, b0 + 1), (a0, b0 - 1) }) if (a >= 0 && b >= 0 && a < nx && b < ny && g1[a, b] == 0) { if (f[a, b] > w) { g1[a, b] = 2; st.Enqueue((a, b, 0)); } else edge.Add((a0, b0)); } }
            foreach (var (a, b) in edge) st.Enqueue((a, b, 0));
            while (st.Count > 0) { var (a0, b0, n) = st.Dequeue(); if (n >= w) continue; foreach (var (a, b) in new[] { (a0 + 1, b0), (a0 - 1, b0), (a0, b0 + 1), (a0, b0 - 1) }) if (a >= 0 && b >= 0 && a < nx && b < ny && g1[a, b] == 0) { g1[a, b] = 2; st.Enqueue((a, b, n + 1)); } }
            best = g1; if (g1.Cast<byte>().Count(v => v == 0) > .3 * nx * ny) break;
        }
        g0 = best;
        // rows, joined while the next one is the same
        var rows = new List<(int, int, int, int)>(); var open = new Dictionary<(int, int), int>(); double area = 0;
        for (int j = 0; j <= ny; j++)
        {
            var now = new HashSet<(int, int)>(); if (j < ny) for (int i = 0; i < nx; i++) if (g0[i, j] != 2) { int e = i; while (e < nx && g0[e, j] != 2) e++; if (e - i > 2) { now.Add((i, e)); area += (e - i) * q * q; } i = e; }
            foreach (var o in open.Where(o => !now.Contains(o.Key)).ToList()) { rows.Add((o.Key.Item1, o.Key.Item2, o.Value, j)); open.Remove(o.Key); }
            foreach (var n in now) open.TryAdd(n, j);
        }
        // plant on a loose grid, 2.5 m clear of every edge
        var plant = new List<(double, double, int)>(); int c = 0, m0 = (int)(2.5 / q);
        for (int i = m0; i < nx - m0; i += (int)(7.5 / q)) for (int j = m0; j < ny - m0; j += (int)(6.5 / q)) { bool free = true; for (int a = -m0; a <= m0 && free; a += 2) for (int b = -m0; b <= m0; b += 2) if (g0[i + a, j + b] != 0) { free = false; break; } if (free && ++c % 2 == 0) plant.Add((x0 + i * q, y0 + j * q, c / 2)); }
        return (t, doc, cut, kept, clipped, x0, y0, q, rows, plant, area);
    }

    public static int TowerTest(string srcDir) { BuildTowers(srcDir); return 0; }      // `towers <folder of the builder>`: only the cut, to look at the numbers
    static void WriteTowers(string srcDir, List<(string name, byte[] data)> files, Dictionary<string, (double[] mn, double[] mx)> sizes)
    {
        string dir = Path.Combine(srcDir, "rockstar", "towers");
        foreach (var t in TowerDocs)
        {
            string arch = "islaneon_tower_" + t.id, tex = Path.Combine(dir, t.model + ".ydr_files", t.model); var data = XmlMeta.GetData(t.doc, MetaFormat.Ydr, Directory.Exists(tex) ? tex : dir);
            if (data == null || data.Length == 0) throw new Exception("towers: conversion failed " + t.model); files.Add((arch + ".ydr", data));
            double[] Box(string n) { var b = t.doc.SelectSingleNode("Drawable/" + n); return new[] { "x", "y", "z" }.Select(a => double.Parse(b.Attributes[a].Value, CultureInfo.InvariantCulture)).ToArray(); } var mn = Box("BoundingBoxMin"); var mx = Box("BoundingBoxMax"); sizes[arch] = (mn, mx);
            PermanentArchetypeXml.Add(string.Join(Environment.NewLine, new[] {
                "  <Item type=\"CBaseArchetypeDef\">", "   <lodDist value=\"400\" />", "   <flags value=\"0\" />", "   <specialAttribute value=\"0\" />", $"   <bbMin x=\"{F(mn[0])}\" y=\"{F(mn[1])}\" z=\"{F(mn[2])}\" />", $"   <bbMax x=\"{F(mx[0])}\" y=\"{F(mx[1])}\" z=\"{F(mx[2])}\" />",
                "   <bsCentre x=\"0\" y=\"0\" z=\"0\" />", $"   <bsRadius value=\"{F(mx.Zip(mn, (a, b) => Math.Max(Math.Abs(a), Math.Abs(b))).Select(v => v * v).Sum() is double r2 ? Math.Sqrt(r2) : 150)}\" />", "   <hdTextureDist value=\"150\" />",
                $"   <name>{arch}</name>", $"   <textureDictionary>{t.txd}</textureDictionary>", "   <clipDictionary />", "   <drawableDictionary />", "   <physicsDictionary />", "   <assetType>ASSET_TYPE_DRAWABLE</assetType>", $"   <assetName>{arch}</assetName>", "   <extensions />", "  </Item>" }));
            var ents = new List<(string arch, double x, double y, double z, double yaw, float lod)> { (arch, t.x, t.y, t.z, 0, 400), ("islaneon_hwt_" + t.id, t.x, t.y, t.z, 0, 400) };
            files.Add((arch + ".ymap", Convert(YmapXml(sizes, arch, ents).Replace("<flags value=\"0\" />\n <contentFlags", "<flags value=\"1\" />\n <contentFlags"), MetaFormat.RSC, arch)));      // a script map: only when asked for
        }
    }
}
