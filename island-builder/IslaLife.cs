using System.Text;
using CodeWalker.GameFiles;
// Isla Neón's living parts: the vehicle nodes (nodesNNN.ynd: the game's own traffic AI and GPS work on the island's roads)
// and island_life.h (roads, pavements, seats, airport points) for GoriOnlineNative/IslandLife.inc.
static partial class Build
{
    // ---------------------------------------------------------------- vehicle nodes
    class PN { public double X, Y, Z; public int Road, Cell, Id; public bool Junction; public List<(PN to, int fwd, int back, bool narrow)> L = new(); public double Speed = 1; public int Dead; }
    static List<PN> LifeNodes;
    static double RDist((double x, double y) a, (double x, double y) b) => Math.Sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
    static readonly HashSet<string> DeadRoads = new() { "Mansion Drive", "Lighthouse Road", "Beach Road", "Volcano Road" };

    static List<PN> LifeGraph()
    {
        if (LifeNodes != null) return LifeNodes; var roads = Roads.Where(r => r.Kind != "runway").ToList(); var at = new Dictionary<(int road, int k), PN>(); var all = new List<PN>();
        // junctions: where two centre lines meet (grid crossings, and roads that end on another one)
        for (int a = 0; a < roads.Count; a++) for (int b = a + 1; b < roads.Count; b++)
        {
            var A = roads[a].P; var B = roads[b].P; var hits = new List<(double d, int i, int j)>();
            for (int i = 0; i < A.Count; i++) for (int j = 0; j < B.Count; j++) { double d = RDist(A[i], B[j]); bool end = i == 0 || i == A.Count - 1 || j == 0 || j == B.Count - 1; if (d < (end ? 9 : 3)) hits.Add((d, i, j)); }
            var used = new List<(double x, double y)>();
            foreach (var h in hits.OrderBy(h => h.d + (h.i == 0 || h.i == A.Count - 1 || h.j == 0 || h.j == B.Count - 1 ? 0 : 2)))
            {
                if (used.Any(u => RDist(u, A[h.i]) < 40)) continue; used.Add(A[h.i]);
                at.TryGetValue((a, h.i), out var na); at.TryGetValue((b, h.j), out var nb);
                // the same junction may already have a node a step along either road
                na ??= at.Where(e => e.Key.road == a && Math.Abs(e.Key.k - h.i) <= 3 && e.Value.Junction).Select(e => e.Value).FirstOrDefault(); nb ??= at.Where(e => e.Key.road == b && Math.Abs(e.Key.k - h.j) <= 3 && e.Value.Junction).Select(e => e.Value).FirstOrDefault();
                var n = na ?? nb; if (n == null) { bool aEnd = h.i == 0 || h.i == A.Count - 1; var p = aEnd ? B[h.j] : A[h.i]; all.Add(n = new PN { X = p.x, Y = p.y, Z = (roads[a].Z[h.i] + roads[b].Z[h.j]) / 2, Road = a, Junction = true }); }
                if (na != null && nb != null && na != nb) { foreach (var key in at.Where(e => e.Value == nb).Select(e => e.Key).ToList()) at[key] = na; all.Remove(nb); n = na; }
                if (na == null) at[(a, h.i)] = n; if (nb == null) at[(b, h.j)] = n;
            }
        }
        for (int r = 0; r < roads.Count; r++)
        {
            var R = roads[r]; int N = R.P.Count; bool loop = RDist(R.P[0], R.P[^1]) < 1; var ks = new SortedSet<int>(at.Keys.Where(k => k.road == r).Select(k => k.k)) { 0, N - 1 };
            if (loop) { ks.Remove(at.ContainsKey((r, N - 1)) && !at.ContainsKey((r, 0)) ? 0 : N - 1); }
            // between the junctions: a node every 24 m on the straight, closer in the bends
            var fix = ks.ToList(); int M = loop ? N - 1 : N; int segs = loop ? fix.Count : fix.Count - 1;
            bool ring = R.Name == "Central Roundabout"; PN Node(int k) { k = loop ? k % M : k; if (at.TryGetValue((r, k), out var n)) return n; all.Add(n = at[(r, k)] = new PN { X = R.P[k].x, Y = R.P[k].y, Z = R.Z[k], Road = r, Speed = ring ? 0 : 1 }); return n; }
            for (int s = 0; s < segs; s++)
            {
                int k0 = fix[s], k1 = s + 1 < fix.Count ? fix[s + 1] : fix[0] + M; var prev = Node(k0); double turn = 0; int last = k0;
                double Dir(int k) { var a = R.P[k % M]; var b = R.P[(k + 1) % M]; return Math.Atan2(b.y - a.y, b.x - a.x); }
                for (int k = k0 + 1; k <= k1; k++)
                {
                    if (k < k1) { double t = Dir(k) - Dir(k - 1); while (t > Math.PI) t -= 2 * Math.PI; while (t < -Math.PI) t += 2 * Math.PI; turn += Math.Abs(t); if (!((k - last) * 4 >= 24 || turn > .22 && k - last >= 2) || k1 - k < 2) continue; }
                    var n = Node(k); if (n == prev) continue; bool narrow = R.W < 9.5; int lanes = R.W > 20 ? 2 : 1;
                    if (ring) { prev.L.Add((n, 1, 0, false)); n.L.Add((prev, 0, 1, false)); }              // one way, anticlockwise
                    else if (!prev.L.Any(l => l.to == n)) { prev.L.Add((n, lanes, lanes, narrow)); n.L.Add((prev, lanes, lanes, narrow)); }
                    if (DeadRoads.Contains(R.Name)) n.Dead = 1; prev = n; last = k; turn = 0;
                }
            }
        }
        foreach (var n in all) n.Junction = n.L.Count > 2; return LifeNodes = all;
    }
    static uint StreetHash(int road) => JenkHash.GenHash("isn_road_" + road);
    static List<(string name, byte[] data)> NodeFiles()
    {
        var all = LifeGraph(); var o = new List<(string, byte[])>();
        foreach (var n in all) n.Cell = (int)Math.Floor((WY + n.Y + 8192) / 512) * 32 + (int)Math.Floor((WX + n.X + 8192) / 512);
        var cells = all.GroupBy(n => n.Cell).ToList(); foreach (var g in cells) { int i = 0; foreach (var n in g.OrderBy(n => n.Y)) n.Id = i++; }    // the game keeps them sorted by y
        foreach (var g in cells)
        {
            var nodes = new List<Node>(); var links = new List<NodeLink>();
            foreach (var n in g.OrderBy(n => n.Id))
            {
                int lens = 0, first = links.Count;
                foreach (var l in n.L)
                {
                    int len = (int)Math.Min(255, Math.Sqrt(Math.Pow(l.to.X - n.X, 2) + Math.Pow(l.to.Y - n.Y, 2) + Math.Pow(l.to.Z - n.Z, 2))); lens += len;
                    links.Add(new NodeLink { AreaID = (ushort)l.to.Cell, NodeID = (ushort)l.to.Id, Flags0 = 0, Flags1 = (byte)(l.narrow ? 2 : 0), Flags2 = (byte)(l.fwd << 5 | l.back << 2), LinkLength = (byte)len });
                }
                nodes.Add(new Node { AreaID = (ushort)n.Cell, NodeID = (ushort)n.Id, StreetName = new TextHash(StreetHash(n.Road)), LinkID = (ushort)first, PositionX = (short)Math.Round((WX + n.X) * 4), PositionY = (short)Math.Round((WY + n.Y) * 4), PositionZ = (short)Math.Round(n.Z * 32),
                    Flags0 = 3, Flags1 = 0, Flags2 = (byte)(n.Junction ? 4 : 0), LinkCountFlags = (byte)(n.L.Count << 3 | (int)n.Speed << 1), Flags3 = (byte)((lens & 127) << 1), Flags4 = (byte)(n.Dead << 4) });    // density 0: IslandLife.inc puts the cars, not the ocean's zone
            }
            var d = new NodeDictionary { Nodes = nodes.ToArray(), Links = links.ToArray(), NodesCount = (uint)nodes.Count, NodesCountVehicle = (uint)nodes.Count, LinksCount = (uint)links.Count }; o.Add(($"nodes{g.Key}.ynd", ResourceBuilder.Build(d, 1)));
        }
        Console.WriteLine($"vehicle nodes: {all.Count} in {cells.Count} areas ({string.Join(" ", cells.Select(c => c.Key))}), {all.Count(n => n.Junction)} junctions, {all.Count(n => n.L.Count == 1)} ends"); return o;
    }
    // ---------------------------------------------------------------- zones: what drives and who walks where
    static readonly string[] ZoneNames = { "LUX", "CITY", "AIRPORT", "VILLAGE", "VOLCANO", "BEACH", "HARBOUR", "MANSION", "SCENIC", "RESORT" };
    static int ZoneAt(double x, double y)
    {
        if (x < -90 && y < 12 && y > -345) return x < -500 || y > -45 ? 0 : 1; if (Math.Sqrt((x - RBX) * (x - RBX) + (y - RBY) * (y - RBY)) < RBR + 14) return 0;
        if (x < -225 && x > -385 && y < -345 && y > -470) return 9; if (y < -345 && x < -90) return 8;
        if (Math.Sqrt((x - VX) * (x - VX) + (y - VY) * (y - VY)) < VR + 20) return 4; if (x > 490 && y > -40 && y < 140) return 7;
        if (x < -90 && y < 420 && y > 12 && x > -480) return 2; if (y < -270 && x < 140) return 6; if (y < -275 || x > 430 && y < -40) return 5; if (x > 30 && y < 10) return 3; return 8;
    }
    // what a parked car is, by zone
    static readonly string[][] ZoneCars =
    {
        new[] { "t20", "zentorno", "osiris", "turismor", "entityxf", "adder", "cheetah", "infernus", "carbonizzare", "ninef2", "rapidgt2", "banshee", "surano", "feltzer2", "windsor2", "superd", "cogcabrio", "coquette2" },
        new[] { "schafter3", "felon2", "cogcabrio", "comet3", "rapidgt", "jester", "massacro", "exemplar", "f620", "tailgater", "baller3", "oracle2", "sentinel", "zion2", "surge", "bati", "faggio2", "elegy2", "windsor", "alpha" },
        new[] { "stretch", "schafter3", "baller4", "superd", "cognoscenti", "taxi", "oracle2", "tailgater" },
        new[] { "issi2", "peyote", "tornado", "blista", "surfer", "manana", "seminole", "minivan" },
        new[] { "winky", "verus", "kamacho", "bodhi2", "sandking", "dloader", "bifta", "mesa3" },
    };
    static string ParkedCar(double x, double y) { int z = ZoneAt(x, y); return ZoneCars[Math.Min(z, ZoneCars.Length - 1)][(int)(((long)Math.Abs(x * 7.3) + (long)Math.Abs(y * 3.1)) % ZoneCars[Math.Min(z, ZoneCars.Length - 1)].Length)]; }
    static (double x, double y) Apron(double s, double o) => (-300 + (s + o) * Math.Sqrt(.5), 254 + (s - o) * Math.Sqrt(.5));      // s along the runway, o towards the terminal

