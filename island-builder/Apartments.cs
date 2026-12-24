// New GTA Online-style apartments and houses in buildings the game leaves empty: Rockstar's own apartment interiors,
// cloned under our names (RockstarClones.cs), placed inside the building's shell like GTA Online places its interiors
// in Eclipse Towers or Del Perro Heights (an IPL with one CMloInstanceDef each, loaded on demand by Gori Online).
//  - downtown towers: the Executive apartment (apa_v_mp_h_0N, two floors);
//  - beach-front towers: the heist-era high-end apartment (hei_dlc_apart_high_new);
//  - Paleto Bay: the stilt house (apa_v_mp_stilts_a) in the big coastal house, the mid-range (v_apart_midspaz) and
//    low-end (v_studio_lo) apartments in village houses.
// out/apartments_data.h tells Gori Online where each one is (IPL, origin, heading, interior kind).
using System.Text;

static partial class Build
{
    // base game ytyps the apartments' furniture comes from (loaded with the map)
    static readonly string[] APT_BASE_DEPS = { "cutsobjects", "int_corporate", "int_lev_des", "int_medical", "int_residential", "int_retail",
        "lev_des", "v_bar", "v_bathroom", "v_electrical", "v_fastfood", "v_kitchen", "v_minigame", "v_office", "v_storage" };
    class AptKind { public string Key, RkArch, RkYtyp, Phys; public string[] Extra; public double[] BMin, BMax; public int Exits; }
    // BMin/BMax: the rooms' extent (no limbo), for the IPL's streaming extents
    static readonly AptKind[] APT_KINDS = {
        new() { Key = "exec01", RkArch = "apa_v_mp_h_01", RkYtyp = "apa_int_mp_h_01", Phys = "v_mp_h_01",
                Extra = new[] { "apa_int_mp_h_props", "apa_int_mp_doors" }, BMin = new[] { -11.4, -7.6, -0.3 }, BMax = new[] { 7.1, 9.0, 8.3 }, Exits = 5 },
        // the same apartment in Rockstar's other looks (each style is its own MLO): 04 "Seductive", 07 "Vibrant"
        new() { Key = "exec04", RkArch = "apa_v_mp_h_04", RkYtyp = "apa_int_mp_h_04", Phys = "v_mp_h_04",
                Extra = new[] { "apa_int_mp_h_props", "apa_int_mp_doors" }, BMin = new[] { -11.4, -7.9, -3.4 }, BMax = new[] { 7.3, 9.0, 8.4 }, Exits = 5 },
        new() { Key = "exec07", RkArch = "apa_v_mp_h_07", RkYtyp = "apa_int_mp_h_07", Phys = "v_mp_h_07",
                Extra = new[] { "apa_int_mp_h_props", "apa_int_mp_doors" }, BMin = new[] { -11.4, -7.6, -0.1 }, BMax = new[] { 7.1, 9.0, 8.1 }, Exits = 5 },
        new() { Key = "high", RkArch = "hei_dlc_apart_high_new", RkYtyp = "hei_dlc_apart_high_new", Phys = "dlc_apart_high_new",
                Extra = new[] { "hei_mp_residential_heist", "hei_lev_des_mp_dlc", "hei_v_heist1" }, BMin = new[] { -16.8, -5.9, -2.4 }, BMax = new[] { 14.6, 13.0, 5.4 }, Exits = 4 },
        new() { Key = "stilts", RkArch = "apa_v_mp_stilts_a", RkYtyp = "apa_int_mp_stilts_a", Phys = "v_mp_stilts_a",
                Extra = new[] { "apa_int_mp_h_props", "apa_int_mp_doors" }, BMin = new[] { -5.9, -9.1, -7.7 }, BMax = new[] { 7.6, 14.3, 4.1 }, Exits = 4 },
        new() { Key = "mid", RkArch = "v_apart_midspaz", RkYtyp = "v_int_16", Phys = "v_apart_midspaz",
                Extra = new string[0], BMin = new[] { -4.7, -7.9, 0.0 }, BMax = new[] { 7.3, 4.4, 3.4 }, Exits = 2 },
        new() { Key = "low", RkArch = "v_studio_lo", RkYtyp = "v_int_16", Phys = "v_studio_lo",
                Extra = new string[0], BMin = new[] { -5.3, -4.9, -2.0 }, BMax = new[] { 7.5, 3.9, 4.5 }, Exits = 2 },
    };
    record AptPlace(string Id, string Kind, double X, double Y, double Z, double Yaw, string Building, params double[] Fp);   // Fp: the building's footprint (centre x y, half sizes, heading)
    // origin and heading of the interior (the MLO's own origin; z = its floor): inside the tower's shell where none of its
    // geometry crosses the rooms or faces the glass (IslandBuilder aptclash ... search: roof over it, the shell's inside all
    // round), or for the village houses
    // under the city like Rockstar's own Paleto houses (they open on GTA Online's apartments at z -100 by Mission Row)
    static readonly AptPlace[] APT_PLACES = {
        new("dt10", "loft_s01", -191.3, -745.4, 150.0, 0, "dt1_10_build1", -173.3, -743.4, 51.3, 41.1, 0),          // downtown tower, 191 m
        new("dt12", "loft_s02", 90.1, -857.5, 54.0, 270, "dt1_12_build2", 108.1, -855.5, 36.3, 39.5, 0),           // downtown tower by Pillbox Hill
        new("dt09", "loft_s03", -267.9, -716.2, 99.0, 90, "dt1_09_building_01", -279.9, -716.2, 30.9, 35.4, 0),     // downtown tower, Pillbox Hill west
        new("sm12", "ocean_c1", -1509.0, -603.6, 48.6, 0, "sm_13_bld2", -1521.4, -583.6, 55.7, 37.2, 0),                // Del Perro, the long block by the beach (its middle tower)
        new("sm18", "ocean_c2", -1003.0, -752.6, 49.9, 90, "kt1_05_01", -1015.0, -752.6, 37.9, 52.3, 0),             // Vespucci, the tower on Vespucci Blvd
        new("sm01", "ocean_c3", -1387.2, -479.2, 50.0, 0, "sm_15_bld2", -1375.2, -475.2, 46.3, 34.6, 0),                // Del Perro, Maze Bank West (below its CEO office, floor 71; the Pacific Bluffs towers are floored inside)
        new("pb_coast", "villa_c1", 600.0, -997.0, -100.0, 0, "cs1_07_temphouse1", -136.5, 6563.0, 17.5, 15.1, 0),   // Paleto Bay, the big house on the coast
        new("pb_hill", "cottage_r1", 420.0, -997.0, -100.0, 0, "cs1_07_newhoused", -411.4, 6320.1, 12.5, 13.0, -50.8),    // Paleto Bay, the house on the hill
        new("pb_village", "cabin_r3", 540.0, -997.0, -100.0, 0, "cs1_03_house1", 26.5, 6596.4, 8.3, 8.5, 0),           // Paleto Bay village (0232 Paleto Blvd is GTA Online's)
        new("pb_main", "cottage_r2", 480.0, -997.0, -100.0, 0, "cs1_06_house3", -352.8, 6229.2, 11.6, 8.8, -45),         // Paleto Bay, west of the main street (4401 Procopio Dr is GTA Online's)
        // 2026-10-20: five more
        new("vw02", "loft_s04", 350.3, 202.1, 120.0, 90, "hw1_02_bld3x", 350.3, 214.1, 34.9, 49.4, 0),               // Vinewood, on Power St (the 94 m tower next door has an ad banner and lit panels outside every window)
        new("mw34", "ocean_c4", -770.8, -619.7, 63.8, 90, "kt1_02_skyscraper", -798.8, -599.7, 47.9, 36.2, 0),       // Little Seoul, the skyscraper (bh1_40 in Rockford Hills has an open atrium: its balconies took half the flat)
        new("mp09", "cottage_r4", 660.0, -997.0, -100.0, 0, "lf_house_09_", 1372.9, -548.0, 10.0, 9.4, -21.4),       // Mirror Park, a house on the lake side
        new("ss06", "villa_r5", 720.0, -997.0, -100.0, 0, "cs4_06_bighouse", 1414.5, 3646.3, 25.0, 14.4, 0),       // Sandy Shores, the big ranch house by the lake
        // Hawick Gardens (Hawick.cs): the Sky Penthouse on Tower A's crown, the Garden Residence on Tower B's sixth floor, their
        // glazed sides against the towers' facades
        new("hg_sky", "loft_s05", 60.97, -345.29, HG_SKY_Z, HG_H, "islaneon_hg_towera", 61.70, -343.22, 14.2, 16.0, HG_H),
        new("hg_garden", "ocean_c6", 80.94, -444.66, HG_GARDEN_Z, HG_H, "islaneon_hg_towerb", 80.14, -448.41, 12.7, 17.0, HG_H),
        new("ch12", "villa_c5", 780.0, -997.0, -100.0, 0, "ch1_12_sc03_housemain", -3226.2, 1106.6, 12.6, 11.4, 0), // Chumash, a beach house off the Great Ocean Highway
    };
    static string AptIpl(AptPlace p) => "islaneon_apt_" + p.Id;
    // ISLA_APTS=dt10,sm12,... ships only those (default all)
    static IEnumerable<AptPlace> AptShipped()
    {
        var only = Environment.GetEnvironmentVariable("ISLA_APTS");
        return string.IsNullOrEmpty(only) ? APT_PLACES : APT_PLACES.Where(p => only.Split(',').Contains(p.Id));
    }
    static void PlaceApartments()
    {
        foreach (var p in AptShipped())
        {
            string own = BuildCustomApt(p.Kind);   // our own interior (CustomApts.cs)
            if (own != null)
            {
                Placements.Add(new MloPlacement { Ipl = AptIpl(p), Arch = own, X = p.X, Y = p.Y, Z = p.Z, Yaw = p.Yaw });
                continue;
            }
            var k = APT_KINDS.First(a => a.Key == p.Kind);
            string clone = RkClone("islaneon_apt_" + k.Key, k.RkArch, k.RkYtyp, k.RkArch, APT_BASE_DEPS, k.Extra);
            Placements.Add(new MloPlacement { Ipl = AptIpl(p), Arch = clone, Ytyp = clone, Phys = k.Phys,
                X = p.X, Y = p.Y, Z = p.Z, Yaw = p.Yaw, BMin = k.BMin, BMax = k.BMax, Exits = k.Exits });
        }
    }
    // out/apts_audit.json: every interior of ours (rooms, portals, entities, collision boxes) and where it is placed, for
    // tools_apt_audit.py (furniture against walls, doors and each other) and the building clash check
    static void WriteAptAudit(string outDir)
    {
        var sb = new StringBuilder("{\"mlos\":{");
        bool firstM = true;
        foreach (var m in Mlos.Where(m => new[] { "islaneon_loft_", "islaneon_ocean_", "islaneon_villa_", "islaneon_cottage_", "islaneon_cabin_", "islaneon_mhc_suite_", "islaneon_mhc_int_", "islaneon_mhc_garage_int", "islaneon_dc_int" }.Any(m.Name.StartsWith)))
        {
            if (!firstM) sb.Append(','); firstM = false;
            sb.Append($"\"{m.Name}\":{{\"rooms\":[");
            sb.Append(string.Join(",", m.Rooms.Select(r => $"[\"{r.Name}\",{F(r.Min[0])},{F(r.Min[1])},{F(r.Min[2])},{F(r.Max[0])},{F(r.Max[1])},{F(r.Max[2])}]")));
            sb.Append("],\"portals\":[");
            sb.Append(string.Join(",", m.Portals.Select(p => $"[{p.From},{p.To},{string.Join(",", p.C.Select(c => $"{F(c.x)},{F(c.y)},{F(c.z)}"))}]")));
            sb.Append("],\"ents\":[");
            sb.Append(string.Join(",", m.Ents.Select(e => $"[\"{e.Arch}\",{F(e.X)},{F(e.Y)},{F(e.Z)},{F(e.Yaw)},{e.Room}]")));
            sb.Append("],\"boxes\":[");
            sb.Append(string.Join(",", m.Boxes.Select(b => $"[{F(b.x0)},{F(b.y0)},{F(b.z0)},{F(b.x1)},{F(b.y1)},{F(b.z1)},{b.room}]")));
            sb.Append("],\"blocks\":[");
            sb.Append(string.Join(",", m.Blocks.Select(b => $"[{F(b.x0)},{F(b.y0)},{F(b.z0)},{F(b.x1)},{F(b.y1)},{F(b.z1)},{b.room}]")));
            sb.Append("]}");
        }
        sb.Append("},\"places\":[");
        sb.Append(string.Join(",", AptShipped().Select(p => $"[\"{p.Id}\",\"{BuildCustomApt(p.Kind) ?? ""}\",{F(p.X)},{F(p.Y)},{F(p.Z)},{F(p.Yaw)},\"{p.Building}\"]")));
        sb.Append("]}");
        File.WriteAllText(Path.Combine(outDir, "apts_audit.json"), sb.ToString());
    }
    static void WriteApartmentsData(string outDir)
    {
        WriteAptAudit(outDir);
        var sb = new StringBuilder("// Generated by IslandBuilder (Apartments.cs). Do not edit by hand.\n// New apartments: id, IPL, interior kind, MLO origin and heading.\n#pragma once\n");
        sb.Append("struct NewAptPlace { const char *id, *ipl, *kind; float x, y, z, h; float fx, fy, hx, hy, fh; bool own; float spx, spy, spz, sph, ax, ay, az, bx, by, bz, w; };   // f*: the building footprint; own: our interior, its entry spot and front-door exit area (world)\nstatic const NewAptPlace NEW_APT_PLACES[] = {\n");
        foreach (var p in AptShipped())
        {
            string own = BuildCustomApt(p.Kind);
            string pts = "false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0";
            if (own != null && CustomAptPoints.TryGetValue(own, out var q))
            {
                double c = Math.Cos(p.Yaw * Math.PI / 180), s0 = Math.Sin(p.Yaw * Math.PI / 180);
                (double, double) W(double x, double y) => (p.X + x * c - y * s0, p.Y + x * s0 + y * c);
                var (sx, sy) = W(q.SpX, q.SpY); var (ax, ay) = W(q.AX, q.AY); var (bx, by) = W(q.BX, q.BY);
                pts = $"true, {F(sx)}f, {F(sy)}f, {F(p.Z + q.SpZ)}f, {F(q.SpH + p.Yaw)}f, {F(ax)}f, {F(ay)}f, {F(p.Z + q.AZ)}f, {F(bx)}f, {F(by)}f, {F(p.Z + q.BZ)}f, {F(q.W)}f";
            }
            sb.Append($"    {{\"{p.Id}\", \"{AptIpl(p)}\", \"{p.Kind}\", {F(p.X)}f, {F(p.Y)}f, {F(p.Z)}f, {F(p.Yaw)}f, {F(p.Fp[0])}f, {F(p.Fp[1])}f, {F(p.Fp[2])}f, {F(p.Fp[3])}f, {F(p.Fp[4])}f, {pts}}},\n");
        }
        sb.Append("};\nstatic const int NNEW_APT_PLACES = (int)(sizeof NEW_APT_PLACES / sizeof *NEW_APT_PLACES);\n");
        // the Online activities of our own interiors (CustomApts.cs AptAct), world
        sb.Append("struct NewAptAct { const char *id; char kind; float x, y, z, h; };   // kind: T TV seat, C seat, B bed, W wardrobe, S shower, D drinks, P planning\nstatic const NewAptAct NEW_APT_ACTS[] = {\n");
        foreach (var p in AptShipped())
        {
            string own = BuildCustomApt(p.Kind);
            if (own == null || !CustomAptActs.TryGetValue(own, out var acts)) continue;
            double c = Math.Cos(p.Yaw * Math.PI / 180), s0 = Math.Sin(p.Yaw * Math.PI / 180);
            foreach (var a in acts.Where(a => a.K is not ('T' or 'C')))      // seats: Seats.cs, from the furniture itself
            {
                HandActs.Add((a.K, p.X + a.X * c - a.Y * s0, p.Y + a.X * s0 + a.Y * c, p.Z + a.Z));
                sb.Append($"    {{\"{p.Id}\", '{a.K}', {F(p.X + a.X * c - a.Y * s0)}f, {F(p.Y + a.X * s0 + a.Y * c)}f, {F(p.Z + a.Z)}f, {F((a.H + p.Yaw) % 360)}f}},\n");
            }
        }
        sb.Append("};\nstatic const int NNEW_APT_ACTS = (int)(sizeof NEW_APT_ACTS / sizeof *NEW_APT_ACTS);\n");
        File.WriteAllText(Path.Combine(outDir, "apartments_data.h"), sb.ToString());
    }
}
