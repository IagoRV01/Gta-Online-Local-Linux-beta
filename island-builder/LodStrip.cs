// The far lights ("LOD lights") of the construction sites our buildings replace. The game keeps a copy of every lamp of the map
// in distlodlights_*.ymap (position and colour) and lodlights_*.ymap (the rest, same order), drawn from 100 m to kilometres
// away whatever happened to the model: with the cranes and scaffolds sunk, their red and white lamps went on hanging in the sky.
//  lodlights <game folder> <rpf>|all [apply]: lists them; with apply they go dark and 1000 m down in place (order and count stay).
using CodeWalker.GameFiles;
using SharpDX;

static class LodStrip
{
    static (double u, double v) UV(double x, double y, double ox, double oy, double h)
    {
        double r = h * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r), dx = x - ox, dy = y - oy;
        return (dx * c + dy * s, -dx * s + dy * c);
    }
    // which site a lamp belongs to; z is over sea level (both blocks' ground lies at 30 to 45 m)
    internal static string Site(float x, float y, float z)
    {
        if (z < -500) return null;
        var (u, v) = UV(x, y, Build.HG_X, Build.HG_Y, Build.HG_H);
        if (Math.Abs(u) <= 62.7 && Math.Abs(v) <= 75.4) return "hawick";                 // inside the block: all of it is ours
        if (Math.Abs(u) <= 90 && Math.Abs(v) <= 105 && z > 62) return "hawick crane";    // the cranes' arms reach over the streets
        (u, v) = UV(x, y, Build.MHC_X, Build.MHC_Y, Build.MHC_H);
        if (u < -20 && u >= -28.5 && z < 36) return null;                                 // the metro station's strip stays (Strip.cs Keep)
        if (u >= -28.5 && u <= 85 && v >= -48 && v <= 48) return "mhc";
        if (u >= Build.ANX_U0 - 1 && u <= Build.ANX_U1 + 1 && v >= Build.ANX_V0 - 1 && v <= Build.ANX_V1 + 1) return "mhc annex";
        if (u >= -45 && u <= 105 && v >= -180 && v <= 70 && z > 55) return "mhc crane";
        return null;
    }

    public static int Run(string gtaDir, string which, bool apply)
    {
        var files = which != "all" ? new[] { which } : Directory.GetFiles(gtaDir, "*.rpf", SearchOption.AllDirectories)
            .Select(f => Path.GetRelativePath(gtaDir, f)).Where(f => !f.Contains(".bak")).OrderBy(f => f).ToArray();
        foreach (var rel in files)
        {
            RpfFile rpf; try { rpf = Explore.OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception e) { Console.WriteLine($"{rel}: {e.Message}"); continue; }
            var edits = new List<(string dir, string name, byte[] data)>();
            foreach (var fe in Explore.AllEntriesDeep(rpf).OfType<RpfFileEntry>())
            {
                if (!fe.NameLower.EndsWith(".ymap") || !fe.NameLower.Contains("lodlight")) continue;
                YmapFile y; try { y = RpfFile.GetFile<YmapFile>(fe); } catch { continue; }
                var d = y?.DistantLODLights; if (d?.positions == null) continue;
                int n = 0;
                for (int i = 0; i < d.positions.Length; i++)
                {
                    var p = d.positions[i]; var site = Site(p.x, p.y, p.z); if (site == null) continue;
                    if (n++ == 0) Console.WriteLine($"{fe.Path}: {d.positions.Length} lights");
                    uint c = d.colours[i];
                    Console.WriteLine(FormattableString.Invariant($"   {site,-13} {p.x:0.0} {p.y:0.0} {p.z:0.0}  I{c >> 24} RGB {(c >> 16) & 255},{(c >> 8) & 255},{c & 255}"));
                    if (!apply) continue;
                    d.positions[i] = new MetaVECTOR3 { x = p.x, y = p.y, z = p.z - 1000 }; d.colours[i] = 0;
                }
                if (!apply || n == 0) continue;
                string inner = fe.Path.Substring(fe.Path.IndexOf(".rpf", StringComparison.OrdinalIgnoreCase) + 5).Replace((char)92, '/');
                edits.Add((inner.Substring(0, inner.LastIndexOf('/')), fe.NameLower, y.Save()));
            }
            foreach (var (dir, name, data) in edits)
            {
                string tmp = Path.Combine(Path.GetTempPath(), name); File.WriteAllBytes(tmp, data);
                Explore.PutFile(Path.Combine(gtaDir, rel), dir, name, tmp); File.Delete(tmp);
            }
            if (edits.Count > 0) Console.WriteLine($"{rel}: {edits.Count} maps written back");
        }
        return 0;
    }
}
