// Everything one can use, wherever it stands (acts_data.h, IslandBuilder/Seats.cs): sit on any chair, stool or bench, lie on the sunbeds,
// sleep in the mansion's beds, baths and showers, juice, coffee and the globe bar, treadmill, weights, piano, telescopes, billiards, computers.
// The seats play GTA Online's own seating scenes (casino_penthouse_seating, mansion_*_seating). Included after AptActs.inc; runs outdoors too.

// ---------------------------------------------------------------- small sounds of our own (piano notes, billiard balls), mixed into one stream
struct SyVoice { int kind; float f, v; int t; };
static struct { CRITICAL_SECTION cs; bool init = false, run = false; std::vector<SyVoice> v; } g_sy;
static DWORD WINAPI SynthRun(LPVOID) {
    HMODULE w = LoadLibraryA("winmm.dll"); if (!w) { g_sy.run = false; return 0; }
    auto open = (MMRESULT(WINAPI *)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD))GetProcAddress(w, "waveOutOpen"); auto prep = (MMRESULT(WINAPI *)(HWAVEOUT, LPWAVEHDR, UINT))GetProcAddress(w, "waveOutPrepareHeader");
    auto write = (MMRESULT(WINAPI *)(HWAVEOUT, LPWAVEHDR, UINT))GetProcAddress(w, "waveOutWrite"); auto reset = (MMRESULT(WINAPI *)(HWAVEOUT))GetProcAddress(w, "waveOutReset"); auto close = (MMRESULT(WINAPI *)(HWAVEOUT))GetProcAddress(w, "waveOutClose");
    WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, 44100, 88200, 2, 16, 0}; HWAVEOUT h = nullptr; const int N_ = 882; static short buf[4][N_]; static WAVEHDR hd[4];
    if (!open || !prep || !write || !reset || !close || open(&h, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL)) { g_sy.run = false; return 0; }
    for (int i = 0; i < 4; ++i) { hd[i] = WAVEHDR{}; hd[i].lpData = (LPSTR)buf[i]; hd[i].dwBufferLength = N_ * 2; prep(h, &hd[i], sizeof(WAVEHDR)); hd[i].dwFlags |= WHDR_DONE; }
    int quiet = 0; unsigned rnd = 1;
    while (quiet < 250) for (int i = 0; i < 4; ++i) {
        while (!(hd[i].dwFlags & WHDR_DONE)) Sleep(2);
        float mix[N_] = {0}; EnterCriticalSection(&g_sy.cs); quiet = g_sy.v.empty() ? quiet + 1 : 0;
        for (size_t k = 0; k < g_sy.v.size();) {
            SyVoice &s = g_sy.v[k]; int len = s.kind == 0 ? 44100 * 2 : s.kind == 1 ? 2600 : 9000;
            for (int n = 0; n < N_ && s.t < len; ++n, ++s.t) {
                float t = s.t / 44100.f, y;
                if (s.kind == 0) { y = 0; for (int p = 1; p < 7; ++p) y += std::sin(6.28318f * s.f * p * (1 + .0004f * p * p) * t) * std::exp(-t * (1.6f + p * .9f) * (s.f / 330.f * .5f + .5f)) / (p * p * .7f + .3f); y *= std::min(1.f, s.t / 90.f) * std::min(1.f, (len - s.t) / 4000.f) * .3f; }
                else if (s.kind == 1) y = (std::sin(6.28318f * 2650 * t) + .6f * std::sin(6.28318f * 4300 * t)) * std::exp(-t * 170) * .5f;      // ivory on ivory
                else { rnd = rnd * 1664525u + 1013904223u; y = (std::sin(6.28318f * (150 - 260 * t) * t) + ((rnd >> 16) / 32768.f - 1) * .25f) * std::exp(-t * 26) * .6f; }      // into the pocket, off a cushion
                mix[n] += y * s.v;
            }
            if (s.t >= len) g_sy.v.erase(g_sy.v.begin() + k); else ++k;
        }
        LeaveCriticalSection(&g_sy.cs); for (int n = 0; n < N_; ++n) buf[i][n] = (short)(std::clamp(mix[n], -1.f, 1.f) * 20000); hd[i].dwFlags &= ~WHDR_DONE; write(h, &hd[i], sizeof(WAVEHDR));
    }
    reset(h); close(h); EnterCriticalSection(&g_sy.cs); g_sy.run = false; LeaveCriticalSection(&g_sy.cs); return 0;
}
static void Synth(int kind, float f, float v) {
    if (!g_sy.init) { InitializeCriticalSection(&g_sy.cs); g_sy.init = true; } EnterCriticalSection(&g_sy.cs); if (g_sy.v.size() < 24) g_sy.v.push_back({kind, f, v, 0});
    if (!g_sy.run) { g_sy.run = true; if (HANDLE h = CreateThread(nullptr, 0, SynthRun, nullptr, 0, nullptr)) CloseHandle(h); else g_sy.run = false; } LeaveCriticalSection(&g_sy.cs);
}

