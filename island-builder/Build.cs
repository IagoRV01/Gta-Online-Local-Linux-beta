// Builds Isla Neón as a real GTA V map DLC (dlc.rpf): terrain with Cayo Perico's terrain shaders,
// asphalt roads, buildings with the textures of El Rubio's mansion, a pier, collisions and props.
// Geometry is written as CodeWalker XML and converted with CodeWalker.Core.
using CodeWalker.GameFiles;
using CodeWalker.Utils;
using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Xml;

static partial class Build
{
    // ---------------------------------------------------------------- World placement (must match GoriOnline.asi)
    const double S = 10;                       // metres per website tile
    const double WX = -4650, WY = -1250;       // island centre in GTA world space
    const double GS = 4;                       // terrain grid spacing (m)
    const int CELLS = 430;                     // grid cells per side (1720 m)
    const int CHUNK = 54;                      // cells per terrain chunk
    static readonly double G0 = -CELLS * GS / 2;

    static JsonElement J;
    static int TN;
    static byte[] Tiles;
    static float[,] H;                         // terrain height per grid vertex
    static float[,] RoadD;                     // distance to the nearest road edge (negative = on the road)
    static float[,] Flat;                      // 1 where the ground was flattened (city, airstrip...)

    static string Tpl = "templates";
    static readonly CultureInfo IC = CultureInfo.InvariantCulture;
    static string F(double v) => v.ToString("0.0####", IC);

    // collision material ids (materials.dat order)
    // M_WATER: a pool's water surface. GTA's pools are not in water.xml: their surface is a collision child flagged MAP_RIVER
    // with the WATER material (Michael's pool, bh1_48_0.ybn); BoundsXml writes those triangles as such a child
    const int M_WATER = 125;
    const int M_CONCRETE = 1, M_TARMAC = 4, M_ROCK = 9, M_SAND_LOOSE = 18, M_SAND_WET = 20, M_SAND_UNDER = 22, M_DIRT = 35, M_GRASS = 47, M_WOOD = 70, M_PLASTER = 101;

    // ---------------------------------------------------------------- Helpers: tiles <-> local metres
    static double LX(double tx) => (tx - 80) * S;
    static double LY(double ty) => -(ty - 80) * S;
    static double TX(double lx) => 80 + lx / S;
    static double TY(double ly) => 80 - ly / S;
    static double GX(int i) => G0 + i * GS;
    static int Tile(double tx, double ty) { int x = (int)Math.Floor(tx), y = (int)Math.Floor(ty); return x < 0 || y < 0 || x >= TN || y >= TN ? 0 : Tiles[y * TN + x]; }
    static double Smooth(double t) { t = Math.Clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    static double Lerp(double a, double b, double t) => a + (b - a) * t;

    static double Hash(int x, int y) { unchecked { int h = x * 374761393 + y * 668265263; h = (h ^ (h >> 13)) * 1274126177; return ((uint)(h ^ (h >> 16))) / 4294967296.0; } }
    static double Noise(double x, double y)
    {
        int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y);
        double fx = x - xi, fy = y - yi, u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
        double a = Hash(xi, yi), b = Hash(xi + 1, yi), c = Hash(xi, yi + 1), d = Hash(xi + 1, yi + 1);
        return Lerp(Lerp(a, b, u), Lerp(c, d, u), v) * 2 - 1;
    }
    // Noise and Fbm only give -1..0 (the sign shift in Hash): the relief was made with that, so it stays; what is picked by noise uses these, -1..1 round 0
    static double NoiseC(double x, double y) => Noise(x, y) * 2 + 1;
    static double FbmC(double x, double y) => Fbm(x, y) * 2 + .9375;
    static double Fbm(double x, double y) { double s = 0, a = 0.5, f = 1; for (int i = 0; i < 4; i++) { s += Noise(x * f, y * f) * a; f *= 2.03; a *= 0.5; } return s; }






    // ---------------------------------------------------------------- Roads
    class Road { public string Kind, Name; public List<(double x, double y)> P = new(); public List<double> Z = new(); public double W; public int Id; }
    static List<Road> Roads = new();

    static double SampleH(double lx, double ly)
    {
        double fi = (lx - G0) / GS, fj = (ly - G0) / GS;
        int i = Math.Clamp((int)fi, 0, CELLS - 1), j = Math.Clamp((int)fj, 0, CELLS - 1);
        double u = fi - i, v = fj - j;
        return Lerp(Lerp(H[i, j], H[i + 1, j], u), Lerp(H[i, j + 1], H[i + 1, j + 1], u), v);
    }



    // Distance from a grid vertex to the roads (and the road height there), with a coarse bucket grid


    // ---------------------------------------------------------------- Terrain heightfield

    static double VillaZ, RunwayZ, LookoutZ;

    // ---------------------------------------------------------------- Mesh building
    class V { public V Glow() { var g = (V)MemberwiseClone(); g.C0 = new[] { 255, 255, 255, C0[3] }; return g; } public double X, Y, Z, NX, NY, NZ = 1; public int[] C0 = { 255, 255, 255, 255 }, C1 = { 0, 0, 0, 255 }; public double U0, V0, U1, V1, U2, V2 = 1, U3, V3, TX = 1, TY, TZ, TW = 1; }
    class Part { public string Tpl; public Dictionary<string, string> Tex = new(); public List<V> Verts = new(); public List<int> Idx = new(); }
    class Model
    {
        public string Name, Txd; public double OX, OY, OZ; public float Lod = 1500;
        public uint TimeFlags;   // != 0: a CTimeArchetypeDef shown only in those hours (bit n = hour n), e.g. the night windows
        public List<Part> Parts = new();
        public List<Light> Lights = new(); public Coll Phys;      // Phys: the model brings its own collision (metres from its origin)
        public string Clips; public (double du, double dv) Scroll;   // a clip dictionary with this model's moving texture (IslaVolcano.cs YcdXml)
        public Part Get(string tpl, Dictionary<string, string> tex = null)
        {
            if (tpl == "stucco" && KitOf(tex) is Mat km) tpl = km.Tpl;   // our own materials bring their own shader
            string key = tpl + "|" + (tex == null ? "" : string.Join(",", tex.Select(k => k.Key + "=" + k.Value)));
            var p = Parts.FirstOrDefault(q => q.Tpl + "|" + string.Join(",", q.Tex.Select(k => k.Key + "=" + k.Value)) == key);
            if (p == null) { p = new Part { Tpl = tpl }; if (tex != null) p.Tex = tex; Parts.Add(p); }
            return p;
        }
    }
    // Collision geometry per terrain chunk (world coords) + material per triangle
    class Coll { public List<(double, double, double)> Vs = new(); public List<(int, int, int, int)> Tris = new(); }
    static Dictionary<(int, int), Coll> Colls = new();
    static (int, int)? CollKey;   // forces a collision chunk (the villa garage, far from the island)
    static Coll CollAt(double lx, double ly) { if (CollKey is (int, int) ck) return Colls.TryGetValue(ck, out var kc) ? kc : Colls[ck] = new Coll(); int ci = Math.Clamp((int)((lx - G0) / GS) / CHUNK, 0, 7), cj = Math.Clamp((int)((ly - G0) / GS) / CHUNK, 0, 7); return Colls.TryGetValue((ci, cj), out var c) ? c : Colls[(ci, cj)] = new Coll(); }
    static List<Model> Models = new();
    static List<(string arch, double x, double y, double z, double yaw, float lod)> Ents = new();

    static void Quad(Part p, V a, V b, V c, V d) { int n = p.Verts.Count; p.Verts.AddRange(new[] { a, b, c, d }); p.Idx.AddRange(new[] { n, n + 1, n + 2, n, n + 2, n + 3 }); }
    // Flat textured quad from 4 corners (counter-clockwise seen from the front), uv in metres/scale
    static V Vx(double x, double y, double z, double nx, double ny, double nz, double u, double v, double tx, double ty, double tz, int[] c0 = null)
        => new V { X = x, Y = y, Z = z, NX = nx, NY = ny, NZ = nz, U0 = u, V0 = v, U1 = u, V1 = v, U2 = 0, V2 = 1, TX = tx, TY = ty, TZ = tz, TW = 1, C0 = c0 ?? new[] { 220, 0, 0, 255 } };
    static void Rect(Part p, double ax, double ay, double az, double ux, double uy, double uz, double vx, double vy, double vz, double us, double vs, double u0 = 0, double v0 = 0, double u1 = -1, double v1 = -1, int[] c0 = null)
    {
        // corners: a, a+U, a+U+V, a+V ; normal = U x V
        double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, nl = Math.Sqrt(nx * nx + ny * ny + nz * nz) + 1e-9;
        nx /= nl; ny /= nl; nz /= nl;
        double ul = Math.Sqrt(ux * ux + uy * uy + uz * uz), vl = Math.Sqrt(vx * vx + vy * vy + vz * vz);
        if (u1 < 0 && KitOf(p.Tex) is Mat km) { us = km.US; vs = km.VS; } double tu = ul / us, tv = vl / vs;
        double U0v = u0, V0v = v0, U1v = u1 < 0 ? u0 + tu : u1, V1v = v1 < 0 ? v0 + tv : v1;
        double tx = ux / ul, ty = uy / ul, tz = uz / ul;
        Quad(p, Vx(ax, ay, az, nx, ny, nz, U0v, V1v, tx, ty, tz, c0), Vx(ax + ux, ay + uy, az + uz, nx, ny, nz, U1v, V1v, tx, ty, tz, c0),
                Vx(ax + ux + vx, ay + uy + vy, az + uz + vz, nx, ny, nz, U1v, V0v, tx, ty, tz, c0), Vx(ax + vx, ay + vy, az + vz, nx, ny, nz, U0v, V0v, tx, ty, tz, c0));
    }
    static void CollBox(double x0, double y0, double z0, double x1, double y1, double z1, int mat)
    {
        var c = CollAt((x0 + x1) / 2, (y0 + y1) / 2);
        int b = c.Vs.Count;
        double[] xs = { x0, x1 }, ys = { y0, y1 }, zs = { z0, z1 };
        for (int k = 0; k < 8; k++) c.Vs.Add((WX + xs[k & 1], WY + ys[(k >> 1) & 1], zs[k >> 2]));
        // faces with outward normals (counter-clockwise from outside)
        int[][] f = { new[] { 0, 2, 3, 1 }, new[] { 4, 5, 7, 6 }, new[] { 0, 1, 5, 4 }, new[] { 2, 6, 7, 3 }, new[] { 0, 4, 6, 2 }, new[] { 1, 3, 7, 5 } };
        foreach (var q in f) { c.Tris.Add((b + q[0], b + q[1], b + q[2], mat)); c.Tris.Add((b + q[0], b + q[2], b + q[3], mat)); }
    }

    // ---------------------------------------------------------------- Terrain chunks

