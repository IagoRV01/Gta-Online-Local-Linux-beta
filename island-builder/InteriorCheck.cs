// The interiors' own inspector: ISLA_CHECK=1 with `build ... preview` (ISLA_INT=1 builds only the interiors, 10 s).
// Every MLO is put together with its real meshes (our models, the game's props from pd_props / pd_extra) and checked for
//   flicker   faces of ours on the same plane, looking the same way, less than 3 mm apart and in plain view
//   hole      rays from inside the rooms that leave the interior other than through a window
//   inside    faces of ours seen from behind (the game does not draw them: you see through the wall)
//   float     props hanging in the air / sunk     props below the surface they stand on
//   through   props going into a wall or into another prop
//   ghost     visible furniture you walk through  / invisible  collision with nothing to see
//   blocked   rooms, doors and activity points you cannot reach on foot from the entrance
//   head      ceilings and lamps lower than a head over a place you walk / dark  rooms without enough light
// The findings go to <outDir>/interiors.txt (one line each) and a table per interior to the console.
using System.Text.Json;

static partial class Build
{
    record struct P3(double X, double Y, double Z)
    {
        public static P3 operator +(P3 a, P3 b) => new(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
        public static P3 operator -(P3 a, P3 b) => new(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
        public static P3 operator *(P3 a, double k) => new(a.X * k, a.Y * k, a.Z * k);
        public double Dot(P3 b) => X * b.X + Y * b.Y + Z * b.Z;
        public P3 Cross(P3 b) => new(Y * b.Z - Z * b.Y, Z * b.X - X * b.Z, X * b.Y - Y * b.X);
        public double Len => Math.Sqrt(Dot(this));
        public override string ToString() => $"({X:0.00}, {Y:0.00}, {Z:0.00})";
    }
    class CheckTri { public P3 A, B, C, N; public int Ent; public string Mat; public bool Glass, Ours; }

    // triangles in a tree, asked for the nearest hit that passes a filter
    class TriTree
    {
        readonly CheckTri[] tris; readonly int[] order; readonly List<(P3 lo, P3 hi, int a, int b)> nodes = new();
        public TriTree(List<CheckTri> list) { tris = list.ToArray(); order = Enumerable.Range(0, tris.Length).ToArray(); if (tris.Length > 0) Make(0, tris.Length); }
        static double Axis(P3 p, int k) => k == 0 ? p.X : k == 1 ? p.Y : p.Z;
        int Make(int s, int e)
        {
            double x0 = 1e9, y0 = 1e9, z0 = 1e9, x1 = -1e9, y1 = -1e9, z1 = -1e9;
            for (int i = s; i < e; i++)
            {
                var t = tris[order[i]];
                foreach (var p in new[] { t.A, t.B, t.C }) { x0 = Math.Min(x0, p.X); y0 = Math.Min(y0, p.Y); z0 = Math.Min(z0, p.Z); x1 = Math.Max(x1, p.X); y1 = Math.Max(y1, p.Y); z1 = Math.Max(z1, p.Z); }
            }
            int me = nodes.Count; const double m = 1e-5;
            nodes.Add((new(x0 - m, y0 - m, z0 - m), new(x1 + m, y1 + m, z1 + m), s, e));
            if (e - s <= 6) return me;
            int ax = x1 - x0 > y1 - y0 ? (x1 - x0 > z1 - z0 ? 0 : 2) : (y1 - y0 > z1 - z0 ? 1 : 2);
            Array.Sort(order, s, e - s, Comparer<int>.Create((a, b) => Axis(tris[a].A + tris[a].B + tris[a].C, ax).CompareTo(Axis(tris[b].A + tris[b].B + tris[b].C, ax))));
            int mid = (s + e) / 2, l = Make(s, mid), r = Make(mid, e);
            nodes[me] = (nodes[me].lo, nodes[me].hi, -l - 1, r);
            return me;
        }
        public (double t, CheckTri tri) Hit(P3 o, P3 d, double max, Func<CheckTri, double, bool> ok = null)
        {
            if (tris.Length == 0) return (max, null);
            Span<int> st = stackalloc int[96]; int sp = 0; st[sp++] = 0; double best = max; CheckTri found = null;
            double ix = 1 / (Math.Abs(d.X) < 1e-12 ? 1e-12 : d.X), iy = 1 / (Math.Abs(d.Y) < 1e-12 ? 1e-12 : d.Y), iz = 1 / (Math.Abs(d.Z) < 1e-12 ? 1e-12 : d.Z);
            while (sp > 0)
            {
                var n = nodes[st[--sp]];
                double a = (n.lo.X - o.X) * ix, b = (n.hi.X - o.X) * ix, lo = Math.Min(a, b), hi = Math.Max(a, b);
                a = (n.lo.Y - o.Y) * iy; b = (n.hi.Y - o.Y) * iy; lo = Math.Max(lo, Math.Min(a, b)); hi = Math.Min(hi, Math.Max(a, b));
                a = (n.lo.Z - o.Z) * iz; b = (n.hi.Z - o.Z) * iz; lo = Math.Max(lo, Math.Min(a, b)); hi = Math.Min(hi, Math.Max(a, b));
                if (hi < Math.Max(lo, 0) || lo > best) continue;
                if (n.a < 0) { st[sp++] = -n.a - 1; st[sp++] = n.b; continue; }
                for (int i = n.a; i < n.b; i++)
                {
                    var t = tris[order[i]]; var e1 = t.B - t.A; var e2 = t.C - t.A; var p = d.Cross(e2); double det = e1.Dot(p);
                    if (Math.Abs(det) < 1e-13) continue;
                    var s = o - t.A; double u = s.Dot(p) / det; if (u < -2e-5 || u > 1 + 2e-5) continue;
                    var q = s.Cross(e1); double v = d.Dot(q) / det; if (v < -2e-5 || u + v > 1 + 2e-5) continue;
                    double w = e2.Dot(q) / det;
                    if (w > 1e-6 && w < best && (ok == null || ok(t, d.Dot(t.N)))) { best = w; found = t; }
                }
            }
            return (best, found);
        }
    }

    static readonly List<(JsonElement models, byte[] bin)> PropPacks = new();
    static readonly Dictionary<string, List<(P3, P3, P3, string, string)>> CheckMeshes = new();
    static List<(P3 a, P3 b, P3 c, string mat, string tpl)> MeshOf(string arch)
    {
        if (CheckMeshes.TryGetValue(arch, out var known)) return known;
        var o = new List<(P3, P3, P3, string, string)>();
        var own = Models.FirstOrDefault(m => m.Name == arch);
        if (own != null)
        {
            foreach (var p in own.Parts)
            {
                string mat = p.Tex.TryGetValue("DiffuseSampler", out var d) ? d : p.Tpl;
                for (int i = 0; i + 2 < p.Idx.Count; i += 3)
                {
                    P3 V(int k) { var v = p.Verts[p.Idx[i + k]]; return new(v.X, v.Y, v.Z); }
                    o.Add((V(0), V(1), V(2), mat, p.Tpl));
                }
            }
            return CheckMeshes[arch] = o;
        }
        foreach (var (models, bin) in PropPacks)
        {
            if (!models.TryGetProperty(arch, out var m)) continue;
            foreach (var p in m.GetProperty("parts").EnumerateArray())
            {
                int v = p.GetProperty("v").GetInt32(), ix = p.GetProperty("i").GetInt32(), ni = p.GetProperty("ni").GetInt32();
                string kind = p.GetProperty("kind").GetString(), mat = p.GetProperty("tex").GetString();
                P3 V(int k) { int at = v + 32 * (int)BitConverter.ToUInt32(bin, ix + 4 * k); return new(BitConverter.ToSingle(bin, at), BitConverter.ToSingle(bin, at + 4), BitConverter.ToSingle(bin, at + 8)); }
                for (int i = 0; i + 2 < ni; i += 3) o.Add((V(i), V(i + 1), V(i + 2), mat, kind));
            }
            return CheckMeshes[arch] = o;
        }
        return CheckMeshes[arch] = null;
    }

    static readonly string[] CHECKS = { "flicker", "hole", "inside", "float", "sunk", "through", "ghost", "invisible", "blocked", "head", "dark", "missing" };
    static void CheckInteriors(string outDir)
    {
        string root = Path.GetDirectoryName(Tpl), only = Environment.GetEnvironmentVariable("ISLA_CHECK");
        foreach (var pk in new[] { "pd_props", "pd_extra", "pd_mhc", "pd_hawick" })
        {
            string f = Path.Combine(root, pk, "meshes.json");
            if (File.Exists(f)) PropPacks.Add((JsonDocument.Parse(File.ReadAllText(f)).RootElement.GetProperty("models"), File.ReadAllBytes(Path.Combine(root, pk, "meshes.bin"))));
        }
        var lines = new List<string>();
        Console.WriteLine($"{"interior",-26}" + string.Concat(CHECKS.Select(c => $"{c,10}")));
        foreach (var m in Mlos)
        {
            if (only != "1" && !System.Text.RegularExpressions.Regex.IsMatch(m.Name, only)) continue;
            var found = new List<(string kind, string text)>();
            CheckOne(m, (k, t) => found.Add((k, t)));
            lines.Add($"== {m.Name}"); lines.AddRange(found.OrderBy(f => Array.IndexOf(CHECKS, f.kind)).Select(f => $"{f.kind,-9} {f.text}"));
            Console.WriteLine($"{m.Name,-26}" + string.Concat(CHECKS.Select(c => $"{found.Count(f => f.kind == c),10}")));
        }
        File.WriteAllLines(Path.Combine(outDir, "interiors.txt"), lines);
    }

    static void CheckOne(Mlo m, Action<string, string> say)
    {
        var ents = m.Ents.Where(e => e.Set == null || !(e.Set.EndsWith("_red") || e.Set.EndsWith("_green"))).ToList();
        var tris = new List<CheckTri>(); var verts = new List<P3>[ents.Count];
        for (int i = 0; i < ents.Count; i++)
        {
            var e = ents[i]; var mesh = MeshOf(e.Arch); verts[i] = new();
            if (mesh == null) { say("missing", $"{e.Arch} at ({e.X:0.0}, {e.Y:0.0})"); continue; }
            double r = e.Yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r); bool ours = e.Arch.StartsWith("islaneon_");
            P3 W(P3 p) => new(e.X + p.X * c - p.Y * s, e.Y + p.X * s + p.Y * c, e.Z + p.Z);
            foreach (var t in mesh)
            {
                P3 a = W(t.a), b = W(t.b), d = W(t.c), n = (b - a).Cross(d - a); double l = n.Len; if (l < 1e-9) continue;
                tris.Add(new CheckTri { A = a, B = b, C = d, N = n * (1 / l), Ent = i, Mat = t.mat, Ours = ours, Glass = t.tpl is "fhclear" or "fhglass" or "glass" });
                verts[i].Add(a); verts[i].Add(b); verts[i].Add(d);
            }
        }
        var tree = new TriTree(tris); bool Shell(int i) => ents[i].X == 0 && ents[i].Y == 0 && ents[i].Arch.StartsWith("islaneon_");
        string RoomAt(double x, double y) => m.Rooms.Skip(1).FirstOrDefault(q => x >= q.Min[0] && x <= q.Max[0] && y >= q.Min[1] && y <= q.Max[1])?.Name.Replace("_RM", "") ?? "outside";
        string Nm(int i) => ents[i].Arch.Replace("islaneon_", "") + (ents[i].Set != null ? "[" + ents[i].Set + "]" : "");

        CheckFlicker(tris, tree, say, RoomAt, Nm);
        CheckShell(m, tree, say, RoomAt);
        var reach = CheckWalk(m, tris, tree, verts, ents, say, RoomAt);
        CheckProps(m, ents, tris, tree, verts, say, Shell, Nm, RoomAt, reach);
        for (int ri = 1; ri < m.Rooms.Count; ri++)
        {
            var q = m.Rooms[ri]; double area = (q.Max[0] - q.Min[0]) * (q.Max[1] - q.Min[1]), sum = 0;
            foreach (var e in ents.Where(e => e.Room == ri)) if (Models.FirstOrDefault(x => x.Name == e.Arch) is Model md) sum += md.Lights.Sum(l => l.Intensity * l.Falloff);
            if (sum / area < 1.6) say("dark", $"{q.Name}: light {sum / area:0.0} per m2");
        }
    }

