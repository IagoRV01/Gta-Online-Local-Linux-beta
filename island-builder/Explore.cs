// Exploration commands: list what the game files contain (Cayo Perico archetypes, textures, shaders).
using CodeWalker.GameFiles;
using CodeWalker.Utils;
using System.Text;

static class Explore
{
    public static void LoadKeys(string gtaDir)
    {
        GTA5Keys.LoadFromPath(gtaDir, false, null);
        var strings = Path.Combine(AppContext.BaseDirectory, "strings.txt");
        if (File.Exists(strings)) foreach (var l in File.ReadLines(strings)) JenkIndex.Ensure(l.Trim());
    }

    public static RpfFile OpenRpf(string path, string rel)
    {
        var rpf = new RpfFile(path, rel);
        rpf.ScanStructure(null, e => Console.Error.WriteLine("rpf error: " + e));
        foreach (var e in AllEntriesDeep(rpf)) { JenkIndex.Ensure(e.NameLower); var n = Path.GetFileNameWithoutExtension(e.NameLower); JenkIndex.Ensure(n); }
        return rpf;
    }

    public static IEnumerable<RpfEntry> AllEntriesDeep(RpfFile rpf)
    {
        if (rpf.AllEntries != null) foreach (var e in rpf.AllEntries) yield return e;
        if (rpf.Children != null) foreach (var c in rpf.Children) foreach (var e in AllEntriesDeep(c)) yield return e;
    }

