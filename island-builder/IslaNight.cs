// Isla Neon at night (2026-12-24). What makes the island glow:
//  - neon lines that belong to the night map only (Kit.NightLine, hidden by day): tower crowns and edges, hotel eyebrows, roof lines;
//  - street lamps set like Rockstar's (a small hot falloff exponent and a wide soft cone, no hard white discs), along every road;
//  - palm uplights, bollards on the promenade;
//  - "LOD lights": the far copy of every lamp, so the streets stay lit from the air and from Los Santos (islaneon_lodlights /
//    islaneon_distlodlights, the same pair of maps the game has for its own lamps).
using CodeWalker.GameFiles;
using SharpDX;
using NetTopologySuite.Geometries.Prepared;

static partial class Build
{
    partial class Kit
    {
        // a glowing line on the night map, r = half thickness; points in the kit's frame
        public void NightLine(string col, IList<(double x, double y, double z)> p, double r = .08)
        {
            var t = new Model(); Tube("neon_" + col, p, r, 5, t); var w = W(p.Average(a => a.x), p.Average(a => a.y)); var n = NightAt(w.x, w.y);
            foreach (var s in t.Parts)
            {
                var d = n.Get(s.Tpl, s.Tex); int b = d.Verts.Count;
                foreach (var v in s.Verts)
                {
                    var q = W(v.X, v.Y); (double nx, double ny, double tx, double ty) = (v.NX * C - v.NY * S, v.NX * S + v.NY * C, v.TX * C - v.TY * S, v.TX * S + v.TY * C);
                    v.X = q.x - n.OX; v.Y = q.y - n.OY; v.Z += Z; v.NX = nx; v.NY = ny; v.TX = tx; v.TY = ty; d.Verts.Add(v);
                }
                d.Idx.AddRange(s.Idx.Select(i => i + b));
            }
        }
        public void NightLoop(string col, List<(double x, double y)> p, double z, double r = .08, double off = .1) { var q = Offset(p, off); q.Add(q[0]); NightLine(col, q.Select(a => (a.x, a.y, z)).ToList(), r); }
        public void NightPath(string col, List<(double x, double y)> p, double z, double r = .06, double off = .1) => NightLine(col, Offset(p, off).Select(a => (a.x, a.y, z)).ToList(), r);
        // a light that washes a wall from its foot: (nx, ny) = the wall's outward normal
        public void Wash(double x, double y, double z, double nx, double ny, string col, double fall = 22, double inten = 16, double outer = 42)
        { int n = M.Lights.Count; Lamp(x + nx * 1.1, y + ny * 1.1, z, fall, inten, col, true, -nx * .16, -ny * .16, .98, outer); M.Lights[n].Exp = 14; }
    }

    static void NightModels()
    {
        var b = new Kit("bollard", 0, 0, 0, 0, 160).Embed(); b.CPrism(Kit.Circ(0, 0, .1, 6), -.1, .92, M_CONCRETE); b.Cyl("metald", 0, 0, -.1, .72, .09, .09, 10, false); b.Cyl("neon_warm", 0, 0, .72, .86, .085, .085, 10, false); b.Cyl("metald", 0, 0, .86, .92, .1, .1, 10, true);
        b.M.Lights.Add(new Light { Z = 1.05, Point = true, R = 255, G = 190, B = 120, Intensity = 7, Falloff = 6.5, Exp = 20, Hours = NIGHT_HOURS }); Bake(new[] { b.M }, 0); Models.Add(b.M);
        foreach (var (n, r, g, bl) in new[] { ("warm", 255, 196, 128), ("pink", 255, 80, 170), ("cyan", 70, 215, 255) })
        {   // a spot in the ground beside a palm (which stands at the origin)
            var u = new Kit("uplight_" + n, 0, 0, 0, 0, 200); u.Cyl("metald", 1.1, 0, -.1, .14, .13, .13, 10, false); u.Cyl("neon_" + n, 1.1, 0, .1, .13, .1, .1, 10, true);
            u.M.Lights.Add(new Light { X = 1.1, Z = .3, DX = -.16, DZ = .987, R = r, G = g, B = bl, Intensity = 20, Falloff = 15, Exp = 16, Inner = 12, Outer = 38, Hours = NIGHT_HOURS }); Bake(new[] { u.M }, 0); Models.Add(u.M);
        }
    }
    static void Uplight(double x, double y, double z, string col, double yaw) => Ents.Add(("islaneon_uplight_" + col, WX + x, WY + y, z, yaw, 200));

