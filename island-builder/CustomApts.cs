// Our own apartment interiors, designed from scratch and built the way Rockstar builds GTA Online's (see Mlo.cs and
// MhcSuite.cs): one MLO archetype per look, rooms with Rockstar's apartment timecycles, portals between the rooms and out
// through the glass, the shell detailed per room (floors, panelling, soffits with LED coves, downlights, casings), our own
// built pieces (kitchen island, bar, consoles) and furniture from the game and DNX Generic Props.
// They replace the Rockstar clones in Apartments.cs placement by placement (AptPlace.Kind "loft_<style>" etc.); Gori Online
// gets each one's entry spot and front-door exit area through apartments_data.h.
// Interior frame: x across, y "north" (into the apartment from the lift), z = 0 on the floor.
static partial class Build
{
    // Rockstar's apartment timecycles (apa_int_mp_h_01: living / bedroom / bathroom, the heist planning room)
    const string TC_LIV = "hash_1A1CC69B", TC_BED = "hash_DCBB49FC", TC_BATH = "hash_E99D9B46", TC_PLAN = "hash_0D81A17A";

    // where Gori Online puts you in (spawn, heading) and the exit area at the front door (a -> b, width), interior frame
    class AptPoints { public double SpX, SpY, SpZ, SpH, AX, AY, AZ, BX, BY, BZ, W; }
    static readonly Dictionary<string, AptPoints> CustomAptPoints = new();
    // GTA Online's apartment activities, where the ped goes (interior frame, z above the floor) and the heading it faces:
    // T a seat facing the TV, C a seat, B the bed (x, y = the mattress centre, h = towards the headboard), W the wardrobe,
    // S the shower, D drinks, P the heist planning board
    record AptAct(char K, double X, double Y, double Z, double H);
    static readonly Dictionary<string, List<AptAct>> CustomAptActs = new();
    // a seat on furniture placed at yaw (its front is -y): the sitter faces the front
    static AptAct Seat(char k, double x, double y, double yaw, double z = 0.5) => new(k, x, y, z, (yaw + 180) % 360);
    // a bed placed at yaw (the pivot at the headboard, the mattress along -y)
    static AptAct BedAt(double x, double y, double yaw, double len = 2.8)
    {
        double r = yaw * Math.PI / 180, d = -len / 2;
        return new('B', x - d * Math.Sin(r), y + d * Math.Cos(r), 0.62, yaw);
    }

