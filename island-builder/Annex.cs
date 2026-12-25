// The Mile High Club's annex: GTA leaves the low building south of the tower as a construction site (blue tarps, a red
// crane). It is finished here with the tower's look (blue glass, concrete bands, a dark glass lobby, a lit crown) and holds
// a new business, the Mile High Data Center, built like Rockstar's business interiors (Bunker, Facility, Agency):
//  - the data center: an MLO under the annex (IPL islaneon_dc_datacenter), entered on foot from the south street:
//    security lobby, server hall, operations room, the boss's office with the terminal, power & supplies room;
//    entity sets for the upgrades (dc_equipment_*, dc_staff_*, dc_security_*), the light colour (dc_lights_*),
//    the stock (dc_product_01..05) and the supplies (dc_supplies_01..05), driven by Gori Online like the Bunker's;
//  - its garage: the office garage MLO placed once more under the annex (IPL islaneon_dc_cargarage), with its own
//    vehicle entrance on the east street.
// Everything is in the tower frame (MhcW): the annex spans u ANX_U0..U1, v ANX_V0..V1.
static partial class Build
{
    public const double ANX_U0 = -20, ANX_U1 = 64, ANX_V0 = -118, ANX_V1 = -62, ANX_Z0 = 18, ANX_Z1 = 66;
    public const double DC_U = 22, DC_V = -98, DC_Z = -20, DCG_Z = -60;     // interiors' origin (tower frame) and floors
    public static (double x, double y, double h) DcSpawnL = (0, -27, 0), DcTerminalL = (0, 27.4, 180);
    public const double DCG_DOOR_V0 = -104, DCG_DOOR_V1 = -96;   // the garage's vehicle entrance on the east face
    public static double DcDoorZ = 23.8, DcGarageDoorZ = 25.2;   // street heights at the two doors (from the plaza)

