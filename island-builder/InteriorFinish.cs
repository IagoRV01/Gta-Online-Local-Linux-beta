// The last pass over every interior of ours, once its plan is furnished (CustomApts.cs, MhcSuite.cs, Annex.cs):
//  - what hangs on a wall goes flat against the panelling it really has behind it, what stands on a table stands on it;
//  - the rugs lie in the floor instead of 4 cm over it, so sofas and tables do not sink into them;
//  - the game's mismatched kitchen units become a built-in kitchen in the look of the apartment, the TVs get a black frame;
//  - no two faces of a shell share a plane (z-fighting).
// Also the pieces the plans build with: cabinet fronts, slabs with their own piece of the marble, switches and sockets.
static partial class Build
{
    static void FinishInterior(Mlo m, Dictionary<int, Model> shells, bool bakeShells = true)
    {
        SettleFurniture(m);
        OwnFurniture(m);
        LowerRugs(m);
        foreach (var kv in shells) { Unfight(kv.Value); Models.Add(kv.Value); m.Ent(kv.Value.Name, 0, 0, 0, 0, kv.Key, null, 150); }
        foreach (var fx in Models.Where(q => q.Name.StartsWith(m.Name + "_fx_"))) Unfight(fx);
        RestProps(m);
        FrameTvs(m);
        if (bakeShells) foreach (var kv in shells) Bake(new[] { kv.Value });
    }

    // ---------------------------------------------------------------- z-fighting
    // Every rectangle that lies on (or within 2.5 mm of) a bigger one looking the same way moves 3 mm out of it.
    class Quad4 { public Part P; public int V0, Axis, Sign; public double At, A0, A1, B0, B1; public double Area => (A1 - A0) * (B1 - B0); }
    static void Unfight(Model md)
    {
        const double Near = .0026, Step = .0032;
        var quads = new List<Quad4>();
        foreach (var p in md.Parts)
            for (int i = 0; i + 5 < p.Idx.Count; i += 6)
            {
                int o = p.Idx[i];
                if (p.Idx[i + 1] != o + 1 || p.Idx[i + 2] != o + 2 || p.Idx[i + 3] != o || p.Idx[i + 4] != o + 2 || p.Idx[i + 5] != o + 3) { i -= 3; continue; }
                var v = p.Verts[o];
                int ax = Math.Abs(v.NX) > .999 ? 0 : Math.Abs(v.NY) > .999 ? 1 : Math.Abs(v.NZ) > .999 ? 2 : -1;
                if (ax < 0) continue;
                var c = Enumerable.Range(o, 4).Select(k => p.Verts[k]).Select(q => new[] { q.X, q.Y, q.Z }).ToArray();
                if (c.Max(q => q[ax]) - c.Min(q => q[ax]) > 1e-4) continue;
                int a = (ax + 1) % 3, b = (ax + 2) % 3;
                var quad = new Quad4 { P = p, V0 = o, Axis = ax, Sign = (ax == 0 ? v.NX : ax == 1 ? v.NY : v.NZ) > 0 ? 1 : -1, At = c[0][ax], A0 = c.Min(q => q[a]), A1 = c.Max(q => q[a]), B0 = c.Min(q => q[b]), B1 = c.Max(q => q[b]) };
                if (quad.Area > 1e-6) quads.Add(quad);
            }
        foreach (var side in quads.GroupBy(q => (q.Axis, q.Sign)))
        {
            var placed = new List<Quad4>();
            foreach (var q in side.OrderByDescending(q => q.Area))
            {
                double from = q.At;
                for (int tries = 0; tries < 6; tries++)
                {
                    double top = double.NaN;
                    if (placed.Any(o => o.P == q.P && Math.Abs(o.At - q.At) < .0006 && Cut(q, o))) { if (q.Area < 1e-6) break; continue; }
                    foreach (var o in placed)
                    {
                        if (Math.Abs(o.At - q.At) >= Near) continue;
                        double w = Math.Min(o.A1, q.A1) - Math.Max(o.A0, q.A0), h = Math.Min(o.B1, q.B1) - Math.Max(o.B0, q.B0);
                        if (w <= .001 || h <= .001 || w * h < .0002) continue;
                        top = double.IsNaN(top) ? o.At : q.Sign > 0 ? Math.Max(top, o.At) : Math.Min(top, o.At);
                    }
                    if (double.IsNaN(top)) break;
                    q.At = top + q.Sign * Step;
                }
                if (q.Area > 1e-6) placed.Add(q);
                if (q.At == from) continue;
                for (int k = 0; k < 4; k++)
                {
                    var v = q.P.Verts[q.V0 + k];
                    if (q.Axis == 0) v.X = q.At; else if (q.Axis == 1) v.Y = q.At; else v.Z = q.At;
                    q.P.Verts[q.V0 + k] = v;
                }
            }
        }
    }

