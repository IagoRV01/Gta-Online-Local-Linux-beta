// zfight <out_prev>: finds, in the finished meshes of Isla Neón (build ... preview), what flickers and what can be seen through.
//   fights  two surfaces facing the same way, almost in the same plane, that overlap and are both in the open. How close is too
//           close depends on how far away they are drawn: a few millimetres are fine for something that only shows up close.
//   pokes   the ground coming up through roads and paving.
//   holes   places where a ray from a street, a roof or the air meets the back of a one-sided face: the game does not draw it.
// Everything is in island coordinates (x, y from the island's centre).
using System.Text.Json;
using System.Text.RegularExpressions;

static class ZFight
{
    const double WX = -4650, WY = -1250;
    class Tri { public double[] P = new double[9]; public double Nx, Ny, Nz, D, Area, X0, X1, Y0, Y1, Z0, Z1; public int Mesh; public double U0, V0, Ux, Uy, Uz, Vx, Vy, Vz, C; }
    class Mesh { public string Model, Mat, Tex; public float Lod; public bool Decal, Clear, Night, Ground, Paving; }

    static readonly List<Mesh> Meshes = new();
    static List<Tri> Tris = new();

    static void Load(string dir, Regex only)
    {
        using var js = JsonDocument.Parse(File.ReadAllBytes(Path.Combine(dir, "scene.json")));
        var root = js.RootElement; var bin = File.ReadAllBytes(Path.Combine(dir, "scene.bin")); var models = root.GetProperty("models");
        var lods = root.GetProperty("lods").EnumerateArray().Select(e => e.GetSingle()).ToArray(); int k = -1;
        foreach (var e in root.GetProperty("ents").EnumerateArray())
        {
            k++; var a = e.EnumerateArray().ToArray(); string name = a[0].GetString(); double x = a[1].GetDouble(), y = a[2].GetDouble(), z = a[3].GetDouble(), yaw = a[4].GetDouble() * Math.PI / 180;
            if (x > -3900 || z < -20 || !models.TryGetProperty(name, out var md) || only != null && !only.IsMatch(name)) continue;
            double c = Math.Cos(yaw), s = Math.Sin(yaw);
            foreach (var p in md.GetProperty("parts").EnumerateArray())
            {
                string tpl = p.GetProperty("tpl").GetString(), tex = ""; if (p.GetProperty("tex").TryGetProperty("DiffuseSampler", out var t)) tex = t.GetString();
                int mesh = Meshes.Count; string mat = (tex == "" ? tpl : tex.Replace("kit_", "")) + (tpl is "kmat" or "kmats" or "kmati" or "kgloss" ? "" : "/" + tpl);
                Meshes.Add(new Mesh { Model = name.Replace("islaneon_", ""), Mat = mat, Tex = tpl + tex, Lod = lods[k], Decal = tpl is "fhnightwin" || tpl.Contains("decal"), Clear = tpl is "fhclear" or "poolwater", Night = name.Contains("_night_"),
                    Ground = name.Contains("_ter_"), Paving = Regex.IsMatch(name, "_(road|walk|lot|air)_") });
                int nv = p.GetProperty("nv").GetInt32(), ni = p.GetProperty("ni").GetInt32(); long v = p.GetProperty("v").GetInt64(), ix = p.GetProperty("i").GetInt64();
                float F(long i, int q) => BitConverter.ToSingle(bin, (int)(v + i * 72 + q * 4));
                for (int i = 0; i + 2 < ni; i += 3)
                {
                    var tr = new Tri { Mesh = mesh }; var id = new long[3]; for (int q = 0; q < 3; q++)
                    {
                        id[q] = BitConverter.ToUInt32(bin, (int)(ix + (i + q) * 4)); double lx = F(id[q], 0), ly = F(id[q], 1);
                        tr.P[q * 3] = x - WX + lx * c - ly * s; tr.P[q * 3 + 1] = y - WY + lx * s + ly * c; tr.P[q * 3 + 2] = z + F(id[q], 2);
                    }
                    var P = tr.P; double ax = P[3] - P[0], ay = P[4] - P[1], az = P[5] - P[2], bx = P[6] - P[0], by = P[7] - P[1], bz = P[8] - P[2];
                    double nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx, l = Math.Sqrt(nx * nx + ny * ny + nz * nz); if (l < 1e-6) continue;
                    tr.Nx = nx / l; tr.Ny = ny / l; tr.Nz = nz / l; tr.Area = l / 2; tr.D = tr.Nx * P[0] + tr.Ny * P[1] + tr.Nz * P[2];
                    // texture coordinates as a linear function of the position in the plane, to tell a repeated face from a different picture
                    double d00 = ax * ax + ay * ay + az * az, d01 = ax * bx + ay * by + az * bz, d11 = bx * bx + by * by + bz * bz, den = d00 * d11 - d01 * d01; if (den < 1e-14) continue;
                    double u0 = F(id[0], 6), v0 = F(id[0], 7), du1 = F(id[1], 6) - u0, dv1 = F(id[1], 7) - v0, du2 = F(id[2], 6) - u0, dv2 = F(id[2], 7) - v0;
                    double A(double p1, double p2, double e1, double e2) => ((d11 * p1 - d01 * p2) * e1 + (d00 * p2 - d01 * p1) * e2) / den;
                    tr.Ux = A(ax, bx, du1, du2); tr.Uy = A(ay, by, du1, du2); tr.Uz = A(az, bz, du1, du2); tr.Vx = A(ax, bx, dv1, dv2); tr.Vy = A(ay, by, dv1, dv2); tr.Vz = A(az, bz, dv1, dv2); tr.U0 = u0; tr.V0 = v0; tr.C = (F(id[0], 10) + F(id[1], 10) + F(id[2], 10)) / 3;
                    tr.X0 = Math.Min(P[0], Math.Min(P[3], P[6])); tr.X1 = Math.Max(P[0], Math.Max(P[3], P[6])); tr.Y0 = Math.Min(P[1], Math.Min(P[4], P[7])); tr.Y1 = Math.Max(P[1], Math.Max(P[4], P[7])); tr.Z0 = Math.Min(P[2], Math.Min(P[5], P[8])); tr.Z1 = Math.Max(P[2], Math.Max(P[5], P[8]));
                    Tris.Add(tr);
                }
            }
        }
    }

