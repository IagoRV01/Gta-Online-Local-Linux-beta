// Isla Neón's airport (second layout, 2026-12): runway, a taxiway of its own well clear of the parked planes, seven stands with
// room for big wings, a terminal with two piers, hangars, tower, fire station, fuel farm, fence and everything that is painted.
// Places are given along the runway: Apron(s, o) = s metres north-east, o metres from the taxi side towards the terminal.
//   o  -58 runway centre | -27 taxiway | -18..31 apron (planes stand at o = 11, noses towards the terminal) | 31.6 the terminal's face
using NetTopologySuite.Geometries;
using NetTopologySuite.Operation.Union;
static partial class Build
{
    const double TAXI = -27, STAND = 11, RWYO = -57.98;                         // offsets o of the taxiway's centre line, the planes, the runway's centre line
    static readonly double[] Stands = { -92, -54, -20, 14, 48, 82, 116 };       // the first one is the big one; the last three stay free for the planes that come and go
    static void PlanAirport(Action<string, string, double, bool, (double, double)[]> R)
    {
        R("runway", "Airstrip", 32, false, new[] { RwA, RwB });
        R("runway", "Taxiway", 17, false, new[] { Apron(-222, RWYO), Apron(-222, TAXI), Apron(250, TAXI), Apron(250, RWYO) });
        R("runway", "Taxiway link", 16, false, new[] { Apron(12, RWYO), Apron(40, TAXI) });      // the way off after landing
        R("runway", "Taxiway link 2", 16, false, new[] { Apron(-84, RWYO), Apron(-112, TAXI) });
    }
    static Geometry AirBox(double s0, double o0, double s1, double o1, double r = 0) { var c = Apron((s0 + s1) / 2, (o0 + o1) / 2); return RectR(c.x, c.y, Math.Abs(s1 - s0), Math.Abs(o1 - o0), 45, r); }
    static Geometry AirGround;
    static void AirSurfaces(List<Geometry> rw)
    {
        double z(double x, double y) => RunwayZ + 0.02; var strip = LineG(new[] { RwA, RwB }, 33, false);
        var air = AirGround = Fillet(UnaryUnionOp.Union(rw.Append(AirBox(-190, -19, 142, 31.4)).Append(RectR(-408, 150, 66, 60, 45, 3)).ToList()), 11);
        var taxi = Fillet(UnaryUnionOp.Union(Roads.Where(r => r.Name.StartsWith("Taxi")).Select(r => LineG(r.P, r.W, false)).ToList()), 11).Difference(strip);
        Surface(air.Difference(strip).Difference(taxi), "apron", z, 12, "air", 2500, M_CONCRETE, 45); Surface(taxi.Intersection(air), "asphalt", z, 12, "air", 2500, M_TARMAC, 45); Surface(strip, "asphalt", z, 12, "air", 2500, M_TARMAC, 45); Rim(air, "apron", z, 0.4, "air", 2500, false);
        BuiltList.Add(air.Buffer(8));
    }
    static void AirPaint(string mat, double w, double dash, double gap, double lift, params (double s, double o)[] p) => Paint(mat, p.Select(q => Apron(q.s, q.o)), w, dash: dash, gap: gap, z: lift, zf: (_, _) => RunwayZ + .02);
    // figures as strokes, h high, read by somebody who looks along (us, uo); centred on (s, o)
    static void AirText(string mat, string text, double s, double o, double us, double uo, double h, double w, double lift)
    {
        string[] seg = { "abcdef", "bc", "abged", "abgcd", "fgbc", "afgcd", "afgedc", "abc", "abcdefg", "abcdfg" }; double rs = uo, ro = -us, wd = h * .52, adv = wd * 1.5, x0 = -(text.Length - 1) * adv / 2;      // right of the reader, in (s, o)
        if (us == 0 && uo == 1) { rs = -1; ro = 0; } else if (us == 0 && uo == -1) { rs = 1; ro = 0; } else if (us == 1) { rs = 0; ro = 1; } else { rs = 0; ro = -1; }
        for (int i = 0; i < text.Length; i++)
        {
            (double, double) P(double x, double y) => (s + rs * (x0 + i * adv + x * wd / 2) + us * y * h / 2, o + ro * (x0 + i * adv + x * wd / 2) + uo * y * h / 2);
            if (text[i] == 'A') { AirPaint(mat, w, 0, 0, lift, P(-1, -1), P(-1, .6), P(-.6, 1), P(.6, 1), P(1, .6), P(1, -1)); AirPaint(mat, w, 0, 0, lift, P(-1, 0), P(1, 0)); continue; }
            foreach (char c in seg[text[i] - '0']) { var (a, b) = c switch { 'a' => (P(-1, 1), P(1, 1)), 'b' => (P(1, 1), P(1, 0)), 'c' => (P(1, 0), P(1, -1)), 'd' => (P(1, -1), P(-1, -1)), 'e' => (P(-1, -1), P(-1, 0)), 'f' => (P(-1, 0), P(-1, 1)), _ => (P(-1, 0), P(1, 0)) }; AirPaint(mat, w, 0, 0, lift, a, b); }
        }
    }
    static void AirMarkings()
    {
        // runway: centre line, threshold bars, numbers, aiming points, edges
        double L = RDist(RwA, RwB), s0 = -236.2; (double s, double o) At(double t, double o) => (s0 + t, RWYO + o);
        for (double s = 74; s < L - 84; s += 36) AirPaint("paintw", .7, 0, 0, .036, At(s, 0), At(s + 20, 0));
        foreach (double e in new[] { 8.0, L - 30 }) for (int k = 0; k < 8; k++) AirPaint("paintw", .8, 0, 0, .036, At(e, 3 + k * 1.55 - (k > 3 ? 21.8 : 0)), At(e + 22, 3 + k * 1.55 - (k > 3 ? 21.8 : 0)));
        foreach (double o in new[] { -15.5, 15.5 }) AirPaint("paintw", .5, 0, 0, .036, At(4, o), At(L - 4, o)); foreach (double e in new[] { 92.0, L - 114 }) foreach (double o in new[] { -6.0, 6 }) AirPaint("paintw", 2.4, 0, 0, .036, At(e, o), At(e + 22, o));
        AirText("paintw", "31", s0 + 47, RWYO, 1, 0, 12, 1.1, .062); AirText("paintw", "13", s0 + L - 47, RWYO, -1, 0, 12, 1.1, .062);
        // taxiways: centre line, double edges where there is grass beside them, holding lines
        AirPaint("painty", .25, 0, 0, .036, (-222, RWYO + 18), (-222, TAXI - 10), (-219, TAXI - 3), (-212, TAXI), (240, TAXI), (247, TAXI - 3), (250, TAXI - 10), (250, RWYO + 18)); foreach (var (a, b) in new[] { (12.0, 40.0), (-84, -112) }) { double d = Math.Sign(b - a); AirPaint("painty", .25, 0, 0, .036, (Lerp(a, b, .56), Lerp(RWYO, TAXI, .56)), (Lerp(a, b, .9), Lerp(RWYO, TAXI, .9)), (b + d * 5, TAXI)); }
        void Hold(double s, double o, double ts, double to) { double l = Hyp2(ts, to); ts /= l; to /= l; foreach (var (q, dash) in new[] { (0.0, 0.0), (.45, 0), (.9, .9), (1.35, .9) }) AirPaint("painty", .2, dash, dash, .036, (s - to * 7.6 - ts * q, o + ts * 7.6 - to * q), (s + to * 7.6 - ts * q, o - ts * 7.6 - to * q)); }
        Hold(-222, RWYO + 21.5, 0, -1); Hold(250, RWYO + 21.5, 0, -1); Hold(Lerp(12, 40, .72), Lerp(RWYO, TAXI, .72), -28, RWYO - TAXI); Hold(Lerp(-84, -112, .72), Lerp(RWYO, TAXI, .72), 28, RWYO - TAXI);
        foreach (double e in new[] { 8.05, 8.4 }) { AirPaint("painty", .16, 0, 0, .036, (-206, TAXI + e), (-184, TAXI + e)); AirPaint("painty", .16, 0, 0, .036, (146, TAXI + e), (234, TAXI + e)); foreach (var (a, b) in new[] { (-208.0, -128.0), (-93, 14), (58, 236) }) AirPaint("painty", .16, 0, 0, .036, (a, TAXI - e), (b, TAXI - e)); }
        // the taxiway's border on the apron side: nothing parks beyond this line
        AirPaint("paintw", .2, 0, 0, .036, (-182, -17.4), (142, -17.4)); AirPaint("paintr", .3, 0, 0, .036, (-182, -16.9), (142, -16.9));
        // the stands: lead-in line, stop bar, wing box, number
        for (int i = 0; i < Stands.Length; i++)
        {
            double s = Stands[i], hw = i == 0 ? 17.5 : 14.5, stop = i == 0 ? 24 : 21; AirPaint("painty", .22, 0, 0, .05, (s - 9, TAXI), (s - 3.5, TAXI + 2), (s, TAXI + 8), (s, stop)); AirPaint("painty", .22, 0, 0, .05, (s + 9, TAXI), (s + 3.5, TAXI + 2), (s, TAXI + 8)); AirPaint("painty", .35, 0, 0, .05, (s - 2, stop), (s + 2, stop));
            AirPaint("paintr", .16, 0, 0, .036, (s - hw, -9), (s - hw, 17), (s - 6, 25), (s + 6, 25), (s + hw, 17), (s + hw, -9)); AirText("painty", "A" + (i + 1), s + 4.2, -6, 0, 1, 3, .34, .062);
        }
        // the service road between the noses and the terminal, its crossing to the gate; where the equipment is kept
        foreach (double o in new[] { 26.2, 30.6 }) AirPaint("paintw", .14, 0, 0, .036, (-112, o), (140, o)); AirPaint("paintw", .12, 2, 2.5, .036, (-112, 28.4), (140, 28.4));
        for (int i = 1; i < Stands.Length; i++) { double m = (Stands[i] + Stands[i - 1]) / 2; AirPaint("paintw", .12, 0, 0, .036, (m - 2, 15), (m + 2, 15), (m + 2, 25.4), (m - 2, 25.4), (m - 2, 15)); }
    }