    // lamps along the roads outside the city, bollards on the promenade; after the terrain is final, before the plants
    static void LightRoads()
    {
        var road = PreparedGeometryFactory.Prepare(RoadArea.Buffer(.55)); var walk = PreparedGeometryFactory.Prepare(CityWalk.Buffer(2)); var fresh = PreparedGeometryFactory.Prepare(NewWalk.Buffer(.4)); var plots = PreparedGeometryFactory.Prepare(NetTopologySuite.Operation.Union.UnaryUnionOp.Union(Pavings.Select(p => p.G).ToList()).Buffer(.8)); var put = new List<(double x, double y)>(); int n = 0;
        foreach (var r in Roads.Where(r => r.Kind == "road" && r.Name != "Central Roundabout"))
        {
            double step = r.Name == "Volcano Road" ? 58 : r.Name is "Village Road" or "Hill Lane" ? 34 : 42, len = 0; for (int k = 1; k < r.P.Count; k++) len += Hyp2(r.P[k].x - r.P[k - 1].x, r.P[k].y - r.P[k - 1].y); int side = 1;
            for (double s = 16; s < len - 6; s += step, side = -side)
                foreach (double off in new[] { 0.0, 5, -5, 9, -9 })
                {
                    var a = Along(r.Name, s + off, side, r.W / 2 + 1.1); bool kerb = fresh.Contains(Pt(a.x, a.y)); if (kerb) a = Along(r.Name, s + off, side, r.W / 2 + .62); var p = Pt(a.x, a.y); if (kerb && Crossings.Any(c => RDist(c.a, (a.x, a.y)) < 3.4 || RDist(c.b, (a.x, a.y)) < 3.4)) continue;
                    if (road.Contains(p) || walk.Contains(p) || plots.Contains(p) || put.Any(q => Hyp2(q.x - a.x, q.y - a.y) < 22)) continue;
                    if (a.y > -20 && a.x < -100 && Math.Abs((a.x - RwA.x) * -.707 + (a.y - RwA.y) * .707) < 38) break;   // nothing tall off the runway's ends
                    double z = kerb ? RZ(a.x, a.y) + .2 : SampleH(a.x, a.y); if (z < .8 || Math.Abs(z - a.z) > 1.6) continue;
                    StreetLamp(a.x, a.y, z - .05, a.yaw + 180); Trees.Add((a.x, a.y)); put.Add((a.x, a.y)); n++; break;
                }
        }
        for (int i = 0; i < 10; i++) { double a = i * Math.PI / 5 + .3, x = RBX + (RBR + 8.6) * Math.Cos(a), y = RBY + (RBR + 8.6) * Math.Sin(a); if (!road.Contains(Pt(x, y)) && WalkArea.Contains(Pt(x, y))) { StreetLamp(x, y, RZ(x, y) + .15, a * 180 / Math.PI + 270); n++; } }
        int m = 0; for (double y = -318; y < 2; y += 9) { double x = -553 - (y is > -250 and < -60 ? 3 : 0); if (!WalkArea.Contains(Pt(x, y)) || road.Contains(Pt(x, y))) continue; Ents.Add(("islaneon_bollard", WX + x, WY + y, RZ(x, y) + .15, 0, 160)); m++; }
        Console.WriteLine($"night: {n} road lamps, {m} bollards");
    }

