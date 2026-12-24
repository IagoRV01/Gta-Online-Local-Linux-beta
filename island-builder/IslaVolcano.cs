// Isla Neón's volcano: a lake of moving lava in the crater (nowhere else: the user wants the flanks bare), the lookout, and the
// crash barrier along the outside of Volcano Road.
// The lava moves with a UV clip (islaneon_lava.ycd); smoke and what it does to whoever touches it: GoriOnlineNative/IslandWater.inc
// (from ISLAND_CRATER).
using System.Text;
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
static partial class Build
{
    static double LavaLake => CraterZ - 1.6;                                                       // height of the lake
    static void Lava()
    {
        // the lake: rings that heave a little, the hot heart brighter than the shore
        var lake = new Model { Name = "islaneon_lavalake", Txd = "islaneon_txd", OX = VX, OY = VY, OZ = LavaLake, Lod = 3000, Clips = "islaneon_lava", Scroll = (1 / 30.0, 1 / 30.0) }; var mt = Mt("lava"); var pt = lake.Get(mt.Tpl, mt.Tex); const int SEG = 56; double[] rr = { 0, 5, 11, 17, 23, 29, 35, CRATER * .87 };
        int LV(Part p, double x, double y, double z, double u, double v, int g) { p.Verts.Add(new V { X = x, Y = y, Z = z, NZ = 1, U0 = u, V0 = v, U1 = u, V1 = v, TX = 1, C0 = new[] { 255, g, 255, 255 } }); return p.Verts.Count - 1; }
        for (int r = 0; r < rr.Length; r++) for (int k = 0; k <= SEG; k++) { double a = k * 2 * Math.PI / SEG, x = rr[r] * Math.Cos(a), y = rr[r] * Math.Sin(a), wx = Noise(x * .06 + 7, y * .06) * 2.6, wy = Noise(x * .06 - 3, y * .06 + 5) * 2.6; LV(pt, x, y, Noise(x * .12, y * .12 + 3) * .35, (x + wx) / mt.US, (y + wy) / mt.VS, 255); }
        for (int r = 0; r + 1 < rr.Length; r++) for (int k = 0; k < SEG; k++) { int a = r * (SEG + 1) + k, b = a + SEG + 1; pt.Idx.AddRange(new[] { a, b, b + 1 }); if (r > 0) pt.Idx.AddRange(new[] { a, b + 1, a + 1 }); }
        foreach (var (x, y) in new[] { (0.0, 0.0), (22, 8), (-20, 13), (5, -24), (-14, -18) }) lake.Lights.Add(new Light { X = x, Y = y, Z = 7, R = 255, G = 96, B = 22, Point = true, Intensity = 26, Falloff = 40, Exp = 5 }); Models.Add(lake); Ents.Add((lake.Name, WX + VX, WY + VY, LavaLake, 0, 3000));
        // plates of crust adrift on it, and boulders round the shore
        var k0 = new Kit("crater", VX, VY, LavaLake, 0, 1600, 500); var rn = new Random(9); var put = new List<(double x, double y, double r)>();
        for (int it = 0; it < 600 && put.Count < 46; it++)
        {
            double a = rn.NextDouble() * 6.283, q = 6 + 31 * Math.Sqrt(rn.NextDouble()), x = q * Math.Cos(a), y = q * Math.Sin(a), r = q > 24 ? 1.6 + rn.NextDouble() * 3.4 : 1 + rn.NextDouble() * 1.8; if (put.Any(p => Hyp2(p.x - x, p.y - y) < p.r + r + .8)) continue; put.Add((x, y, r));
            int n = 6 + rn.Next(3); var pg = new List<(double x, double y)>(); double a0 = rn.NextDouble(); for (int i = 0; i < n; i++) { double b = a0 + i * 6.2832 / n, l = r * (.72 + rn.NextDouble() * .5); pg.Add((x + l * Math.Cos(b), y + l * Math.Sin(b) * .85)); } double h = .28 + rn.NextDouble() * .5; k0.Prism("lavarock", Kit.Offset(pg, .22), -.6, h * .55, true); k0.Prism("lavarock", pg, h * .5, h, true);
        }
        k0.CPrism(Kit.Circ(0, 0, CRATER * .84, 24), -2, 0, M_ROCK); k0.Done(false);
        for (int i = 0; i < 26; i++) { double a = i * .2417 + rn.NextDouble() * .1, q = CRATER * (.76 + rn.NextDouble() * .1), x = VX + q * Math.Cos(a), y = VY + q * Math.Sin(a); Plant("h4_prop_rock_lrg_" + (1 + rn.Next(12)).ToString("00"), x, y, new[] { (0, 0), (2, 0), (-2, 0), (0, 2), (0, -2) }.Min(o => SampleH(x + o.Item1, y + o.Item2)) - .2, rn.Next(360), 500); }   // on a steep wall: let into it, not hanging out

        Console.WriteLine($"lava: lake at {LavaLake:0.0}");
    }
    // for the mod
    static string LavaH()
    {
        return $"// the crater's lava lake (x, y, height, radius)\nstatic const float ISLAND_CRATER[4] = {{{F(WX + VX)}f, {F(WY + VY)}f, {F(LavaLake)}f, {F(CRATER * .74)}f}};\n";
    }

