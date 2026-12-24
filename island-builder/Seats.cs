using CodeWalker.GameFiles;
using System.Text;
using System.Text.RegularExpressions;
// Everything a person can use, taken from the furniture itself: where one sits on each model of chair and sofa (measured on the
// game's meshes: `propmesh` + debug/seatimg.py), beds, loungers, baths, machines, computers. For every piece that stands on the island,
// in the mansion, the flats, the offices and the data centre one line of acts_data.h (GACTS), in world coordinates; the plugin
// (GoriOnlineNative/Activities.inc) and the island's people (ISL_SEATS) use the same places, so nobody sinks into a bench.
static partial class Build
{
    // a place on a model, in its own frame: x, y, the height of the seat over the model's ORIGIN, and where the sitter looks (degrees
    // from the model's front, which is -y); k = kind: C chair, H bar stool, L lounger, B bed, A bath, I toilet, G treadmill, Q bench press,
    // N piano, E telescope, X pool table, K coffee, J juice, M wash basin, R dumbbells, S shower, V drinks, Y pool or beach day bed
    record struct UseSpot(char K, double X, double Y, double Z, double H = 0);
    static UseSpot[] Row(double y, double z, params double[] x) => x.Select(v => new UseSpot('C', v, y, z)).ToArray();
    static readonly Dictionary<string, UseSpot[]> UseSpots = new()
    {
        ["apa_mp_h_din_chair_08"] = Row(-.05, .45, 0), ["apa_mp_h_din_chair_12"] = Row(-.05, .45, 0), ["hei_heist_din_chair_01"] = Row(-.03, .43, 0),
        ["apa_mp_h_stn_chairarm_03"] = Row(-.36, .45, 0), ["apa_mp_h_stn_chairarm_23"] = Row(-.12, .45, 0), ["apa_mp_h_stn_chairarm_25"] = Row(-.08, .45, 0), ["apa_mp_h_stn_chairstool_12"] = Row(0, .42, 0),
        ["apa_mp_h_yacht_armchair_01"] = Row(-.12, .45, 0), ["apa_mp_h_yacht_sofa_01"] = Row(-.16, .46, -1.3, -.45, .5, 1.3), ["apa_mp_h_yacht_stool_01"] = Row(0, .57, 0),
        ["apa_mp_h_yacht_barstool_01"] = new[] { new UseSpot('H', 0, 0, .75) }, ["prop_bar_stool_01"] = new[] { new UseSpot('H', 0, 0, .75) },
        ["ex_mp_h_off_sofa_01"] = Row(-.1, .46, -.85, 0, .85), ["ex_prop_offchair_exec_01"] = Row(-.08, -.14, 0), ["ex_prop_offchair_exec_02"] = Row(-.08, -.15, 0), ["ex_prop_offchair_exec_04"] = Row(-.08, -.13, 0),
        ["hei_heist_stn_benchshort"] = Row(0, .45, -.6, .6), ["hei_heist_stn_sofa2seat_02"] = Row(-.08, .45, -.42, .42), ["hei_heist_stn_sofa3seat_02"] = Row(-.12, .48, -.85, 0, .85),
        ["m25_2_int_01_cine_sofas"] = Row(-.08, .03, -1.8, -.6, .6, 1.8),
        ["m25_2_prop_m52_armchair_01"] = Row(-.08, .45, 0), ["m25_2_prop_m52_armchair_02"] = Row(-.08, .45, 0), ["m25_2_prop_m52_c_bench_01"] = Row(0, .25, -.6, .6), ["m25_2_prop_m52_c_bench_02"] = Row(0, .51, -.3, .3),
        ["m25_2_prop_m52_c_sofa_01"] = Corner(.28, -.01, new[] { -.28, .88, 1.9 }, -1.2, -.45), ["m25_2_prop_m52_l_sofa_01"] = Corner(.28, -.01, new[] { -.28, .88, 1.9 }, -1.2, -.45),
        ["m25_2_prop_m52_diningchair_01a"] = Row(-.1, -.15, 0), ["m25_2_prop_m52_sofa_01a"] = Row(-.2, .43, -.85, 0, .85), ["m25_2_prop_m52_sofa_small_01a"] = Row(-.15, .44, -.32, .32),
        ["m25_2_prop_m52_sofa_corner_01a"] = Corner(.36, .44, new[] { 0, 1.1, 2.3 }, -1.02, -.4, -1.4, -2.3),
        ["prop_bench_01a"] = Row(-.1, .42, -.62, 0, .62), ["prop_bench_09"] = Row(-.1, .25, -.8, 0, .8), ["prop_chair_04a"] = Row(-.05, .44, 0), ["prop_chair_08"] = Row(-.05, -.07, 0),
        ["prop_table_03_chr"] = Row(-.02, .45, 0), 
        ["prop_patio_lounger1"] = new[] { new UseSpot('L', 0, 0, .38) }, ["prop_patio_lounger_2"] = new[] { new UseSpot('L', 0, 0, .27) }, ["prop_patio_lounger_3"] = new[] { new UseSpot('L', 0, 0, .34) },
        ["apa_mp_h_stn_sofa_daybed_01"] = new[] { new UseSpot('C', 0, .15, .44) }, ["apa_mp_h_stn_sofa_daybed_02"] = new[] { new UseSpot('C', 0, .15, .46) },
        ["islaneon_cabana"] = new[] { new UseSpot('Y', -.55, 0, .56), new UseSpot('Y', .55, 0, .56) },
        ["apa_mp_h_bathtub_01"] = new[] { new UseSpot('A', 0, 0, .17) }, ["dnxprops_furniture_bathtub02_a"] = new[] { new UseSpot('A', 0, 0, .17) }, ["dnxprops_furniture_bathtub01_a"] = new[] { new UseSpot('A', 0, 0, .17) },
        ["prop_toilet_01"] = new[] { new UseSpot('I', 0, -.08, .42) }, ["dnxprops_furniture_toilet01_a"] = new[] { new UseSpot('I', 0, -.1, .48) },
        ["apa_p_apdlc_treadmill_s"] = new[] { new UseSpot('G', 0, .3, .16, 0) }, ["prop_muscle_bench_01"] = new[] { new UseSpot('Q', 0, 0, .15) }, ["m25_2_prop_m52_gymbench_01a"] = new[] { new UseSpot('Q', 0, 0, -.35) },
        ["prop_weight_rack_01"] = new[] { new UseSpot('R', 0, -.85, -.41) }, ["m25_2_prop_m52_piano_01a"] = new[] { new UseSpot('N', 0, -1.45, .48, 180) },
        ["prop_telescope_01"] = new[] { new UseSpot('E', 0, .75, -.88) }, ["prop_pooltable_3b"] = new[] { new UseSpot('X', 0, 0, 0) },
        ["hei_heist_kit_coffeemachine_01"] = new[] { new UseSpot('K', 0, -.62, 0, 180) }, ["ex_mp_h_acc_coffeemachine_01"] = new[] { new UseSpot('K', 0, -.62, 0, 180) }, ["prop_kitch_juicer"] = new[] { new UseSpot('J', 0, -.62, 0, 180) },
        ["m25_2_int_01_shower_001"] = new[] { new UseSpot('S', 0, .45, 0, 180) }, ["m25_2_int_01_shower_002"] = new[] { new UseSpot('S', 0, .45, 0, 180) },
        ["m25_2_int_01_globe_bar"] = new[] { new UseSpot('V', 0, -.95, -.87, 180) },
        ["m25_2_int_01_main_bed_01"] = new[] { new UseSpot('B', -.35, -.45, -.33, 270), new UseSpot('B', -.35, .45, -.33, 270) }, ["m25_2_int_01_c_gr_bed"] = new[] { new UseSpot('B', -.35, -.45, -.33, 270), new UseSpot('B', -.35, .45, -.33, 270) },
    };
    static UseSpot[] Corner(double y, double z, double[] x, double sx, params double[] sy) => x.Select(v => new UseSpot('C', v, y, z)).Concat(sy.Select(v => new UseSpot('C', sx, v, z, 90))).ToArray();