    // ---------------------------------------------------------------- the far lights
    static IEnumerable<(string name, byte[] data)> LodLightMaps(Dictionary<string, (double[] mn, double[] mx)> size)
    {
        var by = Models.Where(m => m.Lights.Count > 0).ToDictionary(m => m.Name); var L = new List<(Vector3 p, Vector3 d, uint c, float fall, float exp, uint t, uint h, byte ci, byte co)>();
        foreach (var e in Ents)
        {
            if (!by.TryGetValue(e.arch, out var md) || !size.TryGetValue(e.arch, out var bb) || Math.Abs(e.x - WX) > 1500 || Math.Abs(e.y - WY) > 1500) continue;   // only the island
            double c = Math.Cos(e.yaw * Math.PI / 180), s = Math.Sin(e.yaw * Math.PI / 180), x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
            foreach (double x in new[] { bb.mn[0], bb.mx[0] }) foreach (double y in new[] { bb.mn[1], bb.mx[1] }) { double a = e.x + x * c - y * s, b = e.y + x * s + y * c; x0 = Math.Min(x0, a); x1 = Math.Max(x1, a); y0 = Math.Min(y0, b); y1 = Math.Max(y1, b); }
            var ints = new uint[7]; double[] v = { x0, y0, e.z + bb.mn[2], x1, y1, e.z + bb.mx[2] }; for (int i = 0; i < 6; i++) ints[i] = (uint)(int)((float)v[i] * 10f);
            for (int i = 0; i < md.Lights.Count; i++)
            {
                var l = md.Lights[i]; if (l.Falloff < 5.5) continue; ints[6] = (uint)i;   // the game puts the far one out while the lamp itself is lit: same hash
                uint inten = (uint)Math.Clamp(Math.Round(l.Intensity * 5.3125), 0, 255), type = l.Point ? 1u : 2u;
                L.Add((new((float)(e.x + l.X * c - l.Y * s), (float)(e.y + l.X * s + l.Y * c), (float)(e.z + l.Z)), new((float)(l.DX * c - l.DY * s), (float)(l.DX * s + l.DY * c), (float)l.DZ), inten << 24 | (uint)l.R << 16 | (uint)l.G << 8 | (uint)l.B,
                    (float)l.Falloff, (float)l.Exp, l.Hours & 0xFFFFFF | type << 26, YmapEntityDef.ComputeLightHash(ints), (byte)Math.Round(l.Inner * 1.4117647), (byte)Math.Round(l.Outer * 1.4117647)));
            }
        }
        L = L.OrderBy(l => l.h).ToList(); Console.WriteLine($"far lights: {L.Count}"); if (L.Count == 0) yield break;
        MetaVECTOR3 V3(Vector3 v) => new() { x = v.X, y = v.Y, z = v.Z };
        var lod = new YmapFile(); var dist = new YmapFile(); var ll = new YmapLODLights(); var dl = new YmapDistantLODLights(); dist.DistantLODLights = dl; lod.LODLights = ll; lod.Parent = dist;
        var cd = new CDistantLODLight { category = 1, numStreetLights = 0 }; dl.CDistantLODLight = cd; dl.positions = L.Select(l => V3(l.p)).ToArray(); dl.colours = L.Select(l => l.c).ToArray(); dl.Ymap = dist; dl.CalcBB();
        ll.direction = L.Select(l => V3(l.d)).ToArray(); ll.falloff = L.Select(l => l.fall).ToArray(); ll.falloffExponent = L.Select(l => l.exp).ToArray(); ll.timeAndStateFlags = L.Select(l => l.t).ToArray(); ll.hash = L.Select(l => l.h).ToArray(); ll.coneInnerAngle = L.Select(l => l.ci).ToArray(); ll.coneOuterAngleOrCapExt = L.Select(l => l.co).ToArray(); ll.coronaIntensity = L.Select(_ => (byte)0).ToArray();
        ll.Ymap = lod; ll.BuildLodLights(dl); ll.CalcBB(); ll.BuildBVH(); lod.CalcFlags(); lod.CalcExtents(); dist.CalcFlags(); dist.CalcExtents();
        foreach (var (y, n) in new[] { (dist, "islaneon_distlodlights"), (lod, "islaneon_lodlights") }) { y.Name = n; y._CMapData.name = JenkHash.GenHash(n); }
        lod._CMapData.parent = dist._CMapData.name;
        foreach (var (y, n) in new[] { (dist, "islaneon_distlodlights"), (lod, "islaneon_lodlights") })
        {
            Console.WriteLine($"  {n}: flags {y._CMapData.flags} content {y._CMapData.contentFlags} stream {y._CMapData.streamingExtentsMin} {y._CMapData.streamingExtentsMax}"); var d = y.Save();
            var back = new YmapFile(); back.Load(d); int k = back.DistantLODLights?.positions?.Length ?? back.LODLights?.direction?.Length ?? 0; if (k != L.Count) throw new Exception($"{n}: {k} of {L.Count} lights after saving"); yield return (n + ".ymap", d);
        }
    }
}
