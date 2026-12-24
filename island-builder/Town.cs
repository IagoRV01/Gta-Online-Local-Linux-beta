// Isla Neón, second edition: the Neon District. Twelve blocks between the avenues (AveX) and streets (StrY); every building is a Kit.
// A building's front looks to its own -y; Face() gives the yaw for the side of the block it stands on.
static partial class Build
{
    const double WestF = -90, NorthF = 180, EastF = 90, SouthF = 0;
    static (double x0, double y0, double x1, double y1) Block(int i, int j) => (AveX[i] + (i == 0 ? 10.2 : 11.2), StrY[j] + (j == 0 ? 10.2 : 11.2), AveX[i + 1] - 11.2, StrY[j + 1] - (j == 2 ? 15.7 : 11.2));
    static Kit B(string name, double x, double y, double yaw, float lod = 1500, double z = CITYZ + 0.15) => new Kit(name, x, y, z, yaw, lod);
    static void Built_(Kit k, double x0, double y0, double x1, double y1, double m = 1) => BuiltList.Add(PolyG(new[] { k.W(x0 - m, y0 - m), k.W(x1 + m, y0 - m), k.W(x1 + m, y1 + m), k.W(x0 - m, y1 + m) }));

    // ---------------------------------------------------------------- ground floors
    // shopfronts between piers along the front y = 0 from x0 to x1: glass, stall riser, sign band, awnings
    static void Shopfront(Kit k, double x0, double x1, double h, string wall, string trim, int[] signs, string awn = null, string frame = "metald", double y = 0, double bay = 6.4)
    {
        const double pier = .45, door = 1.15, post = .14; double L = x1 - x0, top = h - 1.15; int n = Math.Max(1, (int)Math.Round(L / bay)); double b = L / n; var w = new List<Kit.Win>();
        for (int i = 0; i < n; i++)
        {   // the shop window and its door look into the same shop
            double u = b * i + pier, v = b * (i + 1) - pier, cut = v - door - post, all = v - u, wide = Math.Min(1, all / (2 * (top - .35))); int shop = ShopNo++ * 5 % 16;
            w.Add(new Kit.Win { U0 = u, U1 = cut, Z0 = .35, Z1 = top, Kind = "shop", Frame = frame, NX = 3, NY = 2, Deep = .3, Cell = shop, P0 = 0, P1 = wide * (cut - u) / all });
            w.Add(new Kit.Win { U0 = v - door, U1 = v, Z0 = .02, Z1 = top, Kind = "shop", Frame = frame, NX = 1, NY = 2, Deep = .5, Cell = shop, P0 = wide * (v - door - u) / all, P1 = wide });
        }
        k.Wall(wall, x0, y, x1, y, 0, h, w);
        // sign band between two mouldings, panelled stall risers, pier feet and capitals, door pulls
        k.Box(trim, x0, y - .12, h - .95, x1, y, h - .1, "SEWTB", false, k.D); foreach (double z in new[] { h - 1.0, h - .13 }) k.Box(trim, x0 - .02, y - .18, z, x1 + .02, y, z + .09, "SEWTB", false, k.D);
        for (int i = 0; i < n; i++)
        {
            double u = x0 + b * i, a = u + pier, v = u + b - pier, cut = v - door - post, c = u + b / 2;
            k.Box(trim, a, y - .05, .05, cut, y, .29, "SEWTB", false, k.D); int np = Math.Max(2, (int)((cut - a) / 1.1)); for (int j = 0; j < np; j++) k.Box(trim, Lerp(a, cut, (j + .1) / np), y - .075, .1, Lerp(a, cut, (j + .9) / np), y - .05, .25, "SEWTB", false, k.D);
            foreach (double q in new[] { u, u + b - pier }) { k.Box(trim, q + .06, y - .07, 0, q + pier - .06, y, .5, "SEWT", false, k.D); k.Box(trim, q + .02, y - .1, top + .02, q + pier - .02, y, top + .14, "SEWTB", false, k.D); }
            k.Tube("steel", new[] { (v - .16, y + .36, 1.0), (v - .16, y + .36, 1.5) }, .02);
            if (signs.Length > 0 && signs[i % signs.Length] >= 0) k.Sign(signs[i % signs.Length], c, y - .19, h - .9, 2.7, false);
            if (awn != null) k.Awning(c - b / 2 + .5, c + b / 2 - .5, y - .02, h - 1.05, 1.5, .5, awn);
        }
    }
    static int ShopNo;
    static void PlainFloor(Kit k, double w, double d, double z0, double z1, string mat, bool front = false) { double X = w / 2; if (front) k.Wall(mat, -X, 0, X, 0, z0, z1); k.Wall(mat, X, 0, X, d, z0, z1, new[] { new Kit.Win { U0 = d - 4, U1 = d - 2.9, Z0 = z0 + .02, Z1 = z0 + 2.2, Kind = "door" } }); k.Wall(mat, X, d, -X, d, z0, z1, new[] { new Kit.Win { U0 = 3, U1 = 5.6, Z0 = z0 + .02, Z1 = z0 + 2.7, Kind = "door", Frame = "metalg" } }); k.Wall(mat, -X, d, -X, 0, z0, z1); }

