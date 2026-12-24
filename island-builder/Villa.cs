// The mansion on the east shore and its underground garage (third edition). The house is two Kits you can walk through (no MLO): "villa" is
// the building, "villa_int" everything indoors. Frame: origin at the front door, x along the front, y from the front to the sea, z = 0 the
// ground floor, F2 the first floor. The front looks west to Mansion Drive and the back to the sea.
//
//   ground floor   y 16 (sea)   living room | hall and terrace door | kitchen and dining room
//                  y 6.5        cinema | bar | HALL (two floors high, stairs) | guest WC, pantry | gym | way to the garage
//   first floor    y 16 (sea)   master bedroom | lounge at the top of the stairs | second bedroom
//                  y 7          master bath | dressing room | (hall) | office | second bathroom
//
// Rooms are made with HouseKit: walls with doorways on their centre lines (skirtings and door frames follow by themselves) and furniture
// placed by the props' real boxes (VillaBox, written by scripts/villa_check.py boxes), so nothing sinks into floors or walls.
// scripts/villa_check.py checks the result: supports, overlaps, and that every room can be reached on foot.
// Exports: VillaDoor/Inside/Car/GarageDoor, PoolWorld, GARINT.
static partial class Build
{
    public const double GIX = 650, GIY = 1150, GZ = -50;      // the garage's origin (world), under the Vinewood hills: dry
    public static (double x, double y, double z) VillaGarageDoor, VillaCar, VillaInside;
    public static (double x0, double y0, double x1, double y1, double z) PoolWorld;
    // the house: half width, depth, ceiling of the ground floor, first floor, its ceiling, thickness of the outer walls
    const double VHX = 17, VD = 16, VH1 = 3.5, VF2 = 3.9, VH2 = 7.3, VT = .35, VHOLE = 7.1;

    // ================================================================ the interior kit
    sealed class HouseKit
    {
        public readonly Kit F;
        const double T = .16;                       // partitions
        const double UP = .006;                     // the finished floors, a hair over the slabs and the doorways' reveals
        class Side { public char Ax; public double At, A, B, Z; public int N; public string Skirt; public List<(double a, double b)> Gaps = new(); }
        readonly List<Side> sides = new();
        public HouseKit(Kit f) { F = f; }

        // ---- walls. An opening: from, to (coordinates along the wall), height above the floor
        public record struct Door(double A, double B, double H = 2.35, bool Leaf = true, string Trim = "veneerd");
        // a partition along x at y = c, from x0 to x1; south and north finishes
        public void WallX(double c, double x0, double x1, double z0, double z1, string south, string north, params Door[] doors)
        {
            F.Thick(south, north, x0, c - T / 2, x1, c - T / 2, z0, z1, Holes(doors, x0, z0), T);
            AddSide('x', c - T / 2, x0, x1, z0, -1, doors, south);
            AddSide('x', c + T / 2, x0, x1, z0, 1, doors, north);
            foreach (var d in doors) Frame('x', c, T, d, z0);
        }
        // a partition along y at x = c, from y0 to y1; west and east finishes
        public void WallY(double c, double y0, double y1, double z0, double z1, string west, string east, params Door[] doors)
        {
            F.Thick(east, west, c + T / 2, y0, c + T / 2, y1, z0, z1, Holes(doors, y0, z0), T);
            AddSide('y', c - T / 2, y0, y1, z0, -1, doors, west);
            AddSide('y', c + T / 2, y0, y1, z0, 1, doors, east);
            foreach (var d in doors) Frame('y', c, T, d, z0);
        }
        static List<Kit.Win> Holes(Door[] doors, double from, double z0)
        {
            var o = new List<Kit.Win>();
            foreach (var d in doors)
                o.Add(new Kit.Win { U0 = d.A - from, U1 = d.B - from, Z0 = z0, Z1 = z0 + d.H, Kind = "hole", Deep = .001 });
            return o;
        }
        // the free end of a partition, seen from the open side
        public void EndX(string mat, double x, double c, double z0, double z1, int dir) => F.Box(mat, x - .002, c - T / 2, z0, x + .002, c + T / 2,
            z1, dir > 0 ? "E" : "W");
        public void EndY(string mat, double c, double y, double z0, double z1, int dir) => F.Box(mat, c - T / 2, y - .002, z0, c + T / 2, y + .002,
            z1, dir > 0 ? "N" : "S");
        // lining, architraves and the edge of the sliding door in its pocket
        public void Frame(char ax, double c, double t, Door d, double z)
        {
            const double L = .02, W = .08, P = .022; string m = d.Trim; double o = t / 2 + P, zt = z + d.H;
            void B(double a0, double o0, double z0, double a1, double o1, double z1, string faces)
            {
                if (ax == 'x') F.Box(m, a0, c + o0, z0, a1, c + o1, z1, faces, false, F.D);
                else F.Box(m, c + o0, a0, z0, c + o1, a1, z1, Turn(faces), false, F.D);
            }
            B(d.A, -o, z, d.A + L, o, zt - L, "E");
            B(d.B - L, -o, z, d.B, o, zt - L, "W");
            B(d.A, -o, zt - L, d.B, o, zt, "B");
            foreach (int s in new[] { -1, 1 })
            {
                double a = s < 0 ? -o : t / 2 - .001, b = s < 0 ? -t / 2 + .001 : o;
                string f = s < 0 ? "S" : "N";
                B(d.A - W, a, z, d.A + L, b, zt + W, f + "WT");
                B(d.B - L, a, z, d.B + W, b, zt + W, f + "ET");
                B(d.A + L, a, zt - L, d.B - L, b, zt + W, f + "T");
            }
            if (!d.Leaf) return;
            B(d.A + L, -.022, z + .01, d.A + L + .07, .022, zt - L - .005, "SNE");
            string keep = m;
            m = "brass";
            B(d.A + L + .02, -.031, z + .95, d.A + L + .045, .031, z + 1.2, "SNEWTB");
            m = keep;
        }
        static string Turn(string f) => string.Concat(f.Select(c => c switch { 'S' => 'W', 'N' => 'E', 'E' => 'N', 'W' => 'S', _ => c }));
        // the inner face of an outer wall gets its skirting too; `open`: windows down to the floor and doorways
        public void Shell(char ax, double at, double a, double b, double z, int normal, params (double a, double b)[] open)
            => sides.Add(new Side { Ax = ax, At = at, A = a, B = b, Z = z, N = normal, Skirt = "plaster_white", Gaps = open.ToList() });
        void AddSide(char ax, double at, double a, double b, double z, int n, Door[] doors, string finish)
            => sides.Add(new Side { Ax = ax, At = at, A = a, B = b, Z = z, N = n, Skirt = finish is "plaster_char" or "ribd" or "ribg" or "leafb" ? "black" : "plaster_white",
                Gaps = doors.Select(d => (d.A - .08, d.B + .08)).ToList() });
        public void Skirtings()
        {
            const double D = .016;
            foreach (var s in sides)
            {
                double u = s.A, H = s.Skirt == "black" ? .106 : .1;
                foreach (var g in s.Gaps.OrderBy(q => q.a).Append((s.B, s.B)))
                {
                    Run(u, g.Item1);
                    u = Math.Max(u, g.Item2);
                }
                void Run(double a, double b)
                {
                    if (b - a < .05)
                        return;
                    a += .004;                              // the ends go into the wall they meet, not flush with its face
                    b -= .004;
                    double o0 = Math.Min(s.At, s.At + s.N * D), o1 = Math.Max(s.At, s.At + s.N * D);
                    if (s.Ax == 'x')
                        F.Box(s.Skirt, a, o0, s.Z, b, o1, s.Z + H, (s.N > 0 ? "N" : "S") + "TEW", false, F.D);
                    else
                        F.Box(s.Skirt, o0, a, s.Z, o1, b, s.Z + H, (s.N > 0 ? "E" : "W") + "TNS", false, F.D);
                }
            }
        }

        // ---- windows from the inside: the frame and the pane's other face (the shell only draws the outside), and curtains
        // wall 'S' 'N' 'E' 'W' of the house, opening a..b along it, panes n
        public void WindowIn(char w, double a, double b, double z0, double z1, int n, double t = VT, double deep = .12)
        {
            const double B = .055; double g = deep + .004;                                    // just behind the glass
            void Bar(double u0, double u1, double q0, double q1) => Slab("black", u0, u1, g, g + .05, q0, q1);
            void Slab(string m, double u0, double u1, double d0, double d1, double q0, double q1)
            {
                var (x0, y0, x1, y1) = w switch { 'S' => (u0, d0, u1, d1), 'N' => (u0, VD - d1, u1, VD - d0), 'W' => (-VHX + d0, u0, -VHX + d1, u1),
                    _ => (VHX - d1, u0, VHX - d0, u1) };
                F.Box(m, x0, y0, q0, x1, y1, q1, "SNEWTB".Replace(w.ToString(), ""), false, F.D);      // the shell has the outside face
            }
            Bar(a, a + B, z0, z1);
            Bar(b - B, b, z0, z1);
            Bar(a + B, b - B, z0, z0 + B);
            Bar(a + B, b - B, z1 - B, z1);
            for (int k = 1; k < n; k++)
            {
                double u = a + (b - a) * k / n;
                Bar(u - B * .4, u + B * .4, z0 + B, z1 - B);
            }
            int[] c = { 255, 0, 0, 34 }; double L = b - a, H = z1 - z0;
            if (w == 'S') F.Face(F.M, "clear", b, g, z0, -L, 0, 0, 0, 0, H, c: c);
            else if (w == 'N') F.Face(F.M, "clear", a, VD - g, z0, L, 0, 0, 0, 0, H, c: c);
            else if (w == 'W') F.Face(F.M, "clear", -VHX + g, a, z0, 0, L, 0, 0, 0, H, c: c);
            else F.Face(F.M, "clear", VHX - g, b, z0, 0, -L, 0, 0, 0, H, c: c);
        }
        // a drawn-back curtain: pleats from a to b, `off` metres in front of the wall
        public void Curtain(char w, double a, double b, double z0, double z1, string mat, double off = .12)
        {
            int n = Math.Max(4, (int)Math.Round((b - a) / .09)); var p = new List<(double x, double y)>();
            for (int k = 0; k <= n; k++)
            {
                double u = a + (b - a) * k / n, d = VT + off + (k % 2 == 0 ? -.035 : .035);
                p.Add(w switch { 'S' => (u, d), 'N' => (u, VD - d), 'W' => (-VHX + d, u), _ => (VHX - d, u) });
            }
            F.Path(F.M, mat, p, z0, z1); p.Reverse(); F.Path(F.M, mat, p, z0, z1);
        }
        // the rail over a window wall, close to the ceiling, with curtains at the given places
        public void Curtains(char w, double a, double b, double floor, double ceil, string mat, params (double a, double b)[] parts)
        {
            double d0 = VT + .06, d1 = VT + .18;
            var (x0, y0, x1, y1) = w switch { 'S' => (a, d0, b, d1), 'N' => (a, VD - d1, b, VD - d0), 'W' => (-VHX + d0, a, -VHX + d1, b),
                _ => (VHX - d1, a, VHX - d0, b) };
            F.Box("black", x0, y0, ceil - .05, x1, y1, ceil - .004, "SNEWB", false, F.D);
            foreach (var q in parts) Curtain(w, q.a, q.b, floor + .012, ceil - .05, mat);
        }

        // ---- furniture by its real box
        static int Front(string a) => a.Contains("_basin_") ? -90 : a.Contains("_int_01_shower") ? 180 : a.EndsWith("_bed") || a.Contains("_main_bed") ? 90 : 0;   // the others look to -y when not turned
        public static (double w, double d, double h) Size(string a, double yaw)
        {
            var b = VillaBox[a];
            double w = b[3] - b[0], d = b[4] - b[1];
            bool turned = Math.Abs(Math.Sin(yaw * Math.PI / 180)) > .7;
            return turned ? (d, w, b[5] - b[2]) : (w, d, b[5] - b[2]);
        }
        // the middle of the prop's box at (x, y), its underside at z; solid: how high it blocks the way (0 = not at all)
        public void Set(string a, double x, double y, double z = 0, double yaw = 0, double solid = 0, float lod = 60)
        {
            var b = VillaBox[a];
            double r = yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r), mx = (b[0] + b[3]) / 2, my = (b[1] + b[4]) / 2;
            F.Prop(a, x - mx * c + my * s, y - mx * s - my * c, z - b[2] + UP, yaw, lod);
            if (solid <= 0) return;
            double hw = (b[3] - b[0]) / 2 - .02, hd = (b[4] - b[1]) / 2 - .02, h = Math.Min(solid, b[5] - b[2]);
            (double, double) Q(double u, double v) => (x + u * c - v * s, y + u * s + v * c);
            F.CPrism(new() { Q(-hw, -hd), Q(hw, -hd), Q(hw, hd), Q(-hw, hd) }, z, z + h, M_WOOD);
        }
        // hung from a ceiling
        public void Hang(string a, double x, double y, double ceil, double yaw = 0) { var b = VillaBox[a]; Set(a, x, y, ceil - (b[5] - b[2]) + .004,
            yaw); }
        // with its back to a wall: `w` = the side of the room the wall is on, `at` = the wall's face, `along` = the place on it
        public void Against(string a, char w, double at, double along, double z = 0, double solid = 0, double gap = .012, float lod = 60)
        {
            double yaw = w switch { 'N' => 0, 'S' => 180, 'E' => -90, _ => 90 } + Front(a);
            var (sx, sy, _) = Size(a, yaw);
            var (x, y) = w switch { 'N' => (along, at - sy / 2 - gap), 'S' => (along, at + sy / 2 + gap), 'E' => (at - sx / 2 - gap, along),
                _ => (at + sx / 2 + gap, along) };
            Set(a, x, y, z, yaw, solid, lod);
        }

