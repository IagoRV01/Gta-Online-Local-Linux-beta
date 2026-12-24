// Rockstar's interiors placed in our buildings. Placing Rockstar's own MLO archetype again (as GTA Online does in its four
// office buildings) does not work from our pack: with our IPL depending on Rockstar's ytyp no interior is created, and
// without it the interior never gets "ready" (its collision is bound to Rockstar's placements when the MP map is applied,
// after our pack is registered). So, like our own MLOs, each one is a copy of Rockstar's CMloArchetypeDef (same rooms,
// portals, entities, entity sets, timecycles) under our name, in its own interior ytyp, with a copy of Rockstar's interior
// collision (local coordinates, one RoomID per room) named after our archetype. Rockstar's ytyps can't be dependencies
// either, so the archetypes the interior uses from them (shell, walls, furniture) are copied into our ytyp under a
// prefixed name, still pointing at Rockstar's models and textures.
// The source files come from the game (IslandBuilder "xml" for the ytyps, "rawcopy" for the ybn) into rockstar/.
using System.Text;
using CodeWalker.GameFiles;
using System.Text.RegularExpressions;

static partial class Build
{
    class MloClone { public string Name, RkArch, RkYtypFile, RkBounds, Prefix; public string[] Deps, Extra; public bool LocalArch; public List<string> CloneDeps = new(); }
    static Dictionary<string, string> ArchOwner = new();
    static Dictionary<string, List<(string name, byte[] data)>> CloneFiles = new();   // LocalArch clone -> the files of its own rpf   // copied archetype -> the clone ytyp that defines it (LocalArch clones)
    static List<MloClone> Clones = new();
    static HashSet<string> ClonedFiles = new();
    static SortedSet<string> NeededAssets = new();
    static List<string> PermanentArchetypeXml = new();
    static HashSet<string> CopiedArchetypes = new();
    // ISLA_RKTEST=1: two test archetypes to tell a model problem from a texture problem (mdl isntest_a isntest_b)
    static string TestArch(string name, string asset, string txd, int flags = 32) => string.Join(Environment.NewLine, new[] {
        "  <Item type=\"CBaseArchetypeDef\">", "   <lodDist value=\"300\" />", $"   <flags value=\"{flags}\" />", "   <specialAttribute value=\"0\" />",
        "   <bbMin x=\"-2\" y=\"-2\" z=\"-2\" />", "   <bbMax x=\"2\" y=\"2\" z=\"2\" />", "   <bsCentre x=\"0\" y=\"0\" z=\"0\" />", "   <bsRadius value=\"3\" />",
        "   <hdTextureDist value=\"100\" />", $"   <name>{name}</name>", $"   <textureDictionary>{txd}</textureDictionary>", "   <clipDictionary />",
        "   <drawableDictionary />", "   <physicsDictionary />", "   <assetType>ASSET_TYPE_DRAWABLE</assetType>", $"   <assetName>{asset}</assetName>",
        "   <extensions />", "  </Item>" });
    static HashSet<string> MissingAssets => _missing ??= LoadMissing();
    static HashSet<string> _missing;
    static HashSet<string> LoadMissing() { var f = Path.Combine("rockstar", "missing.txt"); return File.Exists(f) ? new HashSet<string>(File.ReadAllLines(f).Select(l => l.Trim())) : new(); }

    // base game ytyps the interiors also use (loaded with the map; listed like Rockstar's manifest does)
    static readonly string[] OFFICE_DEPS = { "int_club", "int_corporate", "int_lev_des", "int_medical", "int_residential", "int_retail",
        "int_services", "lev_des", "v_bar", "v_bathroom", "v_electrical", "v_kitchen", "v_minigame", "v_office", "v_potted", "v_storage" };
    static readonly string[] OFFICE_EXTRA = { "ex_int_mp_doors_ex", "ex_int_mp_h_accessories_ex", "ex_int_mp_h_seating_ex", "ex_int_mp_h_tables_ex",
        "ex_prop_exec_chairs", "ex_prop_tv_settop_remote", "ex_int_mp_h_lighting_ex" };

    // clone of an office style: islaneon_off_<style>, from ex_int_office_<style>_dlc
    static string OfficeClone(string style)
    {
        string rkYtyp = style.EndsWith("a") ? $"ex_int_office_{style.Substring(0, 2)}_dlc" : $"ex_int_office_{style}_dlc";
        var c = new MloClone { Name = "islaneon_off_" + style, RkArch = $"ex_int_office_{style}_dlc", RkYtypFile = rkYtyp, RkBounds = $"ex_int_office_{style}_dlc",
            Deps = OFFICE_DEPS, Extra = OFFICE_EXTRA, Prefix = "isn" + style + "_" };
        if (!Clones.Any(k => k.Name == c.Name)) Clones.Add(c);
        return c.Name;
    }
    // clone of the office garage: islaneon_impgar, from imp_impexp_int_01
    static string GarageClone()
    {
        var c = new MloClone { Name = "islaneon_impgar", RkArch = "imp_impexp_int_01", RkYtypFile = "imp_impexp_interior_01", RkBounds = "imp_impexp_int_01",
            Deps = new[] { "v_potted", "v_utility" }, Extra = new[] { "imp_exp_interior_props" }, Prefix = "isngar_" };
        if (!Clones.Any(k => k.Name == c.Name)) Clones.Add(c);
        return c.Name;
    }