    // ---------------------------------------------------------------- Ocean Drive hotels: rounded corners, eyebrows, a fin with the name in neon
    static Kit Deco(string name, double x, double y, double yaw, double w, double d, int fl, string wall, string accent, string neon, int sign, int style, string awn)
    {
        var k = B(name, x, y, yaw); double X = w / 2, g = 4.5, fh = 3.35, top = g + fl * fh, r = style == 1 ? 0.02 : 3.2; var fp = Kit.RRec(-X, 0, X, d, r, r, .02, .02, 7);
        // terrace, porch, ground floor
        k.Box("terrazzo", -X, -3.4, -.1, X, 0, .42, "SEWT", true); k.Steps("terrazzo", -2.4, 2.4, -3.4, .42, 0, .34, .14); k.Rail(new[] { (-X + .1, 0.0), (-X + .1, -3.3), (-2.5, -3.3) }, .42, .9, "bars", accent); k.Rail(new[] { (2.5, -3.3), (X - .1, -3.3), (X - .1, 0) }, .42, .9, "bars", accent);
        double q = r + .3; var gw = new List<Kit.Win>(); int gn = (int)((X - q - 2.2) / 3.4); double gb = (X - q - 2.2) / gn; for (int i = 0; i < gn; i++) foreach (int s in new[] { -1, 1 }) { double c = X + s * (2.2 + gb * (i + .5)); gw.Add(new Kit.Win { U0 = c - gb / 2 + .25, U1 = c + gb / 2 - .25, Z0 = .5, Z1 = 3.5, Kind = "shop", Frame = "metalw", NX = 2, NY = 2, Deep = .3, Cell = new[] { SHOP_CAFE, SHOP_BAR, SHOP_DECO }[(i + s + 1) % 3] }); } gw.Add(new Kit.Win { U0 = X - 1.7, U1 = X + 1.7, Z0 = .43, Z1 = 3.5, Kind = "shop", Frame = "brass", NX = 4, NY = 2, Deep = .55, Cell = SHOP_DECO });
        var front = new List<(double x, double y)> { (-X + r, 0), (X - r, 0) }; k.Wall(wall, -X, 0, X, 0, 0, g, gw.Where(a => a.U0 > r + .1 && a.U1 < w - r - .1)); if (r > 1) { k.Path(k.M, wall, fp.Take(8).ToList(), 0, g); k.Path(k.M, wall, fp.Skip(8).Take(8).ToList(), 0, g); }
        PlainFloor(k, w, d, 0, g, wall); k.Box(accent, -X + .1, -2.9, 3.62, X - .1, .05, 3.85, "SEWTB", false); foreach (double c in new[] { -X + 1.1, -X * .5, X * .5, X - 1.1 }) k.Cyl(accent == "plaster_white" ? "plaster_white" : accent, c, -2.5, .42, 3.62, .17, .17, 12, false, true); k.Strip("neon_" + neon, new[] { (-X + .1, -2.94, 3.74), (X - .1, -2.94, 3.74) }, .04);
        // upper floors: windows that turn the corner, a thin eyebrow over every row
        double fin = 1.9; for (int f = 0; f < fl; f++)
        {
            double z = g + f * fh; double L = X - r - fin; foreach (int s in new[] { -1, 1 })
            {
                double a = s < 0 ? -X + r : fin, b = s < 0 ? -fin : X - r; var ws = style == 2 ? Kit.Bays(b - a, 2.7, new[] { z }, 1.35, .75, 1.75, "home", 1, 3, "metalw", null, accent, .2, .3) : Kit.Bays(b - a, 3.5, new[] { z }, 2.3, .85, 1.6, "home", 2, 1, "metalw", null, accent, .2, .3); k.Wall(wall, a, 0, b, 0, z, z + fh, ws);
                if (r > 1) { var arc = s < 0 ? fp.Take(8).ToList() : fp.Skip(8).Take(8).ToList(); k.Path(k.M, wall, arc, z, z + .85); k.Rooms("home", arc, z + .85, 1.6, 2.6); k.Path(k.M, wall, arc, z + 2.45, z + fh); foreach (var p in arc.Where((_, i) => i % 3 == 1)) k.Box("metalw", p.x - .05, p.y - .05, z + .85, p.x + .05, p.y + .05, z + 2.45, "SNEW", false, k.D); }
            }
            var eb = r > 1 ? fp.Take(16).ToList() : new List<(double x, double y)> { (-X, .3), (-X, 0), (X, 0), (X, .3) }; k.Ledge(accent, eb, .6, z + 2.62, .13, null, true);
            foreach (int s in new[] { 1, -1 }) { var ws = Kit.Bays(d - r, 4.2, new[] { z }, 1.5, .85, 1.6, "home", 2, 1, "metalw", null, accent, .2, 1.2); if (s > 0) k.Wall(wall, X, r, X, d, z, z + fh, ws); else k.Wall(wall, -X, d, -X, r, z, z + fh, ws); }
            k.Wall(wall, X, d, -X, d, z, z + fh, Kit.Bays(w, 4.4, new[] { z }, 1.3, 1, 1.3, "home", 1, 1, "metalw", null, null, .15));
        }
        // the fin, stepped parapet, neon
        double ft = top + (style == 0 ? 6.5 : style == 1 ? 4.2 : 5); foreach (var (fx, fy, fz) in style == 1 ? new[] { (1.9, -.9, ft), (1.2, -1.35, ft + 1.4) } : new[] { (1.9, -1.1, ft - 1.2), (1.05, -1.5, ft) }) k.Box(accent, -fx, fy, g - .5, fx, 1.6, fz, "SNEWTB"); foreach (int s in new[] { -1, 1 }) k.Strip("neon_" + neon, new[] { (s * 1.95, -1.15, g), (s * 1.95, -1.15, ft - 1.25) }, .05);
        k.Blade(sign, 0, -1.5, g + 1.2, Math.Min(ft - g - 2, 9.5), 1.9); if (style == 0) { k.Cyl("metalw", 0, 0, ft, ft + 3.5, .12, .04, 8); k.NeonLoop("neon_" + neon, Kit.Circ(0, 0, .7, 20), ft + 1.2, .05); }
        k.Cap(k.M, "roofg", Kit.Offset(fp, -.1), top + .02, true); var up = fp.ToList(); k.Ring(wall, up, .28, top, top + .95); k.Ledge(accent, up, .12, top + .95, .14); k.Ring(accent, up, .3, top + .95, top + 1.09); k.Box(wall, -X * .55, -.02, top + .9, X * .55, .36, top + 1.9, "SNEWT"); k.Box(accent, -X * .55 - .08, -.1, top + 1.9, X * .55 + .08, .44, top + 2.05, "SNEWTB"); k.NeonLoop("neon_" + neon, fp, top + .8, .045, .1);
        k.AC(-X * .5, d * .6, top); k.AC(X * .55, d * .7, top); k.Vent(-2, d * .8, top); k.Box("plaster_white", 2, d * .35, top, 6, d * .55, top + 2.7, "SNEWT", true); k.Duct(-X * .2, d * .45, top, 3);
        var brow = r > 1 ? fp.Take(16).ToList() : new List<(double x, double y)> { (-X, .3), (-X, 0), (X, 0), (X, .3) }; for (int f = 0; f < fl; f++) k.NightPath(f % 2 == 0 ? neon : neon == "pink" ? "cyan" : neon == "cyan" ? "pink" : "warm", brow, g + f * fh + 2.69, .055, .66); k.NightLoop(neon, fp, top + 1.02, .1, .2); foreach (int s in new[] { -1, 1 }) { k.NightLine(neon, new[] { (s * 1.98, -1.17, g), (s * 1.98, -1.17, ft - 1.2) }, .11); foreach (double v in new[] { d * .3, d * .75 }) k.Wash(s * X, v, .3, s, 0, neon); }
        k.CPrism(fp, 0, top + 1, M_PLASTER); k.CBox(-1.9, -1.4, g - .5, 1.9, 0, ft, M_PLASTER); k.CBox(-X, -2.9, 3.62, X, 0, 3.85); Built_(k, -X, -3.6, X, d);
        for (double c = -X + 2.4; c < X - 1.5; c += 4.1) if (Math.Abs(c) > 3) { k.Prop("prop_table_03b_cs", c, -1.5, .42, 0); k.Prop("prop_table_03_chr", c - .9, -1.5, .42, 90); k.Prop("prop_table_03_chr", c + .9, -1.5, .42, -90); }
        foreach (int s in new[] { -1, 1 }) { k.Lamp(s * X * .5, -1.6, 3.4, 8, 5, neon); k.Lamp(s * 2.5, -2.4, g + 1, 14, 7, neon, true, 0, .35, .94, 60); }
        return k.Done();
    }

    // ---------------------------------------------------------------- flats: balconies between piers, shops or a lobby below, a roof with a pergola
    static Kit Flats(string name, double x, double y, double yaw, double w, double d, int fl, string wall, string wall2, string rail, string rmat, int[] signs, string awn, int style = 0, string cope = "metalg")
    {
        var k = B(name, x, y, yaw); double X = w / 2, g = 4.6, fh = 3.2, top = g + fl * fh, bd = 1.7; double L0 = signs.Length > 0 ? -2.6 : -X;
        if (signs.Length > 0) { Shopfront(k, -X, -2.2, g, wall2, "microd", signs, awn); Shopfront(k, 2.2, X, g, wall2, "microd", signs.Reverse().ToArray(), awn); k.Wall("slatd", -2.2, 0, 2.2, 0, 0, g, new[] { new Kit.Win { U0 = .6, U1 = 3.8, Z0 = .05, Z1 = 3, Kind = "shop", Frame = "brass", NX = 2, NY = 1, Deep = .6, Cell = SHOP_GALLERY } }); } else k.Wall(wall2, -X, 0, X, 0, 0, g, Kit.Bays(w, 4, new[] { 0.0 }, 2.7, .4, 3, "home", 2, 2, "metald", null, null, .3));
        k.Box("metald", -2.4, -1.9, 3.35, 2.4, .02, 3.55, "SEWTB"); k.Lamp(0, -1.2, 3.2, 7, 5); PlainFloor(k, w, d, 0, g, wall2); k.Ledge(cope, Kit.Rec(-X, 0, X, d), .1, g - .12, .22);
        int n = Math.Max(2, (int)Math.Round(w / 6.4)); double b = w / n;
        for (int f = 0; f < fl; f++)
        {
            double z = g + f * fh; bool last = f == fl - 1;
            for (int i = 0; i < n; i++)
            {
                double c = -X + b * (i + .5); bool alt = style == 1 && (i + f) % 2 == 0, solid = style == 2 && i % 2 == 1; string wm = solid ? wall2 : wall;
                if (alt || solid) k.Wall(wm, c - b / 2, 0, c + b / 2, 0, z, z + fh, new[] { new Kit.Win { U0 = b / 2 - 2, U1 = b / 2 - .5, Z0 = z + .8, Z1 = z + 2.5, Kind = "home", NX = 1, Sill = cope }, new Kit.Win { U0 = b / 2 + .5, U1 = b / 2 + 2, Z0 = z + .8, Z1 = z + 2.5, Kind = "home", NX = 1, Sill = cope } });
                else { k.Wall(wm, c - b / 2, 0, c + b / 2, 0, z, z + fh, new[] { new Kit.Win { U0 = .7, U1 = b - .7, Z0 = z + .03, Z1 = z + 2.55, Kind = "home", NX = 4, Deep = .18 } }); k.Balcony(c - b / 2 + .3, c + b / 2 - .3, 0, z, bd, wall == "plaster_white" ? "plaster_white" : "concrete", rail, rmat); if (k.Rnd.NextDouble() < .55) { int bi = k.Rnd.Next(4); double bx = (k.Rnd.NextDouble() - .5) * 2.4; int by = k.Rnd.Next(360); k.Prop(new[] { "prop_chair_08", "prop_plant_int_01b", "prop_table_03_chr", "prop_pot_plant_01a" }[bi], c + bx, -.9, z, bi % 2 == 0 ? by % 50 - 25 : by, 60); /* a chair looks out over the street */ } }
                if (i > 0) k.Box(wall2, c - b / 2 - .14, -(style == 0 ? bd : .25), z, c - b / 2 + .14, 0, z + fh, "SEW");
            }
            foreach (int s in new[] { 1, -1 }) { var ws = Kit.Bays(d, 4.4, new[] { z }, 1.7, .8, 1.7, "home", 2, 1, "metald", null, cope, .2, 1); if (s > 0) k.Wall(wall, X, 0, X, d, z, z + fh, ws); else k.Wall(wall, -X, d, -X, 0, z, z + fh, ws); }
            var bw = Kit.Bays(w, 5, new[] { z }, 1.6, .8, 1.7, "home", 2, 1, "metald", null, cope, .2); k.Wall(wall2, X, d, -X, d, z, z + fh, bw);
        }
        for (int f = 1; f < fl; f++) k.Ledge(cope, Kit.Rec(-X, 0, X, d), .05, g + f * fh - .2, .16);        // a string course on every floor, rainwater pipes on the corners
        foreach (int s in new[] { -1, 1 }) { k.Downpipe(s * X, .3, s, 0, g + .1, top); k.Downpipe(s * X, d - .3, s, 0, .1, top); k.Downpipe(s * (X - .4), d, 0, 1, .1, top); }
        var fp = Kit.Rec(-X, 0, X, d); k.FlatRoof(fp, top, 1, wall, cope, "roofg", 3); double px = X - 5, py = d * .5;   // stair head and pergola
        k.Box(wall2, -X + 2, d - 6, top, -X + 6, d - 2, top + 2.8, "SNEWT", true); k.Cap(k.M, "deck", Kit.Rec(px - 4, 1.2, px + 4, 7), top + .06, true); foreach (double a in new[] { px - 3.8, px + 3.8 }) foreach (double e in new[] { 1.5, 6.7 }) k.Box("slatd", a - .08, e - .08, top, a + .08, e + .08, top + 2.6, "SNEW"); for (double e = 1.4; e < 7; e += .55) k.Box("slatd", px - 4, e - .04, top + 2.6, px + 4, e + .04, top + 2.75, "SNEWTB", false, k.D);
        var nc = new[] { "warm", "cyan", "warm", "pink", "cool" }[k.Rnd.Next(5)]; k.NightLoop(nc, fp, top + 1.06, .1, .14); for (int f = 0; f < fl; f++) k.NightLine("warm", new[] { (-X + .3, -bd - .04, g + f * fh - .12), (X - .3, -bd - .04, g + f * fh - .12) }, .035);
        foreach (int s in new[] { -1, 1 }) foreach (double v in new[] { d * .28, d * .74 }) k.Wash(s * X, v, .3, s, 0, nc == "cool" ? "warm" : nc);
        k.CPrism(fp, 0, top, M_PLASTER); Built_(k, -X, -2, X, d); return k.Done();
    }

