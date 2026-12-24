// Where people walk on Isla Neón outside the city: kerbed pavements along the roads people live on, zebra crossings over the
// side roads and between the two sides, boardwalks down to the beaches; and the graph the mod's people follow (ISL_WALK),
// which runs along the middle of exactly those surfaces and nowhere else.
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
using NetTopologySuite.Operation.Union;
static partial class Build
{
    const double SIDEWALK = 2.7, WALKLINE = 1.65;      // width of a country pavement; where people walk, metres from the kerb (lamps and signs stand nearer to it)
    static Geometry CityWalk, NewWalk;                 // the city's sidewalks; the pavements added here
    // the roads people live on (both sides, corners included), and which part of them
    static readonly (string road, Func<double, double, bool> part)[] Strips =
    {
        ("Harbour Road", All), ("East Avenue", All), ("Village Road", All), ("Hill Lane", All), ("North Avenue", (x, y) => y < 262), ("Airport Road", All),
        ("Lighthouse Road", All), ("Mansion Drive", All), ("Beach Road", All), ("Coast Road", (x, y) => x > -99 && y < 66), ("Volcano Road", (x, y) => y < -36),
    };
    static bool All(double x, double y) => true;
    class Stretch { public int Side; public bool Loop; public List<(double x, double y, double s)> P = new(); }      // Side: 1 = the back of the pavement is on the left of the line
    static readonly List<Stretch> WalkRuns = new();                                        // the pavements' centre lines, cut where a road's mouth interrupts them
    static readonly List<((double x, double y) a, (double x, double y) b)> Crossings = new();     // zebra crossings outside the city
    static readonly List<List<(double x, double y)>> Boardwalks = new();
    static IEnumerable<(double x, double y, double s, double nx, double ny)> OffsetLine(Road r, int side, double off)
    { double s = 0; for (int k = 0; k < r.P.Count; k++) { var a = r.P[Math.Max(0, k - 1)]; var b = r.P[Math.Min(r.P.Count - 1, k + 1)]; double L = RDist(a, b) + 1e-9, nx = -(b.y - a.y) / L * side, ny = (b.x - a.x) / L * side; if (k > 0) s += RDist(r.P[k - 1], r.P[k]); yield return (r.P[k].x + nx * off, r.P[k].y + ny * off, s, nx, ny); } }

