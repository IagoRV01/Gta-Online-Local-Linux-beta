// Real interiors, built the way Rockstar builds GTA Online's (SecuroServ offices, Import/Export garages, the Agency):
//  - an MLO archetype (CMloArchetypeDef) in the ytyp: rooms with their timecycle, portals between rooms and out to limbo
//    (windows), the shell/furniture/props attached to rooms, and entity sets the script switches (styles, cash, decor);
//  - the interior's collision in its own ybn named like the archetype, every polygon tagged with its room, declared in
//    the _manifest's Interiors list, so the game knows a ped standing on it is inside that room;
//  - placement ymaps used as IPLs (flags 1: only loaded on REQUEST_IPL), one CMloInstanceDef each. A style is one
//    archetype per look (like ex_dt1_02_office_01a/01b/01c); one archetype can be placed several times (garage floors).
// Everything is in the interior's own frame: x/y/z relative to the instance origin, z = 0 is the floor.
using System.Text;
using CodeWalker.GameFiles;

static partial class Build
{
    class Light
    {
        public double X, Y, Z, DX = 0, DY = 0, DZ = -1;
        public int R = 255, G = 236, B = 200;
        public double Intensity = 12, Falloff = 7, Exp = 8, Inner = 40, Outer = 85;
        public bool Point;
        public uint Hours = 0xFFFFFF;   // the hours it is on (bit n = hour n); NIGHT_HOURS for exterior night lights
        public int Flash;               // Rockstar's flashiness (3: on and off once a second, the aircraft beacons)
    }
    class MloRoom { public string Name, Tc, Tc2 = ""; public double[] Min, Max; }
    class MloPortal { public int From, To, Flags; public (double x, double y, double z)[] C; }
    class MloEnt { public string Arch; public double X, Y, Z, Yaw; public int Room; public string Set; public float Lod = 120; public int Flags; }
    class Mlo
    {
        public string Name;
        public List<MloRoom> Rooms = new();
        public List<MloPortal> Portals = new();
        public List<MloEnt> Ents = new();
        public Coll Coll = new();
        public List<string> SetOrder = new();
        public Dictionary<int, double> Skin = new();   // how far the panelling of a room stands out from its walls
        public int Add(string name, string tc, double x0, double y0, double z0, double x1, double y1, double z1, string tc2 = "")
        {
            Rooms.Add(new MloRoom { Name = name, Tc = tc, Tc2 = tc2, Min = new[] { x0, y0, z0 }, Max = new[] { x1, y1, z1 } });
            return Rooms.Count - 1;
        }
        public void Ent(string arch, double x, double y, double z, double yaw, int room, string set = null, float lod = 120)
        {
            // Rockstar's flags: our shells 1572864, props 1835040, office chairs 18612256 (they stay put instead of toppling)
            int fl = arch.StartsWith("islaneon_") ? 1572864 : arch.Contains("offchair") ? 18612256 : 1835040;
            Ents.Add(new MloEnt { Arch = arch, X = x, Y = y, Z = z, Yaw = yaw, Room = room, Set = set, Lod = lod, Flags = fl });
            if (set != null && !SetOrder.Contains(set)) SetOrder.Add(set);
        }
        // a vertical portal in the wall line A-B, from z0 to z1; its normal points from 'from' into 'to' (toward point T)
        public void Portal(int from, int to, double ax, double ay, double bx, double by, double z0, double z1, int flags, double tx, double ty)
        {
            double nx = -(by - ay), ny = bx - ax;      // up x (B - A)
            if (nx * (tx - ax) + ny * (ty - ay) < 0) { (ax, bx) = (bx, ax); (ay, by) = (by, ay); }
            Portals.Add(new MloPortal { From = from, To = to, Flags = flags, C = new[] { (ax, ay, z0), (ax, ay, z1), (bx, by, z1), (bx, by, z0) } });
        }
        // a horizontal portal (Rockstar's reflective garage floor: a mirror portal lying on the floor, normal up)
        public void FloorPortal(int from, int to, double x0, double y0, double x1, double y1, double z, int flags) =>
            Portals.Add(new MloPortal { From = from, To = to, Flags = flags, C = new[] { (x1, y1, z), (x1, y0, z), (x0, y0, z), (x0, y1, z) } });
        // collision box (interior frame) for one room
        public List<(double x0, double y0, double z0, double x1, double y1, double z1, int room)> Boxes = new();   // for the audit (AptAudit)
        public List<(double x0, double y0, double z0, double x1, double y1, double z1, int room)> Blocks = new();  // built pieces (visual), for the audit
        public void Box(double x0, double y0, double z0, double x1, double y1, double z1, int mat, int room)
        {
            Boxes.Add((Math.Min(x0, x1), Math.Min(y0, y1), Math.Min(z0, z1), Math.Max(x0, x1), Math.Max(y0, y1), Math.Max(z0, z1), room));
            int b = Coll.Vs.Count;
            double[] xs = { x0, x1 }, ys = { y0, y1 }, zs = { z0, z1 };
            for (int k = 0; k < 8; k++) Coll.Vs.Add((xs[k & 1], ys[(k >> 1) & 1], zs[k >> 2]));
            int[][] f = { new[] { 0, 2, 3, 1 }, new[] { 4, 5, 7, 6 }, new[] { 0, 1, 5, 4 }, new[] { 2, 6, 7, 3 }, new[] { 0, 4, 6, 2 }, new[] { 1, 3, 7, 5 } };
            int m = mat + room * 1000;    // BoundsXml splits this into material type and RoomID
            foreach (var q in f) { Coll.Tris.Add((b + q[0], b + q[1], b + q[2], m)); Coll.Tris.Add((b + q[0], b + q[2], b + q[3], m)); }
        }
    }
    // Arch is one of our MLOs, or a Rockstar archetype (Ytyp = its ytyp, BMin/BMax = its rooms' box, Exits = its exit portals),
    // placed again like Rockstar does in every office building (ex_int_office_02b_dlc in ex_dt1_02/dt1_11/sm_13/sm_15_office_02b)
    class MloPlacement { public string Ipl, Arch, Ytyp, Phys; public double X, Y, Z, Yaw; public double[] BMin, BMax; public int Exits; }
    static List<Mlo> Mlos = new();
    static bool NoTc => Environment.GetEnvironmentVariable("ISLA_NOTC") == "1";   // debugging: rooms without timecycles
    static List<MloPlacement> Placements = new();