    // ---------------------------------------------------------------- glass towers
    static Kit Tower(string name, double x, double y, double yaw, double w, double d, int fl, string kind, string span, string fin, double r, string neon, int crown, double fh = 3.9)
    {
        var k = B(name, x, y, yaw, 3000); double X = w / 2, g = 7.5; var fp = r < 1 ? Kit.Rec(-X, 0, X, d) : Kit.RRec(-X, 0, X, d, r, r, r, r, 6); var lob = Kit.Offset(fp, -2.2); var c = lob.ToList(); c.Add(lob[0]);
        k.Rooms("shop", c, 0.05, 5.6, 5); k.Sides(k.M, "metald", lob, 5.65, g); k.Prism("concrete", fp, g - .5, g, false, true, false, null, null, true, "slat"); for (int i = 0; i < 4; i++) foreach (int s in new[] { 0, 1 }) { double cx = Lerp(-X + r + .6, X - r - .6, i / 3.0); k.Box("concrete", cx - .45, s == 0 ? .25 : d - 1.15, 0, cx + .45, s == 0 ? 1.15 : d - .25, g, "SNEW", true); }
        k.Box("metald", -4, -2.6, 3.7, 4, 2.4, 3.95, "SNEWTB", true); k.Strip("neon_" + neon, new[] { (-4.0, -2.63, 3.82), (4, -2.63, 3.82) }, .04); k.CPrism(lob, 0, g, M_CONCRETE); foreach (double a in new[] { -8.0, 0, 8 }) k.Lamp(Math.Clamp(a, -X + 2, X - 2), 1, 6.6, 11, 6);
        double top = g + fl * fh; int mid = crown == 2 ? (int)(fl * .62) : fl; k.Curtain(fp, g, mid, fh, kind, span, .85, fin == null ? 0 : 1.6, fin ?? "metalg", .3, fin == null ? .22 : 0); k.CPrism(fp, g - .5, g + mid * fh, M_CONCRETE); var tp = fp;
        if (crown == 2) { double zt = g + mid * fh; tp = Kit.RRec(-X + w * .22, d * .12, X - w * .08, d * .88, r * .8, r * .8, r * .8, r * .8, 6); k.Cap(k.M, "deck", Kit.Offset(fp, -.3), zt + .02, true); k.Ring(span, Kit.Offset(fp, .06), .4, zt - .25, zt + .14); k.Rail(Closed2(Kit.Offset(fp, -.12)), zt + .14, 1.05); k.Curtain(tp, zt, fl - mid, fh, kind, span, .85, fin == null ? 0 : 1.6, fin ?? "metalg", .3, fin == null ? .22 : 0); k.CPrism(tp, zt, top, M_CONCRETE); k.Prop("prop_pot_plant_01a", -X + 2, d * .5, zt); }
        k.Cap(k.M, "roofg", tp, top + .02, true); k.Ring(span, tp, .3, top, top + 1.2); var cr = Kit.Offset(tp, -2.5); k.Prism("metalg", cr, top, top + 4.2, true, false, true, null, "roofg"); k.NeonLoop("neon_" + neon, tp, top + 1.25, .1, .06); k.NeonLoop("neon_" + neon, cr, top + 4.1, .08, .06);
        {   // at night: the crown as a lantern, the edges or every few floors drawn in neon
            for (int i = 0; i < 3; i++) k.NightLoop(neon, tp, top + .35 + i * .32, .14, .16); for (int i = 0; i < 4; i++) k.NightLoop(neon, cr, top + 2.6 + i * .42, .16, .14);
            if (crown != 2) { var ed = r > 1 ? Kit.Offset(fp, .42).Where((_, i) => i % 7 == 3).ToList() : Kit.Offset(fp, .42); if (crown == 1) foreach (var q in ed) k.NightLine(neon, new[] { (q.x, q.y, g), (q.x, q.y, top + 1) }, .13); else for (int f = 3; f < fl; f += 4) k.NightLoop(neon, fp, g + f * fh, .1, .42); }
            else { foreach (var q in Kit.Offset(tp, .42).Where((_, i) => i % 7 == 3)) k.NightLine(neon, new[] { (q.x, q.y, g + mid * fh), (q.x, q.y, top + 1) }, .13); for (int f = 0; f <= mid; f += 5) k.NightLoop(neon, fp, g + f * fh, .1, .42); }
            foreach (int s in new[] { -1, 1 }) { k.Wash(s * X, d * .5, .4, s, 0, "warm", 34, 24, 34); k.Wash(s * X * .5, d, .4, 0, 1, neon, 34, 24, 34); }
        }
        if (crown == 1) for (int i = 0; i < tp.Count; i++) { var a = tp[i]; var b = tp[(i + 1) % tp.Count]; double L = Kit.Hyp(b.x - a.x, b.y - a.y); for (double s = .4; s < L; s += 1.2) k.Box("metalw", a.x + (b.x - a.x) * s / L - .07, a.y + (b.y - a.y) * s / L - .07, top + 1.2, a.x + (b.x - a.x) * s / L + .07, a.y + (b.y - a.y) * s / L + .07, top + 7.5, "SNEWT"); }
        if (crown != 0) k.Mast((tp.Min(q => q.x) + tp.Max(q => q.x)) / 2, d / 2, top + 4.2, 16); k.AC(tp[0].x + 4, d * .3 + 1, top + 4.2, 3, 2, 1.8); Built_(k, -X, 0, X, d, 1); return k.Done();
    }
    static List<(double x, double y)> Closed2(List<(double x, double y)> p) { var q = p.ToList(); q.Add(p[0]); return q; }