    // ---------------------------------------------------------------- rays
    class Rays
    {
        readonly List<Tri> T; readonly int[] I; readonly List<(double[] b, int a, int e)> N = new();
        public Rays(List<Tri> t) { T = t; I = Enumerable.Range(0, t.Count).ToArray(); var ce = t.Select(q => new[] { q.P[0] + q.P[3] + q.P[6], q.P[1] + q.P[4] + q.P[7], q.P[2] + q.P[5] + q.P[8] }).ToArray(); Make(0, I.Length, ce); }
        int Make(int s, int e, double[][] ce)
        {
            var b = new[] { 1e9, 1e9, 1e9, -1e9, -1e9, -1e9 }; for (int i = s; i < e; i++) { var p = T[I[i]].P; for (int q = 0; q < 9; q++) { int a = q % 3; if (p[q] < b[a]) b[a] = p[q]; if (p[q] > b[a + 3]) b[a + 3] = p[q]; } }
            int me = N.Count; N.Add((b, s, e)); if (e - s <= 6) return me;
            int ax = 0; for (int a = 1; a < 3; a++) if (b[a + 3] - b[a] > b[ax + 3] - b[ax]) ax = a;
            var keys = new double[e - s]; var part = I[s..e]; for (int i = s; i < e; i++) keys[i - s] = ce[I[i]][ax]; Array.Sort(keys, part); part.CopyTo(I, s); int m = (s + e) / 2;
            int l = Make(s, m, ce), r = Make(m, e, ce); N[me] = (b, -l - 1, r); return me;
        }
        // first triangle on the way (or -1), its distance; skip() lets see-through things pass
        public int Hit(double ox, double oy, double oz, double dx, double dy, double dz, double max, out double best, Func<int, bool> skip = null)
        {
            Span<int> st = stackalloc int[96]; int sp = 0, got = -1; st[sp++] = 0; best = max; double ix = 1 / (dx == 0 ? 1e-12 : dx), iy = 1 / (dy == 0 ? 1e-12 : dy), iz = 1 / (dz == 0 ? 1e-12 : dz);
            while (sp > 0)
            {
                var n = N[st[--sp]]; double a = (n.b[0] - ox) * ix, b = (n.b[3] - ox) * ix, lo = Math.Min(a, b), hi = Math.Max(a, b); a = (n.b[1] - oy) * iy; b = (n.b[4] - oy) * iy; lo = Math.Max(lo, Math.Min(a, b)); hi = Math.Min(hi, Math.Max(a, b)); a = (n.b[2] - oz) * iz; b = (n.b[5] - oz) * iz; lo = Math.Max(lo, Math.Min(a, b)) - 1e-6; hi = Math.Min(hi, Math.Max(a, b)) + 1e-6;
                if (hi < Math.Max(lo, 0) || lo > best) continue; if (n.a < 0) { st[sp++] = -n.a - 1; st[sp++] = n.e; continue; }
                for (int i = n.a; i < n.e; i++)
                {
                    var p = T[I[i]].P; double e1x = p[3] - p[0], e1y = p[4] - p[1], e1z = p[5] - p[2], e2x = p[6] - p[0], e2y = p[7] - p[1], e2z = p[8] - p[2], px = dy * e2z - dz * e2y, py = dz * e2x - dx * e2z, pz = dx * e2y - dy * e2x, det = e1x * px + e1y * py + e1z * pz; if (Math.Abs(det) < 1e-12) continue;
                    double id = 1 / det, sx = ox - p[0], sy = oy - p[1], sz = oz - p[2], u = (sx * px + sy * py + sz * pz) * id; if (u < 0 || u > 1) continue; double qx = sy * e1z - sz * e1y, qy = sz * e1x - sx * e1z, qz = sx * e1y - sy * e1x, v = (dx * qx + dy * qy + dz * qz) * id; if (v < 0 || u + v > 1) continue;
                    double h = (e2x * qx + e2y * qy + e2z * qz) * id; if (h > 1e-4 && h < best && (skip == null || !skip(I[i]))) { best = h; got = I[i]; }
                }
            }
            return got;
        }
    }

