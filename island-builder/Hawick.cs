using System.Text.Json;
// Hawick Gardens: GTA's hw1_27 construction site (Hawick, between Elgin Ave, Power St and the Los Santos Freeway, two bare
// frames and two yellow cranes) finished as a luxury residential complex, the way the Mile High Club block was finished:
//  - the site's construction entities are sunk and their collision neutralised (HawickStrip.cs), the old ground stays;
//  - a new levelled ground over the whole block (hawick_ground.json: a Laplace fill from the surrounding sidewalks, never
//    under the old dirt), paved forecourts and paths, lawns, a retaining wall with a railing where the block drops to the
//    freeway;
//  - two towers with curtain walls (Facade.cs): Tower A (16 storeys) holds the Sky Penthouse on its crown, Tower B the
//    Garden Residence on its sixth floor. Both are our own interiors (CustomApts.cs) whose glazed sides stand just behind
//    the facades, the way Rockstar's apartments sit behind the one-sided glass of their towers;
//  - the Spa & Pool: a glass pavilion with a 25 m pool and two hot tubs you can swim in (the water is a collision child
//    flagged MAP_RIVER, like Michael's pool), a sauna, a gym, loungers, a lounge;
//  - the park: lawns, trees, a promenade, benches, a fountain, a gazebo, lamps, hedges;
//  - out/hawick_data.h for Gori Online: the doors, and where its residents sit, swim, sunbathe, train and stroll.
// Frame: u across, v along, rotated by HG_H about (HG_X, HG_Y); z absolute.
static partial class Build
{
    public const double HG_X = 73.1, HG_Y = -400.3, HG_H = -19.5;
    const double HG_U = 63.7, HG_V = 76.4;                         // the block: |u| <= HG_U, |v| <= HG_V
    // towers (u0, v0, u1, v1), their lobby floor, storeys
    const double TA_U0 = -44, TA_V0 = 34, TA_U1 = -15.6, TA_V1 = 66, TA_Z = 45.25, TA_LOBBY = 6.0, TA_FH = 3.6, TA_CROWN = 4.9; const int TA_N = 14;
    const double TB_U0 = 10, TB_V0 = -60, TB_U1 = 35.4, TB_V1 = -26, TB_Z = 41.1, TB_LOBBY = 6.0, TB_FH = 4.0; const int TB_N = 10;
    public const double HG_SKY_Z = TA_Z + TA_LOBBY + TA_N * TA_FH, HG_GARDEN_Z = TB_Z + TB_LOBBY + 5 * TB_FH;   // the apartments' floors
    // the spa pavilion, its floor, the pool and the hot tubs
    const double SP_U0 = -6, SP_V0 = -14, SP_U1 = 56, SP_V1 = 24, SP_Z = 43.15, SP_H = 6.4;
    const double PL_U0 = 8, PL_V0 = -8, PL_U1 = 33, PL_V1 = 4, PL_DEPTH = 1.8, PL_WATER = -0.15;
    static readonly (double u0, double v0, double u1, double v1)[] HG_TUBS = { (38, -8, 43, -3), (38, -1, 43, 4) };
    static readonly int[] CH = { 235, 50, 0, 255 };

    static double[] HgGround; static double HgGu0, HgGv0, HgGst; static int HgGnu, HgGnv;
    static readonly List<(double u, double v)> HgWall = new();
    static double HgZ(double u, double v)
    {
        if (HgGround == null) return 42;
        double i = Math.Clamp((u - HgGu0) / HgGst, 0, HgGnu - 1.001), j = Math.Clamp((v - HgGv0) / HgGst, 0, HgGnv - 1.001);
        int a = (int)i, b = (int)j; double fa = i - a, fb = j - b;
        double Z(int x, int y) => HgGround[y * HgGnu + x];
        return (Z(a, b) * (1 - fa) + Z(a + 1, b) * fa) * (1 - fb) + (Z(a, b + 1) * (1 - fa) + Z(a + 1, b + 1) * fa) * fb;
    }
    // the site's own edges (2026-11-15): the inner line of the sidewalks round the block, from the game's collision
    // (IslandBuilder hwymat, scratchpad hwsite.py -> hawick_site.json: per metre, the edge and the sidewalk's top there).
    // Until then the block was the rectangle |u| <= HG_U, |v| <= HG_V: up to 2.7 m of the west sidewalk under our lawn and
    // hedges (its north end), strips of the old site left bare elsewhere (west middle, east north end)
    static List<(double k, double e, double z)> HgSW = new(), HgSE = new(), HgSN = new();
    static double HgEdge(List<(double k, double e, double z)> l, double k, double fallback, bool zOf = false)
    {
        if (l.Count == 0) return fallback;
        if (k <= l[0].k) return zOf ? l[0].z : l[0].e;
        for (int i = 1; i < l.Count; i++)
            if (k <= l[i].k)
            {
                double f = (k - l[i - 1].k) / (l[i].k - l[i - 1].k);
                return zOf ? l[i - 1].z + (l[i].z - l[i - 1].z) * f : l[i - 1].e + (l[i].e - l[i - 1].e) * f;
            }
        return zOf ? l[^1].z : l[^1].e;
    }
    static double HgEdgeW(double v) => HgEdge(HgSW, v, -HG_U);
    static double HgEdgeE(double v) => HgEdge(HgSE, v, HG_U);
    static double HgEdgeN(double u) => HgEdge(HgSN, u, HG_V);
    static bool HgInSite(double u, double v, double m = 0) => u >= HgEdgeW(v) + m && u <= HgEdgeE(v) - m && v <= HgEdgeN(u) - m && v >= -HG_V + m;
    static bool InBox(double u, double v, double u0, double v0, double u1, double v1, double m = 0) => u >= u0 - m && u <= u1 + m && v >= v0 - m && v <= v1 + m;
    // where the apartments' window walls stand against the towers' curtain walls (side, from, to along it; apartment storey
    // z0..z1): there the curtain wall is real glass, the opaque reflective one would show from inside the flat
    static readonly (char side, double a0, double a1)[] HG_SKY_GLASS = { ('E', 41.8, 66), ('W', 49.8, 66), ('N', -44, -15.6) };
    static readonly (char side, double a0, double a1)[] HG_GARDEN_GLASS = { ('E', -44.2, -26), ('W', -38.2, -26), ('N', 10, 35.4) };
    static bool HgBuilding(double u, double v, double m = 0) =>
        InBox(u, v, TA_U0, TA_V0, TA_U1, TA_V1, m) || InBox(u, v, TB_U0, TB_V0, TB_U1, TB_V1, m) || InBox(u, v, SP_U0, SP_V0, SP_U1, SP_V1, m);
    // the freeway's on-ramp (fwy_01) runs in a trench through the block's south-east corner, at z 33-34 under a park at 40:
    // its kerb (from its collision, IslandBuilder hwyroad) in the frame, west to east. South of it there is no park: the
    // ground stops there and a granite retaining wall with a railing drops to the road.
    static readonly (double u, double v)[] HG_RAMP = { (4, -82.0), (8, -79.5), (12, -77.0), (16, -74.3), (20, -71.5), (24, -68.6), (28, -66.0),
        (32, -63.7), (40, -60.2), (48, -57.3), (56, -54.4), (64, -51.1), (70, -48.9) };
    const double HG_RAMP_Z = 33.8, HG_RAMP_GAP = 0.4;   // the road under the wall's foot; the wall stands this far back from the kerb
    static double HgRampV(double u)
    {
        if (u <= HG_RAMP[0].u) return HG_RAMP[0].v + (u - HG_RAMP[0].u) * 0.62 + HG_RAMP_GAP;
        for (int k = 1; k < HG_RAMP.Length; k++)
            if (u <= HG_RAMP[k].u)
            {
                var (a, b) = (HG_RAMP[k - 1], HG_RAMP[k]);
                return a.v + (b.v - a.v) * (u - a.u) / (b.u - a.u) + HG_RAMP_GAP;
            }
        return HG_RAMP[^1].v + HG_RAMP_GAP;
    }
    static bool HgOverRamp(double u, double v, double m = 0) => v < HgRampV(u) + m;
    // the park's layout: what is paved (forecourt, promenade, paths, aprons, the driveway); the rest is lawn
    static readonly (double u, double v, double r) HG_FOUNTAIN = (-31, -21, 9);
    static bool HgPaved(double u, double v) => HgPavedRect(u, v) || Math.Pow(u - HG_FOUNTAIN.u, 2) + Math.Pow(v - HG_FOUNTAIN.v, 2) < HG_FOUNTAIN.r * HG_FOUNTAIN.r;
    static bool HgPavedRect(double u, double v)   // all of it but the fountain's round square
    {
        if (v > 24) return !(InBox(u, v, -60, 28, -48, 72) || InBox(u, v, 0, 30, 58, 40));    // the forecourt along the north street, two lawns in it
        if (InBox(u, v, -34, -76, -28, 26)) return true;                                        // the promenade (north-south)
        if (InBox(u, v, -64, -24, -6, -18)) return true;                                        // the cross path to the spa
        if (InBox(u, v, SP_U0 - 4, SP_V0 - 4, SP_U1 + 4, SP_V1 + 4)) return true;              // round the pavilion
        if (InBox(u, v, TB_U0 - 4, TB_V0 - 4, TB_U1 + 4, TB_V1 + 4)) return true;              // round Tower B
        if (InBox(u, v, TB_U1, -32.5, 64, -26)) return true;                                   // the driveway to Tower B's garage (the street's railing ends at v -32)
        if (InBox(u, v, -28, -39, TB_U0, -33)) return true;                                    // the path from the promenade to Tower B's lobby
        if (InBox(u, v, -64, -4, -48, 2)) return true;                                         // the west gate
        if (InBox(u, v, -64, 47, TA_U0, 57)) return true;                                     // the driveway to Tower A's garage
        return false;
    }

    static void BuildHawick(string dir)
    {
        var jp = Path.Combine(dir, "hawick_ground.json");
        if (!File.Exists(jp)) { Console.WriteLine("hawick: no hawick_ground.json, skipped"); return; }
        var jg = JsonDocument.Parse(File.ReadAllText(jp)).RootElement;
        HgGu0 = jg.GetProperty("u0").GetDouble(); HgGv0 = jg.GetProperty("v0").GetDouble(); HgGst = jg.GetProperty("step").GetDouble();
        HgGnu = jg.GetProperty("nu").GetInt32(); HgGnv = jg.GetProperty("nv").GetInt32();
        HgGround = jg.GetProperty("z").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        foreach (var w in jg.GetProperty("wall").EnumerateArray()) HgWall.Add((w[0].GetDouble(), w[1].GetDouble()));
        var sp = Path.Combine(dir, "hawick_site.json");
        if (File.Exists(sp))
        {
            var js = JsonDocument.Parse(File.ReadAllText(sp)).RootElement;
            List<(double k, double e, double z)> Read(string side, Func<double, double, bool> ok) => js.GetProperty(side).EnumerateArray()
                .Select(a => (k: a[0].GetDouble(), e: a[1].GetDouble(), z: a[2].ValueKind == JsonValueKind.Number ? a[2].GetDouble() : double.NaN))
                .Where(a => ok(a.k, a.e)).ToList();
            // (the corners: past the other side's sidewalk the scan met the cross street at once; those samples are left out)
            HgSW = Read("W", (k, e) => k <= 76.5 && k >= -HG_V - 1); HgSE = Read("E", (k, e) => k <= 76.5 && k >= -HG_V - 1); HgSN = Read("N", (k, e) => e > 70);
            foreach (var l in new[] { HgSW, HgSE, HgSN })   // a missing sidewalk height: the neighbour's
                for (int i = 0; i < l.Count; i++) if (double.IsNaN(l[i].z)) l[i] = (l[i].k, l[i].e, i > 0 ? l[i - 1].z : l.FirstOrDefault(q => !double.IsNaN(q.z)).z);
            Console.WriteLine($"hawick: site edges W {HgSW.Count} E {HgSE.Count} N {HgSN.Count}");
        }
        double ox = FrX, oy = FrY, oh = FrH;
        FrX = HG_X; FrY = HG_Y; FrH = HG_H;
        try
        {
            HgGroundMesh();
            HgTower("a", TA_U0, TA_V0, TA_U1, TA_V1, TA_Z, TA_LOBBY, TA_FH, TA_N, TA_CROWN, 'N', -29.8);
            HgTower("b", TB_U0, TB_V0, TB_U1, TB_V1, TB_Z, TB_LOBBY, TB_FH, TB_N, 0, 'W', -36);
            HgPavilion();
            HgPark();
        }
        finally { FrX = ox; FrY = oy; FrH = oh; }
        Console.WriteLine($"hawick: towers, spa, park; {HgBenches.Count} benches, {HgLoungers.Count} loungers");
    }