    static string Q(double yawDeg, bool inverted)   // quaternion about z; ymap/MLO entities store it inverted, MLO instances don't
    {
        double h = (inverted ? -yawDeg : yawDeg) * Math.PI / 360;
        return $"x=\"0\" y=\"0\" z=\"{F(Math.Sin(h))}\" w=\"{F(Math.Cos(h))}\"";
    }
    static string EntXml(string ind, MloEnt e, uint guid) =>
        $"{ind}<Item type=\"CEntityDef\">\n{ind} <archetypeName>{e.Arch}</archetypeName>\n{ind} <flags value=\"{e.Flags}\" />\n{ind} <guid value=\"{guid}\" />\n" +
        $"{ind} <position x=\"{F(e.X)}\" y=\"{F(e.Y)}\" z=\"{F(e.Z)}\" />\n{ind} <rotation {Q(e.Yaw, true)} />\n{ind} <scaleXY value=\"1\" />\n{ind} <scaleZ value=\"1\" />\n" +
        $"{ind} <parentIndex value=\"-1\" />\n{ind} <lodDist value=\"{F(e.Lod)}\" />\n{ind} <childLodDist value=\"0\" />\n{ind} <lodLevel>LODTYPES_DEPTH_ORPHANHD</lodLevel>\n" +
        $"{ind} <numChildren value=\"0\" />\n{ind} <priorityLevel>PRI_REQUIRED</priorityLevel>\n{ind} <extensions />\n{ind} <ambientOcclusionMultiplier value=\"255\" />\n" +
        $"{ind} <artificialAmbientOcclusion value=\"255\" />\n{ind} <tintValue value=\"0\" />\n{ind}</Item>\n";