        // ---- surfaces and small things
        public void Floor(string m, double x0, double y0, double x1, double y1, double z) => F.Cap(F.M, m, Kit.Rec(x0, y0, x1, y1), z + UP, true);
        public void Ceil(string m, double x0, double y0, double x1, double y1, double z) => F.Cap(F.M, m, Kit.Rec(x0, y0, x1, y1), z, false);
        // recessed ceiling light; `lit` false: only the fitting (few real lights, many fittings)
        public void Spot(double x, double y, double ceil, bool lit = true, double fall = 6.5, double inten = 5, string col = "warm")
        {
            F.Cyl("black", x, y, ceil - .015, ceil, .075, .075, 12, false, false, F.D);
            F.Cap(F.D, "lit_warm", Kit.Circ(x, y, .06, 12), ceil - .016, false);
            if (lit) F.InLamp(x, y, ceil - .08, fall, inten * 1.6, col, true);
        }
        // a lowered ceiling panel with light round it
        public void Tray(string m, double x0, double y0, double x1, double y1, double ceil, string glow = "warm")
        {
            F.Box(m, x0, y0, ceil - .09, x1, y1, ceil - .03, "SNEWB"); double e = .03;
            F.Glow(glow, new[] { (x0 - e, y0 - e, ceil - .02), (x1 + e, y0 - e, ceil - .02), (x1 + e, y1 + e, ceil - .02),
                (x0 - e, y1 + e, ceil - .02), (x0 - e, y0 - e, ceil - .02) }, .014);
        }
        static readonly string[] Covers = { "plaster_char", "linend", "linenr", "linenb", "plaster_cream", "plaster_navy", "lineng", "plaster_terra",
            "plaster_sand", "plaster_teal" };
        // a row of books along x (from x0 to x1) or along y, spines towards `dir` (-y, +y, -x, +x as S N W E)
        public void Books(char dir, double a0, double a1, double back, double z, double maxH, int seed)
        {
            var r = new Random(seed); double u = a0;
            while (u < a1 - .02)
            {
                double w = .022 + r.NextDouble() * .034, h = maxH * (.72 + .28 * r.NextDouble()), d = .15 + r.NextDouble() * .06;
                if (u + w > a1)
                    break;
                string m = Covers[r.Next(Covers.Length)];
                var (x0, y0, x1, y1) = dir switch { 'S' => (u, back - d, u + w, back), 'N' => (u, back, u + w, back + d),
                    'W' => (back - d, u, back, u + w), _ => (back, u, back + d, u + w) };
                F.Box(m, x0, y0, z, x1, y1, z + h, dir + "T" + (dir is 'S' or 'N' ? "EW" : "SN"), false, F.D);
                u += w + .002;
                if (r.Next(9) == 0)
                    u += .1 + r.NextDouble() * .12;
            }
        }
        // a built-in bookcase against a wall: carcass, shelves, books and a few ornaments. a0..a1 along the wall
        public void Bookcase(char w, double at, double a0, double a1, double z, double h, string mat, int seed)
        {
            const double D = .34, T_ = .035;
            int bays = Math.Max(1, (int)Math.Round((a1 - a0) / 1.0)), rows = Math.Max(2, (int)Math.Round((h - .1) / .42));
            char dir = w switch { 'N' => 'S', 'S' => 'N', 'E' => 'W', _ => 'E' };
            void B(double u0, double u1, double d0, double d1, double q0, double q1, string m, string faces, bool coll = false)
            {
                var (x0, y0, x1, y1) = w switch { 'N' => (u0, at - d1, u1, at - d0), 'S' => (u0, at + d0, u1, at + d1),
                    'E' => (at - d1, u0, at - d0, u1), _ => (at + d0, u0, at + d1, u1) };
                F.Box(m, x0, y0, z + q0, x1, y1, z + q1, faces, coll);
            }
            string front = dir.ToString(), ends = w is 'N' or 'S' ? "EW" : "SN";
            if (F.Coll)
            {
                var keep = F.M;
                B(a0, a1, .001, D, 0, h, mat, "", true);
            }
            B(a0, a1, .004, .03, 0, h, mat, front); var rnd = new Random(seed);
            for (int k = 0; k <= bays; k++)
            {
                double u = a0 + (a1 - a0 - T_) * k / bays;
                B(u, u + T_, .02, D, 0, h, mat, front + ends);
            }
            for (int r = 0; r <= rows; r++)
            {
                double q = r == 0 ? .08 : .08 + (h - .08 - T_) * r / rows;
                double step = (h - .08 - T_) / rows;
                for (int k = 0; k < bays; k++)
                {
                    double u0 = a0 + (a1 - a0 - T_) * k / bays + T_, u1 = a0 + (a1 - a0 - T_) * (k + 1) / bays;
                    B(u0, u1, .02, D - .01, q, q + T_, mat, front + "TB");
                    if (r == rows)
                        continue;
                    double zz = z + q + T_, bk = w switch { 'N' or 'E' => at - .03, _ => at + .03 };
                    int kind = rnd.Next(5);
                    if (kind < 4)
                        Books(dir, u0 + .02, kind == 0 ? (u0 + u1) / 2 : u1 - .03, bk, zz, step - T_ - .07, seed * 100 + r * 10 + k);
                    if (kind is 0 or 4)
                    {
                        double um = kind == 0 ? u0 + (u1 - u0) * .76 : (u0 + u1) / 2, dm = w switch { 'N' or 'E' => at - .18, _ => at + .18 };
                        string v = new[] { "m25_2_int_01_vase_018", "m25_2_int_01_vase_033", "m25_2_int_01_vase_020",
                            "m26_1_prop_m61_art_skull_01a" }[rnd.Next(4)];
                        if (w is 'N' or 'S')
                            Set(v, um, dm, zz, w == 'N' ? 0 : 180);
                        else
                            Set(v, dm, um, zz, w == 'E' ? -90 : 90);
                    }
                }
            }
        }
        // a run of flat cupboard doors with shadow gaps. Along x (w = N, S) or y (E, W)
        public void Cupboards(char w, double at, double a0, double a1, double z0, double z1, double depth, string mat, double door = .6,
            bool coll = true, string grip = "brass", double gripZ = 1)
        {
            void B(double u0, double u1, double d0, double d1, double q0, double q1, string m, string faces, bool c = false, Model md = null)
            {
                var (x0, y0, x1, y1) = w switch { 'N' => (u0, at - d1, u1, at - d0), 'S' => (u0, at + d0, u1, at + d1),
                    'E' => (at - d1, u0, at - d0, u1), _ => (at + d0, u0, at + d1, u1) };
                F.Box(m, x0, y0, q0, x1, y1, q1, faces, c, md);
            }
            string fr = (w switch { 'N' => 'S', 'S' => 'N', 'E' => 'W', _ => 'E' }).ToString(), ends = w is 'N' or 'S' ? "EW" : "SN";
            B(a0, a1, .001, depth - .022, z0, z1, "black", fr + ends + "TB", coll);
            int n = Math.Max(1, (int)Math.Round((a1 - a0) / door));
            for (int k = 0; k < n; k++)
            {
                double u0 = a0 + (a1 - a0) * k / n + .003, u1 = a0 + (a1 - a0) * (k + 1) / n - .003;
                B(u0, u1, depth - .021, depth, z0 + .003, z1 - .003, mat, fr + ends + "TB");
                if (grip != null)
                {
                    double g = k % 2 == 0 ? u1 - .05 : u0 + .038;
                    B(g, g + .012, depth, depth + .022, gripZ, gripZ + .26, grip, fr + ends + "TB", false, F.D);
                }
            }
        }
        // a mirror: thin black frame and reflecting glass
        public void Mirror(char w, double at, double a0, double a1, double z0, double z1)
        {
            void B(double u0, double u1, double d0, double d1, double q0, double q1, string m, string faces)
            {
                var (x0, y0, x1, y1) = w switch { 'N' => (u0, at - d1, u1, at - d0), 'S' => (u0, at + d0, u1, at + d1),
                    'E' => (at - d1, u0, at - d0, u1), _ => (at + d0, u0, at + d1, u1) };
                F.Box(m, x0, y0, q0, x1, y1, q1, faces);
            }
            string fr = (w switch { 'N' => 'S', 'S' => 'N', 'E' => 'W', _ => 'E' }).ToString();
            B(a0 - .015, a1 + .015, .002, .018, z0 - .015, z1 + .015, "black", "SNEWTB".Replace((w).ToString(), ""));
            B(a0, a1, .018, .027, z0, z1, "glass_clear", fr);
        }
        // a free-standing glass screen (showers), both faces, with collision
        public void Glass(double x0, double y0, double x1, double y1, double z0, double z1)
        {
            int[] c = { 255, 0, 0, 70 };
            double dx = x1 - x0, dy = y1 - y0, l = Kit.Hyp(dx, dy), nx = dy / l * .006, ny = -dx / l * .006;
            F.Face(F.M, "clear", x0 + nx, y0 + ny, z0, dx, dy, 0, 0, 0, z1 - z0, c: c);
            F.Face(F.M, "clear", x1 - nx, y1 - ny, z0, -dx, -dy, 0, 0, 0, z1 - z0, c: c);
            F.Tube("black", new[] { (x0, y0, z1), (x1, y1, z1) }, .014, 5);
            F.CTri(new[] { (x0, y0, z0), (x1, y1, z0), (x1, y1, z1), (x0, y0, z1) }, M_CONCRETE);
            F.CTri(new[] { (x1, y1, z0), (x0, y0, z0), (x0, y0, z1), (x1, y1, z1) }, M_CONCRETE);
        }
        // a tap: a bent tube on a worktop, its mouth towards (dx, dy)
        public void Tap(double x, double y, double z, double dx, double dy) => F.Tube("brass", new[] { (x, y, z), (x, y, z + .3),
            (x + dx * .04, y + dy * .04, z + .35), (x + dx * .14, y + dy * .14, z + .36), (x + dx * .2, y + dy * .2, z + .33),
            (x + dx * .21, y + dy * .21, z + .26) }, .013, 6);
    }

    // ================================================================ the house
    static void BuildVilla()
    {
        const double HXv = 612, HYv = -10; double z = VillaZ + .2;
        var k = new Kit("villa", HXv, HYv, z, -90, 1800, 260);
        var f = new Kit("villa_int", HXv, HYv, z, -90, 160, 70);
        var h = new HouseKit(f);
        VillaShell(k, f, h);
        VillaPlan(f, h);
        VillaStairs(f, h);
        VillaHall(f, h);
        VillaLiving(f, h);
        VillaKitchen(f, h);
        VillaBar(f, h);
        VillaCinema(f, h);
        VillaService(f, h);
        VillaGym(f, h);
        VillaLounge(f, h);
        VillaOffice(f, h);
        VillaMaster(f, h);
        VillaSecond(f, h);
        h.Skirtings();
        VillaOutside(k, z);
        BuiltList.Add(PolyG(new[] { k.W(-VHX - 2, -17), k.W(VHX + 14, -17), k.W(VHX + 14, 36), k.W(-VHX - 2, 36) }));
        k.Done();
        f.GroundAt = double.NaN;
        f.Done();
        (double, double, double) At(double x, double y) { var w = k.W(x, y); return (w.x, w.y, z); }
        VillaDoor = At(0, -1.3);
        VillaInside = At(-.6, 2.4);
        VillaGarageDoor = At(23, -1.6);
        VillaCar = At(23, -7);
        VillaCarH = 90;
        BuildGarageRoom();
    }

    // ---- outer walls, slabs, roof, canopy, balcony, garage wing
    static void VillaShell(Kit k, Kit f, HouseKit h)
    {
        const double X = VHX, D = VD, H1 = VH1, F2 = VF2, H2 = VH2;
        const double RB = VH2 + .03;                      // underside of the roof, just over the ceilings
        const string ST = "travertine", W0 = "plaster_white", IN = "plaster_white";
        // window lists per wall in the house's own coordinates: from, to, sill, head, panes. `open`: a doorway without glass
        var south1 = new (double a, double b, double z0, double z1, int n)[] { (-8.2, -4.9, .9, 2.8, 2), (-2.4, -1.6, 0, 2.9, 1),
            (1.6, 2.4, 0, 2.9, 1), (4.9, 6.3, 1.7, 2.8, 1), (8.4, 13.4, .9, 2.8, 3), (14.9, 16.1, 1.7, 2.8, 1) };
        var south2 = new (double a, double b, double z0, double z1, int n)[] { (-15.2, -13, F2 + 1.5, F2 + 2.8, 1),
            (-3.6, 3.6, F2 + .1, F2 + 3.1, 4), (5, 10.2, F2 + 1.3, F2 + 2.8, 3), (12.6, 15.2, F2 + 1.5, F2 + 2.8, 2) };
        var north1 = new (double a, double b, double z0, double z1, int n)[] { (-16.2, -10.6, .05, 3.2, 3), (-10.1, -4.5, .05, 3.2, 3),
            (-3.9, -2, .05, 3.2, 1), (2, 3.9, .05, 3.2, 1), (4.5, 10.1, .05, 3.2, 3), (10.6, 16.2, .05, 3.2, 3) };
        var north2 = new (double a, double b, double z0, double z1, int n)[] { (-16.2, -10, F2 + .05, F2 + 3, 3), (-7.2, -4.5, F2 + .05, F2 + 3, 1),
            (-3.7, -1.6, F2 + .05, F2 + 3, 1), (1.6, 3.7, F2 + .05, F2 + 3, 1), (4.2, 9.1, F2 + .05, F2 + 3, 2), (10.2, 16.2, F2 + .05, F2 + 3, 3) };
        var west1 = new (double a, double b, double z0, double z1, int n)[] { (7.6, 14.6, .1, 3.1, 3) };
        var west2 = new (double a, double b, double z0, double z1, int n)[] { (8.6, 14.6, F2 + .5, F2 + 2.9, 2) };
        var east1 = new (double a, double b, double z0, double z1, int n)[] { (13.4, 15.2, .1, 3.1, 1) };
        var east2 = new (double a, double b, double z0, double z1, int n)[] { (9.4, 14.6, F2 + .5, F2 + 2.9, 2) };
        List<Kit.Win> L((double a, double b, double z0, double z1, int n)[] w, Func<double,
            double> u) => w.Select(q => Kit.Pane(Math.Min(u(q.a), u(q.b)), Math.Max(u(q.a), u(q.b)), q.z0, q.z1, q.n)).ToList();
        Kit.Win Gap(double a, double b, double z0, double z1) => new() { U0 = a, U1 = b, Z0 = z0, Z1 = z1, Kind = "hole", Deep = .001 };
        // ground floor: travertine, the sea side nearly all glass. The front door is solid (the door trigger takes you through it)
        var s1 = L(south1, x => x + X);
        s1.Add(new Kit.Win { U0 = 15.6, U1 = 18.4, Z0 = 0, Z1 = 2.9, Kind = "door", Frame = "veneerd", Deep = .25 });
        k.Thick(ST, IN, -X, 0, X, 0, 0, H1, s1, VT, f);
        k.Thick(ST, IN, X, 0, X, D, 0, H1, L(east1, y => y), VT, f);
        var n1 = L(north1, x => X - x); n1.Add(Gap(X - 1.6, X + 1.6, 0, 3.2));
        k.Thick(ST, IN, X, D, -X, D, 0, H1, n1, VT, f);
        k.Thick(ST, IN, -X, D, -X, 0, 0, H1, L(west1, y => D - y), VT, f);
        // first floor: white, two doorways to the balcony
        k.Thick(W0, IN, -X, 0, X, 0, F2, RB, L(south2, x => x + X), VT, f);
        k.Thick(W0, IN, X, 0, X, D, F2, RB, L(east2, y => y), VT, f);
        var n2 = L(north2, x => X - x);
        n2.Add(Gap(X - 1.2, X + 1.2, F2, F2 + 3));
        n2.Add(Gap(X + 7.6, X + 9.6, F2, F2 + 3));
        k.Thick(W0, IN, X, D, -X, D, F2, RB, n2, VT, f);
        k.Thick(W0, IN, -X, D, -X, 0, F2, RB, L(west2, y => D - y), VT, f);
        // the windows seen from the rooms
        foreach (var (w, list) in new[] { ('S', south1), ('S', south2), ('N', north1), ('N', north2), ('W', west1), ('W', west2), ('E', east1),
            ('E', east2) })
            foreach (var q in list)
                h.WindowIn(w, q.a, q.b, q.z0, q.z1, q.n);
        h.Frame('x', D - VT / 2, VT, new HouseKit.Door(-1.6, 1.6, 3.2, false, "black"), 0);
        h.Frame('x', D - VT / 2, VT, new HouseKit.Door(-1.2, 1.2, 3, false, "black"), F2);
        h.Frame('x', D - VT / 2, VT, new HouseKit.Door(-9.6, -7.6, 3, false, "black"), F2);
        // skirtings of the outer walls, round the openings that reach the floor
        h.Shell('x', VT, -16.65, 16.65, 0, 1, (-2.4, 2.4));
        h.Shell('x', D - VT, -16.65, 16.65, 0, -1, (-16.2, -10.6), (-10.1, -4.5), (-3.9, 3.9), (4.5, 10.1), (10.6, 16.2));
        h.Shell('y', -X + VT, VT, D - VT, 0, 1, (7.6, 14.6));
        h.Shell('y', X - VT, VT, D - VT, 0, -1, (13.4, 15.2));
        h.Shell('x', VT, -16.65, -4, F2, 1);
        h.Shell('x', VT, 4, 16.65, F2, 1);
        h.Shell('x', D - VT, -16.65, 16.65, F2, -1, (-16.2, -10), (-9.68, -4.5), (-3.7, 3.7), (4.2, 9.1), (10.2, 16.2));
        h.Shell('y', -X + VT, VT, D - VT, F2, 1); h.Shell('y', X - VT, VT, D - VT, F2, -1);
        // slabs: the ground one under the floors, the first floor's as collision (its floors and ceilings are in VillaPlan)
        k.Prism("limestone", Kit.Rec(-X - .1, -.1, X + .1, D + .1), -1.2, -.02, false, false, true);
        k.Box("limestone", -X - .1, -.1, -.03, X + .1, 0, -.02, "ST");
        k.Box("limestone", -1.6, D, -.03, 1.6, D + .1, -.004, "NT");
        // roof with a deep overhang, the canopy over the door on stone piers
        var roof = Kit.Rec(-X - 1.6, -2.2, X + 1.2, D + 2.4);
        k.Prism(W0, roof, RB, H2 + .55, true, true, true, null, "roofw", true, "slat");
        k.Ring("metald", roof, .3, H2 + .55, H2 + .75);
        k.Box(W0, -X, -.02, H1, X, D + .02, F2, "SNEW");
        k.Prism(W0, Kit.Rec(-X - 1.2, -3.2, 5, 0), H1 + .05, F2, true, true, true, null, "metald", true, "slat");
        foreach (double u in new[] { -X - .6, -6, 4.4 })
            k.Box(ST, u - .25, -3, 0, u + .25, -2.5, H1 + .05, "SNEW", true);
        k.Strip("neon_warm", new[] { (-X - 1.2, -3.22, H1 + .1), (5, -3.22, H1 + .1) }, .03);
        k.Strip("neon_warm", new[] { (-X - 1.6, -2.22, H2 + .06), (X + 1.2, -2.22, H2 + .06) }, .03);
        for (int i = 0; i < 4; i++) k.AC(-9 + i * 5, 8, H2 + .55, 1.8, 1.2, 1.2);
        for (int i = 0; i < 12; i++)
        {
            double x0 = 6 + i % 6 * 1.7, y0 = 3 + i / 6 * 3.2;
            k.Quad4("glass_dark", (x0, y0, H2 + .7), (x0 + 1.6, y0, H2 + .7), (x0 + 1.6, y0 + 2.6, H2 + 1.6), (x0, y0 + 2.6, H2 + 1.6), false, k.D,
                true);
        }
        // timber on the front: a fin over both floors, a screen on the cinema's blind wall and one by the office
        k.Box("slat", -16.6, -.12, 0, -15.5, .0, RB, "SEW");
        k.Box("slat", -15.5, -.07, .4, -9.6, .0, 2.9, "SEWTB");
        k.Box("slat", 10.5, -.1, F2, 16, .0, F2 + 1.1, "SEWT");
        // balcony over the terrace, on stone fins
        k.Prism(W0, Kit.Rec(-X, D, X, D + 2.8), H1 + .05, F2 - .02, true, true, true, null, "deck", true, "slat");
        k.Rail(new[] { (-X + .1, D + .1), (-X + .1, D + 2.7), (X - .1, D + 2.7), (X - .1, D + .1) }, F2, 1.05, "glass", "steel");
        foreach (double u in new[] { -X + .3, -5.6, 5.6, X - .3 })
            k.Box(ST, u - .3, D + 1.9, 0, u + .3, D + 2.5, H1 + .05, "SNEW", true);
        // garage wing with a planted roof
        k.Thick(ST, IN, X, 1.5, X + 12, 1.5, 0, H1, new(), .3);
        k.Box("slatd", X + 1.6, 1.44, 0, X + 10.4, 1.49, 3, "SEWT");
        for (int i = 1; i < 5; i++)
            k.Box("black", X + 1.6, 1.42, i * .6, X + 10.4, 1.45, i * .6 + .03, "SB", false, k.D);
        k.Wall(ST, X + 12, 1.5, X + 12, 13, 0, H1);
        k.Wall(ST, X + 12, 13, X, 13, 0, H1);
        k.CBox(X, 1.5, 0, X + 12, 13, H1);
        k.Prism(W0, Kit.Rec(X, .4, X + 12.6, 13.4), H1, H1 + .45, true, true, true, null, "lawn", true, "slat");
        k.Strip("neon_warm", new[] { (X + 1.6, 1.4, 3.08), (X + 10.4, 1.4, 3.08) }, .03);
        foreach (double u in new[] { 19.0, 23, 27 })
        {
            k.Lamp(u, .8, 3.3, 7, 5);
            k.Prop("h4_prop_bush_rosemary_lrg_01", u, 9, H1 + .4, u * 40, 150);
        }
    }

    // ---- floors, ceilings and partitions
    static void VillaPlan(Kit f, HouseKit h)
    {
        const double X = VHX, D = VD, H1 = VH1, F2 = VF2, H2 = VH2, I = X - VT, S = VT, N = D - VT;
        const string W = "plaster_white";
        f.Coll = true;
        // ground floor
        h.Floor("marblew", -4, 0, 4, 6.5, 0);
        h.Floor("chevron", -X, 6.5, 4, D, 0);
        h.Floor("travertine", 4, 6.5, X, D, 0);
        h.Floor("carpetd", -X, 0, -8.9, 6.5, 0);
        h.Floor("oakd", -8.9, 0, -4, 6.5, 0);
        h.Floor("marbleg", 4, 0, 7.5, 3.3, 0);
        h.Floor("microg", 4, 3.3, 7.5, 6.5, 0);
        h.Floor("microd", 7.5, 0, 14.1, 6.5, 0);
        h.Floor("limestone", 14.1, 0, X, 6.5, 0);
        h.Ceil(W, -X, 0, -4, D, H1); h.Ceil(W, 4, 0, X, D, H1); h.Ceil(W, -4, VHOLE, 4, D, H1);
        h.WallX(6.5, -I, -8.9, 0, H1, "plaster_char", W, new HouseKit.Door(-16.2, -14.9));
        h.WallX(6.5, -8.9, -4.08, 0, H1, "ribg", W, new HouseKit.Door(-7.6, -5.2, 2.6, false));
        h.WallY(-4, S, 6.58, 0, H1, "ribg", W, new HouseKit.Door(2.6, 4.2, 2.6, false));
        h.EndY(W, -4, 6.58, 0, H1, 1);
        h.WallY(-8.9, S, 6.42, 0, H1, "ribd", "leafb");
        h.WallX(6.5, 4.08, I, 0, H1, W, W, new HouseKit.Door(5.2, 6.4), new HouseKit.Door(14.9, 16.1));
        h.WallY(4, S, 6.58, 0, H1, W, "zellige", new HouseKit.Door(.5, 1.65)); h.EndY(W, 4, 6.58, 0, H1, 1);
        h.WallX(3.3, 4.08, 7.42, 0, H1, "zellige", W);
        h.WallY(7.5, S, 6.42, 0, H1, W, "microg");
        h.WallY(14.1, S, 6.42, 0, H1, "microg", W, new HouseKit.Door(2.2, 3.5));
        // the edge of the first floor round the open hall
        f.Face(f.M, W, -3.92, S, H1, 0, VHOLE - S, 0, 0, 0, F2 - H1);
        f.Face(f.M, W, 3.92, VHOLE, H1, 0, S - VHOLE, 0, 0, 0, F2 - H1);
        f.Face(f.M, W, -3.92, VHOLE, H1, 7.84, 0, 0, 0, 0, F2 - H1);
        f.Face(f.M, W, 3.92, S, H1, -7.84, 0, 0, 0, 0, F2 - H1);
        foreach (double x in new[] { -4.0, 4 }) f.Box(W, x - .08, 6.58, H1 - .001, x + .08, VHOLE, H1, "B");
        foreach (var (a, b, c, d) in new[] { (-X, 0.0, -3.92, D), (3.92, 0, X, D), (-3.92, VHOLE, 3.92, D) })
            f.CBox(a, b, H1, c, d, F2, M_WOOD);
        // first floor
        h.Floor("oak", -X, 7, -4, D, F2);
        h.Floor("marbleg", -X, 0, -9.55, 7, F2);
        h.Floor("carpet", -9.55, 0, -4, 7, F2);
        h.Floor("oak", -4, VHOLE, 4, D, F2);
        h.Floor("oak", 4, 7, 9.6, D, F2);
        h.Floor("oakd", 4, 0, 11.1, 7, F2);
        h.Floor("marblew", 11.1, 0, X, 7, F2);
        h.Floor("oak", 9.6, 7, X, D, F2);
        h.Ceil(W, -X, 0, X, D, H2);
        h.WallY(-4, S, N, F2, H2, W, W, new HouseKit.Door(7.6, 8.9));
        h.WallY(4, S, 7.08, F2, H2, W, W); h.EndY(W, 4, 7.08, F2, H2, 1);
        h.WallX(7, -I, -4.08, F2, H2, W, "linen", new HouseKit.Door(-6.2, -4.9));
        h.WallX(7, 4.08, I, F2, H2, W, W, new HouseKit.Door(5.3, 6.7), new HouseKit.Door(12.2, 13.4));
        h.WallY(9.6, 7.08, N, F2, H2, W, "leaf", new HouseKit.Door(7.7, 8.95));
        h.WallY(-9.55, S, 6.92, F2, H2, "marblew", W, new HouseKit.Door(5.65, 6.8));
        h.WallY(11.1, S, 6.92, F2, H2, W, "marbleg");
    }

    // ---- the stairs: 20 risers of 19.5 cm along the hall's east wall, closed underneath, and the rail round the opening
    static void VillaStairs(Kit f, HouseKit h)
    {
        const double x0 = 2.42, x1 = 3.92, y0 = 1.97, go = .27, F2 = VF2, rise = VF2 / 20;
        for (int i = 0; i < 19; i++)
        {
            double y = y0 + i * go, z = (i + 1) * rise;
            f.Box("plaster_white", x0 + .03, y, z - rise, x1, y + go, z - .045, "SW");
            f.Box("oak", x0, y - .025, z - .045, x1, y + go, z, "SWT");
            if (i > 0) f.Box("plaster_white", x0 + .03, y, 0, x0 + .031, y + go, z - rise, "W");
        }
        f.Box("oak", x0, VHOLE - .025, F2 - .045, x1, VHOLE, F2, "SWT");
        f.Box("plaster_white", x0 + .03, VHOLE - .001, 0, x1, VHOLE, VH1, "NW");
        f.Box("veneerd", 2.7, VHOLE, 0, 3.6, VHOLE + .025, 2.1, "NEWT", false, f.D);
        f.Box("brass", 2.78, VHOLE + .025, .95, 2.8, VHOLE + .05, 1.2, "NEWTB", false, f.D);
        f.CTri(new[] { (x0, y0 - .2, 0.0), (x1, y0 - .2, 0), (x1, VHOLE, F2), (x0, VHOLE, F2) }, M_WOOD);
        f.CPrism(new() { (x0 + .03, 2.6), (x1, 2.6), (x1, VHOLE), (x0 + .03, VHOLE) }, 0, .35, M_PLASTER);
        f.CTri(new[] { (x0 + .03, y0, 0.0), (x0 + .03, y0, .1), (x0 + .03, VHOLE, F2), (x0 + .03, VHOLE, 0) }, M_PLASTER);
        f.CTri(new[] { (x1, VHOLE, 0.0), (x0, VHOLE, 0), (x0, VHOLE, VH1), (x1, VHOLE, VH1) }, M_PLASTER);
        // balusters and handrail; a wall rail on the other side; light along the steps
        double S(double y) => (y - y0) / go * rise + rise; double rx = x0 + .06;
        f.Tube("oakd", new[] { (rx, y0 + .1, S(y0 + .1) + .95), (rx, VHOLE - .05, S(VHOLE - .05) + .92), (rx, VHOLE + .02, F2 + 1.03) }, .028, 8,
            f.M);
        for (int i = 0; i < 19; i++)
            for (int j = 0; j < 2; j++)
            {
                double y = y0 + (i + .25 + j * .5) * go;
                f.Tube("black", new[] { (rx, y, (i + 1) * rise), (rx, y, S(y) + .93) }, .009, 5, f.M);
            }
        f.Box("black", rx - .03, y0 + .05, rise, rx + .03, y0 + .11, S(y0 + .1) + .97, "SNEWT");
        f.Box("black", rx - .03, VHOLE, F2, rx + .03, VHOLE + .06, F2 + 1.08, "SNEWT");
        f.CTri(new[] { (rx, y0, rise), (rx, VHOLE, F2), (rx, VHOLE, F2 + 1), (rx, y0, rise + 1) }, M_PLASTER);
        f.CTri(new[] { (rx, VHOLE, F2), (rx, y0, rise), (rx, y0, rise + 1), (rx, VHOLE, F2 + 1) }, M_PLASTER);
        f.Tube("oakd", new[] { (x1 - .07, y0 + .1, S(y0 + .1) + .9), (x1 - .07, VHOLE - .05, S(VHOLE - .05) + .9) }, .02, 6);
        f.Glow("warm", new[] { (x1 - .02, y0 + .15, S(y0 + .15) + .12), (x1 - .02, VHOLE - .1, S(VHOLE - .1) + .12) }, .012);
        f.Rail(new[] { (-3.92, VHOLE + .05), (rx, VHOLE + .05) }, F2, 1.05, "glass", "steel");
    }

    // ---- the hall: door from the inside, a pendant over two floors, console, art
    static void VillaHall(Kit f, HouseKit h)
    {
        const double S = VT, H2 = VH2;
        f.Box("veneerd", -1.4, S, 0, 1.4, S + .03, 2.9, "NEWT");
        f.Box("black", -.006, S + .03, .02, .006, S + .038, 2.88, "N", false, f.D);
        foreach (var (a, b, c, d) in new[] { (-1.5, 0.0, -1.4, 3.0), (1.4, 0, 1.5, 3), (-1.4, 2.9, 1.4, 3) })
            f.Box("veneer", a, S, b, c, S + .05, d, "NEWTB");
        foreach (double u in new[] { -.14, .14 })
            f.Tube("brass", new[] { (u, S + .03, .85), (u, S + .08, .9), (u, S + .08, 1.5), (u, S + .03, 1.55) }, .014, 6);
        h.Set("m25_2_prop_m52_rug_round_01b", -.75, 3.7, .006);
        h.Against("m25_2_int_01_console_003", 'W', -3.92, 5.35, 0, .9);
        h.Set("m25_2_prop_m52_vase_flowers_01", -3.66, 5.0, .9, 90);
        h.Set("apa_mp_h_lit_lamptable_21", -3.66, 5.85, .9);
        h.Against("ex_mp_h_acc_artwallm_02", 'W', -3.92, 5.35, 1.65);
        h.Against("m25_2_prop_m52_art_statue_01a", 'W', -3.92, 1.35, 0, 1.6, .1);
        h.Against("apa_mp_h_acc_artwalll_03", 'W', -3.92, 3.5, VF2 + .55);
        h.Against("apa_mp_h_acc_artwalll_01", 'E', 3.92, 3.6, 4.6);
        h.Against("m25_2_prop_m52_art_plant_12a", 'S', S, 3.35, 0, .4, .08);
        f.Tube("black", new[] { (-.75, 3.7, 5.2), (-.75, 3.7, H2) }, .008, 5, f.M);
        h.Hang("m25_2_int_01_r_lob_pendant", -.75, 3.7, 5.15);
        f.InLamp(-.75, 3.7, 4.4, 9, 6);
        h.Spot(-2.6, 1.3, H2, false);
        h.Spot(-2.6, 6, H2, true, 9, 7);
        h.Spot(1.2, 1.3, H2, true, 9, 7);
        h.Spot(1.2, 6, H2, false);
        // where hall, living room and dining room meet: piano, sculpture, plants by the terrace door
        h.Set("m25_2_prop_m52_piano_01a", 2.85, 12.9, 0, 0, 1);
        h.Set("m25_2_prop_m52_c_bench_02", 2.85, 11.3, 0, 0, .45);
        h.Set("m26_1_prop_m61_art_sculpture_02a", -2.95, 13.2, 0, 90, 1.2);
        h.Set("m25_2_prop_m52_plant_tall_01a", 3.45, 15.1, 0, 0, .5);
        h.Set("m25_2_prop_m52_plant_tall_01a", -3.45, 15.1, 0, 90, .5);
        foreach (double x in new[] { -4.0, 4 })
        {
            f.Box("travertine", x - .18, 11.0, 0, x + .18, 11.36, VH1, "SNEW", true);
        }
        foreach (var (x, y, on) in new[] { (-2.2, 8.4, false), (0, 9.8, true), (2.2, 8.4, false), (0, 13.4, true), (2.8, 12.6, false),
            (-2.9, 13, false) })
            h.Spot(x, y, VH1, on, 7, 5);
    }

    // ---- living room: fireplace and television, a sofa for the family, the sea on two sides
    static void VillaLiving(Kit f, HouseKit h)
    {
        const double Y = 6.58, H1 = VH1, cx = -10.8, D = .72, fx = -14.6;      // the fireplace of GTA Online's penthouses by the west window, the television's marble wall beside it
        foreach (var p in FirePieces(fx, Y, 0, 90, false)) f.Prop(p.arch, p.x, p.y, p.z + (p.z == 0 ? 0 : .006), 90, 60);
        f.CBox(fx - 1.27, Y, 0, fx + 1.29, Y + 1.3, .67, M_CONCRETE); f.CBox(fx - 1.27, Y, .67, fx + 1.29, Y + .32, H1, M_CONCRETE); f.CBox(fx - 1.27, Y, 1.5, fx + 1.29, Y + 1.2, 2.4, M_CONCRETE); f.CBox(fx + 1, Y, .67, fx + 1.29, Y + 1.2, 1.5, M_CONCRETE);
        f.CBox(fx - 1.1, Y + 1.05, .67, fx + 1, Y + 1.1, 1.5, M_CONCRETE);      // the pane
        f.Box("marbled", fx + 1.28, Y, 0, cx + 2.5, Y + D, H1, "NEW", true);
        f.Box("marbled", fx + .6, Y, 2.3, fx + 1.28, Y + D, H1, "N");      // the hood is narrower above: the wall goes on behind
        f.Box("veneer", fx + 1.3, Y + D, .18, cx + 2.5, Y + D + .3, .3, "NEWTB");
        f.CBox(fx + 1.3, Y + D, 0, cx + 2.5, Y + D + .3, .3, M_WOOD);
        h.Against("m25_2_prop_m52_mansiontv", 'S', Y + D, cx, 1.2);
        h.Set("m25_2_int_01_vase_01", cx - 2.1, Y + D + .15, .3);
        h.Set("m25_2_int_01_vase_009", cx - 1.8, Y + D + .15, .3);
        h.Set("m26_1_prop_m61_art_horse_01a", cx + 2.1, Y + D + .15, .3, 180);
        h.Set("m25_2_int_01_rug_01", cx, 10.9, .004);
        h.Set("m25_2_prop_m52_c_sofa_01", cx, 12.35, 0, 0, .42);
        h.Set("m25_2_int_01_l_liv_table_01", cx + .35, 10.15, .02, 0, .45);
        h.Set("m25_2_int_01_off_books_001", cx + .7, 10.4, .5, 20);
        h.Set("m25_2_prop_m52_bowl_ceramic_01", cx - .05, 9.9, .5);
        h.Set("m25_2_prop_m52_armchair_01", cx - 2.8, 9.9, .02, 75, .42);
        h.Set("m25_2_prop_m52_armchair_01", cx + 3.4, 9.7, .02, -75, .42);
        h.Set("m25_2_prop_m52_table_round_01a", cx + 3.6, 10.7, .02, 0, .6);
        h.Set("m25_2_int_01_vase_018", cx + 3.6, 10.7, .64);
        h.Set("m25_2_prop_m52_c_sideboard_02a", cx, 13.62, 0, 0, 1);
        h.Set("apa_mp_h_lit_lamptablenight_16", cx - .95, 13.62, 1);
        h.Set("apa_mp_h_lit_lamptablenight_16", cx + .95, 13.62, 1);
        h.Set("m25_2_prop_m52_vase_flowers_03", cx, 13.62, 1);
        h.Set("m25_2_prop_m52_c_floorlamp", -15.9, 12.3, 0, 0, 1);
        h.Set("m25_2_prop_m52_planter_low", -15.35, 14.65, 0, 0, .7);
        h.Set("m25_2_prop_m52_art_dog_01a", -5.1, 14.6, 0, 200, .8);
        // by the west window, a corner to read
        h.Set("apa_mp_h_stn_sofa_daybed_02", -15.3, 10.3, 0, 60, .5);
        h.Against("apa_mp_h_acc_artwalll_02", 'S', Y, -4.75 - .12, 40);
        h.Tray("slat", cx - 3.4, 8.2, cx + 3.4, 13.4, H1);
        foreach (var (x, y, on) in new[] { (-14.0, 9.3, true), (-11.2, 9.3, false), (-8.4, 9.3, true), (-14.0, 12.4, true), (-11.2, 12.4, false),
            (-8.4, 12.4, true) })
            h.Spot(x, y, H1 - .09, on, 6.5, 5);
        foreach (var (x, y) in new[] { (-15.6, 7.4), (-6.4, 7.4), (-5.4, 11), (-5.4, 14.4), (-15.8, 14.4) })
            h.Spot(x, y, H1, y > 14 || x == -6.4, 6, 4.5);
        h.Curtains('N', -16.62, -4.1, 0, H1, "linen", (-16.6, -15.8), (-10.75, -9.95), (-4.9, -4.12));
        h.Curtains('W', 7, 15.4, 0, H1, "linen", (7.05, 7.75), (14.5, 15.3));
    }

    // ---- kitchen and dining room
    static void VillaKitchen(Kit f, HouseKit h)
    {
        const double Y = 6.58, H1 = VH1, E = VHX - VT;
        // the wall of units: fridge and oven towers, worktop with hob and hood, cupboards above
        h.Cupboards('S', Y, 6.75, 9.05, 0, 2.7, .66, "veneerd", .575, true, "brass", 1.05);
        f.Box("veneerd", 6.75, Y, 2.7, 14.7, Y + .4, H1, "NEW");
        f.Box("steel", 7.94, Y + .66, .72, 9.02, Y + .675, 1.32, "NEWTB", false, f.D);
        f.Box("black", 8.02, Y + .675, .8, 8.94, Y + .69, 1.16, "N", false, f.D);
        f.Box("steel", 7.94, Y + .66, 1.36, 9.02, Y + .675, 1.86, "NEWTB", false, f.D);
        f.Box("black", 8.02, Y + .675, 1.42, 8.94, Y + .69, 1.72, "N", false, f.D);
        foreach (double q in new[] { 1.2, 1.76 })
            f.Tube("steel", new[] { (8.05, Y + .71, q), (8.91, Y + .71, q) }, .012, 6);
        h.Cupboards('S', Y, 9.05, 13.5, 0, .87, .64, "veneerd", .742, true, "brass", .5);
        f.Box("marblew", 9.05, Y, .87, 13.5, Y + .67, .92, "NEWTB");
        f.Box("marblew", 9.05, Y + .001, .92, 13.5, Y + .02, 1.55, "NT");
        h.Cupboards('S', Y, 9.05, 10.55, 1.55, 2.7, .37, "veneerd", .75, false, null);
        h.Cupboards('S', Y, 12.0, 13.5, 1.55, 2.7, .37, "veneerd", .75, false, null);
        f.Box("black", 10.65, Y, 1.75, 11.9, Y + .45, 1.85, "NEWTB");
        f.Box("steel", 10.95, Y, 1.85, 11.6, Y + .3, 2.7, "NEW");
        f.Glow("warm", new[] { (9.1, Y + .33, 1.54), (10.5, Y + .33, 1.54) }, .01);
        f.Glow("warm", new[] { (12.05, Y + .33, 1.54), (13.45, Y + .33, 1.54) }, .01);
        f.Box("black", 10.85, Y + .1, .92, 11.7, Y + .56, .928, "NEWT", false, f.D);
        foreach (var (x, y) in new[] { (11.05, .22), (11.5, .22), (11.05, .44), (11.5, .44) })
            f.Cap(f.D, "metald", Kit.Circ(x, Y + y, .085, 16), .936, true);
        h.Cupboards('S', Y, 13.5, 14.7, 0, 2.7, .66, "veneerd", .6, true, "brass", 1.05);
        h.Set("hei_heist_kit_coffeemachine_01", 9.6, Y + .33, .92, 180);
        h.Set("m25_2_int_01_vase_018", 12.4, Y + .3, .92);
        h.Set("m25_2_int_01_vase_020", 12.75, Y + .28, .92);
        h.Set("prop_kettle", 13.1, Y + .32, .92, 200);
        // island with a sink, stools on the sea side
        f.Box("ribd", 8.3, 8.75, 0, 13.2, 9.45, .87, "SNEW", true);
        f.Box("marblew", 8.2, 8.65, .87, 13.3, 9.95, .93, "SNEWTB");
        f.CBox(8.2, 8.65, .87, 13.3, 9.95, .93);
        f.Box("steel", 9.1, 8.85, .931, 9.8, 9.27, .937, "T", false, f.D);
        f.Box("black", 9.14, 8.89, .934, 9.76, 9.23, .944, "T", false, f.D);
        h.Tap(9.45, 9.35, .93, 0, -1);
        h.Set("apa_mp_h_acc_fruitbowl_01", 11.4, 9.3, .93, 90);
        h.Set("m25_2_prop_m52_vase_05", 12.7, 9.2, .93);
        foreach (double u in new[] { 9.0, 10.2, 11.4, 12.6 })
            h.Set("apa_mp_h_yacht_barstool_01", u, 10.28, 0, 0, .8);
        foreach (double u in new[] { 9.1, 10.75, 12.4 }) h.Hang("m25_2_int_01_kit_pendant_001", u, 9.3, H1);
        // dining table for ten
        const double tx = 10.6, ty = 13.1;
        h.Set("m25_2_int_01_l_din_table", tx, ty, 0, 90, .8);
        for (int i = 0; i < 4; i++)
        {
            double x = tx - 1.8 + i * 1.2;
            h.Set("m25_2_prop_m52_diningchair_01a", x, ty - .72, 0, 180, .45);
            h.Set("m25_2_prop_m52_diningchair_01a", x, ty + .72, 0, 0, .45);
        }
        h.Set("m25_2_prop_m52_diningchair_01a", tx - 2.75, ty, 0, 90, .45);
        h.Set("m25_2_prop_m52_diningchair_01a", tx + 2.75, ty, 0, -90, .45);
        h.Set("m25_2_prop_m52_vase_flowers_01", tx, ty, .82);
        foreach (double u in new[] { -1.2, 1.2 })
            h.Set("m25_2_int_01_vase_007", tx + u, ty, .82);
        foreach (double u in new[] { -1.3, 1.3 }) h.Hang("m25_2_int_01_l_din_ceil_lamp", tx + u, ty, H1);
        h.Against("m25_2_prop_m52_sideboard_01a", 'E', E, 10.4, 0, .95);
        h.Against("ex_mp_h_acc_artwallm_04", 'E', E, 10.4, 1.6);
        h.Set("m25_2_int_01_vase_009", E - .28, 9.3, .95);
        h.Set("m25_2_int_01_vase_011", E - .28, 11.5, .95);
        h.Set("apa_mp_h_acc_drink_tray_02", E - .3, 10.4, .95);
        h.Set("m25_2_prop_m52_planter_02_mid", 5.75, 14.75, 0, 0, .7);
        foreach (var (x, y, on) in new[] { (8.0, 7.9, false), (10.8, 7.9, true), (13.6, 7.9, false), (15.7, 7.9, true), (5.8, 8.2, true),
            (5.8, 12, false), (9.3, 13.1, true), (11.9, 13.1, true), (15.4, 13.1, false), (10.75, 9.3, true) })
            h.Spot(x, y, H1, on, 6, 5);
        h.Curtains('N', 4.1, 16.62, 0, H1, "linen", (4.12, 4.9), (9.95, 10.75), (15.8, 16.6));
        h.Curtains('E', 13, 15.4, 0, H1, "linen", (13.05, 13.55));
    }

    // ---- the bar between hall and living room
    static void VillaBar(Kit f, HouseKit h)
    {
        const double W = -8.82, S = VT, H1 = VH1;
        // back bar: cupboards, lit shelves with bottles
        h.Cupboards('W', W, 1.3, 5.1, 0, .92, .45, "veneerd", .6, true, "brass", .55);
        f.Box("marbled", W, 1.27, .92, W + .48, 5.13, .97, "ENSTB");
        f.Box("glass_bronze", W + .002, 1.3, .97, W + .008, 5.1, 2.6, "E");
        foreach (double q in new[] { 1.35, 1.78, 2.21 })
        {
            f.Box("veneerd", W + .01, 1.3, q, W + .3, 5.1, q + .035, "ENSTB");
            f.Glow("amber", new[] { (W + .03, 1.32, q - .012), (W + .03, 5.08, q - .012) }, .008);
        }
        string[] b = { "prop_wine_red", "prop_wine_white", "prop_bottle_brandy", "prop_cs_whiskey_bottle", "prop_tequila_bottle", "prop_wine_red",
            "prop_champ_01b" };
        int n = 0;
        foreach (double q in new[] { .97, 1.385, 1.815, 2.245 })
            for (double y = 1.5; y < 5; y += .235)
            {
                n++;
                if (q > .97 && n % 5 == 4 || q < 1 && n % 3 != 0)
                    continue;
                h.Set(b[(n * 5 + n / 7) % b.Length], W + (q < 1 ? .2 : .15) + n % 3 * .012, y, q, n * 40, 0, 40);
            }
        // the counter with its foot rail, stools
        f.Box("ribd", -7.3, 1.5, 0, -6.85, 4.9, 1.02, "SNEW", true);
        f.Box("marbled", -7.4, 1.4, 1.02, -6.7, 5, 1.08, "SNEWTB");
        f.CBox(-7.4, 1.4, 1.02, -6.7, 5, 1.08);
        f.Tube("brass", new[] { (-6.74, 1.5, .2), (-6.74, 4.9, .2) }, .02, 6);
        f.Glow("amber", new[] { (-6.83, 1.5, 1.0), (-6.83, 4.9, 1) }, .01);
        foreach (double y in new[] { 1.95, 2.8, 3.65, 4.5 })
            h.Set("apa_mp_h_yacht_barstool_01", -6.3, y, 0, -90, .8);
        h.Set("prop_wine_glass", -7.0, 2.6, 1.08);
        h.Set("prop_wine_glass", -6.95, 2.8, 1.08);
        h.Set("apa_mp_h_acc_drink_tray_02", -7.05, 4.4, 1.08);
        h.Set("ex_office_swag_booze_cigs", -7.05, 1.85, 1.08, 90);
        foreach (double y in new[] { 2.1, 3.2, 4.3 }) h.Hang("m25_2_int_01_kit_pendant_001", -7.05, y, H1);
        // a corner with two chairs, the globe
        h.Set("m25_2_prop_m52_armchair_02", -4.8, 1.3, 0, -45, .42);
        h.Set("m25_2_prop_m52_table_round_01a", -5.75, 1.0, 0, 0, .6);
        h.Set("m25_2_int_01_globe_bar", -4.65, 5.4, 0, -90, .9);
        h.Set("m25_2_prop_m52_art_plant_11a", -8.5, .75, 0, 0, .4);
        h.Set("prop_wine_red", -5.75, 1.0, .62);
        h.Spot(-7.9, 2.1, H1, true, 5.5, 8);
        h.Spot(-7.9, 4.3, H1, true, 5.5, 8);
        h.Spot(-5.3, 1.6, H1, true, 6, 7);
        h.Spot(-5.3, 4.6, H1, true, 6, 7);
        h.Curtains('S', -8.78, -4.4, 0, H1, "linend", (-8.76, -8.1), (-5.0, -4.42));
    }

    // ---- cinema: a screen on the south wall, two rows of sofas, the second on a step
    static void VillaCinema(Kit f, HouseKit h)
    {
        const double W = -16.65, E = -8.98, S = VT, N = 6.42, H1 = VH1, cx = -11.9;
        var film = new Mat { Tpl = "kem", Tex = new() { ["DiffuseSampler"] = "isn_villa_film" } };
        Mats["villafilm"] = film;
        f.Box("black", W, S, 0, E, S + .05, H1, "N");
        f.Box("black", cx - 2.95, S + .05, .72, cx + 2.95, S + .11, 3.18, "NEWTB");
        f.Pic(f.M, "villafilm", cx + 2.85, S + .118, .8, -5.7, 0, 0, 0, 0, 2.3, 0, 0, 1, 1, CLit);
        f.Glow("violet", new[] { (cx - 3, S + .07, .66), (cx + 3, S + .07, .66) }, .015);
        // the step: 60 cm with a stair on its west side
        f.Box("carpetd", cx - 2.95, 3.94, 0, E, N, .6, "SWT", true, null, "carpetd");
        f.Box("carpetd", cx - 3.35, 3.94, 0, cx - 2.95, 5.05, .4, "SNWT", true);
        f.Box("carpetd", cx - 3.75, 3.94, 0, cx - 3.35, 5.05, .2, "SNWT", true);
        f.Glow("violet", new[] { (cx - 2.94, 5.06, .61), (cx - 2.94, N, .61) }, .008);
        f.Glow("violet", new[] { (cx - 2.95, 3.93, .61), (E, 3.93, .61) }, .008);
        h.Set("m25_2_int_01_cine_sofas", cx, 4.5, 0, 0);
        f.CBox(cx - 2.7, 3.06, 0, cx + 2.7, 3.86, .42, M_PLASTER);
        f.CBox(cx - 2.7, 5.14, .6, cx + 2.7, 5.93, 1.02, M_PLASTER);
        // everything dark but the screen: charcoal lining, padded walls with their light, stars on the ceiling
        f.Box("plaster_char", W, S + .05, 0, W + .02, N, H1, "E");
        f.Cap(f.M, "plaster_char", Kit.Rec(W, S, E, N), H1 - .01, false);        foreach (double y in new[] { 1.6, 3.4, 5.2 })
            foreach (int s in new[] { -1, 1 })
            {
                double x = s < 0 ? W : E;
                if (s < 0 && y > 5)
                    continue;
                f.Box("lineng", s < 0 ? x : x - .06, y - .7, 1, s < 0 ? x + .06 : x, y + .7, 2.9, "SNEWTB");
                f.Glow("violet", new[] { (s < 0 ? x + .03 : x - .03, y - .7, .97), (s < 0 ? x + .03 : x - .03, y + .7, .97) }, .012);
            }
        var r = new Random(7);
        for (int i = 0; i < 70; i++)
            f.Cap(f.D, "lit_cool", Kit.Circ(W + .4 + r.NextDouble() * 6.8, 1 + r.NextDouble() * 5, .008 + r.NextDouble() * .008, 6), H1 - .016,
                false);
        f.InLamp(cx, 1.6, 2, 6.5, 6, "cool");
        f.InLamp(cx, 4.2, 3.2, 6, 2.5, "violet");
        h.Spot(-15.5, 5.5, H1, true, 4.5, 3);
        h.Set("m25_2_prop_m52_plant_tall_01a", -16.1, 1.0, 0, 0, .5);
    }

    // ---- guest WC, pantry and the way to the garage
    static void VillaService(Kit f, HouseKit h)
    {
        const double S = VT, H1 = VH1, E = VHX - VT;
        h.Against("m25_2_int_01_basin_003", 'N', 3.22, 5.6, 0, .9);
        h.Mirror('N', 3.22 - .135, 5.0, 6.2, 1.3, 1.9);
        h.Against("prop_toilet_01", 'E', 7.3, 1.2, 0, .45);
        f.Box("marblew", 7.3, .6, 0, 7.42, 1.8, 1.15, "WSNT");
        h.Against("prop_towel_rail_01", 'E', 7.42, 2.5, 1.15);
        h.Spot(5.6, 1.6, H1, true, 5, 5);
        // pantry: worktop on the south wall, fridges on the east one, open shelves
        h.Cupboards('S', 3.38, 4.1, 6.5, 0, .87, .6, "veneer", .6, true, "steel", .5);
        f.Box("veneer", 4.08, 3.38, .87, 6.52, 4, .91, "NEWT");
        foreach (double q in new[] { 1.4, 1.8, 2.2 })
            f.Box("veneer", 4.08, 3.38, q, 6.5, 3.7, q + .03, "NEWTB");
        string[] jar = { "m25_2_int_01_vase_018", "m25_2_int_01_vase_020", "prop_wine_red", "m25_2_int_01_vase_033", "prop_wine_white",
            "m25_2_int_01_vase_033" };
        int n = 0;
        foreach (double q in new[] { 1.43, 1.83, 2.23 })
            for (double x = 4.35; x < 6.4; x += .29)
            {
                n++;
                if (n % 6 != 5)
                    h.Set(jar[n * 7 % 6], x, 3.54, q, n * 30, 0, 30);
            }
        h.Set("prop_micro_02", 4.6, 3.7, .91, 180);
        h.Set("hei_heist_kit_coffeemachine_01", 5.5, 3.7, .91, 180);
        h.Against("prop_fridge_01", 'E', 7.42, 4.4, 0, 2);
        h.Cupboards('E', 7.42, 5.05, 6.4, 0, 2.6, .6, "veneer", .67, true, "steel", 1.05);
        h.Spot(5.6, 5, H1, true, 5, 5);
        // garage way: the door to the garage (its stairs), bench, hooks, clubs
        const double gy = 1.75;
        f.Box("metald", E - .03, gy - .6, 0, E, gy + .6, 2.35, "WSNT");
        foreach (var (a, b, c, d) in new[] { (-.7, 0.0, -.6, 2.45), (.6, 0, .7, 2.45), (-.6, 2.35, .6, 2.45) })
            f.Box("black", E - .05, gy + a, b, E, gy + c, d, "WSNTB");
        f.Tube("steel", new[] { (E - .03, gy - .45, 1.0), (E - .09, gy - .45, 1), (E - .09, gy - .25, 1) }, .012, 6);
        f.Glow("cyan", new[] { (E - .03, gy - .6, 2.5), (E - .03, gy + .6, 2.5) }, .012);
        h.Against("m25_2_prop_m52_c_bench_02", 'E', E, 4.3, 0, .45);
        h.Against("prop_coathook_01", 'E', E, 4.0, 1.65);
        h.Against("prop_coathook_01", 'E', E, 4.6, 1.65);
        h.Set("prop_golf_bag_01b", 14.6, .85, 0, 160, .8);
        h.Cupboards('W', 14.18, 4.2, 6, 0, 2.4, .42, "veneer", .6, true, "black", 1.05);
        h.Spot(15.4, 1.8, H1, true, 5.5, 5);
        h.Spot(15.4, 4.9, H1, true, 5.5, 5);
    }

    // ---- gym: machines facing the window, a mirror wall
    static void VillaGym(Kit f, HouseKit h)
    {
        const double W = 7.58, N = 6.42, S = VT, H1 = VH1; h.Mirror('N', N, 8.1, 13.6, .25, 2.6);
        h.Set("apa_p_apdlc_treadmill_s", 8.75, 1.65, 0, 0, .3);
        h.Set("apa_p_apdlc_treadmill_s", 10.35, 1.65, 0, 0, .3);
        h.Set("prop_exer_bike_01", 11.9, 1.4, 0, 180, .9);
        f.Box("black", 8.1, 3.9, 0, 11.6, 6.1, .015, "SNEWT");
        h.Set("m25_2_prop_m52_gymbench_01a", 9.35, 5.0, .015, 180, .5);
        h.Set("prop_muscle_bench_01", 11.05, 5.0, .015, 20, .4);
        h.Against("prop_weight_rack_01", 'W', W, 4.95, .55, .7);
        // wall bars, mats, a bench with towels by the door
        for (int i = 0; i < 9; i++)
            f.Tube("oak", new[] { (12.35, N - .14, .3 + i * .25), (13.45, N - .14, .3 + i * .25) }, .02, 6, f.M);
        foreach (double x in new[] { 12.35, 13.45 })
            f.Box("veneerd", x - .025, N - .18, 0, x + .025, N - .025, 2.5, "SEWT", true);
        f.Box("linenb", 12.3, 4.2, 0, 13.6, 6, .03, "SNEWT");
        h.Set("m25_2_int_01_pool_towels", 13.7, 1.25, 0, 0, .8);
        foreach (var (x, y) in new[] { (9.4, 1.8), (12.6, 1.8), (9.4, 4.8), (12.6, 4.8) })
            h.Spot(x, y, H1, x + y < 12 || x + y > 17, 7, 6, "cool");
        foreach (double y in new[] { 1.1, 3.3, 5.5 })
            f.Box("lit_cool", 8.2, y - .02, H1 - .012, 13.5, y + .02, H1 - .002, "SNEWB");
    }

    // ---- first floor lounge: pool table, television corner, the balcony
    static void VillaLounge(Kit f, HouseKit h)
    {
        const double F2 = VF2, H2 = VH2, E = 9.52, S = 7.08;
        h.Set("prop_pooltable_3b", -.6, 11.9, F2, 0, .85);
        foreach (double u in new[] { -.8, .8 })
            h.Hang("m25_2_int_01_kit_pendant_002", -.6, 11.9 + u, H2);
        f.InLamp(-.6, 11.9, H2 - 1.5, 5, 5);
        f.Box("veneerd", -3.92, 10.6, F2 + .8, -3.86, 11.6, F2 + 1.9, "ENSTB");
        for (int i = 0; i < 6; i++)
            f.Tube(i % 2 == 0 ? "oak" : "oakd", new[] { (-3.83, 10.7 + i * .16, F2 + .3), (-3.83, 10.7 + i * .16, F2 + 1.75) }, .012, 5);
        h.Against("apa_mp_h_acc_artwalll_01", 'W', -3.92, 13.6, F2 + .7);
        h.Set("m25_2_prop_m52_armchair_01", -3.2, 14.6, F2, 45, .42);   // watching the pool table
        h.Set("m25_2_int_01_rug_014", 6.6, 12.0, F2 + .004, 90);
        h.Set("m25_2_prop_m52_l_sofa_01", 4.75, 12.2, F2, 90, .42);
        h.Set("m25_2_int_01_l_liv_table_01", 6.95, 12.4, F2 + .02, 0, .45);
        h.Set("m25_2_int_01_off_books_001", 6.7, 12.7, F2 + .5, 200);
        h.Against("m25_2_prop_m52_sideboard_01a", 'E', E, 12.2, F2, .95);
        h.Against("m25_2_prop_m52_mansiontv", 'E', E, 12.2, F2 + 1.1);
        h.Set("m25_2_prop_m52_r_floorlamp", 4.35, 9.35, F2, 0, 1);
        h.Set("m25_2_prop_m52_plant_tall_01a", 8.85, 14.85, F2, 40, .5);
        h.Set("m25_2_prop_m52_armchair_02", 7.0, 14.6, F2 + .02, 0, .42);
        h.Bookcase('S', S, 7.0, 9.3, F2, 2.5, "veneerd", 5);
        h.Tray("slat", 3.6, 9.6, 8.8, 14.8, H2);
        foreach (var (x, y, on) in new[] { (4.6, 10.6, true), (7.8, 10.6, false), (4.6, 13.8, false), (7.8, 13.8, true) })
            h.Spot(x, y, H2 - .09, on, 6.5, 5);
        foreach (var (x, y, on) in new[] { (3.1, 8.2, true), (6.2, 8.2, true), (-1, 8.2, false), (-3, 9.4, true), (-3, 14.2, false),
            (1.6, 14.4, true) })
            h.Spot(x, y, H2, on, 6, 5);
        h.Curtains('N', -3.88, 9.48, F2, H2, "linen", (-3.86, -3.3), (3.5, 4.4), (8.7, 9.4));
    }

    // ---- office over the garage side: desk with its back to the window, books, a sofa
    static void VillaOffice(Kit f, HouseKit h)
    {
        const double F2 = VF2, H2 = VH2, W = 4.08, E = 11.02, S = VT; double dx = 7.8, dy = 3.0;
        h.Set("apa_mp_h_acc_rugwooll_04", dx, 3.9, F2 + .003, 90);
        h.Set("m25_2_prop_m52_desk_01a", dx, dy, F2 + .012, 0, .8);
        h.Set("ex_prop_offchair_exec_01", dx, dy - .95, F2, 180, .5);      // the hands reach the keyboard from here
        double t = F2 + .83;
        h.Set("sf_prop_sf_monitor_b_02a", dx + .1, dy + .25, t, 0);
        h.Set("prop_keyboard_01a", dx, dy - .3, t, 0);
        h.Set("prop_mouse_01", dx + .5, dy - .3, t, 0);
        h.Set("apa_mp_h_lit_lamptable_21", dx - 1.06, dy + .2, t);
        h.Set("m26_1_prop_m61_art_horse_01a", dx + 1.05, dy + .2, t, 180);
        h.Set("m25_2_int_01_off_books_001", dx - .56, dy - .18, t, 180);
        foreach (double u in new[] { -.75, .75 })
            h.Set("m25_2_prop_m52_armchair_02", dx + u, dy + 1.6, F2 + .03, u * 14, .42);
        h.Bookcase('E', E, .5, 6.7, F2, 2.9, "veneerd", 11);
        h.Against("ex_mp_h_off_sofa_01", 'W', W, 3.0, F2, .42);
        h.Against("ex_mp_h_acc_artwallm_03", 'W', W, 2.2, F2 + 1.35);
        h.Against("ex_mp_h_acc_artwallm_04", 'W', W, 3.8, F2 + 1.35);
        h.Set("m25_2_prop_m52_table_round_01a", 4.6, 5.0, F2, 0, .6);
        h.Set("m25_2_int_01_vase_018", 4.6, 5.0, F2 + .62);
        h.Set("m25_2_prop_m52_plant_tall_01a", 4.75, .95, F2, 0, .5);
        h.Set("m25_2_prop_m52_l_floorlamp", 4.6, 5.85, F2, 90, 1);
        h.Hang("m25_2_int_01_l_off_pendant", dx, dy, H2);
        f.InLamp(dx, dy, H2 - 1, 6.5, 6);
        foreach (var (x, y, on) in new[] { (5.4, 1.6, false), (5.4, 5.2, true), (9.9, 1.6, false), (9.9, 5.2, true) })
            h.Spot(x, y, H2, on, 6, 5);
        h.Curtains('S', 4.12, 10.6, F2, H2, "linend", (4.3, 5.1), (10.1, 10.6));
    }

    // ---- master suite: bedroom to the sea, dressing room, bathroom
    static void VillaMaster(Kit f, HouseKit h)
    {
        const double F2 = VF2, H2 = VH2, W = -16.65, E = -4.08, S = 7.08, bx = -11.6;
        f.Box("rib", bx - 2.9, S, F2, bx + 2.9, S + .05, H2, "NEW");
        f.Glow("warm", new[] { (bx - 2.93, S + .03, F2 + .02), (bx - 2.93, S + .03, H2 - .02) }, .014);
        f.Glow("warm", new[] { (bx + 2.93, S + .03, F2 + .02), (bx + 2.93, S + .03, H2 - .02) }, .014);
        h.Set("m25_2_int_01_rug_01", bx, 10.2, F2 + .004);
        h.Against("ex_mp_h_acc_artwallm_03", 'S', S, -7.45, F2 + 1.2);
        h.Against("m25_2_int_01_main_bed_01", 'S', S + .05, bx, F2, .55);
        h.Set("m25_2_prop_m52_c_bench_01", bx, 10.35, F2 + .02, 180, .45);
        foreach (double u in new[] { -1.85, 1.85 })
        {
            h.Hang("m25_2_int_01_l_mb_pendant_02", bx + u, S + .45, H2 - .6);
            f.Tube("black", new[] { (bx + u, S + .45, H2 - .59), (bx + u, S + .45, H2) }, .008, 5);
        }
        // sitting corner at the west window, television and drawers on the east wall
        h.Set("m25_2_prop_m52_rug_round_01b", -14.6, 13.6, F2 + .006);
        h.Set("m25_2_prop_m52_armchair_01", -15.6, 13.4, F2 + .01, 80, .42);
        h.Set("m25_2_prop_m52_armchair_01", -13.7, 14.3, F2 + .01, -60, .42);
        h.Set("m25_2_prop_m52_table_round_01a", -14.8, 14.4, F2 + .01, 0, .6);
        h.Set("m25_2_int_01_vase_018", -14.8, 14.4, F2 + .63);
        h.Set("m25_2_prop_m52_c_floorlamp", -16.1, 15.0, F2, 0, 1);
        h.Against("m25_2_prop_m52_sideboard_01a", 'E', E, 11.6, F2, .95);
        h.Against("m25_2_prop_m52_mansiontv", 'E', E, 11.6, F2 + 1.15);
        h.Set("m25_2_int_01_vase_01", -4.35, 10.3, F2 + .95);
        h.Set("m25_2_int_01_vase_009", -4.35, 12.9, F2 + .95);
        h.Set("m25_2_prop_m52_plant_tall_01a", -4.75, 15.0, F2, 0, .5);
        h.Tray("slat", bx - 3.2, 8.2, bx + 3.2, 12.6, H2);
        foreach (var (x, y, on) in new[] { (-14.0, 9.2, true), (-9.2, 9.2, true), (-14.0, 11.8, false), (-9.2, 11.8, true) })
            h.Spot(x, y, H2 - .09, on, 6.5, 4.5);
        foreach (var (x, y, on) in new[] { (-5.4, 8.2, true), (-6, 14, true), (-15.4, 14.2, true), (-10.8, 14.2, false) })
            h.Spot(x, y, H2, on, 6, 4.5);
        h.Curtains('N', W + .03, E - .03, F2, H2, "linen", (W + .05, -15.7), (-10.45, -9.75), (-7.45, -6.7), (-4.85, E - .05));
        h.Curtains('W', 8.1, 15.4, F2, H2, "linen", (8.15, 8.85), (14.4, 15.1));
        // dressing room: the open wardrobe on three sides, an island for watches
        const double wx = -6.775, wy = 2.95;
        h.Set("m25_2_int_01_c_gb_wardrobe_01", wx, wy, F2, 90);
        f.CBox(wx - 2.58, wy - 2.58, F2, wx - 1.85, wy + 2.58, F2 + 2.6, M_WOOD);
        f.CBox(wx + 1.85, wy - 2.58, F2, wx + 2.58, wy + 2.58, F2 + 2.6, M_WOOD);
        f.CBox(wx - 1.85, wy - 2.58, F2, wx + 1.85, wy - 1.8, F2 + 2.6, M_WOOD);
        h.Set("m25_2_int_01_mb_wad_table_01", wx, 3.6, F2, 0, .9);
        h.Set("ex_office_swag_jewelwatch", wx, 3.2, F2 + .92, 90);
        h.Set("ex_office_swag_jewelwatch2", wx, 4.0, F2 + .92, 90);
        foreach (double y in new[] { 2.2, 4.6 })
            h.Spot(wx, y, H2, true, 6, 9);
        h.Spot(-6.8, 6.2, H2, false);
        // bathroom: two basins, a bath under the window, a walk-in shower, the WC behind a low wall
        const double BE = -9.63, BN = 6.92;
        h.Against("m25_2_int_01_basin_01", 'E', BE, 2.4, F2, .9);
        h.Mirror('E', BE - .135, 1.4, 3.4, F2 + 1.3, F2 + 1.9);
        f.Box("marblew", -15.4, .75, F2, -12.6, 2.25, F2 + .06, "SNEWT", true);
        h.Set("apa_mp_h_bathtub_01", -14.0, 1.5, F2 + .06, 90, .55);
        h.Set("apa_mp_h_yacht_stool_01", -12.0, 1.3, F2, 0, .5);
        h.Against("prop_towel_rail_01", 'W', W, 3.2, F2 + 1.1);
        f.Box("marblew", W, 4.4, F2, -14.2, BN, F2 + .05, "SET", true);
        h.Glass(W, 4.4, -15.3, 4.4, F2 + .05, F2 + 2.4);
        h.Glass(-14.2, 4.4, -14.2, BN, F2 + .05, F2 + 2.4);
        h.Against("m25_2_int_01_shower_001", 'W', W, 5.7, F2 + .05);
        f.Box("black", W + .3, 5.6, F2 + .052, W + .4, 5.8, F2 + .062, "T", false, f.D);
        h.Against("prop_toilet_01", 'N', BN, -12.0, F2, .45);
        f.Box("marblew", -11.35, 5.7, F2, -11.2, BN, F2 + 1.3, "SEWT", true);
        f.Box("marblew", -12.8, 5.7, F2, -12.65, BN, F2 + 1.3, "SEWT", true);
        h.Set("m25_2_prop_m52_art_plant_12a", -13.4, 6.4, F2, 0, .4);
        foreach (var (x, y, on) in new[] { (-10.6, 2.4, true), (-14, 1.6, true), (-15.4, 5.6, true), (-12, 5.4, false), (-12.4, 3.6, false) })
            h.Spot(x, y, H2, on, 5.5, 5, "cool");
    }

    // ---- second bedroom and its bathroom
    static void VillaSecond(Kit f, HouseKit h)
    {
        const double F2 = VF2, H2 = VH2, W = 9.68, E = 16.65, N = VD - VT, by = 12.2;
        h.Set("m25_2_int_01_rug_004", 12.6, by, F2 + .004);
        h.Against("ex_mp_h_acc_artwallm_02", 'S', 7.08, 10.95, F2 + 1.2);
        h.Against("m25_2_int_01_c_gr_bed", 'W', W, by, F2, .55);
        h.Set("m25_2_prop_m52_c_bench_02", 12.95, by, F2 + .02, 90, .45);
        h.Set("m25_2_prop_m52_armchair_01", 15.8, 14.5, F2, -50, .42);
        h.Set("m25_2_prop_m52_table_round_01a", 16.2, 13.5, F2, 0, .6);
        h.Set("m25_2_prop_m52_vase_05", 16.2, 13.5, F2 + .62);
        h.Set("m25_2_prop_m52_c_floorlamp", 16.1, 9.3 - .35, F2, 0, 1);
        h.Cupboards('S', 7.08, 13.75, 16.6, F2, F2 + 2.7, .62, "veneer", .57, true, "black", F2 + 1.05);
        h.Against("m25_2_int_01_console_02", 'E', E, 11.6, F2, .9);
        h.Set("apa_mp_h_lit_lamptable_21", 16.35, 11.0, F2 + .9);
        foreach (var (x, y, on) in new[] { (11.2, 9, true), (14.8, 9, true), (11.2, 14.4, true), (14.8, 14.4, false), (13.2, 12.2, false) })
            h.Spot(x, y, H2, on, 6.5, 4.5);
        h.Curtains('N', 9.72, 16.62, F2, H2, "linen", (9.74, 10.4), (16.0, 16.6));
        h.Curtains('E', 8.9, 15.4, F2, H2, "linen", (8.95, 9.6), (14.5, 15.2));
        const double BW = 11.18, BN = 6.92;
        h.Against("m25_2_int_01_basin_01", 'W', BW, 3.0, F2, .9);
        h.Mirror('W', BW + .135, 2.0, 4.0, F2 + 1.3, F2 + 1.9);
        h.Set("apa_mp_h_bathtub_01", 13.9, .95, F2, 90, .55);
        h.Set("apa_mp_h_yacht_stool_01", 12.35, 1.0, F2, 0, .5);
        h.Against("prop_toilet_01", 'E', E, 2.6, F2, .45);
        h.Against("prop_towel_rail_01", 'E', E, 3.6, F2 + 1.1);
        f.Box("marblew", 14.6, 4.6, F2, E, BN, F2 + .05, "SWT", true);
        h.Glass(14.6, BN, 14.6, 4.6, F2 + .05, F2 + 2.4);
        h.Glass(14.6, 4.6, 15.6, 4.6, F2 + .05, F2 + 2.4);
        h.Against("m25_2_int_01_shower_002", 'E', E, 5.8, F2 + .05);
        h.Set("m25_2_prop_m52_art_plant_11a", 11.6, .8, F2, 0, .4);
        foreach (var (x, y, on) in new[] { (12.2, 3, true), (14.6, 1.6, false), (12.8, 5.8, false), (15.6, 5.8, true) })
            h.Spot(x, y, H2, on, 6, 5, "cool");
    }

    // ---- forecourt, terrace, pool and the way to the shore
    static void VillaOutside(Kit k, double z)
    {
        const double X = VHX, D = VD, PX = 9, P0 = 21.5, P1 = 31;
        var fc = PolyG(new[] { k.W(-X - 1, -15.5), k.W(X + 13, -15.5), k.W(X + 13, 1), k.W(-X - 1, 1) }).Difference(RoadArea);
        Pave(fc, "pavel", .1, true, Flat_(z - .04));
        foreach (double u in new[] { -15.0, -9, 9.5 })
        {
            var w = k.W(u, -8); Plant("prop_palm_sm_01d", w.x, w.y, z - .1, u * 30, 320);
            k.Ring("travertine", Kit.Circ(u, -8, 1.2, 20), .15, -.1, .4, true);
            k.Cap(k.M, "soil", Kit.Circ(u, -8, 1.1, 20), .3, true);
        }
        k.Box("travertine", -X - 1, -15.4, -1, -5, -15, 2.1, "SNEWT", true);
        k.Box("travertine", 6, -15.4, -1, X + 13, -15, 2.1, "SNEWT", true);
        foreach (double u in new[] { -5.0, 6 })
        {
            k.Box("travertine", u - .4, -15.7, -1, u + .4, -14.8, 2.6, "SNEWT", true);
            k.Box("neon_warm", u - .3, -15.6, 2.6, u + .3, -14.9, 2.95, "SNEWT");
            k.Lamp(u, -15.2, 3.2, 8, 5);
        }
        var tr = PolyG(new[] { k.W(-X - 1, D), k.W(X + 6, D), k.W(X + 6, 35), k.W(-X - 1, 35) });
        var ph = PolyG(new[] { k.W(-PX - .4, P0 - .4), k.W(PX + .4, P0 - .4), k.W(PX + .4, P1 + .4), k.W(-PX - .4, P1 + .4) });
        Pave(tr.Difference(ph), "travertine", .1, true, Flat_(z - .04));
        Rim(tr, "travertine", Flat_(z - 1.54), 3, "quay", 900, true);
        Pool(k, 0, (P0 + P1) / 2, PX * 2, P1 - P0, -.04, true, .15, 1.9);
        var a = k.W(-PX, P0); var b = k.W(PX, P1);
        PoolWorld = (WX + Math.Min(a.x, b.x), WY + Math.Min(a.y, b.y), WX + Math.Max(a.x, b.x), WY + Math.Max(a.y, b.y), z - .1);
        k.Rail(new[] { (-X - .8, D + 3.2), (-X - .8, 34.8), (-2.2, 34.8) }, -.04, 1.05, "glass", "steel");
        k.Rail(new[] { (2.2, 34.8), (X + 5.8, 34.8), (X + 5.8, D + 1) }, -.04, 1.05, "glass", "steel");
        for (int i = 0; i < 4; i++)
        {
            k.Prop("prop_patio_lounger1", 11.2, 22.6 + i * 2.2, -.04, -90, 120);
            if (i % 2 == 0) k.Prop("islaneon_cabana", -13, 24 + i * 3, -.04, 90, 260);
        }
        k.Prop("m25_2_prop_m52_sofa_corner_01a", 19.4, 20.1, -.04, 0, 120);
        k.Prop("m25_2_prop_m52_table_square_01a", 20.2, 18.6, -.04, 0, 120);
        k.Prop("m25_2_prop_m52_table_round_01a", -10, 19.6, -.04, 0, 120);
        foreach (double u in new[] { -11.4, -8.6 })
            k.Prop("m25_2_prop_m52_sofa_small_01a", u, 19.6, -.04, u < -10 ? 90 : -90, 120);
        foreach (double u in new[] { -5.0, 5 }) k.Lamp(u, 26, -.8, 12, 6, "cyan");
        foreach (double u in new[] { -12.0, 0, 12 }) k.Lamp(u, D + 1.4, 3.3, 9, 5);
        foreach (double u in new[] { -16.0, 21 })
        {
            var w = k.W(u, 33);
            Plant("prop_palm_sm_01d", w.x, w.y, z - .1, u * 20, 320);
        }
    }

    // ================================================================ the garage under the hills
    // seven bays under spotlights round a turntable, a lounge in the free corner. The slots are Gori's SL_VILLA: do not move the bays
    static void BuildGarageRoom()
    {
        var k = new Kit("villa_garage", GIX - WX, GIY - WY, GZ, 0, 150, 60) { GroundAt = double.NaN };
        var h = new HouseKit(k);
        const double X = 15, Y = 11, H = 6; CollKey = (99, 99);
        k.Cap(k.M, "microg", Kit.Rec(-X, -Y, X, Y), 0, true);
        k.Cap(k.M, "microd", Kit.Rec(-X, -Y, X, Y), H, false);
        foreach (var (a, b, c, d, m) in new[] { (-X, Y, X, Y, "ribd"), (X, -Y, -X, -Y, "ribd"), (-X, -Y, -X, Y, "microd"), (X, Y, X, -Y, "brickd") })
            k.Wall(m, a, b, c, d, 0, H);
        k.CBox(-X - 1, -Y - 1, -1, X + 1, Y + 1, 0); k.CBox(-X - 1, -Y - 1, H, X + 1, Y + 1, H + 1);
        k.CBox(-X - 1, -Y - 1, 0, X + 1, -Y, H);
        k.CBox(-X - 1, Y, 0, X + 1, Y + 1, H);
        k.CBox(-X - 1, -Y, 0, -X, Y, H);
        k.CBox(X, -Y, 0, X + 1, Y, H);
        // the bays: a paved slab with a neon outline, a light box and a timber panel behind
        double[] bays = { -10.5, -3.5, 3.5, 10.5 };
        foreach (int s in new[] { 1, -1 }) foreach (double u in bays)
            {
                if (s < 0 && u < -10) continue; double y0 = s * 4.4, y1 = s * 10.4, ym = s * 7.4;
                k.Box("pavel", u - 1.9, Math.Min(y0, y1), 0, u + 1.9, Math.Max(y0, y1), .02, "SNEWT");
                k.Glow(s > 0 ? "cyan" : "pink", new[] { (u - 1.9, y0, .03), (u - 1.9, y1, .03), (u + 1.9, y1, .03), (u + 1.9, y0, .03),
                    (u - 1.9, y0, .03) }, .025);
                k.Box("metald", u - 1.5, ym - 2.6, H - .5, u + 1.5, ym + 2.6, H - .35, "SNEWTB");
                k.Box("lit_cool", u - 1.3, ym - 2.4, H - .52, u + 1.3, ym + 2.4, H - .501, "BSNEW");
                foreach (double e in new[] { -1.4, 1.4 })
                    foreach (double g in new[] { -2.4, 2.4 })
                        k.Tube("black", new[] { (u + e, ym + g, H - .35), (u + e, ym + g, H) }, .012, 5);
                k.InLamp(u, ym, H - .8, 9, 9, "cool", true);
                k.Box("veneerd", u - 1.9, s > 0 ? Y - .12 : -Y, .2, u + 1.9, s > 0 ? Y : -Y + .12, 3.4, "SNEWTB");
            }
        foreach (double u in new[] { -14.0, -7, 0, 7, 14 }) foreach (int s in new[] { 1, -1 })
            {
                k.Box("concraw", u - .35, s > 0 ? Y - .5 : -Y, 0, u + .35, s > 0 ? Y : -Y + .5, H, "SNEW", true);
                k.Glow(s > 0 ? "cyan" : "pink", new[] { (u, s * (Y - .53), .2), (u, s * (Y - .53), H - .2) }, .03);
            }
        // the turntable and its rings of light
        k.Cyl("black", 0, 0, 0, .16, 3.5, 3.4, 48, true, false);
        k.CPrism(Kit.Circ(0, 0, 3.42, 24), 0, .16, M_CONCRETE);
        k.NeonLoop("lit_cyan", Kit.Circ(0, 0, 3.45, 48), .08, .03);
        k.Cyl("metald", 0, 0, H - .5, H - .35, 3, 3, 40, true, false, null, true);
        foreach (double r in new[] { 2.9, 2.0, 1.1 })
            k.NeonLoop("lit_cool", Kit.Circ(0, 0, r, 40), H - .54, .05);
        foreach (double e in new[] { -2.0, 2 })
            k.Tube("black", new[] { (e, 0.0, H - .35), (e, 0, H) }, .02, 5);
        foreach (var (x, y) in new[] { (3.5, 0.0), (-3.5, 0), (0, 3.5), (0, -3.5) })
            k.InLamp(x, y, H - .8, 9, 7, "cool", true);
        foreach (double x in new[] { -12.0, -8, 5, 9 }) k.Duct(x, -.3, H - .97, 3);
        // the entrance door on the west wall; the screen on the east one
        k.Box("metalg", -X, -3.1, 0, -X + .12, 3.1, 4, "SNET");
        for (int i = 1; i < 7; i++)
            k.Box("black", -X + .12, -3.1, i * .57, -X + .135, 3.1, i * .57 + .03, "ETB");
        k.Glow("pink", new[] { (-X + .16, -3.3, 0.0), (-X + .16, -3.3, 4.2), (-X + .16, 3.3, 4.2), (-X + .16, 3.3, 0) }, .04);
        var sc = new Mat { Tpl = "fhlight", Tex = new() { ["DiffuseSampler"] = "isn_gar_screen" } };
        Mats["garscreen"] = sc;
        k.Box("black", X - .15, -5.2, 1.4, X, 5.2, 4.7, "SNWTB");
        k.Pic(k.M, "garscreen", X - .16, 5, 1.55, 0, -10, 0, 0, 0, 3, 0, 0, 1, 1, CLit);
        k.Box("veneerd", X - .7, -4.2, .3, X, 4.2, .75, "SNWTB", true);
        k.InLamp(X - 2, 0, 3, 8, 4, "cyan");
        // the lounge in the free corner
        k.Box("oak", -14.6, -10.45, 0, -7.4, -4.4, .12, "SNEWT", true); const double L = .12;
        h.Set("m25_2_int_01_rug_02", -10.9, -7.5, L + .004);
        h.Set("m25_2_prop_m52_sofa_01a", -10.9, -9.7, L, 180, .42, 60);
        h.Set("m25_2_int_01_l_liv_table_01", -10.9, -7.9, L + .02, 0, .45);
        h.Set("m25_2_prop_m52_armchair_02", -13.3, -7.4, L + .02, 70, .42);
        h.Set("m25_2_prop_m52_armchair_02", -8.5, -7.4, L + .02, -70, .42);
        h.Set("m25_2_prop_m52_plant_tall_01a", -13.9, -9.9, L, 0, .5);
        h.Set("m25_2_prop_m52_r_floorlamp", -8.4, -9.9, L, 0, 1);
        h.Set("m25_2_int_01_off_books_001", -11.2, -7.7, L + .5, 200);
        k.InLamp(-10.9, -7.6, 4.2, 8, 13, "warm");
        k.InLamp(-8.4, -9.6, 1.9, 4, 5, "warm");
        k.Prop("prop_toolchest_05", 14.2, 9, 0, -90, 60); k.Prop("prop_toolchest_04", 14.2, -9, 0, -90, 60);
        k.Done(); CollKey = null;
    }

    // <boxes> the real boxes of the props above (x0 y0 z0 x1 y1 z1), written by scripts/villa_check.py boxes
    static readonly Dictionary<string, double[]> VillaBox = new()
    {
        ["apa_mp_h_acc_artwalll_01"] = new[] { -1.127, -0.054, -1.161, 1.127, 0.000, 1.161 },
        ["apa_mp_h_acc_artwalll_02"] = new[] { -1.127, -0.054, -1.161, 1.127, 0.000, 1.161 },
        ["apa_mp_h_acc_artwalll_03"] = new[] { -1.127, -0.054, -1.161, 1.127, 0.000, 1.161 },
        ["apa_mp_h_acc_drink_tray_02"] = new[] { -0.293, -0.293, 0.000, 0.293, 0.293, 0.318 },
        ["apa_mp_h_acc_fruitbowl_01"] = new[] { -0.175, -0.345, 0.000, 0.175, 0.345, 0.111 },
        ["apa_mp_h_acc_rugwooll_04"] = new[] { -1.790, -2.611, 0.000, 1.791, 2.610, 0.037 },
        ["apa_mp_h_bathtub_01"] = new[] { -0.454, -1.181, -0.000, 0.454, 1.057, 1.033 },
        ["apa_mp_h_lit_lamptable_21"] = new[] { -0.195, -0.197, 0.000, 0.194, 0.197, 0.615 },
        ["apa_mp_h_lit_lamptablenight_16"] = new[] { -0.215, -0.212, -0.000, 0.215, 0.212, 0.834 },
        ["apa_mp_h_stn_sofa_daybed_02"] = new[] { -0.399, -1.089, 0.000, 0.373, 0.863, 0.979 },
        ["apa_mp_h_yacht_barstool_01"] = new[] { -0.340, -0.245, 0.002, 0.322, 0.265, 1.040 },
        ["apa_mp_h_yacht_stool_01"] = new[] { -0.307, -0.307, -0.000, 0.307, 0.307, 0.571 },
        ["apa_p_apdlc_treadmill_s"] = new[] { -0.547, -1.048, -0.002, 0.547, 1.048, 1.385 },
        ["ex_mp_h_acc_artwallm_02"] = new[] { -0.684, -0.054, -0.682, 0.684, 0.000, 0.682 },
        ["ex_mp_h_acc_artwallm_03"] = new[] { -0.684, -0.054, -0.682, 0.684, 0.000, 0.682 },
        ["ex_mp_h_acc_artwallm_04"] = new[] { -0.684, -0.054, -0.682, 0.684, 0.000, 0.682 },
        ["ex_mp_h_off_sofa_01"] = new[] { -1.448, -0.405, 0.000, 1.448, 0.346, 0.890 },
        ["ex_office_swag_booze_cigs"] = new[] { -0.411, -0.341, -0.000, 0.411, 0.211, 0.415 },
        ["ex_office_swag_jewelwatch"] = new[] { -0.341, -0.190, 0.000, 0.398, 0.188, 0.235 },
        ["ex_office_swag_jewelwatch2"] = new[] { -0.255, -0.163, -0.005, 0.255, 0.163, 0.216 },
        ["ex_prop_offchair_exec_01"] = new[] { -0.335, -0.471, -0.602, 0.335, 0.385, 0.588 },
        ["h4_prop_bush_rosemary_lrg_01"] = new[] { -2.502, -1.766, -0.212, 2.261, 1.610, 1.846 },
        ["hei_heist_kit_coffeemachine_01"] = new[] { -0.168, -0.223, 0.000, 0.168, 0.223, 0.371 },
        ["m25_2_int_01_basin_003"] = new[] { -0.349, -0.775, -1.025, 0.349, 0.775, 1.025 },
        ["m25_2_int_01_basin_01"] = new[] { -0.349, -1.168, -1.025, 0.349, 1.168, 1.025 },
        ["m25_2_int_01_c_gb_wardrobe_01"] = new[] { -3.590, -2.559, -1.599, 1.579, 2.601, 1.429 },
        ["m25_2_int_01_c_gr_bed"] = new[] { -1.372, -2.286, -0.994, 1.372, 2.286, 0.864 },
        ["m25_2_int_01_cine_sofas"] = new[] { -2.715, -0.413, -0.426, 2.715, 2.494, 1.094 },
        ["m25_2_int_01_console_003"] = new[] { -0.900, -0.249, -0.450, 0.900, 0.249, 0.450 },
        ["m25_2_int_01_console_02"] = new[] { -0.900, -0.249, -0.450, 0.900, 0.249, 0.450 },
        ["m25_2_int_01_globe_bar"] = new[] { -0.498, -0.513, -0.867, 0.485, 0.513, 0.808 },
        ["m25_2_int_01_kit_pendant_001"] = new[] { -0.249, -0.249, 0.000, 0.249, 0.249, 1.410 },
        ["m25_2_int_01_kit_pendant_002"] = new[] { -0.249, -0.249, 0.000, 0.249, 0.249, 1.410 },
        ["m25_2_int_01_l_din_ceil_lamp"] = new[] { -0.804, -0.804, -0.242, 0.804, 0.804, 0.985 },
        ["m25_2_int_01_l_din_table"] = new[] { -0.500, -2.500, -0.002, 0.500, 2.500, 0.820 },
        ["m25_2_int_01_l_liv_table_01"] = new[] { -1.061, -0.761, -0.031, 0.761, 1.061, 0.475 },
        ["m25_2_int_01_l_mb_pendant_02"] = new[] { -0.320, -0.320, -0.391, 0.320, 0.320, 0.551 },
        ["m25_2_int_01_l_off_pendant"] = new[] { -0.654, -0.742, -0.984, 0.590, 0.564, 0.000 },
        ["m25_2_int_01_main_bed_01"] = new[] { -1.372, -2.286, -0.994, 1.372, 2.286, 0.864 },
        ["m25_2_int_01_mb_wad_table_01"] = new[] { -0.432, -1.089, 0.000, 0.435, 1.089, 0.917 },
        ["m25_2_int_01_off_books_001"] = new[] { -0.434, -0.144, -0.200, 0.153, 0.548, 0.200 },
        ["m25_2_int_01_pool_towels"] = new[] { -0.304, -0.724, -0.499, 0.198, 0.747, 0.342 },
        ["m25_2_int_01_r_lob_pendant"] = new[] { -0.944, -0.944, 0.260, 0.944, 0.944, 1.239 },
        ["m25_2_int_01_rug_004"] = new[] { -2.409, -1.984, -0.000, 2.534, 2.044, 0.021 },
        ["m25_2_int_01_rug_01"] = new[] { -3.179, -2.742, -0.003, 3.525, 2.720, 0.022 },
        ["m25_2_int_01_rug_014"] = new[] { -3.179, -2.742, -0.003, 3.525, 2.720, 0.022 },
        ["m25_2_int_01_rug_02"] = new[] { -2.816, -2.465, -0.000, 2.941, 2.225, 0.021 },
        ["m25_2_int_01_shower_001"] = new[] { -0.166, -0.043, 0.000, 0.166, 0.595, 2.591 },
        ["m25_2_int_01_shower_002"] = new[] { -0.166, -0.043, 0.000, 0.166, 0.595, 2.591 },
        ["m25_2_int_01_vase_007"] = new[] { -0.197, -0.197, 0.000, 0.197, 0.197, 0.160 },
        ["m25_2_int_01_vase_009"] = new[] { -0.121, -0.076, 0.000, 0.121, 0.076, 0.500 },
        ["m25_2_int_01_vase_01"] = new[] { -0.159, -0.159, 0.000, 0.159, 0.159, 0.487 },
        ["m25_2_int_01_vase_011"] = new[] { -0.121, -0.076, 0.000, 0.121, 0.076, 0.500 },
        ["m25_2_int_01_vase_018"] = new[] { -0.142, -0.142, 0.000, 0.142, 0.142, 0.280 },
        ["m25_2_int_01_vase_020"] = new[] { -0.142, -0.142, 0.000, 0.142, 0.142, 0.159 },
        ["m25_2_int_01_vase_033"] = new[] { -0.101, -0.101, 0.000, 0.101, 0.101, 0.113 },
        ["m25_2_prop_m52_armchair_01"] = new[] { -0.446, -0.394, -0.002, 0.446, 0.394, 0.928 },
        ["m25_2_prop_m52_armchair_02"] = new[] { -0.446, -0.394, -0.002, 0.446, 0.394, 0.928 },
        ["m25_2_prop_m52_art_dog_01a"] = new[] { -0.198, -0.619, 0.000, 0.198, 0.619, 0.910 },
        ["m25_2_prop_m52_art_plant_11a"] = new[] { -0.212, -0.188, 0.000, 0.192, 0.284, 1.703 },
        ["m25_2_prop_m52_art_plant_12a"] = new[] { -0.278, -0.229, 0.001, 0.255, 0.271, 1.829 },
        ["m25_2_prop_m52_art_statue_01a"] = new[] { -0.423, -0.558, 0.000, 0.377, 0.481, 2.009 },
        ["m25_2_prop_m52_bowl_ceramic_01"] = new[] { -0.185, -0.185, 0.000, 0.185, 0.185, 0.169 },
        ["m25_2_prop_m52_c_bench_01"] = new[] { -1.298, -0.323, -0.255, 1.298, 0.323, 0.255 },
        ["m25_2_prop_m52_c_bench_02"] = new[] { -0.663, -0.323, 0.000, 0.663, 0.323, 0.509 },
        ["m25_2_prop_m52_c_floorlamp"] = new[] { -0.400, -0.400, 0.000, 0.400, 0.400, 1.885 },
        ["m25_2_prop_m52_c_sideboard_02a"] = new[] { -1.250, -0.250, 0.000, 1.250, 0.250, 1.000 },
        ["m25_2_prop_m52_c_sofa_01"] = new[] { -1.892, -0.964, -0.460, 2.810, 0.964, 0.546 },
        ["m25_2_prop_m52_desk_01a"] = new[] { -1.273, -0.572, 0.000, 1.260, 0.563, 0.802 },
        ["m25_2_prop_m52_diningchair_01a"] = new[] { -0.275, -0.360, -0.605, 0.247, 0.247, 0.337 },
        ["m25_2_prop_m52_gymbench_01a"] = new[] { -0.659, -0.897, -0.757, 0.649, 0.894, 0.705 },
        ["m25_2_prop_m52_l_floorlamp"] = new[] { -0.165, -0.127, 0.000, 0.165, 0.668, 1.839 },
        ["m25_2_prop_m52_l_sofa_01"] = new[] { -1.892, -0.964, -0.460, 2.810, 0.964, 0.546 },
        ["m25_2_prop_m52_mansiontv"] = new[] { -1.471, -0.037, -0.831, 1.471, 0.057, 0.831 },
        ["m25_2_prop_m52_piano_01a"] = new[] { -0.867, -1.127, 0.000, 0.847, 1.143, 1.923 },
        ["m25_2_prop_m52_plant_tall_01a"] = new[] { -0.516, -0.482, 0.000, 0.373, 0.306, 2.806 },
        ["m25_2_prop_m52_planter_02_mid"] = new[] { -1.397, -0.867, 0.000, 1.636, 0.222, 2.338 },
        ["m25_2_prop_m52_planter_low"] = new[] { -1.018, -0.867, 0.000, 1.073, 0.222, 2.086 },
        ["m25_2_prop_m52_r_floorlamp"] = new[] { -0.268, -0.268, 0.000, 0.268, 0.268, 1.859 },
        ["m25_2_prop_m52_rug_round_01b"] = new[] { -1.883, -1.883, -0.004, 1.883, 1.883, -0.004 },
        ["m25_2_prop_m52_sideboard_01a"] = new[] { -1.525, -0.250, -0.475, 1.525, 0.250, 0.475 },
        ["m25_2_prop_m52_sofa_01a"] = new[] { -1.610, -0.488, -0.020, 1.610, 0.488, 0.849 },
        ["m25_2_prop_m52_sofa_corner_01a"] = new[] { -1.671, -2.879, -0.001, 3.080, 1.012, 0.955 },
        ["m25_2_prop_m52_sofa_small_01a"] = new[] { -0.683, -0.435, -0.000, 0.683, 0.434, 0.953 },
        ["m25_2_prop_m52_table_round_01a"] = new[] { -0.314, -0.314, 0.000, 0.314, 0.314, 0.616 },
        ["m25_2_prop_m52_table_square_01a"] = new[] { -0.664, -0.521, -0.000, 0.664, 0.521, 0.467 },
        ["m25_2_prop_m52_vase_05"] = new[] { -0.157, -0.157, 0.000, 0.157, 0.157, 0.437 },
        ["m25_2_prop_m52_vase_flowers_01"] = new[] { -0.432, -0.185, 0.000, 0.477, 0.233, 1.004 },
        ["m25_2_prop_m52_vase_flowers_03"] = new[] { -0.391, -0.473, -0.001, 0.545, 0.437, 1.198 },
        ["m26_1_prop_m61_art_horse_01a"] = new[] { -0.122, -0.122, 0.000, 0.127, 0.122, 0.546 },
        ["m26_1_prop_m61_art_sculpture_02a"] = new[] { -0.482, -0.611, 0.000, 0.482, 0.611, 1.415 },
        ["m26_1_prop_m61_art_skull_01a"] = new[] { -0.076, -0.134, -0.000, 0.076, 0.116, 0.192 },
        ["prop_bottle_brandy"] = new[] { -0.088, -0.073, 0.000, 0.088, 0.073, 0.350 },
        ["prop_champ_01b"] = new[] { -0.058, -0.059, 0.000, 0.058, 0.059, 0.351 },
        ["prop_coathook_01"] = new[] { -0.273, -0.059, 0.000, 0.273, 0.059, 0.166 },
        ["prop_cs_whiskey_bottle"] = new[] { -0.048, -0.048, -0.140, 0.048, 0.048, 0.140 },
        ["prop_exer_bike_01"] = new[] { -0.362, -0.478, -0.108, 0.364, 0.563, 1.468 },
        ["prop_fridge_01"] = new[] { -0.479, -0.601, -0.144, 0.330, 0.483, 2.299 },
        ["prop_golf_bag_01b"] = new[] { -0.292, -0.244, -0.527, 0.278, 0.231, 0.719 },
        ["prop_kettle"] = new[] { -0.130, -0.122, 0.002, 0.200, 0.122, 0.272 },
        ["prop_keyboard_01a"] = new[] { -0.254, -0.086, -0.001, 0.251, 0.093, 0.032 },
        ["prop_micro_02"] = new[] { -0.244, -0.186, -0.148, 0.244, 0.186, 0.148 },
        ["prop_mouse_01"] = new[] { -0.037, -0.071, -0.000, 0.037, 0.066, 0.037 },
        ["prop_muscle_bench_01"] = new[] { -0.321, -0.826, -0.258, 0.321, 0.826, 0.151 },
        ["prop_palm_sm_01d"] = new[] { -3.076, -4.111, 0.018, 4.638, 3.593, 13.302 },
        ["prop_patio_lounger1"] = new[] { -0.397, -1.297, -0.002, 0.393, 0.755, 0.896 },
        ["prop_pooltable_3b"] = new[] { -0.996, -1.531, 0.001, 0.990, 1.531, 0.946 },
        ["prop_tequila_bottle"] = new[] { -0.053, -0.054, -0.000, 0.053, 0.053, 0.352 },
        ["prop_toilet_01"] = new[] { -0.212, -0.336, 0.000, 0.212, 0.322, 0.960 },
        ["prop_towel_rail_01"] = new[] { -0.488, -0.136, -0.279, 0.488, 0.001, 0.279 },
        ["prop_weight_rack_01"] = new[] { -0.640, -0.312, -0.413, 0.640, 0.077, 0.288 },
        ["prop_wine_glass"] = new[] { -0.052, -0.052, 0.000, 0.052, 0.052, 0.175 },
        ["prop_wine_red"] = new[] { -0.054, -0.055, 0.000, 0.054, 0.055, 0.392 },
        ["prop_wine_white"] = new[] { -0.056, -0.057, 0.000, 0.056, 0.057, 0.390 },
        ["sf_prop_sf_monitor_b_02a"] = new[] { -0.455, -0.138, 0.000, 0.455, 0.050, 0.674 },
    };
    // </boxes>
}
