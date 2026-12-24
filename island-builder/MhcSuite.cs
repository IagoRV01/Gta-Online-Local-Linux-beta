// The Mile High Club's executive suite: our own interior on the 243 m floor (no Rockstar office), built the way Rockstar
// builds GTA Online's offices and penthouses:
//  - one MLO archetype per look (islaneon_mhc_suite_s01/s02/s03, IPLs islaneon_mhc_office_s01..s03, swapped by Gori
//    Online's "Office Style" like ex_dt1_02_office_01a/01b/01c), rooms with Rockstar's office timecycles, portals between
//    the rooms and out to the city through floor-to-ceiling glass;
//  - the shell detailed like Rockstar's: stone or wood floors with brass inlays, skirting, wainscot and chair rails or
//    full-height panelling with brass reveals, door casings, dropped soffits with LED coves and downlights, a coffered
//    ceiling in the boss's office, black window mullions;
//  - furniture from the game (Executive/Apartment/Heist/Casino DLCs) and from DNX Generic Props (installed as its own
//    dlcpack, referenced by name), plus our own built pieces (reception desk, bar, boss's desk, boardroom table);
//  - Rockstar's entity set names: office_chairs, office_booze, cash_set_01..10 (Gori Online fills the office with your
//    money like GTA Online's) and swag_* displays.
// The look: classic luxury (marble, walnut/wenge, leather, brass) in a modern glass skyscraper.
// Interior frame = the tower frame (x across, y along the tower), z = 0 on the floor.
static partial class Build
{
    class SuiteStyle
    {
        public string Code;
        public Dictionary<string, string> Stone, Accent, WoodFloor, Panel, Upper, Carpet, Trim, Dark, Ceil, Feature, Leather, Furn, Led;
        public double StoneT, PanelT = 2.0, UpperT = 1.6;
    }
    class SuiteLook { public Dictionary<string, string> Floor, Lower, Upper; public double FloorT, LowerT = 2.0, UpperT = 1.6; public int Mode; public bool Soffit = true;
        public double LightStep = 3.6, LightPower = 5.5, LightFall = 6.5; }
    const double SUITE_SZ = 3.95;   // soffit underside (ceiling OH = 4.4)
    // the room height SuiteShell builds (lower in the houses of CustomApts.cs): ceiling and soffit underside
    static double ShellH = OH, ShellSZ = SUITE_SZ;

