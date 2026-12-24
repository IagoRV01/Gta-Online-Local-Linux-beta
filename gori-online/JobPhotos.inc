// ---------------------------------------------------------------- the photographer of the job cards (a tool, by command)
// `jobphotos [c|r|s|d|h|a|all] [from]`: goes to every job, sets a scene of it (a race's start grid with its cars and props,
// a mission's opposition, a survival's attackers), looks for the best camera and asks for a picture by writing jobphoto.req
// (its name); scripts/bc250/jobphotos.sh takes it and removes the file. jobphoto.done lists the names not to take again.
// `jobphoto <key>` sets one scene and leaves it (jobphotos stop: back).
static std::string JobPhotoId(const CoronaDef &d) { return JobPhotoIdOf(d.key, d.title); }
static int g_jpAlt = 0;   // a retake: the next best camera (1) or the one after (2), at least 45 degrees from the ones before
static bool g_jpStop = false;
static int g_jpCam = 0;
static std::vector<int> g_jpEnts;
struct JpPlace { const char *title; float x, y, z; const char *cast, *weapon, *vehicle; };
// where each heist's stage is photographed (their lobbies have no place of their own)
static const JpPlace JP_HEISTS[] = {
    {"The Fleeca Job - Scope Out", -2975.f, 483.f, 15.3f, "", "", "schafter2"}, {"The Fleeca Job - Kuruma", -330.f, -780.f, 34.f, "g_m_y_korean_01", "weapon_microsmg", "kuruma2"},
    {"The Fleeca Job - Finale", -2969.f, 469.f, 15.3f, "hc_gunman", "weapon_carbinerifle", "kuruma2"},
    {"The Prison Break - Plane", -1245.f, -3005.f, 13.9f, "g_m_y_mexgoon_01", "weapon_assaultrifle", "velum2"}, {"The Prison Break - Bus", 1960.f, 2600.f, 46.f, "s_m_m_prisguard_01", "weapon_pistol", "pbus"},
    {"The Prison Break - Station", 440.f, -1020.f, 28.6f, "s_m_y_cop_01", "weapon_pistol", "police3"}, {"The Prison Break - Wet Work", -1010.f, -480.f, 37.f, "s_m_m_highsec_01", "weapon_carbinerifle", "baller2"},
    {"The Prison Break - Finale", 1870.f, 2605.f, 45.7f, "s_m_y_blackops_01", "weapon_carbinerifle", "pbus"},
    {"The Humane Labs Raid - Key Codes", 1140.f, -650.f, 56.7f, "s_m_m_highsec_01", "weapon_pistol", "schafter2"}, {"The Humane Labs Raid - Insurgents", 2300.f, 3050.f, 46.5f, "s_m_y_blackops_01", "weapon_carbinerifle", "insurgent"},
    {"The Humane Labs Raid - EMP", 1270.f, 3120.f, 40.4f, "s_m_y_marine_01", "weapon_carbinerifle", "barracks"}, {"The Humane Labs Raid - Valkyrie", 1735.f, 3280.f, 41.1f, "s_m_y_blackops_02", "weapon_carbinerifle", "valkyrie"},
    {"The Humane Labs Raid - Deliver EMP", 3410.f, 3760.f, 30.4f, "s_m_y_blackops_01", "weapon_carbinerifle", "insurgent2"}, {"The Humane Labs Raid - Finale", 3426.f, 3745.f, 30.5f, "s_m_y_blackops_02", "weapon_specialcarbine", ""},
    {"Series A Funding - Coke", 1230.f, -2980.f, 9.3f, "s_m_y_dockwork_01", "weapon_microsmg", "speedo"}, {"Series A Funding - Trash Truck", -350.f, -1560.f, 25.2f, "", "", "trash"},
    {"Series A Funding - Bikers", 975.f, -120.f, 74.3f, "g_m_y_lost_01", "weapon_sawnoffshotgun", "gburrito"}, {"Series A Funding - Weed", 2220.f, 5600.f, 53.8f, "a_m_m_hillbilly_01", "weapon_pumpshotgun", "benson"},
    {"Series A Funding - Steal Meth", 1390.f, 3600.f, 34.9f, "g_m_y_lost_02", "weapon_assaultrifle", "journey"}, {"Series A Funding - Finale", 1368.f, 1147.f, 113.8f, "g_m_y_mexgoon_01", "weapon_assaultrifle", "speedo"},
    {"The Pacific Standard Job - Vans", -230.f, 280.f, 92.f, "", "", "boxville4"}, {"The Pacific Standard Job - Signal", 1400.f, 3000.f, 40.5f, "s_m_m_highsec_01", "weapon_carbinerifle", "mesa3"},
    {"The Pacific Standard Job - Hack", 755.f, -980.f, 24.8f, "g_m_y_korean_02", "weapon_pistol", "boxville4"}, {"The Pacific Standard Job - Convoy", 1160.f, 6480.f, 21.f, "s_m_y_blackops_01", "weapon_carbinerifle", "barracks"},
    {"The Pacific Standard Job - Bikes", 60.f, 3700.f, 39.7f, "g_m_y_lost_01", "weapon_assaultrifle", "lectro"}, {"The Pacific Standard Job - Finale", 225.f, 200.f, 105.4f, "mp_g_m_pros_01", "weapon_carbinerifle", ""},
    {"The Diamond Casino Heist - Keycards", 890.f, 10.f, 78.9f, "s_m_y_westsec_01", "weapon_pistol", ""}, {"The Diamond Casino Heist - Getaway", 720.f, -820.f, 24.5f, "", "", "sultan2"},
    {"The Diamond Casino Heist - Finale", 925.f, 45.f, 80.9f, "mp_g_m_pros_01", "weapon_carbinerifle", "stockade"},
    {"The Cayo Perico Heist - Gather Intel", 1700.f, 3250.f, 41.f, "", "", "manchez2"}, {"The Cayo Perico Heist - Plasma Cutter", -1040.f, -2720.f, 13.8f, "s_m_m_highsec_02", "weapon_carbinerifle", "baller2"},
    {"The Cayo Perico Heist - Finale", 1010.f, -3180.f, 5.9f, "s_m_y_blackops_01", "weapon_carbinerifle", "winky"},
    {"The Kortz Center Heist - Blueprints", -2290.f, 370.f, 174.6f, "s_m_m_security_01", "weapon_pistol", ""}, {"The Kortz Center Heist - Cutting Tools", 1210.f, 1860.f, 78.9f, "s_m_y_construct_01", "weapon_pumpshotgun", "tiptruck"},
    {"The Kortz Center Heist - Finale", -2300.f, 280.f, 169.6f, "mp_g_m_pros_01", "weapon_carbinerifle", ""},
};
static void JpClear() {
    for (int e : g_jpEnts) if (Exists(e)) { int x = e; N(N_SET_ENTITY_AS_MISSION_ENTITY, x, 1, 1); N(N_DELETE_ENTITY, &x); }
    g_jpEnts.clear();
}
static void JpWait(int ms);
static int JpPed(const std::string &model, const std::string &weapon, Vec3 p, float h, int pose) {
    uint32_t m = Joaat(model.c_str());
    if (!LoadModel(m)) return 0;
    p.z = GroundAt(p.x, p.y, p.z + 1.5f, p.z);
    int ped = N<int>(N_CREATE_PED, 26, m, p.x, p.y, p.z, h, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!ped) return 0;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, ped, 1, 1);
    N(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
    N(N_SET_PED_RANDOM_COMPONENT_VARIATION, ped, 0);
    if (!weapon.empty()) { N(N_GIVE_WEAPON_TO_PED, ped, Joaat(weapon.c_str()), 100, 0, 1); N(N_SET_CURRENT_PED_WEAPON, ped, Joaat(weapon.c_str()), 1); }
    if (pose == 1 && !weapon.empty()) { float r = h * 3.14159f / 180.f; N(N_TASK_AIM_GUN_AT_COORD, ped, p.x - std::sin(r) * 20.f, p.y + std::cos(r) * 20.f, p.z + 1.3f, -1, 1, 0); }
    else if (pose == 2 && weapon.empty()) N(N_TASK_START_SCENARIO_IN_PLACE, ped, "WORLD_HUMAN_SMOKING", 0, 1);
    else if (!weapon.empty()) N(N_TASK_START_SCENARIO_IN_PLACE, ped, "WORLD_HUMAN_GUARD_STAND", 0, 0);
    g_jpEnts.push_back(ped);
    return ped;
}
static int JpCar(const std::string &model, Vec3 p, float h, int colour) {
    uint32_t m = ModelHash(model);
    if (!LoadModel(m)) return 0;
    int v = N<int>(N_CREATE_VEHICLE, m, p.x, p.y, p.z, h, 0, 0, 0);
    N(N_SET_MODEL_AS_NO_LONGER_NEEDED, m);
    if (!v) return 0;
    N(N_SET_ENTITY_AS_MISSION_ENTITY, v, 1, 1);
    N<int>(N_SET_VEHICLE_ON_GROUND_PROPERLY, v, 5.0f);
    JpWait(450);   // on its wheels before it is held
    N(N_SET_VEHICLE_DIRT_LEVEL, v, 0.f);
    if (colour >= 0) N(N_SET_VEHICLE_COLOURS, v, colour, colour);
    N(N_SET_VEHICLE_ENGINE_ON, v, 1, 1, 0);
    N(N_FREEZE_ENTITY_POSITION, v, 1);
    g_jpEnts.push_back(v);
    return v;
}
static float JpFree(const Vec3 &a, const Vec3 &b, int ignore) {   // how far from a towards b nothing is in the way
    int t = N<int>(N_START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, a.x, a.y, a.z, b.x, b.y, b.z, 1 | 16 | 256, ignore, 7);
    int hit = 0, ent = 0; Vec3 e{}, n{};
    N<int>(N_GET_SHAPE_TEST_RESULT, t, &hit, &e, &n, &ent);
    return hit ? Dist(e, a) : Dist(a, b);
}
static void JpWait(int ms) {   // the picture has no HUD, no traffic in front, the afternoon sun
    for (int until = Now() + ms; Now() < until;) {
        N(N_HIDE_HUD_AND_RADAR_THIS_FRAME); N(N_THEFEED_HIDE_THIS_FRAME); N(N_DISPLAY_RADAR, 0);
        N(N_SET_CLOCK_TIME, 17, 10, 0);   // the session's clock (LocalOnline) sets it back
        N(N_SET_PED_DENSITY_MULTIPLIER_THIS_FRAME, 0.f); N(N_SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, 0.f);
        Sleep(45);   // some 15 frames a second: the BC-250 stays cool through hundreds of pictures
        Wait(0);
    }
}
static void JpCam(const Vec3 &c, const Vec3 &at, float fov) {
    if (!g_jpCam || !NB(N<int>(N_DOES_CAM_EXIST, g_jpCam))) g_jpCam = N<int>(N_CREATE_CAM, "DEFAULT_SCRIPTED_CAMERA", 1);
    N(N_SET_CAM_COORD, g_jpCam, c.x, c.y, c.z);
    N(N_POINT_CAM_AT_COORD, g_jpCam, at.x, at.y, at.z);
    N(N_SET_CAM_FOV, g_jpCam, fov);
    N(N_SET_CAM_ACTIVE, g_jpCam, 1);
    N(N_RENDER_SCRIPT_CAMS, 1, 0, 0, 1, 0, 0);
}
static Vec3 JpAt(const Vec3 &p, float h, float fwd, float right, float up) {   // a point relative to p with heading h
    float r = h * 3.14159265f / 180.f;
    return V3(p.x - std::sin(r) * fwd + std::cos(r) * right, p.y + std::cos(r) * fwd + std::sin(r) * right, p.z + up);
}
static void JpGo(const Vec3 &p) {   // the world around p, streamed with the character (hidden) next to it
    int me = Me();
    N(N_SET_ENTITY_INVINCIBLE, me, 1, 0); N(N_FREEZE_ENTITY_POSITION, me, 1); N(N_SET_ENTITY_VISIBLE, me, 0, 0); N(N_SET_ENTITY_COLLISION, me, 0, 0);
    N(N_SET_ENTITY_COORDS_NO_OFFSET, me, p.x, p.y, p.z + 25.f, 0, 0, 0);
    N(N_SET_FOCUS_POS_AND_VEL, p.x, p.y, p.z, 0.f, 0.f, 0.f);
    N(N_REQUEST_COLLISION_AT_COORD, p.x, p.y, p.z);
    for (int i = 0; i < 60; ++i) { float z = 0.f; if (i > 8 && NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, p.x, p.y, p.z + 3.f, &z, 0, 0))) break; JpWait(50); }
    N(N_NEW_LOAD_SCENE_START_SPHERE, p.x, p.y, p.z, 90.f, 0);
    for (int until = Now() + 5000; Now() < until && !NB(N<int>(N_IS_NEW_LOAD_SCENE_LOADED)); ) JpWait(50);
    N(N_NEW_LOAD_SCENE_STOP);
}
static bool JpScene(const CoronaDef &d) {
    JpClear();
    char k = d.key.empty() ? 'c' : d.key[0];
    if (k == 'r') {
        const RaceDef *r = nullptr;
        std::string file = d.key.substr(d.key.find(',', 2) + 1);
        for (auto &x : g_raceList) if (x.file == file) r = &x;
        if (!r || r->grid.empty()) return false;
        RaceDef full;   // the list has no props: the race's own file does
        if (LoadRaceFile(file, full, true) && !full.grid.empty()) r = &full;
        Vec3 s = r->grid[0].first; float h = r->grid[0].second;
        JpGo(s);
        int made = 0;
        for (const RaceProp &p : r->props) {   // the track around the start
            if (Dist(p.pos, s) > 260.f || made > 160 || !LoadModel(p.hash)) continue;
            int o = N<int>(N_CREATE_OBJECT_NO_OFFSET, p.hash, p.pos.x, p.pos.y, p.pos.z, 0, 1, 0);
            if (!o) continue;
            N(N_SET_ENTITY_ROTATION, o, p.rot.x, p.rot.y, p.rot.z, 2, 1);
            if (p.tex >= 0) N(N_SET_OBJECT_TINT_INDEX, o, p.tex);
            N(N_FREEZE_ENTITY_POSITION, o, 1);
            g_jpEnts.push_back(o); ++made;
        }
        JpWait(made ? 1200 : 300);
        static const int COL[] = {27, 70, 89, 38, 92, 111, 135, 61};
        std::vector<std::string> cars = r->vehicles; if (cars.empty()) {
            if (r->type == "Air Race") cars = {"besra", "stunt", "velum", "cuban800"};
            else if (r->type == "Sea Race") cars = {"jetmax", "squalo", "suntrap", "tropic"};
            else cars = {"elegy", "sultanrs", "jester", "massacro"};
        }
        uint32_t seed = Joaat(file.c_str());
        int lead = 0;
        for (int i = 0; i < 4 && i < (int)r->grid.size(); ++i) {
            int v = JpCar(cars[(seed + i) % cars.size()], r->grid[i].first, r->grid[i].second, COL[(seed + i * 3) % 8]);
            if (!i) lead = v;
        }
        if (!lead) return false;
        // a low three-quarter view from the front, on the side (and at the distance) that has the clearest sight
        Vec3 mn{}, mx{}; N(N_GET_MODEL_DIMENSIONS, N<uint32_t>(N_GET_ENTITY_MODEL, lead), &mn, &mx);
        float len = std::max(3.5f, mx.y - mn.y), tall = std::max(1.2f, mx.z - mn.z);
        Vec3 p = Pos(lead), best{}; float bs = -1.f;
        for (int side = -1; side <= 1; side += 2) for (float a : {28.f, 42.f, 18.f}) {
            Vec3 c = JpAt(p, h + side * a, len * 1.35f + 2.2f, 0.f, tall * 0.45f + 0.35f);
            float gz = GroundAt(c.x, c.y, c.z + 2.f, c.z - 1.f); if (c.z < gz + 0.5f) c.z = gz + 0.5f;
            float want = Dist(c, p), free = JpFree(p, c, lead), score = std::min(1.f, free / want) * 10.f + (a == 28.f ? 1.f : 0.f) + (side > 0 ? 0.2f : 0.f);
            if (g_jpAlt && (side > 0) == (g_jpAlt == 1)) score -= 5.f;   // a retake: the other side first
            if (score > bs) { bs = score; best = c; }
        }
        JpCam(best, V3(p.x, p.y, p.z + 0.35f), 48.f);
        return true;
    }
    Vec3 t = d.at; std::string cast, weapon, car; int n = 3;
    if (k == 'c') {
        int c = std::atoi(d.key.c_str() + 2), i = std::atoi(d.key.c_str() + d.key.find(',', 2) + 1);
        const ContactMission &m = CONTACTS[c].missions[i];
        if (m.enemy) cast = m.enemy; if (m.weapon) weapon = m.weapon; if (m.vehicle) car = m.vehicle;
        if (m.kind == CM_DESTROY && car.empty()) car = "speedo"; if (m.kind == CM_PACKAGE && car.empty()) car = "";
        if (car.size()) n = 2;
    } else if (k == 's') { cast = "g_m_y_lost_01"; weapon = "weapon_assaultrifle"; n = 5; }
    else if (k == 'd') { cast = "mp_g_m_pros_01"; weapon = "weapon_carbinerifle"; n = 2; }
    else if (k == 'a') { car = "zr380"; n = 0; }
    else if (k == 'h') for (auto &x : JP_HEISTS) if (d.title == x.title) { t = V3(x.x, x.y, x.z); cast = x.cast; weapon = x.weapon; car = x.vehicle; n = car.empty() ? 3 : 2; }
    if (t.x == 0.f && t.y == 0.f) return false;
    JpGo(t);
    float gz = GroundAt(t.x, t.y, t.z + 2.f, t.z);
    if (std::fabs(gz - t.z) < 25.f) t.z = gz;
    Vec3 safe{};   // off a roof: the pavement or yard next to it
    if (k != 'h' && NB(N<int>(N_GET_SAFE_COORD_FOR_PED, t.x, t.y, t.z, 0, &safe, 16)) && Dist(safe, t) < 35.f && safe.z < t.z + 1.f) t = safe;
    if (k != 'h' && N<int>(N_GET_INTERIOR_AT_COORDS, t.x, t.y, t.z + 0.5f)) {   // indoors: the street outside
        Vec3 st{}; if (NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, t.x, t.y, t.z, &st, 1, 3.f, 0.f)) && Dist(st, t) < 80.f) { t = st; JpGo(t); t.z = GroundAt(t.x, t.y, t.z + 2.f, t.z); }
    }
    if (g_jpAlt >= 2) {   // a retake whose place had no floor (a room that never loads from outside): the street next to it
        Vec3 st{}; if (NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, t.x, t.y, t.z, &st, 1, 3.f, 0.f)) && Dist(st, t) < 150.f) { t = st; JpGo(t); t.z = GroundAt(t.x, t.y, t.z + 2.f, t.z); }
    }
    // the camera: 16 ways round and two distances, a clear sight of the scene and something to see behind it
    float dist = car.empty() ? 4.9f : 6.9f, bs = -1e9f, bh = 0.f, bd = dist;
    std::vector<float> used;
    for (int pass = 0; pass <= g_jpAlt; ++pass) {
    if (pass) used.push_back(bh);
    bs = -1e9f;
    for (float dd : {dist, dist * 0.8f}) for (int a = 0; a < 16; ++a) {
        float h = a * 22.5f; bool skip = false;
        for (float u : used) skip = skip || std::fabs(std::fmod(h - u + 540.f, 360.f) - 180.f) < 44.f;
        if (skip) continue;
        Vec3 eye = V3(t.x, t.y, t.z + 1.3f), c = JpAt(eye, h, dd, 0.f, 0.2f), back = JpAt(eye, h, -90.f, 0.f, 8.f);
        float f = JpFree(eye, c, 0), b = JpFree(eye, back, 0);
        float g = GroundAt(c.x, c.y, c.z + 1.f, c.z - 1.5f), flat = std::fabs(g - t.z);
        float side = std::min(JpFree(eye, JpAt(eye, h, -3.f, 4.f, 0.f), 0), JpFree(eye, JpAt(eye, h, -3.f, -4.f, 0.f), 0));
        float near1 = std::min(JpFree(c, JpAt(c, h, -1.2f, 1.3f, 0.f), 0), JpFree(c, JpAt(c, h, -1.2f, -1.3f, 0.f), 0));   // a wall or post right beside the lens
        float sun = std::cos((h - 100.f) * 3.14159f / 180.f);   // the afternoon sun is in the west: the camera looks away from it
        float s = (f < dd - 0.2f ? -60.f : 0.f) + (near1 < 1.6f ? -14.f : 0.f) + std::min(b, 60.f) * 0.35f + std::min(side, 4.f) * 2.f - flat * 3.f + sun * 5.f - (dd < dist ? 3.f : 0.f);
        if (s > bs) { bs = s; bh = h; bd = dd; }
    }
    }
    if (car.size()) {   // where it stands level on the ground; nowhere: without it
        bool good = false;
        static const float CP[][2] = {{-1.6f, 0.f}, {-2.6f, 1.6f}, {-2.6f, -1.6f}, {-4.2f, 0.f}};
        for (auto &cp : CP) {
            Vec3 want = JpAt(t, bh, cp[0], cp[1], 0.3f);
            int v = JpCar(car, want, bh + 35.f, -1);
            if (!v) break;
            Vec3 at = Pos(v), mn{}, mx{}; N(N_GET_MODEL_DIMENSIONS, N<uint32_t>(N_GET_ENTITY_MODEL, v), &mn, &mx);
            float gz2 = GroundAt(at.x, at.y, t.z + 1.5f, t.z);
            good = std::fabs(N<float>(N_GET_ENTITY_ROLL, v)) < 9.f && std::fabs(N<float>(N_GET_ENTITY_PITCH, v)) < 11.f && std::fabs(at.z + mn.z - gz2) < 0.6f && std::fabs(gz2 - t.z) < 1.5f &&
                   JpFree(V3(t.x, t.y, t.z + 1.2f), V3(at.x, at.y, at.z + 0.6f), v) > Dist(t, at) - 1.2f;
            if (good) break;
            g_jpEnts.pop_back(); int x = v; N(N_DELETE_ENTITY, &x);
        }
        if (!good) { car.clear(); if (!cast.empty()) { n = 3; bd = std::min(bd, 4.9f); } }
    }
    if (cast == "hc_gunman") cast = "mp_g_m_pros_01";
    static const float X[] = {0.f, 1.35f, -1.4f, 2.6f, -2.7f}, Y[] = {0.6f, -0.3f, -0.6f, -1.4f, -1.7f};
    if (!cast.empty()) for (int i = 0; i < n; ++i) {
        float x = car.empty() ? X[i] : (i ? -2.f : 1.9f), y = car.empty() ? Y[i] : (i ? 0.2f : 1.0f);
        Vec3 at = JpAt(t, bh, y, x, 0.3f);
        if (std::fabs(GroundAt(at.x, at.y, at.z + 1.5f, at.z) - t.z) > 1.1f) { at = JpAt(t, bh, y - 0.6f, x * 0.5f, 0.3f); if (i > 1 || std::fabs(GroundAt(at.x, at.y, at.z + 1.5f, at.z) - t.z) > 1.1f) continue; }   // on a roof, in a ditch
        JpPed(cast, weapon, at, bh + (i % 2 ? -18.f : 22.f) * (car.empty() && !i ? 0.6f : 1.f), i == 0 || i == 3 ? 1 : 0);
    }
    Vec3 c = JpAt(t, bh, bd, 0.5f, 1.15f), at = JpAt(t, bh, 0.f, 0.f, car.empty() ? 0.88f : 0.85f);
    float g = GroundAt(c.x, c.y, c.z + 1.f, c.z - 1.f); if (c.z < g + 0.7f) c.z = g + 0.7f;
    JpCam(c, at, 45.f);
    return true;
}
static void JpEnd() {
    JpClear();
    if (g_jpCam) { N(N_RENDER_SCRIPT_CAMS, 0, 0, 0, 1, 0, 0); N(N_DESTROY_CAM, g_jpCam, 0); g_jpCam = 0; }
    N(N_DISPLAY_RADAR, 1); N(N_CLEAR_FOCUS); N(N_CLEAR_OVERRIDE_WEATHER); N(N_PAUSE_CLOCK, 0);
    int me = Me(); N(N_SET_ENTITY_INVINCIBLE, me, 0, 0); N(N_SET_ENTITY_VISIBLE, me, 1, 0); N(N_SET_ENTITY_COLLISION, me, 1, 1); N(N_FREEZE_ENTITY_POSITION, me, 0);
    g_jpOn = false;
}
static void JpBegin() {
    g_jpOn = true;
    N(N_SET_OVERRIDE_WEATHER, "EXTRASUNNY"); N(N_SET_CLOCK_TIME, 17, 10, 0); N(N_PAUSE_CLOCK, 1);
}
static void JobPhotosRun(const std::string &what, int from) {
    std::vector<std::string> keys;
    auto want = [&](const char *k) { return what == "all" || what.find(k) != std::string::npos; };
    g_jpAlt = !what.compare(0, 3, "alt") ? std::max(1, std::atoi(what.c_str() + 3)) : 0;
    if (g_jpAlt) {   // the jobs whose keys are in jobphoto.alt, one a line
        if (FILE *f = std::fopen("jobphoto.alt", "r")) { char b[160]; while (std::fgets(b, sizeof b, f)) { b[std::strcspn(b, "\r\n")] = 0; if (*b) keys.push_back(b); } std::fclose(f); }
        if (std::any_of(keys.begin(), keys.end(), [](const std::string &k) { return k[0] == 'r'; })) RefreshRaceList();
    } else {
    if (want("c")) for (int c = 0; c < NCONTACTS; ++c) for (int i = 0; i < CONTACTS[c].count; ++i) keys.push_back("c," + std::to_string(c) + "," + std::to_string(i));
    if (want("s")) for (int i : SvIds()) keys.push_back("s," + std::to_string(i));
    if (want("d")) for (int i : DmIds()) keys.push_back("d," + std::to_string(i));
    if (want("h")) for (int h = 0; h < NHEISTS; ++h) for (int s = 0; s < HEISTS[h].stages; ++s) keys.push_back("h," + std::to_string(h) + "," + std::to_string(s));
    if (want("a")) keys.push_back("a,0");
    if (want("r")) { RefreshRaceList(); for (auto &r : g_raceList) keys.push_back("r,0," + r.file); }
    }
    std::set<std::string> done;
    if (FILE *f = std::fopen("jobphoto.done", "r")) { char b[64]; while (std::fgets(b, sizeof b, f)) { b[std::strcspn(b, "\r\n")] = 0; done.insert(b); } std::fclose(f); }
    Log("jobphotos: %d jobs, %d done", (int)keys.size(), (int)done.size());
    g_jpStop = false; JpBegin();
    int taken = 0;
    for (int i = from; i < (int)keys.size() && !g_jpStop; ++i) {
        CoronaDef d;
        if (!CoronaFromKey(keys[i], d)) continue;
        d.key = keys[i];
        std::string id = JobPhotoId(d);
        if (done.count(id)) continue;
        N(N_SET_CLOCK_TIME, 17, 10, 0);
        if (!JpScene(d)) { Log("jobphotos: %s %s: no scene", keys[i].c_str(), d.title.c_str()); continue; }
        JpWait(keys[i][0] == 'r' ? 1500 : 1900);
        FILE *f = std::fopen("jobphoto.tmp", "w"); if (!f) break;
        std::fprintf(f, "%s\t%s\t%s\n", id.c_str(), keys[i].c_str(), d.title.c_str()); std::fclose(f);
        MoveFileExA("jobphoto.tmp", "jobphoto.req", MOVEFILE_REPLACE_EXISTING);
        int until = Now() + 120000;
        while (GetFileAttributesA("jobphoto.req") != INVALID_FILE_ATTRIBUTES && Now() < until && !g_jpStop) {
            JpWait(60);
            if (GetFileAttributesA("jobphoto.stop") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("jobphoto.stop"); g_jpStop = true; }
        }
        ++taken; done.insert(id);
    }
    JpEnd();
    Log("jobphotos: %d taken, finished", taken);
}
