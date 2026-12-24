using CodeWalker.GameFiles;
// The vector map (x64e levels/gta5/minimap.rpf, minimap_X_Y.ydd): what is in it, and our painted version with the island.
static partial class MapVec
{
    public static YddFile Load(string f)
    {
        var d = File.ReadAllBytes(f); var y = new YddFile(); RpfFile.LoadResourceFile(y, d, 165); y.Name = Path.GetFileName(f); return y;
    }
    public static int Info(string dir)
    {
        for (int x = 0; x < 8; x++) for (int y = 0; y < 9; y++) { JenkIndex.Ensure($"supertile_back_{x}_{y}"); JenkIndex.Ensure($"supertile_sea_{x}_{y}"); for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) JenkIndex.Ensure($"supertile_fore_{x}_{y}_tile_{a}_{b}"); }
        var cols = new Dictionary<string, int>();
        foreach (var f in Directory.GetFiles(dir, "minimap_*.ydd").OrderBy(q => q))
        {
            var y = Load(f); var dd = y.DrawableDict; Console.WriteLine($"{y.Name} {dd.Hashes.Length}");
            for (int k = 0; k < dd.Hashes.Length; k++)
            {
                var dr = dd.Drawables.data_items[k]; string n = JenkIndex.GetString(dd.Hashes[k]);
                var sb = new System.Text.StringBuilder($"  {n} bb {dr.BoundingBoxMin} {dr.BoundingBoxMax}");
                var sh = dr.ShaderGroup?.Shaders?.data_items; if (sh != null) sb.Append(" sh " + string.Join(",", sh.Select(s => s.Name + "/" + s.FileName + "/rb" + s.RenderBucket)));
                foreach (var m in dr.AllModels) foreach (var g in m.Geometries)
                {
                    sb.Append($" g v{g.VerticesCount} i{g.IndicesCount} st{g.VertexStride} {g.VertexData?.Info?.Flags:x}");
                    var vd = g.VertexData; if (vd == null) continue; int ci = -1; int off = 0;
                    for (int i = 0; i < g.VerticesCount; i++) { var by = vd.VertexBytes; int o = i * g.VertexStride; if (i == 0) sb.Append(" [" + Convert.ToHexString(by, o, g.VertexStride) + "]"); if (g.VertexStride >= 16) { string c = n.Split('_')[1] + " " + Convert.ToHexString(by, o + 12, 4); cols[c] = cols.GetValueOrDefault(c) + 1; } }
                }
                if (Environment.GetEnvironmentVariable("ALL") == "1" || f.Contains("_2_6") || f.Contains("_0_2")) Console.WriteLine(sb);
            }
        }
        foreach (var c in cols.OrderByDescending(c => c.Value).Take(40)) Console.WriteLine(c.Key + " x" + c.Value);
        return 0;
    }
}
static partial class MapVec
{
    // dump <dir> <out>: every triangle as 3 (x,y,z floats) + rgba, one file per layer (sea, back, fore)
    public static int Dump(string dir, string outDir)
    {
        Directory.CreateDirectory(outDir);
        var w = new Dictionary<string, BinaryWriter>();
        foreach (var l in new[] { "sea", "back", "fore" }) w[l] = new BinaryWriter(File.Create(Path.Combine(outDir, l + ".bin")));
        for (int x = 0; x < 8; x++) for (int y = 0; y < 9; y++) { JenkIndex.Ensure($"supertile_back_{x}_{y}"); JenkIndex.Ensure($"supertile_sea_{x}_{y}"); for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) JenkIndex.Ensure($"supertile_fore_{x}_{y}_tile_{a}_{b}"); }
        foreach (var f in Directory.GetFiles(dir, "minimap_*.ydd").OrderBy(q => q))
        {
            var p = Path.GetFileNameWithoutExtension(f).Split('_'); byte tx = byte.Parse(p[1]), ty = byte.Parse(p[2]);
            var dd = Load(f).DrawableDict;
            for (int k = 0; k < dd.Hashes.Length; k++)
            {
                var nm = JenkIndex.GetString(dd.Hashes[k]).Split('_'); if (nm[2] != p[1] || nm[3] != p[2]) continue;   // a neighbour's copy: the game never asks this file for it
                var o = w[nm[1]]; byte sa = nm.Length > 6 ? byte.Parse(nm[5]) : (byte)0, sb = nm.Length > 6 ? byte.Parse(nm[6]) : (byte)0;
                foreach (var m in dd.Drawables.data_items[k].AllModels) foreach (var g in m.Geometries)
                {
                    var ix = g.IndexBuffer.Indices; var vb = g.VertexData.VertexBytes; int st = g.VertexStride;
                    for (int i = 0; i + 2 < ix.Length; i += 3) { for (int c = 0; c < 3; c++) o.Write(vb, ix[i + c] * st, 16); o.Write(tx); o.Write(ty); o.Write(sa); o.Write(sb); }
                }
            }
        }
        foreach (var b in w.Values) b.Close();
        return 0;
    }
}
static partial class MapVec
{
    public static int Xml(string f, string o) { File.WriteAllText(o, YddXml.GetXml(Load(f), Path.GetTempPath())); return 0; }
}
static partial class MapVec
{
    // mapbuild <tiles.bin> <template .ydd> <outDir>: minimap_X_Y.ydd files from tools_mapvec_out.py's triangles
    public static int BuildTiles(string bin, string template, string outDir)
    {
        Directory.CreateDirectory(outDir); long tot = 0; int files = 0;
        string xml = YddXml.GetXml(Load(template), Path.GetTempPath()), item = xml.Substring(xml.IndexOf(" <Item>"), xml.IndexOf("\n </Item>") - xml.IndexOf(" <Item>")) + "\n </Item>\n";
        var ic = System.Globalization.CultureInfo.InvariantCulture;
        using var r = new BinaryReader(File.OpenRead(bin));
        while (r.BaseStream.Position < r.BaseStream.Length)
        {
            int x = r.ReadByte(), y = r.ReadByte(), n = r.ReadByte(); r.ReadByte(); var items = new SortedList<uint, string>();
            for (int k = 0; k < n; k++)
            {
                string nm = System.Text.Encoding.ASCII.GetString(r.ReadBytes(r.ReadByte())); JenkIndex.Ensure(nm); int nv = r.ReadInt32(), ni = r.ReadInt32();
                var vs = new System.Text.StringBuilder(); float[] lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f };
                for (int i = 0; i < nv; i++)
                {
                    for (int c = 0; c < 3; c++) { float f = r.ReadSingle(); lo[c] = Math.Min(lo[c], f); hi[c] = Math.Max(hi[c], f); vs.Append(f.ToString("R", ic)).Append(' '); }
                    vs.Append(r.ReadByte()).Append(' ').Append(r.ReadByte()).Append(' ').Append(r.ReadByte()).Append(' ').Append(r.ReadByte()).Append('\n');
                }
                var ix = new System.Text.StringBuilder(); for (int i = 0; i < ni; i++) ix.Append(r.ReadUInt16()).Append(' ');
                string V(float[] a) => string.Format(ic, "x=\"{0}\" y=\"{1}\" z=\"{2}\"", a[0], a[1], a[2]);
                float[] ce = { (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2 }; double rad = Math.Sqrt(Math.Pow(hi[0] - lo[0], 2) + Math.Pow(hi[1] - lo[1], 2) + Math.Pow(hi[2] - lo[2], 2)) / 2;
                string R(string s, string pat, string to) => System.Text.RegularExpressions.Regex.Replace(s, pat, _ => to, System.Text.RegularExpressions.RegexOptions.Singleline);
                string it = R(item, "^ <Item>\\s*<Name>[^<]*</Name>", " <Item>\n  <Name>" + nm + "</Name>");
                it = R(it, "<BoundingSphereCenter [^>]*/>", "<BoundingSphereCenter " + V(ce) + " />"); it = R(it, "<BoundingSphereRadius [^>]*/>", string.Format(ic, "<BoundingSphereRadius value=\"{0}\" />", rad));
                it = R(it, "<BoundingBoxMin [^>]*w=[^>]*/>", "<BoundingBoxMin " + V(lo) + string.Format(ic, " w=\"{0}\" />", lo[0])); it = R(it, "<BoundingBoxMax [^>]*w=[^>]*/>", "<BoundingBoxMax " + V(hi) + string.Format(ic, " w=\"{0}\" />", hi[0]));
                it = R(it, "<BoundingBoxMin (?![^>]*w=)[^>]*/>", "<BoundingBoxMin " + V(lo) + " />"); it = R(it, "<BoundingBoxMax (?![^>]*w=)[^>]*/>", "<BoundingBoxMax " + V(hi) + " />");
                int a0 = it.IndexOf("<Data>") + 6, a1 = it.IndexOf("</Data>"); it = it[..a0] + "\n" + vs + it[a1..]; a0 = it.LastIndexOf("<Data>") + 6; a1 = it.LastIndexOf("</Data>"); it = it[..a0] + ix + it[a1..];
                items[JenkHash.GenHash(nm)] = it;
            }
            var doc = new System.Xml.XmlDocument(); doc.LoadXml("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<DrawableDictionary>\n" + string.Concat(items.Values) + "</DrawableDictionary>");
            var by = XmlYdd.GetYdd(doc, "").Save(); File.WriteAllBytes(Path.Combine(outDir, $"minimap_{x}_{y}.ydd"), by); tot += by.Length; files++;
        }
        Console.WriteLine($"{files} tiles, {tot / 1024} KB"); return 0;
    }
}