    // any Rockstar interior under our name: name <- rkArch (defined in rkYtyp, collision rkBounds), with the base game
    // ytyps it needs loaded (deps) and the DLC ytyps whose archetypes it uses (extra, copied as isnrk_)
    static string RkClone(string name, string rkArch, string rkYtyp, string rkBounds, string[] deps, string[] extra)
    {
        // LocalArch: the furniture archetypes live in the clone's own ytyp, loaded with the interior (Rockstar's packaging),
        // not in our permanent ytyp: the permanent archetype pool can't grow (several clones there stopped the game loading)
        var c = new MloClone { Name = name, RkArch = rkArch, RkYtypFile = rkYtyp, RkBounds = rkBounds, Deps = deps, Extra = extra, Prefix = name + "_", LocalArch = true };
        if (!Clones.Any(k => k.Name == c.Name)) Clones.Add(c);
        return c.Name;
    }

    // ISLA_RKDIRECT=1: Rockstar's archetype placed directly (does not work, kept for testing); default: our clones
    static bool UseClones => Environment.GetEnvironmentVariable("ISLA_RKDIRECT") != "1";
    static (string arch, string ytyp) OfficeArch(string st) => UseClones ? (OfficeClone(st), OfficeClone(st))
        : ($"ex_int_office_{st}_dlc", st.EndsWith("a") ? $"ex_int_office_{st.Substring(0, 2)}_dlc" : $"ex_int_office_{st}_dlc");
    static (string arch, string ytyp) GarageArch() => UseClones ? (GarageClone(), GarageClone()) : ("imp_impexp_int_01", "imp_impexp_interior_01");

