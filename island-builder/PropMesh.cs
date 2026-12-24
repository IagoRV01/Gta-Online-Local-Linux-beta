// propmesh <names.txt> <out.bin> : the meshes of the game's own props (positions and triangles only), for finding where one sits on them (Seats.cs)
// out.bin: per model: name (byte length + ascii), int triangles, 9 float32 each. Runs on the BC-250, against the game's files.
using System.Numerics;
using CodeWalker.GameFiles;
static class PropMesh
{
    public static void Run(string gta, string names, string outFile)
    {
        var want = File.ReadAllLines(names).Select(l => l.Trim().ToLowerInvariant()).Where(l => l.Length > 0).ToHashSet(); var found = new Dictionary<string, (RpfFileEntry e, bool frag)>();
        foreach (var rel in AptClash.GameRpfs(gta))
        {
            RpfFile rpf; try { rpf = new RpfFile(Path.Combine(gta, rel), rel); rpf.ScanStructure(null, null); } catch { continue; }
            foreach (var e in Explore.AllEntriesDeep(rpf)) if (e is RpfFileEntry fe && (fe.NameLower.EndsWith(".ydr") || fe.NameLower.EndsWith(".yft"))) { string n = Path.GetFileNameWithoutExtension(fe.NameLower); if (want.Contains(n)) found[n] = (fe, fe.NameLower.EndsWith(".yft")); }
        }
        using var w = new BinaryWriter(File.Create(outFile));
        foreach (var (n, (fe, frag)) in found.OrderBy(k => k.Key))
        {
            DrawableBase d; try { d = frag ? RpfFile.GetFile<YftFile>(fe)?.Fragment?.Drawable : RpfFile.GetFile<YdrFile>(fe)?.Drawable; } catch (Exception ex) { Console.WriteLine(n + ": " + ex.Message); continue; }
            if (d?.DrawableModels?.High == null) continue; var t = new List<float>();
            foreach (var m in d.DrawableModels.High) foreach (var g in m.Geometries)
            {
                var vd = g.VertexData; var ix = g.IndexBuffer?.Indices; if (vd?.VertexBytes == null || ix == null) continue;
                foreach (var i in ix.Take(ix.Length / 3 * 3)) for (int k = 0; k < 3; k++) t.Add(BitConverter.ToSingle(vd.VertexBytes, i * vd.VertexStride + 4 * k));
            }
            w.Write(n); w.Write(t.Count / 9); foreach (var f in t) w.Write(f); Console.WriteLine($"{n}{(frag ? " (frag)" : "")}: {t.Count / 9}");
        }
        Console.WriteLine("missing: " + string.Join(" ", want.Where(x => !found.ContainsKey(x))));
    }
}
