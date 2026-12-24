// The inside of the Mile High Data Center (its building, garage and coordinates are in Annex.cs): lobby, server hall, operations room,
// the boss's office and the power room. Third edition (2026-12-24): the same shell as the suites (SuiteShell), lined doorways, a glass
// front between the office and the hall, and furniture that is there whatever has been bought (the entity sets add the rest).
static partial class Build
{
    static void BuildDataCenterMlo()
    {
        const string TCO = "hash_332A697E", TCF = "hash_479B125F", TCG = "impexp_interior_01";
        var m = new Mlo { Name = "islaneon_dc_int" };
        m.Add("limbo", "", 0, 0, 0, 1, 1, 1);
        var rooms = new List<ORoom>
        {
            new() { Name = "Lobby_RM", Tc = TCF, X0 = -6, Y0 = -30, X1 = 6, Y1 = -22 },
            new() { Name = "ServerHall_RM", Tc = TCG, X0 = -24, Y0 = -22, X1 = 24, Y1 = 14 },
            new() { Name = "Operations_RM", Tc = TCO, X0 = -24, Y0 = 14, X1 = -6, Y1 = 30 },
            new() { Name = "Office_RM", Tc = TCO, X0 = -6, Y0 = 14, X1 = 6, Y1 = 30 },
            new() { Name = "Power_RM", Tc = TCG, X0 = 6, Y0 = 14, X1 = 24, Y1 = 30 },
        };
        const double Low = 4.0, High = 6.0;
        const int LOB = 1, HALL = 2, OPS = 3, OFC = 4, PWR = 5;
        double Height(int room) => room == HALL ? High : Low;
        foreach (var r in rooms) r.Index = m.Add(r.Name, r.Tc, r.X0, r.Y0, -0.3, r.X1, r.Y1, Height(m.Rooms.Count) + 0.3, r.Tc2);
        var ops = new List<Opening>
        {
            new('y', -22, -2.2, 2.2, 3.0, LOB, HALL, 0),
            new('y', 14, -16.5, -12.5, 3.0, HALL, OPS, 0),
            new('y', 14, -3.5, 3.5, 3.4, HALL, OFC, 0),        // the office looks onto the hall through glass
            new('y', 14, 12.5, 16.5, 3.0, HALL, PWR, 0),
            new('x', -6, 20, 22, 2.5, OPS, OFC, 64),
            new('x', 6, 20, 22, 2.5, OFC, PWR, 64),
        };

        // ---- the looks: dark stone in the lobby, bare concrete in the hall and the power room, panels where people work
        SuiteStyle Style(string ceil, string furn, string panel, string led) => new()
        {
            Code = "dc", Stone = KM("terrazzo"), StoneT = 2.0, Accent = KM("microd"), WoodFloor = KM("oakd"), Panel = KM(panel), Upper = KM("plaster_grey"), Carpet = KM("carpetd"),
            Trim = KM("steel"), Dark = KM("black"), Ceil = new(KM(ceil)) { ["BumpSampler"] = "kit_flat_n" }, Feature = KM("ribd"), Leather = KM("linend"), Furn = KM(furn),
            Led = new() { ["DiffuseSampler"] = "kit_neon_" + led },
        };
        var tech = Style("plaster_white", "veneerd", "microd", "white");
        var raw = Style("concrete", "metald", "metalg", "white");
        var warm = Style("plaster_white", "veneerd", "veneer", "warm");
        OwnLook[m.Name] = warm;
        var tiles = Tex("isn_dc_floor", "xj_iedlc_flatnormal_n", "xj_iedlc_metal01_s");
        var styles = new Dictionary<int, SuiteStyle> { [LOB] = tech, [HALL] = raw, [OPS] = tech, [OFC] = warm, [PWR] = raw };
        var looks = new Dictionary<int, SuiteLook>
        {
            [LOB] = new() { Floor = KM("terrazzo"), FloorT = 2.0, Mode = 3, Lower = KM("microd"), LowerT = 3.5, Upper = KM("plaster_grey"), UpperT = 4 },
            [HALL] = new() { Floor = tiles, FloorT = 0.6, Mode = 0, Upper = KM("concrete"), UpperT = 4.8, Soffit = false, LightStep = 9, LightPower = 9, LightFall = 12 },
            [OPS] = new() { Floor = KM("carpetd"), FloorT = 2.0, Mode = 2, Lower = KM("microd"), LowerT = 3.5, Upper = KM("plaster_grey"), UpperT = 4 },
            [OFC] = new() { Floor = KM("oakd"), FloorT = 2.0, Mode = 2, Lower = KM("veneer"), LowerT = 1.6, Upper = KM("plaster_cream"), UpperT = 4 },
            [PWR] = new() { Floor = KM("concrete"), FloorT = 4.8, Mode = 0, Upper = KM("concrete"), UpperT = 4.8, Soffit = false, LightStep = 6, LightPower = 7, LightFall = 9 },
        };
        var shells = new Dictionary<int, Model>();
        double oldH = ShellH, oldSoffit = ShellSZ;
        foreach (var r in rooms)
        {
            var md = new Model { Name = $"islaneon_dc_{r.Index}", Txd = "islaneon_txd", Lod = 150 };
            ShellH = Height(r.Index);
            ShellSZ = ShellH - 0.42;
            SuiteShell(m, md, r, ops, looks[r.Index], styles[r.Index]);
            bool cool = r.Index is HALL or PWR;
            double step = r.Index == HALL ? 6.0 : cool ? 4.4 : 3.4, edge = cool ? 0.5 : 0.9;
            Spots(md, r.X0 + edge, r.Y0 + edge, r.X1 - edge, r.Y1 - edge, ShellH, step, cool ? 226 : 255, cool ? 238 : 238, cool ? 255 : 214, cool ? 11 : 7, cool ? 9 : 6);
            shells[r.Index] = md;
        }
        ShellH = oldH;
        ShellSZ = oldSoffit;
        AddOpenings(m, ops);
        foreach (var o in ops) Casing(shells[o.A], o, KM("black"));

        Model F(int room) => shells[room];
        void Blk(int room, string mat, double ax, double ay, double az, double bx, double by, double bz, bool coll = true)
        {
            BlockR(F(room), "stucco", KM(mat), ax, ay, az, bx, by, bz, 1.2, CIN);
            m.Blocks.Add((Math.Min(ax, bx), Math.Min(ay, by), Math.Min(az, bz), Math.Max(ax, bx), Math.Max(ay, by), Math.Max(az, bz), room));
            if (coll) m.Box(ax, ay, az, bx, by, bz, M_CONCRETE, room);
        }
        void E(string arch, double x, double y, double z, double yaw, int room, string set = null) => m.Ent(arch, x, y, z, yaw, room, set);
        void Glow(Model md, Dictionary<string, string> tex, double ax, double ay, double bx, double by, double z0, double z1, double tx, double ty) =>
            WallF(md.Get("fhlight", tex), ax, ay, bx, by, z0, z1, 1, tx, ty, CLit);
        // a pane of clear glass seen from both sides, solid
        void Pane(int room, double ax, double ay, double bx, double by, double z0, double z1)
        {
            var g = F(room).Get("fhclear");
            var tint = new[] { 255, 0, 0, 36 };
            Rect(g, ax, ay, z0, bx - ax, by - ay, 0, 0, 0, z1 - z0, 1, 1, 0, 0, 1, 1, tint);
            Rect(g, bx, by, z0, ax - bx, ay - by, 0, 0, 0, z1 - z0, 1, 1, 0, 0, 1, 1, tint);
            m.Box(Math.Min(ax, bx) - .02, Math.Min(ay, by) - .02, z0, Math.Max(ax, bx) + .02, Math.Max(ay, by) + .02, z1, M_CONCRETE, room);
        }
        // a small model of its own, for the pieces that belong to an entity set
        Model SetModel(string name)
        {
            var md = new Model { Name = "islaneon_dc_" + name, Txd = "islaneon_txd", Lod = 120 };
            Models.Add(md);
            return md;
        }
        var white = new Dictionary<string, string> { ["DiffuseSampler"] = "kit_neon_white" };

        // ================================================================ lobby
        // the street door: daylight behind two glass leaves in a black frame
        Blk(LOB, "black", -1.9, -29.92, 0, 1.9, -29.82, 2.9, false);
        foreach (double dx in new[] { -0.9, 0.9 })
        {
            Glow(F(LOB), new() { ["DiffuseSampler"] = "isn_sheer" }, dx - 0.82, -29.81, dx + 0.82, -29.81, 0.1, 2.78, 0, 0);
            Blk(LOB, "steel", dx * 0.16 - 0.02, -29.82, 0.85, dx * 0.16 + 0.02, -29.74, 1.65, false);
        }
        F(LOB).Lights.Add(new Light { X = 0, Y = -28.7, Z = 2.2, DX = 0, DY = 1, DZ = -0.3, R = 235, G = 242, B = 255, Intensity = 5, Falloff = 6, Outer = 75 });
        // the reception under the company's name, on the west wall
        Blk(LOB, "black", -5.9, -29.0, 1.3, -5.84, -24.0, 3.45, false);
        Rect(F(LOB).Get("fhlight", new() { ["DiffuseSampler"] = "isn_dc_logo" }), -5.835, -28.6, 1.4, 0, 4.2, 0, 0, 0, 1.95, 1, 1, 0, 0, 1, 1, CLit);
        // our own desk (the casino's is only registered inside the casino): a front with a stone shelf and a line of light, a work top behind it
        Blk(LOB, "ribd", -2.95, -28.5, 0.1, -2.8, -24.5, 1.06, false); Blk(LOB, "black", -2.98, -28.46, 0, -2.84, -24.54, 0.1, false);
        Blk(LOB, "marblew", -3.2, -28.56, 1.06, -2.72, -24.44, 1.1, false); Blk(LOB, "veneerd", -3.7, -28.5, 0.72, -2.95, -24.5, 0.76, false);
        foreach (double y in new[] { -28.5, -24.54 }) Blk(LOB, "ribd", -3.7, y, 0, -2.95, y + 0.04, 0.72, false);
        Rect(F(LOB).Get("fhlight", white), -2.796, -28.4, 1.0, 0, 3.8, 0, 0, 0, 0.03, 1, 1, 0, 0, 1, 1, CLit);
        m.Box(-3.7, -28.5, 0, -2.75, -24.5, 1.1, M_WOOD, LOB);
        E("ex_prop_offchair_exec_04", -4.5, -26.5, 0.6, 90, LOB);
        E("sf_prop_sf_monitor_b_02a", -3.35, -26.5, 0.76, 270, LOB);   // both screens to the receptionist (they showed him their backs)
        E("ch_prop_ch_security_monitor_01a", -3.45, -25.3, 1.1, 270, LOB, "dc_security_basic");
        // the waiting corner
        E("apa_mp_h_acc_rugwoolm_03", 3.6, -27.4, 0.005, 90, LOB);
        E("apa_mp_h_stn_chairarm_03", 5.2, -28.4, 0, 270, LOB);
        E("apa_mp_h_stn_chairarm_03", 5.2, -26.4, 0, 270, LOB);
        E("apa_mp_h_tab_sidelrg_04", 5.2, -27.4, 0, 0, LOB);
        E("ex_mp_h_acc_vase_flowers_03", 5.2, -27.4, 0.7, 0, LOB);
        E("apa_mp_h_acc_artwalll_02", 5.88, -27.4, 2.05, 270, LOB);
        E("apa_mp_h_acc_plant_tall_01", 5.3, -29.3, 0, 0, LOB);
        E("apa_mp_h_acc_plant_tall_01", -5.3, -29.3, 0, 0, LOB);
        E("apa_mp_h_acc_plant_tall_01", 5.3, -22.7, 0, 0, LOB);
        // the gates before the hall: four posts with a lit line, waist-high glass from the last ones to the walls
        double[] posts = { -2.1, -0.7, 0.7, 2.1 };
        foreach (double px in posts)
        {
            Blk(LOB, "steel", px - 0.1, -24.3, 0, px + 0.1, -23.1, 1.0);
            Blk(LOB, "black", px - 0.11, -24.31, 1.0, px + 0.11, -23.09, 1.03, false);
            TopR(F(LOB), "fhlight", white, px - 0.015, -24.2, px + 0.015, -23.2, 1.034, 1, CLit);
        }
        foreach (var (a, b) in new[] { (-5.86, -2.2), (2.2, 5.86) })
        {
            Pane(LOB, a, -23.7, b, -23.7, 0.08, 1.02);
            Blk(LOB, "steel", a, -23.73, 0, b, -23.67, 0.08, false);
            Blk(LOB, "steel", a, -23.72, 1.02, b, -23.68, 1.05, false);
        }

        // ================================================================ server hall
        // columns with a painted foot, air ducts and cable trays under the ceiling, a line round the racks
        foreach (double cx in new[] { -18.0, 18.0 })
            foreach (double cy in new[] { -16.0, -8.0, 0.0, 8.0 })
            {
                Blk(HALL, "concrete", cx - 0.3, cy - 0.3, 0, cx + 0.3, cy + 0.3, High);
                Blk(HALL, "painty", cx - 0.306, cy - 0.306, 0.1, cx + 0.306, cy + 0.306, 1.1, false);
                Blk(HALL, "black", cx - 0.31, cy - 0.31, 1.1, cx + 0.31, cy + 0.31, 1.16, false);
            }
        foreach (double dy in new[] { -19.4, 8.6 })
        {
            Blk(HALL, "metalg", -23.9, dy - 0.45, 4.75, 23.9, dy + 0.45, 5.4, false);
            for (double x = -20.4; x < 23; x += 4.08)
            {
                Blk(HALL, "steel", x - 0.03, dy - 0.47, 4.73, x + 0.03, dy + 0.47, 5.42, false);
                foreach (double s in new[] { -0.4, 0.4 }) Blk(HALL, "steel", x - 0.01, dy + s - 0.01, 5.42, x + 0.01, dy + s + 0.01, High, false);
                Blk(HALL, "black", x + 1.7, dy - 0.3, 4.72, x + 2.4, dy + 0.3, 4.75, false);   // an outlet
            }
        }
        Inlay(F(HALL), KM("painty"), -14.7, -17.9, 14.7, 3.9, 0.08);
        // the racks (xm_base_cia_server_01/02: 0.9 x 0.8 m, 2.0 / 2.57 m tall) in back-to-back pairs, 1.8 m aisles. The rows of the
        // upgrade stand there as empty frames until it is bought: their collision used to be an invisible wall
        double[] pairs = { -16.0, -12.4, -8.8, -5.2, -1.6, 2.0 };
        for (int pr = 0; pr < pairs.Length; pr++)
        {
            bool basic = pr < 3;
            string set = basic ? "dc_equipment_basic" : "dc_equipment_upgrade";
            foreach (int side in new[] { -1, 1 })
            {
                double ry = pairs[pr] + side * 0.41, front = ry + side * 0.44;
                for (int k = 0; k < 30; k++)
                {
                    bool end = k == 0 || k == 29;
                    E(end ? "xm_base_cia_server_02" : "xm_base_cia_server_01", -13.05 + k * 0.9, ry, 0, side < 0 ? 0 : 180, HALL, set);   // a rack's front is its -y: out to the aisles, backs together
                }
                m.Box(-13.55, Math.Min(ry - side * 0.4, front), 0, 13.55, Math.Max(ry - side * 0.4, front), 2.1, M_CONCRETE, HALL);
                if (basic) continue;
                for (int k = 0; k <= 10; k++)
                {
                    double x = -13.52 + k * 2.704;
                    Blk(HALL, "black", x - 0.02, front - 0.025, 0, x + 0.02, front + 0.025, 2.14, false);
                }
                foreach (var (z0, z1) in new[] { (0.03, 0.08), (2.06, 2.12) }) Blk(HALL, "black", -13.5, front - 0.015, z0, 13.5, front + 0.015, z1, false);
            }
            if (!basic)
                foreach (double x in new[] { -13.53, 13.53 })
                    foreach (var (z0, z1) in new[] { (0.02, 0.07), (2.07, 2.11) }) Blk(HALL, "black", x - 0.015, pairs[pr] - 0.85, z0, x + 0.015, pairs[pr] + 0.85, z1, false);
            var tray = SetModel($"tray_{pr}");
            BlockR(tray, "stucco", KM("steel"), -13.5, pairs[pr] - 0.25, 3.2, 13.5, pairs[pr] + 0.25, 3.28, 1, CIN);
            for (double x = -12; x < 13; x += 4)
                foreach (double s in new[] { -0.22, 0.22 }) BlockR(tray, "stucco", KM("steel"), x - 0.01, pairs[pr] + s - 0.01, 3.28, x + 0.01, pairs[pr] + s + 0.01, High, 1, CIN);
            m.Ent(tray.Name, 0, 0, 0, 0, HALL, set);
        }
        // storage arrays along the back wall, clear of its three doorways, and cooling cabinets along the side walls
        double[] arrays = { -10.7, -5.6, 5.6, 10.7, -21.4, -18.4, 18.4, 21.4 };
        for (int k = 0; k < arrays.Length; k++) E("xm_base_cia_servermed_01", arrays[k], 12.4, 0.05, 0, HALL, k < 4 ? "dc_equipment_basic" : "dc_equipment_upgrade");
        for (int k = 0; k < 6; k++)
        {
            double cy = -17.5 + k * 3.6;
            E("xm_base_cia_serversml_01", -22.9, cy, 0.025, 90, HALL);   // backs to the walls
            E("xm_base_cia_serversml_01", 22.9, cy, 0.025, 270, HALL);
        }
        // dc_lights_blue/red/green: the hall's coloured light strips (one set active)
        string[] lightSets = { "dc_lights_blue", "dc_lights_red", "dc_lights_green" };
        string[] lightTex = { "isn_gar_neon_cyan", "isn_mhcg_lt_7", "isn_mhcg_lt_9" };
        int[][] lightCol = { new[] { 120, 200, 255 }, new[] { 255, 120, 120 }, new[] { 120, 255, 160 } };
        for (int l = 0; l < 3; l++)
        {
            var md = SetModel(lightSets[l]);
            var tex = new Dictionary<string, string> { ["DiffuseSampler"] = lightTex[l] };
            foreach (double sy in new[] { -14.2, -10.6, -7.0, -3.4, 0.2 })   // over the aisles
                Rect(md.Get("fhlight", tex), -14.0, sy + 0.1, High - 0.02, 28, 0, 0, 0, -0.2, 0, 1, 1, 0, 0, 1, 1, CLit);
            foreach (var (a, b) in new[] { (-23.8, -2.4), (2.4, 23.8) }) Glow(md, tex, a, -21.85, b, -21.85, 0.14, 0.20, 0, 0);
            foreach (var (a, b) in new[] { (-23.8, -16.7), (-12.3, -3.7), (3.7, 12.3), (16.7, 23.8) }) Glow(md, tex, a, 13.85, b, 13.85, 0.14, 0.20, 0, 0);
            for (double sx = -12; sx <= 12; sx += 6)
                foreach (double sy in new[] { -12.0, 0.0 })
                    md.Lights.Add(new Light { X = sx, Y = sy, Z = High - 0.1, R = lightCol[l][0], G = lightCol[l][1], B = lightCol[l][2], Intensity = 7, Falloff = 7, Inner = 50, Outer = 90 });
            m.Ent(md.Name, 0, 0, 0, 0, HALL, lightSets[l]);
        }

        // ================================================================ operations: the wall of screens, desks (staff)
        Blk(OPS, "black", -22.7, 29.76, 1.0, -7.3, 29.9, 3.5, false);
        Rect(F(OPS).Get("fhlight", new() { ["DiffuseSampler"] = "isn_dc_screen" }), -22.5, 29.755, 1.1, 15, 0, 0, 0, 0, 2.3, 1, 1, 0, 0, 1, 1, CLit);
        foreach (double x in new[] { -18.75, -15.0, -11.25 }) Blk(OPS, "black", x - 0.01, 29.745, 1.1, x + 0.01, 29.76, 3.4, false);
        Blk(OPS, "metald", -22.7, 29.35, 0, -7.3, 29.9, 0.72);
        Fronts(F(OPS), tech, 'S', 29.35, -22.7, -7.3, 0.09, 0.7, 14, 1, KM("metald"));
        Blk(OPS, "veneerd", -22.75, 29.3, 0.72, -7.25, 29.9, 0.76, false);
        (double x, double y, bool upg)[] desks = { (-20.5, 21.0, false), (-15.5, 21.0, false), (-10.5, 21.0, false), (-20.5, 25.5, true), (-15.5, 25.5, true), (-10.5, 25.5, true) };
        foreach (var (dx, dy, upg) in desks)
        {
            string set = upg ? "dc_staff_upgrade" : "dc_staff_basic";
            E("reh_prop_reh_desk_comp_01a", dx, dy, 0, 0, OPS, set);
            if (!upg) m.Box(dx - 1.15, dy - 0.75, 0, dx + 1.15, dy + 0.75, 0.8, M_WOOD, OPS);   // (the upgrade's own collision will do: a box here is an invisible wall before it)
            E("ex_prop_offchair_exec_04", dx, dy - 1.3, 0.6, 180, OPS, set);
        }
        E("ex_prop_ex_tv_flat_01", -6.1, 26.5, 1.6, 270, OPS, "dc_staff_upgrade");
        // always there: a table to plan at, files, plants
        E("hei_heist_din_table_07", -20.6, 16.6, 0, 90, OPS);
        E("ex_prop_offchair_exec_02", -21.7, 16.6, 0.6, 90, OPS);
        E("ex_prop_offchair_exec_02", -19.5, 16.6, 0.6, 270, OPS);
        for (int k = 0; k < 3; k++) E("dnxprops_furniture_bookshelflarge01_c", -23.62, 21.0 + k * 1.51, 0, 90, OPS);
        E("apa_mp_h_acc_artwalll_01", -23.88, 26.8, 2.0, 90, OPS);
        E("apa_mp_h_acc_plant_tall_01", -23.3, 28.7, 0, 0, OPS);
        E("apa_mp_h_acc_plant_tall_01", -23.3, 14.7, 0, 0, OPS);
        E("apa_mp_h_acc_plant_tall_01", -6.7, 28.7, 0, 0, OPS);
        E("apa_mp_h_str_sideboardl_09", -9.6, 14.6, 0, 180, OPS);
        E("ex_mp_h_acc_coffeemachine_01", -10.2, 14.6, 0.9, 180, OPS);
        E("ex_mp_h_acc_fruitbowl_02", -8.8, 14.6, 0.9, 0, OPS);
        E("ex_mp_h_acc_artwallm_03", -9.6, 14.12, 2.1, 180, OPS);

        // ================================================================ the office, behind glass
        foreach (var (a, b) in new[] { (-3.5, -0.95), (0.95, 3.5) })
        {
            Pane(OFC, a, 14.0, b, 14.0, 0.06, 2.6);
            Blk(OFC, "black", a, 13.96, 0, b, 14.04, 0.06, false);
            double mid = (a + b) / 2;
            Blk(OFC, "black", mid - 0.025, 13.965, 0.06, mid + 0.025, 14.035, 2.6, false);
        }
        foreach (double x in new[] { -0.95, 0.95 }) Blk(OFC, "black", x - 0.03, 13.95, 0, x + 0.03, 14.05, 2.6);
        Blk(OFC, "black", -3.5, 13.95, 2.6, 3.5, 14.05, 2.68, false);
        Pane(OFC, -3.5, 14.0, 3.5, 14.0, 2.68, 3.4);
        // the boss's desk facing the hall, the terminal
        E("tr_prop_tr_officedesk_01a", 0, 26.3, 0, 180, OFC);   // the Auto Shop office desk, monitors facing the chair
        m.Box(-1.25, 25.7, 0, 1.25, 26.9, 0.8, M_WOOD, OFC);
        E("ex_prop_offchair_exec_01", DcTerminalL.x, DcTerminalL.y, 0.6, 0, OFC);   // at the desk, which is south of it
        E("hei_heist_acc_rugwooll_01", 0, 26.0, 0.005, 90, OFC);
        Blk(OFC, "veneerd", -2.6, 29.3, 0, 2.6, 29.9, 0.75);
        Fronts(F(OFC), warm, 'S', 29.3, -2.6, 2.6, 0.09, 0.73, 6);
        Blk(OFC, "marbled", -2.65, 29.25, 0.75, 2.65, 29.9, 0.79, false);
        E("apa_mp_h_acc_artwalll_03", 0, 29.88, 1.95, 0, OFC);
        E("apa_mp_h_lit_lamptable_17", -2.1, 29.55, 0.79, 0, OFC);
        E("ex_mp_h_acc_dec_sculpt_02", 2.0, 29.55, 0.79, 0, OFC);
        E("apa_mp_h_acc_plant_tall_01", -5.3, 29.2, 0, 0, OFC);
        E("apa_mp_h_acc_plant_tall_01", 5.2, 29.3, 0, 0, OFC);
        for (int k = 0; k < 3; k++) E("dnxprops_furniture_bookshelflarge01_c", 5.62, 24.2 + k * 1.51, 0, 270, OFC);
        // a corner to sit in, a chest under a picture
        E("hei_heist_acc_rugwooll_02", -2.9, 18.0, 0.005, 0, OFC);
        E("ex_mp_h_off_sofa_01", -4.6, 18.0, 0, 90, OFC);
        E("apa_mp_h_yacht_coffee_table_01", -3.0, 18.0, 0, 90, OFC);
        E("ex_mp_h_acc_vase_flowers_04", -3.0, 18.0, 0.48, 0, OFC);
        E("apa_mp_h_stn_chairarm_25", -1.4, 17.1, 0, 270, OFC);
        E("apa_mp_h_stn_chairarm_25", -1.4, 18.9, 0, 270, OFC);
        E("apa_mp_h_lit_floorlamp_17", -5.3, 15.6, 0, 0, OFC);
        E("apa_mp_h_acc_artwallm_02", -5.88, 18.0, 1.95, 90, OFC);
        E("apa_mp_h_bed_chestdrawer_02", -5.7, 24.6, 0.6, 90, OFC);
        E("apa_mp_h_acc_artwallm_04", -5.88, 24.6, 2.1, 90, OFC);
        E("ex_mp_h_acc_box_trinket_01", -5.6, 24.2, 1.2, 80, OFC);
        E("apa_mp_h_str_sideboardl_11", 5.5, 17.4, 0, 270, OFC);
        E("apa_mp_h_acc_artwalll_02", 5.88, 17.4, 2.1, 270, OFC);
        E("apa_mp_h_acc_drink_tray_02", 5.5, 16.8, 0.9, 270, OFC);

        // ================================================================ power and supplies
        // two generators on their pads with an exhaust to the ceiling, battery cabinets clear of the office's door
        foreach (double gy in new[] { 19.4, 24.2 })
        {
            Blk(PWR, "microd", 21.2, gy - 1.75, 0, 23.5, gy + 1.9, 0.12);
            Inlay(F(PWR), KM("painty"), 20.9, gy - 2.05, 23.8, gy + 2.2, 0.08);
            E("prop_generator_04", 22.4, gy, 0.12, 0, PWR);
            m.Box(21.65, gy - 1.5, 0, 23.2, gy + 1.65, 2.3, M_CONCRETE, PWR);
            Blk(PWR, "metalg", 22.2, gy - 0.2, 2.3, 22.6, gy + 0.2, Low, false);
            Blk(PWR, "steel", 22.17, gy - 0.23, 3.2, 22.63, gy + 0.23, 3.26, false);
        }
        foreach (double by in new[] { 15.75, 17.7, 23.6, 25.55, 27.5 }) E("xm_base_cia_serversml_01", 7.1, by, 0.025, 90, PWR);
        Blk(PWR, "steel", 6.4, 14.9, 3.1, 6.9, 29.9, 3.18, false);   // the cable tray over them
        for (double y = 16; y < 30; y += 3.4) Blk(PWR, "steel", 6.64, y - 0.01, 3.18, 6.66, y + 0.01, Low, false);
        // the supplies along the back wall, the product (stored data) in three rows, shoulder to shoulder, every front free (each stood against the back of the next)
        for (int k = 0; k < 5; k++)
        {
            E("prop_boxpile_07d", 9.4 + k * 3.12, 29.0, 0, 0, PWR, $"dc_supplies_{k + 1:00}");
            for (int j = 0; j < 3; j++) E("reh_prop_reh_serversml_01a", 12.2 + k * 1.2, 18.0 + j * 3.4, 0.025, 0, PWR, $"dc_product_{k + 1:00}");
        }
        for (int j = 0; j < 3; j++) Inlay(F(PWR), KM("painty"), 11.45, 16.85 + j * 3.4, 17.75, 19.15 + j * 3.4, 0.06);   // where they go

        // the security upgrade: cameras in the corners of the hall and the lobby
        foreach (var (cx, cy, yaw, room) in new[] { (-23.71, -21.71, 135.0, HALL), (23.71, -21.71, 225.0, HALL), (-23.71, 13.71, 45.0, HALL), (23.71, 13.71, 315.0, HALL), (5.71, -22.29, 315.0, LOB) })
            E("prop_cctv_cam_01a", cx, cy, room == HALL ? 5.2 : 3.0, yaw, room, "dc_security_upgrade");

        FinishInterior(m, shells);
        Mlos.Add(m);
        var o0 = MhcW(DC_U, DC_V);
        Placements.Add(new MloPlacement { Ipl = "islaneon_dc_datacenter", Arch = m.Name, X = o0.x, Y = o0.y, Z = DC_Z, Yaw = MHC_H });
    }
}