    // screens: the glass of each model, seen from the front: bottom left, bottom right, top left, top right (model frame)
    static readonly Dictionary<string, (double x, double y, double z)[]> Screens = new()
    {
        ["ex_prop_monitor_01_ex"] = new[] { (-.404, -.043, .115), (.405, -.043, .115), (-.404, -.003, .568), (.405, -.003, .568) },
        ["sf_prop_sf_monitor_b_02a"] = new[] { (-.402, -.083, .182), (.404, -.083, .182), (-.402, -.043, .634), (.404, -.043, .634) },
        ["ch_prop_ch_security_monitor_01a"] = new[] { (-.501, -.103, -.272), (.501, -.103, -.272), (-.501, -.247, .269), (.501, -.247, .269) },
        ["reh_prop_reh_desk_comp_01a"] = new[] { (-.424, .248, .972), (.410, .248, .972), (-.424, .248, 1.506), (.410, .248, 1.506) },
        ["prop_laptop_01a"] = new[] { (-.168, .038, .042), (.165, .038, .042), (-.168, .089, .233), (.165, .089, .233) },
    };

    // the models whose origin is not at their feet: how far below it these are. They used to be set down by the origin, up to their
    // waist (the phone boxes, 2.4 m, altogether) in the ground
    static readonly Dictionary<string, double> Feet = new()
    {
        ["prop_phonebox_04"] = 2.4, ["prop_table_para_comb_02"] = .735, ["prop_telescope_01"] = .88, ["prop_chair_08"] = .52, ["prop_table_03b_cs"] = .4, ["prop_bench_09"] = .2, ["prop_barrel_02a"] = .48, ["prop_fire_hydrant_1"] = .17,
        ["prop_beach_parasol_01"] = 1.52, ["prop_beach_parasol_02"] = 1.63, ["prop_beach_parasol_03"] = 1.51, ["prop_beach_parasol_04"] = 1.7, ["prop_beach_parasol_05"] = 1.12, ["prop_beach_parasol_06"] = 1.31, ["prop_beach_parasol_07"] = 1.23, ["prop_beach_parasol_08"] = 1.57, ["prop_beach_parasol_09"] = -.2,
        ["prop_air_conelight"] = .14, ["prop_air_fueltrail1"] = .99, ["prop_air_sechut_01"] = .48, ["prop_air_taxisign_01a"] = .43, ["prop_air_taxisign_02a"] = .43, ["prop_air_taxisign_03a"] = .43, ["prop_air_woodsteps"] = .28, ["prop_byard_floatpile"] = .3, ["prop_dock_ropetyre1"] = 1.48,
        ["prop_beach_towel_01"] = .09, ["prop_beach_towel_02"] = .09, ["prop_beach_towel_03"] = .12, ["prop_beach_towel_04"] = .09, ["prop_beach_volball01"] = .15, ["prop_crate_06a"] = .29, ["prop_fruit_basket"] = .28, ["prop_hotdogstand_01"] = .82,
    };
    static void StandUp()
    {
        int n = 0; for (int i = 0; i < Ents.Count; i++) { var e = Ents[i]; if (Math.Abs(e.x - WX) > 760 || Math.Abs(e.y - WY) > 760 || !Feet.TryGetValue(e.arch, out double f) || VillaZone(e.x - WX, e.y - WY)) continue; e.z += f; Ents[i] = e; n++; }
        Console.WriteLine($"props set on their feet: {n}");
    }
    // the loose benches, bins and loungers that ended up on the very line people walk (the graph cuts corners the pavement goes round) go
    static void ClearWalks()
    {
        var g = WalkGraph(); var at = new Dictionary<(int, int), List<(double x, double y)>>(); foreach (var a in g) foreach (int q in a.L) { var b = g[q]; int n = (int)(RDist((a.X, a.Y), (b.X, b.Y)) / .4) + 1; for (int i = 0; i <= n; i++) { double x = Lerp(a.X, b.X, i / (double)n), y = Lerp(a.Y, b.Y, i / (double)n); var k = ((int)Math.Floor(x / 4), (int)Math.Floor(y / 4)); if (!at.TryGetValue(k, out var l)) at[k] = l = new(); l.Add((x, y)); } }
        int c = Ents.RemoveAll(e =>
        {
            if (e.arch is not ("prop_bench_09" or "prop_bin_08a" or "prop_patio_lounger1") || Math.Abs(e.x - WX) > 760 || Math.Abs(e.y - WY) > 760) return false; double hx = e.arch == "prop_bench_09" ? 1.15 : .45, hy = e.arch == "prop_patio_lounger1" ? 1.4 : .5, r = -e.yaw * Math.PI / 180, x = e.x - WX, y = e.y - WY;
            for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (at.TryGetValue(((int)Math.Floor(x / 4) + i, (int)Math.Floor(y / 4) + j), out var l)) foreach (var p in l) { double u = (p.x - x) * Math.Cos(r) - (p.y - y) * Math.Sin(r), v = (p.x - x) * Math.Sin(r) + (p.y - y) * Math.Cos(r); if (Math.Abs(u) < hx && Math.Abs(v) < hy) return true; }
            return false;
        });
        Console.WriteLine($"furniture on the walkers' line taken away: {c}");
    }
    static bool VillaZone(double x, double y) => Math.Abs(x - 620) < 13 && Math.Abs(y + 10) < 17.5;      // indoors: HouseKit places by the real boxes