    static string MloXml(Mlo m)
    {
        var sb = new StringBuilder();
        sb.Append("  <Item type=\"CMloArchetypeDef\">\n   <lodDist value=\"100\" />\n   <flags value=\"0\" />\n   <specialAttribute value=\"0\" />\n");
        sb.Append("   <bbMin x=\"0\" y=\"0\" z=\"0\" />\n   <bbMax x=\"0\" y=\"0\" z=\"0\" />\n   <bsCentre x=\"0\" y=\"0\" z=\"0\" />\n   <bsRadius value=\"0\" />\n   <hdTextureDist value=\"5\" />\n");
        sb.Append($"   <name>{m.Name}</name>\n   <textureDictionary />\n   <clipDictionary />\n   <drawableDictionary />\n   <physicsDictionary />\n");
        sb.Append($"   <assetType>ASSET_TYPE_ASSETLESS</assetType>\n   <assetName>{m.Name}</assetName>\n   <extensions />\n   <mloFlags value=\"0\" />\n   <entities>\n");
        var main = m.Ents.Where(e => e.Set == null).ToList();
        uint guid = (uint)JenkHash.GenHash(m.Name) & 0x7fffffff;
        foreach (var e in main) sb.Append(EntXml("    ", e, guid++));
        sb.Append("   </entities>\n   <rooms itemType=\"CMloRoomDef\">\n");
        // limbo (room 0) spans everything
        double[] mn = { 1e9, 1e9, 1e9 }, mx = { -1e9, -1e9, -1e9 };
        foreach (var r in m.Rooms.Skip(1)) for (int k = 0; k < 3; k++) { mn[k] = Math.Min(mn[k], r.Min[k] - 2); mx[k] = Math.Max(mx[k], r.Max[k] + 2); }
        m.Rooms[0].Min = mn; m.Rooms[0].Max = mx;
        for (int ri = 0; ri < m.Rooms.Count; ri++)
        {
            var r = m.Rooms[ri];
            int pc = m.Portals.Count(p => p.From == ri || p.To == ri);
            var att = main.Select((e, i) => (e, i)).Where(t => t.e.Room == ri).Select(t => t.i.ToString());
            sb.Append($"    <Item>\n     <name>{r.Name}</name>\n     <bbMin x=\"{F(r.Min[0])}\" y=\"{F(r.Min[1])}\" z=\"{F(r.Min[2])}\" />\n     <bbMax x=\"{F(r.Max[0])}\" y=\"{F(r.Max[1])}\" z=\"{F(r.Max[2])}\" />\n");
            sb.Append($"     <blend value=\"1\" />\n     <timecycleName>{(NoTc ? "" : r.Tc)}</timecycleName>\n     <secondaryTimecycleName>{(NoTc ? "" : r.Tc2)}</secondaryTimecycleName>\n     <flags value=\"96\" />\n");
            sb.Append($"     <portalCount value=\"{pc}\" />\n     <floorId value=\"0\" />\n     <exteriorVisibiltyDepth value=\"-1\" />\n     <attachedObjects>{string.Join(" ", att)}</attachedObjects>\n    </Item>\n");
        }
        sb.Append("   </rooms>\n   <portals itemType=\"CMloPortalDef\">\n");
        foreach (var p in m.Portals)
        {
            sb.Append($"    <Item>\n     <roomFrom value=\"{p.From}\" />\n     <roomTo value=\"{p.To}\" />\n     <flags value=\"{p.Flags}\" />\n     <mirrorPriority value=\"0\" />\n");
            sb.Append("     <opacity value=\"0\" />\n     <audioOcclusion value=\"0\" />\n     <corners>\n");
            foreach (var c in p.C) sb.Append($"      <Item>{F(c.x)}, {F(c.y)}, {F(c.z)}, 0</Item>\n");
            sb.Append("     </corners>\n     <attachedObjects />\n    </Item>\n");
        }
        sb.Append("   </portals>\n   <entitySets itemType=\"CMloEntitySet\">\n");
        foreach (var set in m.SetOrder)
        {
            var se = m.Ents.Where(e => e.Set == set).ToList();
            sb.Append($"    <Item>\n     <name>{set}</name>\n     <locations>{string.Join(" ", se.Select(e => e.Room))}</locations>\n     <entities>\n");
            foreach (var e in se) sb.Append(EntXml("      ", e, guid++));
            sb.Append("     </entities>\n    </Item>\n");
        }
        sb.Append("   </entitySets>\n   <timeCycleModifiers itemType=\"CMloTimeCycleModifier\" />\n  </Item>\n");
        return sb.ToString();
    }

