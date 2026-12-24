// Windows (2026-12-24, third edition): openings with real depth. From the street inwards every one has its reveal, a sill that stands out, an
// outer frame, sashes set back inside it (casement, double-hung or sliding), the pane with a room on it, and at night the same room lit.
//
// Depths, from the pane (0) towards the street. Two faces never come closer than 9 mm, or they flicker from afar (check: `zfight`):
//   0  day pane     .040  night pane     .055-.080  sashes     .100  outer frame and mullions
// The rooms come from tools_gen_rooms.py: 8 x 4 cells of 2.4 m (home) or 3 m (office), or 4 x 4 shops of 6 x 3 m.
static partial class Build
{
    // how many cells every room of the atlas takes, row by row (the same table as GROUPS in tools_gen_rooms.py)
    static readonly Dictionary<string, int[][]> RoomGroups = new()
    {
        ["home"] = new[] { new[] { 2, 2, 4 }, new[] { 4, 1, 1, 2 }, new[] { 2, 4, 2 }, new[] { 1, 3, 1, 3 } },
        ["office"] = new[] { new[] { 4, 4 }, new[] { 2, 6 }, new[] { 3, 2, 3 }, new[] { 8 } },
    };
    const int SHOP_BAR = 2, SHOP_DECO = 3, SHOP_CAFE = 7, SHOP_GALLERY = 14;

    partial class Kit
    {
        // One opening in a wall. Kind: home, office, shop, glass_<name>, clear, door, hole. Cell: which shop is behind it; P0..P1: which part of
        // that shop's picture (0..1), so a shop window and the door next to it show the same room.
        public class Win
        {
            public double U0, U1, Z0, Z1; public string Kind = "home", Frame = "metald", Sill = null, Trim, Style;
            public int NX = 2, NY = 1, Cell = -1; public double Deep = 0.22, P0 = double.NaN, P1 = double.NaN; public bool Arch;
        }
        const double NIGHT = .040, SASH = .065, FRAME = .100;
        public string Style;            // casement, sash or slide; null = the building draws its own
        public double Extras = 1;       // how many air conditioners and vents hang on the walls (0 = none: hotels, the villa)
        Random wr; Random Wr => wr ??= new Random(Joaat(Name + "_windows"));
        string BuildingStyle => Style ??= new[] { "casement", "sash", "slide", "casement" }[Wr.Next(4)];

        // a wall's own frame: u along it, o out towards the street
        readonly record struct Plane(double X, double Y, double TX, double TY)
        { public (double x, double y) At(double u, double o) => (X + TX * u + TY * o, Y + TY * u - TX * o); }

        void On(Model md, string mat, Plane p, double u, double o, double z, double du, double dO, double dz, double eu, double eo, double ez)
        {
            var (x, y) = p.At(u, o);
            Face(md, mat, x, y, z, p.TX * du + p.TY * dO, p.TY * du - p.TX * dO, dz, p.TX * eu + p.TY * eo, p.TY * eu - p.TX * eo, ez);
        }
        // a box on a wall; faces: Front, Left, Right, Top, Bottom, K = back
        void Block(Model md, string mat, Plane p, double u0, double u1, double o0, double o1, double z0, double z1, string faces = "FLRTB")
        {
            double w = u1 - u0, d = o1 - o0, h = z1 - z0; if (w < 1e-3 || h < 1e-3) return;
            if (faces.Contains('F')) On(md, mat, p, u0, o1, z0, w, 0, 0, 0, 0, h);
            if (faces.Contains('K')) On(md, mat, p, u1, o0, z0, -w, 0, 0, 0, 0, h);
            if (d < 1e-3) return;
            if (faces.Contains('L')) On(md, mat, p, u0, o0, z0, 0, d, 0, 0, 0, h);
            if (faces.Contains('R')) On(md, mat, p, u1, o1, z0, 0, -d, 0, 0, 0, h);
            if (faces.Contains('T')) On(md, mat, p, u0, o1, z1, w, 0, 0, 0, -d, 0);
            if (faces.Contains('B')) On(md, mat, p, u0, o0, z0, w, 0, 0, 0, d, 0);
        }
        // four bars round a light, `w` wide: the faces that look at the street in `front`, the thin ones in the detail model
        void Surround(Model front, string mat, Plane p, double u0, double u1, double z0, double z1, double w, double o0, double o1, bool back)
        {
            string k = back ? "K" : "";
            void Bar(double a, double b, double c, double e, string cheeks) { Block(front, mat, p, a, b, o0, o1, c, e, "F" + k); Block(D, mat, p, a, b, o0, o1, c, e, cheeks); }
            Bar(u0, u0 + w, z0, z1, "R"); Bar(u1 - w, u1, z0, z1, "L"); Bar(u0 + w, u1 - w, z1 - w, z1, "B"); Bar(u0 + w, u1 - w, z0, z0 + w, "T");
        }

