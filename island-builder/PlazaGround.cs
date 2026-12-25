// The ground of the Mile High Club block (dressed by Plaza.cs). Until 2026-12-25 it was levelled cell by cell from the building site's own collision
// and cut along its triangles: every edge towards the streets was open underneath, there were holes, shards of the old pit and a trough. Now:
//  - plaza_site.json (scripts/site_outline.py mhc) is the exact outline of what the streets and the station strip leave uncovered, one polygon, with the height
//    of the sidewalk behind each point. The paving ends exactly there and flush with it (the sidewalks are Rockstar's and already level);
//  - the heights inside are a Laplace fill from that outline on 1 m cells; every piece takes its corners from the same field, so no slits;
//  - the station strip (28.3 m) stands 6 m above the south street (22 m): a terrace west of the annex, with a retaining wall and a railing, takes the drop;
//  - all round, a skirt goes down behind the street's edge, and a collision-only flange goes on under it: nothing to look or fall through.
// All in the tower's frame (u, v). Anything that asks for a height on the block uses PlazaAt.
using System.Text.Json;
using NetTopologySuite.Geometries;
using NetTopologySuite.Geometries.Prepared;
using NetTopologySuite.Triangulate.Polygon;

static partial class Build
{
    static double[,] PlazaZ;          // height of each cell (NaN = not ours)
    static (double u, double v, double z)[] PlazaEdge; static Geometry PlazaArea;
    const double PLAZA_BAND = 0.75;   // the dark border along the plaza's outline, m
    const double TER_U = -20, TER_V = -141, TER_N = -118;   // the terrace: u < TER_U, v > TER_V; open to the north past the annex's corner (TER_N)
    static readonly (double u0, double v0, double u1, double v1)[] PlazaCores = { (-26, -46, 83, 46), (-18, -116, 62, -64) };   // under the buildings: left out (1.5 m inside the walls)
    // between two cells next to each other: is the terrace's wall there? (it ends under the annex, out of sight)
    static bool PlazaWall(double u, double v, int di, int dj)
    {
        if (dj == 0) { double x = Math.Round(u + di * 0.5); return (x == TER_U && v > TER_V && v < TER_N) || (x == -18 && v > TER_N && v < -116); }
        double y = Math.Round(v + dj * 0.5); return (y == TER_V && u < TER_U) || (y == TER_N && u > TER_U && u < -18);
    }
    static bool PCell(int i, int j) => i >= 0 && j >= 0 && i < PlazaW && j < PlazaH && !double.IsNaN(PlazaZ[i, j]);
    // the height of a cell's corner (di, dj = 0 | 1): the mean of the cells round it on this side of the wall
    static double PlazaCorner(int i, int j, int di, int dj)
    {
        int a = di == 0 ? -1 : 1, b = dj == 0 ? -1 : 1; double cu = PlazaU0 + i + .5, cv = PlazaV0 + j + .5, s = PlazaZ[i, j]; int n = 1;
        bool wu = PlazaWall(cu, cv, a, 0), wv = PlazaWall(cu, cv, 0, b), ou = !wu && PCell(i + a, j), ov = !wv && PCell(i, j + b);
        if (ou) { s += PlazaZ[i + a, j]; n++; } if (ov) { s += PlazaZ[i, j + b]; n++; }
        if (PCell(i + a, j + b) && ((ou && !PlazaWall(cu + a, cv, 0, b)) || (ov && !PlazaWall(cu, cv + b, a, 0)))) { s += PlazaZ[i + a, j + b]; n++; }
        return s / n;
    }
    static double PlazaIn(int i, int j, double u, double v)
    {
        double x = Math.Clamp(u - PlazaU0 - i, 0, 1), y = Math.Clamp(v - PlazaV0 - j, 0, 1);
        return (PlazaCorner(i, j, 0, 0) * (1 - x) + PlazaCorner(i, j, 1, 0) * x) * (1 - y) + (PlazaCorner(i, j, 0, 1) * (1 - x) + PlazaCorner(i, j, 1, 1) * x) * y;
    }
    static double PlazaAt(double u, double v)   // the paving's height; up to 4 m outside, the sidewalk's; else NaN
    {
        int i = (int)Math.Floor(u - PlazaU0), j = (int)Math.Floor(v - PlazaV0); if (PCell(i, j)) return PlazaIn(i, j, u, v);
        double best = 16, z = double.NaN; foreach (var p in PlazaEdge ?? []) { double d = (p.u - u) * (p.u - u) + (p.v - v) * (p.v - v); if (d < best) { best = d; z = p.z; } } return z;
    }
    static bool PlazaHas(double u0, double v0, double u1, double v1) => PlazaArea != null && PlazaArea.Contains(GF.ToGeometry(new Envelope(u0, u1, v0, v1)));