    static void BuildAnnex()
    {
        var kT = (98, 98);
        var glass = Tex("dt1_03_rsnos_window_0004", "dt1_04_rsn_mc_window_0001_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
        var dark = Tex("dt1_05_rsn_dc_window_hr_mission_0002", "dt1_05_rsn_dc_window_hr_mission_0002_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
        var conc = Tex("dt1_00_rsn_cmk_wall01", "dt1_00_rsn_cmk_wall01_n");
        var roof = Tex("dt1_06_concrete_dry_roof", "dt1_06_concrete_dry_roof_n");
        var al = Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s");
        double U0 = ANX_U0, U1 = ANX_U1, V0 = ANX_V0, V1 = ANX_V1, Z0 = ANX_Z0, Z1 = ANX_Z1;
        var ext = new Model { Name = "islaneon_mhc_annex", Txd = "islaneon_txd", OX = MHC_X - WX, OY = MHC_Y - WY, Lod = 2500 };
        // street level (Facade.cs): dark glass between granite piers, the doors at the sidewalk's height, the garage recess
        // at the east street's height; a granite fascia, the tower's curtain wall above, a granite parapet
        double zd = PlazaAt(10, V0 - 1.6), zg = PlazaAt(U1 + 1.6, (DCG_DOOR_V0 + DCG_DOOR_V1) / 2);
        if (double.IsNaN(zd)) zd = 23.8; if (double.IsNaN(zg)) zg = 25.15;
        DcDoorZ = zd + 0.04; DcGarageDoorZ = zg + 0.07;
        var gran = FacGranite();
        var kd = FrameKit("mhc_data", 24, 2500, 300); StreetFront(kd, "microg", 'S', U0, V0, U1, V1, Z0, 30.0, 6, new[] { (6.0, 14.0) }, kT, false);
        StreetFront(kd, "microg", 'E', U0, V0, U1, V1, Z0, 30.0, 6, new[] { (DCG_DOOR_V0, DCG_DOOR_V1) }, kT, false);
        StreetFront(kd, "microg", 'N', U0, V0, U1, V1, Z0, 30.0, 6, new (double, double)[0], kT, false);
        StreetFront(kd, "microg", 'W', U0, V0, U1, V1, Z0, 30.0, 6, new (double, double)[0], kT, false);
        Band(ext, gran, U0, V0, U1, V1, 0.35, 30.0, 31.2, 3);
        double AFH = (Z1 - 31.2) / 8;
        DataBlock(kd, U0, V0, U1, V1, 31.2, Z1, 8, "SNEW"); kd.Box("black", -.4, V0 - 1.05, zd + 4.4, 20.4, V0 - .05, zd + 9.8); RoofScape(kd, 4.4, -113.6, 39.6, -82.4, Z1 + 7.5, false, 13); kd.Done();
        Band(ext, gran, U0, V0, U1, V1, 0.35, Z1, Z1 + 1.2, 3, "SNEW", true);
        TopR(ext, "stucco", roof, U0, V0, U1, V1, Z1 + 0.6, 8, CM);
        // rooftop plant rooms, like the tower's crown, with the same lit bands
        SkinR(ext, "stucco", dark, 4, -114, Z1 + 0.6, 40, -82, Z1 + 7.5, 7, 6, CM, true);
        var crown = ext.Get("fhlight", new() { ["DiffuseSampler"] = "isn_gar_neon_white" });
        foreach (double z in new[] { Z1 + 5.0, Z1 + 6.8 })
        {
            Rect(crown, 3.95, -114.05, z, 36.1, 0, 0, 0, 0, 0.4, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, 40.05, -81.95, z, -36.1, 0, 0, 0, 0, 0.4, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, 40.05, -114.05, z, 0, 32.1, 0, 0, 0, 0.4, 1, 1, 0, 0, 1, 1, CLit);
            Rect(crown, 3.95, -81.95, z, 0, -32.1, 0, 0, 0, 0.4, 1, 1, 0, 0, 1, 1, CLit);
        }
        // the building is solid, cut round the garage recess (u 61..64 at the east face)
        double RU = U1 - 3.0, gz1 = DcGarageDoorZ + 4.6;
        CollR(U0, V0, Z0, RU, V1, Z1 + 0.6, M_CONCRETE, kT);
        CollR(RU, V0, Z0, U1, DCG_DOOR_V0, Z1 + 0.6, M_CONCRETE, kT); CollR(RU, DCG_DOOR_V1, Z0, U1, V1, Z1 + 0.6, M_CONCRETE, kT);
        CollR(RU, DCG_DOOR_V0, gz1, U1, DCG_DOOR_V1, Z1 + 0.6, M_CONCRETE, kT);
        CollR(RU, DCG_DOOR_V0, Z0, U1, DCG_DOOR_V1, DcGarageDoorZ, M_CONCRETE, kT);
        CollR(4, -114, Z1 + 0.6, 40, -82, Z1 + 7.5, M_CONCRETE, kT);
        // the data center's entrance (south street): glass doors at the sidewalk, a black reveal, the canopy and the sign
        FaceR(ext, FacDark(), 'S', U0, V0, U1, V1, 6.0, 14.0, zd + 3.3, 30.0, 7, 30.0 - Z0, Z0, CM);
        FaceR(ext, Tex("nk_vw_pent_black_01_ab", "xj_iedlc_flatnormal_n", "nk_vw_pent_black_gloss_01_s"), 'S', U0, V0 + 0.1, U1, V1, 5.7, 14.3, Z0, zd + 3.3, 7, 4, Z0, CM);
        var door = ext.Get("fhglass", new() { ["DiffuseSampler"] = "isn_glass_office" });
        Rect(door, 6.5, V0 - 0.05, zd, 7, 0, 0, 0, 0, 3.0, 1, 1, 0, 0, 1, 1, CLit);
        BlockR(ext, "stucco", al, 6.3, V0 - 0.15, zd, 6.5, V0 + 0.05, zd + 3.15, 1, CM); BlockR(ext, "stucco", al, 13.5, V0 - 0.15, zd, 13.7, V0 + 0.05, zd + 3.15, 1, CM);
        BlockR(ext, "stucco", al, 6.3, V0 - 0.15, zd + 3.0, 13.7, V0 + 0.05, zd + 3.15, 1, CM); BlockR(ext, "stucco", al, 9.96, V0 - 0.12, zd, 10.04, V0 + 0.02, zd + 3.0, 1, CM);
        BlockR(ext, "stucco", gran, 2, V0 - 4.5, zd + 3.6, 18, V0, zd + 4.1, 4, CM, kT, M_CONCRETE);
        ext.Lights.Add(new Light { X = 10, Y = V0 - 2.2, Z = zd + 3.55, Intensity = 9, Falloff = 7 });
        Rect(ext.Get("fhlight", new() { ["DiffuseSampler"] = "isn_dc_logo" }), 0, V0 - 1.07, zd + 4.6, 20, 0, 0, 0, 0, 5.0, 1, 1, 0, 0, 1, 1, CLit);
        // the garage's entrance (east street): the recess, its shutter and sign
        CarRecess(ext, 'E', U1, DCG_DOOR_V0, DCG_DOOR_V1, 3.0, DcGarageDoorZ, 4.6, "isn_dc_parking");
        Models.Add(ext); var we = MhcW(0, 0); Ents.Add((ext.Name, we.x, we.y, 0, MHC_H, 2500));

        BuildDataCenterMlo();
        var o = MhcW(DC_U, DC_V);   // its garage: the office garage interior once more
        Placements.Add(new MloPlacement { Ipl = "islaneon_dc_cargarage", Arch = GarageArch().arch, Phys = "impexp_int_01", Ytyp = GarageArch().ytyp,
            X = o.x, Y = o.y, Z = DCG_Z, Yaw = MHC_H, BMin = IMPGAR_MIN, BMax = IMPGAR_MAX, Exits = 2 });
    }

    // out/dc_data.h for GoriOnline (world coordinates)
    static void WriteDcData(string outDir)
    {
        double r = MHC_H * Math.PI / 180;
        (double x, double y) L2W(double lx, double ly) => MhcW(DC_U + lx, DC_V + ly);
        var en = MhcW(10, ANX_V0 - 2.5); var ge = MhcW(ANX_U1 + 4, (DCG_DOOR_V0 + DCG_DOOR_V1) / 2); var sp = L2W(DcSpawnL.x, DcSpawnL.y); var tm = L2W(DcTerminalL.x, DcTerminalL.y); var o = MhcW(DC_U, DC_V);
        var t = new System.Text.StringBuilder("// Generated by IslandBuilder (Annex.cs). Do not edit.\n#pragma once\n");
        t.Append($"static const float DC_ENTRANCE[] = {{{F(en.x)}f, {F(en.y)}f, {F(DcDoorZ + 1.0)}f, {F(MHC_H + 180)}f}};   // the south street, on foot\n");
        t.Append($"static const float DC_GARAGE_ENTRANCE[] = {{{F(ge.x)}f, {F(ge.y)}f, {F(DcGarageDoorZ + 0.3)}f, {F(MHC_H + 90)}f}};   // the east street, by car\n");
        t.Append($"static const float DC_SPAWN[] = {{{F(sp.x)}f, {F(sp.y)}f, {F(DC_Z)}f, {F(MHC_H + DcSpawnL.h)}f}};\n");
        t.Append($"static const float DC_TERMINAL[] = {{{F(tm.x)}f, {F(tm.y)}f, {F(DC_Z)}f, {F(MHC_H + DcTerminalL.h)}f}};\n");
        t.Append($"static const float DC_GARAGE[] = {{{F(o.x)}f, {F(o.y)}f, {F(DCG_Z)}f, {F(MHC_H)}f}};\n");
        t.Append("static const char *DC_IPL = \"islaneon_dc_datacenter\", *DC_GARAGE_IPL = \"islaneon_dc_cargarage\";\n");
        File.WriteAllText(Path.Combine(outDir, "dc_data.h"), t.ToString());
    }
}