    // ---------------------------------------------------------------- shophouses: narrow fronts in their own colours under tiled roofs
    static void ShopRow(string name, double x, double y, double yaw, (double w, int fl, string wall, string trim, string awn, int sign, bool gable)[] h, double d)
    {
        double tot = h.Sum(a => a.w), p = -tot / 2; int n = 0; double c = Math.Cos(yaw * Math.PI / 180), s = Math.Sin(yaw * Math.PI / 180);
        foreach (var a in h)
        {
            double cx = p + a.w / 2; p += a.w; var k = B($"{name}{n++}", x + cx * c, y + cx * s, yaw, 900); double X = a.w / 2, g = 4.1, fh = 3.3, top = g + a.fl * fh; Shopfront(k, -X, X, g, a.wall, a.trim, new[] { a.sign, -1 }, a.awn, "metald", 0, a.w > 9 ? a.w / 2 : a.w); PlainFloor(k, a.w, d, 0, g, a.wall);
            for (int f = 0; f < a.fl; f++)
            {
                double z = g + f * fh; var ws = Kit.Bays(a.w, 2.9, new[] { z }, 1.25, .15, 2.35, "home", 2, 2, "metalw", "plaster_white", null, .25, .5); k.Wall(a.wall, -X, 0, X, 0, z, z + fh, ws);
                foreach (var w in ws) { double u = -X + (w.U0 + w.U1) / 2; k.Box("plaster_white", u - .95, -.6, z - .02, u + .95, 0, z + .1, "SEWTB"); k.Rail(new[] { (u - .9, 0.0), (u - .9, -.55), (u + .9, -.55), (u + .9, 0) }, z + .1, .95, "bars", "black", null, false); foreach (int e in new[] { -1, 1 }) k.Box(a.trim, u + e * 1.08 - .3, -.06, z + .17, u + e * 1.08 + .3, 0, z + 2.47, "SEWTB", false, k.D); }
                k.Wall(a.wall, X, 0, X, d, z, z + fh); k.Wall(a.wall, -X, d, -X, 0, z, z + fh); k.Wall(a.wall, X, d, -X, d, z, z + fh, Kit.Bays(a.w, 3.4, new[] { z }, 1.2, .8, 1.5, "home", 2, 1, "metalw"));
            }
            k.Box("plaster_white", -X, -.28, top - .3, X, 0, top, "SEWTB"); for (double u = -X + .35; u < X; u += .8) k.Box("plaster_white", u - .1, -.24, top - .55, u + .1, 0, top - .3, "SEWB", false, k.D);
            if (a.gable) k.Hip("tile", -X, 0, X, d, top, 2.6, .5); else k.FlatRoof(Kit.Rec(-X, 0, X, d), top, 1, a.wall, "plaster_white", "roofw", 2); k.Downpipe(-X + .3, d, 0, 1, .1, top); k.CPrism(Kit.Rec(-X, 0, X, d), 0, top, M_PLASTER); Built_(k, -X, -1.6, X, d); k.Lamp(0, -1.4, 2.8, 7, 4); k.Done();
        }
    }

    // ---------------------------------------------------------------- the casino
    static void Palace(double x, double y, double yaw)
    {
        var k = B("palace", x, y, yaw, 2500); double w = 74, d = 46, X = w / 2, g = 6.2; var hall = Kit.RRec(-X, 0, X, d, 6, 6, .02, .02, 8);
        // the podium: travertine arcade with bronze glass
        k.Path(k.M, "travertine", hall.Take(9).ToList(), 0, g + 5); k.Path(k.M, "travertine", hall.Skip(9).Take(9).ToList(), 0, g + 5); var ws = new List<Kit.Win>(); double L = w - 12; for (int i = 0; i < 11; i++) { double c = L * (i + .5) / 11; if (Math.Abs(c - L / 2) < 7) continue; ws.Add(new Kit.Win { U0 = c - 1.9, U1 = c + 1.9, Z0 = .5, Z1 = 8.6, Kind = "glass_bronze", Frame = "brass", NX = 3, NY = 4, Deep = .7 }); } ws.Add(new Kit.Win { U0 = L / 2 - 6.5, U1 = L / 2 + 6.5, Z0 = .3, Z1 = 7.4, Kind = "shop", Frame = "brass", NX = 7, NY = 2, Deep = 2, Cell = SHOP_BAR }); k.Wall("travertine", -X + 6, 0, X - 6, 0, 0, g + 5, ws);
        k.Wall("travertine", X, 6, X, d, 0, g + 5, Kit.Bays(d - 6, 6, new[] { 0.0 }, 3.4, .5, 8, "glass_bronze", 3, 4, "brass", null, null, .6)); k.Wall("travertine", -X, d, -X, 6, 0, g + 5, Kit.Bays(d - 6, 6, new[] { 0.0 }, 3.4, .5, 8, "glass_bronze", 3, 4, "brass", null, null, .6)); var back = new List<Kit.Win> { new Kit.Win { U0 = 8, U1 = 13, Z0 = .05, Z1 = 4, Kind = "door", Frame = "metalg" }, new Kit.Win { U0 = 16, U1 = 21, Z0 = .05, Z1 = 4, Kind = "door", Frame = "metalg" } }; for (int i = 0; i < 8; i++) back.Add(new Kit.Win { U0 = 25.3 + i * 6, U1 = 28.7 + i * 6, Z0 = .5, Z1 = 8, Kind = "glass_bronze", Frame = "brass", NX = 3, NY = 4, Deep = .6 }); foreach (double u in new[] { 8.0, 16 }) back.Add(new Kit.Win { U0 = u + .4, U1 = u + 4.6, Z0 = 5.4, Z1 = 8, Kind = "glass_bronze", Frame = "brass", NX = 3, NY = 2, Deep = .4 });
        k.Wall("travertine", X, d, -X, d, 0, g + 5, back); for (int i = 0; i <= 8; i++) { double u = X - 24 - i * 6; k.Box("limestone", u - .45, d, 0, u + .45, d + .28, g + 4.2, "NEWT"); } k.Box("limestone", X - 22.6, d, 4.35, X - 6.4, d + 1.3, 4.6, "SNEWTB"); k.Box("marbled", -X + 2, d, 0, X - 22.4, d + .16, .45, "NEWT");
        k.Ledge("limestone", hall, .7, g + 5, .7); k.Ring("travertine", hall, .4, g + 5, g + 6.9); k.Cap(k.M, "deck", Kit.Offset(hall, -.3), g + 5.05, true); foreach (double z in new[] { g + 5.2, g + 5.5 }) k.NeonLoop("neon_amber", hall, z, .06, .75); k.NeonLoop("neon_pink", hall, g + 4.7, .06, .1);
        // canopy over the drive-up
        var can = Kit.RRec(-13, -13, 13, 0, 6, 6, .02, .02, 8); k.Prism("plaster_white", can, 5.6, 6.6, true, true, true, null, "roofw"); k.NeonLoop("neon_amber", can, 6.4, .07, .05); k.NeonLoop("neon_pink", can, 6.0, .07, .05); k.NeonLoop("neon_amber", can, 5.7, .07, .05); foreach (double cx in new[] { -10.5, -4, 4, 10.5 }) k.Cyl("marblew", cx, cx is -4 or 4 ? -10.8 : -8, 0, 5.6, .5, .42, 18, false, true); for (int i = 0; i < 5; i++) for (int j = 0; j < 2; j++) { double lx = -8 + i * 4, ly = -9 + j * 5; k.Cap(k.D, "neon_warm", Kit.Circ(lx, ly, .45, 12), 5.58, false); if (i % 2 == 0) k.Lamp(lx, ly, 5.3, 9, 6); }
        k.Sign(8, 0, -13.05, 6.7, 15); k.Strip("neon_cyan", new[] { (-7.7, -13.2, 10.6), (7.7, -13.2, 10.6) }, .07);
        // the hotel: a curved slab with gold fins
        var sl = new List<(double x, double y)>(); for (int i = 0; i <= 14; i++) { double t = i / 14.0, a = Lerp(-.62, .62, t); sl.Add((Math.Sin(a) * 52, 58 - Math.Cos(a) * 46)); } for (int i = 14; i >= 0; i--) { double t = i / 14.0, a = Lerp(-.62, .62, t); sl.Add((Math.Sin(a) * 35, 58 - Math.Cos(a) * 31)); }
        double z0 = g + 5, fh = 3.6; int fl = 17; k.Curtain(sl, z0, fl, fh, "home", "plaster_cream", 1, 0, "brass", .3, .35, 3.4); double top = z0 + fl * fh; for (int i = 0; i <= 14; i += 2) { var p = sl[i]; double a = Lerp(-.62, .62, i / 14.0); k.Box("brass", p.x - .22, p.y - 1.0, z0, p.x + .22, p.y + .2, top + 2.5, "SNEWT"); } k.Cap(k.M, "roofg", sl, top + .02, true); k.Ring("plaster_cream", sl, .4, top, top + 1.4); k.NeonLoop("neon_amber", sl, top + 1.5, .12, .1); k.NeonLoop("neon_pink", sl, top + .3, .1, .4); k.CPrism(sl, z0, top + 1.4, M_CONCRETE);
        k.Prism("plaster_cream", Kit.Circ(0, 20.5, 5.5, 20), top, top + 5, true, false, true, null, "roofg"); k.Sign(8, 0, 11.4, top + 1.8, 17); k.Dome("brass", 0, 20.5, top + 5, 5.2, 4.2, 28, 8); k.Mast(0, 20.5, top + 9.1, 9);
        // pool deck on the podium
        Pool(k, -22, 9, 13, 7, g + 5.06, false, raise: 1.5); k.Steps("limestone", -24, -20, 5.05, g + 6.56, g + 5.06, .3, .25); foreach (double px in new[] { -30.0, -27, -17, -14 }) { k.Prop("prop_patio_lounger1", px, 4.4, g + 5.08, 180); } for (double px = 12; px < 34; px += 5.4) k.Prop("prop_table_para_comb_02", px, 7, g + 5.08); foreach (double px in new[] { -33.0, 33 }) k.Prop("prop_pot_plant_01a", px, 9, g + 5.08);
        k.CPrism(hall, 0, g + 5, M_CONCRETE); Built_(k, -X, -13, X, d); k.Done();
    }