    static void Airport()
    {
        double z = RunwayZ; const double TS = 0, TO = 51.6;      // the terminal's kit: x = s, y = 51.6 - o
        var landside = AirBox(-75, 31.4, 75, 59, 1.5); Pave(landside, "pavel", .1, true, Flat_(z + .12));
        var tp = Apron(TS, TO); var k = new Kit("terminal", tp.x, tp.y, z + .1, 45, 1600); const double X = 32, d = 20; double Roof(double u) => 8.6 + 1.7 * Math.Cos(u / X * 2.2);     // underside of the roof
        k.Curtain(Kit.Rec(-X, 0, X, d), 0, 1, 6.6, "office", "metald", .4, 3.2, "metalw", .16, 0, 4);
        // the band of glass between the walls and the curved roof, all the way round
        int n = 26; for (int i = 0; i < n; i++)
        {
            double u0 = Lerp(-X, X, i / (double)n), u1 = Lerp(-X, X, (i + 1) / (double)n); k.Quad4("glass_blue", (u0, 0, 6.6), (u1, 0, 6.6), (u1, 0, Roof(u1) + .02), (u0, 0, Roof(u0) + .02)); k.Quad4("glass_blue", (u1, d, 6.6), (u0, d, 6.6), (u0, d, Roof(u0) + .02), (u1, d, Roof(u1) + .02));
            if (i % 2 == 0) foreach (double y in new[] { -.04, d + .04 }) k.Tube("metalw", new[] { (u0, y, 6.6), (u0, y, Roof(u0)) }, .05, 5, k.M);
        }
        for (int i = 0; i < 6; i++) { double v0 = d * i / 6, v1 = d * (i + 1) / 6, h = Roof(X) + .02; k.Quad4("glass_blue", (X, v0, 6.6), (X, v1, 6.6), (X, v1, h), (X, v0, h)); k.Quad4("glass_blue", (-X, v1, 6.6), (-X, v0, 6.6), (-X, v0, h), (-X, v1, h)); foreach (int s in new[] { -1, 1 }) k.Tube("metalw", new[] { (s * (X + .04), v0, 6.6), (s * (X + .04), v0, h) }, .05, 5, k.M); }
        n = 24; for (int i = 0; i < n; i++)
        {
            double u0 = -X - 3 + (2 * X + 6) * i / n, u1 = -X - 3 + (2 * X + 6) * (i + 1) / n, a = Roof(u0) + .5, b = Roof(u1) + .5; k.Quad4("roofseam", (u0, -5, a), (u1, -5, b), (u1, d + 4, b), (u0, d + 4, a), true); k.Quad4("slat", (u0, d + 4, a - .5), (u1, d + 4, b - .5), (u1, -5, b - .5), (u0, -5, a - .5)); k.Quad4("metalw", (u0, -5, a - .5), (u1, -5, b - .5), (u1, -5, b), (u0, -5, a)); k.Quad4("metalw", (u1, d + 4, b - .5), (u0, d + 4, a - .5), (u0, d + 4, a), (u1, d + 4, b));
        }
        foreach (int s in new[] { -1, 1 }) { double u = s * (X + 3), b = Roof(u), a = b + .5; if (s > 0) k.Quad4("metalw", (u, -5, b), (u, d + 4, b), (u, d + 4, a), (u, -5, a)); else k.Quad4("metalw", (u, d + 4, b), (u, -5, b), (u, -5, a), (u, d + 4, a)); }
        for (double u = -X + 2; u < X; u += 10) foreach (double y in new[] { -4.2, d + 3.2 }) k.Tube("metalw", new[] { (u, y, -.1), (u, y, Roof(u) + .1) }, .2, 10, k.M); k.CPrism(Kit.Rec(-X, 0, X, d), 0, 7, M_CONCRETE); k.Sign(30, -12, -5.1, 7.2, 10); k.Sign(24, 14, -5.1, 7.2, 9);
        foreach (double u in new[] { -20.0, 0, 20 }) { k.Box("metald", u - 2.6, -1.5, 0, u - 2.35, 0, 3, "SNEW", true); k.Box("metald", u + 2.35, -1.5, 0, u + 2.6, 0, 3, "SNEW", true); k.Box("metald", u - 2.6, -1.5, 3, u + 2.6, 0, 3.25, "SEWTB"); k.Quad4("glass_dark", (u - 2.35, -.7, 0), (u + 2.35, -.7, 0), (u + 2.35, -.7, 3), (u - 2.35, -.7, 3)); k.Box("neon_white", u - 2.3, -1.53, 3.08, u + 2.3, -1.5, 3.16, "S", false, k.D); }
        // the two piers: a glazed gallery over a base, a flat roof with its machines
        foreach (int s in new[] { -1, 1 })
        {
            double a = s > 0 ? X : -74, b = s > 0 ? 74 : -X, y0 = 9, y1 = 20; k.Wall("plaster_white", a, y0, b, y0, 0, 5.4, Kit.Bays(b - a, 6, new[] { 0.0 }, 4.6, .6, 3.6, "office", 3, 2, "metalw", null, null, .25)); k.Wall("metalw", b, y1, a, y1, 0, 5.4, Kit.Bays(b - a, 6, new[] { 0.0 }, 5.2, .9, 3.6, "office", 4, 2, "metald", null, null, .3));
            if (s > 0) k.Wall("plaster_white", b, y0, b, y1, 0, 5.4, Kit.Bays(y1 - y0, 5, new[] { 0.0 }, 3.6, .9, 3.4, "office", 3, 2, "metalw", null, null, .25)); else k.Wall("plaster_white", a, y1, a, y0, 0, 5.4, Kit.Bays(y1 - y0, 5, new[] { 0.0 }, 3.6, .9, 3.4, "office", 3, 2, "metalw", null, null, .25));
            k.FlatRoof(Kit.Rec(a, y0, b, y1), 5.4, .6, "metalw", "metald", "roofg", 4, false); k.CPrism(Kit.Rec(a, y0, b, y1), 0, 5.9, M_CONCRETE); k.Strip("neon_cyan", new[] { (a, y1 + .05, 5.25), (b, y1 + .05, 5.25) }, .05);
            // a boarding bridge folded back between two stands
            double u = s > 0 ? 31.0 : -37.0; k.Cyl("metalw", u, 22.4, -.1, 3, .5, .42, 14, false, true); k.Cyl("metalw", u, 22.4, 3, 6, 2.1, 2.1, 20, true, false, null, true); k.Box("metalw", u - 1.5, 19.9, 3.2, u + 1.5, 22, 5.8, "EWTB");
            k.Prism("metalw", new() { (u - 1.35, 24), (u + 1.35, 24), (u + 1.35, 29.5), (u - 1.35, 29.5) }, 3.1, 5.7, true, true); foreach (int q in new[] { -1, 1 }) k.Box("glass_blue", q > 0 ? u + 1.35 : u - 1.4, 24.6, 4, q > 0 ? u + 1.4 : u - 1.35, 29, 5.2, q > 0 ? "E" : "W"); k.Prism("black", new() { (u - 1.6, 29.5), (u + 1.6, 29.5), (u + 1.6, 30.4), (u - 1.6, 30.4) }, 2.95, 5.85, true, true);
            foreach (int q in new[] { -1, 1 }) { k.Box("metald", u + q * 1.5 - .12, 27, .5, u + q * 1.5 + .12, 27.3, 3.2, "SNEW"); k.Cyl("black", u + q * 1.5, 27.15, 0, .9, .42, .42, 12, true); } k.CBox(u - 1.8, 26.6, 0, u + 1.8, 27.7, 3.1); k.CBox(u - 1.6, 20, 3, u + 1.6, 30.4, 5.9); k.Lamp(u, 27, 2.9, 9, 5, "cool");
        }
        foreach (double u in new[] { -60.0, -45, -24, -8, 8, 24, 45, 60 }) { k.Lamp(u, Math.Abs(u) > X ? 7.5 : -3, Math.Abs(u) > X ? 4.6 : 6.4, 12, 6, "cool"); k.Lamp(u, d + 2, Math.Abs(u) > X ? 5 : 6.4, 13, 7, "cool"); } k.Done();
        foreach (int s in new[] { 0, 1 }) { var h = new Kit("hangar" + s, -387 + (s * 2 - 1) * 12.4, 129 + (s * 2 - 1) * 12.4, z + .03, -135, 1500); double r = 15; var arc = new List<(double x, double y)>(); for (int i = 0; i <= 14; i++) { double a = Math.PI * i / 14; arc.Add((r * Math.Cos(a), 2.5 + 8.5 * Math.Sin(a))); } for (int i = 0; i < 14; i++) { var a = arc[i]; var b = arc[i + 1]; h.Quad4("roofseamg", (a.x, 0, a.y), (a.x, 26, a.y), (b.x, 26, b.y), (b.x, 0, b.y), true); h.Quad4("metalw", (b.x * .985, 0, b.y - .12), (b.x * .985, 26, b.y - .12), (a.x * .985, 26, a.y - .12), (a.x * .985, 0, a.y - .12)); h.Quad4("metalw", (b.x, 26, 0), (b.x, 26, b.y), (a.x, 26, a.y), (a.x, 26, 0), true, null, true); h.Quad4("metald", (b.x * .985, .02, b.y - .14), (b.x, .02, b.y), (a.x, .02, a.y), (a.x * .985, .02, a.y - .14), false, null, true); } foreach (int q in new[] { -1, 1 }) { h.Box("concrete", q * r - (q > 0 ? .4 : -.03), .03, 0, q * r + (q < 0 ? .4 : -.03), 25.96, 2.6, "SNEWT", true); } h.Box("microd", -r + .06, 0, -.4, r - .06, 25.95, .07, "SNEWT"); for (int i = 0; i < 4; i++) { double cx = -9 + i * 6; h.Box("neon_cool", cx - 1.2, 8, 9.6, cx + 1.2, 8.3, 9.66, "SNEWB", false, h.D); } h.Lamp(0, 8, 8.8, 20, 12, "cool"); h.Lamp(0, 19, 8.8, 20, 12, "cool"); foreach (var (a, x, y, yw) in new[] { ("prop_toolchest_05", -12.6, 24.5, 180.0), ("prop_air_propeller01", 12.4, 24, 180), ("prop_air_woodsteps", 12.6, 16, 90), ("prop_barrel_02a", -13.4, 20, 0), ("prop_barrel_02a", -13.2, 19, 40) }) h.Prop(a, x, y, .07, yw, 90); h.Done(); BuiltList.Add(RectR(-395 + s * 24 + 2, 112 + s * 24, 34, 30, 45)); }
        var t = new Kit("atc", -168, 372, z, 20, 2500); t.Prism("concrete", Kit.Circ(0, 0, 4, 8), -.5, 22, true, false, true); t.Box("plaster_white", -9, -6, -.5, 9, 6, 4, "SNEWT", true); for (int i = 0; i < 3; i++) t.Glass("office", (-8 + i * 5.6, -6.02), 1, 0, 0, -1, 1, 4.6, 2.2); t.Prism("plaster_white", Kit.Circ(0, 0, 6, 16), 22, 22.8, true, true, true); t.Rail(Closed2(Kit.Circ(0, 0, 5.8, 16)), 22.8, 1, "bars", "metalw", t.M); var lo = Kit.Circ(0, 0, 4.3, 12); var hi = Kit.Circ(0, 0, 5.2, 12); for (int i = 0; i < 12; i++) { var a = lo[i]; var b = lo[(i + 1) % 12]; var c = hi[(i + 1) % 12]; var e = hi[i]; t.Quad4("glass_dark", (a.x, a.y, 22.8), (b.x, b.y, 22.8), (c.x, c.y, 26.4), (e.x, e.y, 26.4)); t.Tube("metalw", new[] { (a.x, a.y, 22.8), (e.x, e.y, 26.4) }, .09, 5, t.M); } t.Prism("plaster_white", Kit.Circ(0, 0, 5.9, 16), 26.4, 27.2, true, true); t.NeonLoop("neon_cyan", Kit.Circ(0, 0, 5.9, 16), 26.8, .06); t.Mast(0, 0, 27.2, 9); t.Prop("prop_satdish_l_01", 3, 1, 27.2, 40, 300); t.Done(); BuiltList.Add(DiscG(-168, 372, 13));
        // fire station at the south-west end, fuel farm and the vehicles' gate at the other
        var fp = Apron(-104, 52); var f = new Kit("arff", fp.x, fp.y, z + .02, 45, 900); f.Wall("plaster_coral", 11, 18, -11, 18, 0, 5.2, new[] { new Kit.Win { U0 = 1.5, U1 = 6.6, Z0 = .02, Z1 = 4.2, Kind = "door", Frame = "metald" }, new Kit.Win { U0 = 8.4, U1 = 13.5, Z0 = .02, Z1 = 4.2, Kind = "door", Frame = "metald" }, new Kit.Win { U0 = 15.4, U1 = 20.5, Z0 = .02, Z1 = 4.2, Kind = "door", Frame = "metald" } }); f.Wall("plaster_white", -11, 5, 11, 5, 0, 5.2, Kit.Bays(22, 4.4, new[] { 0.0 }, 2, 1.4, 1.6, "office", 2, 1, "metalw", null, null, .2)); f.Wall("plaster_white", 11, 5, 11, 18, 0, 5.2, Kit.Bays(13, 4.3, new[] { 0.0 }, 2, 1.4, 1.6, "office", 2, 1, "metalw", null, null, .2)); f.Wall("plaster_white", -11, 18, -11, 5, 0, 5.2); f.FlatRoof(Kit.Rec(-11, 5, 11, 18), 5.2, .7, "plaster_white", "metald", "roofg", 2, false); f.CPrism(Kit.Rec(-11, 5, 11, 18), 0, 5.9, M_CONCRETE);
        f.Prism("concrete", Kit.Rec(-15.5, 11, -12, 18), -.2, 10, true, false, true, null, "roofg"); f.Strip("neon_pink", new[] { (-15.5, 18.05, 9.6), (-12, 18.05, 9.6) }, .06); foreach (double u in new[] { -7.0, 0, 7 }) f.Lamp(u, 19, 4.6, 11, 6, "cool"); f.Done(); BuiltList.Add(AirBox(-122, 31, -90, 50)); Pave(AirBox(-122, 31.4, -90, 50.5, 1), "concrete", .06, false, Flat_(z + .06));
        var up = Apron(122, 41); var ff = new Kit("fuelfarm", up.x, up.y, z + .06, 45, 900); Pave(AirBox(104, 31.4, 141, 50.5, 1), "concrete", .06, false, Flat_(z + .06)); foreach (double u in new[] { -11.0, 0, 11 }) { ff.Cyl("metalw", u, 0, 0, 6.2, 4, 4, 32, false, true); ff.Cyl("metalw", u, 0, 6.2, 7, 4, .4, 32, true); ff.Cyl("plaster_coral", u, 0, 4.6, 5.3, 4.03, 4.03, 32, false); for (int i = 0; i < 14; i++) { double a = i * .24 + .4; ff.Box("metald", u + 4.3 * Math.Cos(a) - .45, 4.3 * Math.Sin(a) - .45, .3 + i * .43, u + 4.3 * Math.Cos(a) + .45, 4.3 * Math.Sin(a) + .45, .36 + i * .43, "SNEWTB", false, ff.D); } ff.Tube("steel", new[] { (u, 4.0, .5), (u, 6.4, .5) }, .12, 8, ff.M); } ff.Tube("steel", new[] { (-11.0, 6.4, .5), (15.5, 6.4, .5) }, .14, 8, ff.M); ff.Ring("concrete", Kit.Rec(-16.6, -5.6, 16.6, 5.4), .25, 0, .7, true); ff.Lamp(-5.5, 6, 5, 13, 7, "cool"); ff.Lamp(5.5, 6, 5, 13, 7, "cool"); ff.Done(); BuiltList.Add(AirBox(104, 31, 141, 51));
        // the fence between the town and the planes, with a gate cars can use (a lane from the forecourt)
        var fe = new Kit("airfence", -300, 254, z, 45, 500); void Fence(params (double s, double o)[] p) { fe.Rail(p.Select(q => (q.s, -q.o)).ToList(), .1, 2.2, "cable", "metalg", fe.M); foreach (var (a, b) in p.Zip(p.Skip(1))) { double l = Hyp2(b.s - a.s, b.o - a.o); for (double u = 0; u <= l; u += 3.6) { double s = Lerp(a.s, b.s, u / l), o = Lerp(a.o, b.o, u / l); fe.Box("metalg", s - .05, -o - .05, 0, s + .05, -o + .05, 2.45, "SNEWT"); } } }
        Fence((-90, 32.4), (-75.6, 32.4)); Fence((75.6, 32.4), (84.5, 32.4)); Fence((93.5, 32.4), (103.6, 32.4)); Fence((141.4, 51), (141.4, 32), (143.6, 32), (143.6, -15)); Fence((-122.4, 50.8), (-122.4, 33)); foreach (double s in new[] { 84.5, 93.5 }) fe.Box("plaster_lemon", s - .25, -32.8, 0, s + .25, -32, 1.2, "SNEWT", true); fe.Done(false);
        { var lane = LineG(new[] { Apron(34, 71), Apron(62, 70), Apron(82, 62), Apron(89, 48), Apron(89, 30.5) }, 6.6, false); Pave(Fillet(lane, 3).Difference(RoadArea).Difference(AirGround), "asphalt", .03, false, (x, y) => Lerp(RZ(x, y), z + .04, Smooth(Hyp2(x - Apron(36, 70).x, y - Apron(36, 70).y) / 26))); var hut = Apron(80.5, 37); Ents.Add(("prop_air_sechut_01", WX + hut.x, WY + hut.y, z, 135, 200)); }
        // lights: runway edges, blue ones along the taxiways, masts over the apron
        for (int i = 0; i < 24; i++) foreach (int s in new[] { -1, 1 }) { double q = (i + .5) / 24, x = Lerp(RwA.x, RwB.x, q) + s * 12.4, y = Lerp(RwA.y, RwB.y, q) - s * 12.4; Ents.Add(("prop_runlight_" + (i is 0 or 23 ? "r" : "b"), WX + x, WY + y, z, 0, 300)); }
        var inside = NetTopologySuite.Geometries.Prepared.PreparedGeometryFactory.Prepare(AirGround.Buffer(-.6)); void Blue(double s, double o) { var p = Apron(s, o); if (!inside.Contains(Pt(p.x, p.y))) Ents.Add(("prop_runlight_b", WX + p.x, WY + p.y, z, 0, 220)); }
        for (double s = -210; s < 242; s += 21) { Blue(s, TAXI - 9.3); Blue(s, TAXI + 9.3); } foreach (double s in new[] { -231.3, -212.7, 240.7, 259.3 }) foreach (double o in new[] { -38.0, TAXI }) Blue(s, o);
        foreach (double s in new[] { -118.0, -75.5, 75.5, 142.5 })
        {
            var p = Apron(s, 33.6); var m = new Kit("apronmast" + (int)(s + 200), p.x, p.y, z, 45, 900, 200); m.Cyl("metalg", 0, 0, -.2, .6, .5, .45, 14, true, true); m.Cyl("metalg", 0, 0, .6, 15, .22, .12, 12, false, true); m.Box("metald", -1.6, -.12, 14.8, 1.6, .12, 15.05, "SNEWTB"); foreach (double u in new[] { -1.3, -.45, .45, 1.3 }) { m.Box("metald", u - .3, .1, 14.95, u + .3, .42, 15.5, "SNEWTB"); m.Box("neon_white", u - .25, .42, 15.0, u + .25, .44, 15.45, "N", false, m.D); }
            m.M.Lights.Add(new Light { X = 0, Y = .6, Z = 15, DX = 0, DY = .62, DZ = -.78, R = 226, G = 236, B = 255, Intensity = 26, Falloff = 46, Exp = 24, Inner = 20, Outer = 62, Hours = NIGHT_HOURS }); m.Done();
        }
        // what stands about: steps, belts, trolleys, crates between the stands; signs beside the taxiway
        void E(string a, double s, double o, double yaw, float lod = 140) { var p = Apron(s, o); Ents.Add((a, WX + p.x, WY + p.y, z + .02, yaw, lod)); }
        foreach (var (a, s, o, h) in new[] { ("prop_air_stair_02", -73.0, 20.0, 45.0), ("prop_air_bagloader", -71.6, 23.6, 135), ("prop_air_luggtrolley", -37.8, 17.5, 225), ("prop_air_luggtrolley", -37.8, 20.6, 225), ("prop_air_luggtrolley", -37.6, 23.7, 230), ("prop_air_generator_01", -2.4, 18, 225), ("prop_air_cargo_04a", -3.4, 23, 45), ("prop_air_towbar_01", 31.8, 17, 45), ("prop_air_stair_01", 64.4, 20, 45), ("prop_air_cargo_04b", 65.6, 24.2, 135), ("prop_air_bagloader2", 98.2, 20.4, 45), ("prop_air_cargo_03a", 100, 24, 45), ("prop_air_fueltrail1", 133, 24, 135), ("prop_air_monhut_01", -118, 24, 225) }) E(a, s, o, h);
        foreach (double s in Stands.Take(4)) foreach (int q in new[] { -1, 1 }) { E("prop_roadcone02a", s + q * (s == -92 ? 15.5 : 11.5), 6, 0, 80); E("prop_air_conelight", s + q * 3.2, s == -92 ? 25.6 : 23, 0, 80); }
        foreach (var (a, s, o, h) in new[] { ("prop_air_taxisign_01a", -210.0, -40.5, 135.0), ("prop_air_taxisign_02a", 46, -40, 135), ("prop_air_taxisign_03a", -74, -40, 135), ("prop_air_taxisign_01a", 238, -40.5, 135) }) E(a, s, o, h, 200);
        E("prop_air_radar_01", 206, 18, 30, 500); E("prop_air_mast_02", 215, 10, 0, 400); foreach (double s in new[] { -152.0, 160, 210 }) E("prop_air_lights_02a", s, TAXI - 14, 45, 160);
        Ents.Add(("prop_air_windsock", WX - 440, WY + 250, SampleH(-440, 250), 0, 400));
        void Pk(double s, double o, double h, string m) { var p = Apron(s, o); Parked.Add((WX + p.x, WY + p.y, z + .8, h, m)); }
        Pk(Stands[0], 7, 225, "miljet"); Pk(Stands[1], STAND, 225, "nimbus"); Pk(Stands[2], STAND, 225, "shamal"); Pk(Stands[3], STAND, 225, "luxor"); Pk(-38, 28.4, 315, "airtug"); Pk(29, 23, 315, "ripley"); Pk(-110, 26, 315, "firetruk"); Pk(136, 5, 315, "swift"); Pk(99, 28.4, 135, "airtug"); Parked.Add((WX - 396, WY + 118, z + .8, 45, "dodo")); Parked.Add((WX - 372, WY + 142, z + .8, 45, "cuban800")); { var hp = Apron(136, 5); foreach (double r in new[] { 6.5 }) AirPaint("paintw", .3, 0, 0, .036, Enumerable.Range(0, 33).Select(i => (136 + r * Math.Cos(i * Math.PI / 16), 5 + r * Math.Sin(i * Math.PI / 16))).ToArray()); foreach (var (a, b) in new[] { ((134.4, 3.0), (134.4, 7.0)), ((137.6, 3), (137.6, 7)), ((134.4, 5), (137.6, 5)) }) AirPaint("paintw", .35, 0, 0, .05, a, b); }
        for (int i = 0; i < 6; i++) Park_(-262 + i * 5.2 + 8, 186 + i * 5.2 + 8, 45);
        foreach (double q in new[] { -30.0, -11, 11, 30 }) StreetLamp(-248 + q * .707 + 9.4, 206 + q * .707 - 9.4, RZ(-248 + q * .707, 206 + q * .707), -135);      // the car park
    }
    // for the mod: where planes stand, how they get there and back (IslandLife.inc)
    static string AirH()
    {
        string V(double s, double o, double h) { var p = Apron(s, o); return $"{{{F(WX + p.x)}f, {F(WY + p.y)}f, {F(RunwayZ + .1)}f, {F(h)}f}}"; } var free = Stands.Skip(4).ToList();
        return $"static const float ISL_RWY[2][4] = {{{V(-222.2, RWYO, 315)}, {V(256, RWYO, 135)}}};\n// the free stands; the way in from the runway, then for each stand the turn into it; the heading along the taxiway after the push back; the way out to the runway's end\nstatic const float ISL_STANDS[][4] = {{{string.Join(", ", free.Select(s => V(s, STAND, 225)))}}};\n"
            + $"static const float ISL_TAXIIN[][4] = {{{V(19, RWYO + 7, 0)}, {V(35, TAXI - 3, 0)}}};\nstatic const float ISL_STANDIN[][2][4] = {{{string.Join(", ", free.Select(s => $"{{{V(s - 11, TAXI, 0)}, {V(s, TAXI + 17, 0)}}}"))}}};\nstatic const float ISL_TAXIHDG = 135.0f;\n"
            + $"static const float ISL_TAXIOUT[][4] = {{{V(-206, TAXI, 135)}, {V(-219, TAXI - 6, 90)}, {V(-222, TAXI - 18, 45)}}};\n";
    }
}
