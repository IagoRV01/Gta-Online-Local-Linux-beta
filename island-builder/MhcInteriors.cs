// The Mile High Club's interiors, built like GTA Online's SecuroServ offices and their Import/Export garages (see Mlo.cs):
//  - the office: three looks ("Executive Rich/Cool/Contrast"), one MLO archetype + one IPL each (islaneon_mhc_office_01a/b/c),
//    the same room plan as Rockstar's (elevator foyer, reception, waiting area, the boss's office, boardroom, dressing room,
//    bedroom, bathroom), windows as portals out to the city, real lights, and Rockstar's entity set names (office_chairs,
//    office_booze, cash_set_NN, swag_*) so the office logic of Gori Online drives them like the real ones;
//  - the garage: one MLO placed twice (IPLs islaneon_mhc_cargarage_a/b = levels B1/B2), 15 bays each, with the office
//    garage's entity sets (garage_decor_01-04, lighting_option01-09, numbering_style01-09_n1/_n2) and its mirror floor.
// Interior frame = the tower frame (x across, y along the tower), z = 0 on the floor.
static partial class Build
{
    static readonly int[] CIN = { 120, 255, 0, 255 };
    const double OH = 4.4;   // office ceiling
    static Dictionary<string, string> GlassTex() => new() { ["DiffuseSampler"] = "isn_glass_office" };   // tinted, mostly transparent (v_glass_d is opaque)
    static int WinFlags => int.TryParse(Environment.GetEnvironmentVariable("ISLA_WINFLAGS"), out var f) ? f : 0;   // window portals out to the city (Rockstar uses 73; 1 hides the exterior)
    // Rockstar's own SecuroServ office (ex_int_office_<style>_dlc, the archetype GTA Online places in its four office buildings)
    // is placed in the tower: its local x (the window wall at x 18.33) runs to the tower's north face, local y along -u.
    public const double OFC_U = 1.55, OFC_V = 31.87, OFC_YAW = MHC_H + 90;
    static (double u, double v) OfcL(double lx, double ly) => (OFC_U - ly, OFC_V + lx);
    // arrival in the lift foyer (Rockstar's office entry point: local -8.27, -0.81, facing the reception) and the boss's
    // chair at the desk (local 14.25, 12.47, facing the desk): tower frame, heading relative to MHC_H
    public static (double x, double y, double h) MhcOfficeSpawnL = (OFC_U + 0.81, OFC_V - 8.27, 0), MhcComputerL = (OFC_U - 12.473, OFC_V + 14.252, -90);
    // the office styles shipped (each one brings ~190 of Rockstar's models into our pack): ISLA_OFFSTYLES=01a,02b,...
    static readonly string[] OFFICE_STYLES = (Environment.GetEnvironmentVariable("ISLA_OFFSTYLES") ?? "02b").Split(',');
    // the office garage (imp_impexp_int_01, three floors like every GTA Online office)
    // inside the tower above the podium, stacked like a GTA Online office building's garage floors (Maze Bank West, Arcadius):
    // each placement's rooms span z -11..+18, so 40 m apart they never overlap, all inside the tower's shell (48..242)
    public static readonly double[] MHCG_Z = { 62.0, 102.0, 142.0 };
    static readonly double[] IMPGAR_MIN = { -12.64, -22.82, -10.99 }, IMPGAR_MAX = { 16.03, 9.59, 18.22 };
    static void PlaceRockstarOffice()
    {
        if (Environment.GetEnvironmentVariable("ISLA_RKOFFICE") == "1")   // the old test: Rockstar's own office placed in the tower
        {
            var o = MhcW(OFC_U, OFC_V);
            foreach (var st in OFFICE_STYLES)
                Placements.Add(new MloPlacement { Ipl = "islaneon_mhc_office_" + st, Arch = OfficeArch(st).arch, Phys = $"int_office_{st}_dlc", Ytyp = OfficeArch(st).ytyp,
                    X = o.x, Y = o.y, Z = MHC_OFFICE_Z, Yaw = OFC_YAW, BMin = new[] { -16.95, -14.1, -4.3 }, BMax = new[] { 18.4, 15.6, 9.1 }, Exits = 5 });
        }
        var g = MhcW(0, 0);
        for (int f = 0; f < 3; f++)
            Placements.Add(new MloPlacement { Ipl = "islaneon_mhc_cargarage_" + (char)('a' + f), Arch = GarageArch().arch, Phys = "impexp_int_01", Ytyp = GarageArch().ytyp,
                X = g.x, Y = g.y, Z = MHCG_Z[f], Yaw = MHC_H, BMin = IMPGAR_MIN, BMax = IMPGAR_MAX, Exits = 2 });
    }