    // ---------------------------------------------------------------- cinema, club, market, car park
    // the sides and back of a hall (-X..X, 0..d, height h): plinth, pilasters, string course, framed panels between them, services by the back door
    static void DressSides(Kit k, double X, double d, double h, string pil, string plinth, string panel, string line = null)
    {
        void B1(string m, char s, double a0, double a1, double o0, double o1, double z0, double z1, Model md = null) { if (s == 'E') k.Box(m, X + o0, a0, z0, X + o1, a1, z1, "SNEWTB", false, md); else if (s == 'W') k.Box(m, -X - o1, a0, z0, -X - o0, a1, z1, "SNEWTB", false, md); else k.Box(m, a0, d + o0, z0, a1, d + o1, z1, "SNEWTB", false, md); }
        foreach (char s in "EWN")
        {
            double A0 = s == 'N' ? -X : 0, A1 = s == 'N' ? X : d; int n = (int)Math.Round((A1 - A0) / 4.6); double st = (A1 - A0) / n; B1(plinth, s, A0, A1, 0, .12, 0, .7); B1(pil, s, A0, A1, 0, .22, h - 1.1, h - .55);
            for (int i = 0; i <= n; i++) { double a = Math.Clamp(A0 + i * st, A0 + .3, A1 - .3); if (s == 'N' && Math.Abs(a - X + 5) < 1.5) { B1("metald", s, X - 6.4, X - 3.6, .02, 1.1, 2.75, 2.9); k.Lamp(X - 5, d + .9, 2.6, 6, 4); continue; } B1(pil, s, a - .3, a + .3, 0, .28, .7, h - 1.1); }
            for (int i = 0; i < n; i++)
            {
                double c = A0 + (i + .5) * st, q = st / 2 - .75; if (s == 'N' && Math.Abs(c - X + 5) < q + 1.2) continue;   // (the back door's bays)
                B1(panel, s, c - q, c + q, .01, .07, 1.3, h - 1.7); foreach (var (z0, z1) in new[] { (1.22, 1.34), (h - 1.76, h - 1.64) }) B1(pil, s, c - q - .06, c + q + .06, .01, .13, z0, z1, k.D); if (line != null && i % 2 == 0) B1(line, s, c - .05, c + .05, .07, .12, 1.8, h - 2.2);
            }
        }
    }
    static void Cinema(double x, double y, double yaw)
    {
        var k = B("cinema", x, y, yaw); double w = 34, d = 30, X = w / 2, h = 13; k.Wall("plaster_rose", -X, 0, X, 0, 0, h, new[] { new Kit.Win { U0 = 5, U1 = 12, Z0 = .1, Z1 = 3.8, Kind = "shop", Frame = "brass", NX = 4, Deep = 1.2 }, new Kit.Win { U0 = 13, U1 = 21, Z0 = .05, Z1 = 3.8, Kind = "shop", Frame = "brass", NX = 6, Deep = 1.6 }, new Kit.Win { U0 = 22, U1 = 29, Z0 = .1, Z1 = 3.8, Kind = "shop", Frame = "brass", NX = 4, Deep = 1.2 } }); foreach (double u in new[] { -13.0, -10.5, -8, 8, 10.5, 13 }) k.Box("plaster_cream", u - .5, -.5, 4.4, u + .5, 0, h + 1.5 - Math.Abs(u) * .1, "SEWTB"); k.Wall("plaster_rose", X, 0, X, d, 0, h); k.Wall("plaster_rose", X, d, -X, d, 0, h, new[] { new Kit.Win { U0 = 4, U1 = 6, Z0 = .05, Z1 = 2.6, Kind = "door" } }); k.Wall("plaster_rose", -X, d, -X, 0, 0, h);
        var mq = Kit.RRec(-10, -4.2, 10, 0, 2, 2, .02, .02, 6); k.Prism("plaster_white", mq, 4.1, 6, true, true, true, null, "metald"); foreach (double z in new[] { 4.2, 4.5, 5.6, 5.9 }) k.NeonLoop(z < 5 ? "neon_amber" : "neon_red", mq, z, .05, .05); k.Sign(12, 0, -4.2, 6.1, 9); for (int i = -4; i < 5; i++) k.Cap(k.D, "neon_warm", Kit.Circ(i * 2, -2.2, .28, 10), 4.08, false); foreach (double u in new[] { -6.0, 0, 6 }) k.Lamp(u, -2.4, 3.8, 8, 6);
        k.Box("plaster_cream", -2, -1.2, 6, 2, 1, h + 9, "SNEWT"); foreach (int s in new[] { -1, 1 }) { k.Strip("neon_red", new[] { (s * 2.05, -1.25, 9.5), (s * 2.05, -1.25, h + 9) }, .06); k.Strip("neon_amber", new[] { (s * 1.4, -1.25, 9.5), (s * 1.4, -1.25, h + 8) }, .05); } k.Blade(12, 0, -1.2, 9.6, h - 2, 1.6); k.FlatRoof(Kit.Rec(-X, 0, X, d), h, 1.1, "plaster_rose", "plaster_cream", "roofg", 4); DressSides(k, X, d, h, "plaster_cream", "terrazzo", "plaster_terra");
        k.CPrism(Kit.Rec(-X, 0, X, d), 0, h, M_PLASTER); Built_(k, -X, -4.5, X, d); k.Done();
    }
    static void Club(double x, double y, double yaw)
    {
        var k = B("club", x, y, yaw); double w = 40, d = 32, X = w / 2, h = 9.5; k.Wall("microd", -X, 0, X, 0, 0, h, new[] { new Kit.Win { U0 = 16.5, U1 = 23.5, Z0 = .05, Z1 = 4.2, Kind = "glass_dark", Frame = "brass", NX = 4, Deep = 2.4 } }); k.Wall("microd", X, 0, X, d, 0, h); k.Wall("microd", X, d, -X, d, 0, h, new[] { new Kit.Win { U0 = 4, U1 = 6, Z0 = .05, Z1 = 2.6, Kind = "door" } }); k.Wall("microd", -X, d, -X, 0, 0, h);
        for (int i = 0; i < 26; i++) { double u = -X + .8 + i * (w - 1.6) / 25; if (Math.Abs(u) < 4.2) continue; double t = 3 + 4.5 * (.5 + .5 * Math.Sin(i * .7)); k.Box("black", u - .22, -.45, .3, u + .22, 0, h + .4, "SEWTB"); k.Box(i % 3 == 0 ? "neon_cyan" : i % 3 == 1 ? "neon_violet" : "neon_pink", u - .07, -.5, .8, u + .07, -.45, t, "SEWT"); }
        k.Box("black", -5, -3.6, 4.4, 5, 0, 5.1, "SEWTB", true); foreach (double z in new[] { 4.45, 5.05 }) k.Strip("neon_violet", new[] { (-5.0, 0.0, z), (-5, -3.65, z), (5, -3.65, z), (5, 0, z) }, .05); k.Sign(7, 0, -3.6, 5.3, 9.6); k.Lamp(0, -2, 4.1, 10, 8, "violet"); k.Lamp(-10, -2.5, 4, 11, 6, "cyan"); k.Lamp(10, -2.5, 4, 11, 6, "pink"); k.FlatRoof(Kit.Rec(-X, 0, X, d), h, 1, "microd", "black", "roofg", 5); k.NeonLoop("neon_pink", Kit.Rec(-X, 0, X, d), h + .85, .06, .1);
        DressSides(k, X, d, h, "black", "concrete", "ribd", "neon_violet"); k.CPrism(Kit.Rec(-X, 0, X, d), 0, h, M_CONCRETE); Built_(k, -X, -3.6, X, d); foreach (double u in new[] { -7.0, -5.6, 5.6, 7 }) k.Prop("prop_bollard_02a", u, -4.4, 0); k.Done();
    }
    static void Market(double x, double y, double yaw)
    {   // an open hall: steel arches under a glazed lantern, tiled stalls
        var k = B("market", x, y, yaw); double w = 56, d = 30, X = w / 2, h = 6.5; int n = 8;
        for (int i = 0; i <= n; i++) { double u = -X + w * i / n; foreach (double v in new[] { 0.3, d - .3 }) { k.Box("metalg", u - .16, v - .16, 0, u + .16, v + .16, h, "SNEW", true); k.Box("concrete", u - .4, v - .4, 0, u + .4, v + .4, .7, "SNEWT"); } var pts = new List<(double x, double y, double z)>(); for (int q = 0; q <= 12; q++) { double t = q / 12.0; pts.Add((u, .3 + (d - .6) * t, h - .22 + 4.75 * Math.Sin(t * Math.PI))); } k.Tube("metalg", pts, .12, 6, k.M); }
        void Shell(double a, double b, double lift, string m, double x0, double x1) { for (int q = 0; q < 8; q++) { double t0 = Lerp(a, b, q / 8.0), t1 = Lerp(a, b, (q + 1) / 8.0); (double, double) P(double t) => (.3 + (d - .6) * t, h + 4.75 * Math.Sin(t * Math.PI) + lift); var (y0, z0) = P(t0); var (y1, z1) = P(t1); k.Quad4(m, (x0, y0, z0), (x1, y0, z0), (x1, y1, z1), (x0, y1, z1), true, k.M, true); } }
        Shell(-.04, .36, 0, "roofseamg", -X - 1, X + 1); Shell(.64, 1.04, 0, "roofseamg", -X - 1, X + 1); Shell(.33, .67, 1.3, "roofseamg", -X - 1, X + 1); foreach (double t in new[] { .36, .64 }) { double vy = .3 + (d - .6) * t, vz = h + 4.75 * Math.Sin(t * Math.PI); k.Box("glass_clear", -X, vy - .03, vz - .1, X, vy + .03, vz + 1.25, "SN"); }
        k.Box("terrazzo", -X, 0, -.1, X, d, .06, "SNEWT", true); int s = 0; for (double u = -X + 5; u < X - 4; u += 7) foreach (double v in new[] { 5.0, 14, 23 }) { string[] tl = { "zellige", "subway", "marbleg" }; k.Box(tl[s % 3], u - 2.4, v - 1, .06, u + 2.4, v + 1, 1, "SNEW", true); k.Box("oak", u - 2.5, v - 1.1, 1, u + 2.5, v + 1.1, 1.08, "SNEWTB"); foreach (double e in new[] { -2.3, 2.3 }) k.Box("slatd", u + e - .05, v - .05, 1.08, u + e + .05, v + .05, 2.9, "SNEW"); k.Quad4(new[] { "awnr", "awnb", "awng", "awny" }[s % 4], (u - 2.6, v - 1.6, 2.6), (u + 2.6, v - 1.6, 2.6), (u + 2.6, v, 3.05), (u - 2.6, v, 3.05), false, k.D, true); k.Quad4(new[] { "awnr", "awnb", "awng", "awny" }[s % 4], (u + 2.6, v + 1.6, 2.6), (u - 2.6, v + 1.6, 2.6), (u - 2.6, v, 3.05), (u + 2.6, v, 3.05), false, k.D, true); for (int q = -2; q <= 2; q++) k.Prop(q == 0 && s % 3 == 0 ? "prop_bar_fruit" : Math.Abs(q) == 2 && (s + q) % 4 == 0 ? "prop_crate_06a" : "prop_fruit_basket", u + q * .9, v - (q & 1) * .25, 1.08, q * 17, 60);   /* goods along the counter (a whole fruit stand with its own roof stood on every fourth one) */ if (s % 2 == 0) k.Lamp(u, v, 4, 9, 5); s++; }
        k.Sign(9, 0, -.2, h - .4, 9); foreach (double u in new[] { -X - 1.02, X + 1.02 }) { var pts = new List<(double x, double y, double z)>(); for (int q = 0; q <= 16; q++) { double t = Lerp(-.04, 1.04, q / 16.0); pts.Add((u, .3 + (d - .6) * t, h + 4.75 * Math.Sin(t * Math.PI))); } k.Strip("neon_green", pts, .06); } Built_(k, -X, 0, X, d); k.Done();
    }
    static void CarPark(double x, double y, double yaw)
    {
        var k = B("carpark", x, y, yaw); double w = 38, d = 32, X = w / 2, fh = 3.3; int fl = 5; for (int f = 0; f < fl; f++) { double z = f * fh; if (f > 0) { k.Prism("concrete", Kit.Rec(-X, 0, X, d), z - .3, z, true, true, true); } else k.Cap(k.M, "concrete", Kit.Rec(-X, 0, X, d), .04, true); foreach (double u in new[] { -X + .4, -6.0, 6, X - .4 }) foreach (double v in new[] { .4, d / 3, d * 2 / 3, d - .4 }) k.Box("concraw", u - .3, v - .3, z, u + .3, v + .3, z + fh - .3, "SNEW", true); foreach (double u in new[] { -9.0, 0, 9 }) { k.Box("neon_cool", u - 1, d / 2 - .07, z + fh - .38, u + 1, d / 2 + .07, z + fh - .32, "SNEWB", false, k.D); } if (f % 2 == 0) k.Lamp(0, d / 2, z + fh - .6, 14, 4, "cool"); if (f > 0) k.Rail(Closed2(Kit.Rec(-X + .1, .1, X - .1, d - .1)), z, 1, "solid", "concrete", k.M); }
        double top = fl * fh; k.Prism("concrete", Kit.Rec(-X, 0, X, d), top - .3, top, true, true, true, null, "asphalt"); k.Rail(Closed2(Kit.Rec(-X + .1, .1, X - .1, d - .1)), top, 1.1, "solid", "concrete", k.M);
        for (int i = 0; i < 62; i++) { double u = -X + .3 + i * (w - .6) / 61; double wob = .35 * Math.Sin(i * .45); if (i is > 24 and < 37) k.Box("metalw", u - .05, -.5 + wob * .4, fh, u + .05, -.3 + wob * .4, top + 1, "SNEW"); else k.Box("metalw", u - .05, -.5 + wob * .4, .4, u + .05, -.3 + wob * .4, top + 1, "SNEW"); }
        k.Box("concrete", X - 5, d - 6, top, X - .3, d - .3, top + 3, "SNEWT", true); k.Sign(28, 0, -.6, fh + .4, 5); k.Strip("neon_green", new[] { (-X, -.62, top + 1.05), (X, -.62, top + 1.05) }, .05); Built_(k, -X, -.6, X, d); k.Done();
    }

