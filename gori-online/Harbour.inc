// The harbour's floating docks and the big wheel at the end of the pier (IslandBuilder/Harbour.cs).
//  - Docks: like the pontoons of the game's own marinas they ride the sea: every frame each section takes the water's height and slope.
//  - The wheel: the Ferris Whale of Del Perro Pier (am_ferriswheel): GTA's wheel and sixteen gondolas, 2 degrees a second, its sounds, its
//    seats. The angle comes from the clock, so everybody sees it in the same place.
static struct Dock { int obj = 0; float z = 0, p = 0, r = 0; } g_dock[ISL_CNT(ISL_DOCKS)];
static bool SeaAt(float x, float y, float &h) { h = 0; if (!NB(N<int>(N_GET_WATER_HEIGHT, x, y, 6.f, &h))) { h = 0; return false; } h = std::clamp(h, -2.5f, 2.5f); return true; }
static const float DOCK_DRY = .3f;      // how far the water may stand over the resting line before the section is lifted (the planks are higher)
static void DocksTick(const Vec3 &mp) {
    static int frame = 0; ++frame; float dt = std::min(.1f, N<float>(N_GET_FRAME_TIME));
    for (int i = 0; i < ISL_CNT(ISL_DOCKS); ++i) {
        const float *d = ISL_DOCKS[i]; Dock &k = g_dock[i]; float far_ = Dist2(mp, V3(d[0], d[1], 0)); if (k.obj && (far_ > 760.f || !Exists(k.obj))) { DeleteEntity(k.obj); k = {}; continue; } if (far_ > 720.f) continue;
        if (!k.obj) { uint32_t m = Joaat(d[2] > 0 ? "islaneon_dock" : "islaneon_dock_m"); if (!IslModel(m)) return; k.obj = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, d[0], d[1], 0.f, 0, 0, 0); if (!k.obj) return; N(N_SET_ENTITY_AS_MISSION_ENTITY, k.obj, 1, 1); N(N_SET_ENTITY_HEADING, k.obj, 0.f); N(N_FREEZE_ENTITY_POSITION, k.obj, 1); N(N_SET_ENTITY_LOD_DIST, k.obj, 700); return; }
        int every = far_ < 90.f ? 1 : far_ < 250.f ? 2 : 6; if ((frame + i) % every) continue; float w = d[2] > 0 ? 9.f : 2.f, h[5], sum = 0, top = -9; const float at[5][2] = {{0, 7}, {0, -7}, {-w, 0}, {w, 0}, {0, 0}}; bool ok[5]; int n = 0;
        for (int q = 0; q < 5; ++q) if ((ok[q] = SeaAt(d[0] + at[q][0], d[1] + at[q][1], h[q]))) { sum += h[q]; top = std::max(top, h[q]); ++n; }      // (no answer near the beach: the others speak for it)
        float mean = n ? sum / n : 0.f, e = std::min(1.f, dt * every * 3.2f); for (int q = 0; q < 5; ++q) if (!ok[q]) h[q] = mean;
        k.z += (mean - k.z) * e; if (n) k.z = std::max(k.z, top - DOCK_DRY);      // the crest never comes over the planks
        k.p += (std::clamp((h[0] - h[1]) / 14 * 57.3f, -4.f, 4.f) - k.p) * e; k.r += (std::clamp((h[2] - h[3]) / (2 * w) * 57.3f, -2.5f, 2.5f) - k.r) * e; N(N_SET_ENTITY_COORDS_NO_OFFSET, k.obj, d[0], d[1], k.z, 0, 0, 0); N(N_SET_ENTITY_ROTATION, k.obj, k.p, k.r, 0.f, 2, 1);
    }
}
static struct { int wheel = 0, car[16] = {0}, ride = -1, step = 0, scene = 0, snd[3] = {-1, -1, -1}, until = 0; bool leave = false, bank = false; } g_fw;      // step: 0 off, 1 waiting for a gondola, 2 getting in, 3 riding, 4 getting out
static const float FW_R = 15.3f;
static float FwAngle() { FILETIME f; GetSystemTimeAsFileTime(&f); unsigned long long ms = (((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) / 10000; return (float)(ms % 180000) * 0.002f; }
static float FwPhase(int i, float a) { return std::remainder(22.5f * i - a - 22.5f, 360.f); }      // 0 = at the bottom, falling to it from above
static Vec3 FwCar(int i, float a) { float p = FwPhase(i, a) / 57.29578f, h = ISL_WHEEL[3] / 57.29578f, y = FW_R * std::sin(p); return V3(ISL_WHEEL[0] - std::sin(h) * y, ISL_WHEEL[1] + std::cos(h) * y, ISL_WHEEL[2] - FW_R * std::cos(p)); }
static void FwClear() { for (int &s : g_fw.snd) if (s >= 0) { N(N_STOP_SOUND, s); N(N_RELEASE_SOUND_ID, s); } if (g_fw.wheel) DeleteEntity(g_fw.wheel); for (int &c : g_fw.car) if (c) DeleteEntity(c); if (g_fw.ride >= 0) { N(N_CLEAR_PED_TASKS_IMMEDIATELY, Me()); } g_fw = {}; }
static void FwScene(const char *clip, bool loop) {
    int c = g_fw.car[g_fw.ride]; Vec3 p = Pos(c); g_fw.scene = N<int>(N_CREATE_SYNCHRONIZED_SCENE, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 2); (void)p; N(N_ATTACH_SYNCHRONIZED_SCENE_TO_ENTITY, g_fw.scene, c, -1); N(N_SET_SYNCHRONIZED_SCENE_LOOPED, g_fw.scene, loop); N(N_SET_SYNCHRONIZED_SCENE_HOLD_LAST_FRAME, g_fw.scene, 1);
    N(N_TASK_SYNCHRONIZED_SCENE, Me(), g_fw.scene, "anim@mp_ferris_wheel", clip, 8.f, -8.f, 131072 | 13, 0, 1000.f, 0);
}
static void FwOut() { Vec3 q = V3(ISL_WHEELQ[0], ISL_WHEELQ[1], ISL_WHEELQ[2] + 1.f); int me = Me(); N(N_CLEAR_PED_TASKS_IMMEDIATELY, me); N(N_SET_ENTITY_COORDS_NO_OFFSET, me, q.x, q.y, q.z, 0, 0, 0); g_fw.ride = -1; g_fw.step = 0; g_fw.leave = false; N(N_STOP_AUDIO_SCENE, "FAIRGROUND_RIDES_FERRIS_WHALE"); }
static void WheelTick(const Vec3 &mp) {
    float far_ = Dist2(mp, V3(ISL_WHEEL[0], ISL_WHEEL[1], 0)); if (far_ > 1300.f && g_fw.wheel) { FwClear(); return; } if (far_ > 1200.f) return; float a = FwAngle();
    if (!g_fw.wheel || !g_fw.car[15]) {
        uint32_t mw = Joaat("prop_ld_ferris_wheel"), mc = Joaat("prop_ferris_car_01"); if (!IslModel(mw) || !IslModel(mc)) return;
        auto make = [](uint32_t m, const Vec3 &p) { int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, m, p.x, p.y, p.z, 0, 0, 0); if (o) { N(N_SET_ENTITY_AS_MISSION_ENTITY, o, 1, 1); N(N_SET_ENTITY_HEADING, o, ISL_WHEEL[3]); N(N_FREEZE_ENTITY_POSITION, o, 1); N(N_SET_ENTITY_LOD_DIST, o, 1000); } return o; };
        if (!g_fw.wheel) { g_fw.wheel = make(mw, V3(ISL_WHEEL[0], ISL_WHEEL[1], ISL_WHEEL[2])); return; } for (int i = 0, n = 0; i < 16 && n < 4; ++i) if (!g_fw.car[i]) { g_fw.car[i] = make(mc, FwCar(i, a)); ++n; } if (g_fw.car[15]) Log("wheel: up"); return;
    }
    N(N_SET_ENTITY_ROTATION, g_fw.wheel, -a - 22.5f, 0.f, ISL_WHEEL[3], 2, 1); for (int i = 0; i < 16; ++i) { Vec3 p = FwCar(i, a); N(N_SET_ENTITY_COORDS_NO_OFFSET, g_fw.car[i], p.x, p.y, p.z, 0, 0, 0); }
    if (far_ < 90.f && g_fw.snd[0] < 0) { if (N<int>(N_REQUEST_SCRIPT_AUDIO_BANK, "SCRIPT\\FERRIS_WHALE_01", 0, -1) && N<int>(N_REQUEST_SCRIPT_AUDIO_BANK, "SCRIPT\\FERRIS_WHALE_02", 0, -1)) { const char *S[3] = {"GENERATOR", "SLOW_SQUEAK", "CARRIAGE"}; for (int i = 0; i < 3; ++i) { g_fw.snd[i] = N<int>(N_GET_SOUND_ID); N(N_PLAY_SOUND_FROM_ENTITY, g_fw.snd[i], S[i], i == 2 ? g_fw.car[1] : g_fw.wheel, "THE_FERRIS_WHALE_SOUNDSET", 0, 0); } } }
    else if (far_ > 130.f && g_fw.snd[0] >= 0) for (int &s : g_fw.snd) { N(N_STOP_SOUND, s); N(N_RELEASE_SOUND_ID, s); s = -1; }
    int me = Me(); if (g_fw.ride >= 0 && Dist(mp, Pos(g_fw.car[g_fw.ride])) > 12.f) { g_fw.ride = -1; g_fw.step = 0; g_fw.leave = false; N(N_STOP_AUDIO_SCENE, "FAIRGROUND_RIDES_FERRIS_WHALE"); }      // taken elsewhere
    if (Dead(me) && g_fw.step) { g_fw.step = 0; g_fw.ride = -1; return; }
    switch (g_fw.step) {
    case 0: if (Dist(mp, V3(ISL_WHEELQ[0], ISL_WHEELQ[1], ISL_WHEELQ[2] + 1.f)) < 2.2f && !InAnyVehicle() && !g_menuOpen && !GaBusy()) { Help("Press ~INPUT_CONTEXT~ to ride the Ferris Whale."); if (JustPressed(51) && LoadAnimDict("anim@mp_ferris_wheel")) { g_fw.step = 1; g_fw.until = Now() + 26000; } } break;
    case 1: Help("The next gondola is on its way.~n~~INPUT_CONTEXT~ cancel."); if (JustPressed(51) || Now() > g_fw.until || Dist(mp, V3(ISL_WHEELQ[0], ISL_WHEELQ[1], ISL_WHEELQ[2] + 1.f)) > 5.f) { g_fw.step = 0; break; }
        for (int i = 0; i < 16; ++i) { float p = FwPhase(i, a); if (p > 0.f && p < 6.5f) { g_fw.ride = i; g_fw.step = 2; g_fw.until = Now() + 9000; N(N_SET_CURRENT_PED_WEAPON, me, Joaat("weapon_unarmed"), 1); FwScene("enter_player_one", false); N(N_START_AUDIO_SCENE, "FAIRGROUND_RIDES_FERRIS_WHALE"); Log("wheel: into gondola %d", i); break; } } break;
    case 2: if (N<float>(N_GET_SYNCHRONIZED_SCENE_PHASE, g_fw.scene) > .98f || Now() > g_fw.until) { FwScene("idle_a_player_one", true); g_fw.step = 3; g_fw.leave = false; } break;
    case 3: Help(g_fw.leave ? "You get off at the bottom.~n~~INPUT_CONTEXT~ stay on. ~INPUT_ENTER~ get off now." : "~INPUT_CONTEXT~ get off at the bottom.~n~~INPUT_NEXT_CAMERA~ change the view."); N(N_DISABLE_CONTROL_ACTION, 0, 23, 1); if (JustPressed(51)) g_fw.leave = !g_fw.leave; if (g_fw.leave && NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 0, 23))) { GaFade(true); FwOut(); GaFade(false); break; }
        if (g_fw.leave) { float p = FwPhase(g_fw.ride, a); if (p > 0.f && p < 5.f) { FwScene("exit_player_one", false); g_fw.step = 4; g_fw.until = Now() + 9000; } } break;
    case 4: if (N<float>(N_GET_SYNCHRONIZED_SCENE_PHASE, g_fw.scene) > .95f || Now() > g_fw.until) { Vec3 p = Pos(me); bool ok = Dist2(p, V3(ISL_WHEELQ[0], ISL_WHEELQ[1], 0)) < 4.5f; if (ok) { N(N_CLEAR_PED_TASKS, me); g_fw.ride = -1; g_fw.step = 0; g_fw.leave = false; N(N_STOP_AUDIO_SCENE, "FAIRGROUND_RIDES_FERRIS_WHALE"); } else { Log("wheel: off at %.1f %.1f %.1f", p.x, p.y, p.z); FwOut(); } } break;
    }
}
static void HarbourTick() {      // every frame
    static bool was = false; Vec3 mp = Pos(Me()); if (!MapPack() || !IslandNear(mp, 1500.f)) { if (was) { was = false; FwClear(); for (Dock &d : g_dock) if (d.obj) { DeleteEntity(d.obj); d = {}; } } return; } was = true; DocksTick(mp); WheelTick(mp);
}
static void HarbourInfo() { int n = 0; float lo = 9, hi = -9; for (Dock &d : g_dock) if (d.obj) { ++n; lo = std::min(lo, d.z); hi = std::max(hi, d.z); } Log("harbour: %d docks, z %.2f..%.2f; wheel %d cars %d step %d ride %d angle %.1f", n, lo, hi, g_fw.wheel, g_fw.car[15], g_fw.step, g_fw.ride, FwAngle()); if (g_fw.ride >= 0) { Vec3 p = Pos(Me()), c = Pos(g_fw.car[g_fw.ride]); Log("  gondola %.1f %.1f %.1f, you %.1f %.1f %.1f", c.x, c.y, c.z, p.x, p.y, p.z); } }
