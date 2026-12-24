// Our own furniture for the interiors: it takes the place of the game's plainest pieces (beds, basins, wardrobes, showers) after
// SettleFurniture has put them against the walls, so every plan and activity point stays valid. One model per look and piece.
static partial class Build
{
    // a box with rounded edges (cushions, mattresses, basins): r = radius, puff = how much the top swells
    static void Soft(Model md, string mat, double x0, double y0, double z0, double x1, double y1, double z1, double r, double puff = 0, int seg = 3, Dictionary<string, string> tex = null)
    {
        var km = tex != null ? KitOf(tex) : Mt(mat); var p = md.Get(km.Tpl, km.Tex); r = Math.Min(r, Math.Min(x1 - x0, Math.Min(y1 - y0, z1 - z0)) / 2 - 1e-4); double[] lo = { x0, y0, z0 }, hi = { x1, y1, z1 };
        double[] Cuts(int a) { var l = new List<double>(); for (int k = 0; k <= seg; k++) l.Add(lo[a] + r * k / seg); int n = Math.Max(1, (int)((hi[a] - lo[a] - 2 * r) / .25)); for (int k = 1; k < n; k++) l.Add(lo[a] + r + (hi[a] - lo[a] - 2 * r) * k / n); for (int k = 0; k <= seg; k++) l.Add(hi[a] - r + r * k / seg); return l.ToArray(); }
        for (int a = 0; a < 3; a++) foreach (int s in new[] { -1, 1 })
            {
                int b = (a + 1) % 3, c = (a + 2) % 3; var B = Cuts(b); var C = Cuts(c); int k0 = p.Verts.Count;
                foreach (var v in C) foreach (var u in B)
                    {
                        var q = new double[3]; q[a] = s > 0 ? hi[a] : lo[a]; q[b] = u; q[c] = v; var n = new double[3]; var g = new double[3]; double l = 0; for (int i = 0; i < 3; i++) { g[i] = Math.Clamp(q[i], lo[i] + r, hi[i] - r); n[i] = q[i] - g[i]; l += n[i] * n[i]; }
                        l = Math.Sqrt(l) + 1e-9; for (int i = 0; i < 3; i++) { n[i] /= l; q[i] = g[i] + n[i] * r; }
                        if (puff > 0) { double fx = 2 * (q[0] - x0) / (x1 - x0) - 1, fy = 2 * (q[1] - y0) / (y1 - y0) - 1; q[2] += (q[2] - z0) / (z1 - z0) * puff * (1 - fx * fx * fx * fx) * (1 - fy * fy * fy * fy); }
                        double uu = a == 2 ? q[0] : a == 0 ? q[1] : q[0], vv = a == 2 ? q[1] : q[2]; var t = a == 0 ? (0.0, 1.0) : (1.0, 0.0); p.Verts.Add(Vx(q[0], q[1], q[2], n[0], n[1], n[2], uu / km.US, -vv / km.VS, t.Item1, t.Item2, 0, CIN));
                    }
                int w = B.Length; for (int j = 0; j < C.Length - 1; j++) for (int i = 0; i < w - 1; i++) { int o = k0 + j * w + i; p.Idx.AddRange(s > 0 ? new[] { o, o + 1, o + w + 1, o, o + w + 1, o + w } : new[] { o, o + w + 1, o + 1, o, o + w, o + w + 1 }); }
            }
    }
    static void Tubes(Model md, Dictionary<string, string> tex, double r, params (double x, double y, double z)[] p)   // round bar along a path
    {
        var km = KitOf(tex); var pt = md.Get(km.Tpl, km.Tex); const int S = 8;
        for (int i = 0; i + 1 < p.Length; i++)
        {
            double dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, dz = p[i + 1].z - p[i].z, l = Math.Sqrt(dx * dx + dy * dy + dz * dz); dx /= l; dy /= l; dz /= l; double ax, ay, az; if (Math.Abs(dz) > .9) (ax, ay, az) = (1, 0, 0); else (ax, ay, az) = (-dy, dx, 0); double al = Math.Sqrt(ax * ax + ay * ay + az * az); ax /= al; ay /= al; az /= al; double bx = dy * az - dz * ay, by = dz * ax - dx * az, bz = dx * ay - dy * ax; int k0 = pt.Verts.Count;
            for (int k = 0; k <= S; k++) { double g = 2 * Math.PI * k / S, c = Math.Cos(g), s = Math.Sin(g), nx = ax * c + bx * s, ny = ay * c + by * s, nz = az * c + bz * s; for (int e = 0; e < 2; e++) { var q = p[i + e]; pt.Verts.Add(Vx(q.x + nx * r, q.y + ny * r, q.z + nz * r, nx, ny, nz, k * .1, e * l, dx, dy, dz, CIN)); } }
            for (int k = 0; k < S; k++) { int o = k0 + 2 * k; pt.Idx.AddRange(new[] { o, o + 2, o + 3, o, o + 3, o + 1 }); }
            foreach (int e in new[] { 0, 1 })   // its two ends
            {
                var q = p[i + e]; double sg = e == 0 ? -1 : 1; int c0 = pt.Verts.Count;
                for (int k = 0; k < S; k++) { double g = 2 * Math.PI * k / S, c = Math.Cos(g), s = Math.Sin(g); pt.Verts.Add(Vx(q.x + (ax * c + bx * s) * r, q.y + (ay * c + by * s) * r, q.z + (az * c + bz * s) * r, dx * sg, dy * sg, dz * sg, c * r, s * r, ax, ay, az, CIN)); }
                for (int k = 1; k + 1 < S; k++) pt.Idx.AddRange(e == 0 ? new[] { c0, c0 + k + 1, c0 + k } : new[] { c0, c0 + k, c0 + k + 1 });
            }
        }
    }
    static readonly Dictionary<string, (double w, double d, double h)> OWN = new()
    {
        ["apa_mp_h_bed_wide_05"] = (2.3, 2.6, .62), ["apa_mp_h_bed_double_08"] = (1.95, 2.5, .62), ["dnxprops_furniture_bathroomsink01_a"] = (1.0, .46, .86), ["dnxprops_furniture_wardrobelarge01_a"] = (1.98, .68, 2.4), ["dnxprops_furniture_wardrobelarge01_b"] = (1.98, .68, 2.4),
        ["dnxprops_furniture_wardrobelarge01_c"] = (1.98, .68, 2.4), ["dnxprops_furniture_wardrobesmall01_a"] = (.96, .6, 2.4), ["dnxprops_furniture_shower03_a"] = (1.6, .9, 2.2), ["dnxprops_furniture_shower01_a"] = (.9, .9, 2.2),
    };
    static List<SuiteStyle> AllLooks;
    static readonly Dictionary<string, SuiteStyle> OwnLook = new();   // interiors whose look is not one of LOOKS (the data center)
    // a bookcase in the joinery of the house, two bays by five shelves, with books, boxes and a few empty places
    static void MakeBookcase(Model md, SuiteStyle st, double w, double d, double h, int seed)
    {
        const double T = .025, Plinth = .08;
        double x = w / 2, y = d / 2;
        var rnd = new Random(977 + seed * 131);
        B(md, st.Dark, -x + .02, -y + .03, 0, x - .02, y, Plinth);
        foreach (double at in new[] { -x, -T / 2, x - T }) B(md, st.Furn, at, -y, Plinth, at + T, y - .012, h);
        B(md, st.Furn, -x, y - .012, Plinth, x, y, h);
        const int Rows = 5;
        double step = (h - Plinth - T) / Rows;
        for (int r = 0; r <= Rows; r++)
            foreach (var (a, b) in new[] { (-x + T, -T / 2), (T / 2, x - T) })
            {
                double z = Plinth + r * step;
                B(md, st.Furn, a, -y + (r is 0 or Rows ? 0 : .012), z, b, y - .012, z + T);
                if (r < Rows) FillShelf(md, st, a + .01, b - .01, -y + .06, y - .03, z + T, step - T, rnd);
            }
    }
    static void FillShelf(Model md, SuiteStyle st, double a, double b, double y0, double y1, double z, double room, Random rnd)
    {
        string[] spines = { "linen", "linend", "lineng", "linenb", "linenr", "plaster_white", "plaster_terra", "black", "bronze", "plaster_grey" };
        double at = a;
        while (at < b - .05)
        {
            double kind = rnd.NextDouble();
            if (kind < .16) { at += .06 + rnd.NextDouble() * .12; continue; }          // an empty place
            if (kind < .26 && b - at > .30)                                              // a storage box
            {
                Soft(md, null, at + .01, y0, z, at + .27, y1, z + Math.Min(.19, room - .05), .012, 0, 2, st.Leather);
                at += .29;
                continue;
            }
            if (kind < .36 && b - at > .26)                                              // three books lying down
            {
                double top = z;
                for (int k = 0; k < 3; k++)
                {
                    double thick = .025 + rnd.NextDouble() * .02, inset = k * .012;
                    B(md, KM(spines[rnd.Next(spines.Length)]), at + inset, y0 + .02 + inset, top, at + .24 - inset, y1 - .02, top + thick);
                    top += thick;
                }
                at += .26;
                continue;
            }
            int run = 4 + rnd.Next(6);
            string set = rnd.NextDouble() < .35 ? spines[rnd.Next(spines.Length)] : null;   // volumes of one collection now and then
            double tall = Math.Min(room - .04, .21 + rnd.NextDouble() * .09);
            for (int k = 0; k < run && at < b - .05; k++)
            {
                double thick = set != null ? .036 : .018 + rnd.NextDouble() * .034, high = set != null ? tall : tall * (.8 + .2 * rnd.NextDouble()), back = rnd.NextDouble() * .02;
                B(md, KM(set ?? spines[rnd.Next(spines.Length)]), at + .001, y0 + back, z, at + thick - .001, y1, z + high);
                at += thick;
            }
        }
    }
    static void OwnFurniture(Mlo m)
    {
        AllLooks ??= SuiteStyles().Concat(CoastStyles()).Concat(RuralStyles()).ToList(); var st = OwnLook.GetValueOrDefault(m.Name) ?? AllLooks.FirstOrDefault(s => m.Name.EndsWith("_" + s.Code)); if (st == null) return;
        int cases = 0;
        foreach (var e in m.Ents.ToList())
        {
            if (e.Arch.StartsWith("dnxprops_furniture_bookshelflarge"))
            {
                int variant = cases++ % 3;   // three fillings, so a row of bookcases does not repeat itself
                string bn = m.Name + "_fx_books" + variant;
                if (!Models.Any(q => q.Name == bn))
                {
                    var bm = new Model { Name = bn, Lod = 60 };
                    MakeBookcase(bm, st, 1.5, .40, 2.1, variant);
                    Bake(new[] { bm }, rays: 20, far: .6, floor: .5);
                    Models.Add(bm);
                }
                e.Arch = bn; e.Lod = 60; e.Flags = 1835040;
                bool turned = Math.Abs(Math.Sin(e.Yaw * Math.PI / 180)) > .7;
                double bx = turned ? .20 : .75, by = turned ? .75 : .20;
                m.Box(e.X - bx, e.Y - by, 0, e.X + bx, e.Y + by, 2.1, M_WOOD, e.Room);
                continue;
            }
            if (KITCHEN.TryGetValue(e.Arch, out var unit))
            {
                string kn = m.Name + "_fx_" + unit.kind;
                if (!Models.Any(q => q.Name == kn)) { var km = new Model { Name = kn, Lod = 60 }; MakeKitchen(km, st, unit.kind, unit.w); Bake(new[] { km }, rays: 20, far: 1.2, floor: .45); Models.Add(km); }
                e.Arch = kn; e.Lod = 60; e.Flags = 1835040;
                double ka = e.Yaw * Math.PI / 180, kc = Math.Abs(Math.Cos(ka)), ks = Math.Abs(Math.Sin(ka)), hx = (unit.w * kc + .60 * ks) / 2, hy = (unit.w * ks + .60 * kc) / 2;
                if (unit.kind == "kcold") m.Box(e.X - hx, e.Y - hy, 0, e.X + hx, e.Y + hy, 2.25, M_WOOD, e.Room);
                else if (unit.kind == "kwall") { var (wx, wy) = (e.X - .15 * Math.Sin(ka), e.Y + .15 * Math.Cos(ka)); m.Box(wx - unit.w * kc / 2 - .15 * ks, wy - unit.w * ks / 2 - .15 * kc, 1.5, wx + unit.w * kc / 2 + .15 * ks, wy + unit.w * ks / 2 + .15 * kc, 2.25, M_WOOD, e.Room); }
                else m.Box(e.X - hx, e.Y - hy, 0, e.X + hx, e.Y + hy, .94, M_WOOD, e.Room);
                continue;
            }
            if (!OWN.TryGetValue(e.Arch, out var d)) continue; bool bed = e.Arch.Contains("bed_"); string kind = bed ? (d.w > 2 ? "bedw" : "bedd") : e.Arch.Contains("sink") ? "vanity" : e.Arch.Contains("small") ? "wards" : e.Arch.Contains("wardrobe") ? (e.Arch.EndsWith("b") ? "wardb" : "warda") : d.w > 1 ? "showl" : "shows", name = m.Name + "_fx_" + kind;
            if (!Models.Any(q => q.Name == name))
            { var md = new Model { Name = name, Lod = 60 }; if (bed) MakeBed(md, st, d.w, d.d); else if (kind == "vanity") MakeVanity(md, st, d.w, d.d); else if (kind[0] == 'w') MakeWardrobe(md, st, d.w, d.d, d.h, kind); else MakeShower(md, st, d.w, d.d, d.h); Bake(new[] { md }, rays: 20, far: 1.2, floor: .45); Models.Add(md); }
            double a = e.Yaw * Math.PI / 180, c = Math.Cos(a), s = Math.Sin(a); e.Arch = name; e.Lod = 60; e.Flags = 1835040;
            void Hit(double x0, double y0, double x1, double y1, double z) { var P = new[] { (x0, y0), (x1, y1) }.Select(q => (e.X + q.Item1 * c - q.Item2 * s, e.Y + q.Item1 * s + q.Item2 * c)).ToArray(); m.Box(Math.Min(P[0].Item1, P[1].Item1), Math.Min(P[0].Item2, P[1].Item2), e.Z, Math.Max(P[0].Item1, P[1].Item1), Math.Max(P[0].Item2, P[1].Item2), e.Z + z, bed ? M_PLASTER : M_WOOD, e.Room); }
            if (kind == "vanity") foreach (var o in m.Ents) if (o != e && o.Z > .85 && o.Z < 1.02 && Math.Abs(o.X - e.X) < .55 && Math.Abs(o.Y - e.Y) < .55) o.Z = e.Z + .842;   // the soap stands on the new counter
            if (bed) { Hit(-d.w / 2, -d.d, d.w / 2, 0, .56); Hit(-d.w / 2, -.12, d.w / 2, 0, 1.2); }
            else if (kind[0] == 's') { Hit(-d.w / 2, d.d / 2 - .04, d.w / 2, d.d / 2, d.h); Hit(-d.w / 2, -d.d / 2, -d.w / 2 + .04, d.d / 2, d.h); Hit(d.w / 2 - .04, -d.d / 2, d.w / 2, d.d / 2, d.h); }
            else Hit(-d.w / 2, -d.d / 2, d.w / 2, d.d / 2, d.h);
        }
    }
    static void B(Model md, Dictionary<string, string> tex, double x0, double y0, double z0, double x1, double y1, double z1) => BlockR(md, "stucco", tex, x0, y0, z0, x1, y1, z1, 1, CIN);
    static void MakeBed(Model md, SuiteStyle st, double w, double l)   // the head at y = 0, like the game's beds
    {
        double h = w / 2; B(md, st.Furn, -h, -l, .10, h, -.10, .24); B(md, st.Dark, -h + .12, -l + .14, 0, h - .12, -.14, .10); int n = (int)Math.Round((w + .24) / .29); double s = (w + .24) / n;
        for (int k = 0; k < n; k++) Soft(md, null, -h - .12 + k * s + .004, -.12, .12, -h - .12 + (k + 1) * s - .004, 0, 1.22, .045, 0, 3, st.Leather);   // channelled headboard
        Soft(md, "linen", -h + .05, -l + .06, .24, h - .05, -.12, .48, .07); Soft(md, null, -h + .02, -l + .03, .30, h - .02, -.78, .56, .08, .02, 3, KM("plaster_white")); Soft(md, null, -h + .0, -l + .12, .29, h - .0, -l + .85, .585, .08, .02, 3, st.Leather);   // mattress, duvet, throw
        foreach (int q in new[] { -1, 1 }) { double c = q * h / 2; Soft(md, "linen", c - .38, -.62, .49, c + .38, -.16, .60, .055, .07); Soft(md, "plaster_white", c - .34, -.80, .53, c + .34, -.38, .64, .055, .06); }
        Soft(md, null, -.24, -.92, .55, .24, -.62, .66, .055, .05, 3, st.Leather);
    }
    static void MakeVanity(Model md, SuiteStyle st, double w, double d)   // hung cabinet, stone top, vessel basin; the wall at +y
    {
        double h = w / 2, f = d / 2; B(md, st.Furn, -h, -f + .02, .42, h, f, .80); B(md, st.Dark, -h + .01, -f + .012, .60, h - .01, -f + .022, .615); foreach (var (z0, z1) in new[] { (.43, .60), (.615, .79) }) B(md, st.Furn, -h + .006, -f, z0, h - .006, -f + .018, z1);
        B(md, st.Stone, -h - .01, -f - .01, .80, h + .01, f, .84); B(md, st.Stone, -h - .01, f - .02, .84, h + .01, f, .96); Rect(md.Get("fhlight", st.Led), -h + .06, f - .10, .418, 2 * h - .12, 0, 0, 0, -.03, 0, 1, 1, 0, 0, 1, 1, CLit);
        var km = Mt("paintw"); var p = md.Get(km.Tpl, km.Tex); const int S = 28; var prof = new[] { (.13, .84), (.17, .87), (.195, .92), (.20, .965), (.19, .972), (.18, .965), (.165, .90), (.10, .865), (0.0, .86) };   // turned basin
        for (int i = 0; i + 1 < prof.Length; i++) { var (r0, z0) = prof[i]; var (r1, z1) = prof[i + 1]; double nr = z1 - z0, nz = r0 - r1, nl = Math.Sqrt(nr * nr + nz * nz); nr /= nl; nz /= nl; int k0 = p.Verts.Count; for (int k = 0; k <= S; k++) { double g = 2 * Math.PI * k / S, c = Math.Cos(g), s = Math.Sin(g); foreach (var (r, z) in new[] { (r0, z0), (r1, z1) }) p.Verts.Add(Vx(c * r * 1.15, -.03 + s * r * .9, z, c * nr, s * nr, nz, k * .05, z, -s, c, 0, CIN)); } for (int k = 0; k < S; k++) { int o = k0 + 2 * k; p.Idx.AddRange(new[] { o, o + 2, o + 3, o, o + 3, o + 1 }); } }
        Tubes(md, st.Trim, .012, (0, f - .045, .84), (0, f - .045, 1.09), (0, f - .07, 1.12), (0, f - .20, 1.12), (0, f - .22, 1.09)); Tubes(md, st.Trim, .009, (.07, f - .045, .84), (.07, f - .045, .92)); Tubes(md, st.Trim, .012, (-h + .1, -f - .035, .70), (h - .1, -f - .035, .70));   // tap, lever, towel bar
        foreach (int q in new[] { -1, 1 }) Tubes(md, st.Trim, .008, (q * (h - .14), -f - .035, .70), (q * (h - .14), -f, .70)); Soft(md, "linen", -h + .16, -f - .062, .46, -h + .46, -f - .022, .715, .015);
    }
    static void MakeWardrobe(Model md, SuiteStyle st, double w, double d, double h, string kind)   // doors with a shadow gap; the big ones have a lit open bay
    {
        double x = w / 2, f = d / 2; B(md, st.Dark, -x + .02, -f + .05, 0, x - .02, f, .08); int n = kind == "wards" ? 2 : 4; double s = w / n; int open = kind == "warda" ? 3 : kind == "wardb" ? 0 : -1;
        for (int k = 0; k < n; k++)
        {
            double a = -x + k * s, b = a + s; if (k != open) { B(md, st.Dark, a, -f + .03, .08, b, f, h); B(md, st.Panel, a + .004, -f, .085, b - .004, -f + .024, h - .005); double hx = k % 2 == 0 ? b - .05 : a + .05; Tubes(md, st.Trim, .009, (hx, -f - .03, .85), (hx, -f - .03, 1.45)); foreach (double z in new[] { .88, 1.42 }) Tubes(md, st.Trim, .006, (hx, -f - .03, z), (hx, -f, z)); continue; }
            B(md, st.Furn, a, -f, .08, a + .025, f, h); B(md, st.Furn, b - .025, -f, .08, b, f, h); B(md, st.Furn, a, f - .02, .08, b, f, h); foreach (double z in new[] { .08, .42, .76, 1.75, 2.1, h - .025 }) { B(md, st.Furn, a + .025, -f + .01, z, b - .025, f - .02, z + .025); if (z > .5) Rect(md.Get("fhlight", st.Led), a + .04, -f + .05, z - .002, s - .08, 0, 0, 0, -.02, 0, 1, 1, 0, 0, 1, 1, CLit); }
            Tubes(md, st.Trim, .012, (a + .03, 0, 1.66), (b - .03, 0, 1.66)); string[] cl = { "linen", "linenb", "lineng", "linenr", "plaster_white", "lineng", "linend" }; for (int c = 0; c < 7; c++) { double cx = a + .07 + c * (s - .14) / 6.5; Soft(md, cl[c], cx, -.22, .92 + .05 * (c % 3), cx + .032, .2, 1.61, .014, 0, 2); }   // clothes on the rail
            Soft(md, "linen", a + .06, -.2, .445, b - .06, .15, .52, .02); Soft(md, "lineng", a + .07, -.2, .52, b - .08, .15, .59, .02); Soft(md, null, a + .06, -.18, .105, b - .06, .2, .36, .03, 0, 2, st.Leather); Soft(md, "plaster_white", a + .08, -.18, 1.775, b - .08, .15, 1.9, .01, 0, 2);
        }
        B(md, st.Dark, -x, -f + .02, h, x, f, h + .02);
    }
    static void MakeShower(Model md, SuiteStyle st, double w, double d, double h)   // open walk-in: stone back, two glass sides, rain head
    {
        double x = w / 2, f = d / 2; B(md, st.Stone, -x, -f, 0, x, f, .035); B(md, st.Accent, -x, f - .03, .035, x, f, h); B(md, st.Dark, -x + .2, f - .14, .035, x - .2, f - .10, .041);
        void Glass(double ax, double ay, double bx, double by) { PaneR(md, ax, ay, bx, by, .05, h - .02); foreach (double z in new[] { .035, h - .03 }) Tubes(md, st.Dark, .012, (ax, ay, z), (bx, by, z)); foreach (var (px, py) in new[] { (ax, ay), (bx, by) }) Tubes(md, st.Dark, .012, (px, py, .035), (px, py, h - .03)); }
        Glass(-x + .015, -f + .015, -x + .015, f - .03); Glass(x - .015, -f + .015, x - .015, f - .03); if (w > 1.2) Glass(-x + .045, -f + .015, x - .72, -f + .015);
        Tubes(md, st.Trim, .012, (0, f - .06, 1.05), (0, f - .06, 2.08), (0, f - .38, 2.08), (0, f - .38, 2.05)); B(md, st.Trim, -.14, f - .52, 2.035, .14, f - .24, 2.05); B(md, st.Trim, -.10, f - .075, 1.02, .10, f - .03, 1.08); B(md, st.Dark, x - .5, f - .12, 1.1, x - .14, f - .03, 1.115); Soft(md, "plaster_white", x - .44, f - .10, 1.115, x - .38, f - .04, 1.28, .015, 0, 2); Soft(md, "lineng", x - .34, f - .10, 1.115, x - .28, f - .04, 1.25, .015, 0, 2);
    }
}
