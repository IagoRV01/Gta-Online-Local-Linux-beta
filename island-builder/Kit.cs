// The building kit (2026-12): everything the new models are made of. A Kit is one building in its own frame (origin + yaw):
//   M  the building itself, seen from afar      D  small details, drawn up close      N  what glows at night only (a night model per area)
// All geometry is made of outward faces with textures in real metres (Mt), and Bake() darkens corners, soffits and feet with real
// ambient occlusion per vertex. Collisions go to the island's chunks. Coordinates: x right, y back, z up; fronts look to -y.
static partial class Build
{
    // ---------------------------------------------------------------- materials: template, textures, metres per repeat along u and v
    class Mat { public string Tpl; public Dictionary<string, string> Tex; public double US = 4, VS = 4; public int Coll = M_CONCRETE; }
    static readonly Dictionary<string, Mat> Mats = new();
    static readonly Dictionary<string, (double u, double v, bool gloss, int coll)> MatInfo = new()
    {
        ["concrete"] = (4.8, 4.8, false, M_CONCRETE), ["concraw"] = (5, 5, false, M_CONCRETE), ["travertine"] = (2.4, 2.4, true, M_CONCRETE), ["limestone"] = (2.4, 2.4, false, M_CONCRETE), ["brick"] = (1.95, 1.95, false, M_CONCRETE), ["brickw"] = (1.95, 1.95, false, M_CONCRETE), ["brickd"] = (1.95, 1.95, false, M_CONCRETE),
        ["metalw"] = (1.5, 3, true, M_CONCRETE), ["metald"] = (1.5, 3, true, M_CONCRETE), ["metalg"] = (1.5, 3, true, M_CONCRETE), ["brass"] = (1, 1, true, M_CONCRETE), ["steel"] = (1, 1, true, M_CONCRETE), ["black"] = (1, 1, true, M_CONCRETE), ["bronze"] = (1, 1, true, M_CONCRETE), ["roofseam"] = (2.2, 2.2, true, M_CONCRETE), ["roofseamr"] = (2.2, 2.2, true, M_CONCRETE), ["roofseamg"] = (2.2, 2.2, true, M_CONCRETE),
        ["deck"] = (3.6, 1.15, false, M_WOOD), ["slat"] = (1.12, 3.2, false, M_WOOD), ["slatd"] = (1.12, 3.2, false, M_WOOD), ["oak"] = (3.6, 1.1, true, M_WOOD), ["oakd"] = (3.6, 1.1, true, M_WOOD), ["chevron"] = (2.4, 2.4, true, M_WOOD), ["panel"] = (1.2, 2.6, false, M_WOOD), ["fence"] = (1.2, 2, false, M_WOOD),
        ["tile"] = (2.5, 2.9, false, M_CONCRETE), ["roofg"] = (4, 4, false, M_CONCRETE), ["roofw"] = (5, 5, false, M_CONCRETE), ["asphalt"] = (6, 6, false, M_TARMAC), ["apron"] = (10, 10, false, M_CONCRETE), ["pave"] = (2.4, 2.4, false, M_CONCRETE), ["paved"] = (2.4, 2.4, false, M_CONCRETE), ["pavew"] = (2.4, 2.4, false, M_CONCRETE), ["pavel"] = (2.4, 2.4, true, M_CONCRETE), ["walk"] = (3, 3, false, M_CONCRETE), ["cobble"] = (3.2, 3.2, false, M_CONCRETE), ["wave"] = (7, 7, false, M_CONCRETE), ["lawn"] = (5, 5, false, M_GRASS), ["gravel"] = (2, 2, false, M_DIRT), ["soil"] = (2.5, 2.5, false, M_DIRT), ["kerb"] = (2, 2, false, M_CONCRETE),
        ["paintw"] = (2, 2, false, M_TARMAC), ["painty"] = (2, 2, false, M_TARMAC), ["paintr"] = (2, 2, false, M_TARMAC), ["paintb"] = (2, 2, false, M_TARMAC), ["paintg"] = (2, 2, false, M_TARMAC), ["pool"] = (1.6, 1.6, true, M_CONCRETE), ["zellige"] = (0.8, 0.8, true, M_CONCRETE), ["subway"] = (1.6, 1.28, true, M_CONCRETE),
        ["marblew"] = (3, 3, true, M_CONCRETE), ["marbled"] = (3, 3, true, M_CONCRETE), ["marbleg"] = (3, 3, true, M_CONCRETE), ["terrazzo"] = (2, 2, true, M_CONCRETE), ["micro"] = (3.5, 3.5, false, M_CONCRETE), ["microd"] = (3.5, 3.5, false, M_CONCRETE), ["microg"] = (3.5, 3.5, false, M_CONCRETE),
        ["linen"] = (1, 1, false, M_PLASTER), ["linend"] = (1, 1, false, M_PLASTER), ["lineng"] = (1, 1, false, M_PLASTER), ["linenb"] = (1, 1, false, M_PLASTER), ["linenr"] = (1, 1, false, M_PLASTER), ["carpet"] = (2, 2, false, M_PLASTER), ["carpetd"] = (2, 2, false, M_PLASTER), ["carpetb"] = (2, 2, false, M_PLASTER), ["rib"] = (1.2, 1.2, false, M_PLASTER), ["ribd"] = (1.2, 1.2, false, M_PLASTER), ["ribg"] = (1.2, 1.2, false, M_PLASTER), ["cane"] = (0.6, 0.6, false, M_WOOD), ["leaf"] = (2.6, 2.6, false, M_PLASTER), ["leafb"] = (2.6, 2.6, false, M_PLASTER),
        ["veneer"] = (1.6, 3.2, true, M_WOOD), ["veneerd"] = (1.6, 3.2, true, M_WOOD), ["lavarock"] = (6, 6, false, M_ROCK), ["helipad"] = (12, 12, false, M_CONCRETE), ["court"] = (28, 14, false, M_TARMAC), ["awnr"] = (2, 2, false, M_PLASTER), ["awnb"] = (2, 2, false, M_PLASTER), ["awng"] = (2, 2, false, M_PLASTER), ["awny"] = (2, 2, false, M_PLASTER),
    };
    static Mat Mt(string n)
    {
        if (Mats.TryGetValue(n, out var m)) return m;
        if (n.StartsWith("plaster_")) m = new Mat { Tpl = "kmat", Tex = new() { ["DiffuseSampler"] = "kit_" + n, ["BumpSampler"] = "kit_plaster_n", ["SpecSampler"] = "kit_plaster_s" }, US = 4, VS = 4, Coll = M_PLASTER };
        else if (n.StartsWith("neon_")) m = new Mat { Tpl = "fhled", Tex = new() { ["DiffuseSampler"] = "kit_" + n }, US = 1, VS = 1 };
        else if (n.StartsWith("lit_")) m = new Mat { Tpl = "kem", Tex = new() { ["DiffuseSampler"] = "kit_neon_" + n[4..] }, US = 1, VS = 1 };      // glows by day too (interiors)
        else if (n.StartsWith("glass_")) m = new Mat { Tpl = "kwin", Tex = new() { ["DiffuseSampler"] = "kit_" + n }, US = 6, VS = 6 };                // mirror glass, opaque
        else if (n == "clear") m = new Mat { Tpl = "fhclear", Tex = new(), US = 2, VS = 2 };                                                            // see-through (opacity = vertex alpha)
        else if (n == "water") m = new Mat { Tpl = "poolwater", Tex = new(), US = 4, VS = 4 };
        else if (n == "lava") m = new Mat { Tpl = "klava", Tex = new() { ["DiffuseSampler"] = "kit_lava" }, US = 17, VS = 17 };
        else if (n == "shopin") m = new Mat { Tpl = "kem", Tex = new() { ["DiffuseSampler"] = "kit_shops" }, US = 1, VS = 1 };   // the back wall of a shop window
        else if (n is "win_home" or "win_office" or "shops") m = new Mat { Tpl = "kwin", Tex = new() { ["DiffuseSampler"] = "kit_" + n }, US = 1, VS = 1 };
        else if (n is "win_home_e" or "win_office_e" or "shops_e" or "signs") m = new Mat { Tpl = n is "signs" or "shops_e" ? "knight2" : "knight", Tex = new() { ["DiffuseSampler"] = "kit_" + n }, US = 1, VS = 1 };
        else { var i = MatInfo[n]; m = new Mat { Tpl = i.gloss ? "kgloss" : n is "concrete" or "concraw" or "carpet" or "carpetd" or "carpetb" || n.StartsWith("linen") ? "kmats" : "kmat", Tex = new() { ["DiffuseSampler"] = "kit_" + n, ["BumpSampler"] = "kit_" + n + "_n", ["SpecSampler"] = "kit_" + n + "_s" }, US = i.u, VS = i.v, Coll = i.coll }; }
        if (n == "black") m.Tex["BumpSampler"] = "kit_flat_n";      // powder coat: its grain read as wrinkled plastic on the door casings under a lamp
        return Mats[n] = m;
    }