    static List<SuiteStyle> SuiteStyles() => Renew(SuiteStyles0());
    static List<SuiteStyle> SuiteStyles0()
    {
        var flat = "xj_iedlc_flatnormal_n";
        var brass = Tex("p_gold2", flat, "xj_iedlc_metal01_s");
        var black = Tex("nk_vw_pent_black_01_ab", flat, "nk_vw_pent_black_gloss_01_s");
        var plaster = Tex("nk_vw_pent_plaster_white_01_ab", "nk_vw_pent_plaster_white_01_n", "nk_vw_pent_plaster_white_01_s");
        var carpet = Tex("xj_v_greynew01_d", "nk_vw_pent_velvet_carpet_01_n", "nk_vw_pent_velvet_carpet_01_s");   // the penthouse velvet reads white under the office timecycle
        var wenge = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s");
        var chevron = Tex("nk_wv_pent_chevron_wood_02_ab", "nk_wv_pent_chevron_wood_02_n", "nk_wv_pent_chevron_wood_02_s");
        var groove = Tex("nk_vw_pent_wood_groove_01_ab", "nk_vw_pent_wood_groove_01_n", "nk_vw_pent_wood_groove_01_s");
        var leather = Tex("nk_vw_pent_leather_panel_01_ab", "nk_vw_pent_leather_panel_01_n", "nk_vw_pent_leather_panel_01_s");
        var paper = Tex("nk_vw_pent_wallpaper_ab", "nk_vw_pent_wallpaper_n", "nk_vw_pent_wallpaper_s");
        var walnut = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s");
        var warm = new Dictionary<string, string> { ["DiffuseSampler"] = "p_gold2" };
        return new()
        {
            // Skyline Noir: black marble, wenge panelling, patterned silk walls, brass
            new() { Code = "s01", Stone = Tex("nk_vw_pent_tile_marble_01_ab", "nk_vw_pent_tile_marble_01_n", "nk_vw_pent_tile_marble_01_s"), StoneT = 2.4,
                    Accent = Tex("dlc19_xj_marble_02", flat, "nk_vw_pent_marble_01_s"), WoodFloor = chevron, Panel = wenge, Upper = paper, Carpet = carpet,
                    Trim = brass, Dark = black, Ceil = plaster, Feature = groove, Leather = leather, Furn = wenge, Led = warm },
            // Skyline Ivory: white marble, pale leather panels, plaster, brass and wenge furniture
            new() { Code = "s02", Stone = Tex("dlc19_xj_marble_07", flat, "nk_vw_pent_marble_01_s"), StoneT = 3.0,
                    Accent = Tex("dlc19_xj_marble_01", flat, "nk_vw_pent_marble_01_s"), WoodFloor = Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"),
                    Panel = leather, Upper = plaster, Carpet = carpet, Trim = brass, Dark = black, Ceil = plaster,
                    Feature = Tex("nk_vw_pent_metal_panel_ab", "nk_vw_pent_metal_panel_n", "nk_vw_pent_metal_panel_s"), Leather = leather, Furn = wenge,
                    Led = new() { ["DiffuseSampler"] = "isn_gar_neon_white" } },
            // Heritage Walnut: travertine, walnut panelling, black granite, brass
            new() { Code = "s03", Stone = Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "nk_vw_pent_marble_01_s"), StoneT = 2.0,
                    Accent = Tex("xj_vdlcex1_granite01", flat, "xj_vdlcex1_granite01_s"), WoodFloor = chevron, Panel = walnut, Upper = paper, Carpet = carpet,
                    Trim = brass, Dark = black, Ceil = plaster, Feature = groove, Leather = leather, Furn = walnut, Led = warm },
            // Skyline Graphite: black granite, walnut floors, brushed metal panels, leather feature walls, white light
            new() { Code = "s04", Stone = Tex("xj_vdlcex1_granite01", flat, "xj_vdlcex1_granite01_s"), StoneT = 2.4,
                    Accent = Tex("nk_vw_pent_tile_marble_01_ab", "nk_vw_pent_tile_marble_01_n", "nk_vw_pent_tile_marble_01_s"), WoodFloor = walnut,
                    Panel = Tex("nk_vw_pent_metal_panel_ab", "nk_vw_pent_metal_panel_n", "nk_vw_pent_metal_panel_s"), Upper = plaster, Carpet = carpet,
                    Trim = Tex("xj_iedlc_metal01", "xj_iedlc_metal01_n", "xj_iedlc_metal01_s"), Dark = black, Ceil = plaster, Feature = leather, Leather = leather,
                    Furn = walnut, Led = new() { ["DiffuseSampler"] = "isn_gar_neon_white" } },
            // Riviera (Hawick Gardens, the Sky Penthouse): white marble, pale oak, travertine, plaster, brass
            new() { Code = "s05", Stone = Tex("dlc19_xj_marble_07", flat, "nk_vw_pent_marble_01_s"), StoneT = 3.0,
                    Accent = Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "nk_vw_pent_marble_01_s"), WoodFloor = Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"),
                    Panel = groove, Upper = plaster, Carpet = carpet, Trim = brass, Dark = black, Ceil = plaster, Feature = Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "nk_vw_pent_marble_01_s"),
                    Leather = leather, Furn = Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), Led = warm },
        };
    }

    // brass (or black) casings round a doorway: two jambs and a head, deeper than the wall
    static void Casing(Model md, Opening o, Dictionary<string, string> tex)
    {
        const double J = 0.096, D = 0.158;   // proud of the fluted panels (0.045 out from the wall's finish)
        if (o.Axis == 'y')
        {
            BlockR(md, "stucco", tex, o.From - J, o.At - D, 0, o.From, o.At + D, o.H + J, 1, CIN);
            BlockR(md, "stucco", tex, o.To, o.At - D, 0, o.To + J, o.At + D, o.H + J, 1, CIN);
            BlockR(md, "stucco", tex, o.From, o.At - D, o.H, o.To, o.At + D, o.H + J, 1, CIN);
        }
        else
        {
            BlockR(md, "stucco", tex, o.At - D, o.From - J, 0, o.At + D, o.From, o.H + J, 1, CIN);
            BlockR(md, "stucco", tex, o.At - D, o.To, 0, o.At + D, o.To + J, o.H + J, 1, CIN);
            BlockR(md, "stucco", tex, o.At - D, o.From, o.H, o.At + D, o.To, o.H + J, 1, CIN);
        }
    }
    // a brass inlay frame in the floor
    static void Inlay(Model md, Dictionary<string, string> tex, double x0, double y0, double x1, double y1, double w = 0.06, double z = 0.004)
    {
        TopR(md, "stucco", tex, x0, y0, x1, y0 + w, z, 1, CIN); TopR(md, "stucco", tex, x0, y1 - w, x1, y1, z, 1, CIN);
        TopR(md, "stucco", tex, x0, y0 + w, x0 + w, y1 - w, z, 1, CIN); TopR(md, "stucco", tex, x1 - w, y0 + w, x1, y1 - w, z, 1, CIN);
    }

    // ---------------------------------------------------------------- the suite
    public static readonly string[] SUITE_CODES = { "s01", "s02", "s03" };
    static void BuildMhcSuite()
    {
        const string TC = "hash_332A697E", TCF = "hash_479B125F", TCB = "hash_776CC474";   // Rockstar's office / foyer / bathroom timecycles
        foreach (var st in SuiteStyles())
        {
            var m = new Mlo { Name = "islaneon_mhc_suite_" + st.Code };
            m.Add("limbo", "", 0, 0, 0, 1, 1, 1);
            var rooms = new List<ORoom>
            {
                new() { Name = "Foyer_RM", Tc = TCF, X0 = -5, Y0 = 14, X1 = 5, Y1 = 21 },
                new() { Name = "Reception_RM", Tc = TC, X0 = -12, Y0 = 21, X1 = 12, Y1 = 30 },
                new() { Name = "Lounge_RM", Tc = TC, X0 = -27.2, Y0 = 14, X1 = -12, Y1 = 36, Win = "W" },
                new() { Name = "Gallery_RM", Tc = TC, X0 = -12, Y0 = 30, X1 = 28.2, Y1 = 36, Win = "E" },
                new() { Name = "Office_FRONT_RM", Tc = TC, X0 = -27.2, Y0 = 36, X1 = 6, Y1 = 50.2, Win = "WN" },
                new() { Name = "Boardroom_RM", Tc = TC, X0 = 6, Y0 = 36, X1 = 28.2, Y1 = 50.2, Win = "NE" },
                new() { Name = "Bedroom_RM", Tc = TC, X0 = 18, Y0 = 14, X1 = 28.2, Y1 = 30, Win = "E" },
                new() { Name = "Dressing_RM", Tc = TC, X0 = 12, Y0 = 23, X1 = 18, Y1 = 30 },
                new() { Name = "bathroom_RM", Tc = TC, Tc2 = TCB, X0 = 12, Y0 = 14, X1 = 18, Y1 = 23 },
            };
            foreach (var r in rooms) r.Index = m.Add(r.Name, r.Tc, r.X0, r.Y0, -0.3, r.X1, r.Y1, OH + 0.3, r.Tc2);
            int FOY = 1, REC = 2, LNG = 3, GAL = 4, OFF = 5, BRD = 6, BED = 7, DRS = 8, BTH = 9;
            var ops = new List<Opening>
            {
                new('y', 21, -3.5, 3.5, 3.4, FOY, REC, 0),          // lift foyer -> reception
                new('x', -12, 22.5, 27.5, 3.4, REC, LNG, 0),        // reception -> lounge & bar
                new('y', 30, -11.2, -8.0, 3.0, REC, GAL, 0),        // reception -> gallery, either side of the logo wall
                new('y', 30, 8.0, 11.2, 3.0, REC, GAL, 0),
                new('y', 36, -5.0, -2.0, 3.0, GAL, OFF, 0),         // gallery -> the boss's office (double doors)
                new('y', 36, 9.0, 12.0, 3.0, GAL, BRD, 0),          // gallery -> boardroom
                new('y', 36, -15.0, -13.0, 2.8, LNG, OFF, 0),       // lounge -> office
                new('y', 30, 19.0, 21.0, 2.8, GAL, BED, 0),         // gallery -> bedroom
                new('x', 18, 25.0, 27.5, 2.8, DRS, BED, 0),         // bedroom -> dressing room
                new('y', 23, 14.0, 16.0, 2.6, BTH, DRS, 0),         // dressing room -> bathroom
            };
            var looks = new Dictionary<int, SuiteLook>
            {
                [FOY] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6 },
                [REC] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 1, Lower = st.Panel, Upper = st.Upper },
                [LNG] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
                [GAL] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 1, Lower = st.Panel, Upper = st.Upper },
                [OFF] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
                [BRD] = new() { Floor = st.Carpet, FloorT = 3.0, Mode = 1, Lower = st.Panel, Upper = st.Upper },
                [BED] = new() { Floor = st.Carpet, FloorT = 3.0, Mode = 1, Lower = st.Leather, Upper = st.Upper },
                [DRS] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
                [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6, Soffit = false },
            };
            var shells = new Dictionary<int, Model>();
            foreach (var r in rooms)
            {
                var md = new Model { Name = $"islaneon_mhcs_{st.Code}_{r.Index}", Txd = "islaneon_txd", Lod = 150 };
                SuiteShell(m, md, r, ops, looks[r.Index], st);
                shells[r.Index] = md;
            }
            AddOpenings(m, ops);
            foreach (var o in ops) Casing(shells[o.A], o, o.H > 3.3 || (o.A == GAL && o.B == OFF) ? st.Trim : st.Dark);   // brass for the grand openings, black for the private doors
            // the building core either side of the foyer (lift shafts, risers)
            m.Box(-12, 14, 0, -5, 21, OH, M_CONCRETE, FOY); m.Box(5, 14, 0, 12, 21, OH, M_CONCRETE, FOY);

            Model F(int room) => shells[room];
            void Blk(int room, Dictionary<string, string> tex, double ax, double ay, double az, double bx, double by, double bz, bool coll = true)
            {
                BlockR(F(room), "stucco", tex, ax, ay, az, bx, by, bz, 1.2, CIN);
                m.Blocks.Add((Math.Min(ax, bx), Math.Min(ay, by), Math.Min(az, bz), Math.Max(ax, bx), Math.Max(ay, by), Math.Max(az, bz), room));
                if (coll) m.Box(ax, ay, az, bx, by, bz, M_WOOD, room);
            }
            void Glow(int room, Dictionary<string, string> tex, double ax, double ay, double bx, double by, double z0, double z1, double tx, double ty) =>
                WallF(F(room).Get("fhlight", tex), ax, ay, bx, by, z0, z1, 1, tx, ty, CLit);
            void E(string arch, double x, double y, double z, double yaw, int room, string set = null) => m.Ent(arch, x, y, z, yaw, room, set);
            void Pend(string arch, double x, double y, int room) => m.Ent(arch, x, y, OH, 0, room);
            void Down(int room, double x0, double y0, double x1, double y1, double step) => Spots(F(room), x0, y0, x1, y1, OH, step, 255, 236, 200, 7, 6);
            var logo = new Dictionary<string, string> { ["DiffuseSampler"] = "isn_mhc_logo" };
            string[] bottles = { "prop_bottle_brandy", "prop_cs_whiskey_bottle", "prop_wine_red", "prop_tequila_bottle", "prop_champ_01b", "prop_wine_white", "ex_mp_h_acc_bottle_01", "apa_mp_h_acc_bottle_02" };

            // ======== lift foyer: veined marble walls, two lift cars behind brass doors, a marble medallion in the floor
            foreach (double dx in new[] { -2.4, 2.4 })
            {
                Blk(FOY, st.Dark, dx - 1.2, 14.1, 0, dx + 1.2, 14.2, 3.05, false);              // black surround
                Blk(FOY, st.Trim, dx - 0.95, 14.2, 0, dx + 0.95, 14.24, 2.7, false);            // brass doors
                Blk(FOY, st.Dark, dx - 0.008, 14.24, 0, dx + 0.008, 14.246, 2.7, false);        // the doors' seam
                Glow(FOY, st.Led, dx - 0.35, 14.205, dx + 0.35, 14.205, 2.82, 2.92, dx, 20);    // floor indicator
            }
            Blk(FOY, st.Trim, -0.11, 14.1, 1.05, 0.11, 14.14, 1.45, false);                     // call panel
            Glow(FOY, st.Led, -0.05, 14.145, 0.05, 14.145, 1.2, 1.3, 0, 20);
            TopR(F(FOY), "stucco", st.Accent, -2.4, 15.6, 2.4, 19.6, 0.002, 2.4, CIN);
            Inlay(F(FOY), st.Trim, -2.46, 15.54, 2.46, 19.66); Inlay(F(FOY), st.Trim, -4.5, 14.6, 4.5, 20.6, 0.05);
            foreach (var (wx, yaw) in new[] { (-4.9, 90.0), (4.9, 270.0) })
            {
                double ix = wx + Math.Sign(-wx) * 0.33;
                E("ex_prop_ex_console_table_01", ix, 17.6, 0, yaw, FOY);
                E("apa_mp_h_acc_vase_flowers_02", ix, 17.6, 1.0, 0, FOY);
                E("ex_mp_h_acc_dec_sculpt_02", ix, 18.3, 1.0, yaw, FOY);
                E("apa_mp_h_acc_artwallm_02", wx, 17.6, 1.95, yaw, FOY);
            }
            E("apa_mp_h_acc_plant_tall_01", -4.3, 20.3, 0, 0, FOY); E("apa_mp_h_acc_plant_tall_01", 4.3, 20.3, 0, 0, FOY);
            Pend("apa_mp_h_lit_lightpendant_05b", 0, 17.6, FOY);
            Down(FOY, -4.4, 14.6, 4.4, 20.4, 3.0);

            // ======== reception: the desk facing the lifts, the backlit company name on a ribbed wood wall behind it
            Blk(REC, st.Feature, -6.4, 29.62, 0, 6.4, 29.9, SUITE_SZ, false);
            Blk(REC, st.Trim, -6.5, 29.6, 0, -6.4, 29.9, SUITE_SZ, false); Blk(REC, st.Trim, 6.4, 29.6, 0, 6.5, 29.9, SUITE_SZ, false);
            Rect(F(REC).Get("fhlight", logo), -2.4, 29.595, 1.45, 4.8, 0, 0, 0, 0, 2.4, 1, 1, 0, 0, 1, 1, CLit);   // the logo once, stretched (not tiled)
            Glow(REC, st.Led, -6.4, 29.6, 6.4, 29.6, 0.02, 0.06, 0, 21);
            Blk(REC, st.Accent, -3.2, 25.6, 0, 3.2, 26.1, 1.08, false);                       // front, marble
            Blk(REC, st.Trim, -3.21, 25.58, 0.88, 3.21, 25.6, 0.94, false);                    // brass band
            Glow(REC, st.Led, -3.2, 25.57, 3.2, 25.57, 0.03, 0.07, 0, 22);                     // toe-kick glow
            Blk(REC, st.Accent, -3.3, 25.5, 1.08, 3.3, 26.25, 1.13, false);                    // counter
            Blk(REC, st.Furn, -3.2, 26.1, 0.72, 3.2, 27.0, 0.76, false);                       // work top
            Blk(REC, st.Furn, -3.2, 26.1, 0, -2.9, 27.0, 0.72, false); Blk(REC, st.Furn, 2.9, 26.1, 0, 3.2, 27.0, 0.72, false);
            m.Box(-3.3, 25.5, 0, 3.3, 27.0, 1.13, M_WOOD, REC);
            E("ex_prop_offchair_exec_02", 0, 27.75, 0.6, 0, REC, "office_chairs");
            E("ex_prop_monitor_01_ex", -0.55, 26.55, 0.76, 180, REC); E("ex_prop_monitor_01_ex", 0.55, 26.55, 0.76, 180, REC);
            E("prop_keyboard_01a", 0, 26.85, 0.76, 180, REC); E("prop_office_phone_tnt", 1.7, 26.6, 0.76, 200, REC);
            E("apa_mp_h_acc_vase_flowers_04", -2.5, 25.85, 1.13, 0, REC);
            E("dnxprops_home_deskorganizer02_a", -1.7, 26.5, 0.76, 180, REC);
            foreach (double px in new[] { -2.0, 0.0, 2.0 }) Pend("hei_heist_lit_lightpendant_02", px, 25.9, REC);
            // waiting area (east)
            E("hei_heist_stn_sofa3seat_02", 11.35, 25.0, 0, 270, REC);
            E("apa_mp_h_tab_coffee_07", 9.4, 25.0, 0, 0, REC);
            E("apa_mp_h_stn_chairarm_25", 9.4, 22.6, 0, 180, REC); E("apa_mp_h_stn_chairarm_25", 9.4, 27.4, 0, 0, REC);
            E("hei_heist_acc_rugwooll_02", 9.8, 25.0, 0.005, 0, REC);
            E("apa_mp_h_lit_floorlamp_17", 11.3, 22.0, 0, 0, REC); E("ex_mp_h_acc_fruitbowl_02", 9.4, 25.0, 0.45, 0, REC);
            // west: a statue on a marble plinth, plants beside the logo wall
            Blk(REC, st.Accent, -9.05, 23.25, 0, -7.95, 24.35, 0.3); Blk(REC, st.Trim, -9.08, 23.22, 0.3, -7.92, 24.38, 0.32, false);
            E("vw_prop_casino_art_statue_01a", -8.5, 23.8, 0.32, 200, REC);
            E("apa_mp_h_acc_plant_tall_01", -7.2, 29.0, 0, 0, REC); E("apa_mp_h_acc_plant_tall_01", 7.2, 29.0, 0, 0, REC);
            Inlay(F(REC), st.Trim, -11.4, 21.6, 11.4, 29.4, 0.05);
            Down(REC, -11.3, 21.7, 11.3, 29.3, 3.2);

            // ======== lounge and bar (west windows)
            // back bar: cabinet, a glowing onyx panel, glass shelves of bottles (office_booze)
            Blk(LNG, st.Furn, -25.5, 14.1, 0, -16.5, 14.65, 0.95); Blk(LNG, st.Accent, -25.55, 14.1, 0.95, -16.45, 14.7, 1.0, false);
            Blk(LNG, st.Accent, -24.3, 14.1, 1.0, -17.7, 14.16, 2.9, false);                   // stone behind the bottles, a line of light under every shelf (it was hidden behind the panelling)
            foreach (double gz in new[] { 1.57, 2.17, 2.84 }) Glow(LNG, st.Led, -24.2, 14.165, -17.8, 14.165, gz - 0.05, gz, -21, 20);
            foreach (double sz in new[] { 1.6, 2.2 }) Blk(LNG, st.Dark, -24.2, 14.1, sz - 0.03, -17.8, 14.45, sz, false);
            for (int k = 0; k < 11; k++)
            {
                E(bottles[k % 8], -23.9 + k * 0.55, 14.3, 1.6, 0, LNG, "office_booze");
                E(bottles[(k + 3) % 8], -23.7 + k * 0.55, 14.3, 2.2, 0, LNG, "office_booze");
                if (k % 2 == 0) E(bottles[(k + 5) % 8], -24.6 + k * 0.8, 14.38, 1.0, 0, LNG, "office_booze");
            }
            // bar counter, stools
            Blk(LNG, st.Accent, -24.0, 16.9, 0, -18.0, 17.5, 1.05, false);
            Blk(LNG, st.Trim, -24.01, 17.5, 0.86, -17.99, 17.52, 0.92, false);
            Glow(LNG, st.Led, -24.0, 17.53, -18.0, 17.53, 0.03, 0.07, -21, 22);
            Blk(LNG, st.Accent, -24.1, 16.8, 1.05, -17.9, 17.7, 1.1, false);
            m.Box(-24.1, 16.8, 0, -17.9, 17.7, 1.1, M_WOOD, LNG);
            foreach (double bx in new[] { -23.1, -21.7, -20.3, -18.9 }) E("apa_mp_h_yacht_barstool_01", bx, 18.3, 0, 0, LNG);
            E("prop_drink_whisky", -22.4, 17.2, 1.1, 0, LNG, "office_booze"); E("prop_wine_glass", -19.6, 17.25, 1.1, 0, LNG, "office_booze");
            E("ex_prop_ashtray_luxe_02", -21.0, 17.2, 1.1, 0, LNG);
            foreach (double px in new[] { -23.0, -21.0, -19.0 }) Pend("hei_heist_lit_lightpendant_01", px, 17.2, LNG);
            E("apa_mp_h_acc_plant_tall_01", -26.5, 14.9, 0, 0, LNG);
            // conversation group
            E("hei_heist_stn_sofa3seat_02", -20.5, 22.3, 0, 180, LNG); E("hei_heist_stn_sofa3seat_02", -20.5, 28.0, 0, 0, LNG);
            E("apa_mp_h_yacht_coffee_table_02", -20.5, 25.15, 0, 0, LNG);
            E("apa_mp_h_stn_chairarm_25", -24.1, 25.15, 0, 90, LNG); E("apa_mp_h_stn_chairarm_25", -16.9, 25.15, 0, 270, LNG);
            E("hei_heist_acc_rugwooll_01", -20.5, 25.15, 0.005, 90, LNG);
            E("apa_mp_h_tab_sidesml_02", -22.6, 22.3, 0, 0, LNG); E("apa_mp_h_tab_sidesml_02", -18.4, 22.3, 0, 0, LNG);
            E("apa_mp_h_lit_lamptable_21", -22.6, 22.3, 0.45, 0, LNG); E("apa_mp_h_lit_lamptable_21", -18.4, 22.3, 0.45, 0, LNG);
            E("ex_mp_h_acc_vase_flowers_03", -20.5, 25.15, 0.48, 0, LNG);
            // the TV corner
            E("apa_mp_h_yacht_sofa_01", -20.5, 31.0, 0, 180, LNG);
            E("apa_mp_h_tab_coffee_05", -20.5, 32.9, 0, 0, LNG);
            Blk(LNG, st.Furn, -23.0, 35.35, 0, -18.0, 35.9, 0.48); Blk(LNG, st.Accent, -23.05, 35.3, 0.48, -17.95, 35.9, 0.52, false);
            E("ex_prop_ex_tv_flat_01", -20.5, 35.76, 1.25, 0, LNG); E("ex_prop_tv_settop_box", -19.5, 35.6, 0.52, 0, LNG);
            E("ex_prop_tv_settop_remote", -20.2, 32.9, 0.45, 30, LNG);
            E("apa_mp_h_lit_floorlamp_10", -24.0, 35.3, 0, 0, LNG); E("apa_mp_h_acc_plant_tall_01", -26.5, 35.2, 0, 0, LNG);
            E("apa_mp_h_acc_artwalll_02", -12.11, 18.4, 2.1, 270, LNG); E("apa_mp_h_acc_artwallm_03", -12.11, 31.6, 2.0, 270, LNG);
            Down(LNG, -26.6, 14.8, -12.8, 35.2, 3.4);

            // ======== gallery (the corridor): art, sculptures flanking the boss's doors, benches
            E("apa_mp_h_acc_artwalll_03", -4.0, 30.11, 1.95, 180, GAL); E("apa_mp_h_acc_artwalll_01", 4.0, 30.11, 1.95, 180, GAL);
            E("ex_mp_h_acc_artwallm_04", 15.0, 30.11, 1.95, 180, GAL); E("apa_mp_h_acc_artwallm_04", 24.5, 30.11, 1.95, 180, GAL);
            E("apa_mp_h_acc_artwalll_02", -9.0, 35.89, 1.95, 0, GAL); E("ex_mp_h_acc_artwallm_03", 3.5, 35.89, 1.95, 0, GAL);
            E("apa_mp_h_acc_artwalll_03", 19.0, 35.89, 1.95, 0, GAL); E("ex_mp_h_acc_artwallm_02", 24.6, 35.89, 1.95, 0, GAL);
            E("apa_mp_h_acc_artwallm_04", -11.89, 33.0, 1.95, 90, GAL);
            E("hei_heist_stn_benchshort", -4.0, 31.0, 0, 180, GAL); E("hei_heist_stn_benchshort", 4.0, 31.0, 0, 180, GAL);
            foreach (double px in new[] { -5.85, -1.15 })
            {
                Blk(GAL, st.Accent, px - 0.3, 35.3, 0, px + 0.3, 35.9, 0.95); Blk(GAL, st.Trim, px - 0.32, 35.28, 0.95, px + 0.32, 35.9, 0.97, false);
                E("vw_prop_casino_art_sculpture_02a", px, 35.6, 0.97, 180, GAL);
            }
            E("apa_mp_h_acc_plant_tall_01", 27.4, 30.8, 0, 0, GAL); E("apa_mp_h_acc_plant_tall_01", 27.4, 35.2, 0, 0, GAL);
            E("apa_mp_h_yacht_armchair_01", 25.8, 33.0, 0, 90, GAL);
            Inlay(F(GAL), st.Trim, -11.4, 30.6, 27.6, 35.4, 0.05);
            Down(GAL, -11.4, 30.6, 27.6, 35.4, 3.2);

            // ======== the boss's office: a coffered ceiling, the desk with the city behind it, a wall of books, a lounge
            for (double cyb = 38.4; cyb < 50; cyb += 2.4) Blk(OFF, st.Ceil, -26.6, cyb - 0.11, OH - 0.28, 5.3, cyb + 0.11, OH, false);
            for (double cxb = -24.6; cxb < 5.5; cxb += 2.4) Blk(OFF, st.Ceil, cxb - 0.11, 36.7, OH - 0.28, cxb + 0.11, 49.9, OH, false);
            for (double cxb = -25.8; cxb < 5.5; cxb += 4.8) for (double cyb = 39.6; cyb < 50; cyb += 4.8)
            {
                F(OFF).Lights.Add(new Light { X = cxb, Y = cyb, Z = OH - 0.05, Intensity = 8, Falloff = 6.5 });
                Rect(F(OFF).Get("fhlight", new() { ["DiffuseSampler"] = "mp_exec_spot_ceiling_warm" }), cxb - 0.22, cyb + 0.22, OH - 0.01, 0.44, 0, 0, 0, -0.44, 0, 1, 1, 0, 0, 1, 1, CLit);
            }
            // the desk: wood pedestals, a modesty panel, marble top with a brass edge
            Blk(OFF, st.Furn, -10.0, 45.6, 0, -9.3, 46.6, 0.72, false); Blk(OFF, st.Furn, -7.5, 45.6, 0, -6.8, 46.6, 0.72, false);
            Blk(OFF, st.Furn, -9.3, 45.6, 0.2, -7.5, 45.68, 0.72, false);
            Blk(OFF, st.Trim, -10.12, 45.48, 0.7, -6.68, 46.72, 0.72, false);
            Blk(OFF, st.Accent, -10.1, 45.5, 0.72, -6.7, 46.7, 0.78, false);
            m.Box(-10.1, 45.5, 0, -6.7, 46.7, 0.78, M_WOOD, OFF);
            E("ex_prop_offchair_exec_01", MhcSuiteChair.x, MhcSuiteChair.y, 0.6, 0, OFF, "office_chairs");
            E("ex_prop_monitor_01_ex", -9.0, 45.95, 0.78, 180, OFF); E("ex_prop_monitor_01_ex", -7.8, 45.95, 0.78, 180, OFF);
            E("prop_keyboard_01a", -8.4, 46.42, 0.78, 180, OFF); E("prop_mouse_01", -7.85, 46.45, 0.78, 180, OFF);
            E("apa_mp_h_lit_lamptable_02", -9.75, 46.35, 0.78, 180, OFF); E("prop_office_phone_tnt", -7.05, 46.3, 0.78, 160, OFF);
            E("dnxprops_home_deskorganizer02_c", -9.65, 45.75, 0.78, 180, OFF); E("ex_prop_ashtray_luxe_02", -7.15, 45.8, 0.78, 0, OFF);
            E("apa_mp_h_stn_chairarm_03", -9.4, 43.9, 0, 180, OFF); E("apa_mp_h_stn_chairarm_03", -7.4, 43.9, 0, 180, OFF);
            E("hei_heist_acc_rughidel_01", -8.4, 45.0, 0.005, 90, OFF);
            // credenza against the glass behind the chair; the money piles up on it, then on the floor (cash_set_01..10)
            Blk(OFF, st.Furn, -11.6, 49.35, 0, -5.2, 49.95, 0.75); Blk(OFF, st.Accent, -11.65, 49.3, 0.75, -5.15, 50.0, 0.79, false);
            string[] piles = { "ex_cash_roll_01", "ex_cash_pile_01", "ex_cash_roll_01", "ex_cash_pile_01", "ex_cash_roll_01", "ex_cash_pile_01" };   // (a scatter is 3 m wide: it went through the glass)
            for (int k = 0; k < 6; k++) E(piles[k], -11.0 + k * 1.05, 49.65, 0.79, k * 23 % 40 - 20, OFF, $"cash_set_{k + 1:00}");
            E("ex_cash_pile_02", -13.0, 47.4, 0, 15, OFF, "cash_set_07"); E("ex_cash_pile_02", -3.8, 47.6, 0, -10, OFF, "cash_set_08");
            E("ex_cash_pile_006", -13.0, 49.1, 0, 0, OFF, "cash_set_09"); E("ex_cash_pile_8", -3.8, 49.3, 0, 0, OFF, "cash_set_10");
            // the library wall (DNX bookcases) toward the boardroom, a brass cornice over it
            string[] cases = { "dnxprops_furniture_bookshelflarge01_a", "dnxprops_furniture_bookshelflarge01_b", "dnxprops_furniture_bookshelflarge01_c" };
            for (int k = 0; k < 8; k++) E(cases[2], 5.64, 37.55 + k * 1.5, 0, 270, OFF);
            Blk(OFF, st.Furn, 5.40, 36.72, 2.105, 5.9, 48.88, 2.2, false); Blk(OFF, st.Trim, 5.38, 36.70, 2.2, 5.9, 48.9, 2.23, false);
            Blk(OFF, st.Furn, 5.40, 36.72, 0, 5.9, 36.79, 2.105, false); Blk(OFF, st.Furn, 5.40, 48.81, 0, 5.9, 48.88, 2.105, false);
            m.Box(5.5, 36.8, 0, 5.9, 48.8, 2.2, M_WOOD, OFF);
            // swag displays on marble plinths (the warehouses' special cargo, like GTA Online's office)
            var swag = new (double x, string a1, string s1, string a2, string s2)[]
            {
                (-11.6, "ex_office_swag_jewelwatch2", "swag_jewelwatch", "ex_office_swag_gem01", "swag_gems"),
                (-9.4, "ex_office_swag_electronic2", "swag_electronic", "ex_office_swag_silver", "swag_silver"),
                (-7.2, "ex_office_swag_ivory2", "swag_ivory", "ex_office_swag_med3", "swag_med"),
                (0.6, "ex_office_swag_booze_cigs", "swag_booze_cigs", "ex_office_swag_drugstatue2", "swag_drugstatue"),
                (2.8, "ex_office_swag_guns01", "swag_guns", "ex_office_swag_pills1", "swag_pills"),
            };
            foreach (var s in swag)
            {
                Blk(OFF, st.Accent, s.x - 0.7, 36.1, 0, s.x + 0.7, 36.8, 0.85); Blk(OFF, st.Trim, s.x - 0.72, 36.1, 0.85, s.x + 0.72, 36.82, 0.87, false);
                E(s.a1, s.x - 0.4, 36.45, 0.87, 180, OFF, s.s1); E(s.a2, s.x + 0.45, 36.45, 0.87, 180, OFF, s.s2);
                E("ex_mp_h_acc_dec_sculpt_03", s.x + 0.02, 36.72, 0.87, 180, OFF);   // a piece that is always there, behind the swag
            }
            E("ex_office_swag_paintings01", -0.9, 36.45, 0, 180, OFF, "swag_art"); E("ex_office_swag_furcoats", 4.6, 36.6, 0.48, 180, OFF, "swag_furcoats");
            // drinks cabinet (office_booze), art above
            Blk(OFF, st.Furn, -26.6, 36.1, 0, -23.6, 36.7, 1.0); Blk(OFF, st.Accent, -26.65, 36.1, 1.0, -23.55, 36.75, 1.04, false);
            E("apa_mp_h_acc_drink_tray_02", -25.1, 36.42, 1.04, 0, OFF, "office_booze");
            foreach (var (bx, k) in new[] { (-26.2, 0), (-25.8, 1), (-24.3, 4), (-23.95, 2) }) E(bottles[k], bx, 36.4, 1.04, 0, OFF, "office_booze");
            E("apa_mp_h_acc_artwallm_02", -25.1, 36.11, 2.5, 180, OFF);
            // lounge by the corner windows
            E("hei_heist_stn_sofa3seat_02", -21.0, 39.0, 0, 180, OFF);
            E("apa_mp_h_yacht_coffee_table_01", -21.0, 41.0, 0, 0, OFF);
            E("apa_mp_h_stn_chairarm_25", -22.2, 43.0, 0, 0, OFF); E("apa_mp_h_stn_chairarm_25", -19.8, 43.0, 0, 0, OFF);
            E("hei_heist_acc_rugwooll_02", -21.0, 41.0, 0.005, 90, OFF);
            E("apa_mp_h_tab_sidesml_02", -23.1, 39.0, 0, 0, OFF); E("apa_mp_h_lit_lamptable_21", -23.1, 39.0, 0.45, 0, OFF);
            E("apa_mp_h_lit_floorlamp_17", -18.7, 38.6, 0, 0, OFF); E("ex_mp_h_acc_box_trinket_01", -21.2, 41.0, 0.48, 20, OFF);
            E("apa_mp_h_acc_plant_tall_01", -26.5, 49.5, 0, 0, OFF); E("apa_mp_h_acc_plant_tall_01", 5.2, 49.5, 0, 0, OFF);
            E("ex_mp_h_acc_plant_palm_01", -15.0, 49.2, 0, 0, OFF);
            E("vw_prop_casino_art_statue_01a", -17.5, 49.3, 0, 180, OFF);

            // ======== boardroom: an 8 m marble table, twelve chairs, the screen wall, a sideboard
            Blk(BRD, st.Furn, 14.6, 42.9, 0, 16.0, 43.9, 0.72, false); Blk(BRD, st.Furn, 19.2, 42.9, 0, 20.6, 43.9, 0.72, false);
            Blk(BRD, st.Trim, 13.58, 42.28, 0.72, 21.62, 44.52, 0.74, false);
            Blk(BRD, st.Accent, 13.6, 42.3, 0.74, 21.6, 44.5, 0.79, false);
            m.Box(13.6, 42.3, 0, 21.6, 44.5, 0.79, M_WOOD, BRD);
            for (int k = 0; k < 6; k++)
            {
                double px = 14.2 + k * 1.36;
                E("ex_prop_offchair_exec_02", px, 41.55, 0.6, 180, BRD, "office_chairs");
                E("ex_prop_offchair_exec_02", px, 45.25, 0.6, 0, BRD, "office_chairs");
            }
            E("ex_prop_offchair_exec_04", 12.7, 43.4, 0.6, 90, BRD, "office_chairs"); E("ex_prop_offchair_exec_04", 22.5, 43.4, 0.6, 270, BRD, "office_chairs");
            foreach (double px in new[] { 15.0, 17.6, 20.2 }) Pend("apa_mp_h_lit_lightpendant_05", px, 43.4, BRD);
            Blk(BRD, st.Feature, 6.1, 39.6, 0, 6.35, 47.2, SUITE_SZ, false);
            Blk(BRD, st.Trim, 6.1, 39.5, 0, 6.37, 39.6, SUITE_SZ, false); Blk(BRD, st.Trim, 6.1, 47.2, 0, 6.37, 47.3, SUITE_SZ, false);
            Blk(BRD, st.Furn, 6.35, 41.6, 0, 6.85, 45.2, 0.5); Blk(BRD, st.Accent, 6.35, 41.55, 0.5, 6.9, 45.25, 0.54, false);
            E("ex_prop_ex_tv_flat_01", 6.47, 43.4, 1.15, 90, BRD); E("ex_prop_tv_settop_box", 6.6, 44.5, 0.54, 90, BRD);
            Blk(BRD, st.Furn, 14.0, 36.1, 0, 20.0, 36.65, 0.85); Blk(BRD, st.Accent, 13.95, 36.1, 0.85, 20.05, 36.7, 0.89, false);
            E("ex_mp_h_acc_coffeemachine_01", 14.8, 36.38, 0.89, 180, BRD); E("ex_mp_h_acc_vase_flowers_04", 17.6, 36.4, 0.89, 180, BRD);
            E("ex_mp_h_acc_fruitbowl_02", 19.2, 36.4, 0.89, 0, BRD); E("apa_mp_h_acc_artwallm_03", 17.0, 36.11, 2.45, 180, BRD);
            E("apa_mp_h_acc_plant_tall_01", 27.4, 49.4, 0, 0, BRD); E("apa_mp_h_acc_plant_tall_01", 27.4, 36.9, 0, 0, BRD);
            E("apa_mp_h_acc_plant_tall_01", 7.0, 49.4, 0, 0, BRD); E("vw_prop_casino_art_statue_02a", 25.4, 37.3, 0, 200, BRD);
            // a lounge by the east windows and a pair of armchairs by the north ones
            E("apa_mp_h_acc_rugwooll_04", 25.3, 43.4, 0.005, 0, BRD); E("apa_mp_h_yacht_coffee_table_01", 25.3, 43.4, 0, 0, BRD);
            E("hei_heist_stn_sofa3seat_02", 25.3, 41.4, 0, 180, BRD); E("hei_heist_stn_sofa3seat_02", 25.3, 45.4, 0, 0, BRD);
            E("ex_mp_h_acc_box_trinket_01", 25.0, 43.4, 0.48, 15, BRD); E("apa_mp_h_lit_floorlamp_17", 27.4, 46.6, 0, 0, BRD);
            E("apa_mp_h_stn_chairarm_25", 10.2, 48.6, 0, 0, BRD); E("apa_mp_h_stn_chairarm_25", 12.9, 48.6, 0, 0, BRD);
            E("apa_mp_h_tab_sidelrg_04", 11.55, 48.8, 0, 0, BRD); E("ex_mp_h_acc_vase_flowers_03", 11.55, 48.8, 0.7, 0, BRD);
            E("ex_mp_h_acc_plant_palm_01", 17.6, 49.0, 0, 0, BRD); E("ex_mp_h_acc_plant_palm_01", 22.4, 49.0, 0, 40, BRD);
            Down(BRD, 6.8, 36.8, 27.6, 49.6, 3.6);

            // ======== bedroom: a king bed facing the windows, a leather headboard wall, a reading corner
            Blk(BED, st.Leather, 18.1, 17.0, 0.25, 18.2, 22.0, 2.6, false);
            Blk(BED, st.Trim, 18.1, 16.92, 0.25, 18.22, 17.0, 2.68, false); Blk(BED, st.Trim, 18.1, 22.0, 0.25, 18.22, 22.08, 2.68, false);
            Blk(BED, st.Trim, 18.1, 17.0, 2.6, 18.22, 22.0, 2.68, false);
            E("apa_mp_h_bed_wide_05", 18.25, 19.5, 0, 90, BED);
            E("apa_mp_h_tab_sidesml_02", 18.55, 17.6, 0, 90, BED); E("apa_mp_h_tab_sidesml_02", 18.55, 21.4, 0, 90, BED);
            E("apa_mp_h_lit_lamptablenight_16", 18.55, 17.6, 0.45, 0, BED); E("apa_mp_h_lit_lamptablenight_16", 18.55, 21.4, 0.45, 0, BED);
            E("apa_mp_h_acc_rugwoolm_03", 20.6, 19.5, 0.005, 90, BED); E("hei_heist_stn_benchshort", 21.45, 19.5, 0, 90, BED);
            E("apa_mp_h_bed_chestdrawer_02", 24.0, 14.12, 0.6, 180, BED); E("apa_mp_h_acc_artwallm_03", 24.0, 14.11, 2.2, 180, BED);
            E("ex_mp_h_acc_candles_01", 23.4, 14.45, 1.2, 0, BED);
            E("apa_mp_h_stn_chairarm_23", 26.6, 23.4, 0, 180, BED); E("apa_mp_h_stn_chairarm_23", 26.6, 26.6, 0, 0, BED);
            E("apa_mp_h_tab_sidelrg_04", 26.6, 25.0, 0, 0, BED); E("apa_mp_h_lit_floorlamp_17", 27.5, 28.9, 0, 0, BED);
            E("apa_mp_h_acc_plant_tall_01", 27.4, 14.9, 0, 0, BED);
            // the sitting area gets a sofa, a table and a rug; a daybed looks out of the window; a chest under a picture by the door
            E("apa_mp_h_acc_rugwooll_04", 25.4, 25.0, 0.005, 0, BED); E("hei_heist_stn_sofa2seat_02", 23.7, 25.0, 0, 90, BED);
            E("apa_mp_h_yacht_coffee_table_01", 25.15, 25.0, 0, 90, BED); E("ex_mp_h_acc_vase_flowers_03", 25.15, 25.0, 0.48, 0, BED);
            E("apa_mp_h_stn_sofa_daybed_01", 27.2, 18.6, 0, 0, BED);
            E("apa_mp_h_bed_chestdrawer_02", 24.4, 29.88, 0.6, 0, BED); E("apa_mp_h_acc_artwallm_04", 24.4, 29.89, 2.1, 0, BED);
            Pend("apa_mp_h_lit_lightpendant_02_3", 22.0, 19.5, BED);
            Down(BED, 18.8, 14.8, 27.6, 29.4, 3.4);

            // ======== dressing room: DNX wardrobes, an island, a full mirror
            for (int k = 0; k < 3; k++) E("dnxprops_furniture_wardrobelarge01_" + "abc"[k], 12.46, 24.2 + k * 2.0, 0, 90, DRS);
            E("dnxprops_furniture_wardrobesmall01_a", 17.54, 23.75, 0, 270, DRS);
            E("dnxprops_furniture_wardrobedrawer01_a", 17.52, 28.75, 0, 270, DRS);
            Blk(DRS, st.Furn, 14.4, 25.7, 0, 15.8, 27.3, 0.86); Blk(DRS, st.Accent, 14.35, 25.65, 0.86, 15.85, 27.35, 0.9, false);
            E("ex_mp_h_acc_box_trinket_01", 14.8, 26.2, 0.9, 30, DRS); E("ex_office_swag_jewelwatch3", 15.2, 26.9, 0.9, 0, DRS);
            E("dnxprops_home_mirror02_a", 15.0, 29.88, 1.45, 0, DRS);
            Pend("apa_mp_h_lit_lightpendant_02_3", 15.1, 26.5, DRS);
            Down(DRS, 12.8, 23.7, 17.2, 29.3, 2.4);

            // ======== bathroom: marble, a walk-in shower, a bath, twin basins
            E("dnxprops_furniture_shower03_a", 12.95, 14.55, 0, 180, BTH);
            E("dnxprops_furniture_bathtub02_a", 16.95, 15.05, 0, 180, BTH);
            E("dnxprops_furniture_toilet01_a", 17.53, 19.6, 0, 270, BTH); E("dnxprops_home_toiletbrush01_a", 17.75, 20.25, 0, 0, BTH);
            foreach (double sy in new[] { 18.6, 20.1 })
            {
                E("dnxprops_furniture_bathroomsink01_a", 12.32, sy, 0, 90, BTH);
                E("dnxprops_home_mirror03_a", 12.12, sy, 1.65, 90, BTH);
            }
            E("dnxprops_home_liquidsoap01_a", 12.32, 18.98, 0.97, 0, BTH);
            E("apa_mp_h_acc_rugwoolm_02", 15.0, 18.6, 0.005, 0, BTH); E("apa_mp_h_stn_sofa_daybed_02", 15.4, 21.3, 0, 90, BTH); E("apa_mp_h_stn_chairstool_12", 14.8, 15.6, 0, 0, BTH);
            E("apa_mp_h_acc_plant_tall_01", 17.4, 22.3, 0, 0, BTH); E("apa_mp_h_acc_plant_tall_01", 14.6, 14.6, 0, 0, BTH);
            Spots(F(BTH), 12.6, 14.6, 17.4, 22.4, OH, 2.4, 255, 240, 220, 7, 6);

            FinishInterior(m, shells);
            Mlos.Add(m);
            var o0 = MhcW(0, 0);
            Placements.Add(new MloPlacement { Ipl = "islaneon_mhc_office_" + st.Code, Arch = m.Name, X = o0.x, Y = o0.y, Z = MHC_OFFICE_Z, Yaw = MHC_H });
        }
    }
    // arrival in the lift foyer (facing the reception) and the boss's chair (facing the desk): tower frame, heading relative to MHC_H
    public static (double x, double y, double h) MhcSuiteSpawn = (0, 15.9, 0), MhcSuiteChair = (-8.4, 47.35, 180);
}