        // a wall with real openings: outside face, reveals, sills, frames and the glass with a room behind it
        public void Wall(string mat, double ax, double ay, double bx, double by, double z0, double z1, IEnumerable<Win> wins = null, double uOff = 0, Model md = null)
        {
            md ??= M; double L = Hyp(bx - ax, by - ay), tx = (bx - ax) / L, ty = (by - ay) / L; var p = new Plane(ax, ay, tx, ty);
            var w = (wins ?? Array.Empty<Win>()).Where(q => q.U1 > q.U0 + .05 && q.U0 >= -1e-6 && q.U1 <= L + 1e-6 && q.Z1 <= z1 + 1e-6 && q.Z0 >= z0 - 1e-6).ToList();
            foreach (var q in w) if (q.Kind is "door" or "shop" && q.Z0 - z0 < .06) q.Z0 = z0 + .06;   // a real threshold, clear of the paving
            var us = new SortedSet<double>(w.SelectMany(q => new[] { R4(q.U0), R4(q.U1) })) { 0, R4(L) }; var U = us.ToList();
            var zs = new SortedSet<double>(w.SelectMany(q => new[] { R4(q.Z0), R4(q.Z1) })) { R4(z0), R4(z1) }; var V_ = zs.ToList();
            for (int j = 1; j < V_.Count; j++)
            {
                double run = -1, zm = (V_[j] + V_[j - 1]) / 2;
                void Flush(double to)
                {   // one strip of wall, cut into pieces of at most 4.5 m so that the occlusion per vertex has something to hold on to
                    if (run >= 0 && to - run > 1e-4)
                        for (double s = run; s < to - 1e-4;) { double e = to - s > 4.5 ? s + (to - s) / Math.Ceiling((to - s) / 3.5) : to; Face(md, mat, ax + tx * s, ay + ty * s, V_[j - 1], tx * (e - s), ty * (e - s), 0, 0, 0, V_[j] - V_[j - 1], uOff + s); s = e; }
                    run = -1;
                }
                for (int i = 1; i < U.Count; i++)
                {
                    double um = (U[i] + U[i - 1]) / 2; bool hole = w.Any(q => um > q.U0 && um < q.U1 && zm > q.Z0 && zm < q.Z1);
                    if (hole) Flush(U[i - 1]); else if (run < 0) run = U[i - 1];
                    if (i == U.Count - 1) Flush(U[i]);
                }
            }
            foreach (var q in w)
            {
                Window(q, mat, p, md, z0);
                double next = w.Where(a => a.U0 > q.U0 + .01 && a.Z1 > q.Z0 && a.Z0 < q.Z1).Select(a => a.U0).DefaultIfEmpty(L - .15).Min();
                if (q.Kind == "home" && q.Z0 - z0 > .3) Services(q, p, next - q.U1);
            }
        }
        static double R4(double v) => Math.Round(v, 4);

