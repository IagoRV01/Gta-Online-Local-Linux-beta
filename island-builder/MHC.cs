// The Mile High Club (dt1_21), finished: GTA leaves it as a bare concrete frame with cranes. This wraps the frame in a
// finished skin (blue glass tower, lit crown, helipad, office wing, glazed podium), builds an executive office on the
// 243 m floor (SecuroServ style) and a round car-lift garage under it. Everything is in the tower's own frame:
// u across, v along, rotated by MHC_H about (MHC_X, MHC_Y) (world coordinates). GoriOnline hides the construction props.
static partial class Build
{
    public const double MHC_X = -158.5, MHC_Y = -982.0, MHC_H = -18.0;   // tower centre (world) and heading
    public const double MHCG_DOOR_U0 = 50, MHCG_DOOR_U1 = 58;   // the office garage's vehicle entrance, north face of the podium (v 47.5)
    public static double MhcGarageDoorZ = 28.3;
    public const double MHC_OFFICE_Z = 243.35, MHC_GAR_Z = -45.0;   // the base frame had a slab here
    static readonly int[] CM = { 235, 60, 0, 255 }, CMI = { 200, 140, 0, 255 };

    // the frame the u/v helpers (BlockR, CollR, PropR...) work in: the Mile High Club's, or another block's while it is built
    // (Hawick.cs switches it to Hawick Gardens and back)
    static double FrX = MHC_X, FrY = MHC_Y, FrH = MHC_H;
    static (double x, double y) MhcW(double u, double v)                 // frame -> world
    {
        double r = FrH * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r);
        return (FrX + u * c - v * s, FrY + u * s + v * c);
    }
    // a collision box in the tower frame (rotated), into its own collision file
    static void CollR(double u0, double v0, double z0, double u1, double v1, double z1, int mat, (int, int) key)
    {
        var c = Colls.TryGetValue(key, out var cc) ? cc : Colls[key] = new Coll();
        int b = c.Vs.Count;
        double[] us = { u0, u1 }, vs = { v0, v1 }, zs = { z0, z1 };
        for (int k = 0; k < 8; k++) { var w = MhcW(us[k & 1], vs[(k >> 1) & 1]); c.Vs.Add((w.x, w.y, zs[k >> 2])); }
        int[][] f = { new[] { 0, 2, 3, 1 }, new[] { 4, 5, 7, 6 }, new[] { 0, 1, 5, 4 }, new[] { 2, 6, 7, 3 }, new[] { 0, 4, 6, 2 }, new[] { 1, 3, 7, 5 } };
        foreach (var q in f) { c.Tris.Add((b + q[0], b + q[1], b + q[2], mat)); c.Tris.Add((b + q[0], b + q[2], b + q[3], mat)); }
    }
    // outward walls of a box (model frame = tower frame), uv in metres with floor lines continuous in z
    static void SkinR(Model md, string tpl, Dictionary<string, string> tex, double u0, double v0, double z0, double u1, double v1, double z1, double tw, double th, int[] c, bool top = false)
    {
        var p = md.Get(tpl, tex);
        double h = z1 - z0, vz = -z1 / th;
        Rect(p, u0, v0, z0, u1 - u0, 0, 0, 0, 0, h, tw, th, 0, vz, -1, -1, c);
        Rect(p, u1, v1, z0, u0 - u1, 0, 0, 0, 0, h, tw, th, 0.3, vz, -1, -1, c);
        Rect(p, u1, v0, z0, 0, v1 - v0, 0, 0, 0, h, tw, th, 0.6, vz, -1, -1, c);
        Rect(p, u0, v1, z0, 0, v0 - v1, 0, 0, 0, h, tw, th, 0.1, vz, -1, -1, c);
        if (top) Rect(p, u0, v0, z1, u1 - u0, 0, 0, 0, v1 - v0, 0, tw, tw, 0, 0, -1, -1, c);
    }
    static void TopR(Model md, string tpl, Dictionary<string, string> tex, double u0, double v0, double u1, double v1, double z, double t, int[] c, bool down = false)
    {
        var p = md.Get(tpl, tex);
        if (!down) Rect(p, u0, v0, z, u1 - u0, 0, 0, 0, v1 - v0, 0, t, t, 0, 0, -1, -1, c);
        else Rect(p, u0, v1, z, u1 - u0, 0, 0, 0, v0 - v1, 0, t, t, 0, 0, -1, -1, c);
    }
    // a solid block (all faces) in the tower frame, e.g. furniture and walls
    static void BlockR(Model md, string tpl, Dictionary<string, string> tex, double u0, double v0, double z0, double u1, double v1, double z1, double t, int[] c, (int, int)? coll = null, int mat = M_PLASTER)
    {
        if (u0 > u1) (u0, u1) = (u1, u0);     // given the other way round, its faces looked inwards and the game did not draw them
        if (v0 > v1) (v0, v1) = (v1, v0);
        if (z0 > z1) (z0, z1) = (z1, z0);
        SkinR(md, tpl, tex, u0, v0, z0, u1, v1, z1, t, t, c, true);
        TopR(md, tpl, tex, u0, v0, u1, v1, z0, t, c, true);
        if (coll is (int, int) k) CollR(u0, v0, z0, u1, v1, z1, mat, k);
    }
    static void PaneR(Model md, double u0, double v0, double u1, double v1, double z0, double z1, string tpl = "fhclear")   // glass, both faces
    {
        var g = md.Get(tpl);
        double du = u1 - u0, dv = v1 - v0, l = Math.Sqrt(du * du + dv * dv);
        Rect(g, u0, v0, z0, du, dv, 0, 0, 0, z1 - z0, l, z1 - z0, 0, 0, 1, 1, CGlass);
        Rect(g, u1, v1, z0, -du, -dv, 0, 0, 0, z1 - z0, l, z1 - z0, 0, 0, 1, 1, CGlass);
    }
    static void PropR(string arch, double u, double v, double z, double yaw, float lod = 80)
    {
        var w = MhcW(u, v);
        Ents.Add((arch, w.x, w.y, z, FrH + yaw, lod));
    }
    static void Lamp(Model md, double u, double v, double z, double w, double d) =>
        Rect(md.Get("fhlight"), u - w / 2, v + d / 2, z - 0.01, w, 0, 0, 0, -d, 0, w, d, 0, 0, 1, 1, CLit);

    static void BuildMhc()
    {
        var kT = (98, 98);
        var glass = Tex("dt1_03_rsnos_window_0004", "dt1_04_rsn_mc_window_0001_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
        var dark = Tex("dt1_05_rsn_dc_window_hr_mission_0002", "dt1_05_rsn_dc_window_hr_mission_0002_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
        var conc = Tex("dt1_00_rsn_cmk_wall01", "dt1_00_rsn_cmk_wall01_n");
        var roof = Tex("dt1_06_concrete_dry_roof", "dt1_06_concrete_dry_roof_n");
        double ox = MHC_X - WX, oy = MHC_Y - WY;

        // ---- exterior skin (Facade.cs): curtain walls with fins and slab bands, stone at street level
        var ext = new Model { Name = "islaneon_mhc_ext", Txd = "islaneon_txd", OX = ox, OY = oy, Lod = 3000 };
        double T0 = -27.5, T1 = 28.5, V0 = -46.5, V1 = 50.5;                       // tower footprint (u, v)
        double FH = (MHC_OFFICE_Z - 48) / 48;                                        // storey height: a slab line at the office floor
        var gran = FacGranite();
        // podium: storefront at street level (granite piers, the lobby doors, the garage entrance on the north street),
        // a granite fascia, marble and glass above, a coping; the roof is a terrace
        double gzS = PlazaAt(0, -48.6), gzN = PlazaAt((MHCG_DOOR_U0 + MHCG_DOOR_U1) / 2, 48.6);
        if (double.IsNaN(gzS)) gzS = 26.9; if (double.IsNaN(gzN)) gzN = 28.2;
        MhcGarageDoorZ = gzN + 0.07;
        var ks = FrameKit("mhc_base", 27, 3000, 320); StreetFront(ks, "travertine", 'S', -28, -47.5, 84.5, 47.5, 26.4, 33.0, 6, new[] { (-4.0, 4.0) }, kT);
        StreetFront(ks, "travertine", 'N', -28, -47.5, 84.5, 47.5, 26.4, 33.0, 6, new[] { (MHCG_DOOR_U0, MHCG_DOOR_U1) }, kT);
        StreetFront(ks, "travertine", 'W', -28, -47.5, 84.5, 47.5, 26.4, 33.0, 6, new (double, double)[0], kT);
        StreetFront(ks, "travertine", 'E', -28, -47.5, 84.5, 47.5, 26.4, 33.0, 6, new (double, double)[0], kT);
        Band(ext, gran, -28, -47.5, 84.5, 47.5, 0.35, 33.0, 34.2, 3);
        WaveFins(ks, "travertine", -28, -47.5, 84.5, 47.5, 34.2, 47.6, 3, "SNEW"); ks.Done();
        Band(ext, gran, -28, -47.5, 84.5, 47.5, 0.3, 47.6, 48.4, 3);
        TopR(ext, "stucco", roof, -28, -47.5, 84.5, 47.5, 48.0, 8, CM);
        // the lobby doors (south, onto the promenade): glass in an aluminium frame, the canopy over them
        var al = FacAlu();
        Rect(ext.Get("fhglass", GlassTex()), -3.5, -47.55, gzS, 7, 0, 0, 0, 0, 3.0, 1, 1, 0, 0, 1, 1, CLit);
        FaceR(ext, FacDark(), 'S', -28, -47.5, 84.5, 47.5, -4.0, 4.0, gzS + 3.15, 33.0, 7, 33.0 - 26.4, 26.4, CM);
        FaceR(ext, Tex("nk_vw_pent_black_01_ab", "xj_iedlc_flatnormal_n", "nk_vw_pent_black_gloss_01_s"), 'S', -28, -47.4, 84.5, 47.5, -4.3, 4.3, 26.4, gzS + 3.15, 7, 4, 26.4, CM);
        BlockR(ext, "stucco", al, -3.7, -47.65, gzS, -3.5, -47.45, gzS + 3.15, 1, CM); BlockR(ext, "stucco", al, 3.5, -47.65, gzS, 3.7, -47.45, gzS + 3.15, 1, CM);
        BlockR(ext, "stucco", al, -3.7, -47.65, gzS + 3.0, 3.7, -47.45, gzS + 3.15, 1, CM); BlockR(ext, "stucco", al, -0.04, -47.62, gzS, 0.04, -47.48, gzS + 3.0, 1, CM);
        BlockR(ext, "stucco", gran, -8, -53.5, gzS + 4.2, 8, -47.5, gzS + 4.7, 4, CM, kT, M_CONCRETE);   // entrance canopy
        // the office garage's entrance on the north street: a recess with the shutter, the parking sign
        CarRecess(ext, 'N', 47.5, MHCG_DOOR_U0, MHCG_DOOR_U1, 3.0, MhcGarageDoorZ, 4.6, "isn_mhc_parking");
        // podium walls (hollow, like the base game's), cut round the garage recess
        double gz1 = MhcGarageDoorZ + 4.6;
        CollR(-28, -47.5, 26.4, 84.5, -46.9, 48, M_CONCRETE, kT);
        CollR(-28, 46.9, 26.4, MHCG_DOOR_U0 - 0.3, 47.5, 48, M_CONCRETE, kT); CollR(MHCG_DOOR_U1 + 0.3, 46.9, 26.4, 84.5, 47.5, 48, M_CONCRETE, kT);
        CollR(MHCG_DOOR_U0 - 0.3, 46.9, gz1, MHCG_DOOR_U1 + 0.3, 47.5, 48, M_CONCRETE, kT);
        CollR(MHCG_DOOR_U0 - 0.3, 44.2, 26.4, MHCG_DOOR_U0, 47.5, gz1, M_CONCRETE, kT); CollR(MHCG_DOOR_U1, 44.2, 26.4, MHCG_DOOR_U1 + 0.3, 47.5, gz1, M_CONCRETE, kT);
        CollR(MHCG_DOOR_U0, 44.2, 26.4, MHCG_DOOR_U1, 44.5, gz1, M_CONCRETE, kT);
        CollR(MHCG_DOOR_U0, 44.2, MhcGarageDoorZ - 1.0, MHCG_DOOR_U1, 47.5, MhcGarageDoorZ, M_CONCRETE, kT);
        CollR(MHCG_DOOR_U0 - 0.3, 44.2, gz1, MHCG_DOOR_U1 + 0.3, 47.5, gz1 + 0.3, M_CONCRETE, kT);
        CollR(-28, -47.5, 26.4, -27.4, 47.5, 48, M_CONCRETE, kT); CollR(83.9, -47.5, 26.4, 84.5, 47.5, 48, M_CONCRETE, kT);
        // east office wing: curtain wall, a granite parapet
        var kb = FrameKit("mhc_body", 28, 3000, 320); OfficeBlock(kb, 28.5, -43, 84, 44.5, 48, 119, FH, "SNE", null, false);
        TopR(ext, "stucco", roof, 28.5, -43, 84, 44.5, 119, 8, CM);
        Band(ext, gran, 28.5, -43, 84, 44.5, 0.3, 119, 120.4, 3, "SNE", true);
        CollR(28.5, -43, 48, 84, 44.5, 119, M_CONCRETE, kT);
        CollR(-28, -47.5, 47.5, 84.5, 47.5, 48, M_CONCRETE, kT);                                        // podium roof
        // the tower: curtain wall, fins and slab bands, granite corners, roof with a helipad, lit crown
        bool Own(double z) => z > MHC_OFFICE_Z - 1.0 && z < MHC_OFFICE_Z + 4.0; CurtainBlock(ext, T0, V0, T1, V1, MHC_OFFICE_Z, MHC_OFFICE_Z + FH, FH, "SNEW");   // the office storey keeps its old glass
        OfficeBlock(kb, T0, V0, T1, V1, 48, 258, FH, "SNEW", Own); RoofScape(kb, 29, -42.5, 83.5, 44, 119, true, 11); RoofScape(kb, -17, -8.5, 19, 44, 276, false, 12); kb.Done();
        TopR(ext, "stucco", FacDark(), T0, 47.4, T1, V1, 48, 8, CM, true);   // the tower's underside where it stands out over the north sidewalk
        // the office floor's outer glass keeps its collision (the office itself is an interior, MhcInteriors.cs)
        double oz0 = MHC_OFFICE_Z + 0.1, oz1 = MHC_OFFICE_Z + 4.6;
        CollR(T0, V0 - 0.05, oz0, T1, V0 + 0.05, oz1, M_CONCRETE, kT); CollR(T0, V1 - 0.05, oz0, T1, V1 + 0.05, oz1, M_CONCRETE, kT);
        CollR(T0 - 0.05, V0, oz0, T0 + 0.05, V1, oz1, M_CONCRETE, kT); CollR(T1 - 0.05, V0, oz0, T1 + 0.05, V1, oz1, M_CONCRETE, kT);
        // the tower is solid below and above the office floor (the base game's frame and its collision are removed, MhcStrip)
        CollR(T0, V0, 48, T1, V1, MHC_OFFICE_Z - 0.6, M_CONCRETE, kT);   // clear of the office interior: standing on its own floor puts you inside
        CollR(T0, V0, MHC_OFFICE_Z + 5.0, T1, V1, 258, M_CONCRETE, kT);
        // roof: helipad on the south half, the crown on the north half
        TopR(ext, "stucco", roof, T0, V0, T1, V1, 258, 8, CM);
        Band(ext, gran, T0, V0, T1, V1, 0.35, 258, 259.6, 3, "SNEW", true);
        CollR(T0, V0, 257.6, T1, V1, 258, M_CONCRETE, kT);
        var hp = ext.Get("stucco", Tex("isn_mhc_helipad", "isn_flat_n"));
        Rect(hp, -13, -42, 258.03, 26, 0, 0, 0, 26, 0, 1, 1, 0, 0, 1, 1, CM);
        SkinR(ext, "stucco", dark, -17.5, -9, 258, 19.5, 44.5, 276, 7, 6, CM);
        TopR(ext, "stucco", roof, -17.5, -9, 19.5, 44.5, 276, 8, CM);
        CollR(-17.5, -9, 258, 19.5, 44.5, 276, M_CONCRETE, kT);
        var crown = ext.Get("fhled", Led("cool"));   // (fhlight until 2026-11-15: that emissive does not light outdoors)
        foreach (double z in new[] { 270.5, 274.6 })
        {
            Rect(crown, -17.55, -9.05, z, 37.1, 0, 0, 0, 0, 0.6, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, 19.55, 44.55, z, -37.1, 0, 0, 0, 0, 0.6, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, 19.55, -9.05, z, 0, 53.6, 0, 0, 0, 0.6, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, -17.55, 44.55, z, 0, -53.6, 0, 0, 0, 0.6, 1, 1, 0, 0, 1, 1, CLit);
        }
        // ---- at night (2026-11-15, NightLights.cs): lit windows on a night-only model, LED lines up the tower's corners, red
        // beacons on the roof and the crown, the helipad's green edge lights, wall washers on the podium and up the tower
        var night = new Model { Name = "islaneon_mhc_night", Txd = "islaneon_txd", OX = ox, OY = oy, OZ = -0.01, Lod = 3000 };   // (shown at night by Gori Online, NightModelsTick)
        var nrnd = new Random(21);
        bool Office(double z) => z > MHC_OFFICE_Z - 1.0 && z < MHC_OFFICE_Z + 4.0;   // the office storey: its own interior
        CornerLeds(night, T0, V0, T1, V1, 48.5, 259.5);
        foreach (var (bu, bv) in new[] { (T0 + 0.6, V0 + 0.6), (T1 - 0.6, V0 + 0.6), (T0 + 0.6, V1 - 0.6), (T1 - 0.6, V1 - 0.6) }) Beacon(ext, bu, bv, 259.6);
        foreach (var (bu, bv) in new[] { (-17.0, -8.5), (19.0, -8.5), (-17.0, 44.0), (19.0, 44.0) }) Beacon(ext, bu, bv, 276.02);
        {   // the helipad: green lights along its edge
            var gl = ext.Get("fhled", Led("green"));
            for (int k = 0; k < 16; k++)
            {
                int side = k / 4; double t = (k % 4 + 0.5) / 4;
                double hu = side == 0 ? -13 + 26 * t : side == 1 ? 13.3 : side == 2 ? 13 - 26 * t : -13.3, hv = side == 0 ? -42.3 : side == 1 ? -42 + 26 * t : side == 2 ? -15.7 : -16 - 26 * t;
                BlockR(ext, "fhled", Led("green"), hu - 0.15, hv - 0.15, 258.0, hu + 0.15, hv + 0.15, 258.14, 1, CLit);
                if (k % 2 == 0) ext.Lights.Add(new Light { X = hu, Y = hv, Z = 258.4, Point = true, R = 40, G = 255, B = 90, Intensity = 3, Falloff = 4, Exp = 4, Hours = NIGHT_HOURS });
            }
            WallWash(ext, 0, -29, 262.5, 0, 0, 255, 250, 240, 6, 9, 70);   // the pad lit from the crown's foot, softly
        }
        for (double a = -24; a <= 84; a += 6)   // the podium's south and north faces, from the plaza
        {
            double zs = PlazaAt(a, -48.8), zn = PlazaAt(a, 48.8);
            if (!double.IsNaN(zs)) WallWash(ext, a, -48.8, zs + 0.15, 0, 0.12, 255, 228, 190, 14, 20, 30);
            if (!double.IsNaN(zn) && (a < MHCG_DOOR_U0 - 2 || a > MHCG_DOOR_U1 + 2)) WallWash(ext, a, 48.8, zn + 0.15, 0, -0.12, 255, 228, 190, 14, 20, 30);
        }
        for (double a = T0 + 4; a < T1 - 2; a += 8)   // up the tower from the podium roof
        {
            WallWash(ext, a, V0 - 1.0, 48.2, 0, 0.05, 210, 228, 255, 40, 70, 18);
            WallWash(ext, a, V1 + 1.0, 48.2, 0, -0.05, 210, 228, 255, 40, 70, 18);
        }
        for (double a = V0 + 4; a < V1 - 2; a += 8) WallWash(ext, T0 - 1.0, a, 48.2, 0.05, 0, 210, 228, 255, 40, 70, 18);
        Models.Add(night); Ents.Add((night.Name, MhcW(0, 0).x, MhcW(0, 0).y, 0.01, MHC_H, 3000));
        Console.WriteLine($"mhc night: {night.Parts.Sum(q => q.Verts.Count) / 4} lit quads, {ext.Lights.Count} lights");
        Models.Add(ext); var we = MhcW(0, 0); Ents.Add((ext.Name, we.x, we.y, 0, MHC_H, 3000));
        PropR("prop_radiomast01", 0, 30, 276.02, 0, 1500);

        BuildMhcSuite();         // our own executive suite (MhcSuite.cs)
        PlaceRockstarOffice();   // the office garage (Rockstar's imp_impexp_int_01, cloned); Rockstar's office only with ISLA_RKOFFICE=1
    }

    // out/mhc_data.h for GoriOnline: entrance, office, computer, garage origin and bays (world coordinates)
    static void WriteMhcData(string outDir)
    {
        var en = MhcW(0, -54.5); var of = MhcW(MhcSuiteSpawn.x, MhcSuiteSpawn.y); var pc = MhcW(MhcSuiteChair.x, MhcSuiteChair.y); var o = MhcW(0, 0);
        var t = new System.Text.StringBuilder("// Generated by IslandBuilder (MHC.cs, MhcInteriors.cs). Do not edit.\n#pragma once\n");
        t.Append($"static const float MHC_ENTRANCE[] = {{{F(en.x)}f, {F(en.y)}f, 28.0f, {F(MHC_H + 180)}f}};\n");
        t.Append($"static const float MHC_OFFICE[] = {{{F(of.x)}f, {F(of.y)}f, {F(MHC_OFFICE_Z + 1.0)}f, {F(MHC_H + MhcSuiteSpawn.h)}f}};   // arrival in the lift foyer\n");
        t.Append($"static const float MHC_COMPUTER[] = {{{F(pc.x)}f, {F(pc.y)}f, {F(MHC_OFFICE_Z)}f, {F(MHC_H + MhcSuiteChair.h)}f}};   // the boss's chair\n");
        t.Append("static const char *MHC_OFFICE_IPL = \"islaneon_mhc_office_s01\";   // our suite's styles s01..s03: islaneon_mhc_office_<style>\n");
        var gd = MhcW((MHCG_DOOR_U0 + MHCG_DOOR_U1) / 2, 52.0);   // 4.5 m out from the face: a car clears the recess
        t.Append($"static const float MHC_GARAGE_ENTRANCE[] = {{{F(gd.x)}f, {F(gd.y)}f, {F(MhcGarageDoorZ + 0.3)}f, {F(MHC_H)}f}};   // the garage's vehicle entrance, north street\n");
        t.Append("static const float MHC_GARAGE[][4] = {");
        foreach (var z in MHCG_Z) t.Append($"{{{F(o.x)}f, {F(o.y)}f, {F(z)}f, {F(MHC_H)}f}}, ");
        t.Append("};   // floors 1-3: imp_impexp_int_01 like every office garage\n");
        t.Append("static const char *MHC_GARAGE_IPL[] = {\"islaneon_mhc_cargarage_a\", \"islaneon_mhc_cargarage_b\", \"islaneon_mhc_cargarage_c\"};\n");
        File.WriteAllText(Path.Combine(outDir, "mhc_data.h"), t.ToString());
    }
}