// ---------------------------------------------------------------- the state
enum { GS_NONE, GS_WALK, GS_ENTER, GS_ON, GS_EXIT };
static struct { int i = -1, step = GS_NONE, scene = 0, until = 0, pose = 0, idle = 0, prop = 0, tv = 0; bool direct = false, wet = false; int look = 0; Vec3 from{}; float fromH = 0; std::string dict; int fx[4] = {0, 0, 0, 0}; } g_ga;
static void PoolGame(const GAct &a); static bool PoolGameTick(); static void PoolGameEnd(); static bool ComputerOpen(int screen); static bool ComputerOn(); static void ComputerClose(); static void BrWarm();
static bool GaBusy() { return g_ga.i >= 0; }
static bool g_villaBusy() { return GaBusy() || g_act >= 0; }
static const char *GaPrompt(char k) {
    switch (k) { case 'C': case 'H': return "sit down"; case 'L': case 'Y': return "lie down"; case 'B': return "go to bed"; case 'A': return "have a bath"; case 'I': return "use the toilet"; case 'G': return "run"; case 'Q': return "use the weight bench"; case 'R': return "lift weights";
        case 'N': return "play the piano"; case 'E': return "look through the telescope"; case 'X': return "play pool"; case 'K': return "have a coffee"; case 'J': return "drink green juice"; case 'S': return "take a shower"; default: return "have a drink"; }
}
static float GaRange(char k) { return k == 'X' ? 2.3f : k == 'B' ? 1.8f : k == 'L' || k == 'Y' ? 1.25f : k == 'A' ? 1.5f : k == 'G' || k == 'Q' || k == 'S' ? 1.2f : k == 'C' || k == 'H' || k == 'I' ? 0.95f : 0.9f; }
// where the pelvis is over a scene's or a scenario's origin (measured with `gaprobe`): the seat goes there, whatever its height
struct SeatDict { const char *m, *f; float up, fwd; };
static SeatDict SEAT_POSES[] = {
    {"ANIM@AMB@OFFICE@SEATING@MALE@VAR_A@BASE@", "ANIM@AMB@OFFICE@SEATING@FEMALE@VAR_A@BASE@", 0.49f, -0.09f}, {"ANIM@AMB@OFFICE@SEATING@MALE@VAR_B@BASE@", "ANIM@AMB@OFFICE@SEATING@FEMALE@VAR_B@BASE@", 0.49f, -0.08f},
    {"ANIM@AMB@OFFICE@SEATING@MALE@VAR_C@BASE@", "ANIM@AMB@OFFICE@SEATING@FEMALE@VAR_C@BASE@", 0.49f, -0.06f}, {"ANIM@AMB@OFFICE@SEATING@MALE@VAR_D@BASE@", "ANIM@AMB@OFFICE@SEATING@FEMALE@VAR_D@BASE@", 0.49f, -0.12f},
    {"ANIM@AMB@CLUBHOUSE@SEATING@MALE@VAR_A@BASE@", "ANIM@AMB@CLUBHOUSE@SEATING@FEMALE@VAR_A@BASE@", 0.45f, -0.13f}, {"ANIM@AMB@CLUBHOUSE@SEATING@MALE@VAR_B@BASE@", "ANIM@AMB@CLUBHOUSE@SEATING@FEMALE@VAR_B@BASE@", 0.45f, -0.19f},
};
static const int NSEATPOSE = ISL_CNT(SEAT_POSES);
static bool GaClear(const Vec3 &a, const Vec3 &b, int skip, int opt = 7) {      // nothing solid between the two (a table, an armrest of the next seat)
    int hit = 0, ent = 0; Vec3 p{}, n{}; int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, a.x, a.y, a.z, b.x, b.y, b.z, 1 | 16, skip, opt); N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &p, &n, &ent); return !hit;
}
// the scenes' origin is on the floor under the seat and the person looks along its -Y; the feet never go more than a hand's breadth under the floor
static float g_gymUp = 0.5f, g_gymFwd = 0.f, g_gymTurn = 0.f;
static float g_gaFwd = -0.06f, g_gaUp = 0.f, g_bathUp = -0.45f, g_bathFwd = 0.f, g_bathTurn = 180.f;      // `gatune`
static float GaTurn(float h) { return std::fmod(h + 180.f, 360.f); }
static Vec3 GaOrigin(const GAct &a, const SeatDict &d) { return ActAhead(V3(a.x, a.y, std::max(a.z - d.up, a.fl - 0.04f) + g_gaUp), a.h, d.fwd + g_gaFwd - (a.z - a.fl < 0.47f ? 0.07f : 0.f)); }      // a sofa: well back into it
// an islander on a chair or a stool: the same scenes, for good
static void SeatScene(int ped, float x, float y, float z, float fl, float look) {
    GAct a{'C', x, y, z, std::fmod(look, 360.f), fl, 0, -1}; const SeatDict &d = SEAT_POSES[z - fl > 0.6f ? Rand(4) : Rand(6)]; const char *n = NB(N<int>(N_IS_PED_MALE, ped)) ? d.m : d.f; if (!LoadAnimDict(n)) return; Vec3 o = GaOrigin(a, d);
    int s = N<int>(N_CREATE_SYNCHRONIZED_SCENE, o.x, o.y, o.z, 0.f, 0.f, GaTurn(a.h), 2); N(N_SET_SYNCHRONIZED_SCENE_LOOPED, s, 1); N(N_TASK_SYNCHRONIZED_SCENE, ped, s, n, "BASE", 1000.f, -4.f, 13, 16, 1000.f, 0);
}
// a still camera for what happens in tight rooms: of eight sides the one with the most free air
static void GaCam(const Vec3 &t, float h, float up, float fov = 50.f) {
    float best = -1; Vec3 at = t; for (int k = 0; k < 16; ++k) {
        float a = h + 35.f + k * 22.5f, lo = 0; for (float d = 0.6f; d <= 2.7f; d += 0.3f) { Vec3 c = ActAhead(V3(t.x, t.y, t.z + up * d / 2.7f), a, d + 0.25f); if (!GaClear(t, c, Me())) break; lo = d; }
        float score = lo - std::fabs(std::remainder(a - h - 40.f, 360.f)) * 0.004f; if (score > best) { best = score; at = ActAhead(V3(t.x, t.y, t.z + up * lo / 2.7f), a, lo); }
    }
    ActCam(at, t, fov);
}
static void GaScene(const Vec3 &o, float h, const char *dict, const char *clip, bool loop, float in = 4.f) {
    int s = N<int>(N_CREATE_SYNCHRONIZED_SCENE, o.x, o.y, o.z, 0.f, 0.f, h, 2); N(N_SET_SYNCHRONIZED_SCENE_LOOPED, s, loop ? 1 : 0); N(N_SET_SYNCHRONIZED_SCENE_HOLD_LAST_FRAME, s, 1);
    N(N_TASK_SYNCHRONIZED_SCENE, Me(), s, dict, clip, in, -4.f, 13, 16, 1000.f, 0); g_ga.scene = s;
}
static bool GaSceneDone(float at = 0.97f) { return !NB(N<int>(N_IS_SYNCHRONIZED_SCENE_RUNNING, g_ga.scene)) || N<float>(N_GET_SYNCHRONIZED_SCENE_PHASE, g_ga.scene) >= at; }
static void GaFx(const char *name, int k, const Vec3 &p, float pitch, float h, float scale, const char *asset = "core") {
    N(N_REQUEST_NAMED_PTFX_ASSET, asset); for (int i = 0; i < 60 && !NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, asset)); ++i) Wait(10);
    N(N_USE_PARTICLE_FX_ASSET, asset); g_ga.fx[k] = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, name, p.x, p.y, p.z, pitch, 0.f, h, scale, 0, 0, 0, 0);
}
static int GaHold(const char *model, int bone, Vec3 o = {}, Vec3 r = {}) {
    uint32_t m = Joaat(model); if (!LoadModel(m)) return 0; Vec3 p = Pos(Me()); int e = N<int>(N_CREATE_OBJECT, m, p.x, p.y, p.z - 3.f, 0, 0, 0); N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    N(N_ATTACH_ENTITY_TO_ENTITY, e, Me(), N<int>(N_GET_PED_BONE_INDEX, Me(), bone), o.x, o.y, o.z, r.x, r.y, r.z, 1, 1, 0, 1, 0, 1, 0); return e;
}
static void GaPlay(const char *dict, const char *clip, int ms, int flags) { if (LoadAnimDict(dict)) N(N_TASK_PLAY_ANIM, Me(), dict, clip, 4.f, -4.f, ms, flags, 0.f, 0, 0, 0); }
static void GaPut(const Vec3 &p, float h, bool freeze) { int me = Me(); N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, p.x, p.y, p.z, 0, 0, 0); N(N_SET_ENTITY_HEADING, me, h); N(N_FREEZE_ENTITY_POSITION, me, freeze ? 1 : 0); }
static void GaFade(bool out) { if (out) { N(N_DO_SCREEN_FADE_OUT, 300); Wait(330); } else N(N_DO_SCREEN_FADE_IN, 400); }
static void GaClean() { int me = Me(); N(N_CLEAR_PED_BLOOD_DAMAGE, me); N(N_RESET_PED_VISIBLE_DAMAGE, me); N(N_CLEAR_PED_ENV_DIRT, me); }
static void GaEnd(bool back) {
    if (g_ga.i < 0) return; int me = Me(); char k = GACTS[g_ga.i].kind; for (int &f : g_ga.fx) if (f) { N(N_STOP_PARTICLE_FX_LOOPED, f, 0); f = 0; }
    if (g_ga.prop) DeleteEntity(g_ga.prop); if (k == 'X') PoolGameEnd(); if (k == 'S' || k == 'A') ShowerDress(); if (ComputerOn()) ComputerClose(); ActCamEnd(); N(N_SET_ENTITY_COLLISION, me, 1, 1); N(N_FREEZE_ENTITY_POSITION, me, 0); N(N_SET_ENTITY_VISIBLE, me, 1, 0);
    if (back) { N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, g_ga.from.x, g_ga.from.y, g_ga.from.z, 0, 0, 0); N(N_SET_ENTITY_HEADING, me, g_ga.fromH); } else N(N_CLEAR_PED_TASKS, me);
    if (g_ga.tv && g_tvOn) TvOff(); g_ga = {};
}
// a seat against a wall leaves the game's camera inside the head: once seated, if it has no room, it moves round to the side with the most
static void GaLook() {
    int me = Me(); const GAct &a = GACTS[g_ga.i]; Vec3 t = V3(a.x, a.y, a.z + 0.75f), c = N<Vec3>(N_GET_GAMEPLAY_CAM_COORD); if (Dist(t, c) > 1.5f) return; float best = -1, at = 0;
    for (int k = 0; k < 16; ++k) { float g = a.h + 30.f + k * 22.5f, lo = 0; for (float d = 0.6f; d <= 3.f; d += 0.3f) { if (!GaClear(t, ActAhead(V3(t.x, t.y, t.z + 0.12f * d), g, d + 0.2f), me, 4)) break; lo = d; } float score = lo - std::fabs(std::remainder(g - a.h - 40.f, 360.f)) * 0.003f; if (score > best) { best = score; at = g; } }      // 4: glass stops the game's camera too
    if (best < 1.5f) { GaCam(V3(a.x, a.y, a.z + 0.35f), a.h, 0.5f); Log("seat: no room for the game's camera, a fixed one"); return; }
    N(N_SET_GAMEPLAY_CAM_RELATIVE_HEADING, std::remainder(at + 180.f - N<float>(N_GET_ENTITY_HEADING, me), 360.f)); N(N_SET_GAMEPLAY_CAM_RELATIVE_PITCH, -8.f, 1.f); Log("seat: camera moved to the free side");
}
static bool GaSeat(char k) { return k == 'C' || k == 'H'; }
static void GaSit(bool enter) {      // onto the seat in the chosen pose
    const GAct &a = GACTS[g_ga.i]; const SeatDict &d = SEAT_POSES[g_ga.pose]; g_ga.dict = IsFemale() ? d.f : d.m; if (!LoadAnimDict(g_ga.dict.c_str())) { Log("seat: no %s", g_ga.dict.c_str()); GaEnd(false); return; }
    GaScene(GaOrigin(a, d), GaTurn(a.h), g_ga.dict.c_str(), enter ? "ENTER" : "BASE", !enter, enter ? 2.f : 3.f); g_ga.step = enter ? GS_ENTER : GS_ON; if (!enter && !g_ga.look) g_ga.look = Now() + 500; g_ga.idle = Now() + 12000 + Rand(9000);
}
static void GaStart(int i) {
    const GAct &a = GACTS[i]; int me = Me(); g_ga = {}; g_ga.i = i; g_ga.from = Pos(me); g_ga.fromH = N<float>(N_GET_ENTITY_HEADING, me); g_ga.step = GS_ON; Vec3 floor = V3(a.x, a.y, a.fl + 1.f);
    N(N_SET_CURRENT_PED_WEAPON, me, Joaat("weapon_unarmed"), 1); Log("use: %c at %.2f %.2f %.2f", a.kind, a.x, a.y, a.z);
    switch (a.kind) {
    case 'C': case 'H': {
        if (a.scr >= 0) BrWarm(); bool office = a.scr >= 0 || std::fabs(a.z - a.fl) > 0.47f; g_ga.pose = office ? Rand(4) : 4 + Rand(2); const SeatDict &d = SEAT_POSES[g_ga.pose]; const char *dict = IsFemale() ? d.f : d.m; if (!LoadAnimDict(dict)) { GaEnd(false); return; }
        Vec3 o = GaOrigin(a, d), s = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_POSITION, dict, "ENTER", o.x, o.y, o.z, 0.f, 0.f, GaTurn(a.h), 0.f, 2), r = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_ROTATION, dict, "ENTER", o.x, o.y, o.z, 0.f, 0.f, GaTurn(a.h), 0.f, 2);
        int chair = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, a.x, a.y, a.z, 2.5f, a.m, 0, 0, 0); g_ga.direct = a.kind == 'H' || Dist2(g_ga.from, s) > 2.2f || !GaClear(V3(a.x, a.y, a.z + 0.45f), V3(s.x, s.y, a.z + 0.45f), chair) || !GaClear(V3(a.x, a.y, a.z + 0.2f), V3(s.x, s.y, a.fl + 0.45f), chair);
        if (g_ga.direct) { GaSit(false); return; }
        N(N_TASK_GO_STRAIGHT_TO_COORD, me, s.x, s.y, s.z, 1.f, 1800, r.z, 0.1f); g_ga.step = GS_WALK; g_ga.until = Now() + 1800; return; }
    case 'L': N(N_TASK_START_SCENARIO_AT_POSITION, me, "PROP_HUMAN_SEAT_SUNLOUNGER", a.x, a.y, a.z, a.h, 0, 1, 1); return;
    case 'I': N(N_TASK_START_SCENARIO_AT_POSITION, me, "PROP_HUMAN_SEAT_BENCH", a.x, a.y, a.z, a.h, 0, 1, 1); return;
    case 'Y': case 'B': {
        GaFade(true); const char *dict = IsFemale() ? "amb@world_human_sunbathe@female@back@base" : "amb@world_human_sunbathe@male@back@base"; LoadAnimDict(dict); N(N_SET_ENTITY_COLLISION, me, 0, 0);
        Vec3 h = ActAhead(V3(a.x, a.y, a.z), a.h, -g_bedAlong); GaPut(V3(h.x, h.y, a.z + g_bedUp), std::fmod(a.h + 180.f + g_bedTurn, 360.f), true);      // in this pose the head points where the ped faces
        N(N_TASK_PLAY_ANIM, me, dict, "base", 8.f, -8.f, -1, 1, 0.f, 0, 0, 0);
        if (a.kind == 'B') { N(N_SET_ENTITY_HEALTH, me, N<int>(N_GET_ENTITY_MAX_HEALTH, me), 0); if (g_drinks) { g_drinks = 0; DrunkApply(); } Save(); Wait(1200); Notify("You had a rest: health restored. ~g~Game saved."); } GaCam(V3(a.x, a.y, a.z + 0.35f), a.h, 1.5f); GaFade(false); return; }
    case 'A': { GaFade(true); const char *d = IsFemale() ? "ANIM@AMB@YACHT@JACUZZI@SEATED@FEMALE@VARIATION_01@" : "ANIM@AMB@YACHT@JACUZZI@SEATED@MALE@VARIATION_01@"; bool ok = LoadAnimDict(d); GaPut(V3(a.x, a.y, a.z + 1.f), a.h, true); N(N_SET_ENTITY_COLLISION, me, 0, 0);
        if (ok) { N(N_FREEZE_ENTITY_POSITION, me, 0); GaScene(ActAhead(V3(a.x, a.y, a.z + g_bathUp), a.h, g_bathFwd), std::fmod(a.h + g_bathTurn, 360.f), d, "BASE", true, 1000.f); } else N(N_TASK_START_SCENARIO_AT_POSITION, me, "PROP_HUMAN_SEAT_SUNLOUNGER", a.x, a.y, a.z, a.h, 0, 1, 1); GaFx("ent_amb_shower_steam", 0, V3(a.x, a.y, a.z + 0.1f), 0.f, a.h, 0.8f, "scr_mp_house"); ShowerStrip(); g_ga.wet = true; GaCam(V3(a.x, a.y, a.z + 0.5f), a.h, 1.1f); GaFade(false); return; }
    case 'S': { GaFade(true); GaPut(floor, a.h, true); bool f = IsFemale(); GaPlay(f ? "mp_safehouseshower@female@" : "mp_safehouseshower@male@", f ? "shower_idle_a" : "male_shower_idle_a", -1, 1); N(N_SET_PED_WETNESS_HEIGHT, me, 2.f); for (int k = 0; k < 3; ++k) { Vec3 w = ActAhead(floor, a.h + 120.f * k, 0.1f); GaFx("ent_sht_water", k == 0 ? 0 : k + 1, V3(w.x, w.y, a.fl + 2.12f), 0.f, 0.f, 1.f); }      // rain from the head: three sprays (ent_amb_shower cannot be seen in our rooms)
        GaFx("ent_amb_shower_steam", 1, V3(a.x, a.y, a.fl + 0.05f), 0.f, a.h, 1.f, "scr_mp_house"); ShowerStrip(); g_ga.wet = true; GaCam(V3(a.x, a.y, a.fl + 1.25f), a.h, 0.5f); GaFade(false); return; }
    case 'G': GaPut(V3(a.x, a.y, a.z + 1.f), a.h, true); GaPlay(IsFemale() ? "move_f@jogger" : "move_m@jogger", "run", -1, 1); return;
    case 'Q': { GaFade(true); N(N_SET_ENTITY_COLLISION, me, 0, 0); Vec3 b = ActAhead(V3(a.x, a.y, a.z + g_gymUp), a.h, g_gymFwd); GaPut(b, std::fmod(a.h + g_gymTurn, 360.f), true); GaPlay("amb@prop_human_seat_muscle_bench_press@idle_a", "idle_a", -1, 1); g_ga.prop = GaHold("prop_barbell_100kg", 28422); Wait(300); GaFade(false); return; }      // the scenarios are for the beach's musclemen only: their animations, then
    case 'R': N(N_SET_ENTITY_HEADING, me, a.h); GaPlay("amb@world_human_muscle_free_weights@male@barbell@base", "base", -1, 1); g_ga.prop = GaHold("prop_curl_bar_01", 28422); return;
    case 'N': N(N_TASK_START_SCENARIO_AT_POSITION, me, "PROP_HUMAN_SEAT_BENCH", a.x, a.y, a.z, a.h, 0, 1, 1); GaCam(ActAhead(V3(a.x, a.y, a.fl + 0.95f), a.h, 0.4f), a.h + 60.f, 0.9f); return;
    case 'E': { GaPut(floor, a.h, true); Vec3 e = V3(a.x, a.y, a.fl + 1.62f); e = ActAhead(e, a.h, 1.1f); ActCam(e, ActAhead(e, a.h, 100.f), 40.f); N(N_SET_ENTITY_VISIBLE, me, 0, 0); return; }
    case 'X': PoolGame(a); return;
    case 'J': {      // GTA Online's own scene: the glass stands on the counter, one drinks it and puts it back
        const char *d = "mp_safehousewheatgrass@"; if (!LoadAnimDict(d)) { GaEnd(false); return; } Vec3 s = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_POSITION, d, "ig_2_wheatgrassdrink_michael", 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2), r = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_ROTATION, d, "ig_2_wheatgrassdrink_michael", 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2);
        float h = a.h - r.z, c = std::cos(h / 57.2958f), q = std::sin(h / 57.2958f); Vec3 o = V3(a.x - (s.x * c - s.y * q), a.y - (s.x * q + s.y * c), a.fl + 1.f - s.z); uint32_t m = Joaat("p_w_grass_gls_s"); if (LoadModel(m)) g_ga.prop = N<int>(N_CREATE_OBJECT, m, a.x, a.y, a.z, 0, 0, 0);
        GaScene(o, h, d, "ig_2_wheatgrassdrink_michael", false, 4.f); if (g_ga.prop) N(N_PLAY_SYNCHRONIZED_ENTITY_ANIM, g_ga.prop, g_ga.scene, "ig_2_wheatgrassdrink_glass", d, 1000.f, -4.f, 0, 1000.f); g_ga.step = GS_EXIT; g_ga.until = Now() + 15000; return; }
    case 'K': N(N_SET_ENTITY_HEADING, me, a.h); g_ga.prop = GaHold("p_amb_coffeecup_01", 28422); GaPlay("amb@world_human_drinking@coffee@male@idle_a", "idle_a", 9000, 49); g_ga.step = GS_EXIT; g_ga.until = Now() + 9000; return;
    default: N(N_SET_ENTITY_HEADING, me, a.h); g_ga.prop = GaHold("prop_cs_whiskey_bottle", 28422); GaPlay("mp_player_intdrink", "loop_bottle", 4500, 48); g_ga.step = GS_EXIT; g_ga.until = Now() + 4500; return;
    }
}
// the piano: two octaves on the keyboard, a scale on the pad; Q plays a piece (Beethoven, Fuer Elise)
static void PianoTick() {
    static const struct { int vk; int semi; } K[] = {{'A', 0}, {'W', 1}, {'S', 2}, {'E', 3}, {'D', 4}, {'F', 5}, {'T', 6}, {'G', 7}, {'Y', 8}, {'H', 9}, {'U', 10}, {'J', 11}, {'K', 12}, {'O', 13}, {'L', 14}}; static bool was[16]; static int song = -1, at = 0;
    static const signed char E_[] = {16, 15, 16, 15, 16, 11, 14, 12, 9, 99, 99, 0, 4, 9, 11, 99, 99, 4, 8, 11, 12, 99, 99, 4, 16, 15, 16, 15, 16, 11, 14, 12, 9, 99, 99, 0, 4, 9, 11, 99, 99, 4, 12, 11, 9, 99};
    auto note = [](int s, float v) { Synth(0, 261.63f * std::pow(2.f, s / 12.f), v); };
    for (int g : {0, 2}) N(N_DISABLE_ALL_CONTROL_ACTIONS, g); for (int c : {1, 2, 51}) N(N_ENABLE_CONTROL_ACTION, 0, c, 1); bool pad = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2));
    if (!pad) for (int i = 0; i < ISL_CNT(K); ++i) { bool d = GetAsyncKeyState(K[i].vk) & 0x8000; if (d && !was[i]) note(K[i].semi, .9f); was[i] = d; }
    else { static const struct { int c, s; } P[] = {{187, 0}, {189, 2}, {190, 4}, {188, 7}, {201, 9}, {203, 12}, {204, 14}, {206, 16}}; for (auto &p : P) if (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, p.c))) note(p.s, .9f); }
    if (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 44))) { song = song < 0 ? 0 : -1; at = Now(); }
    if (song >= 0 && Now() >= at) { if (E_[song] != 99) note(E_[song], .8f); at += 215; if (++song >= ISL_CNT(E_)) song = -1; }
    Help(std::string(pad ? "~INPUT_FRONTEND_UP~ ~INPUT_FRONTEND_LEFT~ ~INPUT_FRONTEND_ACCEPT~ ~INPUT_FRONTEND_X~ play notes." : "~b~A~s~ to ~b~L~s~ play the white keys, ~b~W E T Y U O~s~ the black ones.") + "~n~~INPUT_COVER~ play a piece.~n~~INPUT_CONTEXT~ stand up.");
}
static void TelescopeTick(const GAct &a) {
    static float yaw = 0, pitch = 0, fov = 40; static int of = -1, sf = 0; if (of != g_ga.i) { of = g_ga.i; yaw = pitch = 0; fov = 40; } if (!sf) sf = N<int>(N_REQUEST_SCALEFORM_MOVIE, "observatory_scope");
    for (int g : {0, 2}) N(N_DISABLE_ALL_CONTROL_ACTIONS, g); N(N_ENABLE_CONTROL_ACTION, 0, 51, 1); N(N_HIDE_HUD_AND_RADAR_THIS_FRAME); bool pad = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2)); float k = fov / 40.f * (pad ? 1.6f : 6.f);
    yaw = std::clamp(yaw - N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 1) * k, -75.f, 75.f); pitch = std::clamp(pitch - N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 2) * k, -28.f, 45.f);
    float z = pad ? N<float>(N_GET_DISABLED_CONTROL_NORMAL, 0, 31) * .03f : (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 241)) ? -.14f : NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 242)) ? .14f : 0.f); fov = std::clamp(fov * (1 + z), 2.5f, 45.f);
    N(N_SET_CAM_ROT, g_actCam, pitch, 0.f, a.h + yaw, 2); N(N_SET_CAM_FOV, g_actCam, fov); if (sf && NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, sf))) N(N_DRAW_SCALEFORM_MOVIE_FULLSCREEN, sf, 255, 255, 255, 255, 0);
    Help(pad ? "~INPUT_LOOK_LR~ look around.~n~~INPUT_MOVE_UD~ zoom.~n~~INPUT_CONTEXT~ stop." : "~INPUT_LOOK_LR~ look around.~n~~INPUT_CURSOR_SCROLL_UP~ ~INPUT_CURSOR_SCROLL_DOWN~ zoom.~n~~INPUT_CONTEXT~ stop.");
}
// the furniture stands there? What is drawn without physics of its own (the mansion's beds and tubs, our cabanas) is no object: on the island the map pack is enough
static bool GaThere(const GAct &a) {
    if (Exists(N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, a.x, a.y, a.z, 3.f, a.m, 0, 0, 0))) return true; if (!MapPack()) return false; if (IslandNear(V3(a.x, a.y, a.z), 1500.f)) return true;
    // in the flats and offices, which come in several styles: something solid at the height of the seat (or of the machine on the counter)
    bool top = a.kind == 'K' || a.kind == 'J'; Vec3 p = top ? ActAhead(V3(a.x, a.y, a.z), a.h, 0.62f) : V3(a.x, a.y, a.z), q{}, n{}; int hit = 0, e = 0, t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, p.x, p.y, p.z + 0.6f, p.x, p.y, p.z - 0.25f, 1 | 16, Me(), 7); N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &q, &n, &e); return hit && q.z > a.fl + 0.15f;
}
// `poolgap`: is the ground whole round every pool near here? Rays down on five rings round the basin; a hit far under the deck is a hole
static void PoolGap() {
    Vec3 mp = Pos(Me()); for (int i = 0; i < ISL_CNT(ISLAND_POOLS); ++i) {
        const float *q = ISLAND_POOLS[i]; if (Dist2(mp, V3(q[0], q[1], 0)) > 60.f) continue; float c = std::cos(q[4] / 57.2958f), s = std::sin(q[4] / 57.2958f), low = 99, lx = 0, ly = 0; int bad = 0, none = 0, n = 0;
        for (float o : {0.1f, 0.35f, 0.7f, 1.2f, 2.f}) for (int k = 0; k < 72; ++k) { float t = k * 0.0872665f, u = std::cos(t), v = std::sin(t), m = std::max(std::fabs(u), std::fabs(v)); u = u / m * (q[2] + o); v = v / m * (q[3] + o); float x = q[0] + u * c - v * s, y = q[1] + u * s + v * c;
            int hit = 0, e = 0; Vec3 p{}, nn{}; int h = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, x, y, q[5] + 1.6f, x, y, q[5] - 12.f, 1, Me(), 7); N<int>(N_GET_SHAPE_TEST_RESULT, h, &hit, &p, &nn, &e); ++n; if (!hit) { ++none; lx = x; ly = y; } else { if (p.z < q[5] - 0.75f) { ++bad; if (p.z < low) lx = x, ly = y; } low = std::min(low, p.z); } }
        Log("poolgap %d: %d rays, %d deep, %d nothing, lowest %.2f under the water, at %.1f %.1f", i, n, bad, none, q[5] - low, lx, ly);
    }
}
// `gacheck`: which kinds are not found round here
static void GaCheck() { Vec3 mp = Pos(Me()); std::map<std::string, std::pair<int, int>> c; for (auto &a : GACTS) if (Dist(mp, V3(a.x, a.y, a.z)) < 18.f) { char k[32]; std::snprintf(k, sizeof k, "%c 0x%08X", a.kind, a.m); auto &q = c[k]; ++q.first; q.second += GaThere(a); } for (auto &q : c) Log("gacheck %s: %d of %d there", q.first.c_str(), q.second.second, q.second.first); }
// `kick`: shoves every loose-looking object within 15 m and says which ones move (nothing indoors should fly off when brushed against)
static void KickTest() {
    static int (*all)(int *, int) = reinterpret_cast<int (*)(int *, int)>(GetProcAddress(GetModuleHandleA("ScriptHookV.dll"), "?worldGetAllObjects@@YAHPEAHH@Z")); static int o[600]; int n = all ? all(o, 600) : 0, near_ = 0, moved = 0; Vec3 mp = Pos(Me()); std::vector<std::pair<int, Vec3>> v; for (int i = 0; i < n; ++i) if (Exists(o[i]) && Dist(Pos(o[i]), mp) < 15.f && !NB(N<int>(N_IS_ENTITY_ATTACHED, o[i]))) v.push_back({o[i], Pos(o[i])});
    for (auto &q : v) { ++near_; N(N_APPLY_FORCE_TO_ENTITY, q.first, 1, 2.5f, 1.5f, 1.f, 0.f, 0.f, 0.6f, 0, 0, 1, 1, 0, 1); } Wait(1200);
    std::map<std::string, int> c; for (auto &q : v) if (Exists(q.first) && Dist(Pos(q.first), q.second) > 0.05f) { ++moved; char k[24]; std::snprintf(k, sizeof k, "0x%08X", N<uint32_t>(N_GET_ENTITY_MODEL, q.first)); ++c[k]; } std::string t; for (auto &q : c) t += " " + q.first + "x" + std::to_string(q.second); Log("kick: %d objects, %d moved%s", near_, moved, t.c_str());
}
// every frame; the prompts come last, when nothing else asks for the key
static void ActivitiesTick() {
    int now = Now(), me = Me(); Vec3 mp = Pos(me);
    if (g_ga.i >= 0) {
        const GAct &a = GACTS[g_ga.i]; if (Dead(me) || Dist(mp, V3(a.x, a.y, a.z)) > 6.f) { GaEnd(false); return; } g_noPauseUntil = std::max(g_noPauseUntil, a.kind == 'X' || a.kind == 'E' || a.kind == 'N' ? now + 200 : 0);
        if (ComputerOn()) return; if (g_menuOpen) return; bool e = JustPressed(51);
        if (g_ga.step == GS_WALK) { Vec3 v = N<Vec3>(N_GET_ENTITY_VELOCITY, me); if (now > g_ga.until || (now > g_ga.until - 1300 && std::fabs(v.x) + std::fabs(v.y) < 0.05f)) GaSit(true); return; }
        if (g_ga.look > 0 && now > g_ga.look) { g_ga.look = -1; GaLook(); }
        if (g_ga.step == GS_ENTER) { if (GaSceneDone()) GaSit(false); return; }
        if (g_ga.step == GS_EXIT) {
            bool done = GaSeat(a.kind) ? GaSceneDone(0.9f) : a.kind == 'J' ? GaSceneDone() : false; if (!done && now < g_ga.until) return; char k = a.kind; GaEnd(false);
            if (k == 'J') Notify("Fresh wheatgrass juice: health restored."), N(N_SET_ENTITY_HEALTH, me, N<int>(N_GET_ENTITY_MAX_HEALTH, me), 0); else if (k == 'K') { if (g_drinks) { --g_drinks; DrunkApply(); } Notify("That woke you up."); } else if (k == 'V') Drink(); return;
        }
        switch (a.kind) {
        case 'C': case 'H': {
            static int tvSeen = 0, tvFor = -1; if (tvFor != g_ga.i) { tvFor = g_ga.i; Vec3 t = ActAhead(V3(a.x, a.y, a.z), a.h, 4.f); int tv = N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, t.x, t.y, t.z, 6.f, Joaat("ex_prop_ex_tv_flat_01"), 0, 0, 0); tvSeen = 0; if (Exists(tv)) { Vec3 q = Pos(tv); float dh = std::remainder(std::atan2(-(q.x - a.x), q.y - a.y) * 57.2958f - a.h, 360.f); tvSeen = std::fabs(dh) < 65.f; } }
            std::string h; if (a.scr >= 0) { h = "~INPUT_CONTEXT_SECONDARY~ use the computer.~n~"; if (JustPressed(52)) { ComputerOpen(a.scr); return; } }
            else if (tvSeen) { h = g_tvOn ? "~INPUT_CONTEXT_SECONDARY~ turn off the TV. ~INPUT_CELLPHONE_LEFT~ ~INPUT_CELLPHONE_RIGHT~ change channel.~n~" : "~INPUT_CONTEXT_SECONDARY~ turn on the TV.~n~"; if (JustPressed(52)) { if (g_tvOn) TvOff(); else TvOn(ActAhead(V3(a.x, a.y, a.z), a.h, 4.f)); g_ga.tv = 1; } if (g_tvOn && JustPressed(174)) TvChannel(g_tvChannel - 1); if (g_tvOn && JustPressed(175)) TvChannel(g_tvChannel + 1); }
            Help(h + "~INPUT_JUMP~ change position.~n~~INPUT_CONTEXT~ stand up."); if (NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 22)) || JustPressed(22)) { g_ga.pose = (g_ga.pose + 1) % NSEATPOSE; GaSit(false); }
            if (now > g_ga.idle) { static const char *I[] = {"IDLE_A", "IDLE_B", "IDLE_C"}; const SeatDict &d = SEAT_POSES[g_ga.pose]; if (g_ga.until != -1) { GaScene(GaOrigin(a, d), GaTurn(a.h), g_ga.dict.c_str(), I[Rand(3)], false, 2.f); g_ga.until = -1; } else if (GaSceneDone()) { g_ga.until = 0; GaSit(false); } }
            if (e) { if (g_ga.direct) { GaFade(true); GaEnd(true); GaFade(false); } else { GaScene(GaOrigin(a, SEAT_POSES[g_ga.pose]), GaTurn(a.h), g_ga.dict.c_str(), "EXIT", false, 2.f); g_ga.step = GS_EXIT; g_ga.until = now + 6000; } }
            break; }
        case 'N': PianoTick(); if (JustPressed(51) || NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 51))) GaEnd(false); break;
        case 'E': TelescopeTick(a); if (JustPressed(51)) { ActCamEnd(); GaEnd(true); } break;
        case 'X': if (!PoolGameTick()) GaEnd(true); break;
        default:
            Help(a.kind == 'S' ? "~INPUT_CONTEXT~ get out of the shower." : a.kind == 'G' || a.kind == 'Q' || a.kind == 'R' ? "~INPUT_CONTEXT~ stop." : "~INPUT_CONTEXT~ get up.");
            if (e) { bool fade = a.kind != 'L' && a.kind != 'I' && a.kind != 'R'; bool wet = g_ga.wet; if (fade) GaFade(true); if (wet) GaClean(); GaEnd(fade); if (fade) GaFade(false); if (wet) Notify("You are clean."); }
        }
        return;
    }
    static std::vector<int> near_; static int scan = 0; if (now > scan) { scan = now + 300; near_.clear(); for (int i = 0; i < ISL_CNT(GACTS); ++i) { const GAct &a = GACTS[i]; if (std::fabs(a.x - mp.x) < 3.f && std::fabs(a.y - mp.y) < 3.f && std::fabs(mp.z - 1.f - a.fl) < 1.2f) near_.push_back(i); } }
    if (near_.empty() || g_act >= 0 || g_menuOpen || g_webOpen || g_app.kind || g_mActive || CoronaActive() || Dead(me) || InAnyVehicle() || g_helpFrame >= N<int>(N_GET_FRAME_COUNT) - 1 || NB(N<int>(N_IS_PED_RAGDOLL, me)) || NB(N<int>(N_IS_PED_ARMED, me, 4))) return;
    int best = -1; float bd = 9.f; Vec3 f = ActAhead(V3(0, 0, 0), N<float>(N_GET_ENTITY_HEADING, me), 0.35f);
    for (int i : near_) { const GAct &a = GACTS[i]; float d = Dist2(mp, V3(a.x, a.y, 0)); if (d > GaRange(a.kind)) continue; d = Dist2(V3(mp.x + f.x, mp.y + f.y, 0), V3(a.x, a.y, 0)); if (d < bd) { bd = d; best = i; } }
    if (best < 0) return; const GAct &a = GACTS[best]; static int seen = -1, seenAt = 0; static bool ok = false;
    if (seen != best || now > seenAt) { seen = best; seenAt = now + 700; ok = GaThere(a); for (auto &p : g_islPeds) if (Exists(p.ped) && Dist2(Pos(p.ped), V3(a.x, a.y, 0)) < .55f) ok = false; }
    if (!ok) return; Help(std::string("Press ~INPUT_CONTEXT~ to ") + GaPrompt(a.kind) + "."); g_helpFrame = -9; if (JustPressed(51)) GaStart(best);
}
// `gaprobe`: what the seats' numbers come from: pelvis and feet of every pose over its origin
static void GaProbe() {
    int me = Me(); Vec3 p = Pos(me); N(N_FREEZE_ENTITY_POSITION, me, 0);
    auto bones = [&](const char *n, const Vec3 &o, float h) { float c = std::cos(-h / 57.2958f), s = std::sin(-h / 57.2958f); std::string t; for (int b : {11816, 14201, 52301, 31086}) { Vec3 q = N<Vec3>(N_GET_PED_BONE_COORDS, me, b, 0.f, 0.f, 0.f); float x = q.x - o.x, y = q.y - o.y; char k[64]; std::snprintf(k, sizeof k, " (%.2f %.2f %.2f)", x * c - y * s, x * s + y * c, q.z - o.z); t += k; } Log("probe %s: pelvis feet head%s", n, t.c_str()); };
    for (auto &d : SEAT_POSES) { const char *n = IsFemale() ? d.f : d.m; if (!LoadAnimDict(n)) { Log("probe: no %s", n); continue; } GaScene(V3(p.x, p.y, p.z), 0.f, n, "BASE", true, 1000.f); Wait(700); bones(n, p, 0); Vec3 s = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_POSITION, n, "ENTER", 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2), r = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_ROTATION, n, "ENTER", 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2); Log("  enter from %.2f %.2f %.2f h %.0f", s.x, s.y, s.z, r.z); }
    for (const char *n : {"PROP_HUMAN_SEAT_BENCH", "PROP_HUMAN_SEAT_CHAIR_MP_PLAYER", "PROP_HUMAN_SEAT_CHAIR_DRINK_BEER", "PROP_HUMAN_SEAT_BAR", "PROP_HUMAN_SEAT_SUNLOUNGER", "PROP_HUMAN_SEAT_MUSCLE_BENCH_PRESS", "WORLD_HUMAN_SUNBATHE", "WORLD_HUMAN_SUNBATHE_BACK"}) { N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, p.x, p.y, p.z, 0, 0, 0); N(N_SET_ENTITY_HEADING, me, 0.f); Wait(400); N(N_TASK_START_SCENARIO_AT_POSITION, me, n, p.x, p.y, p.z, 0.f, 0, 1, 1); Wait(2600); bones(n, p, 0); }
    for (const char *n : {"ANIM@AMB@YACHT@JACUZZI@SEATED@MALE@VARIATION_01@", "ANIM@AMB@YACHT@JACUZZI@SEATED@FEMALE@VARIATION_01@"}) { if (!LoadAnimDict(n)) { Log("probe: no %s", n); continue; } GaScene(p, 0.f, n, "BASE", true, 1000.f); Wait(700); bones(n, p, 0); }
    N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, p.x, p.y, p.z, 0, 0, 0);
    const char *W = "anim@mp_ferris_wheel"; if (LoadAnimDict(W)) for (const char *c : {"enter_player_one", "enter_player_two", "idle_a_player_one", "exit_player_one"}) for (float t : {0.f, 1.f}) { Vec3 s = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_POSITION, W, c, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, t, 2), r = N<Vec3>(N_GET_ANIM_INITIAL_OFFSET_ROTATION, W, c, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, t, 2); Log("probe %s at %.0f: %.2f %.2f %.2f h %.0f", c, t, s.x, s.y, s.z, r.z); }
}
// `gause <kind> [n]`: go to the n-th nearest of that kind and use it (tests)
static void GaUse(char k, int n) {
    if (g_ga.i >= 0) GaEnd(true); Vec3 mp = Pos(Me()); std::vector<std::pair<float, int>> v; for (int i = 0; i < ISL_CNT(GACTS); ++i) if (GACTS[i].kind == k || (k == 'P' && GACTS[i].scr >= 0)) v.push_back({Dist(mp, V3(GACTS[i].x, GACTS[i].y, GACTS[i].z)), i}); std::sort(v.begin(), v.end()); if (n >= (int)v.size()) { Log("gause: none"); return; }
    const GAct &a = GACTS[v[n].second]; Vec3 s = ActAhead(V3(a.x, a.y, a.fl + 1.f), a.h, GaSeat(a.kind) || a.kind == 'H' || a.kind == 'L' ? .6f : 0.f); N(N_SET_ENTITY_COORDS_NO_OFFSET, Me(), s.x, s.y, s.z, 0, 0, 0); Wait(400); Log("gause: %c %d there: %d", a.kind, v[n].second, Exists(N<int>(N_GET_CLOSEST_OBJECT_OF_TYPE, a.x, a.y, a.z, 3.f, a.m, 0, 0, 0))); GaStart(v[n].second);
}
#include "Billiards.inc"
#include "Computer.inc"

