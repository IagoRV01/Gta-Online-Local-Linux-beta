// The game's newest furniture (m25_2_int_01_*, from the 2025 mansions) is only registered while Rockstar's own mansion is loaded: placed anywhere else
// nothing appears. So the ones we use go into our pack as copies named isnrk_..., with their own archetypes (rockstar/m25: raw files, fetched on the
// BC-250 with "rawnames"; rockstar/m25_props.ytyp.xml: their archetypes). m25_2_prop_m52_* are ordinary props and need nothing.
// Also here: the last touch on rooms before they are written (finer plaster, ceilings that do not go blue).
using System.Text.RegularExpressions;

static partial class Build
{
    static void Props25(string here, List<(string name, byte[] data)> files)
    {
        const string P = "m25_2_int_01_", N = "isnrk_"; string dir = Path.Combine(here, "rockstar", "m25"); var done = new HashSet<string>(); var txds = new HashSet<string>();
        var defs = Regex.Matches(File.ReadAllText(Path.Combine(here, "rockstar", "m25_props.ytyp.xml")), "  <Item type=\"(CBaseArchetypeDef|CTimeArchetypeDef)\">.*?\n  </Item>", RegexOptions.Singleline)
            .ToDictionary(m => Regex.Match(m.Value, "<name>(.*?)</name>").Groups[1].Value.ToLowerInvariant(), m => m.Value);
        string Use(string a)
        {
            if (!a.StartsWith(P)) return a; if (!done.Add(a)) return N + a; if (!defs.TryGetValue(a, out var d)) throw new Exception("rockstar/m25_props.ytyp.xml has no " + a);
            string txd = Regex.Match(d, "<textureDictionary>(.*?)</textureDictionary>").Groups[1].Value; d = Regex.Replace(d, "<(name|assetName|textureDictionary)>(.+?)<", m => $"<{m.Groups[1].Value}>{N}{m.Groups[2].Value}<");
            d = Regex.Replace(d, "<physicsDictionary>.*?</physicsDictionary>", "<physicsDictionary />"); d = Regex.Replace(d, "<extensions>.*?\n   </extensions>", "<extensions />", RegexOptions.Singleline); PermanentArchetypeXml.Add(d);
            files.Add((N + a + ".ydr", File.ReadAllBytes(Path.Combine(dir, a + ".ydr")))); if (txds.Add(txd)) files.Add((N + txd + ".ytd", File.ReadAllBytes(Path.Combine(dir, txd + ".ytd")))); return N + a;
        }
        for (int i = 0; i < Ents.Count; i++) { var e = Ents[i]; e.arch = Use(e.arch); Ents[i] = e; }
        foreach (var m in Mlos) if (m.Ents.Any(e => e.Arch.StartsWith(P))) throw new Exception("Props25: not made for MLOs yet: " + m.Name);
        Console.WriteLine($"2025 furniture: {done.Count} models, {txds.Count} texture dictionaries copied");
    }
    // Rooms are seen from two metres: the facades' plaster relief looks like rough render there, and out in the world (the mansion is no MLO) a white ceiling only
    // gets the sky's blue from below. So: a quarter of the relief, and ceilings with a faint light of their own.
    static void RoomFinish()
    {
        int n = 0, c = 0;
        foreach (var md in Models)
        {
            bool villa = md.Name.Contains("villa_int"); if (!villa && !Mlos.Any(m => md.Name.StartsWith(m.Name))) continue; var up = new List<(Part from, List<int> idx)>();
            foreach (var p in md.Parts.Where(p => p.Tpl == "kmat" && p.Tex.TryGetValue("BumpSampler", out var b) && b == "kit_plaster_n").ToList())
            {
                p.Tpl = "kmati"; n++; if (!villa || !Regex.IsMatch(p.Tex["DiffuseSampler"], "white|cream|grey")) continue; var keep = new List<int>(); var lift = new List<int>();
                for (int i = 0; i < p.Idx.Count; i += 3) (p.Verts[p.Idx[i]].NZ < -.9 ? lift : keep).AddRange(p.Idx.GetRange(i, 3)); if (lift.Count == 0) continue; p.Idx = keep;
                var q = md.Get("kem", new() { ["DiffuseSampler"] = p.Tex["DiffuseSampler"] }); var map = new Dictionary<int, int>(); foreach (int i in lift) { if (!map.TryGetValue(i, out int k)) { var v = p.Verts[i].Glow(); v.C0 = new[] { 255, 255, 70, 255 }; map[i] = k = q.Verts.Count; q.Verts.Add(v); } q.Idx.Add(k); } c += lift.Count / 3;
            }
            md.Parts.RemoveAll(p => p.Idx.Count == 0);
        }
        Console.WriteLine($"rooms: finer plaster in {n} parts, {c} ceiling triangles lifted");
    }
}
