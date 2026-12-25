// The outsides of our city buildings, second edition (2026-12-21), made with the building kit (Kit.cs): Hawick Gardens' two towers
// with a different curved terrace on every storey, and the Mile High Club with bracing, sky lobbies and staggered fins.
// The volumes, floors and glass in front of the interiors are the same as before (interiors and exports depend on them).
static partial class Build
{
    // a kit in the frame the u/v helpers work in (FrX, FrY, FrH), z = world height
    static Kit FrameKit(string name, double ground, float lod = 2500, float det = 300) => new Kit(name, FrX - WX, FrY - WY, 0, FrH, lod, det) { GroundAt = ground, Coll = true };
    // what stands on a big flat roof: louvred plant with cooling towers and ducts, rows of solar panels and, on a terrace, lawns between paths with trees and benches
    static void RoofScape(Kit k, double x0, double y0, double x1, double y1, double z, bool garden, int seed)
    {
        var r = new Random(seed); double w = x1 - x0, d = y1 - y0, m = 2.2, py0 = y0 + d * (garden ? .62 : .5);
        // the plant yard (north part): louvred screen, two rows of cooling towers, ducts, vents
        double px0 = x0 + m + w * .08, px1 = x1 - m - w * .08, py1 = y1 - m - 1.5; k.Ring("ribd", Kit.Rec(px0, py0, px1, py1), .18, z, z + 3.2, true, null, "metald"); k.Cap(k.M, "gravel", Kit.Rec(px0 + .2, py0 + .2, px1 - .2, py1 - .2), z + .04, true);
        int nt = Math.Max(2, (int)((px1 - px0 - 4) / 5.2));
        for (int i = 0; i < nt; i++)
        {
            double cx = Lerp(px0 + 3, px1 - 3, nt == 1 ? .5 : i / (nt - 1.0)), cy = py0 + 3.6; k.Box("metalg", cx - 1.9, cy - 1.9, z + .3, cx + 1.9, cy + 1.9, z + 2.7, "SNEWT", false); for (double q = .7; q < 2.3; q += .26) k.Box("metald", cx - 1.95, cy - 1.95, z + q, cx + 1.95, cy + 1.95, z + q + .09, "SNEW", false, k.D);
            k.Cyl("steel", cx, cy, z + 2.7, z + 3.5, 1.45, 1.6, 20, false); k.Cap(k.M, "black", Kit.Circ(cx, cy, 1.42, 20), z + 3.05, true); foreach (double a in new[] { 0.0, 60, 120 }) { double c = Math.Cos(a * Math.PI / 180) * 1.4, s = Math.Sin(a * Math.PI / 180) * 1.4; k.Tube("metalg", new[] { (cx - c, cy - s, z + 3.25), (cx + c, cy + s, z + 3.25) }, .07, 4, k.D); }
        }
        for (double q = py0 + 8; q < py1 - 2; q += 4.2) { if (r.NextDouble() < .55) k.Duct(px0 + 2, q, z + .04, px1 - px0 - 4); else for (double a = px0 + 3; a < px1 - 2; a += 4.4) k.AC(a, q, z + .04, 3, 1.8, 1.9); }
        // the south part: solar panels in tilted rows, or a garden terrace
        double gx0 = x0 + m, gx1 = x1 - m, gy0 = y0 + m, gy1 = py0 - 1.6;
        if (!garden)
        {
            for (double q = gy0 + .6; q + 1.7 < gy1; q += 3.1) for (double a = gx0 + 1; a + 9.6 < gx1; a += 10.8)
            {
                k.Quad4("glass_blue", (a, q, z + .35), (a + 9.6, q, z + .35), (a + 9.6, q + 1.6, z + 1.05), (a, q + 1.6, z + 1.05)); k.Quad4("metalg", (a + 9.6, q + 1.62, z + .1), (a, q + 1.62, z + .1), (a, q + 1.6, z + 1.05), (a + 9.6, q + 1.6, z + 1.05), false, k.D);
                for (double b = a; b < a + 9.7; b += 1.6) k.Tube("metalg", new[] { (b, q, z + .37), (b, q + 1.6, z + 1.07) }, .03, 4, k.D);
            }
            return;
        }
        k.Cap(k.M, "deck", Kit.Rec(gx0, gy0, gx1, gy1), z + .06, true); int nx = Math.Max(2, (int)(w / 14)), ny = Math.Max(1, (int)((gy1 - gy0) / 13));
        for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++)
        {
            double a0 = Lerp(gx0, gx1, i / (double)nx) + 1.3, a1 = Lerp(gx0, gx1, (i + 1.0) / nx) - 1.3, b0 = Lerp(gy0, gy1, j / (double)ny) + 1.3, b1 = Lerp(gy0, gy1, (j + 1.0) / ny) - 1.3; var bed = Kit.Rec(a0, b0, a1, b1);
            if ((i + j) % 4 == 2) { k.Cap(k.M, "pavew", bed, z + .1, true); k.Ring("concraw", bed, .3, z, z + .16); for (double a = a0 + 1.6; a + 2 < a1; a += 3.4) { k.Box("veneer", a, b0 + 1.4, z + .1, a + .75, b0 + 3.4, z + .42, "SNEWT", false, k.D); k.Box("linen", a + .05, b0 + 1.45, z + .42, a + .7, b0 + 3.35, z + .52, "SNEWT", false, k.D); } continue; }
            k.Ring("concraw", bed, .32, z, z + .55, true); k.Cap(k.M, "lawn", Kit.Rec(a0 + .3, b0 + .3, a1 - .3, b1 - .3), z + .45, true);
            k.Prop(new[] { "prop_tree_olive_01", "prop_palm_fan_03_b", "prop_bush_lrg_04b" }[(i + j) % 3], Lerp(a0, a1, .5), Lerp(b0, b1, .5), z + .4, r.Next(360), 260); k.Strip("neon_warm", new[] { (a0, b0 - .02, z + .5), (a1, b0 - .02, z + .5) }, .025);
        }
    }
    // an axis-aligned block standing out of one face of the box: a0..a1 along it, d0..d1 out of it
    static void FaceBox(Kit k, string mat, char s, double u0, double v0, double u1, double v1, double a0, double a1, double d0, double d1, double z0, double z1, Model md = null)
    {
        if (s == 'S') k.Box(mat, a0, v0 - d1, z0, a1, v0 - d0, z1, "SNEWTB", false, md); else if (s == 'N') k.Box(mat, a0, v1 + d0, z0, a1, v1 + d1, z1, "SNEWTB", false, md);
        else if (s == 'W') k.Box(mat, u0 - d1, a0, z0, u0 - d0, a1, z1, "SNEWTB", false, md); else k.Box(mat, u1 + d0, a0, z0, u1 + d1, a1, z1, "SNEWTB", false, md);
    }
    // the stretch t0..t1 of a face as a path with the outside on its right (t from the face's start corner, counter-clockwise)
    static List<(double x, double y)> FaceRun(char s, double u0, double v0, double u1, double v1, double t0, double t1) => s switch { 'S' => new() { (u0 + t0, v0), (u0 + t1, v0) }, 'E' => new() { (u1, v0 + t0), (u1, v0 + t1) }, 'N' => new() { (u1 - t0, v1), (u1 - t1, v1) }, _ => new() { (u0, v1 - t0), (u0, v1 - t1) } };

    // ---- a residential storey: random bays of glass and warm panels, a curved slab whose terraces wander round the tower with height
    static void TerraceFloors(Kit k, double u0, double v0, double u1, double v1, double z0, int n, double fh, int first, double phase, string panel, Func<int, bool> noSlab = null)
    {
        double W = u1 - u0, D = v1 - v0, per = 2 * (W + D);
        for (int f = 0; f < n; f++)
        {
            double z = z0 + f * fh; int fi = first + f; var rect = Kit.Rec(u0, v0, u1, v1);
            k.Sides(k.M, "plaster_white", rect, z, z + .12); k.Sides(k.M, "plaster_white", rect, z + fh - .32, z + fh);
            foreach (char s in "SENW")
            {
                double L = s is 'S' or 'N' ? W : D, t = 0; bool solid = false;
                while (t < L - .01)
                {
                    double w = solid ? 1.1 + k.Rnd.NextDouble() * .9 : 3.0 + k.Rnd.NextDouble() * 3.2; if (L - t - w < 1.2) w = L - t; var run = FaceRun(s, u0, v0, u1, v1, t, t + w);
                    if (solid && w < 2.6) k.Path(k.M, panel, run, z + .12, z + fh - .32); else k.Rooms("home", run, z + .12, fh - .44, 3.2);
                    double a = s switch { 'S' => u0 + t, 'E' => v0 + t, 'N' => u1 - t, _ => v1 - t }; if (t > .1) FaceBox(k, "metald", s, u0, v0, u1, v1, a - .04, a + .04, 0, .07, z + .12, z + fh - .32);
                    t += w; solid = !solid;
                }
            }
            if (noSlab != null && noSlab(fi)) continue;
            // the slab's edge: the distance from the glass follows a slow wave that turns with the storeys
            var ins = new List<(double x, double y)>(); var outs = new List<(double x, double y)>(); var dep = new List<double>();
            double Dep(double s) { double q = .5 + .5 * Math.Sin(2 * Math.PI * (2 * s / per) + fi * .55 + phase) * .8 + .1 * Math.Sin(2 * Math.PI * (5 * s / per) - fi * .3); return .4 + 1.75 * Smooth(Math.Clamp(q, 0, 1)); }
            void Add(double x, double y, double nx, double ny, double s) { double d = Dep(s); ins.Add((x, y)); outs.Add((x + nx * d, y + ny * d)); dep.Add(d); }
            double s0 = 0; var cs = new[] { (u0, v0, 1.0, 0.0, W), (u1, v0, 0.0, 1.0, D), (u1, v1, -1.0, 0.0, W), (u0, v1, 0.0, -1.0, D) };
            foreach (var (x, y, tx, ty, L) in cs)
            {
                double a0 = Math.Atan2(-tx, ty); for (int q = 0; q < 5; q++) { double a = a0 - Math.PI / 2 + q * Math.PI / 8; Add(x, y, Math.Cos(a), Math.Sin(a), s0); }   // round the corner
                int m = (int)Math.Round(L / 1.6); for (int q = 0; q <= m; q++) Add(x + tx * L * q / m, y + ty * L * q / m, ty, -tx, s0 + L * q / m); s0 += L;
            }
            int c = ins.Count; double zt = z + .06, zb = z - .2;
            for (int i = 0; i < c; i++)
            {
                int j = (i + 1) % c; var (a, b, p, q) = (outs[i], outs[j], ins[j], ins[i]);
                if (Kit.Hyp(a.x - b.x, a.y - b.y) > 1e-3) k.Quad4("plaster_white", (a.x, a.y, zb), (b.x, b.y, zb), (b.x, b.y, zt), (a.x, a.y, zt));
                k.Quad4("pavel", (a.x, a.y, zt), (b.x, b.y, zt), (p.x, p.y, zt), (q.x, q.y, zt), true); k.Quad4("plaster_white", (q.x, q.y, zb), (p.x, p.y, zb), (b.x, b.y, zb), (a.x, a.y, zb));
            }
            // balustrades and plants where the terrace is deep enough to stand on
            for (int i = 0; i < c; i++) if (dep[i] > 1.0 && dep[(i + c - 1) % c] <= 1.0)
                {
                    var path = new List<(double x, double y)> { ins[i] }; int j = i; while (dep[j % c] > 1.0 && j < i + c) { var o = outs[j % c]; var a = ins[j % c]; double d = dep[j % c]; path.Add((o.x + (a.x - o.x) * .07 / d, o.y + (a.y - o.y) * .07 / d)); j++; } path.Add(ins[(j - 1) % c]);
                    k.Rail(path, zt, 1.05, "glass", "steel", null, false); int mid = (i + (j - i) / 2) % c; var (e, g) = (outs[mid], ins[mid]); double px = e.x + (g.x - e.x) * .28, py = e.y + (g.y - e.y) * .28; bool alongX = Math.Abs(e.y - g.y) > Math.Abs(e.x - g.x); double hx = alongX ? .9 : .24, hy = alongX ? .24 : .9;
                    if (k.Rnd.NextDouble() < .7) { k.Box("metald", px - hx, py - hy, zt, px + hx, py + hy, zt + .5, "SNEWT", false, k.D); k.Box("leaf", px - hx + .05, py - hy + .05, zt + .5, px + hx - .05, py + hy - .05, zt + .95, "SNEWT", false, k.D); }
                }
            if (fi % 4 == 0) { var lp = outs.Select(o => (o.x, o.y, zb - .03)).ToList(); lp.Add(lp[0]); k.Strip("neon_warm", lp, .03); }
        }
    }

    // ---- an office block: glass ribbons, bronze spandrels, fins in stacks of four storeys, a louvred sky lobby every sixteen, mega bracing
    static void OfficeBlock(Kit k, double u0, double v0, double u1, double v1, double z0, double z1, double fh, string sides, Func<double, bool> own = null, bool brace = true)
    {
        int n = (int)Math.Round((z1 - z0) / fh); bool Lobby(int f) => f % 16 == 15 || f == 0;
        foreach (char s in sides)
        {
            double L = s is 'S' or 'N' ? u1 - u0 : v1 - v0; double At(double t) => s switch { 'S' => u0 + t, 'E' => v0 + t, 'N' => u1 - t, _ => v1 - t };
            for (int f = 0; f < n; f++)
            {
                double z = z0 + f * fh, zt = Math.Min(z + fh, z1); if (own != null && own(z)) continue; var run = FaceRun(s, u0, v0, u1, v1, 0, L);
                if (Lobby(f)) { k.Path(k.M, "metald", run, z, zt); for (double q = z + .3; q < zt - .2; q += .55) FaceBox(k, "brass", s, u0, v0, u1, v1, Math.Min(At(0), At(L)), Math.Max(At(0), At(L)), .02, .3, q, q + .1); continue; }
                k.Path(k.M, "metalg", run, z, z + .95); k.Rooms("office", run, z + .95, zt - z - .95, 3); FaceBox(k, "metalw", s, u0, v0, u1, v1, Math.Min(At(0), At(L)), Math.Max(At(0), At(L)), 0, .16, z + .85, z + .97);
            }
            if (z0 + n * fh < z1 - .01) k.Path(k.M, "metald", FaceRun(s, u0, v0, u1, v1, 0, L), z0 + n * fh, z1);   // what is left over the last whole storey
            for (int f0 = 0; f0 < n; f0 += 4)   // fins: one module off on alternate stacks, so the wall does not read as a grid
            {
                double za = z0 + f0 * fh + .1, zb = Math.Min(z0 + (f0 + 4) * fh - .1, z1); if (own != null) for (int f = f0; f < Math.Min(n, f0 + 4); f++) if (own(z0 + f * fh)) { za = double.NaN; break; } if (double.IsNaN(za)) continue;
                for (double t = f0 / 4 % 2 == 0 ? 1.5 : 3; t < L - .3; t += 3) { double a = At(t); FaceBox(k, "metalw", s, u0, v0, u1, v1, a - .06, a + .06, 0, .38, za, zb); }
            }
            if (!brace) continue;
            double seg = 16 * fh, o = .62; for (double z = z0; z < z1 - seg * .6; z += seg)   // the braces cross once every sixteen storeys
            {
                double zb = Math.Min(z + seg, z1); if (own != null) { bool hit = false; for (double q = z; q < zb; q += fh) hit |= own(q); if (hit) continue; }
                var a = FaceRun(s, u0, v0, u1, v1, 0, L); double nx = s == 'E' ? o : s == 'W' ? -o : 0, ny = s == 'N' ? o : s == 'S' ? -o : 0; k.Tube("metalw", new[] { (a[0].x + nx, a[0].y + ny, z), (a[1].x + nx, a[1].y + ny, zb) }, .42, 4, k.M); k.Tube("metalw", new[] { (a[1].x + nx, a[1].y + ny, z), (a[0].x + nx, a[0].y + ny, zb) }, .42, 4, k.M);
            }
        }
        foreach (var (cu, cv, a, b) in new[] { (u0, v0, 'S', 'W'), (u1, v0, 'S', 'E'), (u0, v1, 'N', 'W'), (u1, v1, 'N', 'E') }) if (sides.Contains(a) && sides.Contains(b)) k.Box("metalw", cu - .75, cv - .75, z0, cu + .75, cv + .75, z1 + .6);
    }

    // ---- street level: shop windows with a room behind each, stone piers with light grooves, a brass transom, a lit canopy; gaps where doors are
    static void StreetFront(Kit k, string stone, char s, double u0, double v0, double u1, double v1, double z0, double z1, double step, (double a0, double a1)[] gaps, (int, int) coll, bool shops = true)
    {
        bool U = s is 'S' or 'N'; double b0 = U ? u0 : v0, b1 = U ? u1 : v1, L = b1 - b0; double T(double a) => s is 'S' or 'E' ? a - b0 : b1 - a;
        void Bx(string m, double a0, double a1, double d0, double d1, double q0, double q1) => FaceBox(k, m, s, u0, v0, u1, v1, a0, a1, d0, d1, q0, q1);
        int n = (int)Math.Round(L / step); double w = L / n;
        for (int i = 0; i < n; i++)
        {
            double a0 = b0 + i * w, a1 = a0 + w, mid = (a0 + a1) / 2; var g = gaps.FirstOrDefault(q => q.a1 > a0 + .01 && q.a0 < a1 - .01); var parts = new List<(double, double)>(); if (g.a1 > g.a0) { if (g.a0 > a0 + .3) parts.Add((a0, g.a0)); if (g.a1 < a1 - .3) parts.Add((g.a1, a1)); } else parts.Add((a0, a1));
            double gz = U ? PlazaAt(mid, s == 'S' ? v0 - 1 : v1 + 1) : PlazaAt(s == 'W' ? u0 - 1 : u1 + 1, mid); if (double.IsNaN(gz)) gz = z0 + 1.5; double sill = gz + .35, head = Math.Min(gz + 3.5, z1 - .8);
            foreach (var (p0, p1) in parts)
            {
                var run = FaceRun(s, u0, v0, u1, v1, Math.Min(T(p0), T(p1)), Math.Max(T(p0), T(p1))); k.Path(k.M, stone, run, z0, sill); Bx("black", p0, p1, 0, .08, gz - .3, gz + .12); if (shops && p1 - p0 > 1.5) k.Rooms("shop", run, sill, head - sill, w); else k.Path(k.M, "slatd", run, sill, head);
                Bx("brass", p0, p1, 0, .1, head, head + .1); Bx("metald", p0, p1, 0, .06, sill - .05, sill + .05); k.Path(k.M, "slat", run, head + .1, z1); int m = (int)((p1 - p0) / 1.5); for (int q = 1; q < m; q++) Bx("metald", p0 + (p1 - p0) * q / m - .025, p0 + (p1 - p0) * q / m + .025, 0, .07, sill, head);
                if (shops && p1 - p0 > 3) { Bx("metald", p0 + .5, p1 - .5, .0, 1.3, head + .14, head + .26); Bx("lit_warm", p0 + .7, p1 - .7, .25, .33, head + .12, head + .14); }
            }
            if (i > 0 && !gaps.Any(q => a0 > q.a0 - .8 && a0 < q.a1 + .8))
            {
                Bx(stone, a0 - .45, a0 + .45, 0, .42, z0, z1); Bx("lit_warm", a0 - .03, a0 + .03, .42, .43, gz + .5, z1 - .4); double c0 = a0 - .45, c1 = a0 + .45;
                if (s == 'S') CollR(c0, v0 - .42, z0, c1, v0, z1, M_CONCRETE, coll); else if (s == 'N') CollR(c0, v1, z0, c1, v1 + .42, z1, M_CONCRETE, coll); else if (s == 'W') CollR(u0 - .42, c0, z0, u0, c1, z1, M_CONCRETE, coll); else CollR(u1, c0, z0, u1 + .42, c1, z1, M_CONCRETE, coll);
            }
        }
    }
    // ---- storeys behind stone fins whose depth runs in waves along the wall
    static void WaveFins(Kit k, string stone, double u0, double v0, double u1, double v1, double z0, double z1, int n, string sides, double pitch = 1.5)
    {
        double fh = (z1 - z0) / n;
        foreach (char s in sides)
        {
            bool U = s is 'S' or 'N'; double b0 = U ? u0 : v0, b1 = U ? u1 : v1, L = b1 - b0; var run = FaceRun(s, u0, v0, u1, v1, 0, L);
            for (int f = 0; f < n; f++) { double z = z0 + f * fh; k.Path(k.M, stone, run, z, z + .7); k.Rooms("office", run, z + .7, fh - .7, 3); }
            int m = (int)Math.Round(L / pitch); for (int i = 1; i < m; i++) { double a = b0 + L * i / m, d = .3 + .55 * (.5 + .5 * Math.Sin(a * .16) * Math.Cos(a * .047)); FaceBox(k, stone, s, u0, v0, u1, v1, a - .09, a + .09, 0, d, z0, z1); }
        }
        foreach (var (cu, cv, a, b) in new[] { (u0, v0, 'S', 'W'), (u1, v0, 'S', 'E'), (u0, v1, 'N', 'W'), (u1, v1, 'N', 'E') }) if (sides.Contains(a) && sides.Contains(b)) k.Box(stone, cu - .6, cv - .6, z0, cu + .6, cv + .6, z1);
    }
    // ---- the data centre: ribbed metal cassettes, a few glazed bays, columns of light
    static void DataBlock(Kit k, double u0, double v0, double u1, double v1, double z0, double z1, int n, string sides)
    {
        double fh = (z1 - z0) / n;
        foreach (char s in sides)
        {
            bool U = s is 'S' or 'N'; double b0 = U ? u0 : v0, b1 = U ? u1 : v1, L = b1 - b0; int m = (int)Math.Round(L / 3.0); double w = L / m; double T(double a) => s is 'S' or 'E' ? a - b0 : b1 - a;
            for (int i = 0; i < m; i++)
            {
                double a0 = b0 + i * w, a1 = a0 + w; var run = FaceRun(s, u0, v0, u1, v1, Math.Min(T(a0), T(a1)), Math.Max(T(a0), T(a1))); bool light = i % 5 == 2;
                for (int f = 0; f < n; f++) { double z = z0 + f * fh; if ((i * 7 + f * 3) % 11 == 0) { k.Rooms("office", run, z + .1, fh - .2, 3); FaceBox(k, "metald", s, u0, v0, u1, v1, a0, a1, 0, .1, z, z + .1); } else { k.Path(k.M, "metald", run, z, z + fh); double d = .12 + .1 * ((i + 2 * f) % 3); FaceBox(k, (i + f) % 4 == 0 ? "metalg" : "ribd", s, u0, v0, u1, v1, a0 + .06, a1 - .06, 0, d, z + .05, z + fh - .05); } }
                if (light) FaceBox(k, "lit_cyan", s, u0, v0, u1, v1, a0 - .05, a0 + .05, .05, .42, z0 + .4, z1 - .4);
            }
        }
        foreach (var (cu, cv) in new[] { (u0, v0), (u1, v0), (u0, v1), (u1, v1) }) k.Box("metald", cu - .5, cv - .5, z0, cu + .5, cv + .5, z1 + .3);
    }
}
