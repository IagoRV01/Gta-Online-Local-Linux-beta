// Night lighting for our exteriors (2026-11-15): Hawick Gardens and the Mile High Club were dark blocks at night (their lit
// windows asked for a Rockstar texture we do not ship, the MHC crown used an emissive shader that does not light outdoors).
// What lights them now:
//  - the night-only models (lit windows, LED lines) are plain archetypes that Gori Online hides from 07:00 to 18:59
//    (NewApartmentsRt.inc NightModelsTick): as CTimeArchetypeDefs the game only switched them when the hour changed
//    with them streamed in, so a tower reached later stayed dark all night (the Mile High Club in the tests);
//  - glow surfaces with emissivenight (templates fhnight for the windows, fhled brighter for LEDs and beacons, Rockstar's own night-only emissive; our textures isn_nightwin and
//    isn_led_*, tools_gen_night.py): lit windows on a night-only model (CTimeArchetypeDef), LED lines, lamp heads, beacons;
//  - real lights in the drawables, on only at night (Light.Hours): wall washers up the towers, path bollards, uplit
//    trees, the fountains, the helipad and the red aircraft beacons (flashing).
static partial class Build
{
    public const uint NIGHT_HOURS = 0x00F8007Fu;   // 19:00-06:59 (bit n = hour n)
    static Dictionary<string, string> Led(string col) => new() { ["DiffuseSampler"] = "isn_led_" + col };

    // a light that washes a wall from below: at (u, v, z), aimed up and a little towards the wall (du, dv)
    static void WallWash(Model md, double u, double v, double z, double du, double dv, int r, int g, int b, double inten = 22, double fall = 38, double outer = 26)
    {
        double l = Math.Sqrt(du * du + dv * dv + 1);
        md.Lights.Add(new Light { X = u, Y = v, Z = z, DX = du / l, DY = dv / l, DZ = 1 / l, R = r, G = g, B = b, Intensity = inten, Falloff = fall, Exp = 4, Inner = 6, Outer = outer, Hours = NIGHT_HOURS });
    }
    // a tree lit from its foot
    static void TreeUplight(Model md, double u, double v, double z, int r = 255, int g = 222, int b = 180)
    {
        md.Lights.Add(new Light { X = u + 0.9, Y = v, Z = z + 0.25, DX = -0.25, DY = 0, DZ = 0.97, R = r, G = g, B = b, Intensity = 9, Falloff = 11, Exp = 4, Inner = 18, Outer = 55, Hours = NIGHT_HOURS });
        BlockR(md, "stucco", FacAlu(), u + 0.75, v - 0.12, z, u + 1.05, v + 0.12, z + 0.18, 1, CM);
        TopR(md, "fhled", Led("warm"), u + 0.78, v - 0.09, u + 1.02, v + 0.09, z + 0.185, 1, CLit);
    }
    // a path bollard: granite post with a glowing band near its top, a warm point light
    static void Bollard(Model md, double u, double v, double z, string col = "warm")
    {
        var gran = FacGranite();
        BlockR(md, "stucco", gran, u - 0.11, v - 0.11, z - 0.1, u + 0.11, v + 0.11, z + 0.62, 1, CM);
        BlockR(md, "fhled", Led(col), u - 0.1, v - 0.1, z + 0.62, u + 0.1, v + 0.1, z + 0.78, 1, CLit);
        BlockR(md, "stucco", gran, u - 0.12, v - 0.12, z + 0.78, u + 0.12, v + 0.12, z + 0.86, 1, CM);
        md.Lights.Add(new Light { X = u, Y = v, Z = z + 0.7, Point = true, R = 255, G = 196, B = 130, Intensity = 4, Falloff = 4.5, Exp = 4, Hours = NIGHT_HOURS });
    }
    // a red aircraft warning beacon on a roof corner: a small glowing block and a flashing red light
    static void Beacon(Model md, double u, double v, double z)
    {
        BlockR(md, "fhled", Led("red"), u - 0.18, v - 0.18, z, u + 0.18, v + 0.18, z + 0.36, 1, CLit);
        md.Lights.Add(new Light { X = u, Y = v, Z = z + 0.5, Point = true, R = 255, G = 20, B = 10, Intensity = 5, Falloff = 4, Exp = 4, Hours = NIGHT_HOURS, Flash = 3 });
    }
    // lit windows on a night-only model: every storey of the given sides, a run of the window atlas (12 m of facade per
    // texture width, one of its 4 bands per storey), 4 cm out from the glass; some storeys dark; skip(z0) leaves a storey out
    static void NightWindows(Model night, Random rnd, double u0, double v0, double u1, double v1, double z0, double z1, double h, string sides, Func<double, bool> skip = null, double dark = 0.15)
    {
        var nw = night.Get("fhnight");
        const double d = 0.04;
        for (double z = z0; z < z1 - 0.5; z += h)
        {
            if (skip != null && skip(z)) continue;
            double za = z + 0.25, zh = h - 0.8;
            foreach (char sd in sides)
            {
                if (rnd.NextDouble() < dark) continue;
                double ua = rnd.NextDouble(), row = rnd.Next(4), L = sd == 'S' || sd == 'N' ? u1 - u0 : v1 - v0, us = L / 12.0;
                double ub = ua + us, va = row / 4.0, vb = (row + 1) / 4.0;
                switch (sd)
                {
                    case 'S': Rect(nw, u0, v0 - d, za, u1 - u0, 0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                    case 'N': Rect(nw, u1, v1 + d, za, u0 - u1, 0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                    case 'E': Rect(nw, u1 + d, v0, za, 0, v1 - v0, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                    default: Rect(nw, u0 - d, v1, za, 0, v0 - v1, 0, 0, 0, zh, 1, 1, ua, va, ub, vb, CLit); break;
                }
            }
        }
    }
    // LED lines up a block's four corners (on both faces of each corner), z0..z1, w wide, d out from the faces
    static void CornerLeds(Model md, double u0, double v0, double u1, double v1, double z0, double z1, string col = "cool", double w = 0.14, double d = 0.42)
    {
        var p = md.Get("fhled", Led(col));
        double H = z1 - z0;
        // S and N faces at the west and east corners, E and W faces at the south and north corners
        foreach (var (a, sgn) in new[] { (u0 + 0.05, 1.0), (u1 - 0.05 - w, 1.0) })
        {
            Rect(p, a, v0 - d, z0, w, 0, 0, 0, 0, H, 1, 1, 0, 0, 1, 1, CLit);
            Rect(p, a + w, v1 + d, z0, -w, 0, 0, 0, 0, H, 1, 1, 0, 0, 1, 1, CLit);
        }
        foreach (double a in new[] { v0 + 0.05, v1 - 0.05 - w })
        {
            Rect(p, u1 + d, a, z0, 0, w, 0, 0, 0, H, 1, 1, 0, 0, 1, 1, CLit);
            Rect(p, u0 - d, a + w, z0, 0, -w, 0, 0, 0, H, 1, 1, 0, 0, 1, 1, CLit);
        }
    }
}
