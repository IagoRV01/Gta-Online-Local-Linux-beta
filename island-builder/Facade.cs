// Facade kit for the Mile High Club block (tower frame): curtain walls with depth, the way Rockstar's downtown towers get
// theirs (dt1_03, dt1_10, dt1_11): the glazing texture per floor and bay, aluminium fins on the mullion lines, a slab edge
// band at every floor, stone piers and fascias at street level, recessed vehicle entrances with roller shutters.
static partial class Build
{
    static Dictionary<string, string> FacCurtain() => Tex("dt1_03_rsnos_window_0005", "dt1_03_rsnos_window_0005_n", "dt1_03_rsnos_window_0005_s");
    static Dictionary<string, string> FacMarbleGlass() => Tex("im_dt1_10_windows_04", "im_dt1_10_windows_04_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
    static Dictionary<string, string> FacDark() => Tex("dt1_05_rsn_dc_window_hr_mission_0002", "dt1_05_rsn_dc_window_hr_mission_0002_n", "dt1_05_rsn_dc_window_hr_mission_0002_s");
    static Dictionary<string, string> FacAlu() => Tex("tl_v_office_aluminium", "iedlc_aluminium01_n", "xj_iedlc_metal01_s");
    static Dictionary<string, string> FacGranite() => Tex("xj_vdlcex1_granite01", "xj_iedlc_flatnormal_n", "xj_vdlcex1_granite01_s");
    static Dictionary<string, string> FacConc() => Tex("xj_iedlc_concrete02", "xj_iedlc_concrete03_n", "xj_iedlc_concrete004_s");

    // one outward face of the box u0..u1 x v0..v1, only the stretch a0..a1 along it, z0..z1; uv from the face's start
    // corner (so bays line up with fins placed from that corner) and from zRef in z (so floors line up)
    static void FaceR(Model md, Dictionary<string, string> tex, char side, double u0, double v0, double u1, double v1, double a0, double a1,
                      double z0, double z1, double tw, double th, double zRef, int[] c)
    {
        if (a1 - a0 < 0.01 || z1 - z0 < 0.01) return;
        var p = md.Get("stucco", tex);
        double h = z1 - z0, tv = -(z1 - zRef) / th;
        switch (side)
        {
            case 'S': Rect(p, a0, v0, z0, a1 - a0, 0, 0, 0, 0, h, tw, th, (a0 - u0) / tw, tv, -1, -1, c); break;
            case 'N': Rect(p, a1, v1, z0, a0 - a1, 0, 0, 0, 0, h, tw, th, (u1 - a1) / tw, tv, -1, -1, c); break;
            case 'E': Rect(p, u1, a0, z0, 0, a1 - a0, 0, 0, 0, h, tw, th, (a0 - v0) / tw, tv, -1, -1, c); break;
            default: Rect(p, u0, a1, z0, 0, a0 - a1, 0, 0, 0, h, tw, th, (v1 - a1) / tw, tv, -1, -1, c); break;
        }
    }
    static void Box4(Model md, Dictionary<string, string> tex, double u0, double v0, double u1, double v1, double z0, double z1, double tw, double th, double zRef, int[] c, string sides = "SNEW")
    {
        foreach (char s in sides) FaceR(md, tex, s, u0, v0, u1, v1, s == 'S' || s == 'N' ? u0 : v0, s == 'S' || s == 'N' ? u1 : v1, z0, z1, tw, th, zRef, c);
    }
    // the ring between the box and the box grown by d, at height z (facing up or down): tops and soffits of bands
    static void Ring(Model md, Dictionary<string, string> tex, double u0, double v0, double u1, double v1, double d, double z, bool down)
    {
        TopR(md, "stucco", tex, u0 - d, v0 - d, u1 + d, v0, z, 2, CM, down); TopR(md, "stucco", tex, u0 - d, v1, u1 + d, v1 + d, z, 2, CM, down);
        TopR(md, "stucco", tex, u0 - d, v0, u0, v1, z, 2, CM, down); TopR(md, "stucco", tex, u1, v0, u1 + d, v1, z, 2, CM, down);
    }
    // a band d deep round the box from z0 to z1 (slab edges, fascias, copings)
    static void Band(Model md, Dictionary<string, string> tex, double u0, double v0, double u1, double v1, double d, double z0, double z1, double tw, string sides = "SNEW", bool parapet = false)
    {
        if (parapet)   // seen from the roof too: its inner faces
        {
            var p = md.Get("stucco", tex); double mu = (u0 + u1) / 2, mv = (v0 + v1) / 2;
            foreach (char s in sides) { var (a, b, c, e) = s switch { 'S' => (u0, v0, u1, v0), 'N' => (u0, v1, u1, v1), 'W' => (u0, v0, u0, v1), _ => (u1, v0, u1, v1) }; WallF(p, a, b, c, e, z0, z1, tw, mu, mv, CM); }
        }
        Box4(md, tex, u0 - d, v0 - d, u1 + d, v1 + d, z0, z1, tw, Math.Max(0.5, z1 - z0), z0, CM, sides);
        Ring(md, tex, u0, v0, u1, v1, d, z1, false); Ring(md, tex, u0, v0, u1, v1, d, z0, true);
    }
    // vertical fins (w wide, d deep) on one face every 'step' from its start corner, z0..z1; collision up to zColl
    static void Fins(Model md, Dictionary<string, string> tex, char side, double u0, double v0, double u1, double v1, double step, double w, double d,
                     double z0, double z1, double zColl = double.NaN, Func<double, bool> skip = null)
    {
        bool alongU = side == 'S' || side == 'N';
        double a0 = alongU ? u0 : v0, a1 = alongU ? u1 : v1;
        for (double a = a0 + step; a < a1 - 0.2; a += step)
        {
            if (skip != null && skip(a)) continue;
            double fu0, fv0, fu1, fv1;
            if (alongU) { fu0 = a - w / 2; fu1 = a + w / 2; fv0 = side == 'S' ? v0 - d : v1; fv1 = side == 'S' ? v0 : v1 + d; }
            else { fv0 = a - w / 2; fv1 = a + w / 2; fu0 = side == 'W' ? u0 - d : u1; fu1 = side == 'W' ? u0 : u1 + d; }
            BlockR(md, "stucco", tex, fu0, fv0, z0, fu1, fv1, z1, 2, CM);
            if (!double.IsNaN(zColl)) CollR(fu0, fv0, z0, fu1, fv1, Math.Min(z1, zColl), M_CONCRETE, (98, 98));
        }
    }
    // a curtain-wall block: glazing per floor (th) and bay (tw), fins every 'fin' m, a slab band at every floor, corner piers
    static void CurtainBlock(Model md, double u0, double v0, double u1, double v1, double z0, double z1, double th, string sides, double fin = 3.0)
    {
        var glass = FacCurtain(); var alu = FacAlu(); var gran = FacGranite();
        Box4(md, glass, u0, v0, u1, v1, z0, z1, 6.0, th, z0, CM, sides);
        foreach (char s in sides) Fins(md, alu, s, u0, v0, u1, v1, fin, 0.22, 0.42, z0, z1, z0 + 4);
        for (double z = z0 + th; z < z1 - 0.5; z += th) Band(md, alu, u0, v0, u1, v1, 0.14, z - 0.32, z + 0.04, 3, sides);
        // stone piers at the corners
        foreach (var (cu, cv) in new[] { (u0, v0), (u1, v0), (u0, v1), (u1, v1) })
        {
            bool sU = cv == v0 ? sides.Contains('S') : sides.Contains('N'), sV = cu == u0 ? sides.Contains('W') : sides.Contains('E');
            if (!sU || !sV) continue;
            BlockR(md, "stucco", gran, cu - 0.9, cv - 0.9, z0, cu + 0.9, cv + 0.9, z1 + 0.6, 2, CM);
        }
    }
    // street-level storefront: dark glass with granite piers every 'step' m, gaps where doors are
    static void Storefront(Model md, char side, double u0, double v0, double u1, double v1, double z0, double z1, double step, (double a0, double a1)[] gaps, (int, int) collKey)
    {
        bool alongU = side == 'S' || side == 'N';
        double a0 = alongU ? u0 : v0, a1 = alongU ? u1 : v1;
        var cuts = gaps.Where(g => g.a1 > a0 && g.a0 < a1).OrderBy(g => g.a0).ToList();
        double cur = a0;
        foreach (var g in cuts.Append((a0: a1, a1: a1)))
        {
            double s0 = cur, s1 = Math.Min(g.a0, a1);
            FaceR(md, FacCurtain(), side, u0, v0, u1, v1, s0, s1, z0, z1, 6, z1 - z0, z0, CM);
            // depth: an aluminium transom at the door-head line and a sill at the pavement, both proud of the glass
            if (s1 - s0 > 0.2)
            {
                double mid = (s0 + s1) / 2, gz = alongU ? PlazaAt(mid, side == 'S' ? v0 - 1 : v1 + 1) : PlazaAt(side == 'W' ? u0 - 1 : u1 + 1, mid);
                if (double.IsNaN(gz)) gz = z0 + 1.5;
                foreach (var (b0, b1) in new[] { (gz + 3.1, gz + 3.25), (gz - 0.3, gz + 0.12) })
                {
                    if (alongU) BlockR(md, "stucco", FacAlu(), s0, side == 'S' ? v0 - 0.1 : v1, b0, s1, side == 'S' ? v0 : v1 + 0.1, b1, 2, CM);
                    else BlockR(md, "stucco", FacAlu(), side == 'W' ? u0 - 0.1 : u1, s0, b0, side == 'W' ? u0 : u1 + 0.1, s1, b1, 2, CM);
                }
            }
            cur = Math.Max(cur, g.a1);
        }
        Func<double, bool> inGap = a => gaps.Any(g => a > g.a0 - 0.8 && a < g.a1 + 0.8);
        bool alongPier(double a) => inGap(a);
        // piers: granite, 0.8 wide, 0.35 proud, with collision (people walk past them)
        for (double a = a0 + step; a < a1 - 0.5; a += step)
        {
            if (alongPier(a)) continue;
            double fu0, fv0, fu1, fv1, w = 0.8, d = 0.35;
            if (alongU) { fu0 = a - w / 2; fu1 = a + w / 2; fv0 = side == 'S' ? v0 - d : v1; fv1 = side == 'S' ? v0 : v1 + d; }
            else { fv0 = a - w / 2; fv1 = a + w / 2; fu0 = side == 'W' ? u0 - d : u1; fu1 = side == 'W' ? u0 : u1 + d; }
            BlockR(md, "stucco", FacGranite(), fu0, fv0, z0, fu1, fv1, z1, 2, CM, collKey, M_CONCRETE);
        }
    }
    // a vehicle entrance cut into a facade: a recess 'depth' deep behind the face, its floor at street level, a roller shutter
    // at the back, side walls, a lit ceiling, the parking sign over it. side = the face; door a0..a1 along it.
    static void CarRecess(Model md, char side, double faceAt, double a0, double a1, double depth, double zf, double h, string sign)
    {
        var conc = FacConc(); var dark = Tex("nk_vw_pent_black_01_ab", "xj_iedlc_flatnormal_n", "nk_vw_pent_black_gloss_01_s");
        double inw = side == 'N' || side == 'E' ? -1 : 1;   // from the face into the building
        double back = faceAt + inw * depth;
        bool alongU = side == 'S' || side == 'N';
        (double, double) P(double a, double d) => alongU ? (a, d) : (d, a);
        double lo = Math.Min(faceAt, back), hi = Math.Max(faceAt, back);
        // floor and ceiling
        if (alongU) { TopR(md, "stucco", conc, a0, lo, a1, hi, zf, 3, CM); TopR(md, "stucco", conc, a0, lo, a1, hi, zf + h, 3, CM, true); }
        else { TopR(md, "stucco", conc, lo, a0, hi, a1, zf, 3, CM); TopR(md, "stucco", conc, lo, a0, hi, a1, zf + h, 3, CM, true); }
        // side walls facing into the recess, the shutter facing out
        var pc = md.Get("stucco", conc);
        var (s0, s1) = (P(a0, faceAt), P(a0, back)); var (t0, t1) = (P(a1, faceAt), P(a1, back));
        var mid = P((a0 + a1) / 2, (faceAt + back) / 2);
        WallF(pc, s0.Item1, s0.Item2, s1.Item1, s1.Item2, zf, zf + h, 3, mid.Item1, mid.Item2, CM);
        WallF(pc, t0.Item1, t0.Item2, t1.Item1, t1.Item2, zf, zf + h, 3, mid.Item1, mid.Item2, CM);
        var front = P((a0 + a1) / 2, faceAt + (faceAt - back));
        var (b0, b1) = (P(a0, back), P(a1, back));
        WallF(md.Get("stucco", dark), b0.Item1, b0.Item2, b1.Item1, b1.Item2, zf, zf + h, 3, front.Item1, front.Item2, CM);
        // no gap under the floor's edge (the street slopes along the mouth) nor between the ceiling and the stone over it
        var (e0, e1) = (P(a0, faceAt), P(a1, faceAt)); WallF(pc, e0.Item1, e0.Item2, e1.Item1, e1.Item2, zf - 0.8, zf, 3, front.Item1, front.Item2, CM);
        var (h0, h1) = (P(a0, faceAt + inw * 0.05), P(a1, faceAt + inw * 0.05)); WallF(pc, h0.Item1, h0.Item2, h1.Item1, h1.Item2, zf + h - 0.02, zf + h + 0.5, 3, front.Item1, front.Item2, CM);
        // the shutter: Rockstar's slatted shutter (dt1_17's atlas), 0.2 m inside the frame
        var shut = md.Get("stucco", Tex("dt1_17_panels_doors_mlw", "dt1_17_panels_doors_mlw_n", "dt1_17_panels_doors_mlw_s"));
        double sb = back - inw * 0.02, sh = h - 0.4;
        var (q0, q1) = (P(a0 + 0.25, sb), P(a1 - 0.25, sb));
        double ux = q1.Item1 - q0.Item1, uy = q1.Item2 - q0.Item2;
        // face it outwards: the normal of (U x up) must point to 'front'
        double nx = uy, ny = -ux; if (nx * (front.Item1 - q0.Item1) + ny * (front.Item2 - q0.Item2) < 0) { q0 = P(a1 - 0.25, sb); q1 = P(a0 + 0.25, sb); ux = -ux; uy = -uy; }
        Rect(shut, q0.Item1, q0.Item2, zf, ux, uy, 0, 0, 0, sh, 1, 1, 0.335, 0.01, 0.615, 0.355, CM);
        // lights: a strip over the shutter, two downlights
        var neon = md.Get("fhlight", new() { ["DiffuseSampler"] = "isn_gar_neon_white" });
        var (n0, n1) = (P(a0 + 0.25, back - inw * 0.03), P(a1 - 0.25, back - inw * 0.03));
        WallF(neon, n0.Item1, n0.Item2, n1.Item1, n1.Item2, zf + sh + 0.08, zf + sh + 0.2, 1, front.Item1, front.Item2, CLit);
        foreach (double f in new[] { 0.3, 0.7 })
        {
            var lp = P(a0 + (a1 - a0) * f, (faceAt + back) / 2);
            md.Lights.Add(new Light { X = lp.Item1, Y = lp.Item2, Z = zf + h - 0.05, Intensity = 10, Falloff = 7, R = 230, G = 240, B = 255 });
            Lamp(md, lp.Item1, lp.Item2, zf + h, 0.6, 0.6);
        }
        // the sign over the opening, on the face
        var sg = md.Get("fhlight", new() { ["DiffuseSampler"] = sign });
        double sw = Math.Min(6.0, a1 - a0 - 1), sa0 = (a0 + a1) / 2 - sw / 2;
        var (g0, g1) = (P(sa0, faceAt - inw * 0.42), P(sa0 + sw, faceAt - inw * 0.42));   // in front of the granite fascia (0.35 proud)
        double gx = g1.Item1 - g0.Item1, gy = g1.Item2 - g0.Item2;
        if (gy * (front.Item1 - g0.Item1) - gx * (front.Item2 - g0.Item2) < 0) { (g0, g1) = (g1, g0); gx = -gx; gy = -gy; }
        Rect(sg, g0.Item1, g0.Item2, zf + h + 0.15, gx, gy, 0, 0, 0, sw / 4, 1, 1, 0, 0, 1, 1, CLit);
    }
}