    // what the rooms still needed: a juicer in every kitchen, coffee and a computer where there was none
    static void RoomExtras()
    {
        foreach (var m in Mlos)
        {
            var c = m.Ents.FirstOrDefault(e => e.Arch.Contains("coffeemachine")); string k = Regex.Match(m.Name, "islaneon_([a-z]+)_").Groups[1].Value;
            void Juicer(double x, double y, double z, double yaw, int room, string set) => m.Ent("prop_kitch_juicer", x, y, z + .085, yaw, room, set, 40);
            void Beside(MloEnt e, double d) { double r = e.Yaw * Math.PI / 180, top = e.Z; Juicer(e.X + d * Math.Cos(r), e.Y + d * Math.Sin(r), top, e.Yaw, e.Room, e.Set); }
            if (c != null) Beside(c, k is "cottage" ? .42 : .45);
            int RoomAt(string arch) => m.Ents.First(e => e.Arch.StartsWith(arch)).Room; void Laptop(double x, double y, double z, double yaw, int room) => m.Ent("prop_laptop_01a", x, y, z, yaw, room, null, 60);
            if (k == "villa") { int r = RoomAt("apa_mp_h_din_table_06"); m.Ent("hei_heist_kit_coffeemachine_01", 8.62, 4.62, .94, 270, r); Juicer(8.62, 5.07, .94, 270, r, null); Laptop(2.8, 5.98, .815, 180, r); }
            if (k == "cottage") Laptop(3.2, 4.42, .815, 180, RoomAt("hei_heist_din_table_04"));
            if (k == "cabin") { int r = RoomAt("hei_heist_din_table_04"); Laptop(-1.9, -1.45, .815, 180, r); Juicer(2.55, -3.08, .94, 180, r, null); }
        }
    }