    // a wall quad facing the point (tx, ty)
    static void WallF(Part p, double ax, double ay, double bx, double by, double z0, double z1, double ts, double tx, double ty, int[] c)
    {
        double ux = bx - ax, uy = by - ay;
        if (uy * (tx - ax) - ux * (ty - ay) < 0) { (ax, bx) = (bx, ax); (ay, by) = (by, ay); ux = -ux; uy = -uy; }
        Rect(p, ax, ay, z0, ux, uy, 0, 0, 0, z1 - z0, ts, ts, 0, -z1 / ts, -1, -1, c);
    }
    static void Spots(Model md, double x0, double y0, double x1, double y1, double z, double step, int r = 255, int g = 236, int b = 200, double inten = 9, double fall = 6.5)
    {
        int nx = Math.Max(1, (int)Math.Round((x1 - x0) / step)), ny = Math.Max(1, (int)Math.Round((y1 - y0) / step));
        var disc = md.Get("fhlight", new() { ["DiffuseSampler"] = "mp_exec_spot_ceiling_warm" });
        for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++)
        {
            double x = x0 + (i + 0.5) * (x1 - x0) / nx, y = y0 + (j + 0.5) * (y1 - y0) / ny;
            md.Lights.Add(new Light { X = x, Y = y, Z = z - 0.05, R = r, G = g, B = b, Intensity = inten, Falloff = fall });
            Rect(disc, x - 0.22, y + 0.22, z - 0.01, 0.44, 0, 0, 0, -0.44, 0, 1, 1, 0, 0, 1, 1, CLit);
        }
    }

    // ---- room shells: floor, ceiling, walls facing in (cut by the openings), glass on the window sides
    record Opening(char Axis, double At, double From, double To, double H, int A, int B, int Flags);   // Axis 'x': the line x = At
    class ORoom { public string Name, Tc, Tc2 = ""; public double X0, Y0, X1, Y1; public string Win = ""; public int Index; }

    static void RoomShell(Mlo m, Model md, ORoom r, List<Opening> ops, Dictionary<string, string> wall, Dictionary<string, string> floor, Dictionary<string, string> ceil, double H, double floorT = 2.0)
    {
        const double T = 0.1;   // half the partition thickness
        double x0 = r.X0 + (r.Win.Contains('W') ? 0 : T), x1 = r.X1 - (r.Win.Contains('E') ? 0 : T);
        double y0 = r.Y0 + (r.Win.Contains('S') ? 0 : T), y1 = r.Y1 - (r.Win.Contains('N') ? 0 : T);
        double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        TopR(md, "stucco", floor, r.X0, r.Y0, r.X1, r.Y1, 0, floorT, CIN);          // floor and ceiling run to the room's edge (under the partitions): no light gaps
        TopR(md, "stucco", ceil, r.X0, r.Y0, r.X1, r.Y1, H, 3.0, CIN, true);
        m.Box(r.X0, r.Y0, -0.3, r.X1, r.Y1, 0, M_CONCRETE, r.Index);
        m.Box(r.X0, r.Y0, H, r.X1, r.Y1, H + 0.3, M_CONCRETE, r.Index);
        var pw = md.Get("stucco", wall);
        var trim = md.Get("stucco", Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s"));
        foreach (char side in "SNWE")
        {
            bool alongX = side == 'S' || side == 'N';
            double line = side == 'S' ? y0 : side == 'N' ? y1 : side == 'W' ? x0 : x1;
            double mid = side == 'S' ? r.Y0 : side == 'N' ? r.Y1 : side == 'W' ? r.X0 : r.X1;
            double a0 = alongX ? x0 : y0, a1 = alongX ? x1 : y1;
            (double, double) P(double a) => alongX ? (a, line) : (line, a);
            if (r.Win.Contains(side))
            {
                // floor-to-ceiling glazing: skirting, a soffit, aluminium mullions every 2.5 m; the portal is the glass
                var (sa, sb) = (P(a0), P(a1));
                WallF(trim, sa.Item1, sa.Item2, sb.Item1, sb.Item2, 0, 0.12, 1, cx, cy, CIN);
                WallF(pw, sa.Item1, sa.Item2, sb.Item1, sb.Item2, H - 0.3, H, 2.4, cx, cy, CIN);
                var al = md.Get("stucco", Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s"));
                for (double a = a0; a <= a1 + 0.01; a += (a1 - a0) / Math.Max(1, Math.Round((a1 - a0) / 2.5)))
                {
                    var q = P(a);
                    BlockR(md, "stucco", Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s"), q.Item1 - 0.05, q.Item2 - 0.05, 0.12, q.Item1 + 0.05, q.Item2 + 0.05, H - 0.3, 1, CIN);
                }
                var g = Environment.GetEnvironmentVariable("ISLA_NOGLASS") == "1" ? new Part() : md.Get("fhglass", GlassTex());   // debugging: no window glass
                Rect(g, sa.Item1, sa.Item2, 0.12, sb.Item1 - sa.Item1, sb.Item2 - sa.Item2, 0, 0, 0, H - 0.42, 1, 1, 0, 0, 1, 1, CLit);
                Rect(g, sb.Item1, sb.Item2, 0.12, sa.Item1 - sb.Item1, sa.Item2 - sb.Item2, 0, 0, 0, H - 0.42, 1, 1, 0, 0, 1, 1, CLit);
                if (alongX) m.Box(a0, line - (side == 'S' ? 0.2 : 0), 0, a1, line + (side == 'N' ? 0.2 : 0), H, M_CONCRETE, r.Index);
                else m.Box(line - (side == 'W' ? 0.2 : 0), a0, 0, line + (side == 'E' ? 0.2 : 0), a1, H, M_CONCRETE, r.Index);
                // the window portal, just outside the glass, out to the city (Rockstar's office windows: flags 73)
                double pl = side == 'S' || side == 'W' ? line - 0.15 : line + 0.15;
                double ox = alongX ? cx : (side == 'W' ? -999 : 999), oy = alongX ? (side == 'S' ? -999 : 999) : cy;
                if (alongX) m.Portal(r.Index, 0, a0, pl, a1, pl, 0, H, WinFlags, ox, oy); else m.Portal(r.Index, 0, pl, a0, pl, a1, 0, H, WinFlags, ox, oy);
                continue;
            }
            // openings on this side
            var cuts = ops.Where(o => (o.A == r.Index || o.B == r.Index) && (alongX ? o.Axis == 'y' : o.Axis == 'x') && Math.Abs(o.At - mid) < 0.01)
                          .OrderBy(o => o.From).ToList();
            double cur = a0;
            foreach (var o in cuts.Append(new Opening('-', 0, a1, a1, H, 0, 0, 0)))
            {
                double f = Math.Max(a0, o.From), t = Math.Min(a1, o.To);
                if (f > cur + 0.01)
                {
                    var (s1, s2) = (P(cur), P(f));
                    WallF(pw, s1.Item1, s1.Item2, s2.Item1, s2.Item2, 0.12, H, 2.4, cx, cy, CIN);
                    WallF(trim, s1.Item1, s1.Item2, s2.Item1, s2.Item2, 0, 0.12, 1, cx, cy, CIN);
                    double lo = Math.Min(line, mid), hi = Math.Max(line, mid);
                    if (alongX) m.Box(cur, lo, 0, f, hi, H, M_CONCRETE, r.Index); else m.Box(lo, cur, 0, hi, f, H, M_CONCRETE, r.Index);
                }
                if (o.Axis != '-' && o.H < H - 0.05)   // lintel over a door
                {
                    var (l1, l2) = (P(f), P(t));
                    WallF(pw, l1.Item1, l1.Item2, l2.Item1, l2.Item2, o.H, H, 2.4, cx, cy, CIN);
                }
                cur = Math.Max(cur, t);
            }
        }
    }
    static void AddOpenings(Mlo m, List<Opening> ops)
    {
        foreach (var o in ops)
        {
            var ra = m.Rooms[o.A]; double tx = (ra.Min[0] + ra.Max[0]) / 2, ty = (ra.Min[1] + ra.Max[1]) / 2;
            // normal from B into A is fine either way: orient toward room B
            var rb = m.Rooms[o.B]; tx = (rb.Min[0] + rb.Max[0]) / 2; ty = (rb.Min[1] + rb.Max[1]) / 2;
            if (o.Axis == 'x') m.Portal(o.A, o.B, o.At, o.From, o.At, o.To, 0, o.H, o.Flags, tx, ty);
            else m.Portal(o.A, o.B, o.From, o.At, o.To, o.At, 0, o.H, o.Flags, tx, ty);
        }
    }

    // ---------------------------------------------------------------- the office
    static void BuildMhcOfficeMlo()
    {
        string[] codes = { "01a", "01b", "01c" };
        var ceil = Tex("xj_iedlc_plainwalls01", "xj_iedlc_plainwalls_n", "gz_dlc_impexp_wall01_s");
        var styles = new[]
        {   // Executive Rich: dark wood, black granite / Executive Cool: white, light granite, aluminium / Executive Contrast: grey, marble, wood
            (wall: Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), floor: Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s"),
             wood: Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), top: Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s")),
            (wall: Tex("xj_iedlc_plainwalls01", "xj_iedlc_plainwalls_n", "gz_dlc_impexp_wall01_s"), floor: Tex("xj_iedlc_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s"),
             wood: Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s"), top: Tex("xj_iedlc_plainwalls01", "xj_iedlc_plainwalls_n", "gz_dlc_impexp_wall01_s")),
            (wall: Tex("xj_v_greynew01_d", "xj_v_whitewallnew01_n", "gz_dlc_impexp_wall01_s"), floor: Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "tl_v_rockclub_wall1_s"),
             wood: Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), top: Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s")),
        };
        const string TC = "hash_332A697E", TCF = "hash_479B125F", TCB = "hash_776CC474";   // Rockstar's office / foyer / bathroom timecycles
        for (int s = 0; s < 3; s++)
        {
            var st = styles[s];
            var m = new Mlo { Name = "islaneon_mhc_int_" + codes[s] };
            m.Add("limbo", "", 0, 0, 0, 1, 1, 1);
            var rooms = new List<ORoom>
            {
                new() { Name = "Foyer_RM", Tc = TCF, X0 = -5, Y0 = 14, X1 = 5, Y1 = 22 },
                new() { Name = "Reception_RM", Tc = TC, X0 = -12, Y0 = 22, X1 = 12, Y1 = 32 },
                new() { Name = "waiting_area_RM", Tc = TC, X0 = -27.2, Y0 = 14, X1 = -12, Y1 = 32, Win = "W" },
                new() { Name = "Office_FRONT_RM", Tc = TC, X0 = -27.2, Y0 = 32, X1 = 10, Y1 = 50.2, Win = "WN" },
                new() { Name = "Boardroom_RM", Tc = TC, X0 = 10, Y0 = 32, X1 = 28.2, Y1 = 50.2, Win = "NE" },
                new() { Name = "Dressing_RM", Tc = TC, X0 = 12, Y0 = 23, X1 = 20, Y1 = 32 },
                new() { Name = "Bedroom_RM", Tc = TC, X0 = 20, Y0 = 14, X1 = 28.2, Y1 = 32, Win = "E" },
                new() { Name = "bathroom_RM", Tc = TC, Tc2 = TCB, X0 = 12, Y0 = 14, X1 = 20, Y1 = 23 },
            };
            foreach (var r in rooms) r.Index = m.Add(r.Name, r.Tc, r.X0, r.Y0, -0.3, r.X1, r.Y1, OH + 0.3, r.Tc2);
            int FOY = 1, REC = 2, WAI = 3, OFF = 4, BRD = 5, DRS = 6, BED = 7, BTH = 8;
            var ops = new List<Opening>
            {
                new('y', 22, -3.5, 3.5, 3.2, FOY, REC, 0),          // foyer -> reception
                new('x', -12, 23.5, 30.5, 3.6, REC, WAI, 0),        // reception -> waiting area
                new('y', 32, -11, -5, 3.6, REC, OFF, 0),            // reception -> office
                new('y', 32, -26.6, -12.6, 3.8, WAI, OFF, 0),       // waiting area -> office (open plan)
                new('x', 10, 33, 49.6, 3.4, OFF, BRD, 0),           // office -> boardroom: a glass partition
                new('x', 12, 27, 28.6, 2.5, REC, DRS, 64),          // reception -> dressing room (door)
                new('x', 20, 25, 31, 3.0, DRS, BED, 0),             // dressing room -> bedroom
                new('y', 23, 15, 16.6, 2.5, DRS, BTH, 64),          // dressing room -> bathroom (door)
            };
            var shells = new Dictionary<int, Model>();
            foreach (var r in rooms)
            {
                var md = new Model { Name = $"islaneon_mhco_{codes[s]}_{r.Index}", Txd = "islaneon_txd", Lod = 150 };
                RoomShell(m, md, r, ops, st.wall, st.floor, ceil, OH);
                Spots(md, r.X0 + 0.5, r.Y0 + 0.5, r.X1 - 0.5, r.Y1 - 0.5, OH, 3.6);
                shells[r.Index] = md;
            }
            AddOpenings(m, ops);
            // core blocks either side of the foyer (lift shafts, risers)
            m.Box(-12, 14, 0, -5, 22, OH, M_CONCRETE, FOY); m.Box(5, 14, 0, 12, 22, OH, M_CONCRETE, FOY);
            Model F(int room) => shells[room];
            void Blk(int room, Dictionary<string, string> tex, double ax, double ay, double az, double bx, double by, double bz, bool coll = true)
            {
                BlockR(F(room), "stucco", tex, ax, ay, az, bx, by, bz, 1.5, CIN);
                if (coll) m.Box(ax, ay, az, bx, by, bz, M_WOOD, room);
            }
            var al = Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s");
            var logo = new Dictionary<string, string> { ["DiffuseSampler"] = "isn_mhc_logo" };

            // foyer: two lift doors in the core wall, the company name above them, plants
            foreach (double dx in new[] { -2.2, 2.2 })
            {
                Blk(FOY, al, dx - 1.0, 14.1, 0, dx + 1.0, 14.18, 2.7, false);
                Blk(FOY, st.top, dx - 1.15, 14.1, 2.7, dx + 1.15, 14.22, 2.85, false);
                Blk(FOY, st.top, dx + 1.25, 14.1, 1.1, dx + 1.4, 14.16, 1.4, false);    // call button panel
            }
            Rect(F(FOY).Get("fhlight", logo), 1.2, 14.12, 3.0, -2.4, 0, 0, 0, 0, 1.2, 1, 1, 0, 0, 1, 1, CLit);
            m.Ent("apa_mp_h_acc_plant_tall_01", -4.3, 21.3, 0, 0, FOY); m.Ent("apa_mp_h_acc_plant_tall_01", 4.3, 21.3, 0, 0, FOY);
            m.Ent("apa_mp_h_acc_rugwooll_03", 0, 18.2, 0.01, 90, FOY);

            // reception: the desk facing the lifts, the logo wall behind it
            Blk(REC, st.wood, -3.2, 26.0, 0, 3.2, 26.6, 1.05); Blk(REC, st.top, -3.35, 25.9, 1.05, 3.35, 27.0, 1.1, false);
            Blk(REC, st.wood, -3.2, 26.6, 0, -2.6, 28.2, 0.76); Blk(REC, st.top, -3.3, 26.6, 0.76, 3.3, 27.4, 0.8, false);
            Blk(REC, st.wood, -3.5, 31.6, 0, 6.5, 31.9, OH - 0.3, false);
            Rect(F(REC).Get("fhlight", logo), -2.5, 31.58, 1.4, 5.0, 0, 0, 0, 0, 2.5, 1, 1, 0, 0, 1, 1, CLit);
            m.Ent("ex_prop_offchair_exec_02", 0, 27.9, 0.6, 180, REC, "office_chairs");
            m.Ent("ex_prop_monitor_01_ex", -0.6, 26.9, 0.8, 0, REC); m.Ent("ex_prop_monitor_01_ex", 0.6, 26.9, 0.8, 0, REC);
            m.Ent("prop_keyboard_01a", 0, 27.2, 0.8, 0, REC); m.Ent("prop_office_phone_tnt", 1.8, 27.1, 0.8, 20, REC);
            m.Ent("ex_mp_h_lit_lamptable_02", -2.5, 26.4, 1.1, 0, REC);
            m.Ent("ex_mp_h_off_easychair_01", 8.4, 24.0, 0, 225, REC); m.Ent("ex_mp_h_off_easychair_01", 10.4, 25.6, 0, 250, REC);
            m.Ent("ex_mp_h_tab_sidelrg_07", 10.6, 23.4, 0, 0, REC);
            m.Ent("apa_mp_h_acc_plant_tall_01", -10.8, 31.0, 0, 0, REC); m.Ent("apa_mp_h_acc_plant_tall_01", 11.2, 31.0, 0, 0, REC);

            // waiting area: sofa and armchairs round a coffee table, a TV on the core wall
            m.Ent("ex_prop_ex_tv_flat_01", -19.6, 14.2, 1.5, 0, WAI);
            Blk(WAI, st.wood, -22.6, 14.1, 0, -16.6, 14.7, 0.55);
            m.Ent("ex_mp_h_off_sofa_01", -19.6, 20.2, 0, 180, WAI);
            m.Ent("ex_mp_h_tab_coffee_05", -19.6, 17.6, 0, 0, WAI);
            m.Ent("ex_mp_h_off_easychair_01", -23.6, 17.8, 0, 270, WAI); m.Ent("ex_mp_h_off_easychair_01", -15.6, 17.8, 0, 90, WAI);
            m.Ent("apa_mp_h_acc_rugwooll_03", -19.6, 18.0, 0.01, 0, WAI);
            m.Ent("ex_mp_h_tab_sidelrg_07", -25.9, 20.8, 0, 90, WAI); m.Ent("ex_mp_h_lit_lamptable_02", -25.9, 20.8, 0.62, 0, WAI);
            m.Ent("apa_mp_h_acc_plant_tall_01", -26.3, 14.8, 0, 0, WAI); m.Ent("apa_mp_h_acc_plant_tall_01", -13.0, 15.0, 0, 0, WAI);
            m.Ent("ex_mp_h_off_sofa_003", -24.8, 28.0, 0, 270, WAI); m.Ent("ex_mp_h_tab_coffee_08", -21.8, 28.0, 0, 0, WAI);

            // the boss's office: desk facing the room with the city behind, credenza with the cash, bar, lounge, swag
            Blk(OFF, st.top, -11.4, 44.3, 0.74, -6.6, 45.7, 0.8); Blk(OFF, st.wood, -11.3, 44.4, 0, -10.5, 45.6, 0.74); Blk(OFF, st.wood, -7.5, 44.4, 0, -6.7, 45.6, 0.74);
            Blk(OFF, st.wood, -10.5, 45.5, 0.1, -7.5, 45.6, 0.74, false);
            m.Ent("ex_prop_offchair_exec_01", MhcComputerL.x, MhcComputerL.y, 0.6, 180, OFF, "office_chairs");
            m.Ent("ex_prop_offchair_exec_03", -10.2, 43.0, 0.6, 0, OFF, "office_chairs"); m.Ent("ex_prop_offchair_exec_03", -7.8, 43.0, 0.6, 0, OFF, "office_chairs");
            m.Ent("ex_prop_monitor_01_ex", -9.6, 45.05, 0.8, 0, OFF); m.Ent("ex_prop_monitor_01_ex", -8.4, 45.05, 0.8, 0, OFF);
            m.Ent("prop_keyboard_01a", -9.0, 45.4, 0.8, 0, OFF); m.Ent("prop_mouse_01", -8.3, 45.45, 0.8, 0, OFF);
            m.Ent("prop_office_phone_tnt", -7.1, 45.2, 0.8, -20, OFF); m.Ent("ex_mp_h_lit_lamptable_02", -11.0, 45.1, 0.8, 0, OFF);
            Blk(OFF, st.wood, -13.5, 48.9, 0, -4.5, 49.8, 0.78); Blk(OFF, st.top, -13.6, 48.85, 0.78, -4.4, 49.85, 0.82, false);
            // cash_set_01..10: piles grow along the credenza and onto the desk (GTA Online's office fills up with your money)
            string[] piles = { "ex_cash_roll_01", "prop_cash_pile_02", "ex_cash_pile_01", "ex_cash_pile_02", "ex_cash_scatter_01", "ex_cash_pile_006", "prop_cash_pile_01", "ex_cash_pile_01", "ex_cash_pile_02", "ex_cash_pile_006" };
            for (int k = 0; k < 10; k++)
            {
                string set = $"cash_set_{k + 1:00}";
                m.Ent(piles[k], -13.0 + k * 0.9, 49.35, 0.82, k * 23 % 40 - 20, OFF, set);
                if (k >= 4) m.Ent(k % 2 == 0 ? "ex_cash_scatter_01" : "ex_cash_roll_01", -11.0 + (k - 4) * 0.7, 44.75, 0.8, k * 31 % 60, OFF, set);
            }
            // bar on the south wall, bottles behind it (office_booze), stools
            Blk(OFF, st.wood, 0.2, 32.1, 0, 8.2, 33.0, 1.05); Blk(OFF, st.top, 0.1, 32.1, 1.05, 8.3, 33.15, 1.1, false);
            Blk(OFF, st.top, 0.2, 32.1, 1.55, 8.2, 32.45, 1.6, false); Blk(OFF, st.top, 0.2, 32.1, 2.05, 8.2, 32.45, 2.1, false);
            string[] bottles = { "prop_bottle_brandy", "prop_wine_red", "prop_tequila_bottle", "prop_cs_whiskey_bottle", "prop_champ_01b", "prop_wine_white", "prop_bottle_brandy", "prop_cs_whiskey_bottle" };
            for (int k = 0; k < 16; k++) m.Ent(bottles[k % 8], 0.6 + (k % 8) * 0.95, 32.28, k < 8 ? 1.6 : 2.1, 0, OFF, "office_booze");
            for (int k = 0; k < 4; k++) m.Ent(k % 2 == 0 ? "prop_drink_whisky" : "prop_wine_glass", 1.5 + k * 1.8, 32.75, 1.1, 0, OFF, "office_booze");
            foreach (double bx in new[] { 1.2, 3.2, 5.2, 7.2 }) m.Ent("ex_mp_h_yacht_barstool_01", bx, 33.8, 0, 180, OFF);
            // lounge by the north-west windows
            m.Ent("ex_mp_h_off_sofa_02", -24.8, 45.5, 0, 270, OFF); m.Ent("ex_mp_h_tab_coffee_08", -21.9, 45.5, 0, 0, OFF);
            m.Ent("ex_mp_h_off_easychair_01", -19.2, 47.6, 0, 120, OFF); m.Ent("ex_mp_h_off_easychair_01", -19.2, 43.4, 0, 60, OFF);
            m.Ent("apa_mp_h_acc_rugwooll_03", -22.0, 45.5, 0.01, 90, OFF);
            m.Ent("apa_mp_h_acc_plant_tall_01", -26.4, 49.4, 0, 0, OFF); m.Ent("apa_mp_h_acc_plant_tall_01", 9.0, 49.4, 0, 0, OFF);
            m.Ent("apa_mp_h_acc_plant_tall_01", -26.4, 33.0, 0, 0, OFF);
            // swag displays (warehouse special cargo), like the office's swag_* sets
            m.Ent("ex_prop_ex_console_table_01", -2.6, 32.6, 0, 0, OFF);
            m.Ent("ex_office_swag_paintings01", 4.0, 40.5, 0, 0, OFF, "swag_art");
            m.Ent("ex_office_swag_guns01", -2.6, 32.6, 0.8, 0, OFF, "swag_guns");
            m.Ent("ex_office_swag_jewelwatch", 6.6, 40.5, 0, 0, OFF, "swag_jewelwatch");
            m.Ent("ex_office_swag_electronic", 4.0, 43.0, 0, 0, OFF, "swag_electronic");
            m.Ent("ex_office_swag_furcoats", 6.6, 43.0, 0, 0, OFF, "swag_furcoats");
            // glass partition to the boardroom, with a door gap
            var glass = F(OFF).Get("fhglass", GlassTex());
            foreach (var (a, b) in new[] { (32.0, 34.6), (36.2, 50.2) })
            {
                Rect(glass, 10, a, 0, 0, b - a, 0, 0, 0, OH - 0.05, 1, 1, 0, 0, 1, 1, CLit); Rect(glass, 10, b, 0, 0, a - b, 0, 0, 0, OH - 0.05, 1, 1, 0, 0, 1, 1, CLit);
                m.Box(9.95, a, 0, 10.05, b, OH, M_CONCRETE, OFF);
            }
            Blk(OFF, al, 9.94, 34.55, 0, 10.06, 34.65, OH, false); Blk(OFF, al, 9.94, 36.15, 0, 10.06, 36.25, OH, false);

            // boardroom: long table, ten chairs, a screen on the wall
            Blk(BRD, st.top, 14.0, 40.0, 0.74, 24.0, 43.0, 0.8); Blk(BRD, st.wood, 15.0, 41.0, 0, 23.0, 42.0, 0.74);
            foreach (double cx in new[] { 15.3, 17.5, 19.7, 21.9 }) { m.Ent("ex_prop_offchair_exec_04", cx, 39.0, 0.6, 0, BRD, "office_chairs"); m.Ent("ex_prop_offchair_exec_04", cx, 44.0, 0.6, 180, BRD, "office_chairs"); }
            m.Ent("ex_prop_offchair_exec_04", 12.9, 41.5, 0.6, 270, BRD, "office_chairs"); m.Ent("ex_prop_offchair_exec_04", 25.1, 41.5, 0.6, 90, BRD, "office_chairs");
            m.Ent("ex_prop_ex_tv_flat_01", 19.0, 32.25, 1.6, 0, BRD); Blk(BRD, st.wood, 16.0, 32.1, 0, 22.0, 32.7, 0.6);
            m.Ent("apa_mp_h_acc_plant_tall_01", 27.4, 33.0, 0, 0, BRD); m.Ent("apa_mp_h_acc_plant_tall_01", 11.0, 49.4, 0, 0, BRD);

            // dressing room: wardrobes along the wall, a bench
            Blk(DRS, st.wood, 12.3, 31.1, 0, 19.7, 31.9, 2.5); Blk(DRS, st.wood, 12.3, 23.1, 0, 14.6, 23.8, 2.5);
            m.Ent("ex_mp_h_din_stool_04", 16.0, 28.0, 0, 0, DRS);
            // bedroom: double bed against the core wall, bedside tables, chest of drawers
            // king-size bed against the core wall: base, mattress, duvet, pillows, a tall headboard
            var linen = Tex("xj_iedlc_plainwalls01", "xj_iedlc_plainwalls_n", "gz_dlc_impexp_wall01_s");
            Blk(BED, st.wood, 22.6, 14.3, 0, 25.8, 16.6, 0.42);                                   // headboard end of the base
            Blk(BED, st.wood, 22.6, 14.3, 0, 25.8, 18.6, 0.38);
            Blk(BED, linen, 22.7, 14.4, 0.38, 25.7, 18.5, 0.62, false);                          // mattress
            Blk(BED, st.top, 22.65, 16.4, 0.62, 25.75, 18.55, 0.66, false);                      // folded duvet
            Blk(BED, linen, 22.9, 14.5, 0.62, 24.1, 15.0, 0.78, false); Blk(BED, linen, 24.2, 14.5, 0.62, 25.4, 15.0, 0.78, false);
            Blk(BED, st.wood, 22.3, 14.1, 0, 26.1, 14.3, 1.5);                                   // headboard
            m.Ent("apa_mp_h_bed_table_wide_12", 21.4, 14.6, 0, 0, BED); m.Ent("apa_mp_h_bed_table_wide_12", 27.0, 14.6, 0, 0, BED);
            m.Ent("apa_mp_h_bed_chestdrawer_02", 24.2, 31.4, 0, 180, BED);
            m.Ent("ex_mp_h_off_easychair_01", 26.8, 26.5, 0, 60, BED);
            // bathroom: vanity, toilet, shower
            Blk(BTH, st.top, 12.15, 15.0, 0.85, 12.8, 21.5, 0.9); Blk(BTH, st.wood, 12.15, 15.0, 0, 12.75, 21.5, 0.85);
            Rect(F(BTH).Get("fhlight", new() { ["DiffuseSampler"] = "mp_exec_simple_square" }), 12.82, 15.2, 1.3, 0, 6.0, 0, 0, 0, 1.4, 1, 1, 0, 0, 1, 1, CLit);
            m.Ent("prop_toilet_01", 19.3, 15.2, 0, 90, BTH);
            m.Ent("apa_p_mp_h_showerdoor_s", 17.0, 20.6, 0, 0, BTH);

            // framed art (Rockstar's own canvases), facing into the room along the wall normal (nx, ny)
            void Art(int room, double x, double y, double z, double nx, double ny, double w, double h, string tex)
            {
                double tx = -ny, ty = nx;   // along the wall, left to right seen from the room
                double fx = x + nx * 0.03, fy = y + ny * 0.03;
                BlockR(F(room), "stucco", st.top, Math.Min(x - tx * (w / 2 + 0.06), x + tx * (w / 2 + 0.06)) - Math.Abs(nx) * 0.0, Math.Min(y - ty * (w / 2 + 0.06), y + ty * (w / 2 + 0.06)), z - 0.06,
                       Math.Max(x - tx * (w / 2 + 0.06), x + tx * (w / 2 + 0.06)) + Math.Abs(nx) * 0.03, Math.Max(y - ty * (w / 2 + 0.06), y + ty * (w / 2 + 0.06)) + Math.Abs(ny) * 0.03, z + h + 0.06, 1, CIN);
                Rect(F(room).Get("stucco", Tex(tex, "xj_iedlc_flatnormal_n", "gz_dlc_impexp_wall01_s")), fx - tx * w / 2 + nx * 0.02, fy - ty * w / 2 + ny * 0.02, z, tx * w, ty * w, 0, 0, 0, h, 1, 1, 0, 0, 1, 1, CIN);
            }
            Art(FOY, -4.88, 18.0, 1.2, 1, 0, 1.8, 1.4, "p_h_acc_artwalll01_a_d"); Art(FOY, 4.88, 18.0, 1.2, -1, 0, 1.8, 1.4, "p_h_acc_artwalll03_a_d");
            Art(BRD, 13.8, 32.12, 1.1, 0, 1, 2.2, 1.6, "p_h_acc_artwalll02_a_d"); Art(BRD, 24.2, 32.12, 1.1, 0, 1, 2.2, 1.6, "p_h_acc_artwalll01_a_d");
            Art(BED, 24.2, 31.88, 1.4, 0, -1, 2.4, 1.5, "p_h_acc_artwalll03_a_d");
            Art(OFF, -8.0, 32.12, 1.3, 0, 1, 2.6, 1.8, "p_h_acc_artwalll02_a_d");
            Art(DRS, 12.12, 25.5, 1.2, 1, 0, 1.4, 1.1, "p_h_acc_artwalll01_a_d");
            // rugs under the boss's desk and the boardroom table
            var rug = Tex("xj_vdlcex_rug01a", "xj_iedlc_flatnormal_n", "gz_dlc_impexp_wall01_s");
            Rect(F(OFF).Get("stucco", rug), -13.2, 41.8, 0.008, 8.4, 0, 0, 0, 4.2, 0, 8.4, 4.2, 0, 0, 1, 1, CIN);
            Rect(F(BRD).Get("stucco", rug), 13.0, 38.4, 0.008, 12.0, 0, 0, 0, 6.2, 0, 12.0, 6.2, 0, 0, 1, 1, CIN);
            m.Ent("ex_prop_tv_settop_box", -19.6, 14.4, 0.55, 0, WAI); m.Ent("ex_prop_tv_settop_box", 19.0, 32.4, 0.6, 0, BRD);
            m.Ent("ex_prop_tv_settop_remote", -19.3, 17.6, 0.45, 30, WAI);

            foreach (var kv in shells) { Models.Add(kv.Value); m.Ent(kv.Value.Name, 0, 0, 0, 0, kv.Key, null, 150); }
            Mlos.Add(m);
            var o = MhcW(0, 0);
            Placements.Add(new MloPlacement { Ipl = "islaneon_mhc_office_" + codes[s], Arch = m.Name, X = o.x, Y = o.y, Z = MHC_OFFICE_Z, Yaw = MHC_H });
        }
    }

    // ---------------------------------------------------------------- the garage (two levels, same MLO)
    public const double MHCG_X0 = -24, MHCG_X1 = 24, MHCG_Y0 = -12, MHCG_Y1 = 12, MHCG_H = 5.0;
    public static readonly (double x, double y, double h)[] MhcBays = Enumerable.Range(0, 8).Select(i => (-13.5 + i * 5.0, 8.3, 180.0))
        .Concat(Enumerable.Range(0, 7).Select(i => (-13.5 + i * 5.0, -8.3, 0.0))).ToArray();
    public static (double x, double y, double h) MhcGarageSpawn = (21.6, -10.0, 90);

    static void BuildMhcGarageMlo()
    {
        var m = new Mlo { Name = "islaneon_mhc_garage_int" };
        m.Add("limbo", "", 0, 0, 0, 1, 1, 1);
        int R = m.Add("GarageRoom", "impexp_interior_01", MHCG_X0, MHCG_Y0, -0.3, MHCG_X1, MHCG_Y1, MHCG_H + 0.3);
        double X0 = MHCG_X0, X1 = MHCG_X1, Y0 = MHCG_Y0, Y1 = MHCG_Y1, H = MHCG_H;

        // shell (always): polished concrete floor with bay lines, concrete ceiling, the car lift, the stairs door
        var sh = new Model { Name = "islaneon_mhcg_shell", Txd = "islaneon_txd", Lod = 150 };
        TopR(sh, "stucco", Tex("xj_iedlc_concrete004", "xj_iedlc_flatnormal_n", "xj_iedlc_concrete004_s"), X0, Y0, X1, Y1, 0, 4, CIN);
        TopR(sh, "stucco", Tex("xj_iedlc_concrete01", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s"), X0, Y0, X1, Y1, H, 4, CIN, true);
        var paint = sh.Get("stucco", Tex("xj_iedlc_plainwalls01", "xj_iedlc_flatnormal_n", "gz_dlc_impexp_wall01_s"));
        for (int i = 0; i <= 8; i++) Rect(paint, -16 + i * 5 - 0.06, 5.6, 0.01, 0.12, 0, 0, 0, 6.0, 0, 1, 1, 0, 0, 1, 1, CIN);
        for (int i = 0; i <= 7; i++) Rect(paint, -16 + i * 5 - 0.06, -11.6, 0.01, 0.12, 0, 0, 0, 6.0, 0, 1, 1, 0, 0, 1, 1, CIN);
        Rect(paint, -16, 5.48, 0.01, 40, 0, 0, 0, 0.12, 0, 1, 1, 0, 0, 1, 1, CIN); Rect(paint, -16, -5.6, 0.01, 35, 0, 0, 0, 0.12, 0, 1, 1, 0, 0, 1, 1, CIN);
        var lift = sh.Get("stucco", Tex("isn_gar_panel", "isn_flat_n", "xj_iedlc_metal01_s"));
        Rect(lift, -23.8, -4.0, 0.02, 6.6, 0, 0, 0, 8.0, 0, 2, 2, 0, 0, -1, -1, CIN);
        var stripe = sh.Get("stucco", Tex("isn_mhc_stripes", "isn_flat_n"));
        foreach (var (ax, ay, ux, uy, vx, vy) in new[] { (-23.8, 4.0, 7.0, 0.0, 0.0, 0.4), (-23.8, -4.4, 7.0, 0.0, 0.0, 0.4), (-17.2, -4.0, 0.4, 0.0, 0.0, 8.0) })
            Rect(stripe, ax, ay, 0.02, ux, uy, 0, vx, vy, 0, 1.5, 1.5, 0, 0, -1, -1, CIN);
        var al = Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s");
        BlockR(sh, "stucco", al, -23.98, -3.4, 0, -23.9, 3.4, 4.2, 1, CIN);                  // the lift's shutter
        BlockR(sh, "stucco", al, 23.9, -11.4, 0, 23.98, -9.4, 2.4, 1, CIN);                   // door to the lobby/stairs
        Rect(sh.Get("fhlight", new() { ["DiffuseSampler"] = "isn_gar_neon_white" }), 23.88, -9.3, 2.5, 0, -2.2, 0, 0, 0, 0.12, 1, 1, 0, 0, 1, 1, CLit);
        foreach (double px in new[] { -16.0, -6.0, 4.0, 14.0 })   // structural columns between bays along the back walls
        {
            BlockR(sh, "stucco", Tex("xj_iedlc_concrete03", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s"), px - 0.35, 11.3, 0, px + 0.35, 12, H, 2, CIN);
            BlockR(sh, "stucco", Tex("xj_iedlc_concrete03", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s"), px - 0.35, -12, 0, px + 0.35, -11.3, H, 2, CIN);
            m.Box(px - 0.35, 11.3, 0, px + 0.35, 12, H, M_CONCRETE, R); m.Box(px - 0.35, -12, 0, px + 0.35, -11.3, H, M_CONCRETE, R);
        }
        Models.Add(sh); m.Ent(sh.Name, 0, 0, 0, 0, R, null, 150);
        m.Box(X0, Y0, -0.4, X1, Y1, 0, M_CONCRETE, R); m.Box(X0, Y0, H, X1, Y1, H + 0.4, M_CONCRETE, R);
        m.Box(X0 - 0.4, Y0, 0, X0, Y1, H, M_CONCRETE, R); m.Box(X1, Y0, 0, X1 + 0.4, Y1, H, M_CONCRETE, R);
        m.Box(X0, Y0 - 0.4, 0, X1, Y0, H, M_CONCRETE, R); m.Box(X0, Y1, 0, X1, Y1 + 0.4, H, M_CONCRETE, R);

        // garage_decor_01..04: the wall finish
        var decor = new[]
        {
            (Tex("xj_iedlc_concrete03", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s"), Tex("xj_iedlc_concrete02", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s")),
            (Tex("xj_iedlc_plainwalls01", "xj_iedlc_plainwalls_n", "gz_dlc_impexp_wall01_s"), Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s")),
            (Tex("xj_iedlc_concrete02", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s"), Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s")),
            (Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s")),
        };
        for (int d = 0; d < 4; d++)
        {
            var md = new Model { Name = $"islaneon_mhcg_decor_{d + 1:00}", Txd = "islaneon_txd", Lod = 150 };
            var w = md.Get("stucco", decor[d].Item1); var band = md.Get("stucco", decor[d].Item2);
            foreach (var (ax, ay, bx, by) in new[] { (X0, Y0, X1, Y0), (X1, Y0, X1, Y1), (X1, Y1, X0, Y1), (X0, Y1, X0, Y0) })
            {
                WallF(w, ax, ay, bx, by, 1.4, H, 3, 0, 0, CIN);
                WallF(band, ax, ay, bx, by, 0, 1.4, 1.4, 0, 0, CIN);
            }
            Models.Add(md); m.Ent(md.Name, 0, 0, 0, 0, R, $"garage_decor_{d + 1:00}", 150);
        }
        // lighting_option01..09: coloured light strips over the aisle and the bays, with real lights of that colour
        int[][] cols = { new[] { 240, 244, 255 }, new[] { 255, 214, 150 }, new[] { 0, 200, 255 }, new[] { 40, 90, 255 }, new[] { 150, 60, 255 }, new[] { 255, 40, 190 }, new[] { 255, 40, 40 }, new[] { 255, 140, 20 }, new[] { 40, 255, 120 } };
        for (int l = 0; l < 9; l++)
        {
            var md = new Model { Name = $"islaneon_mhcg_light_{l + 1:00}", Txd = "islaneon_txd", Lod = 150 };
            var strip = md.Get("fhlight", new() { ["DiffuseSampler"] = $"isn_mhcg_lt_{l + 1}" });
            foreach (double sy in new[] { -8.3, 0.0, 8.3 })
                Rect(strip, X0 + 1, sy + 0.18, H - 0.02, X1 - X0 - 2, 0, 0, 0, -0.36, 0, 1, 1, 0, 0, 1, 1, CLit);
            int r = (cols[l][0] + 255) / 2, g = (cols[l][1] + 255) / 2, b = (cols[l][2] + 255) / 2;   // tinted, still bright enough to see the cars
            foreach (double sy in new[] { -8.3, 0.0, 8.3 })
                for (double sx = X0 + 3; sx < X1 - 1; sx += 6) md.Lights.Add(new Light { X = sx, Y = sy, Z = H - 0.1, R = r, G = g, B = b, Intensity = 10, Falloff = 7.5, Inner = 45, Outer = 90 });
            Models.Add(md); m.Ent(md.Name, 0, 0, 0, 0, R, $"lighting_option{l + 1:00}", 150);
        }
        // numbering_style01..09 for each level: a big sign by the lift and one by the door
        for (int s = 0; s < 9; s++)
            for (int f = 1; f <= 2; f++)
            {
                var md = new Model { Name = $"islaneon_mhcg_num_{s + 1:00}_{f}", Txd = "islaneon_txd", Lod = 150 };
                var p = md.Get("stucco", Tex($"isn_mhcg_num_{s + 1}_{f}", "isn_flat_n"));
                Rect(p, X0 + 0.03, 5.8, 1.4, 0, 3.2, 0, 0, 0, 3.2, 1, 1, 0, 0, 1, 1, CIN);        // west wall, facing east
                Rect(p, X1 - 0.03, -1.0, 1.2, 0, -3.0, 0, 0, 0, 3.0, 1, 1, 0, 0, 1, 1, CIN);       // east wall, facing west
                Models.Add(md); m.Ent(md.Name, 0, 0, 0, 0, R, $"numbering_style{s + 1:00}_n{f}", 150);
            }
        // Rockstar's office garage floor is a mirror portal lying on the floor (flags 1924)
        if (Environment.GetEnvironmentVariable("ISLA_NOMIRROR") != "1") m.FloorPortal(R, 0, X0, Y0, X1, Y1, 0.005, 1924);
        Mlos.Add(m);
        var o = MhcW(0, 0);
        for (int f = 0; f < 2; f++)
            Placements.Add(new MloPlacement { Ipl = "islaneon_mhc_cargarage_" + (char)('a' + f), Arch = m.Name, X = o.x, Y = o.y, Z = MHCG_Z[f], Yaw = MHC_H });
    }
}