    // called while WalkArea holds the city's sidewalks only: the pavement is an even band along the edge of the carriageway, so it runs
    // round every corner into the next street; it ends only where the part of the road that has one does
    static void CountryWalks()
    {
        CityWalk = WalkArea; var zone = new List<Geometry>();
        foreach (var (road, part) in Strips)
        {
            var r = Roads.First(q => q.Name == road); var run = new List<(double x, double y)>(); void Flush() { if (run.Count > 1) zone.Add(GF.CreateLineString(run.Select(p => new Coordinate(p.x, p.y)).ToArray()).Buffer(r.W / 2 + SIDEWALK + 5, 8)); run.Clear(); }
            foreach (var p in r.P) if (part(p.x, p.y)) run.Add(p); else Flush(); Flush();
        }
        // the way from Airport Road to the terminal and its forecourt
        zone.Add(LineG(new[] { (-226.0, 186.0), (-180.0, 153.0) }, 24, false)); zone.Add(RectR(-248, 206, 84, 42, 45, 5));
        var area = UnaryUnionOp.Union(zone); var bays = UnaryUnionOp.Union(new Geometry[] { DiscG(LKX - 6, LKY - 2, 24), DiscG(300, -448, 11), DiscG(LHX - 1, LHY + 20, 15), DiscG(597, -10, 15) });
        var g = RoadArea.Buffer(SIDEWALK, 8).Intersection(area).Difference(RoadArea).Difference(bays).Difference(CityWalk.Buffer(.01)); NewWalk = GF.BuildGeometry(Polys(Round(g, .6)).Where(p => p.Area > 60).Cast<Geometry>().ToList());
        if (NewWalk.NumGeometries > 0) NewWalk = UnaryUnionOp.Union(NewWalk); WalkArea = CityWalk.Union(NewWalk).Buffer(.02).Difference(RoadArea);
        // where people walk: a line at a constant distance from the kerb, cut only where the pavement ends
        var merge = new NetTopologySuite.Operation.Linemerge.LineMerger(); merge.Add(RoadArea.Buffer(WALKLINE, 8).Boundary.Intersection(NewWalk.Buffer(.9).Intersection(WalkArea.Buffer(-.5))));
        foreach (var l in merge.GetMergedLineStrings().Cast<LineString>().Where(l => l.Length > 9))
        {
            var st = new Stretch { Loop = l.IsClosed }; var idx = new NetTopologySuite.LinearReferencing.LengthIndexedLine(l); int n = Math.Max(4, (int)(l.Length / 1.0)); for (int i = 0; i <= n; i++) { double s = l.Length * i / n; var c = idx.ExtractPoint(s); st.P.Add((c.X, c.Y, s)); }
            int left = 0; for (int i = 1; i < st.P.Count; i += 3) { var a = st.P[i - 1]; var b = st.P[i]; double L = RDist((a.x, a.y), (b.x, b.y)) + 1e-9; left += RoadArea.Distance(Pt(b.x - (b.y - a.y) / L, b.y + (b.x - a.x) / L)) > WALKLINE ? 1 : -1; } st.Side = left >= 0 ? 1 : -1; WalkRuns.Add(st);
        }
        // zebra crossings, where people need them: over every arm of a junction that has a pavement on both sides (of two arms of the same road
        // only one), right behind the corners; and halfway along what is left without one for more than 150 m
        var walk = PreparedGeometryFactory.Prepare(WalkArea.Buffer(-.2)); var arms = new List<(Road r, double s, double pr)>(); var len = Strips.Select(q => Roads.First(r => r.Name == q.road)).ToDictionary(r => r, r => { double t = 0; var o = new List<double> { 0 }; for (int k = 1; k < r.P.Count; k++) o.Add(t += RDist(r.P[k - 1], r.P[k])); return o; });
        ((double x, double y) a, (double x, double y) b)? Across(Road r, double s)
        {
            var L = len[r]; if (s < 0 || s > L[^1]) return null; int k = Math.Clamp(L.FindIndex(v => v >= s), 1, r.P.Count - 1); double t = (s - L[k - 1]) / (L[k] - L[k - 1] + 1e-9), x = Lerp(r.P[k - 1].x, r.P[k].x, t), y = Lerp(r.P[k - 1].y, r.P[k].y, t), dx = (r.P[k].x - r.P[k - 1].x) / (L[k] - L[k - 1] + 1e-9), dy = (r.P[k].y - r.P[k - 1].y) / (L[k] - L[k - 1] + 1e-9);
            (double x, double y) E(int q, double o) => (x - dy * q * (r.W / 2 + o), y + dx * q * (r.W / 2 + o)); foreach (int q in new[] { -1, 1 }) { foreach (double u in new[] { -1.8, 0, 1.8 }) { var e = E(q, 1.2); if (!walk.Contains(Pt(e.x + dx * u, e.y + dy * u))) return null; } if (RoadArea.Contains(Pt(E(q, .5).x, E(q, .5).y))) return null; } return (E(1, .3), E(-1, .3));
        }
        bool Add(Road r, double s, double apart) { if (Across(r, s) is not { } c) return false; (double x, double y) m = ((c.a.x + c.b.x) / 2, (c.a.y + c.b.y) / 2); if (Crossings.Any(q => RDist(((q.a.x + q.b.x) / 2, (q.a.y + q.b.y) / 2), m) < apart)) return false; Crossings.Add(c); return true; }
        foreach (var n in LifeGraph().Where(n => n.Junction && !(n.X < -90 && n.Y < 0)).ToList())
        {
            foreach (var r in len.Keys)
            {   // both ways along every road through this junction, the first place past the corner where the kerbs run straight
                var L = len[r]; int k = Enumerable.Range(0, r.P.Count).OrderBy(i => RDist(r.P[i], (n.X, n.Y))).First(); if (RDist(r.P[k], (n.X, n.Y)) > 9) continue; bool through = L[k] > 25 && L[^1] - L[k] > 25;
                foreach (int d in new[] { 1, -1 }) { bool done = false; for (double u = 9; u < 34 && !done; u += .5) if (Across(r, L[k] + d * u) != null) { Add(r, L[k] + d * (u + 1.2), 9); done = true; } if (done && through) break; }
            }
        }
        foreach (var (r, L) in len) { double last = 0; for (double s = 0; s <= L[^1]; s += 1) { bool has = Crossings.Any(c => { var q = Across(r, s); return q is { } v && Seg2((v.a.x + v.b.x) / 2, (v.a.y + v.b.y) / 2, c.a, c.b) < 1.5; }); if (Across(r, s) == null && s - last < 1.5) { last = s; continue; } if (!has && s < L[^1] - 1) continue; if (s - last > 150) { int m = (int)Math.Round((s - last) / 110) ; for (int i = 1; i < m; i++) for (double u = 0; u < 20; u += 2) if (Add(r, last + (s - last) * i / m + u, 30)) break; } last = s; } }
        LifeNodes = null;
        Console.WriteLine($"pavements: {NewWalk.Area:0} m2 in {NewWalk.NumGeometries} pieces, {WalkRuns.Count} lines, {WalkRuns.Sum(q => q.P[^1].s):0} m, {Crossings.Count} crossings");
    }
    static double Seg2(double x, double y, (double x, double y) a, (double x, double y) b) { double vx = b.x - a.x, vy = b.y - a.y, t = Math.Clamp(((x - a.x) * vx + (y - a.y) * vy) / (vx * vx + vy * vy + 1e-9), 0, 1); return Hyp2(x - a.x - vx * t, y - a.y - vy * t); }
    // the stripes of every crossing outside the city (after the other road markings, a little above them)
    static void PaintCrossings()
    {
        var road = PreparedGeometryFactory.Prepare(RoadArea.Buffer(-.25));
        foreach (var (a, b) in Crossings)
        { double L = RDist(a, b), tx = (b.x - a.x) / L, ty = (b.y - a.y) / L; for (double s = .4; s < L - .3; s += 1.1) { double x = a.x + tx * s, y = a.y + ty * s; if (!road.Contains(Pt(x, y)) || !road.Contains(Pt(x + ty * 1.4, y - tx * 1.4)) || !road.Contains(Pt(x - ty * 1.4, y + tx * 1.4))) continue; Paint("paintw", new[] { (x + ty * 1.5, y - tx * 1.5), (x, y), (x - ty * 1.5, y + tx * 1.5) }, .55, z: .036); } }
    }
    // after the buildings: boardwalks from the coast road's pavement to the sand, benches; whatever is paved leaves the pavements alone
    static void FinishWays()
    {
        for (int i = 0; i < Pavings.Count; i++) { var g = Pavings[i].G; if (!g.EnvelopeInternal.Intersects(NewWalk.EnvelopeInternal) || !g.Intersects(NewWalk)) continue; Pavings[i] = Pavings[i] with { G = GF.BuildGeometry(Polys(g.Difference(NewWalk)).Where(p => p.Area > .4).Cast<Geometry>().ToList()) }; }
        var busy = UnaryUnionOp.Union(Pavings.Select(p => p.G).Concat(BuiltList.Where(b => b != null && !b.Intersects(NewWalk))).ToList()).Buffer(1.5); var pb = PreparedGeometryFactory.Prepare(busy);
        foreach (var q in WalkRuns) for (int pi = 2; pi < q.P.Count - 2; pi++)
        {
            var p = q.P[pi]; double d = 0; if (!q.Loop && (p.s < 14 || p.s > q.P[^1].s - 14) || Boardwalks.Any(w => RDist(w[0], (p.x, p.y)) < 95)) continue; var r = Roads[0]; if (r.P.Min(v => RDist(v, (p.x, p.y))) > r.W / 2 + WALKLINE + 1.2) continue;
            double L = RDist((q.P[pi - 2].x, q.P[pi - 2].y), (q.P[pi + 2].x, q.P[pi + 2].y)), nx = -(q.P[pi + 2].y - q.P[pi - 2].y) / L * q.Side, ny = (q.P[pi + 2].x - q.P[pi - 2].x) / L * q.Side; if (CoastDist(p.x + nx * 20, p.y + ny * 20) > CoastDist(p.x, p.y) - 8 || Crossings.Any(c => RDist(c.a, (p.x, p.y)) < 5 || RDist(c.b, (p.x, p.y)) < 5)) continue;
            for (d = 4; d < 135; d += 1) if (CoastDist(p.x + nx * d, p.y + ny * d) < 15) break; if (d is < 12 or > 130) continue; var e = (x: p.x + nx * d, y: p.y + ny * d); if (Cliff(e.x, e.y) > .1 || Bay(e.x, e.y) > .1) continue;
            var ln = LineG(new[] { (p.x + nx * (SIDEWALK - WALKLINE - .05), p.y + ny * (SIDEWALK - WALKLINE - .05)), (e.x, e.y) }, 2.2, false); if (pb.Intersects(ln)) continue; bool steep = false; for (double t = 2; t < d; t += 2) steep |= Math.Abs(SampleH(p.x + nx * t, p.y + ny * t) - SampleH(p.x + nx * (t - 2), p.y + ny * (t - 2))) > .9; if (steep) continue;
            Pave(ln, "deck", .1, false, null, Math.Atan2(ny, nx) * 57.2958 + 90); var l2 = new List<(double x, double y)>(); for (double t = 0; t <= d; t += 12) l2.Add((p.x + nx * t, p.y + ny * t)); l2.Add(e); Boardwalks.Add(l2);
        }
        int nb = 0; foreach (var q in WalkRuns) for (double s = 21; s < q.P[^1].s - 12; s += 58)
        {   // a bench at the back of the pavement facing the road, a bin beside it
            var a = q.P.First(p => p.s >= s); var b = q.P.First(p => p.s >= s + 1.5); if (Crossings.Any(c => RDist(c.a, (a.x, a.y)) < 5 || RDist(c.b, (a.x, a.y)) < 5) || Boardwalks.Any(w => RDist(w[0], (a.x, a.y)) < 5)) continue; if (Math.Abs(RZ(b.x, b.y) - RZ(a.x, a.y)) > .1) continue;   /* too steep: an end would hang in the air */ double L = RDist((a.x, a.y), (b.x, b.y)), tx = (b.x - a.x) / L, ty = (b.y - a.y) / L, nx = -ty * q.Side, ny = tx * q.Side, u = SIDEWALK - WALKLINE - .42, z = RZ(a.x, a.y) + .15;
            Ents.Add(("prop_bench_09", WX + a.x + nx * u, WY + a.y + ny * u, z, Math.Atan2(ny, nx) * 57.2958 - 90, 90)); if (nb++ % 2 == 0) Ents.Add(("prop_bin_08a", WX + a.x + nx * (u + .05) + tx * 1.7, WY + a.y + ny * (u + .05) + ty * 1.7, z, Math.Atan2(ny, nx) * 57.2958 + 90, 90));
        }
        Console.WriteLine($"boardwalks: {Boardwalks.Count}, benches on the pavements: {nb}");
    }