    // ---------------------------------------------------------------- the lookout
    const double LCX = LKX - 14, LCY = LKY - 6;
    // the part of the deck's round edge that has no road beside it (degrees)
    static (double a0, double a1) LookoutArc()
    {
        var road = PreparedGeometryFactory.Prepare(RoadArea.Buffer(1.3)); double best = 0, b0 = 130, b1 = 230, from = double.NaN; for (double a = 60; a <= 320; a += 1) { bool free = !road.Contains(Pt(LCX + 20.4 * Math.Cos(a * Math.PI / 180), LCY + 20.4 * Math.Sin(a * Math.PI / 180))); if (free && double.IsNaN(from)) from = a; if ((!free || a >= 320) && !double.IsNaN(from)) { if (a - 1 - from > best) { best = a - 1 - from; b0 = from; b1 = a - 1; } from = double.NaN; } } return (b0, b1);
    }
    static List<(double x, double y)> LookoutPath(double r, int n) { var (a0, a1) = LookoutArc(); return Enumerable.Range(0, n).Select(i => { double a = Lerp(a0 + 14, a1 - 14, i / (n - 1.0)) * Math.PI / 180; return (LCX + r * Math.Cos(a), LCY + r * Math.Sin(a)); }).ToList(); }
    static void Lookout()
    {
        double z = LookoutZ; var (a0, a1) = LookoutArc(); var k = new Kit("lookout", LCX, LCY, z, 0, 900); (double x, double y) At(double a, double r) => (r * Math.Cos(a * Math.PI / 180), r * Math.Sin(a * Math.PI / 180));
        var deck = PolyG(Enumerable.Range(0, 41).Select(i => { var p = At(Lerp(a0, a1, i / 40.0), 21); return (LCX + p.x, LCY + p.y); }).Append((LCX + 6, LCY + 2))).Buffer(0).Union(DiscG(LCX, LCY, 12)).Difference(RoadArea.Buffer(.05)); Pave(Round(deck, 1), "cobble", .15, true, Flat_(z + .12));
        // a low stone wall with a steel rail on it, along the drop only and never across the road
        int n = 30; var o = Enumerable.Range(0, n + 1).Select(i => At(Lerp(a0 + 1, a1 - 1, i / (double)n), 20.5)).ToList(); var q = Enumerable.Range(0, n + 1).Select(i => At(Lerp(a0 + 1, a1 - 1, i / (double)n), 20.05)).ToList();
        k.Path(k.M, "cobble", o, -.4, .72); k.Path(k.M, "cobble", q.AsEnumerable().Reverse().ToList(), .05, .72); for (int i = 0; i < n; i++) { k.Quad4("limestone", (q[i].x * .997, q[i].y * .997, .78), (o[i].x * 1.003, o[i].y * 1.003, .78), (o[i + 1].x * 1.003, o[i + 1].y * 1.003, .78), (q[i + 1].x * .997, q[i + 1].y * .997, .78), false, k.M); k.Quad4("limestone", (q[i + 1].x * .997, q[i + 1].y * .997, .7), (q[i].x * .997, q[i].y * .997, .7), (q[i].x * .997, q[i].y * .997, .78), (q[i + 1].x * .997, q[i + 1].y * .997, .78), false, k.M); k.Quad4("limestone", (o[i].x * 1.003, o[i].y * 1.003, .7), (o[i + 1].x * 1.003, o[i + 1].y * 1.003, .7), (o[i + 1].x * 1.003, o[i + 1].y * 1.003, .78), (o[i].x * 1.003, o[i].y * 1.003, .78), false, k.M); foreach (var (a, b) in new[] { (o[i], o[i + 1]), (q[i + 1], q[i]) }) k.CTri(new[] { (a.x, a.y, -.4), (b.x, b.y, -.4), (b.x, b.y, 1.25), (a.x, a.y, 1.25) }, M_CONCRETE); }
        foreach (int e in new[] { 0, n }) { var a = e == 0 ? q[0] : o[n]; var b = e == 0 ? o[0] : q[n]; k.Quad4("cobble", (a.x, a.y, -.4), (b.x, b.y, -.4), (b.x, b.y, .78), (a.x, a.y, .78), true, k.M, true); }
        k.Rail(Enumerable.Range(0, n + 1).Select(i => At(Lerp(a0 + 1.4, a1 - 1.4, i / (double)n), 20.27)).ToList(), .78, .46, "cable", "steel", null, false);
        foreach (double t in new[] { .12, .36, .62, .86 }) { double a = Lerp(a0, a1, t); var p = At(a, 19.1); k.Prop("prop_telescope_01", p.x, p.y, .12, a + 90, 90);   /* the lens (-y) to the view */ } foreach (double t in new[] { .24, .49, .74 }) { double a = Lerp(a0, a1, t); var p = At(a, 15.6); k.Prop("prop_bench_09", p.x, p.y, .12, a + 90, 90); } k.Done();
        // the board, at the deck's back, facing whoever arrives
        { double a = (a0 + a1) / 2 + 34; var p = At(a, 18.2); var s = new Kit("looksign", LCX + p.x, LCY + p.y, z + .12, a + 90, 500); s.Sign(15, 0, 0, 1.5, 5); foreach (int e in new[] { -1, 1 }) s.Box("slatd", e * 2.6 - .1, -.02, 0, e * 2.6 + .1, .18, 3.9, "SNEWT", true); s.Done(false); }
    }

