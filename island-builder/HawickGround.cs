// The edge of Hawick Gardens' ground (Hawick.cs lays out what is inside). hawick_outline.json (scripts/site_outline.py hg) is the exact outline of what the
// streets, the freeway ramp and Rockstar's grass slope leave uncovered. Until 2026-12-25 the edges came from per-metre samples of the collision and three separate wall
// loops: slits of up to 25 cm all round, and three openings into the old excavation, which is still an empty room under the park. Now one loop goes round the
// whole outline: a face from our ground to below whatever lies outside (the lowest thing there: the ramp also runs on under the street's bridge), a
// collision-only flange under the street, and where the drop is higher than a step, a coping with a railing.
using System.Text.Json;
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
using NetTopologySuite.Triangulate.Polygon;

static partial class Build
{
    internal static (double u, double v, double z, double low)[] HgLine; static Geometry HgArea; static IPreparedGeometry HgPrep; static double[] HgTop;
    internal static bool HgOutline(string dir)
    {
        var path = Path.Combine(dir, "hawick_outline.json"); if (!File.Exists(path)) { Console.WriteLine("hawick: no hawick_outline.json, skipped"); return false; }
        HgLine = JsonDocument.Parse(File.ReadAllText(path)).RootElement.GetProperty("outline").EnumerateArray().Select(p => (p[0].GetDouble(), p[1].GetDouble(), p[2].GetDouble(), p[3].GetDouble())).ToArray();
        HgArea = GF.CreatePolygon(HgLine.Append(HgLine[0]).Select(p => new Coordinate(p.u, p.v)).ToArray()); HgPrep = PreparedGeometryFactory.Prepare(HgArea); return true;
    }
    // the nearest point of the outline: distance, segment, how far along it
    internal static (double d, int k, double t) HgNear(double u, double v)
    {
        double best = 1e9, bt = 0; int bk = 0;
        for (int k = 0; k < HgLine.Length; k++)
        {
            ref var a = ref HgLine[k]; double ex = Math.Abs(a.u - u) + Math.Abs(a.v - v); if (ex * .7 > best + .6) continue; ref var b = ref HgLine[(k + 1) % HgLine.Length];
            double x = b.u - a.u, y = b.v - a.v, l = x * x + y * y, t = l < 1e-12 ? 0 : Math.Clamp(((u - a.u) * x + (v - a.v) * y) / l, 0, 1), d = Math.Sqrt(Math.Pow(a.u + x * t - u, 2) + Math.Pow(a.v + y * t - v, 2)); if (d < best) { best = d; bk = k; bt = t; }
        }
        return (best, bk, bt);
    }
    internal static bool HgInside(double u, double v, double tol) => HgPrep != null && (HgPrep.Contains(GF.CreatePoint(new Coordinate(u, v))) || HgNear(u, v).d < tol);
    // two heaps of the old site at the edge: the south-west corner (2 m of earth behind a wall in steps) and the bank up to the terrace by the spa (a spike). Down to gentle slopes from the street
    static double HgCap(double u, double v, double z)
    {
        if (HgLine == null || !(u < -40 && v < -56) && !(u > 56 && v > 12 && v < 31)) return z; var (d, k, t) = HgNear(u, v); var a = HgLine[k]; var b = HgLine[(k + 1) % HgLine.Length]; double zs = Math.Abs(a.z - b.z) > 1 ? (t < .5 ? a.z : b.z) : a.z + (b.z - a.z) * t;
        return Math.Min(z, u < 0 ? zs + .2 * d + .5 * (Math.Max(0, u + 48) + Math.Max(0, v + 64)) : zs - .1 + .165 * Math.Max(0, v - 14) + Math.Max(0, 59 - u));
    }
    // our heights near the edge: flush with the street where the two differ by less than about 0.6 m, untouched where a wall takes the drop
    static double HgBlend(double u, double v, double z)
    {
        if (HgLine == null) return z; var (d, k, t) = HgNear(u, v); const double R = 5; if (d >= R) return z; var a = HgLine[k]; var b = HgLine[(k + 1) % HgLine.Length];
        double zs = Math.Abs(a.z - b.z) > 1 ? (t < .5 ? a.z : b.z) : a.z + (b.z - a.z) * t, e = zs + .015 - .12 - z, f = Math.Clamp((1.1 - Math.Abs(e)) / .5, 0, 1), w = 1 - d / R;
        return z + e * f * f * (3 - 2 * f) * w * w * (3 - 2 * w);   // (.12: the paving's lift over this height, HgGroundMesh)
    }
    static void HgCutCell(Geometry cell, Part pave, Part grass, Coll coll, double lift)
    {
        foreach (var p in Polys(HgArea.Intersection(cell)))
        {
            if (p.Area < 1e-4) continue; var c = p.InteriorPoint; bool pv = HgPaved(c.X, c.Y); var part = pv ? pave : grass; double tt = pv ? 6 : 8;
            foreach (var q in Polys(new ConstrainedDelaunayTriangulator(p).GetResult()))
            {
                var t = q.ExteriorRing.Coordinates.Take(3).ToArray(); if ((t[1].X - t[0].X) * (t[2].Y - t[0].Y) - (t[2].X - t[0].X) * (t[1].Y - t[0].Y) < 0) (t[1], t[2]) = (t[2], t[1]); int b = part.Verts.Count, cb = coll.Vs.Count;
                foreach (var s in t)
                {
                    var (d, k, f) = HgNear(s.X, s.Y); double z = d < 1e-3 ? HgTopAt(k, lift) + (HgTopAt((k + 1) % HgLine.Length, lift) - HgTopAt(k, lift)) * f : HgZ(s.X, s.Y) + lift;
                    part.Verts.Add(Vx(s.X, s.Y, z, 0, 0, 1, s.X / tt, -s.Y / tt, 1, 0, 0, CH)); var w = MhcW(s.X, s.Y); coll.Vs.Add((w.x, w.y, z));
                }
                part.Idx.AddRange(new[] { b, b + 1, b + 2 }); coll.Tris.Add((cb, cb + 1, cb + 2, pv ? M_CONCRETE : M_GRASS));
            }
        }
    }
    static double HgTopAt(int k, double lift) { HgTop ??= HgLine.Select(p => HgZ(p.u, p.v) + lift).ToArray(); return HgTop[k]; }
    static void HgRim(Model md, Coll coll, double lift)
    {
        int N = HgLine.Length; var stone = md.Get("stucco", FacGranite()); var cap = md.Get("stucco", Tex("isn_plaza_border", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s")); var alu = FacAlu(); var rail = md.Get("stucco", alu);
        // inward direction at every point (the mean of its two sides), for the coping
        var dir = new (double x, double y)[N]; var len = new double[N];
        for (int k = 0; k < N; k++) { var a = HgLine[k]; var b = HgLine[(k + 1) % N]; len[k] = Math.Sqrt(Math.Pow(b.u - a.u, 2) + Math.Pow(b.v - a.v, 2)); dir[k] = (-(b.v - a.v) / len[k], (b.u - a.u) / len[k]); }
        var inn = new (double x, double y)[N]; for (int k = 0; k < N; k++) { var p = dir[(k + N - 1) % N]; var q = dir[k]; double x = p.x + q.x, y = p.y + q.y, l = Math.Max(.3, Math.Sqrt(x * x + y * y)), m = Math.Min(1.6, 2 / l); inn[k] = (x / l * m, y / l * m); }
        void Wall(Part part, (double u, double v) a, (double u, double v) b, double ta, double tb, double la, double lb, double s, bool solid = true)   // seen from the right of a -> b
        {
            double l = Math.Sqrt(Math.Pow(b.u - a.u, 2) + Math.Pow(b.v - a.v, 2)); if (l < 1e-6) return; double x = (b.u - a.u) / l, y = (b.v - a.v) / l; int k = part.Verts.Count;
            foreach (var (p, z, d) in new[] { (a, la, 0.0), (b, lb, l), (b, tb, l), (a, ta, 0.0) }) part.Verts.Add(Vx(p.u, p.v, z, y, -x, 0, (s + d) / 2, -z / 2, x, y, 0, CH)); part.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 });
            if (solid) CQ((a.u, a.v, la), (b.u, b.v, lb), (b.u, b.v, tb), (a.u, a.v, ta));
        }
        void CQ((double u, double v, double z) a, (double u, double v, double z) b, (double u, double v, double z) c, (double u, double v, double z) d) { int k = coll.Vs.Count; foreach (var p in new[] { a, b, c, d }) { var w = MhcW(p.u, p.v); coll.Vs.Add((w.x, w.y, p.z)); } coll.Tris.Add((k, k + 1, k + 2, M_CONCRETE)); coll.Tris.Add((k, k + 2, k + 3, M_CONCRETE)); }
        void Flat(Part part, (double u, double v, double z) a, (double u, double v, double z) b, (double u, double v, double z) c, (double u, double v, double z) d) { int k = part.Verts.Count; foreach (var p in new[] { a, b, c, d }) part.Verts.Add(Vx(p.u, p.v, p.z, 0, 0, 1, p.u / 2, -p.v / 2, 1, 0, 0, CH)); part.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 }); }
        // where the drop needs a railing: measured over the neighbours too, so that it does not come and go
        var drop = new bool[N]; for (int k = 0; k < N; k++) drop[k] = HgTopAt(k, lift) - Math.Min(HgLine[k].z, HgLine[(k + 1) % N].z) > .85;
        var on = new bool[N]; for (int k = 0; k < N; k++) on[k] = Enumerable.Range(-3, 7).Count(d => drop[(k + d + N) % N]) >= 4;
        double s = 0, tall = 0, railing = 0, deep = 0;
        for (int k = 0; k < N; k++)
        {
            int n = (k + 1) % N; var p = HgLine[k]; var q = HgLine[n]; var a = (p.u, p.v); var b = (q.u, q.v); double ta = HgTopAt(k, lift), tb = HgTopAt(n, lift); bool jump = Math.Abs(p.z - q.z) > 1 || Math.Abs(p.low - q.low) > 1;
            double za = jump ? Math.Min(p.z, q.z) : p.z, zb = jump ? za : q.z, la = Math.Min(p.low, jump ? q.low : p.low), lb = jump ? la : q.low; double ca = on[k] ? .1 : 0;
            Wall(ca > 0 || ta - za > .3 ? stone : cap, a, b, ta + ca, tb + ca, Math.Min(ta, la) - .5, Math.Min(tb, lb) - .5, s); deep = Math.Max(deep, ta - la); if (ta - za > .3) tall += len[k];
            double ua = Math.Max(p.z, jump ? q.z : p.z), ub = jump ? ua : q.z; if (ua > ta + .02 || ub > tb + .02) Wall(cap, b, a, Math.Max(ub, tb), Math.Max(ua, ta), tb - .2, ta - .2, s);   // the street stands higher: its side, seen from the park
            double ox = -dir[k].x * 1.3, oy = -dir[k].y * 1.3; foreach (double dz in p.z - p.low > .5 ? new[] { p.z, p.low } : new[] { za }) { double e = dz == za ? zb - za : 0; CQ((p.u, p.v, dz - .3), (p.u + ox, p.v + oy, dz - .3), (q.u + ox, q.v + oy, dz + e - .3), (q.u, q.v, dz + e - .3)); }
            {   // the same flange, drawn, 5 cm under the sidewalk: the street's own edge is not quite where its triangles say (slits of 1 to 3 cm)
                double fz = Math.Min(za, ta) - .05, gz = Math.Min(zb, tb) - .05; var o0 = (p.u - inn[k].x * .5, p.v - inn[k].y * .5); var o1 = (q.u - inn[n].x * .5, q.v - inn[n].y * .5); Flat(cap, (o0.Item1, o0.Item2, fz), (o1.Item1, o1.Item2, gz), (b.u, b.v, gz), (a.u, a.v, fz));
            }
            if (on[k])
            {
                (double u, double v) I((double u, double v) c, int i, double w) => (c.u + inn[i].x * w, c.v + inn[i].y * w); var ia = I(a, k, .4); var ib = I(b, n, .4); double zA = ta + ca, zB = tb + ca; railing += len[k];
                Flat(cap, (a.u, a.v, zA), (b.u, b.v, zB), (ib.u, ib.v, zB), (ia.u, ia.v, zA)); Wall(cap, ib, ia, zB, zA, tb - .15, ta - .15, s, false);
                var ra = I(a, k, .2); var rb = I(b, n, .2); foreach (var (r0, r1) in new[] { (1.0, 1.07), (.68, .71), (.36, .39) }) { Wall(rail, ra, rb, zA + r1, zB + r1, zA + r0, zB + r0, s, false); Wall(rail, rb, ra, zB + r1, zA + r1, zB + r0, zA + r0, s, false); }
                if (k % 4 == 0) BlockR(md, "stucco", alu, ra.u - .03, ra.v - .03, zA - .05, ra.u + .03, ra.v + .03, zA + 1.05, 1, CH);
                Wall(rail, ra, rb, zA + 1.1, zB + 1.1, zA, zB, s, true); rail.Verts.RemoveRange(rail.Verts.Count - 4, 4); rail.Idx.RemoveRange(rail.Idx.Count - 6, 6); CQ((rb.u, rb.v, zB), (ra.u, ra.v, zA), (ra.u, ra.v, zA + 1.1), (rb.u, rb.v, zB + 1.1));   // (collision only)
            }
            s += len[k];
        }
        Console.WriteLine($"hawick: outline {s:0} m, {tall:0} m of wall, {railing:0} m with a railing, the deepest {deep:0.0} m");
    }
}