    // ---------------------------------------------------------------- the graph
    class WN { public double X, Y; public int Zone, Chain; public List<int> L = new(); }
    static List<WN> WalkGraph()
    {
        var g = new List<WN>(); int chain = 0; int N(double x, double y, int zone = -1) { g.Add(new WN { X = x, Y = y, Zone = zone < 0 ? ZoneAt(x, y) : zone, Chain = chain }); return g.Count - 1; } bool Ln(int a, int b) { if (a >= 0 && b >= 0 && a != b && !g[a].L.Contains(b) && g[a].L.Count < 5 && g[b].L.Count < 5) { g[a].L.Add(b); g[b].L.Add(a); return true; } return false; }
        int[] Chain(IEnumerable<(double x, double y)> p, int zone = -1, bool loop = false, double step = 14) { chain++; var o = new List<int>(); foreach (var q in p) o.Add(N(q.x, q.y, zone)); for (int i = 1; i < o.Count; i++) if (RDist((g[o[i]].X, g[o[i]].Y), (g[o[i - 1]].X, g[o[i - 1]].Y)) < step * 2.2) Ln(o[i - 1], o[i]); if (loop) Ln(o[0], o[^1]); return o.ToArray(); }
        // the city: the four corners of every junction, the pavements between them, the zebra crossings
        var c = new int[5, 4, 2, 2]; double Hx(int i) => (i == 0 ? 5.5 : 6.5) + 2.3; double Hy(int j) => (j == 0 ? 5.5 : j == 3 ? 11 : 6.5) + 2.3;
        for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) c[i, j, a, b] = N(AveX[i] + (a * 2 - 1) * Hx(i), StrY[j] + (b * 2 - 1) * Hy(j));
        void Side(int a, int b) { var p = g[a]; var q = g[b]; int prev = a; int n = (int)Math.Round(RDist((p.X, p.Y), (q.X, q.Y)) / 26); for (int k = 1; k < n; k++) { int m = N(Lerp(p.X, q.X, (double)k / n), Lerp(p.Y, q.Y, (double)k / n)); Ln(prev, m); prev = m; } Ln(prev, b); }
        for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) { for (int b = 0; b < 2; b++) { if (j > 0 || i > 0) Ln(c[i, j, 0, b], c[i, j, 1, b]); if (i < 4) Side(c[i, j, 1, b], c[i + 1, j, 0, b]); } for (int a = 0; a < 2; a++) { Ln(c[i, j, a, 0], c[i, j, a, 1]); if (j < 3) Side(c[i, j, a, 1], c[i, j + 1, a, 0]); } }
        foreach (int q in new[] { 0, 1 }) { var ne = Chain(Enumerable.Range(0, 5).Select(i => (-80.0 + i * 12.5, -20 + (q * 2 - 1) * Hy(3))), 0); Ln(c[4, 3, 1, q], ne[0]); }      // Neon Boulevard up to the roundabout
        // the promenade along Ocean Drive
        var pr = new List<(double, double)>(); for (double y = -312; y < -10; y += 15) pr.Add((-551.5 - (y is > -245 and < -65 ? 2 : 0), y)); var pi = Chain(pr, 0); for (int j = 0; j < 4; j++) { int n = pi.OrderBy(q => Math.Abs(g[q].Y - StrY[j])).First(); Ln(n, c[0, j, 0, 1]); }
        // the pavements outside the city, their crossings, the boardwalks
        var runs = new List<int[]>(); foreach (var q in WalkRuns)
        {   // a point every 13 m on the straight, more in the corners
            var pts = new List<(double x, double y)> { (q.P[0].x, q.P[0].y) }; double last = 0, turn = 0; for (int i = 1; i + 1 < q.P.Count; i++) { double a0 = Math.Atan2(q.P[i].y - q.P[i - 1].y, q.P[i].x - q.P[i - 1].x), a1 = Math.Atan2(q.P[i + 1].y - q.P[i].y, q.P[i + 1].x - q.P[i].x), d = a1 - a0; while (d > Math.PI) d -= 2 * Math.PI; while (d < -Math.PI) d += 2 * Math.PI; turn += d; if (q.P[i].s - last > 13 || Math.Abs(turn) > .6 && q.P[i].s - last > 2.5) { pts.Add((q.P[i].x, q.P[i].y)); last = q.P[i].s; turn = 0; } }
            if (!q.Loop) pts.Add((q.P[^1].x, q.P[^1].y)); runs.Add(Chain(pts, -1, q.Loop, 16));
        }
        int Insert((double x, double y) p)
        {   // the point of the pavements nearest to p, as a node of its own where none is close
            double best = 7; int ba = -1, bb = -1; (double x, double y) at = p; foreach (var l in runs) for (int i = 1; i < l.Length; i++) { var a = g[l[i - 1]]; var b = g[l[i]]; double d = Seg2(p.x, p.y, (a.X, a.Y), (b.X, b.Y)); if (d >= best || !a.L.Contains(l[i])) continue; double vx = b.X - a.X, vy = b.Y - a.Y, t = Math.Clamp(((p.x - a.X) * vx + (p.y - a.Y) * vy) / (vx * vx + vy * vy + 1e-9), 0, 1); best = d; ba = l[i - 1]; bb = l[i]; at = (a.X + vx * t, a.Y + vy * t); }
            if (ba < 0) return -1; foreach (int e in new[] { ba, bb }) if (RDist((g[e].X, g[e].Y), at) < 3 && g[e].L.Count < 5) return e; g[ba].L.Remove(bb); g[bb].L.Remove(ba); chain = g[ba].Chain; int m = N(at.x, at.y); Ln(ba, m); Ln(m, bb); int li = runs.FindIndex(l => { int i = Array.IndexOf(l, ba); return i >= 0 && i + 1 < l.Length && l[i + 1] == bb; }); runs[li] = runs[li].TakeWhile(v => v != bb).Append(m).Concat(runs[li].SkipWhile(v => v != bb)).ToArray(); return m;
        }
        int cr = 0; foreach (var (a, b) in Crossings) if (Ln(Insert(a), Insert(b))) cr++;
        // the beaches: a line 13 m in from the water, and the boardwalks down to it
        var bl = new List<(double x, double y)>(); for (int k = 0; k < Coastline.Count; k++) { var a = Coastline[k]; var b = Coastline[(k + 1) % Coastline.Count]; double L = RDist(a, b) + 1e-9, nx = -(b.y - a.y) / L, ny = (b.x - a.x) / L; if (CoastDist(a.x + nx * 3, a.y + ny * 3) < 0) { nx = -nx; ny = -ny; } var p = (x: a.x + nx * 14, y: a.y + ny * 14); if (Cliff(p.x, p.y) > .08 || Bay(p.x, p.y) > .1 || CoastDist(p.x, p.y) < 10 || PBuilt.Contains(Pt(p.x, p.y)) || RoadArea.Distance(Pt(p.x, p.y)) < 5 || WalkArea.Distance(Pt(p.x, p.y)) < 3) continue; if (bl.Count == 0 || RDist(bl[^1], p) > 12) bl.Add(p); } var beach = Chain(bl, 5);
        foreach (var w in Boardwalks) { var l = Chain(w, 5); Ln(Insert(w[0]), l[0]); int n = beach.Where(q => g[q].L.Count < 5).OrderBy(q => RDist((g[q].X, g[q].Y), w[^1])).First(); if (RDist((g[n].X, g[n].Y), w[^1]) < 16) Ln(l[^1], n); }
        // pier, quay, jetties, resort deck, lookout, terminal, park, roundabout, beach club
        {   // two lanes along the pier, round the head outside the wheel's fence, across between the benches
            (double, double) P(double u, double v) => Kit_(PIER_X, PIER_Y, PIER_A, u, v); double E = -PIER_L - HEAD_L; var l = Chain(Enumerable.Range(0, 12).Select(i => P(-3.3, -5 - i * 12.5)), 5); var q = Chain(Enumerable.Range(0, 12).Select(i => P(3.3, -5 - i * 12.5)), 5); foreach (int i in new[] { 0, 5, 11 }) Ln(l[i], q[i]);
            var h = Chain(new[] { P(3.3, -PIER_L - 9), P(14.6, -PIER_L - 9), P(14.6, -PIER_L - 21), P(14.6, E + 5.6), P(4, E + 5.6), P(-4, E + 5.6), P(-14.6, E + 5.6), P(-14.6, -PIER_L - 21), P(-14.6, -PIER_L - 9), P(-3.3, -PIER_L - 9) }, 5, true, 14); Ln(q[^1], h[0]); Ln(l[^1], h[^1]);
        }
        var qy = Chain(Enumerable.Range(0, 13).Select(i => (-72 + i * 15.0, -349.0 - (i > 10 ? -14 : 0))), 6);
        Chain(new[] { (-349.0, -397.6), (-334, -397.6), (-318, -397.6), (-302, -397.6), (-292.5, -403), (-292.5, -418), (-293, -433), (-310, -434), (-330, -434), (-347, -433.5), (-349.5, -418) }, 9, true);
        Chain(LookoutPath(13.9, 9), 4, false, 10);
        Chain(Enumerable.Range(0, 9).Select(i => Apron(-56 + i * 14, 56.4)), 2); Chain(Enumerable.Range(0, 5).Select(i => Apron(-28 + i * 14, 29.6)), 2);
        { var b = Block(2, 1); double cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2; var p1 = Chain(new[] { (b.x0 - .5, b.y0 + 8), (cx - 20, cy - 14), (cx, cy - 6), (cx + 14, cy + 10), (b.x1 + .5, b.y1 - 8) }, 1, false, 22); var p2 = Chain(new[] { (b.x0 - .5, b.y1 - 8), (cx - 34, cy + 16), (cx - 30, cy - 4), (cx - 14, cy - 10) }, 1, false, 22); var p3 = Chain(new[] { (cx + 22, cy - 2), (b.x1 + .5, cy - 4) }, 1, false, 22); Ln(p2[^1], p1[2]); Ln(p3[0], p1[2]); }
        Chain(Enumerable.Range(0, 12).Select(i => (RBX + 21.8 * Math.Cos(i * Math.PI / 6 + .1), RBY + 21.8 * Math.Sin(i * Math.PI / 6 + .1))), 0, true, 12);
        Chain(Enumerable.Range(0, 16).Select(i => { double a = i * Math.PI / 8 + .2; return (x: RBX + (RBR + 6 + 3.5) * Math.Cos(a), y: RBY + (RBR + 6 + 3.5) * Math.Sin(a)); }).Where(p => WalkArea.Contains(Pt(p.x, p.y).Buffer(.8))), 0, false, 9);
        Chain(Enumerable.Range(0, 8).Select(i => (300 + 24.0 * Math.Cos(i * Math.PI / 4), -474 + 24.0 * Math.Sin(i * Math.PI / 4))), 5, true, 20);
        // whatever touches is joined: the nearest points of two stretches with nothing but pavement between them
        string[] soft = { "lawn", "gravel", "court" }; var floor = UnaryUnionOp.Union(Pavings.Where(p => !soft.Contains(p.Mat)).Select(p => p.G).Append(WalkArea).ToList()).Buffer(.45); var pf = PreparedGeometryFactory.Prepare(floor); int joined = 0; var pairs = new List<(double d, int a, int b)>();
        for (int a = 0; a < g.Count; a++) for (int b = a + 1; b < g.Count; b++) { if (g[a].Chain == g[b].Chain || Math.Abs(g[a].X - g[b].X) > 19) continue; double d = RDist((g[a].X, g[a].Y), (g[b].X, g[b].Y)); if (d < 19) pairs.Add((d, a, b)); }
        foreach (var (d, a, b) in pairs.OrderBy(p => p.d)) { if (Near(a, b, 5) || Math.Abs(GroundZ(g[a].X, g[a].Y) - GroundZ(g[b].X, g[b].Y)) > 1.2 || !pf.Contains(GF.CreateLineString(new[] { new Coordinate(g[a].X, g[a].Y), new Coordinate(g[b].X, g[b].Y) }))) continue; if (Ln(a, b)) joined++; }
        bool Near(int a, int b, int hops) { var seen = new HashSet<int> { a }; var f = new List<int> { a }; for (int h = 0; h < hops; h++) { f = f.SelectMany(q => g[q].L).Where(seen.Add).ToList(); if (seen.Contains(b)) return true; } return false; }
        // points nobody can get to or that stand on a road go
        var road = RoadArea.Buffer(-.3); int bad = g.Count(n => road.Contains(Pt(n.X, n.Y))), alone = g.Count(n => n.L.Count == 0); int parts = 0; { var seen = new HashSet<int>(); for (int i = 0; i < g.Count; i++) if (seen.Add(i)) { parts++; var st = new Stack<int>(); st.Push(i); while (st.Count > 0) foreach (int q in g[st.Pop()].L) if (seen.Add(q)) st.Push(q); } }
        // no point where a lamp, a palm or a bench stands: it moves aside
        int moved = 0; var solid = Ents.Where(e => e.lod > 80 && Math.Abs(e.x - WX) < 760 && Math.Abs(e.y - WY) < 700 && System.Text.RegularExpressions.Regex.IsMatch(e.arch, "lamp|palm|tree|planter|bench|bin_|hydrant|postbox|phonebox|telescope|umbrella")).Select(e => (x: e.x - WX, y: e.y - WY)).GroupBy(e => ((int)Math.Floor(e.x / 8), (int)Math.Floor(e.y / 8))).ToDictionary(q => q.Key, q => q.ToList());
        foreach (var n in g) for (int it = 0; it < 4; it++) { bool hit = false; int bx = (int)Math.Floor(n.X / 8), by = (int)Math.Floor(n.Y / 8); for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (solid.TryGetValue((bx + i, by + j), out var l)) foreach (var s in l) { double d = RDist((n.X, n.Y), s); if (d is > .9 or < 1e-3) continue; n.X = s.x + (n.X - s.x) / d * .95; n.Y = s.y + (n.Y - s.y) / d * .95; hit = true; } if (!hit) break; moved++; }
        Console.WriteLine($"walk graph: {g.Count} points in {parts} parts, {cr} country crossings, {joined} joins, {bad} on a road, {alone} alone, {moved} moved, {string.Join(" ", g.GroupBy(n => n.Zone).Select(q => $"{ZoneNames[q.Key]} {q.Count()}"))}");
        return g;
    }
}
