// Isla Neon's water and lava (included after EngineOnline.inc).
//  - Pools: outside the sea's own bounds GTA answers "sea at 0 m" for every water question, so the river surfaces our pools are
//    made of (MAP_RIVER collision) are never looked at and one walks on the bottom. Inside a pool we answer "no sea here" and
//    give the map's height (its own height map does not reach the island), and the game finds the pool's surface: swimming, diving, splashes, boats.
//  - Waves: a calming quad of the game's own water data over the island, or the swell comes up through the beaches.
//  - Lava: burns people and cars; a wisp of smoke over the crater.
typedef bool (*WaterLevelFn)(const float *, float *, float, float, bool *, void *);
typedef float (*MapTopFn)(float, float);
static uint8_t *g_wtLevel = nullptr, *g_wtTop = nullptr;
static const float *PoolAt(float x, float y) {
    if (x > ISLAND_CX + 750.f || x < ISLAND_CX - 750.f || y > ISLAND_CY + 750.f || y < ISLAND_CY - 750.f) return nullptr;
    for (const float *q : ISLAND_POOLS) {
        float dx = x - q[0], dy = y - q[1]; if (dx * dx + dy * dy > 900.f) continue;
        float r = q[4] / 57.2958f, c = std::cos(r), s = std::sin(r); if (std::fabs(dx * c + dy * s) < q[2] + 0.2f && std::fabs(-dx * s + dy * c) < q[3] + 0.2f) return q;
    }
    return nullptr;
}
static bool WaterLevelHook(const float *p, float *z, float a, float b, bool *c, void *e) {      // "how high is the sea here?"
    const float *q = p ? PoolAt(p[0], p[1]) : nullptr; if (q && p[2] > q[5] - q[6] - 1.5f && p[2] < q[5] + 2.5f) return false;
    return ((WaterLevelFn)g_wtLevel)(p, z, a, b, c, e);
}
// "how high is the map here?" (heightmap.dat ends at x -4050 and says 0 out here): the game looks for a river's or pool's surface from there downwards
static float MapTopHook(float x, float y) { const float *q = PoolAt(x, y); return q ? q[5] + 1.5f : ((MapTopFn)g_wtTop)(x, y); }
static uint8_t *WaterDetour(uint8_t *f, int n, void *to) {      // the first n bytes (whole instructions, none relative) move to a trampoline
    auto *g = (uint8_t *)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); DWORD old = 0; if (!g || !VirtualProtect(f, 12, PAGE_EXECUTE_READWRITE, &old)) return nullptr;
    memcpy(g, f, n); g[n] = 0xFF; g[n + 1] = 0x25; memset(g + n + 2, 0, 4); void *back = f + n; memcpy(g + n + 6, &back, 8);      // jmp [rip] back
    uint8_t j[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0}; memcpy(j + 2, &to, 8); (to == (void *)&MapTopHook ? g_wtTop : g_wtLevel) = g; memcpy(f, j, 12);      // mov rax, to; jmp rax
    VirtualProtect(f, 12, old, &old); FlushInstructionCache(GetCurrentProcess(), f, 12); return g;
}
static void WaterHook() {
    uint8_t *a = EoFind("48 89 5C 24 08 57 48 83 EC 70 4C 8B 8C 24 A8 00 00 00 0F 29 74 24 60");
    uint8_t *b = EoFind("48 83 EC 48 0F 29 74 24 30 0F 29 7C 24 20 0F 28 F8 0F 28 F1 E8 ? ? ? ? 48 85 C0 74 23 80 B8 98 00 00 00 00 74 1A 48 83 B8 A8 00 00 00 00 74 10 0F 28 D6 0F 28 CF 48 8B C8 E8 ? ? ? ? EB 08 F3 0F 10 05");
    if (!a || !b) { Log("water: pools not found (%d %d)", a != nullptr, b != nullptr); return; }
    bool ok = WaterDetour(a, 18, (void *)&WaterLevelHook) && WaterDetour(b, 17, (void *)&MapTopHook); Log("water: pools %s (%d)", ok ? "on" : "FAILED", ISL_CNT(ISLAND_POOLS));
}
#pragma pack(push, 1)
struct WaterCalm { int16_t x0, y0, x1, y1; float keep; };      // keep: the part of the waves' height that stays
#pragma pack(pop)
static WaterCalm **g_wtCalm = nullptr; static uint16_t *g_wtCalmN = nullptr; static uint32_t *g_wtCalmN2 = nullptr; static void *(*g_wtAlloc)(size_t, size_t) = nullptr;
static void WaterCalmInit() {
    uint8_t *a = EoFind("48 8B 05 ? ? ? ? 48 89 05 ? ? ? ? 48 8B 05 ? ? ? ? 48 89 05 ? ? ? ? 48 8D 05 ? ? ? ? 49 0F 4E C7"), *b = EoFind("0F B7 05 ? ? ? ? 89 05 ? ? ? ? 85 DB 74 ? 48 63 C3 48 8B D7 48 8D 0C 40 48 C1 E1 02 E8");
    if (!a || !b) { Log("water: calming quads not found"); return; }
    auto **ptr = (WaterCalm **)(a + 21 + *(int *)(a + 17)); auto *n = (uint16_t *)(b + 7 + *(int *)(b + 3)); if ((uint8_t *)ptr + 8 != (uint8_t *)n) { Log("water: calming quads do not match"); return; }
    g_wtCalm = ptr; g_wtCalmN = n; g_wtCalmN2 = (uint32_t *)(b + 13 + *(int *)(b + 9)); uint8_t *call = b + 31; g_wtAlloc = (void *(*)(size_t, size_t))(call + 5 + *(int *)(call + 1));
}
static void WaterCalmTick() {      // again whenever the game loads a water file (Cayo Perico and back)
    if (!g_wtCalm || !*g_wtCalm || *g_wtCalmN < 1 || *g_wtCalmN > 2000) return;
    WaterCalm mine{(int16_t)(ISLAND_CX - 900), (int16_t)(ISLAND_CY - 800), (int16_t)(ISLAND_CX + 900), (int16_t)(ISLAND_CY + 800), 0.25f}; int n = *g_wtCalmN; const WaterCalm &l = (*g_wtCalm)[n - 1];
    if (l.x0 == mine.x0 && l.y0 == mine.y0 && l.x1 == mine.x1) return;
    auto *q = (WaterCalm *)g_wtAlloc((n + 1) * sizeof(WaterCalm), 0x80); if (!q) return;
    memcpy(q, *g_wtCalm, n * sizeof(WaterCalm)); q[n] = mine; *g_wtCalm = q; *g_wtCalmN = (uint16_t)(n + 1); *g_wtCalmN2 = (uint32_t)(n + 1); Log("water: calm sea round the island (%d quads)", n + 1);
}