    static void BuildPlaza(string dir)
    {
        var path = Path.Combine(dir, "plaza_site.json"); if (!File.Exists(path)) { Console.WriteLine("plaza: no plaza_site.json"); return; }
        PlazaEdge = JsonDocument.Parse(File.ReadAllText(path)).RootElement.GetProperty("outline").EnumerateArray().Select(p => (p[0].GetDouble(), p[1].GetDouble(), p[2].GetDouble() + (p[0].GetDouble() < -27.99 ? 0.005 : 0.015))).ToArray();
        int N = PlazaEdge.Length; PlazaU0 = -45; PlazaV0 = -175; PlazaW = 145; PlazaH = 240; PlazaZ = new double[PlazaW, PlazaH];
        Polygon R(double u0, double v0, double u1, double v1) => (Polygon)GF.ToGeometry(new Envelope(u0, u1, v0, v1));
        var ring = GF.CreateLinearRing(PlazaEdge.Select(p => new Coordinate(p.u, p.v)).Append(new Coordinate(PlazaEdge[0].u, PlazaEdge[0].v)).ToArray());
        Geometry area = GF.CreatePolygon(ring); foreach (var c in PlazaCores) area = area.Difference(R(c.u0, c.v0, c.u1, c.v1)); PlazaArea = area;
        var prep = PreparedGeometryFactory.Prepare(area);
        // the edge of the outline nearest to a point: distance and height there
        (double d, double z) Edge(double u, double v)
        {
            double best = 1e9, z = 0;
            for (int k = 0; k < N; k++)
            {
                var a = PlazaEdge[k]; var b = PlazaEdge[(k + 1) % N]; if (Math.Abs(a.u - u) + Math.Abs(a.v - v) > best + 1.2) continue;
                double x = b.u - a.u, y = b.v - a.v, l = x * x + y * y, t = l < 1e-12 ? 0 : Math.Clamp(((u - a.u) * x + (v - a.v) * y) / l, 0, 1), d = Math.Sqrt(Math.Pow(a.u + x * t - u, 2) + Math.Pow(a.v + y * t - v, 2));
                if (d < best) { best = d; z = Math.Abs(a.z - b.z) > 1 ? (t < .5 ? a.z : b.z) : a.z + (b.z - a.z) * t; }
            }
            return (best, z);
        }
        // ---- heights: fixed along the outline, levelled in between
        var fix = new bool[PlazaW, PlazaH];
        for (int i = 0; i < PlazaW; i++) for (int j = 0; j < PlazaH; j++)
        {
            double u = PlazaU0 + i, v = PlazaV0 + j; if (!prep.Intersects(R(u + 1e-6, v + 1e-6, u + 1 - 1e-6, v + 1 - 1e-6))) { PlazaZ[i, j] = double.NaN; continue; }
            var (d, z) = Edge(u + .5, v + .5); fix[i, j] = d < 0.75; PlazaZ[i, j] = d < 0.75 ? z : v < TER_V ? 23 : 27;
            if (fix[i, j] && u == -28) PlazaZ[i, j] = v < TER_V ? 22.025 : Edge(-28, v + .5).z;
        }
        int[][] N4 = { new[] { 1, 0 }, new[] { -1, 0 }, new[] { 0, 1 }, new[] { 0, -1 } }; double move = 1;
        for (int it = 0; it < 6000 && move > 1e-5; it++)
        {
            move = 0;
            for (int i = 0; i < PlazaW; i++) for (int j = 0; j < PlazaH; j++)
            {
                if (fix[i, j] || !PCell(i, j)) continue; double s = 0; int n = 0;
                foreach (var d in N4) if (PCell(i + d[0], j + d[1]) && !PlazaWall(PlazaU0 + i + .5, PlazaV0 + j + .5, d[0], d[1])) { s += PlazaZ[i + d[0], j + d[1]]; n++; }
                if (n == 0) continue; double nz = PlazaZ[i, j] + 1.9 * (s / n - PlazaZ[i, j]); move = Math.Max(move, Math.Abs(nz - PlazaZ[i, j])); PlazaZ[i, j] = nz;
            }
        }
        // ---- the paving, cell by cell: slabs, with a dark border along the outline and the facades
        var md = new Model { Name = "islaneon_mhc_plaza", Txd = "islaneon_txd", OX = MHC_X - WX, OY = MHC_Y - WY, Lod = 3000 }; const double T = 6.0;   // texture repeat: 4 slabs of 1.5 m
        var pave = md.Get("stucco", Tex("isn_plaza_paving", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s")); var granite = Tex("isn_plaza_border", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s"); var band = md.Get("stucco", granite);
        var coll = Colls.TryGetValue((96, 96), out var cc) ? cc : Colls[(96, 96)] = new Coll(); int whole = 0, cut = 0;
        int CV(double u, double v, double z) { var w = MhcW(u, v); coll.Vs.Add((w.x, w.y, z)); return coll.Vs.Count - 1; }
        void CQuad((double u, double v, double z) a, (double u, double v, double z) b, (double u, double v, double z) c, (double u, double v, double z) d) { int k = CV(a.u, a.v, a.z); CV(b.u, b.v, b.z); CV(c.u, c.v, c.z); CV(d.u, d.v, d.z); coll.Tris.Add((k, k + 1, k + 2, M_CONCRETE)); coll.Tris.Add((k, k + 2, k + 3, M_CONCRETE)); }
        var facades = GF.CreateGeometryCollection(new Geometry[] { R(-28, -47.5, 84.5, 47.5), R(ANX_U0, ANX_V0, ANX_U1, ANX_V1) }).Buffer(1.0);
        var border = ring.Buffer(PLAZA_BAND).Union(facades).Union(GF.CreateLineString(new[] { new Coordinate(-28, TER_V), new Coordinate(TER_U, TER_V), new Coordinate(TER_U, TER_N) }).Buffer(0.6)); var pBorder = PreparedGeometryFactory.Prepare(border);
        for (int i = 0; i < PlazaW; i++) for (int j = 0; j < PlazaH; j++)
        {
            if (!PCell(i, j)) continue; double u = PlazaU0 + i, v = PlazaV0 + j; var cell = R(u, v, u + 1, v + 1); bool inside = prep.Contains(cell);
            void Put(Part part, Geometry g)
            {
                foreach (var p in Polys(g))
                {
                    if (p.Area < 1e-5) continue; var tris = ReferenceEquals(g, cell) ? new[] { new[] { 0, 1, 2 }, new[] { 0, 2, 3 } }.Select(q => q.Select(k => new Coordinate(u + (k is 1 or 2 ? 1 : 0), v + (k >= 2 ? 1 : 0))).ToArray()).ToList()
                        : Polys(new ConstrainedDelaunayTriangulator(p).GetResult()).Select(q => q.ExteriorRing.Coordinates.Take(3).ToArray()).ToList();
                    foreach (var t in tris)
                    {
                        if ((t[1].X - t[0].X) * (t[2].Y - t[0].Y) - (t[2].X - t[0].X) * (t[1].Y - t[0].Y) < 0) (t[1], t[2]) = (t[2], t[1]); int b = part.Verts.Count, k0 = coll.Vs.Count;
                        foreach (var q in t) { double z = PlazaIn(i, j, q.X, q.Y); if (!inside) { var e = Edge(q.X, q.Y); if (e.d < 1e-3 && Math.Abs(e.z - z) < 1) z = e.z; } part.Verts.Add(Vx(q.X, q.Y, z, 0, 0, 1, q.X / T, -q.Y / T, 1, 0, 0, CM)); CV(q.X, q.Y, z); }
                        part.Idx.AddRange(new[] { b, b + 1, b + 2 }); coll.Tris.Add((k0, k0 + 1, k0 + 2, M_CONCRETE));
                    }
                }
            }
            if (inside && !pBorder.Intersects(cell)) { Put(pave, cell); whole++; } else if (inside && pBorder.Contains(cell)) { Put(band, cell); whole++; }
            else { var g = inside ? cell : area.Intersection(cell); Put(band, g.Intersection(border)); Put(pave, g.Difference(border)); cut++; }
        }
        // ---- round the edge: a skirt down behind the street's own edge, and under the street a flange that catches whoever finds a slit in its collision
        void Wall(Part part, (double u, double v) a, (double u, double v) b, double ta, double tb, double la, double lb)   // seen from the right of a -> b
        {
            double l = Math.Sqrt(Math.Pow(b.u - a.u, 2) + Math.Pow(b.v - a.v, 2)); if (l < 1e-6) return; double x = (b.u - a.u) / l, y = (b.v - a.v) / l, s = (a.u * x + a.v * y) / 2; int k = part.Verts.Count;
            foreach (var (p, z, d) in new[] { (a, la, 0.0), (b, lb, l), (b, tb, l), (a, ta, 0.0) }) part.Verts.Add(Vx(p.u, p.v, z, y, -x, 0, s + d / 2, -z / 2, x, y, 0, CM));
            part.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 }); CQuad((a.u, a.v, la), (b.u, b.v, lb), (b.u, b.v, tb), (a.u, a.v, ta));
        }
        for (int k = 0; k < N; k++)
        {
            var a = PlazaEdge[k]; var b = PlazaEdge[(k + 1) % N]; double l = Math.Sqrt(Math.Pow(b.u - a.u, 2) + Math.Pow(b.v - a.v, 2)); if (l < 1e-6 || Math.Abs(a.z - b.z) > 1) continue; double nu = (b.v - a.v) / l * 1.3, nv = -(b.u - a.u) / l * 1.3;
            Wall(band, (a.u, a.v), (b.u, b.v), a.z, b.z, a.z - .5, b.z - .5);
            {   // the same, drawn, 5 cm under the sidewalk: slits of 1 to 3 cm along the street's edge
                int q = band.Verts.Count; double fu = nu * .4, fv = nv * .4; foreach (var (pu, pv, pz) in new[] { (a.u, a.v, a.z), (a.u + fu, a.v + fv, a.z), (b.u + fu, b.v + fv, b.z), (b.u, b.v, b.z) }) band.Verts.Add(Vx(pu, pv, pz - .065, 0, 0, 1, pu / 2, -pv / 2, 1, 0, 0, CM)); band.Idx.AddRange(new[] { q, q + 1, q + 2, q, q + 2, q + 3 });
            }
            CQuad((a.u, a.v, a.z - .3), (a.u + nu, a.v + nv, a.z - .3), (b.u + nu, b.v + nv, b.z - .3), (b.u, b.v, b.z - .3));
        }
        // ---- the terrace's retaining wall, its coping and railing; a pier closes it against the stairs' side wall, which our cut line leaves open
        var al = Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s"); var stone = md.Get("stucco", FacGranite()); double low = 99, high = 0;
        void Terrace((double u, double v) a, (double u, double v) b, int iu, int jv, int lu, int lv)   // iu, jv: the cell above; lu, lv: the one below
        {
            int di = (int)Math.Round(a.u - PlazaU0 - iu), dj = (int)Math.Round(a.v - PlazaV0 - jv), ei = (int)Math.Round(b.u - PlazaU0 - iu), ej = (int)Math.Round(b.v - PlazaV0 - jv);
            double ta = PlazaCorner(iu, jv, di, dj), tb = PlazaCorner(iu, jv, ei, ej), la = PlazaCorner(lu, lv, (int)Math.Round(a.u - PlazaU0 - lu), (int)Math.Round(a.v - PlazaV0 - lv)), lb = PlazaCorner(lu, lv, (int)Math.Round(b.u - PlazaU0 - lu), (int)Math.Round(b.v - PlazaV0 - lv));
            Wall(stone, a, b, ta, tb, la - .4, lb - .4); low = Math.Min(low, Math.Min(la, lb)); high = Math.Max(high, Math.Max(ta, tb));
        }
        int Iu(double u) => (int)Math.Round(u - PlazaU0); int Jv(double v) => (int)Math.Round(v - PlazaV0);
        for (double u = -28; u < TER_U; u++) Terrace((u, TER_V), (u + 1, TER_V), Iu(u), Jv(TER_V), Iu(u), Jv(TER_V) - 1);
        for (double v = TER_V; v < TER_N; v++) Terrace((TER_U, v), (TER_U, v + 1), Iu(TER_U) - 1, Jv(v), Iu(TER_U), Jv(v));
        var kP = (96, 96); double top = high + .16;
        BlockR(md, "stucco", granite, -27.7, TER_V - .1, high - .1, TER_U + .1, TER_V + .3, top, 1.5, CM, kP, M_CONCRETE); BlockR(md, "stucco", granite, TER_U - .3, TER_V + .3, high - .1, TER_U + .1, TER_N, top, 1.5, CM, kP, M_CONCRETE);
        foreach (var (dz, r) in new[] { (1.0, .035), (.68, .015), (.36, .015) }) { BlockR(md, "stucco", al, -27.7, TER_V + .1 - r, top + dz - r, TER_U - .1 + r, TER_V + .1 + r, top + dz + r, 1, CM); BlockR(md, "stucco", al, TER_U - .1 - r, TER_V + .1 + r, top + dz - r, TER_U - .1 + r, TER_N, top + dz + r, 1, CM); }
        for (double u = -27; u < TER_U - .5; u += 1.38) BlockR(md, "stucco", al, u - .03, TER_V + .07, top, u + .03, TER_V + .13, top + 1.0, 1, CM);
        for (double v = TER_V + .1; v < TER_N; v += 1.42) BlockR(md, "stucco", al, TER_U - .13, v - .03, top, TER_U - .07, v + .03, top + 1.0, 1, CM);
        CollR(-27.7, TER_V + .05, top, TER_U - .05, TER_V + .15, top + 1.05, M_CONCRETE, kP); CollR(TER_U - .15, TER_V + .05, top, TER_U - .05, TER_N, top + 1.05, M_CONCRETE, kP);
        BlockR(md, "stucco", FacGranite(), -28.35, -142.5, 21.5, -27.6, -139.8, 29.36, 3, CM, kP, M_CONCRETE); BlockR(md, "stucco", granite, -28.4, -142.55, 29.36, -27.55, -139.75, 29.46, 1.5, CM);
        // ---- outside our outline the old site's collision also held sidewalk: given back at its own heights (collision only)
        int back = PlazaGiveBack(dir, prep, coll);
        Models.Add(md); var wo = MhcW(0, 0); Ents.Add((md.Name, wo.x, wo.y, 0, MHC_H, 3000));
        double steep = 0; string at = ""; for (int i = 0; i < PlazaW; i++) for (int j = 0; j < PlazaH; j++) foreach (var d in N4) if (PCell(i, j) && PCell(i + d[0], j + d[1]) && !PlazaWall(PlazaU0 + i + .5, PlazaV0 + j + .5, d[0], d[1]) && PlazaZ[i, j] - PlazaZ[i + d[0], j + d[1]] > steep) { steep = PlazaZ[i, j] - PlazaZ[i + d[0], j + d[1]]; at = $"u {PlazaU0 + i} v {PlazaV0 + j}"; }
        Console.WriteLine($"plaza: {area.Area:0} m2, {whole} whole cells, {cut} cut, terrace {low:0.0}..{high:0.0}, steepest {steep * 100:0} % at {at}, {back} old sidewalk pieces, doors {PlazaAt(0, -48.6):0.00} {PlazaAt(10, -119.6):0.00} {PlazaAt(65.6, -100):0.00} {PlazaAt(54, 48.6):0.00}");
        FurnishPlaza();
    }
    static int PlazaGiveBack(string dir, IPreparedGeometry ours, Coll coll)
    {
        var path = Path.Combine(dir, "plaza_grid.json"); if (!File.Exists(path)) return 0; int n = 0; var bld = GF.ToGeometry(new Envelope(-28.5, 85, -48, 48)).Union(GF.ToGeometry(new Envelope(ANX_U0 - .5, ANX_U1 + .5, ANX_V0 - .5, ANX_V1 + .5))); var mine = ours.Geometry.Union(bld).Buffer(.02); var pm = PreparedGeometryFactory.Prepare(mine);
        foreach (var e in JsonDocument.Parse(File.ReadAllText(path)).RootElement.GetProperty("tris").EnumerateArray())
        {
            var t = e.EnumerateArray().Select(x => x.GetDouble()).ToArray(); if (Math.Min(t[0], Math.Min(t[3], t[6])) < -28 || Math.Max(t[2], Math.Max(t[5], t[8])) > 33) continue;
            double nz = (t[3] - t[0]) * (t[7] - t[1]) - (t[4] - t[1]) * (t[6] - t[0]); if (Math.Abs(nz) < .02) continue; if (nz < 0) for (int k = 0; k < 3; k++) (t[3 + k], t[6 + k]) = (t[6 + k], t[3 + k]);
            var g = GF.CreatePolygon(new[] { new Coordinate(t[0], t[1]), new Coordinate(t[3], t[4]), new Coordinate(t[6], t[7]), new Coordinate(t[0], t[1]) }); if (pm.Contains(g)) continue;
            double ax = t[3] - t[0], ay = t[4] - t[1], az = t[5] - t[2], bx = t[6] - t[0], by = t[7] - t[1], bz = t[8] - t[2], x = ay * bz - az * by, y = az * bx - ax * bz, w = ax * by - ay * bx;
            foreach (var p in Polys(pm.Intersects(g) ? g.Difference(mine) : g))
            {
                if (p.Area < .01) continue;
                foreach (var q in Polys(new ConstrainedDelaunayTriangulator(p).GetResult()))
                {
                    var c = q.ExteriorRing.Coordinates.Take(3).ToArray(); if ((c[1].X - c[0].X) * (c[2].Y - c[0].Y) - (c[2].X - c[0].X) * (c[1].Y - c[0].Y) < 0) (c[1], c[2]) = (c[2], c[1]); int b = coll.Vs.Count;
                    foreach (var s in c) { var m = MhcW(s.X, s.Y); coll.Vs.Add((m.x, m.y, t[2] - (x * (s.X - t[0]) + y * (s.Y - t[1])) / w - .02)); } coll.Tris.Add((b, b + 1, b + 2, M_CONCRETE)); n++;
                }
            }
        }
        return n;
    }
}
