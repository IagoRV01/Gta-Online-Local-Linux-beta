// The block's own street-side pieces, back: GTA's dt1_21 ground drawables carry, besides the construction site's dirt, the
// whole west strip along the boulevard (the tram and metro line and its trench, sidewalks and kerbs, the freeway's underside,
// the station stairs, girders and railings). Sinking them (Strip.cs OldGround) took all of that with them. They come back
// here as trimmed copies under our names: every triangle is clipped against the line u = G21_CUT_U (the podium's west
// face) and only the part west of it is kept, its vertices interpolated (position, normal, colour, uv, tangent). East of
// the line the plaza (Plaza.cs) is the ground. The originals' XML and embedded textures are in rockstar/g21 (exported
// with `xml x64i.rpf`), their textures otherwise come from the game's own dictionaries.
using System.Globalization;
using System.Xml;
using CodeWalker.GameFiles;

static partial class Build
{
    public const double G21_CUT_U = -28.0;
    static readonly (string name, double x, double y, double z, string txd, float lod)[] G21 =
    {
        ("dt1_21_ground1", -134.024, -981.649, 27.001, "dt1_21_bld", 3000), ("dt1_21_ground1_decals", -134.024, -981.649, 27.001, "dt1_21_bld", 200),
        ("dt1_21_ground2", -175.267, -1075.265, 26.714, "dt1_21_bld", 3000), ("dt1_21_ground2_decals", -175.267, -1075.265, 26.714, "dt1_21_bld", 200),
        ("dt1_21_detail21", -134.024, -981.649, 27.001, "dt1_21_glue", 300), ("dt1_21_detail", -218.794, -1074.004, 26.615, "dt1_21_glue", 300),   // (the last: the strip's railings; its other fifth was the site's netting)
    };
    // The texture dictionaries are the ones Rockstar's archetypes name (downtown_01_metadata_003_strm.ytyp): dt1_21_bld for the
    // four ground models, dt1_21_glue for the details (no file of that name: a slot gtxd.ymt makes, child of DowntownRD).
    // Until 2026-11-14 ground2 and its decals named "dt1_21_ground2", which does not exist: the tram line, the station
    // stairs and the bridge's underside drew whatever texture was bound last (the Los Santos seal of the model's own decal).

    // the box and sphere of the triangles that are left, as the archetype's XML
    static (string box, string sphere) KeptBox(XmlDocument doc)
    {
        var lo = new[] { 1e9, 1e9, 1e9 }; var hi = new[] { -1e9, -1e9, -1e9 };
        foreach (XmlNode geo in doc.SelectNodes("//Geometries/Item"))
        {
            var vd = geo.SelectSingleNode("VertexBuffer/Data") ?? geo.SelectSingleNode("VertexBuffer/Data1"); var id = geo.SelectSingleNode("IndexBuffer/Data"); if (vd == null || id == null) continue;
            var pos = vd.InnerText.Split('\n').Select(l => l.Trim()).Where(l => l.Length > 0).Select(l => l.Split("   ")[0].Trim().Split(' ').Select(t => double.Parse(t, CultureInfo.InvariantCulture)).ToArray()).ToArray();
            foreach (var i in id.InnerText.Split(new[] { ' ', '\n', '\r', '\t' }, StringSplitOptions.RemoveEmptyEntries).Select(int.Parse)) for (int k = 0; k < 3; k++) { lo[k] = Math.Min(lo[k], pos[i][k]); hi[k] = Math.Max(hi[k], pos[i][k]); }
        }
        string V(string n, Func<int, double> f) => FormattableString.Invariant($"   <{n} x=\"{f(0):0.####}\" y=\"{f(1):0.####}\" z=\"{f(2):0.####}\" />");
        double r = Math.Sqrt(Enumerable.Range(0, 3).Sum(k => Math.Pow(hi[k] - lo[k], 2))) / 2;
        return (V("bbMin", k => lo[k]) + V("bbMax", k => hi[k]), V("bsCentre", k => (lo[k] + hi[k]) / 2) + FormattableString.Invariant($"   <bsRadius value=\"{r:0.###}\" />"));
    }