    // ---------------------------------------------------------------- the park
    static void Park(double x0, double y0, double x1, double y1)
    {
        double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, z = CITYZ; var lot = RectG(x0, y0, x1, y1, 3); var pond = PolyG(Enumerable.Range(0, 32).Select(i => { double a = i * Math.PI / 16, r = 12 + 2.6 * Math.Sin(a * 2 + .6) + 1.5 * Math.Sin(a * 3); return (cx - 14 + 1.25 * r * Math.Cos(a), cy + 10 + .85 * r * Math.Sin(a)); })); var court = RectG(cx + 8, y0 + 5, cx + 38, y0 + 21);
        var paths = LineG(new[] { (x0 - .5, y0 + 8.0), (cx - 20, cy - 14), (cx, cy - 6), (cx + 14, cy + 10), (x1 + .5, y1 - 8) }, 3.4).Union(LineG(new[] { (x0 - .5, y1 - 8.0), (cx - 34, cy + 16), (cx - 30, cy - 4), (cx - 14, cy - 10), (cx, cy - 6), (cx + 22, cy - 2), (x1 + .5, cy - 4) }, 3)).Union(DiscG(cx + 24, cy + 14, 8)).Buffer(.01).Intersection(lot); paths = Fillet(paths, 3).Difference(court.Buffer(1)).Difference(pond.Buffer(1.3));
        Pave(court, "court", .17, false, Flat_(z + .17)); Pave(paths, "cobble", .16, false, Flat_(z + .16)); Pave(pond.Buffer(1.2).Difference(pond), "limestone", .2, false, Flat_(z + .2)); Pave(lot.Difference(paths).Difference(court).Difference(pond.Buffer(1.2)), "lawn", .2, false, Flat_(z + .19));
        var k = new Kit("park", cx, cy, z, 0, 700); var pp = pond.Coordinates.Take(pond.Coordinates.Length - 1).Select(c => (c.X - cx, c.Y - cy)).Reverse().ToList(); if (Area2(pp) < 0) pp.Reverse(); var rp = pp.ToList(); rp.Reverse(); k.Cap(k.M, "cobble", pp, -.5, true); k.Cap(k.M, "water", pp, .02, true); k.CPrism(pp, -.9, -.5, M_CONCRETE); Swim.Add((k, pp, .02, .52)); var ec = pond.EnvelopeInternal; Dig(ec.Centre.X, ec.Centre.Y, ec.Width, ec.Height, 0, z - 1);
        // pavilion on the round terrace, ball court fence, benches
        double px = 24, py = 14; for (int i = 0; i < 8; i++) { double a = i * Math.PI / 4; k.Cyl("plaster_white", px + 5 * Math.Cos(a), py + 5 * Math.Sin(a), .16, 3.4, .2, .16, 12, false, true); } k.Prism("plaster_white", Kit.Circ(px, py, 5.6, 24), 3.4, 3.8, true, true, true); k.Dome("tile", px, py, 3.8, 5.5, 2.6, 24, 6); k.NeonLoop("neon_cyan", Kit.Circ(px, py, 5.6, 24), 3.6, .05); k.Lamp(px, py, 3.1, 10, 6);
        double kx0 = 8, kx1 = 38, ky0 = y0 + 5 - cy, ky1 = y0 + 21 - cy; foreach (double u in new[] { kx0 + 2, kx1 - 2 }) k.Prop("prop_basketball_net", u, (ky0 + ky1) / 2, .17, u < 20 ? 90 : -90); foreach (var (a, b) in new[] { ((kx0, ky0), (kx1, ky0)), ((kx1, ky1), (kx0 + 6, ky1)) }) { double n = 10; for (int i = 0; i <= n; i++) k.Tube("metalg", new[] { (Lerp(a.Item1, b.Item1, i / n), a.Item2, .15), (Lerp(a.Item1, b.Item1, i / n), a.Item2, 3.2) }, .04); k.Tube("metalg", new[] { (a.Item1, a.Item2, 3.2), (b.Item1, b.Item2, 3.2) }, .04); }
        for (int i = 0; i < 9; i++) { double a = i * .7; var (bx, by) = i switch { 0 => (-24.0, -11.0), 1 => (-8, -5), 2 => (6, -1.5), 3 => (12, 5), 4 => (-31.5, 6), 5 => (31, 8), 6 => (17, 8), 7 => (-14, -8), _ => (30, -5) }; 
            // to the edge of the nearest path, looking onto it (they stood in its middle, turned any way)
            var bp = Pt(cx + bx, cy + by); var line = paths.Boundary; var li = new NetTopologySuite.LinearReferencing.LengthIndexedLine(line.NumGeometries > 1 ? Enumerable.Range(0, line.NumGeometries).Select(j => line.GetGeometryN(j)).OrderBy(g => g.Distance(bp)).First() : line); double at = li.Project(bp.Coordinate);
            for (int tr0 = 0; tr0 < 24; tr0++) { double sh = at + (tr0 % 2 == 0 ? 1 : -1) * (tr0 + 1) / 2 * 1.5; if (sh < li.StartIndex + 1 || sh > li.EndIndex - 1) continue; var e0 = li.ExtractPoint(sh - .8); var e1 = li.ExtractPoint(sh + .8); double el = e0.Distance(e1); if (el < 1.5) continue; double nx = -(e1.Y - e0.Y) / el, ny = (e1.X - e0.X) / el, mx = (e0.X + e1.X) / 2, my = (e0.Y + e1.Y) / 2; if (paths.Contains(Pt(mx + nx * .6, my + ny * .6))) { nx = -nx; ny = -ny; }
                var o2 = RectG(-1.35, -.4, 1.35, .4); var at2 = NetTopologySuite.Geometries.Utilities.AffineTransformation.RotationInstance(Math.Atan2(ny, nx) - Math.PI / 2).Translate(mx + nx * .5, my + ny * .5); if (at2.Transform(o2).Intersects(paths.Union(court).Union(pond.Buffer(1.4))) && tr0 < 23 && at2.Transform(o2).Intersection(paths.Union(court).Union(pond.Buffer(1.4))).Area > .12 || !lot.Contains(Pt(mx + nx * 1.5, my + ny * 1.5)) || ParkSeats.Any(q => RDist(q, (mx, my)) < 5)) continue;
                ParkSeats.Add((mx, my)); k.Prop("prop_bench_09", mx + nx * .5 - cx, my + ny * .5 - cy, .18, Math.Atan2(ny, nx) * 57.2958 - 90); break; } } k.Done(false);
        var rnd = new Random(5); string[] tr = { "prop_tree_jacada_01", "h4_prop_tree_frangipani_lrg_01", "prop_palm_fan_04_b", "h4_prop_tree_umbrella_med_01", "prop_palm_sm_01d", "prop_tree_lficus_03", "h4_prop_tree_palm_trvlr_03" }; var ob = PreparedGeometryFactory_(paths.Union(court).Union(pond).Buffer(2.4)); for (int i = 0, n = 0; i < 400 && n < 34; i++) { double tx = Lerp(x0 + 3, x1 - 3, rnd.NextDouble()), ty = Lerp(y0 + 3, y1 - 3, rnd.NextDouble()); if (ob.Contains(Pt(tx, ty))) continue; if (Trees.Any(q => Math.Abs(q.x - tx) + Math.Abs(q.y - ty) < 7)) continue; Plant(tr[n++ % tr.Length], tx, ty, z + .15, rnd.Next(360)); for (int b = 0; b < 3; b++) { double bx = tx + rnd.NextDouble() * 5 - 2.5, by = ty + rnd.NextDouble() * 5 - 2.5; if (!ob.Contains(Pt(bx, by))) Plant(new[] { "h4_prop_bush_bgnvla_med_01", "h4_prop_bush_olndr_white_lrg", "h4_prop_bush_olndr_white_sml", "h4_prop_bush_fern_low_01", "prop_agave_01" }[rnd.Next(5)], bx, by, z + .15, rnd.Next(360), 90); } }
    }
    static readonly List<(double, double)> ParkSeats = new();
    static List<(double, double)> Ccw(List<(double, double)> p) { if (Area2(p) < 0) p.Reverse(); return p; }
    static double Area2(List<(double, double)> p) { double a = 0; for (int i = 0; i < p.Count; i++) { var q = p[(i + 1) % p.Count]; a += p[i].Item1 * q.Item2 - q.Item1 * p[i].Item2; } return a; }
    static readonly List<(double x, double y)> Trees = new();
    static void Plant(string a, double x, double y, double z, double yaw, float lod = 250) { if (lod > 100) Trees.Add((x, y)); Ents.Add((a, WX + x, WY + y, z, yaw, lod)); }
    static NetTopologySuite.Geometries.Point Pt(double x, double y) => GF.CreatePoint(new NetTopologySuite.Geometries.Coordinate(x, y));
    static NetTopologySuite.Geometries.Prepared.IPreparedGeometry PreparedGeometryFactory_(NetTopologySuite.Geometries.Geometry g) => NetTopologySuite.Geometries.Prepared.PreparedGeometryFactory.Prepare(g);

