// The Hawick block's own ground, without the construction site (Hawick Gardens, Hawick.cs): GTA's hw1_27_ground and
// hw1_27_ground_noshadow carry, besides the sidewalks and kerbs round the block, the site itself (dirt, slabs, rubble) and
// its hoarding (the grey site walls along the sidewalks). They are sunk (HawickStrip.cs) and come back here as copies under
// our names without those: a triangle goes when it lies wholly inside the block (the new ground is there; but not over the
// freeway ramp in the block's south-east corner, Hawick.cs HG_RAMP), or when it
// stands near the block's edge and rises above the new ground (the hoarding). The originals' XML and embedded textures are
// in rockstar/hw27 (exported with `xml x64j.rpf`); their other textures come from the game's own hw1_27_grnd dictionary.
using System.Globalization;
using System.Xml;
using CodeWalker.GameFiles;

static partial class Build
{
    static readonly (string name, double x, double y, double z)[] HW27 = { ("hw1_27_ground", 71.5, -391.05, 31.7), ("hw1_27_ground_noshadow", 48.54, -394.66, 37.67) };

    static void WriteHW27(string srcDir, List<(string name, byte[] data)> files)
    {
        string dir = Path.Combine(srcDir, "rockstar", "hw27");
        if (!Directory.Exists(dir) || HgGround == null) { Console.WriteLine("hw27: skipped"); return; }
        double r = HG_H * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r);
        foreach (var g in HW27)
        {
            string path = Path.Combine(dir, g.name + ".ydr.xml");
            if (!File.Exists(path)) continue;
            var doc = new XmlDocument(); doc.Load(path);
            (double u, double v) UV(double lx, double ly) { double dx = g.x + lx - HG_X, dy = g.y + ly - HG_Y; return (dx * c + dy * s, -dx * s + dy * c); }
            int kept = 0, site = 0, hoarding = 0;
            foreach (XmlNode geo in doc.SelectNodes("//Geometries/Item").Cast<XmlNode>().ToList())
            {
                var vd = geo.SelectSingleNode("VertexBuffer/Data") ?? geo.SelectSingleNode("VertexBuffer/Data1");
                var id = geo.SelectSingleNode("IndexBuffer/Data");
                if (vd == null || id == null) continue;
                var pos = vd.InnerText.Split('\n').Select(l => l.Trim()).Where(l => l.Length > 0)
                    .Select(l => l.Split(new[] { "   " }, StringSplitOptions.None)[0].Trim().Split(' ').Select(t => double.Parse(t, CultureInfo.InvariantCulture)).ToArray()).ToList();
                var idx = id.InnerText.Split(new[] { ' ', '\n', '\r', '\t' }, StringSplitOptions.RemoveEmptyEntries).Select(int.Parse).ToList();
                var outIdx = new List<int>();
                for (int t = 0; t + 2 < idx.Count; t += 3)
                {
                    int[] tri = { idx[t], idx[t + 1], idx[t + 2] };
                    var uv = tri.Select(i => UV(pos[i][0], pos[i][1])).ToArray();
                    var zs = tri.Select(i => g.z + pos[i][2]).ToArray();
                    // (the ramp's side of its retaining wall is not the site: the road's kerbs and trench there stay)
                    // (inside: within the site's own edges, Hawick.cs HgInSite, since 2026-11-15; until then the old rectangle)
                    if (uv.All(q => HgInSite(q.u, q.v, -0.3)) && !uv.All(q => HgOverRamp(q.u, q.v, -0.1))) { site++; continue; }
                    double cu = uv.Average(q => q.u), cv = uv.Average(q => q.v);
                    bool nearEdge = Math.Abs(cu) < HG_U + 4 && Math.Abs(cv) < HG_V + 4;
                    if (nearEdge && zs.Max() > HgZ(Math.Clamp(cu, -HG_U, HG_U), Math.Clamp(cv, -HG_V, HG_V)) + 0.7) { hoarding++; continue; }
                    outIdx.AddRange(tri); kept++;
                }
                if (outIdx.Count == 0) { geo.ParentNode.RemoveChild(geo); continue; }
                id.InnerText = "\n" + string.Join("\n", outIdx.Chunk(24).Select(ch => "       " + string.Join(" ", ch))) + "\n      ";
                var ic = geo.SelectSingleNode("IndexBuffer/IndexCount");
                if (ic?.Attributes?["value"] != null) ic.Attributes["value"].Value = outIdx.Count.ToString();
            }
            Console.WriteLine($"hw27: {g.name}: {kept} triangles kept, {site} of the site and {hoarding} of the hoarding dropped");
            if (kept == 0) continue;
            foreach (XmlNode m in doc.SelectNodes("//DrawableModelsHigh/Item|//DrawableModelsMedium/Item|//DrawableModelsLow/Item|//DrawableModelsVeryLow/Item").Cast<XmlNode>().ToList())
                if (m.SelectNodes("Geometries/Item").Count == 0) m.ParentNode.RemoveChild(m);
            string arch = "islaneon_hw27_" + g.name.Substring("hw1_27_".Length);
            string tex = Path.Combine(dir, g.name + ".ydr_files", g.name);
            var data = XmlMeta.GetData(doc, MetaFormat.Ydr, Directory.Exists(tex) ? tex : dir);
            if (data == null || data.Length == 0) throw new Exception("hw27: conversion failed " + g.name);
            files.Add((arch + ".ydr", data));
            var bmin = doc.SelectSingleNode("Drawable/BoundingBoxMin"); var bmax = doc.SelectSingleNode("Drawable/BoundingBoxMax");
            string A(XmlNode n, string k) => n.Attributes[k].Value;
            PermanentArchetypeXml.Add(string.Join(Environment.NewLine, new[] {
                "  <Item type=\"CBaseArchetypeDef\">", "   <lodDist value=\"750\" />", "   <flags value=\"0\" />", "   <specialAttribute value=\"0\" />",
                $"   <bbMin x=\"{A(bmin, "x")}\" y=\"{A(bmin, "y")}\" z=\"{A(bmin, "z")}\" />", $"   <bbMax x=\"{A(bmax, "x")}\" y=\"{A(bmax, "y")}\" z=\"{A(bmax, "z")}\" />",
                "   <bsCentre x=\"0\" y=\"0\" z=\"0\" />", "   <bsRadius value=\"130\" />", "   <hdTextureDist value=\"150\" />",
                $"   <name>{arch}</name>", "   <textureDictionary>hw1_27_grnd</textureDictionary>", "   <clipDictionary />", "   <drawableDictionary />",
                "   <physicsDictionary />", "   <assetType>ASSET_TYPE_DRAWABLE</assetType>", $"   <assetName>{arch}</assetName>", "   <extensions />", "  </Item>" }));
            Ents.Add((arch, g.x, g.y, g.z, 0, 750));
        }
    }
}