    // the least distance between two things drawn from `lod` metres away
    static double Need(double lod, bool decal) => decal ? .003 : lod <= 120 ? .004 : lod <= 300 ? .009 : .018;

    static List<(double x, double y)> Clip(Tri t, Tri s, double[] ex, double[] ey, double ox, double oy, double oz)
    {
        (double, double) Pr(Tri q, int k) { double dx = q.P[k * 3] - ox, dy = q.P[k * 3 + 1] - oy, dz = q.P[k * 3 + 2] - oz; return (dx * ex[0] + dy * ex[1] + dz * ex[2], dx * ey[0] + dy * ey[1] + dz * ey[2]); }
        var p = new List<(double x, double y)> { Pr(s, 0), Pr(s, 1), Pr(s, 2) }; var c = new (double x, double y)[] { Pr(t, 0), Pr(t, 1), Pr(t, 2) };
        for (int i = 0; i < 3 && p.Count > 0; i++)
        {
            var a = c[i]; var b = c[(i + 1) % 3]; double S((double x, double y) q) => (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x); var o = new List<(double x, double y)>();
            for (int k = 0; k < p.Count; k++) { var u = p[k]; var v = p[(k + 1) % p.Count]; double su = S(u), sv = S(v); if (su >= 0) o.Add(u); if (su >= 0 != sv >= 0) { double f = su / (su - sv); o.Add((u.x + (v.x - u.x) * f, u.y + (v.y - u.y) * f)); } } p = o;
        }
        return p;
    }

