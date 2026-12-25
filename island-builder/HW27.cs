// The Hawick block's own ground, without the construction site (Hawick Gardens, Hawick.cs): GTA's hw1_27_ground and
// hw1_27_ground_noshadow carry, besides the sidewalks and kerbs round the block, the site itself (dirt, slabs, rubble) and
// its hoarding (the grey site walls along the sidewalks). They are sunk (SiteClean.cs) and come back here as copies under our names with only what is
// not the site's: the grass slope down to the freeway and the painted wall in the south-west, minus what lies under the park. The originals' XML and embedded textures are
// in rockstar/hw27 (exported with `xml x64j.rpf`); their other textures come from the game's own hw1_27_grnd dictionary.
using System.Globalization;
using System.Xml;
using CodeWalker.GameFiles;

static partial class Build
{
    static readonly (string name, double x, double y, double z, string txd, float lod)[] HW27 = { ("hw1_27_ground", 71.498, -391.051, 31.702, "hw1_27_grnd", 3000), ("hw1_27_ground_noshadow", 48.539, -394.658, 37.671, "hw1_27_grnd", 3000),
        ("hw1_27_det_a_06", -33.295, -454.127, 36.119, "hw1_27_detail", 300) };   // (the last: dirt along the foot of the hoarding, and of the painted wall, which still stands)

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
            int kept = 0, site = 0, hoarding = 0; string[] keep = { "OG_CS4LAY_top_moss_D4", "dh_ch02_brickwall_06_painted", "IM_Ground_Dirt002" }; bool nosh = g.name.EndsWith("noshadow");
            var shaders = doc.SelectNodes("//ShaderGroup/Shaders/Item").Cast<XmlNode>().Select(n => n.SelectNodes("Parameters/Item[@type='Texture']/Name").Cast<XmlNode>().FirstOrDefault()?.InnerText ?? "").ToList();
            foreach (XmlNode geo in doc.SelectNodes("//Geometries/Item").Cast<XmlNode>().ToList())
            {
                // by material: only the grass slope down to the freeway and the painted wall are not the building site's (until 2026-12-25 by height: bits of
                // the hoarding, its lamps and the old pit's parapet stayed)
                string mat = shaders[int.Parse(geo.SelectSingleNode("ShaderIndex").Attributes["value"].Value)];
                bool det = g.name.StartsWith("hw1_27_det");
                if (!det && (!keep.Any(k => mat.Equals(k, StringComparison.OrdinalIgnoreCase)) || nosh == mat.StartsWith("dh_") || (!nosh && !mat.StartsWith("dh_")))) { hoarding += int.Parse(geo.SelectSingleNode("IndexBuffer/IndexCount")?.Attributes["value"]?.Value ?? "0") / 3; geo.ParentNode.RemoveChild(geo); continue; }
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
                    if (uv.All(q => HgInside(q.u, q.v, 0.02)) || det && (uv.Any(q => q.v > -80.2) || zs.All(z => z > 41.6) && uv.All(q => q.v > -80.5))) { site++; continue; }   // under the park; a bit of rail left alone in the air at the corner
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
            var (box, sphere) = KeptBox(doc);
            PermanentArchetypeXml.Add(string.Join(Environment.NewLine, new[] {
                "  <Item type=\"CBaseArchetypeDef\">", $"   <lodDist value=\"{F(g.lod)}\" />", "   <flags value=\"0\" />", "   <specialAttribute value=\"0\" />",
                box, sphere, "   <hdTextureDist value=\"150\" />",
                $"   <name>{arch}</name>", $"   <textureDictionary>{g.txd}</textureDictionary>", "   <clipDictionary />", "   <drawableDictionary />",
                "   <physicsDictionary />", "   <assetType>ASSET_TYPE_DRAWABLE</assetType>", $"   <assetName>{arch}</assetName>", "   <extensions />", "  </Item>" }));
            Ents.Add((arch, g.x, g.y, g.z, 0, g.lod));
        }
    }
}