    // ---------------------------------------------------------------- street furniture of our own, shared by the whole island
    static void StreetModels()
    {
        var k = new Kit("lamp", 0, 0, 0, 0, 220); k.Cyl("metald", 0, 0, 0, .5, .2, .16, 10); k.Cyl("metald", 0, 0, .5, 7.2, .09, .06, 8, false); var a = new List<(double x, double y, double z)>(); for (int i = 0; i <= 8; i++) { double t = i / 8.0 * Math.PI / 2; a.Add((0, -1.7 * (1 - Math.Cos(t)), 7.2 + .8 * Math.Sin(t))); } k.Tube("metald", a, .055, 6, k.M); k.Box("metald", -.16, -2.6, 7.93, .16, -1.5, 8.08, "SNEWTB"); k.Box("neon_warm", -.12, -2.5, 7.90, .12, -1.6, 7.93, "SNEWB"); k.Strip("neon_cyan", new[] { (.0, -.075, 2.5), (0, -.07, 5.5) }, .035);
        k.M.Lights.Add(new Light { X = 0, Y = -2, Z = 7.8, DZ = -1, R = 255, G = 176, B = 98, Intensity = 30, Falloff = 20, Exp = 64, Inner = 10, Outer = 72, Hours = NIGHT_HOURS }); Bake(new[] { k.M }, 0); Models.Add(k.M);
        var c = CollAt(0, 0); var e = new Kit("planter", 0, 0, 0, 0, 160).Embed(); e.CPrism(Kit.RRec(-1.6, -.7, 1.6, .7, .3, .3, .3, .3, 2), 0, .62, M_CONCRETE); e.Ring("concrete", Kit.RRec(-1.6, -.7, 1.6, .7, .3, .3, .3, .3, 4), .14, 0, .62); e.Cap(e.M, "soil", Kit.RRec(-1.5, -.6, 1.5, .6, .2, .2, .2, .2, 4), .52, true); Bake(new[] { e.M }, 0); Models.Add(e.M); NightModels();
    }
    static void StreetLamp(double x, double y, double z, double yaw) { Ents.Add(("islaneon_lamp", WX + x, WY + y, z, yaw, 220)); var c = CollAt(x, y); int b = c.Vs.Count; foreach (var (a, d) in new[] { (-.15, -.15), (.15, -.15), (.15, .15), (-.15, .15) }) { c.Vs.Add((WX + x + a, WY + y + d, z)); c.Vs.Add((WX + x + a, WY + y + d, z + 4)); } for (int i = 0; i < 4; i++) { int j = (i + 1) % 4; c.Tris.Add((b + 2 * i, b + 2 * j, b + 2 * j + 1, M_CONCRETE)); c.Tris.Add((b + 2 * i, b + 2 * j + 1, b + 2 * i + 1, M_CONCRETE)); } }
    static readonly List<(double x, double y, double z, double yaw, string model)> Parked = new();     // car generators (world coordinates)
    static void Park_(double x, double y, double yaw, string model = "") => Parked.Add((WX + x, WY + y, RZ(x, y) + .6, yaw, model != "" ? model : ParkedCar(x, y)));