    static void BuildTerrain()
    {
        var cls = new int[CELLS + 1, CELLS + 1]; ClsMap = null;
        for (int i = 0; i <= CELLS; i++) for (int j = 0; j <= CELLS; j++) cls[i, j] = Classify(i, j);
        string[] tpl = { "land", "sand", "rock" };
        string[] txd = { "h4_mph4_ter02_terr", "h4_mph4_ter03", "h4_mph4_ter01_islandx_terrain_01" };
        int nch = (CELLS + CHUNK - 1) / CHUNK;
        for (int ci = 0; ci < nch; ci++) for (int cj = 0; cj < nch; cj++)
        {
            int i0 = ci * CHUNK, i1 = Math.Min(CELLS, i0 + CHUNK), j0 = cj * CHUNK, j1 = Math.Min(CELLS, j0 + CHUNK);
            double maxH = -99; for (int i = i0; i <= i1; i++) for (int j = j0; j <= j1; j++) maxH = Math.Max(maxH, H[i, j]);
            if (maxH < -22) continue;
            double ox = (GX(i0) + GX(i1)) / 2, oy = (GX(j0) + GX(j1)) / 2;
            var models = new Model[3];
            var vmap = new Dictionary<(int, int, int), int>(); var emap = new Dictionary<(int, int, int, int, int), int>();
            var coll = Colls.TryGetValue((ci, cj), out var cc) ? cc : Colls[(ci, cj)] = new Coll();
            var cmap = new Dictionary<(int, int), int>();
            int CV(int i, int j) { if (!cmap.TryGetValue((i, j), out int k)) { k = coll.Vs.Count; coll.Vs.Add((WX + GX(i), WY + GX(j), H[i, j])); cmap[(i, j)] = k; } return k; }
            for (int i = i0; i < i1; i++) for (int j = j0; j < j1; j++)
            {
                // two triangles per cell, counter-clockwise from above
                foreach (var t in new[] { new[] { (i, j), (i + 1, j), (i + 1, j + 1) }, new[] { (i, j), (i + 1, j + 1), (i, j + 1) } })
                {
                    int[] c = t.Select(q => cls[q.Item1, q.Item2]).ToArray();
                    if (TerCutNear(t)) { CutTerrain(t, c, mm => models[mm] ??= new Model { Name = $"islaneon_ter_{ci}_{cj}_{tpl[mm]}", Txd = txd[mm], OX = ox, OY = oy, OZ = 0, Lod = 3000 }, tpl, coll, ox, oy); continue; }
                    int m = c.Contains(1) && c.Count(z => z == 1) >= 2 ? 1 : c.Contains(2) && c.Count(z => z == 2) >= 2 ? 2 : c.Contains(1) ? 1 : c.Contains(2) ? 2 : 0;
                    // where two materials meet, the triangle is cut along an irregular line instead of giving it whole to one of them
                    int KV(int mm, (int, int) q) { var pt = Of(mm).Get(tpl[mm]); if (!vmap.TryGetValue((mm, q.Item1, q.Item2), out int k)) { k = pt.Verts.Count; pt.Verts.Add(TerrainVertex(q.Item1, q.Item2, mm, ox, oy)); vmap[(mm, q.Item1, q.Item2)] = k; } return k; }
                    int KM_(int mm, (int, int) p, (int, int) q)
                    {
                        if (p.CompareTo(q) > 0) (p, q) = (q, p); var key = (mm, p.Item1, p.Item2, q.Item1, q.Item2); if (emap.TryGetValue(key, out int k)) return k; var pt = Of(mm).Get(tpl[mm]); double f = ClassCut(p, q);
                        var A = TerrainVertex(p.Item1, p.Item2, mm, ox, oy); var B = TerrainVertex(q.Item1, q.Item2, mm, ox, oy); double L(double u, double v) => u + (v - u) * f; int[] LI(int[] u, int[] v) => u.Select((w, n) => (int)Math.Round(L(w, v[n]))).ToArray();
                        k = pt.Verts.Count; pt.Verts.Add(new V { X = L(A.X, B.X), Y = L(A.Y, B.Y), Z = L(A.Z, B.Z), NX = L(A.NX, B.NX), NY = L(A.NY, B.NY), NZ = L(A.NZ, B.NZ), TX = L(A.TX, B.TX), TY = L(A.TY, B.TY), TZ = L(A.TZ, B.TZ), TW = 1, U0 = L(A.U0, B.U0), V0 = L(A.V0, B.V0), U1 = L(A.U1, B.U1), V1 = L(A.V1, B.V1), C0 = LI(A.C0, B.C0), C1 = LI(A.C1, B.C1) }); emap[key] = k; return k;
                    }
                    Model Of(int mm) => models[mm] ??= new Model { Name = $"islaneon_ter_{ci}_{cj}_{tpl[mm]}", Txd = txd[mm], OX = ox, OY = oy, OZ = 0, Lod = 3000 };
                    if (c.Distinct().Count() == 2)
                    {
                        int odd = c[0] == c[1] ? 2 : c[0] == c[2] ? 1 : 0; var (q0, q1, q2) = (t[odd], t[(odd + 1) % 3], t[(odd + 2) % 3]); int ma = c[odd], mb = c[(odd + 1) % 3];
                        Of(ma).Get(tpl[ma]).Idx.AddRange(new[] { KV(ma, q0), KM_(ma, q0, q1), KM_(ma, q0, q2) }); Of(mb).Get(tpl[mb]).Idx.AddRange(new[] { KM_(mb, q0, q1), KV(mb, q1), KV(mb, q2), KM_(mb, q0, q1), KV(mb, q2), KM_(mb, q0, q2) });
                    }
                    else foreach (var q in t) Of(m).Get(tpl[m]).Idx.Add(KV(m, q));
                    // collision material
                    double rd = t.Min(q => RoadD[q.Item1, q.Item2]), hmin = t.Min(q => H[q.Item1, q.Item2]);
                    int mat = rd < 0.5 ? M_TARMAC : m == 2 ? M_ROCK : m == 1 ? (hmin < 0 ? M_SAND_UNDER : hmin < 1.2 ? M_SAND_WET : M_SAND_LOOSE) : (Flat[t[0].Item1, t[0].Item2] > 0.7 || rd < 6 ? M_DIRT : M_GRASS);
                    coll.Tris.Add((CV(t[0].Item1, t[0].Item2), CV(t[1].Item1, t[1].Item2), CV(t[2].Item1, t[2].Item2), mat));
                }
            }
            foreach (var md in models) if (md != null) { Models.Add(md); Ents.Add((md.Name, WX + ox, WY + oy, 0, 0, 3000)); }
        }
    }
    // the ground is cut exactly along the pools' outlines (a pool sits in a hole of its own size: nothing to look into or climb under beside it)
    static List<(NetTopologySuite.Geometries.Geometry g, NetTopologySuite.Geometries.Envelope e)> TerCuts;
    static bool TerCutNear((int, int)[] t)
    {
        TerCuts ??= PoolHoles.Select(h => (h, h.EnvelopeInternal)).ToList(); double x0 = t.Min(q => GX(q.Item1)), x1 = t.Max(q => GX(q.Item1)), y0 = t.Min(q => GX(q.Item2)), y1 = t.Max(q => GX(q.Item2)); var e = new NetTopologySuite.Geometries.Envelope(x0, x1, y0, y1);
        return TerCuts.Any(c => c.e.Intersects(e) && c.g.Intersects(TriG(t)));
    }
    static NetTopologySuite.Geometries.Geometry TriG((int, int)[] t) => PolyG(t.Select(q => (GX(q.Item1), GX(q.Item2))));
    static void CutTerrain((int, int)[] t, int[] c, Func<int, Model> of, string[] tpl, Coll coll, double ox, double oy)
    {
        var g = TriG(t); var e = g.EnvelopeInternal; foreach (var h in TerCuts) if (h.e.Intersects(e)) g = g.Difference(h.g); if (g.IsEmpty) return;
        int m = c.Contains(1) ? 1 : c.Contains(2) ? 2 : 0; var pt = of(m).Get(tpl[m]); var v = t.Select(q => TerrainVertex(q.Item1, q.Item2, m, ox, oy)).ToArray();
        double ax = GX(t[0].Item1), ay = GX(t[0].Item2), bx = GX(t[1].Item1) - ax, by = GX(t[1].Item2) - ay, dx = GX(t[2].Item1) - ax, dy = GX(t[2].Item2) - ay, det = bx * dy - by * dx;
        foreach (var p in Polys(g)) foreach (var (q0, q1, q2) in Triangulate(p, 20))
        {
            int n = pt.Verts.Count, k = coll.Vs.Count;
            foreach (var q in new[] { q0, q1, q2 })
            {
                double w1 = ((q.X - ax) * dy - (q.Y - ay) * dx) / det, w2 = (bx * (q.Y - ay) - by * (q.X - ax)) / det, w0 = 1 - w1 - w2; double L(Func<V, double> f) => f(v[0]) * w0 + f(v[1]) * w1 + f(v[2]) * w2; int[] I(Func<V, int[]> f) => Enumerable.Range(0, 4).Select(i => (int)Math.Clamp(Math.Round(f(v[0])[i] * w0 + f(v[1])[i] * w1 + f(v[2])[i] * w2), 0, 255)).ToArray();
                double z = L(a => a.Z); pt.Verts.Add(new V { X = q.X - ox, Y = q.Y - oy, Z = z, NX = L(a => a.NX), NY = L(a => a.NY), NZ = L(a => a.NZ), TX = L(a => a.TX), TY = L(a => a.TY), TZ = L(a => a.TZ), TW = 1, U0 = L(a => a.U0), V0 = L(a => a.V0), U1 = L(a => a.U1), V1 = L(a => a.V1), U3 = L(a => a.U3), V3 = L(a => a.V3), C0 = I(a => a.C0), C1 = I(a => a.C1) });
                coll.Vs.Add((WX + q.X, WY + q.Y, z));
            }
            pt.Idx.AddRange(new[] { n, n + 1, n + 2 }); coll.Tris.Add((k, k + 1, k + 2, m == 2 ? M_ROCK : m == 1 ? M_SAND_LOOSE : M_GRASS));
        }
    }
    // the game counts a mesh's indices in 16 bits: past 65535 it reads index data as a pointer and closes (D3D11.DLL, seen 2026-12-22)
    static void SplitBig(Model md, int max = 60000)
    {
        for (int n = 0; n < md.Parts.Count; n++)
        {
            var p = md.Parts[n]; if (p.Idx.Count <= max && p.Verts.Count <= 65000) continue;
            var cut = new List<Part>(); Part c = null; Dictionary<int, int> map = null;
            for (int t = 0; t < p.Idx.Count; t += 3)
            {
                if (c == null || c.Idx.Count + 3 > max || c.Verts.Count + 3 > 65000) { cut.Add(c = new Part { Tpl = p.Tpl, Tex = p.Tex }); map = new(); }
                for (int k = 0; k < 3; k++) { int v = p.Idx[t + k]; if (!map.TryGetValue(v, out int w)) { map[v] = w = c.Verts.Count; c.Verts.Add(p.Verts[v]); } c.Idx.Add(w); }
            }
            md.Parts.RemoveAt(n); md.Parts.InsertRange(n, cut); n += cut.Count - 1; Console.WriteLine($"split {md.Name} {p.Tpl}: {p.Idx.Count} indices in {cut.Count}");
        }
    }
    static V TerrainVertex(int i, int j, int m, double ox, double oy)
    {
        double x = GX(i), y = GX(j), h = H[i, j];
        double hx = (H[Math.Min(i + 1, CELLS), j] - H[Math.Max(i - 1, 0), j]) / (2 * GS), hy = (H[i, Math.Min(j + 1, CELLS)] - H[i, Math.Max(j - 1, 0)]) / (2 * GS);
        double nl = Math.Sqrt(hx * hx + hy * hy + 1), tl = Math.Sqrt(1 + hx * hx);
        var v = new V { X = x - ox, Y = y - oy, Z = h, NX = -hx / nl, NY = -hy / nl, NZ = 1 / nl, TX = 1 / tl, TY = 0, TZ = hx / tl, TW = 1 };
        double vs = m == 2 ? (Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY)) < VR ? 1 / 21.0 : 1 / 13.0) : m == 1 ? 1 / 7.0 : 1 / 8.0, wx = Fbm(x * .015, y * .015) * 6, wy = Fbm(x * .015 + 40, y * .015 - 9) * 6, vr = Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY));   // bent coordinates hide the repeats; on the cone rock runs down the slope
        if (m == 2 && Math.Abs(hx) + Math.Abs(hy) > .5 && vr > VR) { bool ax = Math.Abs(hx) > Math.Abs(hy); v.U0 = (ax ? y : x) * vs; v.V0 = (-h * 1.1 + (ax ? x : y) * .15) * vs; } else { v.U0 = (x + wx) * vs; v.V0 = (y + wy) * vs; } v.U1 = x * 0.011; v.V1 = y * 0.011; v.U3 = v.U0; v.V3 = v.V0;
        double n = NoiseC(x * 0.025, y * 0.025), n2 = NoiseC(x * 0.06 + 31, y * 0.06 - 17);
        int look = (int)Math.Clamp(128 + n2 * 127, 0, 255);
        var (G, B) = Layers(i, j, m);   // layer selection: (0,0) layer0, (0,1) layer1, (1,0) layer2, (1,1) layer3
        v.C0 = new[] { 255, 0, 255, look };
        v.C1 = new[] { 0, (int)(G * 255), (int)(B * 255), 255 };
        return v;
    }

    // ---------------------------------------------------------------- Roads, sidewalks


    // ---------------------------------------------------------------- Buildings
    static readonly int[] Lit = { 160, 255, 0, 255 };

    // windows on the 4 faces of a box, one per bay (bayW) and floor (floorH)



    // ---------------------------------------------------------------- Villa ("My house"), pier

    static (double x, double y, double z) VillaDoor;

    static (double x, double y) PierEnd;

    // ---------------------------------------------------------------- Props (base game models with their own collision)


    // ---------------------------------------------------------------- XML writers
    static Dictionary<string, (string shader, string[] layout)> TplCache = new();
    static (string shader, string[] layout) LoadTpl(string name)
    {
        if (TplCache.TryGetValue(name, out var t)) return t;
        string sh = File.ReadAllText(Path.Combine(Tpl, name + ".shader.xml"));
        string lay = File.ReadAllText(Path.Combine(Tpl, name + ".layout.xml"));
        var els = System.Text.RegularExpressions.Regex.Matches(lay, @"<(\w+) />").Select(m => m.Groups[1].Value).ToArray();
        return TplCache[name] = (sh, els);
    }
    static string ShaderXml(Part p)
    {
        string sh = LoadTpl(p.Tpl).shader;
        foreach (var kv in p.Tex)
            sh = System.Text.RegularExpressions.Regex.Replace(sh, "(<Item name=\"" + kv.Key + "\" type=\"Texture\">\\s*<Name>)[^<]*(</Name>)", "${1}" + kv.Value + "${2}");
        return sh;
    }
    static string VertexRow(V v, string[] layout)
    {
        var sb = new StringBuilder();
        foreach (var e in layout)
        {
            if (sb.Length > 0) sb.Append("   ");
            switch (e)
            {
                case "Position": sb.Append(F(v.X)).Append(' ').Append(F(v.Y)).Append(' ').Append(F(v.Z)); break;
                case "Normal": sb.Append(F(v.NX)).Append(' ').Append(F(v.NY)).Append(' ').Append(F(v.NZ)); break;
                case "Colour0": sb.Append(string.Join(" ", v.C0)); break;
                case "Colour1": sb.Append(string.Join(" ", v.C1)); break;
                case "TexCoord0": sb.Append(F(v.U0)).Append(' ').Append(F(v.V0)); break;
                case "TexCoord1": sb.Append(F(v.U1)).Append(' ').Append(F(v.V1)); break;
                case "TexCoord2": sb.Append(F(v.U2)).Append(' ').Append(F(v.V2)); break;
                case "TexCoord3": sb.Append(F(v.U3)).Append(' ').Append(F(v.V3)); break;
                case "Tangent": sb.Append(F(v.TX)).Append(' ').Append(F(v.TY)).Append(' ').Append(F(v.TZ)).Append(' ').Append(F(v.TW)); break;
                default: throw new Exception("layout element " + e);
            }
        }
        return sb.ToString();
    }
    static (double[] min, double[] max) Bounds(IEnumerable<V> vs)
    {
        double[] mn = { 1e9, 1e9, 1e9 }, mx = { -1e9, -1e9, -1e9 };
        foreach (var v in vs) { mn[0] = Math.Min(mn[0], v.X); mn[1] = Math.Min(mn[1], v.Y); mn[2] = Math.Min(mn[2], v.Z); mx[0] = Math.Max(mx[0], v.X); mx[1] = Math.Max(mx[1], v.Y); mx[2] = Math.Max(mx[2], v.Z); }
        return (mn, mx);
    }
    static string DrawableXml(Model md, out double[] bmin, out double[] bmax)
    {
        var all = md.Parts.SelectMany(p => p.Verts).ToList();
        (bmin, bmax) = Bounds(all);
        double cx = (bmin[0] + bmax[0]) / 2, cy = (bmin[1] + bmax[1]) / 2, cz = (bmin[2] + bmax[2]) / 2;
        double rad = Math.Sqrt(Math.Pow(bmax[0] - cx, 2) + Math.Pow(bmax[1] - cy, 2) + Math.Pow(bmax[2] - cz, 2));
        var sb = new StringBuilder();
        sb.Append("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Drawable>\n <Name>").Append(md.Name).Append("</Name>\n");
        sb.Append($" <BoundingSphereCenter x=\"{F(cx)}\" y=\"{F(cy)}\" z=\"{F(cz)}\" />\n <BoundingSphereRadius value=\"{F(rad)}\" />\n");
        sb.Append($" <BoundingBoxMin x=\"{F(bmin[0])}\" y=\"{F(bmin[1])}\" z=\"{F(bmin[2])}\" />\n <BoundingBoxMax x=\"{F(bmax[0])}\" y=\"{F(bmax[1])}\" z=\"{F(bmax[2])}\" />\n");
        sb.Append(" <LodDistHigh value=\"9998\" />\n <LodDistMed value=\"9998\" />\n <LodDistLow value=\"9998\" />\n <LodDistVlow value=\"9998\" />\n");
        sb.Append(" <FlagsHigh value=\"1\" />\n <FlagsMed value=\"0\" />\n <FlagsLow value=\"0\" />\n <FlagsVlow value=\"0\" />\n <ShaderGroup>\n  <Shaders>\n");
        foreach (var p in md.Parts) sb.Append(ShaderXml(p)).Append('\n');
        sb.Append("  </Shaders>\n </ShaderGroup>\n <DrawableModelsHigh>\n  <Item>\n   <RenderMask value=\"255\" />\n   <Flags value=\"0\" />\n   <HasSkin value=\"0\" />\n   <BoneIndex value=\"0\" />\n   <Unknown1 value=\"0\" />\n   <Geometries>\n");
        for (int si = 0; si < md.Parts.Count; si++)
        {
            var p = md.Parts[si];
            if (p.Idx.Count == 0) continue;
            var layout = LoadTpl(p.Tpl).layout;
            // split into geometries of at most 60000 vertices
            for (int start = 0; start < p.Idx.Count;)
            {
                var map = new Dictionary<int, int>(); var verts = new List<V>(); var idx = new List<int>();
                while (start < p.Idx.Count && verts.Count < 60000)
                {
                    for (int q = 0; q < 3; q++) { int o = p.Idx[start + q]; if (!map.TryGetValue(o, out int nw)) { nw = verts.Count; verts.Add(p.Verts[o]); map[o] = nw; } idx.Add(nw); }
                    start += 3;
                }
                var (gmin, gmax) = Bounds(verts);
                sb.Append("    <Item>\n     <ShaderIndex value=\"").Append(si).Append("\" />\n");
                sb.Append($"     <BoundingBoxMin x=\"{F(gmin[0])}\" y=\"{F(gmin[1])}\" z=\"{F(gmin[2])}\" w=\"{F(gmin[0])}\" />\n     <BoundingBoxMax x=\"{F(gmax[0])}\" y=\"{F(gmax[1])}\" z=\"{F(gmax[2])}\" w=\"{F(gmax[0])}\" />\n");
                sb.Append("     <VertexBuffer>\n      <Flags value=\"0\" />\n      <Layout type=\"GTAV1\">\n");
                foreach (var e in layout) sb.Append("       <").Append(e).Append(" />\n");
                sb.Append("      </Layout>\n      <Data>\n");
                bool emis = p.Tpl is "fhled" or "fhnight" or "knight" or "knight2" or "kem";   // the shader scales the glow of the emissive materials by the vertex colour's blue: 0 = a dull, unlit picture (measured in game 2026-12-24)
                foreach (var v in verts) sb.Append("       ").Append(VertexRow(emis && v.C0[2] != 70 ? v.Glow() : v, layout)).Append('\n');
                sb.Append("      </Data>\n     </VertexBuffer>\n     <IndexBuffer>\n      <Data>\n       ");
                for (int q = 0; q < idx.Count; q++) { sb.Append(idx[q]); sb.Append(q % 24 == 23 ? "\n       " : " "); }
                sb.Append("\n      </Data>\n     </IndexBuffer>\n    </Item>\n");
            }
        }
        sb.Append("   </Geometries>\n  </Item>\n </DrawableModelsHigh>\n").Append(LightsXml(md)).Append(md.Phys == null ? "" : BoundsXml(md.Phys).Split("<BoundsFile>\n")[1].Replace("</BoundsFile>\n", "")).Append("</Drawable>\n");
        return sb.ToString();
    }
    // GTA's bound polygons index vertices with 15 bits: weld shared corners, and past 30000 vertices split into several
    // BVH children of one composite (the plaza's collision went over and lost its last triangles: holes to fall through)
    static string BoundsXml(Coll c)
    {
        var map = new Dictionary<(long, long, long), int>(); var vs = new List<(double, double, double)>(); var remap = new int[c.Vs.Count];
        for (int k = 0; k < c.Vs.Count; k++)
        {
            var v = c.Vs[k]; var key = ((long)Math.Round(v.Item1 * 1000), (long)Math.Round(v.Item2 * 1000), (long)Math.Round(v.Item3 * 1000));
            if (!map.TryGetValue(key, out int idx)) { idx = vs.Count; vs.Add(v); map[key] = idx; }
            remap[k] = idx;
        }
        var tris = c.Tris.Select(t => (remap[t.Item1], remap[t.Item2], remap[t.Item3], t.Item4)).Where(t => t.Item1 != t.Item2 && t.Item2 != t.Item3 && t.Item1 != t.Item3).ToList();
        // pool water: its own child (MAP_RIVER), with its own vertices
        Coll river = null;
        var wet = tris.Where(t => t.Item4 % 1000 == M_WATER).ToList();
        if (wet.Count > 0)
        {
            river = new Coll(); var loc = new Dictionary<int, int>();
            int L(int g) { if (!loc.TryGetValue(g, out int i)) { i = river.Vs.Count; river.Vs.Add(vs[g]); loc[g] = i; } return i; }
            foreach (var t in wet) river.Tris.Add((L(t.Item1), L(t.Item2), L(t.Item3), t.Item4));
            tris = tris.Where(t => t.Item4 % 1000 != M_WATER).ToList();
        }
        var parts = new List<Coll>();
        if (vs.Count <= 30000) parts.Add(new Coll { Vs = vs, Tris = tris });
        else
        {
            Coll cur = null; Dictionary<int, int> local = null;
            foreach (var t in tris.OrderBy(t => vs[t.Item1].Item1 + vs[t.Item2].Item1 + vs[t.Item3].Item1))
            {
                if (cur == null || cur.Vs.Count > 29000) { cur = new Coll(); local = new(); parts.Add(cur); }
                int L(int g) { if (!local.TryGetValue(g, out int i)) { i = cur.Vs.Count; cur.Vs.Add(vs[g]); local[g] = i; } return i; }
                cur.Tris.Add((L(t.Item1), L(t.Item2), L(t.Item3), t.Item4));
            }
        }
        var all = new Coll { Vs = vs };
        var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<BoundsFile>\n <Bounds type=\"Composite\">\n");
        sb.Append(BoundsCommon(all, "Composite"));
        sb.Append("  <Children>\n");
        foreach (var p in parts) if (p.Tris.Count > 0) BoundsChild(sb, p);
        if (river != null) BoundsChild(sb, river, true);
        sb.Append("  </Children>\n </Bounds>\n</BoundsFile>\n");
        return sb.ToString();
    }
    static string BoundsCommon(Coll c, string type)
    {
        double[] mn = { 1e9, 1e9, 1e9 }, mx = { -1e9, -1e9, -1e9 };
        foreach (var v in c.Vs) { mn[0] = Math.Min(mn[0], v.Item1); mn[1] = Math.Min(mn[1], v.Item2); mn[2] = Math.Min(mn[2], v.Item3); mx[0] = Math.Max(mx[0], v.Item1); mx[1] = Math.Max(mx[1], v.Item2); mx[2] = Math.Max(mx[2], v.Item3); }
        double cx = (mn[0] + mx[0]) / 2, cy = (mn[1] + mx[1]) / 2, cz = (mn[2] + mx[2]) / 2;
        double rad = Math.Sqrt(Math.Pow(mx[0] - cx, 2) + Math.Pow(mx[1] - cy, 2) + Math.Pow(mx[2] - cz, 2));
        return $"  <BoxMin x=\"{F(mn[0])}\" y=\"{F(mn[1])}\" z=\"{F(mn[2])}\" />\n  <BoxMax x=\"{F(mx[0])}\" y=\"{F(mx[1])}\" z=\"{F(mx[2])}\" />\n" +
            $"  <BoxCenter x=\"{F(cx)}\" y=\"{F(cy)}\" z=\"{F(cz)}\" />\n  <SphereCenter x=\"{F(cx)}\" y=\"{F(cy)}\" z=\"{F(cz)}\" />\n  <SphereRadius value=\"{F(rad)}\" />\n" +
            $"  <Margin value=\"{(type == "Composite" ? "0" : "0.005")}\" />\n  <Volume value=\"1\" />\n  <Inertia x=\"1\" y=\"1\" z=\"1\" />\n  <MaterialIndex value=\"0\" />\n  <MaterialColourIndex value=\"0\" />\n" +
            "  <ProceduralID value=\"0\" />\n  <RoomID value=\"0\" />\n  <PedDensity value=\"0\" />\n  <UnkFlags value=\"0\" />\n  <PolyFlags value=\"0\" />\n  <UnkType value=\"1\" />\n";
    }
    static void BoundsChild(StringBuilder sb, Coll c, bool river = false)
    {
        double[] mn = { 1e9, 1e9, 1e9 }, mx = { -1e9, -1e9, -1e9 };
        foreach (var v in c.Vs) { mn[0] = Math.Min(mn[0], v.Item1); mn[1] = Math.Min(mn[1], v.Item2); mn[2] = Math.Min(mn[2], v.Item3); mx[0] = Math.Max(mx[0], v.Item1); mx[1] = Math.Max(mx[1], v.Item2); mx[2] = Math.Max(mx[2], v.Item3); }
        double cx = (mn[0] + mx[0]) / 2, cy = (mn[1] + mx[1]) / 2, cz = (mn[2] + mx[2]) / 2;
        double rad = Math.Sqrt(Math.Pow(mx[0] - cx, 2) + Math.Pow(mx[1] - cy, 2) + Math.Pow(mx[2] - cz, 2));
        var mats = c.Tris.Select(t => t.Item4).Distinct().ToList();
        sb.Append("   <Item type=\"GeometryBVH\">\n");
        sb.Append(BoundsCommon(c, "GeometryBVH").Replace("\n  <", "\n    <").Insert(0, "  "));
        sb.Append("    <CompositeTransform>\n     1 0 0 0\n     0 1 0 0\n     0 0 1 0\n     0 0 0 1\n    </CompositeTransform>\n");
        if (river)
        {
            sb.Append("    <CompositeFlags1>MAP_RIVER</CompositeFlags1>\n");
            sb.Append("    <CompositeFlags2>TEST_WEAPON, TEST_CAMERA, TEST_AI, TEST_SCRIPT, TEST_VEHICLE_WHEEL</CompositeFlags2>\n");
        }
        else
        {
            sb.Append("    <CompositeFlags1>MAP_WEAPON, MAP_DYNAMIC, MAP_ANIMAL, MAP_COVER, MAP_VEHICLE</CompositeFlags1>\n");
            sb.Append("    <CompositeFlags2>VEHICLE_NOT_BVH, VEHICLE_BVH, PED, RAGDOLL, ANIMAL, ANIMAL_RAGDOLL, OBJECT, PLANT, PROJECTILE, EXPLOSION, FORKLIFT_FORKS, TEST_WEAPON, TEST_CAMERA, TEST_AI, TEST_SCRIPT, TEST_VEHICLE_WHEEL, GLASS</CompositeFlags2>\n");
        }
        sb.Append($"    <GeometryCenter x=\"{F(cx)}\" y=\"{F(cy)}\" z=\"{F(cz)}\" />\n    <UnkFloat1 value=\"0\" />\n    <UnkFloat2 value=\"0.0025\" />\n    <Materials>\n");
        foreach (var m in mats) sb.Append($"     <Item>\n      <Type value=\"{m % 1000}\" />\n      <ProceduralID value=\"0\" />\n      <RoomID value=\"{m / 1000}\" />\n      <PedDensity value=\"0\" />\n      <Flags>NONE</Flags>\n      <MaterialColourIndex value=\"0\" />\n      <Unk value=\"0\" />\n     </Item>\n");
        sb.Append("    </Materials>\n    <Vertices>\n");
        foreach (var v in c.Vs) sb.Append($"     {F(v.Item1 - cx)}, {F(v.Item2 - cy)}, {F(v.Item3 - cz)}\n");
        sb.Append("    </Vertices>\n    <Polygons>\n");
        foreach (var t in c.Tris) sb.Append($"     <Triangle m=\"{mats.IndexOf(t.Item4)}\" v1=\"{t.Item1}\" v2=\"{t.Item2}\" v3=\"{t.Item3}\" f1=\"0\" f2=\"0\" f3=\"0\" />\n");
        sb.Append("    </Polygons>\n   </Item>\n");
    }
    static readonly Dictionary<string, List<(string, string)>> TplTex = new();
    static IEnumerable<string> PartTextures(Part p)
    {
        if (!TplTex.TryGetValue(p.Tpl, out var d)) { d = new(); foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(File.ReadAllText(Path.Combine(Tpl, p.Tpl + ".shader.xml")), "<Item name=\"(\\w+)\" type=\"Texture\">\\s*<Name>([^<]*)</Name>")) d.Add((m.Groups[1].Value, m.Groups[2].Value)); TplTex[p.Tpl] = d; }
        foreach (var (k, v) in d) yield return (p.Tex != null && p.Tex.TryGetValue(k, out var o) ? o : v).ToLowerInvariant();
    }
    static string YtypXml(List<(Model md, double[] mn, double[] mx)> arch)
    {
        var sb = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CMapTypes>\n <extensions />\n <archetypes>\n");
        foreach (var (md, mn, mx) in arch)
        {
            double cx = (mn[0] + mx[0]) / 2, cy = (mn[1] + mx[1]) / 2, cz = (mn[2] + mx[2]) / 2;
            double rad = Math.Sqrt(Math.Pow(mx[0] - cx, 2) + Math.Pow(mx[1] - cy, 2) + Math.Pow(mx[2] - cz, 2));
            sb.Append($"  <Item type=\"{(md.TimeFlags != 0 ? "CTimeArchetypeDef" : "CBaseArchetypeDef")}\">\n   <lodDist value=\"{F(md.Lod)}\" />\n   <flags value=\"{(md.Clips != null ? 1024 : md.Phys != null ? 32 : 0)}\" />\n   <specialAttribute value=\"0\" />\n");
            sb.Append($"   <bbMin x=\"{F(mn[0])}\" y=\"{F(mn[1])}\" z=\"{F(mn[2])}\" />\n   <bbMax x=\"{F(mx[0])}\" y=\"{F(mx[1])}\" z=\"{F(mx[2])}\" />\n");
            sb.Append($"   <bsCentre x=\"{F(cx)}\" y=\"{F(cy)}\" z=\"{F(cz)}\" />\n   <bsRadius value=\"{F(rad)}\" />\n   <hdTextureDist value=\"150\" />\n");
            sb.Append($"   <name>{md.Name}</name>\n   <textureDictionary>{md.Txd}</textureDictionary>\n   {(md.Clips != null ? $"<clipDictionary>{md.Clips}</clipDictionary>" : "<clipDictionary />")}\n   <drawableDictionary />\n   {(md.Phys != null ? $"<physicsDictionary>{md.Name}</physicsDictionary>" : "<physicsDictionary />")}\n");
            sb.Append($"   <assetType>ASSET_TYPE_DRAWABLE</assetType>\n   <assetName>{md.Name}</assetName>\n   <extensions />\n");
            if (md.TimeFlags != 0) sb.Append($"   <timeFlags value=\"{md.TimeFlags}\" />\n");
            sb.Append("  </Item>\n");
        }
        foreach (var x in PermanentArchetypeXml) sb.Append(x).Append("\n");   // the Rockstar archetypes our interior clones use (RockstarClones.cs)
        sb.Append(" </archetypes>\n <name>islaneon_types</name>\n <dependencies />\n <compositeEntityTypes itemType=\"CCompositeEntityType\" />\n</CMapTypes>\n");
        return sb.ToString();
    }
    static readonly string[] CarNames = { "comet2", "felon2", "sultan", "baller2", "dominator", "cogcabrio", "fugitive", "tailgater", "blista", "issi2", "surge", "oracle2", "jackal", "sentinel", "carbonizzare", "voltic", "ninef2", "rapidgt", "zion2", "exemplar", "bati", "faggio2", "buffalo", "patriot", "peyote", "coquette", "schafter2", "f620" };
    static string CarGens(List<(double x, double y, double z, double yaw, string model)> cars)
    {
        if (cars == null || cars.Count == 0) return "<carGenerators itemType=\"CCarGen\" />"; var sb = new StringBuilder("<carGenerators itemType=\"CCarGen\">\n"); int n = 0;
        foreach (var c in cars) { double a = c.yaw * Math.PI / 180; string m = c.model != "" ? c.model : CarNames[(n * 7 + (int)Math.Abs(c.x)) % CarNames.Length]; n++; sb.Append($"  <Item>\n   <position x=\"{F(c.x)}\" y=\"{F(c.y)}\" z=\"{F(c.z)}\" />\n   <orientX value=\"{F(-Math.Sin(a) * 5)}\" />\n   <orientY value=\"{F(Math.Cos(a) * 5)}\" />\n   <perpendicularLength value=\"2.6\" />\n   <carModel>{m}</carModel>\n   <flags value=\"3680\" />\n   <bodyColorRemap1 value=\"-1\" />\n   <bodyColorRemap2 value=\"-1\" />\n   <bodyColorRemap3 value=\"-1\" />\n   <bodyColorRemap4 value=\"-1\" />\n   <popGroup />\n   <livery value=\"-1\" />\n  </Item>\n"); }
        return sb.Append(" </carGenerators>").ToString();
    }
    static int StableHash(string s) { uint h = 2166136261; foreach (char c in s) h = (h ^ c) * 16777619; return (int)(h & 0x7FFFFFFF); }   // (string.GetHashCode changes on every run)
    static readonly int Threads = int.TryParse(Environment.GetEnvironmentVariable("ISLA_THREADS"), out int nt) ? nt : Math.Max(2, Environment.ProcessorCount - 2);
    // what a car may knock down, as in the rest of the city; everything else (bit 5 of the flags) stands fixed: a chair one brushed against flew off
    static readonly System.Text.RegularExpressions.Regex Loose = new("^prop_(bin_|barrel|cone|roadcone|air_cone|fire_hydrant|postbox|phonebox|beach_volball|news_disp|parkingpay|parknmeter|sign_|traffic)");
    static string YmapXml(Dictionary<string, (double[] mn, double[] mx)> sizes, string mapName = "islaneon", List<(string arch, double x, double y, double z, double yaw, float lod)> ents = null, List<(double x, double y, double z, double yaw, string model)> cars = null)
    {
        double[] emn = { 1e9, 1e9, 1e9 }, emx = { -1e9, -1e9, -1e9 }, smn = { 1e9, 1e9, 1e9 }, smx = { -1e9, -1e9, -1e9 };
        var sb = new StringBuilder();
        uint guid = (uint)(1000 + Math.Abs(StableHash(mapName) % 7) * 100000); foreach (char c0 in mapName) guid = guid * 31 + c0; guid &= 0x0FFFFFFF; ents ??= Ents;
        string only = Environment.GetEnvironmentVariable("ISLA_ONLY");   // debugging: keep only entities whose name starts with one of these prefixes
        foreach (var e in ents)
        {
            if (!string.IsNullOrEmpty(only) && !only.Split(',').Any(p => e.arch.StartsWith(p))) continue;
            var (mn, mx) = sizes.TryGetValue(e.arch, out var s) ? s : (new[] { -3.0, -3.0, 0.0 }, new[] { 3.0, 3.0, 20.0 });
            for (int k = 0; k < 3; k++)
            {
                double p = k == 0 ? e.x : k == 1 ? e.y : e.z;
                emn[k] = Math.Min(emn[k], p + mn[k]); emx[k] = Math.Max(emx[k], p + mx[k]);
                smn[k] = Math.Min(smn[k], p + mn[k] - e.lod); smx[k] = Math.Max(smx[k], p + mx[k] + e.lod);
            }
            double half = -e.yaw * Math.PI / 360;   // ymap rotations are stored inverted
            sb.Append($"  <Item type=\"CEntityDef\">\n   <archetypeName>{e.arch}</archetypeName>\n   <flags value=\"{(e.arch.StartsWith("islaneon") || Loose.IsMatch(e.arch) ? 1572864 : 1572896)}\" />\n   <guid value=\"{guid++}\" />\n");
            sb.Append($"   <position x=\"{F(e.x)}\" y=\"{F(e.y)}\" z=\"{F(e.z)}\" />\n   <rotation x=\"0\" y=\"0\" z=\"{F(Math.Sin(half))}\" w=\"{F(Math.Cos(half))}\" />\n");
            sb.Append($"   <scaleXY value=\"1\" />\n   <scaleZ value=\"1\" />\n   <parentIndex value=\"-1\" />\n   <lodDist value=\"{F(e.lod)}\" />\n   <childLodDist value=\"0\" />\n");
            sb.Append("   <lodLevel>LODTYPES_DEPTH_ORPHANHD</lodLevel>\n   <numChildren value=\"0\" />\n   <priorityLevel>PRI_REQUIRED</priorityLevel>\n   <extensions />\n");
            sb.Append("   <ambientOcclusionMultiplier value=\"255\" />\n   <artificialAmbientOcclusion value=\"255\" />\n   <tintValue value=\"0\" />\n  </Item>\n");
        }
        var head = new StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CMapData>\n <name>" + mapName + "</name>\n <parent />\n <flags value=\"0\" />\n <contentFlags value=\"1\" />\n");
        head.Append($" <streamingExtentsMin x=\"{F(smn[0])}\" y=\"{F(smn[1])}\" z=\"{F(smn[2])}\" />\n <streamingExtentsMax x=\"{F(smx[0])}\" y=\"{F(smx[1])}\" z=\"{F(smx[2])}\" />\n");
        head.Append($" <entitiesExtentsMin x=\"{F(emn[0])}\" y=\"{F(emn[1])}\" z=\"{F(emn[2])}\" />\n <entitiesExtentsMax x=\"{F(emx[0])}\" y=\"{F(emx[1])}\" z=\"{F(emx[2])}\" />\n <entities>\n");
        head.Append(sb).Append(" </entities>\n <containerLods itemType=\"rage__fwContainerLodDef\" />\n <boxOccluders itemType=\"BoxOccluder\" />\n <occludeModels itemType=\"OccludeModel\" />\n <physicsDictionaries />\n");
        head.Append(" <instancedData>\n  <ImapLink />\n  <PropInstanceList itemType=\"rage__fwPropInstanceListDef\" />\n  <GrassInstanceList itemType=\"rage__fwGrassInstanceListDef\" />\n </instancedData>\n");
        head.Append(" <timeCycleModifiers itemType=\"CTimeCycleModifier\" />\n " + CarGens(cars) + "\n <LODLightsSOA>\n  <direction itemType=\"FloatXYZ\" />\n  <falloff />\n  <falloffExponent />\n  <timeAndStateFlags />\n  <hash />\n  <coneInnerAngle />\n  <coneOuterAngleOrCapExt />\n  <coronaIntensity />\n </LODLightsSOA>\n");
        head.Append(" <DistantLODLightsSOA>\n  <position itemType=\"FloatXYZ\" />\n  <RGBI />\n  <numStreetLights value=\"0\" />\n  <category value=\"0\" />\n </DistantLODLightsSOA>\n <block>\n  <version value=\"0\" />\n  <flags value=\"0\" />\n  <name>" + mapName + "</name>\n  <exportedBy>GoriOnline IslandBuilder</exportedBy>\n  <owner />\n  <time />\n </block>\n</CMapData>\n");
        return head.ToString();
    }

    // ---------------------------------------------------------------- Main
    static byte[] Convert(string xml, MetaFormat fmt, string what)
    {
        var doc = new XmlDocument(); doc.LoadXml(xml);
        var data = XmlMeta.GetData(doc, fmt, "");
        if (data == null || data.Length == 0) throw new Exception("conversion failed: " + what);
        return data;
    }
    public static bool PreviewOnly;
    public static int Run(string json, string outDir, bool keepXml)
    {
        J = JsonDocument.Parse(File.ReadAllText(json)).RootElement;
        TN = J.GetProperty("N").GetInt32();
        Tiles = J.GetProperty("tiles").EnumerateArray().Select(x => (byte)x.GetInt32()).ToArray();
        Tpl = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(json)), "templates");
        Directory.CreateDirectory(outDir);
        var sw = System.Diagnostics.Stopwatch.StartNew();
        BuildLand();
        Console.WriteLine($"heights + roads {sw.ElapsedMilliseconds} ms");
        DumpPreview(outDir);
        if (Environment.GetEnvironmentVariable("ISLA_INT") != "1") { BuildRoadsAndLots(); BuildTown(); BuildIsle(); FinishPavings(); LowerUnderPavings(); BuildTerrain(); LightRoads(); Barriers(); BuildNature(); StandUp(); ClearWalks(); }   // ISLA_INT=1: only the interiors and the city (looking at rooms)
        Console.WriteLine($"island {sw.ElapsedMilliseconds} ms");
        string here = Path.GetDirectoryName(Path.GetFullPath(json));
        if (Environment.GetEnvironmentVariable("ISLA_LAND") != "1") { BuildPlaza(here); BuildMhc(); BuildAnnex(); BuildHawick(here); PlaceApartments(); BuildTowers(Path.GetDirectoryName(Path.GetFullPath(json))); RoomExtras(); }   // the plaza first: the doors take its heights
        if (Environment.GetEnvironmentVariable("ISLA_NOCOLL") == "1") Colls.Clear();   // debugging: no collisions
        if (Environment.GetEnvironmentVariable("ISLA_MINI") == "1")   // debugging: one terrain chunk only, no collisions
        {
            Models = Models.Where(m => m.Name == "islaneon_ter_3_3_land").ToList(); Colls.Clear();
            Ents = Ents.Where(e => e.arch == "islaneon_ter_3_3_land").ToList();
        }
        if (PreviewOnly) { WritePreview(outDir); if (Environment.GetEnvironmentVariable("ISLA_INT") != "1") WritePoi(outDir); if (Environment.GetEnvironmentVariable("ISLA_CHECK") != null) CheckInteriors(outDir); return 0; }
        Console.WriteLine($"meshes {sw.ElapsedMilliseconds} ms: {Models.Count} models, {Ents.Count} entities, {Colls.Count} collision chunks");

        var files = new List<(string name, byte[] data)>();
        var arch = new List<(Model, double[], double[])>();
        var sizes = new Dictionary<string, (double[], double[])>();
        string xmlDir = Path.Combine(outDir, "xml");
        if (keepXml) Directory.CreateDirectory(xmlDir);
        foreach (var md in Models) SplitBig(md);
        foreach (var md in Models)   // one invalid number is enough to make a whole map vanish in the game (its streaming box becomes NaN)
        {
            bool Bad(V v) => !double.IsFinite(v.X + v.Y + v.Z + v.NX + v.NY + v.NZ + v.U0 + v.V0 + v.TX + v.TY + v.TZ);
            foreach (var p in md.Parts) if (p.Verts.Any(Bad)) { int bi = p.Verts.FindIndex(v => Bad(v)); var v = p.Verts[bi]; throw new Exception($"invalid vertex {bi} of {p.Verts.Count} ({p.Verts.Count(Bad)}) in {md.Name} {p.Tpl} {p.Tex.Values.FirstOrDefault()}: {v.X} {v.Y} {v.Z} n {v.NX} {v.NY} {v.NZ} uv {v.U0} {v.V0} t {v.TX} {v.TY} {v.TZ}"); }
        }
        foreach (var e in Ents) if (!double.IsFinite(e.x + e.y + e.z + e.yaw + e.lod)) throw new Exception($"invalid position of {e.arch}: {e.x} {e.y} {e.z} {e.yaw} {e.lod}");
        RoomFinish(); Props25(here, files);
        foreach (var md in Models) foreach (var p in md.Parts) LoadTpl(p.Tpl);   // (the caches are filled before the threads start)
        var conv = Models.AsParallel().AsOrdered().WithDegreeOfParallelism(Threads).Select(md =>
        {
            var xml = DrawableXml(md, out var mn, out var mx); if (keepXml) File.WriteAllText(Path.Combine(xmlDir, md.Name + ".ydr.xml"), xml);
            return (md, mn, mx, data: Convert(xml, MetaFormat.Ydr, md.Name));
        }).ToList();
        foreach (var c in conv) { files.Add((c.md.Name + ".ydr", c.data)); arch.Add((c.md, c.mn, c.mx)); sizes[c.md.Name] = (c.mn, c.mx); }
        Console.WriteLine($"t models {sw.ElapsedMilliseconds}");
        int nb = 0;
        var boundNames = new List<string>();
        string bpre = Environment.GetEnvironmentVariable("ISLA_BNAME") ?? "islaneon_";     // static bounds are named <ymap>_<n> and listed in the manifest
        var bnd = Colls.Where(kv => kv.Value.Tris.Count > 0).Select((kv, k) => (kv, name: bpre + (k + 1))).AsParallel().AsOrdered().WithDegreeOfParallelism(Threads).Select(q => { var xml = BoundsXml(q.kv.Value); if (keepXml) File.WriteAllText(Path.Combine(xmlDir, q.name + ".ybn.xml"), xml); return (q.kv, q.name, data: Convert(xml, MetaFormat.Ybn, q.name)); }).ToList();
        foreach (var q in bnd) { Console.WriteLine($"collision {q.kv.Key}: {q.kv.Value.Vs.Count} vertices, {q.kv.Value.Tris.Count} triangles"); boundNames.Add(q.name); files.Add((q.name + ".ybn", q.data)); nb++; }
        Console.WriteLine($"t bounds {sw.ElapsedMilliseconds}");
        // interiors: each MLO's collision (its own frame, polygons tagged with their room) and its placement IPLs
        foreach (var m in Mlos)
        {
            var xml = BoundsXml(m.Coll);
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, m.Name + ".ybn.xml"), xml);
            files.Add((m.Name + ".ybn", Convert(xml, MetaFormat.Ybn, m.Name)));
        }
        var place = Environment.GetEnvironmentVariable("ISLA_PLACE");   // debugging: only these placements (comma list of IPL names)
        if (!string.IsNullOrEmpty(place)) Placements = Placements.Where(p => place.Split(',').Contains(p.Ipl)).ToList();
        foreach (var pl in Placements)
        {
            var xml = PlacementXml(pl, Mlos.FirstOrDefault(m => m.Name == pl.Arch));
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, pl.Ipl + ".ymap.xml"), xml);
            files.Add((pl.Ipl + ".ymap", Convert(xml, MetaFormat.RSC, pl.Ipl)));
        }
        WriteClones(Path.GetDirectoryName(Path.GetFullPath(json)), files, keepXml, xmlDir);
        // the LocalArch clones' rpfs also hold their placements and their own manifest (Rockstar's int_*.rpf layout)
        foreach (var c in Clones.Where(c => c.LocalArch))
        {
            foreach (var pl in Placements.Where(p => p.Ytyp == c.Name))
            {
                int k = files.FindIndex(f => f.name == pl.Ipl + ".ymap");
                if (k >= 0) { CloneFiles[c.Name].Add(files[k]); files.RemoveAt(k); }
            }
            var cm = InteriorsManifestXml(c);
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, c.Name + "_manifest.ymf.xml"), cm);
            CloneFiles[c.Name].Add(("_manifest.ymf", Convert(cm, MetaFormat.PSO, c.Name + " manifest")));
        }
        Console.WriteLine($"t interiors {sw.ElapsedMilliseconds}");
        WriteG21(Path.GetDirectoryName(Path.GetFullPath(json)), files);
        WriteFireplaces(Path.GetDirectoryName(Path.GetFullPath(json)), outDir, files);
        WriteTowers(Path.GetDirectoryName(Path.GetFullPath(json)), files, sizes);   // the towers cut under our flats (Towers.cs)
        WriteHW27(Path.GetDirectoryName(Path.GetFullPath(json)), files);   // the Hawick block's ground without the site and its hoarding (HW27.cs)   // the block's west strip back, trimmed (G21.cs)   // Rockstar interiors under our names (RockstarClones.cs)
        if (Environment.GetEnvironmentVariable("ISLA_TESTENT") == "1")   // debugging: a few entities next to Michael's house
        {
            Ents.Add(("prop_palm_med_01b", -830, 185, 71, 0, 300));
            Ents.Add(("islaneon_villa", -860, 150, 70, 0, 1500));
            Ents.Add(("islaneon_house_40", -790, 150, 75, 0, 800));
        }
        Console.WriteLine($"t ground {sw.ElapsedMilliseconds}");
        // Our own texture dictionary (textures copied from the game by `findtex`), so the island doesn't depend on Cayo being loaded
        string texDir = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(json)), "textures");
        if (Directory.Exists(texDir) && Directory.GetFiles(texDir, "*.dds").Length > 0)
        {
            // one dictionary per place, holding just what its models use
            string Place(Model m) { string n = m.Name["islaneon_".Length..]; if (n.StartsWith("ter_")) return "land"; if (n is "night_29_10" or "night_30_12") return "night";   /* the two city cells: not the island's 92 MB for three window textures */ if (n.StartsWith("hg_") || n.StartsWith("hw")) return "hawick"; if (n.StartsWith("mhcs_") || n.StartsWith("dc_")) return "mhcint"; if (n.StartsWith("mhc_")) return "mhc"; if (System.Text.RegularExpressions.Regex.IsMatch(n, "^(loft|ocean|villa_[crh]\\d|cottage|cabin)")) return "apt"; return "isle"; }
            var have = Directory.GetFiles(texDir, "*.dds").ToDictionary(f => Path.GetFileNameWithoutExtension(f).ToLowerInvariant(), f => f); var used = new Dictionary<string, SortedSet<string>>(); var lost = new SortedSet<string>();
            foreach (var a in arch) { string p = Place(a.Item1); a.Item1.Txd = "islaneon_txd_" + p; if (!used.TryGetValue(p, out var set)) used[p] = set = new(); foreach (var pt in a.Item1.Parts) foreach (var t in PartTextures(pt)) if (have.ContainsKey(t)) set.Add(t); else lost.Add(t); }
            foreach (var (fn, data, msg) in used.AsParallel().AsOrdered().WithDegreeOfParallelism(Threads).Select(u =>
            {
                var list = u.Value.Select(n => { var t = DDSIO.GetTexture(File.ReadAllBytes(have[n])); t.Name = n; t.NameHash = JenkHash.GenHash(n); return t; }).ToList();
                var td = new TextureDictionary(); td.BuildFromTextureList(list); var data = new YtdFile { TextureDict = td }.Save(); return ("islaneon_txd_" + u.Key + ".ytd", data, $"textures {u.Key}: {list.Count}, {u.Value.Sum(n => new FileInfo(have[n]).Length) >> 20} MB in memory, {data.Length >> 20} MB packed");
            }).ToList()) { files.Add((fn, data)); Console.WriteLine(msg); }
            if (lost.Count > 0) Console.WriteLine("textures without a file: " + string.Join(" ", lost));
        }
        Console.WriteLine($"t textures {sw.ElapsedMilliseconds}");
        foreach (var g in Models.Where(m => m.Clips != null).GroupBy(m => m.Clips)) files.Add((g.Key + ".ycd", Convert(YcdXml(g), MetaFormat.Ycd, g.Key)));
        var ytyp = YtypXml(arch);
        if (Environment.GetEnvironmentVariable("ISLA_NOCARS") == "1") Parked.Clear();
        files.AddRange(GrassMaps());
        // big things in one map, small ones (and parked cars) in 320 m cells that stream in round the player
        var small = Ents.Where(e => e.lod <= 400).GroupBy(e => ((int)Math.Floor(e.x / 320), (int)Math.Floor(e.y / 320))).ToDictionary(g => g.Key, g => g.ToList()); var carCells = Parked.GroupBy(c => ((int)Math.Floor(c.x / 320), (int)Math.Floor(c.y / 320))).ToDictionary(g => g.Key, g => g.ToList());
        bool Night(string a) => a.EndsWith("_night") || a.StartsWith("islaneon_night_");   // lit windows and LED lines: a script map Gori Online requests from 19:00 to 07:00
        var ymap = YmapXml(sizes, "islaneon", Ents.Where(e => e.lod > 400 && !Night(e.arch)).ToList());
        files.Add(("islaneon_night.ymap", Convert(YmapXml(sizes, "islaneon_night", Ents.Where(e => Night(e.arch)).ToList()).Replace("<flags value=\"0\" />\n <contentFlags", "<flags value=\"1\" />\n <contentFlags"), MetaFormat.RSC, "night")));
        if (Environment.GetEnvironmentVariable("ISLA_GROUPS") is string gs)   // debugging: the small things as script maps islaneon_dbg_<n>, switched on one by one in the game (Gori: ipl)
        {
            int ng = int.Parse(gs); var gr = new Dictionary<string, List<(string arch, double x, double y, double z, double yaw, float lod)>>(); var names = Ents.Where(e => e.lod <= 400 && !e.arch.StartsWith("islaneon")).Select(e => e.arch).Distinct().OrderBy(n => n, StringComparer.Ordinal).ToList();
            foreach (var e in Ents.Where(e => e.lod <= 400)) { string g = e.arch.StartsWith("islaneon") ? "own" : "p" + names.IndexOf(e.arch) * ng / names.Count; if (!gr.TryGetValue(g, out var l)) gr[g] = l = new(); l.Add(e); }
            foreach (var g in gr) { Console.WriteLine($"group {g.Key}: {g.Value.Count} {string.Join(" ", g.Value.Select(e => e.arch).Distinct())}"); files.Add(("islaneon_dbg_" + g.Key + ".ymap", Convert(YmapXml(sizes, "islaneon_dbg_" + g.Key, g.Value).Replace("<flags value=\"0\" />\n <contentFlags", "<flags value=\"1\" />\n <contentFlags"), MetaFormat.RSC, g.Key))); }
            files.Add(("islaneon_dbg_cars.ymap", Convert(YmapXml(sizes, "islaneon_dbg_cars", Ents.Where(e => e.arch == "islaneon_ter_3_3_land").Take(1).Select(e => (e.arch, e.x, e.y, e.z - 500, e.yaw, 10f)).ToList(), Parked).Replace("<flags value=\"0\" />\n <contentFlags", "<flags value=\"1\" />\n <contentFlags"), MetaFormat.RSC, "cars"))); small.Clear();
        }
        foreach (var c in small) { string cn = $"islaneon_s{c.Key.Item1 + 40}_{c.Key.Item2 + 40}"; List<(double x, double y, double z, double yaw, string model)> cars = null; var x = YmapXml(sizes, cn, c.Value, cars); if (keepXml) File.WriteAllText(Path.Combine(xmlDir, cn + ".ymap.xml"), x); files.Add((cn + ".ymap", Convert(x, MetaFormat.RSC, cn))); }
        Console.WriteLine($"maps: {Ents.Count(e => e.lod > 400)} big entities, {small.Count} cells with {small.Sum(c => c.Value.Count)} small ones, {Parked.Count} parked");
        if (keepXml) { File.WriteAllText(Path.Combine(xmlDir, "islaneon.ytyp.xml"), ytyp); File.WriteAllText(Path.Combine(xmlDir, "islaneon.ymap.xml"), ymap); }
        files.Add(("islaneon_types.ytyp", Convert(ytyp, MetaFormat.RSC, "ytyp")));
        if (Mlos.Count > 0)   // like Rockstar: the interiors' own ytyp, loaded on demand (INTERIOR_DATA in the manifest), never permanently
        {
            var it = InteriorYtypXml();
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, MLO_YTYP + ".ytyp.xml"), it);
            files.Add((MLO_YTYP + ".ytyp", Convert(it, MetaFormat.RSC, "interior ytyp")));
        }
        if (Environment.GetEnvironmentVariable("ISLA_NOLOD") != "1") files.AddRange(LodLightMaps(sizes));
        files.Add(("islaneon.ymap", Convert(ymap, MetaFormat.RSC, "ymap")));
        var manifest = ManifestXml(Environment.GetEnvironmentVariable("ISLA_NOBOUNDS") == "1" ? new List<string>() : boundNames);
        if (keepXml) File.WriteAllText(Path.Combine(xmlDir, "_manifest.ymf.xml"), manifest);
        if (Environment.GetEnvironmentVariable("ISLA_MANIFEST") == "1")   // a manifest (imapDependencies) crashed GTA at +0x941701, so none by default
            files.Add(("_manifest.ymf", Convert(manifest, MetaFormat.PSO, "manifest")));
        else if (Mlos.Count > 0 && Environment.GetEnvironmentVariable("ISLA_NOINTMANIFEST") != "1")   // only the Interiors list: the MLOs' collision files
        {
            var im = InteriorsManifestXml();
            if (keepXml) File.WriteAllText(Path.Combine(xmlDir, "_manifest_interiors.ymf.xml"), im);
            files.Add(("_manifest.ymf", Convert(im, MetaFormat.PSO, "manifest")));
        }
        Console.WriteLine($"converted {files.Count} files ({nb} collisions) {sw.ElapsedMilliseconds} ms, {files.Sum(f => f.data.Length) / 1024} KB");
        files.AddRange(NodeFiles());
        Pack(outDir, files);
        WritePoi(outDir);
        Console.WriteLine($"done {sw.ElapsedMilliseconds} ms");
        return 0;
    }

    // Registers the ymap as a map data group with its collisions, and its dependency on our ytyp
    static string ManifestXml(List<string> bounds)
    {
        if (Environment.GetEnvironmentVariable("ISLA_EMPTYMANIFEST") == "1") return EMPTY_MANIFEST;
        var dep = Environment.GetEnvironmentVariable("ISLA_DEPYTYP");
        if (!string.IsNullOrEmpty(dep)) return MANIFEST.Replace("<Item>islaneon_types</Item>", "<Item>" + dep + "</Item>");
        return MANIFEST;   // like CodeWalker: no map data groups, only the ymap -> ytyp dependency
    }
    static readonly string NL = Environment.NewLine;
    const string EMPTY_MANIFEST = @"<?xml version=""1.0"" encoding=""UTF-8""?>