// ------------------------------------------------ lava
static float LavaDepth(const Vec3 &p) {      // > 0: over the lava, metres in from its shore; z = the feet
    float dx = p.x - ISLAND_CRATER[0], dy = p.y - ISLAND_CRATER[1], d = ISLAND_CRATER[3] - std::sqrt(dx * dx + dy * dy); if (d > 0 && p.z < ISLAND_CRATER[2] + 1.1f) return d;
    return -1.f;
}
static float g_smokeK = 4.f, g_smokeUp = 10.f; static int g_lavaFx[8] = {0}; static int g_lavaFxT = 0;
static void LavaBurnPed(int ped, bool me) {
    if (!Exists(ped) || Dead(ped)) return; Vec3 p = Pos(ped); p.z -= 1.f; if (N<int>(N_GET_VEHICLE_PED_IS_IN, ped, 0)) return; float d = LavaDepth(p); if (d <= 0) return;
    if (!NB(N<int>(N_IS_ENTITY_ON_FIRE, ped))) N(N_START_ENTITY_FIRE, ped);
    N(N_APPLY_DAMAGE_TO_PED, ped, d > 1.5f ? 16 : 8, 1, 0, 0); if (me) N(N_SET_CONTROL_SHAKE, 0, 200, 160);
}
static void LavaBurnCar(int v) {
    if (!Exists(v) || Dead(v)) return; Vec3 p = Pos(v); p.z -= 0.6f; if (LavaDepth(p) <= 0) return;
    for (int w = 0; w < 6; ++w) N(N_SET_VEHICLE_TYRE_BURST, v, w, 1, 1000.f);
    float h = N<float>(N_GET_VEHICLE_ENGINE_HEALTH, v); N(N_SET_VEHICLE_ENGINE_HEALTH, v, h > 0 ? h - 150.f : std::min(h, -10.f) - 400.f); if (!NB(N<int>(N_IS_ENTITY_ON_FIRE, v))) N(N_START_ENTITY_FIRE, v);
}
static void LavaFxStop() { for (int &h : g_lavaFx) if (h) { N(N_STOP_PARTICLE_FX_LOOPED, h, 0); h = 0; } }
// the lava's glow on the crater's walls and in the smoke, every frame: it breathes a little; faint by day
static void LavaGlow() {
    static bool near_ = false; static int next = 0; int now = Now(); if (now > next) { next = now + 500; near_ = IslandNear(Pos(Me()), 1500.f); } if (!near_) return;
    int hr = N<int>(N_GET_CLOCK_HOURS); bool night = hr >= 19 || hr < 7; float t = now * 0.001f, k = (night ? 1.f : .35f) * (1.f + .12f * std::sin(t * 1.7f) + .07f * std::sin(t * 4.3f)); const float *v = ISLAND_CRATER;
    N(N_DRAW_LIGHT_WITH_RANGE, v[0], v[1], v[2] + 12.f, 255, 84, 18, 62.f, 7.f * k); 
}
static void LavaTick(const Vec3 &mp, int now) {      // every 250 ms near the island
    LavaBurnPed(Me(), true); if (int v = MyVehicle()) LavaBurnCar(v); static int lastCar = 0; if (MyVehicle()) lastCar = MyVehicle(); else if (lastCar) LavaBurnCar(lastCar);
    for (auto &p : g_islPeds) LavaBurnPed(p.ped, false); for (auto &c : g_islCars) LavaBurnCar(c.veh);
    if (now < g_lavaFxT) return; g_lavaFxT = now + 2000; const char *A[1] = {"core"};
    for (const char *a : A) N(N_REQUEST_NAMED_PTFX_ASSET, a); for (const char *a : A) if (!NB(N<int>(N_HAS_NAMED_PTFX_ASSET_LOADED, a))) return;
    struct Fx { int asset; const char *name; float dx, dy, dz, scale; };      // two thin wisps off the lake: a volcano asleep, not a chimney
    static const Fx FX[] = {{0, "ent_amb_smoke_factory_white", 5, 3, 0, 1.f}, {0, "ent_amb_smoke_factory_white", -8, -6, 0, 0.7f}};
    for (int i = 0; i < ISL_CNT(FX); ++i) {
        if (g_lavaFx[i] && NB(N<int>(N_DOES_PARTICLE_FX_LOOPED_EXIST, g_lavaFx[i]))) continue; const Fx &f = FX[i]; const float *v = ISLAND_CRATER;
        N(N_USE_PARTICLE_FX_ASSET, A[f.asset]); g_lavaFx[i] = N<int>(N_START_PARTICLE_FX_LOOPED_AT_COORD, f.name, v[0] + f.dx, v[1] + f.dy, v[2] + f.dz + g_smokeUp, 0.f, 0.f, 0.f, f.scale * g_smokeK, 0, 0, 0, 0);
        if (g_lavaFx[i]) N(N_SET_PARTICLE_FX_LOOPED_FAR_CLIP_DIST, g_lavaFx[i], 3000.f);
        return;      // one every two seconds: the columns do not puff in step
    }
}
static void IslandWaterTick() {      // every tick of IslandLifeTick (250 ms)
    static bool init = false; if (!init) { init = true; WaterHook(); WaterCalmInit(); } WaterCalmTick();
}
#include "Harbour.inc"