    // an IPL: one CMloInstanceDef, script managed like ex_dt1_02_office_01a.ymap (flags 1, contentFlags 73)
    static string PlacementXml(MloPlacement p, Mlo m)
    {
        double[] mn = { 1e9, 1e9, 1e9 }, mx = { -1e9, -1e9, -1e9 };
        double c = Math.Cos(p.Yaw * Math.PI / 180), s = Math.Sin(p.Yaw * Math.PI / 180);
        var boxes = m != null ? m.Rooms.Select(r => (r.Min, r.Max)).ToList() : new List<(double[] Min, double[] Max)> { (p.BMin, p.BMax) };
        foreach (var r in boxes)
            foreach (var x in new[] { r.Min[0], r.Max[0] }) foreach (var y in new[] { r.Min[1], r.Max[1] }) foreach (var z in new[] { r.Min[2], r.Max[2] })
            {
                double[] w = { p.X + x * c - y * s, p.Y + x * s + y * c, p.Z + z };
                for (int k = 0; k < 3; k++) { mn[k] = Math.Min(mn[k], w[k]); mx[k] = Math.Max(mx[k], w[k]); }
            }
        int exits = m != null ? m.Portals.Count(q => q.To == 0 || q.From == 0) : p.Exits;
        var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CMapData>\n");
        sb.Append($" <name>{p.Ipl}</name>\n <parent />\n <flags value=\"{Environment.GetEnvironmentVariable("ISLA_IPLFLAGS") ?? "1"}\" />\n <contentFlags value=\"73\" />\n");
        sb.Append($" <streamingExtentsMin x=\"{F(mn[0] - 100)}\" y=\"{F(mn[1] - 100)}\" z=\"{F(mn[2] - 100)}\" />\n <streamingExtentsMax x=\"{F(mx[0] + 100)}\" y=\"{F(mx[1] + 100)}\" z=\"{F(mx[2] + 100)}\" />\n");
        sb.Append($" <entitiesExtentsMin x=\"{F(mn[0])}\" y=\"{F(mn[1])}\" z=\"{F(mn[2])}\" />\n <entitiesExtentsMax x=\"{F(mx[0])}\" y=\"{F(mx[1])}\" z=\"{F(mx[2])}\" />\n <entities>\n");
        sb.Append($"  <Item type=\"CMloInstanceDef\">\n   <archetypeName>{p.Arch}</archetypeName>\n   <flags value=\"1572864\" />\n   <guid value=\"{(uint)JenkHash.GenHash(p.Ipl) & 0x7fffffff}\" />\n");
        sb.Append($"   <position x=\"{F(p.X)}\" y=\"{F(p.Y)}\" z=\"{F(p.Z)}\" />\n   <rotation {Q(p.Yaw, false)} />\n   <scaleXY value=\"1\" />\n   <scaleZ value=\"1\" />\n");
        sb.Append("   <parentIndex value=\"-1\" />\n   <lodDist value=\"100\" />\n   <childLodDist value=\"0\" />\n   <lodLevel>LODTYPES_DEPTH_ORPHANHD</lodLevel>\n   <numChildren value=\"0\" />\n");
        sb.Append("   <priorityLevel>PRI_REQUIRED</priorityLevel>\n   <extensions />\n   <ambientOcclusionMultiplier value=\"255\" />\n   <artificialAmbientOcclusion value=\"255\" />\n   <tintValue value=\"0\" />\n");
        sb.Append($"   <groupId value=\"0\" />\n   <floorId value=\"0\" />\n   <defaultEntitySets />\n   <numExitPortals value=\"{exits}\" />\n   <MLOInstflags value=\"0\" />\n  </Item>\n </entities>\n");
        sb.Append(" <containerLods itemType=\"rage__fwContainerLodDef\" />\n <boxOccluders itemType=\"BoxOccluder\" />\n <occludeModels itemType=\"OccludeModel\" />\n");
        // Rockstar's interiors bring their props' collision in a physics dictionary named in the placement (int_office_02b_dlc...)
        sb.Append(p.Phys == null ? " <physicsDictionaries />\n" : $" <physicsDictionaries>\n  <Item>{p.Phys}</Item>\n </physicsDictionaries>\n");
        sb.Append(" <instancedData>\n  <ImapLink />\n  <PropInstanceList itemType=\"rage__fwPropInstanceListDef\" />\n  <GrassInstanceList itemType=\"rage__fwGrassInstanceListDef\" />\n </instancedData>\n");
        sb.Append(" <timeCycleModifiers itemType=\"CTimeCycleModifier\" />\n <carGenerators itemType=\"CCarGen\" />\n <LODLightsSOA>\n  <direction itemType=\"FloatXYZ\" />\n  <falloff />\n  <falloffExponent />\n  <timeAndStateFlags />\n  <hash />\n  <coneInnerAngle />\n  <coneOuterAngleOrCapExt />\n  <coronaIntensity />\n </LODLightsSOA>\n");
        sb.Append(" <DistantLODLightsSOA>\n  <position itemType=\"FloatXYZ\" />\n  <RGBI />\n  <numStreetLights value=\"0\" />\n  <category value=\"0\" />\n </DistantLODLightsSOA>\n");
        sb.Append($" <block>\n  <version value=\"0\" />\n  <flags value=\"0\" />\n  <name>{p.Ipl}</name>\n  <exportedBy>GoriOnline IslandBuilder</exportedBy>\n  <owner />\n  <time />\n </block>\n</CMapData>\n");
        return sb.ToString();
    }