    // ---- faces fighting for the same place
    static void CheckFlicker(List<CheckTri> tris, TriTree tree, Action<string, string> say, Func<double, double, string> roomAt, Func<int, string> nm)
    {
        var planes = new Dictionary<(int, int, int, int), List<CheckTri>>();
        foreach (var t in tris)
        {
            var k = ((int)Math.Round(t.N.X * 50), (int)Math.Round(t.N.Y * 50), (int)Math.Round(t.N.Z * 50), (int)Math.Floor(t.N.Dot(t.A) / .003));
            if (!planes.TryGetValue(k, out var l)) planes[k] = l = new(); l.Add(t);
        }
        var hits = new Dictionary<(string, string, string), (double area, P3 at, double gap)>();
        void Pair(CheckTri a, CheckTri b)
        {
            if (!a.Ours && !b.Ours || a.Ent == b.Ent && !a.Ours) return;
            double gap = Math.Abs(a.N.Dot(a.A) - a.N.Dot(b.A)); if (gap > .003 || a.N.Dot(b.N) < .999) return;
            P3 u = Math.Abs(a.N.Z) > .9 ? new P3(1, 0, 0) : new P3(0, 0, 1).Cross(a.N); u *= 1 / u.Len; var v = a.N.Cross(u);
            (double, double) F(P3 p) => (p.Dot(u), p.Dot(v));
            var poly = new List<(double x, double y)> { F(a.A), F(a.B), F(a.C) }; var clip = new[] { F(b.A), F(b.B), F(b.C) };
            double cs = (clip[1].Item1 - clip[0].Item1) * (clip[2].Item2 - clip[0].Item2) - (clip[1].Item2 - clip[0].Item2) * (clip[2].Item1 - clip[0].Item1); if (cs < 0) (clip[1], clip[2]) = (clip[2], clip[1]);
            for (int i = 0; i < 3 && poly.Count > 2; i++)
            {
                var (px, py) = clip[i]; var (qx, qy) = clip[(i + 1) % 3]; double S((double x, double y) w) => (qx - px) * (w.y - py) - (qy - py) * (w.x - px);
                var o = new List<(double x, double y)>();
                for (int k = 0; k < poly.Count; k++)
                {
                    var p = poly[k]; var q = poly[(k + 1) % poly.Count]; double sp = S(p), sq = S(q);
                    if (sp >= 0) o.Add(p); if (sp > 0 && sq < 0 || sp < 0 && sq > 0) { double f = sp / (sp - sq); o.Add((p.x + (q.x - p.x) * f, p.y + (q.y - p.y) * f)); }
                }
                poly = o;
            }
            if (poly.Count < 3) return; double ar = 0, cx = 0, cy = 0;
            for (int k = 0; k < poly.Count; k++) { var p = poly[k]; var q = poly[(k + 1) % poly.Count]; ar += p.x * q.y - q.x * p.y; cx += p.x; cy += p.y; }
            ar = Math.Abs(ar) / 2; if (ar < .0004) return; cx /= poly.Count; cy /= poly.Count;
            var at = u * cx + v * cy + a.N * (Math.Max(a.N.Dot(a.A), a.N.Dot(b.A)) + .0005);
            var (t, tri) = tree.Hit(at, a.N, 3); if (a.N.Z < -.9 && at.Z < .01 || tri != null && (tri.N.Dot(a.N) > 0 && !tri.Glass || t < .012)) return;   // inside something solid, or covered
            var key = (nm(a.Ent) + ":" + a.Mat, nm(b.Ent) + ":" + b.Mat, roomAt(at.X, at.Y)); if (string.CompareOrdinal(key.Item1, key.Item2) > 0) key = (key.Item2, key.Item1, key.Item3);
            lock (hits) hits[key] = hits.TryGetValue(key, out var h) ? (h.area + ar, h.at, Math.Min(h.gap, gap)) : (ar, at, gap);
        }
        Parallel.ForEach(planes, kv =>
        {
            var l = kv.Value;
            for (int i = 0; i < l.Count; i++) for (int j = i + 1; j < l.Count; j++) if (Near(l[i], l[j])) Pair(l[i], l[j]);
            foreach (int dn in new[] { 1 }) if (planes.TryGetValue((kv.Key.Item1, kv.Key.Item2, kv.Key.Item3, kv.Key.Item4 + dn), out var o)) foreach (var a in l) foreach (var b in o) if (Near(a, b)) Pair(a, b);
        });
        static bool Near(CheckTri a, CheckTri b)
        {
            static (double, double) R(double p, double q, double r) => (Math.Min(p, Math.Min(q, r)), Math.Max(p, Math.Max(q, r)));
            foreach (int k in new[] { 0, 1, 2 })
            {
                double G(P3 p) => k == 0 ? p.X : k == 1 ? p.Y : p.Z;
                var (a0, a1) = R(G(a.A), G(a.B), G(a.C)); var (b0, b1) = R(G(b.A), G(b.B), G(b.C)); if (a0 > b1 + .004 || b0 > a1 + .004) return false;
            }
            return true;
        }
        foreach (var h in hits.Where(h => h.Key.Item3 != "outside" && h.Value.area > .02).OrderByDescending(h => h.Value.area)) say("flicker", $"{h.Key.Item1} / {h.Key.Item2} in {h.Key.Item3}: {h.Value.area:0.000} m2, {h.Value.gap * 1000:0.0} mm apart, at {h.Value.at}");
    }