    static void BuildTown()
    {
        StreetModels(); var rnd = new Random(11);
        // every block: its own paving inside the sidewalks
        string[,] pv = { { "pave", "pavel", "pave", "paved" }, { "pavel", "cobble", null, "paved" }, { "pavel", "pavew", "paved", "pave" } };
        for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) if (pv[j, i] != null) { var b = Block(i, j); Pave(RectG(b.x0 - .4, b.y0 - .4, b.x1 + .4, b.y1 + .4, 3), pv[j, i], .16, false, Flat_(CITYZ + .155)); }
        // Ocean Drive
        var o = Block(0, 0).x0 + 4; double[] hy = { -290.5, -249.5, -190.5, -149.5, -92, -53 }; string[] hw = { "plaster_mint", "plaster_white", "plaster_coral", "plaster_lemon", "plaster_sky", "plaster_rose" }, ha = { "plaster_white", "plaster_coral", "plaster_cream", "plaster_teal", "plaster_white", "plaster_lilac" }, hn = { "pink", "cyan", "amber", "pink", "cyan", "violet" }; int[] hs = { 0, 11, 4, 3, 2, 1 }, hf = { 5, 4, 6, 4, 5, 6 }; double[] hl = { 33, 36, 33, 36, 32, 32 };
        for (int i = 0; i < 6; i++) Deco($"deco{i}", o, hy[i], WestF, hl[i] - 1, 30, hf[i], hw[i], ha[i], hn[i], hs[i], i % 3, "awnr");
        // behind them, flats on First Avenue
        double e0 = Block(0, 0).x1; Flats("flat0", e0 - 1.5, -270, EastF, 66, 22, 7, "plaster_cream", "brick", "bars", "black", new[] { 15, 17, 23, 19 }, "awng", 0); Flats("flat1", e0 - 1.5, -170, EastF, 66, 22, 9, "plaster_white", "plaster_terra", "glass", "steel", new[] { 22, 16, 10, 27 }, null, 1); Flats("flat2", e0 - 1.5, -72.5, EastF, 60, 22, 8, "plaster_sand", "limestone", "glass", "steel", new[] { 29, 13, 31 }, "awnb", 2);
        // casino, market, flats round a court
        Palace(-375, -49.5, NorthF); Market(-375, -185, SouthF); ShopRow("shopa", -375, -131.5, NorthF, new[] { (8.0, 2, "plaster_coral", "plaster_teal", "awnr", 19, true), (7.5, 1, "plaster_white", "plaster_sky", "awnb", 16, false), (9.5, 2, "plaster_lemon", "plaster_navy", "awng", 17, true), (8, 2, "brickw", "black", "awny", 23, false), (10, 1, "plaster_mint", "plaster_white", "awnr", 27, true), (8, 2, "plaster_lilac", "plaster_white", "awnb", 29, true) }, 13);
        { var b = Block(1, 0); Flats("flat3", -375, b.y0 + 2, SouthF, 80, 18, 6, "brickw", "brick", "bars", "black", new[] { 21, 15, 13, 22, 9 }, "awnr", 1); Flats("flat4", -375, b.y1 - 2, NorthF, 80, 18, 5, "plaster_terra", "plaster_cream", "glass", "steel", new int[0], null, 2); }
        // the tower square, the park, shops and the car park
        Tower("tower0", -286, -50, NorthF, 34, 34, 36, "office", "metald", "metalw", 7, "cyan", 2); Tower("tower1", -241, -52, NorthF, 28, 26, 17, "office", "brass", null, 3, "amber", 0, 3.7); { var b = Block(2, 1); Park(b.x0, b.y0, b.x1, b.y1); }
        ShopRow("shopb", -265, Block(2, 0).y1 - 1.5, NorthF, new[] { (9.0, 2, "plaster_sky", "plaster_white", "awnb", 21, true), (8, 1, "plaster_terra", "plaster_cream", "awny", 24, false), (9, 2, "plaster_white", "plaster_coral", "awnr", 26, true), (7.5, 2, "brick", "black", "awng", 20, false), (10, 1, "plaster_lemon", "plaster_white", "awnb", 13, true), (9, 2, "plaster_rose", "plaster_white", "awnr", 10, true), (9, 2, "plaster_teal", "plaster_cream", "awny", 31, false), (9, 1, "plaster_cream", "plaster_terra", "awng", 25, true) }, 14); CarPark(-288, Block(2, 0).y0 + 4, SouthF); Tower("tower2", -241, Block(2, 0).y0 + 3, SouthF, 30, 30, 14, "home", "plaster_white", null, 5, "pink", 1, 3.4);
        // offices, cinema, club, lofts by the harbour
        Tower("tower3", -176, -52, NorthF, 32, 28, 24, "office", "metalg", "metald", .3, "violet", 1); Cinema(-131, -50, NorthF); Club(-176, Block(3, 1).y1 - 3, NorthF); Flats("flat5", -131, Block(3, 1).y1 - 2, NorthF, 38, 20, 8, "plaster_lilac", "plaster_white", "glass", "steel", new[] { 30, 18 }, null, 1); Flats("flat6", -155, Block(3, 1).y0 + 2, SouthF, 80, 18, 6, "brick", "concrete", "bars", "black", new[] { 27, 25, 14, 28, 16 }, null, 0);
        Tower("tower4", -127, Block(3, 0).y0 + 4, SouthF, 30, 30, 27, "home", "plaster_white", null, 9, "green", 2, 3.3); Flats("flat7", -178, Block(3, 0).y0 + 2, SouthF, 38, 24, 7, "brickd", "brickw", "cable", "black", new[] { 18, 9 }, "awny", 0); ShopRow("shopc", -155, Block(3, 0).y1 - 1.5, NorthF, new[] { (10.0, 2, "brick", "plaster_white", "awnr", 14, false), (9, 2, "plaster_navy", "plaster_white", "awny", 7, true), (9, 1, "plaster_white", "plaster_terra", "awnb", 17, true), (10, 2, "plaster_coral", "plaster_white", "awng", 1, true), (9, 2, "brickw", "black", "awnr", 5, false), (10, 1, "plaster_sand", "plaster_teal", "awnb", 6, true) }, 15);

        // the streets: lamps, palms, bins, benches, hydrants and parked cars along the kerbs
        void Kerb(double x0, double y0, double x1, double y1, double nx, double ny, bool palms, double park)
        {   // along a kerb line; n points from the road onto the sidewalk
            double L = Math.Sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)), tx = (x1 - x0) / L, ty = (y1 - y0) / L, yaw = Math.Atan2(ny, nx) * 180 / Math.PI - 90; int k = 0;   // the lamp's arm points at the road
            for (double s = 13; s < L - 12; s += 9.5, k++) { double x = x0 + tx * s + nx * .75, y = y0 + ty * s + ny * .75; if (k % 3 == 0) StreetLamp(x, y, CITYZ + .15, yaw); else if (palms) { Uplight(x + nx * .4, y + ny * .4, CITYZ + .15, k % 3 == 1 ? "warm" : (int)(s / 57) % 2 == 0 ? "pink" : "cyan", yaw); Plant(new[] { "prop_palm_sm_01d", "prop_palm_sm_01f", "prop_palm_fan_04_b", "prop_palm_sm_01e" }[rnd.Next(4)], x + nx * .4, y + ny * .4, CITYZ + .1, rnd.Next(360), 400); } else if (k % 3 == 1) { Ents.Add(("islaneon_planter", WX + x + nx * .3, WY + y + ny * .3, CITYZ + .15, yaw, 160)); foreach (double q in new[] { -.9, 0, .9 }) Plant(new[] { "h4_prop_bush_bgnvla_sml_01", "h4_prop_bush_olndr_white_sml", "h4_prop_bush_bgnvla_med_01" }[rnd.Next(3)], x + nx * .3 + tx * q, y + ny * .3 + ty * q, CITYZ + .55, rnd.Next(360), 90); } else Ents.Add((new[] { "prop_bin_07b", "prop_bench_09", "prop_fire_hydrant_1", "prop_postbox_01a", "prop_bin_08a", "prop_phonebox_04" }[rnd.Next(6)], WX + x, WY + y, CITYZ + .15, yaw + 180, 90)); }
            if (park > 0) for (double s = 17; s < L - 15; s += 6.6) if (rnd.NextDouble() < park) Park_(x0 + tx * s - nx * 1.25, y0 + ty * s - ny * 1.25, Math.Atan2(ty, tx) * 180 / Math.PI - 90 + (rnd.Next(2) * 180));
        }
        for (int i = 0; i < 5; i++) for (int j = 0; j < 3; j++) { double x = AveX[i], h = i == 0 ? 5.5 : 6.5, a = StrY[j] + (j == 0 ? 5.5 : 6.5), b = StrY[j + 1] - (j == 2 ? 11 : 6.5); Kerb(x + h, a, x + h, b, 1, 0, i == 0, i == 0 ? 0 : .5); if (i > 0) Kerb(x - h, b, x - h, a, -1, 0, false, .5); else Kerb(x - h, b, x - h, a, -1, 0, true, 0); }
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { double y = StrY[j], h = j == 3 ? 11 : j == 0 ? 5.5 : 6.5, a = AveX[i] + (i == 0 ? 5.5 : 6.5), b = AveX[i + 1] - 6.5; Kerb(b, y + h, a, y + h, 0, 1, j == 3, j is 1 or 2 ? .5 : 0); Kerb(a, y - h, b, y - h, 0, -1, j == 3, j is 1 or 2 ? .5 : 0); }
    }
}