    // ---------------------------------------------------------------- acts_data.h
    record struct Act(char K, double X, double Y, double Z, double H, double Floor, string Arch, int Screen);
    static double Hypot(double a, double b) => Math.Sqrt(a * a + b * b);
    static string Bare(string a) => a.StartsWith("isnrk_") ? a[6..] : a;      // Props25.cs: the interiors' props under our names
    static readonly List<(char K, double X, double Y, double Z)> HandActs = new();      // the flats' own points (AptActs.inc): bed, shower, drinks
    static List<Act> AllActs(out List<(double x, double y, double z)[]> screens)
    {
        var o = new List<Act>(); var scr = new List<(double x, double y, double z)[]>();
        void Place(List<(string arch, double x, double y, double z, double yaw)> l)
        {
            int from = o.Count, s0 = scr.Count;
            foreach (var e0 in l) { var e = (arch: Bare(e0.arch), e0.x, e0.y, e0.z, e0.yaw, real: e0.arch); if (UseSpots.TryGetValue(e.arch, out var sp))
            {
                double r = e.yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r); double foot = e.arch.Contains("offchair") ? .6 : Feet.TryGetValue(e.arch, out double f) ? f : -FootOf(e.arch);
                foreach (var p in sp) o.Add(new Act(p.K, e.x + p.X * c - p.Y * s, e.y + p.X * s + p.Y * c, e.z + p.Z, (e.yaw + 180 + p.H) % 360, e.z - foot, e.real, -1));
            } }
            // a computer: a screen with a chair in front of it (of two screens, the one straight ahead)
            foreach (var e in l) if (Screens.TryGetValue(Bare(e.arch), out var q)) { double r = e.yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r); scr.Add(q.Select(p => (e.x + p.x * c - p.y * s, e.y + p.x * s + p.y * c, e.z + p.z)).ToArray()); }
            for (int i = s0; i < scr.Count; i++)
            {
                var q = scr[i]; double mx = (q[0].x + q[1].x) / 2, my = (q[0].y + q[1].y) / 2, wx = q[1].x - q[0].x, wy = q[1].y - q[0].y, w = Math.Sqrt(wx * wx + wy * wy), nx = wy / w, ny = -wx / w; int best = -1; double bd = 9;      // n: out of the screen
                for (int j = from; j < o.Count; j++) { var a = o[j]; if (a.K != 'C') continue; double dx = a.X - mx, dy = a.Y - my, ahead = dx * nx + dy * ny, off = Math.Abs(dx * wx + dy * wy) / w; if (ahead is < .25 or > 1.9 || off > .75) continue; double d = ahead + off * 2; if (d < bd) { bd = d; best = j; } }
                if (best < 0) continue; var b = o[best]; if (b.Screen >= 0) { var p = scr[b.Screen]; double pd = Math.Abs(((p[0].x + p[1].x) / 2 - b.X) * wx + ((p[0].y + p[1].y) / 2 - b.Y) * wy) / w, nd = Math.Abs((mx - b.X) * wx + (my - b.Y) * wy) / w; if (pd <= nd + .01) continue; }
                o[best] = b with { Screen = i };
            }
        }
        // the island and the mansion, then every flat, office and floor where it stands
        Place(Ents.Where(e => Math.Abs(e.x - WX) < 760 && Math.Abs(e.y - WY) < 760 || Math.Abs(e.x - WX - GIX) < 80 && Math.Abs(e.y - WY - GIY) < 80).Select(e => (e.arch, e.x, e.y, e.z, e.yaw)).ToList());
        foreach (var pl in Placements) if (Mlos.FirstOrDefault(m => m.Name == pl.Arch) is Mlo m) { double r = pl.Yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r); Place(m.Ents.Select(e => (e.Arch, pl.X + e.X * c - e.Y * s, pl.Y + e.X * s + e.Y * c, pl.Z + e.Z, e.Yaw + pl.Yaw)).ToList()); }
        screens = scr; return o;
    }
    static double FootOf(string a) => a switch { "m25_2_int_01_cine_sofas" => -.43, "m25_2_prop_m52_c_bench_01" => -.25, "m25_2_prop_m52_c_sofa_01" or "m25_2_prop_m52_l_sofa_01" => -.46, "m25_2_prop_m52_diningchair_01a" => -.61, "m25_2_int_01_main_bed_01" or "m25_2_int_01_c_gr_bed" => -.99,
        "prop_muscle_bench_01" => -.26, "m25_2_prop_m52_gymbench_01a" => -.76, "prop_weight_rack_01" => -.41, "m25_2_int_01_globe_bar" => -.87, "prop_kitch_juicer" => -.86, _ when a.Contains("coffeemachine") => -.94, _ => 0 };
    static void WriteActs(string outDir)
    {
        var acts = AllActs(out var scr); acts.RemoveAll(a => a.K is 'B' or 'S' or 'V' && HandActs.Any(h => h.K == (a.K == 'V' ? 'D' : a.K) && Hypot(h.X - a.X, h.Y - a.Y) < 2.6 && Math.Abs(h.Z - a.Z) < 2)); string f(double v) => F(v) + "f"; var sb = new StringBuilder("// Generated by IslandBuilder (Seats.cs): everything one can use, by the furniture that stands there. Do not edit.\n#pragma once\n");
        sb.Append("// kind: C seat, H bar stool, L lounger, Y day bed, B bed, A bath, I toilet, G treadmill, Q bench press, R dumbbells, N piano, E telescope, X pool table, K coffee, J juice, S shower, V drinks\n// z = the seat (machines: the counter), h = where the person looks, fl = the floor, m = the model (checked before the prompt), scr = index in GSCREENS (-1: no computer)\n");
        sb.Append("struct GAct { char kind; float x, y, z, h, fl; unsigned m; short scr; };\nstatic const GAct GACTS[] = {\n"); int n = 0;
        foreach (var a in acts) sb.Append($"{{'{a.K}',{f(a.X)},{f(a.Y)},{f(a.Z)},{f(((a.H % 360) + 360) % 360)},{f(a.Floor)},0x{JenkHash.GenHash(a.Arch):X8},{a.Screen}}},").Append(++n % 4 == 0 ? "\n" : "");
        sb.Append("};\nstruct GScreen { float bl[3], br[3], tl[3], tr[3]; };\nstatic const GScreen GSCREENS[] = {\n");
        foreach (var q in scr) sb.Append("{" + string.Join(",", q.Select(p => $"{{{f(p.x)},{f(p.y)},{f(p.z)}}}")) + "},\n"); if (scr.Count == 0) sb.Append("{}\n");
        sb.Append("};\n"); File.WriteAllText(Path.Combine(outDir, "acts_data.h"), sb.ToString());
        Console.WriteLine($"things to use: {string.Join(" ", acts.GroupBy(a => a.K).Select(g => $"{g.Key} {g.Count()}"))}, computers {acts.Count(a => a.Screen >= 0)} of {scr.Count} screens");
    }
}