    // the drawable's lights (same fields Rockstar's office light meshes use)
    static string LightsXml(Model md)
    {
        if (md.Lights.Count == 0 || Environment.GetEnvironmentVariable("ISLA_NOLIGHTS") == "1") return " <Lights />\n";
        var sb = new StringBuilder(" <Lights>\n");
        foreach (var l in md.Lights)
        {
            double tx = Math.Abs(l.DZ) > 0.9 ? 1 : 0, tz = Math.Abs(l.DZ) > 0.9 ? 0 : 1;
            sb.Append($"  <Item>\n   <Position x=\"{F(l.X)}\" y=\"{F(l.Y)}\" z=\"{F(l.Z)}\" />\n   <Colour r=\"{l.R}\" g=\"{l.G}\" b=\"{l.B}\" />\n   <Flashiness value=\"{l.Flash}\" />\n");
            sb.Append($"   <Intensity value=\"{F(l.Intensity)}\" />\n   <Flags value=\"8454144\" />\n   <BoneId value=\"0\" />\n   <Type>{(l.Point ? "Point" : "Spot")}</Type>\n   <GroupId value=\"0\" />\n");
            sb.Append($"   <TimeFlags value=\"{l.Hours}\" />\n   <Falloff value=\"{F(l.Falloff)}\" />\n   <FalloffExponent value=\"{F(l.Exp)}\" />\n");
            sb.Append("   <CullingPlaneNormal x=\"0\" y=\"0\" z=\"-1\" />\n   <CullingPlaneOffset value=\"8\" />\n   <Unknown45 value=\"0\" />\n   <Unknown46 value=\"0\" />\n");
            sb.Append("   <VolumeIntensity value=\"1\" />\n   <VolumeSizeScale value=\"1\" />\n   <VolumeOuterColour r=\"255\" g=\"255\" b=\"255\" />\n   <LightHash value=\"0\" />\n");
            sb.Append("   <VolumeOuterIntensity value=\"1\" />\n   <CoronaSize value=\"0\" />\n   <VolumeOuterExponent value=\"1\" />\n   <LightFadeDistance value=\"0\" />\n   <ShadowBlur value=\"0\" />\n");
            sb.Append("   <ShadowFadeDistance value=\"0\" />\n   <SpecularFadeDistance value=\"0\" />\n   <VolumetricFadeDistance value=\"0\" />\n   <ShadowNearClip value=\"0.01\" />\n");
            sb.Append($"   <CoronaIntensity value=\"0\" />\n   <CoronaZBias value=\"0.1\" />\n   <Direction x=\"{F(l.DX)}\" y=\"{F(l.DY)}\" z=\"{F(l.DZ)}\" />\n   <Tangent x=\"{F(tx)}\" y=\"0\" z=\"{F(tz)}\" />\n");
            sb.Append($"   <ConeInnerAngle value=\"{F(l.Inner)}\" />\n   <ConeOuterAngle value=\"{F(l.Outer)}\" />\n   <Extent x=\"1\" y=\"1\" z=\"1\" />\n   <ProjectedTextureHash />\n  </Item>\n");
        }
        return sb.Append(" </Lights>\n").ToString();
    }