    // ---------------------------------------------------------------- the ground
    static void HgGroundMesh()
    {
        var md = new Model { Name = "islaneon_hg_ground", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 700 };
        var pave = md.Get("stucco", Tex("isn_plaza_paving", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s"));
        var grass = md.Get("stucco", Tex("im_grass13bdeep", "im_grass13bdeep_1a_n"));
        var coll = Colls.TryGetValue((93, 93), out var cc) ? cc : Colls[(93, 93)] = new Coll();
        const double S = 2.0, LIFT = 0.12;
        // the grid lines: every 2 m, plus every edge of the paved layout (so the paths' edges are straight, not stepped),
        // and every half metre round the fountain's round square
        var us = new SortedSet<double>(); var vs = new SortedSet<double>();
        const double GU = 68, GV = 79;   // the grid covers the site's edges (they bulge past the old rectangle)
        for (double a = -GU; a < GU - 0.01; a += S) us.Add(Math.Round(a, 2));
        for (double a = -HG_V; a < GV - 0.01; a += S) vs.Add(Math.Round(a, 2));
        us.Add(GU); vs.Add(GV);
        foreach (var a in new[] { -60.0, -48, 0, 58, -34, -28, -64, -6, SP_U0 - 4, SP_U1 + 4, TB_U0 - 4, TB_U1 + 4, TB_U1, 64, TB_U0, -28, TA_U0 }) if (Math.Abs(a) < GU) us.Add(a);
        foreach (var a in new[] { 24.0, 28, 72, 30, 40, -76, 26, -24, -18, SP_V0 - 4, SP_V1 + 4, TB_V0 - 4, TB_V1 + 4, -32.5, -26, -39, -33, -4, 2, 47, 57 }) if (a > -HG_V && a < GV) vs.Add(a);
        for (double a = HG_FOUNTAIN.u - HG_FOUNTAIN.r - 1; a <= HG_FOUNTAIN.u + HG_FOUNTAIN.r + 1; a += 0.5) us.Add(a);
        for (double a = HG_FOUNTAIN.v - HG_FOUNTAIN.r - 1; a <= HG_FOUNTAIN.v + HG_FOUNTAIN.r + 1; a += 0.5) vs.Add(a);
        var ua = us.ToArray(); var va = vs.ToArray();
        for (int iu = 0; iu + 1 < ua.Length; iu++)
            for (int iv = 0; iv + 1 < va.Length; iv++)
            {
                double u = ua[iu], u1 = ua[iu + 1], v = va[iv], v1 = va[iv + 1], cu = (u + u1) / 2, cv = (v + v1) / 2;
                if (u1 - u < 0.05 || v1 - v < 0.05) continue;
                if (HgBuilding(cu, cv, -0.5)) continue;   // the buildings stand on their own plinths
                // a cell the site's edge crosses (or outside it): cut along the edge (and the ramp's wall), the sidewalk beyond
                // stays the game's own
                if (!(u >= Math.Max(HgEdgeW(v), HgEdgeW(v1)) && u1 <= Math.Min(HgEdgeE(v), HgEdgeE(v1)) && v1 <= Math.Min(HgEdgeN(u), HgEdgeN(u1))))
                {
                    double w0 = HgEdgeW(v), w1 = HgEdgeW(v1), q0 = HgEdgeE(v), q1 = HgEdgeE(v1), n0 = HgEdgeN(u), n1 = HgEdgeN(u1), r0 = HgRampV(u), r1 = HgRampV(u1);
                    double uu = u, uu1 = u1, vv = v, vv1 = v1;
                    var cuts = new List<Func<double, double, double>> {
                        (pu, pv) => pu - (w0 + (w1 - w0) * (pv - vv) / (vv1 - vv)),
                        (pu, pv) => (q0 + (q1 - q0) * (pv - vv) / (vv1 - vv)) - pu,
                        (pu, pv) => (n0 + (n1 - n0) * (pu - uu) / (uu1 - uu)) - pv,
                        (pu, pv) => pv - (r0 + (r1 - r0) * (pu - uu) / (uu1 - uu)),
                        (pu, pv) => pv + HG_V };
                    var poly = new List<(double u, double v)> { (u, v), (u1, v), (u1, v1), (u, v1) };
                    foreach (var f in cuts)
                    {
                        var nxt = new List<(double u, double v)>();
                        for (int k = 0; k < poly.Count; k++)
                        {
                            var a = poly[k]; var bq = poly[(k + 1) % poly.Count]; double fa = f(a.u, a.v), fb = f(bq.u, bq.v);
                            if (fa >= 0) nxt.Add(a);
                            if ((fa >= 0) != (fb >= 0)) { double t2 = fa / (fa - fb); nxt.Add((a.u + (bq.u - a.u) * t2, a.v + (bq.v - a.v) * t2)); }
                        }
                        poly = nxt; if (poly.Count < 3) break;
                    }
                    if (poly.Count < 3) continue;
                    double area = 0; for (int k = 0; k < poly.Count; k++) { var a = poly[k]; var bq = poly[(k + 1) % poly.Count]; area += a.u * bq.v - bq.u * a.v; }
                    if (Math.Abs(area) < 0.01) continue;
                    double pcu = poly.Average(q => q.u), pcv = poly.Average(q => q.v);
                    bool pv2 = HgPaved(pcu, pcv); var pp = pv2 ? pave : grass; double tt = pv2 ? 6.0 : 8.0;
                    int vb = pp.Verts.Count, cb = coll.Vs.Count;
                    foreach (var q in poly)
                    {
                        double qz = HgZ(q.u, q.v) + LIFT;
                        pp.Verts.Add(Vx(q.u, q.v, qz, 0, 0, 1, q.u / tt, -q.v / tt, 1, 0, 0, CH));
                        var w = MhcW(q.u, q.v); coll.Vs.Add((w.x, w.y, qz));
                    }
                    for (int k = 1; k + 1 < poly.Count; k++)
                    {
                        pp.Idx.AddRange(new[] { vb, vb + k, vb + k + 1 });
                        coll.Tris.Add((cb, cb + k, cb + k + 1, pv2 ? M_CONCRETE : M_GRASS));
                    }
                    continue;
                }
                // the ramp: nothing south of its wall, and the cells it crosses cut along it
                double e0 = HgRampV(u), e1 = HgRampV(u1);
                if (v1 <= Math.Min(e0, e1) + 0.01) continue;
                double vb0 = Math.Min(Math.Max(v, e0), v1), vb1 = Math.Min(Math.Max(v, e1), v1);
                // the rim of the fountain's round square: the cell is cut along the circle (paving inside, lawn outside); whole
                // half-metre cells left it with saw teeth
                double Fc(double pu, double pv) => Math.Sqrt(Math.Pow(pu - HG_FOUNTAIN.u, 2) + Math.Pow(pv - HG_FOUNTAIN.v, 2)) - HG_FOUNTAIN.r;
                var quad = new[] { (u: u, v: v), (u: u1, v: v), (u: u1, v: v1), (u: u, v: v1) };
                var fc = quad.Select(q => Fc(q.u, q.v)).ToArray();
                if (vb0 <= v + 1e-6 && vb1 <= v + 1e-6 && fc.Any(x => x < 0) && fc.Any(x => x > 0) && !HgPavedRect(cu, cv))
                {
                    foreach (int sign in new[] { -1, 1 })
                    {
                        var poly = new List<(double u, double v)>();
                        for (int k = 0; k < 4; k++)
                        {
                            int n = (k + 1) % 4; double da = sign * fc[k], db = sign * fc[n];
                            if (da >= 0) poly.Add(quad[k]);
                            if ((da >= 0) != (db >= 0)) { double f = da / (da - db); poly.Add((quad[k].u + (quad[n].u - quad[k].u) * f, quad[k].v + (quad[n].v - quad[k].v) * f)); }
                        }
                        if (poly.Count < 3) continue;
                        var pp = sign < 0 ? pave : grass; double tt = sign < 0 ? 6.0 : 8.0;
                        int vb = pp.Verts.Count, cb = coll.Vs.Count;
                        foreach (var q in poly)
                        {
                            double qz = HgZ(q.u, q.v) + LIFT;
                            pp.Verts.Add(Vx(q.u, q.v, qz, 0, 0, 1, q.u / tt, -q.v / tt, 1, 0, 0, CH));
                            var w = MhcW(q.u, q.v); coll.Vs.Add((w.x, w.y, qz));
                        }
                        for (int k = 1; k + 1 < poly.Count; k++)
                        {
                            pp.Idx.AddRange(new[] { vb, vb + k, vb + k + 1 });
                            coll.Tris.Add((cb, cb + k, cb + k + 1, sign < 0 ? M_CONCRETE : M_GRASS));
                        }
                    }
                    continue;
                }
                bool paved = HgPaved(cu, Math.Max(cv, (vb0 + vb1) / 2 + 0.01));
                var part = paved ? pave : grass; double t = paved ? 6.0 : 8.0;
                double z00 = HgZ(u, vb0) + LIFT, z10 = HgZ(u1, vb1) + LIFT, z11 = HgZ(u1, v1) + LIFT, z01 = HgZ(u, v1) + LIFT;
                // normal from the slope
                double nx = -((z10 - z00) + (z11 - z01)) / (2 * (u1 - u)), ny = -((z01 - z00) + (z11 - z10)) / (2 * (v1 - v)), nl = Math.Sqrt(nx * nx + ny * ny + 1);
                Quad(part, Vx(u, vb0, z00, nx / nl, ny / nl, 1 / nl, u / t, -vb0 / t, 1, 0, 0, CH), Vx(u1, vb1, z10, nx / nl, ny / nl, 1 / nl, u1 / t, -vb1 / t, 1, 0, 0, CH),
                           Vx(u1, v1, z11, nx / nl, ny / nl, 1 / nl, u1 / t, -v1 / t, 1, 0, 0, CH), Vx(u, v1, z01, nx / nl, ny / nl, 1 / nl, u / t, -v1 / t, 1, 0, 0, CH));
                int b = coll.Vs.Count;
                foreach (var (pu, pv, pz) in new[] { (u, vb0, z00), (u1, vb1, z10), (u1, v1, z11), (u, v1, z01) }) { var w = MhcW(pu, pv); coll.Vs.Add((w.x, w.y, pz)); }
                int m = paved ? M_CONCRETE : M_GRASS;
                coll.Tris.Add((b, b + 1, b + 2, m)); coll.Tris.Add((b, b + 2, b + 3, m));
            }
        // the site's edge: where our ground and the sidewalk beyond are not at one height (the east side's north half stands up
        // to 2 m over its sidewalk), a granite face between them, seen from both sides; above knee height it collides
        {
            var edgeM = md.Get("stucco", FacGranite());
            void Seg(double au, double av, double az, double bu, double bv, double bz)
            {
                double oa = HgZ(au, av) + LIFT, ob = HgZ(bu, bv) + LIFT;
                if (Math.Abs(oa - az) < 0.12 && Math.Abs(ob - bz) < 0.12) return;
                double lo0 = Math.Min(oa, az) - 0.05, hi0 = Math.Max(oa, az), lo1 = Math.Min(ob, bz) - 0.05, hi1 = Math.Max(ob, bz);
                double du = bu - au, dv = bv - av, len = Math.Sqrt(du * du + dv * dv); if (len < 0.01) return;
                double nx = dv / len, ny = -du / len;
                Quad(edgeM, Vx(au, av, lo0, nx, ny, 0, 0, -lo0 / 2, du / len, dv / len, 0, CH), Vx(bu, bv, lo1, nx, ny, 0, len / 2, -lo1 / 2, du / len, dv / len, 0, CH),
                            Vx(bu, bv, hi1, nx, ny, 0, len / 2, -hi1 / 2, du / len, dv / len, 0, CH), Vx(au, av, hi0, nx, ny, 0, 0, -hi0 / 2, du / len, dv / len, 0, CH));
                Quad(edgeM, Vx(bu, bv, lo1, -nx, -ny, 0, 0, -lo1 / 2, -du / len, -dv / len, 0, CH), Vx(au, av, lo0, -nx, -ny, 0, len / 2, -lo0 / 2, -du / len, -dv / len, 0, CH),
                            Vx(au, av, hi0, -nx, -ny, 0, len / 2, -hi0 / 2, -du / len, -dv / len, 0, CH), Vx(bu, bv, hi1, -nx, -ny, 0, 0, -hi1 / 2, -du / len, -dv / len, 0, CH));
                if (Math.Max(hi0 - lo0, hi1 - lo1) > 0.5)
                {
                    int b = coll.Vs.Count;
                    foreach (var (pu, pv, pz) in new[] { (au, av, lo0), (bu, bv, lo1), (bu, bv, hi1), (au, av, hi0) }) { var w = MhcW(pu, pv); coll.Vs.Add((w.x, w.y, pz)); }
                    coll.Tris.Add((b, b + 1, b + 2, M_CONCRETE)); coll.Tris.Add((b, b + 2, b + 3, M_CONCRETE));
                    coll.Tris.Add((b, b + 2, b + 1, M_CONCRETE)); coll.Tris.Add((b, b + 3, b + 2, M_CONCRETE));
                }
            }
            double vNW = HgEdgeN(HgEdgeW(HG_V)), vNE = HgEdgeN(HgEdgeE(HG_V));
            for (double v = -HG_V; v < vNW - 0.01; v += 1)
            {
                double v1 = Math.Min(v + 1, vNW);
                if (HgOverRamp(HgEdgeW(v), v) || HgOverRamp(HgEdgeW(v1), v1)) continue;
                Seg(HgEdgeW(v), v, HgEdge(HgSW, v, 0, true), HgEdgeW(v1), v1, HgEdge(HgSW, v1, 0, true));
            }
            for (double v = -HG_V; v < vNE - 0.01; v += 1)
            {
                double v1 = Math.Min(v + 1, vNE);
                if (HgOverRamp(HgEdgeE(v), v) || HgOverRamp(HgEdgeE(v1), v1)) continue;
                Seg(HgEdgeE(v1), v1, HgEdge(HgSE, v1, 0, true), HgEdgeE(v), v, HgEdge(HgSE, v, 0, true));
            }
            double uW = HgEdgeW(vNW), uE = HgEdgeE(vNE);
            for (double u = uW; u < uE - 0.01; u += 1)
            {
                double u1 = Math.Min(u + 1, uE);
                Seg(u1, HgEdgeN(u1), HgEdge(HgSN, u1, 0, true), u, HgEdgeN(u), HgEdge(HgSN, u, 0, true));
            }
        }
        // kerbs where paving meets lawn: a low granite edge (visual only)
        var kerb = FacGranite();
        // the retaining wall where the block drops to the freeway: a concrete face down to the low side, a railing on top
        var wallM = md.Get("stucco", FacGranite());   // stone cladding (plain concrete read as a flat grey slab from the freeway)
        var alu = FacAlu();
        var wallSet = HgWall.Select(w => (Math.Round(w.u), Math.Round(w.v))).ToHashSet();
        foreach (var (wu, wv) in HgWall.OrderBy(w => w.u))
        {
            if (Math.Abs(wv + HG_V) > 1.5) continue;   // the south edge
            if (HgRampV(wu + 1) > -HG_V - 0.2) continue;   // there the ramp's own wall stands, further in
            double a0 = wu - 1, a1 = wu + 1, v = -HG_V + 0.05, top = HgZ(wu, -HG_V + 1) + LIFT;
            Rect(wallM, a0, v, 32.5, a1 - a0, 0, 0, 0, 0, top - 32.5, 2, 2, 0, 0, -1, -1, CH);   // facing south (out)
            BlockR(md, "stucco", alu, a0, v + 0.05, top + 1.0, a1, v + 0.12, top + 1.08, 1, CH);
            BlockR(md, "stucco", alu, wu - 0.03, v + 0.05, top, wu + 0.03, v + 0.11, top + 1.0, 1, CH);
            CollR(a0, v, top, a1, v + 0.15, top + 1.1, M_CONCRETE, (93, 94));
        }
        // the ramp's retaining wall: granite from the park down to the road, facing the ramp, a railing on top
        for (double k0 = 0; k0 < HG_U - 0.01; k0 += 2)
        {
            double a0 = k0, a1 = Math.Min(k0 + 2, HG_U), e0 = HgRampV(a0), e1 = HgRampV(a1);
            if (e1 < -HG_V - 0.2) continue;   // still south of the block: the south wall
            if (e0 < -HG_V) { a0 += (-HG_V - e0) / (e1 - e0) * (a1 - a0); e0 = -HG_V; }
            double t0 = HgZ(a0, e0) + LIFT, t1 = HgZ(a1, e1) + LIFT, bot = HG_RAMP_Z - 0.3;
            var p = wallM;   // the face: a quad whose top follows the ground
            double du = a1 - a0, dv = e1 - e0, len = Math.Sqrt(du * du + dv * dv), nx = dv / len, ny = -du / len;   // out, towards the road
            int[] vc = CH;
            Quad(p, Vx(a0, e0, bot, nx, ny, 0, a0 / 2, -bot / 2, du / len, dv / len, 0, vc), Vx(a1, e1, bot, nx, ny, 0, (a0 + len) / 2, -bot / 2, du / len, dv / len, 0, vc),
                    Vx(a1, e1, t1, nx, ny, 0, (a0 + len) / 2, -t1 / 2, du / len, dv / len, 0, vc), Vx(a0, e0, t0, nx, ny, 0, a0 / 2, -t0 / 2, du / len, dv / len, 0, vc));
            // its coping: a granite cap 0.35 m wide on top
            double cx = -nx * 0.35, cy = -ny * 0.35;
            Quad(p, Vx(a0, e0, t0 + 0.05, 0, 0, 1, a0 / 2, e0 / 2, 1, 0, 0, vc), Vx(a1, e1, t1 + 0.05, 0, 0, 1, a1 / 2, e1 / 2, 1, 0, 0, vc),
                    Vx(a1 + cx, e1 + cy, t1 + 0.05, 0, 0, 1, a1 / 2, (e1 + cy) / 2, 1, 0, 0, vc), Vx(a0 + cx, e0 + cy, t0 + 0.05, 0, 0, 1, a0 / 2, (e0 + cy) / 2, 1, 0, 0, vc));
            // the railing: a top rail and posts every 2 m, like the south wall's
            var rail = md.Get("stucco", alu);
            foreach (var (z0, z1) in new[] { (1.0, 1.08), (0.5, 0.56) })
            {
                double ox = -nx * 0.15, oy = -ny * 0.15;
                Quad(rail, Vx(a0 + ox, e0 + oy, t0 + z0, nx, ny, 0, 0, 0, 1, 0, 0, vc), Vx(a1 + ox, e1 + oy, t1 + z0, nx, ny, 0, len, 0, 1, 0, 0, vc),
                           Vx(a1 + ox, e1 + oy, t1 + z1, nx, ny, 0, len, 0.1, 1, 0, 0, vc), Vx(a0 + ox, e0 + oy, t0 + z1, nx, ny, 0, 0, 0.1, 1, 0, 0, vc));
                Quad(rail, Vx(a1 + ox, e1 + oy, t1 + z0, -nx, -ny, 0, 0, 0, 1, 0, 0, vc), Vx(a0 + ox, e0 + oy, t0 + z0, -nx, -ny, 0, len, 0, 1, 0, 0, vc),
                           Vx(a0 + ox, e0 + oy, t0 + z1, -nx, -ny, 0, len, 0.1, 1, 0, 0, vc), Vx(a1 + ox, e1 + oy, t1 + z1, -nx, -ny, 0, 0, 0.1, 1, 0, 0, vc));
            }
            BlockR(md, "stucco", alu, a0 - nx * 0.15 - 0.03, e0 - ny * 0.15 - 0.03, t0, a0 - nx * 0.15 + 0.03, e0 - ny * 0.15 + 0.03, t0 + 1.08, 1, CH);
            // collision: the face, the cap, and the railing as a wall 1.1 m high
            int b = coll.Vs.Count;
            foreach (var (pu, pv, pz) in new[] { (a0, e0, bot), (a1, e1, bot), (a1, e1, t1 + 1.1), (a0, e0, t0 + 1.1) }) { var w = MhcW(pu, pv); coll.Vs.Add((w.x, w.y, pz)); }
            coll.Tris.Add((b, b + 1, b + 2, M_CONCRETE)); coll.Tris.Add((b, b + 2, b + 3, M_CONCRETE));
            coll.Tris.Add((b, b + 2, b + 1, M_CONCRETE)); coll.Tris.Add((b, b + 3, b + 2, M_CONCRETE));
        }
        Models.Add(md); var wo = MhcW(0, 0); Ents.Add((md.Name, wo.x, wo.y, 0, FrH, 700));
    }

    // ---------------------------------------------------------------- the towers
    public static readonly Dictionary<string, (double x, double y, double z, double h)> HgDoors = new();
    static double HgHeading(double du, double dv)   // world heading of a direction in the frame
    {
        double r = FrH * Math.PI / 180, dx = du * Math.Cos(r) - dv * Math.Sin(r), dy = du * Math.Sin(r) + dv * Math.Cos(r);
        return (Math.Atan2(-dx, dy) * 180 / Math.PI + 360) % 360;
    }
    static void HgTower(string tag, double u0, double v0, double u1, double v1, double zb, double lobby, double fh, int floors, double crown, char door, double doorAt)
    {
        var md = new Model { Name = "islaneon_hg_tower" + tag, Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 3000 };
        var gran = FacGranite(); var alu = FacAlu(); var dark = FacDark();
        var key = (93, tag == "a" ? 95 : 96);
        double zl = zb + lobby, zTop = zl + floors * fh + crown;
        double gmin = new[] { HgZ(u0, v0), HgZ(u1, v0), HgZ(u0, v1), HgZ(u1, v1) }.Min();
        // ---- the base. Until 2026-11-14 the ground storey was one glass box as wide as the tower: the tower stood on window
        // mullions, the hall and the street behind it showed from every side, and the garage door sat inside that box behind
        // the plinth (no way in for a car) under the data center's sign. Now: a granite plinth and piers every 6 m (under
        // the fins of the body), a white fascia where the tower lands on them, dark glazing over a stone course between the
        // piers, the hall as a room behind clear glass on the door's side only, and the garage as an opening in the wall at
        // street level, at the end of its driveway.
        var marble = Tex("dlc19_xj_marble_07", "xj_iedlc_flatnormal_n", "nk_vw_pent_marble_01_s");
        var render = Tex("nk_vw_pent_plaster_white_01_ab", "nk_vw_pent_plaster_white_01_n", "nk_vw_pent_plaster_white_01_s");
        var walnut = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s");
        double zc = zl - 0.6;
        char gs = tag == "a" ? 'W' : 'E'; double ga = tag == "a" ? 52 : -29.3, gh = tag == "a" ? 3.5 : 2.9; const double gH = 3.6;
        double gFace = gs == 'W' ? u0 : u1, gSgn = gs == 'W' ? -1 : 1;
        double gzf = HgZ(gFace + gSgn * 1.0, ga) + 0.12;   // the garage's floor: street level
        double Lo(char sd) => sd == 'S' || sd == 'N' ? u0 : v0;
        double Hi(char sd) => sd == 'S' || sd == 'N' ? u1 : v1;
        const double HALL = 9.0, HALL_D = 11.0;   // the hall: this far either side of the door, this deep
        double hall0 = Math.Max(Lo(door) + 0.6, doorAt - HALL), hall1 = Math.Min(Hi(door) - 0.6, doorAt + HALL);
        // the apartment storey's outside: the same reflective curtain wall, 3 cm in front of the clear glass. Until 2026-11-15
        // that storey was clear glass only, and the flat behind it is not drawn from outside (an interior), so from the street
        // you saw through the tower there (sky, trees, the roof plant): the towers looked broken. Gori Online hides this
        // model while you are in the flat (NewApartmentsRt.inc NAPT_HIDE), so from inside the glass is clear
        var skin = new Model { Name = "islaneon_hg_tower" + tag + "_skin", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 3000 };
        var night = new Model { Name = "islaneon_hg_tower" + tag + "_night", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 3000 };   // (shown at night by Gori Online, NightModelsTick)
        foreach (char s0 in "SNEW")
        {
            bool alongU = s0 == 'S' || s0 == 'N';
            double a0 = Lo(s0), a1 = Hi(s0), at = s0 == 'S' ? v0 : s0 == 'N' ? v1 : s0 == 'W' ? u0 : u1, o = s0 == 'S' || s0 == 'W' ? -1 : 1;
            // a block from a..b along the face, d0..d1 out of it
            void Out(Dictionary<string, string> tex, double a, double b, double d0, double d1, double z0, double z1)
            {
                double lo = at + o * d0, hi = at + o * d1; if (lo > hi) (lo, hi) = (hi, lo);
                if (alongU) BlockR(md, "stucco", tex, a, lo, z0, b, hi, z1, 2, CM); else BlockR(md, "stucco", tex, lo, a, z0, hi, b, z1, 2, CM);
            }
            var cuts = new List<(double a0, double a1, char kind)>();
            if (s0 == door) cuts.Add((hall0, hall1, 'h'));
            if (s0 == gs) cuts.Add((ga - gh, ga + gh, 'g'));
            double cur = a0;
            foreach (var c in cuts.OrderBy(c => c.a0).Append((a0: a1, a1: a1, kind: 'e')))
            {
                if (c.a0 - cur > 0.01)
                {   // wall: the plinth (0.3 proud, its top a ledge), a stone course, dark glazing up to the fascia
                    double p0 = cur == a0 ? cur - 0.3 : cur, p1 = c.a0 == a1 ? c.a0 + 0.3 : c.a0;
                    FaceR(md, gran, s0, u0 - 0.3, v0 - 0.3, u1 + 0.3, v1 + 0.3, p0, p1, gmin - 0.5, zb, 2, 2, zb, CM);
                    if (alongU) TopR(md, "stucco", gran, p0, Math.Min(at, at + o * 0.3), p1, Math.Max(at, at + o * 0.3), zb, 2, CM);
                    else TopR(md, "stucco", gran, Math.Min(at, at + o * 0.3), p0, Math.Max(at, at + o * 0.3), p1, zb, 2, CM);
                    FaceR(md, gran, s0, u0, v0, u1, v1, cur, c.a0, zb, zb + 0.9, 2, 2, zb, CM);
                    FaceR(md, dark, s0, u0, v0, u1, v1, cur, c.a0, zb + 0.9, zc, 6, zc - zb - 0.9, zb + 0.9, CM);
                    Out(alu, cur, c.a0, 0, 0.08, zb + 0.86, zb + 0.94);   // the sill
                }
                if (c.kind == 'h')
                {   // the hall's front: the plinth under it, clear glass in slim aluminium frames
                    FaceR(md, gran, s0, u0 - 0.3, v0 - 0.3, u1 + 0.3, v1 + 0.3, c.a0, c.a1, gmin - 0.5, zb, 2, 2, zb, CM);
                    if (alongU) TopR(md, "stucco", gran, c.a0, Math.Min(at, at + o * 0.3), c.a1, Math.Max(at, at + o * 0.3), zb, 2, CM);
                    else TopR(md, "stucco", gran, Math.Min(at, at + o * 0.3), c.a0, Math.Max(at, at + o * 0.3), c.a1, zb, 2, CM);
                    for (double a = c.a0; a < c.a1 - 0.01; a += 3)
                    {
                        double b = Math.Min(a + 3, c.a1);
                        bool doorBay = b > doorAt - 3.0 + 0.01 && a < doorAt + 3.0 - 0.01;
                        var (p0u, p0v, p1u, p1v) = alongU ? (a, at, b, at) : (at, a, at, b);
                        PaneR(md, p0u, p0v, p1u, p1v, doorBay ? zb + 3.2 : zb, zc);
                        Out(alu, a - 0.07, a + 0.07, -0.07, 0.07, doorBay && a > doorAt - 3.0 + 0.01 ? zb + 3.2 : zb, zc);
                    }
                    Out(alu, c.a1 - 0.07, c.a1 + 0.07, -0.07, 0.07, zb, zc);
                }
                if (c.kind == 'g')
                {   // the garage: open from the street up to its head, the wall on over it, a pier either side
                    FaceR(md, gran, s0, u0, v0, u1, v1, c.a0, c.a1, gzf + gH, zc, 2, 2, zb, CM);
                    foreach (double pa in new[] { c.a0 - 0.45, c.a1 + 0.45 })
                        if (pa > a0 + 1.0 && pa < a1 - 1.0) Out(gran, pa - 0.45, pa + 0.45, 0, 0.45, gmin - 0.5, zc);
                }
                cur = c.a1;
            }
            // the piers: under the body's fins, not in the doorway or the garage's mouth
            for (double a = a0 + 6; a < a1 - 0.2; a += 6)
            {
                if (s0 == door && Math.Abs(a - doorAt) < 3.5) continue;
                if (s0 == gs && a > ga - gh - 1.0 && a < ga + gh + 1.0) continue;
                Out(gran, a - 0.45, a + 0.45, 0, 0.45, gmin - 0.5, zc);
                {   // at night a wall washer at the pier's foot lights the tower up its fin (NightLights.cs)
                    double wwo = at + o * 1.1, wz = HgZ(alongU ? a : wwo, alongU ? wwo : a) + 0.2;
                    if (alongU) WallWash(md, a, wwo, wz, 0, -o * 0.1, 225, 236, 255); else WallWash(md, wwo, a, wz, -o * 0.1, 0, 225, 236, 255);
                }
            }
        }
        foreach (var (cu, cv) in new[] { (u0, v0), (u1, v0), (u0, v1), (u1, v1) })
            BlockR(md, "stucco", gran, cu - 0.5, cv - 0.5, gmin - 0.5, cu + 0.5, cv + 0.5, zc, 2, CM);
        Band(md, render, u0, v0, u1, v1, 0.5, zc, zl, 2);
        {   // the hall behind the glass: marble floor, a ceiling of light, white walls, the lift wall in walnut with brass
            // doors facing the entrance, the concierge desk, sofas, plants
            bool au = door == 'S' || door == 'N';
            double sgn0 = door == 'N' || door == 'E' ? 1 : -1, face0 = door == 'N' ? v1 : door == 'S' ? v0 : door == 'E' ? u1 : u0;
            double back = face0 - sgn0 * HALL_D;
            (double, double) P(double a, double d) => au ? (a, d) : (d, a);
            void Blk(Dictionary<string, string> tex, double a, double b, double d0, double d1, double z0, double z1)
            {
                if (d0 > d1) (d0, d1) = (d1, d0);
                if (au) BlockR(md, "stucco", tex, a, d0, z0, b, d1, z1, 2, CM); else BlockR(md, "stucco", tex, d0, a, z0, d1, b, z1, 2, CM);
            }
            double dlo = Math.Min(face0, back), dhi = Math.Max(face0, back);
            if (au) { TopR(md, "stucco", marble, hall0, dlo, hall1, dhi, zb + 0.01, 3, CM); TopR(md, "stucco", render, hall0, dlo, hall1, dhi, zc, 3, CM, true); }
            else { TopR(md, "stucco", marble, dlo, hall0, dhi, hall1, zb + 0.01, 3, CM); TopR(md, "stucco", render, dlo, hall0, dhi, hall1, zc, 3, CM, true); }
            var wr = md.Get("stucco", render);
            var mid = P(doorAt, (face0 + back) / 2);
            var (b0, b1) = (P(hall0, back), P(hall1, back)); var (f0, f1) = (P(hall0, face0), P(hall1, face0));
            WallF(wr, b0.Item1, b0.Item2, b1.Item1, b1.Item2, zb, zc, 3, mid.Item1, mid.Item2, CM);
            WallF(wr, f0.Item1, f0.Item2, b0.Item1, b0.Item2, zb, zc, 3, mid.Item1, mid.Item2, CM);
            WallF(wr, f1.Item1, f1.Item2, b1.Item1, b1.Item2, zb, zc, 3, mid.Item1, mid.Item2, CM);
            // white diffuser panels (neither the "emissive" shader nor decal_emissive_only shows on these down-facing panels);
            // the lights below light the hall
            var sky = md.Get("stucco", new() { ["DiffuseSampler"] = "isn_gar_neon_white" });
            for (double a = hall0 + 3; a < hall1 - 2; a += 6)
                foreach (double dd in new[] { 3.0, 8.0 })
                {
                    var (lu, lv) = P(a, face0 - sgn0 * dd);
                    Rect(sky, lu - 1.5, lv + 1.5, zc - 0.01, 3, 0, 0, 0, -3, 0, 3, 3, 0, 0, 1, 1, CM);
                    md.Lights.Add(new Light { X = lu, Y = lv, Z = zc - 0.1, Intensity = 20, Falloff = 12, R = 255, G = 240, B = 215 });   // bright enough to read through the glass at night
                }
            Blk(walnut, doorAt - 4.5, doorAt + 4.5, back, back + sgn0 * 0.6, zb, zc);
            var brass = Tex("p_gold2", "xj_iedlc_flatnormal_n", "xj_iedlc_metal01_s");
            foreach (double da in new[] { -2.2, 2.2 }) Blk(brass, doorAt + da - 0.8, doorAt + da + 0.8, back + sgn0 * 0.6, back + sgn0 * 0.64, zb, zb + 2.6);
            Blk(marble, doorAt + 3.5, doorAt + 7.5, face0 - sgn0 * 6.6, face0 - sgn0 * 7.5, zb, zb + 1.1);
            foreach (double k in new[] { -5.5, 5.5 })
            {
                var (su, sv) = P(doorAt + k, face0 - sgn0 * 4);
                PropR("apa_mp_h_yacht_sofa_01", su, sv, zb, au ? (sgn0 > 0 ? 0 : 180) : (sgn0 > 0 ? 270 : 90), 120);
            }
            foreach (var (pa, pd) in new[] { (hall0 + 1.0, 1.0), (hall1 - 1.0, 1.0), (hall0 + 1.0, HALL_D - 1.0), (hall1 - 1.0, HALL_D - 1.0) })
            {
                var (pu, pv) = P(pa, face0 - sgn0 * pd);
                PropR("apa_mp_h_acc_plant_tall_01", pu, pv, zb, 0, 120);
            }
        }
        // the canopy and the doors
        {
            bool alongU = door == 'S' || door == 'N';
            double sgn = door == 'N' || door == 'E' ? 1 : -1, face = door == 'N' ? v1 : door == 'S' ? v0 : door == 'E' ? u1 : u0;
            double c0 = doorAt - 3.0, c1 = doorAt + 3.0, d0 = face, d1 = face + sgn * 4.5;
            double lo = Math.Min(d0, d1), hi = Math.Max(d0, d1);
            if (alongU) BlockR(md, "stucco", render, c0, lo, zb + 3.8, c1, hi, zb + 4.15, 2, CM);
            else BlockR(md, "stucco", render, lo, c0, zb + 3.8, hi, c1, zb + 4.15, 2, CM);
            var lit = md.Get("fhlight");
            for (double a = c0 + 1; a < c1 - 0.5; a += 2)
            {
                double mid = (d0 + d1) / 2;
                var (lu, lv) = alongU ? (a, mid) : (mid, a);
                Lamp(md, lu, lv, zb + 3.79, 0.5, 0.5);
                md.Lights.Add(new Light { X = lu, Y = lv, Z = zb + 3.7, Intensity = 8, Falloff = 6, R = 255, G = 236, B = 205 });
            }
            // the glass doors, a little behind the face: four clear leaves in an aluminium frame, a solid jamb either side
            // (until 2026-11-14 a slab of curtain-wall texture, and the bay open beside it)
            double di = face - sgn * 0.5;
            void DBlk(Dictionary<string, string> tex, double a, double b, double e0, double e1, double z0, double z1)
            {
                if (e0 > e1) (e0, e1) = (e1, e0);
                if (alongU) BlockR(md, "stucco", tex, a, e0, z0, b, e1, z1, 2, CM); else BlockR(md, "stucco", tex, e0, a, z0, e1, b, z1, 2, CM);
            }
            if (alongU) PaneR(md, c0 + 0.8, di, c1 - 0.8, di, zb, zb + 3.2); else PaneR(md, di, c0 + 0.8, di, c1 - 0.8, zb, zb + 3.2);
            DBlk(alu, c0, c0 + 0.8, face, di, zb, zb + 3.2); DBlk(alu, c1 - 0.8, c1, face, di, zb, zb + 3.2);
            DBlk(alu, c0 + 0.8, c1 - 0.8, di - 0.05, di + 0.05, zb + 2.5, zb + 2.6); DBlk(alu, c0, c1, face, di, zb + 3.1, zb + 3.2);
            foreach (double st in new[] { -1.1, 0.0, 1.1 }) DBlk(alu, doorAt + st - 0.04, doorAt + st + 0.04, di - 0.05, di + 0.05, zb, zb + 2.5);
            var brassH = Tex("p_gold2", "xj_iedlc_flatnormal_n", "xj_iedlc_metal01_s");
            foreach (double st in new[] { -0.18, 0.18 }) DBlk(brassH, doorAt + st - 0.03, doorAt + st + 0.03, di + sgn * 0.05, di + sgn * 0.12, zb + 0.9, zb + 1.5);
            // steps from the street up to the lobby floor
            double gz = alongU ? HgZ(doorAt, face + sgn * 4) : HgZ(face + sgn * 4, doorAt), rise = zb - gz - 0.12;
            int nst = rise > 0.12 ? (int)Math.Ceiling(rise / 0.17) : 0;
            for (int k = 0; k < nst; k++)
            {
                double zt = zb - k * rise / nst, e0 = face + sgn * k * 0.32, e1 = face + sgn * (k + 1) * 0.32;
                double lo2 = Math.Min(e0, e1), hi2 = Math.Max(e0, e1);
                if (alongU) BlockR(md, "stucco", gran, c0, lo2, gz - 0.3, c1, hi2, zt, 2, CM, key, M_CONCRETE);
                else BlockR(md, "stucco", gran, lo2, c0, gz - 0.3, hi2, c1, zt, 2, CM, key, M_CONCRETE);
            }
            double out1 = 1.4 + nst * 0.32;
            var (du, dv) = alongU ? (doorAt, face + sgn * out1) : (face + sgn * out1, doorAt);
            var dw = MhcW(du, dv);
            HgDoors[tag + "_walk"] = (dw.x, dw.y, HgZ(du, dv) + 0.12, HgHeading(alongU ? 0 : -sgn, alongU ? -sgn : 0));
        }
        // the body: Downtown's blue reflective glass (dt1_03's curtain wall), a brushed aluminium spandrel at every slab, white
        // fins every 6 m, slim aluminium corners; at night the windows light up (Rockstar's emissive window atlas, shown only
        // at night by a time archetype, like the towers' own emissive layers)
        var rnd = new Random(tag == "a" ? 3 : 4);
        void Curtain(double z0, double z1, double h, bool lit, int skipFloor, (char side, double a0, double a1)[] clear = null, double cz0 = 0, double cz1 = 0)
        {
            var glass = Tex("dt1_03_rsnos_window_0004", "dt1_03_rsnos_window_0005_n", "dt1_03_rsnos_window_0005_s");
            if (clear == null) Box4(md, glass, u0, v0, u1, v1, z0, z1, 6.0, h, z0, CM);
            else
            {
                Box4(md, glass, u0, v0, u1, v1, z0, cz0, 6.0, h, z0, CM); Box4(md, glass, u0, v0, u1, v1, cz1, z1, 6.0, h, z0, CM);
                var clr = md.Get("fhglass", GlassTex());
                foreach (char sd in "SNEW")
                {
                    bool alongU = sd == 'S' || sd == 'N';
                    double s0 = alongU ? u0 : v0, s1 = alongU ? u1 : v1, cur = s0, at = sd == 'S' ? v0 : sd == 'N' ? v1 : sd == 'W' ? u0 : u1;
                    foreach (var c in clear.Where(c => c.side == sd).OrderBy(c => c.a0))
                    {
                        double a = Math.Max(s0, c.a0), b = Math.Min(s1, c.a1);
                        FaceR(md, glass, sd, u0, v0, u1, v1, cur, a, cz0, cz1, 6.0, h, z0, CM);
                        var (pu0, pv0, pu1, pv1) = alongU ? (a, at, b, at) : (at, a, at, b);
                        double du = pu1 - pu0, dv = pv1 - pv0, l = Math.Sqrt(du * du + dv * dv);
                        Rect(clr, pu0, pv0, cz0, du, dv, 0, 0, 0, cz1 - cz0, 1, 1, 0, 0, 1, 1, CLit);
                        Rect(clr, pu1, pv1, cz0, -du, -dv, 0, 0, 0, cz1 - cz0, 1, 1, 0, 0, 1, 1, CLit);
                        FaceR(skin, glass, sd, u0 - 0.03, v0 - 0.03, u1 + 0.03, v1 + 0.03, a, b, cz0, cz1, 6.0, h, z0, CM);
                        cur = b;
                    }
                    FaceR(md, glass, sd, u0, v0, u1, v1, cur, s1, cz0, cz1, 6.0, h, z0, CM);
                }
            }
            for (double z = z0 + h; z < z1 - 0.5; z += h) Band(md, alu, u0, v0, u1, v1, 0.2, z - 0.5, z + 0.05, 3);
            foreach (char sd in "SNEW") Fins(md, render, sd, u0, v0, u1, v1, 6.0, 0.35, 0.55, z0, z1 + 0.6, z0 + 4);
            foreach (var (cu, cv) in new[] { (u0, v0), (u1, v0), (u0, v1), (u1, v1) })
                BlockR(md, "stucco", alu, cu - 0.35, cv - 0.35, z0, cu + 0.35, cv + 0.35, z1 + 0.6, 1, CM);
            if (!lit) return;
            var nw = night.Get("fhnight");   // (fhnightwin until 2026-11-15: a texture we do not ship, nothing showed)
            int k = 0;
            for (double z = z0; z < z1 - 0.5; z += h, k++)
            {
                if (k == skipFloor) continue;
                double za = z + 0.25, zh = h - 0.8;
                foreach (char sd in "SNEW")
                {
                    if (rnd.NextDouble() < 0.15) continue;   // some flats are dark
                    double ua = rnd.NextDouble(), row = rnd.Next(4), L = sd == 'S' || sd == 'N' ? u1 - u0 : v1 - v0, us = L / 12.0;
                    double ub = ua + us, va = row / 4.0, vb = (row + 1) / 4.0, d = 0.04;
                    switch (sd)
                    {
                        case 'S': Rect(nw, u0, v0 - d, za, u1 - u0, 0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                        case 'N': Rect(nw, u1, v1 + d, za, u0 - u1, 0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                        case 'E': Rect(nw, u1 + d, v0, za, 0, v1 - v0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                        default: Rect(nw, u0 - d, v1, za, 0, v0 - v1, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                    }
                }
            }
        }
        // since 2026-12-21 the storeys are the building kit's (Skins.cs); only the flat's own storey keeps the clear glass wall
        var kb = FrameKit("hg_body" + tag, gmin);
        if (tag == "b") { TerraceFloors(kb, u0, v0, u1, v1, zl, 5, fh, 0, 1.2, "travertine"); Curtain(zl + 5 * fh, zl + 6 * fh, fh, false, -1, HG_GARDEN_GLASS, HG_GARDEN_Z, HG_GARDEN_Z + 3.9); TerraceFloors(kb, u0, v0, u1, v1, zl + 6 * fh, floors - 6, fh, 6, 1.2, "travertine"); }
        else TerraceFloors(kb, u0, v0, u1, v1, zl, floors, fh, 0, 0, "oakd");
        kb.Done();
        if (crown > 0) Curtain(zl + floors * fh, zTop, crown, false, -1, tag == "a" ? HG_SKY_GLASS : null, HG_SKY_Z, HG_SKY_Z + 4.7);
        // roof: a white parapet with a glass balustrade, the roof slab, plant, a lit band at the top
        Band(md, render, u0, v0, u1, v1, 0.3, zTop, zTop + 1.0, 2);
        foreach (char sd in "SNEW")
        {
            bool alongU = sd == 'S' || sd == 'N';
            double at = sd == 'S' ? v0 - 0.1 : sd == 'N' ? v1 + 0.1 : sd == 'W' ? u0 - 0.1 : u1 + 0.1;
            if (alongU) PaneR(md, u0, at, u1, at, zTop + 1.0, zTop + 2.1); else PaneR(md, at, v0, at, v1, zTop + 1.0, zTop + 2.1);
        }
        TopR(md, "stucco", Tex("dt1_06_concrete_dry_roof", "dt1_06_concrete_dry_roof_n"), u0, v0, u1, v1, zTop + 0.3, 6, CM);
        {   // the roof's LED band, two lines (glowing at night: emissivenight, NightLights.cs)
            var led = md.Get("fhled", Led("cool"));
            double e = 0.31, W = u1 - u0 + 2 * e, D = v1 - v0 + 2 * e;
            foreach (double zz in new[] { zTop + 0.72, zTop + 0.9 })
            {
                Rect(led, u0 - e, v0 - e, zz, W, 0, 0, 0, 0, 0.1, 1, 1, 0, 0, 1, 1, CLit);
                Rect(led, u1 + e, v1 + e, zz, -W, 0, 0, 0, 0, 0.1, 1, 1, 0, 0, 1, 1, CLit);
                Rect(led, u1 + e, v0 - e, zz, 0, D, 0, 0, 0, 0.1, 1, 1, 0, 0, 1, 1, CLit);
                Rect(led, u0 - e, v1 + e, zz, 0, -D, 0, 0, 0, 0.1, 1, 1, 0, 0, 1, 1, CLit);
            }
            CornerLeds(night, u0, v0, u1, v1, zl, zTop + 0.7);   // and up the four corners, at night
            foreach (var (bu, bv) in new[] { (u0 + 0.6, v0 + 0.6), (u1 - 0.6, v0 + 0.6), (u0 + 0.6, v1 - 0.6), (u1 - 0.6, v1 - 0.6) }) Beacon(md, bu, bv, zTop + 1.0);
        }
        string[] roofProps = { "prop_aircon_l_03", "prop_aircon_l_04", "prop_aircon_m_04", "prop_roofvent_06a", "prop_satdish_l_02" };
        for (int k = 0; k < 7; k++) PropR(roofProps[k % roofProps.Length], u0 + 4 + rnd.NextDouble() * (u1 - u0 - 8), v0 + 4 + rnd.NextDouble() * (v1 - v0 - 8), zTop + 0.3, rnd.Next(4) * 90, 200);
        // collision: a shell (the interiors are inside the volume)
        CollR(u0 - 0.4, v0 - 0.4, gmin - 1, u1 + 0.4, v0 + 0.3, zTop + 1.2, M_CONCRETE, key);
        CollR(u0 - 0.4, v1 - 0.3, gmin - 1, u1 + 0.4, v1 + 0.4, zTop + 1.2, M_CONCRETE, key);
        CollR(u0 - 0.4, v0, gmin - 1, u0 + 0.3, v1, zTop + 1.2, M_CONCRETE, key);
        CollR(u1 - 0.3, v0, gmin - 1, u1 + 0.4, v1, zTop + 1.2, M_CONCRETE, key);
        CollR(u0, v0, zTop, u1, v1, zTop + 0.3, M_CONCRETE, key);
        // the garage: a car entrance in the side away from the lobby, a driveway corona in front of it
        {
            double face = gFace, sgn = gSgn;
            CarRecess(md, gs, face, ga - gh, ga + gh, 6, gzf, gH, "isn_hg_parking");
            double gu = face + sgn * 6;
            var gw = MhcW(gu, ga);
            HgDoors[tag + "_garage"] = (gw.x, gw.y, HgZ(gu, ga) + 0.12, HgHeading(-sgn, 0));
        }
        Models.Add(md); var wo = MhcW(0, 0); Ents.Add((md.Name, wo.x, wo.y, 0, FrH, 3000));
        Models.Add(night); Ents.Add((night.Name, wo.x, wo.y, 0, FrH, 3000));
        if (skin.Parts.Count > 0) { Models.Add(skin); Ents.Add((skin.Name, wo.x, wo.y, 0, FrH, 3000)); }
    }

    // ---------------------------------------------------------------- the spa pavilion
    static readonly List<(double x, double y, double z, double h)> HgBenches = new(), HgLoungers = new(), HgGym = new(), HgYoga = new(), HgTubSeats = new();
    static readonly List<(double x, double y, double z)> HgSwim = new(), HgStroll = new();
    static void HgPavilion()
    {
        var md = new Model { Name = "islaneon_hg_spa", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 600 };
        var gran = FacGranite(); var alu = FacAlu(); var key = (93, 97);
        var trav = Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "nk_vw_pent_marble_01_s");
        var wood = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s");
        var white = Tex("nk_vw_pent_plaster_white_01_ab", "nk_vw_pent_plaster_white_01_n", "nk_vw_pent_plaster_white_01_s");
        double z = SP_Z, gmin = new[] { HgZ(SP_U0, SP_V0), HgZ(SP_U1, SP_V0), HgZ(SP_U0, SP_V1), HgZ(SP_U1, SP_V1) }.Min();
        // plinth, steps up from the park on the west and the north
        Box4(md, gran, SP_U0, SP_V0, SP_U1, SP_V1, gmin - 0.5, z, 2, 2, z, CM);
        foreach (var (su, sv, alongU, out_) in new[] { (SP_U0, 2.0, false, -1.0), (25.0, SP_V1, true, 1.0) })
        {
            double gz = alongU ? HgZ(su, sv + out_ * 3) : HgZ(su + out_ * 3, sv), rise = z - gz;
            int n = Math.Max(1, (int)Math.Ceiling(rise / 0.17));
            for (int k = 0; k < n; k++)
            {
                double zt = z - k * rise / n, d0 = k * 0.32, d1 = (k + 1) * 0.32;
                if (alongU) BlockR(md, "stucco", gran, su - 3, sv + out_ * d0 - (out_ < 0 ? 0.32 : 0), gz - 0.3, su + 3, sv + out_ * d0 + (out_ > 0 ? 0.32 : 0), zt, 2, CM, key, M_CONCRETE);
                else BlockR(md, "stucco", gran, su + out_ * d0 - (out_ < 0 ? 0.32 : 0), sv - 3, gz - 0.3, su + out_ * d0 + (out_ > 0 ? 0.32 : 0), sv + 3, zt, 2, CM, key, M_CONCRETE);
            }
        }
        // the deck: travertine, cut round the pool and the tubs
        var holes = new List<(double u0, double v0, double u1, double v1)> { (PL_U0, PL_V0, PL_U1, PL_V1) }; holes.AddRange(HG_TUBS);
        var deck = md.Get("stucco", trav);
        for (double u = SP_U0; u < SP_U1 - 0.01; u += 1)
            for (double v = SP_V0; v < SP_V1 - 0.01; v += 1)
            {
                if (holes.Any(h => u >= h.u0 - 0.01 && u + 1 <= h.u1 + 0.01 && v >= h.v0 - 0.01 && v + 1 <= h.v1 + 0.01)) continue;
                Rect(deck, u, v, z, 1, 0, 0, 0, 1, 0, 2, 2, (u % 2 + 2) % 2 / 2, (v % 2 + 2) % 2 / 2, -1, -1, CM);
            }
        // deck collision: boxes round the holes (strips)
        void DeckColl(double a0, double b0, double a1, double b1) { if (a1 - a0 > 0.05 && b1 - b0 > 0.05) CollR(a0, b0, z - 0.4, a1, b1, z, M_CONCRETE, key); }
        DeckColl(SP_U0, SP_V0, SP_U1, PL_V0); DeckColl(SP_U0, PL_V1, SP_U1, SP_V1);
        DeckColl(SP_U0, PL_V0, PL_U0, PL_V1); DeckColl(PL_U1, PL_V0, 38, PL_V1); DeckColl(43, PL_V0, SP_U1, PL_V1);
        DeckColl(38, -3, 43, -1);
        // the pool and the hot tubs: tiled basins, coping, the water, steps
        void Basin(double u0, double v0, double u1, double v1, double depth, double water, bool steps)
        {
            var tile = md.Get("fhtile");
            double fl = z - depth;
            Rect(tile, u0, v0, fl, u1 - u0, 0, 0, 0, v1 - v0, 0, 1, 1, 0, 0, -1, -1, CM);                           // floor
            Rect(tile, u0, v1, fl, u1 - u0, 0, 0, 0, 0, depth, 1, 1, 0, 0, -1, -1, CM);                           // walls facing in
            Rect(tile, u1, v0, fl, u0 - u1, 0, 0, 0, 0, depth, 1, 1, 0, 0, -1, -1, CM);
            Rect(tile, u0, v0, fl, 0, v1 - v0, 0, 0, 0, depth, 1, 1, 0, 0, -1, -1, CM);
            Rect(tile, u1, v1, fl, 0, v0 - v1, 0, 0, 0, depth, 1, 1, 0, 0, -1, -1, CM);
            CollR(u0 - 0.3, v0 - 0.3, fl - 0.3, u1 + 0.3, v1 + 0.3, fl, M_CONCRETE, key);
            foreach (var (a0, b0, a1, b1) in new[] { (u0 - 0.3, v0 - 0.3, u1 + 0.3, v0), (u0 - 0.3, v1, u1 + 0.3, v1 + 0.3), (u0 - 0.3, v0, u0, v1), (u1, v0, u1 + 0.3, v1) })
                CollR(a0, b0, fl, a1, b1, z, M_CONCRETE, key);
            // coping
            foreach (var (a0, b0, a1, b1) in new[] { (u0 - 0.35, v0 - 0.35, u1 + 0.35, v0), (u0 - 0.35, v1, u1 + 0.35, v1 + 0.35), (u0 - 0.35, v0, u0, v1), (u1, v0, u1 + 0.35, v1) })
                BlockR(md, "stucco", gran, a0, b0, z - 0.02, a1, b1, z + 0.05, 1, CM);
            // the water: the Cayo mansion's pool shader, and a collision surface flagged as water (MAP_RIVER)
            Rect(md.Get("poolwater"), u0, v0, z + water, u1 - u0, 0, 0, 0, v1 - v0, 0, 4, 4, 0, 0, -1, -1, CLit);
            var wc = Colls.TryGetValue((93, 98), out var w0) ? w0 : Colls[(93, 98)] = new Coll();
            int b = wc.Vs.Count;
            foreach (var (pu, pv) in new[] { (u0, v0), (u1, v0), (u1, v1), (u0, v1) }) { var w = MhcW(pu, pv); wc.Vs.Add((w.x, w.y, z + water)); }
            wc.Tris.Add((b, b + 1, b + 2, M_WATER)); wc.Tris.Add((b, b + 2, b + 3, M_WATER));
            // underwater lights
            for (double a = u0 + 2; a < u1 - 1; a += 4) md.Lights.Add(new Light { X = a, Y = (v0 + v1) / 2, Z = fl + 0.3, DZ = 1, Intensity = 6, Falloff = 5, R = 120, G = 210, B = 255 });
            if (steps)
                for (int k = 0; k < 4; k++)
                {
                    double st = z - 0.35 - k * 0.38;
                    BlockR(md, "stucco", gran, u1 - 2.4, v0 + k * 0.45, fl, u1, v0 + (k + 1) * 0.45, st, 1, CM, key, M_CONCRETE);
                }
        }
        Basin(PL_U0, PL_V0, PL_U1, PL_V1, PL_DEPTH, PL_WATER, true);
        foreach (var t in HG_TUBS)
        {
            Basin(t.u0, t.v0, t.u1, t.v1, 0.9, -0.2, false);
            // a ledge to sit on round the inside
            foreach (var (a0, b0, a1, b1) in new[] { (t.u0, t.v0, t.u1, t.v0 + 0.5), (t.u0, t.v1 - 0.5, t.u1, t.v1), (t.u0, t.v0 + 0.5, t.u0 + 0.5, t.v1 - 0.5), (t.u1 - 0.5, t.v0 + 0.5, t.u1, t.v1 - 0.5) })
                BlockR(md, "stucco", gran, a0, b0, z - 0.9, a1, b1, z - 0.45, 1, CM, key, M_CONCRETE);
            foreach (var (su, sv, h) in new[] { ((t.u0 + t.u1) / 2, t.v0 + 0.3, 0.0), ((t.u0 + t.u1) / 2, t.v1 - 0.3, 180.0), (t.u0 + 0.3, (t.v0 + t.v1) / 2, 270.0) })
            { var w = MhcW(su, sv); HgTubSeats.Add((w.x, w.y, z - 0.45, (FrH + h + 360) % 360)); }
        }
        for (double a = PL_U0 + 2; a < PL_U1 - 3; a += 5) for (double b = PL_V0 + 2; b < PL_V1 - 1; b += 4) { var w = MhcW(a, b); HgSwim.Add((w.x, w.y, z + PL_WATER)); }
        // the sauna: a timber cabin, a door on the west, benches inside, a warm light
        {
            double u0 = 46, v0 = -12, u1 = 54, v1 = -4, h = 2.7;
            foreach (var (a0, b0, a1, b1) in new[] { (u0, v0, u1, v0 + 0.15), (u0, v1 - 0.15, u1, v1), (u1 - 0.15, v0, u1, v1), (u0, v0, u0 + 0.15, -9.2), (u0, -6.8, u0 + 0.15, v1) })
                BlockR(md, "stucco", wood, a0, b0, z, a1, b1, z + h, 2, CM, key, M_WOOD);
            BlockR(md, "stucco", wood, u0, -9.2, z + 2.2, u0 + 0.15, -6.8, z + h, 2, CM);
            BlockR(md, "stucco", wood, u0, v0, z + h, u1, v1, z + h + 0.15, 2, CM, key, M_WOOD);
            BlockR(md, "stucco", wood, u1 - 1.0, v0 + 0.15, z, u1 - 0.15, v1 - 0.15, z + 0.9, 2, CM, key, M_WOOD);       // benches
            BlockR(md, "stucco", wood, u0 + 1.2, v0 + 0.15, z, u1 - 1.0, v0 + 0.9, z + 0.45, 2, CM, key, M_WOOD);
            md.Lights.Add(new Light { X = 50, Y = -8, Z = z + 2.5, Intensity = 6, Falloff = 5, R = 255, G = 160, B = 80 });
            foreach (var (su, sv, sh) in new[] { (52.9, -8.0, 90.0), (50.0, -11.3, 0.0), (52.9, -10.0, 90.0) })
            { var w = MhcW(su, sv); HgBenches.Add((w.x, w.y, z + (su > 52 ? 0.9 : 0.45), (FrH + sh + 360) % 360)); }
        }
        // glass walls with aluminium mullions; doors on the north (from the forecourt) and the west (from the park)
        var glassGaps = new Dictionary<char, (double a0, double a1)> { ['N'] = (22, 28), ['W'] = (-1, 5) };
        foreach (char s in "SNEW")
        {
            bool alongU = s == 'S' || s == 'N';
            double a0 = alongU ? SP_U0 : SP_V0, a1 = alongU ? SP_U1 : SP_V1, at = s == 'S' ? SP_V0 : s == 'N' ? SP_V1 : s == 'W' ? SP_U0 : SP_U1;
            var gap = glassGaps.TryGetValue(s, out var g) ? g : (a0: 1e9, a1: 1e9);
            for (double a = a0; a < a1 - 0.01; a += 3)
            {
                double b = Math.Min(a + 3, a1);
                bool open = a >= gap.a0 - 0.01 && b <= gap.a1 + 0.01;
                var (p0u, p0v, p1u, p1v) = alongU ? (a, at, b, at) : (at, a, at, b);
                PaneR(md, p0u, p0v, p1u, p1v, open ? z + 3.0 : z, z + SP_H, "fhglass");   // tinted, reflective
                if (!open) { if (alongU) CollR(a, at - 0.1, z, b, at + 0.1, z + SP_H, M_GLASS_HG, key); else CollR(at - 0.1, a, z, at + 0.1, b, z + SP_H, M_GLASS_HG, key); }
                var (mu, mv) = alongU ? (a, at) : (at, a);
                BlockR(md, "stucco", alu, mu - 0.06, mv - 0.06, z, mu + 0.06, mv + 0.06, z + SP_H, 1, CM);
            }
            if (alongU) BlockR(md, "stucco", alu, a0, at - 0.08, z + 2.95, a1, at + 0.08, z + 3.05, 1, CM); else BlockR(md, "stucco", alu, at - 0.08, a0, z + 2.95, at + 0.08, a1, z + 3.05, 1, CM);
        }
        // the roof: a white slab overhanging the glass, lit skylight panels under it, downlights
        BlockR(md, "stucco", white, SP_U0 - 1.2, SP_V0 - 1.2, z + SP_H, SP_U1 + 1.2, SP_V1 + 1.2, z + SP_H + 0.5, 3, CM, key, M_CONCRETE);
        var sky = md.Get("stucco", new() { ["DiffuseSampler"] = "isn_gar_neon_white" });   // white diffuser panels (see HgTower)
        for (double a = SP_U0 + 4; a < SP_U1 - 3; a += 8)
            for (double b = SP_V0 + 4; b < SP_V1 - 3; b += 8)
            {
                Rect(sky, a - 2, b + 2, z + SP_H - 0.01, 4, 0, 0, 0, -4, 0, 4, 4, 0, 0, 1, 1, CM);
                md.Lights.Add(new Light { X = a, Y = b, Z = z + SP_H - 0.1, Intensity = 9, Falloff = 9, R = 245, G = 250, B = 255 });
            }
        // what carries the roof: white columns just inside the glass (the slab lay on the window mullions), and the roof's
        // top as the towers see it: a membrane inside a white rim, a skylight over each lit panel, plant over the gym
        {
            var cols = new List<(double u, double v)>();
            for (int k = 0; k < 8; k++) { double cu = SP_U0 + 0.55 + k * (SP_U1 - SP_U0 - 1.1) / 7; cols.Add((cu, SP_V0 + 0.55)); cols.Add((cu, SP_V1 - 0.55)); }
            for (int k = 1; k < 4; k++) { double cv = SP_V0 + 0.55 + k * (SP_V1 - SP_V0 - 1.1) / 4; cols.Add((SP_U0 + 0.55, cv)); cols.Add((SP_U1 - 0.55, cv)); }
            foreach (var (cu, cv) in cols) BlockR(md, "stucco", white, cu - 0.22, cv - 0.22, z, cu + 0.22, cv + 0.22, z + SP_H, 2, CM, key, M_CONCRETE);
            double zr = z + SP_H + 0.5;
            TopR(md, "stucco", Tex("dt1_06_concrete_dry_roof", "dt1_06_concrete_dry_roof_n"), SP_U0 - 0.8, SP_V0 - 0.8, SP_U1 + 0.8, SP_V1 + 0.8, zr + 0.02, 6, CM);
            foreach (var (a0, b0, a1, b1) in new[] { (SP_U0 - 1.2, SP_V0 - 1.2, SP_U1 + 1.2, SP_V0 - 0.8), (SP_U0 - 1.2, SP_V1 + 0.8, SP_U1 + 1.2, SP_V1 + 1.2),
                                                     (SP_U0 - 1.2, SP_V0 - 0.8, SP_U0 - 0.8, SP_V1 + 0.8), (SP_U1 + 0.8, SP_V0 - 0.8, SP_U1 + 1.2, SP_V1 + 0.8) })
                BlockR(md, "stucco", white, a0, b0, zr, a1, b1, zr + 0.3, 2, CM);
            var sg = md.Get("fhglass", GlassTex());
            for (double a = SP_U0 + 4; a < SP_U1 - 3; a += 8)
                for (double b2 = SP_V0 + 4; b2 < SP_V1 - 3; b2 += 8)
                {
                    foreach (var (a0, b0, a1, b1) in new[] { (a - 2.15, b2 - 2.15, a + 2.15, b2 - 2.0), (a - 2.15, b2 + 2.0, a + 2.15, b2 + 2.15), (a - 2.15, b2 - 2.0, a - 2.0, b2 + 2.0), (a + 2.0, b2 - 2.0, a + 2.15, b2 + 2.0) })
                        BlockR(md, "stucco", alu, a0, b0, zr, a1, b1, zr + 0.35, 1, CM);
                    Rect(sg, a - 2, b2 - 2, zr + 0.3, 4, 0, 0, 0, 4, 0, 1, 1, 0, 0, 1, 1, CLit);
                }
            PropR("prop_aircon_m_04", 50, -8, zr + 0.02, 0, 200); PropR("prop_aircon_m_04", 50, -2, zr + 0.02, 0, 200); PropR("prop_roofvent_06a", 44, 20, zr + 0.02, 90, 200);
        }
        // the reception, the lounge, the gym, the yoga corner, loungers, plants, towels
        BlockR(md, "stucco", gran, 4, 17, z, 10, 18.2, z + 1.1, 2, CM, key, M_CONCRETE);
        BlockR(md, "stucco", wood, 3.9, 16.9, z + 1.1, 10.1, 18.3, z + 1.16, 2, CM);
        PropR("ex_prop_offchair_exec_01", 7, 19.2, z + 0.6, 0);
        PropR("apa_mp_h_yacht_sofa_01", 0, 12.5, z, 270); PropR("apa_mp_h_yacht_sofa_01", -4.5, 12.5, z, 90);
        PropR("apa_mp_h_yacht_coffee_table_02", -2.2, 12.5, z, 0);
        foreach (double gu in new[] { 46.0, 48.5, 51.0, 53.5 }) { PropR("apa_p_apdlc_treadmill_s", gu, 10.0, z, 180); var w = MhcW(gu, 9.7); HgGym.Add((w.x, w.y, z, (FrH + 360) % 360)); }
        foreach (double gu in new[] { 46.5, 49.5, 52.5 }) PropR("prop_exer_bike_01", gu, 14.5, z, 0);
        PropR("prop_muscle_bench_01", 47, 19.5, z, 90); PropR("prop_muscle_bench_03", 50.5, 19.5, z, 90); PropR("prop_weight_rack_01", 54.6, 19.5, z, 270);
        foreach (var (yu, yv) in new[] { (-2.0, -10.0), (1.0, -10.0), (4.0, -10.0), (-2.0, -6.0), (1.0, -6.0), (4.0, -6.0) }) { var w = MhcW(yu, yv); HgYoga.Add((w.x, w.y, z, (FrH + 90 + 360) % 360)); }
        for (double lu = PL_U0 + 1.5; lu < PL_U1 - 1; lu += 2.6)
        {
            PropR(lu % 5.2 < 2.6 ? "prop_patio_lounger1" : "prop_patio_lounger_2", lu, PL_V1 + 2.6, z, 0);   // feet to the pool
            var w = MhcW(lu, PL_V1 + 2.6); HgLoungers.Add((w.x, w.y, z, (FrH + 180 + 360) % 360));
            PropR("prop_patio_lounger_3", lu, PL_V0 - 2.8, z, 180);
            var w2 = MhcW(lu, PL_V0 - 2.8); HgLoungers.Add((w2.x, w2.y, z, (FrH + 0 + 360) % 360));
        }
        foreach (var (pu, pv) in new[] { (SP_U0 + 1, SP_V0 + 1), (SP_U1 - 1, SP_V0 + 1), (SP_U0 + 1, SP_V1 - 1), (SP_U1 - 1, SP_V1 - 1), (36.0, 8.0), (36.0, -12.0), (14.0, 21.0), (32.0, 21.0) })
            PropR("prop_pot_plant_6a", pu, pv, z, 0);
        PropR("prop_towel_shelf_01", 36.5, 1.5, z, 270); PropR("prop_vend_water_01", 12.5, 23.2, z, 0); PropR("prop_life_ring_01", 33.8, 6.5, z + 1.2, 180);
        foreach (var (su, sv) in new[] { (0.0, 0.0), (20.0, 15.0), (40.0, 15.0), (20.0, -12.0) }) { var w = MhcW(su, sv); HgStroll.Add((w.x, w.y, z)); }
        Models.Add(md); var wo = MhcW(0, 0); Ents.Add((md.Name, wo.x, wo.y, 0, FrH, 600));
    }
    const int M_GLASS_HG = 1;   // the pavilion's glass walls collide as concrete (GTA's glass materials shatter)

    // ---------------------------------------------------------------- the park
    static void HgPark()
    {
        var rnd = new Random(27);
        double Z(double u, double v) => HgZ(u, v) + 0.12;
        // the park at night (2026-11-15): bollards along the paths, uplit trees (NightLights.cs)
        var nl = new Model { Name = "islaneon_hg_nightpark", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 350 };
        bool FountainSq(double u, double v) => Math.Pow(u - HG_FOUNTAIN.u, 2) + Math.Pow(v - HG_FOUNTAIN.v, 2) < Math.Pow(HG_FOUNTAIN.r + 1.5, 2);
        for (double v = -74; v < 24; v += 7)   // the promenade, both sides
            foreach (double bu in new[] { -34.35, -27.65 }) if (!FountainSq(bu, v) && !InBox(bu, v, -64, -24.5, -6, -17.5) && HgInSite(bu, v, 1)) Bollard(nl, bu, v, Z(bu, v));
        for (double u = HgEdgeW(-21) + 3; u < -7; u += 7)   // the cross path to the spa
            foreach (double bv in new[] { -24.35, -17.65 }) if (!FountainSq(u, bv) && !InBox(u, bv, -34.6, -76, -27.4, 26)) Bollard(nl, u, bv, Z(u, bv));
        for (double u = -26; u < TB_U0 - 1; u += 7)   // the path to Tower B's lobby
            foreach (double bv in new[] { -39.35, -32.65 }) Bollard(nl, u, bv, Z(u, bv));
        for (int k = 0; k < 8; k++)   // round the fountain square
        {
            double a = k * Math.PI / 4, bu = HG_FOUNTAIN.u + Math.Cos(a) * (HG_FOUNTAIN.r - 0.4), bv = HG_FOUNTAIN.v + Math.Sin(a) * (HG_FOUNTAIN.r - 0.4);
            if (Math.Abs(Math.Sin(a)) < 0.2 || Math.Abs(Math.Cos(a)) < 0.2) continue;   // not in the paths' mouths
            Bollard(nl, bu, bv, Z(bu, bv));
        }
        for (double u = -40; u < 58; u += 8) if (!InBox(u, 28.5, -6, 26, 8, 31)) Bollard(nl, u, 26.6, Z(u, 26.6), "cool");   // the forecourt's edge
        bool Free(double u, double v, double m) => !HgBuilding(u, v, m) && HgInSite(u, v, 1.5) && !HgOverRamp(u, v, m);
        // trees on the lawns
        string[] trees = { "prop_tree_olive_01", "prop_tree_jacada_01", "prop_tree_jacada_02", "prop_tree_cedar_02", "prop_tree_mquite_01" };
        for (double u = -HG_U + 5; u < HG_U - 4; u += 9)
            for (double v = -HG_V + 5; v < HG_V - 4; v += 9)
            {
                double tu = u + rnd.NextDouble() * 4 - 2, tv = v + rnd.NextDouble() * 4 - 2;
                if (!Free(tu, tv, 4) || HgPaved(tu, tv) || HgPaved(tu + 2.5, tv) || HgPaved(tu - 2.5, tv) || HgPaved(tu, tv + 2.5) || HgPaved(tu, tv - 2.5)) continue;
                PropR(trees[rnd.Next(trees.Length)], tu, tv, Z(tu, tv) - 0.1, rnd.Next(360), 450);   // seen from the streets round the block: no popping
                TreeUplight(nl, tu, tv, Z(tu, tv));
            }
        // the promenade: benches facing the path both sides, lamps, bins
        for (double v = -66; v < 22; v += 11)
        {
            if (Math.Abs(v + 21) < 11) continue;   // the fountain square
            foreach (var (bu, yaw) in new[] { (-35.2, 90.0), (-26.8, 270.0) })
            {
                PropR("prop_bench_01a", bu, v, Z(bu, v), yaw, 200);
                var w = MhcW(bu, v); HgBenches.Add((w.x, w.y, Z(bu, v), (FrH + yaw + 180 + 360) % 360));
            }
            PropR("prop_bin_08open", -35.2, v + 1.6, Z(-35.2, v + 1.6), 270, 100);
        }
        for (double v = -70; v < 26; v += 18) { PropR("prop_streetlight_04", -35.6, v + 5, Z(-35.6, v + 5), 90, 250); }
        // the fountain square: the fountain, a ring of benches
        HgFountain(HG_FOUNTAIN.u, HG_FOUNTAIN.v, Z(HG_FOUNTAIN.u, HG_FOUNTAIN.v));
        for (int k = 0; k < 6; k++)
        {
            double a = k * Math.PI / 3 + Math.PI / 6, bu = HG_FOUNTAIN.u + Math.Cos(a) * 7.2, bv = HG_FOUNTAIN.v + Math.Sin(a) * 7.2, yaw = a * 180 / Math.PI + 270;
            PropR("prop_bench_01a", bu, bv, Z(bu, bv), yaw, 200);   // (prop_bench_05/09 carry an advert on the back)
            var w = MhcW(bu, bv); HgBenches.Add((w.x, w.y, Z(bu, bv), (FrH + yaw + 180 + 360) % 360));
        }
        // the gazebo with a table, in the south-west lawn
        PropR("prop_gazebo_03", -50, -58, Z(-50, -58), 20, 250);
        PropR("prop_table_03", -50, -58, Z(-50, -58), 20, 120);
        foreach (var (cu, cv, cy) in new[] { (-51.2, -58.0, 90.0), (-48.8, -58.0, 270.0) }) { PropR("prop_chair_04a", cu, cv, Z(cu, cv), cy, 100); var w = MhcW(cu, cv); HgBenches.Add((w.x, w.y, Z(cu, cv), (FrH + cy + 180 + 360) % 360)); }
        // hedges along the west and north edges (gaps at the gates), the forecourt's flagpoles, lamps and planters
        // (along the site's own edges since 2026-11-15: they stood on the west sidewalk's north end; and a gap where the cross
        // path to the fountain meets the west street, at the old site's striped vehicle entrance: until then a hedge across it)
        for (double v = -HG_V + 2; v < HgEdgeN(HgEdgeW(HG_V)) - 2; v += 2.4) { if (Math.Abs(v + 1) < 4 || Math.Abs(v - 52) < 6 || Math.Abs(v + 21) < 4) continue; double hu = HgEdgeW(v) + 1.2; PropR("prop_bush_neat_04", hu, v, Z(hu, v), 90, 250); }
        for (double u = HgEdgeW(HG_V) + 2; u < HgEdgeE(HG_V) - 2; u += 2.4) { if (Math.Abs(u + 29.8) < 6 || Math.Abs(u - 25) < 6 || Math.Abs(u + 31) < 4) continue; double hv = HgEdgeN(u) - 1.2; PropR("prop_bush_neat_04", u, hv, Z(u, hv), 0, 250); }
        foreach (double fu in new[] { -8.0, -4.0, 0.0 }) PropR("prop_flagpole_1a", fu, 70, Z(fu, 70), 0, 250);
        for (double u = -58; u < 60; u += 16) PropR("prop_streetlight_04", u, 28.5, Z(u, 28.5), 0, 250);
        PropR("prop_valet_01", -26.0, 68.5, Z(-26, 68.5), 180, 120);
        if (nl.Parts.Count > 0) { Models.Add(nl); var wn = MhcW(0, 0); Ents.Add((nl.Name, wn.x, wn.y, 0, FrH, 350)); }
        // strolling spots: the promenade, the forecourt, the lawns
        foreach (var (su, sv) in new[] { (-31.0, -60.0), (-31.0, -40.0), (-31.0, 0.0), (-31.0, 15.0), (-45.0, -21.0), (-15.0, -21.0), (-10.0, 50.0), (20.0, 50.0), (40.0, 60.0), (-50.0, 10.0), (-48.0, -40.0), (50.0, -46.0), (0.0, -70.0) })
        { var w = MhcW(su, sv); HgStroll.Add((w.x, w.y, Z(su, sv))); }
    }

    // the fountain square's fountain: a granite basin 8.4 m across with water, a pedestal carrying a wide bowl, a slimmer
    // stem with a small bowl, and GTA's little fountain on top for the spout
    static void HgFountain(double cu, double cv, double z)
    {
        var md = new Model { Name = "islaneon_hg_fountain", Txd = "islaneon_txd", OX = HG_X - WX, OY = HG_Y - WY, Lod = 250 };
        var gran = md.Get("stucco", FacGranite()); var water = md.Get("poolwater");
        const int N = 32;
        (double u, double v) P(double r, int k) { double a = 2 * Math.PI * k / N; return (cu + r * Math.Cos(a), cv + r * Math.Sin(a)); }
        void Side(Part p, double r, double z0, double z1, bool outward)
        {
            for (int k = 0; k < N; k++)
            {
                var (u0, v0) = P(r, k); var (u1, v1) = P(r, k + 1);
                double a = 2 * Math.PI * (k + 0.5) / N, nx = Math.Cos(a) * (outward ? 1 : -1), ny = Math.Sin(a) * (outward ? 1 : -1);
                double t0 = k * 2 * Math.PI * r / N / 2, t1 = (k + 1) * 2 * Math.PI * r / N / 2;
                var a0 = Vx(u0, v0, z0, nx, ny, 0, t0, 0, 0, 0, 1, CM); var a1 = Vx(u1, v1, z0, nx, ny, 0, t1, 0, 0, 0, 1, CM);
                var b1 = Vx(u1, v1, z1, nx, ny, 0, t1, (z1 - z0) / 2, 0, 0, 1, CM); var b0 = Vx(u0, v0, z1, nx, ny, 0, t0, (z1 - z0) / 2, 0, 0, 1, CM);
                if (outward) Quad(p, a0, a1, b1, b0); else Quad(p, a1, a0, b0, b1);
            }
        }
        void Ring(Part p, double r0, double r1, double zz, int[] c)
        {
            for (int k = 0; k < N; k++)
            {
                var (i0u, i0v) = P(r0, k); var (i1u, i1v) = P(r0, k + 1); var (o0u, o0v) = P(r1, k); var (o1u, o1v) = P(r1, k + 1);
                Quad(p, Vx(i0u, i0v, zz, 0, 0, 1, i0u / 2, i0v / 2, 1, 0, 0, c), Vx(o0u, o0v, zz, 0, 0, 1, o0u / 2, o0v / 2, 1, 0, 0, c),
                        Vx(o1u, o1v, zz, 0, 0, 1, o1u / 2, o1v / 2, 1, 0, 0, c), Vx(i1u, i1v, zz, 0, 0, 1, i1u / 2, i1v / 2, 1, 0, 0, c));
            }
        }
        // the basin: outer wall, rim, inner wall, floor, water
        Side(gran, 4.2, z - 0.15, z + 0.55, true); Ring(gran, 3.8, 4.2, z + 0.55, CM); Side(gran, 3.8, z + 0.05, z + 0.55, false);
        Ring(gran, 0.6, 3.8, z + 0.05, CM); Ring(water, 0.6, 3.8, z + 0.4, CLit);
        for (int k = 0; k < 4; k++)   // at night lit from under the water, and the bowl from below (NightLights.cs)
        {
            double a = k * Math.PI / 2 + Math.PI / 4;
            md.Lights.Add(new Light { X = cu + Math.Cos(a) * 2.4, Y = cv + Math.Sin(a) * 2.4, Z = z + 0.2, DX = -Math.Cos(a) * 0.3, DY = -Math.Sin(a) * 0.3, DZ = 0.95, R = 120, G = 210, B = 255, Intensity = 8, Falloff = 6, Exp = 4, Inner = 25, Outer = 70, Hours = NIGHT_HOURS });
        }
        // the pedestal, the wide bowl with its water, the stem, the small bowl
        Side(gran, 0.6, z + 0.05, z + 1.35, true);
        Side(gran, 1.9, z + 1.35, z + 1.65, true); Ring(gran, 1.7, 1.9, z + 1.65, CM); Ring(gran, 0.6, 1.9, z + 1.35, CM);
        Ring(water, 0.3, 1.7, z + 1.58, CLit);
        Side(gran, 0.3, z + 1.35, z + 2.45, true);
        Side(gran, 0.85, z + 2.45, z + 2.6, true); Ring(gran, 0.3, 0.85, z + 2.6, CM);
        PropR("prop_fountain1", cu, cv, z + 2.6, 0, 250);
        // collision: the rim (32 small boxes along it, none sticking out past the stone), the pedestal and the wide bowl
        var key = (93, 99);
        for (int k = 0; k < 32; k++)
        {
            double a = 2 * Math.PI * k / 32, mu = cu + 4.0 * Math.Cos(a), mv = cv + 4.0 * Math.Sin(a);
            CollR(mu - 0.35, mv - 0.35, z - 0.2, mu + 0.35, mv + 0.35, z + 0.55, M_CONCRETE, key);
        }
        CollR(cu - 0.6, cv - 0.6, z, cu + 0.6, cv + 0.6, z + 1.35, M_CONCRETE, key);
        CollR(cu - 1.9, cv - 1.9, z + 1.35, cu + 1.9, cv + 1.9, z + 1.65, M_CONCRETE, key);
        Models.Add(md); var wo = MhcW(0, 0); Ents.Add((md.Name, wo.x, wo.y, 0, FrH, 250));
    }

    // out/hawick_data.h for Gori Online
    static void WriteHawickData(string outDir)
    {
        if (HgGround == null) return;
        var t = new System.Text.StringBuilder("// Generated by IslandBuilder (Hawick.cs). Do not edit.\n// Hawick Gardens: the doors, and where its residents sit, swim, sunbathe, train and stroll (world).\n#pragma once\n");
        double ox = FrX, oy = FrY, oh = FrH; FrX = HG_X; FrY = HG_Y; FrH = HG_H;
        double[] mn = { 1e9, 1e9 }, mx = { -1e9, -1e9 };
        foreach (var (cu, cv) in new[] { (-HG_U, -HG_V), (HG_U, -HG_V), (HG_U, HG_V), (-HG_U, HG_V) }) { var w = MhcW(cu, cv); mn[0] = Math.Min(mn[0], w.x); mn[1] = Math.Min(mn[1], w.y); mx[0] = Math.Max(mx[0], w.x); mx[1] = Math.Max(mx[1], w.y); }
        t.Append($"static const float HG_BOX[] = {{{F(mn[0])}f, {F(mn[1])}f, 30.0f, {F(mx[0])}f, {F(mx[1])}f, 60.0f}};\n");
        t.Append($"static const float HG_CENTER[] = {{{F(HG_X)}f, {F(HG_Y)}f, 42.0f}};\n");
        var spa0 = MhcW((SP_U0 + SP_U1) / 2, (SP_V0 + SP_V1) / 2);
        t.Append($"static const float HG_SPA[] = {{{F(spa0.x)}f, {F(spa0.y)}f, {F(SP_Z)}f}};\n");
        foreach (var kv in HgDoors.OrderBy(k => k.Key)) t.Append($"static const float HG_DOOR_{kv.Key.ToUpper()}[] = {{{F(kv.Value.x)}f, {F(kv.Value.y)}f, {F(kv.Value.z)}f, {F(kv.Value.h)}f}};\n");
        void L4(string n, List<(double x, double y, double z, double h)> l) { t.Append($"static const float {n}[][4] = {{"); foreach (var p in l) t.Append($"{{{F(p.x)}f, {F(p.y)}f, {F(p.z)}f, {F(p.h)}f}}, "); t.Append("};\n"); }
        void L3(string n, List<(double x, double y, double z)> l) { t.Append($"static const float {n}[][3] = {{"); foreach (var p in l) t.Append($"{{{F(p.x)}f, {F(p.y)}f, {F(p.z)}f}}, "); t.Append("};\n"); }
        L4("HG_BENCHES", HgBenches); L4("HG_LOUNGERS", HgLoungers); L4("HG_GYM", HgGym); L4("HG_YOGA", HgYoga); L4("HG_TUBS", HgTubSeats);
        L3("HG_SWIM", HgSwim); L3("HG_STROLL", HgStroll);
        FrX = ox; FrY = oy; FrH = oh;
        File.WriteAllText(Path.Combine(outDir, "hawick_data.h"), t.ToString());
    }
}