    public static int Run(string dir, string[] opt)
    {
        string O(string k, string d) => opt.FirstOrDefault(a => a.StartsWith(k + "="))?[(k.Length + 1)..] ?? d; int top = int.Parse(O("top", "60")); var only = O("name", "") == "" ? null : new Regex(O("name", ""));
        var sw = System.Diagnostics.Stopwatch.StartNew(); Load(dir, only); var rays = new Rays(Tris); Console.WriteLine($"{Tris.Count} triangles, {Meshes.Count} meshes ({sw.Elapsed.TotalSeconds:0} s)");
        // --- candidates: triangles sorted into cells of the plane they lie in
        var cells = new Dictionary<(int, int, int, int), List<int>>(); const double S = 2.5, DS = .5;
        for (int i = 0; i < Tris.Count; i++)
        {
            var t = Tris[i]; if (t.Area < .002) continue; double anx = Math.Abs(t.Nx), any = Math.Abs(t.Ny), anz = Math.Abs(t.Nz); int ax = anx >= any && anx >= anz ? 0 : any >= anz ? 1 : 2, a1 = (ax + 1) % 3, a2 = (ax + 2) % 3; double nm = ax == 0 ? t.Nx : ax == 1 ? t.Ny : t.Nz, n1 = a1 == 0 ? t.Nx : a1 == 1 ? t.Ny : t.Nz, n2 = a2 == 0 ? t.Nx : a2 == 1 ? t.Ny : t.Nz;
            double lo1 = Math.Min(t.P[a1], Math.Min(t.P[a1 + 3], t.P[a1 + 6])), hi1 = Math.Max(t.P[a1], Math.Max(t.P[a1 + 3], t.P[a1 + 6])), lo2 = Math.Min(t.P[a2], Math.Min(t.P[a2 + 3], t.P[a2 + 6])), hi2 = Math.Max(t.P[a2], Math.Max(t.P[a2 + 3], t.P[a2 + 6])), lo = Math.Min(t.P[ax], Math.Min(t.P[ax + 3], t.P[ax + 6])), hi = Math.Max(t.P[ax], Math.Max(t.P[ax + 3], t.P[ax + 6]));
            for (int u = (int)Math.Floor(lo1 / S); u <= (int)Math.Floor(hi1 / S); u++) for (int v = (int)Math.Floor(lo2 / S); v <= (int)Math.Floor(hi2 / S); v++)
            {
                double c1 = (u + .5) * S, c2 = (v + .5) * S, d = (t.D - n1 * c1 - n2 * c2) / nm, sp = (Math.Abs(n1 / nm) + Math.Abs(n2 / nm)) * S / 2 + .02, z0 = Math.Max(lo - .02, d - sp), z1 = Math.Min(hi + .02, d + sp);
                for (int w = (int)Math.Floor(z0 / DS); w <= (int)Math.Floor(z1 / DS); w++) { var key = (ax + (nm < 0 ? 3 : 0), u, v, w); if (!cells.TryGetValue(key, out var l)) cells[key] = l = new(); l.Add(i); }
            }
        }
        Console.WriteLine($"{cells.Count} cells ({sw.Elapsed.TotalSeconds:0} s)");
        var seen = new System.Collections.Concurrent.ConcurrentDictionary<long, byte>(); var found = new System.Collections.Concurrent.ConcurrentBag<(int a, int b, double area, double gap, double x, double y, double z)>();
        Parallel.ForEach(cells.Values, new ParallelOptions { MaxDegreeOfParallelism = 12 }, l =>
        {
            for (int i = 0; i < l.Count; i++) for (int j = i + 1; j < l.Count; j++)
            {
                var a = Tris[l[i]]; var b = Tris[l[j]]; if (a.X0 > b.X1 + .02 || b.X0 > a.X1 + .02 || a.Y0 > b.Y1 + .02 || b.Y0 > a.Y1 + .02 || a.Z0 > b.Z1 + .02 || b.Z0 > a.Z1 + .02) continue; if (a.Nx * b.Nx + a.Ny * b.Ny + a.Nz * b.Nz < .9985) continue; var ma = Meshes[a.Mesh]; var mb = Meshes[b.Mesh]; double need = Need(Math.Min(ma.Lod, mb.Lod), ma.Decal || mb.Decal);
                if (ma.Night && mb.Night && ma.Tex == mb.Tex) continue;   // (two glows of the same colour)
                double d0 = a.Nx * b.P[0] + a.Ny * b.P[1] + a.Nz * b.P[2] - a.D, d1 = a.Nx * b.P[3] + a.Ny * b.P[4] + a.Nz * b.P[5] - a.D, d2 = a.Nx * b.P[6] + a.Ny * b.P[7] + a.Nz * b.P[8] - a.D; if (Math.Min(d0, Math.Min(d1, d2)) > need || Math.Max(d0, Math.Max(d1, d2)) < -need) continue;
                if (!seen.TryAdd((long)Math.Min(l[i], l[j]) * 1000003 * 4099 + Math.Max(l[i], l[j]), 0)) continue;
                double exx = a.P[3] - a.P[0], exy = a.P[4] - a.P[1], exz = a.P[5] - a.P[2], el = Math.Sqrt(exx * exx + exy * exy + exz * exz); var ex = new[] { exx / el, exy / el, exz / el }; var ey = new[] { a.Ny * ex[2] - a.Nz * ex[1], a.Nz * ex[0] - a.Nx * ex[2], a.Nx * ex[1] - a.Ny * ex[0] };
                var c = Clip(a, b, ex, ey, a.P[0], a.P[1], a.P[2]); if (c.Count < 3) continue; double ar = 0, cx = 0, cy = 0; for (int k = 0; k < c.Count; k++) { var p = c[k]; var q = c[(k + 1) % c.Count]; ar += p.x * q.y - q.x * p.y; cx += p.x; cy += p.y; } ar /= 2; if (ar < .004) continue; cx /= c.Count; cy /= c.Count;
                double x = a.P[0] + ex[0] * cx + ey[0] * cy, y = a.P[1] + ex[1] * cx + ey[1] * cy, z = a.P[2] + ex[2] * cx + ey[2] * cy, g = (b.D - b.Nx * x - b.Ny * y - b.Nz * z) / (a.Nx * b.Nx + a.Ny * b.Ny + a.Nz * b.Nz); if (Math.Abs(g) > need) continue;
                if (ma.Tex == mb.Tex && Math.Abs(g) < .03)
                {   // the same picture in the same place: nothing to see
                    double Uv(Tri t, bool u) => u ? t.U0 + (x - t.P[0]) * t.Ux + (y - t.P[1]) * t.Uy + (z - t.P[2]) * t.Uz : t.V0 + (x - t.P[0]) * t.Vx + (y - t.P[1]) * t.Vy + (z - t.P[2]) * t.Vz; double du = Uv(a, true) - Uv(b, true), dv = Uv(a, false) - Uv(b, false); du -= Math.Round(du); dv -= Math.Round(dv); if (Math.Abs(du) < .03 && Math.Abs(dv) < .03 && Math.Abs(a.C - b.C) < .16) continue;
                }
                // in the open? some ray out of the upper one gets away without meeting anything
                double off = Math.Max(0, g) + .004; bool open = false; for (int k = 0; k < 14 && !open; k++) { double r = Math.Sqrt((k + .5) / 14), an = k * 2.399963, h = Math.Sqrt(1 - r * r), e1 = r * Math.Cos(an), e2 = r * Math.Sin(an), dx = ex[0] * e1 + ey[0] * e2 + a.Nx * h, dy = ex[1] * e1 + ey[1] * e2 + a.Ny * h, dz = ex[2] * e1 + ey[2] * e2 + a.Nz * h; open = rays.Hit(x + a.Nx * off, y + a.Ny * off, z + a.Nz * off, dx, dy, dz, 5, out _, q => Meshes[Tris[q].Mesh].Clear) < 0; }
                if (open) found.Add((l[i], l[j], ar, g, x, y, z));
            }
        });
        Console.WriteLine($"{seen.Count} close pairs ({sw.Elapsed.TotalSeconds:0} s)"); var F = found.ToList(); Console.WriteLine($"FIGHTS {F.Count} overlaps, {F.Sum(f => f.area):0} m2 ({sw.Elapsed.TotalSeconds:0} s)");
        string Fam(string m) => Regex.Replace(m, @"\d+(_\d+)*", "#");
        foreach (var g in F.GroupBy(f => { var a = Meshes[Tris[f.a].Mesh]; var b = Meshes[Tris[f.b].Mesh]; string p = Fam(a.Model) + ":" + a.Mat, q = Fam(b.Model) + ":" + b.Mat; return string.CompareOrdinal(p, q) < 0 ? p + "  |  " + q : q + "  |  " + p; }).OrderByDescending(g => g.Sum(f => f.area)).Take(top))
        {
            var big = g.OrderByDescending(f => f.area).First(); var bs = g.Select(f => Meshes[Tris[f.a].Mesh].Model).Distinct().Take(4); Console.WriteLine($"  {g.Sum(f => f.area),8:0.00} m2 {g.Count(),5}x  gap {g.Min(f => Math.Abs(f.gap)) * 1000:0.0}-{g.Max(f => Math.Abs(f.gap)) * 1000:0.0} mm  {g.Key}   n=({Tris[big.a].Nx:0.0},{Tris[big.a].Ny:0.0},{Tris[big.a].Nz:0.0}) at {big.x:0.0},{big.y:0.0},{big.z:0.00}  [{string.Join(" ", bs)}]");
        }
        Pokes(rays); if (O("holes", "1") == "1") Holes(rays, top, int.Parse(O("rays", "6000"))); Console.WriteLine($"done ({sw.Elapsed.TotalSeconds:0} s)"); return F.Count > 0 ? 1 : 0;
    }