    // ---- looking round from inside every room
    static void CheckShell(Mlo m, TriTree tree, Action<string, string> say, Func<double, double, string> roomAt)
    {
        var holes = new System.Collections.Concurrent.ConcurrentDictionary<string, (int n, P3 at, string mat)>(); var backs = new System.Collections.Concurrent.ConcurrentDictionary<string, (int n, P3 at, string mat)>();
        var windows = m.Portals.Where(p => p.From == 0 || p.To == 0).ToList();
        bool ThroughWindow(P3 o, P3 d)
        {
            foreach (var w in windows)
            {
                var (a, b, c) = (w.C[0], w.C[1], w.C[3]); P3 A = new(a.x, a.y, a.z), n = (new P3(b.x, b.y, b.z) - A).Cross(new P3(c.x, c.y, c.z) - A); double den = n.Dot(d); if (Math.Abs(den) < 1e-9) continue;
                double t = n.Dot(A - o) / den; if (t < 0) continue; var h = o + d * t; const double M = .45;   // where two window walls meet, the rays pass between their portals
                if (h.X >= w.C.Min(q => q.x) - M && h.X <= w.C.Max(q => q.x) + M && h.Y >= w.C.Min(q => q.y) - M && h.Y <= w.C.Max(q => q.y) + M && h.Z >= w.C.Min(q => q.z) - M && h.Z <= w.C.Max(q => q.z) + M) return true;
            }
            return false;
        }
        var eyes = new List<P3>();
        foreach (var r in m.Rooms.Skip(1))
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
            {
                double x = r.Min[0] + (r.Max[0] - r.Min[0]) * (i + .5) / 3, y = r.Min[1] + (r.Max[1] - r.Min[1]) * (j + .5) / 3; var o = new P3(x, y, (i + j) % 2 == 0 ? 1.7 : 1.13);
                var up = tree.Hit(o, new P3(0.001, 0.002, 1), 20); if (up.tri != null && up.tri.N.Z > 0) continue;   // inside a piece of furniture
                eyes.Add(o);
            }
        const int RAYS = 24000;
        Parallel.For(0, eyes.Count, e =>
        {
            var o = eyes[e];
            for (int k = 0; k < RAYS; k++)
            {
                double z = 1 - 2 * (k + .5) / RAYS, a = k * 2.399963 + e, q = Math.Sqrt(1 - z * z); var d = new P3(q * Math.Cos(a), q * Math.Sin(a), z);
                var front = tree.Hit(o, d, 200, (t, dn) => dn < 0 && !t.Glass);
                if (front.tri == null) { if (!ThroughWindow(o, d) && tree.Hit(o, d, 200).tri?.Glass != true) { var any = tree.Hit(o, d, 200, (t, dn) => !t.Glass); var at = any.tri != null ? o + d * any.t : o + d * 8; Add(holes, at, any.tri?.Mat ?? "nothing"); if (Environment.GetEnvironmentVariable("ISLA_HOLES") != null) Console.WriteLine($"hole {m.Name}: from {o} towards {o + d * 8}"); } }
                var back = tree.Hit(o, d, front.t, (t, dn) => dn > 0 && t.Ours && !t.Glass);
                if (back.tri != null && back.t < front.t - .004 && !(front.tri == null && ThroughWindow(o, d) && back.t > 25)) Add(backs, o + d * back.t, back.tri.Mat);
            }
        });
        void Add(System.Collections.Concurrent.ConcurrentDictionary<string, (int, P3, string)> l, P3 at, string mat) => l.AddOrUpdate($"{roomAt(at.X, at.Y)} {mat} {Math.Round(at.X)} {Math.Round(at.Y)}", (1, at, mat), (_, v) => (v.Item1 + 1, v.Item2, v.Item3));
        foreach (var h in holes.Where(h => h.Value.n > 1).OrderByDescending(h => h.Value.n)) say("hole", $"{roomAt(h.Value.at.X, h.Value.at.Y)}: {h.Value.n} rays by {h.Value.at} ({h.Value.mat})");
        foreach (var h in backs.Where(h => h.Value.n > 9).OrderByDescending(h => h.Value.n)) say("inside", $"{roomAt(h.Value.at.X, h.Value.at.Y)}: {h.Value.n} rays see {h.Value.mat} from behind at {h.Value.at}");
    }

