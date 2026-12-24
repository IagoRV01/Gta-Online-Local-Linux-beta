// ---------------------------------------------------------------- The mod shops' way in and out, as in GTA Online (carmod_shop.ysc)
// The garage door goes up as you drive to it. In the entry area, facing the shop, the game takes the wheel: the car drives in
// along Rockstar's own recording while the camera moves, the door comes down behind it, and it stops on the shop's stand.
// Leaving is the same the other way round. The numbers are the script's; a shop that shares its interior with another one
// takes that one's, moved to its own place (func: offset from the origin, turned by the difference in heading).
struct MsV { float x, y, z; };
struct MsCut { const char *rec; MsV pos; float h; MsV c0, r0, c1, r1; float fov; int ms; };
struct MsDoorDef { int hash; const char *model; MsV p; };
struct MsOnline {
    MsV org; float orgH;             // the interior's origin (heading in radians)
    float face, tol;                 // the car's heading to be let in
    MsDoorDef door[2];
    MsCut in, out;                   // rec null: straight in behind a fade (Paleto Bay and Route 68 have no scene)
    MsV bay; float bayH;             // the stand
    const char *ped; MsV pedP; float pedH;
};
static constexpr float MS_HALF = 360.f;
static const MsOnline MS_ONLINE[] = {
    {{-1148.15f, -2003.86f, 13.89f}, 2.36f, 134.34f, 90.f, {{-1871080926, "prop_com_ls_door_01", {-1145.9f, -1991.14f, 14.18f}}, {}},
     {"carmod_01_intro", {-1148.2762f, -1994.0066f, 12.1803f}, 135.1723f, {-1155.4238f, -2018.87f, 13.032037f}, {1.669779f, 0.017783f, -0.949821f},
      {-1156.6876f, -2016.962f, 13.089501f}, {2.467418f, 0.017783f, 7.845163f}, 42.5f, 6250},
     {"carmod_01_outro", {-1151.1986f, -1996.8804f, 12.1803f}, 315.6785f, {-1142.1448f, -1982.4164f, 15.142601f}, {4.845536f, -0.000248f, 149.42671f},
      {-1141.1184f, -1982.4836f, 13.143607f}, {-0.574181f, -0.000248f, -178.2059f}, 50.f, 5500},
     {-1156.727f, -2007.229f, 12.180257f}, 156.25f, "ig_hao", {-1156.3611f, -2000.542f, 12.1803f}, 46.9352f},
    {{730.73f, -1073.13f, 23.02f}, 1.57f, 275.17f, 90.f, {{1168079979, "prop_id2_11_gdoor", {723.12f, -1088.83f, 23.28f}}, {}},
     {"carmod_05_intro", {723.4568f, -1089.1243f, 21.2235f}, 271.0299f, {727.9932f, -1074.5181f, 21.942186f}, {2.894465f, -0.056487f, -172.84708f},
      {731.1161f, -1073.8235f, 21.92089f}, {4.065939f, -0.056487f, -172.16231f}, 42.5f, 6250},
     {"carmod_05_outro", {732.0324f, -1088.135f, 21.169f}, 93.8784f, {710.607f, -1094.4297f, 22.697084f}, {11.841957f, 0.009556f, -57.24487f},
      {714.9925f, -1092.4841f, 22.185455f}, {2.543958f, 0.009556f, -39.35761f}, 50.f, 5500},
     {730.8452f, -1088.3383f, 21.169f}, 319.335f, "s_m_m_autoshop_01", {737.8705f, -1078.1737f, 21.1686f}, 271.5469f},
    {{-343.62f, -131.44f, 39.71f}, -1.92f, 253.84f, 90.f, {{1206354175, "prop_com_ls_door_01", {-356.09f, -134.77f, 40.01f}}, {}},
     {"carmod_06_intro", {-351.2211f, -136.5706f, 38.0096f}, 250.6349f, {}, {}, {}, {}, 42.5f, 6250},
     {"carmod_06_outro", {-348.0383f, -137.0883f, 38.0096f}, 71.4219f, {-368.2748f, -133.08057f, 39.875538f}, {10.126453f, 0.f, -92.06314f},
      {-367.20993f, -133.49985f, 38.513096f}, {4.783289f, 0.f, -65.436745f}, 50.f, 6250},
     {}, 0.f, "s_m_m_autoshop_01", {}, 0.f},
    {{106.42f, 6623.02f, 33.52f}, 0.78f, 46.37f, 360.f, {{-1038180727, "v_ilev_carmod3door", {108.8502f, 6617.8765f, 32.673f}}, {1200466273, "v_ilev_carmod3door", {114.3206f, 6623.226f, 32.7161f}}},
     {}, {}, {111.779f, 6625.314f, 30.7872f}, 44.3001f, "s_m_m_autoshop_01", {107.4948f, 6629.753f, 30.7872f}, 51.6177f},
    {{1180.45f, 2639.85f, 39.48f}, -3.14f, 184.69f, 360.f, {{1391004277, "v_ilev_carmod3door", {1182.3054f, 2645.2422f, 38.807f}}, {-459199009, "v_ilev_carmod3door", {1174.6542f, 2645.2422f, 38.6826f}}},
     {}, {}, {}, 0.f, "s_m_m_autoshop_01", {}, 0.f},
    {{-202.98f, -1312.58f, 29.89f}, -1.57f, 180.71f, 90.f, {{-288764223, "lr_prop_supermod_door_01", {-205.7007f, -1310.6917f, 30.2957f}}, {}},
     {"carmod_SM_intro", {-205.9822f, -1315.4341f, 29.8904f}, 162.3779f, {-197.8978f, -1319.6437f, 31.9083f}, {-3.9028f, 0.0429f, 80.5337f},
      {-200.9182f, -1317.0875f, 31.5489f}, {-3.2649f, 0.0429f, 120.8134f}, 42.5f, 5500},
     {"carmod_SM_outro", {-205.9946f, -1316.0386f, 29.8904f}, 358.7647f, {-203.0339f, -1297.78f, 32.6463f}, {0.1514f, 0.f, 165.955f},
      {-199.7189f, -1297.597f, 32.0562f}, {-8.6217f, 0.f, 171.0568f}, 50.f, 5500},
     {-211.888f, -1324.1129f, 29.8893f}, 163.8972f, "ig_benny", {-216.1331f, -1318.6567f, 29.8893f}, 122.6285f},
};
static const int NMS_ONLINE = (int)(sizeof MS_ONLINE / sizeof *MS_ONLINE);
static int MsTemplate(int s) { return s == 2 ? 0 : s == 4 ? 3 : s; }   // Burton shares LSIA's interior, Route 68 Paleto Bay's
static float MsTurn(int s) { return (MS_ONLINE[s].orgH - MS_ONLINE[MsTemplate(s)].orgH) * 180.f / 3.14159265f; }
static Vec3 MsAt(int s, const MsV &p) {   // a point of the template shop in shop s
    const MsOnline &t = MS_ONLINE[MsTemplate(s)], &o = MS_ONLINE[s];
    float a = o.orgH - t.orgH, dx = p.x - t.org.x, dy = p.y - t.org.y, c = std::cos(a), n = std::sin(a);
    return V3(o.org.x + dx * c - dy * n, o.org.y + dx * n + dy * c, o.org.z + p.z - t.org.z);
}
static Vec3 MsBay(int shop, float *h) {   // where the car stands
    if (shop >= NMS_ONLINE) { const MsShop &s = MS_SHOPS[shop]; *h = s.ph; return V3(s.px, s.py, s.pz); }
    const MsOnline &t = MS_ONLINE[MsTemplate(shop)];
    *h = t.bayH + MsTurn(shop);
    return MsAt(shop, t.bay);
}
static bool MsFacing(int shop, int v) {
    if (shop >= NMS_ONLINE) return true;
    float d = std::fabs(std::fmod(N<float>(N_GET_ENTITY_HEADING, v) - MS_ONLINE[shop].face + 540.f, 360.f) - 180.f);
    return d <= MS_ONLINE[shop].tol;
}
// ---- doors: up as you come close, like every automatic door of the game
static void MsDoorsAuto(int shop) {
    for (const MsDoorDef &d : MS_ONLINE[shop].door) {
        if (!d.hash) continue;
        if (!NB(N<int>(N_IS_DOOR_REGISTERED_WITH_SYSTEM, d.hash))) N(N_ADD_DOOR_TO_SYSTEM, d.hash, Joaat(d.model), d.p.x, d.p.y, d.p.z, 0, 0, 0, 0);
        N(N_DOOR_SYSTEM_SET_AUTOMATIC_DISTANCE, d.hash, 25.f, 0, 1);
        N(N_DOOR_SYSTEM_SET_DOOR_STATE, d.hash, 0, 0, 1);
    }
}
static void MsDoorsSet(int shop, float ratio, int state) {
    if (shop >= NMS_ONLINE) return;
    for (const MsDoorDef &d : MS_ONLINE[shop].door) if (d.hash) { N(N_DOOR_SYSTEM_SET_OPEN_RATIO, d.hash, ratio, 0, 1); N(N_DOOR_SYSTEM_SET_DOOR_STATE, d.hash, state, 0, 1); }
}
// ---- the mechanic
static int g_msPed = 0, g_msPedShop = -1;
static void MsPedTick() {
    if (g_msPed && (!Exists(g_msPed) || Dist(Pos(Me()), Pos(g_msPed)) > 90.f || !YouActive())) { if (Exists(g_msPed)) DeleteEntity(g_msPed); g_msPed = 0; g_msPedShop = -1; }
}
static void MsPedMake(int shop) {
    if (shop >= NMS_ONLINE || (g_msPed && g_msPedShop == shop)) return;
    if (g_msPed && Exists(g_msPed)) DeleteEntity(g_msPed);
    g_msPed = 0;
    const MsOnline &t = MS_ONLINE[MsTemplate(shop)];
    uint32_t m = Joaat(MS_ONLINE[shop].ped);
    if (!LoadModel(m)) return;
    Vec3 p = MsAt(shop, t.pedP);
    g_msPed = N<int>(N_CREATE_PED, 4, m, p.x, p.y, p.z, t.pedH + MsTurn(shop), 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!g_msPed) return;
    g_msPedShop = shop;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, g_msPed, 1, 1);
    N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g_msPed, 1);
    N(N_SET_ENTITY_INVINCIBLE, g_msPed, 1);
    N(N_TASK_START_SCENARIO_IN_PLACE, g_msPed, "WORLD_HUMAN_CLIPBOARD", 0, 1);
}
// ---- the scenes
static const MsCut &MsCutOf(int shop, bool in) { return in ? MS_ONLINE[shop].in : MS_ONLINE[shop].out; }
static bool MsHasCut(int shop) { return shop < NMS_ONLINE && MS_ONLINE[shop].in.rec; }
static void MsRequestCut(int shop, bool in) { if (MsHasCut(shop)) N(N_REQUEST_WAYPOINT_RECORDING, MsCutOf(shop, in).rec); }
static void MsHold() {   // one frame of a scene: nobody at the wheel, no radar
    N(N_DISABLE_ALL_CONTROL_ACTIONS, 0);
    N(N_HIDE_HUD_AND_RADAR_THIS_FRAME);
    Wait(0);
}
// plays the scene; false when it could not (the caller fades instead)
static bool MsPlay(int shop, int v, bool in) {
    if (!MsHasCut(shop)) return false;
    const MsCut &c = MsCutOf(shop, in);
    MsRequestCut(shop, in);
    for (int t0 = Now(); !NB(N<int>(N_GET_IS_WAYPOINT_RECORDING_LOADED, c.rec)) && Now() - t0 < 2500;) MsHold();
    if (!NB(N<int>(N_GET_IS_WAYPOINT_RECORDING_LOADED, c.rec))) { Log("modshop: %s not loaded", c.rec); return false; }
    int me = Me();
    bool shared = in && !c.c0.x;                       // the camera of the shop with the same interior
    const MsCut &k = shared ? MS_ONLINE[MsTemplate(shop)].in : c;
    float turn = shared ? MsTurn(shop) : 0.f;
    Vec3 a = shared ? MsAt(shop, k.c0) : V3(k.c0.x, k.c0.y, k.c0.z), b = shared ? MsAt(shop, k.c1) : V3(k.c1.x, k.c1.y, k.c1.z);
    N(N_SET_PLAYER_CONTROL, Player(), 0, 0);
    N(N_SET_WIDESCREEN_BORDERS, 1, 0);
    N(N_CLEAR_AREA_OF_VEHICLES, c.pos.x, c.pos.y, c.pos.z, 4.f, 0, 0, 0, 0, 0, 0, 0);
    N(N_FREEZE_ENTITY_POSITION, v, 0);
    N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
    N(N_SET_ENTITY_COORDS, v, c.pos.x, c.pos.y, c.pos.z, 0, 0, 0, 1);
    N(N_SET_ENTITY_HEADING, v, c.h);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    N(N_SET_VEHICLE_FORWARD_SPEED, v, 2.f);
    N(N_TASK_VEHICLE_FOLLOW_WAYPOINT_RECORDING, me, v, c.rec, 262144, 0, 0, -1, 3.f, 0, in ? 2.1f : 2.f);
    int cam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
    N(N_SET_CAM_PARAMS, cam, a.x, a.y, a.z, k.r0.x, k.r0.y, k.r0.z + turn, k.fov, 0, 1, 1, 2);
    N(N_SET_CAM_PARAMS, cam, b.x, b.y, b.z, k.r1.x, k.r1.y, k.r1.z + turn, k.fov, k.ms, 1, 1, 2);
    N(N_RENDER_SCRIPT_CAMS, 1, 0, 3000, 1, 0, 0);
    if (g_ms.cam) { N(N_DESTROY_CAM, g_ms.cam, 0); }
    g_ms.cam = cam;
    if (NB(N<int>(N_IS_SCREEN_FADED_OUT))) N(N_DO_SCREEN_FADE_IN, 300);
    MsDoorsSet(shop, 1.f, 0);
    bool benny = MS_SHOPS[shop].kind == 1;
    if (in) N(N_PLAY_SOUND_FROM_ENTITY, -1, "MOD_SHOPS_ENTER_ENGINE_BLIP", v, 0, 0, 0);
    else if (benny) N(N_PLAY_SOUND_FROM_ENTITY, -1, "Exit_Engine_Blips", v, "Lowrider_Super_Mod_Garage_Sounds", 0, 0);
    else N(N_PLAY_SOUND_FROM_ENTITY, -1, "MOD_SHOPS_EXIT_ENGINE_BLIP", v, 0, 0, 0);
    bool braked = false;
    uint32_t task = Joaat("SCRIPT_TASK_VEHICLE_FOLLOW_WAYPOINT_RECORDING");
    for (int t0 = Now(); Now() - t0 < 12000;) {
        MsHold();
        if (!Exists(v) || Dead(me)) break;
        int el = Now() - t0;
        if (in && el > 2000) MsDoorsSet(shop, std::max(0.f, 1.f - (el - 2000) / 2000.f), el > 4000 ? 1 : 0);   // down behind the car
        bool done = el > 700 && N<int>(N_GET_SCRIPT_TASK_STATUS, me, task) == 7;
        if (done && !braked) { braked = true; N(N_PLAY_SOUND_FROM_ENTITY, -1, "MOD_SHOP_BRAKES_ONESHOT", v, 0, 0, 0); }
        if (done && (!in || el >= k.ms)) break;
    }
    N(N_REMOVE_WAYPOINT_RECORDING, c.rec);
    N(N_SET_WIDESCREEN_BORDERS, 0, 0);
    N(N_SET_PLAYER_CONTROL, Player(), 1, 0);
    return true;
}