    // the same material on the same plane (two skirtings that meet in a corner): the smaller piece ends where the other begins
    static bool Cut(Quad4 q, Quad4 o)
    {
        const double E = .0015;
        double a0 = Math.Max(q.A0, o.A0), a1 = Math.Min(q.A1, o.A1), b0 = Math.Max(q.B0, o.B0), b1 = Math.Min(q.B1, o.B1);
        if (a1 - a0 < .0005 || b1 - b0 < .0005) return false;
        bool fullA = a0 < q.A0 + E && a1 > q.A1 - E, fullB = b0 < q.B0 + E && b1 > q.B1 - E;
        double na0 = q.A0, na1 = q.A1, nb0 = q.B0, nb1 = q.B1;
        if (fullA && fullB) na1 = na0;                                    // all of it is under the other
        else if (fullB && a0 < q.A0 + E) na0 = a1;
        else if (fullB && a1 > q.A1 - E) na1 = a0;
        else if (fullA && b0 < q.B0 + E) nb0 = b1;
        else if (fullA && b1 > q.B1 - E) nb1 = b0;
        else return false;
        int ia = (q.Axis + 1) % 3, ib = (q.Axis + 2) % 3;
        static double Get(V v, int k) => k == 0 ? v.X : k == 1 ? v.Y : v.Z;
        static void Put(V v, int k, double x) { if (k == 0) v.X = x; else if (k == 1) v.Y = x; else v.Z = x; }
        var vs = Enumerable.Range(q.V0, 4).Select(k => q.P.Verts[k]).ToArray();
        // the texture stays where it was: its gradients along the two sides
        V at00 = vs.First(v => Near(Get(v, ia), q.A0) && Near(Get(v, ib), q.B0)), at10 = vs.First(v => Near(Get(v, ia), q.A1) && Near(Get(v, ib), q.B0)), at01 = vs.First(v => Near(Get(v, ia), q.A0) && Near(Get(v, ib), q.B1));
        double la = q.A1 - q.A0, lb = q.B1 - q.B0, u0 = at00.U0, v0 = at00.V0, ua = (at10.U0 - u0) / la, va = (at10.V0 - v0) / la, ub = (at01.U0 - u0) / lb, vb = (at01.V0 - v0) / lb;
        foreach (var v in vs)
        {
            double a = Near(Get(v, ia), q.A0) ? na0 : na1, b = Near(Get(v, ib), q.B0) ? nb0 : nb1;
            Put(v, ia, a); Put(v, ib, b);
            v.U0 = v.U1 = u0 + ua * (a - q.A0) + ub * (b - q.B0);
            v.V0 = v.V1 = v0 + va * (a - q.A0) + vb * (b - q.B0);
        }
        q.A0 = na0; q.A1 = na1; q.B0 = nb0; q.B1 = nb1;
        return true;
        static bool Near(double x, double y) => Math.Abs(x - y) < 1e-6;
    }