    // ---- walking about: 5 cm cells, a body 0.27 m in radius; returns the cells reached from the entrance
    static (bool[,] ok, double x0, double y0) CheckWalk(Mlo m, List<CheckTri> tris, TriTree tree, List<P3>[] verts, List<MloEnt> ents, Action<string, string> say, Func<double, double, string> roomAt)
    {
        const double C = .05, R = .27; double x0 = m.Rooms.Skip(1).Min(r => r.Min[0]), y0 = m.Rooms.Skip(1).Min(r => r.Min[1]), x1 = m.Rooms.Skip(1).Max(r => r.Max[0]), y1 = m.Rooms.Skip(1).Max(r => r.Max[1]);
        int nx = (int)((x1 - x0) / C) + 1, ny = (int)((y1 - y0) / C) + 1; var solid = new bool[nx, ny]; var body = new bool[nx, ny]; var floor = new bool[nx, ny];
        void Fill(bool[,] g, double ax, double ay, double bx, double by, double grow = 0)
        {
            for (int i = Math.Max(0, (int)((ax - grow - x0) / C)); i <= Math.Min(nx - 1, (int)((bx + grow - x0) / C)); i++) for (int j = Math.Max(0, (int)((ay - grow - y0) / C)); j <= Math.Min(ny - 1, (int)((by + grow - y0) / C)); j++)
                {
                    double px = x0 + (i + .5) * C, py = y0 + (j + .5) * C, dx = Math.Max(0, Math.Max(ax - px, px - bx)), dy = Math.Max(0, Math.Max(ay - py, py - by)); if (dx * dx + dy * dy <= grow * grow + 1e-9) g[i, j] = true;
                }
        }
        foreach (var b in m.Boxes)
        {
            if (b.z1 <= .02 && b.z1 >= -.05) Fill(floor, b.x0, b.y0, b.x1, b.y1);
            if (b.z1 > .4 && b.z0 < 1.75) { Fill(solid, b.x0, b.y0, b.x1, b.y1, .07); Fill(body, b.x0, b.y0, b.x1, b.y1, R); }
        }
        // the game's props stop you too (their own collision): their outline between knee and head, from the mesh
        for (int i = 0; i < ents.Count; i++)
        {
            if (ents[i].Arch.StartsWith("islaneon_") || verts[i].Count == 0 || ents[i].Arch.Contains("rug")) continue;
            var v = verts[i].Where(p => p.Z > .15 && p.Z < 1.7).ToList(); if (v.Count < 3 || verts[i].Max(p => p.Z) < .35 || verts[i].Min(p => p.Z) > 1.2) continue;
            bool plant = ents[i].Arch.Contains("plant"); if (plant) v = v.Where(p => p.Z < .5).ToList(); if (v.Count < 3) continue;
            Fill(body, v.Min(p => p.X), v.Min(p => p.Y), v.Max(p => p.X), v.Max(p => p.Y), R - .07);
        }
        var ok = new bool[nx, ny]; double sx = 0, sy = 0;
        if (CustomAptPoints.TryGetValue(m.Name, out var pt)) (sx, sy) = (pt.SpX, pt.SpY); else if (m.Name.Contains("suite")) (sx, sy) = (MhcSuiteSpawn.x, MhcSuiteSpawn.y); else (sx, sy) = (DcSpawnL.x, DcSpawnL.y);
        int si = (int)((sx - x0) / C), sj = (int)((sy - y0) / C); if (body[si, sj]) say("blocked", $"the entrance ({sx:0.0}, {sy:0.0}) is inside something solid");
        var qu = new Queue<(int, int)>(); qu.Enqueue((si, sj)); ok[si, sj] = true;
        while (qu.Count > 0) { var (i, j) = qu.Dequeue(); foreach (var (a, b) in new[] { (i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1) }) if (a >= 0 && b >= 0 && a < nx && b < ny && !ok[a, b] && !body[a, b] && floor[a, b]) { ok[a, b] = true; qu.Enqueue((a, b)); } }
        bool Near(double x, double y, double d)
        {
            int k = (int)(d / C), ci = (int)((x - x0) / C), cj = (int)((y - y0) / C);
            for (int i = Math.Max(0, ci - k); i <= Math.Min(nx - 1, ci + k); i++) for (int j = Math.Max(0, cj - k); j <= Math.Min(ny - 1, cj + k); j++) if (ok[i, j] && (i - ci) * (i - ci) + (j - cj) * (j - cj) <= k * k) return true;
            return false;
        }
        for (int ri = 1; ri < m.Rooms.Count; ri++)
        {
            var r = m.Rooms[ri]; int all = 0, got = 0;
            for (double x = r.Min[0] + .4; x < r.Max[0] - .3; x += .2) for (double y = r.Min[1] + .4; y < r.Max[1] - .3; y += .2) { int i = (int)((x - x0) / C), j = (int)((y - y0) / C); if (body[i, j]) continue; all++; if (ok[i, j]) got++; }
            if (got == 0) say("blocked", $"no way into {r.Name}"); else if (got < all * .85) say("blocked", $"{r.Name}: {100 * (all - got) / all}% of the free floor cannot be reached");
        }
        foreach (var p in m.Portals.Where(p => p.From != 0 && p.To != 0 && p.C.Max(c => c.z) - p.C.Min(c => c.z) > 1))
        {
            double cx = p.C.Average(c => c.x), cy = p.C.Average(c => c.y); if (!Near(cx, cy, .4)) say("blocked", $"doorway {m.Rooms[p.From].Name} - {m.Rooms[p.To].Name} at ({cx:0.0}, {cy:0.0})");
        }
        if (CustomAptActs.TryGetValue(m.Name, out var acts)) foreach (var a in acts) if (!Near(a.X, a.Y, a.K == 'B' ? 1.9 : 1.25)) say("blocked", $"activity {a.K} at ({a.X:0.0}, {a.Y:0.0}) is out of reach");

        // visible things of ours without collision, collision without anything to see, low lamps
        var ghost = new Dictionary<string, (int n, P3 at)>(); var low = new Dictionary<string, (int n, P3 at, double z)>();
        for (int i = 0; i < nx; i += 2) for (int j = 0; j < ny; j += 2)
            {
                if (!floor[i, j]) continue; double x = x0 + (i + .5) * C + .0007, y = y0 + (j + .5) * C + .0009;
                if (!solid[i, j])
                {
                    var h = tree.Hit(new P3(x, y, 1.25), new P3(0, 0, -1), 1.25, (t, dn) => dn < 0 && t.Ours);
                    if (h.tri != null && h.t < .85) { string k = $"{roomAt(x, y)} {h.tri.Mat}"; ghost[k] = ghost.TryGetValue(k, out var g) ? (g.n + 1, g.at) : (1, new P3(x, y, 1.25 - h.t)); }
                }
                if (!ok[i, j]) continue;
                var up = tree.Hit(new P3(x, y, .9), new P3(0, 0, 1), 1.15, (t, dn) => dn < 0 && !ents[t.Ent].Arch.Contains("plant") && !ents[t.Ent].Arch.Contains("flower")); if (up.tri != null) { string k = roomAt(x, y) + " " + ents[up.tri.Ent].Arch; low[k] = low.TryGetValue(k, out var g) ? (g.n + 1, g.at, Math.Min(g.z, .9 + up.t)) : (1, new P3(x, y, .9 + up.t), .9 + up.t); }
            }
        foreach (var g in ghost.Where(g => g.Value.n > 24).OrderByDescending(g => g.Value.n)) say("ghost", $"{g.Key}: {g.Value.n * .01:0.00} m2 you walk through, at {g.Value.at}");
        foreach (var g in low.Where(g => g.Value.n > 2 && g.Value.z < 1.95).OrderByDescending(g => g.Value.n)) say("head", $"{g.Key} at {g.Value.z:0.00} m over the floor you walk on, by {g.Value.at}");
        foreach (var b in m.Boxes.Where(b => b.z1 > .5 && b.z0 < 1.2 && b.z1 - b.z0 > .3))
        {
            double z = (Math.Max(b.z0, .1) + Math.Min(b.z1, 1.6)) / 2, cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2;
            foreach (var (fx, fy, dx, dy) in new[] { (b.x0, cy, 1.0, 0.0), (b.x1, cy, -1, 0), (cx, b.y0, 0, 1), (cx, b.y1, 0, -1) })
            {
                double ox = fx - dx * .45, oy = fy - dy * .45; int i = (int)((ox - x0) / C), j = (int)((oy - y0) / C); if (i < 0 || j < 0 || i >= nx || j >= ny || !ok[i, j]) continue;
                double gap = 9; foreach (double dz in new[] { 0, .13, -.13, .3, -.3 }) { var h = tree.Hit(new P3(ox, oy, Math.Clamp(z + dz, .08, 1.9)), new P3(dx, dy, .001), 4); gap = Math.Min(gap, h.t - .45); }
                if (gap > .2) { say("invisible", $"{roomAt(ox, oy)}: solid at ({fx:0.0}, {fy:0.0}), nothing to see for {gap:0.00} m (box {b.x1 - b.x0:0.0} x {b.y1 - b.y0:0.0} x {b.z1:0.0})"); break; }
            }
        }
        return (ok, x0, y0);
    }