    static void Pokes(Rays rays)
    {   // from under every piece of paving, straight up: the ground must not be there
        var o = new System.Collections.Concurrent.ConcurrentBag<(int p, double x, double y, double z, double h, double area)>();
        Parallel.For(0, Tris.Count, new ParallelOptions { MaxDegreeOfParallelism = 12 }, i =>
        {
            var t = Tris[i]; if (!Meshes[t.Mesh].Paving || t.Nz < .8) return; foreach (var (a, b, c) in new[] { (.34, .33, .33), (.8, .1, .1), (.1, .8, .1), (.1, .1, .8) }) { double x = t.P[0] * a + t.P[3] * b + t.P[6] * c, y = t.P[1] * a + t.P[4] * b + t.P[7] * c, z = t.P[2] * a + t.P[5] * b + t.P[8] * c; int q = rays.Hit(x, y, z - .015, 0, 0, 1, 1.2, out double h, k => !Meshes[Tris[k].Mesh].Ground); if (q >= 0) o.Add((i, x, y, z, h - .015, t.Area / 4)); }
        });
        Console.WriteLine($"POKES {o.Count}, {o.Sum(p => p.area):0} m2"); foreach (var g in o.GroupBy(p => (Meshes[Tris[p.p].Mesh].Model, Meshes[Tris[p.p].Mesh].Mat)).OrderByDescending(g => g.Sum(p => p.area)).Take(25)) { var b = g.OrderByDescending(p => p.h).First(); Console.WriteLine($"  {g.Sum(p => p.area),8:0.00} m2 {g.Key}  up to {b.h:0.00} m at {b.x:0.0},{b.y:0.0},{b.z:0.00}"); }
    }