    static void WriteG21(string srcDir, List<(string name, byte[] data)> files)
    {
        string dir = Path.Combine(srcDir, "rockstar", "g21");
        if (!Directory.Exists(dir)) { Console.WriteLine("g21: no rockstar/g21"); return; }
        double r = MHC_H * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r);
        foreach (var g in G21)
        {
            string path = Path.Combine(dir, g.name + ".ydr.xml");
            if (!File.Exists(path)) continue;
            var doc = new XmlDocument(); doc.Load(path);
            double U(double lx, double ly) { double dx = g.x + lx - MHC_X, dy = g.y + ly - MHC_Y; return dx * c + dy * s; }
            int kept = 0, cut = 0, dropped = 0;
            foreach (XmlNode geo in doc.SelectNodes("//Geometries/Item").Cast<XmlNode>().ToList())
            {
                var vd = geo.SelectSingleNode("VertexBuffer/Data") ?? geo.SelectSingleNode("VertexBuffer/Data1");
                var id = geo.SelectSingleNode("IndexBuffer/Data");
                if (vd == null || id == null) continue;
                // a vertex: groups of numbers separated by 3 spaces (position, normal, colour, uv, tangent...)
                var verts = vd.InnerText.Split('\n').Select(l => l.Trim()).Where(l => l.Length > 0)
                    .Select(l => l.Split(new[] { "   " }, StringSplitOptions.None).Select(gr => gr.Trim().Split(' ').Select(t => double.Parse(t, CultureInfo.InvariantCulture)).ToArray()).ToArray()).ToList();
                var idx = id.InnerText.Split(new[] { ' ', '\n', '\r', '\t' }, StringSplitOptions.RemoveEmptyEntries).Select(int.Parse).ToList();
                var colourGroup = 2;   // GTAV1-style layouts: Position, Normal, Colour0, ... (colours are 0..255 integers)
                int Lerp(int a, int b, double t)
                {
                    var va = verts[a]; var vb = verts[b];
                    var nv = new double[va.Length][];
                    for (int k = 0; k < va.Length; k++)
                    {
                        nv[k] = new double[va[k].Length];
                        for (int q = 0; q < va[k].Length; q++) nv[k][q] = va[k][q] + (vb[k][q] - va[k][q]) * t;
                        if (k == colourGroup && va[k].Length == 4 && va[k].All(x => x == Math.Floor(x))) for (int q = 0; q < 4; q++) nv[k][q] = Math.Round(nv[k][q]);
                    }
                    verts.Add(nv); return verts.Count - 1;
                }
                var outIdx = new List<int>();
                for (int t = 0; t + 2 < idx.Count; t += 3)
                {
                    int[] tri = { idx[t], idx[t + 1], idx[t + 2] };
                    double[] d = tri.Select(i => U(verts[i][0][0], verts[i][0][1]) - G21_CUT_U).ToArray();   // < 0: west, kept
                    int nin = d.Count(x => x < 0);
                    if (nin == 3) { outIdx.AddRange(tri); kept++; continue; }
                    if (nin == 0) { dropped++; continue; }
                    // clip the triangle against the line, keeping the west part (1 or 2 triangles), winding preserved
                    var poly = new List<int>();
                    for (int k = 0; k < 3; k++)
                    {
                        int a = tri[k], b = tri[(k + 1) % 3]; double da = d[k], db = d[(k + 1) % 3];
                        if (da < 0) poly.Add(a);
                        if ((da < 0) != (db < 0)) poly.Add(Lerp(a, b, da / (da - db)));
                    }
                    for (int k = 1; k + 1 < poly.Count; k++) outIdx.AddRange(new[] { poly[0], poly[k], poly[k + 1] });
                    cut++;
                }
                if (outIdx.Count == 0) { geo.ParentNode.RemoveChild(geo); continue; }
                if (verts.Count > 65000) throw new Exception("g21: too many vertices in " + g.name);
                string F6(double x) => x.ToString("0.######", CultureInfo.InvariantCulture);
                vd.InnerText = "\n" + string.Join("\n", verts.Select(v => "       " + string.Join("   ", v.Select(gr => string.Join(" ", gr.Select(F6)))))) + "\n      ";
                id.InnerText = "\n" + string.Join("\n", outIdx.Chunk(24).Select(ch => "       " + string.Join(" ", ch))) + "\n      ";
                var vb = geo.SelectSingleNode("VertexBuffer");
                var vc = vb?.SelectSingleNode("VertexCount") ?? geo.SelectSingleNode("VertexCount");
                if (vc?.Attributes?["value"] != null) vc.Attributes["value"].Value = verts.Count.ToString();
                var ic = geo.SelectSingleNode("IndexBuffer/IndexCount");
                if (ic?.Attributes?["value"] != null) ic.Attributes["value"].Value = outIdx.Count.ToString();
            }
            if (kept + cut == 0) { Console.WriteLine($"g21: {g.name}: all of it is the site, left to the plaza"); continue; }
            // models (and their LOD lists) left without geometry go too
            foreach (XmlNode m in doc.SelectNodes("//DrawableModelsHigh/Item|//DrawableModelsMedium/Item|//DrawableModelsLow/Item|//DrawableModelsVeryLow/Item").Cast<XmlNode>().ToList())
                if (m.SelectNodes("Geometries/Item").Count == 0) m.ParentNode.RemoveChild(m);
            string arch = "islaneon_g21_" + g.name.Substring("dt1_21_".Length);
            string tex = Path.Combine(dir, g.name + ".ydr_files", g.name);
            var data = XmlMeta.GetData(doc, MetaFormat.Ydr, Directory.Exists(tex) ? tex : dir);
            if (data == null || data.Length == 0) throw new Exception("g21: conversion failed " + g.name);
            files.Add((arch + ".ydr", data));
            var (box, sphere) = KeptBox(doc);
            PermanentArchetypeXml.Add(string.Join(Environment.NewLine, new[] {
                "  <Item type=\"CBaseArchetypeDef\">", $"   <lodDist value=\"{F(g.lod)}\" />", "   <flags value=\"0\" />", "   <specialAttribute value=\"0\" />",
                box, sphere, "   <hdTextureDist value=\"150\" />",
                $"   <name>{arch}</name>", $"   <textureDictionary>{g.txd}</textureDictionary>", "   <clipDictionary />", "   <drawableDictionary />",
                "   <physicsDictionary />", "   <assetType>ASSET_TYPE_DRAWABLE</assetType>", $"   <assetName>{arch}</assetName>", "   <extensions />", "  </Item>" }));
            Ents.Add((arch, g.x, g.y, g.z, 0, g.lod));
            Console.WriteLine($"g21: {arch}: {kept} triangles kept, {cut} cut at u {G21_CUT_U}, {dropped} left to the plaza");
        }
    }
}
