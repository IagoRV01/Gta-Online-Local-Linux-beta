using System.Text;
// What moves by the water: the harbour's floating docks (models of their own, which the plugin lays on the sea every frame, like
// the pontoons in the game's marinas ride their waves), and the pier with the big wheel (GTA's own wheel and gondolas, turned by the plugin).
static partial class Build
{
    // ---------------------------------------------------------------- the floating docks
    const double DOCK_TOP = .62, DOCK_L = 16;
    static readonly List<(double x, double y, bool fingers)> Docks = new();
    static void DockModels()
    {
        foreach (bool fingers in new[] { true, false })
        {   // origin: the middle of the section, on the waterline
            var k = new Kit(fingers ? "dock" : "dock_m", 0, 0, 0, 0, 700).Embed(); double e = DOCK_L / 2 - .02; const double T = DOCK_TOP;
            void Pontoon(double x0, double y0, double x1, double y1, bool alongX)
            {   // planks, a steel frame under them, floats in the water
                k.Box("deck", x0, y0, T - .09, x1, y1, T, "SNEWTB"); k.Box("metald", x0 + .03, y0 + .03, T - .3, x1 - .03, y1 - .03, T - .09, "SNEWB"); k.CBox(x0, y0, -.45, x1, y1, T, M_WOOD);
                double L = alongX ? x1 - x0 : y1 - y0; int n = Math.Max(1, (int)(L / 2.9)); for (int i = 0; i < n; i++) { double a = (i + .12) * L / n, b = (i + .88) * L / n; if (alongX) k.Box("plaster_navy", x0 + a, y0 + .1, -.45, x0 + b, y1 - .1, T - .3, "SNEWB"); else k.Box("plaster_navy", x0 + .15, y0 + a, -.45, x1 - .15, y0 + b, T - .3, "SNEWB"); }
                if (alongX) foreach (double y in new[] { y0, y1 }) k.Box("black", x0, y - .05, T - .2, x1, y + .05, T - .06, "SNEWTB"); else foreach (double x in new[] { x0, x1 }) k.Box("black", x - .05, y0, T - .2, x + .05, y1, T - .06, "SNEWTB");      // rubber rails
            }
            void Cleat(double x, double y, bool alongX) { double a = alongX ? .16 : .035, b = alongX ? .035 : .16; k.Box("steel", x - .05, y - .05, T, x + .05, y + .05, T + .08, "SNEW"); k.Box("steel", x - a, y - b, T + .08, x + a, y + b, T + .13, "SNEWTB"); }
            Pontoon(-2, -e, 2, e, false);
            foreach (int s in new[] { -1, 1 })
            {
                if (fingers) { Pontoon(Math.Min(s * 2.06, s * 13.4), -.75, Math.Max(s * 2.06, s * 13.4), .75, true); foreach (double u in new[] { 4.5, 8.5, 12.4 }) foreach (int q in new[] { -1, 1 }) Cleat(s * u, q * .58, true); k.Ring("steel", Kit.Circ(s * 13.75, 0, .34, 12), .08, T - .16, T - .04); }
                k.Ring("steel", Kit.Circ(s * 2.34, 6, .34, 12), .08, T - .16, T - .04); Cleat(s * 1.8, -5, false); Cleat(s * 1.8, 2.4, false);
                k.Box("metalw", s * 1.7 - .12, 3.4, T, s * 1.7 + .12, 3.64, T + 1.05, "SNEWT"); k.Box("neon_cyan", s * 1.7 - .135, 3.385, T + .82, s * 1.7 + .135, 3.655, T + .9, "SNEW"); k.CBox(s * 1.7 - .13, 3.39, T, s * 1.7 + .13, 3.65, T + 1.05, M_CONCRETE);
            }
            k.Lamp(0, 3.5, T + 2.4, 9, 4, "cyan"); Bake(new[] { k.M }, 0); Models.Add(k.M);
        }
    }
    // the jetties of the marina: a gangway down from the quay, sections of floating dock, the piles they slide on, berths between the fingers
    static void Jetties(Kit k, double quay)
    {
        DockModels(); string[] boats = { "speeder", "suntrap", "tropic", "marquis", "squalo", "jetmax", "toro", "dinghy", "seashark" }; int b = 0;
        foreach (double px in new[] { -48.0, 10, 68 })
        {
            double y0 = -360, y1 = -373.6; k.Quad4("deck", (px - 1.3, y1, DOCK_TOP + .05), (px + 1.3, y1, DOCK_TOP + .05), (px + 1.3, y0, quay), (px - 1.3, y0, quay), true, null, true); foreach (int s in new[] { -1, 1 }) { k.Tube("steel", new[] { (px + s * 1.3, y0, quay + 1), (px + s * 1.3, y1, DOCK_TOP + 1.05) }, .035); k.Tube("steel", new[] { (px + s * 1.3, y0, quay + .5), (px + s * 1.3, y1, DOCK_TOP + .55) }, .025); for (int i = 0; i <= 5; i++) { double y = Lerp(y0, y1, i / 5.0), z = Lerp(quay, DOCK_TOP + .05, i / 5.0); k.Tube("steel", new[] { (px + s * 1.3, y, z - .1), (px + s * 1.3, y, z + 1) }, .03); } }
            int n = px == 10 ? 6 : 4; for (int i = 0; i < n; i++)
            {
                double yc = -380 - i * DOCK_L; bool f = i < 4; Docks.Add((px, yc, f));
                foreach (int s in new[] { -1, 1 })
                {
                    k.Cyl("oakd", px + s * 2.34, yc + 6, -7, 2.5, .17, .17, 10, true, true); k.Cyl("plaster_white", px + s * 2.34, yc + 6, 2.5, 2.62, .2, .05, 10); if (!f) continue; k.Cyl("oakd", px + s * 13.75, yc, -7, 2.4, .15, .15, 10, true, true);
                    if (i < 3 && b++ % 3 != 2) Parked.Add((WX + px + s * 8.2, WY + yc - 5.2, .4, s > 0 ? -90 : 90, boats[b % boats.Length]));
                }
            }
        }
    }