// `seattest`: an islander on the nearest seats of every kind, and how pelvis and feet lie over seat and floor
static void SeatTest() {
    Vec3 mp = Pos(Me()); std::vector<std::pair<float, int>> v; for (int i = 0; i < ISL_CNT(ISL_SEATS); ++i) v.push_back({Dist(mp, V3(ISL_SEATS[i].x, ISL_SEATS[i].y, ISL_SEATS[i].z)), i}); std::sort(v.begin(), v.end()); int n[7] = {0}; uint32_t m = Joaat("a_f_y_tourist_01"); if (!LoadModel(m)) return; std::vector<std::pair<int, int>> on;
    for (auto &q : v) { const IslSeat &s = ISL_SEATS[q.second]; if (q.first > 70.f || n[s.kind] >= 2) continue; ++n[s.kind]; int ped = IslMakePed(m, V3(s.x, s.y, s.z), s.h); if (!ped) continue; IslSit(ped, s); IslPed ip; ip.ped = ped; ip.kind = IP_SEAT; ip.seat = q.second; ip.lastPos = V3(s.x, s.y, s.z); ip.lastMove = Now(); g_islPeds.push_back(ip); on.push_back({ped, q.second}); }
    Wait(5000); for (auto &o : on) { const IslSeat &s = ISL_SEATS[o.second]; if (!Exists(o.first)) continue; float g = GroundAt(s.x, s.y, s.z + .3f, s.z - 1.f); auto z = [&](int b) { return N<Vec3>(N_GET_PED_BONE_COORDS, o.first, b, 0.f, 0.f, 0.f).z; }; Vec3 f = N<Vec3>(N_GET_PED_BONE_COORDS, o.first, 14201, 0.f, 0.f, 0.f); Log("seattest kind %d at %.2f %.2f h %.0f: seat %.2f over floor %.2f, pelvis %+.2f over seat, feet %+.2f %+.2f over floor, using %d, foot dir %.0f", s.kind, s.x, s.y, s.h, s.z - IslFloor(s), IslFloor(s), z(11816) - s.z, z(14201) - IslFloor(s), z(52301) - IslFloor(s), N<int>(N_IS_PED_ACTIVE_IN_SCENARIO, o.first), std::fmod(std::atan2(f.x - s.x, -(f.y - s.y)) * 57.2958f + 360.f, 360.f)); (void)g; }
}