    // ---------------------------------------------------------------- the crash barrier: steel beam on posts, on the side where the ground falls away
    static void Barriers()
    {
        var road = PreparedGeometryFactory.Prepare(RoadArea.Buffer(.35)); var deck = PreparedGeometryFactory.Prepare(DiscG(LCX, LCY, 24)); var walk = PreparedGeometryFactory.Prepare(WalkArea.Buffer(.4)); int m = 0; double len = 0, top = 0;
        foreach (var name in new[] { "Volcano Road", "Coast Road" }) foreach (int side in new[] { 1, -1 })
        {
            var r = Roads.First(q => q.Name == name); var ln = OffsetLine(r, side, r.W / 2 + .75).ToList(); var run = new List<(double x, double y, double nx, double ny)>(); double hold = -1;
            void Flush()
            {
                if (run.Count >= 5) for (int c0 = 0; c0 < run.Count - 1; c0 += 14)
                {
                    var p = run.GetRange(c0, Math.Min(15, run.Count - c0)); double ox = p[p.Count / 2].x, oy = p[p.Count / 2].y, oz = RZ(ox, oy); var k = new Kit("barrier" + m++, ox, oy, oz, 0, 500, 160); double Z(int i) => RZ(p[i].x, p[i].y) - oz - ((c0 == 0 && i == 0) || (c0 + i == run.Count - 1) ? .5 : 0);     // both ends dip to the ground
                    for (int i = 0; i < p.Count; i++) { var a = p[i]; if (Z(i) > RZ(a.x, a.y) - oz - .1) { double x = a.x - ox + a.nx * .13, y = a.y - oy + a.ny * .13, z = Z(i); k.Prism("metalg", new() { (x - .06, y - .06), (x + .06, y - .06), (x + .06, y + .06), (x - .06, y + .06) }, z - .6, z + .78, true); } }
                    // the beam's profile: two ridges towards the road
                    double[] zz = { .42, .47, .54, .585, .63, .70, .75 }, oo = { .05, -.03, -.03, .03, -.03, -.03, .05 };
                    for (int i = 1; i < p.Count; i++) { var a = p[i - 1]; var b = p[i]; double za = Z(i - 1), zb = Z(i); (double, double, double) Q((double x, double y, double nx, double ny) v, double e, double z) => (v.x - ox + v.nx * e, v.y - oy + v.ny * e, z); for (int j = 0; j < 6; j++) { var A = Q(a, oo[j], za + zz[j]); var B = Q(b, oo[j], zb + zz[j]); var C = Q(b, oo[j + 1], zb + zz[j + 1]); var D = Q(a, oo[j + 1], za + zz[j + 1]); if (side > 0) k.Quad4("steel", A, B, C, D, false, k.M, true); else k.Quad4("steel", B, A, D, C, false, k.M, true); }
                        k.CTri(new[] { Q(a, 0, za - .4), Q(b, 0, zb - .4), Q(b, 0, zb + .85), Q(a, 0, za + .85) }, M_CONCRETE); k.CTri(new[] { Q(b, 0, zb - .4), Q(a, 0, za - .4), Q(a, 0, za + .85), Q(b, 0, zb + .85) }, M_CONCRETE); len += Hyp2(b.x - a.x, b.y - a.y); if (i % 3 == 0) k.Box("neon_amber", b.x - ox - b.nx * .05 - .03, b.y - oy - b.ny * .05 - .03, zb + .55, b.x - ox - b.nx * .05 + .03, b.y - oy - b.ny * .05 + .03, zb + .61, "SNEWT", false, k.D); }
                    k.Done(false);
                }
                run.Clear();
            }
            foreach (var q in ln)
            {
                double z = RZ(q.x, q.y), drop = z - Math.Min(Math.Min(SampleH(q.x + q.nx * 9, q.y + q.ny * 9), SampleH(q.x + q.nx * 14, q.y + q.ny * 14) + .5), SampleH(q.x + q.nx * 20, q.y + q.ny * 20) + 1.5); top = Math.Max(top, drop); if (drop > 1.3) hold = q.s + 14; bool ok = q.s < hold && q.s > 14 && q.s < ln[^1].s - 8 && !road.Contains(Pt(q.x, q.y)) && !deck.Contains(Pt(q.x, q.y)) && !walk.Contains(Pt(q.x, q.y));
                if (name == "Coast Road" && (q.x < -100 && q.y < 60 || Math.Abs((q.x - RwA.x) * -.707 + (q.y - RwA.y) * .707) < 60 && q.x < -60)) ok = false; if (!ok) { Flush(); continue; } run.Add((q.x, q.y, q.nx, q.ny));
            }
            Flush();
        }
        Console.WriteLine($"crash barrier: {len:0} m in {m} pieces, steepest {top:0.0}");
    }

