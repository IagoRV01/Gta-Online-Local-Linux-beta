// The interiors, second edition (2026-12-21): every look re-made with our own material library (Kit.cs), the shell of a room with real
// depth (skirting, shadow gaps, fluted and framed panels, curtains, coves), see-through glass, brighter light, baked occlusion and the
// newest furniture of the game. The plans, doors, exit areas and activity points of CustomApts.cs / MhcSuite.cs stay as they were.
static partial class Build
{
    static Dictionary<string, string> KM(string n) => Mt(n).Tex;
    static readonly Dictionary<string, Mat> KitByTex = new();
    // the kit material a texture set belongs to (null: one of the game's)
    static Mat KitOf(Dictionary<string, string> tex)
    {
        if (tex == null || !tex.TryGetValue("DiffuseSampler", out var d) || !d.StartsWith("kit_")) return null; if (KitByTex.TryGetValue(d, out var m)) return m;
        string n = d[4..]; m = MatInfo.ContainsKey(n) || n.StartsWith("plaster_") ? Mt(n) : null; return KitByTex[d] = m;
    }
    // look by look: stone, accent stone, wood floor, panelling, walls, carpet, metal, dark metal, feature wall, soft panels, joinery, light
    static readonly Dictionary<string, string> LOOKS = new()
    {
        ["s01"] = "marbleg marbled chevron veneerd micro carpetd brass black slatd lineng veneerd warm", ["s02"] = "marblew travertine oak panel plaster_cream carpet brass black slat linen veneer warm",
        ["s03"] = "travertine marbled chevron veneerd linen carpetb bronze black slatd linenr veneerd warm", ["s04"] = "microg marbled oakd microd microg carpetd steel black ribd lineng black white",
        ["s05"] = "terrazzo marblew oak rib plaster_white carpet brass metald travertine linen veneer warm", ["c1"] = "marblew zellige oak rib plaster_white carpet steel metald slat linenb veneer white",
        ["c2"] = "terrazzo travertine oakd plaster_sand plaster_cream carpetb bronze black slatd linenr veneerd warm", ["c3"] = "travertine marbled chevron rib plaster_cream carpetb brass black slat linen veneer warm",
        ["c4"] = "marbleg marbled chevron veneerd micro carpetd brass black slatd linend veneerd warm", ["c5"] = "limestone zellige oak veneer plaster_white carpet steel metald slat linenb veneer white",
        ["c6"] = "microg marbleg oakd micro plaster_grey carpetd steel black ribg lineng veneerd white", ["r1"] = "tile brickw oak veneer plaster_cream carpet bronze black brickw linen veneer warm",
        ["r2"] = "limestone brick oakd panel plaster_sand carpetb bronze black brick linenr veneerd warm", ["r3"] = "zellige subway oak veneer plaster_white carpet steel metald slat linenb veneer white",
        ["r4"] = "terrazzo brickd chevron panel plaster_mint carpetd brass black brickd lineng veneerd warm", ["r5"] = "travertine plaster_terra oakd plaster_sand plaster_cream carpetb bronze black slatd linenr veneerd warm",
    };
    static List<SuiteStyle> Renew(List<SuiteStyle> l)
    {
        foreach (var s in l) if (LOOKS.TryGetValue(s.Code, out var v))
            {
                var w = v.Split(' '); s.Stone = KM(w[0] == "tile" ? "terrazzo" : w[0]); s.Accent = KM(w[1]); s.WoodFloor = KM(w[2]); s.Panel = KM(w[3]); s.Upper = KM(w[4]); s.Carpet = KM(w[5]); s.Trim = KM(w[6]); s.Dark = KM(w[7]); s.Feature = KM(w[8]); s.Leather = KM(w[9]); s.Furn = KM(w[10]);
                s.Ceil = new(KM("plaster_white")) { ["BumpSampler"] = "kit_flat_n" }; s.Led = new() { ["DiffuseSampler"] = "kit_neon_" + w[11] }; s.StoneT = Mt(w[0] == "tile" ? "terrazzo" : w[0]).US;
            }
        return l;
    }

