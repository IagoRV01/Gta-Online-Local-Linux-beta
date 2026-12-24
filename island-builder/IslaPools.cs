// Isla Neón's still water: pools one can swim in, fountains and ponds one can wade in.
// The water itself is a MAP_RIVER collision sheet (as in Rockstar's pools) plus GoriOnlineNative/IslandWater.inc: out here,
// beyond the edge of GTA's water map, the game answers "open sea at height 0" before it ever looks for that sheet, so the mod
// needs to know where these waters are (ISLAND_POOLS).
using NetTopologySuite.Geometries;
static partial class Build
{
    static readonly List<(Kit k, List<(double x, double y)> p, double z, double depth)> Swim = new();
    static readonly List<Geometry> PoolHoles = new();     // cut out of every paving, a hand's breadth inside the coping: no gap and no overlap to see
    // swim: sunk into the ground, to swim in; otherwise a raised basin (up = how high its rim stands). z = the ground round it
    static void Pool(Kit k, double cx, double cy, double w, double d, double z, bool swim, double r = 1.5, double depth = 2.0, double raise = .55)
    {
        depth = Math.Max(depth, 2.0); var p = Kit.RRec(cx - w / 2, cy - d / 2, cx + w / 2, cy + d / 2, r, r, r, r, r > 5 ? 10 : 6); double up = swim ? .06 : raise, floor = swim ? z - depth : z + .04, top = z + up, wl = top - .1;
        k.Ring("limestone", Kit.Offset(p, .45), .45, swim ? z - .3 : z - .1, top, inner: false); var q = p.ToList(); q.Reverse(); double band = Math.Max(floor, wl - .28); k.Sides(k.M, "pool", q, floor, band); k.Sides(k.M, "zellige", q, band, top); k.Cap(k.M, "pool", p, floor, true); k.Cap(k.M, "water", p, wl, true);
        k.CTri(p.Select(a => (a.x, a.y, floor)).ToList(), M_CONCRETE); CBand(k, p, floor, top, true); if (!swim) CBand(k, Kit.Offset(p, .45), z - .1, top, false);
        var o = Kit.Offset(p, .45); for (int i = 0; i < p.Count; i++) { int j = (i + 1) % p.Count; k.CTri(new[] { (o[i].x, o[i].y, top), (o[j].x, o[j].y, top), (p[j].x, p[j].y, top), (p[i].x, p[i].y, top) }, M_CONCRETE); }
        Swim.Add((k, p, wl, wl - floor)); if (swim) PoolHoles.Add(PolyG(Kit.Offset(p, .3).Select(a => k.W(a.x, a.y))).Buffer(0));
        if (swim)
        {
            // the tank from outside: closed walls and a bottom, to see and to bump into (where the ground falls away under a terrace)
            var sh = Kit.Offset(p, .42); k.Sides(k.M, "concraw", sh, floor - .3, z - .1); k.Cap(k.M, "concraw", sh, floor - .3, false); CBand(k, sh, floor - .3, z - .1, false); { var r2 = sh.Select(a => (a.x, a.y, floor - .3)).ToList(); r2.Reverse(); k.CTri(r2, M_CONCRETE); }
            // steps down in the middle of the left end, with a rail either side; the collision under them is a slope
            double sw = Math.Min(3.2, d - 2 * r - .4), x0 = cx - w / 2, run = .36; int n = 6; if (sw > 1.3)
            {
                for (int i = 0; i < n; i++) { double t = z - .22 - i * (depth - .3) / n; k.Box("pool", x0 + i * run, cy - sw / 2, floor, x0 + (i + 1) * run, cy + sw / 2, t, "SNET"); k.Box("paintb", x0 + (i + 1) * run - .05, cy - sw / 2, t, x0 + (i + 1) * run, cy + sw / 2, t + .004, "T", false, k.D); }
                k.CTri(new[] { (x0, cy - sw / 2, z - .1), (x0 + n * run + .3, cy - sw / 2, floor), (x0 + n * run + .3, cy + sw / 2, floor), (x0, cy + sw / 2, z - .1) }, M_CONCRETE);
                foreach (int s in new[] { -1, 1 }) { double y = cy + s * (sw / 2 + .06); k.Tube("steel", new[] { (x0 - .3, y, top), (x0 - .3, y, top + .75), (x0 - .1, y, top + .9), (x0 + .25, y, top + .85), (x0 + 1.5, y, z - .55), (x0 + 1.5, y, z - 1.1) }, .024, 8); }
            }
            foreach (double s in new[] { -1.0, 1 }) { double x = cx + w / 2 - Math.Max(r, .6) - .35, y = cy + s * d / 2; foreach (double e in new[] { -.24, .24 }) k.Tube("steel", new[] { (x + e, y + s * .35, top), (x + e, y + s * .3, top + .55), (x + e, y + s * .02, top + .62), (x + e, y - s * .1, top + .35), (x + e, y - s * .1, z - 1.2) }, .022, 6); for (int i = 0; i < 4; i++) k.Tube("steel", new[] { (x - .24, y - s * .1, z - .2 - i * .3), (x + .24, y - s * .1, z - .2 - i * .3) }, .02, 6); }     // ladders at the deep end
        }
    }
    // the walls round an outline as a collision; inward: seen from inside the outline
    static void CBand(Kit k, List<(double x, double y)> p, double z0, double z1, bool inward)
    { for (int i = 0; i < p.Count; i++) { var a = p[i]; var b = p[(i + 1) % p.Count]; if (inward) (a, b) = (b, a); if (Kit.Hyp(b.x - a.x, b.y - a.y) < .01) continue; k.CTri(new[] { (a.x, a.y, z0), (b.x, b.y, z0), (b.x, b.y, z1), (a.x, a.y, z1) }, M_CONCRETE); } }
    static void FinishPools()
    {
        foreach (var (k, p, z, _) in Swim) { var c = CollAt(k.X, k.Y); int b = c.Vs.Count; foreach (var q in p) { var w = k.W(q.x, q.y); c.Vs.Add((WX + w.x, WY + w.y, k.Z + z)); } foreach (var (i, j, l) in Kit.Ears(p)) c.Tris.Add((b + i, b + j, b + l, M_WATER)); }
        for (int i = 0; i < Pavings.Count; i++) { var g = Pavings[i].G; foreach (var h in PoolHoles) if (g.EnvelopeInternal.Intersects(h.EnvelopeInternal)) g = g.Difference(h); if (g != Pavings[i].G) Pavings[i] = Pavings[i] with { G = g }; }
    }
    // for the mod: centre, half sizes, heading, water height, depth
    static string PoolsH() => "// every pool, fountain and pond: x, y, half width, half depth, heading, water height, depth\nstatic const float ISLAND_POOLS[][7] = {" + string.Join(", ", Swim.Select(s =>
    { double x0 = s.p.Min(a => a.x), x1 = s.p.Max(a => a.x), y0 = s.p.Min(a => a.y), y1 = s.p.Max(a => a.y); var c = s.k.W((x0 + x1) / 2, (y0 + y1) / 2); return $"{{{F(WX + c.x)}f, {F(WY + c.y)}f, {F((x1 - x0) / 2)}f, {F((y1 - y0) / 2)}f, {F(s.k.Yaw)}f, {F(s.k.Z + s.z)}f, {F(s.depth)}f}}"; })) + "};\n";
}