    // the game's textures used before the second edition -> our own material (everything built with Tex() changes with it)
    static readonly Dictionary<string, string> TexKit = new()
    {
        ["tl_v_office_aluminium"] = "metalg", ["xj_vdlcex1_wood_mix01"] = "veneer", ["xj_vdlcex1_granite01"] = "travertine", ["nk_vw_pent_wenge_wood_01_ab"] = "veneerd", ["xj_iedlc_wood01"] = "veneer", ["xj_iedlc_plainwalls01"] = "plaster_white", ["bh1_15_wmarbletile3"] = "marblew",
        ["xj_iedlc_concrete02"] = "concrete", ["p_gold2"] = "brass", ["nk_vw_pent_black_01_ab"] = "black", ["xj_v_greynew01_d"] = "plaster_grey", ["xj_iedlc_metal01"] = "steel", ["xj_iedlc_concrete03"] = "concrete", ["xj_iedlc_concrete004"] = "concrete", ["xj_iedlc_concrete01"] = "concrete", ["rsn_ns_teracottatile_0001"] = "brick",
        ["nk_vw_pent_tile_marble_01_ab"] = "marblew", ["nk_vw_pent_plaster_white_01_ab"] = "plaster_white", ["dt1_06_concrete_dry_roof"] = "gravel", ["os_woodceiling"] = "slat", ["nk_wv_pent_chevron_wood_02_ab"] = "chevron", ["nk_vw_pent_wood_groove_01_ab"] = "slatd", ["nk_vw_pent_wallpaper_ab"] = "plaster_cream", ["nk_vw_pent_metal_panel_ab"] = "metald",
        ["dt1_05_rsn_dc_window_hr_mission_0002"] = "ribd", ["dlc19_xj_marble_07"] = "marbled", ["os_v_fh_floortile_d"] = "terrazzo", ["nk_vw_pent_leather_panel_01_ab"] = "lineng", ["mlw_stucco_rustic_ab"] = "plaster_cream", ["mh_v_fh_woodfloor02_d"] = "oak", ["mh_v_fh_paintwhite_d"] = "plaster_white", ["ls_woodceiling_d"] = "slat",
        ["dt1_17_panels_doors_mlw"] = "ribd", ["isn_plaza_paving"] = "pavel", ["isn_plaza_border"] = "paved", ["im_grass13bdeep"] = "lawn", ["dt1_00_rsn_cmk_wall01"] = "concrete", ["xj_iedlc_granite01"] = "limestone", ["os_v_fh_paintkitchen_d"] = "plaster_white", ["os_v_fh_paintdark_d"] = "plaster_char", ["mh_v_fh_brickwall_d"] = "brick", ["gz_dlc_impexp_wall01"] = "concraw", ["dlc19_xj_marble_02"] = "marblew", ["dlc19_xj_marble_01"] = "marblew",
    };
    static Dictionary<string, string> Tex(string d, string n = "tl_v_psycheoffice_wall1_n", string s = "tl_v_rockclub_wall1_s") => TexKit.TryGetValue(d, out var k) ? Mt(k).Tex :
        new() { ["DiffuseSampler"] = d, ["BumpSampler"] = n, ["SpecSampler"] = s };
    // ---------------------------------------------------------------- night models, one per 200 m cell (Gori hides them by day: ISLAND_NIGHT)
    static readonly Dictionary<(int, int), Model> NightCells = new();
    static Model NightAt(double x, double y)
    {
        var k = ((int)Math.Floor(x / 220), (int)Math.Floor(y / 220)); if (NightCells.TryGetValue(k, out var m)) return m;
        m = new Model { Name = $"islaneon_night_{k.Item1 + 9}_{k.Item2 + 9}", Txd = "islaneon_txd", OX = (k.Item1 + .5) * 220, OY = (k.Item2 + .5) * 220, Lod = 3000 };
        NightCells[k] = m; Models.Add(m); Ents.Add((m.Name, WX + m.OX, WY + m.OY, 0, 0, 3000)); return m;
    }

    partial class Kit
    {
        public Model M, D; public double X, Y, Z, Yaw, C, S; public Random Rnd; public string Name; readonly List<(Model, float)> all = new(); public double GroundAt = 0;   // z of the ground round it (for the occlusion)
        public bool Coll = true;
        public Kit(string name, double x, double y, double z, double yaw = 0, float lod = 1500, float det = 260)
        {
            Name = name; X = x; Y = y; Z = z; Yaw = yaw; C = Math.Cos(yaw * Math.PI / 180); S = Math.Sin(yaw * Math.PI / 180); Rnd = new Random(Joaat(name)); M = new Model { Name = "islaneon_" + name, Txd = "islaneon_txd", OX = 0, OY = 0, Lod = lod }; D = new Model { Name = "islaneon_" + name + "_d", Txd = "islaneon_txd", Lod = det };
            all.Add((M, lod)); all.Add((D, det));
        }
        static int Joaat(string s) { unchecked { uint h = 0; foreach (char c in s) { h += c; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return (int)(h & 0x7fffffff); } }
        public (double x, double y) W(double x, double y) => (X + x * C - y * S, Y + x * S + y * C);          // local -> island
        // ---- faces
        public static readonly int[] CO = { 235, 0, 0, 255 };
        public void Face(Model md, string mat, double ax, double ay, double az, double ux, double uy, double uz, double vx, double vy, double vz, double ou = double.NaN, double ov = 0, int[] c = null)
        {   // textures run along the wall: u from the position along U so neighbouring faces join, v from the height
            var m = Mt(mat); double ul = Math.Sqrt(ux * ux + uy * uy + uz * uz), vl = Math.Sqrt(vx * vx + vy * vy + vz * vz); if (ul < 1e-4 || vl < 1e-4) return;
            double u0 = double.IsNaN(ou) ? (ax * ux + ay * uy + az * uz) / ul : ou, v0 = (ax * vx + ay * vy + az * vz) / vl + ov;
            Rect(md.Get(m.Tpl, m.Tex), ax, ay, az, ux, uy, uz, vx, vy, vz, 1, 1, u0 / m.US, -(v0 + vl) / m.VS, (u0 + ul) / m.US + 1e-9, -v0 / m.VS, c ?? CO);
            FixUv(md.Get(m.Tpl, m.Tex), u0 / m.US, (u0 + ul) / m.US, -(v0 + vl) / m.VS, -v0 / m.VS);
        }
        static void FixUv(Part p, double u0, double u1, double v0, double v1)
        {   // Rect treats negative end coordinates as "not given": set the four corners straight (bottom, bottom, top, top)
            int n = p.Verts.Count - 4; double[] us = { u0, u1, u1, u0 }, vs = { v1, v1, v0, v0 }; for (int k = 0; k < 4; k++) { p.Verts[n + k].U0 = p.Verts[n + k].U1 = us[k]; p.Verts[n + k].V0 = p.Verts[n + k].V1 = vs[k]; }
        }
        public void Pic(Model md, string mat, double ax, double ay, double az, double ux, double uy, double uz, double vx, double vy, double vz, double u0, double v0, double u1, double v1, int[] c = null)
        { var m = Mt(mat); var p = md.Get(m.Tpl, m.Tex); Rect(p, ax, ay, az, ux, uy, uz, vx, vy, vz, 1, 1, 0, 0, 1, 1, c ?? CO); FixUv(p, u0, u1, v0, v1); }
        // faces: any of S N E W T B
        public void Box(string mat, double x0, double y0, double z0, double x1, double y1, double z1, string faces = "SNEWT", bool coll = false, Model md = null, string top = null, int[] c = null)
        {
            md ??= M; if (x1 < x0) (x0, x1) = (x1, x0); if (y1 < y0) (y0, y1) = (y1, y0); double w = x1 - x0, d = y1 - y0, h = z1 - z0;
            if (faces.Contains('S')) Face(md, mat, x0, y0, z0, w, 0, 0, 0, 0, h, c: c); if (faces.Contains('N')) Face(md, mat, x1, y1, z0, -w, 0, 0, 0, 0, h, c: c);
            if (faces.Contains('E')) Face(md, mat, x1, y0, z0, 0, d, 0, 0, 0, h, c: c); if (faces.Contains('W')) Face(md, mat, x0, y1, z0, 0, -d, 0, 0, 0, h, c: c);
            if (faces.Contains('T')) Face(md, top ?? mat, x0, y0, z1, w, 0, 0, 0, d, 0, c: c); if (faces.Contains('B')) Face(md, mat, x0, y1, z0, w, 0, 0, 0, -d, 0, c: c);
            if (coll) CBox(x0, y0, z0, x1, y1, z1, Mt(top ?? mat).Coll);
        }
        // a prism over a counter-clockwise footprint; sides smoothed across small angles, caps by ear clipping
        public void Prism(string mat, List<(double x, double y)> p, double z0, double z1, bool top = true, bool bottom = false, bool coll = false, Model md = null, string topMat = null, bool sides = true, string botMat = null)
        {
            md ??= M; int n = p.Count; if (sides) Sides(md, mat, p, z0, z1); if (top) Cap(md, topMat ?? mat, p, z1, true); if (bottom) Cap(md, botMat ?? mat, p, z0, false);
            if (coll) CPrism(p, z0, z1, Mt(topMat ?? mat).Coll);
        }
        public void Sides(Model md, string mat, List<(double x, double y)> p, double z0, double z1, double z0b = double.NaN)
        {
            int n = p.Count; var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); double u = 0; var nr = new (double x, double y)[n]; for (int i = 0; i < n; i++) { var a = p[i]; var b = p[(i + 1) % n]; double L = Hyp(b.x - a.x, b.y - a.y) + 1e-9; nr[i] = ((b.y - a.y) / L, -(b.x - a.x) / L); }
            (double, double) Smooth2(int i, int j) { var a = nr[i]; var b = nr[j]; if (a.x * b.x + a.y * b.y < 0.80) return a; double x = a.x + b.x, y = a.y + b.y, l = Hyp(x, y); return (x / l, y / l); }
            for (int i = 0; i < n; i++)
            {
                var a = p[i]; var b = p[(i + 1) % n]; double L = Hyp(b.x - a.x, b.y - a.y); if (L < 1e-4) continue; var na = Smooth2(i, (i + n - 1) % n); var nb = Smooth2(i, (i + 1) % n); double tx = (b.x - a.x) / L, ty = (b.y - a.y) / L; int k = pt.Verts.Count;
                V Q((double x, double y) q, double z, (double x, double y) nn, double uu) => new V { X = q.x, Y = q.y, Z = z, NX = nn.x, NY = nn.y, NZ = 0, U0 = uu / m.US, V0 = -z / m.VS, U1 = uu / m.US, V1 = -z / m.VS, TX = tx, TY = ty, C0 = CO };
                pt.Verts.Add(Q(a, z0, na, u)); pt.Verts.Add(Q(b, z0, nb, u + L)); pt.Verts.Add(Q(b, z1, nb, u + L)); pt.Verts.Add(Q(a, z1, na, u)); pt.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 }); u += L;
            }
        }
        public void Cap(Model md, string mat, List<(double x, double y)> p, double z, bool up)
        {
            var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); int b = pt.Verts.Count; foreach (var q in p) pt.Verts.Add(new V { X = q.x, Y = q.y, Z = z, NZ = up ? 1 : -1, U0 = q.x / m.US, V0 = -q.y / m.VS, U1 = q.x / m.US, V1 = -q.y / m.VS, C0 = CO });
            foreach (var (i, j, k) in Ears(p)) pt.Idx.AddRange(up ? new[] { b + i, b + j, b + k } : new[] { b + i, b + k, b + j });
        }
        // a flat ring between an outline and the same outline moved in by w (parapet tops, coping, kerbs)
        public void Ring(string mat, List<(double x, double y)> p, double w, double z0, double z1, bool coll = false, Model md = null, string topMat = null, bool inner = true)
        {
            md ??= M; var q = Offset(p, -w); Sides(md, mat, p, z0, z1); var r = new List<(double x, double y)>(q); r.Reverse(); if (inner) Sides(md, mat, r, z0, z1); var m = Mt(topMat ?? mat); var pt = md.Get(m.Tpl, m.Tex); int n = p.Count;
            for (int i = 0; i < n; i++) { int j = (i + 1) % n, k = pt.Verts.Count; foreach (var a in new[] { p[i], p[j], q[j], q[i] }) pt.Verts.Add(new V { X = a.x, Y = a.y, Z = z1, NZ = 1, U0 = a.x / m.US, V0 = -a.y / m.VS, U1 = a.x / m.US, V1 = -a.y / m.VS, C0 = CO }); pt.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 }); if (coll && Hyp(p[j].x - p[i].x, p[j].y - p[i].y) > 0.05) CQuadBox(p[i], p[j], q[j], q[i], z0, z1); }
        }