    // ---- the shell of one room
    static void SuiteShell(Mlo m, Model md, ORoom r, List<Opening> ops, SuiteLook lk, SuiteStyle st)
    {
        const double T = 0.1; double H = ShellH;
        double x0 = r.X0 + (r.Win.Contains('W') ? 0 : T), x1 = r.X1 - (r.Win.Contains('E') ? 0 : T), y0 = r.Y0 + (r.Win.Contains('S') ? 0 : T), y1 = r.Y1 - (r.Win.Contains('N') ? 0 : T), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        void Grid(Dictionary<string, string> tex, double z, bool down)   // floor and ceiling in 1.5 m pieces, so the baked occlusion has somewhere to go
        { int nx = Math.Max(1, (int)Math.Ceiling((r.X1 - r.X0) / 1.5)), ny = Math.Max(1, (int)Math.Ceiling((r.Y1 - r.Y0) / 1.5)); var p = md.Get("stucco", tex); var km = KitOf(tex); double tu = km?.US ?? lk.FloorT, tv = km?.VS ?? lk.FloorT; for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) { double a = r.X0 + (r.X1 - r.X0) * i / nx, b = r.X0 + (r.X1 - r.X0) * (i + 1) / nx, c = r.Y0 + (r.Y1 - r.Y0) * j / ny, d = r.Y0 + (r.Y1 - r.Y0) * (j + 1) / ny; if (!down) Rect(p, a, c, z, b - a, 0, 0, 0, d - c, 0, 1, 1, a / tu + 50, 50 - d / tv, b / tu + 50, 50 - c / tv, CIN); else Rect(p, a, d, z, b - a, 0, 0, 0, c - d, 0, 1, 1, a / 4 + 50, c / 4 + 50, b / 4 + 50, d / 4 + 50, CIN); } }
        Grid(lk.Floor, 0, false); Grid(st.Ceil, H, true); m.Box(r.X0, r.Y0, -0.3, r.X1, r.Y1, 0, M_CONCRETE, r.Index); m.Box(r.X0, r.Y0, H, r.X1, r.Y1, H + 0.3, M_CONCRETE, r.Index);
        m.Skin[r.Index] = lk.Mode == 0 ? .036 : lk.Mode == 3 ? .026 : .046;
        var lower = md.Get("stucco", lk.Lower); var upper = md.Get("stucco", lk.Upper ?? st.Upper);
        foreach (char side in "SNWE")
        {
            bool alongX = side == 'S' || side == 'N'; double line = side == 'S' ? y0 : side == 'N' ? y1 : side == 'W' ? x0 : x1, mid = side == 'S' ? r.Y0 : side == 'N' ? r.Y1 : side == 'W' ? r.X0 : r.X1, a0 = alongX ? x0 : y0, a1 = alongX ? x1 : y1, inw = alongX ? Math.Sign(cy - line) : Math.Sign(cx - line);
            (double, double) P(double a) => alongX ? (a, line) : (line, a);
            void Rib(Dictionary<string, string> tex, double a, double b, double d0, double d1, double z0, double z1)   // a block on the wall: along a..b, d0..d1 out from it
            { double l0 = line + inw * d0, l1 = line + inw * d1; if (alongX) BlockR(md, "stucco", tex, a, Math.Min(l0, l1), z0, b, Math.Max(l0, l1), z1, 1.0, CIN); else BlockR(md, "stucco", tex, Math.Min(l0, l1), a, z0, Math.Max(l0, l1), b, z1, 1.0, CIN); }
            void Plane(Part p, double a, double b, double z0, double z1, double t)   // wall finish in 1.5 m pieces
            { int n = Math.Max(1, (int)Math.Ceiling((b - a) / 1.5)); for (int k = 0; k < n; k++) { var (s, e) = (P(a + (b - a) * k / n), P(a + (b - a) * (k + 1) / n)); WallF(p, s.Item1, s.Item2, e.Item1, e.Item2, z0, z1, t, cx, cy, CIN); } }
            if (r.Win.Contains(side))
            {
                var (sa, sb) = (P(a0), P(a1)); Plane(md.Get("stucco", st.Dark), a0, a1, 0, .08, 1); Plane(md.Get("stucco", st.Ceil), a0, a1, H - .3, H, 2.4); Rib(st.Stone, a0, a1, 0, .16, .0, .06); Rib(st.Dark, a0, a1, 0, .07, H - .36, H - .3); Rib(st.Dark, a0, a1, 0, .06, .06, .12);
                int nm = (int)Math.Max(1, Math.Round((a1 - a0) / 2.4)); for (int k = 0; k <= nm; k++) { double a = Math.Clamp(a0 + (a1 - a0) * k / nm, a0 + .03, a1 - .03); Rib(st.Dark, a - .025, a + .025, 0, .09, .12, H - .36); }
                var g = md.Get("fhclear"); var cg = new[] { 255, 0, 0, 36 }; double gx = alongX ? 0 : inw * .035, gy = alongX ? inw * .035 : 0;   // the pane in the middle of its frame
                Rect(g, sa.Item1 + gx, sa.Item2 + gy, .1, sb.Item1 - sa.Item1, sb.Item2 - sa.Item2, 0, 0, 0, H - .4, 1, 1, 0, 0, 1, 1, cg); Rect(g, sb.Item1 + gx, sb.Item2 + gy, .1, sa.Item1 - sb.Item1, sa.Item2 - sb.Item2, 0, 0, 0, H - .4, 1, 1, 0, 0, 1, 1, cg);
                if (a1 - a0 > 3.2)   // curtains drawn back at both ends, on a black rail
                {
                    Rib(st.Dark, a0 + .05, a1 - .05, .17, .20, H - .40, H - .37); var cu = md.Get("stucco", st.Leather); foreach (var (c0, dir) in new[] { (a0 + .08, 1.0), (a1 - .08, -1.0) })
                        for (int f = 0; f < 18; f++)
                        {
                            double u0 = c0 + dir * f * .045, u1 = c0 + dir * (f + 1) * .045, d0 = line + inw * (.18 + .035 * Math.Sin(f * 1.9)), d1 = line + inw * (.18 + .035 * Math.Sin((f + 1) * 1.9)); var (p, q) = alongX ? ((u0, d0), (u1, d1)) : ((d0, u0), (d1, u1));
                            foreach (var (s, e) in new[] { (p, q), (q, p) }) Rect(cu, s.Item1, s.Item2, .03, e.Item1 - s.Item1, e.Item2 - s.Item2, 0, 0, 0, H - .42, 1, 1, f * .06, 0, f * .06 + .06, 4, CIN);
                        }
                }
                if (alongX) m.Box(a0, line - (side == 'S' ? .2 : 0), 0, a1, line + (side == 'N' ? .2 : 0), H, M_CONCRETE, r.Index); else m.Box(line - (side == 'W' ? .2 : 0), a0, 0, line + (side == 'E' ? .2 : 0), a1, H, M_CONCRETE, r.Index);
                double pl = side == 'S' || side == 'W' ? line - .15 : line + .15, ox = alongX ? cx : side == 'W' ? -999 : 999, oy = alongX ? (side == 'S' ? -999 : 999) : cy;
                if (alongX) m.Portal(r.Index, 0, a0, pl, a1, pl, 0, H, WinFlags, ox, oy); else m.Portal(r.Index, 0, pl, a0, pl, a1, 0, H, WinFlags, ox, oy); continue;
            }
            var cuts = ops.Where(o => (o.A == r.Index || o.B == r.Index) && (alongX ? o.Axis == 'y' : o.Axis == 'x') && Math.Abs(o.At - mid) < 0.01).OrderBy(o => o.From).ToList(); double cur = a0;
            foreach (var o in cuts.Append(new Opening('-', 0, a1, a1, H, 0, 0, 0)))
            {
                double f = Math.Max(a0, o.From), t = Math.Min(a1, o.To);
                if (f > cur + .01)
                {
                    double lo = Math.Min(line, mid), hi = Math.Max(line, mid), L = f - cur; if (alongX) m.Box(cur, lo, 0, f, hi, H, M_CONCRETE, r.Index); else m.Box(lo, cur, 0, hi, f, H, M_CONCRETE, r.Index);
                    {   // a plane behind everything, so no joint of the panelling is a slit into the night
                        double bk = line - inw * .008;
                        var back = md.Get("stucco", st.Dark);
                        if (alongX) WallF(back, cur, bk, f, bk, 0, H, 1, cx, cy, CIN); else WallF(back, bk, cur, bk, f, 0, H, 1, cx, cy, CIN);
                    }
                    switch (lk.Mode)
                    {
                        case 1:   // wainscot with raised frames, a rail, the wall colour above
                            Plane(lower, cur, f, .12, 1.05, lk.LowerT); Plane(upper, cur, f, 1.1, H, lk.UpperT); Rib(lk.Lower, cur, f, 0, .045, 1.05, 1.1);
                            { int n = Math.Max(1, (int)Math.Round(L / 1.1)); double w = L / n; if (w > .5) for (int k = 0; k < n; k++) { double a = cur + k * w + .1, b = cur + (k + 1) * w - .1; Rib(lk.Lower, a, b, 0, .018, .24, .27); Rib(lk.Lower, a, b, 0, .018, .92, .95); Rib(lk.Lower, a, a + .03, 0, .018, .27, .92); Rib(lk.Lower, b - .03, b, 0, .018, .27, .92); } }
                            break;
                        case 2:   // panels to the ceiling line with shadow gaps, every third bay fluted; plain wall over them
                            Plane(upper, cur, f, 0, H, lk.UpperT);
                            { int n = Math.Max(1, (int)Math.Round(L / 1.25)); double w = L / n; for (int k = 0; k < n; k++) { double a = cur + k * w + .008, b = cur + (k + 1) * w - .008; if (k % 3 == 1 && w > .7) { int q = (int)(w / .09); for (int j = 0; j < q; j++) { double s = a + (b - a) * j / q; Rib(lk.Lower, s + .012, s + (b - a) / q - .012, .004, .045, .12, ShellSZ - .35); } } else Rib(lk.Lower, a, b, .004, .028, .12, ShellSZ - .35); } }
                            Rib(st.Trim, cur, f, 0, .032, ShellSZ - .35, ShellSZ - .335);
                            break;
                        case 3:   // stone to the door heads in big slabs, wall colour over them
                            { double top = Math.Min(2.7, H - .3); int n = Math.Max(1, (int)Math.Round(L / 1.6)); double w = L / n; Plane(upper, cur, f, top, H, lk.UpperT);
                              for (int k = 0; k < n; k++) { double l0 = line + inw * .002, l1 = line + inw * .022, a = cur + k * w + (k == 0 ? .006 : .003), b = cur + (k + 1) * w - (k == n - 1 ? .006 : .003); int seed = k + (int)(Math.Abs(cur) * 7) + side; if (alongX) Slab(md, lk.Lower, a, Math.Min(l0, l1), 0, b, Math.Max(l0, l1), top - .02, seed); else Slab(md, lk.Lower, Math.Min(l0, l1), a, 0, Math.Max(l0, l1), b, top - .02, seed); } Rib(st.Trim, cur, f, 0, .026, top - .02, top); }
                            break;
                        default: Plane(upper, cur, f, .12, H, lk.UpperT); break;
                    }
                    if (lk.Mode != 3) Rib(lk.Mode == 0 ? st.Ceil : st.Dark, cur, f, 0, .035, 0, .12);   // skirting
                    // a switch beside every door, sockets near the ends of the longer walls
                    double run0 = cur;
                    double Skin(double at)   // how far the panelling stands out there
                    {
                        if (lk.Mode != 2) return lk.Mode == 3 ? .022 : 0;
                        int n = Math.Max(1, (int)Math.Round(L / 1.25)), k = (int)((at - run0) / (L / n));
                        return k % 3 == 1 && L / n > .7 ? .045 : .028;
                    }
                    bool doorHere = f < a1 - .01, doorBefore = cur > a0 + .01;
                    if (L > .5 && doorHere) WallPlate(Rib, f - .24, 1.22, Skin(f - .24), false);
                    else if (L > .5 && doorBefore) WallPlate(Rib, cur + .24, 1.22, Skin(cur + .24), false);
                    if (L > 2.5) foreach (double at in new[] { cur + .75, f - .75 }) WallPlate(Rib, at, .34, Skin(at), true);
                }
                if (o.Axis != '-' && o.H < H - .05) Plane(upper, f, t, o.H, H, lk.UpperT);
                cur = Math.Max(cur, t);
            }
        }
        // a dropped border along the solid walls with a cove of light, and a warm light over every 3 m of floor
        var led = md.Get("fhlight", st.Led); int[] lc = st.Led["DiffuseSampler"].EndsWith("white") ? new[] { 255, 246, 234 } : new[] { 255, 226, 188 };
        if (lk.Soffit)
        {
            const double W = .55; var cp = md.Get("stucco", st.Ceil); bool s = !r.Win.Contains('S'), n = !r.Win.Contains('N'), w = !r.Win.Contains('W'), e = !r.Win.Contains('E'); double by0 = y0 + (s ? W : 0), by1 = y1 - (n ? W : 0);
            void Band(double bx0, double bY0, double bx1, double bY1, double fax, double fay, double fbx, double fby)
            {
                Rect(cp, bx0, bY1, ShellSZ, bx1 - bx0, 0, 0, 0, bY0 - bY1, 0, 3, 3, 0, 0, -1, -1, CIN); WallF(cp, fax, fay, fbx, fby, ShellSZ, H - .16, 3, cx, cy, CIN); double dx = fbx - fax, dy = fby - fay, ln = Math.Sqrt(dx * dx + dy * dy), nx = -dy / ln, ny = dx / ln; if (nx * (cx - fax) + ny * (cy - fay) < 0) { nx = -nx; ny = -ny; }
                WallF(led, fax - nx * .04, fay - ny * .04, fbx - nx * .04, fby - ny * .04, H - .15, H - .07, 1, cx, cy, CLit);
            }
            if (s) Band(x0, y0, x1, y0 + W, x0 + (w ? W : 0), y0 + W, x1 - (e ? W : 0), y0 + W); if (n) Band(x0, y1 - W, x1, y1, x0 + (w ? W : 0), y1 - W, x1 - (e ? W : 0), y1 - W);
            if (w) Band(x0, by0, x0 + W, by1, x0 + W, by0, x0 + W, by1); if (e) Band(x1 - W, by0, x1, by1, x1 - W, by0, x1 - W, by1);
        }
        { int nx = Math.Max(1, (int)Math.Round((x1 - x0) / lk.LightStep)), ny = Math.Max(1, (int)Math.Round((y1 - y0) / lk.LightStep)); for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) md.Lights.Add(new Light { X = x0 + (x1 - x0) * (i + .5) / nx, Y = y0 + (y1 - y0) * (j + .5) / ny, Z = H - .35, Point = true, Intensity = lk.LightPower, Falloff = lk.LightFall, R = lc[0], G = lc[1], B = lc[2], Exp = 8, Hours = 0xFFFFFF }); }
    }
}