    const string MLO_YTYP = "islaneon_mhc_int";
    static string InteriorYtypXml()
    {
        var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CMapTypes>\n <extensions />\n <archetypes>\n");
        foreach (var m in Mlos) sb.Append(MloXml(m));
        return sb.Append($" </archetypes>\n <name>{MLO_YTYP}</name>\n <dependencies />\n <compositeEntityTypes itemType=\"CCompositeEntityType\" />\n</CMapTypes>\n").ToString();
    }

    // the manifest, as in Rockstar's interior rpfs: each placement IPL depends on the interiors' ytyp (INTERIOR_DATA),
    // that ytyp is interior data, and each MLO has its collision file
    // main: our map rpf (our MLOs and the clones kept there); clone: the manifest of one LocalArch clone's own rpf
    static string InteriorsManifestXml(MloClone only = null)
    {
        var clones = only != null ? new List<MloClone> { only } : Clones.Where(c => !c.LocalArch).ToList();
        bool Mine(MloPlacement p) => only != null ? p.Ytyp == only.Name : !Clones.Any(c => c.LocalArch && c.Name == p.Ytyp);
        var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CPackFileMetaData>\n <MapDataGroups itemType=\"CMapDataGroup\" />\n <HDTxdBindingArray itemType=\"CHDTxdAssetBinding\" />\n");
        sb.Append(" <imapDependencies itemType=\"CImapDependency\" />\n <imapDependencies_2 itemType=\"CImapDependencies\">\n");
        foreach (var p in Placements.Where(Mine)) sb.Append($"  <Item>\n   <imapName>{p.Ipl}</imapName>\n   <manifestFlags>INTERIOR_DATA</manifestFlags>\n   <itypDepArray>\n    <Item>{p.Ytyp ?? MLO_YTYP}</Item>\n   </itypDepArray>\n  </Item>\n");
        sb.Append(" </imapDependencies_2>\n <itypDependencies_2 itemType=\"CItypDependencies\">\n");
        if (only == null) sb.Append($"  <Item>\n   <itypName>{MLO_YTYP}</itypName>\n   <manifestFlags>INTERIOR_DATA</manifestFlags>\n   <itypDepArray />\n  </Item>\n");
        foreach (var c in clones)   // Rockstar interiors under our names: they need Rockstar's ytyps (shell, props)
            sb.Append($"  <Item>\n   <itypName>{c.Name}</itypName>\n   <manifestFlags>INTERIOR_DATA</manifestFlags>\n   <itypDepArray>\n" + string.Concat(c.Deps.Concat(c.CloneDeps).Select(d => $"    <Item>{d}</Item>\n")) + "   </itypDepArray>\n  </Item>\n");
        sb.Append(" </itypDependencies_2>\n <Interiors itemType=\"CInteriorBoundsFiles\">\n");
        if (only == null) foreach (var m in Mlos) sb.Append($"  <Item>\n   <Name>{m.Name}</Name>\n   <Bounds>\n    <Item>{m.Name}</Item>\n   </Bounds>\n  </Item>\n");
        foreach (var c in clones) sb.Append($"  <Item>\n   <Name>{c.Name}</Name>\n   <Bounds>\n    <Item>{c.Name}</Item>\n   </Bounds>\n  </Item>\n");
        return sb.Append(" </Interiors>\n</CPackFileMetaData>\n").ToString();
    }
}