    // ---------------------------------------------------------------- where people walk and sit
    static void WriteLife(string outDir)
    {
        var sb = new StringBuilder("// Generated by IslandBuilder (IslaLife.cs): the island's living parts for IslandLife.inc. Do not edit.\n#pragma once\n"); string f(double v) => F(v) + "f"; double Gz(double x, double y) => GroundZ(x, y);
        sb.Append("enum { ").Append(string.Join(", ", ZoneNames.Select(z => "IZ_" + z))).Append(", IZ_N };\n");
        var roads = Roads.Where(r => r.Kind != "runway").ToList(); sb.Append("struct IslRoadInfo { const char *name; float width; };\nstatic const IslRoadInfo ISL_ROADINFO[] = {").Append(string.Join(", ", roads.Select(r => $"{{\"{(r.Name == "Neon Boulevard" ? "Neon Blvd" : r.Name)}\", {f(r.W)}}}"))).Append("};\n");
        var all = LifeGraph(); sb.Append("// every way along the roads: from, to, the road, lanes, zone\nstruct IslEdge { float x0, y0, z0, x1, y1, z1; unsigned char road, lanes, oneway, zone; };\nstatic const IslEdge ISL_EDGES[] = {\n"); int ne = 0;
        foreach (var n in all) foreach (var l in n.L) if (l.fwd > 0 && !n.Junction) sb.Append($"{{{f(WX + n.X)},{f(WY + n.Y)},{f(n.Z)},{f(WX + l.to.X)},{f(WY + l.to.Y)},{f(l.to.Z)},{n.Road},{l.fwd},{(l.back == 0 ? 1 : 0)},{ZoneAt((n.X + l.to.X) / 2, (n.Y + l.to.Y) / 2)}}},").Append(++ne % 4 == 0 ? "\n" : "");
        sb.Append("};\n// pavements, promenade, beaches, pier, decks: points and their neighbours (-1 = none)\nstruct IslWalk { float x, y, z; signed char zone; short to[5]; };\nstatic const IslWalk ISL_WALK[] = {\n"); var w = WalkGraph(); int nw = 0;
        foreach (var n in w) sb.Append($"{{{f(WX + n.X)},{f(WY + n.Y)},{f(Gz(n.X, n.Y) + .3)},{n.Zone},{{{string.Join(",", n.L.Take(5).Concat(Enumerable.Repeat(-1, 5)).Take(5))}}}}},").Append(++nw % 4 == 0 ? "\n" : "");
        // seats and spots: every piece of furniture outside that somebody can use; the seats come from the models (Seats.cs): z = the seat itself
        (string rx, int kind)[] kinds = { ("^prop_bench", 0), ("^prop_patio_lounger|^islaneon_cabana", 1), ("^prop_beach_lilo", 2), ("^(prop_table_03_chr|prop_chair_08)$", 3), ("^prop_bar_stool", 4), ("^prop_telescope", 5), ("^prop_bar_fruit$", 6) };
        sb.Append("};\nenum { IS_BENCH, IS_LOUNGER, IS_TOWEL, IS_CHAIR, IS_STOOL, IS_TELESCOPE, IS_STALL };\nstruct IslSeat { float x, y, z, h; unsigned char kind, zone; };\nstatic const IslSeat ISL_SEATS[] = {\n"); int ns = 0; var cnt = new int[7];
        foreach (var e in Ents)
        {
            if (Math.Abs(e.x - WX) > 760 || Math.Abs(e.y - WY) > 700 || e.z < 1.5) continue; int k = Array.FindIndex(kinds, q => System.Text.RegularExpressions.Regex.IsMatch(e.arch, q.rx)); if (k < 0) continue;
            var sp = kinds[k].kind is 0 or 1 or 3 or 4 && UseSpots.TryGetValue(e.arch, out var u) ? u : new[] { kinds[k].kind == 6 ? new UseSpot('-', 0, .6, -1.02) : new UseSpot('-', 0, 0, 0) };   // a stall: the seller stands on the floor behind the counter
            if (sp.Length == 3) sp = new[] { sp[0], sp[2] };      // two to a bench, not shoulder to shoulder
            double r = e.yaw * Math.PI / 180, c = Math.Cos(r), s = Math.Sin(r); foreach (var p in sp) { cnt[k]++; sb.Append($"{{{f(e.x + p.X * c - p.Y * s)},{f(e.y + p.X * s + p.Y * c)},{f(e.z + p.Z)},{f(((e.yaw % 360) + 360) % 360)},{kinds[k].kind},{ZoneAt(e.x - WX, e.y - WY)}}},").Append(++ns % 5 == 0 ? "\n" : ""); }
        }
        // the airport
        sb.Append("};\n").Append(AirH());
        // what stands parked: planes, the ground vehicles, cars at the kerbs (GTA's own car generators never fill a spot out here, so the mod does)
        sb.Append("struct IslPark { float x, y, z, h; const char *model; };\nstatic const IslPark ISL_PARKED[] = {\n"); int np = 0; foreach (var c in Parked) sb.Append($"{{{f(c.x)},{f(c.y)},{f(c.z)},{f(((c.yaw % 360) + 360) % 360)},\"{c.model}\"}},").Append(++np % 5 == 0 ? "\n" : ""); sb.Append("};\n");
        File.WriteAllText(Path.Combine(outDir, "island_life.h"), sb.ToString()); Console.WriteLine($"island life: {ne} road ways, {nw} walk points, {ns} seats ({string.Join(" ", cnt)})");
        File.WriteAllLines("debug/walk_isla.txt", w.SelectMany(n => n.L.Select(l => FormattableString.Invariant($"{n.X:0.0} {n.Y:0.0} {w[l].X:0.0} {w[l].Y:0.0} {n.Zone}"))));
        File.WriteAllLines("debug/nodes_isla.txt", all.SelectMany(n => n.L.Select(l => FormattableString.Invariant($"{n.X:0.0} {n.Y:0.0} {n.Z:0.0} {l.to.X:0.0} {l.to.Y:0.0} {l.to.Z:0.0} {l.fwd} {l.back} {(n.Junction ? 1 : 0)}"))));
    }
}