    // ---------------------------------------------------------------- the pier
    const double PIER_X = 316, PIER_Y = -494, PIER_Z = 3.75, PIER_A = 22, PIER_L = 142, PIER_W = 6, HEAD_W = 20, HEAD_L = 38, WHEEL_V = -PIER_L - 21, WHEEL_HUB = 18.56;
    static void Pier()
    {
        var p = new Kit("pier", PIER_X, PIER_Y, PIER_Z, PIER_A, 1500, 300); double L = PIER_L, W = PIER_W, HW = HEAD_W, E = -L - HEAD_L;
        void Dk(double x0, double y0, double x1, double y1) { p.Box("deck", x0, y0, -.3, x1, y1, 0, "SNEWTB"); for (double y = y0; y < y1 - .1; y += 20) p.CBox(x0, y, -.3, x1, Math.Min(y + 20, y1), 0, M_WOOD); }
        Dk(-W, -L, W, 0); Dk(-HW, E, HW, -L);
        for (double y = -6; y > -L; y -= 9) { foreach (double x in new[] { -W + .5, 0, W - .5 }) p.Cyl("oakd", x, y, -14, -.3, .26, .26, 8, false, true); p.Box("oakd", -W, y - .15, -.65, W, y + .15, -.3, "SNEWB"); }
        for (double y = -L - 1.5; y > E; y -= 8.7) { foreach (double x in new[] { -HW + 1, -HW / 2, 0.0, HW / 2, HW - 1 }) p.Cyl("oakd", x, y, -16, -.3, .3, .3, 8, false, true); p.Box("oakd", -HW, y - .15, -.7, HW, y + .15, -.3, "SNEWB"); }
        p.Rail(new[] { (-W + .1, -2.0), (-W + .1, -L), (-HW + .1, -L), (-HW + .1, E + .1), (HW - .1, E + .1), (HW - .1, -L), (W - .1, -L), (W - .1, -2) }, 0, 1.05, "bars", "plaster_white");
        // down the middle: benches back to back between planters, looking out over both sides; the walkways stay free, lamps at the rail
        int nb = 0; for (double y = -20; y > -L + 12; y -= 25, nb++)
        {
            p.Prop("prop_bench_09", .52, y, 0, 90, 90); p.Prop("prop_bench_09", -.52, y, 0, -90, 90);
            foreach (int s in new[] { -1, 1 }) { double v = y + s * 3.1; p.Prop("islaneon_planter", 0, v, 0, 90, 160); foreach (double u in new[] { -.95, 0, .95 }) p.Prop(u == 0 ? "h4_prop_bush_bgnvla_lrg_01" : "prop_agave_01", 0, v + u, .5, u * 90 + nb * 40, 120); } p.Prop("prop_bin_08a", 0, y + 5.4, 0, 0, 90);
            if (nb is 1 or 3) p.Prop("prop_hotdogstand_01", nb == 1 ? 4.7 : -4.7, y - 11, 0, nb == 1 ? -90 : 90, 160);   // the counter to the walkway
        }
        int nl = 0; for (double y = -9; y > -L; y -= 14, nl++) { int q = nl % 2 == 0 ? 1 : -1; var w = p.W(q * (W - .35), y); StreetLamp(w.x, w.y, PIER_Z, PIER_A + (q > 0 ? -90 : 90)); }
        // the arch at the entrance
        foreach (int q in new[] { -1, 1 }) { p.Box("plaster_white", q * (W + .35) - .5, -2.5, -4, q * (W + .35) + .5, -1.5, 6, "SNEWT", true); p.Strip("neon_pink", new[] { (q * (W + .35), -2.55, 0.3), (q * (W + .35), -2.55, 6) }, .05); }
        p.Box("plaster_white", -W - .85, -2.4, 4.8, W + .85, -1.6, 6.6, "SNEWTB"); p.Sign(24, 0, -2.4, 4.9, 6.6, false); { double v0 = 6 / 8.0; p.Pic(p.M, "signs", 3.3, -1.57, 4.9, -6.6, 0, 0, 0, 0, 1.65, 0, v0, .25, v0 + .125, CLit); }
        // the head: strings of lights round it, telescopes at the rail, benches well back from it, booths by the way in
        var ringP = new List<(double x, double y)> { (-W - 1.2, -L - 1), (-HW + .8, -L - 1), (-HW + .8, -L - 13), (-HW + .8, -L - 25), (-HW + .8, E + .8), (-HW / 3, E + .8), (HW / 3, E + .8), (HW - .8, E + .8), (HW - .8, -L - 25), (HW - .8, -L - 13), (HW - .8, -L - 1), (W + 1.2, -L - 1) };
        foreach (var q in ringP) { p.Cyl("metalw", q.x, q.y, 0, 4.6, .07, .05, 8, true, true); }
        for (int i = 1; i < ringP.Count; i++) { var a = ringP[i - 1]; var b = ringP[i]; var wire = new List<(double x, double y, double z)>(); for (int j = 0; j <= 12; j++) { double t = j / 12.0, sag = 4 * t * (1 - t) * .8; wire.Add((Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), 4.55 - sag)); } p.Tube("black", wire, .012, 3); for (int j = 1; j < 12; j++) { var c = wire[j]; string n = (i + j) % 3 == 0 ? "neon_pink" : (i + j) % 3 == 1 ? "neon_warm" : "neon_cyan"; p.Cyl(n, c.x, c.y, c.z - .13, c.z - .01, .045, .03, 6, true, false, null, true); } }
        foreach (double x in new[] { -13.0, -6.5, 6.5, 13 }) p.Prop("prop_bench_09", x, E + 3.4, 0, 0, 90); foreach (int q in new[] { -1, 1 }) { foreach (double y in new[] { -L - 10, -L - 30 }) p.Prop("prop_bench_09", q * (HW - 3.2), y, 0, q * 90, 90); p.Prop("prop_telescope_01", q * 9.8, E + 1.0, 0, 0, 90); p.Prop("prop_telescope_01", q * (HW - 1.0), -L - 20, 0, q * 90, 90); p.Prop("prop_bin_08a", q * 10, E + 3.4, 0, 0, 90); }
        foreach (int q in new[] { -1, 1 })
        {   // the ticket booth and a kiosk
            double x = q * 11.5, y = -L - 5.2; string col = q < 0 ? "plaster_coral" : "plaster_teal"; p.Box(col, x - 1.7, y - 1.2, 0, x + 1.7, y + 1.2, 1.05, "SNEW", true); p.Box("oak", x - 1.85, y - 1.35, 1.05, x + 1.85, y + 1.35, 1.13, "SNEWTB"); foreach (double u in new[] { -1.6, 1.6 }) foreach (double v in new[] { -1.1, 1.1 }) p.Box("plaster_white", x + u - .07, y + v - .07, 1.13, x + u + .07, y + v + .07, 2.6, "SNEW"); p.Box("black", x - 1.55, y + 1.0, 1.13, x + 1.55, y + 1.05, 2.6, "SN");
            p.CBox(x - 1.7, y - 1.2, 0, x + 1.7, y + 1.2, 2.9, M_WOOD); p.Hip("roofseamr", x - 2.1, y - 1.6, x + 2.1, y + 1.6, 2.6, 1.1, .3, "plaster_white"); p.Strip("neon_warm", new[] { (x - 2.05, y - 1.62, 2.62), (x + 2.05, y - 1.62, 2.62) }, .035); p.Lamp(x, y - .6, 2.4, 6, 5);
        }
        p.Done(); Wheel();
    }
    // the stand of the wheel; the wheel and its sixteen gondolas are GTA's (prop_ld_ferris_wheel, prop_ferris_car_01), put on it and turned by the plugin
    static void Wheel()
    {
        var o = Kit_(PIER_X, PIER_Y, PIER_A, 0, WHEEL_V); var k = new Kit("wheel", o.x, o.y, PIER_Z, PIER_A, 2500, 400); double hz = WHEEL_HUB;
        void Beam(string mat, (double x, double y, double z) a, (double x, double y, double z) b, double r, bool coll)
        {
            k.Tube(mat, new[] { a, b }, r, 10, k.M); if (!coll) return; double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, l = Math.Sqrt(dx * dx + dy * dy + dz * dz), h = Math.Sqrt(dx * dx + dz * dz); var u = (x: dz / h * r, y: 0.0, z: -dx / h * r); var v = (x: 0.0, y: r, z: -dy / l * r);
            var c = new[] { (1, 1), (-1, 1), (-1, -1), (1, -1) }; (double, double, double) P((double x, double y, double z) q, int i) => (q.x + u.x * c[i].Item1 + v.x * c[i].Item2, q.y + v.y * c[i].Item2, q.z + u.z * c[i].Item1 + v.z * c[i].Item2); for (int i = 0; i < 4; i++) { int j = (i + 1) % 4; k.CTri(new[] { P(a, i), P(a, j), P(b, j), P(b, i) }, M_CONCRETE); k.CTri(new[] { P(a, j), P(a, i), P(b, i), P(b, j) }, M_CONCRETE); }
        }
        foreach (int s in new[] { -1, 1 })
        {
            double v0 = s * 4.9, v1 = s * 3.0; foreach (int q in new[] { -1, 1 })
            {
                Beam("metalw", (q * 8.2, v0, .5), (q * .25, v1, hz), .34, true); k.Box("plaster_white", q * 8.2 - .9, v0 - .9, 0, q * 8.2 + .9, v0 + .9, .7, "SNEWT", true); k.NeonLoop("neon_cyan", Kit.Rec(q * 8.2 - .91, v0 - .91, q * 8.2 + .91, v0 + .91), .58, .03);
                k.Strip(q < 0 ? "neon_pink" : "neon_cyan", new[] { (q * 7.6, v0 + s * .33, 1.9), (q * .7, v1 + s * .37, hz - .9) }, .05);
            }
            foreach (double t in new[] { .32, .62 }) { double x = Lerp(8.2, .25, t), y = Lerp(v0, v1, t), z = Lerp(.5, hz, t); Beam("metalw", (-x, y, z), (x, y, z), .16, true); }
            k.Tube("metald", new[] { (0.0, v1 - s * .55, hz), (0.0, v1 + s * .5, hz) }, .85, 16, k.M);
        }
        k.Tube("steel", new[] { (0.0, -3.2, hz), (0.0, 3.2, hz) }, .3, 10, k.M);
        // the boarding deck, level with the gondolas' floor, a queue on the land side, fences where the gondolas come low
        k.Box("deck", -3, 2.15, 0, 3, 6.4, .16, "SNEWT", true); k.Quad4("deck", (-3, 7.6, .01), (3, 7.6, .01), (3, 6.4, .16), (-3, 6.4, .16), true, null, true); k.Box("deck", -3, -6.4, 0, 3, -2.15, .16, "SNEWT", true);
        foreach (int s in new[] { -1, 1 }) { foreach (int q in new[] { -1, 1 }) k.Rail(new[] { (q * 1.25, s * 2.2), (q * 12.4, s * 2.2) }, .0, 1.1, "bars", "metalw"); } k.Rail(new[] { (-1.25, -2.2), (1.25, -2.2) }, .16, 1.1, "bars", "metalw"); foreach (int q in new[] { -1, 1 }) { k.Rail(new[] { (q * 12.4, -2.2), (q * 12.4, 2.2) }, 0, 1.1, "bars", "metalw"); k.Rail(new[] { (q * 1.25, 2.2), (q * 1.25, 6.3) }, .16, 1.0, "bars", "metalw"); }
        k.Lamp(0, -5, 6, 18, 8, "pink"); k.Lamp(0, 5, 6, 18, 8, "cyan"); k.Lamp(0, 4.4, 3.2, 7, 5); k.Done(false);
    }
    static (double x, double y) Kit_(double X, double Y, double yaw, double x, double y) { double c = Math.Cos(yaw * Math.PI / 180), s = Math.Sin(yaw * Math.PI / 180); return (X + x * c - y * s, Y + x * s + y * c); }
    // a lifeguard's hut: legs, deck, the cabin's walls, the stairs
    static void GuardColl(Kit t)
    {
        foreach (double x in new[] { -1.4, 1.4 }) foreach (double y in new[] { -1.2, 1.2 }) t.CBox(x - .1, y - .1, -.6, x + .1, y + .1, 1.7, M_WOOD); t.CBox(-2.2, -2.6, 1.7, 2.2, 1.6, 1.85, M_WOOD);
        t.CBox(-1.55, -1.15, 1.85, 1.55, -1.05, 4.1, M_WOOD); t.CBox(1.45, -1.1, 1.85, 1.55, 1.3, 4.1, M_WOOD); t.CBox(-1.55, 1.2, 1.85, 1.55, 1.3, 4.1, M_WOOD); t.CBox(-1.55, -1.1, 1.85, -1.45, 1.3, 4.1, M_WOOD);
        t.CTri(new[] { (-.5, 4.3, -.16), (.5, 4.3, -.16), (.5, 1.6, 1.8), (-.5, 1.6, 1.8) }, M_WOOD); t.CTri(new[] { (.5, 4.3, -.16), (-.5, 4.3, -.16), (-.5, 1.6, 1.8), (.5, 1.6, 1.8) }, M_WOOD);
    }
    static string HarbourH()
    {
        string f(double v) => F(v) + "f"; var sb = new StringBuilder("// the floating docks: x, y, 1 = with fingers (origin on the waterline, along y)\nstatic const float ISL_DOCKS[][3] = {"); foreach (var d in Docks) sb.Append($"{{{f(WX + d.x)},{f(WY + d.y)},{(d.fingers ? 1 : 0)}}},"); if (Docks.Count == 0) sb.Append("{0,0,0}");
        var o = Kit_(PIER_X, PIER_Y, PIER_A, 0, WHEEL_V); var b = Kit_(PIER_X, PIER_Y, PIER_A, 0, WHEEL_V + 4.2);
        return sb.Append($"}};\n// the big wheel: hub x, y, z, heading of the wheel prop (its y axis along the ring); where one queues\nstatic const float ISL_WHEEL[] = {{{f(WX + o.x)},{f(WY + o.y)},{f(PIER_Z + WHEEL_HUB)},{f(PIER_A - 90 + 360)}}};\nstatic const float ISL_WHEELQ[] = {{{f(WX + b.x)},{f(WY + b.y)},{f(PIER_Z + .16)}}};\n").ToString();
    }
}