// the underside of something that oversails an outline by o
        void Under(string mat, List<(double x, double y)> p, double o, double z)
        { var q = Offset(p, o); for (int i = 0; i < p.Count; i++) { int j = (i + 1) % p.Count; Quad4(mat, (p[i].x, p[i].y, z), (p[j].x, p[j].y, z), (q[j].x, q[j].y, z), (q[i].x, q[i].y, z)); } }
        public static double Hyp(double a, double b) => Math.Sqrt(a * a + b * b);
        public static List<(double x, double y)> Rec(double x0, double y0, double x1, double y1) => new() { (x0, y0), (x1, y0), (x1, y1), (x0, y1) };
        // rounded rectangle; r per corner: SW, SE, NE, NW
        public static List<(double x, double y)> RRec(double x0, double y0, double x1, double y1, double sw, double se, double ne, double nw, int seg = 8)
        {
            var o = new List<(double x, double y)>(); void A(double cx, double cy, double r, double a0) { if (r <= 0.01) { o.Add((cx, cy)); return; } for (int k = 0; k <= seg; k++) { double a = (a0 + 90.0 * k / seg) * Math.PI / 180; o.Add((cx + r * Math.Cos(a), cy + r * Math.Sin(a))); } }
            A(x0 + sw, y0 + sw, sw, 180); A(x1 - se, y0 + se, se, 270); A(x1 - ne, y1 - ne, ne, 0); A(x0 + nw, y1 - nw, nw, 90); return o;
        }
        public static List<(double x, double y)> Circ(double cx, double cy, double r, int seg = 24, double a0 = 0) { var o = new List<(double x, double y)>(); for (int k = 0; k < seg; k++) { double a = a0 + k * 2 * Math.PI / seg; o.Add((cx + r * Math.Cos(a), cy + r * Math.Sin(a))); } return o; }
        // moves every edge out by d (mitred)
        public static List<(double x, double y)> Offset(List<(double x, double y)> p, double d)
        {
            int n = p.Count; var o = new List<(double x, double y)>(); for (int i = 0; i < n; i++) { var a = p[(i + n - 1) % n]; var b = p[i]; var c = p[(i + 1) % n]; double l1 = Hyp(b.x - a.x, b.y - a.y) + 1e-9, l2 = Hyp(c.x - b.x, c.y - b.y) + 1e-9, n1x = (b.y - a.y) / l1, n1y = -(b.x - a.x) / l1, n2x = (c.y - b.y) / l2, n2y = -(c.x - b.x) / l2, sx = n1x + n2x, sy = n1y + n2y, k = d * 2 / Math.Max(0.35, sx * sx + sy * sy); o.Add((b.x + sx * k, b.y + sy * k)); } return o;
        }
        public static List<(int, int, int)> Ears(List<(double x, double y)> p)
        {
            var o = new List<(int, int, int)>(); var ix = Enumerable.Range(0, p.Count).ToList(); double Cr(int a, int b, int c) => (p[b].x - p[a].x) * (p[c].y - p[a].y) - (p[b].y - p[a].y) * (p[c].x - p[a].x);
            bool In(int a, int b, int c, int q) => Cr(a, b, q) >= -1e-9 && Cr(b, c, q) >= -1e-9 && Cr(c, a, q) >= -1e-9; int guard = 0;
            while (ix.Count > 3 && guard++ < 5000) { bool cut = false; int bestI = -1; double best = -1; for (int i = 0; i < ix.Count; i++) { int a = ix[(i + ix.Count - 1) % ix.Count], b = ix[i], c = ix[(i + 1) % ix.Count]; double cr = Cr(a, b, c); if (cr <= 1e-9) continue; if (ix.Any(q => q != a && q != b && q != c && In(a, b, c, q))) continue; double l = Math.Max(Hyp(p[a].x - p[c].x, p[a].y - p[c].y), .01), sc = cr / (l * l); if (sc > best) { best = sc; bestI = i; } } if (bestI >= 0) { o.Add((ix[(bestI + ix.Count - 1) % ix.Count], ix[bestI], ix[(bestI + 1) % ix.Count])); ix.RemoveAt(bestI); cut = true; } if (!cut) { ix.RemoveAt(0); } }
            if (ix.Count == 3) o.Add((ix[0], ix[1], ix[2])); return o;
        }
        // tapering round column / disc; and a tube along a path
        public void Cyl(string mat, double cx, double cy, double z0, double z1, double r0, double r1 = -1, int seg = 16, bool top = true, bool coll = false, Model md = null, bool bottom = false)
        {
            md ??= M; if (r1 < 0) r1 = r0; var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); double sl = (r0 - r1) / Math.Max(1e-6, z1 - z0), nl = Hyp(1, sl), rep = Math.Max(1, Math.Round(2 * Math.PI * Math.Max(r0, r1) / m.US)); int b = pt.Verts.Count;
            for (int k = 0; k <= seg; k++) { double a = 2 * Math.PI * k / seg, c = Math.Cos(a), s = Math.Sin(a); foreach (var (r, z) in new[] { (r0, z0), (r1, z1) }) pt.Verts.Add(new V { X = cx + c * r, Y = cy + s * r, Z = z, NX = c / nl, NY = s / nl, NZ = sl / nl, U0 = rep * k / seg, V0 = -z / m.VS, U1 = rep * k / seg, V1 = -z / m.VS, TX = -s, TY = c, C0 = CO }); }
            for (int k = 0; k < seg; k++) pt.Idx.AddRange(new[] { b + 2 * k, b + 2 * k + 2, b + 2 * k + 3, b + 2 * k, b + 2 * k + 3, b + 2 * k + 1 });
            if (top && r1 > 0.01) Cap(md, mat, Circ(cx, cy, r1, seg), z1, true); if (bottom) Cap(md, mat, Circ(cx, cy, r0, seg), z0, false); if (coll) CPrism(Circ(cx, cy, Math.Max(r0, r1), Math.Min(seg, 10)), z0, z1, Mt(mat).Coll);
        }
        public void Dome(string mat, double cx, double cy, double z, double r, double h, int seg = 24, int rows = 8, Model md = null)
        {
            md ??= M; var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); int b = pt.Verts.Count; for (int i = 0; i <= rows; i++) for (int k = 0; k <= seg; k++) { double t = i * Math.PI / 2 / rows, a = 2 * Math.PI * k / seg, c = Math.Cos(t), s = Math.Sin(t), nx = c * Math.Cos(a) / r, ny = c * Math.Sin(a) / r, nz = s / h, l = Math.Sqrt(nx * nx + ny * ny + nz * nz); pt.Verts.Add(new V { X = cx + r * c * Math.Cos(a), Y = cy + r * c * Math.Sin(a), Z = z + h * s, NX = nx / l, NY = ny / l, NZ = nz / l, U0 = 6.28 * r * k / seg / m.US, V0 = -r * t / m.VS, TX = -Math.Sin(a), TY = Math.Cos(a), C0 = CO }); }
            for (int i = 0; i < rows; i++) for (int k = 0; k < seg; k++) { int q = b + i * (seg + 1) + k, w = q + seg + 1; pt.Idx.AddRange(new[] { q, q + 1, w + 1, q, w + 1, w }); }
        }
        public void Tube(string mat, IList<(double x, double y, double z)> p, double r, int seg = 6, Model md = null)
        {
            var cl = new List<(double x, double y, double z)>(); foreach (var q in p) if (cl.Count == 0 || Math.Abs(q.x - cl[^1].x) + Math.Abs(q.y - cl[^1].y) + Math.Abs(q.z - cl[^1].z) > 1e-4) cl.Add(q); if (cl.Count < 2) return; p = cl;   // (a repeated point has no direction)
            md ??= D; var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); int b0 = pt.Verts.Count, n = p.Count;
            for (int i = 0; i < n; i++)
            {
                var a = p[Math.Max(0, i - 1)]; var c = p[Math.Min(n - 1, i + 1)]; double tx = c.x - a.x, ty = c.y - a.y, tz = c.z - a.z, l = Math.Sqrt(tx * tx + ty * ty + tz * tz) + 1e-9; tx /= l; ty /= l; tz /= l; double sx, sy, sz; if (Math.Abs(tz) > .9) { sx = 1; sy = 0; sz = 0; } else { sx = -ty; sy = tx; sz = 0; }
                double q = Math.Sqrt(sx * sx + sy * sy); sx /= q; sy /= q; double ux = ty * sz - tz * sy, uy = tz * sx - tx * sz, uz = tx * sy - ty * sx;
                for (int k = 0; k <= seg; k++) { double g = 2 * Math.PI * k / seg, cc = Math.Cos(g), ss = Math.Sin(g), nx = sx * cc + ux * ss, ny = sy * cc + uy * ss, nz = sz * cc + uz * ss; pt.Verts.Add(new V { X = p[i].x + nx * r, Y = p[i].y + ny * r, Z = p[i].z + nz * r, NX = nx, NY = ny, NZ = nz, U0 = (double)k / seg, V0 = i * .5, TX = tx, TY = ty, TZ = tz, C0 = CO }); }
            }
            for (int i = 0; i < n - 1; i++) for (int k = 0; k < seg; k++) { int q = b0 + i * (seg + 1) + k, w = q + seg + 1; pt.Idx.AddRange(new[] { q, w + 1, w, q, q + 1, w + 1 }); }
        }
        // a slanted or free quad (a, b, c, d counter-clockwise from outside), textured in metres along ab
        public void Quad4(string mat, (double x, double y, double z) a, (double x, double y, double z) b, (double x, double y, double z) c, (double x, double y, double z) d, bool coll = false, Model md = null, bool two = false)
        {
            md ??= M; var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, L = Math.Sqrt(ux * ux + uy * uy + uz * uz) + 1e-9; ux /= L; uy /= L; uz /= L; double wx = d.x - a.x, wy = d.y - a.y, wz = d.z - a.z; if (wx * wx + wy * wy + wz * wz < 1e-6) { wx = c.x - b.x; wy = c.y - b.y; wz = c.z - b.z; } double nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx, nl = Math.Sqrt(nx * nx + ny * ny + nz * nz) + 1e-9; nx /= nl; ny /= nl; nz /= nl; double vx = ny * uz - nz * uy, vy = nz * ux - nx * uz, vz = nx * uy - ny * ux;
            for (int s = 0; s < (two ? 2 : 1); s++)
            {
                int k = pt.Verts.Count; double f = s == 0 ? 1 : -1; foreach (var q in new[] { a, b, c, d }) { double dx = q.x - a.x, dy = q.y - a.y, dz = q.z - a.z, uu = (dx * ux + dy * uy + dz * uz) / m.US, vv = -(dx * vx + dy * vy + dz * vz) / m.VS; pt.Verts.Add(new V { X = q.x, Y = q.y, Z = q.z, NX = nx * f, NY = ny * f, NZ = nz * f, U0 = uu, V0 = vv, U1 = uu, V1 = vv, TX = ux, TY = uy, TZ = uz, C0 = CO }); }
                pt.Idx.AddRange(s == 0 ? new[] { k, k + 1, k + 2, k, k + 2, k + 3 } : new[] { k, k + 2, k + 1, k, k + 3, k + 2 });
            }
            if (coll) CTri(new[] { a, b, c, d }, m.Coll);
        }

        // ---- open paths and curtain walls
        public void Path(Model md, string mat, List<(double x, double y)> p, double z0, double z1, double lift = 0)
        {
            var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex); double u = 0; int n = p.Count - 1; var nr = new (double x, double y)[n]; for (int i = 0; i < n; i++) { double L = Hyp(p[i + 1].x - p[i].x, p[i + 1].y - p[i].y) + 1e-9; nr[i] = ((p[i + 1].y - p[i].y) / L, -(p[i + 1].x - p[i].x) / L); }
            (double x, double y) Sm(int i, int j) { if (j < 0 || j >= n) return nr[i]; var a = nr[i]; var b = nr[j]; if (a.x * b.x + a.y * b.y < .8) return a; double x = a.x + b.x, y = a.y + b.y, l = Hyp(x, y); return (x / l, y / l); }
            for (int i = 0; i < n; i++) { var a = p[i]; var b = p[i + 1]; double L = Hyp(b.x - a.x, b.y - a.y); if (L < 1e-4) continue; var na = Sm(i, i - 1); var nb = Sm(i, i + 1); int k = pt.Verts.Count; V Q((double x, double y) q, double z, (double x, double y) q2, double uu) => new V { X = q.x + q2.x * lift, Y = q.y + q2.y * lift, Z = z, NX = q2.x, NY = q2.y, U0 = uu / m.US, V0 = -z / m.VS, U1 = uu / m.US, V1 = -z / m.VS, TX = (b.x - a.x) / L, TY = (b.y - a.y) / L, C0 = CO }; pt.Verts.Add(Q(a, z0, na, u)); pt.Verts.Add(Q(b, z0, nb, u + L)); pt.Verts.Add(Q(b, z1, nb, u + L)); pt.Verts.Add(Q(a, z1, na, u)); pt.Idx.AddRange(new[] { k, k + 1, k + 2, k, k + 2, k + 3 }); u += L; }
        }
        static List<(double x, double y)> Closed(List<(double x, double y)> p) { var q = p.ToList(); q.Add(p[0]); return q; }
        // floor band all round: rooms with a spandrel below, thin fins every `fin` metres, a projecting slab edge
        public void Curtain(List<(double x, double y)> p, double z0, int floors, double fh, string kind, string span, double spanH = .9, double fin = 0, string finMat = "metalg", double finOut = .18, double slab = 0, double pitch = 3)
        {
            var c = Closed(p); for (int f = 0; f < floors; f++) { double z = z0 + f * fh; Sides(M, span, p, z, z + spanH); Rooms(kind, c, z + spanH, fh - spanH, pitch, true, fin > 0 ? finMat : "metald", fin <= 0); if (slab > 0) Ledge(span, p, slab, z + spanH - .25, .25); }
            if (fin <= 0) return; double H = floors * fh; for (int i = 0; i < p.Count; i++) { var a = p[i]; var b = p[(i + 1) % p.Count]; double L = Hyp(b.x - a.x, b.y - a.y); if (L < .6) { if (i % 2 == 0) Fin(a, (b.x - a.x) / (L + 1e-9), (b.y - a.y) / (L + 1e-9)); continue; } int n = Math.Max(1, (int)Math.Round(L / fin)); for (int k = 0; k < n; k++) Fin((a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n), (b.x - a.x) / L, (b.y - a.y) / L); }
            void Fin((double x, double y) q, double tx, double ty) { double nx = ty, ny = -tx, w = .05, o = finOut; Face(M, finMat, q.x - tx * w + nx * o, q.y - ty * w + ny * o, z0, tx * 2 * w, ty * 2 * w, 0, 0, 0, H); Face(M, finMat, q.x - tx * w, q.y - ty * w, z0, nx * o, ny * o, 0, 0, 0, H); Face(M, finMat, q.x + tx * w + nx * o, q.y + ty * w + ny * o, z0, -nx * o, -ny * o, 0, 0, 0, H); }
        }
        // a shelf standing out all round an outline: edge, top and soffit
        public void Ledge(string mat, List<(double x, double y)> p, double o, double z, double t, Model md = null, bool open = false)
        {
            md ??= M; var q = Offset(p, o); int n = p.Count; if (open) Path(md, mat, q, z, z + t); else Sides(md, mat, q, z, z + t); var m = Mt(mat); var pt = md.Get(m.Tpl, m.Tex);
            for (int i = 0; i < (open ? n - 1 : n); i++) { int j = (i + 1) % n; foreach (bool up in new[] { true, false }) { int k = pt.Verts.Count; double zz = up ? z + t : z; foreach (var a in new[] { q[i], q[j], p[j], p[i] }) pt.Verts.Add(new V { X = a.x, Y = a.y, Z = zz, NZ = up ? 1 : -1, U0 = a.x / m.US, V0 = -a.y / m.VS, U1 = a.x / m.US, V1 = -a.y / m.VS, C0 = CO }); pt.Idx.AddRange(up ? new[] { k, k + 1, k + 2, k, k + 2, k + 3 } : new[] { k, k + 2, k + 1, k, k + 3, k + 2 }); } }
        }
        // ---- collisions (island frame, turned)
        Coll own; Coll At() => own ?? CollAt(X, Y);
        public Kit Embed() { own = M.Phys = new Coll(); return this; }      // the model takes its collision along (shared and moving models)
        public void CTri(IList<(double x, double y, double z)> p, int mat) { if (!Coll) return; var c = At(); int b = c.Vs.Count; foreach (var q in p) { var w = W(q.x, q.y); c.Vs.Add(own != null ? (w.x, w.y, Z + q.z) : (WX + w.x, WY + w.y, Z + q.z)); } for (int k = 2; k < p.Count; k++) c.Tris.Add((b, b + k - 1, b + k, mat)); }
        public void CPrism(List<(double x, double y)> p, double z0, double z1, int mat)
        { for (int i = 0; i < p.Count; i++) { var a = p[i]; var b = p[(i + 1) % p.Count]; CTri(new[] { (a.x, a.y, z0), (b.x, b.y, z0), (b.x, b.y, z1), (a.x, a.y, z1) }, mat); } foreach (var (i, j, k) in Ears(p)) { CTri(new[] { (p[i].x, p[i].y, z1), (p[j].x, p[j].y, z1), (p[k].x, p[k].y, z1) }, mat); CTri(new[] { (p[i].x, p[i].y, z0), (p[k].x, p[k].y, z0), (p[j].x, p[j].y, z0) }, mat); } }
        public void CBox(double x0, double y0, double z0, double x1, double y1, double z1, int mat = M_CONCRETE) => CPrism(Rec(Math.Min(x0, x1), Math.Min(y0, y1), Math.Max(x0, x1), Math.Max(y0, y1)), z0, z1, mat);
        void CQuadBox((double x, double y) a, (double x, double y) b, (double x, double y) c, (double x, double y) d, double z0, double z1) => CPrism(new() { a, b, c, d }, z0, z1, M_CONCRETE);
        // ---- props and lights
        public void Prop(string arch, double x, double y, double z, double yaw = 0, float lod = 160) { var w = W(x, y); Ents.Add((arch, WX + w.x, WY + w.y, Z + z, Yaw + yaw, lod)); }
        public void Lamp(double x, double y, double z, double fall = 9, double inten = 6, string col = "warm", bool spot = false, double dx = 0, double dy = 0, double dz = -1, double outer = 55)
        { var (r, g, b) = col switch { "pink" => (255, 70, 180), "cyan" => (60, 220, 255), "amber" => (255, 170, 60), "violet" => (150, 90, 255), "green" => (70, 255, 170), "cool" => (225, 238, 255), "red" => (255, 40, 30), _ => (255, 205, 145) }; M.Lights.Add(new Light { X = x, Y = y, Z = z, R = r, G = g, B = b, Falloff = fall, Intensity = inten, Exp = 4, Point = !spot, DX = dx, DY = dy, DZ = dz, Inner = outer * .4, Outer = outer, Hours = NIGHT_HOURS }); }
        // night-only faces, moved into the area's night model
        public void NightPic(string mat, double ax, double ay, double az, double ux, double uy, double uz, double vx, double vy, double vz, double u0, double v0, double u1, double v1)
        { var w = W(ax, ay); var n = NightAt(X, Y); var m = Mt(mat); var p = n.Get(m.Tpl, m.Tex); Rect(p, w.x - n.OX, w.y - n.OY, Z + az, ux * C - uy * S, ux * S + uy * C, uz, vx * C - vy * S, vx * S + vy * C, vz, 1, 1, 0, 0, 1, 1, CLit); FixUv(p, u0, u1, v0, v1); }

        // evenly spaced windows for a wall of length L: bays of about `bay` metres on floors zs
        public static List<Win> Bays(double L, double bay, IEnumerable<double> floors, double ww, double sill, double wh, string kind = "home", int nx = 2, int ny = 1, string frame = "metald", string trim = null, string sillM = null, double deep = .22, double margin = .8, Func<int, int, bool> skip = null)
        {
            var o = new List<Win>(); int n = Math.Max(1, (int)Math.Floor((L - 2 * margin + (bay - ww)) / bay)); double b = (L - 2 * margin) / n; int fl = 0; foreach (double z in floors) { for (int i = 0; i < n; i++) if (skip == null || !skip(i, fl)) { double c = margin + b * (i + .5); o.Add(new Win { U0 = c - ww / 2, U1 = c + ww / 2, Z0 = z + sill, Z1 = z + sill + wh, Kind = kind, NX = nx, NY = ny, Frame = frame, Trim = trim, Sill = sillM, Deep = deep }); } fl++; } return o;
        }
        // ---------------------------------------------------------------- balconies, railings, awnings, roofs
        // railing along a path: "glass" panels with a steel cap, "bars", "cable", "solid"
        public void Rail(IList<(double x, double y)> p, double z, double h = 1.05, string style = "glass", string mat = "steel", Model md = null, bool coll = true)
        {
            var hd = md ?? D; double s = 0; for (int i = 1; i < p.Count; i++)
            {
                var a = p[i - 1]; var b = p[i]; double L = Hyp(b.x - a.x, b.y - a.y); if (L < .02) continue; double tx = (b.x - a.x) / L, ty = (b.y - a.y) / L, nx = ty, ny = -tx;
                void Slab(string m, double u0, double u1, double z0, double z1, double t)
                {   // a closed bar: one-sided ones showed the sky through them
                    double x = a.x + tx * u0, y = a.y + ty * u0, w = u1 - u0;
                    Face(hd, m, x + nx * t, y + ny * t, z0, tx * w, ty * w, 0, 0, 0, z1 - z0); Face(hd, m, x + tx * w - nx * t, y + ty * w - ny * t, z0, -tx * w, -ty * w, 0, 0, 0, z1 - z0);
                    Face(hd, m, x + nx * t, y + ny * t, z1, tx * w, ty * w, 0, -nx * 2 * t, -ny * 2 * t, 0); if (z0 > z + .02) Face(hd, m, x - nx * t, y - ny * t, z0, tx * w, ty * w, 0, nx * 2 * t, ny * 2 * t, 0);
                    Face(hd, m, x - nx * t, y - ny * t, z0, nx * 2 * t, ny * 2 * t, 0, 0, 0, z1 - z0); Face(hd, m, x + tx * w + nx * t, y + ty * w + ny * t, z0, -nx * 2 * t, -ny * 2 * t, 0, 0, 0, z1 - z0);
                }
                void Rod(double u, double z0, double z1, double r)
                {   // a three-sided bar, closed all round
                    (double x, double y) C(int k) { double g = (k * 120 + 90) * Math.PI / 180, cu = r * Math.Cos(g), co = r * Math.Sin(g); return (a.x + tx * (u + cu) - nx * co, a.y + ty * (u + cu) - ny * co); }
                    for (int k = 0; k < 3; k++) { var p0 = C(k); var p1 = C(k + 1); Face(hd, mat, p0.x, p0.y, z0, p1.x - p0.x, p1.y - p0.y, 0, 0, 0, z1 - z0); }
                }
                if (style == "glass") { int n = Math.Max(1, (int)Math.Round(L / 1.6)); for (int k = 0; k < n; k++) { double u0 = L * k / n + (L > .5 ? .03 : 0), u1 = L * (k + 1) / n - (L > .5 ? .03 : 0); foreach (int f in new[] { 1, -1 }) { double x = a.x + tx * (f > 0 ? u0 : u1) + nx * .012 * f, y = a.y + ty * (f > 0 ? u0 : u1) + ny * .012 * f; Face(hd, "clear", x, y, z + .06, tx * (u1 - u0) * f, ty * (u1 - u0) * f, 0, 0, 0, h - .1, c: new[] { 255, 0, 0, 58 }); } } Slab(mat, 0, L, z + h - .05, z + h, .028); Slab(mat, 0, L, z, z + .09, .03); }
                else if (style == "solid") Slab(mat, 0, L, z, z + h, .08);
                else { Slab(mat, 0, L, z + h - .05, z + h, .03); Slab(mat, 0, L, z + .07, z + .10, .018); if (style == "cable") for (double q = .22; q < h - .1; q += .16) Slab(mat, 0, L, z + q, z + q + .015, .008); else { int n = Math.Max(1, (int)Math.Round(L / .13)); for (int k = 0; k < n; k++) { Rod(L * (k + .5) / n, z + .1, z + h - .05, .013); } } int m = Math.Max(1, (int)Math.Round(L / 1.8)); for (int k = 0; k <= m; k++) { double u = Math.Clamp(L * k / m, .025, Math.Max(.025, L - .025)); Slab(mat, u - .025, u + .025, z, z + h - .05, .025); } }
                if (coll) CTri(new[] { (a.x, a.y, z), (b.x, b.y, z), (b.x, b.y, z + h), (a.x, a.y, z + h) }, M_CONCRETE); if (coll) CTri(new[] { (b.x, b.y, z), (a.x, a.y, z), (a.x, a.y, z + h), (b.x, b.y, z + h) }, M_CONCRETE); s += L;
            }
        }
        // a balcony on the wall y = y0 (front side -y) from x0 to x1, depth d
        public void Balcony(double x0, double x1, double y, double z, double d, string slab = "plaster_white", string rail = "glass", string rmat = "steel", double r = 0)
        { var p = r > 0 ? RRec(x0, y - d, x1, y, r, r, 0, 0, 6) : Rec(x0, y - d, x1, y); Prism(slab, p, z - .22, z, true, true, true, M, "pavel"); var q = Offset(p, -.05); var path = r > 0 ? q.Take(q.Count - 2).Prepend((x0 + .05, y)).Append((x1 - .05, y)).ToList() : new List<(double x, double y)> { (x0 + .05, y), q[0], q[1], (x1 - .05, y) }; Rail(path, z, 1.05, rail, rmat); }
        // a wall with two finished faces: outside to the right of A->B, `t` thick; windows see through, "hole"s are open
        public void Thick(string mo, string mi, double ax, double ay, double bx, double by, double z0, double z1, List<Win> wins = null, double t = .3, Kit inside = null, bool cut = false)
        {
            wins ??= new(); double L = Hyp(bx - ax, by - ay), tx = (bx - ax) / L, ty = (by - ay) / L, nx = ty, ny = -tx; foreach (var w in wins) if (w.Kind != "hole" && w.Kind != "door") { w.Kind = "clear"; w.Deep = Math.Min(w.Deep, t * .6); } if (mo != null) Wall(mo, ax, ay, bx, by, z0, z1, wins);
            var hs = wins.Where(w => w.Kind != "door").Select(w => new Win { U0 = L - w.U1, U1 = L - w.U0, Z0 = w.Z0, Z1 = w.Z1, Kind = "hole", Deep = t - (w.Kind == "hole" ? 0 : w.Deep) }).ToList(); if (mi != null) (inside ?? this).Wall(mi, bx - nx * t, by - ny * t, ax - nx * t, ay - ny * t, z0, z1, hs);
            var op = wins.Where(w => w.Kind == "hole").OrderBy(w => w.U0).ToList(); double u = 0; void C(double a, double b, double c0, double c1) { if (b - a > .02 && c1 - c0 > .02) CPrism(new() { (ax + tx * a, ay + ty * a), (ax + tx * b, ay + ty * b), (ax + tx * b - nx * t, ay + ty * b - ny * t), (ax + tx * a - nx * t, ay + ty * a - ny * t) }, c0, c1, M_PLASTER); } foreach (var o in op) { C(u, o.U0, z0, z1); C(o.U0, o.U1, o.Z1, z1); C(o.U0, o.U1, z0, o.Z0); u = o.U1; } C(u, L, z0, z1);
        }
        public static Win Hole(double u0, double u1, double z0, double z1) => new() { U0 = u0, U1 = u1, Z0 = z0, Z1 = z1, Kind = "hole" };
        public static Win Pane(double u0, double u1, double z0, double z1, int nx = 1, int ny = 1, string frame = "black") => new() { U0 = u0, U1 = u1, Z0 = z0, Z1 = z1, Kind = "clear", NX = nx, NY = ny, Frame = frame, Deep = .12 };
        // recessed ceiling lights and glowing coves
        public void Down(double x, double y, double z, double fall = 6, double inten = 5, string col = "warm") { Cyl("black", x, y, z - .015, z, .075, .075, 12, false, false, D); Cap(D, "lit_warm", Circ(x, y, .06, 12), z - .016, false); InLamp(x, y, z - .08, fall, inten, col, true); }
        public void InLamp(double x, double y, double z, double fall, double inten, string col = "warm", bool spot = false) { Lamp(x, y, z, fall, inten, col, spot, 0, 0, -1, 65); M.Lights[^1].Hours = 0xFFFFFF; }
        public void Glow(string col, IList<(double x, double y, double z)> p, double r = .02) => Tube("lit_" + col, p, r, 5, M);
        public void Awning(double x0, double x1, double y, double z, double d = 1.5, double drop = .55, string mat = "awnr")
        { Quad4(mat, (x0, y - d, z - drop), (x1, y - d, z - drop), (x1, y, z), (x0, y, z), false, D, true); Quad4(mat, (x0, y - d, z - drop - .28), (x1, y - d, z - drop - .28), (x1, y - d, z - drop), (x0, y - d, z - drop), false, D, true); foreach (double x in new[] { x0 + .05, x1 - .05 }) Tube("black", new[] { (x, y - d + .03, z - drop - .02), (x, y, z - drop - .1) }, .015, 5); }
        // gabled roof along x over a rectangle, with overhang, fascia, soffit and ridge
        public void Gable(string mat, double x0, double y0, double x1, double y1, double z, double rise, double ov = .6, string wall = null, string trim = "plaster_white")
        {
            double ym = (y0 + y1) / 2, hd = (y1 - y0) / 2, s = rise / hd, X0 = x0 - ov, X1 = x1 + ov, Y0 = y0 - ov, Y1 = y1 + ov, ze = z - ov * s, t = .16;
            Quad4(mat, (X0, Y0, ze + t), (X1, Y0, ze + t), (X1, ym, z + rise + t), (X0, ym, z + rise + t), true); Quad4(mat, (X1, Y1, ze + t), (X0, Y1, ze + t), (X0, ym, z + rise + t), (X1, ym, z + rise + t), true);
            Quad4(trim, (X0, ym, z + rise), (X1, ym, z + rise), (X1, Y0, ze), (X0, Y0, ze)); Quad4(trim, (X1, ym, z + rise), (X0, ym, z + rise), (X0, Y1, ze), (X1, Y1, ze));
            Quad4(trim, (X0, Y0, ze), (X1, Y0, ze), (X1, Y0, ze + t), (X0, Y0, ze + t)); Quad4(trim, (X1, Y1, ze), (X0, Y1, ze), (X0, Y1, ze + t), (X1, Y1, ze + t));
            foreach (double x in new[] { X0, X1 }) { bool w = x == X0; void E(double ya, double za, double yb, double zb) { if (w) Quad4(trim, (x, yb, zb), (x, ya, za), (x, ya, za + t), (x, yb, zb + t)); else Quad4(trim, (x, ya, za), (x, yb, zb), (x, yb, zb + t), (x, ya, za + t)); } E(Y0, ze, ym, z + rise); E(ym, z + rise, Y1, ze); }
            if (wall != null) { Quad4(wall, (x0, y1, z), (x0, y0, z), (x0, ym, z + rise), (x0, ym, z + rise), true); Quad4(wall, (x1, y0, z), (x1, y1, z), (x1, ym, z + rise), (x1, ym, z + rise), true); }
            Tube(mat, new[] { (X0, ym, z + rise + t), (X1, ym, z + rise + t) }, .13, 8, M);
        }
        public void Hip(string mat, double x0, double y0, double x1, double y1, double z, double rise, double ov = .6, string trim = "plaster_white")
        {
            double w = x1 - x0, d = y1 - y0, X0 = x0 - ov, X1 = x1 + ov, Y0 = y0 - ov, Y1 = y1 + ov, hd = Math.Min(w, d) / 2 + ov, zt = z + rise, t = .16; bool lx = w >= d; (double x, double y, double z) a = lx ? (X0 + hd, (y0 + y1) / 2, zt) : ((x0 + x1) / 2, Y0 + hd, zt), b = lx ? (X1 - hd, (y0 + y1) / 2, zt) : ((x0 + x1) / 2, Y1 - hd, zt);
            var A = (X0, Y0, z + t); var B = (X1, Y0, z + t); var C_ = (X1, Y1, z + t); var E = (X0, Y1, z + t); a.z += t; b.z += t;
            if (lx) { Quad4(mat, A, B, b, a, true); Quad4(mat, C_, E, a, b, true); Quad4(mat, B, C_, b, b, true); Quad4(mat, E, A, a, a, true); } else { Quad4(mat, B, C_, b, a, true); Quad4(mat, E, A, a, b, true); Quad4(mat, A, B, a, a, true); Quad4(mat, C_, E, b, b, true); }
            Box(trim, X0, Y0, z, X1, Y1, z + t, "SNEWB"); var tr = Mt(mat).Tex["DiffuseSampler"].StartsWith("kit_tile") ? mat : mat; foreach (var (p, q) in new[] { (A, a), (B, lx ? b : a), (C_, b), (E, lx ? a : b), (a, b) }) Tube(tr, new[] { p, q }, .11, 6, M);
        }
        // flat roof: parapet with coping, membrane, plant
        public void FlatRoof(List<(double x, double y)> p, double z, double par = .9, string wall = "plaster_white", string cope = "metalg", string floor = "roofg", int gear = 3, bool coll = true)
        {
            Ring(wall, p, .25, z, z + par, false); Ring(cope, Offset(p, .05), .35, z + par, z + par + .08, false); Under(cope, p, .05, z + par); Cap(M, floor, Offset(p, -.2), z + .02, true); if (coll) { for (int i = 0; i < p.Count; i++) { var a = p[i]; var b = p[(i + 1) % p.Count]; CTri(new[] { (b.x, b.y, z), (a.x, a.y, z), (a.x, a.y, z + par), (b.x, b.y, z + par) }, M_CONCRETE); } }
            double x0 = p.Min(q => q.x) + 2, x1 = p.Max(q => q.x) - 2, y0 = p.Min(q => q.y) + 2, y1 = p.Max(q => q.y) - 2; if (x1 - x0 < 2 || y1 - y0 < 2) return;
            for (int k = 0; k < gear; k++) { double x = Lerp(x0, x1, (k + .5) / gear) + Rnd.NextDouble() - .5, y = Lerp(y0, y1, .25 + .5 * Rnd.NextDouble()); if (k % 3 == 0) AC(x, y, z + .02); else if (k % 3 == 1) Vent(x, y, z + .02); else Duct(x, y, z + .02, Math.Min(4, x1 - x)); }
        }
        public void AC(double x, double y, double z, double w = 2.2, double d = 1.4, double h = 1.5) { Box("concraw", x - w / 2 - .1, y - d / 2 - .1, z, x + w / 2 + .1, y + d / 2 + .1, z + .15); Box("metalg", x - w / 2, y - d / 2, z + .15, x + w / 2, y + d / 2, z + h, "SNEWT", true); for (double q = .35; q < h - .2; q += .16) { Box("metald", x - w / 2 + .1, y - d / 2 - .03, z + q, x + w / 2 - .1, y - d / 2, z + q + .06, "SBT", false, D); } foreach (double c in new[] { -.25, .25 }) { Cyl("metald", x + w * c, y, z + h, z + h + .12, .45, .45, 14, false, false, D); Cap(D, "black", Circ(x + w * c, y, .42, 14), z + h + .06, true); } }
        public void Vent(double x, double y, double z) { Cyl("metalg", x, y, z, z + .9, .18, .18, 10, false, false, D); Cyl("metalg", x, y, z + .9, z + 1.15, .34, .05, 10, true, false, D); Cyl("metalg", x + .9, y + .5, z, z + .6, .12, .12, 8, true, false, D); }
        public void Duct(double x, double y, double z, double l) { Box("metalg", x, y, z + .35, x + l, y + .6, z + .95, "SNEWTB", false, D); for (double q = .4; q < l; q += 1.3) Box("steel", x + q, y - .02, z, x + q + .06, y + .62, z + .97, "SNEWT", false, D); }
        public void Mast(double x, double y, double z, double h) { Tube("metalg", new[] { (x, y, z), (x, y, z + h) }, .06, 6, M); for (int k = 1; k < 4; k++) Tube("metalg", new[] { (x - .8 + k * .15, y, z + h * (.4 + k * .15)), (x + .8 - k * .15, y, z + h * (.4 + k * .15)) }, .025); Box("neon_red", x - .09, y - .09, z + h, x + .09, y + .09, z + h + .22, "SNEWT", false, M); }
        // a sign from the atlas: on a dark board standing out from the wall (front -y), or both sides of a blade
        public void Sign(int i, double cx, double y, double z, double w, bool board = true)
        { double h = w / 4, u0 = i % 4 / 4.0, v0 = i / 4 / 8.0; if (board) Box("black", cx - w / 2 - .12, y - .1, z - .08, cx + w / 2 + .12, y, z + h + .08, "SNEWTB"); Pic(M, "signs", cx - w / 2, y - .13, z, w, 0, 0, 0, 0, h, u0, v0, u0 + .25, v0 + .125, CLit); Lamp(cx, y - 1.2, z + h * .4, 7, 3.5, new[] { "pink", "cyan", "amber", "violet", "red", "green", "pink", "cyan" }[i % 8]); }
        public void Blade(int i, double x, double y0, double z0, double h, double d)
        {   // vertical blade sign: the word runs up it, on both faces
            double u0 = i % 4 / 4.0, v0 = i / 4 / 8.0; Box("black", x - .14, y0 - d, z0, x + .14, y0, z0 + h, "SNEWTB"); var m = Mt("signs"); var p = M.Get(m.Tpl, m.Tex); foreach (int s in new[] { 1, -1 }) { Rect(p, x + s * .16, s > 0 ? y0 - d + .1 : y0 - .1, z0 + .1, 0, s * (d - .2), 0, 0, 0, h - .2, 1, 1, 0, 0, 1, 1, CLit); int n = p.Verts.Count - 4; double u1 = u0 + .25, v1 = v0 + .125; (double, double)[] uv = { (u0, v0), (u0, v1), (u1, v1), (u1, v0) }; if (s < 0) uv = new[] { (u0, v0), (u0, v1), (u1, v1), (u1, v0) }; for (int k = 0; k < 4; k++) { p.Verts[n + k].U0 = uv[k].Item1; p.Verts[n + k].V0 = uv[k].Item2; } } Strip("neon_" + new[] { "pink", "cyan", "amber" }[i % 3], new[] { (x, y0 - d - .02, z0), (x, y0 - d - .02, z0 + h) }, .05);
        }
        public void Strip(string mat, IList<(double x, double y, double z)> p, double r = .05) => Tube(mat, p, r, 6, M);
        public void NeonLoop(string mat, List<(double x, double y)> p, double z, double r = .05, double off = .08) { var q = Offset(p, off); q.Add(q[0]); Strip(mat, q.Select(a => (a.x, a.y, z)).ToList(), r); }
        public void Steps(string mat, double x0, double x1, double yTop, double zTop, double zBot, double run = .32, double rise = .16, bool toFront = true) { int n = Math.Max(1, (int)Math.Round((zTop - zBot) / rise)); double r = (zTop - zBot) / n; for (int k = 0; k < n; k++) { double z = zTop - k * r, a = yTop - (k + 1) * run, b = yTop - k * run; if (toFront) Box(mat, x0, a, zBot - .3, x1, b, z - r, k == n - 1 ? "SEW" : "SEWT"); } CTri(new[] { (x0, yTop - n * run, zBot), (x1, yTop - n * run, zBot), (x1, yTop, zTop), (x0, yTop, zTop) }, Mt(mat).Coll); }

        // ---------------------------------------------------------------- finishing: occlusion, entities
        public Kit Done(bool bake = true)
        {
            if (bake) Bake(new[] { M, D }, GroundAt);
            foreach (var (m, lod) in all) if (m.Parts.Any(p => p.Idx.Count > 0)) { foreach (var p in m.Parts) foreach (var v in p.Verts) { } Models.Add(m); Ents.Add((m.Name, WX + X, WY + Y, Z, Yaw, lod)); }
            var w = W(0, 0); return this;
        }
    }

    // ---------------------------------------------------------------- ambient occlusion: cosine-weighted rays from every vertex against the model itself
    static bool NoBake = Environment.GetEnvironmentVariable("ISLA_NOAO") == "1";
    static void Bake(IEnumerable<Model> models, double ground = double.NaN, int rays = 26, double far = 9, double floor = 0.30)
    {
        if (NoBake) return; var tri = new List<float[]>(); var parts = models.SelectMany(m => m.Parts).Where(p => p.Idx.Count > 0).ToList(); bool Glow(Part p) => p.Tpl is "fhled" or "fhnight" or "knight" or "knight2" or "kem" or "fhlight" or "fhclear" or "poolwater";
        foreach (var p in parts) { if (Glow(p)) continue; for (int i = 0; i < p.Idx.Count; i += 3) { var a = p.Verts[p.Idx[i]]; var b = p.Verts[p.Idx[i + 1]]; var c = p.Verts[p.Idx[i + 2]]; tri.Add(new[] { (float)a.X, (float)a.Y, (float)a.Z, (float)(b.X - a.X), (float)(b.Y - a.Y), (float)(b.Z - a.Z), (float)(c.X - a.X), (float)(c.Y - a.Y), (float)(c.Z - a.Z) }); } }
        if (tri.Count == 0) return; var bvh = new Bvh(tri); var dirs = new (double x, double y, double z)[rays]; for (int k = 0; k < rays; k++) { double r = Math.Sqrt((k + .5) / rays), a = k * 2.399963; dirs[k] = (r * Math.Cos(a), r * Math.Sin(a), Math.Sqrt(1 - r * r)); }
        foreach (var p in parts)
        {
            if (Glow(p)) continue; var cache = new System.Collections.Concurrent.ConcurrentDictionary<(int, int, int, int), int>();
            Parallel.For(0, p.Verts.Count, i =>
            {
                var v = p.Verts[i]; var key = ((int)Math.Round(v.X * 50), (int)Math.Round(v.Y * 50), (int)Math.Round(v.Z * 50), (int)Math.Round(v.NX * 4) * 100 + (int)Math.Round(v.NY * 4) * 10 + (int)Math.Round(v.NZ * 4));
                if (!cache.TryGetValue(key, out int q))
                {
                    double nx = v.NX, ny = v.NY, nz = v.NZ, tx = Math.Abs(nz) < .9 ? -ny : 1, ty = Math.Abs(nz) < .9 ? nx : 0, tz = 0; if (Math.Abs(nz) >= .9) { double dt = tx * nx; tx -= dt * nx; ty = -dt * ny; tz = -dt * nz; } double tl = Math.Sqrt(tx * tx + ty * ty + tz * tz); tx /= tl; ty /= tl; tz /= tl; double bx = ny * tz - nz * ty, by = nz * tx - nx * tz, bz = nx * ty - ny * tx, s = 0;
                    double ox = v.X + nx * .03, oy = v.Y + ny * .03, oz = v.Z + nz * .03; foreach (var d in dirs) { double dx = tx * d.x + bx * d.y + nx * d.z, dy = ty * d.x + by * d.y + ny * d.z, dz = tz * d.x + bz * d.y + nz * d.z; double t = bvh.Hit(ox, oy, oz, dx, dy, dz, far); if (!double.IsNaN(ground) && dz < -1e-3) { double g = (ground - oz) / dz; if (g > 0 && g < t) t = Math.Min(far, g + far * .35); } s += Math.Min(1, t / far); }
                    q = (int)Math.Clamp(255 * (floor + (1 - floor) * Math.Pow(s / dirs.Length, .8)), 0, 255); cache[key] = q;
                }
                v.C0 = new[] { q, v.C0[1], v.C0[2], v.C0[3] };
            });
        }
    }
    class Bvh
    {
        readonly float[][] T; readonly List<(float x0, float y0, float z0, float x1, float y1, float z1, int a, int b)> N = new(); readonly int[] I;
        public Bvh(List<float[]> t) { T = t.ToArray(); I = Enumerable.Range(0, T.Length).ToArray(); Mk(0, T.Length); }
        int Mk(int s, int e)
        {
            float x0 = 1e9f, y0 = 1e9f, z0 = 1e9f, x1 = -1e9f, y1 = -1e9f, z1 = -1e9f; for (int i = s; i < e; i++) { var t = T[I[i]]; foreach (int k in new[] { 0, 3, 6 }) { float x = k == 0 ? t[0] : t[0] + t[k], y = k == 0 ? t[1] : t[1] + t[k + 1], z = k == 0 ? t[2] : t[2] + t[k + 2]; x0 = Math.Min(x0, x); y0 = Math.Min(y0, y); z0 = Math.Min(z0, z); x1 = Math.Max(x1, x); y1 = Math.Max(y1, y); z1 = Math.Max(z1, z); } }
            int me = N.Count; N.Add((x0 - .001f, y0 - .001f, z0 - .001f, x1 + .001f, y1 + .001f, z1 + .001f, s, e)); if (e - s <= 6) return me; int ax = x1 - x0 > y1 - y0 ? (x1 - x0 > z1 - z0 ? 0 : 2) : (y1 - y0 > z1 - z0 ? 1 : 2);
            Array.Sort(I, s, e - s, Comparer<int>.Create((a, b) => (T[a][ax] + (T[a][ax + 3] + T[a][ax + 6]) / 3).CompareTo(T[b][ax] + (T[b][ax + 3] + T[b][ax + 6]) / 3))); int m = (s + e) / 2, l = Mk(s, m), r = Mk(m, e); var n = N[me]; N[me] = (n.x0, n.y0, n.z0, n.x1, n.y1, n.z1, -l - 1, r); return me;
        }
        public double Hit(double ox, double oy, double oz, double dx, double dy, double dz, double max)
        {
            Span<int> st = stackalloc int[64]; int sp = 0; st[sp++] = 0; double best = max, ix = 1 / (Math.Abs(dx) < 1e-9 ? 1e-9 : dx), iy = 1 / (Math.Abs(dy) < 1e-9 ? 1e-9 : dy), iz = 1 / (Math.Abs(dz) < 1e-9 ? 1e-9 : dz);
            while (sp > 0)
            {
                var n = N[st[--sp]]; double a = (n.x0 - ox) * ix, b = (n.x1 - ox) * ix, lo = Math.Min(a, b), hi = Math.Max(a, b); a = (n.y0 - oy) * iy; b = (n.y1 - oy) * iy; lo = Math.Max(lo, Math.Min(a, b)); hi = Math.Min(hi, Math.Max(a, b)); a = (n.z0 - oz) * iz; b = (n.z1 - oz) * iz; lo = Math.Max(lo, Math.Min(a, b)); hi = Math.Min(hi, Math.Max(a, b)); if (hi < Math.Max(lo, 0) || lo > best) continue;
                if (n.a < 0) { st[sp++] = -n.a - 1; st[sp++] = n.b; continue; }
                for (int i = n.a; i < n.b; i++) { var t = T[I[i]]; double px = dy * t[8] - dz * t[7], py = dz * t[6] - dx * t[8], pz = dx * t[7] - dy * t[6], det = t[3] * px + t[4] * py + t[5] * pz; if (Math.Abs(det) < 1e-10) continue; double id = 1 / det, sx = ox - t[0], sy = oy - t[1], sz = oz - t[2], u = (sx * px + sy * py + sz * pz) * id; if (u < 0 || u > 1) continue; double qx = sy * t[5] - sz * t[4], qy = sz * t[3] - sx * t[5], qz = sx * t[4] - sy * t[3], v = (dx * qx + dy * qy + dz * qz) * id; if (v < 0 || u + v > 1) continue; double h = (t[6] * qx + t[7] * qy + t[8] * qz) * id; if (h > 1e-4 && h < best) best = h; }
            }
            return best;
        }
    }
}