        void Window(Win q, string mat, Plane p, Model md, double floor)
        {
            bool room = q.Kind is "home" or "office" or "shop", clear = q.Kind == "clear"; if (room) q.Deep = Math.Max(q.Deep, .16);
            double w = q.U1 - q.U0, h = q.Z1 - q.Z0, d = q.Deep, f = Math.Min(.07, w * .08), up = q.Z0 - floor; bool raised = up > .3; string rv = q.Trim ?? mat;
            // the reveal: left, right, head, sill
            On(md, rv, p, q.U0, 0, q.Z0, 0, -d, 0, 0, 0, h); On(md, rv, p, q.U1, -d, q.Z0, 0, d, 0, 0, 0, h); On(md, rv, p, q.U0, -d, q.Z1, w, 0, 0, 0, d, 0);
            string sill = q.Sill ?? (raised && q.Kind is "home" or "office" && raised ? q.Trim ?? "concrete" : null);
            On(md, sill ?? rv, p, q.U0, 0, q.Z0, w, 0, 0, 0, -d, 0);
            if (q.Kind == "hole") return;
            if (q.Trim != null)
            {   // an architrave: two jambs and a head that oversails them
                const double b = .14; Block(D, q.Trim, p, q.U0 - b, q.U0, 0, .05, q.Z0 - (sill == null ? .07 : 0), q.Z1); Block(D, q.Trim, p, q.U1, q.U1 + b, 0, .05, q.Z0 - (sill == null ? .07 : 0), q.Z1);
                Block(D, q.Trim, p, q.U0 - b - .04, q.U1 + b + .04, 0, .08, q.Z1, q.Z1 + b);
            }
            else if (mat.StartsWith("brick") && raised) Block(D, "limestone", p, q.U0 - .14, q.U1 + .14, 0, .03, q.Z1, q.Z1 + .2);
            if (sill != null) Block(D, sill, p, q.U0 - (q.Trim == null ? .07 : .18), q.U1 + (q.Trim == null ? .07 : .18), 0, .09, q.Z0 - .08, q.Z0);

            double fo = -d + Math.Min(FRAME, Math.Max(.03, d - .02)), back = clear ? -d - .03 : -d;
            if (q.Kind == "door")
            {
                Block(md, q.Frame == "metald" ? "panel" : q.Frame, p, q.U0, q.U1, -d, -d, q.Z0, q.Z1, "F"); Surround(md, q.Frame, p, q.U0, q.U1, q.Z0 - f - .1, q.Z1, f, -d, fo, false);
                var (hx, hy) = p.At(q.U1 - .22, -d + .07); Tube("brass", new[] { (hx, hy, q.Z0 + .8), (hx, hy, q.Z0 + 1.35) }, .018);
                Block(D, "metalg", p, q.U0 + f, q.U1 - f, -d, -d + .015, q.Z0 + .01, q.Z0 + .25, "FT"); return;      // kick plate
            }
            // outer frame, mullions and transoms
            Surround(md, q.Frame, p, q.U0, q.U1, q.Z0, q.Z1, f, back, fo, clear); double m = f * .4; string bk = clear ? "K" : "";
            var us = Enumerable.Range(0, q.NX + 1).Select(k => q.U0 + w * k / q.NX).ToList();
            var zs = q.NY == 2 ? new List<double> { q.Z0, q.Z1 - Math.Min(h * .28, .7), q.Z1 } : Enumerable.Range(0, q.NY + 1).Select(k => q.Z0 + h * k / q.NY).ToList();
            double Lo(List<double> s, int k) => s[k] + (k == 0 ? f : m); double Hi(List<double> s, int k) => s[k + 1] - (k == s.Count - 2 ? f : m);
            for (int k = 1; k < q.NX; k++) { Block(md, q.Frame, p, us[k] - m, us[k] + m, back, fo, q.Z0 + f, q.Z1 - f, "F" + bk); Block(D, q.Frame, p, us[k] - m, us[k] + m, back, fo, q.Z0 + f, q.Z1 - f, "LR"); }
            for (int j = 1; j < q.NY; j++) for (int k = 0; k < q.NX; k++) { Block(md, q.Frame, p, Lo(us, k), Hi(us, k), back, fo, zs[j] - m, zs[j] + m, "F" + bk); Block(D, q.Frame, p, Lo(us, k), Hi(us, k), back, fo, zs[j] - m, zs[j] + m, "TB"); }
            if (q.Kind is "home" or "office") for (int k = 0; k < q.NX; k++) for (int j = 0; j < q.NY; j++) Sash(q, p, Lo(us, k), Hi(us, k), Lo(zs, j), Hi(zs, j), k, j, up);

            if (q.Kind == "shop" && w > 1.6) { ShopBox(q, p, md); return; }
            Glass(q.Kind, p.At(q.U0, -d), p.TX, p.TY, p.TY, -p.TX, q.Z0, w, h, q.Cell, md, up, f, q.P0, q.P1);
        }
        // the moving part of one light
        void Sash(Win q, Plane p, double u0, double u1, double z0, double z1, int col, int row, double up)
        {
            double w = u1 - u0, h = z1 - z0, g = -q.Deep; if (w < .3 || h < .4) return; string st = q.Kind == "office" ? "fixed" : up < .3 && q.NX > 1 ? "slide" : q.Style ?? BuildingStyle;
            if (st == "sash" && h > .9 && row == 0)
            {   // double-hung: the lower sash slides up behind the upper one
                double zm = z0 + h * .5; Block(D, q.Frame, p, u0, u1, g, g + .08, zm - .03, zm + .03, "FTB");
                Block(D, q.Frame, p, u0, u0 + .04, g, g + SASH, z0, zm - .03, "FR"); Block(D, q.Frame, p, u1 - .04, u1, g, g + SASH, z0, zm - .03, "FL"); Block(D, q.Frame, p, u0 + .04, u1 - .04, g, g + SASH, z0, z0 + .06, "FT");
            }
            else if (st == "slide")
            {   // sliding leaves on two tracks, the front one with a pull
                bool front = col % 2 == 0; double o = g + (front ? .08 : .055); Block(D, q.Frame, p, u0, u0 + .045, g, o, z0, z1, "FR"); Block(D, q.Frame, p, u1 - .045, u1, g, o, z0, z1, "FL");
                if (front && row == 0) Block(D, "steel", p, u1 - .035, u1 - .012, o, o + .03, z0 + Math.Min(.95, h * .4), z0 + Math.Min(1.2, h * .6), "FLR");
            }
            else if (st != "fixed") Surround(D, q.Frame, p, u0, u1, z0, z1, .042, g, g + SASH, false);
        }