    // ---------------------------------------------------------------- props on what carries them
    static void LoadPropPacks()
    {
        if (PropPacks.Count > 0) return;
        string root = Path.GetDirectoryName(Tpl);
        foreach (var pk in new[] { "pd_props", "pd_extra", "pd_mhc", "pd_hawick" })
        {
            string f = Path.Combine(root, pk, "meshes.json");
            if (File.Exists(f)) PropPacks.Add((System.Text.Json.JsonDocument.Parse(File.ReadAllText(f)).RootElement.GetProperty("models"), File.ReadAllBytes(Path.Combine(root, pk, "meshes.bin"))));
        }
    }
    static void LowerRugs(Mlo m)
    {
        LoadPropPacks();
        foreach (var e in m.Ents)
        {
            if (!e.Arch.Contains("rug") || e.Arch.Contains("drug") || MeshOf(e.Arch) is not { } mesh) continue;
            e.Z = .012 - mesh.Max(t => Math.Max(t.a.Z, Math.Max(t.b.Z, t.c.Z)));   // 12 mm of pile over the floor
        }
    }
    static bool HangsOnWall(string arch) => arch.Contains("artwall") || arch.Contains("home_mirror") || arch.Contains("tv_flat") || arch.Contains("coathook");
    static void RestProps(Mlo m)
    {
        LoadPropPacks();
        var tris = new List<CheckTri>();
        var world = new List<P3>[m.Ents.Count];
        for (int i = 0; i < m.Ents.Count; i++)
        {
            var e = m.Ents[i];
            world[i] = new();
            if (MeshOf(e.Arch) is not { } mesh) continue;
            foreach (var t in mesh)
            {
                P3 a = InRoom(e, t.a), b = InRoom(e, t.b), c = InRoom(e, t.c), n = (b - a).Cross(c - a);
                if (n.Len < 1e-9) continue;
                tris.Add(new CheckTri { A = a, B = b, C = c, N = n * (1 / n.Len), Ent = i, Mat = t.mat, Ours = e.Arch.StartsWith("islaneon_"), Glass = t.tpl is "fhclear" or "fhglass" });
                world[i].Add(a); world[i].Add(b); world[i].Add(c);
            }
        }
        var tree = new TriTree(tris);
        double ceil = m.Rooms.Skip(1).Max(r => r.Max[2]) - .3;
        var order = Enumerable.Range(0, m.Ents.Count).OrderBy(i => m.Ents[i].Z).ToList();
        foreach (int i in order)
        {
            var e = m.Ents[i];
            if (world[i].Count == 0 || e.Arch.StartsWith("islaneon_") || e.Arch.Contains("rug") && !e.Arch.Contains("drug") || e.Arch.Contains("cctv")) continue;
            if (HangsOnWall(e.Arch)) { HangProp(e, i, tree, m); continue; }
            double lo = world[i].Min(p => p.Z), hi = world[i].Max(p => p.Z);
            if (e.Z > 1.2 && hi > ceil - .4) { if (hi > ceil) e.Z -= hi - ceil; continue; }   // hangs from the ceiling
            if (e.Z < .2 || e.Arch.Contains("offchair") || e.Arch.Contains("chestdrawer"))   // stands on the floor
            {
                if (Math.Abs(lo) < .1) e.Z += .0095 - lo;   // (some carry their own shadow under them)
                continue;
            }
            var feet = world[i].Where(p => p.Z < lo + .012).ToList();
            double cx = feet.Average(p => p.X), cy = feet.Average(p => p.Y), best = 9;
            const double Up = .24;
            foreach (var p in feet.Select(p => new P3(p.X + (cx - p.X) * .1, p.Y + (cy - p.Y) * .1, lo)).Append(new P3(cx, cy, lo)).DistinctBy(p => ((int)(p.X * 50), (int)(p.Y * 50))).Take(60))
            {
                var h = tree.Hit(p + new P3(.0003, .0004, Up), new P3(0, 0, -1), 1.2, (t, dn) => t.Ent != i && dn < 0 && t.N.Z > .9 && Carries(m.Ents[t.Ent], e));
                if (h.tri != null) best = Math.Min(best, h.t - Up);
            }
            if (best < .75) e.Z += -best + .0045;
        }
    }
    static bool Carries(MloEnt under, MloEnt on) =>
        (under.Set == null || under.Set == on.Set) && (under.Arch.StartsWith("islaneon_") || System.Text.RegularExpressions.Regex.IsMatch(under.Arch, "table|_tab_|_stn_|desk|counter|sideboard|shelf|cabinet|chest|console|bench"));
    static P3 InRoom(MloEnt e, P3 p)
    {
        double r = e.Yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r);
        return new(e.X + p.X * c - p.Y * s, e.Y + p.X * s + p.Y * c, e.Z + p.Z);
    }
    // pictures, mirrors, screens: their back (+y) against the frontmost thing of ours behind them
    static void HangProp(MloEnt e, int self, TriTree tree, Mlo m)
    {
        var mesh = MeshOf(e.Arch).SelectMany(t => new[] { t.a, t.b, t.c }).ToList();
        double x0 = mesh.Min(p => p.X), x1 = mesh.Max(p => p.X), z0 = mesh.Min(p => p.Z), z1 = mesh.Max(p => p.Z), back = mesh.Max(p => p.Y), near = 9;
        bool glass = false;
        var dir = InRoom(e, new P3(0, 1, 0)) - InRoom(e, new P3(0, 0, 0));
        const double From = .6;
        for (int i = 0; i <= 60; i++) for (int j = 0; j <= 10; j++)
            {
                var o = InRoom(e, new P3(x0 + (x1 - x0) * (.01 + .98 * i / 60), back - From, z0 + (z1 - z0) * (.01 + .98 * j / 10)));
                var h = tree.Hit(o, dir, 2, (t, dn) => t.Ent != self && t.Ours && dn < -.9);
                if (h.tri == null || h.t - From > near) continue;
                near = h.t - From; glass = h.tri.Glass;
            }
        if (glass) Console.WriteLine($"hang {m.Name}: {e.Arch} at ({e.X:0.0}, {e.Y:0.0}) hangs on a window");
        if (Math.Abs(near) > .5) { Console.WriteLine($"hang {m.Name}: {e.Arch} at ({e.X:0.0}, {e.Y:0.0}) has no wall behind it"); return; }
        e.X += dir.X * (near - .002);
        e.Y += dir.Y * (near - .002);
    }

    // ---------------------------------------------------------------- the TVs: a black frame over the prop's white one (Gori
    // Online draws the channels on ex_prop_ex_tv_flat_01, so the prop itself stays)
    static void FrameTvs(Mlo m)
    {
        var tvs = m.Ents.Where(e => e.Arch == "ex_prop_ex_tv_flat_01").ToList();
        if (tvs.Count == 0) return;
        string name = m.Name + "_fx_tv";
        var md = new Model { Name = name, Lod = 60 };
        var black = KM("black");
        BlockR(md, "stucco", black, -1.158, -.072, -.334, -1.061, .03, 1.156, 1, CIN);
        BlockR(md, "stucco", black, 1.059, -.072, -.334, 1.156, .03, 1.156, 1, CIN);
        BlockR(md, "stucco", black, -1.061, -.072, 1.066, 1.059, .03, 1.156, 1, CIN);
        BlockR(md, "stucco", black, -1.061, -.072, -.334, 1.059, .03, -.119, 1, CIN);
        Models.Add(md);
        foreach (var e in tvs) m.Ents.Add(new MloEnt { Arch = name, X = e.X, Y = e.Y, Z = e.Z, Yaw = e.Yaw, Room = e.Room, Set = e.Set, Lod = 60, Flags = 1835040 });
    }

    // ---------------------------------------------------------------- pieces for the plans
    // a slab of stone (or any block) that shows its own piece of the material, not the same corner of it every time
    static void Slab(Model md, Dictionary<string, string> tex, double x0, double y0, double z0, double x1, double y1, double z1, int seed)
    {
        var p = md.Get("stucco", tex);
        int from = p.Verts.Count;
        BlockR(md, "stucco", tex, x0, y0, z0, x1, y1, z1, 1, CIN);
        double du = seed * .3819 % 1, dv = seed * .7236 % 1;
        for (int i = from; i < p.Verts.Count; i++)
        {
            var v = p.Verts[i];
            v.U0 += du; v.U1 += du; v.V0 += dv; v.V1 += dv;
            p.Verts[i] = v;
        }
    }
    // fronts on one face of a cabinet: bays of doors (or drawers) with a shadow gap and a grip along the top.
    // side: which way the face looks (N, S, E, W); at: its plane; a0..a1 along it, z0..z1 its height
    static void Fronts(Model md, SuiteStyle st, char side, double at, double a0, double a1, double z0, double z1, int bays, int rows = 1, Dictionary<string, string> tex = null)
    {
        const double Gap = .004, Thick = .018;
        bool alongX = side is 'N' or 'S';
        double sg = side is 'N' or 'E' ? 1 : -1;
        void Piece(Dictionary<string, string> t, double a, double b, double lo, double hi, double d0, double d1)
        {
            double p0 = at + sg * d0, p1 = at + sg * d1;
            if (alongX) BlockR(md, "stucco", t, a, p0, lo, b, p1, hi, 1, CIN); else BlockR(md, "stucco", t, p0, a, lo, p1, b, hi, 1, CIN);
        }
        double w = (a1 - a0) / bays, h = (z1 - z0) / rows;
        Piece(st.Dark, a0, a1, z0, z1, 0, .002);
        for (int i = 0; i < bays; i++)
            for (int j = 0; j < rows; j++)
            {
                double a = a0 + i * w + Gap, b = a0 + (i + 1) * w - Gap, lo = z0 + j * h + Gap, hi = z0 + (j + 1) * h - Gap;
                Piece(tex ?? st.Furn, a, b, lo, hi - .014, .002, Thick);
                Piece(st.Trim, a, b, hi - .012, hi - .006, .002, Thick + .004);
            }
    }
    // switches by the doors and sockets over the skirting, on the wall of a room: P gives the point at (along, out from the wall)
    static void WallPlate(Action<Dictionary<string, string>, double, double, double, double, double, double> rib, double a, double z, double depth, bool socket)
    {
        var white = KM("paintw");
        rib(white, a - .043, a + .043, depth, depth + .009, z - .043, z + .043);
        if (socket)
            foreach (double q in new[] { -.012, .012 }) rib(KM("black"), a + q - .003, a + q + .003, depth + .009, depth + .0095, z - .008, z + .008);
        else
            foreach (double q in new[] { -.018, .018 }) rib(white, a + q - .014, a + q + .014, depth + .009, depth + .013, z - .026, z + .026);
    }

    // ---------------------------------------------------------------- the built-in kitchen, unit by unit: front at -y, the wall at +y,
    // on the same grid as the game units it stands in for (0.6 / 0.9 / 1.5 m wide)
    static readonly Dictionary<string, (string kind, double w)> KITCHEN = new()
    {
        ["dnxprops_furniture_kitchencabinet01_a"] = ("kdraw", .6), ["dnxprops_furniture_kitchencabinet02_a"] = ("kdraw", .6), ["dnxprops_furniture_kitchendishwasher_a"] = ("kdish", .6),
        ["dnxprops_furniture_kitchencabinet03_a"] = ("ksink", 1.5), ["dnxprops_furniture_kitchenoven01_a"] = ("koven", .9), ["dnxprops_furniture_kitchenoven02_a"] = ("koven", .9),
        ["dnxprops_furniture_kitchenfridgelarge01_a"] = ("kcold", .9), ["dnxprops_furniture_kitchencabinet07_a"] = ("kwall", 1.5), ["dnxprops_furniture_kitchencabinet11_a"] = ("kwall", 1.5),
    };
    static void MakeKitchen(Model md, SuiteStyle st, string kind, double w)
    {
        double h = w / 2;
        if (kind == "kwall")
        {
            B(md, st.Furn, -h, .0, 1.5, h, .30, 2.25);
            Fronts(md, st, 'S', 0, -h, h, 1.5, 2.25, 3);
            Rect(md.Get("fhlight", st.Led), -h + .05, .20, 1.496, w - .10, 0, 0, 0, -.03, 0, 1, 1, 0, 0, 1, 1, CLit);
            return;
        }
        if (kind == "kcold")   // the fridge behind two tall doors, a freezer drawer under them
        {
            B(md, st.Dark, -h + .02, -.24, 0, h - .02, .30, .09);
            B(md, st.Furn, -h, -.30, .09, h, .30, 2.25);
            Fronts(md, st, 'S', -.30, -h, h, .09, .75, 1);
            Fronts(md, st, 'S', -.30, -h, h, .75, 2.25, 2);
            foreach (double x in new[] { -.045, .045 })
            {
                Tubes(md, st.Trim, .010, (x, -.355, .95), (x, -.355, 1.65));
                foreach (double z in new[] { 1.0, 1.6 }) Tubes(md, st.Trim, .007, (x, -.355, z), (x, -.31, z));
            }
            return;
        }
        B(md, st.Dark, -h, -.24, 0, h, .30, .09);
        B(md, st.Furn, -h, -.28, .09, h, .30, .90);
        if (kind == "ksink")
        {
            // the worktop round an undermounted steel basin
            const double X0 = -.42, X1 = .18, Y0 = -.20, Y1 = .16;
            foreach (var (a, b, c, d) in new[] { (-h, -.32, h, Y0), (-h, Y1, h, .30), (-h, Y0, X0, Y1), (X1, Y0, h, Y1) }) B(md, st.Accent, a, b, .90, c, d, .94);
            var steel = KM("steel");
            Rect(md.Get("stucco", steel), X0, Y0, .76, X1 - X0, 0, 0, 0, Y1 - Y0, 0, 1, 1, 0, 0, -1, -1, CIN);
            foreach (var (ax, ay, bx, by) in new[] { (X0, Y0, X1, Y0), (X1, Y0, X1, Y1), (X1, Y1, X0, Y1), (X0, Y1, X0, Y0) })
                WallF(md.Get("stucco", steel), ax, ay, bx, by, .76, .94, 1, (X0 + X1) / 2, (Y0 + Y1) / 2, CIN);
            Tubes(md, st.Trim, .013, (-.12, .22, .94), (-.12, .22, 1.24), (-.12, .19, 1.29), (-.12, .04, 1.29), (-.12, .01, 1.25));
            Tubes(md, st.Trim, .008, (-.06, .22, .94), (-.06, .22, 1.02));
            Fronts(md, st, 'S', -.28, -h, h, .09, .90, 3);
            return;
        }
        B(md, st.Accent, -h, -.32, .90, h, .30, .94);
        if (kind == "koven")
        {
            B(md, KM("black"), -h + .06, -.26, .94, h - .06, .24, .947);                 // induction hob
            foreach (var (x, y, r) in new[] { (-.22, -.12, .10), (.22, -.12, .08), (-.22, .12, .08), (.22, .12, .10) }) Ring(md, KM("metalg"), x, y, .9485, r);
            Fronts(md, st, 'S', -.28, -h, h, .09, .30, 1);
            B(md, KM("black"), -h + .004, -.302, .305, h - .004, -.28, .755);              // oven door
            B(md, KM("steel"), -h + .004, -.302, .76, h - .004, -.28, .895);
            B(md, KM("black"), -.16, -.304, .795, .16, -.30, .86);
            Rect(md.Get("fhlight", st.Led), -.05, -.3045, .815, .10, 0, 0, 0, 0, .024, 1, 1, 0, 0, 1, 1, CLit);
            Tubes(md, KM("steel"), .010, (-h + .08, -.345, .70), (h - .08, -.345, .70));
            foreach (double x in new[] { -h + .12, h - .12 }) Tubes(md, KM("steel"), .007, (x, -.345, .70), (x, -.30, .70));
        }
        else Fronts(md, st, 'S', -.28, -h, h, .09, .90, 1, kind == "kdraw" ? 3 : 1);
    }
    static void Ring(Model md, Dictionary<string, string> tex, double x, double y, double z, double r, double t = .004)
    {
        var p = md.Get("stucco", tex);
        const int S = 24;
        int k0 = p.Verts.Count;
        for (int k = 0; k <= S; k++)
        {
            double a = 2 * Math.PI * k / S, c = Math.Cos(a), s = Math.Sin(a);
            foreach (double q in new[] { r - t, r }) p.Verts.Add(Vx(x + c * q, y + s * q, z, 0, 0, 1, k * .1, q, 1, 0, 0, CIN));
        }
        for (int k = 0; k < S; k++) { int o = k0 + 2 * k; p.Idx.AddRange(new[] { o, o + 1, o + 3, o, o + 3, o + 2 }); }
    }
}