    // ---- every prop against what is round it
    static void CheckProps(Mlo m, List<MloEnt> ents, List<CheckTri> tris, TriTree tree, List<P3>[] verts, Action<string, string> say, Func<int, bool> shell, Func<int, string> nm, Func<double, double, string> roomAt, (bool[,] ok, double x0, double y0) reach)
    {
        double ceil = m.Rooms.Skip(1).Max(r => r.Max[2]) - .3; var byEnt = tris.GroupBy(t => t.Ent).ToDictionary(g => g.Key, g => g.ToList());
        bool Same(int a, int b) => ents[a].Set == null || ents[b].Set == null || ents[a].Set == ents[b].Set || ents[a].Set[..Math.Min(8, ents[a].Set.Length)] == ents[b].Set[..Math.Min(8, ents[b].Set.Length)];
        var outp = new System.Collections.Concurrent.ConcurrentBag<(string, string)>();
        Parallel.For(0, ents.Count, i =>
        {
            if (shell(i) || verts[i].Count == 0) return; var v = verts[i]; double lo = v.Min(p => p.Z), hi = v.Max(p => p.Z); string where = $"{nm(i)} in {roomAt(ents[i].X, ents[i].Y)} at ({ents[i].X:0.00}, {ents[i].Y:0.00}, {ents[i].Z:0.00})";
            bool hung = hi > ceil - .35 || ents[i].Arch.Contains("cctv");
            // what is under its lowest points
            var feet = v.Where(p => p.Z < lo + .012).ToList(); double cx = feet.Average(p => p.X), cy = feet.Average(p => p.Y);
            var probe = feet.Select(p => new P3(p.X + (cx - p.X) * .06 + .0003, p.Y + (cy - p.Y) * .06 + .0004, p.Z)).Append(new P3(cx, cy, lo)).DistinctBy(p => ((int)(p.X * 40), (int)(p.Y * 40))).Take(80).ToList();
            var gaps = new List<double>(); foreach (var p in probe) { var h = tree.Hit(p + new P3(0, 0, .1), new P3(0, 0, -1), 5, (t, dn) => t.Ent != i && dn < 0 && Same(t.Ent, i)); gaps.Add(h.tri == null ? 5 : h.t - .1); }
            double gap = gaps.Min(); 
            if (!hung)
            {
                if (gap > .012)
                {
                    // hung on a wall? something flat within 4 cm of its back
                    double wall = 9; foreach (var p in v.Where((_, k) => k % Math.Max(1, v.Count / 60) == 0)) foreach (var d in new[] { new P3(1, 0, 0), new P3(-1, 0, 0), new P3(0, 1, 0), new P3(0, -1, 0) }) { var h = tree.Hit(p - d * .02, d, .12, (t, dn) => t.Ent != i && dn < 0 && Same(t.Ent, i)); if (h.tri != null) wall = Math.Min(wall, Math.Abs(h.t - .02)); }
                    if (wall > .08 && gap > .015) outp.Add(("float", $"{where}: {gap * 100:0.0} cm over what is under it" + (wall < 9 ? $", {wall * 100:0.0} cm off the wall" : "")));
                }
                else if (gap < -.013 && !ents[i].Arch.Contains("rug")) outp.Add(("sunk", $"{where}: {-gap * 100:0.0} cm into what is under it"));
            }
            // its edges against everything else
            var into = new Dictionary<int, (double d, P3 at)>();
            foreach (var t in byEnt[i]) foreach (var (a, b) in new[] { (t.A, t.B), (t.B, t.C), (t.C, t.A) })
                {
                    var d = b - a; double l = d.Len; if (l < .01) continue; d *= 1 / l;
                    var h = tree.Hit(a, d, l, (q, dn) => q.Ent != i && dn < 0 && Same(q.Ent, i) && !q.Glass); if (h.tri == null) continue;
                    double deep = Math.Abs((b - h.tri.A).Dot(h.tri.N)); if (deep < .02) continue;
                    // it only counts while it stays inside: how far to the way out
                    var ex = tree.Hit(a + d * (h.t + 1e-4), d, l - h.t, (q, dn) => q.Ent == h.tri.Ent && dn > 0); double run = ex.tri != null ? ex.t : l - h.t; deep = Math.Min(deep, run * Math.Abs(d.Dot(h.tri.N)));
                    if (shell(h.tri.Ent)) deep = Math.Min(deep, v.Max(p => -(p - h.tri.A).Dot(h.tri.N)));   // against a wall: how far behind its face
                    if (deep < (shell(h.tri.Ent) ? .055 : .02)) continue; if (!into.TryGetValue(h.tri.Ent, out var o) || o.d < deep) into[h.tri.Ent] = (deep, a + d * h.t);
                }
            // two things that only touch (racks in a row, units of a kitchen) are not one inside the other
            bool Touch(int o)
            {
                var w = verts[o];
                double ox = Math.Min(v.Max(p => p.X), w.Max(p => p.X)) - Math.Max(v.Min(p => p.X), w.Min(p => p.X)), oy = Math.Min(v.Max(p => p.Y), w.Max(p => p.Y)) - Math.Max(v.Min(p => p.Y), w.Min(p => p.Y)), oz = Math.Min(hi, w.Max(p => p.Z)) - Math.Max(lo, w.Min(p => p.Z));
                return Math.Min(ox, Math.Min(oy, oz)) < .02;
            }
            if (ents[i].Arch.Contains("rug") && !ents[i].Arch.Contains("drug"))
            {
                into.Clear();   // things stand on it
                var home = m.Rooms[ents[i].Room];   // but it must end before the walls of its room
                double over = Math.Max(Math.Max(home.Min[0] - v.Min(p => p.X), v.Max(p => p.X) - home.Max[0]), Math.Max(home.Min[1] - v.Min(p => p.Y), v.Max(p => p.Y) - home.Max[1])) + .1;
                if (over > .02) outp.Add(("through", $"{where} runs {over * 100:0} cm under the wall of {home.Name}"));
            }
            bool soft = ents[i].Arch.Contains("plant") || ents[i].Arch.Contains("flower") || ents[i].Arch.Contains("rug");
            foreach (var (o, x) in into) if (x.d > (soft ? .09 : .02) && !ents[o].Arch.Contains("rug") && !(ents[o].Arch.Contains("plant") && x.d < .05) && !Touch(o) && !nm(o).Contains("fx_tv") && !nm(i).Contains("fx_tv")) outp.Add(("through", $"{where} goes {x.d * 100:0} cm into {nm(o)} at {x.at}"));
        });
        foreach (var (k, t) in outp.OrderBy(t => t.Item2)) say(k, t);
    }
}