<CPackFileMetaData>
 <MapDataGroups itemType=""CMapDataGroup"" />
 <HDTxdBindingArray itemType=""CHDTxdAssetBinding"" />
 <imapDependencies itemType=""CImapDependency"" />
 <imapDependencies_2 itemType=""CImapDependencies"" />
 <itypDependencies_2 itemType=""CItypDependencies"" />
 <Interiors itemType=""CInteriorBoundsFiles"" />
</CPackFileMetaData>
";
    const string MANIFEST = @"<?xml version=""1.0"" encoding=""UTF-8""?>
<CPackFileMetaData>
 <MapDataGroups itemType=""CMapDataGroup"" />
 <HDTxdBindingArray itemType=""CHDTxdAssetBinding"" />
 <imapDependencies itemType=""CImapDependency"" />
 <imapDependencies_2 itemType=""CImapDependencies"">
  <Item>
   <imapName>islaneon</imapName>
   <manifestFlags />
   <itypDepArray>
    <Item>islaneon_types</Item>
   </itypDepArray>
  </Item>
 </imapDependencies_2>
 <itypDependencies_2 itemType=""CItypDependencies"" />
 <Interiors itemType=""CInteriorBoundsFiles"" />
</CPackFileMetaData>
";
    static void DumpPreview(string outDir)
    {
        using var w = new BinaryWriter(File.Create(Path.Combine(outDir, "preview.bin")));
        w.Write(CELLS + 1);
        for (int j = 0; j <= CELLS; j++) for (int i = 0; i <= CELLS; i++) { w.Write(H[i, j]); w.Write((byte)Classify(i, j)); w.Write(RoadD[i, j] < 0.5f ? (byte)1 : (byte)0); }
    }
    static void Pack(string outDir, List<(string name, byte[] data)> files)
    {
        string path = Path.Combine(outDir, "dlc.rpf");
        if (File.Exists(path)) File.Delete(path);
        // islaneon.rpf is "loadCompletely": the game reads all of it into memory at start and stops with ERR_STR_FAILURE_3 when it is too big
        // (82 MB worked, 127 MB did not, whatever was inside). So it holds only maps, collisions and types; models and textures are streamed
        // from islaneon_art.rpf, declared like the interiors.
        bool Art(string n) => n.EndsWith(".ydr") || n.EndsWith(".ytd") || n.EndsWith(".ydd") || n.EndsWith(".yft");
        CloneFiles["islaneon_art"] = files.Where(f => Art(f.name)).ToList(); files = files.Where(f => !Art(f.name)).ToList();
        // the job cards' photos (gta-local-online/scripts/job_photos_build.py), 24 dictionaries streamed on demand
        string photos = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(outDir)) ?? ".", "out_photos");
        if (Directory.Exists(photos)) CloneFiles["islaneon_photos"] = Directory.GetFiles(photos, "gjp_*.ytd").OrderBy(f => f).Select(f => (Path.GetFileName(f), File.ReadAllBytes(f))).ToList();
        var rpf = RpfFile.CreateNew(Path.GetFullPath(outDir), "dlc.rpf", RpfEncryption.OPEN);
        RpfFile.CreateFile(rpf.Root, "content.xml", Encoding.UTF8.GetBytes(Content()));
        RpfFile.CreateFile(rpf.Root, "setup2.xml", Encoding.UTF8.GetBytes(Setup()));
        var d = RpfFile.CreateDirectory(rpf.Root, "x64");
        var d0 = d;
        d = RpfFile.CreateDirectory(d, "levels"); d = RpfFile.CreateDirectory(d, "gta5"); var dGta5 = d; d = RpfFile.CreateDirectory(d, "islaneon");
        var inner = RpfFile.CreateNew(d, "islaneon.rpf", RpfEncryption.OPEN);
        foreach (var f in files) RpfFile.CreateFile(inner.Root, f.name, f.data);
        // each LocalArch clone (the apartments) in its own interior rpf, enabled but not loaded completely (content.xml)
        if (CloneFiles.Count > 0)
        {
            var di = RpfFile.CreateDirectory(dGta5, "interiors");
            foreach (var kv in CloneFiles)
            {
                var r = RpfFile.CreateNew(di, kv.Key + ".rpf", RpfEncryption.OPEN);
                foreach (var f in kv.Value) RpfFile.CreateFile(r.Root, f.name, f.data);
                Console.WriteLine($"interior rpf {kv.Key}.rpf: {kv.Value.Count} files, {kv.Value.Sum(f => f.data.Length) / 1024} KB");
            }
        }
        long mainMB = files.Sum(f => (long)f.data.Length) >> 20; Console.WriteLine($"islaneon.rpf (loaded completely): {files.Count} files, {mainMB} MB"); if (mainMB > 70) throw new Exception("islaneon.rpf is too big to be loaded completely");
        // our own texts (the DataNet app's DN_ labels), like Rockstar's DLCs: common/data/dlctext.meta + x64/data/lang/americandlc.rpf
        string gxt = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(outDir)) ?? ".", "out_sf", "global.gxt2");
        if (File.Exists(gxt))
        {
            var cd = RpfFile.CreateDirectory(RpfFile.CreateDirectory(rpf.Root, "common"), "data");
            RpfFile.CreateFile(cd, "dlctext.meta", Encoding.UTF8.GetBytes(@"<?xml version=""1.0"" encoding=""UTF-8""?>
<CExtraTextMetaFile>
	<hasGlobalTextFile value=""true""/>
	<hasAdditionalText value=""false""/>
	<isTitleUpdate value=""false""/>
</CExtraTextMetaFile>
"));
            var ld = RpfFile.CreateDirectory(RpfFile.CreateDirectory(d0, "data"), "lang");
            var lang = RpfFile.CreateNew(ld, "americandlc.rpf", RpfEncryption.OPEN);
            // the streets of Isla Neón: the HUD's street names (IslaLife.cs StreetHash)
            var gx = new Gxt2File(); gx.Load(File.ReadAllBytes(gxt), null); var tx = gx.TextEntries.ToList(); int ri = 0; foreach (var r in Roads.Where(r => r.Kind != "runway")) tx.Add(new Gxt2Entry { Hash = StreetHash(ri++), Text = r.Name });
            gx.TextEntries = tx.OrderBy(t => t.Hash).ToArray(); gx.EntryCount = (uint)tx.Count; RpfFile.CreateFile(lang.Root, "global.gxt2", gx.Save());
            Console.WriteLine("texts: " + gxt);
        }
        Console.WriteLine("packed " + path + " " + new FileInfo(path).Length / 1024 + " KB");
    }
    // "cayo" setup: like mpHeist4, the map rpf is enabled through mapChangeSetData (MO_JIM_L11) and is not loadCompletely
    static string Content()
    {
        string ContentXml = Build.ContentXml;
        foreach (var name in CloneFiles.Keys)   // the apartments' interior rpfs, declared like mpApartment's int_mp_h_01.rpf
        {
            string f = $"dlc_islaneon:/%PLATFORM%/levels/gta5/interiors/{name}.rpf";
            string item = $"  <Item>\n   <filename>{f}</filename>\n   <fileType>RPF_FILE</fileType>\n   <overlay value=\"false\" />\n   <disabled value=\"true\" />\n   <persistent value=\"true\" />\n" + (name == "islaneon_art" ? "   <contents>CONTENTS_DLC_MAP_DATA</contents>\n" : "") + "  </Item>\n";
            // the models first: when islaneon_types is read, an archetype whose drawable is not registered yet never shows
            if (name == "islaneon_art") { ContentXml = ContentXml.Replace(" <dataFiles>", " <dataFiles>\n" + item.TrimEnd('\n')).Replace("   <filesToEnable>", $"   <filesToEnable>\n    <Item>{f}</Item>"); continue; }
            ContentXml = ContentXml.Replace(" </dataFiles>", item + " </dataFiles>").Replace("   </filesToEnable>", $"    <Item>{f}</Item>\n   </filesToEnable>");
        }
        if ((Environment.GetEnvironmentVariable("ISLA_SETUP") ?? "level") != "cayo") return ContentXml;
        const string rpfItem = "dlc_islaneon:/%PLATFORM%/levels/gta5/islaneon/islaneon.rpf";
        var lines = ContentXml.Replace("\r\n", "\n").Split('\n').ToList();
        lines.RemoveAll(l => l.Contains("<loadCompletely"));
        // the rpf is enabled by the map change set, the ityp by the normal one
        int fe = lines.FindIndex(l => l.Contains("<filesToEnable>"));
        lines.RemoveAt(lines.FindIndex(fe, l => l.Contains("<Item>" + rpfItem + "</Item>")));
        int mc = lines.FindIndex(l => l.Contains("<mapChangeSetData />"));
        lines[mc] = string.Join("\n", "   <mapChangeSetData>", "    <Item>", "     <associatedMap>MO_JIM_L11</associatedMap>", "     <filesToInvalidate />", "     <filesToDisable />",
            "     <filesToEnable>", "      <Item>" + rpfItem + "</Item>", "     </filesToEnable>", "     <txdToLoad />", "     <txdToUnload />", "     <residentResources />",
            "     <unregisterResources />", "    </Item>", "   </mapChangeSetData>");
        int ur = lines.FindLastIndex(l => l.Contains("<unregisterResources />"));
        lines.Insert(ur + 1, "   <requiresLoadingScreen value=\"true\" />\n   <loadingScreenContext>LOADINGSCREEN_CONTEXT_LAST_FRAME</loadingScreenContext>\n   <useCacheLoader value=\"true\" />");
        return string.Join("\r\n", string.Join("\n", lines).Split('\n'));
    }
    const string ContentXml = @"<?xml version=""1.0"" encoding=""UTF-8""?>
<CDataFileMgr__ContentsOfDataFileXml>
 <disabledFiles />
 <includedXmlFiles />
 <includedDataFiles />
 <dataFiles>
  <Item>
   <filename>dlc_islaneon:/%PLATFORM%/levels/gta5/islaneon/islaneon.rpf</filename>
   <fileType>RPF_FILE</fileType>
   <loadCompletely value=""true"" />
   <overlay value=""false"" />
   <disabled value=""true"" />
   <persistent value=""true"" />
   <contents>CONTENTS_DLC_MAP_DATA</contents>
  </Item>
  <Item>
   <filename>dlc_islaneon:/common/data/dlctext.meta</filename>
   <fileType>TEXTFILE_METAFILE</fileType>
   <overlay value=""false"" />
   <disabled value=""true"" />
   <persistent value=""true"" />
  </Item>
  <Item>
   <filename>dlc_islaneon:/%PLATFORM%/levels/gta5/islaneon/islaneon_types.ityp</filename>
   <fileType>DLC_ITYP_REQUEST</fileType>
   <overlay value=""false"" />
   <disabled value=""true"" />
   <persistent value=""true"" />
  </Item>
 </dataFiles>
 <contentChangeSets>
  <Item>
   <changeSetName>ISLANEON_AUTOGEN</changeSetName>
   <mapChangeSetData />
   <filesToInvalidate />
   <filesToDisable />
   <filesToEnable>
    <Item>dlc_islaneon:/%PLATFORM%/levels/gta5/islaneon/islaneon.rpf</Item>
    <Item>dlc_islaneon:/%PLATFORM%/levels/gta5/islaneon/islaneon_types.ityp</Item>
    <Item>dlc_islaneon:/common/data/dlctext.meta</Item>
   </filesToEnable>
   <txdToLoad />
   <txdToUnload />
   <residentResources />
   <unregisterResources />
  </Item>
 </contentChangeSets>
 <patchFiles />
</CDataFileMgr__ContentsOfDataFileXml>
";
    // ISLA_SETUP: "level" = level pack in GROUP_UPDATE_STREAMING, "startup" = compat pack in GROUP_STARTUP (both froze ON_ENTER_MP),
    // "map" = compat pack in GROUP_MAP like Cayo Perico (applied by ON_ENTER_MP)
    static string Setup()
    {
        string mode = Environment.GetEnvironmentVariable("ISLA_SETUP") ?? "level";
        if (mode == "level") return SetupXml;
        return SetupXml.Replace("GROUP_UPDATE_STREAMING", mode == "map" || mode == "cayo" ? "GROUP_MAP" : "GROUP_STARTUP").Replace("EXTRACONTENT_LEVEL_PACK", "EXTRACONTENT_COMPAT_PACK")
            .Replace("<isLevelPack value=\"true\" />", "<isLevelPack value=\"false\" />");
    }
    const string SetupXml = @"<?xml version=""1.0"" encoding=""UTF-8""?>
<SSetupData>
 <deviceName>dlc_islaneon</deviceName>
 <datFile>content.xml</datFile>
 <timeStamp>03/10/2026 12:00:00</timeStamp>
 <nameHash>islaneon</nameHash>
 <contentChangeSets />
 <contentChangeSetGroups>
  <Item>
   <NameHash>GROUP_UPDATE_STREAMING</NameHash>
   <ContentChangeSets>
    <Item>ISLANEON_AUTOGEN</Item>
   </ContentChangeSets>
  </Item>
 </contentChangeSetGroups>
 <startupScript />
 <scriptCallstackSize value=""0"" />
 <type>EXTRACONTENT_LEVEL_PACK</type>
 <order value=""999"" />
 <minorOrder value=""0"" />
 <isLevelPack value=""true"" />
 <dependencyPackHash />
 <requiredVersion />
 <subPackCount value=""0"" />
</SSetupData>
";

    // Points of interest for GoriOnline.asi (world coordinates, ground heights from the new terrain)
    static void WritePoi(string outDir)
    {
        var sb = new StringBuilder("// Generated by IslandBuilder (Build.cs) from the real island terrain. Do not edit.\n#pragma once\n");
        void P(string n, double lx, double ly, double z, double h) => sb.Append($"static const float ISLAND_{n}[] = {{{F(WX + lx)}f, {F(WY + ly)}f, {F(z)}f, {F(h)}f}};\n");
        P("SPAWN", -480, -20 + 7.5, CITYZ + 1.0, 270);                                     // Neon Boulevard, facing the roundabout
        P("VILLADOOR", VillaDoor.x, VillaDoor.y, VillaDoor.z + 1.0, 90);
        P("VILLACAR", VillaCar.x, VillaCar.y, VillaCar.z + 0.6, VillaCarH);
        P("VILLAINSIDE", VillaInside.x, VillaInside.y, VillaInside.z + 1.0, 270);
        P("VILLAGARAGE", VillaGarageDoor.x, VillaGarageDoor.y, VillaGarageDoor.z + 1.0, 0);
        sb.Append($"static const float ISLAND_GARINT[] = {{{F(GIX)}f, {F(GIY)}f, {F(GZ)}f, 0.0f}};\n");
        sb.Append($"static const float ISLAND_POOL[] = {{{F(PoolWorld.x0)}f, {F(PoolWorld.y0)}f, {F(PoolWorld.x1)}f, {F(PoolWorld.y1)}f, {F(PoolWorld.z)}f}};\n");
        sb.Append(PoolsH()).Append(LavaH()).Append(HarbourH());
        P("PIEREND", PierEnd.x, PierEnd.y, 0.5, PierEndH);
        double rl = Math.Sqrt(Math.Pow(RwB.x - RwA.x, 2) + Math.Pow(RwB.y - RwA.y, 2));
        P("RUNWAYA", RwA.x + (RwB.x - RwA.x) / rl * 30, RwA.y + (RwB.y - RwA.y) / rl * 30, RunwayZ + 0.8, Math.Atan2(RwB.y - RwA.y, RwB.x - RwA.x) * 180 / Math.PI - 90);
        P("LOOKOUT", LKX - 10, LKY - 8, RZ(LKX - 10, LKY - 8) + 1.0, 0);
        P("PLAZA", RBX, RBY + 17, HubZ + 1.15, 0);
        P("VOLCANO", VX, VY, CraterZ, 0);
        sb.Append("static const char *ISLAND_NIGHT[] = {" + string.Join(", ", NightCells.Values.Select(m => $"\"{m.Name}\"").DefaultIfEmpty("\"\"")) + "};\nstatic const float ISLAND_NIGHTPOS[][2] = {" + string.Join(", ", NightCells.Values.Select(m => $"{{{F(WX + m.OX)}f, {F(WY + m.OY)}f}}").DefaultIfEmpty("{0, 0}")) + "};\n");
        sb.Append($"static const float ISLAND_CENTER[] = {{{F(WX)}f, {F(WY)}f, 5.0f}};\nstatic const float ISLAND_RADIUS = 700.0f;\n");
        // road network for scripted traffic: polylines of (x, y, z) in world space
        sb.Append("struct IslandRoad { int first, count; bool city; };\nstatic const float ISLAND_ROADPTS[][3] = {\n");
        var heads = new List<string>(); int idx = 0;
        foreach (var r in Roads.Where(r => r.Kind != "runway"))
        {
            int start = idx;
            for (int k = 0; k < r.P.Count; k += 3) { sb.Append($"{{{F(WX + r.P[k].x)}f,{F(WY + r.P[k].y)}f,{F(r.Z[k] + 0.3)}f}},"); idx++; }
            sb.Append($"{{{F(WX + r.P[^1].x)}f,{F(WY + r.P[^1].y)}f,{F(r.Z[^1] + 0.3)}f}},\n"); idx++;
            heads.Add($"{{{start},{idx - start},{(r.Kind == "street" ? "true" : "false")}}}");
        }
        sb.Append("};\nstatic const IslandRoad ISLAND_ROADS[] = {").Append(string.Join(",", heads)).Append("};\n");
        // time trial: the coast road loop, a checkpoint every ~100 m
        sb.Append("static const float ISLAND_RING[][3] = {\n");
        int nring = 0;
        foreach (var r in Roads.Where(r => r.Name == "Coast Road"))
            for (int k = 0; k < r.P.Count - 1; k += 25) { sb.Append($"{{{F(WX + r.P[k].x)}f,{F(WY + r.P[k].y)}f,{F(r.Z[k] + 0.5)}f}},"); if (++nring % 6 == 0) sb.Append('\n'); }
        sb.Append("};\n");
        // sidewalk / plaza spots for pedestrians
        sb.Append("static const float ISLAND_PEDSPOTS[][3] = {\n");
        int nspots = 0;
        foreach (var r in Roads.Where(r => r.Kind == "street"))
            for (int k = 2; k < r.P.Count - 2; k += 6)
            {
                var a = r.P[k - 1]; var b = r.P[k + 1]; double dx = b.x - a.x, dy = b.y - a.y, dl = Math.Sqrt(dx * dx + dy * dy) + 1e-9;
                int side = (k / 6) % 2 == 0 ? 1 : -1;
                double x = r.P[k].x - dy / dl * (r.W / 2 + 1.5) * side, y = r.P[k].y + dx / dl * (r.W / 2 + 1.5) * side;
                sb.Append($"{{{F(WX + x)}f,{F(WY + y)}f,{F(r.Z[k] + 1.2)}f}},"); if (++nspots % 6 == 0) sb.Append('\n');
            }
        sb.Append("};\n");
        File.WriteAllText(Path.Combine(outDir, "island_data.h"), sb.ToString());
        WriteLife(outDir);
        WriteMapData(outDir); WriteMapShapes(outDir);
        WriteMhcData(outDir); WriteDcData(outDir); WritePlazaData(outDir); WriteApartmentsData(outDir); WriteActs(outDir); WriteHawickData(outDir);

    }

}
