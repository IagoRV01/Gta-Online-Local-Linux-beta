// Isla Neón, second edition (2026-12): the ground. Coast, beaches, cliffs, volcano, and the whole road network as ONE surface
// (NetTopologySuite unions the roads, so junctions have no overlaps and get filleted corners), kerbs, sidewalks and paved lots.
// Everything is in island metres: x east, y north, (0, 0) = WX, WY. Places are named here; Town.cs and Isle.cs build on them.
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
using NetTopologySuite.Operation.Union;
using NetTopologySuite.Triangulate;
static partial class Build
{
    // ---------------------------------------------------------------- the plan
    static readonly (double x, double y)[] CoastPts = {
        (712, 10), (700, 90), (655, 170), (600, 250), (566, 340), (525, 430), (445, 505), (335, 565), (220, 612), (90, 640), (-40, 646), (-160, 628), (-285, 606), (-395, 562), (-492, 492), (-566, 402),
        (-606, 292), (-618, 180), (-612, 70), (-622, -40), (-634, -150), (-628, -262), (-592, -360), (-525, -436), (-432, -484), (-345, -528), (-280, -590), (-212, -652), (-150, -634), (-124, -560), (-104, -480), (-72, -402),
        (0, -352), (78, -352), (128, -396), (146, -462), (172, -528), (245, -566), (335, -540), (415, -472), (474, -384), (514, -290), (572, -214), (650, -160), (704, -76) };
    const double VX = 230, VY = 290, VR = 262, VH = 178, CRATER = 46;                 // volcano: centre, foot radius, height, crater radius
    const double CITY_X0 = -540, CITY_X1 = -100, CITY_Y0 = -320, CITY_Y1 = -20, CITYZ = 5.0;   // street centre lines round the city
    static readonly double[] AveX = { -540, -430, -320, -210, -100 }, StrY = { -320, -220, -120, -20 };
    const double RBX = 20, RBY = -20, RBR = 31;                                        // the central roundabout
    static readonly (double x, double y) RwA = (-508, 128), RwB = (-150, 486);         // airstrip centre line
    const double VLX = 618, VLY = -10;                                                 // the mansion's plot centre
    const double LKX = 118, LKY = 188;                                                 // volcano lookout
    const double LHX = -205, LHY = -598;                                               // lighthouse
    static GeometryFactory GF => NetTopologySuite.NtsGeometryServices.Instance.CreateGeometryFactory();
    static List<(double x, double y)> Coastline;
    static float[,] CoastE;                                                            // signed distance to the coast (inside > 0) per grid vertex
    static List<(double x, double y)> Spline((double x, double y)[] p, bool closed, double step)
    {
        var o = new List<(double, double)>(); int n = p.Length, segs = closed ? n : n - 1;
        for (int i = 0; i < segs; i++)
        {
            var a = closed ? p[(i + n - 1) % n] : p[Math.Max(0, i - 1)]; var b = p[i]; var c = p[(i + 1) % n]; var d = closed ? p[(i + 2) % n] : p[Math.Min(n - 1, i + 2)];
            int m = Math.Max(1, (int)Math.Ceiling(Math.Sqrt((c.x - b.x) * (c.x - b.x) + (c.y - b.y) * (c.y - b.y)) / step));
            for (int k = 0; k < m; k++)
            {
                double t = (double)k / m, t2 = t * t, t3 = t2 * t;
                double Q(double A, double B, double C, double D) => 0.5 * (2 * B + (C - A) * t + (2 * A - 5 * B + 4 * C - D) * t2 + (3 * B - A - 3 * C + D) * t3);
                o.Add((Q(a.x, b.x, c.x, d.x), Q(a.y, b.y, c.y, d.y)));
            }
        }
        if (!closed) o.Add(p[^1]);
        return o;
    }
    static double CoastDist(double x, double y)
    {
        double best = 1e18; bool inside = false; int n = Coastline.Count;
        for (int i = 0, j = n - 1; i < n; j = i++)
        {
            var a = Coastline[j]; var b = Coastline[i]; double vx = b.x - a.x, vy = b.y - a.y, t = Math.Clamp(((x - a.x) * vx + (y - a.y) * vy) / (vx * vx + vy * vy + 1e-9), 0, 1), dx = x - a.x - vx * t, dy = y - a.y - vy * t;
            best = Math.Min(best, dx * dx + dy * dy);
            if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) inside = !inside;
        }
        return Math.Sqrt(best) * (inside ? 1 : -1);
    }
    // 0 beach .. 1 cliff: the north and north-east shores and the lighthouse head are cliffs
    static double Cliff(double x, double y) => Math.Max(Smooth((y - 395 + x * 0.12) / 90) * Smooth((x + 470) / 120), Math.Max(Smooth(1 - Math.Sqrt(Math.Pow(x - LHX, 2) + Math.Pow(y - LHY, 2)) / 115), Smooth((x - 585) / 60) * Smooth((y - 60) / 80)));
    static double Bay(double x, double y) => Smooth((150 - x) / 30) * Smooth((x + 130) / 30) * Smooth((y + 560) / 40) * Smooth((-300 - y) / 30);   // the harbour: a quay, no beach
    static double RawHeight(double x, double y, double e)
    {
        double n = Fbm(x * 0.0042 + 3.1, y * 0.0042 - 7.7), n2 = Fbm(x * 0.03, y * 0.03), n3 = Fbm(x * 0.09 + 9, y * 0.09);
        double cl = Cliff(x, y), bay = Bay(x, y);
        double sea = e > -70 ? -0.35 + e * 0.085 + n2 * 0.35 * Smooth((-e - 3) / 14) : -6.5 + (e + 70) * 0.2;                        // gentle turquoise shelf, then deep
        double beach = e < 0 ? sea : -0.35 + 0.085 * Math.Min(e, 40) + 1.0 * Smooth(e / 13) + 1.2 * Smooth(e / 46) + n2 * 0.16 * Smooth(e / 10) + 1.1 * Smooth((e - 34) / 12) * Smooth((66 - e) / 18) * (0.6 + n3);   // dune ridge behind the sand
        double top = 15 + n * 9 + n3 * 1.6, edge = 6 + n3 * 7 + n2 * 5;
        double cliff = e < -14 ? Math.Max(-34, -5 + (e + 14) * 0.28 + n2) : Lerp(-5, top, Math.Pow(Smooth((e + 14 - edge * 0.4) / (18 + edge * 0.5)), 0.8)) + n3 * 2.2 * Smooth((e + 10) / 8) * Smooth((26 - e) / 10);
        double quay = e < 5 ? Math.Max(-5.2, -5.2 + (e + 60) * -0.0) : -0.2 + Math.Min(e, 40) * 0.09;
        double h = Lerp(Lerp(beach, cliff, cl), quay, bay * (e < 60 ? 1 : 0));
        double inl = Smooth((e - 40) / 110), east = Smooth((x + 60) / 200);
        h += inl * ((n * 0.5 + 0.55) * 11 * (0.55 + 0.6 * east) + n2 * 0.9);
        // the volcano: concave cone cut by gullies, crater with a rim and a lava floor
        double vd = Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY));
        if (vd < VR)
        {
            double k = 1 - vd / VR, ang = Math.Atan2(y - VY, x - VX), body = Math.Pow(k, 1.75);
            double warp = Fbm(x * 0.012, y * 0.012) * 0.5, g = Math.Abs(Noise(Math.Cos(ang) * 4.2 + warp + 20, Math.Sin(ang) * 4.2 + vd * 0.004)), g2 = Math.Abs(Noise(Math.Cos(ang) * 10 + warp * 2 + 50, Math.Sin(ang) * 10 + vd * 0.012));
            double amp = Smooth(k * 5) * Smooth((vd - CRATER * 0.9) / 40);
            h += VH * body + amp * ((0.45 - Math.Pow(g, 0.6)) * -17 * (1 - k * 0.5) + (0.4 - g2) * -6) * 1.0 - amp * 2 + n3 * 2.4 * Smooth(k * 6) + n2 * 3 * k;
            if (vd < CRATER * 1.25) { double rim = VH * Math.Pow(1 - CRATER / VR, 1.75), t = vd / CRATER; h = t < 0.62 ? rim - 30 + n3 * 0.8 : Lerp(rim - 30, h, Smooth((t - 0.62) / 0.42)) + n3 * 3 * Smooth((t - 0.6) / 0.2) * Smooth((1.2 - t) / 0.2); }
        }
        return h;
    }
    static double CraterZ => VH * Math.Pow(1 - CRATER / VR, 1.75) - 26;

    // ---------------------------------------------------------------- roads
    static void PlanRoads()
    {
        int id = 0;
        void R(string kind, string name, double w, bool spline, params (double, double)[] p) => Roads.Add(new Road { Kind = kind, Name = name, W = w, Id = id++, P = Resample(spline ? Spline(p, false, 4) : p.ToList()) });
        List<(double x, double y)> Resample(List<(double x, double y)> p)
        {
            var o = new List<(double x, double y)> { p[0] };
            for (int k = 1; k < p.Count; k++) { var a = p[k - 1]; var b = p[k]; double L = Math.Sqrt(Math.Pow(b.x - a.x, 2) + Math.Pow(b.y - a.y, 2)); int n = Math.Max(1, (int)Math.Round(L / 4)); for (int s = 1; s <= n; s++) o.Add((Lerp(a.x, b.x, (double)s / n), Lerp(a.y, b.y, (double)s / n))); }
            return o;
        }
        // the coast road, once round the island: Ocean Drive, the airstrip, the cliffs, the mansion, the beach, the harbour, South Street
        var ring = new List<(double x, double y)> { (-100, -320), (-524, -320) };
        for (int k = 1; k <= 6; k++) { double a = Math.PI * 1.5 - k * Math.PI / 12; ring.Add((-524 + 16 * Math.Cos(a), -304 + 16 * Math.Sin(a))); }
        ring.Add((-540, -20));
        ring.AddRange(Spline(new (double, double)[] { (-540, -20), (-545, 50), (-566, 130), (-570, 215), (-552, 305), (-505, 390), (-435, 458), (-335, 512), (-215, 548), (-95, 566), (30, 568), (150, 552), (265, 516), (365, 462), (445, 396), (500, 320), (535, 235),
            (556, 150), (545, 70), (518, -5), (478, -72), (448, -150), (418, -235), (372, -318), (300, -376), (222, -392), (160, -350), (110, -302), (40, -284), (-30, -296), (-100, -320) }, false, 4).Skip(1));
        Roads.Add(new Road { Kind = "road", Name = "Coast Road", W = 11, Id = id++, P = Resample(ring) });
        R("street", "Neon Boulevard", 22, false, (-540, -20), (-430, -20), (-320, -20), (-210, -20), (-100, -20), (RBX - RBR, RBY));
        foreach (int k in new[] { 1, 2 }) R("street", new[] { "", "Coral Street", "Palm Street" }[k], 13, false, (-540, StrY[k]), (-430, StrY[k]), (-320, StrY[k]), (-210, StrY[k]), (-100, StrY[k]));
        for (int k = 1; k < 5; k++) R("street", new[] { "", "First Avenue", "Second Avenue", "Third Avenue", "Harbour Avenue" }[k], 13, false, (AveX[k], -320), (AveX[k], -220), (AveX[k], -120), (AveX[k], -20));
        var rb = new List<(double, double)>(); for (int k = 0; k <= 48; k++) { double a = k * Math.PI / 24; rb.Add((RBX + Math.Cos(a) * RBR, RBY + Math.Sin(a) * RBR)); }
        Roads.Add(new Road { Kind = "road", Name = "Central Roundabout", W = 12, Id = id++, P = Resample(rb) });
        R("road", "North Avenue", 11, true, (RBX, RBY + RBR), (16, 60), (-6, 140), (-34, 230), (-48, 330), (-52, 430), (-40, 500), (-28, 568));
        R("road", "East Avenue", 11, true, (RBX + RBR, RBY), (110, -24), (190, -44), (280, -62), (370, -72), (478, -72));
        R("road", "Harbour Road", 11, true, (RBX, RBY - RBR), (20, -100), (18, -180), (28, -240), (40, -284));
        R("road", "Airport Road", 10, true, (-210, -20), (-206, 50), (-196, 116), (-172, 172), (-128, 212), (-80, 234), (-34, 230));
        R("road", "Village Road", 9, true, (18, -180), (70, -176), (130, -186), (200, -204), (270, -200), (340, -176), (400, -160), (448, -150));
        R("road", "Hill Lane", 8, true, (190, -44), (196, -90), (190, -140), (200, -204));
        R("road", "Volcano Road", 8.5, true, (370, -72), (392, -10), (424, 60), (446, 140), (452, 230), (430, 320), (376, 392), (296, 428), (212, 430), (136, 398), (92, 340), (78, 278), (92, 222), (LKX, LKY));
        R("road", "Mansion Drive", 7, true, (531, 30), (560, 16), (582, 4), (596, -10));
        R("road", "Lighthouse Road", 7.5, true, (-210, -320), (-208, -380), (-214, -440), (-206, -500), (-204, -556), (-206, -580));
        R("road", "Beach Road", 8, true, (300, -376), (308, -410), (300, -446));
        PlanAirport((kind, name, w, sp, p) => R(kind, name, w, sp, p));
    }
    static void RoadHeights()
    {
        foreach (var r in Roads)
        {
            var raw = r.P.Select(p => SampleH(p.x, p.y)).ToList(); int win = r.Name == "Volcano Road" ? 7 : 9;
            for (int k = 0; k < raw.Count; k++) { double s = 0, c = 0; for (int d = -win; d <= win; d++) { int q = Math.Clamp(k + d, 0, raw.Count - 1); double w = win + 1 - Math.Abs(d); s += raw[q] * w; c += w; } r.Z.Add(Math.Max(3.4, s / c)); }
            if (r.Kind == "runway") for (int k = 0; k < r.Z.Count; k++) r.Z[k] = RunwayZ;
            if (r.Name == "Central Roundabout") for (int k = 0; k < r.Z.Count; k++) r.Z[k] = HubZ;
        }
        bool Fixed(Road r, int k) => r.Kind == "runway" || r.Name == "Central Roundabout" || (r.P[k].x > CITY_X0 - 1 && r.P[k].x < CITY_X1 + 1 && r.P[k].y > CITY_Y0 - 1 && r.P[k].y < CITY_Y1 + 1);
        foreach (var r in Roads) for (int k = 0; k < r.P.Count; k++) if (Fixed(r, k) && r.Kind != "runway" && r.Name != "Central Roundabout") r.Z[k] = CITYZ;
        for (int it = 0; it < 60; it++)
        {
            foreach (var r in Roads)   // ends take the height of the road they meet; the coast road closes on itself
                foreach (int end in new[] { 0, r.P.Count - 1 })
                {
                    if (Fixed(r, end)) continue; double best = 100; double z = r.Z[end];
                    foreach (var o in Roads) if (o != r) for (int k = 0; k < o.P.Count; k++) { double d = Math.Pow(o.P[k].x - r.P[end].x, 2) + Math.Pow(o.P[k].y - r.P[end].y, 2); if (d < best) { best = d; z = o.Z[k]; } }
                    r.Z[end] = z;
                }
            foreach (var r in Roads)
            {
                double g = r.Name == "Volcano Road" ? 0.135 : 0.09;
                for (int k = 1; k < r.Z.Count - 1; k++) if (!Fixed(r, k)) { double z = (r.Z[k - 1] + r.Z[k] * 1.0 + r.Z[k + 1]) / 3; double lo = Math.Max(r.Z[k - 1], r.Z[k + 1]) - 4 * g, hi = Math.Min(r.Z[k - 1], r.Z[k + 1]) + 4 * g; r.Z[k] = lo < hi ? Math.Clamp(z, lo, hi) : (r.Z[k - 1] + r.Z[k + 1]) / 2; }
            }
        }
    }
    // road height anywhere near a road: the nearest point of every road close by, weighted by distance (smooth across junctions)
    static Dictionary<(int, int), List<(int r, int k)>> RdGrid;
    static double RoadZ(double x, double y, out double edge)
    {
        if (RdGrid == null) { RdGrid = new(); for (int r = 0; r < Roads.Count; r++) for (int k = 1; k < Roads[r].P.Count; k++) { var p = Roads[r].P[k]; int cx = (int)Math.Floor(p.x / 32), cy = (int)Math.Floor(p.y / 32); for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) { if (!RdGrid.TryGetValue((cx + a, cy + b), out var l)) RdGrid[(cx + a, cy + b)] = l = new(); l.Add((r, k)); } } }
        edge = 1e9; if (!RdGrid.TryGetValue(((int)Math.Floor(x / 32), (int)Math.Floor(y / 32)), out var list)) return 0;
        Span<double> bd = stackalloc double[Roads.Count], bz = stackalloc double[Roads.Count]; bd.Fill(1e9);
        foreach (var (r, k) in list)
        {
            var a = Roads[r].P[k - 1]; var b = Roads[r].P[k]; double vx = b.x - a.x, vy = b.y - a.y, t = Math.Clamp(((x - a.x) * vx + (y - a.y) * vy) / (vx * vx + vy * vy + 1e-9), 0, 1), dx = x - a.x - vx * t, dy = y - a.y - vy * t, d = Math.Sqrt(dx * dx + dy * dy);
            if (d < bd[r]) { bd[r] = d; bz[r] = Lerp(Roads[r].Z[k - 1], Roads[r].Z[k], t); }
        }
        double s = 0, w = 0; double best = 1e9; for (int r = 0; r < Roads.Count; r++) if (bd[r] < 1e8) best = Math.Min(best, Math.Max(0, bd[r] - Roads[r].W / 2));
        for (int r = 0; r < Roads.Count; r++) if (bd[r] < 1e8) { double e = Math.Max(0, bd[r] - Roads[r].W / 2); edge = Math.Min(edge, bd[r] - Roads[r].W / 2); if (e > best + 12) continue; double q = Math.Pow(Math.Max(bd[r], 0.4), -3) * Smooth((best + 12 - e) / 12); s += bz[r] * q; w += q; }
        return w > 0 ? s / w : 0;
    }

    // ---------------------------------------------------------------- heights
    static double HubZ, ResortZ = 5.6;
    static readonly (double x, double y, double r, string name)[] Pads = {   // round plots levelled for a building: centre, radius
        (VLX + 8, VLY, 44, "mansion"), (LKX - 14, LKY - 6, 24, "lookout"), (LHX, LHY, 20, "lighthouse"), (RBX, RBY, 46, "plaza"), (-262, 262, 62, "terminal"), (-392, 128, 40, "hangars"), (-168, 372, 38, "tower"),
        (300, -470, 40, "beachclub"), (-320, -404, 66, "resort"), (-392, -392, 40, "resort2"), (-255, -400, 40, "resort3") };
    static void BuildLand()
    {
        NetTopologySuite.NtsGeometryServices.Instance = new NetTopologySuite.NtsGeometryServices(NetTopologySuite.Geometries.Implementation.CoordinateArraySequenceFactory.Instance, PrecisionModel.Floating.Value, 0, GeometryOverlay.NG, new CoordinateEqualityComparer());
        Coastline = Spline(CoastPts, true, 9);
        H = new float[CELLS + 1, CELLS + 1]; Flat = new float[CELLS + 1, CELLS + 1]; RoadD = new float[CELLS + 1, CELLS + 1]; CoastE = new float[CELLS + 1, CELLS + 1];
        Parallel.For(0, CELLS + 1, i => { for (int j = 0; j <= CELLS; j++) { double x = GX(i), y = GX(j), e = CoastDist(x, y) + Fbm(x * 0.02, y * 0.02) * 7 * (1 - Bay(x, y)); CoastE[i, j] = (float)e; H[i, j] = (float)RawHeight(x, y, e); } });
        double Avg(double x, double y, double r) { double s = 0; int n = 0; for (double a = 0; a < 6.28; a += 0.5) foreach (double k in new[] { 0.3, 0.7, 1 }) { s += SampleH(x + Math.Cos(a) * r * k, y + Math.Sin(a) * r * k); n++; } return s / n; }
        RunwayZ = 0; for (int k = 0; k <= 10; k++) RunwayZ += SampleH(Lerp(RwA.x, RwB.x, k / 10.0) + 40, Lerp(RwA.y, RwB.y, k / 10.0) - 40) / 11; RunwayZ = Math.Clamp(RunwayZ, 4.5, 8);
        HubZ = Math.Clamp(Avg(RBX, RBY, 40), 5, 8); var padZ = Pads.Select(p => Math.Max(4, Avg(p.x, p.y, p.r))).ToArray();
        VillaZ = padZ[0] = Math.Clamp(padZ[0], 7, 11); padZ[2] = Math.Max(padZ[2], 13); padZ[3] = HubZ; padZ[4] = padZ[5] = padZ[6] = RunwayZ; padZ[7] = 3.6; padZ[8] = padZ[9] = padZ[10] = ResortZ;
        LookoutZ = padZ[1];
        void Pull(int i, int j, double z, double dist, double band) { if (dist < band) { double w = 1 - Smooth(dist / band); H[i, j] = (float)Lerp(H[i, j], z, w); Flat[i, j] = Math.Max(Flat[i, j], (float)w); } }
        double Box(double x, double y, double x0, double y0, double x1, double y1) { double dx = Math.Max(Math.Max(x0 - x, 0), x - x1), dy = Math.Max(Math.Max(y0 - y, 0), y - y1); return Math.Sqrt(dx * dx + dy * dy); }
        double Seg(double x, double y, (double x, double y) a, (double x, double y) b) { double vx = b.x - a.x, vy = b.y - a.y, t = Math.Clamp(((x - a.x) * vx + (y - a.y) * vy) / (vx * vx + vy * vy), 0, 1); return Math.Sqrt(Math.Pow(x - a.x - vx * t, 2) + Math.Pow(y - a.y - vy * t, 2)); }
        void Level() => Parallel.For(0, CELLS + 1, i => { for (int j = 0; j <= CELLS; j++)
        {
            double x = GX(i), y = GX(j); if (CoastE[i, j] < -30) continue;
            Pull(i, j, CITYZ, Box(x, y, CITY_X0 - 16, CITY_Y0 - 14, CITY_X1 + 16, CITY_Y1 + 18), 40);
            Pull(i, j, CITYZ - 0.4, Box(x, y, -110, -345, 160, -290) - 0, 30 * Bay(x, y) + 1);
            Pull(i, j, RunwayZ, Math.Max(0, Seg(x, y, RwA, RwB) - 34), 34);
            Pull(i, j, RunwayZ, Math.Max(0, Seg(x, y, (-463, 91), (-141, 413)) - 58), 40);
            for (int k = 0; k < Pads.Length; k++) Pull(i, j, padZ[k], Math.Max(0, Math.Sqrt(Math.Pow(x - Pads[k].x, 2) + Math.Pow(y - Pads[k].y, 2)) - Pads[k].r), k == 0 ? 26 : 22);
        } });
        Level(); PlanRoads(); RoadHeights(); RZ(0, 0);
        if (Environment.GetEnvironmentVariable("ISLA_DEBUG") == "1") foreach (var r in Roads) Console.WriteLine($"raw {r.Name}: " + string.Join(" ", r.P.Where((_, k) => k % 8 == 0).Select(p => RawHeight(p.x, p.y, CoastDist(p.x, p.y)).ToString("0.0"))) + $"\nroad {r.Name}: " + string.Join(" ", r.Z.Where((_, k) => k % 8 == 0).Select(v => v.ToString("0.0"))));
        // no ravines between the level plots: steep banks away from the volcano and the cliffs are eased out
        for (int it = 0; it < 90; it++)
        {
            var c = (float[,])H.Clone(); Parallel.For(1, CELLS, i => { for (int j = 1; j < CELLS; j++)
            {
                double x = GX(i), y = GX(j); if (CoastE[i, j] < 26 || Flat[i, j] > .97) continue; double vd = Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY)); if (vd < VR * .93 || Cliff(x, y) > .3) continue;
                double sx = (c[i + 1, j] - c[i - 1, j]) / (2 * GS), sy = (c[i, j + 1] - c[i, j - 1]) / (2 * GS), sl = Math.Sqrt(sx * sx + sy * sy); if (sl < .16) continue; H[i, j] = (float)Lerp(c[i, j], (c[i + 1, j] + c[i - 1, j] + c[i, j + 1] + c[i, j - 1]) / 4, Smooth((sl - .16) / .2));
            } });
        }
        // the terrain meets the roads just below their edge
        Parallel.For(0, CELLS + 1, i => { for (int j = 0; j <= CELLS; j++)
        {
            double z = RoadZ(GX(i), GX(j), out double d); RoadD[i, j] = (float)Math.Min(d, 1e6); if (d > 34 || CoastE[i, j] < -8) continue;
            double side = Math.Min(28, 10 + Math.Abs(H[i, j] - z) * 1.6);
            if (d < 7.5) H[i, j] = (float)(z - 0.14); else if (d < 7.5 + side) H[i, j] = (float)Lerp(z - 0.14, H[i, j], Smooth((d - 7.5) / side));
        } });
    }

    // ---------------------------------------------------------------- paved areas
    // One raised or flush surface: polygon, material, metres above the road level there, kerb round it
    record Paved(Geometry G, string Mat, double Dz, bool Kerb, Func<double, double, double> Z = null, int CollMat = M_CONCRETE, double Rot = 0);
    static List<Paved> Pavings = new();
    static Geometry RoadArea, WalkArea, Built;                 // all roads; sidewalks; everything with something on it (no plants there)
    static List<Geometry> BuiltList = new(), KeepOff = new();
    static IPreparedGeometry PRoad, PBuilt;
    static Polygon PolyG(IEnumerable<(double x, double y)> p) { var c = p.Select(q => new Coordinate(q.x, q.y)).ToList(); c.Add(c[0].Copy()); var g = GF.CreatePolygon(c.ToArray()); return g; }
    static Geometry RectG(double x0, double y0, double x1, double y1, double r = 0) { var g = PolyG(new[] { (x0 + r, y0 + r), (x1 - r, y0 + r), (x1 - r, y1 - r), (x0 + r, y1 - r) }); return r > 0 ? g.Buffer(r, 6) : g; }
    static Geometry RectR(double cx, double cy, double w, double h, double yaw, double r = 0) { double a = yaw * Math.PI / 180, c = Math.Cos(a), s = Math.Sin(a); w = w / 2 - r; h = h / 2 - r; var g = PolyG(new[] { (-w, -h), (w, -h), (w, h), (-w, h) }.Select(p => (cx + p.Item1 * c - p.Item2 * s, cy + p.Item1 * s + p.Item2 * c))); return r > 0 ? g.Buffer(r, 6) : g; }
    static Geometry DiscG(double x, double y, double r) => GF.CreatePoint(new Coordinate(x, y)).Buffer(r, 16);
    static Geometry LineG(IEnumerable<(double x, double y)> p, double w, bool round = true) => GF.CreateLineString(p.Select(q => new Coordinate(q.x, q.y)).ToArray()).Buffer(w / 2, 8, round ? NetTopologySuite.Operation.Buffer.EndCapStyle.Round : NetTopologySuite.Operation.Buffer.EndCapStyle.Flat);
    static Geometry Fillet(Geometry g, double r) => g.Buffer(r, 8).Buffer(-r, 8);        // rounds the inside corners (junction kerbs)
    static Geometry Round(Geometry g, double r) => g.Buffer(-r, 8).Buffer(r, 8);
    // every piece counts, however small: until 2026-12-25 those under 0.05 m2 were left out, triangles too, and each cut edge had slits down to the void
    static IEnumerable<Polygon> Polys(Geometry g) { for (int i = 0; i < g.NumGeometries; i++) { var q = g.GetGeometryN(i); if (q is Polygon p && p.Area > 1e-6) yield return p; else if (q is GeometryCollection c && c != g) foreach (var z in Polys(c)) yield return z; } }

    static double GroundZ(double x, double y) { double z = RoadZ(x, y, out double d); return d < 5 ? z : SampleH(x, y); }
    static readonly Dictionary<(string, int, int), Model> AreaModels = new();
    static Model AreaModel(string tag, double x, double y, double size, float lod)
    {
        int cx = (int)Math.Floor(x / size), cy = (int)Math.Floor(y / size);
        if (AreaModels.TryGetValue((tag, cx, cy), out var m)) return m;
        m = new Model { Name = $"islaneon_{tag}_{cx + 9}_{cy + 9}", Txd = "islaneon_txd", OX = (cx + .5) * size, OY = (cy + .5) * size, Lod = lod };
        AreaModels[(tag, cx, cy)] = m; Models.Add(m); Ents.Add((m.Name, WX + m.OX, WY + m.OY, 0, 0, lod)); return m;
    }
    // meshes a polygon as an even triangle net that follows zf; in cells of 160 m, one model each
    static void Surface(Geometry g, string mat, Func<double, double, double> zf, double step, string tag, float lod, int coll, double rot = 0, bool skirt = false)
    {
        var mt = Mt(mat); double cr = Math.Cos(rot * Math.PI / 180), sr = Math.Sin(rot * Math.PI / 180);
        foreach (var poly in Polys(g))
        {
            var e = poly.EnvelopeInternal; const double C = 160;
            for (int cx = (int)Math.Floor(e.MinX / C); cx <= (int)Math.Floor(e.MaxX / C); cx++) for (int cy = (int)Math.Floor(e.MinY / C); cy <= (int)Math.Floor(e.MaxY / C); cy++)
            {
                var cell = RectG(cx * C, cy * C, cx * C + C, cy * C + C); Geometry part; try { part = poly.Intersection(cell); } catch { part = poly.Buffer(0).Intersection(cell); }
                foreach (var p in Polys(part))
                {
                    var md = AreaModel(tag, (cx + .5) * C, (cy + .5) * C, C, lod); var pt = md.Get(mt.Tpl, mt.Tex);
                    var c = CollAt((cx + .5) * C, (cy + .5) * C);
                    foreach (var (a, b, d) in Triangulate(p, step))
                    {
                        int n = pt.Verts.Count, cn = c.Vs.Count;
                        foreach (var q in new[] { a, b, d })
                        {
                            double z = zf(q.X, q.Y), u = q.X * cr + q.Y * sr, v = -q.X * sr + q.Y * cr, s = 1.0; double zx = (zf(q.X + s, q.Y) - z) / s, zy = (zf(q.X, q.Y + s) - z) / s, l = Math.Sqrt(zx * zx + zy * zy + 1);
                            pt.Verts.Add(new V { X = q.X - md.OX, Y = q.Y - md.OY, Z = z, NX = -zx / l, NY = -zy / l, NZ = 1 / l, U0 = u / mt.US, V0 = -v / mt.VS, U1 = u / mt.US, V1 = -v / mt.VS, TX = cr, TY = sr, TZ = 0, C0 = new[] { 235, 0, 0, 255 } });
                            c.Vs.Add((WX + q.X, WY + q.Y, z));
                        }
                        pt.Idx.AddRange(new[] { n, n + 1, n + 2 }); c.Tris.Add((cn, cn + 1, cn + 2, coll));
                    }
                }
            }
        }
    }
    static List<Coordinate> Dense(LineString l, double step)
    {
        var o = new List<Coordinate>(); var c = l.Coordinates;
        for (int i = 1; i < c.Length; i++) { double L = c[i].Distance(c[i - 1]); int n = Math.Max(1, (int)Math.Ceiling(L / step)); for (int k = 0; k < n; k++) o.Add(new Coordinate(Math.Round(Lerp(c[i - 1].X, c[i].X, (double)k / n), 3), Math.Round(Lerp(c[i - 1].Y, c[i].Y, (double)k / n), 3))); }
        return o;
    }
    static List<(Coordinate, Coordinate, Coordinate)> Triangulate(Polygon p, double step)
    {
        p = (Polygon)NetTopologySuite.Simplify.TopologyPreservingSimplifier.Simplify(p, 0.02);
        var pts = new HashSet<(double, double)>(); double edge = step * 0.6; var rings = new List<LineString> { p.ExteriorRing }; rings.AddRange(p.InteriorRings);
        foreach (var r in rings) foreach (var c in Dense(r, edge)) pts.Add((c.X, c.Y));
        var inner = p.Buffer(-step * 0.45); if (!inner.IsEmpty) { var pi = PreparedGeometryFactory.Prepare(inner); var e = p.EnvelopeInternal; int row = 0; for (double y = Math.Ceiling(e.MinY / step) * step; y < e.MaxY; y += step * 0.866, row++) for (double x = Math.Ceiling(e.MinX / step) * step + (row % 2) * step / 2; x < e.MaxX; x += step) if (pi.Contains(GF.CreatePoint(new Coordinate(x, y)))) pts.Add((x, y)); }
        var b = new DelaunayTriangulationBuilder(); b.SetSites(pts.Select(q => new Coordinate(q.Item1, q.Item2)).ToArray()); b.Tolerance = 0.001;
        var tris = b.GetTriangles(GF); var pp = PreparedGeometryFactory.Prepare(p); var o = new List<(Coordinate, Coordinate, Coordinate)>();
        for (int i = 0; i < tris.NumGeometries; i++)
        {
            var c = tris.GetGeometryN(i).Coordinates; double ar = (c[1].X - c[0].X) * (c[2].Y - c[0].Y) - (c[2].X - c[0].X) * (c[1].Y - c[0].Y); if (Math.Abs(ar) < 1e-4) continue;
            if (!pp.Intersects(GF.CreatePoint(new Coordinate((c[0].X + c[1].X + c[2].X) / 3, (c[0].Y + c[1].Y + c[2].Y) / 3)))) continue;
            o.Add(ar > 0 ? (c[0], c[1], c[2]) : (c[0], c[2], c[1]));
        }
        return o;
    }
    // vertical faces along the outline of an area, from zf - down up to zf (kerbs, quays, terrace walls); outward
    static void Rim(Geometry g, string mat, Func<double, double, double> zf, double down, string tag, float lod, bool coll, double step = 3)
    {
        var mt = Mt(mat);
        foreach (var p in Polys(g))
        {
            var rings = new List<LineString> { p.ExteriorRing }; rings.AddRange(p.InteriorRings);
            foreach (var r in rings)
            {
                var c = Dense(r, step); if (c.Count < 3) continue; double ar = 0; for (int i = 0; i < c.Count; i++) { var q = c[(i + 1) % c.Count]; ar += c[i].X * q.Y - q.X * c[i].Y; }
                bool ccw = ar > 0, hole = r != p.ExteriorRing; if (ccw == hole) c.Reverse();   // solid on the left
                double u = 0;
                for (int i = 0; i < c.Count; i++)
                {
                    var a = c[i]; var b = c[(i + 1) % c.Count]; double L = a.Distance(b); if (L < 1e-3) continue; var md = AreaModel(tag, a.X, a.Y, 160, lod); var pt = md.Get(mt.Tpl, mt.Tex); double za = zf(a.X, a.Y), zb = zf(b.X, b.Y), nx = (b.Y - a.Y) / L, ny = -(b.X - a.X) / L;
                    int n = pt.Verts.Count; V W(Coordinate q, double z, double uu, double vv) => new V { X = q.X - md.OX, Y = q.Y - md.OY, Z = z, NX = nx, NY = ny, NZ = 0, U0 = uu, V0 = vv, U1 = uu, V1 = vv, TX = (b.X - a.X) / L, TY = (b.Y - a.Y) / L, C0 = new[] { 215, 0, 0, 255 } };
                    pt.Verts.Add(W(a, za - down, u / mt.US, down / mt.VS)); pt.Verts.Add(W(b, zb - down, (u + L) / mt.US, down / mt.VS)); pt.Verts.Add(W(b, zb, (u + L) / mt.US, 0)); pt.Verts.Add(W(a, za, u / mt.US, 0)); pt.Idx.AddRange(new[] { n, n + 1, n + 2, n, n + 2, n + 3 }); u += L;
                    if (coll) { var k = CollAt(a.X, a.Y); int m = k.Vs.Count; k.Vs.Add((WX + a.X, WY + a.Y, za - down)); k.Vs.Add((WX + b.X, WY + b.Y, zb - down)); k.Vs.Add((WX + b.X, WY + b.Y, zb)); k.Vs.Add((WX + a.X, WY + a.Y, za)); k.Tris.Add((m, m + 1, m + 2, M_CONCRETE)); k.Tris.Add((m, m + 2, m + 3, M_CONCRETE)); }
                }
            }
        }
    }
    static double RZ(double x, double y) { double z = RoadZ(x, y, out _), d = Hyp2(x - (LKX - 6), y - (LKY - 2)); return LookoutZ > 0 && d < 42 ? Lerp(LookoutZ + .08, z, Smooth(Math.Clamp((d - 18) / 24, 0, 1))) : z; }   // the turning circle at the lookout is as high as its deck
    static double Hyp2(double a, double b) => Math.Sqrt(a * a + b * b);

    static void BuildRoadsAndLots()
    {
        var rw = Roads.Where(r => r.Kind == "runway").Select(r => LineG(r.P, r.W, false)).ToList();
        var ways = Roads.Where(r => r.Kind != "runway").Select(r => LineG(r.P, r.W)).ToList();
        ways.Add(DiscG(LKX - 6, LKY - 2, 17)); ways.Add(DiscG(300, -448, 12)); ways.Add(DiscG(LHX - 1, LHY + 20, 9)); ways.Add(DiscG(597, -10, 9)); ways.Add(RectR(-248, 206, 66, 24, 45, 4)); ways.Add(LineG(new[] { (-244.0, 202.0), (-226.0, 186.0), (-180.0, 153.0) }, 10));   // turning circles, the terminal's forecourt
        RoadArea = Fillet(UnaryUnionOp.Union(ways), 7); PRoad = PreparedGeometryFactory.Prepare(RoadArea);
        Surface(RoadArea, "asphalt", RZ, 5, "road", 2500, M_TARMAC); Rim(RoadArea, "asphalt", RZ, 0.35, "road", 2500, false, 4);
        AirSurfaces(rw);
        BuiltList.Add(RoadArea.Buffer(3));
        // the city: sidewalks round every block, the blocks' own ground comes from Town.cs
        var city = UnaryUnionOp.Union(Roads.Where(r => r.Kind == "street" || r.Name is "Central Roundabout").Select(r => LineG(r.P, r.W + 9, false)).Append(LineG(Roads[0].P.Where(p => p.x <= -100 && p.y <= -18 && p.y >= -321), 20)).Append(LineG(new[] { (-541.0, -330.0), (-541.0, -8.0) }, 20)).ToList());
        var promenade = PolyG(new[] { (-546.0, -326.0), (-546, 6), (-566, 6), (-572, -60), (-576, -160), (-572, -250), (-556, -326) });
        WalkArea = Round(city.Union(promenade).Union(DiscG(RBX, RBY, RBR + 13)).Union(DiscG(RBX, RBY, RBR - 6.2)).Difference(RoadArea), 1.2); CountryWalks();
        Func<double, double, double> wz = (x, y) => RZ(x, y) + 0.15;
        var inner = WalkArea.Buffer(-0.32); var prom = promenade.Difference(RectG(-552, -400, -400, 100));
        LayWalks = lots =>
        {   // laid once the lots are known: two pavings 5 mm apart flicker
            Surface(WalkArea.Difference(inner).Difference(lots), "kerb", wz, 4, "walk", 900, M_CONCRETE); Surface(inner.Difference(prom).Difference(DiscG(RBX, RBY, RBR)).Difference(lots), "walk", wz, 5, "walk", 900, M_CONCRETE);
            Surface(inner.Intersection(prom).Difference(lots), "wave", wz, 5, "walk", 900, M_CONCRETE, 90); Rim(WalkArea, "kerb", wz, 1.5, "walk", 900, true);
        };
        BuiltList.Add(WalkArea.Buffer(1));
        Markings(); PaintCrossings();
    }
    static Action<Geometry> LayWalks;
    // how far down the edge of a paving goes: 1.5 m, or to the ground where that falls away below a terrace (quays have walls of their own)
    static double RimDepth(Paved p, Func<double, double, double> z)
    {
        if (p.Z == null || p.Mat is "paved" or "travertine") return 1.5; double d = 0;
        foreach (var c in p.G.Coordinates) for (int k = 0; k < 8; k++) d = Math.Max(d, z(c.X, c.Y) - SampleH(c.X + 5 * Math.Cos(k * .785), c.Y + 5 * Math.Sin(k * .785)));
        return Math.Clamp(d + (d > .4 ? 2.4 : .8), 1.5, 8);   // (the drawn ground lies up to 2 m under the sampled one beside a step)
    }
    static void FinishPavings()
    {
        LayWalks(UnaryUnionOp.Union(Pavings.Select(p => p.G).ToList()));
        foreach (var p in Pavings)
        {
            Func<double, double, double> z = p.Z ?? ((x, y) => GroundZ(x, y) + p.Dz);
            if (p.Kerb) { var i = p.G.Buffer(-0.3); Surface(p.G.Difference(i), "kerb", z, 4, "lot", 900, M_CONCRETE); Surface(i, p.Mat, z, 5, "lot", 900, p.CollMat, p.Rot); } else Surface(p.G, p.Mat, z, 5, "lot", 900, p.CollMat, p.Rot);
            Rim(p.G, "kerb", z, RimDepth(p, z), "lot", 900, true); BuiltList.Add(p.G.Buffer(0.6));
        }
        Built = UnaryUnionOp.Union(BuiltList); PBuilt = PreparedGeometryFactory.Prepare(Built);
    }

    // ---------------------------------------------------------------- paint
    static void Paint(string mat, IEnumerable<(double x, double y)> path, double w, double from = 0, double to = 1e9, double dash = 0, double gap = 0, double off = 0, double z = 0.036, Geometry clip = null, Func<double, double, double> zf = null)
    {
        var p = path.ToList(); var mt = Mt(mat); double s = 0; var pc = clip == null ? null : PreparedGeometryFactory.Prepare(clip);
        for (int k = 1; k < p.Count; k++)
        {
            var a = p[k - 1]; var b = p[k]; double L = Math.Sqrt(Math.Pow(b.x - a.x, 2) + Math.Pow(b.y - a.y, 2)); if (L < 1e-6) continue; double tx = (b.x - a.x) / L, ty = (b.y - a.y) / L; int n = Math.Max(1, (int)Math.Ceiling(L / 2));
            for (int i = 0; i < n; i++)
            {
                double s0 = s + L * i / n, s1 = s + L * (i + 1) / n; if (dash > 0 && s0 % (dash + gap) >= dash) continue; if (s0 < from || s1 > to) continue;
                double x0 = a.x + tx * L * i / n - ty * off, y0 = a.y + ty * L * i / n + tx * off, x1 = x0 + tx * L / n, y1 = y0 + ty * L / n;
                if (pc != null && pc.Intersects(GF.CreatePoint(new Coordinate((x0 + x1) / 2, (y0 + y1) / 2)))) continue;
                var md = AreaModel("paint", x0, y0, 160, 260); var pt = md.Get(mt.Tpl, mt.Tex); int m = pt.Verts.Count; double hx = -ty * w / 2, hy = tx * w / 2;
                foreach (var (x, y, u, v) in new[] { (x0 - hx, y0 - hy, 0.0, s0), (x1 - hx, y1 - hy, 0.0, s1), (x1 + hx, y1 + hy, w, s1), (x0 + hx, y0 + hy, w, s0) }) pt.Verts.Add(new V { X = x - md.OX, Y = y - md.OY, Z = (zf?.Invoke(x, y) ?? RZ(x, y)) + z, U0 = u / mt.US, V0 = v / mt.VS, U1 = u, V1 = v, TX = tx, TY = ty, C0 = new[] { 235, 0, 0, 255 } });
                pt.Idx.AddRange(new[] { m + 0, m + 1, m + 2, m, m + 2, m + 3 });
            }
            s += L;
        }
    }
    static void Markings()
    {
        foreach (var r in Roads)
        {
            if (r.Kind == "runway") continue; var P = r.P; double hw = r.W / 2;
            var others = UnaryUnionOp.Union(Roads.Where(o => o != r && o.Kind != "runway").Select(o => LineG(o.P, o.W + (r.Kind == "street" ? 9 : 5))).Append(DiscG(LCX, LCY, r.Name == "Volcano Road" ? 18 : .1)).ToList());
            bool blvd = r.Name == "Neon Boulevard", small = r.W < 9;
            if (r.Name == "Central Roundabout") { Paint("paintw", P, 0.14, dash: 2, gap: 2, clip: null, off: 0); continue; }
            if (blvd) { foreach (double o in new[] { -6.4, 6.4 }) Paint("paintw", P, 0.14, dash: 4, gap: 4, off: o, clip: others); foreach (double o in new[] { -3.0, 3.0 }) Paint("painty", P, 0.13, off: o, clip: others); }
            else if (small) Paint("paintw", P, 0.12, dash: 4, gap: 6, clip: others);
            else foreach (double o in new[] { -0.14, 0.14 }) Paint("painty", P, 0.12, off: o, clip: others);
            if (r.Kind == "road") foreach (double o in new[] { hw - 0.35, 0.35 - hw }) Paint("paintw", P, 0.13, off: o, clip: others);
            if (r.Kind == "street" && !blvd) foreach (double o in new[] { hw - 2.35, 2.35 - hw }) Paint("paintw", P, 0.09, off: o, clip: others);            // parking lane
        }
        // zebra crossings and stop lines on the city's junctions
        void Zebra(double cx, double cy, double dx, double dy, double hw)
        {   // across a road that leaves the junction along (dx, dy), its near edge at (cx, cy)
            for (double o = -hw + 0.7; o < hw - 0.5; o += 1.1) Paint("paintw", new[] { (cx - dy * o, cy + dx * o), (cx - dy * o + dx * 3, cy + dx * o + dy * 3) }, 0.55, z: dx == 0 ? .048 : .060);
            Paint("paintw", new[] { (cx + dx * 4.2 - dy * 0.3, cy + dy * 4.2 + dx * 0.3), (cx + dx * 4.2 - dy * (hw - 0.4), cy + dy * 4.2 + dx * (hw - 0.4)) }, 0.35, z: dx == 0 ? .048 : .060);
        }
        for (int a = 0; a < 5; a++) for (int s = 0; s < 4; s++)
        {
            double x = AveX[a], y = StrY[s], vw = a == 0 ? 5.5 : 6.5, hw = s == 3 ? 11 : s == 0 ? 5.5 : 6.5;     // half widths: the avenue (vertical), the street (horizontal)
            if (a > 0) Zebra(x - vw - 2.4, y, -1, 0, hw); if (a < 4) Zebra(x + vw + 2.4, y, 1, 0, hw); if (s > 0) Zebra(x, y - hw - 2.4, 0, -1, vw); if (s < 3) Zebra(x, y + hw + 2.4, 0, 1, vw);
        }
        AirMarkings();
    }

    // ---------------------------------------------------------------- the terrain's look
    // 0 land, 1 sand, 2 rock: what each point asks for, softened over its neighbours so that a border is one line and not a saw
    static int[,] ClsMap; static float[,,] ClsMem;
    static int Classify(int i, int j) { if (ClsMap == null) SoftenClasses(); return ClsMap[i, j]; }
    static void SoftenClasses()
    {
        var raw = new int[CELLS + 1, CELLS + 1]; Parallel.For(0, CELLS + 1, i => { for (int j = 0; j <= CELLS; j++) raw[i, j] = ClassifyRaw(i, j); });
        double[] w = { .06, .24, .4, .24, .06 }; var mem = new float[CELLS + 1, CELLS + 1, 3]; var map = new int[CELLS + 1, CELLS + 1];
        Parallel.For(0, CELLS + 1, i => { for (int j = 0; j <= CELLS; j++) for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) mem[i, j, raw[Math.Clamp(i + a, 0, CELLS), Math.Clamp(j + b, 0, CELLS)]] += (float)(w[a + 2] * w[b + 2]); for (int j = 0; j <= CELLS; j++) { int m = 0; for (int q = 1; q < 3; q++) if (mem[i, j, q] > mem[i, j, m]) m = q; map[i, j] = m; } });
        ClsMem = mem; ClsMap = map;
    }
    // where the border crosses the edge p-q of the grid (0..1 from p)
    static double ClassCut((int i, int j) p, (int i, int j) q)
    {
        int a = ClsMap[p.i, p.j], b = ClsMap[q.i, q.j]; double gp = ClsMem[p.i, p.j, a] - ClsMem[p.i, p.j, b], gq = ClsMem[q.i, q.j, b] - ClsMem[q.i, q.j, a], f = gp + gq < 1e-6 ? .5 : gp / (gp + gq);
        return Math.Clamp(f + (Hash(p.i * 7 + q.i, p.j * 13 + q.j) - .25) * .5, .07, .93);
    }
    static int ClassifyRaw(int i, int j)
    {
        double x = GX(i), y = GX(j), h = H[i, j], e = CoastE[i, j], cl = Cliff(x, y);
        double sx = (H[Math.Min(i + 1, CELLS), j] - H[Math.Max(i - 1, 0), j]) / (2 * GS), sy = (H[i, Math.Min(j + 1, CELLS)] - H[i, Math.Max(j - 1, 0)]) / (2 * GS), sl = Math.Sqrt(sx * sx + sy * sy);
        double vd = Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY));
        if (h > 1 && RoadD[i, j] > 2 && (sl > 0.62 || (vd < VR && h > 78 + Noise(x * .03, y * .03) * 26))) return 2;
        if (cl > 0.55 && e < 12 && h > -14 && h < 9) return 2;
        if (h < 0.5) return 1;
        if (cl < 0.5 && e < 44 + Noise(x * 0.02, y * 0.02) * 12 && h < 5.2 && RoadD[i, j] > 6 && Bay(x, y) < 0.4) return 1;
        return 0;
    }
    // layer weights of a terrain vertex for the blend shaders: (G, B) picks among the four layers
    static (double g, double b) Layers(int i, int j, int m)
    {
        double x = GX(i), y = GX(j), h = H[i, j], n = NoiseC(x * 0.022, y * 0.022), n2 = NoiseC(x * 0.06 + 31, y * 0.06 - 17), n3 = FbmC(x * 0.012 - 5, y * 0.012 + 2);
        if (m == 0)
        {   // 0 scrub grass, 1 meadow, 2 bare dirt, 3 lush grass
            double dirt = Smooth(1 - (RoadD[i, j] - 3) / 5) * 0.8, lush = Smooth((n3 + n * 0.3 + 0.12) / 0.35), g = Math.Max(dirt, lush); return (g, g > 0.5 ? (dirt > lush ? 0 : 1) : Smooth((n2 + 0.25) / 0.5));
        }
        if (m == 1) { double ed = CoastE[i, j]; if (h > 0.6) { double du = Smooth((ed - 27 + n * 8) / 9); return (du, du); } if (h > -0.5) return (1 - Smooth((h - .1) / .5), 0); return (0, Smooth((n - 0.1) / 0.4) * Smooth((-h - 2) / 3)); }
        double vd = Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY)); return vd < VR * 0.95 ? (Smooth((n2 + 0.05) / 0.5), 1) : (1, Smooth((n2 + 0.1) / 0.6));
    }
}