    // the clones' ytyps and collisions, ready to pack
    static void WriteClones(string srcDir, List<(string name, byte[] data)> files, bool keepXml, string xmlDir)
    {
        string dir = Path.Combine(srcDir, "rockstar");
        const string MLO_ITEM = "  <Item type=\"CMloArchetypeDef\">";
        foreach (var c in Clones)
        {
            // LocalArch clones go in their own interior rpf (Pack), like Rockstar's levels/gta5/interiors/int_*.rpf
            var tgt = files;
            if (c.LocalArch) CloneFiles[c.Name] = tgt = new();
            string x = File.ReadAllText(Path.Combine(dir, c.RkYtypFile + ".ytyp.xml"));
            int a = x.IndexOf(MLO_ITEM);
            while (a >= 0 && !x.Substring(a, Math.Min(800, x.Length - a)).Contains($"<name>{c.RkArch}</name>")) a = x.IndexOf(MLO_ITEM, a + 10);
            if (a < 0) throw new Exception($"{c.RkArch} not in {c.RkYtypFile}.ytyp.xml");
            int b = x.IndexOf("\n  </Item>", a) + "\n  </Item>".Length;
            string item = x.Substring(a, b - a)
                .Replace($"<name>{c.RkArch}</name>", $"<name>{c.Name}</name>")
                .Replace($"<assetName>{c.RkArch}</assetName>", $"<assetName>{c.Name}</assetName>");
            // the archetypes it uses from Rockstar's ytyps, copied under a prefixed name
            var pool = new Dictionary<string, string>();
            foreach (var yf in new[] { c.RkYtypFile }.Concat(c.Extra))
            {
                string yx = File.ReadAllText(Path.Combine(dir, yf + ".ytyp.xml"));
                foreach (Match m in Regex.Matches(yx, "  <Item type=\"(CBaseArchetypeDef|CTimeArchetypeDef)\">.*?\n  </Item>", RegexOptions.Singleline))
                {
                    string nm = Regex.Match(m.Value, "<name>(.*?)</name>").Groups[1].Value;
                    if (nm.Length > 0 && !pool.ContainsKey(nm)) pool[nm] = m.Value;
                }
            }
            var used = Regex.Matches(item, "<archetypeName>(.*?)</archetypeName>").Select(m => m.Groups[1].Value).Distinct().Where(pool.ContainsKey).ToList();
            var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CMapTypes>\n <extensions />\n <archetypes>\n");
            var local = new StringBuilder();
            // a DLC interior's models only stream for archetypes of their own pack: the models, texture and physics dictionaries
            // are shipped too (raw copies from rockstar/assets, fetched with "rawnames"), all under the clone's prefix
            string assets = Path.Combine(dir, "assets");
            string Asset(string tag, string val, string ext)
            {
                if (string.IsNullOrEmpty(val)) return "";
                const string AP = "isnrk_";   // one copy of each Rockstar file, shared by every clone
                string f = (val + ext).ToLowerInvariant(), src = Path.Combine(assets, f);
                if (!ClonedFiles.Contains(AP + f))
                {
                    if (File.Exists(src)) { tgt.Add((AP + f, File.ReadAllBytes(src))); ClonedFiles.Add(AP + f); }
                    else if (MissingAssets.Contains(f)) return ext == ".ybd" ? "" : val;   // not in the game files: Rockstar's own reference, as it was
                    else { NeededAssets.Add(f); if (ext == ".ybd") return ""; }   // no props' collision rather than a missing dictionary
                }
                return AP + val;
            }
            // the game finds a model by its archetype's NAME (an archetype named differently from its model never loads), so each
            // copied archetype is named exactly like its model file: isnrk_<name>, one shared copy for every clone
            const string AN = "isnrk_";
            foreach (var nm in used)
            {
                item = item.Replace($"<archetypeName>{nm}</archetypeName>", $"<archetypeName>{AN}{nm}</archetypeName>");
                if (c.LocalArch && ArchOwner.TryGetValue(nm, out var owner)) { if (owner != c.Name && !c.CloneDeps.Contains(owner)) c.CloneDeps.Add(owner); continue; }
                if (!CopiedArchetypes.Add(nm)) continue;
                if (c.LocalArch) ArchOwner[nm] = c.Name;
                string def = pool[nm].Replace($"<name>{nm}</name>", $"<name>{AN}{nm}</name>");
                string type = Regex.Match(def, "<assetType>(.*?)</assetType>").Groups[1].Value;
                string asset = Regex.Match(def, "<assetName>(.*?)</assetName>").Groups[1].Value;
                if (type == "ASSET_TYPE_DRAWABLE")
                {
                    string src = Path.Combine(assets, (asset + ".ydr").ToLowerInvariant());
                    if (File.Exists(src)) { if (ClonedFiles.Add(AN + nm + ".ydr")) tgt.Add(((AN + nm + ".ydr").ToLowerInvariant(), File.ReadAllBytes(src))); }
                    else NeededAssets.Add((asset + ".ydr").ToLowerInvariant());
                }
                def = Regex.Replace(def, "<assetName>(.*?)</assetName>", m => $"<assetName>{AN}{nm}</assetName>");
                // no extensions (spawn points, doors, effects): in a permanent ytyp they crashed the game while loading
                if (Environment.GetEnvironmentVariable("ISLA_RKEXT") != "1")
                    def = Regex.Replace(def, "<extensions>.*?\n   </extensions>", "<extensions />", RegexOptions.Singleline);
                def = Regex.Replace(def, "<textureDictionary>(.+?)</textureDictionary>", m => $"<textureDictionary>{Asset("t", m.Groups[1].Value, ".ytd")}</textureDictionary>");
                def = Regex.Replace(def, "<drawableDictionary>(.+?)</drawableDictionary>", m => $"<drawableDictionary>{Asset("d", m.Groups[1].Value, ".ydd")}</drawableDictionary>");
                def = Regex.Replace(def, "<physicsDictionary>(.+?)</physicsDictionary>", m => { string v = Asset("p", m.Groups[1].Value, ".ybd"); return v == "" ? "<physicsDictionary />" : $"<physicsDictionary>{v}</physicsDictionary>"; });
                if (c.LocalArch) local.Append(def).Append("\n");
                else PermanentArchetypeXml.Add(def);   // in islaneon_types (permanent), like all our models
            }
            sb.Append(local).Append(item).Append("\n </archetypes>\n").Append($" <name>{c.Name}</name>\n <dependencies />\n <compositeEntityTypes itemType=\"CCompositeEntityType\" />\n</CMapTypes>\n");
            string ytyp = sb.ToString();
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, c.Name + ".ytyp.xml"), ytyp);
            tgt.Add((c.Name + ".ytyp", Convert(ytyp, MetaFormat.RSC, c.Name)));
            tgt.Add((c.Name + ".ybn", File.ReadAllBytes(Path.Combine(dir, c.RkBounds + ".ybn"))));
            Console.WriteLine($"interior clone {c.Name} <- {c.RkArch} ({item.Length / 1024} KB of MLO definition, {used.Count} archetypes copied)");
        }
        if (Environment.GetEnvironmentVariable("ISLA_RKTEST") == "1")
        {
            PermanentArchetypeXml.Add(TestArch("isntest_a", "isnrk_ex_office2b_desk", "islaneon_txd"));
            PermanentArchetypeXml.Add(TestArch("isntest_b", "islaneon_mhc_annex", "isnrk_ex_dlc_office_02b_txd"));
            PermanentArchetypeXml.Add(TestArch("isntest_c", "isnrk_ex_office2b_desk", ""));
            PermanentArchetypeXml.Add(TestArch("isntest_d", "islaneon_mhc_annex", "isnrk_ex_dlc_office_02b_txd", 0));
            PermanentArchetypeXml.Add(TestArch("isntest_e", "isnrk_ex_office2b_desk", "islaneon_txd", 0));
            PermanentArchetypeXml.Add(TestArch("isntest_f", "islaneon_mhc_annex", "islaneon_txd", 32));
        }
        if (NeededAssets.Count > 0)
        {
            File.WriteAllLines(Path.Combine(dir, "needed.txt"), NeededAssets);
            Console.WriteLine($"interior clones: {NeededAssets.Count} Rockstar files missing in rockstar/assets (list in rockstar/needed.txt, fetch them with rawnames)");
        }
    }
}