        // ---- panes
        // a piece of the atlas `span` cells wide: whole rooms when there is one of that size, so the curtains end where the window does
        (double u0, int row) PickRoom(string kind, double span)
        {
            var g = RoomGroups[kind]; var fit = new List<(int row, int at, int n)>();
            for (int r = 0; r < g.Length; r++) { int at = 0; foreach (int n in g[r]) { if (n >= span - .2) fit.Add((r, at, n)); at += n; } }
            if (fit.Count == 0) return (0, Wr.Next(g.Length));
            var near = fit.Where(a => a.n <= Math.Max(2, span * 2.2)).ToList(); if (near.Count > 1) fit = near;
            var (row, a0, len) = fit[Wr.Next(fit.Count)]; double slack = Math.Max(0, len - span); return (a0 + slack * new[] { 0, .5, 1 }[Wr.Next(3)], row);
        }
        // the pane: a room drawn on reflective glass, and in front of it (inside the frame, `inset`) the same room lit, on the night model.
        // `up` = height of the pane over the floor of the room
        public void Glass(string kind, (double x, double y) a, double tx, double ty, double nx, double ny, double z, double w, double h, int cell = -1, Model md = null, double up = 0, double inset = 0, double p0 = double.NaN, double p1 = double.NaN)
        {
            md ??= M; if (kind.StartsWith("glass_") || kind == "clear") { Face(md, kind, a.x, a.y, z, tx * w, ty * w, 0, 0, 0, h, c: kind == "clear" ? CGlass : new[] { 255, 0, 0, 255 }); return; }
            double u0, u1, v0, v1; string m = kind == "shop" ? "shops" : "win_" + kind;
            if (kind == "shop") (u0, v0, u1, v1) = ShopCell(cell, w, h, p0, p1);
            else
            {
                double tall = Math.Max(kind == "home" ? 2.45 : 3, up + h + .02), span = w / tall; var (c, r) = PickRoom(kind, span);
                u0 = c / 8; u1 = (c + span) / 8; v0 = (r + 1 - (up + h) / tall) / 4 + .002; v1 = (r + 1 - up / tall) / 4 - .002;
            }
            Pic(md, m, a.x, a.y, z, tx * w, ty * w, 0, 0, 0, h, u0, v0, u1, v1, new[] { 255, 0, 0, 255 });
            double i = inset > 0 ? inset - .01 : 0, du = (u1 - u0) * i / w, dv = (v1 - v0) * i / h;
            NightPic(m + "_e", a.x + tx * i + nx * NIGHT, a.y + ty * i + ny * NIGHT, z + i, tx * (w - 2 * i), ty * (w - 2 * i), 0, 0, 0, h - 2 * i, u0 + du, v0 + dv, u1 - du, v1 - dv);
        }
        (double, double, double, double) ShopCell(int cell, double w, double h, double p0, double p1)
        {
            int k = cell >= 0 ? cell : Wr.Next(16); if (double.IsNaN(p0)) { double n = Math.Min(4, w / (2 * h)); p0 = n < 1 ? (1 - n) * .3 : 0; p1 = p0 + n; }
            return ((k % 4 + p0) / 4 + .001, (k / 4 % 4) / 4.0 + .002, (k % 4 + p1) / 4 - .001, (k / 4 % 4 + 1) / 4.0 - .002);
        }
        // a shop window one can look into: clear glass, a lined box, the shop on its back wall, goods on a step
        void ShopBox(Win q, Plane p, Model md)
        {
            double g = -q.Deep, b = g - .8, w = q.U1 - q.U0, h = q.Z1 - q.Z0; int cell = q.Cell >= 0 ? q.Cell : Wr.Next(16); var (u0, v0, u1, v1) = ShopCell(cell, w, h, q.P0, q.P1);
            var a = p.At(q.U0, b); double tx = p.TX * w, ty = p.TY * w; int[] lit = { 215, 0, 70, 255 }; string side = new[] { "plaster_cream", "plaster_white", "plaster_grey" }[cell % 3], wood = new[] { "oak", "veneerd", "micro" }[cell / 4 % 3];
            Pic(md, "shopin", a.x, a.y, q.Z0, tx, ty, 0, 0, 0, h, u0, v0, u1, v1, lit);
            NightPic("shops_e", a.x + p.TY * NIGHT, a.y - p.TX * NIGHT, q.Z0, tx, ty, 0, 0, 0, h, u0, v0, u1, v1);
            On(md, side, p, q.U0, g, q.Z0, 0, b - g, 0, 0, 0, h); On(md, side, p, q.U1, b, q.Z0, 0, g - b, 0, 0, 0, h); On(md, "plaster_white", p, q.U0, b, q.Z1, w, 0, 0, 0, g - b, 0); On(md, wood, p, q.U0, g, q.Z0, w, 0, 0, 0, b - g, 0);
            var (gx, gy) = p.At(q.U0, g); Face(md, "clear", gx, gy, q.Z0, tx, ty, 0, 0, 0, h, c: CGlass);
            // a lamp rail under the ceiling (glows at night) and a few things to look at
            var r0 = p.At(q.U0 + .15, g - .3); var r1 = p.At(q.U1 - .15, g - .3); NightLine("warm", new[] { (r0.x, r0.y, q.Z1 - .1), (r1.x, r1.y, q.Z1 - .1) }, .025);
            Block(D, "black", p, q.U0 + .12, q.U1 - .12, g - .34, g - .26, q.Z1 - .07, q.Z1, "FLRB"); if (q.Z0 > 1.2) return;
            int n = Math.Clamp((int)(w / 1.1), 1, 5); for (int i = 0; i < n; i++)
            {
                double u = q.U0 + w * (i + .5) / n + (Wr.NextDouble() - .5) * .25, o = g - .42, s = .13 + Wr.NextDouble() * .06, t = .12 + Wr.NextDouble() * .3; string bx = new[] { "plaster_white", "oakd", "black", "marblew" }[Wr.Next(4)];
                Block(D, bx, p, u - s, u + s, o - s, o + s, q.Z0, q.Z0 + t); var (cx, cy) = p.At(u, o); double z = q.Z0 + t;
                switch ((cell + i) % 4)
                {
                    case 0: Cyl("brass", cx, cy, z, z + .16, .05, .09, 10, false, false, D); Cyl("brass", cx, cy, z + .16, z + .3, .09, .03, 10, true, false, D); break;
                    case 1: Block(D, new[] { "awnr", "awnb", "linend" }[Wr.Next(3)], p, u - .09, u + .09, o - .05, o + .05, z, z + .26); break;
                    case 2: Cyl("terrazzo", cx, cy, z, z + .12, .04, .08, 10, false, false, D); Cyl("terrazzo", cx, cy, z + .12, z + .22, .08, .08, 10, true, false, D); break;
                    default: Cyl("linen", cx, cy, z, z + .22, .1, .13, 10, false, false, D); Cyl("linen", cx, cy, z + .22, z + .36, .13, .04, 10, true, false, D); break;
                }
            }
        }