    public static void Dump(string gtaDir, string rpfRel, string outDir, string tag)
    {
        Directory.CreateDirectory(outDir);
        var rpf = OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        var entries = new StringBuilder();
        var arch = new StringBuilder("ytyp\tname\ttxd\tlod\tflags\tasset\tbbmin\tbbmax\n");
        var tex = new StringBuilder("ytd\ttexture\tw\th\tformat\n");
        foreach (var e in AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe) continue;
            var flt = Environment.GetEnvironmentVariable("DUMP_FILTER");
            if (!string.IsNullOrEmpty(flt) && !System.Text.RegularExpressions.Regex.IsMatch(e.Path, flt, System.Text.RegularExpressions.RegexOptions.IgnoreCase)) continue;
            entries.AppendLine(e.Path + "\t" + fe.FileSize);
            try
            {
                if (e.NameLower.EndsWith(".ytyp"))
                {
                    var y = RpfFile.GetFile<YtypFile>(e);
                    if (y?.AllArchetypes != null)
                        foreach (var a in y.AllArchetypes)
                            arch.AppendLine($"{e.NameLower}\t{a.Name}\t{a.TextureDict}\t{a.LodDist:0}\t{a._BaseArchetypeDef.flags}\t{a._BaseArchetypeDef.assetType}\t{V(a.BBMin)}\t{V(a.BBMax)}");
                }
                else if (e.NameLower.EndsWith(".ytd") && tag == "full")
                {
                    var y = RpfFile.GetFile<YtdFile>(e);
                    if (y?.TextureDict?.Textures?.data_items != null)
                        foreach (var t in y.TextureDict.Textures.data_items)
                            tex.AppendLine($"{e.NameLower}\t{t.Name}\t{t.Width}\t{t.Height}\t{t.Format}");
                }
            }
            catch (Exception ex) { Console.Error.WriteLine(e.Path + ": " + ex.Message); }
        }
        var baseName = Path.GetFileName(rpfRel).Replace('.', '_') + "_" + rpfRel.GetHashCode().ToString("x");
        File.WriteAllText(Path.Combine(outDir, tag + "_" + baseName + "_entries.txt"), entries.ToString());
        File.WriteAllText(Path.Combine(outDir, tag + "_" + baseName + "_archetypes.tsv"), arch.ToString());
        if (tag == "full") File.WriteAllText(Path.Combine(outDir, tag + "_" + baseName + "_textures.tsv"), tex.ToString());
        Console.WriteLine($"{rpfRel}: done");
    }

    public static string V(SharpDX.Vector3 v) => $"{v.X:0.##},{v.Y:0.##},{v.Z:0.##}";

    public static void ExtractFile(string gtaDir, string rpfRel, string inner, string outFile)
    {
        var rpf = OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var e in AllEntriesDeep(rpf))
            if (e is RpfFileEntry fe && e.Path.EndsWith(inner, StringComparison.OrdinalIgnoreCase))
            {
                File.WriteAllBytes(outFile, fe.File.ExtractFile(fe));
                Console.WriteLine("extracted " + e.Path);
                return;
            }
        Console.WriteLine("not found: " + inner);
    }

    // Export matching files (by file name) to CodeWalker XML (+ dds) for study
    public static int LooseXml(string outDir, string[] files)
    {
        Directory.CreateDirectory(outDir);
        foreach (var f in files)
        {
            var data = File.ReadAllBytes(f); var e = RpfFile.CreateResourceFileEntry(ref data, 0); e.Name = Path.GetFileName(f); e.NameLower = e.Name.ToLowerInvariant(); data = ResourceBuilder.Decompress(data); string t = Path.Combine(outDir, e.Name + "_files"); Directory.CreateDirectory(t); string x;
            if (f.EndsWith(".ydr")) { var y = new YdrFile(); y.Load(data, e); x = YdrXml.GetXml(y, t); } else { var y = new YtdFile(); y.Load(data, e); x = YtdXml.GetXml(y, t); }
            File.WriteAllText(Path.Combine(outDir, e.Name + ".xml"), x); Console.WriteLine($"{e.Name}: {x.Length >> 10} KB");
        }
        return 0;
    }
    public static void ToXml(string gtaDir, string rpfRel, string outDir, string[] names)
    {
        Directory.CreateDirectory(outDir);
        var rpf = OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var e in AllEntriesDeep(rpf))
        {
            if (e is not RpfFileEntry fe) continue;
            if (!names.Any(n => e.NameLower == n || (n.StartsWith("*") && e.NameLower.EndsWith(n.Substring(1))))) continue;
            try
            {
                var data = fe.File.ExtractFile(fe);
                string uniq = e.NameLower == "_manifest.ymf" ? e.Path.Replace(Path.DirectorySeparatorChar, '_').Replace('\\', '_').Replace('/', '_') : e.NameLower;
                string sub = Path.Combine(outDir, uniq + "_files");
                if (e.NameLower.EndsWith(".xml") || e.NameLower.EndsWith(".meta")) { File.WriteAllBytes(Path.Combine(outDir, e.NameLower), data); Console.WriteLine("raw " + e.Path); continue; }
                Directory.CreateDirectory(sub);
                var xml = MetaXml.GetXml(fe, data, out string fname, sub);
                File.WriteAllText(Path.Combine(outDir, uniq + ".xml"), xml ?? "(null)");
                Console.WriteLine("xml " + e.Path);
            }
            catch (Exception ex) { Console.Error.WriteLine(e.Path + ": " + ex); }
        }
    }

    // export a file to XML and import it back (format = PSO/RSC/...), to check the converter
    public static void RoundTrip(string gtaDir, string rpfRel, string inner, string format)
    {
        var rpf = OpenRpf(Path.Combine(gtaDir, rpfRel), rpfRel);
        foreach (var e in AllEntriesDeep(rpf))
            if (e is RpfFileEntry fe && e.Path.EndsWith(inner, StringComparison.OrdinalIgnoreCase))
            {
                var data = fe.File.ExtractFile(fe);
                var xml = MetaXml.GetXml(fe, data, out string fn, "/tmp");
                var doc = new System.Xml.XmlDocument(); doc.LoadXml(xml);
                var back = XmlMeta.GetData(doc, Enum.Parse<MetaFormat>(format), "/tmp");
                Console.WriteLine($"{e.Path}: original {data.Length} bytes, header {BitConverter.ToString(data, 0, 8)}; rebuilt {back?.Length} bytes, header {(back == null ? "-" : BitConverter.ToString(back, 0, 8))}");
                return;
            }
    }

    // Replace (or add) a file inside an RPF on disk, e.g. mods/update/update.rpf common/data/dlclist.xml
    public static void PutFile(string rpfPath, string innerDir, string name, string srcFile) => PutFiles(rpfPath, innerDir, new[] { (name, srcFile) });
    public static void PutDir(string rpfPath, string innerDir, string dir) => PutFiles(rpfPath, innerDir, Directory.GetFiles(dir).OrderBy(f => f).Select(f => (Path.GetFileName(f), f)).ToArray());
    static void PutFiles(string rpfPath, string innerDir, (string name, string src)[] files)
    {
        var rpf = new RpfFile(rpfPath, Path.GetFileName(rpfPath));
        rpf.ScanStructure(null, e => Console.WriteLine("rpf error: " + e));
        if (rpf.Encryption != RpfEncryption.OPEN) { RpfFile.SetEncryptionType(rpf, RpfEncryption.OPEN); Console.WriteLine("rpf set to OPEN encryption"); }
        RpfDirectoryEntry dir = rpf.Root;
        foreach (var part in innerDir.Split('/', StringSplitOptions.RemoveEmptyEntries))
        {
            if (part.ToLowerInvariant().EndsWith(".rpf"))      // descend into a nested archive
            {
                var child = rpf.Children?.FirstOrDefault(c => c.Path.EndsWith(part, StringComparison.OrdinalIgnoreCase) && c.Path.ToLowerInvariant().Contains(dir.Path.ToLowerInvariant()));
                if (child == null) throw new Exception("nested rpf not found: " + part);
                if (child.Encryption != RpfEncryption.OPEN) RpfFile.SetEncryptionType(child, RpfEncryption.OPEN);
                rpf = child; dir = child.Root; continue;
            }
            var next = dir.Directories.FirstOrDefault(d => d.NameLower == part.ToLowerInvariant());
            dir = next ?? RpfFile.CreateDirectory(dir, part);
        }
        foreach (var (name, src) in files)
        {
            var data = File.ReadAllBytes(src); var fe = RpfFile.CreateFile(dir, name, data, true);
            Console.WriteLine("put " + fe.Path + " (" + data.Length + " bytes), rpf encryption " + rpf.Encryption);
        }
    }

    // many files into one archive (nested ones included), with the archive read only once
    public static void PutMany(string rpfPath, List<(string dir, string name, byte[] data)> files)
    {
        var top = new RpfFile(rpfPath, Path.GetFileName(rpfPath)); top.ScanStructure(null, e => Console.WriteLine("rpf error: " + e)); if (top.Encryption != RpfEncryption.OPEN) RpfFile.SetEncryptionType(top, RpfEncryption.OPEN);
        foreach (var (inner, name, data) in files)
        {
            var rpf = top; RpfDirectoryEntry dir = rpf.Root;
            foreach (var part in inner.Split('/', StringSplitOptions.RemoveEmptyEntries))
                if (part.ToLowerInvariant().EndsWith(".rpf"))
                {
                    rpf = rpf.Children.First(c => c.Path.EndsWith(part, StringComparison.OrdinalIgnoreCase) && c.Path.ToLowerInvariant().Contains(dir.Path.ToLowerInvariant())); dir = rpf.Root; if (rpf.Encryption != RpfEncryption.OPEN) RpfFile.SetEncryptionType(rpf, RpfEncryption.OPEN);
                }
                else dir = dir.Directories.First(d => d.NameLower == part.ToLowerInvariant());
            RpfFile.CreateFile(dir, name, data, true);
        }
    }

    // Find textures by name in all ytds of the given rpfs and export them as DDS (keeps the biggest copy)
    public static void FindTextures(string gtaDir, string namesFile, string outDir, string[] rpfs)
    {
        Directory.CreateDirectory(outDir);
        // "re:<regex>" exports every texture of the ytds whose path matches, instead of a list of names
        var allRx = namesFile.StartsWith("re:") ? new System.Text.RegularExpressions.Regex(namesFile.Substring(3), System.Text.RegularExpressions.RegexOptions.IgnoreCase) : null;
        var want = allRx != null ? new HashSet<string>() : new HashSet<string>(File.ReadAllLines(namesFile).Select(l => l.Trim().ToLowerInvariant()).Where(l => l.Length > 0));
        var best = new Dictionary<string, int>();
        foreach (var rel in rpfs)
        {
            var sw = System.Diagnostics.Stopwatch.StartNew(); int ytds = 0;
            RpfFile rpf;
            try { rpf = OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry || !e.NameLower.EndsWith(".ytd")) continue;
                if (allRx != null && !allRx.IsMatch(e.Path)) continue;
                ytds++;
                try
                {
                    var y = RpfFile.GetFile<YtdFile>(e);
                    var items = y?.TextureDict?.Textures?.data_items;
                    if (items == null) continue;
                    foreach (var t in items)
                    {
                        string n = (t.Name ?? "").ToLowerInvariant();
                        if (allRx == null && !want.Contains(n)) continue;
                        if (best.TryGetValue(n, out int w) && w >= t.Width) continue;
                        File.WriteAllBytes(Path.Combine(outDir, n + ".dds"), DDSIO.GetDDSFile(t));
                        best[n] = t.Width;
                        File.AppendAllText(Path.Combine(outDir, "found.txt"), string.Join(" | ", n, t.Width + "x" + t.Height, t.Format.ToString(), e.Path) + Environment.NewLine);
                    }
                }
                catch { }
            }
            Console.WriteLine($"{rel}: {ytds} ytds, {sw.ElapsedMilliseconds} ms, found {best.Count}/{want.Count}");
        }
        foreach (var n in want.Where(n => !best.ContainsKey(n))) Console.WriteLine("missing " + n);
    }
    // List MLO interiors: placements (ymaps) and definitions (ytyps: rooms, entity sets) of every rpf given
    public static void Mlo(string gtaDir, string filter, string[] rpfs)
    {
        var rx = new System.Text.RegularExpressions.Regex(filter, System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        foreach (var rel in rpfs)
        {
            RpfFile rpf;
            try { rpf = OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry) continue;
                try
                {
                    if (e.NameLower.EndsWith(".ymap"))
                    {
                        var y = RpfFile.GetFile<YmapFile>(e);
                        if (y?.CMloInstanceDefs == null) continue;
                        foreach (var m in y.CMloInstanceDefs)
                        {
                            var b = m.CEntityDef;
                            string n = JenkIndex.GetString(b.archetypeName);
                            if (!rx.IsMatch(n) && !rx.IsMatch(e.NameLower)) continue;
                            var q = b.rotation; double yaw = -2 * Math.Atan2(q.Z, q.W) * 180 / Math.PI;
                            Console.WriteLine($"INST	{e.NameLower}	{n}	{b.position.X:0.###}	{b.position.Y:0.###}	{b.position.Z:0.###}	{yaw:0.#}");
                        }
                    }
                    else if (e.NameLower.EndsWith(".ytyp"))
                    {
                        var y = RpfFile.GetFile<YtypFile>(e);
                        if (y?.AllArchetypes == null) continue;
                        foreach (var a in y.AllArchetypes)
                        {
                            if (a is not MloArchetype ml || !rx.IsMatch(a.Name)) continue;
                            var rooms = ml.rooms == null ? "" : string.Join(",", ml.rooms.Select(r => $"{r.RoomName}[{V(r.BBMin)}..{V(r.BBMax)}]"));
                            var sets = ml.entitySets == null ? "" : string.Join(",", ml.entitySets.Select(s => s.Name));
                            Console.WriteLine($"MLO	{e.NameLower}	{a.Name}	rooms {rooms}	sets {sets}");
                            if (Environment.GetEnvironmentVariable("MLO_ENTS") == "1")
                            {
                                // every entity: room index, archetype, local position, local rotation (quaternion), flags; then the entity sets' entities
                                var ents = ml.entities ?? Array.Empty<MCEntityDef>();
                                var roomOf = new Dictionary<int, string>();
                                if (ml.rooms != null) foreach (var r in ml.rooms) if (r.AttachedObjects != null) foreach (var o in r.AttachedObjects) roomOf[(int)o] = r.RoomName;
                                for (int i = 0; i < ents.Length; i++)
                                {
                                    var d = ents[i]._Data;
                                    Console.WriteLine($"ENT	{i}	{(roomOf.TryGetValue(i, out var rn) ? rn : "-")}	{JenkIndex.GetString(d.archetypeName)}	{d.position.X:0.###}	{d.position.Y:0.###}	{d.position.Z:0.###}	{d.rotation.X:0.####}	{d.rotation.Y:0.####}	{d.rotation.Z:0.####}	{d.rotation.W:0.####}	{d.flags}	{d.lodDist:0}");
                                }
                                if (ml.entitySets != null) foreach (var es in ml.entitySets)
                                {
                                    var se = es.Entities ?? Array.Empty<MCEntityDef>();
                                    for (int i = 0; i < se.Length; i++)
                                    {
                                        var d = se[i]._Data;
                                        Console.WriteLine($"SET	{es.Name}	{(es.Locations != null && i < es.Locations.Length ? es.Locations[i] : 0)}	{JenkIndex.GetString(d.archetypeName)}	{d.position.X:0.###}	{d.position.Y:0.###}	{d.position.Z:0.###}	{d.rotation.X:0.####}	{d.rotation.Y:0.####}	{d.rotation.Z:0.####}	{d.rotation.W:0.####}	{d.flags}	{d.lodDist:0}");
                                    }
                                }
                                if (ml.portals != null) foreach (var pt in ml.portals)
                                    Console.WriteLine($"PORTAL	{pt._Data.roomFrom}->{pt._Data.roomTo}	flags {pt._Data.flags}	" + string.Join(" ", (pt.Corners ?? Array.Empty<SharpDX.Vector4>()).Select(c => $"({c.X:0.##},{c.Y:0.##},{c.Z:0.##})")));
                            }
                        }
                    }
                }
                catch (Exception ex) { Console.Error.WriteLine(e.Path + ": " + ex.Message); }
            }
        }
    }

    // Build a texture dictionary from DDS files (texture names = file names)
    public static void MakeYtd(string outFile, string[] dds)
    {
        var list = new List<Texture>();
        foreach (var f in dds) { var t = DDSIO.GetTexture(File.ReadAllBytes(f)); t.Name = Path.GetFileNameWithoutExtension(f); t.NameHash = JenkHash.GenHash(t.Name.ToLowerInvariant()); list.Add(t); }
        var td = new TextureDictionary(); td.BuildFromTextureList(list);
        File.WriteAllBytes(outFile, new YtdFile { TextureDict = td }.Save());
        Console.WriteLine($"{outFile}: {list.Count} textures");
    }

    // List map entities whose archetype (or ymap) matches a regex, optionally inside a box: x0 y0 x1 y1
    public static void Ents(string gtaDir, string filter, double[] box, string[] rpfs)
    {
        var rx = new System.Text.RegularExpressions.Regex(filter, System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        foreach (var rel in rpfs)
        {
            RpfFile rpf;
            try { rpf = OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry || !e.NameLower.EndsWith(".ymap")) continue;
                try
                {
                    var y = RpfFile.GetFile<YmapFile>(e);
                    if (y?.AllEntities == null) continue;
                    foreach (var en in y.AllEntities)
                    {
                        var d = en._CEntityDef; string n = JenkIndex.GetString(d.archetypeName);
                        if (box != null && (d.position.X < box[0] || d.position.X > box[2] || d.position.Y < box[1] || d.position.Y > box[3])) continue;
                        if (!rx.IsMatch(n) && !rx.IsMatch(e.NameLower)) continue;
                        var q = d.rotation; double yaw = -2 * Math.Atan2(q.Z, q.W) * 180 / Math.PI;
                        Console.WriteLine($"{e.NameLower}	{n}	{d.position.X:0.##}	{d.position.Y:0.##}	{d.position.Z:0.##}	{yaw:0.#}	lod {d.lodDist:0}");
                    }
                }
                catch { }
            }
        }
    }

    // Big map entities inside boxes, with their archetype's size: candidates for new interiors.
    // bldgs <minSize> <x0,y0,x1,y1[;...]> <rpf>... -> ymap arch x y z yaw lod sx sy sz bbmin bbmax (local, metres)
    public static void Buildings(string gtaDir, double minSize, double[][] boxes, string[] rpfs)
    {
        var opened = new List<RpfFile>();
        foreach (var rel in rpfs)
            try { opened.Add(OpenRpf(Path.Combine(gtaDir, rel), rel)); } catch (Exception ex) { Console.Error.WriteLine(rel + ": " + ex.Message); }
        var dims = new Dictionary<uint, (SharpDX.Vector3 mn, SharpDX.Vector3 mx)>();
        foreach (var rpf in opened)
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry || !e.NameLower.EndsWith(".ytyp")) continue;
                try
                {
                    var y = RpfFile.GetFile<YtypFile>(e);
                    if (y?.AllArchetypes != null) foreach (var a in y.AllArchetypes) dims[a.Hash] = (a.BBMin, a.BBMax);
                }
                catch { }
            }
        Console.Error.WriteLine($"{dims.Count} archetypes");
        foreach (var rpf in opened)
            foreach (var e in AllEntriesDeep(rpf))
            {
                if (e is not RpfFileEntry || !e.NameLower.EndsWith(".ymap")) continue;
                try
                {
                    var y = RpfFile.GetFile<YmapFile>(e);
                    if (y?.AllEntities == null) continue;
                    foreach (var en in y.AllEntities)
                    {
                        var d = en._CEntityDef;
                        if (d.lodLevel != rage__eLodType.LODTYPES_DEPTH_HD && d.lodLevel != rage__eLodType.LODTYPES_DEPTH_ORPHANHD) continue;
                        if (!boxes.Any(b => d.position.X >= b[0] && d.position.X <= b[2] && d.position.Y >= b[1] && d.position.Y <= b[3])) continue;
                        if (!dims.TryGetValue(d.archetypeName, out var bb)) continue;
                        var s = bb.mx - bb.mn;
                        if (Math.Max(s.X, Math.Max(s.Y, s.Z)) < minSize) continue;
                        var q = d.rotation; double yaw = -2 * Math.Atan2(q.Z, q.W) * 180 / Math.PI;
                        Console.WriteLine($"{e.NameLower}\t{JenkIndex.GetString(d.archetypeName)}\t{d.position.X:0.#}\t{d.position.Y:0.#}\t{d.position.Z:0.#}\t{yaw:0.#}\t{d.lodDist:0}\t{s.X:0.#}\t{s.Y:0.#}\t{s.Z:0.#}\t{V(bb.mn)}\t{V(bb.mx)}");
                    }
                }
                catch { }
            }
    }

    public static void AllNames(string gtaDir, string outFile)
    {
        var names = new HashSet<string>();
        var rels = Directory.GetFiles(gtaDir, "*.rpf", SearchOption.TopDirectoryOnly).Select(f => Path.GetFileName(f)).ToList();
        rels.Add("update/update.rpf"); rels.Add("update/update2.rpf");
        var dlc = Path.Combine(gtaDir, "update", "x64", "dlcpacks");
        if (Directory.Exists(dlc)) rels.AddRange(Directory.GetFiles(dlc, "*.rpf", SearchOption.AllDirectories).Select(f => Path.GetRelativePath(gtaDir, f)));
        foreach (var rel in rels)
        {
            if (!File.Exists(Path.Combine(gtaDir, rel))) continue;
            try
            {
                var rpf = new RpfFile(Path.Combine(gtaDir, rel), rel);
                rpf.ScanStructure(null, null);
                foreach (var e in AllEntriesDeep(rpf))
                {
                    var n = e.NameLower;
                    if (n.EndsWith(".ydr") || n.EndsWith(".yft") || n.EndsWith(".ydd") || n.EndsWith(".ytyp") || n.EndsWith(".ymap") || n.EndsWith(".ytd"))
                        names.Add(Path.GetFileNameWithoutExtension(n).Replace("+hi", "").Replace("+hidr", "").Replace("+hifr", ""));
                }
            }
            catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); }
        }
        File.WriteAllLines(outFile, names.OrderBy(n => n));
        Console.WriteLine($"{names.Count} names from {rels.Count} rpfs");
    }

    static readonly string[] ShaderNames = {
        "water_river", "water_riverfoam", "water_rivershallow", "water_riverlod", "water_riverocean", "water_fountain",
        "water_mesh", "water_shallow", "water_foam", "water_terrainfoam", "water_decal", "water_poolenv",
        "normal_um", "normal_spec_um", "default_um", "normal_um_tnt", "normal_spec_um_tnt", "spec_um", "normal_decal_um",
        "decal_um", "emissive_um", "alpha_um", "normal_spec_decal_um", "cutout_um", "trees_normal_diffspec_tnt",
    };

    // drawables (ydr/ydd) whose geometries use a shader matching the regex: file, shader, sps file, parameter names
    public static void ShaderFind(string gtaDir, string regex, string[] rpfs)
    {
        var re = new System.Text.RegularExpressions.Regex(regex, System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        var byHash = ShaderNames.ToDictionary(n => JenkHash.GenHash(n), n => n);
        int shown = 0;
        foreach (var rel in rpfs)
        {
            RpfFile rpf;
            try { rpf = OpenRpf(Path.Combine(gtaDir, rel), rel); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); continue; }
            foreach (var fe in AllEntriesDeep(rpf).OfType<RpfFileEntry>())
            {
                var n = fe.NameLower;
                if (!n.EndsWith(".ydr") && !n.EndsWith(".ydd")) continue;
                var drawables = new List<DrawableBase>();
                try
                {
                    if (n.EndsWith(".ydr")) { var y = RpfFile.GetFile<YdrFile>(fe); if (y?.Drawable != null) drawables.Add(y.Drawable); }
                    else { var y = RpfFile.GetFile<YddFile>(fe); if (y?.Drawables != null) drawables.AddRange(y.Drawables); }
                }
                catch { continue; }
                foreach (var d in drawables)
                {
                    var shaders = d.ShaderGroup?.Shaders?.data_items;
                    if (shaders == null) continue;
                    foreach (var s in shaders)
                    {
                        string name = byHash.TryGetValue(s.Name.Hash, out var nm) ? nm : s.Name.ToString();
                        if (!re.IsMatch(name)) continue;
                        var pars = s.ParametersList?.Hashes == null ? "" : string.Join(",", s.ParametersList.Hashes.Select(h => h.ToString()));
                        Console.WriteLine($"{fe.Path}\t{name}\t{s.FileName}\t{pars}");
                        if (++shown > 400) return;
                    }
                }
            }
        }
    }
}