    static void Holes(Rays rays, int top, int perEye)
    {   // eyes along the streets, over the roofs and out at sea; a back face first on the way is a hole (unless it is two-sided: a twin just behind it)
        var eyes = new List<(double x, double y, double z)>(); var r = new Random(5);
        for (double x = -700; x <= 700; x += 28) for (double y = -640; y <= 640; y += 28)
        {
            double jx = x + r.NextDouble() * 14, jy = y + r.NextDouble() * 14; int q = rays.Hit(jx, jy, 400, 0, 0, -1, 500, out double h); if (q < 0) { if (r.Next(4) == 0) eyes.Add((jx, jy, 3)); continue; } double z = 400 - h; eyes.Add((jx, jy, z + 1.7)); if (r.Next(2) == 0) eyes.Add((jx, jy, z + 9 + r.NextDouble() * 25));
        }
        var o = new System.Collections.Concurrent.ConcurrentBag<(int t, double x, double y, double z, double d, double ex, double ey, double ez)>();
        Parallel.For(0, eyes.Count, new ParallelOptions { MaxDegreeOfParallelism = 12 }, k =>
        {
            var e = eyes[k]; var rn = new Random(k); for (int i = 0; i < perEye; i++)
            {
                double s = rn.NextDouble() * 1.5 - .75, c = Math.Sqrt(1 - s * s), a = rn.NextDouble() * Math.PI * 2, dx = c * Math.Cos(a), dy = c * Math.Sin(a); int q = rays.Hit(e.x, e.y, e.z, dx, dy, s, 220, out double h, w => Meshes[Tris[w].Mesh].Clear || Meshes[Tris[w].Mesh].Night); if (q < 0) continue;
                var t = Tris[q]; if (t.Nx * dx + t.Ny * dy + t.Nz * s < .02) continue; int q2 = rays.Hit(e.x, e.y, e.z, dx, dy, s, h + .02, out _, w => { var z = Tris[w]; return Meshes[z.Mesh].Clear || Meshes[z.Mesh].Night || z.Nx * dx + z.Ny * dy + z.Nz * s > 0; }); if (q2 >= 0) continue;
                o.Add((q, e.x + dx * h, e.y + dy * h, e.z + s * h, h, e.x, e.y, e.z));
            }
        });
        // what one is standing inside of is not a hole: an eye that sees mostly backs is inside something
        var inside = o.GroupBy(p => (p.ex, p.ey, p.ez)).Where(g => g.Count() > perEye * .2).Select(g => g.Key).ToHashSet(); var L = o.Where(p => !inside.Contains((p.ex, p.ey, p.ez))).ToList();
        Console.WriteLine($"HOLES {L.Count} rays of {eyes.Count - inside.Count} eyes ({inside.Count} inside something)"); foreach (var g in L.GroupBy(p => (Meshes[Tris[p.t].Mesh].Model, Meshes[Tris[p.t].Mesh].Mat, n: ((int)Math.Round(Tris[p.t].Nx * 2), (int)Math.Round(Tris[p.t].Ny * 2), (int)Math.Round(Tris[p.t].Nz * 2)))).OrderByDescending(g => g.Count()).Take(top)) { var b = g.OrderBy(p => p.d).First(); Console.WriteLine($"  {g.Count(),6}  {g.Key.Model}:{g.Key.Mat} back of n={g.Key.n}  at {b.x:0.0},{b.y:0.0},{b.z:0.00} from {b.ex:0.0},{b.ey:0.0},{b.ez:0.0}"); }
    }
}