    // ================================================================ Skyline Loft (the downtown towers)
    // the lift foyer opens on a 18 x 16 m great room glazed on two sides (living, dining, kitchen with an island, a bar);
    // a cinema, the heist planning room, a powder room; the master bedroom glazed on two sides, a dressing room, the bathroom
    static readonly AptPoints LOFT_POINTS = new() { SpX = 0, SpY = -4.4, SpZ = 0, SpH = 0, AX = 0, AY = -5.75, AZ = -0.5, BX = 0, BY = -4.6, BZ = 2.6, W = 3.2 };
    static string BuildSkylineLoft(string style)
    {
        var st = SuiteStyles().First(s => s.Code == style);
        string name = "islaneon_loft_" + style;
        if (Mlos.Any(x => x.Name == name)) return name;
        var m = new Mlo { Name = name };
        m.Add("limbo", "", 0, 0, 0, 1, 1, 1);
        var rooms = new List<ORoom>
        {
            new() { Name = "Entry_RM", Tc = TC_LIV, X0 = -3, Y0 = -6, X1 = 3, Y1 = 2 },
            new() { Name = "Living_RM", Tc = TC_LIV, X0 = -14, Y0 = 2, X1 = 4, Y1 = 18, Win = "WN" },
            new() { Name = "Cinema_RM", Tc = TC_LIV, X0 = 3, Y0 = -6, X1 = 14, Y1 = 2, Win = "E" },
            new() { Name = "Planning_RM", Tc = TC_PLAN, X0 = -14, Y0 = -6, X1 = -6, Y1 = 2 },
            new() { Name = "Powder_RM", Tc = TC_BATH, X0 = -6, Y0 = -6, X1 = -3, Y1 = 2 },
            new() { Name = "Bedroom_RM", Tc = TC_BED, X0 = 4, Y0 = 9, X1 = 14, Y1 = 18, Win = "NE" },
            new() { Name = "Wardrobe_RM", Tc = TC_BED, X0 = 4, Y0 = 2, X1 = 9, Y1 = 9 },
            new() { Name = "Bath_RM", Tc = TC_BATH, X0 = 9, Y0 = 2, X1 = 14, Y1 = 9, Win = "E" },
        };
        foreach (var r in rooms) r.Index = m.Add(r.Name, r.Tc, r.X0, r.Y0, -0.3, r.X1, r.Y1, OH + 0.3, r.Tc2);
        int ENT = 1, LIV = 2, CIN_ = 3, PLN = 4, PWD = 5, BED = 6, WRD = 7, BTH = 8;
        var ops = new List<Opening>
        {
            new('y', 2, -2.2, 2.2, 3.4, ENT, LIV, 0),      // the foyer opens on the great room
            new('y', 2, -7.3, -6.2, 2.8, PLN, LIV, 0),     // planning room (it used to open into the powder room's wall)
            new('x', -3, -1.6, 0.2, 2.6, PWD, ENT, 0),     // powder room, off the foyer
            new('x', 3, -3.4, -1.4, 2.8, ENT, CIN_, 0),    // cinema, off the foyer
            new('x', 4, 13.8, 15.8, 2.8, LIV, BED, 0),     // master bedroom
            new('y', 9, 5.2, 7.2, 2.6, WRD, BED, 0),       // dressing room
            new('x', 9, 4.2, 6.2, 2.6, WRD, BTH, 0),       // bathroom
        };
        var looks = new Dictionary<int, SuiteLook>
        {
            [ENT] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6 },
            [LIV] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
            [CIN_] = new() { Floor = st.Carpet, FloorT = 3.0, Mode = 2, Lower = st.Leather },
            [PLN] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 1, Lower = st.Panel, Upper = st.Upper },
            [PWD] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6, Soffit = false },
            [BED] = new() { Floor = st.Carpet, FloorT = 3.0, Mode = 1, Lower = st.Leather, Upper = st.Upper },
            [WRD] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
            [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6, Soffit = false },
        };
        var shells = new Dictionary<int, Model>();
        foreach (var r in rooms)
        {
            var md = new Model { Name = $"islaneon_loft_{style}_{r.Index}", Txd = "islaneon_txd", Lod = 150 };
            SuiteShell(m, md, r, ops, looks[r.Index], st);
            shells[r.Index] = md;
        }
        AddOpenings(m, ops);
        foreach (var o in ops) Casing(shells[o.A], o, o.H > 3.3 ? st.Trim : st.Dark);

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
        string[] bottles = { "prop_bottle_brandy", "prop_cs_whiskey_bottle", "prop_wine_red", "prop_tequila_bottle", "prop_champ_01b", "prop_wine_white", "ex_mp_h_acc_bottle_01", "apa_mp_h_acc_bottle_02" };

        // ======== foyer: the private lift behind brass doors, a marble medallion, consoles with flowers
        foreach (double dx in new[] { -1.2, 1.2 })
        {
            Blk(ENT, st.Dark, dx - 1.0, -6.0, 0, dx + 1.0, -5.9, 3.05, false);
            Blk(ENT, st.Trim, dx - 0.8, -5.9, 0, dx + 0.8, -5.86, 2.7, false);
            Blk(ENT, st.Dark, dx - 0.008, -5.86, 0, dx + 0.008, -5.854, 2.7, false);
            Glow(ENT, st.Led, dx - 0.3, -5.895, dx + 0.3, -5.895, 2.82, 2.92, dx, 0);
        }
        TopR(F(ENT), "stucco", st.Accent, -1.8, -3.6, 1.8, -0.2, 0.002, 2.4, CIN);
        Inlay(F(ENT), st.Trim, -1.86, -3.66, 1.86, -0.14);
        foreach (var (wx, yaw) in new[] { (-2.9, 90.0), (2.9, 270.0) })
        {
            double ix = wx + Math.Sign(-wx) * 0.33;
            if (wx > 0) continue;   // the east wall has the cinema door
            E("ex_prop_ex_console_table_01", ix, -3.6, 0, yaw, ENT);
            E("apa_mp_h_acc_vase_flowers_02", ix, -3.6, 1.0, 0, ENT);
            E("apa_mp_h_acc_artwallm_02", wx, -3.6, 1.95, yaw, ENT);
        }
        E("apa_mp_h_acc_plant_tall_01", 2.35, 0.4, 0, 0, ENT);   // clear of the doorways
        Pend("apa_mp_h_lit_lightpendant_05b", 0, -1.9, ENT);
        Down(ENT, -2.6, -5.6, 2.6, 1.6, 2.6);

        // ======== great room. Living (west): TV wall on the south side, the sofa facing it, armchairs, a rug
        Blk(LIV, st.Feature, -13.4, 2.1, 0, -7.55, 2.32, SUITE_SZ, false);                   // ribbed feature wall
        Blk(LIV, st.Furn, -12.4, 2.32, 0, -7.6, 2.8, 0.48); Blk(LIV, st.Accent, -12.45, 2.3, 0.48, -7.55, 2.85, 0.52, false);
        Glow(LIV, st.Led, -12.4, 2.81, -7.6, 2.81, 0.03, 0.07, -10, 10);
        E("ex_prop_ex_tv_flat_01", -10.0, 2.36, 1.35, 180, LIV); E("ex_prop_tv_settop_box", -9.0, 2.6, 0.52, 180, LIV);
        E("hei_heist_stn_sofa3seat_02", -10.0, 7.4, 0, 0, LIV);
        E("apa_mp_h_yacht_coffee_table_01", -10.0, 5.3, 0, 0, LIV);
        E("apa_mp_h_stn_chairarm_25", -13.0, 5.3, 0, 90, LIV); E("apa_mp_h_stn_chairarm_25", -7.0, 5.3, 0, 270, LIV);
        E("hei_heist_acc_rugwooll_01", -10.0, 5.4, 0.005, 90, LIV);
        E("apa_mp_h_tab_sidesml_02", -12.1, 7.4, 0, 0, LIV); E("apa_mp_h_lit_lamptable_21", -12.1, 7.4, 0.45, 0, LIV);
        E("apa_mp_h_tab_sidesml_02", -7.9, 7.4, 0, 0, LIV); E("apa_mp_h_lit_lamptable_21", -7.9, 7.4, 0.45, 0, LIV);
        E("ex_prop_tv_settop_remote", -10.2, 5.3, 0.45, 30, LIV); E("ex_mp_h_acc_vase_flowers_03", -9.8, 5.3, 0.48, 0, LIV);
        E("apa_mp_h_lit_floorlamp_10", -13.3, 2.9, 0, 0, LIV);
        E("apa_mp_h_str_sideboards_01", -4.1, 2.45, 0, 180, LIV); E("apa_mp_h_acc_artwallm_03", -4.1, 2.12, 1.95, 180, LIV);   // between the planning room's door and the foyer
        E("apa_mp_h_lit_lamptable_09", -4.95, 2.45, 0.95, 180, LIV); E("ex_mp_h_acc_box_trinket_01", -3.6, 2.42, 0.95, 170, LIV);
        // reading corner in the north-west glass corner
        E("apa_mp_h_stn_chairarm_23", -12.6, 16.3, 0, 45, LIV); E("apa_mp_h_tab_sidelrg_04", -11.4, 16.9, 0, 0, LIV);
        E("apa_mp_h_lit_floorlamp_17", -13.3, 17.3, 0, 0, LIV); E("ex_mp_h_acc_plant_palm_01", -13.2, 11.8, 0, 0, LIV);
        // dining in the middle, under pendants
        E("apa_mp_h_din_table_04", -5.0, 13.6, 0, 0, LIV);
        foreach (double cx in new[] { -6.1, -5.0, -3.9 }) { E("apa_mp_h_din_chair_08", cx, 12.55, 0, 180, LIV); E("apa_mp_h_din_chair_08", cx, 14.65, 0, 0, LIV); }
        E("apa_mp_h_din_chair_08", -7.05, 13.6, 0, 90, LIV); E("apa_mp_h_din_chair_08", -2.95, 13.6, 0, 270, LIV);
        E("apa_mp_h_acc_fruitbowl_01", -5.0, 13.6, 0.8, 0, LIV);
        foreach (double px in new[] { -5.75, -4.25 }) Pend("apa_mp_h_lit_lightpendant_05", px, 13.6, LIV);   // two: three shades went into each other
        E("apa_mp_h_str_sideboardl_06", -5.0, 17.45, 0, 0, LIV);   // (the picture over it hung on the window)
        E("apa_mp_h_lit_lamptable_17", -6.0, 17.2, 1.0, 0, LIV); E("ex_mp_h_acc_dec_sculpt_02", -4.0, 17.2, 1.0, 0, LIV);
        // kitchen (east): tall units and the cooking wall on x = 4, a marble island with stools facing the dining table
        double ky = 6.6;
        foreach (var (arch, w) in new[] { ("dnxprops_furniture_kitchenfridgelarge01_a", 0.9), ("dnxprops_furniture_kitchencabinet03_a", 1.5), ("dnxprops_furniture_kitchenoven01_a", 0.9),
                                          ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchendishwasher_a", 0.6), ("dnxprops_furniture_kitchencabinet03_a", 1.5),
                                          ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchencabinet02_a", 0.6) })
        {
            E(arch, 3.53, ky + w / 2, 0, 270, LIV); ky += w;
        }
        for (double wy = 7.6; wy < 12.2; wy += 1.5) E("dnxprops_furniture_kitchencabinet07_a", 3.53, wy + 0.75, 0, 270, LIV);   // wall units
        Blk(LIV, st.Accent, 3.84, 7.5, 0.94, 3.9, 13.8, 1.5, false);                             // splashback
        E("hei_heist_kit_coffeemachine_01", 3.58, 10.2, 0.95, 270, LIV); E("prop_kettle", 3.6, 12.9, 0.95, 270, LIV); E("ex_mp_h_acc_bottle_01", 3.65, 13.55, 0.95, 270, LIV);
        // island
        Blk(LIV, st.Furn, -0.4, 9.0, 0, 1.2, 13.2, 0.88, false);
        Blk(LIV, st.Trim, -0.42, 8.98, 0.86, 1.22, 13.22, 0.9, false);
        Fronts(F(LIV), st, 'E', 1.2, 9.0, 13.2, 0.09, 0.86, 6, 2); Fronts(F(LIV), st, 'W', -0.4, 9.0, 13.2, 0.09, 0.86, 6);
        Blk(LIV, st.Accent, -0.6, 8.9, 0.9, 1.3, 13.3, 0.96);
        Glow(LIV, st.Led, -0.425, 9.0, -0.425, 13.2, 0.03, 0.07, -5, 11);
        foreach (double sy in new[] { 9.6, 10.8, 12.0 }) E("apa_mp_h_yacht_barstool_01", -1.2, sy, 0, 90, LIV);
        E("apa_mp_h_acc_vase_flowers_04", 0.4, 12.6, 0.96, 0, LIV); E("ex_mp_h_acc_fruitbowl_02", 0.5, 10.0, 0.96, 0, LIV);
        foreach (double py in new[] { 9.8, 11.1, 12.4 }) Pend("hei_heist_lit_lightpendant_02", 0.3, py, LIV);
        // bar along the south wall east of the foyer opening: a back bar of bottles, the counter
        Blk(LIV, st.Furn, 2.4, 2.1, 0, 3.9, 2.65, 0.95); Blk(LIV, st.Accent, 2.35, 2.1, 0.95, 3.9, 2.7, 1.0, false);
        for (int k = 0; k < 3; k++) E(bottles[k], 2.7 + k * 0.42, 2.4, 1.0, 0, LIV);
        Blk(LIV, st.Dark, 2.4, 2.1, 1.6, 3.9, 2.4, 1.63, false);
        for (int k = 0; k < 3; k++) E(bottles[k + 3], 2.7 + k * 0.42, 2.25, 1.63, 0, LIV);
        // art on the panelled walls, plants by the glass
        E("apa_mp_h_acc_artwallm_04", 3.88, 16.85, 1.95, 270, LIV);
        E("apa_mp_h_acc_plant_tall_01", -13.3, 9.0, 0, 0, LIV);   // (the one at 3.4 stood in the floor lamp)
        E("apa_mp_h_acc_plant_tall_01", 3.2, 17.3, 0, 0, LIV);
        Down(LIV, -13.3, 2.8, 3.3, 17.3, 3.4);

        // ======== cinema: a long sofa facing a wall of screens, an acoustic leather wall, a drinks fridge
        Blk(CIN_, st.Feature, 3.15, -5.9, 0, 3.4, -3.55, SUITE_SZ, false);                    // the ribbed wall on both sides of the door
        Blk(CIN_, st.Feature, 3.15, -1.25, 0, 3.4, 1.9, SUITE_SZ, false);
        E("apa_mp_h_yacht_sofa_01", 9.4, -0.3, 0, 0, CIN_);
        E("apa_mp_h_tab_coffee_05", 9.4, -2.3, 0, 0, CIN_);
        Blk(CIN_, st.Furn, 5.6, -5.88, 0, 13.2, -5.35, 0.45); Blk(CIN_, st.Accent, 5.55, -5.9, 0.45, 13.25, -5.3, 0.49, false);
        // one big screen in a dark frame lit from behind, a tall loudspeaker on each side (there were three screens at two heights)
        Blk(CIN_, st.Dark, 7.3, -5.9, 0.75, 11.5, -5.74, 3.05, false);
        foreach (double gx in new[] { 7.27, 11.53 }) Glow(CIN_, st.Led, gx - 0.02, -5.80, gx + 0.02, -5.80, 0.8, 3.0, gx, 0);
        Glow(CIN_, st.Led, 7.3, -5.80, 11.5, -5.80, 3.055, 3.085, 9.4, 0);
        E("ex_prop_ex_tv_flat_01", 9.4, -5.7, 1.5, 180, CIN_);
        foreach (double sx in new[] { 6.5, 12.3 })
        {
            Blk(CIN_, st.Dark, sx - 0.19, -5.85, 0.49, sx + 0.19, -5.45, 1.75, false);
            Blk(CIN_, KM("ribd"), sx - 0.17, -5.45, 0.51, sx + 0.17, -5.435, 1.73, false);
        }
        E("ex_prop_tv_settop_box", 9.4, -5.6, 0.49, 180, CIN_);
        E("hei_heist_acc_rugwooll_02", 9.4, -2.0, 0.005, 0, CIN_);
        E("apa_mp_h_lit_floorlamp_17", 13.3, -0.2, 0, 0, CIN_); E("apa_mp_h_acc_plant_tall_01", 4.05, -5.3, 0, 0, CIN_);
        E("apa_mp_h_str_sideboardl_11", 9.4, 1.55, 0, 0, CIN_); E("apa_mp_h_acc_artwalll_03", 9.4, 1.88, 2.3, 0, CIN_);   // behind the sofa: a sideboard under a picture
        E("apa_mp_h_acc_drink_tray_02", 8.6, 1.55, 0.9, 0, CIN_); E("ex_mp_h_acc_fruitbowl_02", 10.2, 1.55, 0.9, 0, CIN_);
        E("apa_mp_h_tab_sidesml_02", 6.35, -0.3, 0, 0, CIN_); E("apa_mp_h_lit_lamptable_21", 6.35, -0.3, 0.45, 0, CIN_);
        Down(CIN_, 3.6, -5.6, 13.6, 1.6, 3.2);

        // ======== planning room: a long table, the wall of screens and maps, a desk with monitors
        E("hei_heist_din_table_07", -10.0, -2.0, 0, 0, PLN);
        foreach (double cx in new[] { -10.7, -9.3 }) { E("ex_prop_offchair_exec_02", cx, -3.1, 0.6, 180, PLN); E("ex_prop_offchair_exec_02", cx, -0.9, 0.6, 0, PLN); }
        Blk(PLN, st.Dark, -13.85, -5.0, 0.9, -13.75, 1.0, 2.9, false);                         // the board
        E("ex_prop_ex_tv_flat_01", -13.62, -2.0, 1.4, 90, PLN);   // in front of the board
        E("apa_mp_h_acc_artwallm_03", -13.85, -4.3, 1.9, 90, PLN); E("apa_mp_h_acc_artwallm_04", -13.85, 0.3, 1.9, 90, PLN);
        E("dnxprops_furniture_desk07_a", -8.0, -5.55, 0, 180, PLN);
        E("ex_prop_monitor_01_ex", -8.48, -5.68, 0.78, 180, PLN); E("ex_prop_monitor_01_ex", -7.52, -5.68, 0.78, 180, PLN);
        E("prop_keyboard_01a", -8.0, -5.28, 0.78, 180, PLN); E("ex_prop_offchair_exec_01", -8.0, -4.7, 0.6, 0, PLN);
        for (int k = 0; k < 2; k++) E("dnxprops_furniture_bookshelflarge01_" + "ac"[k], -6.4, -3.1 + k * 1.51, 0, 270, PLN);   // a wall of files
        E("apa_mp_h_str_sideboardl_09", -11.6, -5.5, 0, 180, PLN); E("apa_mp_h_acc_artwalll_02", -11.6, -5.88, 2.2, 180, PLN);
        E("apa_mp_h_lit_lamptable_17", -12.7, -5.5, 0.9, 180, PLN); E("ex_mp_h_acc_dec_sculpt_02", -10.6, -5.5, 0.9, 180, PLN);
        E("apa_mp_h_stn_chairarm_03", -11.6, 1.75, 0, 0, PLN); E("apa_mp_h_stn_chairarm_03", -9.6, 1.75, 0, 0, PLN); E("apa_mp_h_tab_sidelrg_04", -10.6, 1.35, 0, 0, PLN);
        E("ex_mp_h_acc_plant_palm_01", -13.0, 1.0, 0, 0, PLN); E("ex_mp_h_acc_artwallm_03", -10.6, 1.88, 2.1, 0, PLN);
        Pend("hei_heist_lit_lightpendant_01", -10.0, -2.0, PLN);
        Down(PLN, -13.6, -5.6, -6.4, 1.6, 2.8);

        // ======== powder room
        E("dnxprops_furniture_toilet01_a", -5.5, -5.45, 0, 180, PWD); E("dnxprops_home_toiletbrush01_a", -5.75, -5.8, 0, 0, PWD);
        E("dnxprops_furniture_bathroomsink01_a", -5.65, -1.8, 0, 90, PWD); E("dnxprops_home_mirror03_a", -5.88, -1.8, 1.65, 90, PWD);
        E("dnxprops_home_liquidsoap01_a", -5.66, -1.42, 0.97, 0, PWD);
        Blk(PWD, st.Accent, -5.9, -4.42, 0, -4.35, -4.32, 2.4);                                // a stone screen before the toilet
        E("ex_prop_ex_console_table_01", -4.5, 1.55, 0, 0, PWD); E("apa_mp_h_acc_vase_flowers_02", -4.5, 1.55, 1.0, 0, PWD); E("ex_mp_h_acc_artwallm_02", -4.5, 1.88, 1.95, 0, PWD);
        E("apa_mp_h_acc_artwallm_04", -3.12, -3.6, 2.0, 270, PWD);
        Spots(F(PWD), -5.6, -5.6, -3.4, 1.6, OH, 2.0, 255, 240, 220, 6, 5);

        // ======== master bedroom: the bed against the south wall facing the glass, a bench, a lounge corner
        Blk(BED, st.Leather, 7.9, 9.1, 0.25, 13.1, 9.2, 2.6, false);
        Blk(BED, st.Trim, 7.82, 9.1, 0.25, 7.9, 9.22, 2.68, false); Blk(BED, st.Trim, 13.1, 9.1, 0.25, 13.18, 9.22, 2.68, false);
        Blk(BED, st.Trim, 7.9, 9.1, 2.6, 13.1, 9.22, 2.68, false);
        E("apa_mp_h_bed_wide_05", 10.5, 9.25, 0, 180, BED);
        E("apa_mp_h_tab_sidesml_02", 8.6, 9.55, 0, 0, BED); E("apa_mp_h_tab_sidesml_02", 12.4, 9.55, 0, 0, BED);
        E("apa_mp_h_lit_lamptablenight_16", 8.6, 9.55, 0.45, 0, BED); E("apa_mp_h_lit_lamptablenight_16", 12.4, 9.55, 0.45, 0, BED);
        E("apa_mp_h_acc_rugwoolm_03", 10.5, 12.0, 0.005, 0, BED); E("hei_heist_stn_benchshort", 10.5, 12.6, 0, 180, BED);
        E("apa_mp_h_bed_chestdrawer_02", 4.16, 11.6, 0.6, 90, BED); E("apa_mp_h_acc_artwallm_03", 4.11, 11.6, 2.2, 90, BED);
        E("apa_mp_h_acc_vase_06", 4.45, 12.2, 1.2, 0, BED); E("ex_mp_h_acc_candles_01", 4.45, 11.1, 1.2, 0, BED);
        E("apa_mp_h_stn_chairarm_23", 12.8, 16.4, 0, 315, BED); E("apa_mp_h_tab_sidelrg_04", 11.6, 17.2, 0, 0, BED);
        E("apa_mp_h_lit_floorlamp_17", 13.4, 17.4, 0, 0, BED); E("apa_mp_h_acc_plant_tall_01", 4.6, 17.4, 0, 0, BED);
        Pend("apa_mp_h_lit_lightpendant_02_3", 10.5, 11.0, BED);
        Down(BED, 4.4, 9.4, 13.6, 17.6, 3.2);

        // ======== dressing room
        for (int k = 0; k < 2; k++) E("dnxprops_furniture_wardrobelarge01_" + "ab"[k], 4.46, 3.4 + k * 2.0, 0, 90, WRD);
        E("dnxprops_furniture_wardrobesmall01_a", 8.53, 3.0, 0, 270, WRD);
        Blk(WRD, st.Furn, 6.0, 4.4, 0, 7.4, 6.6, 0.86); Blk(WRD, st.Accent, 5.95, 4.35, 0.86, 7.45, 6.65, 0.9, false);
        E("ex_mp_h_acc_box_trinket_01", 6.4, 4.9, 0.9, 30, WRD); E("ex_office_swag_jewelwatch3", 7.0, 6.0, 0.9, 0, WRD);
        E("dnxprops_home_mirror02_a", 6.5, 2.12, 1.45, 180, WRD);
        Pend("apa_mp_h_lit_lightpendant_02_3", 6.7, 5.5, WRD);
        Down(WRD, 4.4, 2.4, 8.6, 8.6, 2.2);

        // ======== bathroom: walk-in shower, a bath by the window, twin basins
        E("dnxprops_furniture_shower03_a", 10.0, 8.45, 0, 0, BTH);
        E("apa_mp_h_bathtub_01", 13.3, 5.5, 0, 0, BTH);
        E("dnxprops_furniture_toilet01_a", 9.5, 2.5, 0, 180, BTH); E("dnxprops_home_toiletbrush01_a", 9.2, 2.25, 0, 0, BTH);
        foreach (double sx in new[] { 11.0, 12.2 })
        {   // (the soap stands on the first counter)
            E("dnxprops_furniture_bathroomsink01_a", sx, 2.32, 0, 180, BTH);
            E("dnxprops_home_mirror03_a", sx, 2.12, 1.65, 180, BTH);
        }
        E("dnxprops_home_liquidsoap01_a", 11.38, 2.32, 0.97, 0, BTH); E("apa_mp_h_acc_plant_tall_01", 13.2, 8.2, 0, 0, BTH);
        Blk(BTH, st.Accent, 10.18, 2.1, 0, 10.28, 3.1, 1.3); Blk(BTH, st.Trim, 10.17, 2.1, 1.3, 10.29, 3.11, 1.315, false);   // a low wall beside the toilet
        E("apa_mp_h_stn_chairstool_12", 12.5, 4.1, 0, 90, BTH); E("ex_mp_h_acc_candles_01", 12.5, 4.1, 0.44, 0, BTH);
        E("apa_mp_h_acc_rugwools_03", 11.6, 3.7, 0.005, 90, BTH); E("ex_mp_h_acc_artwallm_04", 9.12, 7.2, 1.7, 90, BTH);
        Spots(F(BTH), 9.4, 2.4, 13.6, 8.6, OH, 2.2, 255, 240, 220, 7, 6);

        Mlos.Add(m);
        CustomAptPoints[name] = LOFT_POINTS;
        var acts = new List<AptAct>
        {
            Seat('T', -10.7, 7.25, 0), Seat('T', -10.0, 7.25, 0), Seat('T', -9.3, 7.25, 0),
            Seat('C', -12.95, 5.3, 90), Seat('C', -7.05, 5.3, 270), Seat('C', -12.6, 16.3, 45),
            Seat('C', -7.05, 13.6, 90), Seat('C', -2.95, 13.6, 270),
            Seat('T', 8.4, -0.45, 0), Seat('T', 9.4, -0.45, 0), Seat('T', 10.4, -0.45, 0),
            new('D', 3.15, 3.25, 0, 180),
            new('P', -12.6, -2.0, 0, 90),
            BedAt(10.5, 9.25, 180), Seat('C', 12.8, 16.4, 315),
            new('W', 5.4, 3.4, 0, 90),
            new('S', 10.0, 8.45, 0, 180),
        };
        foreach (double cx in new[] { -6.1, -5.0, -3.9 }) { acts.Add(Seat('C', cx, 12.55, 180)); acts.Add(Seat('C', cx, 14.65, 0)); }
        foreach (double sy in new[] { 9.6, 10.8, 12.0 }) acts.Add(Seat('C', -1.2, sy, 90, 0.78));
        foreach (double cx in new[] { -10.7, -9.3 }) { acts.Add(Seat('C', cx, -3.1, 180)); acts.Add(Seat('C', cx, -0.9, 0)); }
        CustomAptActs[name] = acts;
        FinishInterior(m, shells);
        return name;
    }

    // ================================================================ a reusable kit for the other designs
    // the rooms' shells (SuiteShell at this design's ceiling height), the openings with casings, and the furnishing calls
    class AptKit
    {
        public Mlo M; public SuiteStyle St; public Dictionary<int, Model> Shells = new(); public double H, SZ;
        public Model F(int room) => Shells[room];
        public void Blk(int room, Dictionary<string, string> tex, double ax, double ay, double az, double bx, double by, double bz, bool coll = true)
        {
            BlockR(F(room), "stucco", tex, ax, ay, az, bx, by, bz, 1.2, CIN);
            M.Blocks.Add((Math.Min(ax, bx), Math.Min(ay, by), Math.Min(az, bz), Math.Max(ax, bx), Math.Max(ay, by), Math.Max(az, bz), room));
            if (coll) M.Box(ax, ay, az, bx, by, bz, M_WOOD, room);
        }
        public void Glow(int room, Dictionary<string, string> tex, double ax, double ay, double bx, double by, double z0, double z1, double tx, double ty) =>
            WallF(F(room).Get("fhlight", tex), ax, ay, bx, by, z0, z1, 1, tx, ty, CLit);
        public void E(string arch, double x, double y, double z, double yaw, int room, string set = null) => M.Ent(arch, x, y, z, yaw, room, set);
        public void Pend(string arch, double x, double y, int room) => M.Ent(arch, x, y, H, 0, room);
        public void Down(int room, double x0, double y0, double x1, double y1, double step) => Spots(F(room), x0, y0, x1, y1, H, step, 255, 236, 200, 7, 6);
        public void Bath(int room, double x0, double y0, double x1, double y1) => Spots(F(room), x0, y0, x1, y1, H, 2.2, 255, 240, 220, 7, 6);
        // a front door in a wall along x at y (a slab in a frame, a brass handle), seen from inside
        public void FrontDoor(int room, double x, double y, double dir)
        {
            y += dir * 0.1;   // the wall's finish is 0.1 in from the room's edge; the door stands proud of its panelling
            Blk(room, St.Dark, x - 0.65, y, 0, x + 0.65, y + dir * 0.08, 2.35, false);
            Blk(room, St.Furn, x - 0.52, y + dir * 0.08, 0, x + 0.52, y + dir * 0.10, 2.2, false);
            foreach (var (z0, z1) in new[] { (0.18, 0.95), (1.15, 2.05) }) Blk(room, St.Panel, x - 0.38, y + dir * 0.10, z0, x + 0.38, y + dir * 0.115, z1, false);
            Blk(room, St.Trim, x + 0.42, y + dir * 0.10, 0.95, x + 0.46, y + dir * 0.15, 1.25, false);
        }
    }
    static AptKit StartApt(string name, SuiteStyle st, List<ORoom> rooms, List<Opening> ops, Dictionary<int, SuiteLook> looks, double h, double sz, string prefix)
    {
        var k = new AptKit { M = new Mlo { Name = name }, St = st, H = h, SZ = sz };
        k.M.Add("limbo", "", 0, 0, 0, 1, 1, 1);
        foreach (var r in rooms) r.Index = k.M.Add(r.Name, r.Tc, r.X0, r.Y0, -0.3, r.X1, r.Y1, h + 0.3, r.Tc2);
        double oh = ShellH, osz = ShellSZ;
        ShellH = h; ShellSZ = sz;
        foreach (var r in rooms)
        {
            var md = new Model { Name = $"{prefix}_{r.Index}", Txd = "islaneon_txd", Lod = 150 };
            SuiteShell(k.M, md, r, ops, looks[r.Index], st);
            k.Shells[r.Index] = md;
        }
        ShellH = oh; ShellSZ = osz;
        AddOpenings(k.M, ops);
        foreach (var o in ops) Casing(k.Shells[o.A], o, o.H > h - 0.6 ? st.Trim : st.Dark);
        return k;
    }
    // Rockstar's props with their real bounds (study/arch_dims.tsv): every piece is pushed out of the walls and the
    // full-height built pieces (feature walls, chimney breasts, boards) it was set into, so nothing goes through a wall
    static Dictionary<string, double[]> ArchDims;
    static void SettleFurniture(Mlo m)
    {
        if (ArchDims == null)
        {
            ArchDims = new();
            var f = Path.Combine(Path.GetDirectoryName(Tpl), "study", "arch_dims.tsv");
            if (File.Exists(f))
                foreach (var l in File.ReadLines(f))
                {
                    var p = l.Split('\t');
                    if (p.Length < 7) continue;
                    try { ArchDims[p[0]] = p.Skip(1).Take(6).Select(x => double.Parse(x, System.Globalization.CultureInfo.InvariantCulture)).ToArray(); } catch { }
                }
        }
        double ceil = m.Rooms.Skip(1).Select(r => r.Max[2]).DefaultIfEmpty(3).Max() - 0.3;
        var obst = m.Boxes.Where(b => b.z0 <= 0.05 && b.z1 >= ceil - 0.5 && b.z1 - b.z0 > 0.5)
            .ToList();
        int walls = obst.Count;
        obst.AddRange(m.Blocks.Where(b => b.z1 - b.z0 > 1.4));
        int moved = 0;
        var before = m.Ents.Select(e => (e, x: e.X, y: e.Y)).ToList();
        foreach (var e in m.Ents)
        {
            if (e.Arch.StartsWith("islaneon_") || e.Arch == "limbo" || e.Arch.Contains("rug") || !ArchDims.TryGetValue(e.Arch, out var d)) continue;
            if (e.Z + d[2] > ceil - 0.6) continue;   // pendants, ceiling pieces
            for (int it = 0; it < 6; it++)
            {
                double r = e.Yaw * Math.PI / 180, c = Math.Cos(r), sn = Math.Sin(r);
                double minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9, skin = m.Skin.GetValueOrDefault(e.Room);
                foreach (var (px, py) in new[] { (d[0], d[1]), (d[3], d[1]), (d[3], d[4]), (d[0], d[4]) })
                {
                    double wx = e.X + px * c - py * sn, wy = e.Y + px * sn + py * c;
                    minx = Math.Min(minx, wx); maxx = Math.Max(maxx, wx); miny = Math.Min(miny, wy); maxy = Math.Max(maxy, wy);
                }
                double z0 = e.Z + d[2], z1 = e.Z + d[5];
                bool any = false;
                for (int oi = 0; oi < obst.Count; oi++)
                {
                    var b = obst[oi];
                    if (oi < walls && b.room == e.Room) b = (b.x0 - skin, b.y0 - skin, b.z0, b.x1 + skin, b.y1 + skin, b.z1, b.room);   // the panelling on it
                    if (z1 <= b.z0 + 0.02 || z0 >= b.z1 - 0.02) continue;
                    double ox = Math.Min(maxx, b.x1) - Math.Max(minx, b.x0), oy = Math.Min(maxy, b.y1) - Math.Max(miny, b.y0);
                    if (ox <= 0.005 || oy <= 0.005) continue;
                    // out towards the middle of the piece's own room (a piece more than half in a wall must not go through it)
                    var rm = e.Room > 0 && e.Room < m.Rooms.Count ? m.Rooms[e.Room] : null;
                    double rcx = rm != null ? (rm.Min[0] + rm.Max[0]) / 2 : (minx + maxx) / 2, rcy = rm != null ? (rm.Min[1] + rm.Max[1]) / 2 : (miny + maxy) / 2;
                    if (ox <= oy)
                    {
                        double dir = rcx < (b.x0 + b.x1) / 2 ? -1 : 1;
                        e.X += dir * ((dir < 0 ? maxx - b.x0 : b.x1 - minx) + 0.01);
                    }
                    else
                    {
                        double dir = rcy < (b.y0 + b.y1) / 2 ? -1 : 1;
                        e.Y += dir * ((dir < 0 ? maxy - b.y0 : b.y1 - miny) + 0.01);
                    }
                    any = true; break;
                }
                if (!any) break;
                if (it == 0) moved++;
            }
        }
        if (moved > 0) Console.WriteLine($"settle {m.Name}: {moved} pieces moved out of walls");
        // whoever sits down must land on the seat, wherever it ended up
        if (!CustomAptActs.TryGetValue(m.Name, out var acts)) return;
        for (int i = 0; i < acts.Count; i++)
        {
            var a = acts[i];
            if (a.K != 'C' && a.K != 'T') continue;
            var seat = before.Where(b => b.e.Arch.Contains("chair") || b.e.Arch.Contains("sofa") || b.e.Arch.Contains("stool"))
                .OrderBy(b => Math.Pow(b.x - a.X, 2) + Math.Pow(b.y - a.Y, 2)).First();
            double dx = seat.e.X - seat.x, dy = seat.e.Y - seat.y;
            if (Math.Abs(dx) + Math.Abs(dy) < .06) continue;
            Console.WriteLine($"seat {m.Name}: {a.K} at ({a.X:0.00}, {a.Y:0.00}) follows {seat.e.Arch} by ({dx:0.00}, {dy:0.00})");
            acts[i] = a with { X = a.X + dx, Y = a.Y + dy };
        }
    }
    static string FinishApt(AptKit k, AptPoints pts)
    {
        FinishInterior(k.M, k.Shells);
        Mlos.Add(k.M);
        CustomAptPoints[k.M.Name] = pts;
        return k.M.Name;
    }
    static Dictionary<string, string> T3(string d, string n = "xj_iedlc_flatnormal_n", string s = "nk_vw_pent_marble_01_s") => Tex(d, n, s);

    // ================================================================ Ocean Penthouse (the beach-front towers)
    // the hall opens on a 18 x 12 m great room glazed towards the sea (lounge, dining, a kitchen with an island), the
    // master bedroom glazed on two sides, its bathroom, the planning room. Placed with the glass facing the ocean.
    static readonly AptPoints OCEAN_POINTS = new() { SpX = 0, SpY = -3.8, SpZ = 0, SpH = 0, AX = 0, AY = -4.75, AZ = -0.5, BX = 0, BY = -3.6, BZ = 2.4, W = 3.0 };
    static List<SuiteStyle> CoastStyles() => Renew(CoastStyles0());
    static List<SuiteStyle> CoastStyles0()
    {
        var flat = "xj_iedlc_flatnormal_n";
        var white = Tex("nk_vw_pent_plaster_white_01_ab", "nk_vw_pent_plaster_white_01_n", "nk_vw_pent_plaster_white_01_s");
        var black = Tex("nk_vw_pent_black_01_ab", flat, "nk_vw_pent_black_gloss_01_s");
        var leather = Tex("nk_vw_pent_leather_panel_01_ab", "nk_vw_pent_leather_panel_01_n", "nk_vw_pent_leather_panel_01_s");
        var carpet = Tex("xj_v_greynew01_d", "nk_vw_pent_velvet_carpet_01_n", "nk_vw_pent_velvet_carpet_01_s");
        var oak = Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s");
        var slats = Tex("os_woodceiling", "os_woodceiling_n", "nk_vw_pent_wood_groove_01_s");
        var travertine = Tex("bh1_15_wmarbletile3", "bh1_15_wmarbletile3_n", "nk_vw_pent_marble_01_s");
        var stucco = Tex("mlw_stucco_rustic_ab", "mlw_stucco_rustic_nm", "mlw_stucco_rustic_s");
        var wenge = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s");
        var warm = new Dictionary<string, string> { ["DiffuseSampler"] = "p_gold2" };
        return new()
        {
            // Coastal White: white marble, pale oak, plaster, brushed metal, oak slat feature walls
            new() { Code = "c1", Stone = T3("dlc19_xj_marble_07"), StoneT = 3.0, Accent = T3("dlc19_xj_marble_01"), WoodFloor = oak, Panel = white, Upper = white,
                    Carpet = carpet, Trim = Tex("xj_iedlc_metal01", "xj_iedlc_metal01_n", "xj_iedlc_metal01_s"), Dark = black, Ceil = white, Feature = slats,
                    Leather = leather, Furn = oak, Led = warm },
            // Riviera: terracotta floors, travertine, rustic stucco, dark wood
            new() { Code = "c2", Stone = Tex("rsn_ns_teracottatile_0001", "rsn_ns_teracottatile_0001_n", "rsn_ns_teracottatile_0001_s"), StoneT = 2.0, Accent = travertine,
                    WoodFloor = Tex("mh_v_fh_woodfloor02_d", "mh_v_fh_floortile_n", "mh_v_fh_woodfloor02_s"), Panel = stucco, Upper = stucco, Carpet = carpet, Trim = wenge,
                    Dark = black, Ceil = white, Feature = Tex("ls_woodceiling_d", "ls_woodceiling_n", "ls_woodceiling_s"), Leather = leather, Furn = wenge, Led = warm },
            // Sunset: travertine, chevron oak, plaster and grooved wood, brass
            new() { Code = "c3", Stone = travertine, StoneT = 2.0, Accent = T3("xj_vdlcex1_granite01", flat, "xj_vdlcex1_granite01_s"),
                    WoodFloor = Tex("nk_wv_pent_chevron_wood_02_ab", "nk_wv_pent_chevron_wood_02_n", "nk_wv_pent_chevron_wood_02_s"),
                    Panel = Tex("nk_vw_pent_wood_groove_01_ab", "nk_vw_pent_wood_groove_01_n", "nk_vw_pent_wood_groove_01_s"), Upper = white, Carpet = carpet,
                    Trim = Tex("p_gold2", flat, "xj_iedlc_metal01_s"), Dark = black, Ceil = white, Feature = slats, Leather = leather,
                    Furn = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), Led = warm },
            // Midnight: black marble, chevron oak, wenge panelling, silk walls, brass (the Morningwood penthouse)
            new() { Code = "c4", Stone = Tex("nk_vw_pent_tile_marble_01_ab", "nk_vw_pent_tile_marble_01_n", "nk_vw_pent_tile_marble_01_s"), StoneT = 2.4,
                    Accent = T3("dlc19_xj_marble_02"), WoodFloor = Tex("nk_wv_pent_chevron_wood_02_ab", "nk_wv_pent_chevron_wood_02_n", "nk_wv_pent_chevron_wood_02_s"),
                    Panel = wenge, Upper = Tex("nk_vw_pent_wallpaper_ab", "nk_vw_pent_wallpaper_n", "nk_vw_pent_wallpaper_s"), UpperT = 1.6, Carpet = carpet,
                    Trim = Tex("p_gold2", flat, "xj_iedlc_metal01_s"), Dark = black, Ceil = white,
                    Feature = Tex("nk_vw_pent_wood_groove_01_ab", "nk_vw_pent_wood_groove_01_n", "nk_vw_pent_wood_groove_01_s"), Leather = leather, Furn = wenge, Led = warm },
            // Malibu: travertine, pale oak, white plaster, oak slats, brushed metal (the Chumash beach house)
            new() { Code = "c5", Stone = travertine, StoneT = 2.0, Accent = T3("dlc19_xj_marble_07"), WoodFloor = oak, Panel = white, Upper = white, Carpet = carpet,
                    Trim = Tex("xj_iedlc_metal01", "xj_iedlc_metal01_n", "xj_iedlc_metal01_s"), Dark = black, Ceil = white, Feature = slats, Leather = leather,
                    Furn = oak, Led = warm },
            // Urban Slate (Hawick Gardens, the Garden Residence): black granite, walnut, leather, metal panels
            new() { Code = "c6", Stone = T3("xj_vdlcex1_granite01", flat, "xj_vdlcex1_granite01_s"), StoneT = 2.4,
                    Accent = Tex("nk_vw_pent_tile_marble_01_ab", "nk_vw_pent_tile_marble_01_n", "nk_vw_pent_tile_marble_01_s"),
                    WoodFloor = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), Panel = leather, Upper = white, Carpet = carpet,
                    Trim = Tex("xj_iedlc_metal01", "xj_iedlc_metal01_n", "xj_iedlc_metal01_s"), Dark = black, Ceil = white,
                    Feature = Tex("nk_vw_pent_metal_panel_ab", "nk_vw_pent_metal_panel_n", "nk_vw_pent_metal_panel_s"), Leather = leather,
                    Furn = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"), Led = new() { ["DiffuseSampler"] = "isn_gar_neon_white" } },
        };
    }
    static string BuildOceanPenthouse(string style)
    {
        string name = "islaneon_ocean_" + style;
        if (Mlos.Any(x => x.Name == name)) return name;
        var st = CoastStyles().First(s => s.Code == style);
        var rooms = new List<ORoom>
        {
            new() { Name = "Hall_RM", Tc = TC_LIV, X0 = -3, Y0 = -5, X1 = 3, Y1 = 1 },
            new() { Name = "Living_RM", Tc = TC_LIV, X0 = -12, Y0 = 1, X1 = 6, Y1 = 13, Win = "NW" },
            new() { Name = "Bedroom_RM", Tc = TC_BED, X0 = 6, Y0 = 4, X1 = 13, Y1 = 13, Win = "NE" },
            new() { Name = "Bath_RM", Tc = TC_BATH, X0 = 6, Y0 = -5, X1 = 13, Y1 = 4, Win = "E" },
            new() { Name = "Planning_RM", Tc = TC_PLAN, X0 = -12, Y0 = -5, X1 = -3, Y1 = 1 },
        };
        int HAL = 1, LIV = 2, BED = 3, BTH = 4, PLN = 5;
        var ops = new List<Opening>
        {
            new('y', 1, -2.2, 2.2, 3.1, HAL, LIV, 0),
            new('y', 1, -4.6, -3.4, 2.6, PLN, LIV, 0),     // east of the TV wall
            new('x', 6, 9.0, 11.0, 2.6, LIV, BED, 0),
            new('y', 4, 11.7, 12.8, 2.5, BTH, BED, 0),     // east of the bed's headboard wall
        };
        var looks = new Dictionary<int, SuiteLook>
        {
            [HAL] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6 },
            [LIV] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 0, Upper = st.Upper, UpperT = 2.0 },
            [BED] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 0, Upper = st.Upper, UpperT = 2.0 },
            [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6, Soffit = false },
            [PLN] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 2, Lower = st.Panel },
        };
        var k = StartApt(name, st, rooms, ops, looks, 3.6, 3.2, "islaneon_ocean_" + style);
        // ---- hall: the front door, a console, a mirror, plants
        k.FrontDoor(HAL, 0, -5, 1);
        k.E("ex_prop_ex_console_table_01", -2.6, -2.2, 0, 90, HAL); k.E("apa_mp_h_acc_vase_flowers_02", -2.6, -2.2, 1.0, 0, HAL);
        k.E("apa_mp_h_acc_artwallm_02", -2.98, -2.2, 1.95, 90, HAL);
        k.E("apa_mp_h_acc_plant_tall_01", 2.35, -0.7, 0, 0, HAL); k.E("apa_mp_h_acc_plant_tall_01", -2.35, -0.7, 0, 0, HAL);   // clear of the doorway
        k.Pend("apa_mp_h_lit_lightpendant_05b", 0, -2.0, HAL);
        k.Down(HAL, -2.6, -4.6, 2.6, 0.6, 2.4);
        // ---- lounge (west): the sofa facing the TV wall, lounge chairs facing the sea at the glass
        k.Blk(LIV, st.Feature, -11.4, 1.1, 0, -5.0, 1.3, k.SZ, false);
        k.Blk(LIV, st.Furn, -10.4, 1.3, 0, -5.6, 1.75, 0.45); k.Blk(LIV, st.Accent, -10.45, 1.28, 0.45, -5.55, 1.8, 0.49, false);
        k.E("ex_prop_ex_tv_flat_01", -8.0, 1.34, 1.3, 180, LIV); k.E("ex_prop_tv_settop_box", -7.0, 1.55, 0.49, 180, LIV);
        k.E("apa_mp_h_yacht_sofa_01", -8.0, 5.6, 0, 0, LIV);
        k.E("apa_mp_h_yacht_coffee_table_02", -8.0, 3.6, 0, 0, LIV);
        k.E("apa_mp_h_acc_rugwooll_04", -8.0, 3.8, 0.005, 0, LIV);
        k.E("apa_mp_h_yacht_side_table_01", -11.2, 5.6, 0, 0, LIV); k.E("apa_mp_h_yacht_table_lamp_01", -11.2, 5.6, 0.5, 0, LIV);
        foreach (double ax in new[] { -10.6, -8.0, -5.4 }) k.E("apa_mp_h_yacht_armchair_01", ax, 11.3, 0, 180, LIV);
        k.E("apa_mp_h_yacht_side_table_01", -9.3, 11.6, 0, 0, LIV); k.E("apa_mp_h_yacht_side_table_01", -6.7, 11.6, 0, 0, LIV);
        k.E("apa_mp_h_yacht_floor_lamp_01", -11.5, 8.0, 0, 0, LIV); k.E("ex_mp_h_acc_plant_palm_01", -11.1, 9.75, 0, 0, LIV);   // the palm out of the armchair
        // ---- dining (middle), under pendants
        k.E("apa_mp_h_din_table_06", -1.4, 8.2, 0, 90, LIV);
        foreach (double cy in new[] { 7.0, 8.2, 9.4 }) { k.E("apa_mp_h_din_chair_12", -2.4, cy, 0, 90, LIV); k.E("apa_mp_h_din_chair_12", -0.4, cy, 0, 270, LIV); }
        k.E("apa_mp_h_acc_vase_06", -1.4, 8.2, 0.8, 0, LIV);
        foreach (double py in new[] { 7.2, 9.2 }) k.Pend("hei_heist_lit_lightpendant_02", -1.4, py, LIV);
        // ---- kitchen (east): units on the x = 6 wall, an island with stools
        double ky = 1.6;
        foreach (var (arch, w) in new[] { ("dnxprops_furniture_kitchenfridgelarge01_a", 0.9), ("dnxprops_furniture_kitchencabinet03_a", 1.5), ("dnxprops_furniture_kitchenoven02_a", 0.9),
                                          ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchendishwasher_a", 0.6), ("dnxprops_furniture_kitchencabinet03_a", 1.5),
                                          ("dnxprops_furniture_kitchencabinet01_a", 0.6) })
        { k.E(arch, 5.595, ky + w / 2, 0, 270, LIV); ky += w; }
        for (double wy = 2.6; wy < 7.0; wy += 1.5) k.E("dnxprops_furniture_kitchencabinet11_a", 5.595, wy + 0.75, 0, 270, LIV);
        k.Blk(LIV, st.Accent, 5.88, 2.5, 0.94, 5.9, 8.2, 1.5, false);
        k.E("hei_heist_kit_coffeemachine_01", 5.62, 5.2, 0.95, 270, LIV); k.E("prop_kettle", 5.62, 7.9, 0.95, 270, LIV);
        k.Blk(LIV, st.Furn, 2.6, 3.2, 0, 3.9, 6.8, 0.88, false);
        Fronts(k.F(LIV), st, 'E', 3.9, 3.2, 6.8, 0.09, 0.86, 5, 2); Fronts(k.F(LIV), st, 'W', 2.6, 3.2, 6.8, 0.09, 0.86, 5);
        k.Blk(LIV, st.Accent, 2.4, 3.1, 0.88, 4.1, 6.9, 0.94);
        foreach (double sy in new[] { 3.8, 5.0, 6.2 }) k.E("apa_mp_h_yacht_barstool_01", 1.8, sy, 0, 90, LIV);
        k.E("ex_mp_h_acc_fruitbowl_02", 3.3, 4.2, 0.94, 0, LIV);
        foreach (double py in new[] { 4.0, 5.9 }) k.Pend("hei_heist_lit_lightpendant_01", 3.25, py, LIV);
        k.E("apa_mp_h_acc_artwallm_03", 5.88, 12.12, 1.8, 270, LIV); k.E("apa_mp_h_acc_plant_tall_01", 4.4, 12.5, 0, 0, LIV);   // clear of the bedroom door
        k.Down(LIV, -11.4, 1.6, 5.4, 12.4, 3.2);
        // ---- bedroom: the bed against the south wall facing the sea, wardrobes, a chair at the corner glass
        // the bed and its tables west of the bathroom door (11.7..12.8), the headboard wall behind them
        k.Blk(BED, st.Feature, 6.9, 4.1, 0.25, 11.5, 4.22, 2.5, false);
        k.E("apa_mp_h_bed_wide_05", 9.2, 4.25, 0, 180, BED);
        k.E("apa_mp_h_yacht_side_table_01", 7.4, 4.7, 0, 0, BED); k.E("apa_mp_h_yacht_side_table_01", 11.0, 4.7, 0, 0, BED);
        k.E("apa_mp_h_yacht_table_lamp_01", 7.4, 4.7, 0.5, 0, BED); k.E("apa_mp_h_yacht_table_lamp_01", 11.0, 4.7, 0.5, 0, BED);
        k.E("apa_mp_h_acc_rugwoolm_03", 9.5, 7.5, 0.005, 0, BED);
        k.E("dnxprops_furniture_wardrobelarge01_a", 6.46, 5.87, 0, 90, BED); k.E("dnxprops_furniture_wardrobelarge01_b", 6.46, 7.86, 0, 90, BED);   // clear of the bedside table
        k.E("apa_mp_h_yacht_armchair_01", 11.9, 11.9, 0, 315, BED); k.E("apa_mp_h_yacht_floor_lamp_01", 12.5, 10.4, 0, 0, BED);
        k.E("apa_mp_h_acc_plant_tall_01", 6.6, 12.4, 0, 0, BED);
        k.Down(BED, 6.6, 4.6, 12.4, 12.4, 2.6);
        // ---- bathroom: a bath by the window, a walk-in shower, two basins, the toilet
        k.E("apa_mp_h_bathtub_01", 12.3, -0.6, 0, 0, BTH);
        k.E("dnxprops_furniture_shower03_a", 11.9, -4.4, 0, 180, BTH);
        foreach (double sy in new[] { -2.6, -1.2 }) { k.E("dnxprops_furniture_bathroomsink01_a", 6.32, sy, 0, 90, BTH); k.E("dnxprops_home_mirror03_a", 6.12, sy, 1.6, 90, BTH); }
        k.E("dnxprops_furniture_toilet01_a", 6.5, 3.0, 0, 90, BTH); k.E("dnxprops_home_toiletbrush01_a", 6.25, 3.5, 0, 0, BTH);
        k.E("dnxprops_home_liquidsoap01_a", 6.32, -1.58, 0.97, 0, BTH); k.E("apa_mp_h_acc_plant_tall_01", 7.1, 0.4, 0, 0, BTH);
        k.Blk(BTH, st.Accent, 6.1, 2.05, 0, 7.6, 2.15, 2.2);                                     // a stone screen before the toilet
        k.E("apa_mp_h_stn_sofa_daybed_02", 9.6, 1.4, 0, 90, BTH); k.E("apa_mp_h_acc_rugwoolm_02", 9.6, 1.2, 0.005, 90, BTH); k.E("apa_mp_h_yacht_side_table_01", 9.2, 2.5, 0, 0, BTH);   // at the head of the day bed (it stood at its feet)
        k.E("ex_mp_h_acc_candles_01", 9.2, 2.5, 0.5, 0, BTH); k.E("apa_mp_h_acc_artwalll_01", 9.4, 3.88, 1.5, 0, BTH);
        k.E("dnxprops_furniture_wardrobesmall01_a", 7.4, -4.64, 0, 180, BTH); k.E("apa_mp_h_acc_rugwools_03", 7.6, -1.9, 0.005, 0, BTH);
        k.E("apa_mp_h_stn_chairstool_12", 11.2, -0.6, 0, 90, BTH);
        k.Bath(BTH, 6.4, -4.6, 12.6, 3.6);
        // ---- planning room
        k.E("hei_heist_din_table_07", -7.5, -2.0, 0, 0, PLN);
        foreach (double cx in new[] { -8.2, -6.8 }) { k.E("ex_prop_offchair_exec_02", cx, -3.1, 0.6, 180, PLN); k.E("ex_prop_offchair_exec_02", cx, -0.9, 0.6, 0, PLN); }
        k.Blk(PLN, st.Dark, -11.85, -4.2, 0.9, -11.75, 0.2, 2.6);
        k.E("ex_prop_ex_tv_flat_01", -11.62, -2.0, 1.35, 90, PLN);   // in front of the board
        k.E("dnxprops_furniture_desk07_a", -4.6, -4.55, 0, 180, PLN);
        k.E("ex_prop_monitor_01_ex", -4.6, -4.66, 0.78, 180, PLN); k.E("ex_prop_offchair_exec_01", -4.6, -3.8, 0.6, 0, PLN);
        k.Pend("hei_heist_lit_lightpendant_01", -7.5, -2.0, PLN);
        k.E("apa_mp_h_str_sideboardl_09", -8.6, -4.5, 0, 180, PLN); k.E("apa_mp_h_acc_artwalll_02", -8.6, -4.88, 1.95, 180, PLN);
        k.E("apa_mp_h_lit_lamptable_17", -9.8, -4.5, 0.9, 180, PLN); k.E("ex_mp_h_acc_dec_sculpt_02", -7.5, -4.5, 0.9, 180, PLN);
        foreach (double sy in new[] { -2.9, -1.38 }) k.E(sy < -2 ? "dnxprops_furniture_bookshelflarge01_a" : "dnxprops_furniture_bookshelflarge01_c", -3.4, sy, 0, 270, PLN);
        k.E("ex_mp_h_acc_plant_palm_01", -11.0, 0.1, 0, 0, PLN); k.E("ex_mp_h_acc_artwallm_03", -7.5, 0.88, 1.9, 0, PLN);
        k.Down(PLN, -11.6, -4.6, -3.4, 0.6, 2.6);
        var acts = new List<AptAct>
        {
            Seat('T', -9.0, 5.45, 0), Seat('T', -8.0, 5.45, 0), Seat('T', -7.0, 5.45, 0),
            Seat('C', -10.6, 11.3, 180), Seat('C', -8.0, 11.3, 180), Seat('C', -5.4, 11.3, 180),
            new('D', 4.65, 5.0, 0, 90),
            BedAt(9.2, 4.25, 180), Seat('C', 11.9, 11.9, 315),
            new('W', 7.3, 6.9, 0, 90),
            new('S', 11.9, -4.4, 0, 0),
            new('P', -10.6, -2.0, 0, 90),
        };
        foreach (double cy in new[] { 7.0, 8.2, 9.4 }) { acts.Add(Seat('C', -2.4, cy, 90)); acts.Add(Seat('C', -0.4, cy, 270)); }
        foreach (double sy in new[] { 3.8, 5.0, 6.2 }) acts.Add(Seat('C', 1.8, sy, 90, 0.78));
        foreach (double cx in new[] { -8.2, -6.8 }) { acts.Add(Seat('C', cx, -3.1, 180)); acts.Add(Seat('C', cx, -0.9, 0)); }
        CustomAptActs[name] = acts;
        return FinishApt(k, OCEAN_POINTS);
    }

    // a window that looks out on daylight (interiors placed out of sight, like Rockstar's apartments under the city):
    // a frame, a sill and a softly lit pane in the wall along x at y (dir = into the room)
    static void FakeWindowX(AptKit k, int room, double x0, double x1, double y, double dir, double z0 = 0.9, double z1 = 2.3)
    {
        y += dir * 0.1;   // on the wall's finish (SuiteShell draws it 0.1 inside the room's edge)
        var pane = new Dictionary<string, string> { ["DiffuseSampler"] = "isn_sheer" };
        k.Blk(room, k.St.Furn, x0 - 0.08, y, z0 - 0.08, x1 + 0.08, y + dir * 0.06, z1 + 0.08, false);
        k.Glow(room, pane, x0, y + dir * 0.065, x1, y + dir * 0.065, z0, z1, (x0 + x1) / 2, y + dir * 5);
        k.Blk(room, k.St.Furn, (x0 + x1) / 2 - 0.03, y + dir * 0.06, z0, (x0 + x1) / 2 + 0.03, y + dir * 0.1, z1, false);
        k.Blk(room, k.St.Furn, x0 - 0.12, y, z0 - 0.12, x1 + 0.12, y + dir * 0.22, z0 - 0.06);
        k.F(room).Lights.Add(new Light { X = (x0 + x1) / 2, Y = y + dir * 1.2, Z = (z0 + z1) / 2, DX = 0, DY = dir, DZ = -0.2, R = 235, G = 242, B = 255, Intensity = 5, Falloff = 6, Outer = 75 });
    }
    static void FakeWindowY(AptKit k, int room, double y0, double y1, double x, double dir, double z0 = 0.9, double z1 = 2.3)
    {
        x += dir * 0.1;   // on the wall's finish
        var pane = new Dictionary<string, string> { ["DiffuseSampler"] = "isn_sheer" };
        k.Blk(room, k.St.Furn, x, y0 - 0.08, z0 - 0.08, x + dir * 0.06, y1 + 0.08, z1 + 0.08, false);
        k.Glow(room, pane, x + dir * 0.065, y0, x + dir * 0.065, y1, z0, z1, x + dir * 5, (y0 + y1) / 2);
        k.Blk(room, k.St.Furn, x + dir * 0.06, (y0 + y1) / 2 - 0.03, z0, x + dir * 0.1, (y0 + y1) / 2 + 0.03, z1, false);
        k.Blk(room, k.St.Furn, x, y0 - 0.12, z0 - 0.12, x + dir * 0.22, y1 + 0.12, z0 - 0.06);
        k.F(room).Lights.Add(new Light { X = x + dir * 1.2, Y = (y0 + y1) / 2, Z = (z0 + z1) / 2, DX = dir, DY = 0, DZ = -0.2, R = 235, G = 242, B = 255, Intensity = 5, Falloff = 6, Outer = 75 });
    }
    // the rural palettes (Paleto Bay): pine floors, rustic stucco, brick, a timber ceiling
    static List<SuiteStyle> RuralStyles() => Renew(RuralStyles0());
    static List<SuiteStyle> RuralStyles0()
    {
        var flat = "xj_iedlc_flatnormal_n";
        var stucco = Tex("mlw_stucco_rustic_ab", "mlw_stucco_rustic_nm", "mlw_stucco_rustic_s");
        var white = Tex("mh_v_fh_paintwhite_d", "mh_v_fh_paintwhite_n", "nk_vw_pent_plaster_white_01_s");
        var pine = Tex("mh_v_fh_woodfloor02_d", "mh_v_fh_floortile_n", "mh_v_fh_woodfloor02_s");
        var timber = Tex("ls_woodceiling_d", "ls_woodceiling_n", "ls_woodceiling_s");
        var brick = Tex("mh_v_fh_brickwall_d", "mh_v_fh_brickwall_n", "mh_v_fh_brickwall_s");
        var tile = Tex("os_v_fh_floortile_d", "mh_v_fh_floortile_n", "mh_v_fh_floortile_s");
        var dark = Tex("os_v_fh_paintdark_d", flat, "nk_vw_pent_black_gloss_01_s");
        var carpet = Tex("xj_v_greynew01_d", "nk_vw_pent_velvet_carpet_01_n", "nk_vw_pent_velvet_carpet_01_s");
        var oak = Tex("xj_iedlc_wood01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s");
        var warm = new Dictionary<string, string> { ["DiffuseSampler"] = "p_gold2" };
        return new()
        {
            // Farmhouse: pine floors, white painted walls, a timber ceiling, brick chimney breast, oak furniture
            new() { Code = "r1", Stone = tile, StoneT = 2.0, Accent = brick, WoodFloor = pine, Panel = timber, Upper = white, Carpet = carpet, Trim = oak,
                    Dark = dark, Ceil = Tex("mh_v_fh_paintwhite_d", "mh_v_fh_paintwhite_n", "nk_vw_pent_plaster_white_01_s"), Feature = timber, Leather = brick, Furn = oak, Led = warm },
            // Mountain lodge: rustic stucco, timber panelling, dark wood, terracotta tiles
            new() { Code = "r2", Stone = Tex("rsn_ns_teracottatile_0001", "rsn_ns_teracottatile_0001_n", "rsn_ns_teracottatile_0001_s"), StoneT = 2.0, Accent = brick,
                    WoodFloor = pine, Panel = timber, Upper = stucco, Carpet = carpet, Trim = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"),
                    Dark = dark, Ceil = timber, Feature = brick, Leather = timber, Furn = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"), Led = warm },
            // Beach cabin: whitewashed boards, oak floors, kitchen tiles
            new() { Code = "r3", Stone = Tex("os_v_fh_paintkitchen_d", "mh_v_fh_floortile_n", "mh_v_fh_floortile_s"), StoneT = 1.0, Accent = Tex("os_v_fh_floortile_d", "mh_v_fh_floortile_n", "mh_v_fh_floortile_s"),
                    WoodFloor = oak, Panel = Tex("os_woodceiling", "os_woodceiling_n", "nk_vw_pent_wood_groove_01_s"), Upper = white, Carpet = carpet, Trim = oak,
                    Dark = dark, Ceil = Tex("os_woodceiling", "os_woodceiling_n", "nk_vw_pent_wood_groove_01_s"), Feature = brick, Leather = white, Furn = oak, Led = warm },
            // Craftsman (Mirror Park): walnut floors, wenge wainscot, patterned paper, brick
            new() { Code = "r4", Stone = tile, StoneT = 2.0, Accent = brick, WoodFloor = Tex("xj_vdlcex1_wood_mix01", "xj_vdlcex1_wood01_n", "xj_vdlcex1_wood_mix01_s"),
                    Panel = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"),
                    Upper = Tex("nk_vw_pent_wallpaper_ab", "nk_vw_pent_wallpaper_n", "nk_vw_pent_wallpaper_s"), Carpet = carpet, Trim = oak, Dark = dark,
                    Ceil = white, Feature = brick, Leather = brick, Furn = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"), Led = warm },
            // Desert Ranch (Sandy Shores): terracotta floors, rustic stucco, timber, pine
            new() { Code = "r5", Stone = Tex("rsn_ns_teracottatile_0001", "rsn_ns_teracottatile_0001_n", "rsn_ns_teracottatile_0001_s"), StoneT = 2.0, Accent = stucco,
                    WoodFloor = Tex("rsn_ns_teracottatile_0001", "rsn_ns_teracottatile_0001_n", "rsn_ns_teracottatile_0001_s"), Panel = timber, Upper = stucco, Carpet = carpet,
                    Trim = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"), Dark = dark, Ceil = timber, Feature = stucco,
                    Leather = timber, Furn = Tex("nk_vw_pent_wenge_wood_01_ab", "nk_vw_pent_wenge_wood_01_n", "nk_vw_pent_wenge_wood_01_s"), Led = warm },
        };
    }
    // a brick fireplace on the wall along x at y (dir = into the room), a log basket, a mantel
    // the same on a wall along y at x (dir = into the room along x)
    static void FireplaceY(AptKit k, int room, double x, double y, double dir)
    {
        x += dir * 0.1;   // on the wall's finish
        k.Blk(room, k.St.Accent, x, y - 1.0, 0, x + dir * 0.55, y + 1.0, k.H, true);
        k.Blk(room, k.St.Dark, x + dir * 0.4, y - 0.5, 0.15, x + dir * 0.56, y + 0.5, 0.9, false);
        k.Blk(room, k.St.Furn, x + dir * 0.55, y - 1.1, 1.18, x + dir * 0.78, y + 1.1, 1.26, false);
        k.Glow(room, new() { ["DiffuseSampler"] = "p_gold2" }, x + dir * 0.565, y - 0.35, x + dir * 0.565, y + 0.35, 0.2, 0.42, x + dir * 5, y);
        k.F(room).Lights.Add(new Light { X = x + dir * 1.0, Y = y, Z = 0.4, DX = dir, DY = 0, DZ = 0.3, R = 255, G = 150, B = 70, Intensity = 6, Falloff = 4.5, Outer = 85 });
        k.E("apa_mp_h_acc_candles_04", x + dir * 0.66, y - 0.7, 1.26, 0, room); k.E("apa_mp_h_acc_vase_06", x + dir * 0.66, y + 0.6, 1.26, 0, room);
    }
    static void Fireplace(AptKit k, int room, double x, double y, double dir)
    {
        k.Blk(room, k.St.Accent, x - 1.0, y, 0, x + 1.0, y + dir * 0.55, k.H, true);
        k.Blk(room, k.St.Dark, x - 0.5, y + dir * 0.4, 0.15, x + 0.5, y + dir * 0.56, 0.9, false);
        k.Blk(room, k.St.Furn, x - 1.1, y + dir * 0.55, 1.18, x + 1.1, y + dir * 0.75, 1.26, false);
        k.Glow(room, new() { ["DiffuseSampler"] = "p_gold2" }, x - 0.35, y + dir * 0.565, x + 0.35, y + dir * 0.565, 0.2, 0.42, x, y + dir * 5);
        k.F(room).Lights.Add(new Light { X = x, Y = y + dir * 1.0, Z = 0.4, DX = 0, DY = dir, DZ = 0.3, R = 255, G = 150, B = 70, Intensity = 6, Falloff = 4.5, Outer = 85 });
        k.E("apa_mp_h_acc_candles_04", x - 0.7, y + dir * 0.66, 1.26, 0, room); k.E("ex_mp_h_acc_vase_flowers_03", x + 0.6, y + dir * 0.66, 1.26, 0, room);
    }

    // ================================================================ Coastal Villa (the big house on the Paleto coast)
    // inside the house: a hall, a 15 x 8 m great room glazed to the north and west (lounge, dining, kitchen), the bedroom,
    // the bathroom; the heist table in the great room
    static readonly AptPoints VILLA_POINTS = new() { SpX = 0.5, SpY = -3.8, SpZ = 0, SpH = 0, AX = 0.5, AY = -4.75, AZ = -0.5, BX = 0.5, BY = -3.6, BZ = 2.4, W = 2.6 };
    static string BuildCoastalVilla(string style)
    {
        string name = "islaneon_villa_" + style;
        if (Mlos.Any(x => x.Name == name)) return name;
        var st = CoastStyles().Concat(RuralStyles()).First(s => s.Code == style);   // c*: the coast, r*: the desert ranch
        var rooms = new List<ORoom>
        {
            new() { Name = "Hall_RM", Tc = TC_LIV, X0 = -1, Y0 = -5, X1 = 2, Y1 = 0 },
            new() { Name = "Living_RM", Tc = TC_LIV, X0 = -6, Y0 = 0, X1 = 9, Y1 = 8 },
            new() { Name = "Bedroom_RM", Tc = TC_BED, X0 = 2, Y0 = -5, X1 = 9, Y1 = 0 },
            new() { Name = "Bath_RM", Tc = TC_BATH, X0 = -6, Y0 = -5, X1 = -1, Y1 = 0 },
        };
        int HAL = 1, LIV = 2, BED = 3, BTH = 4;
        var ops = new List<Opening>
        {
            new('y', 0, -0.6, 1.6, 2.7, HAL, LIV, 0),
            new('y', 0, 4.0, 5.6, 2.5, BED, LIV, 0),
            new('x', -1, -4.2, -2.8, 2.4, BTH, HAL, 0),
        };
        var looks = new Dictionary<int, SuiteLook>
        {
            [HAL] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 0, Upper = st.Upper, UpperT = 2.0, Soffit = false },
            [LIV] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 0, Upper = st.Upper, UpperT = 2.0 },
            [BED] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 0, Upper = st.Upper, UpperT = 2.0, Soffit = false },
            [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 3, Lower = st.Accent, LowerT = 2.6, Soffit = false },
        };
        var k = StartApt(name, st, rooms, ops, looks, 3.1, 2.75, "islaneon_villa_" + style);
        k.FrontDoor(HAL, 0.5, -5, 1);
        k.E("apa_mp_h_acc_plant_tall_01", 1.6, -4.5, 0, 0, HAL); k.E("apa_mp_h_acc_artwallm_02", 1.88, -2.4, 1.95, 270, HAL);
        k.E("ex_prop_ex_console_table_01", 1.55, -2.4, 0, 270, HAL); k.E("apa_mp_h_acc_vase_flowers_02", 1.6, -2.4, 1.0, 0, HAL);
        k.Down(HAL, -0.7, -4.6, 1.7, -0.4, 2.0);
        // lounge (west) facing the sea, a TV on the hall wall
        k.E("hei_heist_stn_sofa3seat_02", -3.5, 4.4, 0, 0, LIV);
        k.E("apa_mp_h_yacht_coffee_table_02", -3.25, 2.75, 0, 0, LIV); k.E("apa_mp_h_acc_rugwooll_04", -3.5, 3.0, 0.005, 0, LIV);
        k.Blk(LIV, st.Furn, -5.6, 0.1, 0, -1.4, 0.55, 0.45); k.E("ex_prop_ex_tv_flat_01", -3.5, 0.15, 1.25, 180, LIV);
        k.Blk(LIV, st.Feature, -5.75, 0.1, 0, -1.25, 0.16, 2.72, false);                         // the wall behind the screen, in wood
        k.E("apa_mp_h_str_sideboards_02", 2.8, 0.2, 0, 180, LIV); k.E("apa_mp_h_acc_artwallm_04", 2.8, 0.12, 1.95, 180, LIV);
        k.E("apa_mp_h_yacht_table_lamp_01", 2.1, 0.4, 0.8, 0, LIV); k.E("ex_mp_h_acc_box_trinket_01", 3.4, 0.4, 0.8, 160, LIV);
        k.E("ex_mp_h_acc_artwallm_03", 6.9, 0.12, 1.75, 180, LIV);
        k.E("apa_mp_h_yacht_armchair_01", -5.2, 2.6, 0, 90, LIV); k.E("apa_mp_h_yacht_floor_lamp_01", -5.5, 1.0, 0, 0, LIV);
        k.E("ex_mp_h_acc_plant_palm_01", -0.95, 7.35, 0, 0, LIV);
        FakeWindowX(k, LIV, 0.4, 3.2, 8, -1);   // (the wall west of it is the planning board's: 4.2 m)
        FakeWindowX(k, LIV, 5.0, 7.6, 8, -1);
        FakeWindowY(k, LIV, 1.6, 5.6, -6, 1);
        // dining and the heist table by the north glass
        k.E("apa_mp_h_din_table_06", 1.8, 5.6, 0, 0, LIV);
        foreach (double cx in new[] { 0.8, 2.8 }) { k.E("apa_mp_h_din_chair_12", cx, 4.6, 0, 180, LIV); k.E("apa_mp_h_din_chair_12", cx, 6.6, 0, 0, LIV); }
        k.E("apa_mp_h_acc_vase_06", 1.8, 5.6, 0.8, 0, LIV);
        foreach (double px in new[] { 0.9, 2.7 }) k.Pend("hei_heist_lit_lightpendant_02", px, 5.6, LIV);
        // kitchen (east): units on the x = 9 wall, an island
        double ky = 0.8;
        foreach (var (arch, w) in new[] { ("dnxprops_furniture_kitchenfridgelarge01_a", 0.9), ("dnxprops_furniture_kitchencabinet03_a", 1.5), ("dnxprops_furniture_kitchenoven02_a", 0.9),
                                          ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchendishwasher_a", 0.6), ("dnxprops_furniture_kitchencabinet03_a", 1.5) })
        { k.E(arch, 8.595, ky + w / 2, 0, 270, LIV); ky += w; }
        k.Blk(LIV, st.Accent, 8.88, 1.7, 0.94, 8.9, ky, 1.5, false);
        for (double wy = 1.7; wy < 5.6; wy += 1.5) k.E("dnxprops_furniture_kitchencabinet11_a", 8.595, wy + 0.75, 0, 270, LIV);
        Fronts(k.F(LIV), st, 'E', 6.6, 2.0, 4.8, 0.09, 0.86, 4, 2); Fronts(k.F(LIV), st, 'W', 5.4, 2.0, 4.8, 0.09, 0.86, 4);
        k.Blk(LIV, st.Furn, 5.4, 2.0, 0, 6.6, 4.8, 0.88, false); k.Blk(LIV, st.Accent, 5.2, 1.9, 0.88, 6.8, 4.9, 0.94);
        foreach (double sy in new[] { 2.6, 3.9 }) k.E("apa_mp_h_yacht_barstool_01", 4.6, sy, 0, 90, LIV);
        k.E("ex_mp_h_acc_fruitbowl_02", 6.0, 3.4, 0.94, 0, LIV);
        k.Down(LIV, -5.6, 0.4, 8.6, 7.6, 2.8);
        // bedroom: the bed against the hall wall, facing the east window
        k.Blk(BED, st.Feature, 2.1, -4.85, 0, 2.15, -0.15, 2.8, false);                            // a panelled wall behind the bed
        k.E("apa_mp_h_bed_wide_05", 2.15, -2.5, 0, 90, BED);
        k.E("apa_mp_h_acc_rugwoolm_03", 4.45, -2.5, 0.005, 90, BED); k.E("hei_heist_stn_benchshort", 5.25, -2.5, 0, 90, BED);
        k.E("apa_mp_h_bed_chestdrawer_02", 6.55, -0.15, 0.6, 0, BED); k.E("apa_mp_h_acc_artwallm_03", 6.55, -0.12, 2.1, 0, BED); k.E("ex_mp_h_acc_candles_01", 6.2, -0.45, 1.2, 0, BED);
        k.E("apa_mp_h_acc_artwallm_04", 4.6, -4.88, 1.9, 180, BED);
        k.E("apa_mp_h_yacht_side_table_01", 2.45, -4.4, 0, 90, BED); k.E("apa_mp_h_yacht_table_lamp_01", 2.45, -4.4, 0.5, 0, BED);
        k.E("apa_mp_h_yacht_side_table_01", 2.45, -0.6, 0, 90, BED); k.E("apa_mp_h_yacht_table_lamp_01", 2.45, -0.6, 0.5, 0, BED);
        k.E("dnxprops_furniture_wardrobelarge01_a", 7.5, -4.6, 0, 180, BED);
        k.E("apa_mp_h_yacht_armchair_01", 8.2, -1.65, 0, 315, BED);
        FakeWindowY(k, BED, -3.6, -1.8, 9, -1);
        k.Down(BED, 2.4, -4.6, 8.6, -0.4, 2.4);
        // bathroom
        k.E("apa_mp_h_bathtub_01", -5.5, -2.6, 0, 0, BTH);
        k.E("dnxprops_furniture_toilet01_a", -2.0, -4.55, 0, 180, BTH);
        k.E("dnxprops_furniture_bathroomsink01_a", -3.4, -4.62, 0, 180, BTH); k.E("dnxprops_home_mirror03_a", -3.4, -4.88, 1.6, 180, BTH);
        k.E("dnxprops_furniture_shower01_a", -1.5, -0.55, 0, 0, BTH);
        k.E("apa_mp_h_acc_plant_tall_01", -5.45, -0.55, 0, 0, BTH); k.E("ex_mp_h_acc_artwallm_04", -3.6, -0.12, 1.75, 0, BTH);
        k.E("apa_mp_h_acc_rugwools_03", -3.4, -3.2, 0.005, 90, BTH); k.E("apa_mp_h_stn_chairstool_12", -4.5, -1.9, 0, 0, BTH);
        k.Bath(BTH, -5.6, -4.6, -1.4, -0.4);
        var acts = new List<AptAct>
        {
            Seat('T', -4.2, 4.3, 0), Seat('T', -3.5, 4.3, 0), Seat('T', -2.8, 4.3, 0),
            Seat('C', -5.2, 2.6, 90),
            new('D', 7.25, 3.4, 0, 90),
            new('P', -3.2, 7.4, 0, 0),
            BedAt(2.15, -2.5, 90), Seat('C', 8.2, -1.65, 315),
            new('W', 7.5, -3.75, 0, 180),
            new('S', -1.5, -0.55, 0, 180),
        };
        foreach (double cx in new[] { 0.8, 2.8 }) { acts.Add(Seat('C', cx, 4.6, 180)); acts.Add(Seat('C', cx, 6.6, 0)); }
        foreach (double sy in new[] { 2.6, 3.9 }) acts.Add(Seat('C', 4.6, sy, 90, 0.78));
        CustomAptActs[name] = acts;
        return FinishApt(k, VILLA_POINTS);
    }

    // ================================================================ Paleto Cottage (the houses in the village, under the city like
    // Rockstar's own Paleto houses): a hall, a living room with a fireplace and an open kitchen, the bedroom, the bathroom
    static readonly AptPoints COTTAGE_POINTS = new() { SpX = 0, SpY = -2.9, SpZ = 0, SpH = 0, AX = 0, AY = -3.75, AZ = -0.5, BX = 0, BY = -2.7, BZ = 2.3, W = 2.4 };
    static string BuildPaletoCottage(string style)
    {
        string name = "islaneon_cottage_" + style;
        if (Mlos.Any(x => x.Name == name)) return name;
        var st = RuralStyles().First(s => s.Code == style);
        var rooms = new List<ORoom>
        {
            new() { Name = "Hall_RM", Tc = TC_LIV, X0 = -1.5, Y0 = -4, X1 = 1.5, Y1 = 0 },
            new() { Name = "Living_RM", Tc = TC_LIV, X0 = -7, Y0 = 0, X1 = 5, Y1 = 7 },
            new() { Name = "Bedroom_RM", Tc = TC_BED, X0 = 1.5, Y0 = -4, X1 = 7, Y1 = 0 },
            new() { Name = "Bath_RM", Tc = TC_BATH, X0 = -5, Y0 = -4, X1 = -1.5, Y1 = 0 },
            new() { Name = "Planning_RM", Tc = TC_PLAN, X0 = 5, Y0 = 0, X1 = 9, Y1 = 7 },
        };
        int HAL = 1, LIV = 2, BED = 3, BTH = 4, PLN = 5;
        var ops = new List<Opening>
        {
            new('y', 0, -1.0, 1.0, 2.4, HAL, LIV, 0),
            new('y', 0, 1.75, 2.85, 2.2, BED, LIV, 0),     // west of the bed
            new('x', -1.5, -3.4, -2.3, 2.2, BTH, HAL, 0),
            new('x', 5, 1.0, 2.2, 2.2, LIV, PLN, 0),
        };
        var looks = new Dictionary<int, SuiteLook>
        {
            [HAL] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 1, Lower = st.Panel, Upper = st.Upper, Soffit = false },
            [LIV] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 1, Lower = st.Panel, Upper = st.Upper, Soffit = false },
            [BED] = new() { Floor = st.Carpet, FloorT = 3.0, Mode = 1, Lower = st.Panel, Upper = st.Upper, UpperT = 2.0, Soffit = false },
            [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 1, Lower = st.Stone, Upper = st.Upper, Soffit = false },
            [PLN] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 1, Lower = st.Panel, Upper = st.Upper, Soffit = false },
        };
        var k = StartApt(name, st, rooms, ops, looks, 2.9, 2.6, "islaneon_cottage_" + style);
        // timber beams across the living room
        for (double by = 1.4; by < 7; by += 1.8) k.Blk(LIV, st.Furn, -6.9, by - 0.1, k.H - 0.22, 4.9, by + 0.1, k.H, false);
        k.FrontDoor(HAL, 0, -4, 1);
        k.E("prop_coathook_01", 1.38, -2.4, 1.6, 270, HAL);   // (the plant stood in the doorway: the hall is too small for it)
        k.Down(HAL, -1.2, -3.6, 1.2, -0.4, 1.6);
        // living: the fireplace on the west wall, the sofa facing it, armchairs, a rug, windows
        FireplaceY(k, LIV, -7, 3.5, 1);
        k.E("hei_heist_stn_sofa3seat_02", -3.6, 3.5, 0, 270, LIV);   // facing the fire (west)
        k.E("apa_mp_h_tab_coffee_05", -5.0, 3.5, 0, 90, LIV);
        k.E("apa_mp_h_stn_chairarm_23", -5.4, 6.0, 0, 20, LIV); k.E("apa_mp_h_stn_chairarm_23", -5.4, 1.0, 0, 160, LIV);
        k.E("hei_heist_acc_rugwooll_02", -4.3, 3.5, 0.005, 0, LIV);   // clear of the hearth
        k.E("apa_mp_h_lit_floorlamp_17", -4.4, 6.5, 0, 0, LIV); k.E("dnxprops_furniture_bookshelflarge01_a", -2.35, 6.65, 0, 0, LIV);
        k.E("apa_mp_h_str_sideboardm_03", -3.0, 0.3, 0, 180, LIV); k.E("apa_mp_h_acc_artwallm_02", -3.0, 0.12, 1.85, 180, LIV);   // along the hall's wall
        k.E("apa_mp_h_lit_lamptable_17", -3.9, 0.45, 1.0, 180, LIV); k.E("ex_mp_h_acc_box_trinket_01", -2.2, 0.45, 1.0, 170, LIV);
        FakeWindowX(k, LIV, -6.0, -3.6, 7, -1); FakeWindowX(k, LIV, -1.1, 0.8, 7, -1);   // clear of the kitchen run (x 1.0..)
        // kitchen (east part): units along the north wall, a farmhouse table
        // the run ends with the fridge at the east wall (it stood half inside the last cabinet); the table and its pendant
        // between two beams (the pendant hung through one)
        double kx = 0.955;
        foreach (var (arch, w) in new[] { ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchenoven01_a", 0.9), ("dnxprops_furniture_kitchencabinet03_a", 1.5) })
        { k.E(arch, kx + w / 2, 6.555, 0, 0, LIV); kx += w; }   // (they stood with their backs to the room)
        k.E("dnxprops_furniture_kitchenfridgelarge01_a", kx + 0.45, 6.555, 0, 0, LIV);
        k.E("dnxprops_furniture_kitchencabinet07_a", 1.705, 6.555, 0, 0, LIV); k.E("dnxprops_furniture_kitchencabinet07_a", 3.205, 6.555, 0, 0, LIV);
        k.Blk(LIV, st.Accent, 0.955, 6.865, 0.94, 3.955, 6.9, 1.5, false);
        k.E("hei_heist_din_table_04", 2.6, 4.1, 0, 0, LIV);
        foreach (double cx in new[] { 2.0, 3.2 }) { k.E("hei_heist_din_chair_01", cx, 3.3, 0, 180, LIV); k.E("hei_heist_din_chair_01", cx, 4.9, 0, 0, LIV); }
        k.E("prop_kettle", 1.3, 6.6, 0.95, 0, LIV); k.E("hei_heist_kit_coffeemachine_01", 3.75, 6.6, 0.95, 0, LIV); k.E("ex_mp_h_acc_fruitbowl_02", 2.6, 4.1, 0.8, 0, LIV);
        k.Pend("hei_heist_lit_lightpendant_01", 2.6, 4.1, LIV);
        k.Down(LIV, -6.6, 0.4, 4.6, 6.6, 2.6);
        // bedroom
        k.E("apa_mp_h_bed_double_08", 4.3, -0.1, 0, 0, BED);
        k.E("apa_mp_h_tab_sidesml_02", 5.65, -0.45, 0, 0, BED); k.E("apa_mp_h_lit_lamptablenight_16", 5.65, -0.45, 0.45, 0, BED);
        k.E("apa_mp_h_acc_rugwools_03", 4.3, -2.65, 0.005, 90, BED); k.E("apa_mp_h_acc_artwallm_03", 4.3, -0.12, 2.05, 0, BED); k.E("ex_mp_h_acc_artwallm_04", 4.3, -3.88, 1.8, 180, BED);
        k.E("apa_mp_h_str_sideboards_02", 1.65, -2.3, 0, 90, BED); k.E("ex_mp_h_acc_artwallm_02", 1.62, -2.3, 1.8, 90, BED); k.E("ex_mp_h_acc_candles_01", 1.85, -2.8, 0.8, 0, BED);
        k.E("dnxprops_furniture_wardrobesmall01_a", 6.65, -0.9, 0, 270, BED);   // north of the window
        FakeWindowY(k, BED, -3.4, -1.6, 7, -1);
        k.Down(BED, 1.8, -3.6, 6.6, -0.4, 2.2);
        // bathroom
        k.E("dnxprops_furniture_shower01_a", -4.4, -3.4, 0, 180, BTH);
        k.E("dnxprops_furniture_toilet01_a", -3.0, -3.55, 0, 180, BTH);
        k.E("dnxprops_furniture_bathroomsink01_a", -4.6, -1.0, 0, 90, BTH); k.E("dnxprops_home_mirror03_a", -4.88, -1.0, 1.6, 90, BTH);
        k.E("ex_mp_h_acc_artwallm_03", -2.7, -0.12, 1.85, 0, BTH); k.E("apa_mp_h_acc_rugwools_03", -3.3, -1.4, 0.005, 90, BTH);
        k.E("apa_mp_h_stn_chairstool_12", -2.1, -0.5, 0, 0, BTH);
        k.Bath(BTH, -4.7, -3.7, -1.8, -0.3);
        // planning room (a back room)
        k.E("hei_heist_din_table_07", 7.0, 3.6, 0, 90, PLN);
        k.E("ex_prop_offchair_exec_02", 6.0, 3.6, 0.6, 90, PLN); k.E("ex_prop_offchair_exec_02", 8.0, 3.6, 0.6, 270, PLN);
        k.E("ex_prop_ex_tv_flat_01", 7.0, 6.88, 1.3, 0, PLN);
        k.E("dnxprops_furniture_bookshelflarge01_a", 8.6, 0.95, 0, 270, PLN);
        k.E("apa_mp_h_str_sideboards_01", 8.75, 5.65, 0, 270, PLN); k.E("apa_mp_h_acc_artwallm_03", 8.88, 5.65, 1.95, 270, PLN); k.E("apa_mp_h_lit_lamptable_09", 8.6, 5.0, 0.95, 270, PLN);
        k.E("apa_mp_h_acc_artwallm_04", 5.12, 4.4, 1.85, 90, PLN);
        k.Pend("hei_heist_lit_lightpendant_01", 7.0, 3.6, PLN);
        k.Down(PLN, 5.4, 0.4, 8.6, 6.6, 2.2);
        var acts = new List<AptAct>
        {
            Seat('C', -3.7, 2.8, 270), Seat('C', -3.7, 3.5, 270), Seat('C', -3.7, 4.2, 270),
            Seat('C', -5.4, 6.0, 20), Seat('C', -5.4, 1.0, 160),
            new('D', 2.0, 5.55, 0, 0),
            BedAt(4.3, -0.1, 0, 2.75),
            new('W', 5.9, -0.9, 0, 270),
            new('S', -4.4, -3.4, 0, 0),
            new('P', 7.0, 5.7, 0, 0),
            Seat('C', 6.0, 3.6, 90), Seat('C', 8.0, 3.6, 270),
        };
        foreach (double cx in new[] { 2.0, 3.2 }) { acts.Add(Seat('C', cx, 3.3, 180)); acts.Add(Seat('C', cx, 4.9, 0)); }
        CustomAptActs[name] = acts;
        return FinishApt(k, COTTAGE_POINTS);
    }

    // ================================================================ Cabin Studio (the small village house): one room with a
    // bed corner, a sofa and a kitchenette, a shower room
    static readonly AptPoints CABIN_POINTS = new() { SpX = 0, SpY = -2.3, SpZ = 0, SpH = 0, AX = 0, AY = -3.25, AZ = -0.5, BX = 0, BY = -2.2, BZ = 2.3, W = 2.2 };
    static string BuildCabinStudio(string style)
    {
        string name = "islaneon_cabin_" + style;
        if (Mlos.Any(x => x.Name == name)) return name;
        var st = RuralStyles().First(s => s.Code == style);
        var rooms = new List<ORoom>
        {
            new() { Name = "Studio_RM", Tc = TC_LIV, X0 = -4.5, Y0 = -3.5, X1 = 4.5, Y1 = 4.5 },
            new() { Name = "Bath_RM", Tc = TC_BATH, X0 = 4.5, Y0 = -3.5, X1 = 7.5, Y1 = 0 },
        };
        int STU = 1, BTH = 2;
        var ops = new List<Opening> { new('x', 4.5, -2.8, -1.8, 2.2, STU, BTH, 0) };
        var looks = new Dictionary<int, SuiteLook>
        {
            [STU] = new() { Floor = st.WoodFloor, FloorT = 2.0, Mode = 1, Lower = st.Panel, Upper = st.Upper, Soffit = false },
            [BTH] = new() { Floor = st.Stone, FloorT = st.StoneT, Mode = 1, Lower = st.Accent, Upper = st.Upper, Soffit = false },
        };
        var k = StartApt(name, st, rooms, ops, looks, 2.8, 2.5, "islaneon_cabin_" + style);
        k.FrontDoor(STU, 0, -3.5, 1);
        // bed corner (north-east)
        k.E("apa_mp_h_bed_double_08", 3.05, 4.4, 0, 0, STU);
        k.E("apa_mp_h_tab_sidesml_02", 1.45, 4.15, 0, 0, STU); k.E("apa_mp_h_lit_lamptablenight_16", 1.45, 4.15, 0.45, 0, STU);
        // sofa and TV (west)
        k.E("hei_heist_stn_sofa2seat_02", -3.9, 1.0, 0, 90, STU);     // facing east, to the TV
        k.E("apa_mp_h_tab_coffee_05", -2.6, 1.0, 0, 90, STU);
        k.E("ex_prop_ex_tv_flat_01", -0.6, 1.0, 1.25, 270, STU);      // facing west, to the sofa
        k.Blk(STU, st.Furn, -0.95, -0.2, 0, -0.52, 2.2, 0.48);
        Fronts(k.F(STU), st, 'W', -0.95, -0.2, 2.2, 0.06, 0.46, 4);
        k.Blk(STU, st.Panel, -0.52, -0.25, 0, -0.42, 2.25, 2.55); k.Blk(STU, st.Dark, -0.53, -0.26, 2.55, -0.41, 2.26, 2.57, false);   // the screen hangs on a partition
        k.E("dnxprops_furniture_bookshelflarge01_a", -0.2, 1.0, 0, 90, STU);                         // a bookcase on its other side, towards the bed
        k.E("apa_mp_h_acc_rugwools_03", 2.8, 1.45, 0.005, 90, STU); k.E("apa_mp_h_acc_artwallm_03", 3.05, 4.38, 2.0, 0, STU);
        k.E("ex_mp_h_acc_artwallm_02", -2.5, -3.38, 1.85, 180, STU); k.E("apa_mp_h_lit_floorlamp_17", -4.0, -0.7, 0, 0, STU);
        k.E("hei_heist_acc_rugwooll_02", -2.6, 1.0, 0.005, 0, STU);
        // kitchenette along the south wall (east of the door)
        double kx = 0.75;
        foreach (var (arch, w) in new[] { ("dnxprops_furniture_kitchencabinet01_a", 0.6), ("dnxprops_furniture_kitchenoven02_a", 0.9) })
        { k.E(arch, kx + w / 2, -3.055, 0, 180, STU); kx += w; }   // (they stood with their backs to the room)
        k.E("dnxprops_furniture_kitchenfridgelarge01_a", kx + 0.45, -3.055, 0, 180, STU);
        k.E("dnxprops_furniture_kitchencabinet07_a", 1.5, -3.055, 0, 180, STU); k.Blk(STU, st.Accent, 0.75, -3.4, 0.94, 2.25, -3.35, 1.5, false);
        k.E("prop_kettle", 0.95, -3.05, 0.95, 180, STU);
        k.E("hei_heist_din_table_04", -2.5, -1.8, 0, 0, STU);
        k.E("hei_heist_din_chair_01", -3.1, -1.0, 0, 0, STU); k.E("hei_heist_din_chair_01", -1.9, -1.0, 0, 0, STU);
        FakeWindowX(k, STU, -3.6, -1.6, 4.5, -1); FakeWindowY(k, STU, 0.5, 2.3, 4.5, -1);
        k.E("dnxprops_furniture_wardrobesmall01_a", -0.45, 4.12, 0, 0, STU);   // the wardrobe on the north wall, west of the bed
        k.Down(STU, -4.2, -3.2, 4.2, 4.2, 2.4);
        // shower room
        k.E("dnxprops_furniture_shower01_a", 7.0, -0.5, 0, 0, BTH);
        k.E("ex_mp_h_acc_artwallm_04", 5.5, -0.12, 1.85, 0, BTH); k.E("apa_mp_h_acc_rugwools_bed003", 5.75, -1.65, 0.005, 0, BTH);
        k.E("dnxprops_furniture_toilet01_a", 7.05, -3.0, 0, 270, BTH);
        k.E("dnxprops_furniture_bathroomsink01_a", 5.4, -3.25, 0, 180, BTH); k.E("dnxprops_home_mirror03_a", 5.4, -3.48, 1.6, 180, BTH);
        k.Bath(BTH, 4.7, -3.3, 7.3, -0.2);
        CustomAptActs[name] = new List<AptAct>
        {
            Seat('T', -3.8, 0.5, 90), Seat('T', -3.8, 1.5, 90),
            Seat('C', -3.1, -1.0, 0), Seat('C', -1.9, -1.0, 0),
            new('D', 2.0, -2.0, 0, 180),
            BedAt(3.05, 4.4, 0, 2.75),
            new('W', -0.45, 3.35, 0, 0),
            new('S', 7.0, -0.5, 0, 180),
        };
        return FinishApt(k, CABIN_POINTS);
    }

    // the custom interiors per kind: kind -> builds (once) and returns the MLO archetype name
    static string BuildCustomApt(string kind)
    {
        if (kind.StartsWith("loft_")) return BuildSkylineLoft(kind.Substring(5));
        if (kind.StartsWith("ocean_")) return BuildOceanPenthouse(kind.Substring(6));
        if (kind.StartsWith("villa_")) return BuildCoastalVilla(kind.Substring(6));
        if (kind.StartsWith("cottage_")) return BuildPaletoCottage(kind.Substring(8));
        if (kind.StartsWith("cabin_")) return BuildCabinStudio(kind.Substring(6));
        return null;
    }
}