        // ---- what tenants and plumbers add
        static readonly string[] Smart = { "villa", "resort", "palace", "light", "terminal", "atc", "spire", "boathouse" };     // nobody hangs a machine on these
        void Services(Win q, Plane p, double gap)
        {
            if (Smart.Any(Name.StartsWith)) return; double w = q.U1 - q.U0, h = q.Z1 - q.Z0, f = Math.Min(.07, w * .08), lw = w / q.NX; double dice = Wr.NextDouble() / Math.Max(.001, Extras);
            if (dice < .09 && lw > .62 && h > 1.1)
            {   // an air conditioner in the window
                double c = q.U0 + lw * (Wr.Next(q.NX) + .5), z = q.Z0 + f; Block(D, "metalw", p, c - .29, c + .29, -q.Deep, .26, z, z + .4); Grille(p, c - .24, c + .24, .26, z + .06, z + .34);
            }
            else if (dice < .20 && gap > 1.3)
            {   // a split unit on brackets, its pipe running up to the room
                double u = q.U1 + (gap - .85) / 2, z = q.Z0 - .1; Block(D, "metalw", p, u, u + .85, .1, .42, z, z + .58, "FLRTBK"); Grille(p, u + .07, u + .57, .42, z + .06, z + .52);
                foreach (double e in new[] { .12, .68 }) Block(D, "metald", p, u + e, u + e + .05, 0, .42, z - .05, z);
                var a = p.At(u + .75, .05); Tube("metalw", new[] { (a.x, a.y, z + .3), (a.x, a.y, q.Z1 + .1) }, .025, 5);
            }
            else if (dice < .30 && gap > .8) { double u = q.U1 + .3; Block(D, "metalg", p, u, u + .32, 0, .04, q.Z1 - .22, q.Z1); Grille(p, u + .04, u + .28, .04, q.Z1 - .19, q.Z1 - .03); }
        }
        void Grille(Plane p, double u0, double u1, double o, double z0, double z1)
        {
            Block(D, "black", p, u0, u1, o, o + .01, z0, z1, "F"); int n = Math.Max(2, (int)((z1 - z0) / .085));
            for (int k = 0; k < n; k++) { double z = z0 + (z1 - z0) * (k + .5) / n; Block(D, "metalg", p, u0, u1, o, o + .03, z - .012, z + .012, "FTB"); }
        }
        // a rainwater pipe down a wall: hopper, brackets, a shoe that turns out at the foot. (nx, ny) = out of the wall
        public void Downpipe(double x, double y, double nx, double ny, double z0, double z1, string mat = "metalg")
        {
            double px = x + nx * .09, py = y + ny * .09; Tube(mat, new[] { (px, py, z1 - .3), (px, py, z0 + .25), (px + nx * .14, py + ny * .14, z0 + .1) }, .05, 6);
            var p = new Plane(x, y, -ny, nx); Block(D, mat, p, -.13, .13, 0, .2, z1 - .32, z1 - .05); for (double z = z0 + 1; z < z1 - .5; z += 2.4) Block(D, mat, p, -.08, .08, 0, .06, z, z + .05);
        }

