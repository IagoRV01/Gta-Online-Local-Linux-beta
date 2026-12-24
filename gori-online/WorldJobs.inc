// ---------------------------------------------------------------- the jobs on the map, as in GTA Online's freemode
// Races, survivals and deathmatches have their place on the map: the job type's blip (short range), the blue corona on
// the ground and the card over it (scaleform mp_mission_name_freemode, SET_MISSION_INFO and drawn in 3D as freemode.c
// does: name, type, Rockstar Verified, players). Inside it, E opens the job's lobby.
struct WorldJob { std::string name, type, players; int sprite = 0; Vec3 at{}; bool rockstar = true, placed = false, none = false; std::function<void()> open; };
static std::vector<WorldJob> g_wjobs;
static int g_wjobMovie = 0, g_wjobShown = -1;

static void WorldJobsList() {
    g_wjobs.clear();
    RefreshRaceList();
    for (int i = 0; i < (int)g_raceList.size() && !(g_hideJobs & 1); ++i) {
        const RaceDef &d = g_raceList[i];
        WorldJob j;
        j.name = d.name; j.type = d.type.empty() ? "Race" : d.type; j.rockstar = !d.type.empty(); j.players = "1-8"; j.sprite = 315;
        j.at = d.trigger.x != 0.f ? d.trigger : d.grid[0].first;
        j.open = [i] { OpenRaceCorona(i); };
        g_wjobs.push_back(j);
    }
    for (int i : SvIds()) {
        if (g_hideJobs & 2) break;
        WorldJob j; j.name = SvAt(i).name; j.type = "Survival"; j.rockstar = i < NSV_LOCS; j.players = "1-4"; j.sprite = 305; j.at = V3(SvAt(i).x, SvAt(i).y, SvAt(i).z);
        j.open = [i] { OpenSvCorona(i); };
        g_wjobs.push_back(j);
    }
    for (int i : DmIds()) {
        if (g_hideJobs & 4) break;
        WorldJob j; j.name = DmAt(i).name; j.type = "Deathmatch"; j.rockstar = i < NDM_ARENAS; j.players = "2-8"; j.sprite = 310; j.at = V3(DmAt(i).x, DmAt(i).y, DmAt(i).z);
        j.open = [i] { OpenDmCorona(i); };
        g_wjobs.push_back(j);
    }
    for (size_t i = 0; i < g_wjobs.size(); ++i)   // two at the same place: the second one a few steps away
        for (size_t k = 0; k < i; ++k) if (Dist2(g_wjobs[i].at, g_wjobs[k].at) < 8.f) { g_wjobs[i].at.x += 9.f; k = (size_t)-1; }
}
static void WorldJobCard(const WorldJob &j, int i) {   // the card over the corona
    if (!g_wjobMovie) g_wjobMovie = N<int>(N_REQUEST_SCALEFORM_MOVIE, "MP_MISSION_NAME_FREEMODE");
    if (!NB(N<int>(N_HAS_SCALEFORM_MOVIE_LOADED, g_wjobMovie))) return;
    if (g_wjobShown != i) {
        g_wjobShown = i;
        std::vector<CelArg> args = {CelS(j.name), CelS("~HUD_COLOUR_BLUE~" + j.type), CelS(""), CelS(""), CelS(""), CelB(j.rockstar), CelS(j.players), CelF(0.f), CelF(0.f), CelS("")};
        N<int>(N_BEGIN_SCALEFORM_MOVIE_METHOD, g_wjobMovie, "SET_MISSION_INFO");
        for (size_t k = 0; k < args.size(); ++k) if (k == 1) NjRaw(args[k].s); else FeArg(args[k]);   // the type has its colour
        N(N_END_SCALEFORM_MOVIE_METHOD);
    }
    Vec3 cam = N<Vec3>(N_GET_FINAL_RENDERED_CAM_COORD);
    if (Dist(cam, j.at) < 3.f) return;
    float rz = 180.f - N<float>(N_GET_HEADING_FROM_VECTOR_2D, cam.x - j.at.x, cam.y - j.at.y);
    N(N_DRAW_SCALEFORM_MOVIE_3D_SOLID, g_wjobMovie, j.at.x, j.at.y, j.at.z + 1.6f, 0.f, 0.f, rz, 1.f, 1.f, 1.f, 3.f, 3.f, 1.f, 2);
}
// a race that starts on a track in the sky (stunt races) has its start up there: its corona goes to the pavement of
// the nearest street, and there is none when no street is near (over the sea). Only known once you are around.
static void WorldJobPlace(int i) {
    WorldJob &j = g_wjobs[i];
    float gz = 0.f;
    bool ground = NB(N<int>(N_GET_GROUND_Z_FOR_3D_COORD, j.at.x, j.at.y, j.at.z + 1.f, &gz, 0, 0));
    if (!ground && !NB(N<int>(N_HAS_COLLISION_LOADED_AROUND_ENTITY, Me()))) return;   // later
    j.placed = true;
    if (ground && j.at.z - gz < 4.f) return;   // on the ground
    Vec3 n{}, s{};
    if (!NB(N<int>(N_GET_CLOSEST_VEHICLE_NODE, j.at.x, j.at.y, ground ? gz : 0.f, &n, 1, 3.f, 0.f)) || Dist2(n, j.at) > 200.f) j.none = true;
    else j.at = NB(N<int>(N_GET_SAFE_COORD_FOR_PED, n.x, n.y, n.z, 1, &s, 16)) && Dist(s, n) < 60.f ? V3(s.x, s.y, s.z + 1.f) : V3(n.x, n.y, n.z + 1.f);
    if (i < (int)g_wjobBlips.size()) { if (j.none) RemoveBlip(g_wjobBlips[i]); else N(N_SET_BLIP_COORDS, g_wjobBlips[i], j.at.x, j.at.y, j.at.z); }
    Log("map job %s: start in the air, corona %s %.0f %.0f %.0f", j.name.c_str(), j.none ? "none" : "at", j.at.x, j.at.y, j.at.z);
}
static void WorldJobsTick() {
    bool want = YouActive() && Freemode() && !g_mActive && !CreatorOn() && g_race.phase == RP_NONE && !g_passive && !CoronaActive() && !NjActive() && !g_jpOn;
    if (!want || g_wjobReset) {
        g_wjobReset = false; g_wjobs.clear();
        for (int &b : g_wjobBlips) RemoveBlip(b);
        g_wjobBlips.clear(); g_wjobsAt = -100000;
        if (g_wjobMovie) { N(N_SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED, &g_wjobMovie); g_wjobMovie = 0; g_wjobShown = -1; }
        return;
    }
    if (g_wjobBlips.empty() && Now() - g_wjobsAt > 30000) {
        g_wjobsAt = Now();
        WorldJobsList();
        for (const WorldJob &j : g_wjobs) g_wjobBlips.push_back(CoordBlip(j.at, j.sprite, 0, j.type + ": " + j.name, true));
    }
    Vec3 p = Pos(Me());
    int at = -1; float best = 60.f;
    for (int i = 0; i < (int)g_wjobs.size(); ++i) {
        if (!g_wjobs[i].placed && Dist2(p, g_wjobs[i].at) < 180.f) WorldJobPlace(i);
        if (g_wjobs[i].none) continue;
        float d = Dist(p, g_wjobs[i].at);
        if (d > 60.f) continue;
        const Vec3 &a = g_wjobs[i].at;
        N(N_DRAW_MARKER, 1, a.x, a.y, a.z - 1.2f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 4.f, 4.f, 1.f, 93, 182, 229, 100, 0, 0, 2, 0, (const char *)nullptr, (const char *)nullptr, 0);
        if (d < best) { best = d; at = i; }
    }
    if (at < 0) return;
    const WorldJob &j = g_wjobs[at];
    WorldJobCard(j, at);
    if (Dist2(p, j.at) > 2.4f || std::fabs(p.z - j.at.z) > 3.f || g_menuOpen || Now() - g_corAskAt < 500) return;
    Help("Press ~INPUT_CONTEXT~ to start ~b~" + j.name + "~s~.");
    if (JustPressed(51)) { std::function<void()> open = j.open; open(); }
}