    // ---------------------------------------------------------------- the UV clips of the models that move (Model.Scroll, repeats per second)
    // "<archetype>_uv_0": 30 s at 30 fps, track 17 = globalAnimUV0 (u' = u + du t), track 18 = globalAnimUV1 (v' = v + dv t), a whole number of repeats
    static string YcdXml(IEnumerable<Model> models)
    {
        const int frames = 901; const double secs = 30; string Ramp(double rate) { double end = Math.Round(rate * secs); if (end == 0) return null; var sb = new StringBuilder(); for (int k = 0; k < frames; k++) sb.Append(F(end * k / (frames - 1))).Append(k % 10 == 9 ? "\n" : " "); return $"        <Item>\n         <Type value=\"QuantizeFloat\" />\n         <Quantum value=\"{(Math.Abs(end) / 1048575).ToString("0.000000000E+00", IC)}\" />\n         <Offset value=\"{F(Math.Min(0, end))}\" />\n         <Values>\n{sb}\n         </Values>\n        </Item>\n"; }
        string Row(double a, double b, double rate) { string r = Ramp(rate); if (r == null) return $"      <Item>\n       <Channels>\n        <Item>\n         <Type value=\"StaticVector3\" />\n         <Value x=\"{F(a)}\" y=\"{F(b)}\" z=\"0\" />\n        </Item>\n       </Channels>\n      </Item>\n"; return $"      <Item>\n       <Channels>\n        <Item>\n         <Type value=\"StaticFloat\" />\n         <Value value=\"{F(a)}\" />\n        </Item>\n        <Item>\n         <Type value=\"StaticFloat\" />\n         <Value value=\"{F(b)}\" />\n        </Item>\n" + r + "       </Channels>\n      </Item>\n"; }
        var c = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<ClipDictionary>\n <Clips>\n"); var an = new StringBuilder(" <Animations>\n");
        foreach (var md in models)
        {
            string name = md.Name + "_uv_0"; c.Append($"  <Item>\n   <Hash>{name}</Hash>\n   <Name>pack:/{name}.clip</Name>\n   <Type value=\"Animation\" />\n   <Unknown30 value=\"1\" />\n   <Tags />\n   <Properties />\n   <AnimationHash>{name}</AnimationHash>\n   <StartTime value=\"0\" />\n   <EndTime value=\"{F(secs)}\" />\n   <Rate value=\"1\" />\n  </Item>\n");
            an.Append($"  <Item>\n   <Hash>{name}</Hash>\n   <Unknown10 value=\"1\" />\n   <FrameCount value=\"{frames}\" />\n   <SequenceFrameLimit value=\"{frames + 10}\" />\n   <Duration value=\"{F(secs)}\" />\n   <Unknown1C>hash_6B002400</Unknown1C>\n   <BoneIds>\n    <Item>\n     <BoneId value=\"0\" />\n     <Track value=\"17\" />\n     <Unk0 value=\"0\" />\n    </Item>\n    <Item>\n     <BoneId value=\"0\" />\n     <Track value=\"18\" />\n     <Unk0 value=\"0\" />\n    </Item>\n   </BoneIds>\n   <Sequences>\n    <Item>\n     <Hash>hash_168BA64D</Hash>\n     <FrameCount value=\"{frames}\" />\n     <SequenceData>\n");
            an.Append(Row(1, 0, md.Scroll.du)).Append(Row(0, 1, md.Scroll.dv)).Append("     </SequenceData>\n    </Item>\n   </Sequences>\n  </Item>\n");
        }
        return c.Append(" </Clips>\n").Append(an).Append(" </Animations>\n</ClipDictionary>\n").ToString();
    }
}