        // a run of rooms behind glass along a path, one cell of the atlas per `pitch` metres, with a frame round every light
        public void Rooms(string kind, List<(double x, double y)> path, double z, double h, double pitch = 3, bool night = true, string frame = "metald", bool mullions = true)
        {
            bool mirror = kind.StartsWith("glass_"), shop = kind == "shop"; if (mirror) Path(M, kind, path, z, z + h);
            double cols = shop ? 4 : 8, tot = 0, s = 0; for (int i = 1; i < path.Count; i++) tot += Hyp(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
            if (shop) pitch = Math.Max(pitch, h * 1.7); int cells = Math.Max(1, (int)Math.Round(tot / pitch)); double sc = cells / tot; int r = Wr.Next(4); double u = Wr.Next((int)cols), v0 = r / 4.0 + .002, v1 = (r + 1) / 4.0 - .002; string m = shop ? "shops" : "win_" + kind;
            int bars = shop ? 4 : 2; double next = 0, step = tot / (cells * bars);        // a mullion every half room (shops: every quarter)
            for (int i = 1; i < path.Count; i++)
            {
                var a = path[i - 1]; var b = path[i]; double L = Hyp(b.x - a.x, b.y - a.y); if (L < 1e-3) continue; double tx = (b.x - a.x) / L, ty = (b.y - a.y) / L, u1 = u + L * sc; var p = new Plane(a.x, a.y, tx, ty);
                if (!mirror)
                {
                    Pic(M, m, a.x, a.y, z, b.x - a.x, b.y - a.y, 0, 0, 0, h, u / cols, v0, u1 / cols, v1, new[] { 255, 0, 0, 255 });
                    if (night) NightPic(m + "_e", a.x + ty * NIGHT, a.y - tx * NIGHT, z, b.x - a.x, b.y - a.y, 0, 0, 0, h, u / cols, v0, u1 / cols, v1);
                }
                foreach (var (z0, z1) in new[] { (z, z + .07), (z + h - .07, z + h) }) Block(D, frame, p, 0, L, 0, .08, z0, z1, "FTB"); if (h > 3.2) Block(D, frame, p, 0, L, 0, .08, z + h * .72 - .03, z + h * .72 + .03, "FTB");
                if (mullions) for (; next <= s + L + 1e-6; next += step) { double c = Math.Clamp(next - s, .03, Math.Max(.03, L - .03)); Block(D, frame, p, c - .03, c + .03, 0, .092, z + .07, z + h - .07, "FLR"); }
                u = u1; s += L;
            }
        }
    }
}
