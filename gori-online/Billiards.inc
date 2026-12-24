// Eight-ball on the pool tables (prop_pooltable_3b): the balls are GTA's own (prop_poolball_*), the physics ours. You against the house.
// The table's frame: x across, y along; the cloth |x| < .765, |y| < 1.345 at z .893; pockets in the corners and at the middle of the long sides.
struct PgBall { float x = 0, y = 0, vx = 0, vy = 0; bool in = true; int obj = 0; float rx = 0, ry = 0; };
enum { PG_AIM, PG_POWER, PG_ROLL, PG_PLACE, PG_CPU, PG_OVER };
static const float PG_W = .765f, PG_L = 1.345f, PG_R = .0385f, PG_Z = .893f;
static const float PG_POCKET[6][3] = {{-.785f, -1.365f, .085f}, {.785f, -1.365f, .085f}, {-.815f, 0, .08f}, {.815f, 0, .08f}, {-.785f, 1.365f, .085f}, {.785f, 1.365f, .085f}};
static struct { PgBall b[16]; Vec3 o{}; float c = 1, s = 0, yaw = 0; int st = PG_AIM, turn = 0, group[2] = {0, 0}, first = -1, t = 0, cue = 0; std::vector<int> down; bool scratch = false, open = true, broke = false, top = false; float aim = 0, power = 0, dir = 1; std::string msg; Vec3 cam{}; } g_pg;      // group: 1 solids, 2 stripes
static Vec3 PgW(float x, float y, float z) { return V3(g_pg.o.x + x * g_pg.c - y * g_pg.s, g_pg.o.y + x * g_pg.s + y * g_pg.c, g_pg.o.z + z); }
static void PgRack() {
    int order[15] = {1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 15, 7}; int k = 0; for (int r = 0; r < 5; ++r) for (int i = 0; i <= r; ++i) { PgBall &b = g_pg.b[order[k++]]; b.x = (i - r / 2.f) * PG_R * 2.02f; b.y = .67f + r * PG_R * 1.755f; b.vx = b.vy = 0; b.in = true; } PgBall &q = g_pg.b[0]; q.x = 0; q.y = -.67f; q.vx = q.vy = 0; q.in = true;
    g_pg.group[0] = g_pg.group[1] = 0; g_pg.open = true; g_pg.broke = false; g_pg.turn = 0; g_pg.st = PG_AIM; g_pg.aim = 90; g_pg.msg = "Your break.";
}
static void PgShow() {
    for (int i = 0; i < 16; ++i) { PgBall &b = g_pg.b[i]; if (!b.obj) continue; Vec3 p = PgW(b.x, b.y, b.in ? PG_Z + PG_R : PG_Z - .6f); N(N_SET_ENTITY_COORDS_NO_OFFSET, b.obj, p.x, p.y, p.z, 0, 0, 0); N(N_SET_ENTITY_VISIBLE, b.obj, b.in ? 1 : 0, 0); N(N_SET_ENTITY_ROTATION, b.obj, b.rx, b.ry, g_pg.yaw, 2, 1); }
}
static void PoolGame(const GAct &a) {
    g_pg = {}; int t = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, a.x, a.y, a.z, 1.5f, a.m, 0, 0, 0); g_pg.yaw = Exists(t) ? N<float>(N_GET_ENTITY_HEADING, t) : a.h - 180.f; g_pg.o = V3(a.x, a.y, a.z); g_pg.c = std::cos(g_pg.yaw / 57.2958f); g_pg.s = std::sin(g_pg.yaw / 57.2958f);
    for (int i = 0; i < 16; ++i) { std::string n = i ? "prop_poolball_" + std::to_string(i) : "prop_poolball_cue"; uint32_t m = Joaat(n.c_str()); if (!LoadModel(m)) { Log("pool: no %s", n.c_str()); continue; } int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, a.x, a.y, a.z + 1.f, 0, 0, 0); N(N_SET_ENTITY_COLLISION, o, 0, 0); N(N_FREEZE_ENTITY_POSITION, o, 1); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m); g_pg.b[i].obj = o; }
    uint32_t q = Joaat("prop_pool_cue"); if (LoadModel(q)) { g_pg.cue = N<int>(N_CREATE_OBJECT_NO_OFFSET, q, a.x, a.y, a.z + 1.f, 0, 0, 0); N(N_SET_ENTITY_COLLISION, g_pg.cue, 0, 0); N(N_FREEZE_ENTITY_POSITION, g_pg.cue, 1); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, q); }
    N(N_FREEZE_ENTITY_POSITION, Me(), 1); PgRack(); PgShow();
}
static void PoolGameEnd() { for (PgBall &b : g_pg.b) if (b.obj) DeleteEntity(b.obj); if (g_pg.cue) DeleteEntity(g_pg.cue); g_pg = {}; }
static bool PgStep(float dt) {      // false: everything lies still
    bool move = false; const int n = 6; float h = dt / n;
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < 16; ++i) {
            PgBall &b = g_pg.b[i]; if (!b.in) continue; float v = std::hypot(b.vx, b.vy); if (v < .012f) { b.vx = b.vy = 0; continue; } move = true;
            float d = std::min(v, (.17f + v * .22f) * h); b.vx -= b.vx / v * d; b.vy -= b.vy / v * d; b.x += b.vx * h; b.y += b.vy * h; b.ry += b.vx * h / PG_R * 57.3f; b.rx -= b.vy * h / PG_R * 57.3f;
            bool gone = false; for (auto &p : PG_POCKET) if (std::hypot(b.x - p[0], b.y - p[1]) < p[2]) { gone = true; break; }
            if (gone) { b.in = false; b.vx = b.vy = 0; Synth(2, 0, .8f); if (i) g_pg.down.push_back(i); else g_pg.scratch = true; continue; }
            float w = PG_W - PG_R, l = PG_L - PG_R; auto mouth = [&](float along, bool side) { return side ? std::fabs(std::fabs(b.y)) < .07f || std::fabs(b.y) > PG_L - .075f : std::fabs(b.x) > PG_W - .075f; }; (void)mouth;
            if (std::fabs(b.x) > w && b.vx * b.x > 0 && !mouth(b.y, true)) { b.x = b.x > 0 ? w : -w; if (std::fabs(b.vx) > .15f) Synth(2, 0, std::min(.35f, std::fabs(b.vx) * .15f)); b.vx *= -.78f; b.vy *= .96f; } if (std::fabs(b.y) > l && b.vy * b.y > 0 && !mouth(b.x, false)) { b.y = b.y > 0 ? l : -l; if (std::fabs(b.vy) > .15f) Synth(2, 0, std::min(.35f, std::fabs(b.vy) * .15f)); b.vy *= -.78f; b.vx *= .96f; }
            if (std::fabs(b.x) > PG_W + .06f || std::fabs(b.y) > PG_L + .06f) { b.x = std::clamp(b.x, -w, w); b.y = std::clamp(b.y, -l, l); b.vx *= -.4f; b.vy *= -.4f; }
        }
        for (int i = 0; i < 16; ++i) for (int j = i + 1; j < 16; ++j) {
            PgBall &a = g_pg.b[i], &b = g_pg.b[j]; if (!a.in || !b.in) continue; float dx = b.x - a.x, dy = b.y - a.y, d = std::hypot(dx, dy); if (d >= 2 * PG_R || d < 1e-5f) continue; dx /= d; dy /= d; float o = (2 * PG_R - d) / 2; a.x -= dx * o; a.y -= dy * o; b.x += dx * o; b.y += dy * o;
            float v = (a.vx - b.vx) * dx + (a.vy - b.vy) * dy; if (v <= 0) continue; if (!i && g_pg.first < 0) g_pg.first = j; float q = v * .97f; a.vx -= dx * q; a.vy -= dy * q; b.vx += dx * q; b.vy += dy * q; if (v > .06f) Synth(1, 0, std::min(1.f, v * .45f));
        }
    }
    return move;
}
static int PgKind(int i) { return i == 8 ? 0 : i < 8 ? 1 : 2; }
static bool PgLegal(int who, int i) { if (!i || !g_pg.b[i].in) return false; int g = g_pg.group[who]; if (!g) return i != 8; bool left = false; for (int k = 1; k < 16; ++k) left |= g_pg.b[k].in && PgKind(k) == g; return left ? PgKind(i) == g : i == 8; }
static bool PgFree(float x0, float y0, float x1, float y1, int skipA, int skipB) { float dx = x1 - x0, dy = y1 - y0, L = std::hypot(dx, dy); if (L < 1e-4f) return true; dx /= L; dy /= L; for (int i = 0; i < 16; ++i) { if (i == skipA || i == skipB || !g_pg.b[i].in) continue; float t = (g_pg.b[i].x - x0) * dx + (g_pg.b[i].y - y0) * dy; if (t < 0 || t > L) continue; if (std::fabs((g_pg.b[i].x - x0) * dy - (g_pg.b[i].y - y0) * dx) < 2 * PG_R * .99f) return false; } return true; }
static void PgCpuShot(float &aim, float &power) {      // the straightest pot it can see; else it just reaches a ball
    float best = 1e9f; const PgBall &q = g_pg.b[0]; aim = (float)Rand(360); power = .5f;
    for (int i = 1; i < 16; ++i) if (PgLegal(1, i)) for (auto &p : PG_POCKET) {
        const PgBall &b = g_pg.b[i]; float px = p[0] * .97f, py = p[1] * .985f, dx = px - b.x, dy = py - b.y, L = std::hypot(dx, dy); dx /= L; dy /= L; float gx = b.x - dx * 2 * PG_R, gy = b.y - dy * 2 * PG_R, cx = gx - q.x, cy = gy - q.y, C = std::hypot(cx, cy); if (C < .01f) continue; float cut = (cx * dx + cy * dy) / C; if (cut < .25f || std::fabs(gx) > PG_W || std::fabs(gy) > PG_L) continue;
        if (!PgFree(b.x, b.y, px, py, i, 0) || !PgFree(q.x, q.y, gx, gy, i, 0)) continue; float cost = (L + C) + (1 - cut) * 3.f; if (cost < best) { best = cost; aim = std::atan2(cy, cx) * 57.2958f; power = std::clamp(.26f + (L / cut + C) * .13f, .25f, .85f); }
    }
    if (best > 1e8f) { float d = 1e9f; for (int i = 1; i < 16; ++i) if (PgLegal(1, i)) { float x = g_pg.b[i].x - q.x, y = g_pg.b[i].y - q.y, L = std::hypot(x, y) + (PgFree(q.x, q.y, g_pg.b[i].x, g_pg.b[i].y, i, 0) ? 0 : 5); if (L < d) { d = L; aim = std::atan2(y, x) * 57.2958f; } } }
    aim += (Rand(1000) / 500.f - 1.f) * 1.1f; if (!g_pg.broke) power = 1.f;
}
static void PgShoot(float aim, float power) { PgBall &q = g_pg.b[0]; float v = .25f + power * 4.6f; q.vx = std::cos(aim / 57.2958f) * v; q.vy = std::sin(aim / 57.2958f) * v; g_pg.first = -1; g_pg.down.clear(); g_pg.scratch = false; g_pg.broke = true; g_pg.st = PG_ROLL; g_pg.t = Now(); Synth(1, 0, .5f + power * .5f); }
static void PgJudge() {      // the balls lie still: whose turn, whose group, who has won
    int me = g_pg.turn, g = g_pg.group[me]; bool eight = false, own = false, foul = g_pg.scratch || g_pg.first < 0; for (int i : g_pg.down) eight |= i == 8; const char *who = me ? "The house" : "You";
    if (!foul && g) { bool left = false; for (int k = 1; k < 16; ++k) if (PgKind(k) == g && (g_pg.b[k].in || std::find(g_pg.down.begin(), g_pg.down.end(), k) != g_pg.down.end())) left = true; if (left ? PgKind(g_pg.first) != g : g_pg.first != 8) foul = true; if (eight && left) { g_pg.st = PG_OVER; g_pg.msg = me ? "The house pots the 8 too early. ~g~You win." : "The 8 went down too early. ~r~You lose."; return; } }
    else if (!foul && g_pg.first == 8) foul = true;
    if (eight) { bool win = g && !foul; if (!g && !foul && g_pg.down.size() == 1) { g_pg.b[8].in = true; g_pg.b[8].x = 0; g_pg.b[8].y = .67f; } else { g_pg.st = PG_OVER; g_pg.msg = (me == 0) == win ? "~g~You win the game." : "~r~The house wins."; return; } }
    if (!g && !foul) for (int i : g_pg.down) if (i != 8) { g_pg.group[me] = PgKind(i); g_pg.group[!me] = 3 - PgKind(i); g = PgKind(i); break; } for (int i : g_pg.down) own |= g && PgKind(i) == g;
    if (foul) { g_pg.turn = !me; g_pg.msg = std::string(g_pg.scratch ? "Scratch" : "Foul") + ": " + (me ? "ball in hand for you." : "ball in hand for the house."); PgBall &q = g_pg.b[0]; q.in = true; q.vx = q.vy = 0; if (g_pg.scratch) { q.x = 0; q.y = -.67f; for (int k = 0; k < 40; ++k) { bool hit = false; for (int i = 1; i < 16; ++i) hit |= g_pg.b[i].in && std::hypot(g_pg.b[i].x - q.x, g_pg.b[i].y - q.y) < 2.05f * PG_R; if (!hit) break; q.x += .05f; if (q.x > .6f) { q.x = -.6f; q.y -= .09f; } } } g_pg.st = me ? PG_PLACE : PG_CPU; }
    else { if (!own) g_pg.turn = !me; g_pg.msg = own ? std::string(who) + (me ? " shoots again." : " shoot again.") : g_pg.turn ? "The house's turn." : "Your turn."; g_pg.st = g_pg.turn ? PG_CPU : PG_AIM; }
    g_pg.t = Now(); g_pg.power = 0;
}
static bool PoolGameTick() {      // false: finished with it
    float dt = std::min(.05f, N<float>(N_GET_FRAME_TIME)); bool pad = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2)); for (int g : {0, 2}) N(N_DISABLE_ALL_CONTROL_ACTIONS, g); auto dn = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, c)); }; auto jp = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, c)); };
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME); if (jp(177) || jp(202)) return false; if (jp(22)) g_pg.top = !g_pg.top; PgBall &q = g_pg.b[0]; float lx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 1), mx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 30), my = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 31); std::string help;
    switch (g_pg.st) {
    case PG_AIM: g_pg.aim -= lx * (pad ? 45.f * dt * (std::fabs(lx) < .6f ? .35f : 1.f) : 9.f) + mx * 14.f * dt; help = "~INPUT_LOOK_LR~ aim, ~INPUT_MOVE_LR~ fine aim.~n~Hold ~INPUT_ATTACK~ to shoot."; if (jp(24)) { g_pg.st = PG_POWER; g_pg.power = 0; g_pg.dir = 1; } break;
    case PG_POWER: g_pg.power += g_pg.dir * dt * .75f; if (g_pg.power > 1) { g_pg.power = 1; g_pg.dir = -1; } if (g_pg.power < 0) { g_pg.power = 0; g_pg.dir = 1; } help = "Let go of ~INPUT_ATTACK~ to shoot.~n~~INPUT_AIM~ cancel."; if (jp(25)) g_pg.st = PG_AIM; else if (!dn(24)) PgShoot(g_pg.aim, g_pg.power); break;
    case PG_ROLL: if (!PgStep(dt) && Now() - g_pg.t > 400) PgJudge(); break;
    case PG_PLACE: { float a = g_pg.aim / 57.2958f, x = q.x + (std::sin(a) * mx - std::cos(a) * my) * .5f * dt, y = q.y + (-std::cos(a) * mx - std::sin(a) * my) * .5f * dt; x = std::clamp(x, -PG_W + PG_R, PG_W - PG_R); y = std::clamp(y, -PG_L + PG_R, PG_L - PG_R); bool ok = true; for (int i = 1; i < 16; ++i) ok &= !g_pg.b[i].in || std::hypot(g_pg.b[i].x - x, g_pg.b[i].y - y) > 2.02f * PG_R; if (ok) { q.x = x; q.y = y; } g_pg.aim -= lx * (pad ? 45.f * dt : 9.f); help = "~INPUT_MOVE_LR~ ~INPUT_MOVE_UD~ place the cue ball.~n~~INPUT_ATTACK~ put it down."; if (jp(24)) g_pg.st = PG_AIM; break; }
    case PG_CPU: { static float want = 0, pw = 0; if (g_pg.power == 0) { PgCpuShot(want, pw); g_pg.power = .001f; } g_pg.aim += std::remainder(want - g_pg.aim, 360.f) * std::min(1.f, dt * 3.f); if (Now() - g_pg.t > 2300) { g_pg.aim = want; PgShoot(want, pw); } break; }
    default: help = "~INPUT_CONTEXT~ play again."; if (jp(51)) PgRack();
    }
    PgShow(); float a = g_pg.aim / 57.2958f, cx = std::cos(a), cy = std::sin(a); bool aiming = g_pg.st == PG_AIM || g_pg.st == PG_POWER || g_pg.st == PG_CPU;
    if (aiming && g_pg.st != PG_CPU) {      // the line to the first ball, and where that one goes
        float hit = 9; int hb = -1; for (int i = 1; i < 16; ++i) { if (!g_pg.b[i].in) continue; float dx = g_pg.b[i].x - q.x, dy = g_pg.b[i].y - q.y, t = dx * cx + dy * cy, o = std::fabs(dx * cy - dy * cx); if (t < 0 || o > 2 * PG_R) continue; t -= std::sqrt(4 * PG_R * PG_R - o * o); if (t < hit) { hit = t; hb = i; } } float wall = 9; if (cx) wall = std::min(wall, ((cx > 0 ? PG_W - PG_R : -PG_W + PG_R) - q.x) / cx); if (cy) wall = std::min(wall, ((cy > 0 ? PG_L - PG_R : -PG_L + PG_R) - q.y) / cy); if (wall < hit) { hit = wall; hb = -1; }
        auto line = [](float x0, float y0, float x1, float y1, int r, int g, int b) { for (float o : {0.f, .0015f}) { Vec3 p = PgW(x0, y0, PG_Z + PG_R + o), w = PgW(x1, y1, PG_Z + PG_R + o); N(N_DRAW_LINE, p.x, p.y, p.z, w.x, w.y, w.z, r, g, b, 220); } }; float ex = q.x + cx * hit, ey = q.y + cy * hit; line(q.x, q.y, ex, ey, 255, 255, 255);
        if (hb > 0) { float dx = g_pg.b[hb].x - ex, dy = g_pg.b[hb].y - ey, L = std::hypot(dx, dy); bool ok = PgLegal(0, hb); line(g_pg.b[hb].x, g_pg.b[hb].y, g_pg.b[hb].x + dx / L * .45f, g_pg.b[hb].y + dy / L * .45f, ok ? 80 : 255, ok ? 255 : 80, 80); for (int k = 0; k < 14; ++k) line(ex + PG_R * std::cos(k * .4488f), ey + PG_R * std::sin(k * .4488f), ex + PG_R * std::cos(k * .4488f + .45f), ey + PG_R * std::sin(k * .4488f + .45f), 255, 255, 255); }
    }
    if (g_pg.cue) { float back = PG_R + .012f + (g_pg.st == PG_POWER ? g_pg.power * .28f : g_pg.st == PG_CPU ? .06f + .05f * std::sin(Now() * .006f) : .02f); Vec3 p = PgW(q.x - cx * (back + .75f), q.y - cy * (back + .75f), PG_Z + PG_R + .105f); N(N_SET_ENTITY_COORDS_NO_OFFSET, g_pg.cue, p.x, p.y, p.z, 0, 0, 0); N(N_SET_ENTITY_ROTATION, g_pg.cue, 82.f, 0.f, g_pg.yaw + g_pg.aim + 90.f, 2, 1); N(N_SET_ENTITY_VISIBLE, g_pg.cue, aiming ? 1 : 0, 0); }
    // the camera: behind the cue ball, from above while they roll
    bool high = g_pg.top || g_pg.st == PG_ROLL || g_pg.st == PG_OVER; Vec3 want = high ? PgW(g_pg.top ? .02f : 1.35f, 0, g_pg.top ? 3.05f : 2.35f) : PgW(q.x - cx * .95f, q.y - cy * .95f, PG_Z + .5f), at = high ? PgW(0, 0, PG_Z) : PgW(q.x + cx * .4f, q.y + cy * .4f, PG_Z);
    if (g_pg.cam.z == 0) g_pg.cam = want; float k = std::min(1.f, dt * 7.f); g_pg.cam.x += (want.x - g_pg.cam.x) * k; g_pg.cam.y += (want.y - g_pg.cam.y) * k; g_pg.cam.z += (want.z - g_pg.cam.z) * k; static Vec3 look{}; if (!g_actCam) look = at; look.x += (at.x - look.x) * k; look.y += (at.y - look.y) * k; look.z += (at.z - look.z) * k;
    if (!g_actCam) ActCam(g_pg.cam, look, 50.f); else { float dx = look.x - g_pg.cam.x, dy = look.y - g_pg.cam.y, dz = look.z - g_pg.cam.z; N(N_SET_CAM_COORD, g_actCam, g_pg.cam.x, g_pg.cam.y, g_pg.cam.z); N(N_SET_CAM_ROT, g_actCam, std::atan2(dz, std::hypot(dx, dy)) * 57.2958f, 0.f, std::atan2(-dx, dy) * 57.2958f, 2); } N(N_SET_ENTITY_VISIBLE, Me(), 0, 0);
    auto side = [](int w) { int g = g_pg.group[w], n = 0; for (int i = 1; i < 16; ++i) n += g_pg.b[i].in && PgKind(i) == g; return std::string(!g ? "-" : g == 1 ? "Solids " : "Stripes ") + (g ? std::to_string(n) + " left" : ""); }; Rect(.5f, .06f, .36f, .075f, 0, 0, 0, 170); Text(std::string(g_pg.turn ? "~s~" : "~b~") + "You: " + side(0) + "~s~     " + (g_pg.turn ? "~b~" : "") + "House: " + side(1), .5f, .028f, .42f, 4, 255, 255, 255, 255, 0); Text(g_pg.msg, .5f, .058f, .4f, 0, 255, 255, 255, 255, 0);
    if (g_pg.st == PG_POWER) { Rect(.5f, .9f, .204f, .024f, 0, 0, 0, 200); Rect(.4f + g_pg.power * .1f, .9f, g_pg.power * .2f, .016f, 90 + (int)(g_pg.power * 165), 220 - (int)(g_pg.power * 150), 60, 255); }
    Help(help + (help.empty() ? "" : "~n~") + "~INPUT_JUMP~ camera. ~INPUT_FRONTEND_CANCEL~ leave the table."); return true;
}
