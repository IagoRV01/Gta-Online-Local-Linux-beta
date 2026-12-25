// Isla Neón builder for GTA V: explores the game files and builds the island DLC (dlc.rpf).
using CodeWalker.GameFiles;

if (args.Length < 2) { Console.WriteLine("usage: IslandBuilder <gtaDir> <command> [...] | IslandBuilder build <island.json> <outDir> [xml]"); return 1; }
if (args[0] == "psotest") return PsoTest.Run(args[1]);
if (args[0] == "verify") return Verify.Run(args[1]);
if (args[0] == "diff") return Verify.Diff(args[1], args[2]);   // diff <a.rpf> <b.rpf>
if (args[0] == "without") return Verify.Without(args[1], args[2], args[3], args.Length > 4 ? args[4] : null);   // without <in.rpf> <out.rpf> <regex> [old.rpf]
if (args[0] == "sanity") return Verify.Sanity(args[1]);   // sanity <dlc.rpf>
if (args[0] == "texrefs") return Verify.TexRefs(args[1]);   // texrefs <rpf>
if (args[0] == "entlist") return Verify.EntList(args[1]);   // entlist <rpf>
if (args[0] == "zfight") return ZFight.Run(args[1], args.Skip(2).ToArray());   // zfight <preview dir> [name=regex] [holes=0] [top=60]: flickering surfaces and holes on the island
if (args[0] == "grass") return Build.GrassCheck(args[1]);   // grass <rpf>: the instance lists
if (args[0] == "towers") return Build.TowerTest(args[1]);
if (args[0] == "toxml") return Explore.LooseXml(args[1], args.Skip(2).ToArray());   // toxml <outDir> <file.ydr|.ytd>... : loose files as XML with their textures
if (args[0] == "maps") return Verify.Maps(args[1], args.Length > 2 ? args[2] : ".");   // maps <rpf> [regex]
if (args[0] == "pad") return Verify.Pad(args[1], args[2], int.Parse(args[3]));   // pad <in.rpf> <out.rpf> <MB>
if (args[0] == "sizes") return Verify.Sizes(args[1]);   // sizes <dlc.rpf>: resource sizes and memory pages
if (args[0] == "mapdump") return MapVec.Dump(args[1], args[2]);   // mapdump <dir> <outDir>
if (args[0] == "mapxml") return MapVec.Xml(args[1], args[2]);
if (args[0] == "mapbuild") return MapVec.BuildTiles(args[1], args[2], args[3]);
if (args[0] == "ydrlights")   // ydrlights <file.ydr>...: the lights inside a model
{
    foreach (var f in args.Skip(1))
    {
        var raw = File.ReadAllBytes(f); var y = new CodeWalker.GameFiles.YdrFile(); if (BitConverter.ToUInt32(raw, 0) == 0x37435352) CodeWalker.GameFiles.RpfFile.LoadResourceFile(y, raw, 165); else { var rd = new CodeWalker.GameFiles.ResourceDataReader(8192, 8192, raw); y.Drawable = rd.ReadBlock<CodeWalker.GameFiles.Drawable>(); }
        Console.WriteLine($"{Path.GetFileName(f)} bb {y.Drawable.BoundingBoxMin} {y.Drawable.BoundingBoxMax} lod {y.Drawable.LodDistHigh}");
        foreach (var l in y.Drawable.LightAttributes?.data_items ?? []) Console.WriteLine($"  {l.Type} at {l.Position} rgb {l.ColorR},{l.ColorG},{l.ColorB} int {l.Intensity} fall {l.Falloff} flags {l.Flags:x} time {l.TimeFlags:x} flash {l.Flashiness} fade {l.LightFadeDistance} cone {l.ConeInnerAngle}/{l.ConeOuterAngle}");
    }
    return 0;
}
if (args[0] == "mapinfo") return MapVec.Info(args[1]);   // mapinfo <dir of minimap_X_Y.ydd>
if (args[0] == "mkytd") { Explore.MakeYtd(args[1], args.Skip(2).ToArray()); return 0; }
if (args[0] == "fromxml") { MhcStrip.FromXml(args[1], args[2]); return 0; }   // fromxml <ybn xml> <out.ybn>
if (args[0] == "ybninfo" && args.Length == 2) { MhcStrip.YbnInfo(null, args[1], null); return 0; }   // ybninfo <file.ybn>
if (args[0] == "build") Build.PreviewOnly = args.Length > 3 && args[3] == "preview";
if (args[0] == "build") return Build.Run(args[1], args[2], args.Length > 3 && args[3] == "xml");
string gta = args[0];
Explore.LoadKeys(gta);
Console.WriteLine("keys loaded");
switch (args[1])
{
    case "dump":      // dump <outDir> <tag> <rpf>...
        for (int i = 4; i < args.Length; i++) Explore.Dump(gta, args[i], args[2], args[3]);
        break;
    case "xml":       // xml <rpf> <outDir> <name>...
        Explore.ToXml(gta, args[2], args[3], args.Skip(4).ToArray());
        break;
    case "roundtrip": // roundtrip <rpf> <inner path suffix> <format>
        Explore.RoundTrip(gta, args[2], args[3], args[4]);
        break;
    case "put":       // put <rpf file> <inner dir> <name> <source file>
        Explore.PutFile(args[2], args[3], args[4], args[5]);
        break;
    case "putdir":    // putdir <rpf file> <inner dir> <source dir>: every file of a folder
        Explore.PutDir(args[2], args[3], args[4]);
        break;
    case "findtex":   // findtex <names file> <outDir> <rpf>...
        Explore.FindTextures(gta, args[2], args[3], args.Skip(4).ToArray());
        break;
    case "findname":  // findname <regex> <rpf>... : list entries whose path matches
        foreach (var rel in args.Skip(3)) { try { var r = Explore.OpenRpf(Path.Combine(gta, rel), rel); foreach (var e in Explore.AllEntriesDeep(r)) if (System.Text.RegularExpressions.Regex.IsMatch(e.Path, args[2], System.Text.RegularExpressions.RegexOptions.IgnoreCase)) Console.WriteLine(e.Path); } catch (Exception ex) { Console.WriteLine(rel + ": " + ex.Message); } }
        break;
    case "mlo":       // mlo <regex> <rpf>... : MLO placements and definitions
        Explore.Mlo(gta, args[2], args.Skip(3).ToArray());
        break;
    case "rivers":    // rivers <x0,y0,x1,y1|-> <rpf>... : collision children flagged MAP_RIVER (pools, rivers)
        MhcStrip.Rivers(gta, args.Skip(3).ToArray(), args[2] == "-" ? null : args[2].Split(',').Select(v => double.Parse(v, System.Globalization.CultureInfo.InvariantCulture)).ToArray());
        break;
    case "hwymaps":   // hwymaps <rpf under the game folder> : sink the hw1_27 construction site (Hawick Gardens) in place
        HawickStrip.Ymaps(gta, args[2]);
        break;
    case "lamps":     // lamps <regex> <rpf> : the lights inside the game's own models (what Rockstar's street lamps are set to)
        foreach (var e in Explore.AllEntriesDeep(Explore.OpenRpf(Path.Combine(gta, args[3]), args[3])).OfType<CodeWalker.GameFiles.RpfFileEntry>().Where(e => System.Text.RegularExpressions.Regex.IsMatch(e.NameLower, args[2])))
        {
            var la = e.NameLower.EndsWith(".yft") ? CodeWalker.GameFiles.RpfFile.GetFile<CodeWalker.GameFiles.YftFile>(e)?.Fragment?.LightAttributes?.data_items : CodeWalker.GameFiles.RpfFile.GetFile<CodeWalker.GameFiles.YdrFile>(e)?.Drawable?.LightAttributes?.data_items;
            foreach (var l in la ?? []) Console.WriteLine($"{e.NameLower} {l.Type} at {l.Position} rgb {l.ColorR},{l.ColorG},{l.ColorB} int {l.Intensity} fall {l.Falloff} exp {l.FalloffExponent} flags {l.Flags:x} time {l.TimeFlags:x} cone {l.ConeInnerAngle}/{l.ConeOuterAngle} corona {l.CoronaSize} {l.CoronaIntensity} {l.CoronaZBias} fade {l.LightFadeDistance} {l.SpecularFadeDistance} {l.ShadowFadeDistance} {l.VolumetricFadeDistance} vol {l.VolumeIntensity} {l.VolumeSizeScale} {l.VolumeOuterIntensity} {l.VolumeOuterExponent} cull {l.CullingPlaneOffset}");
        }
        break;
    case "ynd":      // ynd <regex> <rpf> : vehicle nodes and links with their flags
    {
        foreach (var e in Explore.AllEntriesDeep(Explore.OpenRpf(Path.Combine(gta, args[3]), args[3])).OfType<CodeWalker.GameFiles.RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ynd") && System.Text.RegularExpressions.Regex.IsMatch(e.NameLower, args[2])))
        {
        var y = CodeWalker.GameFiles.RpfFile.GetFile<CodeWalker.GameFiles.YndFile>(e); var dl = y.NodeDictionary.Links;
        Console.WriteLine($"{y.NodeDictionary.NodesCountVehicle} vehicle nodes, {y.NodeDictionary.NodesCountPed} ped nodes, {dl.Length} links, {y.NodeDictionary.JunctionsCount} junctions");
        foreach (var n in y.Nodes) { Console.Write($"{n.AreaID}:{n.NodeID} ({n.Position.X:0.0},{n.Position.Y:0.0},{n.Position.Z:0.00}) u{n.RawData.Unused0:x},{n.RawData.Unused1:x},{n.RawData.Unused2:x},{n.RawData.Unused3:x},{n.RawData.Unused4:x} f{n.Flags0.Value:x2} {n.Flags1.Value:x2} {n.Flags2.Value:x2} {n.Flags3.Value:x2} {n.Flags4.Value:x2} lc{n.LinkCountUnk} st{n.StreetName.Hash:x} |"); for (int i = 0; i < n.LinkCount; i++) { var l = dl[n.LinkID + i]; Console.Write($" >{l.AreaID}:{l.NodeID} {l.Flags0.Value:x2} {l.Flags1.Value:x2} {l.Flags2.Value:x2} L{l.LinkLength.Value}"); } Console.WriteLine(); }
        }
        break;
    }
    case "emis":     // emis <regex> <rpf> : the emissive materials of the game's own models: shader, parameters and vertex colours
        foreach (var e in Explore.AllEntriesDeep(Explore.OpenRpf(Path.Combine(gta, args[3]), args[3])).OfType<CodeWalker.GameFiles.RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ydr") && System.Text.RegularExpressions.Regex.IsMatch(e.NameLower, args[2])))
        {
            var d = CodeWalker.GameFiles.RpfFile.GetFile<CodeWalker.GameFiles.YdrFile>(e)?.Drawable; if (d == null) continue;
            foreach (var g in (d.DrawableModels?.High ?? []).SelectMany(m => m.Geometries))
            {
                if (g?.Shader == null || !g.Shader.Name.ToString().Contains("emissive")) continue; var pl = g.Shader.ParametersList; var sb = new System.Text.StringBuilder();
                for (int i = 0; i < pl.Hashes.Length; i++) sb.Append(' ').Append(pl.Hashes[i].ToString()).Append('=').Append(pl.Parameters[i].Data is SharpDX.Vector4 v ? $"{v.X},{v.Y},{v.Z},{v.W}" : pl.Parameters[i].Data is CodeWalker.GameFiles.TextureBase t ? t.Name : "?");
                var vb = g.VertexData; var cs = new List<string>(); int off = -1; try { off = vb.Info.GetComponentOffset(4); } catch { } if (off >= 0) for (int i = 0; i < vb.VertexCount; i += Math.Max(1, vb.VertexCount / 4)) { int o = i * vb.VertexStride + off; cs.Add($"{vb.VertexBytes[o]},{vb.VertexBytes[o + 1]},{vb.VertexBytes[o + 2]},{vb.VertexBytes[o + 3]}"); }
                Console.WriteLine($"{e.NameLower} {g.Shader.Name}{sb} | c0 {string.Join(" ", cs.Distinct())}");
            }
        }
        break;
    case "lodlights": // lodlights <rpf under the game folder>|all [apply] : the construction sites' far lights, listed or put out
        return LodStrip.Run(gta, args[2], args.Length > 3 && args[3] == "apply");
    case "hwyscan":   // hwyscan <rpf under the game folder> <hawick_ground.json> : collision still standing on the block
        HawickStrip.YbnScan(gta, args[2], args[3]);
        break;
    case "hwymat":    // hwymat <rpf under the game folder> <margin m> : ground collision on and round the block, with materials
        HawickStrip.YbnMat(gta, args[2], double.Parse(args[3], System.Globalization.CultureInfo.InvariantCulture));
        break;
    case "hwyroad":   // hwyroad <rpf under the game folder> <hawick_ground.json> : collision lying well below the new ground (roads in trenches)
        HawickStrip.YbnRoad(gta, args[2], args[3]);
        break;
    case "hwybn":     // hwybn <rpf under the game folder> <hawick_ground.json> : collapse the site's collision above the new ground
        HawickStrip.Ybns(gta, args[2], args[3]);
        break;
    case "bldgs":     // bldgs <minSize> <x0,y0,x1,y1[;...]> <rpf>... : big HD entities in the boxes with their sizes
        Explore.Buildings(gta, double.Parse(args[2], System.Globalization.CultureInfo.InvariantCulture),
            args[3].Split(';').Select(b => b.Split(',').Select(v => double.Parse(v, System.Globalization.CultureInfo.InvariantCulture)).ToArray()).ToArray(), args.Skip(4).ToArray());
        break;
    case "ents":      // ents <regex> <x0,y0,x1,y1|-> <rpf>...
        Explore.Ents(gta, args[2], args[3] == "-" ? null : args[3].Split(',').Select(double.Parse).ToArray(), args.Skip(4).ToArray());
        break;
    case "mhcymaps":  // mhcymaps <rpf> <outDir> : dt1_21 (and heist patch hei_dt1_21) ymaps with the Mile High Club construction sunk
        MhcStrip.Ymaps(gta, args[2], args[3]);
        break;
    case "ybnneutral":   // ybnneutral <rpf> <inner path suffix> <out file>
        MhcStrip.YbnNeutralise(gta, args[2], args[3], args[4]);
        break;
    case "allnames":  // allnames <out.txt> : every model/ytyp/ymap name in the game (base, update, DLCs), for strings.txt
        Explore.AllNames(gta, args[2]);
        break;
    case "roadsink":  // roadsink <rpf> : sink the construction site's containers/cabins in the street ymaps, in place
        MhcStrip.RoadYmaps(gta, args[2]);
        break;
    case "farcut":    // farcut list|apply <rpf>... : the building sites out of the merged far models
        FarCut.Run(gta, args[2] == "apply", args.Skip(3).ToArray());
        break;
    case "archinfo":  // archinfo <regex> <rpf>... : archetypes by name: texture dictionary, lodDist, box
        foreach (var rel in args.Skip(3)) foreach (var fe in Explore.AllEntriesDeep(Explore.OpenRpf(Path.Combine(gta, rel), rel)).OfType<CodeWalker.GameFiles.RpfFileEntry>().Where(e => e.NameLower.EndsWith(".ytyp")))
            foreach (var a in CodeWalker.GameFiles.RpfFile.GetFile<CodeWalker.GameFiles.YtypFile>(fe)?.AllArchetypes ?? []) if (System.Text.RegularExpressions.Regex.IsMatch(a.Name ?? "", args[2])) Console.WriteLine($"{fe.NameLower} {a.Name} txd {a.TextureDict} {CodeWalker.GameFiles.JenkIndex.GetString(a.TextureDict.Hash)} lod {a.LodDist} box {a.BBMin} {a.BBMax}");
        break;
    case "siteclean": // siteclean list|apply <rpf>... : the two building sites out of every archive that has them (run in the project folder)
        SiteClean.Run(gta, args[2] == "apply", Directory.GetCurrentDirectory(), args.Skip(3).ToArray());
        break;
    case "zonedump":  // zonedump <outDir> <x0,y0,x1,y1> <rpf>... : all that a piece of the map loads, for scripts/zone.py
        ZoneDump.Run(gta, args[2], args[3].Split(',').Select(v => double.Parse(v, System.Globalization.CultureInfo.InvariantCulture)).ToArray(), args.Skip(4).ToArray());
        break;
    case "propmesh":  // propmesh <names.txt> <out.bin> : positions of the game's own props' triangles, for Seats.cs
        PropMesh.Run(gta, args[2], args[3]);
        break;
    case "rawnames":  // rawnames <names.txt> <outDir> <rpf>... : raw copies of the files named in the list
        MhcStrip.RawNames(gta, args[2], args[3], args.Skip(4).ToArray());
        break;
    case "rawcopy":   // rawcopy <rpf> <inner path suffix> <out file>
        MhcStrip.RawCopy(gta, args[2], args[3], args[4]);
        break;
    case "ybninfo":   // ybninfo <rpf> <inner path suffix>
        MhcStrip.YbnInfo(gta, args[2], args[3]);
        break;
    case "aptclash":  // aptclash <apts_audit.json> [id,id...] : the map around our tower apartments against their rooms and windows
        AptClash.Run(gta, args[2], args.Length > 3 && args[3] != "-" ? args[3] : null, args.Length > 4 && args[4] == "search");
        break;
    case "shaderfind":   // shaderfind <regex> <rpf>... : drawables using a shader whose name matches (water_river, *_um ...)
        Explore.ShaderFind(gta, args[2], args.Skip(3).ToArray());
        break;
    case "extract":   // extract <rpf> <inner path suffix> <out file>
        Explore.ExtractFile(gta, args[2], args[3], args[4]);
        break;
}
return 0;
